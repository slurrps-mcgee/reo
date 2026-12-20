using System.Globalization;
using System.IO;
using System.Text.Json.Serialization;

namespace Outbreak.Launcher;

// Third-person "modern camera" for File #1 and File #2, built on the native room camera swap
// (docs/native-gameplay/HYBRID_INTEGRATION_PLAN.md). Works with a controller
// (right stick looks, left stick walks relative to the camera) and with keyboard
// and mouse (mouse looks, WASD walks relative to the camera, right button aims,
// left button is cross, wheel zooms, C frees the cursor). L3 (Z) switches
// between third and first person (Modern control layout: hold R3); R3 (X) puts the camera
// behind the character (the shoulder is chosen here). Moving swings the camera behind the character
// (Follow); aiming shows a crosshair and the gun follows where the camera looks.
public sealed class ModernCameraOptions {
    // The three launcher choices. Fixed is the game's original camera angles.
    public const string Fixed = "fixed", ThirdPerson = "third", FirstPerson = "first";
    public static readonly string[] Modes = [Fixed, ThirdPerson, FirstPerson];

    public bool Enabled { get; set; }
    public bool MouseLook { get; set; } = true;
    // "third" or "first"; L3 (Z on keyboard) switches during play.
    public string View { get; set; } = "third";

    // Fixed, third person or first person, stored as Enabled and View so older
    // settings files and launchers read the same choice.
    [JsonIgnore]
    public string Mode {
        get => !Enabled ? Fixed : View == FirstPerson ? FirstPerson : ThirdPerson;
        set {
            Enabled = value is ThirdPerson or FirstPerson;
            if (Enabled) View = value;
        }
    }
    // Percent of the default sensitivities (mouse 0.06 degrees per count, stick 4/3 degrees per frame).
    public int MouseSensitivity { get; set; } = 100;
    public int StickSpeed { get; set; } = 100;
    public bool InvertY { get; set; }
    // Over-the-shoulder framing: distance behind the shoulder, sideways offset and the
    // shoulder the camera starts on ("right" or "left"; R3 can switch during play).
    public int Distance { get; set; } = 170;
    public int Shoulder { get; set; } = 45;
    public string ShoulderSide { get; set; } = "right";
    // Crosshair whenever the modern camera is on (third and first person).
    public bool Crosshair { get; set; } = true;
    // Camera height above the character's feet (third person; first person is at the head).
    public int Height { get; set; } = 155;
    // Vertical field of view in degrees, walking and aiming (the rooms' own is about 40).
    public int Fov { get; set; } = 50;
    public int AimFov { get; set; } = 40;
    // Follow camera: moving the character swings the camera behind the character; a look with the right
    // stick or mouse holds it off for a moment. R3 (X) puts it straight behind the character.
    public bool Follow { get; set; } = true;
    // Walk slowly with the weapon raised (the original game stands still while aiming).
    public bool MoveWhileAiming { get; set; } = true;
    // Auto aim (Game options): LT aims at the enemy the game targets, LB switches enemy; the
    // crosshair then aims freely.
    public bool AutoAim { get; set; } = true;

    public ModernCameraOptions Clamped() => new() {
        Enabled = Enabled,
        MouseLook = MouseLook,
        View = View == "first" ? "first" : "third",
        MouseSensitivity = Math.Clamp(MouseSensitivity, 10, 400),
        StickSpeed = Math.Clamp(StickSpeed, 10, 400),
        InvertY = InvertY,
        Distance = Math.Clamp(Distance, 60, 600),
        // Older settings stored the left shoulder as a negative offset.
        Shoulder = Math.Clamp(Math.Abs(Shoulder), 0, 120),
        ShoulderSide = ShoulderSide == "left" || Shoulder < 0 ? "left" : "right",
        Crosshair = Crosshair,
        // Settings saved before these options existed read 0: use the defaults.
        Height = Height == 0 ? 155 : Math.Clamp(Height, 100, 220),
        Fov = Fov == 0 ? 50 : Math.Clamp(Fov, 30, 90),
        AimFov = AimFov == 0 ? 40 : Math.Clamp(AimFov, 25, 90),
        Follow = Follow,
        MoveWhileAiming = MoveWhileAiming,
        AutoAim = AutoAim
    };
}

public static class ModernCamera {
    // Present in a game executable built with the native room camera and its TPS mod.
    public const string BuildMarker = "REO_CAMERA_MOD";

    // Game process environment. Empty when the camera is off, unless liveSwitch: then the
    // camera's hooks are installed with the camera switched off (REO_CAMERA_VIEW=fixed, the game's
    // own camera), so the in-game Modern settings can switch it on and off during play (File #1).
    public static IReadOnlyDictionary<string, string> Environment(ModernCameraOptions options, bool liveSwitch = false) {
        var o = options.Clamped();
        if (!o.Enabled && !liveSwitch) return new Dictionary<string, string>();
        string F(double value) => value.ToString("0.###", CultureInfo.InvariantCulture);
        double mouse = 0.06 * o.MouseSensitivity / 100.0, stick = o.StickSpeed / 100.0;
        bool left = o.ShoulderSide == "left";
        return new Dictionary<string, string> {
            ["REO_NATIVE_ROOM_CAMERA"] = "1",
            ["REO_CAMERA_MOD"] = "tps",
            ["REO_CAMERA_MOUSE"] = o.MouseLook ? "1" : "0",
            ["REO_CAMERA_VIEW"] = o.Enabled ? o.View : ModernCameraOptions.Fixed,
            ["REO_CAMERA_TPS"] = $"distance={o.Distance},side={(left ? -o.Shoulder : o.Shoulder)},mouse_sens={F(mouse)}," +
                                 $"yaw_speed={F(4 * stick)},pitch_speed={F(3 * stick)},invert_y={(o.InvertY ? 1 : 0)}," +
                                 $"crosshair={(o.Crosshair ? 1 : 0)},r3=0,pivot={o.Height},aim_pivot={o.Height + 5}," +
                                 $"fov={o.Fov},aim_fov={o.AimFov},follow={(o.Follow ? 1 : 0)},strafe={(o.MoveWhileAiming ? 1 : 0)}," +
                                 $"auto_aim={(o.AutoAim ? 1 : 0)}" +
                                 // The aiming position (aim_side, 50 in the game) follows the shoulder.
                                 (left ? ",aim_side=-50" : "")
        };
    }

    static readonly Dictionary<string, (long Length, DateTime Written, bool Supported)> supportCache = new();

    // Whether the executable contains the camera build marker. Cached per file version.
    public static bool Supported(string exe) {
        try {
            var info = new FileInfo(exe);
            if (!info.Exists) return false;
            lock (supportCache)
                if (supportCache.TryGetValue(info.FullName, out var cached) &&
                    cached.Length == info.Length && cached.Written == info.LastWriteTimeUtc)
                    return cached.Supported;
            bool found = GameSession.HasMarker(info.FullName, BuildMarker);
            lock (supportCache) supportCache[info.FullName] = (info.Length, info.LastWriteTimeUtc, found);
            return found;
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException) {
            return false;
        }
    }
}
