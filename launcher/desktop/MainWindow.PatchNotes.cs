using System.Diagnostics;
using Avalonia.Controls.Primitives;

namespace Outbreak.Launcher.Desktop;

// Patch notes: the embedded PATCH_NOTES.md under this launcher's version, in a scrolling window over
// the launcher. Older versions' notes are on the Releases page (Older versions).
public partial class MainWindow {
    internal Window? patchNotesWindow;

    void ShowPatchNotes(object? sender, RoutedEventArgs e) {
        if (patchNotesWindow != null) {
            patchNotesWindow.Activate();
            return;
        }
        string text;
        try {
            text = PatchNotes.Load();
        } catch (IOException error) {
            Status.Text = "The patch notes could not be opened: " + error.Message;
            return;
        }
        patchNotesWindow = CreatePatchNotesWindow(PatchNotes.ForVersion(text, Updates.BuildLabel(root)));
        patchNotesWindow.Closed += (_, _) => patchNotesWindow = null;
        patchNotesWindow.Show(this);
    }

    static Window CreatePatchNotesWindow(IReadOnlyList<PatchNoteLine> lines) {
        var text = VisualPalette.Brush(Palette.Text);
        var muted = VisualPalette.Brush(Palette.TextMuted);
        var accent = VisualPalette.Brush(Palette.Accent);
        var content = new StackPanel { Margin = new Thickness(28, 24, 28, 24) };
        foreach (var line in lines) {
            var block = new TextBlock { Text = line.Text, TextWrapping = TextWrapping.Wrap, Foreground = text,
                                        FontSize = 16, LineHeight = 24 };
            switch (line.Kind) {
            case PatchNoteKind.Title:
                block.FontSize = 26;
                block.LineHeight = 34;
                block.Margin = new Thickness(0, 0, 0, 10);
                break;
            case PatchNoteKind.Release:
                block.FontSize = 21;
                block.LineHeight = 28;
                block.Foreground = accent;
                block.Margin = new Thickness(0, content.Children.Count == 0 ? 0 : 22, 0, 6);
                break;
            case PatchNoteKind.Section:
                block.FontSize = 17;
                block.FontWeight = FontWeight.SemiBold;
                block.Margin = new Thickness(0, 16, 0, 4);
                break;
            case PatchNoteKind.Paragraph:
                block.Foreground = muted;
                block.Margin = new Thickness(0, 4, 0, 6);
                break;
            case PatchNoteKind.Bullet:
                var row = new Grid { ColumnDefinitions = new("18,*"), Margin = new Thickness(line.Indent * 18, 3, 0, 3) };
                row.Children.Add(new TextBlock { Text = "•", Foreground = accent, FontSize = 16, LineHeight = 24 });
                Grid.SetColumn(block, 1);
                row.Children.Add(block);
                content.Children.Add(row);
                continue;
            }
            content.Children.Add(block);
        }
        var scroll = new ScrollViewer { Name = "PatchNotesScroll", Content = content,
                                        HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled,
                                        VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        var close = new Button { Content = "Close", MinWidth = 96, HorizontalAlignment = HorizontalAlignment.Right,
                                 Margin = new Thickness(0, 12, 24, 18) };
        var older = new Button { Name = "PatchNotesOlder", Content = "Older versions", MinWidth = 96,
                                 Margin = new Thickness(24, 12, 0, 18) };
        ToolTip.SetTip(older, "Notes for earlier versions, on the Releases page");
        older.Click += (_, _) => {
            try { Process.Start(new ProcessStartInfo(Updates.ReleasesPage) { UseShellExecute = true }); }
            catch (Exception error) when (error is System.ComponentModel.Win32Exception or InvalidOperationException) { }
        };
        var bar = new Grid { ColumnDefinitions = new("Auto,*,Auto") };
        Grid.SetColumn(close, 2);
        bar.Children.Add(older);
        bar.Children.Add(close);
        var layout = new DockPanel();
        DockPanel.SetDock(bar, Dock.Bottom);
        layout.Children.Add(bar);
        layout.Children.Add(new Border { BorderBrush = VisualPalette.Brush(Palette.Text, Palette.Divider),
                                         BorderThickness = new Thickness(0, 0, 0, 1), Child = scroll });
        var window = new Window { Title = "Patch notes", Width = 760, Height = 640, MinWidth = 420, MinHeight = 320,
                                  WindowStartupLocation = WindowStartupLocation.CenterOwner, Content = layout,
                                  Background = VisualPalette.Brush(Palette.Background), Foreground = text,
                                  FontSize = 16, ShowInTaskbar = false };
        window.Bind(TemplatedControl.FontFamilyProperty, window.GetResourceObservable("GameDisplayFont"));
        close.Click += (_, _) => window.Close();
        window.KeyDown += (_, e) => { if (e.Key == Key.Escape) window.Close(); };
        window.Opened += (_, _) => close.Focus();
        return window;
    }
}
