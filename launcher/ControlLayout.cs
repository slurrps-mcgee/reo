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

    // The layouts in one line each, as shown under the selector; the Button map tab has the guide.
    public const string ModernSummary =
        "Modern: LT aim · RT attack (alone: quick attack at the nearest enemy) · LT + B special action · RB forward stance · " +
        "A interact · B cancel · X reload · Y items · Start map · Back options (hold: ad-lib) · L3 sprint · R3 camera · D-pad calls. " +
        "Applies with the third and first person camera; the fixed camera plays with the Original controls. Keyboard keys keep " +
        "their own bindings. Every button is explained on the Button map tab.";
    public const string OriginalSummary =
        "Original: the PS2 buttons as mapped on the Button map tab, where every button is explained.";

    // The guide on the Button map tab: what each button does, how to do every move, and each
    // character's special action, for the chosen layout. Original names the PS2 button and, in
    // brackets, the controller button it is mapped to by default.
    public sealed record GuideRow(string Button, string Action);

    public static IReadOnlyList<GuideRow> Buttons(bool modern) => modern ? ModernButtons : OriginalButtons;
    public static IReadOnlyList<GuideRow> Moves(bool modern) => modern ? ModernMoves : OriginalMoves;
    public static IReadOnlyList<GuideRow> Specials(bool modern) => modern ? ModernSpecials : OriginalSpecials;

    static readonly GuideRow[] OriginalButtons = {
        new("Left stick / D-pad", "Move (tank controls: up walks forward, left and right turn); moves the cursor in menus"),
        new("Cross (A)", "Action: examine, open doors, climb, pick up, carry an injured partner. In a stance: attack"),
        new("Circle (B)", "Cancel, put a partner down. Held while moving: run. In a stance: special action"),
        new("Square (X)", "Ad-lib: your character speaks (hints, call-outs)"),
        new("Triangle (Y)", "Map"),
        new("Start", "Status screen: items, files, personal item. The game keeps running"),
        new("Select (Back)", "Options (pauses the game)"),
        new("R1 (RB)", "Hold: aim stance, facing the nearest enemy"),
        new("R2 (RT)", "Hold: forward stance, aiming where you face (break boxes and doors)"),
        new("L1 (LB)", "Reload. In a stance: switch target"),
        new("L2 (LT)", "Hold with the right stick or R3: the second set of calls"),
        new("Right stick", "Calls: up Go, down Come on, left Help, right Thanks"),
        new("R3", "Wait call"),
    };
    static readonly GuideRow[] OriginalMoves = {
        new("Attack", "Hold R1 or R2, then Cross. Up or down tilts the aim; Down + Cross attacks low"),
        new("Special action", "Hold R1 or R2, then Circle (each character's is listed below)"),
        new("Quick turn", "Down + Circle"),
        new("Run", "Hold Circle while moving"),
        new("Reload", "L1 (or Reload on the status screen)"),
        new("Kevin's Pot-Shot", "With the .45 Auto, hold R1 or R2 still until his stance steadies, then Cross"),
        new("Carry a partner", "Cross next to a downed partner; Circle puts them down"),
        new("Personal item", "Start, then choose it on the status screen"),
        new("Second set of calls", "Hold L2 and use the right stick or R3"),
    };
    static readonly GuideRow[] ModernButtons = {
        new("Left stick", "Move; the camera follows. Pulled back with B: quick turn"),
        new("L3", "Sprint (click to toggle until you stop, or hold; set under Control layout)"),
        new("Right stick", "Look around"),
        new("R3", "Tap: camera behind you. Hold: switch between third and first person"),
        new("D-pad", "Calls: up Go, down Come on, left Help, right Thanks"),
        new("LT", "Hold: aim stance. With Auto aim, the camera turns onto the nearest enemy"),
        new("RB", "Hold: forward stance, aiming where you face (the left stick tilts the aim)"),
        new("RT", "While aiming: attack. Alone: one quick attack at the nearest enemy"),
        new("LB", "While aiming: switch target. Tap: Wait call. Hold with the D-pad: the second set of calls"),
        new("A", "Interact: examine, open doors, climb, pick up, carry an injured partner; confirm"),
        new("B", "Cancel, put a partner down. Held while moving: run. While aiming: special action"),
        new("X", "Reload"),
        new("Y", "Status screen: items, files, personal item. The game keeps running"),
        new("Start", "Map"),
        new("Back", "Tap: options (pauses; MODERN SETTINGS or RB opens the Modern settings). Hold: ad-lib"),
    };
    static readonly GuideRow[] ModernMoves = {
        new("Attack", "Hold LT and aim with the camera, then RT. Or RT alone for a quick attack"),
        new("Special action", "Hold LT (or RB), then B (each character's is listed below)"),
        new("Quick turn", "Pull the left stick back and press B"),
        new("Run", "L3, or hold B while moving"),
        new("Low attack", "Hold LT and look down, then RT. Or hold RB, pull the left stick back, then RT"),
        new("Kevin's Pot-Shot", "With the .45 Auto, hold RB still until his stance steadies, then RT"),
        new("Carry a partner", "A next to a downed partner; B puts them down"),
        new("Personal item", "Y, then choose it on the status screen"),
        new("Second set of calls", "Hold LB and use the D-pad; LB + R3 is that set's Wait"),
        new("Menus and cutscenes", "The original buttons: A confirms, B cancels, the D-pad moves the cursor"),
    };
    static GuideRow[] SpecialRows(string stance, string button) => new GuideRow[] {
        new("Kevin Ryman", $"Kick: {stance}, then {button}"),
        new("Mark Wilkins", $"Guard: hold {stance} and press {button} repeatedly; blocks heavy hits"),
        new("Jim Chapman", $"Play dead: hold {stance} and hold {button}; enemies ignore him, the virus rises faster"),
        new("George Hamilton", $"Tackle: {stance}, then {button}; best right after an enemy attacks"),
        new("David King", $"Wrench throw: {stance}, then {button}"),
        new("Alyssa Ashcroft", $"Back step: {stance}, then {button}; dodges an attack"),
        new("Yoko Suzuki", $"Escape: hold {stance} and hold {button}; slips past enemies"),
        new("Cindy Lennox", $"Duck: {stance}, then {button}; time it before an attack"),
    };
    static readonly GuideRow[] OriginalSpecials = SpecialRows("R1 (or R2)", "Circle");
    static readonly GuideRow[] ModernSpecials = SpecialRows("LT (or RB)", "B");
}
