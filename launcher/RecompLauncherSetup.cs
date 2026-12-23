using System.Globalization;
using System.Text;
using System.Text.Json;

namespace Outbreak.Launcher;

// RecompLauncher's setup step (docs/RECOMPLAUNCHER.md): `Outbreak.Launcher --prepare
// --game=<iso>` checks the player's disc, imports it and compiles File #1, with no window.
// It prints `progress <0..1> <text>` lines, `wrong-input game <reason>` for a disc that cannot be
// used, and its reason last when it fails. Everything goes to RecompLauncher's {data} folder
// (RECOMPLAUNCHER_DATA, PlatformPaths.DataHome). Play is then `Outbreak.Launcher --play file1`.
public static class RecompLauncherSetup {
    public const string Switch = "--prepare";
    public const string Game = "file1";
    // Written last by a finished setup and removed before a new one starts, so a build that was
    // cut short never looks finished (recomplauncher.json prepare.done).
    public const string ReadyFile = "recomplauncher-ready.json";

    public static string ReadyPath(string home) => Path.Combine(home, ReadyFile);

    // `--game=<path>` (one argument, as RecompLauncher's keeps_copy rule asks) or `--game <path>`.
    public static string? GameArgument(IReadOnlyList<string> args) {
        for (int i = 0; i < args.Count; i++) {
            if (args[i].StartsWith("--game=", StringComparison.Ordinal))
                return args[i]["--game=".Length..] is { Length: > 0 } value ? value : null;
            if (args[i] == "--game" && i + 1 < args.Count && !args[i + 1].StartsWith("--", StringComparison.Ordinal))
                return args[i + 1];
        }
        return null;
    }

    public static string ProgressLine(double fraction, string text) =>
        "progress " + Math.Clamp(double.IsFinite(fraction) ? fraction : 0, 0, 1).ToString("0.000", CultureInfo.InvariantCulture) +
        " " + OneLine(text);

    public static string WrongInput(string reason) => "wrong-input game " + OneLine(reason);

    static string OneLine(string text) {
        string line = string.Join(' ', text.Split(['\r', '\n'], StringSplitOptions.RemoveEmptyEntries)).Trim();
        return line.Length > 200 ? line[..200] : line;
    }

    // Import is quick next to the build: it fills the first tenth of the bar, the build the rest.
    public sealed class ProgressMap {
        const double ImportShare = 0.1;
        double fraction;
        public (double Fraction, string Text) Next(ImportProgress update) {
            bool building = update.Stage is not ("Importing" or "Checking ISO");
            double part = update.Total > 0 ? Math.Clamp((double)update.Completed / update.Total, 0, 1) : -1;
            if (part >= 0) {
                double next = building ? ImportShare + (1 - ImportShare) * part : ImportShare * part;
                fraction = Math.Max(fraction, Math.Min(next, 0.99));  // never backwards; 1 means done
            } else if (building) {
                fraction = Math.Max(fraction, ImportShare);
            }
            string text = update.Stage == "Compiling the game" ? update.Stage
                        : update.Stage is "Importing" ? "Importing your disc"
                        : update.Stage;
            return (fraction, text);
        }
    }

