namespace Outbreak.Launcher;

internal static class SourceGameBuildTests {
    internal static void Run(Action<bool,string> check) {
        var step = SourceGameBuild.Progress("[123/2263] Building CXX object recomp/sub_00100000.cpp.o");
        check(step is { Completed: 123, Total: 2263, Stage: "Compiling the game" }, "Linux build: ninja steps report counted progress");
        check(SourceGameBuild.Progress("+ cmake -S /src -B /build")?.Stage == "Configuring the build", "Linux build: cmake runs report a stage");
        check(SourceGameBuild.Progress("+ python3 tools/vu_whole_aot/generate.py")?.Stage == "Rebuilding vector programs", "Linux build: VU generation reports a stage");
        check(SourceGameBuild.Progress("[CD-ASYNC] read lsn=1") == null && SourceGameBuild.Progress("warning: x") == null, "Linux build: other output is not progress");
        string root = Path.Combine(Path.GetTempPath(), "reo-linux-build-" + Guid.NewGuid().ToString("N"));
        try {
            check(!SourceGameBuild.Available(root, "file1"), "Linux build: unavailable without tools/linux/build.py");
            Directory.CreateDirectory(Path.GetDirectoryName(SourceGameBuild.Script(root))!);
            File.WriteAllText(SourceGameBuild.Script(root), "");
            check(SourceGameBuild.Available(root, "file1") == OperatingSystem.IsLinux(), "Linux build: File #1 builds from a Linux checkout");
            check(!SourceGameBuild.Available(root, "file2"), "Linux build: File #2 has no Linux build script yet");
            check(SourceGameBuild.SourceRoot(root) == root && SourceGameBuild.PrepareSource(root) == root, "Linux build: a checkout builds in place");
            check(!SourceGameBuild.Arguments(root, root, "disc.iso", "/data/imports/file1/x/data").Contains("--disc"),
                  "Source build: a checkout keeps its own disc copy, shared by its worktrees (no --disc)");
            string imported = Path.Combine(root, "imports", "file1", "x"), elf = Path.Combine(imported, "data", "SLUS_207.65");
            Directory.CreateDirectory(Path.GetDirectoryName(elf)!);
            File.WriteAllText(elf, "");
            check(SourceGameBuild.ImportedData(new ImportedDisc(imported, elf, 1, 0, false)) == Path.Combine(imported, "data"),
                  "Source build: the launcher's disc copy is given as its data folder");
            check(SourceGameBuild.ImportedData(new ImportedDisc(root, Path.Combine(root, "none", "SLUS_207.65"), 0, 0, false)) == null,
                  "Source build: no disc folder is given without the game program");
        } finally { Directory.Delete(root, true); }
        PackageSource(check);
    }

