using System.Text;
using System.Text.RegularExpressions;

namespace Outbreak.Launcher;

public enum PatchNoteKind { Title, Release, Section, Bullet, Paragraph }

public sealed record PatchNoteLine(PatchNoteKind Kind, string Text, int Indent = 0);

// PATCH_NOTES.md at the repository root, embedded in the launcher: this version's notes and
// nothing else, rewritten for each release. The launcher shows it under Patch notes with its own
// version as the heading; the release workflow publishes the whole file as the release notes.
public static partial class PatchNotes {
    public const string ResourceName = "Outbreak.Launcher.PATCH_NOTES.md";

    public static string Load() {
        using var stream = typeof(PatchNotes).Assembly.GetManifestResourceStream(ResourceName) ??
                           throw new IOException("This launcher build has no patch notes.");
        using var reader = new StreamReader(stream, Encoding.UTF8);
        return reader.ReadToEnd();
    }

    [GeneratedRegex(@"\[([^\]]+)\]\([^)]*\)")]
    private static partial Regex Link();

    // Plain text for display: links keep their label; bold and code markers are dropped.
    public static string Inline(string text) =>
        Link().Replace(text, "$1").Replace("**", "").Replace("`", "").Trim();

    // The window's lines: the launcher's version (Updates.BuildLabel) as the heading, then the notes.
    public static IReadOnlyList<PatchNoteLine> ForVersion(string markdown, string version) {
        var lines = new List<PatchNoteLine> { new(PatchNoteKind.Release, "v" + version.TrimStart('v')) };
        lines.AddRange(Parse(markdown));
        return lines;
    }

    // A small Markdown subset: # title, ## and ### section headings, "- " or "* " bullets (two
    // spaces per nesting level, wrapped continuation lines) and paragraphs.
    public static IReadOnlyList<PatchNoteLine> Parse(string markdown) {
        var lines = new List<PatchNoteLine>();
        var paragraph = new StringBuilder();
        PatchNoteLine? bullet = null;
        void Flush() {
            if (bullet != null) lines.Add(bullet with { Text = Inline(bullet.Text) });
            if (paragraph.Length != 0) lines.Add(new(PatchNoteKind.Paragraph, Inline(paragraph.ToString())));
            bullet = null;
            paragraph.Clear();
        }
        foreach (string raw in markdown.Replace("\r\n", "\n").Split('\n')) {
            string line = raw.TrimEnd();
            string text = line.TrimStart();
            int indent = line.Length - text.Length;
            if (text.Length == 0) {
                Flush();
            } else if (indent == 0 && text.StartsWith("### ")) {
                Flush();
                lines.Add(new(PatchNoteKind.Section, Inline(text[4..])));
            } else if (indent == 0 && text.StartsWith("## ")) {
                Flush();
                lines.Add(new(PatchNoteKind.Section, Inline(text[3..])));
            } else if (indent == 0 && text.StartsWith("# ")) {
                Flush();
                lines.Add(new(PatchNoteKind.Title, Inline(text[2..])));
            } else if (text.StartsWith("- ") || text.StartsWith("* ")) {
                Flush();
                bullet = new(PatchNoteKind.Bullet, text[2..], indent / 2);
            } else if (bullet != null && indent > 0) {
                bullet = bullet with { Text = bullet.Text + " " + text };
            } else {
                if (bullet != null) Flush();
                paragraph.Append(paragraph.Length == 0 ? "" : " ").Append(text);
            }
        }
        Flush();
        return lines;
    }
}
