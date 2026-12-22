using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Net.Http;
using System.Security.Cryptography;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Outbreak.Launcher;
public record ReleaseAsset(string Name, Uri Url, long Size, string? Digest);
public record LauncherRelease(string Tag, Version Version, ReleaseAsset Package,
                              ReleaseAsset? Checksum) {
    // Release notes contain this marker when the update changes the game build inputs, so the
    // game is compiled again on the first Play after updating.
    public const string RebuildMarker = "<!-- reo:requires-rebuild -->";
    public bool RequiresRebuild { get; init; }
}
public record UpdateProgress(string Stage, double Percent);
public record PackageFile(string Path, long Bytes, string Sha256);
public record UpdatePlan(string Work, string Source, string Target, string Version, int ParentPid,
                         long ParentStarted);
public static partial class Updates {
    // Updates come from this project's GitHub releases (tools/release/release.py UPDATE_SOURCE
    // writes the same address into each package).
    public const string RepositoryPath = "slurrps-mcgee/reo";
    public const string Repository = "https://github.com/" + RepositoryPath;
    public const string ReleasesPage = Repository + "/releases";
    public const string LatestApi = "https://api.github.com/repos/" + RepositoryPath + "/releases/latest";
    const string ReleaseListApi = "https://api.github.com/repos/" + RepositoryPath + "/releases?per_page=100";

    // The package this launcher installs updates from: a release asset named
    // RE-Outbreak-Enhanced-<Label>-<tag>.zip. Windows and Linux packages install
    // automatically; macOS has none for now.
    public record UpdatePlatform(string Id, string Label, string IdentityFile);
    public static readonly UpdatePlatform Windows = new("win-x64", "Windows-x64", "distribution.json");
    public static readonly UpdatePlatform Linux = new("linux-x64", "Linux-x64", "release.json");
    public static UpdatePlatform CurrentPlatform =>
        OperatingSystem.IsWindows() ? Windows : OperatingSystem.IsLinux() ? Linux
                                    : new("osx-arm64", "macOS-arm64", "release.json");
    static bool PackageAsset(string name, UpdatePlatform platform) =>
        name.StartsWith("RE-Outbreak-", StringComparison.OrdinalIgnoreCase) &&
        name.EndsWith(".zip", StringComparison.OrdinalIgnoreCase) &&
        (name.Contains(platform.Label, StringComparison.OrdinalIgnoreCase) ||
         name.Contains(platform.Id, StringComparison.OrdinalIgnoreCase));

