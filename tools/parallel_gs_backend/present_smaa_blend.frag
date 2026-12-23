#version 450
#extension GL_GOOGLE_include_directive : require
layout(push_constant) uniform PresentSize { uvec2 source; uvec2 destination; uint flags; uint fps; uint frameMs; uint ups; vec4 warp0; vec4 warp1; vec4 warp2; vec4 warpParams; uvec4 warpInfo; uvec4 picture; } extent;
#define SMAA_GLSL_4
#define SMAA_PRESET_HIGH
#define SMAA_RT_METRICS vec4(1.0 / vec2(extent.destination), vec2(extent.destination))
#include "smaa/upstream/SMAA.hlsl"
#include "present_color.glsl"
#include "present_layout.glsl"
#include "present_performance.glsl"
layout(set=0,binding=0) uniform sampler2D colorTexture;
layout(set=0,binding=1) uniform sampler2D weightTexture;
layout(set=0,binding=2,std430) readonly buffer DepthValues { uint values[]; } depthValues;
#include "present_warp.glsl"
#include "present_menu.glsl"
#include "present_picture.glsl"
layout(location=0) out vec4 hostColor;
void main() {
    if ((extent.fps & 0x20000000u) != 0u) { hostColor = connectingSpinner(gl_FragCoord.xy, extent.destination, extent.fps); return; }  // intro skip / network connect
    vec2 outputSize = vec2(extent.destination);
    vec2 picture = pictureSize(extent.source, extent.destination, extent.flags);
    vec2 origin = (outputSize - picture) * 0.5;
    vec2 screen = (gl_FragCoord.xy - origin) / picture;  // 0..1 across the picture
    vec2 place = screenCurve(screen, extent.picture);
    if (any(lessThan(place, vec2(0))) || any(greaterThanEqual(place, vec2(1)))) {
        hostColor = vec4(0,0,0,1);
    } else {
        vec2 uv = (origin + place * picture) / outputSize;
        if (extent.warpInfo.x != 0u)
            uv = (origin + warpPicture(place, extent.warp0, extent.warp1, extent.warp2, extent.warpParams, extent.warpInfo) * picture) / outputSize;
        vec4 offset; SMAANeighborhoodBlendingVS(uv, offset);
        hostColor = finishPicture(SMAANeighborhoodBlendingPS(uv, offset, colorTexture, weightTexture).rgb, extent.flags,
                                  extent.picture, gl_FragCoord.xy, screen, picture);
    }
    hostColor = performanceOverlay(hostColor, extent.destination, extent.fps, extent.frameMs, extent.ups);
    hostColor = frameTimeGraph(hostColor, extent.destination, extent.fps, extent.frameMs);
    hostColor = crosshairOverlay(hostColor, extent.destination, extent.fps);
    hostColor = menuOverlay(hostColor, extent.destination);
}
