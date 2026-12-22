using System.Globalization;
using System.Text.Json;

namespace Outbreak.Launcher;

// RecompLauncher support (docs/RECOMPLAUNCHER.md): the setup step's arguments and output lines,
// its data folder, and the recomplauncher.json every release ships agreeing with the launcher.
static class RecompLauncherTests {
    public static void Run(Action<bool, string> check, string root) {
        Arguments(check);
        Output(check);
        Progress(check);
        DataFolder(check);
        Manifest(check, root);
    }

    static void Arguments(Action<bool, string> check) {
        check(RecompLauncherSetup.GameArgument(["--prepare", "--game=/discs/File 1.iso"]) == "/discs/File 1.iso",
              "--game=<path> was not read as one argument.");
        check(RecompLauncherSetup.GameArgument(["--prepare", "--game", "C:\\Games\\o.iso"]) == "C:\\Games\\o.iso",
              "--game <path> was not read.");
        check(RecompLauncherSetup.GameArgument(["--prepare"]) == null &&
              RecompLauncherSetup.GameArgument(["--prepare", "--game="]) == null &&
              RecompLauncherSetup.GameArgument(["--prepare", "--game", "--other"]) == null,
              "A missing game argument was taken for a path.");
    }

    static void Output(Action<bool, string> check) {
        var culture = CultureInfo.CurrentCulture;
        try {
            CultureInfo.CurrentCulture = CultureInfo.GetCultureInfo("de-DE");  // writes 0,5
            check(RecompLauncherSetup.ProgressLine(0.5, "Compiling the game") == "progress 0.500 Compiling the game",
                  "Progress lines must use a dot whatever the player's language: " + RecompLauncherSetup.ProgressLine(0.5, "x"));
        } finally {
            CultureInfo.CurrentCulture = culture;
        }
        check(RecompLauncherSetup.ProgressLine(7, "a") == "progress 1.000 a" &&
              RecompLauncherSetup.ProgressLine(double.NaN, "a") == "progress 0.000 a" &&
              RecompLauncherSetup.ProgressLine(-1, "a") == "progress 0.000 a", "Progress is not kept between 0 and 1.");
        check(RecompLauncherSetup.ProgressLine(0.2, "two\nlines\r\n") == "progress 0.200 two lines",
              "A progress line spans more than one line.");
        check(RecompLauncherSetup.WrongInput("This is the PAL disc.\nUse the USA one.") ==
              "wrong-input game This is the PAL disc. Use the USA one.", "The wrong-input line is malformed.");
    }

    static void Progress(Action<bool, string> check) {
        var map = new RecompLauncherSetup.ProgressMap();
        var importHalf = map.Next(new(50, 100, "SLUS_207.65"));
        check(Math.Abs(importHalf.Fraction - 0.05) < 1e-9 && importHalf.Text == "Importing your disc",
              $"Half the import is not 5% of setup: {importHalf}");
        var stage = map.Next(new(0, 0, "cmake -S ...", "Configuring the build"));
        check(Math.Abs(stage.Fraction - 0.1) < 1e-9 && stage.Text == "Configuring the build",
              $"A build stage without a count did not start the build share: {stage}");
        var compile = map.Next(new(500, 1000, "[500/1000] Building CXX", "Compiling the game"));
        check(Math.Abs(compile.Fraction - 0.55) < 1e-9 && compile.Text == "Compiling the game",
              $"Half the compile is not 55% of setup: {compile}");
        var earlier = map.Next(new(10, 1000, "[10/1000] relink", "Compiling the game"));
        check(earlier.Fraction >= compile.Fraction, "Progress went backwards.");
        var last = map.Next(new(1000, 1000, "[1000/1000] link", "Compiling the game"));
        check(last.Fraction < 1, "Progress reached 1 before setup finished.");
    }

