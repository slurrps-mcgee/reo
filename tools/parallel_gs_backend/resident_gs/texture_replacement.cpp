// HD texture packs in the PCSX2 replacement format. See texture_replacement.hpp.

#include "texture_replacement.hpp"
#include "gs_renderer.hpp"
#include "gs_util.hpp"
#include "page_tracker.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cinttypes>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// memcpy loads: xxHash's GCC/clang default reads through a plain uint64_t cast, which breaks
// strict aliasing when the input is a uint32_t array (the palette); clang -O3 then hashed the
// palette before it was written.
#define XXH_FORCE_MEMORY_ACCESS 0
#define XXH_INLINE_ALL
#include "xxhash/xxhash.h"

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
// Packs come from the internet: stb rejects a larger PNG from its header, before it
// allocates the decoded image (its default limit is 2^24 per side). MaxImageSide below.
#define STBI_MAX_DIMENSIONS 8192
#include "stb/stb_image.h"

namespace ParallelGS
{
namespace
{
constexpr size_t VramBytes = 4u * 1024u * 1024u;
constexpr uint32_t VramMask = uint32_t(VramBytes - 1);
constexpr size_t BlockBytes = 256;
constexpr size_t NumBlocks = VramBytes / BlockBytes;
constexpr uint32_t MaxImageSide = 8192;
static_assert(MaxImageSide == STBI_MAX_DIMENSIONS, "stb_image's limit is the replacement size limit");
// Deflate cannot expand data by more than 1032:1; a zip entry that claims more is not real.
constexpr uint64_t MaxDeflateRatio = 1032;

// PCSX2's texture name. Bits: PSM 0-5, TW 6-9, TH 10-13, (TCC 14, ignored), TEXA TA0 15-22,
// AEM 23, TA1 24-31 for 24-bit colour only.
struct Key
{
	uint64_t tex = 0, clut = 0;
	uint32_t bits = 0;
	bool operator==(const Key &other) const
	{
		return tex == other.tex && clut == other.clut && bits == other.bits;
	}
};

struct KeyHash
{
	size_t operator()(const Key &key) const
	{
		uint64_t h = key.tex * 0x9E3779B97F4A7C15ull;
		h ^= key.clut + 0x7F4A7C159E3779B9ull + (h << 6) + (h >> 2);
		h ^= uint64_t(key.bits) * 0xC2B2AE3D27D4EB4Full;
		return size_t(h ^ (h >> 29));
	}
};

bool is_palette(uint32_t psm)
{
	return psm == PSMT8 || psm == PSMT4 || psm == PSMT8H || psm == PSMT4HL || psm == PSMT4HH;
}

uint32_t bits_per_pixel(uint32_t psm)
{
	switch (psm)
	{
	case PSMCT24:
	case PSMZ24:
		return 24;
	case PSMCT16:
	case PSMCT16S:
	case PSMZ16:
	case PSMZ16S:
		return 16;
	case PSMT8:
	case PSMT8H:
		return 8;
	case PSMT4:
	case PSMT4HL:
	case PSMT4HH:
		return 4;
	default:
		return 32;
	}
}

bool is_z_format(uint32_t psm)
{
	return psm == PSMZ32 || psm == PSMZ24 || psm == PSMZ16 || psm == PSMZ16S;
}

// Storage layout a PSM is swizzled with (the H formats share PSMCT32's).
uint32_t storage_format(uint32_t psm)
{
	switch (psm)
	{
	case PSMCT24:
	case PSMT8H:
	case PSMT4HL:
	case PSMT4HH:
		return PSMCT32;
	default:
		return psm;
	}
}

// One page of byte (nibble for PSMT4) offsets per storage layout, so the per-pixel swizzle of a
// transfer is a table lookup. Z layouts XOR the block index after adding the base pointer, which a
// base-independent table cannot express; those few transfers go through swizzle_PS2 directly.
struct PageTable
{
	uint32_t page_width_log2 = 0, page_height_log2 = 0;
	uint32_t stride_shift = 0;
	std::vector<uint32_t> offsets;
};

PageTable build_page_table(uint32_t psm)
{
	PageTable table;
	auto layout = get_data_structure(psm);
	table.page_width_log2 = layout.page_width_log2;
	table.page_height_log2 = layout.page_height_log2;
	table.stride_shift = (psm == PSMT4 || psm == PSMT8) ? 1 : 0;
	table.offsets.resize(size_t(layout.page_width) * layout.page_height);
	for (uint32_t y = 0; y < layout.page_height; y++)
		for (uint32_t x = 0; x < layout.page_width; x++)
		{
			// Page stride 2 (1 page after the T4/T8 halving) keeps the whole page at page index 0.
			uint32_t index = swizzle_PS2(x, y, 0, 2, psm, VramMask);
			uint32_t bytes;
			switch (psm)
			{
			case PSMT8:
				bytes = index;
				break;
			case PSMT4:
				bytes = index; // nibbles
				break;
			case PSMCT16:
			case PSMCT16S:
				bytes = index * 2;
				break;
			default:
				bytes = index * 4;
				break;
			}
			table.offsets[(size_t(y) << layout.page_width_log2) + x] = bytes;
		}
	return table;
}

struct Entry
{
	uint32_t pack = 0;
	uint16_t method = 0;
	uint64_t local_header = 0;
	uint64_t compressed = 0, size = 0;
	std::filesystem::path path; // folder packs
};

struct Pack
{
	std::string path;
	bool zip = false;
	FILE *file = nullptr; // worker thread only
};

struct Decoded
{
	uint32_t width = 0, height = 0;
	std::vector<uint8_t> rgba;
};

enum class Status
{
	Pending,
	Ready,
	Failed
};

struct State
{
	Status status = Status::Pending;
	std::unique_ptr<Decoded> pixels;
	Vulkan::ImageHandle image;
	std::vector<uint64_t> waiters;
	uint64_t last_use = 0;
	size_t gpu_bytes = 0;
};

uint16_t le16(const uint8_t *p)
{
	return uint16_t(p[0] | (p[1] << 8));
}

uint32_t le32(const uint8_t *p)
{
	return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint64_t le64(const uint8_t *p)
{
	return uint64_t(le32(p)) | (uint64_t(le32(p + 4)) << 32);
}

bool seek(FILE *file, uint64_t offset)
{
#ifdef _WIN32
	return _fseeki64(file, int64_t(offset), SEEK_SET) == 0;
#else
	return fseeko(file, off_t(offset), SEEK_SET) == 0;
#endif
}

uint64_t file_size(FILE *file)
{
#ifdef _WIN32
	if (_fseeki64(file, 0, SEEK_END) != 0)
		return 0;
	return uint64_t(_ftelli64(file));
#else
	if (fseeko(file, 0, SEEK_END) != 0)
		return 0;
	return uint64_t(ftello(file));
#endif
}

// std::filesystem's u8string() is std::string before C++20 and std::u8string after.
template <typename Text>
std::string as_string(const Text &text)
{
	return std::string(text.begin(), text.end());
}

// Pack paths are UTF-8 throughout. On Windows the narrow environment is in the ANSI code
// page, which cannot hold every user's profile path, so read the UTF-16 one and convert.
std::string env_utf8(const char *name)
{
#ifdef _WIN32
	const std::wstring wide_name(name, name + std::strlen(name));
	const wchar_t *value = _wgetenv(wide_name.c_str());
	return value ? as_string(std::filesystem::path(value).u8string()) : std::string();
#else
	const char *value = std::getenv(name);
	return value ? std::string(value) : std::string();
#endif
}

bool read_at(FILE *file, uint64_t offset, void *data, size_t size)
{
	return seek(file, offset) && fread(data, 1, size, file) == size;
}

bool looks_like_serial(const std::string &part)
{
	if (part.size() != 10 || part[4] != '-')
		return false;
	for (size_t i = 0; i < 4; i++)
		if (!std::isalpha(uint8_t(part[i])))
			return false;
	for (size_t i = 5; i < 10; i++)
		if (!std::isdigit(uint8_t(part[i])))
			return false;
	return true;
}

bool same_text(const std::string &a, const std::string &b)
{
	if (a.size() != b.size())
		return false;
	for (size_t i = 0; i < a.size(); i++)
		if (std::toupper(uint8_t(a[i])) != std::toupper(uint8_t(b[i])))
			return false;
	return true;
}

// PCSX2's own name patterns, in its order. Region textures (CLAMP region names) and mipmap files
// are not used here; anything else that does not parse is ignored, as PCSX2 does.
bool parse_name(const std::string &path, Key &key)
{
	size_t slash = path.find_last_of("/\\");
	std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
	size_t dot = name.find_last_of('.');
	if (dot == std::string::npos)
		return false;
	std::string extension = name.substr(dot + 1);
	if (!same_text(extension, "png"))
		return false;

	uint64_t a = 0, b = 0;
	uint32_t bits = 0, rw = 0, rh = 0;
	char next = 0;
	const char *text = name.c_str();
	if (std::sscanf(text, "%" SCNx64 "-%" SCNx64 "-r%ux%u-%8x%c", &a, &b, &rw, &rh, &bits, &next) == 6 && next == '.')
		return false;
	if (std::sscanf(text, "%" SCNx64 "-r%ux%u-%8x%c", &a, &rw, &rh, &bits, &next) == 5 && next == '.')
		return false;
	if (std::sscanf(text, "%" SCNx64 "-%" SCNx64 "-r%" SCNx64 "-%8x%c", &a, &b, &a, &bits, &next) == 5 && next == '.')
		return false;
	if (std::sscanf(text, "%" SCNx64 "-r%" SCNx64 "-%8x%c", &a, &b, &bits, &next) == 4 && next == '.')
		return false;
	if (std::sscanf(text, "%" SCNx64 "-%" SCNx64 "-%8x%c", &a, &b, &bits, &next) == 4 && next == '.')
	{
		key.tex = a;
		key.clut = b;
		key.bits = bits & ~(1u << 14);
		return is_palette(key.bits & 63);
	}
	if (std::sscanf(text, "%" SCNx64 "-%8x%c", &a, &bits, &next) == 3 && next == '.')
	{
		key.tex = a;
		key.clut = 0;
		key.bits = bits & ~(1u << 14);
		return !is_palette(key.bits & 63);
	}
	return false;
}


class Replacement final : public TextureReplacement
{
public:
	Replacement(std::vector<std::string> paths, std::string serial, size_t budget)
		: serial_(std::move(serial)), budget_(budget)
	{
		vram_.assign(VramBytes, 0);
		valid_.assign(NumBlocks, 0);
		for (uint32_t psm : { PSMCT32, PSMCT16, PSMCT16S, PSMT8, PSMT4 })
			tables_[psm] = build_page_table(psm);
		for (auto &path : paths)
			add_pack(path);
		for (auto &entry : index_)
		{
			known_bits_.insert(entry.first.bits);
			known_textures_.insert(entry.first.tex);
		}
	}

	~Replacement() override
	{
		{
			std::lock_guard<std::mutex> lock(mutex_);
			stopping_ = true;
		}
		wake_.notify_all();
		if (worker_.joinable())
			worker_.join();
		for (auto &pack : packs_)
			if (pack.file)
				fclose(pack.file);
	}

	size_t texture_count() const { return index_.size(); }
	size_t pack_count() const { return packs_.size(); }

	void start()
	{
		worker_ = std::thread([this] { work(); });
	}

	void host_write(uint32_t dbp, uint32_t dbw, uint32_t dpsm, uint32_t dsax, uint32_t dsay,
	                uint32_t rrw, uint32_t rrh, const uint8_t *data, size_t begin, size_t end) override
	{
		if (!rrw || !rrh || !data || end <= begin)
			return;
		const uint32_t bpp = bits_per_pixel(dpsm);
		// A pixel is written by the flush that completes its last byte (24-bit pixels straddle
		// the 64-bit flush boundaries).
		const uint64_t first = uint64_t(begin) * 8 / bpp;
		const uint64_t last = std::min<uint64_t>(uint64_t(end) * 8 / bpp, uint64_t(rrw) * rrh);
		const uint32_t storage = storage_format(dpsm);
		const bool fast = !is_z_format(dpsm);
		const PageTable *table = fast ? &tables_.at(storage) : nullptr;
		const uint32_t page_stride = table ? (dbw >> table->stride_shift) : 0;

		for (uint64_t p = first; p < last; p++)
		{
			uint32_t x = (dsax + uint32_t(p % rrw)) & 2047u;
			uint32_t y = (dsay + uint32_t(p / rrw)) & 2047u;
			uint32_t offset; // bytes, nibbles for PSMT4
			if (table)
			{
				uint32_t page = (y >> table->page_height_log2) * page_stride + (x >> table->page_width_log2);
				uint32_t local = table->offsets[(size_t(y & ((1u << table->page_height_log2) - 1))
				                                 << table->page_width_log2) +
				                                (x & ((1u << table->page_width_log2) - 1))];
				if (storage == PSMT4)
					offset = ((dbp * BlockBytes + page * PGS_PAGE_ALIGNMENT_BYTES) * 2 + local) & ((VramMask << 1) | 1);
				else
					offset = (dbp * BlockBytes + page * PGS_PAGE_ALIGNMENT_BYTES + local) & VramMask;
			}
			else
			{
				uint32_t index = swizzle_PS2(x, y, dbp, dbw, dpsm, VramMask);
				offset = bits_per_pixel(dpsm) == 16 ? index * 2 : index * 4;
			}

			uint32_t byte = storage == PSMT4 ? offset >> 1 : offset;
			uint8_t *dst = &vram_[byte & VramMask];
			switch (dpsm)
			{
			case PSMCT32:
			case PSMZ32:
				std::memcpy(dst, data + p * 4, 4);
				break;
			case PSMCT24:
			case PSMZ24:
				std::memcpy(dst, data + p * 3, 3);
				break;
			case PSMCT16:
			case PSMCT16S:
			case PSMZ16:
			case PSMZ16S:
				std::memcpy(dst, data + p * 2, 2);
				break;
			case PSMT8:
				*dst = data[p];
				break;
			case PSMT8H:
				dst[3] = data[p];
				break;
			case PSMT4:
			{
				uint8_t value = (data[p >> 1] >> ((p & 1) * 4)) & 15;
				uint32_t shift = (offset & 1) * 4;
				*dst = uint8_t((*dst & ~(15u << shift)) | (value << shift));
				break;
			}
			case PSMT4HL:
				dst[3] = uint8_t((dst[3] & 0xf0) | ((data[p >> 1] >> ((p & 1) * 4)) & 15));
				break;
			case PSMT4HH:
				dst[3] = uint8_t((dst[3] & 0x0f) | (((data[p >> 1] >> ((p & 1) * 4)) & 15) << 4));
				break;
			default:
				break;
			}
			valid_[(byte & VramMask) / BlockBytes] = 1;
		}
	}

	void invalidate(const PageRect &rect) override
	{
		const uint32_t pages = VramBytes / PGS_PAGE_ALIGNMENT_BYTES;
		for (uint32_t y = 0; y < rect.page_height; y++)
			for (uint32_t x = 0; x < rect.page_width; x++)
			{
				uint32_t page = (rect.base_page + y * rect.page_stride + x) % pages;
				for (uint32_t block = 0; block < 32; block++)
					if (rect.block_mask & (1u << block))
						valid_[page * 32 + block] = 0;
			}
	}

	void invalidate_bytes(size_t offset, size_t size) override
	{
		if (!size)
			return;
		size_t first = offset / BlockBytes, last = (offset + size - 1) / BlockBytes;
		for (size_t block = first; block <= last; block++)
			valid_[block % NumBlocks] = 0;
	}

	void load_clut(uint32_t psm, uint32_t cpsm, uint32_t csm, uint32_t csa, uint32_t cbp,
	               uint32_t cbw, uint32_t cou, uint32_t cov) override
	{
		if (cpsm == PSMCT24)
			cpsm = PSMCT32;
		const bool t8 = psm == PSMT8 || psm == PSMT8H;
		const uint32_t count = t8 ? 256 : 16;
		const bool ct32 = cpsm == PSMCT32;
		if (cpsm != PSMCT32 && cpsm != PSMCT16 && cpsm != PSMCT16S)
			return;
		if (ct32)
			csa &= 15;

		for (uint32_t i = 0; i < count; i++)
		{
			uint32_t x, y, width;
			if (csm == 0)
			{
				// CSM1: a 16x16 (or 8x2) rectangle; 256-colour CLUTs swap entries 8-15 and 16-23
				// of every 32. The rectangle stays inside the first page whatever CBW says.
				uint32_t slot = t8 ? ((i & ~0x18u) | ((i & 8u) << 1) | ((i & 16u) >> 1)) : i;
				x = t8 ? (slot & 15) : (slot & 7);
				y = t8 ? (slot >> 4) : (slot >> 3);
				width = 1;
			}
			else
			{
				x = cou * 16 + i;
				y = cov;
				width = cbw;
			}
			uint32_t index = swizzle_PS2(x & 2047u, y & 2047u, cbp, width, cpsm, VramMask);
			uint32_t byte = ct32 ? index * 4 : index * 2;
			bool ok = valid_[(byte & VramMask) / BlockBytes] != 0;
			if (ct32)
			{
				uint32_t value = le32(&vram_[byte & VramMask]);
				uint32_t slot = (csa * 16 + i) & 255;
				clut_[slot] = uint16_t(value);
				clut_[slot + 256] = uint16_t(value >> 16);
				clut_ok_[slot] = clut_ok_[slot + 256] = ok;
			}
			else
			{
				uint32_t slot = (csa * 16 + i) & 511;
				clut_[slot] = le16(&vram_[byte & VramMask]);
				clut_ok_[slot] = ok;
			}
		}
	}

	Vulkan::ImageHandle find(const TextureReplacementQuery &query, uint64_t gs_hash, GSRenderer &renderer) override
	{
		Key key;
		const Named named = name(query, key);
		named_[size_t(named)].fetch_add(1, std::memory_order_relaxed);
		if (named != Named::Ok)
			return {};
		auto entry = index_.find(key);
		if (entry == index_.end())
		{
			// A known texture hash with another palette or format points at a palette difference.
			(known_textures_.count(key.tex) ? missed_palette_ : missed_)
				.fetch_add(1, std::memory_order_relaxed);
			if (known_textures_.count(key.tex) && debug_samples_ < 6 &&
			    sampled_.insert(key.tex ^ key.clut).second)
			{
				debug_samples_++;
				std::fprintf(stderr, "[TEXTURE-PACK] palette or format differs: %016" PRIx64 "-%016" PRIx64 "-%08x cpsm=%u csa=%u tbp0=%u tbw=%u; pack has:",
				             key.tex, key.clut, key.bits, query.cpsm, query.csa, query.tbp0, query.tbw);
				int shown = 0;
				for (auto &e : index_)
					if (e.first.tex == key.tex && shown++ < 4)
						std::fprintf(stderr, " %016" PRIx64 "-%08x", e.first.clut, e.first.bits);
				std::fprintf(stderr, "\n");
			}
			if (missed_samples_ < 6 && !known_textures_.count(key.tex) && sampled_.insert(key.tex).second)
			{
				missed_samples_++;
				std::fprintf(stderr, "[TEXTURE-PACK] not in pack: %016" PRIx64 "-%016" PRIx64 "-%08x\n",
				             key.tex, key.clut, key.bits);
			}
			return {};
		}
		matched_.fetch_add(1, std::memory_order_relaxed);

		std::unique_lock<std::mutex> lock(mutex_);
		auto &state = states_[key];
		state.last_use = ++clock_;
		if (state.status == Status::Failed)
			return {};
		if (state.status == Status::Pending)
		{
			if (state.waiters.empty() && !state.pixels)
			{
				queue_.push_back(key);
				wake_.notify_one();
			}
			if (std::find(state.waiters.begin(), state.waiters.end(), gs_hash) == state.waiters.end())
				state.waiters.push_back(gs_hash);
			return {};
		}
		if (!state.image && state.pixels)
		{
			auto pixels = std::move(state.pixels);
			lock.unlock();
			auto image = renderer.create_replacement_texture(pixels->width, pixels->height, pixels->rgba.data());
			lock.lock();
			auto &ready = states_[key];
			if (!image)
			{
				ready.status = Status::Failed;
				return {};
			}
			ready.image = image;
			ready.gpu_bytes = size_t(pixels->width) * pixels->height * 4;
			gpu_bytes_ += ready.gpu_bytes;
			if (!replaced_++)
				std::fprintf(stderr, "[TEXTURE-PACK] first replacement %016" PRIx64 "-%016" PRIx64 "-%08x (%ux%u)\n",
				             key.tex, key.clut, key.bits, pixels->width, pixels->height);
			evict(key);
			return image;
		}
		return state.image;
	}

	size_t take_ready(uint64_t *hashes, size_t capacity) override
	{
		std::lock_guard<std::mutex> lock(mutex_);
		size_t count = std::min(capacity, ready_.size());
		std::copy(ready_.begin(), ready_.begin() + ptrdiff_t(count), hashes);
		ready_.erase(ready_.begin(), ready_.begin() + ptrdiff_t(count));
		has_ready_.store(!ready_.empty(), std::memory_order_relaxed);
		return count;
	}

	bool has_ready() const override
	{
		return has_ready_.load(std::memory_order_relaxed);
	}

private:
	// Texel offset in bytes (nibbles for PSMT4) of (x, y) in a texture at tbp/tbw.
	uint32_t texel_offset(uint32_t x, uint32_t y, uint32_t tbp, uint32_t tbw, uint32_t psm) const
	{
		uint32_t index = swizzle_PS2(x & 2047u, y & 2047u, tbp, tbw, psm, VramMask);
		switch (psm)
		{
		case PSMT8:
		case PSMT4:
			return index;
		case PSMCT16:
		case PSMCT16S:
			return index * 2;
		default:
			return index * 4;
		}
	}

	bool palette(const TextureReplacementQuery &q, uint32_t *colors, uint32_t &count) const
	{
		const bool t8 = q.psm == PSMT8 || q.psm == PSMT8H;
		count = t8 ? 256 : 16;
		uint32_t cpsm = q.cpsm == PSMCT24 ? PSMCT32 : q.cpsm;
		if (cpsm == PSMCT32)
		{
			uint32_t csa = q.csa & 15;
			for (uint32_t i = 0; i < count; i++)
			{
				uint32_t slot = (csa * 16 + i) & 255;
				if (!clut_ok_[slot] || !clut_ok_[slot + 256])
					return false;
				colors[i] = uint32_t(clut_[slot]) | (uint32_t(clut_[slot + 256]) << 16);
			}
			return true;
		}
		if (cpsm != PSMCT16 && cpsm != PSMCT16S)
			return false;
		for (uint32_t i = 0; i < count; i++)
		{
			uint32_t slot = (q.csa * 16 + i) & 511;
			if (!clut_ok_[slot])
				return false;
			uint32_t c = clut_[slot];
			uint32_t alpha = (c & 0x8000) ? q.ta1 : (!q.aem || (c & 0x7fff)) ? q.ta0 : 0;
			colors[i] = (alpha << 24) | ((c & 0x7c00) << 9) | ((c & 0x03e0) << 6) | ((c & 0x001f) << 3);
		}
		return true;
	}

	enum class Named
	{
		Ok,
		Format,   // a format no pack texture uses
		Unknown,  // part of the texture is not in the CPU copy of GS memory
		Palette,  // the palette is not in the CPU copy
		Count
	};

	// PCSX2's HashCacheKey for a whole (non-region) base level.
	Named name(const TextureReplacementQuery &q, Key &key) const
	{
		uint32_t psm = q.psm;
		if (psm != PSMCT32 && psm != PSMCT24 && psm != PSMT8 && psm != PSMT4)
			return Named::Format;
		if (q.tw > 10 || q.th > 10)
			return Named::Format;
		key.bits = psm | (q.tw << 6) | (q.th << 10);
		if (psm == PSMCT24)
			key.bits |= ((q.ta0 & 0xff) << 15) | ((q.aem & 1) << 23) | ((q.ta1 & 0xff) << 24);
		if (!known_bits_.count(key.bits))
			return Named::Format;

		const uint32_t width = 1u << q.tw, height = 1u << q.th;
		auto layout = get_data_structure(storage_format(psm));
		XXH3_state_t state;
		XXH3_64bits_reset(&state);

		if (psm != PSMCT24 && width >= layout.block_width && height >= layout.block_height)
		{
			// Whole blocks, hashed raw in block order: rows of blocks, left to right.
			for (uint32_t by = 0; by < height; by += layout.block_height)
				for (uint32_t bx = 0; bx < width; bx += layout.block_width)
				{
					uint32_t offset = texel_offset(bx, by, q.tbp0, q.tbw, psm);
					uint32_t byte = (psm == PSMT4 ? offset >> 1 : offset) & VramMask & ~uint32_t(BlockBytes - 1);
					if (!valid_[byte / BlockBytes])
						return Named::Unknown;
					XXH3_64bits_update(&state, &vram_[byte], BlockBytes);
				}
		}
		else
		{
			// Expanded rows, as PCSX2 hashes small textures and formats that do not fill 32 bits:
			// palette indices as bytes, direct colour as RGBA8 with TEXA alpha.
			const bool indexed = is_palette(psm);
			std::vector<uint8_t> row(size_t(width) * (indexed ? 1 : 4));
			for (uint32_t y = 0; y < height; y++)
			{
				for (uint32_t x = 0; x < width; x++)
				{
					uint32_t offset = texel_offset(x, y, q.tbp0, q.tbw, psm);
					uint32_t byte = (psm == PSMT4 ? offset >> 1 : offset) & VramMask;
					if (!valid_[byte / BlockBytes])
						return Named::Unknown;
					if (psm == PSMT8)
						row[x] = vram_[byte];
					else if (psm == PSMT4)
						row[x] = (vram_[byte] >> ((offset & 1) * 4)) & 15;
					else
					{
						uint32_t c = le32(&vram_[byte]);
						if (psm == PSMCT24)
						{
							c &= 0xffffffu;
							c |= (q.aem && !c ? 0u : (q.ta0 & 0xff)) << 24;
						}
						std::memcpy(&row[size_t(x) * 4], &c, 4);
					}
				}
				XXH3_64bits_update(&state, row.data(), row.size());
			}
		}
		key.tex = XXH3_64bits_digest(&state);

		key.clut = 0;
		if (is_palette(psm))
		{
			uint32_t colors[256];
			uint32_t count = 0;
			if (!palette(q, colors, count))
				return Named::Palette;
			key.clut = XXH3_64bits(colors, count * sizeof(uint32_t));
		}
		return Named::Ok;
	}

	void add_pack(const std::string &path)
	{
		namespace fs = std::filesystem;
		std::error_code error;
		uint32_t pack = uint32_t(packs_.size());
		size_t before = index_.size(), skipped = 0;
		const fs::path root = fs::u8path(path);
		if (fs::is_directory(root, error))
		{
			packs_.push_back({ path, false, nullptr });
			for (auto it = fs::recursive_directory_iterator(root, error);
			     !error && it != fs::recursive_directory_iterator(); it.increment(error))
			{
				if (!it->is_regular_file(error))
					continue;
				// Texture names are ASCII, but other files in a pack may not be: the narrow
				// form would throw for them on Windows.
				std::string relative = as_string(fs::relative(it->path(), root, error).generic_u8string());
				Entry entry;
				entry.pack = pack;
				entry.path = it->path();
				add_entry(relative, std::move(entry), skipped);
			}
		}
		else if (!read_zip(path, pack, skipped))
		{
			std::fprintf(stderr, "[TEXTURE-PACK] cannot read %s\n", path.c_str());
			return;
		}
		std::fprintf(stderr, "[TEXTURE-PACK] %s: %zu textures%s\n", path.c_str(), index_.size() - before,
		             skipped ? " (other games' folders skipped)" : "");
	}

	void add_entry(const std::string &relative, Entry entry, size_t &skipped)
	{
		// Entries inside another game's serial folder belong to that game.
		size_t start = 0;
		while (start < relative.size())
		{
			size_t slash = relative.find('/', start);
			if (slash == std::string::npos)
				break;
			std::string part = relative.substr(start, slash - start);
			if (looks_like_serial(part) && !serial_.empty() && !same_text(part, serial_))
			{
				skipped++;
				return;
			}
			start = slash + 1;
		}
		Key key;
		if (!parse_name(relative, key))
			return;
		// Earlier packs win; within a pack the first file of a name wins.
		index_.emplace(key, std::move(entry));
	}

	bool read_zip(const std::string &path, uint32_t pack, size_t &skipped)
	{
#ifdef _WIN32
		std::wstring wide = std::filesystem::u8path(path).wstring();
		FILE *file = _wfopen(wide.c_str(), L"rb");
#else
		FILE *file = std::fopen(path.c_str(), "rb");
#endif
		if (!file)
			return false;
		struct Closer
		{
			FILE *f;
			~Closer() { std::fclose(f); }
		} closer{ file };

		uint64_t size = file_size(file);
		if (size < 22)
			return false;
		size_t tail_size = size_t(std::min<uint64_t>(size, 65536 + 22));
		std::vector<uint8_t> tail(tail_size);
		if (!read_at(file, size - tail_size, tail.data(), tail_size))
			return false;
		ptrdiff_t eocd = -1;
		for (ptrdiff_t i = ptrdiff_t(tail_size) - 22; i >= 0; i--)
			if (le32(&tail[size_t(i)]) == 0x06054b50u)
			{
				eocd = i;
				break;
			}
		if (eocd < 0)
			return false;
		const uint8_t *e = &tail[size_t(eocd)];
		uint64_t entries = le16(e + 10), directory_size = le32(e + 12), directory = le32(e + 16);
		uint64_t eocd_offset = size - tail_size + uint64_t(eocd);
		if (entries == 0xffff || directory_size == 0xffffffffu || directory == 0xffffffffu)
		{
			uint8_t locator[20];
			if (eocd_offset < 20 || !read_at(file, eocd_offset - 20, locator, 20) || le32(locator) != 0x07064b50u)
				return false;
			uint8_t record[56];
			if (!read_at(file, le64(locator + 8), record, 56) || le32(record) != 0x06064b50u)
				return false;
			entries = le64(record + 32);
			directory_size = le64(record + 40);
			directory = le64(record + 48);
		}
		if (directory_size > (256u << 20) || directory + directory_size > size)
			return false;
		std::vector<uint8_t> central(static_cast<size_t>(directory_size));
		if (!read_at(file, directory, central.data(), central.size()))
			return false;

		packs_.push_back({ path, true, nullptr });
		size_t at = 0;
		for (uint64_t n = 0; n < entries && at + 46 <= central.size(); n++)
		{
			const uint8_t *h = &central[at];
			if (le32(h) != 0x02014b50u)
				break;
			uint16_t method = le16(h + 10);
			uint64_t compressed = le32(h + 20), uncompressed = le32(h + 24);
			uint16_t name_length = le16(h + 28), extra_length = le16(h + 30), comment_length = le16(h + 32);
			uint64_t local = le32(h + 42);
			if (at + 46 + name_length + extra_length + comment_length > central.size())
				break;
			std::string name(reinterpret_cast<const char *>(h + 46), name_length);
			// Zip64 sizes and offsets, in this order, for the fields that overflowed.
			const uint8_t *extra = h + 46 + name_length, *extra_end = extra + extra_length;
			while (extra + 4 <= extra_end)
			{
				uint16_t id = le16(extra), length = le16(extra + 2);
				const uint8_t *field = extra + 4, *field_end = field + length;
				if (field_end > extra_end)
					break;
				if (id == 1)
				{
					if (uncompressed == 0xffffffffu && field + 8 <= field_end)
						uncompressed = le64(field), field += 8;
					if (compressed == 0xffffffffu && field + 8 <= field_end)
						compressed = le64(field), field += 8;
					if (local == 0xffffffffu && field + 8 <= field_end)
						local = le64(field);
				}
				extra = field_end;
			}
			at += 46 + size_t(name_length) + extra_length + comment_length;
			if ((method != 0 && method != 8) || uncompressed > (256u << 20) || compressed > (256u << 20) ||
			    (le16(h + 8) & 1) /* encrypted */)
				continue;
			// Each entry is read into memory whole: its stored data must lie inside the archive,
			// and its size must be one the stored data can expand to.
			if (local >= size || compressed > size - local ||
			    (method == 0 ? uncompressed != compressed : uncompressed > compressed * MaxDeflateRatio + 64))
				continue;
			Entry entry;
			entry.pack = pack;
			entry.method = method;
			entry.local_header = local;
			entry.compressed = compressed;
			entry.size = uncompressed;
			add_entry(name, std::move(entry), skipped);
		}
		return true;
	}

	bool read_entry(const Entry &entry, std::vector<uint8_t> &out)
	{
		auto &pack = packs_[entry.pack];
		if (!pack.zip)
		{
#ifdef _WIN32
			FILE *file = _wfopen(entry.path.c_str(), L"rb");
#else
			FILE *file = std::fopen(entry.path.c_str(), "rb");
#endif
			if (!file)
				return false;
			uint64_t size = file_size(file);
			bool ok = size > 0 && size <= (256u << 20);
			if (ok)
			{
				out.resize(size_t(size));
				ok = read_at(file, 0, out.data(), out.size());
			}
			std::fclose(file);
			return ok;
		}
		if (!pack.file)
		{
#ifdef _WIN32
			std::wstring wide = std::filesystem::u8path(pack.path).wstring();
			pack.file = _wfopen(wide.c_str(), L"rb");
#else
			pack.file = std::fopen(pack.path.c_str(), "rb");
#endif
			if (!pack.file)
				return false;
		}
		uint8_t local[30];
		if (!read_at(pack.file, entry.local_header, local, 30) || le32(local) != 0x04034b50u)
			return false;
		uint64_t data = entry.local_header + 30 + le16(local + 26) + le16(local + 28);
		std::vector<uint8_t> compressed(size_t(entry.compressed));
		if (!read_at(pack.file, data, compressed.data(), compressed.size()))
			return false;
		if (entry.method == 0)
		{
			out = std::move(compressed);
			return true;
		}
		out.resize(size_t(entry.size));
		int written = stbi_zlib_decode_noheader_buffer(reinterpret_cast<char *>(out.data()), int(out.size()),
		                                               reinterpret_cast<const char *>(compressed.data()),
		                                               int(compressed.size()));
		return written == int(out.size());
	}

	void work()
	{
		for (;;)
		{
			Key key;
			{
				std::unique_lock<std::mutex> lock(mutex_);
				wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
				if (stopping_)
					return;
				key = queue_.front();
				queue_.pop_front();
			}

			std::unique_ptr<Decoded> decoded;
			std::vector<uint8_t> file;
			auto entry = index_.find(key);
			if (entry != index_.end() && read_entry(entry->second, file))
			{
				int width = 0, height = 0, channels = 0;
				stbi_uc *pixels = stbi_load_from_memory(file.data(), int(file.size()), &width, &height, &channels, 4);
				if (pixels && width > 0 && height > 0 && uint32_t(width) <= MaxImageSide &&
				    uint32_t(height) <= MaxImageSide)
				{
					decoded = std::make_unique<Decoded>();
					decoded->width = uint32_t(width);
					decoded->height = uint32_t(height);
					decoded->rgba.assign(pixels, pixels + size_t(width) * size_t(height) * 4);
				}
				if (pixels)
					stbi_image_free(pixels);
			}

			std::lock_guard<std::mutex> lock(mutex_);
			auto &state = states_[key];
			if (!decoded)
			{
				state.status = Status::Failed;
				state.waiters.clear();
				if (failures_++ < 8)
					std::fprintf(stderr, "[TEXTURE-PACK] cannot decode %016" PRIx64 "-%016" PRIx64 "-%08x\n",
					             key.tex, key.clut, key.bits);
				continue;
			}
			state.status = Status::Ready;
			state.pixels = std::move(decoded);
			ready_.insert(ready_.end(), state.waiters.begin(), state.waiters.end());
			state.waiters.clear();
			has_ready_.store(!ready_.empty(), std::memory_order_relaxed);
		}
	}

	void note_skip(Skip reason) override
	{
		if (reason < SkipCount)
			skips_[reason].fetch_add(1, std::memory_order_relaxed);
	}

	void log_stats() override
	{
		size_t loaded = 0;
		{
			std::lock_guard<std::mutex> lock(mutex_);
			loaded = replaced_;
		}
		auto load = [](const std::atomic<uint64_t> &value) {
			return (unsigned long long)value.load(std::memory_order_relaxed);
		};
		std::fprintf(stderr,
		             "[TEXTURE-PACK] stats replaced=%zu matched=%llu not_in_pack=%llu palette_or_format_differs=%llu "
		             "unknown_vram=%llu palette_unknown=%llu other_format=%llu skipped: short_term=%llu "
		             "mipmaps=%llu ssaa=%llu region=%llu\n",
		             loaded, load(matched_), load(missed_), load(missed_palette_),
		             load(named_[size_t(Named::Unknown)]), load(named_[size_t(Named::Palette)]),
		             load(named_[size_t(Named::Format)]), load(skips_[SkipShortTerm]), load(skips_[SkipMipmaps]),
		             load(skips_[SkipSampling]), load(skips_[SkipRegion]));
	}

	void release_gpu_images() override
	{
		std::lock_guard<std::mutex> lock(mutex_);
		// Ready images are decoded again if a later renderer shows them; pending loads stay queued.
		for (auto it = states_.begin(); it != states_.end();)
			it = it->second.image ? states_.erase(it) : std::next(it);
		gpu_bytes_ = 0;
	}

	// Keep GPU replacement images under budget, least recently used first. Dropped images are
	// decoded again if the game shows that texture later. Called with mutex_ held.
	void evict(const Key &keep)
	{
		while (gpu_bytes_ > budget_)
		{
			auto victim = states_.end();
			for (auto it = states_.begin(); it != states_.end(); ++it)
				if (it->second.image && !(it->first == keep) &&
				    (victim == states_.end() || it->second.last_use < victim->second.last_use))
					victim = it;
			if (victim == states_.end())
				break;
			gpu_bytes_ -= victim->second.gpu_bytes;
			states_.erase(victim);
		}
	}

	std::string serial_;
	size_t budget_;
	std::vector<uint8_t> vram_, valid_;
	uint16_t clut_[512] = {};
	bool clut_ok_[512] = {};
	std::unordered_map<uint32_t, PageTable> tables_;
	std::vector<Pack> packs_;
	std::unordered_map<Key, Entry, KeyHash> index_;
	std::unordered_set<uint32_t> known_bits_;

	std::mutex mutex_;
	std::condition_variable wake_;
	std::thread worker_;
	std::unordered_set<uint64_t> known_textures_, sampled_;
	std::atomic<uint64_t> named_[size_t(Named::Count)] = {};
	std::atomic<uint64_t> skips_[SkipCount] = {};
	std::atomic<uint64_t> matched_{ 0 }, missed_{ 0 }, missed_palette_{ 0 };
	uint32_t missed_samples_ = 0, debug_samples_ = 0;
	bool stopping_ = false;
	std::deque<Key> queue_;
	std::unordered_map<Key, State, KeyHash> states_;
	std::vector<uint64_t> ready_;
	std::atomic<bool> has_ready_{ false };
	uint64_t clock_ = 0;
	size_t gpu_bytes_ = 0;
	size_t replaced_ = 0, failures_ = 0;
};

std::vector<std::string> split_lines(const char *text)
{
	std::vector<std::string> lines;
	std::string current;
	for (const char *c = text; *c; c++)
	{
		if (*c == '\n' || *c == '\r')
		{
			if (!current.empty())
				lines.push_back(current);
			current.clear();
		}
		else
			current += *c;
	}
	if (!current.empty())
		lines.push_back(current);
	return lines;
}
} // namespace

TextureReplacement *TextureReplacement::get()
{
	static std::unique_ptr<Replacement> instance = []() -> std::unique_ptr<Replacement> {
		const std::string packs = env_utf8("REO_TEXTURE_PACKS");
		if (packs.empty())
			return nullptr;
		const std::string serial = env_utf8("REO_TEXTURE_PACK_SERIAL");
		size_t budget = size_t(2048) << 20;
		if (const char *value = std::getenv("REO_TEXTURE_PACK_VRAM_MB"))
		{
			long megabytes = std::strtol(value, nullptr, 10);
			if (megabytes >= 128 && megabytes <= 65536)
				budget = size_t(megabytes) << 20;
		}
		auto replacement = std::make_unique<Replacement>(split_lines(packs.c_str()), serial, budget);
		if (!replacement->texture_count())
		{
			std::fprintf(stderr, "[TEXTURE-PACK] no usable textures; replacement off\n");
			return nullptr;
		}
		std::fprintf(stderr, "[TEXTURE-PACK] %zu textures from %zu pack(s), GPU budget %zu MiB\n",
		             replacement->texture_count(), replacement->pack_count(), budget >> 20);
		replacement->start();
		return replacement;
	}();
	return instance.get();
}
} // namespace ParallelGS
