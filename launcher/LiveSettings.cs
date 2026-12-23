using System.Globalization;
using System.IO;
namespace Outbreak.Launcher;

// The in-game Modern settings panel (runtime/input/modern_settings.h; PAUSE screen > MODERN SETTINGS or RB) changes
// the controller and camera choices during play. The launcher passes the current choices in
// REO_MODERN_SETTINGS and a file path in REO_LIVE_SETTINGS; the game writes the changed
// choices there, and the launcher keeps them when the game exits (or at its next start).
// Both use the same text: camera=1,view=third,distance=170,...,layout=modern,sprint=toggle,
// hud_virus=0,hud_health=0,hud_weapon=0,chatter=normal.
public static class LiveSettings {
    public static string FilePath => Path.Combine(Settings.Home, "modern-live-settings.txt");
    // The panel's Photo mode (runtime/input/photo_mode.h) saves its PNGs here (REO_PHOTO_DIR).
    public static string PhotoFolder => Path.Combine(Settings.Home, "photos");

    public static string Format(Settings settings, bool modernCamera) {
        var o = settings.ModernCamera.Clamped();
        static int B(bool value) => value ? 1 : 0;
        return string.Create(CultureInfo.InvariantCulture,
            $"camera={B(modernCamera)},view={o.View},distance={o.Distance},shoulder={o.Shoulder},side={o.ShoulderSide}," +
            $"height={o.Height},fov={o.Fov},aim_fov={o.AimFov},follow={B(o.Follow)},move_aiming={B(o.MoveWhileAiming)}," +
            $"crosshair={B(o.Crosshair)},invert_y={B(o.InvertY)},stick={o.StickSpeed},mouse={o.MouseSensitivity}," +
            $"auto_aim={B(o.AutoAim)},layout={ControlLayout.ForCamera(settings, modernCamera)}," +
            $"fixed_layout={ControlLayout.FixedChoice(settings)}," +
            $"sprint={(settings.SprintToggle ? "toggle" : "hold")},hud_virus={B(settings.HudVirus)}," +
            $"hud_health={B(settings.HudHealth)},hud_weapon={B(settings.HudWeapon)},chatter={settings.ResolvedChatter}");
    }

    public static Dictionary<string, string> Environment(Settings settings, bool modernCamera) => new() {
        ["REO_MODERN_SETTINGS"] = Format(settings, modernCamera),
        ["REO_LIVE_SETTINGS"] = FilePath,
        ["REO_PHOTO_DIR"] = PhotoFolder
    };

    // Applies the game's text to settings. Unknown keys are ignored; values are clamped as the
    // launcher's own controls clamp them. Returns whether anything changed.
    public static bool Apply(Settings settings, string text) {
        string before = Format(settings, settings.ModernCamera.Enabled);
        var o = settings.ModernCamera;
        foreach (var pair in text.Trim().Split(',', StringSplitOptions.RemoveEmptyEntries)) {
            int eq = pair.IndexOf('=');
            if (eq <= 0) continue;
            string key = pair[..eq].Trim(), value = pair[(eq + 1)..].Trim();
            bool on = value is "1" or "on" or "true";
            bool number = int.TryParse(value, NumberStyles.Integer, CultureInfo.InvariantCulture, out int n);
            switch (key) {
                // camera: switched on or off in game (only a game started with the camera's
                // hooks offers it, LiveSettings.Environment).
                case "camera": o.Enabled = on; break;
                case "view" when value is "third" or "first": o.View = value; break;
                case "distance" when number: o.Distance = n; break;
                case "shoulder" when number: o.Shoulder = n; break;
                case "side" when value is "left" or "right": o.ShoulderSide = value; break;
                case "height" when number: o.Height = n; break;
                case "fov" when number: o.Fov = n; break;
                case "aim_fov" when number: o.AimFov = n; break;
                case "follow": o.Follow = on; break;
                case "move_aiming": o.MoveWhileAiming = on; break;
                case "crosshair": o.Crosshair = on; break;
                case "invert_y": o.InvertY = on; break;
                case "stick" when number: o.StickSpeed = n; break;
                case "mouse" when number: o.MouseSensitivity = n; break;
                case "auto_aim": o.AutoAim = on; break;
                case "layout":
                    settings.ControlLayout = ControlLayout.Resolved(value);
                    // Original and Hybrid are the Fixed camera's choices (fixed_layout, when sent, wins).
                    if (settings.ControlLayout != ControlLayout.Modern) settings.FixedCameraLayout = settings.ControlLayout;
                    break;
                case "fixed_layout" when value is ControlLayout.Original or ControlLayout.Hybrid:
                    settings.FixedCameraLayout = value; break;
                case "sprint" when value is "toggle" or "hold": settings.SprintToggle = value == "toggle"; break;
                case "hud_virus": settings.HudVirus = on; break;
                case "hud_health": settings.HudHealth = on; break;
                case "hud_weapon": settings.HudWeapon = on; break;
                case "chatter" when Array.IndexOf(Settings.ChatterChoices, value) >= 0: settings.PartnerChatter = value; break;
            }
        }
        var clamped = o.Clamped();
        clamped.Enabled = o.Enabled;
        settings.ModernCamera = clamped;
        ControlLayout.Sync(settings);  // the layout the camera chosen in game plays
        return Format(settings, settings.ModernCamera.Enabled) != before;
    }

    // Keeps the choices the game saved (and removes the file). Returns whether settings changed.
    public static bool ApplyPending(Settings settings) {
        try {
            if (!File.Exists(FilePath)) return false;
            string text = File.ReadAllText(FilePath);
            File.Delete(FilePath);
            return Apply(settings, text);
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException) {
            return false;
        }
    }
}
