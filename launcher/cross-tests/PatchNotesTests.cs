namespace Outbreak.Launcher;

internal static class PatchNotesTests {
    internal static void Run(Action<bool, string> check) {
        var lines = PatchNotes.Parse(
            "# Notes\r\n\r\nIntro that\nwraps.\n\n## Fixes\n\n### Online\n\n" +
            "- **Bold** and `code` and [a link](https://example.invalid)\n  continues here.\n" +
            "  - Nested item\n- Second\nAfter list.\n");
        check(lines.Select(l => l.Kind).SequenceEqual(new[] {
                  PatchNoteKind.Title, PatchNoteKind.Paragraph, PatchNoteKind.Section, PatchNoteKind.Section,
                  PatchNoteKind.Bullet, PatchNoteKind.Bullet, PatchNoteKind.Bullet, PatchNoteKind.Paragraph }),
              "Patch notes: headings, bullets and paragraphs are recognised in order");
        check(lines[1].Text == "Intro that wraps.", "Patch notes: paragraph lines join");
        check(lines[4].Text == "Bold and code and a link continues here." && lines[4].Indent == 0,
              "Patch notes: inline markup is plain text and wrapped bullet lines join");
        check(lines[5] is { Text: "Nested item", Indent: 1 }, "Patch notes: nested bullets keep their level");
        // The notes carry no version: the window heads them with the launcher's own (Updates.BuildLabel).
        var headed = PatchNotes.ForVersion("Intro.\n\n## Fixes\n\n- One\n", "2.0.0-alpha.2");
        check(headed.Select(l => (l.Kind, l.Text)).SequenceEqual(new[] {
                  (PatchNoteKind.Release, "v2.0.0-alpha.2"), (PatchNoteKind.Paragraph, "Intro."),
                  (PatchNoteKind.Section, "Fixes"), (PatchNoteKind.Bullet, "One") }),
              "Patch notes: the launcher's version heads the notes");
        check(PatchNotes.ForVersion("- One", "v2.0.0")[0].Text == "v2.0.0", "Patch notes: a version keeps one v");

        string shipped = PatchNotes.Load();
        var notes = PatchNotes.Parse(shipped);
        // PATCH_NOTES.md is the next release's notes only, rewritten for each release.
        check(!System.Text.RegularExpressions.Regex.IsMatch(shipped, @"(?m)^#{1,6}\s+v?\d+\.\d+\.\d+"),
              "Patch notes: the embedded notes have no version headings");
        check(notes.Any(l => l.Kind == PatchNoteKind.Bullet),
              "Patch notes: the embedded notes have content");
        check(!notes.Any(l => l.Text.Contains("**") || l.Text.Contains('`')),
              "Patch notes: no Markdown markers reach the window");
    }
}
