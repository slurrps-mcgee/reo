namespace Outbreak.Launcher;

// Controls > Control layout: Original (the PS2 buttons as mapped on the Button map tab) or
// Modern (runtime/input/modern_layout.h: LT aim, RT fire, A interact, L3 sprint, R3 camera...).
// Modern translates controllers only, whatever the input device: the keyboard (which works
// alongside controllers on Linux) keeps its own bindings.
public static class ControlLayout {
    public const string Original = "original", Modern = "modern";
    public static readonly string[] Layouts = { Original, Modern };

    public static string Resolved(string? layout) => layout == Modern ? Modern : Original;

    // Game switches: REO_CONTROL_LAYOUT=modern and REO_SPRINT=toggle|hold. The game translates
    // only controller input, so these are set for any input device (Linux plays a controller
    // with Keyboard selected).
    public static Dictionary<string, string> Environment(Settings settings, string deviceKind) {
        _ = deviceKind;
        var environment = new Dictionary<string, string>();
        if (Resolved(settings.ControlLayout) != Modern) return environment;
        environment["REO_CONTROL_LAYOUT"] = Modern;
        environment["REO_SPRINT"] = settings.SprintToggle ? "toggle" : "hold";
        return environment;
    }

    // The Modern layout, as shown under the selector.
    public const string ModernSummary =
        "LT aim (hold still: Kevin's Pot-Shot) · RT fire (alone: aims at the nearest enemy, then one shot or swing) · A interact · " +
        "B cancel · X reload · Y items · Start map · Back pause (then RB: Modern settings; hold: ad-lib) · RB aim at nearest enemy · " +
        "LB switch target (aiming) or change call · L3 sprint · R3 camera behind you (hold: third/first person) · D-pad calls · " +
        "right stick camera (fixed camera: aims while aiming). Made for the third and first person camera; with the fixed camera, " +
        "Original is recommended. Keyboard keys keep their own bindings.";
}
