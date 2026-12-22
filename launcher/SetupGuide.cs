namespace Outbreak.Launcher;

// The "?" setup guide's words (MainWindow.SetupGuide.cs draws them). It opens by itself on the
// launcher's first start and from the "?" button in the sidebar. Button names are written as the
// Play page shows them (MainWindow.Readiness.cs NextStepActionLabel), so the steps read true.
public static class SetupGuide {
    public const string Title = "How to set up the game";
    public const string ChooseIso = "Choose ISO", Build = "Build game";
    public static string Play(string game) => "Play " + game;

    public sealed record Step(string Heading, string Detail);
    public sealed record Section(string Heading, string Note, IReadOnlyList<Step> Steps);

    public static string Intro =>
        "You need your own disc image (.iso) of the game. Nothing of the game is included: the launcher " +
        "builds it once from your disc, on your computer.";

    // fileTwoPlayable: this installation can build or play File #2 (not yet anywhere: GameDefinition.FileTwoReady).
    public static IReadOnlyList<Section> Sections(bool windows, bool fileTwoPlayable) => [
        new("Outbreak File #1", "Needs File #1, USA release, v2.00 (SLUS-20765).", Steps("File #1", windows)),
        fileTwoPlayable
            ? new("Outbreak File #2", "Needs File #2, USA release, v1.05 (SLUS-20984).", Steps("File #2", windows))
            : new("Outbreak File #2", "Needs File #2, USA release, v1.05 (SLUS-20984).",
                  [new("Not available yet",
                       "The 2.0 changes (Modern controls, cameras, HUD, in-game settings) are still being ported to " +
                       "File #2, so its case says \"Not available yet\". Set up File #1 for now; File #2 will use the " +
                       "same steps once it is ready.")]),
    ];

    static IReadOnlyList<Step> Steps(string game, bool windows) => [
        new("Pick the " + game + " case",
            "On the Play page, click the " + game + " case. The box above the cases always shows your next step."),
        new("Click " + ChooseIso,
            "Select your " + game + " disc image (.iso). A green ✓ means it is the right disc. Keep the file where " +
            "it is afterwards: the game reads it while you play."),
        new("Click " + Build,
            windows
                ? "One-time setup: it imports your disc, downloads the build tools (about 400 MB, nothing is installed " +
                  "on your PC) and compiles the game. It can take a while and needs about 10 GB of free space."
                : "One-time setup: it imports your disc and compiles the game. Install the build packages from " +
                  "REQUIREMENTS.md first (clang, cmake, ninja, glslang and the development libraries). It can take " +
                  "a while and needs about 10 GB of free space."),
        new("Click " + Play(game),
            "That's it. After an update the launcher may build the game again; the Play page tells you when."),
    ];

    public static string Footer =>
        "Open this guide again any time with the ? button at the bottom of the sidebar.";
}
