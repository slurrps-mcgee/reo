namespace Outbreak.Launcher.Desktop;

// Controls > Camera: fixed, third-person or first-person camera and its options
// (launcher/ModernCamera.cs).
public partial class MainWindow {
    bool modernCameraUpdating;

    void InitializeModernCamera() {
        modernCameraUpdating = true;
        var o = settings.ModernCamera.Clamped();
        ModernCameraMode.SelectedIndex = Math.Max(0, Array.IndexOf(ModernCameraOptions.Modes, o.Mode));
        ModernCameraMouse.IsChecked = o.MouseLook;
        ModernCameraInvert.IsChecked = o.InvertY;
        ModernCameraCrosshair.IsChecked = o.Crosshair;
        ModernCameraMouseSensitivity.Value = o.MouseSensitivity;
        ModernCameraStickSpeed.Value = o.StickSpeed;
        ModernCameraDistance.Value = o.Distance;
        ModernCameraShoulder.Value = o.Shoulder;
        ModernCameraSide.SelectedIndex = o.ShoulderSide == "left" ? 1 : 0;
        ModernCameraHeight.Value = o.Height;
        ModernCameraFov.Value = o.Fov;
        ModernCameraAimFov.Value = o.AimFov;
        ModernCameraFollow.IsChecked = o.Follow;
        ModernCameraMoveAiming.IsChecked = o.MoveWhileAiming;
        modernCameraUpdating = false;
        UpdateModernCameraLabels();
    }

    void UpdateModernCameraLabels() {
        ModernCameraMouseLabel.Text = $"Mouse sensitivity: {(int)ModernCameraMouseSensitivity.Value}%";
        ModernCameraStickLabel.Text = $"Stick look speed: {(int)ModernCameraStickSpeed.Value}%";
        ModernCameraDistanceLabel.Text = $"Distance: {(int)ModernCameraDistance.Value}";
        ModernCameraShoulderLabel.Text = $"Shoulder offset: {(int)ModernCameraShoulder.Value}";
        ModernCameraHeightLabel.Text = $"Height: {(int)ModernCameraHeight.Value}";
        ModernCameraFovLabel.Text = $"Field of view: {(int)ModernCameraFov.Value}°";
        ModernCameraAimFovLabel.Text = $"Aiming field of view: {(int)ModernCameraAimFov.Value}°";
        string mode = SelectedCameraMode();
        bool enabled = mode != ModernCameraOptions.Fixed;
        ModernCameraModeHint.Text = mode switch {
            ModernCameraOptions.ThirdPerson => "Over-the-shoulder camera that follows the character, played with the Modern control layout. R3 (X) puts it behind the character; holding R3, or Z on the keyboard, switches to first person.",
            ModernCameraOptions.FirstPerson => "Experimental: view from the character's eyes, played with the Modern control layout. Aiming can look rough while the game's arm and gun poses are being matched to the camera. While aiming, the hands and gun sit in the lower right. Holding R3, or Z on the keyboard, switches to third person.",
            _ => "The game's original fixed camera angles, played with the Original controls or the Hybrid control layout (Modern's buttons, moving toward the direction you push on screen instead of tank turns): choose under Control layout. In game, PAUSE (Back) > MODERN SETTINGS switches camera without leaving play."
        };
        foreach (var control in new Avalonia.Controls.Control[] {
                     ModernCameraMouse, ModernCameraInvert, ModernCameraCrosshair, ModernCameraMouseSensitivity,
                     ModernCameraStickSpeed, ModernCameraDistance, ModernCameraShoulder, ModernCameraSide,
                     ModernCameraHeight, ModernCameraFov, ModernCameraAimFov, ModernCameraFollow, ModernCameraMoveAiming })
            control.IsEnabled = enabled;
        ModernCameraMouseSensitivity.IsEnabled = enabled && ModernCameraMouse.IsChecked == true;
        string game = settings.Game.Id is "file2" ? "file2" : "file1";
        string exe = game == "file2" ? settings.SecondExe : settings.Exe;
        bool supported = ModernCamera.Supported(exe);
        ModernCameraSupport.Text = supported ? ""
            : $"The installed {(game == "file2" ? "File #2" : "File #1")} build does not include the modern camera yet; the original camera is used.";
        ModernCameraSupport.IsVisible = enabled && !supported;
    }

    string SelectedCameraMode() {
        int index = ModernCameraMode.SelectedIndex;
        return index >= 0 && index < ModernCameraOptions.Modes.Length ? ModernCameraOptions.Modes[index] : ModernCameraOptions.Fixed;
    }

    void SaveModernCamera() {
        var previous = settings.ModernCamera;
        settings.ModernCamera = new ModernCameraOptions {
            // Fixed keeps the last modern view so switching back restores it.
            View = previous.View,
            Mode = SelectedCameraMode(),
            MouseLook = ModernCameraMouse.IsChecked == true,
            InvertY = ModernCameraInvert.IsChecked == true,
            Crosshair = ModernCameraCrosshair.IsChecked == true,
            MouseSensitivity = (int)Math.Round(ModernCameraMouseSensitivity.Value),
            StickSpeed = (int)Math.Round(ModernCameraStickSpeed.Value),
            Distance = (int)Math.Round(ModernCameraDistance.Value),
            Shoulder = (int)Math.Round(ModernCameraShoulder.Value),
            ShoulderSide = ModernCameraSide.SelectedIndex == 1 ? "left" : "right",
            Height = (int)Math.Round(ModernCameraHeight.Value),
            Fov = (int)Math.Round(ModernCameraFov.Value),
            AimFov = (int)Math.Round(ModernCameraAimFov.Value),
            Follow = ModernCameraFollow.IsChecked == true,
            MoveWhileAiming = ModernCameraMoveAiming.IsChecked == true
        }.Clamped();
        ShowControlLayoutForCamera();  // the camera picks the layout: Modern, or the Fixed camera's choice
        SaveInputPreferences();
    }

    void ModernCameraChanged(object? sender, RoutedEventArgs e) {
        if (!initialized || modernCameraUpdating) return;
        UpdateModernCameraLabels();
        SaveModernCamera();
    }

    void ModernCameraSliderChanged(object? sender, Avalonia.Controls.Primitives.RangeBaseValueChangedEventArgs e) {
        if (!initialized || modernCameraUpdating) return;
        UpdateModernCameraLabels();
        SaveModernCamera();
    }

    void ModernCameraViewChanged(object? sender, SelectionChangedEventArgs e) {
        if (!initialized || modernCameraUpdating) return;
        UpdateModernCameraLabels();
        SaveModernCamera();
    }

    void ResetModernCamera(object? sender, RoutedEventArgs e) {
        // The camera mode is a choice, not a tuning value: reset keeps it.
        string mode = settings.ModernCamera.Mode;
        settings.ModernCamera = new ModernCameraOptions { Mode = mode };
        InitializeModernCamera();
        SaveInputPreferences();
    }

    void ShowModernCamera(object? sender, RoutedEventArgs e) {
        CancelCapture(sender, e);
        InputBindingsPanel.Visibility = Visibility.Collapsed;
        InputLayoutPanel.Visibility = Visibility.Collapsed;
        ModernCameraPanel.Visibility = Visibility.Visible;
        ModernCameraTab.BorderBrush = VisualPalette.Brush(Palette.Accent);
        BindingsTab.BorderBrush = VisualPalette.Brush(Palette.Text, Palette.Divider);
        LayoutTab.BorderBrush = VisualPalette.Brush(Palette.Text, Palette.Divider);
        UpdateModernCameraLabels();
    }
}
