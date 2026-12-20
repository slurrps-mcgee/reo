namespace Outbreak.Launcher.Desktop;

// Controls > Control layout: Original or Modern buttons, and Modern's L3 sprint (ControlLayout.cs).
public partial class MainWindow {
    bool controlLayoutUpdating;

    void InitializeControlLayout() {
        controlLayoutUpdating = true;
        ControlLayoutPicker.SelectedIndex = ControlLayout.Resolved(settings.ControlLayout) == ControlLayout.Modern ? 1 : 0;
        SprintPicker.SelectedIndex = settings.SprintToggle ? 0 : 1;
        controlLayoutUpdating = false;
        UpdateControlLayoutHint();
    }

    void UpdateControlLayoutHint() {
        bool modern = ControlLayoutPicker.SelectedIndex == 1;
        SprintPicker.IsEnabled = modern;
        ControlLayoutHint.Text = modern ? ControlLayout.ModernSummary : ControlLayout.OriginalSummary;
        BuildControlGuide(modern);
    }

    // Button map tab: what each button does in the chosen layout, how to do every move, and each
    // character's special action (ControlLayout.Buttons / Moves / Specials).
    void BuildControlGuide(bool modern) {
        ControlGuideTitle.Text = modern ? "How to play: Modern layout" : "How to play: Original layout";
        ControlGuideNote.Text = modern
            ? "Controller buttons by their Xbox names (on a PlayStation controller A is Cross, B Circle, X Square, Y Triangle, " +
              "LB/RB L1/R1, LT/RT L2/R2). Modern applies with the third and first person camera while you control the " +
              "character; the fixed camera, menus and cutscenes use the original buttons. Keyboard keys keep the bindings above."
            : "PS2 buttons, with the controller button each is mapped to by default in brackets. The bindings above change " +
              "which button or key presses each one.";
        Fill(ControlGuideButtons, ControlLayout.Buttons(modern), 190);
        Fill(ControlGuideMoves, ControlLayout.Moves(modern), 190);
        Fill(ControlGuideSpecials, ControlLayout.Specials(modern), 190);
    }

    static void Fill(StackPanel panel, IReadOnlyList<ControlLayout.GuideRow> rows, double firstColumn) {
        panel.Children.Clear();
        foreach (var row in rows) {
            var grid = new Grid { Margin = new Thickness(0, 3, 0, 3) };
            grid.ColumnDefinitions.Add(new() { Width = new GridLength(firstColumn) });
            grid.ColumnDefinitions.Add(new());
            grid.Children.Add(new Rc1TextBlock { Text = row.Button, FontSize = 14, FontWeight = FontWeight.SemiBold,
                                                 TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 12, 0) });
            var action = new Rc1TextBlock { Text = row.Action, FontSize = 14, TextWrapping = TextWrapping.Wrap };
            Grid.SetColumn(action, 1);
            grid.Children.Add(action);
            panel.Children.Add(grid);
        }
    }

    void ControlLayoutChanged(object? sender, SelectionChangedEventArgs e) {
        if (!initialized || controlLayoutUpdating) return;
        settings.ControlLayout = ControlLayoutPicker.SelectedIndex == 1 ? ControlLayout.Modern : ControlLayout.Original;
        settings.SprintToggle = SprintPicker.SelectedIndex != 1;
        UpdateControlLayoutHint();
        SaveInputPreferences();
    }
}