    // An installed player package that can update itself: a Windows package (distribution.json),
    // or a Linux package whose release.json declares updateFormat 2 beside its inventory.
    public static bool Updatable(string root) {
        // An AppImage run directly is a read-only mount (the runtime sets APPIMAGE): a new
        // version is a new AppImage download. RecompLauncher unpacks it and never sets APPIMAGE.
        if (!string.IsNullOrEmpty(Environment.GetEnvironmentVariable("APPIMAGE")))
            return false;
        if (AppLayout.Packaged(root))
            return true;
        if (!File.Exists(Path.Combine(root, "package-manifest.json")))
            return false;
        try {
            using var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(root, "release.json")));
            return doc.RootElement.ValueKind == JsonValueKind.Object &&
                   doc.RootElement.TryGetProperty("updateFormat", out var format) &&
                   format.ValueKind == JsonValueKind.Number && format.GetInt32() == 2;
        } catch (Exception error) when (error is IOException or JsonException or UnauthorizedAccessException) {
            return false;
        }
    }
    // The installed package's identity: distribution.json (Windows) or release.json (Linux).
    static string? IdentityPath(string root) {
        if (AppLayout.Packaged(root))
            return Path.Combine(root, "distribution.json");
        return Updatable(root) ? Path.Combine(root, "release.json") : null;
    }
    public const string DefaultVersion = "2.0.0";
    public const string DisplayName = "2.0.0 RC1";
    // The exact build: a release's tag (v1.0.20-rc0 shows as 1.0.20-rc0), or a developer build.
    // Windows packages carry distribution.json; Linux/macOS release packages, which are
    // source trees with a prebuilt launcher, carry release.json.
    public static string BuildLabel(string root) {
        foreach (string file in new[] { "distribution.json", "release.json" }) {
            try {
                using var doc = JsonDocument.Parse(File.ReadAllText(Path.Combine(root, file)));
                var d = doc.RootElement;
                string tag = d.TryGetProperty("releaseTag", out var t) ? t.GetString() ?? "" : "";
                if (tag.Length == 0 && d.TryGetProperty("version", out var v))
                    tag = v.GetString() ?? "";
                if (tag.Length != 0)
                    return tag.TrimStart('v');
            } catch (Exception error) when (error is IOException or JsonException or UnauthorizedAccessException or InvalidOperationException) {
            }
        }
        return DefaultVersion + "-dev";
    }
    public static readonly JsonSerializerOptions Json =
        new() { PropertyNameCaseInsensitive = true, WriteIndented = true };
    public static string Home => Path.Combine(Settings.Home, "updates");
    const long MaxZip = 1024L * 1024 * 1024, MaxExpanded = 3L * 1024 * 1024 * 1024;
    const int MaxPackageEntries = 25000;
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    static extern uint GetLongPathNameW(string path, StringBuilder result, uint capacity);
    public static string CanonicalDirectory(string path) {
        string absolute = Path.GetFullPath(path);
        if (!OperatingSystem.IsWindows())
            return Path.TrimEndingDirectorySeparator(absolute);
        var result = new StringBuilder(32768);
        uint count = GetLongPathNameW(absolute, result, (uint)result.Capacity);
        if (count == 0 || count >= result.Capacity)
            throw new IOException("Could not resolve update directory.");
        return result.ToString().TrimEnd(Path.DirectorySeparatorChar);
    }
    public static Version ParseVersion(string value) {
        string v = value.TrimStart('v', 'V');
        if (!Regex.IsMatch(v, @"^\d+\.\d+(\.\d+)?(\.\d+)?$") ||
            !Version.TryParse(v, out var version))
            throw new IOException("Release tag must be a stable numeric version, such as v0.2.0.");
        return new(version.Major, version.Minor, Math.Max(0, version.Build),
                   Math.Max(0, version.Revision));
    }
    public static Version InstalledVersion(string root) {
        if (IdentityPath(root) is { } identity) {
            using var doc = JsonDocument.Parse(File.ReadAllText(identity));
            if (doc.RootElement.TryGetProperty("version", out var value))
                return ParseVersion(value.GetString() ?? "");
        }
        return ParseVersion(DefaultVersion);
    }
    public static HttpClient Client() {
        var client = new HttpClient { Timeout = Timeout.InfiniteTimeSpan };
        client.DefaultRequestHeaders.UserAgent.ParseAdd("RE-Outbreak-Launcher/" + DefaultVersion);
        client.DefaultRequestHeaders.Accept.ParseAdd("application/vnd.github+json");
        client.DefaultRequestHeaders.Add("X-GitHub-Api-Version", "2022-11-28");
        return client;
    }
    static bool
    DownloadUrl(Uri uri) => uri.Scheme == "https" && uri.IsDefaultPort
                            && uri.UserInfo.Length == 0 &&
                            uri.Host.Equals("github.com", StringComparison.OrdinalIgnoreCase) &&
                            uri.AbsolutePath.StartsWith("/" + RepositoryPath + "/releases/download/",
                                                        StringComparison.OrdinalIgnoreCase);
    static bool Hash(string? hash) => hash != null && Regex.IsMatch(hash, @"\A[0-9a-fA-F]{64}\z");
    public static LauncherRelease? ParseRelease(string json, Version installed,
                                                bool includePrereleases = false,
                                                string? installedTag = null,
                                                UpdatePlatform? platform = null) {
        platform ??= CurrentPlatform;
        using var doc = JsonDocument.Parse(json);
        var r = doc.RootElement;
        if (r.GetProperty("draft").GetBoolean() ||
            (!includePrereleases && r.GetProperty("prerelease").GetBoolean()))
            return null;
        string tag = r.GetProperty("tag_name").GetString() ?? "";
        var identity = ReleaseIdentity(tag);
        var version = identity.Number;
        if ((!includePrereleases && identity.Prerelease.Length != 0) ||
            CompareReleaseTags(tag, installedTag ?? installed.ToString()) <= 0)
            return null;
        var assets = new List<ReleaseAsset>();
        foreach (var a in r.GetProperty("assets").EnumerateArray()) {
            if (a.TryGetProperty("state", out var state) && state.GetString() != "uploaded")
                continue;
            if (!Uri.TryCreate(a.GetProperty("browser_download_url").GetString(), UriKind.Absolute,
                               out var url) ||
                !DownloadUrl(url))
                continue;
            string name = a.GetProperty("name").GetString() ?? "";
            assets.Add(new(name, url, a.GetProperty("size").GetInt64(),
                           a.TryGetProperty("digest", out var digest) ? digest.GetString() : null));
        }
        var packages = assets.Where(a => PackageAsset(a.Name, platform)).ToList();
        // RE-Outbreak-Enhanced-<Label>-<tag>.zip since 2.0; RE-Outbreak-<tag>-<Label>.zip before.
        var package =
            packages.FirstOrDefault(a => a.Name.Equals($"RE-Outbreak-Enhanced-{platform.Label}-{tag}.zip",
                                                       StringComparison.OrdinalIgnoreCase)) ??
            packages.FirstOrDefault(a => a.Name.Equals($"RE-Outbreak-{tag}-{platform.Label}.zip",
                                                       StringComparison.OrdinalIgnoreCase));
        if (package == null && packages.Count == 1)
            package = packages[0];
        string system = platform.Label.Replace('-', ' ');
        if (package == null)
            throw new IOException(packages.Count == 0
                                      ? $"The latest release has no {system} package yet."
                                      : $"The latest release has multiple {system} packages; name " +
                                            $"its updater asset RE-Outbreak-Enhanced-{platform.Label}-<tag>.zip.");
        if (package.Size <= 0 || package.Size > MaxZip)
            throw new IOException("Release package size is invalid.");
        var checksum = assets.FirstOrDefault(
            a => a.Name.Equals(package.Name + ".sha256", StringComparison.OrdinalIgnoreCase));
        if (!(package.Digest?.StartsWith("sha256:", StringComparison.OrdinalIgnoreCase) == true &&
              Hash(package.Digest[7..])) &&
            checksum == null)
            throw new IOException("This release has no SHA-256 digest or checksum asset. It " +
                                  "cannot be installed automatically.");
        return new(tag, version, package, checksum) {
            RequiresRebuild = r.TryGetProperty("body", out var body) &&
                              body.ValueKind == JsonValueKind.String &&
                              body.GetString()!.Contains(LauncherRelease.RebuildMarker,
                                                         StringComparison.Ordinal)
        };
    }
    public static bool PrereleaseChannel(string root) {
        if (IdentityPath(root) is not { } identity)
            return true;
        using var document = JsonDocument.Parse(File.ReadAllText(identity));
        return document.RootElement.TryGetProperty("prerelease", out var value) &&
               value.ValueKind == JsonValueKind.True;
    }
    public static async Task<LauncherRelease?> Check(HttpClient client, Version installed,
                                                     CancellationToken cancel,
                                                     bool includePrereleases = false,
                                                     string? installedTag = null) {
        using var timeout = CancellationTokenSource.CreateLinkedTokenSource(cancel);
        timeout.CancelAfter(TimeSpan.FromSeconds(20));
        string endpoint = includePrereleases ? ReleaseListApi : LatestApi;
        using var response = await client.GetAsync(endpoint, timeout.Token).ConfigureAwait(false);
        if (response.StatusCode == HttpStatusCode.NotFound)
            return null;
        if (response.StatusCode == HttpStatusCode.Forbidden || (int)response.StatusCode == 429)
            throw new IOException("GitHub's request limit was reached. Try again later.");
        response.EnsureSuccessStatusCode();
        string json = await response.Content.ReadAsStringAsync(timeout.Token).ConfigureAwait(false);
        if (!includePrereleases)
            return ParseRelease(json, installed, installedTag: installedTag);
        using var releases = JsonDocument.Parse(json);
        LauncherRelease? newest = null;
        foreach (var release in releases.RootElement.EnumerateArray()) {
            // Source-only releases are not installable launcher updates.
            if (!release.GetProperty("assets").EnumerateArray().Any(
                    a => PackageAsset(a.GetProperty("name").GetString() ?? "", CurrentPlatform)))
                continue;
            var candidate = ParseRelease(release.GetRawText(), installed, true, installedTag);
            if (candidate != null && (newest == null || CompareReleaseTags(candidate.Tag, newest.Tag) > 0))
                newest = candidate;
        }
        return newest;
    }
    public static string Sha(string file) {
        using var stream = File.OpenRead(file);
        return Convert.ToHexString(SHA256.HashData(stream)).ToLowerInvariant();
    }
}
