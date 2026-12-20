using System.Buffers.Binary;
using System.IO;
using System.IO.Compression;

namespace Outbreak.Launcher;

internal static class TexturePackTests {
    internal static void Run(Action<bool, string> check) {
        Hash(check);
        Names(check);
        Images(check);
        Catalogue(check);
    }

    // Reference values from third_party/xxhash (XXH3_64bits, seed 0) for bytes i * 7 + 3.
    static void Hash(Action<bool, string> check) {
        var data = new byte[1100];
        for (int i = 0; i < data.Length; i++) data[i] = (byte)(i * 7 + 3);
        (int Length, ulong Hash)[] expected = {
            (0, 0x2d06800538d394c2UL), (1, 0x13e608bc156defedUL), (3, 0xa9088dda485b481cUL), (4, 0x6d9253b16c8b1ed3UL),
            (8, 0x60539db630471163UL), (9, 0xfeff668361d723a8UL), (16, 0xb8c859b0f030b585UL), (17, 0x714a04408e79b80fUL),
            (128, 0x67425a03650261bfUL), (129, 0xc664bf3311c6abc4UL), (240, 0x64556dc6b462a6cfUL), (241, 0x8beadd3a8874fe17UL),
            (1024, 0x9b81661c641c72b1UL), (1025, 0x806c2072ed713576UL), (1088, 0x2f8781e01841f0daUL)
        };
        foreach (var (length, hash) in expected)
            check(Xxh3.Hash64(data.AsSpan(0, length)) == hash, $"XXH3 matches the reference for {length} bytes");
    }

    static void Names(Action<bool, string> check) {
        check(TexturePackPreview.Normalise("34004cb825e06ff3-8f2cb200d59016fb-00006213.png") ==
              "34004cb825e06ff3-8f2cb200d59016fb-00002213", "Old pack names drop the TCC bit like PCSX2");
        check(TexturePackPreview.Normalise("4babc68ba53f405-d440b0806273d13c-00006213.png") ==
              "04babc68ba53f405-d440b0806273d13c-00002213", "Hash names without leading zeros are read");
        check(TexturePackPreview.Normalise("34004cb825e06ff3-8f2cb200d59016fb-00006213xx.png") == null &&
              TexturePackPreview.Normalise("34004cb825e06ff3-8f2cb200d59016fb-00006213 Duplicated.png") == null,
              "Names with extra text are ignored like PCSX2");
        check(TexturePackPreview.Name(new byte[16]) == null, "A non-TIM2 texture has no pack name");
        // PSMT8 blocks follow the PSMCT32 block table (0 1 4 5 / 2 3 6 7 ...), 256 bytes each, 8 KiB pages.
        check(TexturePackPreview.Address8(0, 0, 2) == 0 && TexturePackPreview.Address8(16, 0, 2) == 256 &&
              TexturePackPreview.Address8(0, 16, 2) == 512 && TexturePackPreview.Address8(128, 0, 2) == 8192,
              "PSMT8 block and page addressing");
        check(TexturePackPreview.Address4(0, 0, 2) == 0 && TexturePackPreview.Address4(32, 0, 2) == 1024 &&
              TexturePackPreview.Address4(0, 16, 2) == 512, "PSMT4 block addressing");
    }

