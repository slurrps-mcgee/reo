using System.IO;
using System.Text.Json;

namespace Outbreak.Launcher;
public static class AppLayout {
    // An installed player package (updatable, no developer setup): Windows packages.
    public static bool Packaged(string root) => File.Exists(Path.Combine(root,
                                                                         "distribution.json"));
    // The archive a source package compiles the game from: gameSource in a Windows
    // distribution.json (build-inputs.zip there, the name v1.x updaters require) or in a
    // Linux/macOS release.json (game-source.zip). Windows kit packages name none: their
    // build-inputs.zip is a precompiled kit (LocalGameBuild).
    public static string? GameSourceArchive(string root) {
        bool packaged = Packaged(root);
        string identity = Path.Combine(root, packaged ? "distribution.json" : "release.json");
        try {
            using var doc = JsonDocument.Parse(File.ReadAllText(identity));
            if (doc.RootElement.ValueKind == JsonValueKind.Object &&
                doc.RootElement.TryGetProperty("gameSource", out var value) &&
                value.ValueKind == JsonValueKind.String && value.GetString() is { } name &&
                System.Text.RegularExpressions.Regex.IsMatch(name, @"^[A-Za-z0-9][A-Za-z0-9_-]*\.zip$"))
                return name;
        } catch (Exception error) when (error is IOException or JsonException or UnauthorizedAccessException) {
        }
        return packaged ? null : "game-source.zip";
    }
    // A Windows package that compiles the game from a precompiled kit.
    public static bool KitPackage(string root) => Packaged(root) && GameSourceArchive(root) == null;
    public static string FindRoot(string start) {
        for (var folder = new DirectoryInfo(start); folder != null; folder = folder.Parent)
            // release.json marks a Linux/macOS release package (launcher plus game source archive).
            if (Packaged(folder.FullName) || File.Exists(Path.Combine(folder.FullName, "release.json")) ||
                (Directory.Exists(Path.Combine(folder.FullName, "recomp")) &&
                 File.Exists(Path.Combine(folder.FullName, "CMakeLists.txt"))))
                return Path.TrimEndingDirectorySeparator(folder.FullName);
        throw new DirectoryNotFoundException("The launcher installation is incomplete. Extract " +
                                             "the complete release archive to a folder.");
    }
    public static string Native(string root, string game) =>
        PlatformPaths.GameExecutable(root, game);
    public static string Work(string root, string game) => Path.Combine(Settings.Home, "play", game);
}
public sealed partial class Settings {
    public string ImportedFile1 { get; set; } = "";
    public string ImportedFile2 { get; set; } = "";
    public string ImportFolder(string? game = null) => (game ?? Game.Id) == "file2" ? ImportedFile2
                                                                                    : ImportedFile1;
    public void SetImport(string folder) {
        if (Game.Id == "file2")
            ImportedFile2 = folder;
        else
            ImportedFile1 = folder;
    }
}
