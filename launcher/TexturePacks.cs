using System.IO;
using System.IO.Compression;
using System.Text.RegularExpressions;

namespace Outbreak.Launcher;

// HD texture packs in the PCSX2 replacement layout:
//   <SERIAL>/replacements/**/<texture hash>-<palette hash>-<bits>.png
// kept as .zip archives (or folders) in <storage>/texture-packs. The renderer
// (tools/parallel_gs_backend/resident_gs/texture_replacement.cpp) reads them directly;
// zips stay zipped. Packs made for PCSX2 work unchanged.
public sealed record TexturePack(string Name, string Path, bool IsArchive, long Size, bool Removable,
                                 IReadOnlyDictionary<string, int> Textures, string Error) {
    public string DisplayName => IsArchive ? System.IO.Path.GetFileNameWithoutExtension(Name) : Name;
    // Textures for a game, plus those in a pack without serial folders (applies to every game).
    public int TexturesFor(string serial) => Textures.GetValueOrDefault(serial) + Textures.GetValueOrDefault("");
    public bool Supports(string serial) => Error.Length == 0 && TexturesFor(serial) > 0;
}

public sealed partial class Settings {
    // Texture packs > Use texture packs. Off launches every game with original textures.
    public bool TexturePacksEnabled { get; set; } = true;
    // Per game id: enabled pack names (file or folder name), highest priority first. A game with no
    // entry uses every installed pack for it, so a pack dropped into the folder just works.
    public Dictionary<string, List<string>>? EnabledTexturePacks { get; set; } = new();
}

public static class TexturePacks {
    public const string FolderName = "texture-packs";
    public static string Folder => Path.Combine(Settings.Home, FolderName);
    static readonly Regex SerialPattern = new(@"\A[A-Z]{4}-\d{5}\z", RegexOptions.CultureInvariant);
    static readonly Regex NamePattern = new(@"\A[0-9a-fA-F]{1,16}-(?:[0-9a-fA-F]{1,16}-)?[0-9a-fA-F]{1,8}\.png\z", RegexOptions.CultureInvariant);
    static readonly object Gate = new();
    static readonly Dictionary<string, (long Size, long Ticks, TexturePack Pack)> Cache = new(StringComparer.Ordinal);

    public static string Serial(string game) => game == "file2" ? "SLUS-20984" : "SLUS-20765";

    // The storage folder first; a texture-packs folder beside the launcher (a development checkout
    // or a portable install) is read too, but never written to.
    static IEnumerable<(string Folder, bool Removable)> Folders(string? root) {
        yield return (Folder, true);
        if (string.IsNullOrEmpty(root)) yield break;
        string beside = Path.Combine(root, FolderName);
        if (!Path.GetFullPath(beside).Equals(Path.GetFullPath(Folder), StringComparison.OrdinalIgnoreCase))
            yield return (beside, false);
    }

