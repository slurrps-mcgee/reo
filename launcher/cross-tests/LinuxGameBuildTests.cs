namespace Outbreak.Launcher;

internal static class LinuxGameBuildTests {
    internal static void Run(Action<bool,string> check) {
        var step = LinuxGameBuild.Progress("[123/2263] Building CXX object recomp/sub_00100000.cpp.o");
        check(step is { Completed: 123, Total: 2263, Stage: "Compiling the game" }, "Linux build: ninja steps report counted progress");
        check(LinuxGameBuild.Progress("+ cmake -S /src -B /build")?.Stage == "Configuring the build", "Linux build: cmake runs report a stage");
        check(LinuxGameBuild.Progress("+ python3 tools/vu_whole_aot/generate.py")?.Stage == "Rebuilding vector programs", "Linux build: VU generation reports a stage");
        check(LinuxGameBuild.Progress("[CD-ASYNC] read lsn=1") == null && LinuxGameBuild.Progress("warning: x") == null, "Linux build: other output is not progress");
        string root = Path.Combine(Path.GetTempPath(), "reo-linux-build-" + Guid.NewGuid().ToString("N"));
        try {
            check(!LinuxGameBuild.Available(root, "file1"), "Linux build: unavailable without tools/linux/build.py");
            Directory.CreateDirectory(Path.Combine(root, "tools", "linux"));
            File.WriteAllText(LinuxGameBuild.Script(root), "");
            check(LinuxGameBuild.Available(root, "file1") == OperatingSystem.IsLinux(), "Linux build: File #1 builds from a Linux checkout");
            check(!LinuxGameBuild.Available(root, "file2"), "Linux build: File #2 has no Linux build script yet");
            check(LinuxGameBuild.SourceRoot(root) == root && LinuxGameBuild.PrepareSource(root) == root, "Linux build: a checkout builds in place");
        } finally { Directory.Delete(root, true); }
        PackageSource(check);
    }

    // A Linux release package: the launcher, release.json and game-source.zip, no source tree.
    static void PackageSource(Action<bool,string> check) {
        string scratch = Path.Combine(Path.GetTempPath(), "reo-linux-package-" + Guid.NewGuid().ToString("N"));
        string package = Path.Combine(scratch, "package"), home = Path.Combine(scratch, "home");
        try {
            Directory.CreateDirectory(package);
            string archive = Path.Combine(package, LinuxGameBuild.SourceArchive);
            using (var zip = System.IO.Compression.ZipFile.Open(archive, System.IO.Compression.ZipArchiveMode.Create)) {
                using (var writer = new StreamWriter(zip.CreateEntry("tools/linux/build.py").Open())) writer.Write("print('build')\n");
                using (var writer = new StreamWriter(zip.CreateEntry("CMakeLists.txt").Open())) writer.Write("project(x)\n");
            }
            string sha = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(File.ReadAllBytes(archive))).ToLowerInvariant();
            File.WriteAllText(Path.Combine(package, "release.json"), $"{{\"format\":1,\"gameSourceSha256\":\"{sha}\"}}");
            check(AppLayout.FindRoot(package) == Path.GetFullPath(package), "Linux package: release.json marks the launcher root");
            check(LinuxGameBuild.Available(package, "file1") == OperatingSystem.IsLinux(), "Linux package: File #1 builds from game-source.zip");
            string source = LinuxGameBuild.SourceRoot(package, home);
            check(source == Path.Combine(home, "game-source", sha[..16]), "Linux package: the source unpacks into the data folder, named by its hash");
            check(LinuxGameBuild.PrepareSource(package, home) == source && File.Exists(LinuxGameBuild.Script(source)) &&
                  File.Exists(Path.Combine(source, ".reo-source-complete")), "Linux package: the source is unpacked once and marked complete");
            File.WriteAllText(LinuxGameBuild.Script(source), "kept");
            LinuxGameBuild.PrepareSource(package, home);
            check(File.ReadAllText(LinuxGameBuild.Script(source)) == "kept", "Linux package: a complete unpack is reused, keeping its build folder");
            check(Directory.GetDirectories(Path.Combine(home, "game-source")).Length == 1, "Linux package: no staging folder is left behind");
            File.WriteAllText(Path.Combine(package, "release.json"), $"{{\"format\":1,\"gameSourceSha256\":\"{new string('0', 64)}\"}}");
            try { LinuxGameBuild.PrepareSource(package, home); check(false, "Linux package: a changed game-source.zip is refused"); }
            catch (IOException e) { check(e.Message.Contains("does not match"), "Linux package: a changed game-source.zip is refused"); }
        } finally { if (Directory.Exists(scratch)) Directory.Delete(scratch, true); }
    }
}
