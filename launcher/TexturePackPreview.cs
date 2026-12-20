using System.Buffers.Binary;
using System.IO;
using System.IO.Compression;

namespace Outbreak.Launcher;

// Graphics preview support for texture packs: names Kevin's original textures the way PCSX2 and
// the renderer do (XXH3 of the swizzled GS blocks, XXH3 of the palette, TEX0 bits), finds the
// matching PNG in a pack and decodes it.
internal static class TexturePackPreview {
    // One replacement per base texture of the scene (null = no replacement in the pack).
    internal static PreviewTexture?[] Load(TexturePack pack, string serial, IReadOnlyList<byte[]> images) {
        var names = images.Select(Name).ToArray();
        var result = new PreviewTexture?[images.Count];
        if (names.All(n => n == null)) return result;
        var wanted = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        for (int i = 0; i < names.Length; i++) if (names[i] is { } name) wanted.TryAdd(name, i);
        // The game's own serial folder wins over another one or a pack without serial folders.
        int Rank(string path) => path.StartsWith(serial + "/", StringComparison.OrdinalIgnoreCase) ? 0 : 1;
        var found = new Dictionary<int, (int Rank, Func<byte[]> Read)>();
        void Offer(string path, Func<byte[]> read) {
            if (Normalise(path[(path.LastIndexOf('/') + 1)..]) is not { } file || !wanted.TryGetValue(file, out int index)) return;
            int rank = Rank(path);
            if (!found.TryGetValue(index, out var existing) || rank < existing.Rank) found[index] = (rank, read);
        }
        if (pack.IsArchive) {
            using var zip = ZipFile.OpenRead(pack.Path);
            foreach (var entry in zip.Entries) {
                var current = entry;
                Offer(entry.FullName, () => {
                    if (current.Length > 256L * 1024 * 1024) throw new InvalidDataException("Oversized texture.");
                    using var input = current.Open(); var data = new byte[current.Length]; input.ReadExactly(data); return data;
                });
            }
            foreach (var (index, match) in found) result[index] = Decode(match.Read());
        } else if (Directory.Exists(pack.Path)) {
            foreach (string file in Directory.EnumerateFiles(pack.Path, "*.png", SearchOption.AllDirectories)) {
                string path = Path.GetRelativePath(pack.Path, file).Replace('\\', '/');
                Offer(path, () => File.ReadAllBytes(file));
            }
            foreach (var (index, match) in found) result[index] = Decode(match.Read());
        }
        for (int i = 0; i < names.Length; i++)
            if (result[i] == null && names[i] != null)
                for (int j = 0; j < i; j++) if (names[j] == names[i]) result[i] = result[j];
        return result;
    }

    static readonly System.Text.RegularExpressions.Regex FileName = new(
        @"\A([0-9a-f]{1,16})-([0-9a-f]{1,16})-([0-9a-f]{1,8})\.png\z",
        System.Text.RegularExpressions.RegexOptions.IgnoreCase | System.Text.RegularExpressions.RegexOptions.CultureInvariant);
    // A pack file name as a lookup key. Older dumps set bit 14 (TCC) in the bits field; PCSX2 and
    // the renderer drop it. Names with extra text before ".png" are ignored, as PCSX2 does.
    internal static string? Normalise(string file) {
        var match = FileName.Match(file);
        if (!match.Success) return null;
        uint bits = Convert.ToUInt32(match.Groups[3].Value, 16) & ~(1u << 14);
        ulong texture = Convert.ToUInt64(match.Groups[1].Value, 16), palette = Convert.ToUInt64(match.Groups[2].Value, 16);
        return $"{texture:x16}-{palette:x16}-{bits:x8}";
    }

