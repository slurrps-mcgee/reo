using System.IO;
using System.Security.Cryptography;
using System.Text;

namespace Outbreak.Launcher;

internal static class GameImageCache {
    public record Input(string Source, string Destination);
    public record Result(string Image, string Sha256);
    static string Hash(string file) {
        using var stream = File.OpenRead(file);
        if (stream.Length >= 1024 * 1024) {
            using var buffered = new BufferedStream(stream, 1024 * 1024);
            return Convert.ToHexString(SHA256.HashData(buffered)).ToLowerInvariant();
        }
        return Convert.ToHexString(SHA256.HashData(stream)).ToLowerInvariant();
    }
    public static Result Prepare(string home, IEnumerable<Input> files, CancellationToken cancel) {
        var inputs = files.Select(file => (File: file, Hash: Hash(file.Source)))
                         .OrderBy(file => file.File.Destination, StringComparer.OrdinalIgnoreCase)
                         .ToArray();
        if (inputs.Select(file => file.File.Destination)
                .Distinct(StringComparer.OrdinalIgnoreCase)
                .Count() != inputs.Length)
            throw new IOException("Duplicate game runtime files.");
        string identity =
            Convert
                .ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(string.Join(
                    "\n", inputs.Select(file => file.File.Destination + ":" + file.Hash)))))
                .ToLowerInvariant();
        string directory = BuildPathLinks.Inside(home, identity);
        Directory.CreateDirectory(directory);
        foreach (var input in inputs) {
            cancel.ThrowIfCancellationRequested();
            string target = BuildPathLinks.Inside(directory, input.File.Destination);
            if (File.Exists(target)) {
                if (Hash(target) != input.Hash)
                    throw new IOException("A cached game runtime file failed verification.");
                continue;
            }
            Directory.CreateDirectory(Path.GetDirectoryName(target)!);
            string temporary = target + "." + Guid.NewGuid().ToString("N") + ".tmp";
            try {
                File.Copy(input.File.Source, temporary, false);
                if (Hash(temporary) != input.Hash)
                    throw new IOException("The selected game build changed while copying.");
                try {
                    File.Move(temporary, target, false);
                } catch (IOException) when (File.Exists(target) && Hash(target) == input.Hash) {
                }
            } finally {
                if (File.Exists(temporary))
                    File.Delete(temporary);
            }
        }
        var image = inputs.Single(file => file.File.Destination == "reo_launcher_game.exe");
        Directory.SetLastWriteTimeUtc(directory, DateTime.UtcNow);
        Prune(home, directory);
        return new(Path.Combine(directory, image.File.Destination), image.Hash);
    }
    // Game copies kept: the one being started and the two used before it. Each rebuild or update
    // used to leave another copy behind; a copy whose game is still running is never removed.
    internal const int KeptImages = 3;
    static void Prune(string home, string current) {
        current = Path.GetFullPath(current);
        foreach (var old in new DirectoryInfo(home).EnumerateDirectories()
                     .Where(d => d.LinkTarget == null && Identity(d.Name) &&
                                 !string.Equals(Path.GetFullPath(d.FullName), current, StringComparison.OrdinalIgnoreCase))
                     .OrderByDescending(d => d.LastWriteTimeUtc).Skip(KeptImages - 1)) {
            if (Running(old)) continue;
            try { old.Delete(true); } catch (IOException) { } catch (UnauthorizedAccessException) { }
        }
    }
    static bool Identity(string name) => name.Length == 64 && name.All(char.IsAsciiHexDigitLower);
    // Windows refuses exclusive access to the executable of a running game.
    static bool Running(DirectoryInfo folder) {
        string image = Path.Combine(folder.FullName, "reo_launcher_game.exe");
        if (!File.Exists(image)) return false;
        try { using var probe = new FileStream(image, FileMode.Open, FileAccess.ReadWrite, FileShare.None); return false; }
        catch (IOException) { return true; } catch (UnauthorizedAccessException) { return true; }
    }
}
