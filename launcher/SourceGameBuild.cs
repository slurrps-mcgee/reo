using System.ComponentModel;
using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Outbreak.Launcher;

// Linux and Windows compile the native game from the player's ISO with
// tools/<linux|windows>/build.py. A Linux source checkout builds in place. A release package
// carries the game source beside the launcher (game-source.zip, or build-inputs.zip on
// Windows); it is unpacked into the data folder and built there. Windows builds this way
// only from such a package: Windows checkouts keep their Visual Studio build. The script writes build-<os>/native-build.json, which
// PlatformPaths.NativeRecord reads.
public static partial class SourceGameBuild {
    public const string SourceArchive = "game-source.zip";
    static string Os => OperatingSystem.IsWindows() ? "windows" : "linux";
    public static string BuildFolder => "build-" + Os;
    public static string Script(string root) => Path.Combine(root, "tools", Os, "build.py");
    public static string LogPath(string root) => Path.Combine(SourceRoot(root), BuildFolder, "launcher-build.log");
    // Windows will not start a program, or run one in a folder, whose path passes 259
    // characters, even where the build reaches deeper files through extended paths. The
    // Windows build runs below data/src/<hash>/build-windows, so the data folder stays short.
    public const int MaxDataFolderLength = 150;
    public static string? DataFolderProblem(string dataFolder) {
        int length = Path.TrimEndingDirectorySeparator(Path.GetFullPath(dataFolder)).Length;
        return length <= MaxDataFolderLength ? null :
            $"This folder is too deep for Windows to build the game (the data folder path is {length} characters; " +
            $"at most {MaxDataFolderLength}). Move the launcher folder somewhere shorter, such as D:\\Outbreak, " +
            "or choose a shorter storage folder in Game files.";
    }
    static bool Checkout(string root) => OperatingSystem.IsLinux() && File.Exists(Script(root));
    static string Archive(string root) => Path.Combine(root, AppLayout.GameSourceArchive(root) ?? SourceArchive);
    static bool Package(string root) => AppLayout.GameSourceArchive(root) != null && File.Exists(Archive(root));
    // A release package that compiles its games from source (not a checkout).
    public static bool IsPackage(string root) => Package(root);

    // Only File #1 has a source build script so far.
    public static bool Available(string root, string game) =>
        (OperatingSystem.IsLinux() || OperatingSystem.IsWindows()) && game == "file1" &&
        (Checkout(root) || Package(root));

    // Where the build runs: the checkout itself, or the unpacked game source of a package.
    // Windows keeps the folder name short: the build nests deeply below it.
    public static string SourceRoot(string root, string? home = null) {
        if (Checkout(root) || !Package(root)) return root;
        return OperatingSystem.IsWindows() ? Path.Combine(home ?? DataHome(root), "src", ArchiveId(root)[..8])
                                           : Path.Combine(home ?? DataHome(root), "game-source", ArchiveId(root));
    }