    static void DataFolder(Action<bool, string> check) {
        string temp = Path.Combine(Path.GetTempPath(), "reo-recomplauncher-" + Guid.NewGuid().ToString("N"));
        string install = Path.Combine(temp, "install"), data = Path.Combine(install, "recompdata");
        string? before = Environment.GetEnvironmentVariable("RECOMPLAUNCHER_DATA");
        try {
            Directory.CreateDirectory(data);
            Environment.SetEnvironmentVariable("RECOMPLAUNCHER_DATA", data);
            check(PlatformPaths.DataHome(install) == data, "RECOMPLAUNCHER_DATA is not the data folder.");
            // A storage folder chosen before (storage.json beside a Windows launcher) does not win.
            File.WriteAllText(Path.Combine(install, Storage.LocatorName), "{\"format\":1,\"folder\":\"elsewhere\"}");
            check(Storage.Resolve(install) == Path.TrimEndingDirectorySeparator(Path.GetFullPath(data)),
                  "A saved storage folder overrode RecompLauncher's data folder.");
            Environment.SetEnvironmentVariable("RECOMPLAUNCHER_DATA", " ");
            check(PlatformPaths.RecompLauncherData == null, "A blank RECOMPLAUNCHER_DATA was used.");
        } finally {
            Environment.SetEnvironmentVariable("RECOMPLAUNCHER_DATA", before);
            if (Directory.Exists(temp)) Directory.Delete(temp, true);
        }
    }

    // recomplauncher.json (repository root) as every release ships it.
    static void Manifest(Action<bool, string> check, string root) {
        string path = Path.Combine(root, "recomplauncher.json");
        if (!File.Exists(path)) return;  // a package folder, not a checkout
        using var doc = JsonDocument.Parse(File.ReadAllText(path));
        var m = doc.RootElement;
        string[] Strings(JsonElement e) => e.EnumerateArray().Select(x => x.GetString()!).ToArray();
        check(m.GetProperty("repo").GetString() == Updates.RepositoryPath, "recomplauncher.json names another repository.");
        var start = m.GetProperty("start");
        var programs = Strings(start.GetProperty("program"));
        // The Windows zip's launcher, the Linux AppImage, then the Linux zip's launcher.
        check(programs.SequenceEqual(["Outbreak.Launcher.exe", programs[1], "Outbreak.Launcher"]) &&
              programs[1].EndsWith(".AppImage") && programs[1].Contains("Linux") && programs[1].Contains("x86_64"),
              "recomplauncher.json does not start the Windows launcher, the Linux AppImage and the Linux launcher.");
        check(Strings(start.GetProperty("args")).SequenceEqual(["--play", RecompLauncherSetup.Game, "--game={input:game}"]),
              "Play does not start File #1 through the launcher with the disc (--play file1 --game={input:game}).");
        var prepare = m.GetProperty("prepare");
        check(Strings(prepare.GetProperty("program")).SequenceEqual(programs), "prepare and start name different programs.");
        var args = Strings(prepare.GetProperty("args"));
        check(args.FirstOrDefault() == RecompLauncherSetup.Switch && args.Contains("--game={input:game}") &&
              RecompLauncherSetup.GameArgument(args.Select(a => a.Replace("{input:game}", "/x.iso")).ToArray()) == "/x.iso",
              "The setup step's arguments do not match what the launcher reads.");
        check(Strings(prepare.GetProperty("done")).SequenceEqual(["{data}/" + RecompLauncherSetup.ReadyFile]),
              "prepare.done is not the file a finished setup writes.");
        check(Strings(m.GetProperty("saves")).All(s => s.StartsWith("{data}/")), "Saves are listed outside {data}.");
        var input = m.GetProperty("inputs")[0];
        check(input.GetProperty("id").GetString() == "game" &&
              Strings(input.GetProperty("check").GetProperty("ids")).Contains("SLUS-20765"),
              "The disc input does not check for File #1 (SLUS-20765).");
    }
}
