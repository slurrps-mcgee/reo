using System.Globalization;

namespace Outbreak.Launcher;

// Both editions consume the same renderer options. Capture before asynchronous
// disc setup so edits made for the next launch cannot change this launch halfway.
internal sealed record GraphicsOptions(bool Fullscreen, OutputSize Output, bool GpuMovies, bool? GpuMoviesChoice,
                                        IReadOnlyDictionary<string, string> Environment) {
    internal static GraphicsOptions From(Settings settings) {
        var size = DisplayOptions.Size(settings.WindowSize);
        string Number(int value) => value.ToString(CultureInfo.InvariantCulture);
        string Decimal(double value) => value.ToString("F2", CultureInfo.InvariantCulture);
        var environment = new Dictionary<string, string> {
            ["REO_VIF1_ASYNC"] = settings.AsyncVif ? "1" : "0",
            // Replay-validated compiled VU1 programs before partial native kernels (File #1).
            ["REO_VU_WHOLE_FIRST"] = "1",
            // FPS cap 60+: game logic at up to 60 updates/s. Peers must share one update rate, so
            // online sessions keep the original 30 Hz logic.
            ["REO_GAME_RATE"] = settings.ResolvedFpsCap is not 30 && settings.ResolvedCoopMode == "offline" ? "60" : "30",
            ["REO_DISPLAY_ASPECT"] = settings.ResolvedAspect,
            ["REO_WIDESCREEN"] = settings.ResolvedWidescreen ? "1" : "0",
            ["REO_DISPLAY_FIT"] = settings.ResolvedFit,
            ["REO_VSYNC"] = settings.ResolvedVSync,
            // FPS cap above 60: camera-smoothed frames between game updates up to the cap
            // (unlimited = the renderer maximum, 360); 0 = one frame per guest vblank.
            ["REO_DISPLAY_RATE"] = settings.ResolvedFpsCap switch { 0 => "360", > 60 and var cap => Number(cap), _ => "0" },
            // FPS cap 30 is the original game: each frame shown as it was drawn, without the modern
            // camera's warped in-between frames (which give 60 fps camera motion at 30 Hz logic,
            // online with a cap of 60 or more).
            ["REO_CAMERA_WARP"] = settings.ResolvedFpsCap == 30 ? "0" : "1",
            ["REO_DISPLAY_FILTER"] = settings.ResolvedImageScaling == "nearest" ? "nearest" : "linear",
            ["REO_UPSCALE_FILTER"] = settings.ResolvedImageScaling is "bicubic" or "lanczos"
                ? settings.ResolvedImageScaling : "off",
            ["REO_SHARPENING"] = Number(settings.ResolvedSharpening),
            ["REO_DITHERING"] = settings.Dithering ? "on" : "off",
            ["REO_WINDOW_WIDTH"] = Number(size.Width),
            ["REO_WINDOW_HEIGHT"] = Number(size.Height),
            ["REO_TEXTURE_FILTER"] = settings.TextureLinear ? "linear" : "original",
            ["REO_INTERNAL_RESOLUTION"] = Number(settings.ResolvedInternalResolution),
            ["REO_PERFORMANCE_OVERLAY"] = settings.PerformanceOverlay ? "1" : "0",
            ["REO_GPU_MEMORY_LOG"] = settings.ResolvedInternalResolution > 1 ? "1" : "0",
            ["REO_TEXTURE_ANISOTROPY"] = Number(settings.ResolvedAnisotropy),
            ["REO_POST_AA"] = settings.ResolvedAntiAliasing,
            ["REO_BRIGHTNESS"] = Decimal(Math.Clamp(settings.Brightness, 50, 150) / 100.0),
            ["REO_GAMMA"] = Decimal(
                double.IsFinite(settings.Gamma) ? Math.Clamp(settings.Gamma, 0.5, 2.0) : 1.0),
            ["REO_CONTRAST"] = Decimal(Math.Clamp(settings.Contrast, 50, 150) / 100.0),
            ["REO_SATURATION"] = Decimal(Math.Clamp(settings.Saturation, 0, 200) / 100.0),
            ["REO_SCREEN_OVERLAY"] = settings.ResolvedScreenOverlay,
            ["REO_OVERLAY_STRENGTH"] = Number(Math.Clamp(settings.OverlayStrength, 10, 100))
        };
        return new(settings.Fullscreen, size, settings.GpuMovies, settings.GpuMoviesChoice, environment);
    }
}