    // PCSX2 replacement name of a TIM2 texture, as uploaded by the game. Null when the texture uses
    // a layout the preview does not reproduce (it then keeps its original look).
    internal static string? Name(byte[] b) {
        if (b.Length < 64 || !b.AsSpan(0, 4).SequenceEqual("TIM2"u8)) return null;
        int at = b[5] == 0 ? 16 : 128;
        if (at + 24 > b.Length) return null;
        int total = BinaryPrimitives.ReadInt32LittleEndian(b.AsSpan(at)), imageBytes = BinaryPrimitives.ReadInt32LittleEndian(b.AsSpan(at + 8));
        int header = BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(at + 12)), colors = BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(at + 14));
        int clutType = b[at + 18], type = b[at + 19];
        int width = BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(at + 20)), height = BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(at + 22));
        if (type is not (4 or 5) || (clutType & 63) != 3 || colors != (type == 4 ? 16 : 256)) return null;
        int tw = Log2(width), th = Log2(height);
        bool eight = type == 5;
        // Whole GS blocks only (16 x 16 for 8-bit, 32 x 16 for 4-bit) and power-of-two sizes.
        if (tw < 0 || th < 0 || tw > 10 || th > 10 || width < (eight ? 16 : 32) || height < 16) return null;
        int image = at + header, palette = image + imageBytes;
        if ((long)at + total > b.Length || palette + colors * 4 > b.Length || imageBytes < width * height / (eight ? 1 : 2)) return null;

        // Swizzle into PS2 page layout at TBP 0, then gather blocks in row order (PCSX2 block hash).
        int tbw = Math.Max(2, width / 64), pagesWide = tbw >> 1;
        int pageHeight = eight ? 64 : 128;
        var vram = new byte[((height + pageHeight - 1) / pageHeight) * pagesWide * 8192];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                int k = y * width + x;
                if (eight) vram[Address8(x, y, pagesWide)] = b[image + k];
                else {
                    int value = (b[image + k / 2] >> ((k & 1) * 4)) & 15, nibble = Address4(x, y, pagesWide);
                    ref byte cell = ref vram[nibble >> 1];
                    cell = (byte)((nibble & 1) == 0 ? (cell & 0xf0) | value : (cell & 0x0f) | (value << 4));
                }
            }
        int blockWidth = eight ? 16 : 32;
        var blocks = new byte[width / blockWidth * (height / 16) * 256];
        int cursor = 0;
        for (int by = 0; by < height; by += 16)
            for (int bx = 0; bx < width; bx += blockWidth) {
                int start = (eight ? Address8(bx, by, pagesWide) : Address4(bx, by, pagesWide) >> 1) & ~255;
                vram.AsSpan(start, 256).CopyTo(blocks.AsSpan(cursor)); cursor += 256;
            }
        // Logical palette (CSM1 storage unswizzled), alpha as the game uploads it: TIM2 alpha halved.
        var clut = new byte[colors * 4];
        for (int i = 0; i < colors; i++) {
            int source = colors == 256 && (clutType & 128) == 0 ? (i & ~24) | ((i & 8) << 1) | ((i & 16) >> 1) : i;
            int c = palette + source * 4;
            clut[i * 4] = b[c]; clut[i * 4 + 1] = b[c + 1]; clut[i * 4 + 2] = b[c + 2]; clut[i * 4 + 3] = (byte)((b[c + 3] + 1) >> 1);
        }
        uint bits = (eight ? 0x13u : 0x14u) | (uint)tw << 6 | (uint)th << 10;
        return $"{Xxh3.Hash64(blocks):x16}-{Xxh3.Hash64(clut):x16}-{bits:x8}";
    }

    static int Log2(int value) => value > 0 && (value & (value - 1)) == 0 ? System.Numerics.BitOperations.Log2((uint)value) : -1;
    static int Block32(int bx, int by) => (bx & 1) | ((by & 1) << 1) | ((bx & 2) << 1) | ((by & 2) << 2) | ((bx & 4) << 2);
    static int Block16(int bx, int by) => (by & 1) | ((bx & 1) << 1) | ((by & 2) << 1) | ((bx & 2) << 2) | ((by & 4) << 2);
    // PSMT8 byte address inside pages starting at 0.
    internal static int Address8(int x, int y, int pagesWide) {
        int page = (y >> 6) * pagesWide + (x >> 7), bx = (x & 127) >> 4, by = (y & 63) >> 4, column = (y & 15) >> 2, px = x & 15, py = y & 3;
        int pixel = ((py & 2) >> 1) | ((px & 8) >> 2) | ((px & 1) << 2) | ((py & 1) << 3) | ((px & 2) << 3) |
                    ((((px & 4) << 3) ^ ((py & 2) << 4)) ^ ((column & 1) << 5));
        return page * 8192 + Block32(bx, by) * 256 + column * 64 + pixel;
    }
    // PSMT4 nibble address inside pages starting at 0.
    internal static int Address4(int x, int y, int pagesWide) {
        int page = (y >> 7) * pagesWide + (x >> 7), bx = (x & 127) >> 5, by = (y & 127) >> 4, column = (y & 15) >> 2, px = x & 31, py = y & 3;
        int pixel = ((py & 2) >> 1) | ((px & 8) >> 2) | ((px & 16) >> 2) | ((px & 1) << 3) | ((py & 1) << 4) | ((px & 2) << 4) |
                    ((((px & 4) << 4) ^ ((py & 2) << 5)) ^ ((column & 1) << 6));
        return ((page * 8192 + Block16(bx, by) * 256 + column * 64) << 1) + pixel;
    }

    // Pack PNGs keep the PS2 alpha range (0-128); the preview, like DecodeTexture, shows it doubled.
    internal static PreviewTexture? Decode(byte[] png) {
        var image = Png.Decode(png);
        if (image == null || image.Value.Width > 4096 || image.Value.Height > 4096) return null;
        var rgba = image.Value.Rgba;
        for (int i = 3; i < rgba.Length; i += 4) rgba[i] = (byte)Math.Min(255, rgba[i] * 2);
        return new(image.Value.Width, image.Value.Height, rgba);
    }
}