    // A Linux or Windows source release package: the launcher, release.json and game-source.zip.
    static void PackageSource(Action<bool,string> check) {
        string scratch = Path.Combine(Path.GetTempPath(), "reo-linux-package-" + Guid.NewGuid().ToString("N"));
        string package = Path.Combine(scratch, "package"), home = Path.Combine(scratch, "home");
        try {
            Directory.CreateDirectory(package);
            string archive = Path.Combine(package, SourceGameBuild.SourceArchive);
            using (var zip = System.IO.Compression.ZipFile.Open(archive, System.IO.Compression.ZipArchiveMode.Create)) {
                using (var writer = new StreamWriter(zip.CreateEntry("tools/linux/build.py").Open())) writer.Write("print('build')\n");
                using (var writer = new StreamWriter(zip.CreateEntry("tools/windows/build.py").Open())) writer.Write("print('build')\n");
                var cmake = zip.CreateEntry("CMakeLists.txt");
                cmake.LastWriteTime = DateTimeOffset.Now.AddDays(2);  // a zip written east of here, or in UTC
                using (var writer = new StreamWriter(cmake.Open())) writer.Write("project(x)\n");
            }
            string sha = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(File.ReadAllBytes(archive))).ToLowerInvariant();
            File.WriteAllText(Path.Combine(package, "release.json"), $"{{\"format\":1,\"gameSourceSha256\":\"{sha}\"}}");
            check(AppLayout.FindRoot(package) == Path.GetFullPath(package), "Linux package: release.json marks the launcher root");
            bool sourceBuilds = OperatingSystem.IsLinux() || OperatingSystem.IsWindows();
            check(SourceGameBuild.Available(package, "file1") == sourceBuilds, "Source package: File #1 builds from game-source.zip");
            string source = SourceGameBuild.SourceRoot(package, home);
            string parent = Path.Combine(home, OperatingSystem.IsWindows() ? "src" : "game-source");
            check(source == Path.Combine(parent, OperatingSystem.IsWindows() ? sha[..8] : sha[..16]),
                  "Source package: the source unpacks into the data folder, named by its hash");
            check(SourceGameBuild.Arguments(package, source, "disc.iso", "/data/imports/file1/x/data").SequenceEqual(
                      ["-u", SourceGameBuild.Script(source), "--iso", "disc.iso", "--disc", "/data/imports/file1/x/data"]),
                  "Source package: the build reads the launcher's disc copy (--disc) instead of importing a second one");
            check(!SourceGameBuild.Arguments(package, source, "disc.iso", null).Contains("--disc"),
                  "Source package: without the launcher's disc copy the build imports the disc itself");
            check(SourceGameBuild.PrepareSource(package, home) == source && File.Exists(SourceGameBuild.Script(source)) &&
                  File.Exists(Path.Combine(source, ".reo-source-complete")), "Linux package: the source is unpacked once and marked complete");
            check(File.GetLastWriteTimeUtc(Path.Combine(source, "CMakeLists.txt")) <= DateTime.UtcNow,
                  "Source package: unpacked files take the unpack time, never a future zip time (ninja would never finish)");
            File.WriteAllText(SourceGameBuild.Script(source), "kept");
            SourceGameBuild.PrepareSource(package, home);
            check(File.ReadAllText(SourceGameBuild.Script(source)) == "kept", "Linux package: a complete unpack is reused, keeping its build folder");
            check(Directory.GetDirectories(parent).Length == 1, "Source package: no staging folder is left behind");
            File.WriteAllText(Path.Combine(package, "release.json"), $"{{\"format\":1,\"gameSourceSha256\":\"{new string('0', 64)}\"}}");
            try { SourceGameBuild.PrepareSource(package, home); check(false, "Linux package: a changed game-source.zip is refused"); }
            catch (IOException e) { check(e.Message.Contains("does not match"), "Linux package: a changed game-source.zip is refused"); }
            // A distribution.json that names no gameSource is not a source package.
            File.WriteAllText(Path.Combine(package, "distribution.json"), "{}");
            check(!SourceGameBuild.Available(package, "file1") && !SourceGameBuild.IsPackage(package),
                  "Source package: a distribution.json without gameSource is not a source build");
        } finally { if (Directory.Exists(scratch)) Directory.Delete(scratch, true); }
        WindowsSourcePackage(check);
    }

    // A Windows source package keeps the v1.x updater's layout: distribution.json and the game
    // source as build-inputs.zip, named by gameSource.
    static void WindowsSourcePackage(Action<bool,string> check) {
        string scratch = Path.Combine(Path.GetTempPath(), "reo-windows-package-" + Guid.NewGuid().ToString("N"));
        string package = Path.Combine(scratch, "package"), home = Path.Combine(scratch, "home");
        try {
            Directory.CreateDirectory(package);
            string archive = Path.Combine(package, "build-inputs.zip");
            using (var zip = System.IO.Compression.ZipFile.Open(archive, System.IO.Compression.ZipArchiveMode.Create)) {
                foreach (string name in new[] { "tools/linux/build.py", "tools/windows/build.py", "CMakeLists.txt" })
                    using (var writer = new StreamWriter(zip.CreateEntry(name).Open())) writer.Write("x\n");
            }
            string sha = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(File.ReadAllBytes(archive))).ToLowerInvariant();
            File.WriteAllText(Path.Combine(package, "distribution.json"),
                $"{{\"format\":2,\"installMode\":\"local-build\",\"gameSource\":\"build-inputs.zip\",\"gameSourceSha256\":\"{sha}\"}}");
            check(AppLayout.Packaged(package), "Windows source package: an installed, updatable package");
            check(AppLayout.GameSourceArchive(package) == "build-inputs.zip", "Windows source package: gameSource names the archive");
            bool sourceBuilds = OperatingSystem.IsLinux() || OperatingSystem.IsWindows();
            check(SourceGameBuild.Available(package, "file1") == sourceBuilds && SourceGameBuild.IsPackage(package),
                  "Windows source package: File #1 builds from build-inputs.zip");
            check(!SourceGameBuild.Available(package, "file2"), "Windows source package: File #2 has no source build yet");
            string source = SourceGameBuild.PrepareSource(package, home);
            check(source != package && File.Exists(Path.Combine(source, ".reo-source-complete")),
                  "Windows source package: the archive unpacks into the data folder");
            File.WriteAllText(Path.Combine(package, "distribution.json"),
                "{\"format\":2,\"gameSource\":\"..\\\\elsewhere.zip\"}");
            check(AppLayout.GameSourceArchive(package) == null, "Windows source package: a gameSource outside the package is ignored");
        } finally { if (Directory.Exists(scratch)) Directory.Delete(scratch, true); }
    }
}
