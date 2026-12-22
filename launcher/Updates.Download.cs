using System.Diagnostics;
using System.IO;
using System.Net.Http;
using System.Text.Json;

namespace Outbreak.Launcher;
public static partial class Updates {
    static async Task<string> ExpectedHash(HttpClient client, LauncherRelease release,
                                           CancellationToken cancel) {
        if (release.Package.Digest?.StartsWith("sha256:", StringComparison.OrdinalIgnoreCase) ==
                true &&
            Hash(release.Package.Digest[7..]))
            return release.Package.Digest[7..].ToLowerInvariant();
        var checksum = release.Checksum ?? throw new IOException("Release checksum missing.");
        if (checksum.Size <= 0 || checksum.Size > 4096)
            throw new IOException("Invalid checksum asset size.");
        using var response =
            await client.GetAsync(checksum.Url, HttpCompletionOption.ResponseHeadersRead, cancel)
                .ConfigureAwait(false);
        response.EnsureSuccessStatusCode();
        using var stream = await response.Content.ReadAsStreamAsync(cancel).ConfigureAwait(false);
        var bytes = new byte[4097];
        int size = 0, count;
        while (size < bytes.Length &&
               (count =
                    await stream.ReadAsync(bytes.AsMemory(size), cancel).ConfigureAwait(false)) > 0)
            size += count;
        string text = System.Text.Encoding.UTF8.GetString(bytes, 0, size).Trim();
        var parts = text.Split((char[]?)null, StringSplitOptions.RemoveEmptyEntries);
        if (size > 4096 || parts.Length != 2 || !Hash(parts[0]) ||
            parts[1].TrimStart('*') != release.Package.Name)
            throw new IOException("Release checksum file does not match its package.");
        return parts[0].ToLowerInvariant();
    }
    public static async Task<string> Download(HttpClient client, LauncherRelease release,
                                              string work, IProgress<UpdateProgress>? progress,
                                              CancellationToken cancel) {
        if (!DownloadUrl(release.Package.Url) ||
            (release.Checksum != null && !DownloadUrl(release.Checksum.Url)))
            throw new IOException(
                "Update downloads must come from this project's GitHub releases.");
        Directory.CreateDirectory(work);
        string zip = Path.Combine(work, "download.zip");
        string expected = await ExpectedHash(client, release, cancel).ConfigureAwait(false);
        using var response =
            await client
                .GetAsync(release.Package.Url, HttpCompletionOption.ResponseHeadersRead, cancel)
                .ConfigureAwait(false);
        response.EnsureSuccessStatusCode();
        if (response.Content.Headers.ContentLength is long length && length != release.Package.Size)
            throw new IOException("Release download size changed.");
        var input = await response.Content.ReadAsStreamAsync(cancel).ConfigureAwait(false);
        var output =
            new FileStream(zip, FileMode.CreateNew, FileAccess.Write, FileShare.None, 65536, true);
        await using (input.ConfigureAwait(false)) await using (output.ConfigureAwait(false)) {
            var bytes = new byte[65536];
            long received = 0;
            int count;
            long lastReport = Stopwatch.GetTimestamp();
            while ((count = await input.ReadAsync(bytes, cancel).ConfigureAwait(false)) != 0) {
                received += count;
                if (received > release.Package.Size)
                    throw new IOException("Release download exceeds its advertised size.");
                await output.WriteAsync(bytes.AsMemory(0, count), cancel).ConfigureAwait(false);
                if (Stopwatch.GetElapsedTime(lastReport).TotalMilliseconds >= 150 ||
                    received == release.Package.Size) {
                    progress?.Report(new("Downloading", received * 100.0 / release.Package.Size));
                    lastReport = Stopwatch.GetTimestamp();
                }
            }
            if (received != release.Package.Size)
                throw new IOException("The update download was interrupted.");
        }
        progress?.Report(new("Verifying", 100));
        if (!Sha(zip).Equals(expected, StringComparison.OrdinalIgnoreCase))
            throw new IOException("The update download failed SHA-256 verification.");
        return zip;
    }
    public static void CheckWritable(string target) {
        if (!Updatable(target))
            throw new IOException(
                "Automatic installation is available in packaged releases, not source checkouts.");
        string probe = SafePath(target, ".reo-write-" + Guid.NewGuid().ToString("N"));
        using (var file = new FileStream(probe, FileMode.CreateNew, FileAccess.Write,
                                         FileShare.None)) file.WriteByte(0);
        File.Delete(probe);
    }
    public static async Task<UpdatePlan> Prepare(HttpClient client, LauncherRelease release,
                                                 string target, IProgress<UpdateProgress>? progress,
                                                 CancellationToken cancel) {
        CheckWritable(target);
        string work = Path.Combine(Home, Guid.NewGuid().ToString("N"));
        string zip = await Download(client, release, work, progress, cancel).ConfigureAwait(false);
        string stage = Path.Combine(work, "new");
        await Task
            .Run(
                () => {
                    progress?.Report(new("Unpacking", 100));
                    Extract(zip, stage, cancel);
                    Validate(stage, release.Version, cancel, release.Tag);
                },
                cancel)
            .ConfigureAwait(false);
        using var parent = Process.GetCurrentProcess();
        return new(work, stage, Path.GetFullPath(target), release.Tag, parent.Id,
                   parent.StartTime.ToUniversalTime().Ticks);
    }
    // Linux replaces the files of a running program safely (the old ones stay open until the
    // process exits), so the launcher installs the update itself, then restarts. Each file is
    // replaced atomically; on failure the backup is restored and the launcher keeps running.
    public static string InstallInPlace(UpdatePlan plan, CancellationToken cancel = default) {
        if (OperatingSystem.IsWindows())
            throw new IOException("Windows installs updates through the update helper.");
        cancel.ThrowIfCancellationRequested();
        if (File.Exists(Path.Combine(plan.Target, "CMakeLists.txt")) || !Updatable(plan.Target) ||
            plan.Target.StartsWith(Path.GetFullPath(plan.Work), StringComparison.Ordinal))
            throw new IOException("The updater cannot replace a source checkout or staging directory.");
        if (CompareReleaseTags(plan.Version, InstalledReleaseTag(plan.Target)) <= 0)
            throw new IOException("Update would not install a newer version.");
        using (new FileStream(SafePath(plan.Target, ".reo-update.lock"), FileMode.OpenOrCreate,
                              FileAccess.ReadWrite, FileShare.None))
            UpdateWorker.InstallFiles(plan.Source, plan.Target, Path.Combine(plan.Work, "backup"),
                                      ReleaseVersion(plan.Version));
        File.Delete(Path.Combine(plan.Target, ".reo-update.lock"));
        string receipt = Path.Combine(plan.Work, "result.json");
        File.WriteAllText(receipt, JsonSerializer.Serialize(
            new { success = true, version = plan.Version, backup = Path.Combine(plan.Work, "backup"),
                  target = plan.Target, utc = DateTime.UtcNow }, Json));
        return receipt;
    }
    // The updated launcher, started to wait until this one has exited.
    public static void Restart(UpdatePlan plan, string receipt) {
        var start = new ProcessStartInfo(Path.Combine(plan.Target, "Outbreak.Launcher")) {
            UseShellExecute = false, WorkingDirectory = plan.Target
        };
        foreach (string arg in new[] { "--wait-for-launcher-exit", plan.ParentPid.ToString(),
                                       plan.ParentStarted.ToString(), "--update-complete", receipt,
                                       "--data-home", Settings.Home })
            start.ArgumentList.Add(arg);
        using var process = Process.Start(start) ??
                            throw new IOException("The updated launcher could not start. Open it again.");
    }
    public static bool InstallationBusy(string target) {
        string path = Path.Combine(target, ".reo-update.lock");
        if (!File.Exists(path))
            return false;
        try {
            using var file =
                new FileStream(path, FileMode.Open, FileAccess.ReadWrite, FileShare.None);
            return false;
        } catch (IOException) {
            return true;
        }
    }
    public static async Task StartWorker(UpdatePlan plan, CancellationToken cancel) {
        string helper = Path.Combine(plan.Work, "helper");
        await Task
            .Run(
                () => {
                    Directory.CreateDirectory(helper);
                    foreach (var file in Inventory(plan.Target)
                                 .Where(f => !f.Path.StartsWith(
                                            "games/", StringComparison.OrdinalIgnoreCase))) {
                        cancel.ThrowIfCancellationRequested();
                        string source = SafePath(plan.Target, file.Path),
                               target = SafePath(helper, file.Path);
                        Directory.CreateDirectory(Path.GetDirectoryName(target)!);
                        File.Copy(source, target);
                    }
                    File.Copy(Path.Combine(plan.Target, "package-manifest.json"),
                              Path.Combine(helper, "package-manifest.json"));
                },
                cancel)
            .ConfigureAwait(false);
        string planFile = Path.Combine(plan.Work, "plan.json");
        File.WriteAllText(planFile, JsonSerializer.Serialize(plan, Json));
        var start = new ProcessStartInfo(Path.Combine(helper, "Outbreak.Launcher.exe")) {
            UseShellExecute = false, CreateNoWindow = true, WorkingDirectory = helper
        };
        start.ArgumentList.Add("--apply-update");
        Storage.ProcessEnvironment(start);
        start.ArgumentList.Add(planFile);
        // The helper lives beneath Home/updates, so its own default data
        // directory cannot identify the parent launcher's selected storage.
        start.Environment["REO_UPDATE_DATA_HOME"] = Settings.Home;
        using var process =
            Process.Start(start) ?? throw new IOException("Could not start the update installer.");
        for (int i = 0; i < 600; i++) {
            cancel.ThrowIfCancellationRequested();
            if (File.Exists(Path.Combine(plan.Work, "ready.json")))
                return;
            if (process.HasExited)
                throw new IOException("The update installer could not start. See " + plan.Work);
            await Task.Delay(100, cancel).ConfigureAwait(false);
        }
        throw new IOException(
            "The update installer did not become ready. The launcher has been kept open.");
    }
}
