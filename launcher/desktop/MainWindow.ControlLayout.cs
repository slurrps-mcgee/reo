namespace Outbreak.Launcher.Desktop;

// Controls > Control layout: Original, Modern or Hybrid buttons, and Modern's L3 sprint (ControlLayout.cs).
public partial class MainWindow {
    bool controlLayoutUpdating;

    void InitializeControlLayout() {
        controlLayoutUpdating = true;
        SprintPicker.SelectedIndex = settings.SprintToggle ? 0 : 1;
        controlLayoutUpdating = false;
        ShowControlLayoutForCamera();
    }

    // The camera decides the layouts on offer (ControlLayout.Offered): Third and First person play
    // Modern, so the picker shows it and cannot change; the Fixed camera offers Original and Hybrid.
    // Called after the camera changes here or in game.
    void ShowControlLayoutForCamera() {
        ControlLayout.Sync(settings);
        bool modernCamera = settings.ModernCamera.Enabled;
        controlLayoutUpdating = true;
        for (int i = 0; i < ControlLayout.Layouts.Length && i < ControlLayoutPicker.Items.Count; i++)
            if (ControlLayoutPicker.Items[i] is ComboBoxItem item)
                item.IsEnabled = ControlLayout.Offered(ControlLayout.Layouts[i], modernCamera);
        ControlLayoutPicker.SelectedIndex = Array.IndexOf(ControlLayout.Layouts, settings.ControlLayout);
        ControlLayoutPicker.IsEnabled = !modernCamera;
        ControlLayoutCameraNote.Text = modernCamera
            ? "The third and first person cameras play with the Modern layout. Choose the Fixed camera for Original or Hybrid."
            : "The fixed camera plays with Original or Hybrid. Choosing the third or first person camera switches to Modern.";
        controlLayoutUpdating = false;
        UpdateControlLayoutHint();
    }

    // The picker's items are in ControlLayout.Layouts order: Original, Modern, Hybrid.
    string SelectedControlLayout() =>
        ControlLayout.Layouts[Math.Clamp(ControlLayoutPicker.SelectedIndex, 0, ControlLayout.Layouts.Length - 1)];

    void UpdateControlLayoutHint() {
        string layout = SelectedControlLayout();
        SprintPicker.IsEnabled = ControlLayout.UsesModernButtons(layout);
        ControlLayoutHint.Text = layout == ControlLayout.Hybrid ? ControlLayout.HybridSummary
                               : layout == ControlLayout.Modern ? ControlLayout.ModernSummary : ControlLayout.OriginalSummary;
        KeyboardMovementNote.Text = (layout == ControlLayout.Hybrid
            ? "With Hybrid and the Fixed camera, the D-pad keys move toward the direction you press on screen (no tank turns). "
            : "D-pad keys use tank controls. ") + "Assigning a key clears its previous keyboard binding.";
        BuildControlGuide(layout);
        RefreshBindingTips();
    }

    // Button map: hovering a binding shows what that button does in the chosen layout.
    string BindingTip(string id, string label, string source) {
        string layout = SelectedControlLayout();
        string? action = ControlLayout.ButtonAction(layout, id, controller.SelectedDevice.Kind == "keyboard");
        return label + ": " + source + (action == null ? "" : "\n" + ControlLayout.Name(layout) + ": " + action);
    }

    void RefreshBindingTips() {
        foreach (var (id, button) in bindingButtons) {
            var label = InputMapping.Actions.FirstOrDefault(a => a.Id == id).Label ??
                        InputMapping.Camera.FirstOrDefault(a => a.Id == id).Label ?? id;
            string source = bindingValues.TryGetValue(id, out var value) ? value.Text ?? "" : button.Content as string ?? "";
            ToolTip.SetTip(button, BindingTip(id, label, source));
        }
    }

    // Button map tab: what each button does in the chosen layout, how to do every move, and each
    // character's special action (ControlLayout.Buttons / Moves / Specials).
    void BuildControlGuide(string layout) {
        const string xboxNames = "Controller buttons by their Xbox names (on a PlayStation controller A is Cross, B Circle, " +
                                 "X Square, Y Triangle, LB/RB L1/R1, LT/RT L2/R2). ";
        ControlGuideTitle.Text = layout == ControlLayout.Hybrid ? "How to play: Hybrid layout"
                               : layout == ControlLayout.Modern ? "How to play: Modern layout" : "How to play: Original layout";
        ControlGuideNote.Text = layout == ControlLayout.Hybrid
            ? xboxNames + "As it plays with the fixed camera, while you control the character; with the third and first " +
              "person camera Hybrid is the Modern layout. Menus and cutscenes use the original buttons. Keyboard keys keep " +
              "the bindings above, and the movement keys move by screen direction too."
            : layout == ControlLayout.Modern
            ? xboxNames + "Modern applies with the third and first person camera while you control the character; the " +
              "fixed camera, menus and cutscenes use the original buttons. Keyboard keys keep the bindings above."
            : "PS2 buttons, with the controller button each is mapped to by default in brackets. The bindings above change " +
              "which button or key presses each one.";
        Fill(ControlGuideButtons, ControlLayout.Buttons(layout), 190);
        Fill(ControlGuideMoves, ControlLayout.Moves(layout), 190);
        Fill(ControlGuideSpecials, ControlLayout.Specials(layout), 190);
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
        string chosen = SelectedControlLayout();
        // Only the Fixed camera has a choice; anything not on offer goes back to what the camera plays.
        if (!settings.ModernCamera.Enabled && ControlLayout.Offered(chosen, false)) settings.FixedCameraLayout = chosen;
        settings.SprintToggle = SprintPicker.SelectedIndex != 1;
        ShowControlLayoutForCamera();
        SaveInputPreferences();
    }
}
