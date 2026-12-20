// Presentation-only image scaling and sharpening, selected by spare flag bits.
// Bits 2:4 choose the scaler: 0 keeps the classic nearest/bilinear/FXAA path,
// 1 = bicubic (Catmull-Rom), 2 = Lanczos (3 lobes).
// Bits 29:31 choose contrast adaptive sharpening strength, 0 = off, 7 = strongest.
// Both read mergedScanout and readColor() from present_native.frag.
uint upscaleMode(uint flags) { return (flags >> 2u) & 7u; }
uint sharpenLevel(uint flags) { return (flags >> 29u) & 7u; }

float catmullRom(float x) {
    x = abs(x);
    if (x < 1.0) return 1.5 * x * x * x - 2.5 * x * x + 1.0;
    if (x < 2.0) return -0.5 * x * x * x + 2.5 * x * x - 4.0 * x + 2.0;
    return 0.0;
}

float lanczos3(float x) {
    x = abs(x);
    if (x < 1e-5) return 1.0;
    if (x >= 3.0) return 0.0;
    const float pi = 3.14159265358979;
    float px = pi * x;
    return 3.0 * sin(px) * sin(px / 3.0) / (px * px);
}

// Separable kernel evaluated as a 2D gather on texel centres. When the picture is
// drawn smaller than the source (4x internal resolution on a 1080p screen), the
// kernel widens with the downscale ratio, capped at 2x, so it also filters away
// the shimmer a plain bilinear downscale leaves.
vec3 kernelScale(vec2 texel, vec2 drawn, uint mode) {
    ivec2 size = textureSize(mergedScanout, 0);
    vec2 ratio = clamp(vec2(size) / drawn, vec2(1.0), vec2(2.0));
    float radius = mode == 1u ? 2.0 : 3.0;
    vec2 centre = texel - 0.5;
    ivec2 first = ivec2(floor(centre - radius * ratio)) + 1;
    ivec2 last = ivec2(floor(centre + radius * ratio));
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int y = first.y; y <= last.y; y++) {
        float dy = (float(y) - centre.y) / ratio.y;
        float wy = mode == 1u ? catmullRom(dy) : lanczos3(dy);
        if (wy == 0.0) continue;
        for (int x = first.x; x <= last.x; x++) {
            float dx = (float(x) - centre.x) / ratio.x;
            float w = wy * (mode == 1u ? catmullRom(dx) : lanczos3(dx));
            if (w == 0.0) continue;
            ivec2 at = clamp(ivec2(x, y), ivec2(0), size - 1);
            sum += w * texelFetch(mergedScanout, at, 0).rgb;
            total += w;
        }
    }
    // Negative lobes can overshoot; keep the result inside the displayable range.
    return clamp(sum / max(total, 1e-4), 0.0, 1.0);
}

// Contrast adaptive sharpening: a light unsharp mask whose strength falls off in
// areas that are already high contrast, so edges do not ring.
vec3 sharpen(vec3 colour, vec2 uv, vec2 stepSize, uint level) {
    vec3 n = readColor(uv + vec2(0.0, -stepSize.y));
    vec3 s = readColor(uv + vec2(0.0, stepSize.y));
    vec3 e = readColor(uv + vec2(stepSize.x, 0.0));
    vec3 w = readColor(uv + vec2(-stepSize.x, 0.0));
    vec3 lowest = min(colour, min(min(n, s), min(e, w)));
    vec3 highest = max(colour, max(max(n, s), max(e, w)));
    vec3 amount = sqrt(clamp(min(lowest, 1.0 - highest) / max(highest, vec3(1e-4)), 0.0, 1.0));
    float peak = mix(-0.125, -0.2, float(level - 1u) / 6.0);
    vec3 weight = amount * peak;
    return clamp((colour + weight * (n + s + e + w)) / (1.0 + 4.0 * weight), 0.0, 1.0);
}