// Minimal PNG reader: 8-bit greyscale, RGB, palette, grey+alpha and RGBA, not interlaced
// (the formats texture tools write). Anything else returns null.
internal static class Png {
    internal static (int Width, int Height, byte[] Rgba)? Decode(byte[] data) {
        ReadOnlySpan<byte> signature = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
        if (data.Length < 33 || !data.AsSpan(0, 8).SequenceEqual(signature)) return null;
        int width = 0, height = 0, depth = 0, colour = 0, interlace = 0;
        byte[]? palette = null, transparency = null;
        using var compressed = new MemoryStream();
        for (int at = 8; at + 12 <= data.Length;) {
            int length = BinaryPrimitives.ReadInt32BigEndian(data.AsSpan(at));
            if (length < 0 || at + 12L + length > data.Length) return null;
            var type = data.AsSpan(at + 4, 4); var body = data.AsSpan(at + 8, length);
            if (type.SequenceEqual("IHDR"u8) && length >= 13) {
                width = BinaryPrimitives.ReadInt32BigEndian(body); height = BinaryPrimitives.ReadInt32BigEndian(body[4..]);
                depth = body[8]; colour = body[9]; interlace = body[12];
            } else if (type.SequenceEqual("PLTE"u8)) palette = body.ToArray();
            else if (type.SequenceEqual("tRNS"u8)) transparency = body.ToArray();
            else if (type.SequenceEqual("IDAT"u8)) compressed.Write(body);
            else if (type.SequenceEqual("IEND"u8)) break;
            at += 12 + length;
        }
        int channels = colour switch { 0 => 1, 2 => 3, 3 => 1, 4 => 2, 6 => 4, _ => 0 };
        if (width is < 1 or > 8192 || height is < 1 or > 8192 || depth != 8 || channels == 0 || interlace != 0 ||
            colour == 3 && palette == null) return null;
        int stride = width * channels;
        var raw = new byte[(stride + 1) * height];
        compressed.Position = 0;
        using (var zlib = new ZLibStream(compressed, CompressionMode.Decompress)) {
            try { zlib.ReadExactly(raw); } catch (Exception error) when (error is EndOfStreamException or InvalidDataException) { return null; }
        }
        var previous = new byte[stride]; var current = new byte[stride];
        var rgba = new byte[width * height * 4];
        for (int y = 0; y < height; y++) {
            int filter = raw[y * (stride + 1)];
            var line = raw.AsSpan(y * (stride + 1) + 1, stride);
            for (int i = 0; i < stride; i++) {
                int left = i >= channels ? current[i - channels] : 0, up = previous[i], corner = i >= channels ? previous[i - channels] : 0;
                int value = filter switch {
                    0 => line[i], 1 => line[i] + left, 2 => line[i] + up, 3 => line[i] + ((left + up) >> 1),
                    4 => line[i] + Paeth(left, up, corner), _ => -1
                };
                if (value < 0) return null;
                current[i] = (byte)value;
            }
            for (int x = 0; x < width; x++) {
                int d = (y * width + x) * 4, s = x * channels;
                switch (colour) {
                    case 0: rgba[d] = rgba[d + 1] = rgba[d + 2] = current[s]; rgba[d + 3] = 255; break;
                    case 2: rgba[d] = current[s]; rgba[d + 1] = current[s + 1]; rgba[d + 2] = current[s + 2]; rgba[d + 3] = 255; break;
                    case 3:
                        int p = current[s];
                        if (p * 3 + 2 >= palette!.Length) return null;
                        rgba[d] = palette[p * 3]; rgba[d + 1] = palette[p * 3 + 1]; rgba[d + 2] = palette[p * 3 + 2];
                        rgba[d + 3] = transparency != null && p < transparency.Length ? transparency[p] : (byte)255; break;
                    case 4: rgba[d] = rgba[d + 1] = rgba[d + 2] = current[s]; rgba[d + 3] = current[s + 1]; break;
                    default: current.AsSpan(s, 4).CopyTo(rgba.AsSpan(d)); break;
                }
            }
            (previous, current) = (current, previous);
        }
        return (width, height, rgba);
    }
    static int Paeth(int a, int b, int c) {
        int p = a + b - c, pa = Math.Abs(p - a), pb = Math.Abs(p - b), pc = Math.Abs(p - c);
        return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
    }
}