    public static List<TexturePack> Installed(string? root = null) {
        var result = new List<TexturePack>();
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var (folder, removable) in Folders(root)) {
            if (!Directory.Exists(folder)) continue;
            IEnumerable<string> items;
            try {
                items = Directory.EnumerateFiles(folder, "*.zip").Concat(Directory.EnumerateDirectories(folder))
                    .OrderBy(p => Path.GetFileName(p), StringComparer.OrdinalIgnoreCase).ToList();
            } catch (Exception error) when (error is IOException or UnauthorizedAccessException) { continue; }
            foreach (string item in items) {
                string name = Path.GetFileName(item);
                if (name.StartsWith('.') || name.EndsWith(".partial", StringComparison.OrdinalIgnoreCase) || !names.Add(name)) continue;
                result.Add(Inspect(item, removable));
            }
        }
        return result;
    }

    public static List<TexturePack> ForGame(IEnumerable<TexturePack> packs, string game) =>
        packs.Where(p => p.Error.Length > 0 || p.TexturesFor(Serial(game)) > 0).ToList();

    // Enabled packs for a game in priority order (the renderer gives earlier packs precedence).
    public static List<TexturePack> Enabled(Settings settings, string game, IReadOnlyList<TexturePack> installed) {
        string serial = Serial(game);
        var usable = installed.Where(p => p.Supports(serial)).ToList();
        if (settings.EnabledTexturePacks?.TryGetValue(game, out var chosen) != true || chosen == null) return usable;
        return chosen.Select(name => usable.FirstOrDefault(p => p.Name.Equals(name, StringComparison.OrdinalIgnoreCase)))
            .OfType<TexturePack>().ToList();
    }

    public static bool IsEnabled(Settings settings, string game, TexturePack pack, IReadOnlyList<TexturePack> installed) =>
        Enabled(settings, game, installed).Any(p => p.Name.Equals(pack.Name, StringComparison.OrdinalIgnoreCase));

    // Materialise the game's list on the first change so later edits keep their order.
    static List<string> Chosen(Settings settings, string game, IReadOnlyList<TexturePack> installed) {
        settings.EnabledTexturePacks ??= new();
        if (!settings.EnabledTexturePacks.TryGetValue(game, out var chosen) || chosen == null)
            settings.EnabledTexturePacks[game] = chosen = Enabled(settings, game, installed).Select(p => p.Name).ToList();
        return chosen;
    }

    public static void SetEnabled(Settings settings, string game, TexturePack pack, bool enabled, IReadOnlyList<TexturePack> installed) {
        var chosen = Chosen(settings, game, installed);
        chosen.RemoveAll(name => name.Equals(pack.Name, StringComparison.OrdinalIgnoreCase));
        if (enabled) chosen.Insert(0, pack.Name);
    }

    // Move an enabled pack up (-1, higher priority) or down (+1).
    public static void Move(Settings settings, string game, TexturePack pack, int direction, IReadOnlyList<TexturePack> installed) {
        var chosen = Chosen(settings, game, installed);
        int index = chosen.FindIndex(name => name.Equals(pack.Name, StringComparison.OrdinalIgnoreCase));
        int target = index + Math.Sign(direction);
        if (index < 0 || target < 0 || target >= chosen.Count) return;
        (chosen[index], chosen[target]) = (chosen[target], chosen[index]);
    }

    public static Dictionary<string, string> Environment(Settings settings, string game, IReadOnlyList<TexturePack> installed) {
        var environment = new Dictionary<string, string>();
        if (!settings.TexturePacksEnabled) return environment;
        var enabled = Enabled(settings, game, installed);
        if (enabled.Count == 0) return environment;
        environment["REO_TEXTURE_PACKS"] = string.Join("\n", enabled.Select(p => Path.GetFullPath(p.Path)));
        environment["REO_TEXTURE_PACK_SERIAL"] = Serial(game);
        return environment;
    }

    public static TexturePack Inspect(string path, bool removable = true) {
        bool archive = File.Exists(path);
        long size = 0, ticks = 0;
        try {
            if (archive) { var info = new FileInfo(path); size = info.Length; ticks = info.LastWriteTimeUtc.Ticks; }
            else ticks = Directory.GetLastWriteTimeUtc(path).Ticks;
        } catch (Exception failure) when (failure is IOException or UnauthorizedAccessException) { }
        lock (Gate)
            if (Cache.TryGetValue(path, out var cached) && cached.Size == size && cached.Ticks == ticks && cached.Pack.Removable == removable)
                return cached.Pack;
        var counts = new Dictionary<string, int>(StringComparer.Ordinal);
        string error = "";
        long contents = size;
        try {
            if (archive) {
                using var zip = ZipFile.OpenRead(path);
                foreach (var entry in zip.Entries) Count(counts, entry.FullName);
            } else {
                contents = 0;
                foreach (string file in Directory.EnumerateFiles(path, "*.png", SearchOption.AllDirectories)) {
                    Count(counts, Path.GetRelativePath(path, file).Replace('\\', '/'));
                    try { contents += new FileInfo(file).Length; } catch (IOException) { }
                }
            }
            if (counts.Count == 0) error = "No replacement textures found. Packs use the PCSX2 layout: SERIAL/replacements/*.png.";
        } catch (Exception failure) when (failure is IOException or InvalidDataException or UnauthorizedAccessException or NotSupportedException) {
            error = "Could not read this pack: " + failure.Message;
        }
        var pack = new TexturePack(Path.GetFileName(path), path, archive, contents, removable, counts, error);
        lock (Gate) Cache[path] = (size, ticks, pack);
        return pack;
    }

    // Count a PNG whose file name is a PCSX2 hash name, under its serial folder ("" if none).
    static void Count(Dictionary<string, int> counts, string entry) {
        if (!entry.EndsWith(".png", StringComparison.OrdinalIgnoreCase) || entry.EndsWith('/')) return;
        string file = entry[(entry.LastIndexOf('/') + 1)..];
        if (!NamePattern.IsMatch(file)) return;
        string first = entry.Contains('/') ? entry[..entry.IndexOf('/')] : "";
        string serial = SerialPattern.IsMatch(first) ? first : "";
        counts[serial] = counts.GetValueOrDefault(serial) + 1;
    }

    // Copy a .zip or a folder into the storage folder. Returns the installed pack.
    public static async Task<TexturePack> Import(string source, IProgress<double>? progress, CancellationToken cancel) {
        source = Path.TrimEndingDirectorySeparator(Path.GetFullPath(source));
        bool archive = File.Exists(source);
        if (!archive && !Directory.Exists(source)) throw new IOException("The texture pack was not found.");
        if (archive && !source.EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
            throw new IOException("Choose a .zip texture pack or its folder.");
        var probe = Inspect(source, false);
        if (probe.Error.Length > 0) throw new IOException(probe.Error);
        Directory.CreateDirectory(Folder);
        string name = Path.GetFileName(source);
        string target = Path.Combine(Folder, name);
        if (Path.GetFullPath(target).Equals(source, StringComparison.OrdinalIgnoreCase)) return Inspect(target);
        if (File.Exists(target) || Directory.Exists(target))
            throw new IOException("A texture pack named " + name + " is already installed. Remove it first or rename the new one.");
        string partial = target + ".partial";
        try {
            if (archive) {
                await using (var input = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20, true))
                await using (var output = new FileStream(partial, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20, true)) {
                    var buffer = new byte[1 << 20];
                    long copied = 0, total = Math.Max(1, input.Length);
                    int read;
                    while ((read = await input.ReadAsync(buffer, cancel)) > 0) {
                        await output.WriteAsync(buffer.AsMemory(0, read), cancel);
                        copied += read;
                        progress?.Report((double)copied / total);
                    }
                }
                File.Move(partial, target);
            } else {
                var files = Directory.EnumerateFiles(source, "*", SearchOption.AllDirectories).ToList();
                for (int i = 0; i < files.Count; i++) {
                    cancel.ThrowIfCancellationRequested();
                    string destination = Path.Combine(partial, Path.GetRelativePath(source, files[i]));
                    Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
                    await using (var input = File.OpenRead(files[i]))
                    await using (var output = File.Create(destination))
                        await input.CopyToAsync(output, cancel);
                    progress?.Report((i + 1.0) / Math.Max(1, files.Count));
                }
                Directory.Move(partial, target);
            }
        } catch {
            try {
                if (File.Exists(partial)) File.Delete(partial);
                else if (Directory.Exists(partial)) Directory.Delete(partial, true);
            } catch (Exception cleanup) when (cleanup is IOException or UnauthorizedAccessException) { }
            throw;
        }
        return Inspect(target);
    }

    // Send an installed pack to the recycle bin. Only packs in the storage folder can be removed.
    public static void Remove(Settings settings, TexturePack pack) {
        string folder = Path.GetFullPath(Folder);
        string path = Path.GetFullPath(pack.Path);
        if (!pack.Removable || !string.Equals(Path.GetDirectoryName(path), folder, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Only packs in the launcher's texture-packs folder can be removed here.");
        bool file = File.Exists(path);
        if (!file && !Directory.Exists(path)) throw new IOException("The texture pack was already removed.");
        if ((file ? File.GetAttributes(path) : new DirectoryInfo(path).Attributes).HasFlag(FileAttributes.ReparsePoint))
            throw new IOException("Cannot remove a texture pack through a symbolic link.");
        if (file)
            Microsoft.VisualBasic.FileIO.FileSystem.DeleteFile(path,
                Microsoft.VisualBasic.FileIO.UIOption.OnlyErrorDialogs,
                Microsoft.VisualBasic.FileIO.RecycleOption.SendToRecycleBin,
                Microsoft.VisualBasic.FileIO.UICancelOption.ThrowException);
        else
            Microsoft.VisualBasic.FileIO.FileSystem.DeleteDirectory(path,
                Microsoft.VisualBasic.FileIO.UIOption.OnlyErrorDialogs,
                Microsoft.VisualBasic.FileIO.RecycleOption.SendToRecycleBin,
                Microsoft.VisualBasic.FileIO.UICancelOption.ThrowException);
        if (settings.EnabledTexturePacks != null)
            foreach (var list in settings.EnabledTexturePacks.Values)
                list?.RemoveAll(name => name.Equals(pack.Name, StringComparison.OrdinalIgnoreCase));
        lock (Gate) Cache.Remove(pack.Path);
    }

    public static string SizeText(long bytes) => bytes switch {
        >= 1L << 30 => $"{bytes / (double)(1L << 30):0.0} GB",
        >= 1L << 20 => $"{bytes / (double)(1L << 20):0} MB",
        _ => $"{Math.Max(1, bytes / 1024)} KB"
    };
}
