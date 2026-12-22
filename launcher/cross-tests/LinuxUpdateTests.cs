using System.IO.Compression;
using System.Text.Json;

namespace Outbreak.Launcher;

// Linux release packages update in place (Updates.InstallInPlace): the release asset for the
// running platform, the Linux identity (release.json), Unix modes through the unpack, and a
// complete install over an older package. Runs on every platform; the install runs off Windows.
static class LinuxUpdateTests {
    static readonly string[] PackageFiles = { "Outbreak.Launcher", "libReo.Platform.so", "game-source.zip",
                                              "Assets/font.ttf" };

    // A Linux package folder as tools/release/release.py writes it.
    static void Package(string root, string tag, string? source = null) {
        Directory.CreateDirectory(Path.Combine(root, "Assets"));
        foreach (string name in PackageFiles)
            File.WriteAllText(Path.Combine(root, name), tag + ":" + name);
        string version = tag.TrimStart('v').Split('-')[0];
        File.WriteAllText(Path.Combine(root, "release.json"), JsonSerializer.Serialize(new {
            format = 1, layout = "launcher-and-game-source", releaseTag = tag, version, prerelease = tag.Contains('-'),
            platform = "linux-x64", gameSource = "game-source.zip", updateFormat = 2,
            source = source ?? Updates.Repository }));
        var files = Directory.EnumerateFiles(root, "*", SearchOption.AllDirectories)
            .Where(p => Path.GetFileName(p) != "package-manifest.json")
            .Select(p => new PackageFile(Path.GetRelativePath(root, p).Replace('\\', '/'), new FileInfo(p).Length, Updates.Sha(p)))
            .ToList();
        File.WriteAllText(Path.Combine(root, "package-manifest.json"), JsonSerializer.Serialize(files));
    }

    // The release zip: every file below RE-Outbreak-Enhanced-Linux-x64-<tag>/, the launcher executable.
    static string Zip(string folder, string tag, string output) {
        string prefix = $"RE-Outbreak-Enhanced-Linux-x64-{tag}/";
        using var archive = ZipFile.Open(output, ZipArchiveMode.Create);
        foreach (string path in Directory.EnumerateFiles(folder, "*", SearchOption.AllDirectories)) {
            string relative = Path.GetRelativePath(folder, path).Replace('\\', '/');
            var entry = archive.CreateEntryFromFile(path, prefix + relative);
            entry.ExternalAttributes = (relative == "Outbreak.Launcher" ? 0b1_000_111_101_101 : 0b1_000_110_100_100) << 16;
        }
        return output;
    }

    public static void Run(Action<bool, string> check) {
        string root = Path.Combine(Path.GetTempPath(), "reo-linux-update-" + Guid.NewGuid().ToString("N"));
        try {
            // The running platform picks its own asset.
            string Asset(string name) => JsonSerializer.Serialize(new { name, browser_download_url =
                Updates.Repository + "/releases/download/v2.0.1/" + name, size = 10, digest = "sha256:" + new string('a', 64) });
            string release = "{\"tag_name\":\"v2.0.1\",\"draft\":false,\"prerelease\":false,\"assets\":[" +
                string.Join(",", new[] { "RE-Outbreak-Enhanced-Windows-x64-v2.0.1.zip", "RE-Outbreak-Enhanced-Linux-x64-v2.0.1.zip" }.Select(Asset)) + "]}";
            var installed = Updates.ParseVersion("2.0.0");
            check(Updates.ParseRelease(release, installed, platform: Updates.Linux)?.Package.Name == "RE-Outbreak-Enhanced-Linux-x64-v2.0.1.zip" &&
                  Updates.ParseRelease(release, installed, platform: Updates.Windows)?.Package.Name == "RE-Outbreak-Enhanced-Windows-x64-v2.0.1.zip",
                  "Linux update: each platform takes its own release asset");
            check(Updates.Repository == "https://github.com/slurrps-mcgee/reo" && Updates.LatestApi.Contains("/repos/slurrps-mcgee/reo/"),
                  "Updates come from this project's releases");
            string foreign = release.Replace("slurrps-mcgee/reo", "someone/else");
            bool refused = false;
            try { Updates.ParseRelease(foreign, installed, platform: Updates.Linux); }
            catch (IOException) { refused = true; }
            check(refused, "Linux update: assets from another repository are ignored");

            // An installed package updates only with its inventory and updateFormat 2.
            string current = Path.Combine(root, "install");
            Package(current, "v2.0.0-rc1");
            check(Updates.Updatable(current) && Updates.InstalledReleaseTag(current) == "v2.0.0-rc1" &&
                  Updates.PrereleaseChannel(current), "Linux update: the installed package identifies itself");
            string bare = Path.Combine(root, "bare");
            Directory.CreateDirectory(bare);
            File.WriteAllText(Path.Combine(bare, "release.json"), "{\"format\":1,\"version\":\"2.0.0\"}");
            check(!Updates.Updatable(bare), "Linux update: a package without an inventory is not updated in place");

            // The new package: unpacked with its modes, then validated.
            string next = Path.Combine(root, "next");
            Package(next, "v2.0.0-rc2");
            string stage = Path.Combine(root, "work", "new");
            Updates.Extract(Zip(next, "v2.0.0-rc2", Path.Combine(root, "next.zip")), stage);
            check(Updates.Validate(stage, installed, default, "v2.0.0-rc2").Count == PackageFiles.Length + 1,
                  "Linux update: the downloaded package validates");
            if (!OperatingSystem.IsWindows())
                check((File.GetUnixFileMode(Path.Combine(stage, "Outbreak.Launcher")) & UnixFileMode.UserExecute) != 0,
                      "Linux update: the launcher stays executable after unpacking");
            string other = Path.Combine(root, "other");
            Package(other, "v2.0.0-rc2", "https://github.com/Ninjacornix/reo");
            refused = false;
            try { Updates.Validate(other, installed); } catch (IOException) { refused = true; }
            check(refused, "Linux update: a package naming another update source is refused");

            if (!OperatingSystem.IsWindows()) {
                var plan = new UpdatePlan(Path.Combine(root, "work"), stage, current, "v2.0.0-rc2", Environment.ProcessId, 0);
                string receipt = Updates.InstallInPlace(plan);
                check(File.ReadAllText(Path.Combine(current, "Outbreak.Launcher")) == "v2.0.0-rc2:Outbreak.Launcher" &&
                      Updates.InstalledReleaseTag(current) == "v2.0.0-rc2" && File.Exists(receipt) &&
                      !File.Exists(Path.Combine(current, ".reo-update.lock")),
                      "Linux update: installs over the running package and records the result");
                check(File.ReadAllText(Path.Combine(root, "work", "backup", "Outbreak.Launcher")) == "v2.0.0-rc1:Outbreak.Launcher",
                      "Linux update: the previous files are kept as a backup");
                refused = false;
                try { Updates.InstallInPlace(plan); } catch (IOException) { refused = true; }
                check(refused, "Linux update: the same version is not installed twice");
            }
        } finally {
            if (Directory.Exists(root)) Directory.Delete(root, true);
        }
    }
}