// XXH3 64-bit, seed 0, default secret: the hash PCSX2 texture replacement names use.
// Port of the reference algorithm in third_party/xxhash/xxhash.h (BSD-2-Clause, Yann Collet).
internal static class Xxh3 {
    const ulong Prime32_1 = 0x9E3779B1UL, Prime32_2 = 0x85EBCA77UL, Prime32_3 = 0xC2B2AE3DUL;
    const ulong Prime64_1 = 0x9E3779B185EBCA87UL, Prime64_2 = 0xC2B2AE3D27D4EB4FUL, Prime64_3 = 0x165667B19E3779F9UL,
        Prime64_4 = 0x85EBCA77C2B2AE63UL, Prime64_5 = 0x27D4EB2F165667C5UL;
    const ulong PrimeMx1 = 0x165667919E3779F9UL, PrimeMx2 = 0x9FB21C651E98DF25UL;
    static readonly byte[] Secret = {
        0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c, 0xf7, 0x21, 0xad, 0x1c,
        0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb, 0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f,
        0xcb, 0x79, 0xe6, 0x4e, 0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
        0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6, 0x81, 0x3a, 0x26, 0x4c,
        0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb, 0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3,
        0x71, 0x64, 0x48, 0x97, 0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
        0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7, 0xc7, 0x0b, 0x4f, 0x1d,
        0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31, 0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64,
        0xea, 0xc5, 0xac, 0x83, 0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
        0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26, 0x29, 0xd4, 0x68, 0x9e,
        0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc, 0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce,
        0x45, 0xcb, 0x3a, 0x8f, 0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e,
    };
    static ulong R64(ReadOnlySpan<byte> s, int at) => BinaryPrimitives.ReadUInt64LittleEndian(s[at..]);
    static uint R32(ReadOnlySpan<byte> s, int at) => BinaryPrimitives.ReadUInt32LittleEndian(s[at..]);
    static ulong Fold(ulong a, ulong b) { ulong high = Math.BigMul(a, b, out ulong low); return low ^ high; }
    static ulong Avalanche64(ulong h) { h ^= h >> 33; h *= Prime64_2; h ^= h >> 29; h *= Prime64_3; return h ^ (h >> 32); }
    static ulong Avalanche(ulong h) { h ^= h >> 37; h *= PrimeMx1; return h ^ (h >> 32); }
    static ulong Rrmxmx(ulong h, ulong length) {
        h ^= ulong.RotateLeft(h, 49) ^ ulong.RotateLeft(h, 24); h *= PrimeMx2;
        h ^= (h >> 35) + length; h *= PrimeMx2; return h ^ (h >> 28);
    }
    static ulong Mix16(ReadOnlySpan<byte> input, int at, int secret) =>
        Fold(R64(input, at) ^ R64(Secret, secret), R64(input, at + 8) ^ R64(Secret, secret + 8));

