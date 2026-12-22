using Outbreak.Launcher;

// Earlier versions kept Linux and macOS data in OutbreakRecomp; it moves to OutbreakEnhanced once.
static class DataFolderMoveTests {
    internal static void Run(Action<bool, string> check) {
        check(PlatformPaths.DataFolderName == "OutbreakEnhanced" && PlatformPaths.LegacyDataFolderName == "OutbreakRecomp",
              "The data folder is OutbreakEnhanced; the old one is OutbreakRecomp.");
        if (!OperatingSystem.IsWindows() && PlatformPaths.RecompLauncherData == null)
            check(Path.GetFileName(PlatformPaths.DataHome("/install")) == "OutbreakEnhanced" &&
                  Path.GetFileName(PlatformPaths.LegacyDataHome()!) == "OutbreakRecomp" &&
                  Path.GetDirectoryName(PlatformPaths.DataHome("/install")) == Path.GetDirectoryName(PlatformPaths.LegacyDataHome()),
                  "The old and new data folders sit side by side.");
        if (OperatingSystem.IsWindows())
            check(PlatformPaths.LegacyDataHome() == null, "Windows keeps data beside the launcher and moves nothing.");

        string scratch = Path.Combine(Path.GetTempPath(), "reo-data-move-" + Guid.NewGuid().ToString("N"));
        try {
            string legacy = Path.Combine(scratch, "OutbreakRecomp"), moved = Path.Combine(scratch, "OutbreakEnhanced");
            void Fixture() {
                Directory.CreateDirectory(Path.Combine(legacy, "memory-cards", "default", "file1", "data"));
                File.WriteAllText(Path.Combine(legacy, "settings.json"), "{}");
                File.WriteAllText(Path.Combine(legacy, "memory-cards", "default", "file1", "data", "card.ps2"), "save");
                Directory.CreateDirectory(Path.Combine(legacy, "game-source", "abc", "build"));
                File.WriteAllText(Path.Combine(legacy, "game-source", "abc", "build", "CMakeCache.txt"), "cache");
            }

            check(!Storage.MoveLegacyHome(legacy, moved) && !Directory.Exists(moved),
                  "Nothing to move without an old folder.");

            Fixture();
            check(Storage.MoveLegacyHome(legacy, moved), "The old data folder moves.");
            check(!Directory.Exists(legacy) &&
                  File.ReadAllText(Path.Combine(moved, "memory-cards", "default", "file1", "data", "card.ps2")) == "save" &&
                  File.Exists(Path.Combine(moved, "settings.json")),
                  "Saves and settings move with it.");
            check(!Directory.Exists(Path.Combine(moved, "game-source")),
                  "The compiled game is removed so it is built again in the new folder.");

            Fixture();
            check(!Storage.MoveLegacyHome(legacy, moved) && Directory.Exists(legacy),
                  "An existing OutbreakEnhanced folder is never merged into or replaced.");

            Directory.Delete(moved, true);
            using (new FileStream(Path.Combine(legacy, ".storage.lock"), FileMode.OpenOrCreate,
                                  FileAccess.ReadWrite, FileShare.None))
                check(!Storage.MoveLegacyHome(legacy, moved) && Directory.Exists(legacy) && !Directory.Exists(moved),
                      "A folder an open launcher holds is left alone until next time.");
            check(Storage.MoveLegacyHome(legacy, moved), "It moves once that launcher has closed.");
        } finally {
            if (Directory.Exists(scratch)) Directory.Delete(scratch, true);
        }
    }
}