    static string DataHome(string root) {
        try { return Storage.Home; }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) {
            return PlatformPaths.DataHome(root);
        }
    }

    // release.json or distribution.json names the archive's SHA-256; without it, hash the archive
    // (cached by size and time).
    static (string Path, long Length, DateTime Written, string Sha)? hashed;
    static string ArchiveSha(string root) {
        string archive = Archive(root);
        try {
            using var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(root,
                AppLayout.Packaged(root) ? "distribution.json" : "release.json")));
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
            throw new IOException(Path.GetFileName(archive) + " does not match this release. Extract the release zip again.");
        string parent = Path.GetDirectoryName(source)!;
        Directory.CreateDirectory(parent);
        string staging = Path.Combine(parent, ".unpack-" + Guid.NewGuid().ToString("N"));
        try {
            ZipFile.ExtractToDirectory(archive, staging);  // refuses entries outside the folder
            if (!File.Exists(Script(staging)))
                throw new IOException($"{Path.GetFileName(archive)} has no tools/{Os}/build.py.");
            StampUnpacked(staging);
            File.WriteAllText(Path.Combine(staging, ".reo-source-complete"), expected + "\n");
            if (Directory.Exists(source)) Directory.Delete(source, true);
            Directory.Move(staging, source);
        } finally {
            if (Directory.Exists(staging)) Directory.Delete(staging, true);
        }
        return source;
    }

    // ZIP times carry no time zone, so a package's file times can lie in the future here
    // (a zip written in UTC, unpacked west of UTC). Ninja then never finds the build up to
    // date ("manifest 'build.ninja' still dirty"). Unpacked files take the unpack time.
    internal static void StampUnpacked(string folder) {
        var now = DateTime.UtcNow;
        foreach (string file in Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories))
            File.SetLastWriteTimeUtc(file, now);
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

    // The disc the launcher imported, as the build reads it (its data folder): null when there is
    // none to give (a game PAK).
    public static string? ImportedData(ImportedDisc imported) =>
        File.Exists(imported.Elf) ? Path.GetDirectoryName(Path.GetFullPath(imported.Elf)) : null;

    // The build script's arguments. A release package builds from the launcher's own disc copy
    // (disc, passed as --disc) instead of importing a second 4 GB copy into its build folder. A
    // checkout keeps its own copy (build.py disc_imports), shared by its worktrees and runtime checks.
    public static List<string> Arguments(string root, string source, string iso, string? disc) {
        var args = new List<string> { "-u", Script(source), "--iso", iso };
        if (disc != null && Package(root)) args.AddRange(["--disc", disc]);
        return args;
    }

    public static async Task<string> Build(string root, string iso, IProgress<ImportProgress>? progress = null,
                                           CancellationToken cancel = default, string? disc = null) {
        if (!Available(root, "file1")) throw new IOException("This installation has no game build script.");
        progress?.Report(new(0, 0, "Unpacking the game source", "Preparing game"));
        string source = await Task.Run(() => PrepareSource(root), cancel);
        string python = OperatingSystem.IsWindows()
            ? await PortablePython.Ensure(DataHome(root), progress, cancel)
            : new[] { "/usr/bin/python3", "/usr/local/bin/python3" }.FirstOrDefault(File.Exists) ?? "python3";
        var start = new ProcessStartInfo(python) {
            UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = source,
            RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (string arg in Arguments(root, source, iso, disc)) start.ArgumentList.Add(arg);
        if (OperatingSystem.IsWindows())  // the portable Python must not pick up another installation's
            foreach (string key in new[] { "PYTHONHOME", "PYTHONPATH", "PYTHONSTARTUP" }) start.Environment.Remove(key);
        Directory.CreateDirectory(Path.GetDirectoryName(LogPath(root))!);
        progress?.Report(new(0, 0, "Starting the game build", "Preparing game"));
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
        using var process = Process.Start(start) ?? throw new IOException("Could not start Python for the game build.");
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
            throw new IOException($"Game build failed: {reason.Trim()} (log: {LogPath(root)})");
        }
        var record = PlatformPaths.NativeRecord(root) ?? throw new IOException("The game build finished without native-build.json.");
        string exe = record.GetValueOrDefault("executable") ?? "";
        if (!File.Exists(exe)) throw new IOException("The game build finished without a game executable.");
        if (source != root) RemoveOlderSources(source);
        return exe;
    }

    // Each release unpacks and builds its own copy of the game source (about 1.5 GB once built; the
    // disc is the launcher's copy, and releases before alpha.3 added one of their own). Once the new build works, the copies left by older releases are removed;
    // one that cannot be removed yet (its game still running on Windows) goes after the next build.
    internal static void RemoveOlderSources(string source) {
        source = Path.GetFullPath(source);
        string? parent = Path.GetDirectoryName(source);
        if (parent == null || !Directory.Exists(parent)) return;
        string current = Path.GetFileName(source);
        foreach (var old in new DirectoryInfo(parent).EnumerateDirectories()) {
            if (old.LinkTarget != null || old.Name == current || old.Name.Length != current.Length ||
                !old.Name.All(char.IsAsciiHexDigitLower)) continue;
            try { old.Delete(true); } catch (IOException) { } catch (UnauthorizedAccessException) { }
        }
    }
}

// Windows players have no Python: the official embeddable Python (the pinned
// copy) is downloaded once, hash-checked, and unpacked into the data folder.
internal static class PortablePython {
    const string Name = "python-3.12.10-embed-amd64";
    const string Url = "https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip";
    const string Sha256 = "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3";
    const long Bytes = 11133606;

    internal static async Task<string> Ensure(string home, IProgress<ImportProgress>? progress,
                                              CancellationToken cancel) {
        string tools = Path.Combine(home, "tools"), folder = Path.Combine(tools, Name);
        string python = Path.Combine(folder, "python.exe"), complete = Path.Combine(folder, ".complete");
        if (File.Exists(complete) && File.Exists(python)) return python;
        Directory.CreateDirectory(tools);
        string zip = Path.Combine(tools, Name + ".zip.part"), staging = Path.Combine(tools, "unpack-" + Guid.NewGuid().ToString("N"));
        progress?.Report(new(0, 0, "Downloading Python for the build", "Preparing game"));
        try {
            using var client = new HttpClient { Timeout = Timeout.InfiniteTimeSpan };
            client.DefaultRequestHeaders.UserAgent.ParseAdd("Outbreak-Launcher/" + Updates.DefaultVersion);
            await CompilerDownload.Run(client, new Uri(Url), zip, Bytes, Sha256,
                                       CompilerDownloadOptions.FromEnvironment(), progress, cancel);
            ZipFile.ExtractToDirectory(zip, staging);
            // The ._pth file would put Python in isolated mode, where a build script cannot import
            // the modules beside it; without it Python finds its standard library zip by itself.
            foreach (string pth in Directory.GetFiles(staging, "*._pth")) File.Delete(pth);
            File.WriteAllText(Path.Combine(staging, ".complete"), Sha256 + "\n");
            if (Directory.Exists(folder)) Directory.Delete(folder, true);
            Directory.Move(staging, folder);
        } finally {
            if (Directory.Exists(staging)) Directory.Delete(staging, true);
            if (File.Exists(zip)) File.Delete(zip);
        }
        return python;
    }
}
