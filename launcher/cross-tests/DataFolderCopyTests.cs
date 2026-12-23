using System.Text.Json.Nodes;
using Outbreak.Launcher;

// Earlier versions kept Linux data in OutbreakRecomp, which the upstream port still uses. The first
// start copies it to OutbreakEnhanced once and leaves the original in place.
static class DataFolderCopyTests {
    internal static void Run(Action<bool, string> check) {
        check(PlatformPaths.DataFolderName == "OutbreakEnhanced" && PlatformPaths.LegacyDataFolderName == "OutbreakRecomp",
              "The data folder is OutbreakEnhanced; the old one is OutbreakRecomp.");
        if (!OperatingSystem.IsWindows() && PlatformPaths.RecompLauncherData == null)
            check(Path.GetFileName(PlatformPaths.DataHome("/install")) == "OutbreakEnhanced" &&
                  Path.GetFileName(PlatformPaths.LegacyDataHome()!) == "OutbreakRecomp" &&
                  Path.GetDirectoryName(PlatformPaths.DataHome("/install")) == Path.GetDirectoryName(PlatformPaths.LegacyDataHome()),
                  "The old and new data folders sit side by side.");
        if (OperatingSystem.IsWindows())
            check(PlatformPaths.LegacyDataHome() == null, "Windows keeps data beside the launcher and copies nothing.");

        string scratch = Path.Combine(Path.GetTempPath(), "reo-data-copy-" + Guid.NewGuid().ToString("N"));
        try {
            string legacy = Path.Combine(scratch, "OutbreakRecomp"), copied = Path.Combine(scratch, "OutbreakEnhanced");
            string install = Path.Combine(scratch, "install");
            string card = Path.Combine("memory-cards", "default", "file1", "data", "card.ps2");
            void Write(string folder, string relative, string text) {
                string file = Path.Combine(folder, relative);
                Directory.CreateDirectory(Path.GetDirectoryName(file)!);
                File.WriteAllText(file, text);
            }
            void Fixture() {
                Write(legacy, card, "save");
                Write(legacy, "settings.json", new JsonObject {
                    ["exe"] = Path.Combine(legacy, "game-source", "abc", "build", "game"),
                    ["memoryCards"] = Path.Combine(legacy, "memory-cards") }.ToJsonString());
                Write(legacy, Path.Combine("game-source", "abc", "build", "CMakeCache.txt"), "cache");
                Write(legacy, Path.Combine("temp", "scratch.tmp"), "temp");
                Write(legacy, Path.Combine("toolchains", "setup.json"), "{}");
            }
            void Copy(string source) =>
                Storage.CopyLegacyHome(source, copied, install, null, default).GetAwaiter().GetResult();

            check(Storage.LegacySource(legacy, copied) == null, "Nothing to copy without an old folder.");

            Fixture();
            check(Storage.LegacySource(legacy, copied) == Path.GetFullPath(legacy), "The old folder is copied.");
            Copy(legacy);
            check(File.ReadAllText(Path.Combine(copied, card)) == "save" && File.Exists(Path.Combine(copied, "settings.json")),
                  "Saves and settings are copied.");
            check(File.ReadAllText(Path.Combine(legacy, card)) == "save" &&
                  File.Exists(Path.Combine(legacy, "game-source", "abc", "build", "CMakeCache.txt")),
                  "The old folder keeps everything, so the upstream port still works.");
            check(!Directory.Exists(Path.Combine(copied, "game-source")) && !Directory.Exists(Path.Combine(copied, "temp")) &&
                  !Directory.Exists(Path.Combine(copied, "toolchains")),
                  "The compiled game, temporary files and toolchains are left out; the game is built again.");
            var settings = JsonNode.Parse(File.ReadAllText(Path.Combine(copied, "settings.json")))!;
            check((string?)settings["memoryCards"] == Path.Combine(copied, "memory-cards") &&
                  (string?)settings["exe"] == Path.Combine(copied, "game-source", "abc", "build", "game"),
                  "Paths saved in the copied settings point at the new folder.");
            check(File.ReadAllText(Path.Combine(legacy, "settings.json")).Contains("OutbreakRecomp"),
                  "The old settings are unchanged.");

            check(Storage.LegacySource(legacy, copied) == null, "It copies once: an existing OutbreakEnhanced folder is never merged into.");

            Directory.Delete(copied, true);
            bool refused = false;
            using (new FileStream(Path.Combine(legacy, ".storage.lock"), FileMode.OpenOrCreate,
                                  FileAccess.ReadWrite, FileShare.None))
                try { Copy(legacy); } catch (IOException) { refused = true; }
            check(refused && !Directory.Exists(copied), "A folder another launcher holds open is not copied, and nothing is created.");
            Copy(legacy);
            check(File.Exists(Path.Combine(copied, card)), "It copies once that launcher has closed.");

            Directory.Delete(copied, true);
            string chosen = Path.Combine(scratch, "chosen");
            Write(chosen, card, "chosen save");
            Write(legacy, "launcher-location.json", new JsonObject { ["format"] = 1, ["folder"] = chosen }.ToJsonString());
            check(Storage.LegacySource(legacy, copied) == Path.GetFullPath(chosen),
                  "When the old launcher used a chosen storage folder, that folder is copied.");
            Copy(Storage.LegacySource(legacy, copied)!);
            check(File.ReadAllText(Path.Combine(copied, card)) == "chosen save" && Directory.Exists(chosen),
                  "The chosen folder's saves are copied and the folder is kept.");

            if (!OperatingSystem.IsWindows()) {
                Directory.Delete(copied, true);
                File.Delete(Path.Combine(legacy, "launcher-location.json"));
                File.CreateSymbolicLink(Path.Combine(legacy, "linked"), scratch);
                Copy(legacy);
                check(File.Exists(Path.Combine(copied, card)) && !Path.Exists(Path.Combine(copied, "linked")),
                      "Links in the old folder are left out instead of stopping the copy.");
            }
        } finally {
            // A recursive delete removes the link itself, never what it points to.
            if (Directory.Exists(scratch)) Directory.Delete(scratch, true);
        }
    }
}