    public static async Task<int> Run(IReadOnlyList<string> args, TextWriter output, CancellationToken cancel = default) {
        void Say(string line) { lock (output) output.WriteLine(line); }
        string root;
        try { root = AppLayout.FindRoot(AppContext.BaseDirectory); }
        catch (DirectoryNotFoundException error) { Say(error.Message); return 3; }
        if (!SourceGameBuild.Available(root, Game)) {
            Say("This download cannot build the game. Install the RE: Outbreak Enhanced release for Windows or Linux again.");
            return 3;
        }
        string? iso = GameArgument(args);
        if (iso == null) {
            Say(WrongInput("Choose your File #1 disc image (.iso)."));
            return 2;
        }
        iso = Path.GetFullPath(iso);
        if (!File.Exists(iso)) {
            Say(WrongInput("That file is not there any more. Choose your File #1 disc image (.iso) again."));
            return 2;
        }
        try {
            Storage.Configure(root);
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException or JsonException) {
            Say("The game's data folder cannot be used: " + error.Message);
            return 4;
        }
        try {
            await Storage.Initialize(root, false, null, cancel, exclusive: true);
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException) {
            Say(LauncherOpen(Storage.Home) ? "RE: Outbreak Enhanced's launcher is open. Close it, then press Set Up again."
                                           : "The game's data folder cannot be used: " + error.Message);
            return 4;
        }
        try {
            string home = Storage.Home;
            if (OperatingSystem.IsWindows() && SourceGameBuild.DataFolderProblem(home) is { } tooDeep) {
                Say(tooDeep);
                return 5;
            }
            var settings = Settings.Load(root);
            settings.SelectedGame = Game;
            bool sameDisc = string.Equals(settings.GetIso(Game), iso,
                                          OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);
            // Every new release runs this step again: finish at once when this release's game is built.
            if (sameDisc && DiscImport.Ready(settings, Game) && File.Exists(settings.GetExe(Game))) {
                WriteReady(home, settings);
                Say(ProgressLine(1, "Already built"));
                return 0;
            }
            File.Delete(ReadyPath(home));
            CleanStaleImports(home);
            settings.SetFile("iso", iso);
            settings.Save();
            var map = new ProgressMap();
            string lastText = "";
            double lastFraction = -1;
            var clock = System.Diagnostics.Stopwatch.StartNew();
            var progress = new Progress<ImportProgress>(update => {
                var (fraction, text) = map.Next(update);
                lock (output) {
                    // A line a second at most, plus every change of stage: enough to show it is alive.
                    if (text == lastText && fraction - lastFraction < 0.01 && clock.ElapsedMilliseconds < 1000) return;
                    lastText = text; lastFraction = fraction; clock.Restart();
                    output.WriteLine(ProgressLine(fraction, text));
                }
            });
            Say(ProgressLine(0, "Checking your disc"));
            ImportedDisc imported;
            try {
                imported = await settings.PrepareGame(progress, cancel);
            } catch (InvalidDataException error) {
                Say(WrongInput(error.Message + " " + DiscValidation.RequiredFor(Game)));
                return 2;
            }
            settings.SetImport(imported.Root);
            settings.Save();
            if (!File.Exists(settings.GetExe(Game))) {
                settings.SetFile("exe", await SourceGameBuild.Build(root, settings.GetGameSource(), progress, cancel,
                                                                    settings.UsesGamePak(Game) ? null : SourceGameBuild.ImportedData(imported)));
                settings.Save();
            }
            WriteReady(home, settings);
            Say(ProgressLine(1, "Ready to play"));
            return 0;
        } catch (OperationCanceledException) {
            Say("Setup was cancelled.");
            return 1;
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidOperationException
                                                 or System.ComponentModel.Win32Exception or HttpRequestException) {
            // RecompLauncher shows the last lines: the reason goes last, in words a player can act on.
            Say(error.Message);
            return 1;
        } finally {
            Storage.Close();
        }
    }

    // The open launcher holds the data folder's .storage.lock (Storage.Initialize).
    static bool LauncherOpen(string home) {
        string lockFile = Path.Combine(home, ".storage.lock");
        if (!File.Exists(lockFile)) return false;
        try {
            using var probe = new FileStream(lockFile, FileMode.Open, FileAccess.ReadWrite, FileShare.None);
            return false;
        } catch (IOException) {
            return true;
        } catch (UnauthorizedAccessException) {
            return false;
        }
    }

    static void WriteReady(string home, Settings settings) {
        string path = ReadyPath(home);
        File.WriteAllText(path + ".tmp", JsonSerializer.Serialize(new {
            version = Updates.DefaultVersion, game = Game, iso = settings.GetIso(Game), executable = settings.GetExe(Game) },
            new JsonSerializerOptions { WriteIndented = true }) + "\n", new UTF8Encoding(false));
        File.Move(path + ".tmp", path, true);
    }

    // A step RecompLauncher cancelled is ended with its whole process tree, so private import
    // staging folders (DiscImport's <id>.import-<guid>) can be left behind: remove them first.
    static void CleanStaleImports(string home) {
        string parent = Path.Combine(home, "imports", Game);
        if (!Directory.Exists(parent)) return;
        foreach (string folder in Directory.EnumerateDirectories(parent, "*.import-*"))
            try { Directory.Delete(folder, true); }
            catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
    }
}
