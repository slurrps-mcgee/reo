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
        ControlLayoutHint.Text = !modern ? "The original PS2 buttons, as mapped on the Button map tab."
            : ControlLayout.ModernSummary;
    }

    void ControlLayoutChanged(object? sender, SelectionChangedEventArgs e) {
        if (!initialized || controlLayoutUpdating) return;
        settings.ControlLayout = ControlLayoutPicker.SelectedIndex == 1 ? ControlLayout.Modern : ControlLayout.Original;
        settings.SprintToggle = SprintPicker.SelectedIndex != 1;
        UpdateControlLayoutHint();
        SaveInputPreferences();
    }
}
