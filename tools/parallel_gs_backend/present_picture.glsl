// Graphics > Picture: contrast, saturation and the screen overlay, for the final presentation pass
// (present_native.frag, present_smaa_blend.frag). The block comes from pictureBlock()
// (presentation_mode.h); zero in any field keeps the picture unchanged.
//   x: contrast percent (50-150)      y: saturation percent + 1 (1-201)
//   z: overlay: 1 scanlines, 2 CRT, 3 curved CRT, 4 LCD grid
//   w: overlay strength percent (10-100)
// Overlays act on the game picture only; the FPS counter, crosshair and settings panel stay sharp.

float overlayStrength(uvec4 block) { return clamp(float(block.w) / 100.0, 0.0, 1.0); }

// Curved CRT: where on the flat picture (0..1) the tube shows this screen position; outside 0..1
// is the black border around the curved glass.
vec2 screenCurve(vec2 screen, uvec4 block) {
    if (block.z != 3u) return screen;
    vec2 centred = screen * 2.0 - 1.0;
    vec2 bend = vec2(1.0 / 32.0, 1.0 / 24.0) * (0.6 + overlayStrength(block));
    centred *= vec2(1.0 + centred.y * centred.y * bend.x, 1.0 + centred.x * centred.x * bend.y);
    return centred * 0.5 + 0.5;
}

vec3 adjustPicture(vec3 color, uvec4 block) {
    if (block.x != 0u && block.x != 100u)
        color = (color - 0.5) * (float(block.x) / 100.0) + 0.5;
    if (block.y != 0u && block.y != 101u) {
        float grey = dot(color, vec3(0.2126, 0.7152, 0.0722));
        color = mix(vec3(grey), color, float(block.y - 1u) / 100.0);
    }
    return clamp(color, 0.0, 1.0);
}

// One dark gap per PS2 line (224 per field), at least 2.5 screen pixels apart so small windows
// do not shimmer. Bright lines spread into the gap, as a CRT beam does.
vec3 scanlines(vec3 color, float y, float drawnHeight, float strength) {
    float lines = min(224.0, drawnHeight / 2.5);
    float beam = 0.5 + 0.5 * cos(6.2831853 * (fract(y * lines) - 0.5));
    float peak = max(color.r, max(color.g, color.b));
    float level = mix(mix(0.3, 0.75, peak), 1.0, beam);
    return color * mix(1.0, level * 1.18, strength);
}

// Aperture grille: red, green and blue phosphor stripes, one screen pixel each.
vec3 apertureGrille(vec3 color, float x, float strength) {
    int stripe = int(mod(floor(x), 3.0));
    vec3 mask = vec3(0.7);
    mask[stripe] = 1.3;
    return color * mix(vec3(1.0), mask, strength * 0.7);
}

vec3 vignette(vec3 color, vec2 place, float strength) {
    float centre = clamp(16.0 * place.x * place.y * (1.0 - place.x) * (1.0 - place.y), 0.0, 1.0);
    return color * mix(1.0, pow(centre, 0.3), strength);
}

// Handheld LCD: a thin dark border around each cell of a 320 x 224 grid.
vec3 lcdGrid(vec3 color, vec2 screen, vec2 drawn, float strength) {
    vec2 cells = min(vec2(320.0, 224.0), drawn / 3.0);
    vec2 inside = fract(screen * cells);
    vec2 edge = cells / drawn;  // one screen pixel, in cells
    vec2 open = smoothstep(vec2(0.0), edge, inside) * smoothstep(vec2(0.0), edge, 1.0 - inside);
    return color * mix(1.0, mix(0.55, 1.05, min(open.x, open.y)), strength);
}

vec3 screenOverlay(vec3 color, uvec4 block, vec2 pixel, vec2 screen, vec2 drawn) {
    if (block.z == 0u || block.z > 4u) return color;
    float strength = overlayStrength(block);
    if (block.z == 4u) return clamp(lcdGrid(color, screen, drawn, strength), 0.0, 1.0);
    vec2 place = screenCurve(screen, block);
    color = scanlines(color, place.y, drawn.y, strength);
    if (block.z >= 2u) {
        color = apertureGrille(color, pixel.x, strength);
        color = vignette(color, place, strength * (block.z == 3u ? 0.8 : 0.35));
    }
    if (block.z == 3u) {
        // Rounded corners of the glass, smoothed over about one screen pixel.
        vec2 border = min(place, 1.0 - place) * drawn;
        float radius = drawn.y * 0.035;
        float corner = length(max(vec2(radius) - border, 0.0));
        color *= 1.0 - smoothstep(radius - 1.5, radius, corner);
    }
    return clamp(color, 0.0, 1.0);
}

// Contrast and saturation, then brightness and gamma (present_color.glsl), then the overlay.
vec4 finishPicture(vec3 color, uint flags, uvec4 block, vec2 pixel, vec2 screen, vec2 drawn) {
    vec4 shown = displayColor(adjustPicture(color, block), flags);
    shown.rgb = screenOverlay(shown.rgb, block, pixel, screen, drawn);
    return shown;
}
