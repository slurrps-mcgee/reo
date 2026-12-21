using Outbreak.Launcher;
using System.Text.Json;

static class PlatformServicesTests {
    internal static async Task Run(Action<bool, string> check) {
        string root = Path.Combine(Path.GetTempPath(), "reo-media-lookup-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try {
            check(BackgroundVideoTool.Cached(root) == null && !Directory.Exists(Path.Combine(root, "media-tools")),
                  "Converter availability probe does not download or create a cache");
            string cache = BackgroundVideoTool.Folder(root);
            Directory.CreateDirectory(cache);
            string exe = Path.Combine(cache, "ffmpeg.exe");
            File.WriteAllText(exe, "partial or tampered converter");
            check(BackgroundVideoTool.Cached(root) == null,
                  "An unverified cached Windows converter is never accepted");
            check(File.ReadAllText(exe) == "partial or tampered converter",
                  "An availability probe does not replace a corrupt cache or start a download");

            string tools = Path.Combine(root, "tools");
            Directory.CreateDirectory(tools);
            string bundled = Path.Combine(tools, OperatingSystem.IsWindows() ? "ffmpeg.exe" : "ffmpeg");
            File.WriteAllText(bundled, "package fixture; never executed");
            check(PlatformServices.BundledFfmpeg(root) == bundled,
                  "Bundled converter lookup uses the target OS executable name");
            string explicitTool = Path.Combine(root, "custom converter");
            File.WriteAllText(explicitTool, "metadata fixture; never executed");
            File.WriteAllText(Path.Combine(root, "platform-services.json"),
                              JsonSerializer.Serialize(new { ffmpeg = "custom converter" }));
            check(PlatformServices.BundledFfmpeg(root) == explicitTool,
                  "Explicit package converter metadata retains priority");
            File.Delete(explicitTool);
            check(PlatformServices.BundledFfmpeg(root) == bundled,
                  "Missing metadata target falls back to the platform's bundled converter");
            using var canceled = new CancellationTokenSource();
            canceled.Cancel();
            bool stopped = false;
            try { await PlatformServices.PrepareFfmpeg(canceled.Token); }
            catch (OperationCanceledException) { stopped = true; }
            check(stopped, "Closing a video cancels converter preparation before any lookup or download");

            // The freedesktop Trash fallback is only used on Linux (Windows has the Recycle Bin,
            // macOS its own Trash call), and its restore record holds a POSIX path.
            if (!OperatingSystem.IsWindows()) {
                string trash = Path.Combine(root, "Trash"), items = Path.Combine(root, "items");
                Directory.CreateDirectory(Path.Combine(items, "pack folder"));
                File.WriteAllText(Path.Combine(items, "pack folder", "a.png"), "x");
                File.WriteAllText(Path.Combine(items, "pack.zip"), "zip");
                string movedFolder = PlatformServices.TrashFreedesktop(Path.Combine(items, "pack folder"), trash);
                string movedFile = PlatformServices.TrashFreedesktop(Path.Combine(items, "pack.zip"), trash);
                check(!Directory.Exists(Path.Combine(items, "pack folder")) && File.Exists(Path.Combine(movedFolder, "a.png")),
                      "Trash fallback moves a folder with its contents into Trash/files");
                check(!File.Exists(Path.Combine(items, "pack.zip")) && File.ReadAllText(movedFile) == "zip",
                      "Trash fallback moves a file into Trash/files");
                string info = File.ReadAllText(Path.Combine(trash, "info", "pack folder.trashinfo"));
                check(info.StartsWith("[Trash Info]\n") && info.Contains("Path=" + Path.GetFullPath(items).Replace(" ", "%20") + "/pack%20folder\n") &&
                      info.Contains("DeletionDate="),
                      "Trash fallback records the original path, percent-encoded, so the desktop can restore it");
                File.WriteAllText(Path.Combine(items, "pack.zip"), "second");
                string second = PlatformServices.TrashFreedesktop(Path.Combine(items, "pack.zip"), trash);
                check(Path.GetFileName(second) == "pack.zip.2" && File.ReadAllText(second) == "second" && File.ReadAllText(movedFile) == "zip",
                      "Trashing a second item with the same name keeps both");
                bool missing = false;
                try { PlatformServices.TrashFreedesktop(Path.Combine(items, "pack.zip"), trash); }
                catch (IOException) { missing = true; }
                check(missing, "Trashing an item that is already gone reports an IOException");
                var mounts = new[] { "/", "/home", "/mnt/games/" };
                check(PlatformServices.TrashLocation("/home/u/packs/Pack", "/home/u/.local/share", mounts, () => 1000) ==
                          ("/home/u/.local/share/Trash", "/home/u/packs/Pack"),
                      "An item on the home trash's filesystem goes to the home trash with its full path");
                check(PlatformServices.TrashLocation("/mnt/games/reo/texture-packs/Pack", "/home/u/.local/share", mounts, () => 1000) ==
                          ("/mnt/games/.Trash-1000", "reo/texture-packs/Pack"),
                      "An item on another filesystem goes to that mount's .Trash-uid with a relative path");
                check(PlatformServices.TrashLocation("/mnt/gamesx/Pack", "/home/u/.local/share", mounts, () => 1000).Root == "/.Trash-1000",
                      "A mount point only matches whole path components");
            }
        } finally { Directory.Delete(root, true); }
    }
}
