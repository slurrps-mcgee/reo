using System.Text.Json;

namespace Outbreak.Launcher;

// Controls > Control layout (ControlLayout.cs): the game switches it sets and its saved settings.
internal static class ControlLayoutTests {
    internal static void Run(Action<bool,string> check) {
        var settings = new Settings();
        check(settings.ControlLayout == ControlLayout.Original && settings.SprintToggle, "Original layout and sprint toggle are the defaults");
        check(ControlLayout.Environment(settings, "xbox").Count == 0, "Original sets no game switches");
        settings.ControlLayout = ControlLayout.Modern;
        var modern = ControlLayout.Environment(settings, "xbox");
        check(modern.GetValueOrDefault("REO_CONTROL_LAYOUT") == "modern" && modern.GetValueOrDefault("REO_SPRINT") == "toggle",
              "Modern on a controller sets the layout and sprint toggle");
        check(ControlLayout.Environment(settings, "playstation").Count == 2, "Modern applies to PlayStation controllers");
        check(ControlLayout.Environment(settings, "keyboard").GetValueOrDefault("REO_CONTROL_LAYOUT") == "modern",
              "Modern also applies with Keyboard selected (Linux plays controllers alongside it; the game translates only controllers)");
        settings.SprintToggle = false;
        check(ControlLayout.Environment(settings, "xbox").GetValueOrDefault("REO_SPRINT") == "hold", "sprint hold");
        check(ControlLayout.Resolved("unknown") == ControlLayout.Original, "unknown layouts fall back to Original");
        var saved = JsonSerializer.Deserialize<Settings>(JsonSerializer.Serialize(settings))!;
        check(saved.ControlLayout == ControlLayout.Modern && !saved.SprintToggle, "layout and sprint survive saving");
    }
}
