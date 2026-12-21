using System.ComponentModel;
using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Outbreak.Launcher;

// Linux compiles the native game from the player's ISO with tools/linux/build.py (Windows
// packages use LocalGameBuild and a sealed build kit instead). A source checkout builds in
// place. A Linux release package carries the game source as game-source.zip beside the
// launcher; it is unpacked into the data folder (game-source/<hash>) and built there.
// The script writes build-linux/native-build.json, which PlatformPaths.NativeRecord reads.
public static partial class LinuxGameBuild {
    public const string SourceArchive = "game-source.zip";
    public static string Script(string root) => Path.Combine(root, "tools", "linux", "build.py");
    public static string LogPath(string root) => Path.Combine(SourceRoot(root), "build-linux", "launcher-build.log");
    static bool Checkout(string root) => File.Exists(Script(root));
    static string Archive(string root) => Path.Combine(root, SourceArchive);

    // Only File #1 has a Linux build script so far.
    public static bool Available(string root, string game) =>
        OperatingSystem.IsLinux() && game == "file1" && (Checkout(root) || File.Exists(Archive(root)));

    // Where the build runs: the checkout itself, or the unpacked game source of a package.
    public static string SourceRoot(string root, string? home = null) {
        if (Checkout(root) || !File.Exists(Archive(root))) return root;
        return Path.Combine(home ?? DataHome(root), "game-source", ArchiveId(root));
    }

