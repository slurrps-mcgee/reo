#version 450
#extension GL_GOOGLE_include_directive : require
#include "present_color.glsl"
#include "present_layout.glsl"
#include "present_performance.glsl"
layout(set=0,binding=0) uniform sampler2D mergedScanout;
layout(location=0) out vec4 hostColor;
// Bits 0/1: scaling/FXAA; 2:4 scaler; bytes 1/2: brightness/gamma percent (zero = neutral); 29:31 sharpening.
layout(push_constant) uniform PresentSize { uvec2 source; uvec2 destination; uint linear; uint fps; uint frameMs; uint ups; vec4 warp0; vec4 warp1; vec4 warp2; vec4 warpParams; uvec4 warpInfo; uvec4 picture; } extent;
layout(set=0,binding=1,std430) readonly buffer DepthValues { uint values[]; } depthValues;
#include "present_warp.glsl"
#include "present_menu.glsl"
#include "present_picture.glsl"

float luminance(vec3 color) { return dot(color, vec3(0.299, 0.587, 0.114)); }
vec3 readColor(vec2 uv) { return textureLod(mergedScanout, uv, 0).rgb; }
#include "present_upscale.glsl"
// Independent implementation of directional screen-space FXAA filtering.
vec3 antialias(vec2 uv, vec2 stepSize) {
    vec3 middle = readColor(uv);
    float center = luminance(middle);
    float nw = luminance(readColor(uv + vec2(-1,-1) * stepSize));
    float ne = luminance(readColor(uv + vec2( 1,-1) * stepSize));
    float sw = luminance(readColor(uv + vec2(-1, 1) * stepSize));
    float se = luminance(readColor(uv + vec2( 1, 1) * stepSize));
    float lowest = min(center, min(min(nw, ne), min(sw, se)));
    float highest = max(center, max(max(nw, ne), max(sw, se)));
    if (highest - lowest < max(0.03125, highest * 0.125)) return middle;
    vec2 direction = vec2(sw + se - nw - ne, nw + sw - ne - se);
    float reduction = max((nw + ne + sw + se) * 0.03125, 0.0078125);
    direction /= min(abs(direction.x), abs(direction.y)) + reduction;
    direction = clamp(direction, vec2(-8), vec2(8)) * stepSize;
    vec3 narrow = (readColor(uv - direction / 6.0) + readColor(uv + direction / 6.0)) * 0.5;
    vec3 wide = narrow * 0.5 + (readColor(uv - direction * 0.5) + readColor(uv + direction * 0.5)) * 0.25;
    float wideLuma = luminance(wide);
    return wideLuma < lowest || wideLuma > highest ? narrow : wide;
}
void main() {
    if ((extent.fps & 0x20000000u) != 0u) { hostColor = connectingSpinner(gl_FragCoord.xy, extent.destination, extent.fps); return; }  // intro skip / network connect
    vec2 drawn = pictureSize(extent.source, extent.destination, extent.linear);
    vec2 origin = (vec2(extent.destination) - drawn) * 0.5;
    vec2 screen = (gl_FragCoord.xy - origin) / drawn;  // 0..1 across the picture
    vec2 texel = screenCurve(screen, extent.picture) * vec2(extent.source);
    if (any(lessThan(texel, vec2(0))) || any(greaterThanEqual(texel, vec2(extent.source)))) {
        hostColor = vec4(0,0,0,1);
        hostColor = performanceOverlay(hostColor, extent.destination, extent.fps, extent.frameMs, extent.ups);
        hostColor = frameTimeGraph(hostColor, extent.destination, extent.fps, extent.frameMs);
        hostColor = crosshairOverlay(hostColor, extent.destination, extent.fps);
        hostColor = menuOverlay(hostColor, extent.destination);
        return;
    }
    if (extent.warpInfo.x != 0u) {
        vec2 source = vec2(extent.source);
        texel = min(warpPicture(texel / source, extent.warp0, extent.warp1, extent.warp2, extent.warpParams, extent.warpInfo) * source, source - 0.5);
    }
    vec3 picture;
    vec2 uv = texel / vec2(extent.source);
    uint scaler = upscaleMode(extent.linear);
    if ((extent.linear & 2u) != 0u) {
        // This pass runs at output resolution. Source-texel offsets make the
        // directional filter span enlarged glyphs and produce stippled text.
        picture = antialias(uv, 1.0 / drawn);
    } else if (scaler == 1u || scaler == 2u) {
        picture = kernelScale(texel, drawn, scaler);
    } else if ((extent.linear & 1u) != 0u) {
        picture = readColor(uv);
    } else {
        picture = texelFetch(mergedScanout, ivec2(texel), 0).rgb;
    }
    uint sharpness = sharpenLevel(extent.linear);
    if (sharpness != 0u) {
        // Neighbours one source texel away, or one screen pixel when downscaling.
        vec2 stepSize = max(1.0 / vec2(extent.source), 1.0 / drawn);
        picture = sharpen(picture, uv, stepSize, sharpness);
    }
    hostColor = finishPicture(picture, extent.linear, extent.picture, gl_FragCoord.xy, screen, drawn);
    hostColor = performanceOverlay(hostColor, extent.destination, extent.fps, extent.frameMs, extent.ups);
    hostColor = frameTimeGraph(hostColor, extent.destination, extent.fps, extent.frameMs);
    hostColor = crosshairOverlay(hostColor, extent.destination, extent.fps);
    hostColor = menuOverlay(hostColor, extent.destination);
}
