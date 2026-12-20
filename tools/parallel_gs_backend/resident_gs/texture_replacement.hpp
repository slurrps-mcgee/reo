#pragma once

// HD texture packs in the PCSX2 replacement format.
//
// A pack is a .zip file or a folder of PNG files named after PCSX2's texture hash:
//   <texture hash>-<palette hash>-<format bits>.png   (palette formats)
//   <texture hash>-<format bits>.png                  (direct colour formats)
// The texture hash is XXH3-64 over the texture's 256-byte GS memory blocks in block order,
// the palette hash XXH3-64 over the 32-bit expanded palette, and the bits hold PSM, TW and TH
// (plus TEXA for 24-bit colour), exactly as PCSX2 dumps them. Packs made for PCSX2 work as-is.
//
// GS memory lives on the GPU in parallel-gs, so hashing needs a CPU copy. This module keeps one:
// every host-to-local GIF transfer is also swizzled into a CPU shadow of the 4 MiB GS memory,
// and any write the CPU cannot see (render targets, local copies, GPU-resident uploads) marks the
// blocks it touches as unknown. Textures read from unknown blocks are left alone, so a stale
// shadow can only cost a replacement, never put the wrong picture on screen.
//
// PNGs decode on a worker thread. The first draw of a texture uses the original while its
// replacement loads; once decoded, the cached original is dropped so the next draw picks up the
// HD image. Decoded images live on the GPU in an LRU cache keyed by the texture name.
//
// Environment (set by the launcher):
//   REO_TEXTURE_PACKS          packs in priority order, separated by newlines
//   REO_TEXTURE_PACK_SERIAL    disc serial (e.g. SLUS-20765): entries inside another game's
//                              serial folder are ignored
//   REO_TEXTURE_PACK_VRAM_MB   GPU memory budget for replacement images (default 2048)

#include "image.hpp"
#include <cstddef>
#include <cstdint>

namespace ParallelGS
{
class GSRenderer;
struct PageRect;

// Everything the hash needs from the current draw's registers.
struct TextureReplacementQuery
{
	uint32_t tbp0, tbw, psm, tw, th;
	uint32_t cpsm, csa;
	uint32_t ta0, aem, ta1;
};

class TextureReplacement
{
public:
	// Null unless REO_TEXTURE_PACKS names at least one pack with usable textures.
	static TextureReplacement *get();

	virtual ~TextureReplacement() = default;

	// Host-to-local transfer bytes [begin, end) of the transfer described by these BITBLTBUF,
	// TRXPOS and TRXREG fields. Called before the GPU copy is queued.
	virtual void host_write(uint32_t dbp, uint32_t dbw, uint32_t dpsm, uint32_t dsax, uint32_t dsay,
	                        uint32_t rrw, uint32_t rrh, const uint8_t *data, size_t begin, size_t end) = 0;
	// A write the CPU cannot see: forget the shadow contents of these blocks.
	virtual void invalidate(const PageRect &rect) = 0;
	virtual void invalidate_bytes(size_t offset, size_t size) = 0;
	// CLUT load (TEX0 CLD), mirrored from the shadow. CBW/COU/COV come from TEXCLUT.
	virtual void load_clut(uint32_t psm, uint32_t cpsm, uint32_t csm, uint32_t csa, uint32_t cbp,
	                       uint32_t cbw, uint32_t cou, uint32_t cov) = 0;

	// Looks up a replacement for the texture about to be cached under gs_hash. Returns the HD
	// image when it is ready; otherwise an empty handle, and the caller uploads the original.
	// A pending load remembers gs_hash so the original can be dropped once the image is ready.
	virtual Vulkan::ImageHandle find(const TextureReplacementQuery &query, uint64_t gs_hash,
	                                 GSRenderer &renderer) = 0;
	// parallel-gs texture hashes whose replacement finished loading since the last call.
	virtual size_t take_ready(uint64_t *hashes, size_t capacity) = 0;
	virtual bool has_ready() const = 0;
	// Statistics for the game log: why a texture about to be cached was not even looked up.
	enum Skip : uint32_t
	{
		SkipShortTerm,  // not cached long-term by the page tracker
		SkipMipmaps,    // more than one level
		SkipSampling,   // super-sampled texture
		SkipRegion,     // part of a texture, or region repeat
		SkipCount
	};
	virtual void note_skip(Skip reason) = 0;
	// Writes the counters to stderr ([TEXTURE-PACK] stats ...).
	virtual void log_stats() = 0;
	// Drops every replacement image this module holds. The renderer calls it while the Vulkan
	// device is still alive: the module itself is static and outlives the device.
	virtual void release_gpu_images() = 0;
};
}