    internal static ulong Hash64(ReadOnlySpan<byte> input) {
        int length = input.Length;
        ulong len = (ulong)length;
        if (length == 0) return Avalanche64(R64(Secret, 56) ^ R64(Secret, 64));
        if (length <= 3) {
            uint combined = (uint)input[0] << 16 | (uint)input[length >> 1] << 24 | input[length - 1] | (uint)length << 8;
            return Avalanche64(combined ^ (ulong)(R32(Secret, 0) ^ R32(Secret, 4)));
        }
        if (length <= 8) {
            ulong value = R32(input, length - 4) + ((ulong)R32(input, 0) << 32);
            return Rrmxmx(value ^ (R64(Secret, 8) ^ R64(Secret, 16)), len);
        }
        if (length <= 16) {
            ulong low = R64(input, 0) ^ (R64(Secret, 24) ^ R64(Secret, 32));
            ulong high = R64(input, length - 8) ^ (R64(Secret, 40) ^ R64(Secret, 48));
            return Avalanche(len + System.Buffers.Binary.BinaryPrimitives.ReverseEndianness(low) + high + Fold(low, high));
        }
        if (length <= 128) {
            ulong acc = len * Prime64_1;
            if (length > 32) {
                if (length > 64) {
                    if (length > 96) { acc += Mix16(input, 48, 96); acc += Mix16(input, length - 64, 112); }
                    acc += Mix16(input, 32, 64); acc += Mix16(input, length - 48, 80);
                }
                acc += Mix16(input, 16, 32); acc += Mix16(input, length - 32, 48);
            }
            acc += Mix16(input, 0, 0); acc += Mix16(input, length - 16, 16);
            return Avalanche(acc);
        }
        if (length <= 240) {
            ulong acc = len * Prime64_1;
            int rounds = length / 16;
            for (int i = 0; i < 8; i++) acc += Mix16(input, 16 * i, 16 * i);
            ulong end = Mix16(input, length - 16, 136 - 17);
            acc = Avalanche(acc);
            for (int i = 8; i < rounds; i++) end += Mix16(input, 16 * i, 16 * (i - 8) + 3);
            return Avalanche(acc + end);
        }
        Span<ulong> accumulators = stackalloc ulong[8] { Prime32_3, Prime64_1, Prime64_2, Prime64_3, Prime64_4, Prime32_2, Prime64_5, Prime32_1 };
        const int stripesPerBlock = (192 - 64) / 8, blockLength = 64 * stripesPerBlock;
        int blocks = (length - 1) / blockLength;
        for (int n = 0; n < blocks; n++) {
            for (int s = 0; s < stripesPerBlock; s++) Accumulate(accumulators, input, n * blockLength + s * 64, s * 8);
            for (int i = 0; i < 8; i++) {
                ulong a = accumulators[i];
                a ^= a >> 47; a ^= R64(Secret, 192 - 64 + 8 * i); a *= Prime32_1;
                accumulators[i] = a;
            }
        }
        int stripes = ((length - 1) - blockLength * blocks) / 64;
        for (int s = 0; s < stripes; s++) Accumulate(accumulators, input, blocks * blockLength + s * 64, s * 8);
        Accumulate(accumulators, input, length - 64, 192 - 64 - 7);
        ulong result = len * Prime64_1;
        for (int i = 0; i < 4; i++)
            result += Fold(accumulators[2 * i] ^ R64(Secret, 11 + 16 * i), accumulators[2 * i + 1] ^ R64(Secret, 11 + 16 * i + 8));
        return Avalanche(result);
    }
    static void Accumulate(Span<ulong> accumulators, ReadOnlySpan<byte> input, int at, int secret) {
        for (int i = 0; i < 8; i++) {
            ulong value = R64(input, at + 8 * i), key = value ^ R64(Secret, secret + 8 * i);
            accumulators[i ^ 1] += value;
            accumulators[i] += (key & 0xffffffffUL) * (key >> 32);
        }
    }
}
