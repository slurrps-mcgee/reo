using Avalonia.Automation.Peers;
using Avalonia.Automation.Provider;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.VisualTree;

namespace Outbreak.Launcher.Desktop;

// Controller navigation (Steam Deck, TV): GamepadNavigator turns any connected controller into
// focus commands for the launcher window in front. The D-pad or the left stick moves the focus to
// the nearest control in that direction; on a slider left and right change its value, and in an
// open list up and down pick an entry. A presses the focused control (a button, a switch, a list,
// a section), B closes an open list or a dialog, or goes back to Play; LB and RB go to the
// previous or next section. While a game runs, or Controls waits for a button to bind, the
// controller is left to them.
public partial class MainWindow {
    static readonly string[] Sections =
        { "Play", "Graphics", "Audio", "GameOptions", "Controller", "Saves", "Coop", "Mods",
          "Cheats", "TexturePacks", "Setup", "Launcher", "Logs", "Developer" };
    readonly GamepadNavigator gamepadNavigator = new();
    bool gamepadNavigating;

    void PollGamepadNavigation(bool running) {
        var window = (Application.Current?.ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?
                     .Windows.FirstOrDefault(w => w.IsActive);
        if (window == null || running || launching || captureTarget.Length != 0) {
            if (gamepadNavigating) gamepadNavigator.Reset();
            gamepadNavigating = false;
            return;
        }
        gamepadNavigating = true;
        foreach (var command in gamepadNavigator.Step(controller.NavigationState(), Environment.TickCount64))
            RunNavigation(window, command);
    }

    internal void RunNavigation(Window window, NavigationCommand command) {
        var focus = window.FocusManager;
        if (focus == null) return;
        var focused = focus.GetFocusedElement() as Control;
        if (focused != null && !focused.IsEffectivelyVisible) focused = null;
        switch (command) {
            case NavigationCommand.Up or NavigationCommand.Down or NavigationCommand.Left or NavigationCommand.Right:
                bool vertical = command is NavigationCommand.Up or NavigationCommand.Down;
                int step = command is NavigationCommand.Down or NavigationCommand.Right ? 1 : -1;
                if (focused is ComboBox { IsDropDownOpen: true } list) {
                    if (vertical && list.ItemCount > 0)
                        list.SelectedIndex = Math.Clamp(list.SelectedIndex + step, 0, list.ItemCount - 1);
                    return;
                }
                if (focused is Slider slider && !vertical) {
                    double change = slider.SmallChange > 0 ? slider.SmallChange : (slider.Maximum - slider.Minimum) / 20;
                    slider.Value = Math.Clamp(slider.Value + step * change, slider.Minimum, slider.Maximum);
                    return;
                }
                if (focused == null) { FocusStart(window); return; }
                MoveFocus(window, focused, command);
                break;
            case NavigationCommand.Accept:
                if (focused == null) FocusStart(window);
                else Press(focused);
                break;
            case NavigationCommand.Back:
                if (focused is ComboBox { IsDropDownOpen: true } open) open.IsDropDownOpen = false;
                else if (window != this) window.Close();
                else if (currentPage != "Play") { ShowPage("Play"); NavPlay.Focus(NavigationMethod.Directional); }
                break;
            case NavigationCommand.PreviousSection or NavigationCommand.NextSection:
                if (window == this) MoveSection(command == NavigationCommand.NextSection ? 1 : -1);
                break;
        }
    }

    // The nearest control in that direction (GamepadNavigator.Nearest), among the ones a click or
    // Tab could reach: shown, enabled and focusable, not parts of another such control.
    static void MoveFocus(Window window, Control from, NavigationCommand direction) {
        NavRect? Bounds(Control control) =>
            control.TranslatePoint(default, window) is { } at && control.Bounds.Width > 0 && control.Bounds.Height > 0
                ? new NavRect(at.X, at.Y, control.Bounds.Width, control.Bounds.Height) : null;
        if (Bounds(from) is not { } origin) return;
        var candidates = new List<(Control Control, NavRect Bounds)>();
        foreach (var visual in window.GetVisualDescendants()) {
            if (visual is not Control { Focusable: true, IsEffectivelyVisible: true, IsEffectivelyEnabled: true } control ||
                ReferenceEquals(control, from) || control is ScrollViewer ||
                !KeyboardNavigation.GetIsTabStop(control) ||
                control.TemplatedParent is Control { Focusable: true } ||
                Bounds(control) is not { } bounds) continue;
            candidates.Add((control, bounds));
        }
        int next = GamepadNavigator.Nearest(origin, candidates.Select(c => c.Bounds).ToList(), direction);
        if (next < 0) return;
        candidates[next].Control.Focus(NavigationMethod.Directional);
        candidates[next].Control.BringIntoView();
    }

    // The section's button in the sidebar, or a dialog's first control.
    void FocusStart(Window window) {
        if (window == this && FindName("Nav" + (currentPage.Length == 0 ? "Play" : currentPage)) is Button section) {
            section.Focus(NavigationMethod.Directional);
            return;
        }
        (window.FocusManager?.FindFirstFocusableElement() as InputElement)?.Focus(NavigationMethod.Directional);
    }

    void MoveSection(int step) {
        var open = Sections.Where(page => FindName("Nav" + page) is Button { IsEnabled: true, IsEffectivelyVisible: true }).ToList();
        if (open.Count == 0) return;
        int index = open.IndexOf(currentPage);
        string next = open[((index < 0 ? 0 : index + step) % open.Count + open.Count) % open.Count];
        ShowPage(next);
        ((Button)FindName("Nav" + next)).Focus(NavigationMethod.Directional);
    }

    // What a click or Space would do, through the control's own automation support.
    static void Press(Control control) {
        if (control is ComboBox list) { list.IsDropDownOpen = !list.IsDropDownOpen; return; }
        if (control is RadioButton radio) { radio.IsChecked = true; return; }
        var peer = ControlAutomationPeer.CreatePeerForElement(control);
        if (peer.GetProvider<IToggleProvider>() is { } toggle) toggle.Toggle();
        else if (peer.GetProvider<IInvokeProvider>() is { } invoke) invoke.Invoke();
        else if (peer.GetProvider<ISelectionItemProvider>() is { } item) item.Select();
        else if (peer.GetProvider<IExpandCollapseProvider>() is { } expander) {
            if (control is Expander { IsExpanded: true }) expander.Collapse(); else expander.Expand();
        }
    }
}