    static byte[] Png(int width, int height, int colour, byte[] pixels, byte[]? palette = null, byte filter = 0) {
        int channels = colour switch { 2 => 3, 3 => 1, 6 => 4, _ => 1 };
        var raw = new MemoryStream();
        for (int y = 0; y < height; y++) {
            raw.WriteByte(filter);
            var line = pixels.AsSpan(y * width * channels, width * channels).ToArray();
            if (filter == 1) for (int i = line.Length - 1; i >= channels; i--) line[i] = (byte)(line[i] - line[i - channels]);
            raw.Write(line);
        }
        var output = new MemoryStream();
        output.Write([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
        void Chunk(string type, byte[] body) {
            var length = new byte[4]; BinaryPrimitives.WriteInt32BigEndian(length, body.Length);
            output.Write(length); output.Write(System.Text.Encoding.ASCII.GetBytes(type)); output.Write(body); output.Write(new byte[4]);
        }
        var header = new byte[13];
        BinaryPrimitives.WriteInt32BigEndian(header, width); BinaryPrimitives.WriteInt32BigEndian(header.AsSpan(4), height);
        header[8] = 8; header[9] = (byte)colour;
        Chunk("IHDR", header);
        if (palette != null) Chunk("PLTE", palette);
        var compressed = new MemoryStream();
        using (var zlib = new ZLibStream(compressed, CompressionLevel.Fastest, true)) zlib.Write(raw.ToArray());
        Chunk("IDAT", compressed.ToArray());
        Chunk("IEND", Array.Empty<byte>());
        return output.ToArray();
    }

    static void Images(Action<bool, string> check) {
        var rgba = new byte[] { 10, 20, 30, 128, 40, 50, 60, 64, 70, 80, 90, 0, 100, 110, 120, 128 };
        var decoded = Outbreak.Launcher.Png.Decode(Png(2, 2, 6, rgba, filter: 1));
        check(decoded is { Width: 2, Height: 2 } && decoded.Value.Rgba.AsSpan().SequenceEqual(rgba), "PNG RGBA with Sub filter decodes");
        var indexed = Outbreak.Launcher.Png.Decode(Png(2, 1, 3, new byte[] { 1, 0 }, new byte[] { 1, 2, 3, 4, 5, 6 }));
        check(indexed is { } i && i.Rgba.AsSpan().SequenceEqual(new byte[] { 4, 5, 6, 255, 1, 2, 3, 255 }), "PNG palette image decodes");
        check(Outbreak.Launcher.Png.Decode(new byte[40]) == null, "Not a PNG returns null");
        var preview = TexturePackPreview.Decode(Png(2, 2, 6, rgba));
        check(preview != null && preview.Rgba[3] == 255 && preview.Rgba[7] == 128, "Pack alpha (PS2 0-128) is doubled for the preview");
    }

    static void Catalogue(Action<bool, string> check) {
        string folder = TexturePacks.Folder;
        Directory.CreateDirectory(folder);
        var png = Png(1, 1, 6, new byte[] { 1, 2, 3, 128 });
        string loose = Path.Combine(folder, "Loose");
        Directory.CreateDirectory(Path.Combine(loose, "SLUS-20765", "replacements", "Doors"));
        File.WriteAllBytes(Path.Combine(loose, "SLUS-20765", "replacements", "Doors", "0123456789abcdef-0123456789abcdef-00002213.png"), png);
        File.WriteAllBytes(Path.Combine(loose, "SLUS-20765", "replacements", "Doors", "notes.png"), png);
        string zip = Path.Combine(folder, "Second.zip");
        using (var archive = ZipFile.Open(zip, ZipArchiveMode.Create)) {
            foreach (string name in new[] { "SLUS-20765/replacements/a/1-2-00002213.png", "SLUS-20984/replacements/b/fedcba9876543210-00002214.png" }) {
                using var entry = archive.CreateEntry(name).Open(); entry.Write(png);
            }
        }
        File.WriteAllBytes(Path.Combine(folder, "Broken.zip"), new byte[] { 1, 2, 3 });

        var installed = TexturePacks.Installed();
        var looseInfo = installed.Single(p => p.Name == "Loose");
        var second = installed.Single(p => p.Name == "Second.zip");
        check(looseInfo.TexturesFor("SLUS-20765") == 1 && !looseInfo.IsArchive, "Folder packs count only hash-named textures");
        check(second.TexturesFor("SLUS-20765") == 1 && second.TexturesFor("SLUS-20984") == 1 && second.IsArchive &&
              second.DisplayName == "Second", "Zip packs are indexed per game serial without extracting");
        check(installed.Single(p => p.Name == "Broken.zip").Error.Length > 0, "An unreadable pack reports an error");

        var settings = new Settings();
        check(TexturePacks.Enabled(settings, "file1", installed).Select(p => p.Name).SequenceEqual(new[] { "Loose", "Second.zip" }),
              "Every pack for the game is used until the player chooses");
        check(TexturePacks.Enabled(settings, "file2", installed).Select(p => p.Name).SequenceEqual(new[] { "Second.zip" }),
              "File #2 only uses packs with its serial");
        TexturePacks.Move(settings, "file1", second, -1, installed);
        check(TexturePacks.Enabled(settings, "file1", installed)[0].Name == "Second.zip", "Raising a pack gives it priority");
        TexturePacks.SetEnabled(settings, "file1", looseInfo, false, installed);
        var environment = TexturePacks.Environment(settings, "file1", installed);
        check(environment["REO_TEXTURE_PACKS"] == Path.GetFullPath(zip) && environment["REO_TEXTURE_PACK_SERIAL"] == "SLUS-20765",
              "Enabled packs reach the renderer environment in priority order");
        settings = System.Text.Json.JsonSerializer.Deserialize<Settings>(System.Text.Json.JsonSerializer.Serialize(settings))!;
        check(TexturePacks.Enabled(settings, "file1", installed).Select(p => p.Name).SequenceEqual(new[] { "Second.zip" }),
              "Texture pack choices persist in settings");
        settings.TexturePacksEnabled = false;
        check(TexturePacks.Environment(settings, "file1", installed).Count == 0, "Turning texture packs off launches original textures");
        TexturePacks.SetEnabled(settings, "file1", second, false, installed);
        settings.TexturePacksEnabled = true;
        check(TexturePacks.Environment(settings, "file1", installed).Count == 0, "No enabled packs sets no renderer environment");
        Directory.Delete(folder, true);
    }
}
