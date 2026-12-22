using Avalonia.Controls.Primitives;

namespace Outbreak.Launcher.Desktop;

// The "?" setup guide (SetupGuide.cs): how to set up File #1 or File #2 with Choose ISO and
// Build game. The sidebar's ? button opens it, and it opens by itself on the first start.
public partial class MainWindow {
    internal Window? setupGuideWindow;

    void ShowSetupGuide(object? sender, RoutedEventArgs e) => OpenSetupGuide();

    internal void OpenSetupGuide() {
        if (setupGuideWindow != null) {
            setupGuideWindow.Activate();
            return;
        }
        setupGuideWindow = CreateSetupGuideWindow(SetupGuide.Sections(OperatingSystem.IsWindows(), Playable("file2")));
        setupGuideWindow.Closed += (_, _) => setupGuideWindow = null;
        setupGuideWindow.Show(this);
    }

    // First start: no disc chosen yet and the guide never shown. Not for a shortcut's --play, a
    // capture or check run, or a game RecompLauncher set up (its Easy Setup already asked for the disc).
    internal bool ShouldOpenSetupGuide() =>
        !settings.SetupGuideSeen && !staticCapture && Environment.GetEnvironmentVariable("RECOMPLAUNCHER") != "1" &&
        !args.Any(a => a is "--play" or "--screenshot" or "--smoke-launch" or "--probe-controller" || a.StartsWith("--test-")) &&
        string.IsNullOrEmpty(settings.GetIso("file1")) && string.IsNullOrEmpty(settings.GetIso("file2"));

    // The guide's button names are the Play page's own (NextStepActionLabel, PlayButtonLabel).
    internal bool SetupGuideLabelsMatch() =>
        NextStepActionLabel(NextAction.ChooseIso, false) == SetupGuide.ChooseIso &&
        NextStepActionLabel(NextAction.Build, false) == SetupGuide.Build &&
        PlayButtonLabel == SetupGuide.Play(settings.Game.Id == "file2" ? "File #2" : "File #1");

    void OpenSetupGuideOnFirstStart() {
        if (!ShouldOpenSetupGuide()) return;
        settings.SetupGuideSeen = true;
        try { settings.Save(); }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException) {
            System.Diagnostics.Debug.WriteLine(error);
        }
        OpenSetupGuide();
    }

    static Window CreateSetupGuideWindow(IReadOnlyList<SetupGuide.Section> sections) {
        var text = VisualPalette.Brush(Palette.Text);
        var muted = VisualPalette.Brush(Palette.TextMuted);
        var accent = VisualPalette.Brush(Palette.Accent);
        var content = new StackPanel { Margin = new Thickness(28, 24, 28, 24) };
        TextBlock Line(string value, double size, IBrush brush, Thickness margin, FontWeight? weight = null) =>
            new() { Text = value, FontSize = size, LineHeight = size * 1.45, Foreground = brush, Margin = margin,
                    TextWrapping = TextWrapping.Wrap, FontWeight = weight ?? FontWeight.Normal };
        content.Children.Add(Line(SetupGuide.Title, 26, text, new Thickness(0, 0, 0, 8)));
        content.Children.Add(Line(SetupGuide.Intro, 16, muted, new Thickness(0, 0, 0, 4)));
        foreach (var section in sections) {
            content.Children.Add(Line(section.Heading, 21, accent, new Thickness(0, 22, 0, 2)));
            content.Children.Add(Line(section.Note, 15, muted, new Thickness(0, 0, 0, 8)));
            int number = 0;
            foreach (var step in section.Steps) {
                var row = new Grid { ColumnDefinitions = new("40,*"), Margin = new Thickness(0, 6, 0, 6) };
                var badge = new Border {
                    Width = 28, Height = 28, CornerRadius = new CornerRadius(14), BorderBrush = accent,
                    BorderThickness = new Thickness(1.5), VerticalAlignment = VerticalAlignment.Top,
                    HorizontalAlignment = HorizontalAlignment.Left,
                    Child = new TextBlock { Text = section.Steps.Count > 1 ? (++number).ToString() : "!",
                                            Foreground = accent, FontSize = 15, FontWeight = FontWeight.SemiBold,
                                            HorizontalAlignment = HorizontalAlignment.Center,
                                            VerticalAlignment = VerticalAlignment.Center } };
                var words = new StackPanel();
                words.Children.Add(Line(step.Heading, 17, text, new Thickness(0, 2, 0, 2), FontWeight.SemiBold));
                words.Children.Add(Line(step.Detail, 15, muted, new Thickness(0)));
                Grid.SetColumn(words, 1);
                row.Children.Add(badge);
                row.Children.Add(words);
                content.Children.Add(row);
            }
        }
        content.Children.Add(Line(SetupGuide.Footer, 14, muted, new Thickness(0, 20, 0, 0)));
        var scroll = new ScrollViewer { Name = "SetupGuideScroll", Content = content,
                                        HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled,
                                        VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        var close = new Button { Name = "SetupGuideClose", Content = "Got it", MinWidth = 96,
                                 HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 12, 24, 18) };
        var layout = new DockPanel();
        DockPanel.SetDock(close, Dock.Bottom);
        layout.Children.Add(close);
        layout.Children.Add(new Border { BorderBrush = VisualPalette.Brush(Palette.Text, Palette.Divider),
                                         BorderThickness = new Thickness(0, 0, 0, 1), Child = scroll });
        var window = new Window { Title = SetupGuide.Title, Width = 720, Height = 680, MinWidth = 420, MinHeight = 320,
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
