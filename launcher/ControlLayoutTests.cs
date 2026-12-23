using System.Text.Json;

namespace Outbreak.Launcher;

// Controls > Control layout (ControlLayout.cs): the game switches it sets and its saved settings.
internal static class ControlLayoutTests {
    internal static void Run(Action<bool,string> check) {
        var settings = new Settings();
        check(settings.ControlLayout == ControlLayout.Original && settings.SprintToggle, "Original layout and sprint toggle are the defaults");
        check(ControlLayout.Environment(settings, "xbox", false).Count == 0, "Original sets no game switches");
        // The camera decides the layout: a modern camera plays Modern, whatever the Fixed camera's choice.
        var modern = ControlLayout.Environment(settings, "xbox", true);
        check(modern.GetValueOrDefault("REO_CONTROL_LAYOUT") == "modern" && modern.GetValueOrDefault("REO_SPRINT") == "toggle",
              "the Third/First person camera sets the Modern layout and sprint toggle");
        check(ControlLayout.Environment(settings, "playstation", true).Count == 2, "Modern applies to PlayStation controllers");
        check(ControlLayout.Environment(settings, "keyboard", true).GetValueOrDefault("REO_CONTROL_LAYOUT") == "modern",
              "Modern also applies with Keyboard selected (Linux plays controllers alongside it; the game translates only controllers)");
        settings.SprintToggle = false;
        check(ControlLayout.Environment(settings, "xbox", true).GetValueOrDefault("REO_SPRINT") == "hold", "sprint hold");
        check(ControlLayout.Resolved("unknown") == ControlLayout.Original, "unknown layouts fall back to Original");
        // Fixed camera: Original or Hybrid only; Modern is the modern cameras' layout.
        check(ControlLayout.Offered(ControlLayout.Original, false) && ControlLayout.Offered(ControlLayout.Hybrid, false) &&
              !ControlLayout.Offered(ControlLayout.Modern, false) && ControlLayout.Offered(ControlLayout.Modern, true) &&
              !ControlLayout.Offered(ControlLayout.Original, true) && !ControlLayout.Offered(ControlLayout.Hybrid, true),
              "the Fixed camera offers Original and Hybrid; Third and First person offer only Modern");
        var follow = new Settings { FixedCameraLayout = ControlLayout.Hybrid };
        follow.ModernCamera.Mode = ModernCameraOptions.ThirdPerson;
        ControlLayout.Sync(follow);
        check(follow.ControlLayout == ControlLayout.Modern && follow.FixedCameraLayout == ControlLayout.Hybrid,
              "choosing Third person selects Modern and keeps the Fixed camera's Hybrid");
        follow.ModernCamera.Mode = ModernCameraOptions.Fixed;
        ControlLayout.Sync(follow);
        check(follow.ControlLayout == ControlLayout.Hybrid, "choosing the Fixed camera brings back its Hybrid");
        var earlier = new Settings { ControlLayout = ControlLayout.Modern };  // saved before the camera decided
        ControlLayout.Sync(earlier);
        check(earlier.ControlLayout == ControlLayout.Hybrid && earlier.FixedCameraLayout == ControlLayout.Hybrid,
              "a saved Modern with the Fixed camera becomes Hybrid (Modern's buttons for the fixed camera)");
        check(ControlLayout.Environment(earlier, "xbox", false).GetValueOrDefault("REO_CONTROL_LAYOUT") == "hybrid" &&
              ControlLayout.Environment(new Settings { ControlLayout = ControlLayout.Original }, "xbox", false).Count == 0,
              "the Fixed camera's choice reaches the game");
        var noCamera = new Settings { FixedCameraLayout = ControlLayout.Original };
        noCamera.ModernCamera.Mode = ModernCameraOptions.ThirdPerson;
        check(ControlLayout.Environment(noCamera, "xbox", false).Count == 0,
              "a build without the modern camera plays the fixed one, with the Fixed camera's layout");
        var live = new Settings { FixedCameraLayout = ControlLayout.Original };
        LiveSettings.Apply(live, "camera=1,view=third,layout=modern,fixed_layout=hybrid");
        check(live.ControlLayout == ControlLayout.Modern && live.FixedCameraLayout == ControlLayout.Hybrid,
              "in game: the modern camera plays Modern and the Fixed camera's choice is kept");
        LiveSettings.Apply(live, "camera=0,layout=original");
        check(live.ControlLayout == ControlLayout.Original && live.FixedCameraLayout == ControlLayout.Original,
              "in game: back to the Fixed camera with Original");
        check(LiveSettings.Format(live, true).Contains("layout=modern,fixed_layout=original") &&
              LiveSettings.Format(live, false).Contains("layout=original,fixed_layout=original"),
              "the in-game text names the playing layout and the Fixed camera's choice");
        var hybridSettings = new Settings { ControlLayout = ControlLayout.Hybrid };
        check(ControlLayout.Environment(hybridSettings, "xbox", false).GetValueOrDefault("REO_CONTROL_LAYOUT") == "hybrid" &&
              ControlLayout.Resolved("hybrid") == ControlLayout.Hybrid && ControlLayout.UsesModernButtons("hybrid") &&
              !ControlLayout.UsesModernButtons("original"), "Hybrid sets REO_CONTROL_LAYOUT=hybrid and uses Modern's buttons");
        check(LiveSettings.Format(hybridSettings, false).Contains("layout=hybrid"), "Hybrid reaches the in-game settings text");
        check(LiveSettings.Environment(hybridSettings, true)["REO_PHOTO_DIR"] == Path.Combine(Settings.Home, "photos"),
              "Photo mode saves its photos in the data folder's photos folder");
        check(ControlLayout.Buttons("hybrid").Any(r => r.Button.Contains("D-pad") && r.Action.Contains("screen")) &&
              ControlLayout.Buttons("hybrid").Any(r => r.Button == "Right stick" && r.Action.Contains("Calls")),
              "Hybrid guide: the D-pad moves by screen direction, the right stick calls");
        // The Button map's bindings show what each PS2 button does in the chosen layout.
        check(InputMapping.Actions.All(a => ControlLayout.ButtonAction("hybrid", a.Id) != null) &&
              InputMapping.Actions.All(a => ControlLayout.ButtonAction("modern", a.Id) != null),
              "every Button map binding has a Modern and a Hybrid action");
        check(ControlLayout.ButtonAction("hybrid", "Up")!.Contains("on screen") &&
              ControlLayout.ButtonAction("modern", "Up")!.Contains("Calls") &&
              ControlLayout.ButtonAction("original", "Up")!.Contains("tank"), "the D-pad's action follows the layout");
        check(ControlLayout.ButtonAction("hybrid", "R3")!.Contains("Wait") && ControlLayout.ButtonAction("hybrid", "L2")!.Contains("aim") &&
              ControlLayout.ButtonAction("hybrid", "Cross")!.Contains("Interact"), "Hybrid: R3 Wait, LT aim, A interact");
        check(ControlLayout.ButtonAction("hybrid", "Up", keyboard: true)!.Contains("on screen") &&
              ControlLayout.ButtonAction("hybrid", "Cross", keyboard: true)!.StartsWith("Action") &&
              ControlLayout.ButtonAction("modern", "Up", keyboard: true)!.Contains("tank"),
              "keyboard: only Hybrid's movement keys change");
        settings.ControlLayout = settings.FixedCameraLayout = ControlLayout.Hybrid;
        var saved = JsonSerializer.Deserialize<Settings>(JsonSerializer.Serialize(settings))!;
        check(saved.ControlLayout == ControlLayout.Hybrid && saved.FixedCameraLayout == ControlLayout.Hybrid && !saved.SprintToggle,
              "layout, the Fixed camera's choice and sprint survive saving");
        // The Button map guide (ControlLayout.Buttons / Moves / Specials).
        foreach (string layout in ControlLayout.Layouts) {
            string name = layout;
            var buttons = ControlLayout.Buttons(layout);
            check(buttons.Select(r => r.Button).Distinct().Count() == buttons.Count, name + " guide: each button listed once");
            check(buttons.Concat(ControlLayout.Moves(layout)).Concat(ControlLayout.Specials(layout))
                         .All(r => r.Button.Length > 0 && r.Action.Length > 0), name + " guide: no empty rows");
            var specials = ControlLayout.Specials(layout);
            check(specials.Count == 8 && new[] { "Kevin", "Mark", "Jim", "George", "David", "Alyssa", "Yoko", "Cindy" }
                      .All(c => specials.Any(r => r.Button.StartsWith(c))), name + " guide: every character's special action");
            var moves = ControlLayout.Moves(layout).Select(r => r.Button).ToHashSet();
            check(new[] { "Attack", "Special action", "Quick turn", "Run", "Reload", "Second set of calls" }
                      .All(m => moves.Contains(m) || buttons.Any(b => b.Action.Contains(m))), name + " guide: every basic move explained");
        }
        var modernButtons = ControlLayout.Buttons(true).Select(r => r.Button).ToHashSet();
        check(new[] { "Left stick", "L3", "Right stick", "R3", "D-pad", "LT", "RB", "RT", "LB", "A", "B", "X", "Y", "Start", "Back" }
                  .All(modernButtons.Contains), "Modern guide: every controller button");
        check(ControlLayout.Specials(true).All(r => r.Action.Contains("LT") && r.Action.Contains("B")) &&
              ControlLayout.Specials(false).All(r => r.Action.Contains("R1") && r.Action.Contains("Circle")),
              "special actions: LT + B in Modern, R1 + Circle in Original");
    }
}
