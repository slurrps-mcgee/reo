namespace Outbreak.Launcher;

internal static class PatchNotesTests {
    internal static void Run(Action<bool, string> check) {
        var lines = PatchNotes.Parse(
            "# Notes\r\n\r\nIntro that\nwraps.\n\n## v9.0.0\n\n### Fixes\n\n" +
            "- **Bold** and `code` and [a link](https://example.invalid)\n  continues here.\n" +
            "  - Nested item\n- Second\nAfter list.\n");
        check(lines.Select(l => l.Kind).SequenceEqual(new[] {
                  PatchNoteKind.Title, PatchNoteKind.Paragraph, PatchNoteKind.Release, PatchNoteKind.Section,
                  PatchNoteKind.Bullet, PatchNoteKind.Bullet, PatchNoteKind.Bullet, PatchNoteKind.Paragraph }),
              "Patch notes: headings, bullets and paragraphs are recognised in order");
        check(lines[1].Text == "Intro that wraps.", "Patch notes: paragraph lines join");
        check(lines[4].Text == "Bold and code and a link continues here." && lines[4].Indent == 0,
              "Patch notes: inline markup is plain text and wrapped bullet lines join");
        check(lines[5] is { Text: "Nested item", Indent: 1 }, "Patch notes: nested bullets keep their level");

        string shipped = PatchNotes.Load();
        var notes = PatchNotes.Parse(shipped);
        string current = "v" + Updates.DefaultVersion;
        check(notes.FirstOrDefault(l => l.Kind == PatchNoteKind.Release)?.Text.StartsWith(current) == true,
              "Patch notes: the first release section is this launcher's version " + current);
        check(notes.Count(l => l.Kind == PatchNoteKind.Bullet) >= 20,
              "Patch notes: the embedded notes have content");
        check(!notes.Any(l => l.Text.Contains("**") || l.Text.Contains('`')),
              "Patch notes: no Markdown markers reach the window");
    }
}