    static string DataHome(string root) {
        try { return Storage.Home; }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) {
            return PlatformPaths.DataHome(root);
        }
    }

    // release.json names the archive's SHA-256; without it, hash the archive (cached by size and time).
    static (string Path, long Length, DateTime Written, string Sha)? hashed;
    static string ArchiveSha(string root) {
        string archive = Archive(root);
        try {
            using var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(root, "release.json")));
            if (doc.RootElement.TryGetProperty("gameSourceSha256", out var value) &&
                value.GetString() is { Length: 64 } recorded)
                return recorded.ToLowerInvariant();
        } catch (Exception error) when (error is IOException or JsonException or UnauthorizedAccessException) {
        }
        var info = new FileInfo(archive);
        if (hashed is { } cached && cached.Path == archive && cached.Length == info.Length && cached.Written == info.LastWriteTimeUtc)
            return cached.Sha;
        string sha = FileSha(archive);
        hashed = (archive, info.Length, info.LastWriteTimeUtc, sha);
        return sha;
    }
    static string ArchiveId(string root) => ArchiveSha(root)[..16];
    static string FileSha(string path) {
        using var stream = File.OpenRead(path);
        return Convert.ToHexString(SHA256.HashData(stream)).ToLowerInvariant();
    }

    // Unpack game-source.zip once per archive; a partial unpack is never used.
    public static string PrepareSource(string root, string? home = null) {
        string source = SourceRoot(root, home);
        if (source == root) return root;
        string complete = Path.Combine(source, ".reo-source-complete");
        if (File.Exists(complete)) return source;
        string archive = Archive(root), expected = ArchiveSha(root);
        if (FileSha(archive) != expected)
            throw new IOException("game-source.zip does not match this release. Extract the release zip again.");
        string parent = Path.GetDirectoryName(source)!;
        Directory.CreateDirectory(parent);
        string staging = Path.Combine(parent, ".unpack-" + Guid.NewGuid().ToString("N"));
        try {
            ZipFile.ExtractToDirectory(archive, staging);  // refuses entries outside the folder
            if (!File.Exists(Script(staging)))
                throw new IOException("game-source.zip has no tools/linux/build.py.");
            File.WriteAllText(Path.Combine(staging, ".reo-source-complete"), expected + "\n");
            if (Directory.Exists(source)) Directory.Delete(source, true);
            Directory.Move(staging, source);
        } finally {
            if (Directory.Exists(staging)) Directory.Delete(staging, true);
        }
        return source;
    }

    [GeneratedRegex(@"^\[(\d+)/(\d+)\]\s+(.*)$")]
    private static partial Regex NinjaStep();

    // A script line as launcher progress: ninja "[n/m] ..." steps carry a count, "+ command" lines a stage.
    public static ImportProgress? Progress(string line) {
        var step = NinjaStep().Match(line);
        if (step.Success && long.TryParse(step.Groups[1].Value, out long done) &&
            long.TryParse(step.Groups[2].Value, out long total))
            return new(done, total, step.Groups[3].Value, "Compiling the game");
        if (!line.StartsWith("+ ")) return null;
        string stage = line.Contains("generate_catalogues") ? "Reading the game program"
            : line.Contains("vu_whole_aot") ? "Rebuilding vector programs"
            : line.Contains("parallel_gs_check") ? "Checking the graphics renderer"
            : line.Contains("cmake -S") ? "Configuring the build"
            : line.Contains("git ") ? "Preparing build dependencies"
            : "Building the game";
        string command = line[2..];
        return new(0, 0, command.Length > 160 ? command[..160] : command, stage);
    }

    public static async Task<string> Build(string root, string iso, IProgress<ImportProgress>? progress = null,
                                           CancellationToken cancel = default) {
        if (!Available(root, "file1")) throw new IOException("This installation has no Linux build script.");
        progress?.Report(new(0, 0, "Unpacking the game source", "Preparing game"));
        string source = await Task.Run(() => PrepareSource(root), cancel);
        string python = new[] { "/usr/bin/python3", "/usr/local/bin/python3" }.FirstOrDefault(File.Exists) ?? "python3";
        var start = new ProcessStartInfo(python) {
            UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = source,
            RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (string arg in new[] { "-u", Script(source), "--iso", iso }) start.ArgumentList.Add(arg);
        Directory.CreateDirectory(Path.GetDirectoryName(LogPath(root))!);
        progress?.Report(new(0, 0, "Starting the Linux build", "Preparing game"));
        using var log = new StreamWriter(LogPath(root), false) { AutoFlush = true };
        var recent = new Queue<string>();
        var gate = new object();
        // Output handlers run on threadpool threads and can still deliver a buffered line
        // after this method has left and disposed the log: drop those lines.
        bool closed = false;
        void Line(string? text) {
            if (text == null) return;
            lock (gate) {
                if (closed) return;
                log.WriteLine(text);
                recent.Enqueue(text);
                while (recent.Count > 40) recent.Dequeue();
            }
            if (Progress(text) is { } update) progress?.Report(update);
        }
        using var process = Process.Start(start) ?? throw new IOException("Could not start python3 for the Linux build.");
        try {
            process.OutputDataReceived += (_, e) => Line(e.Data);
            process.ErrorDataReceived += (_, e) => Line(e.Data);
            process.BeginOutputReadLine();
            process.BeginErrorReadLine();
            try { await process.WaitForExitAsync(cancel); }
            catch (OperationCanceledException) {
                try { process.Kill(true); }
                catch (Exception error) when (error is InvalidOperationException or Win32Exception or
                                                       NotSupportedException) { }
                // Let the readers drain what the build printed before it was stopped. A
                // process that escaped the kill can hold the pipes open, so do not wait long.
                try { process.WaitForExit(5000); } catch (InvalidOperationException) { }
                throw;
            }
            process.WaitForExit();
        } finally {
            lock (gate) closed = true;
        }
        if (process.ExitCode != 0) {
            string reason = recent.LastOrDefault(l => l.Contains("error:", StringComparison.OrdinalIgnoreCase) ||
                                                      l.Contains("Missing developer tools") || l.StartsWith("RuntimeError"))
                            ?? recent.LastOrDefault(l => l.Trim().Length > 0) ?? "unknown error";
            throw new IOException($"Linux build failed: {reason.Trim()} (log: {LogPath(root)})");
        }
        var record = PlatformPaths.NativeRecord(root) ?? throw new IOException("The Linux build finished without native-build.json.");
        string exe = record.GetValueOrDefault("executable") ?? "";
        if (!File.Exists(exe)) throw new IOException("The Linux build finished without a game executable.");
        return exe;
    }
}
