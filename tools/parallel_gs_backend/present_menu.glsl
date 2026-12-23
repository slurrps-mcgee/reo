// Modern settings panel (runtime/input/modern_settings.h): a text grid in a storage buffer,
// drawn over the picture while the game's PAUSE screen is open; and the HUD (hudOverlay).
// Glyphs: ASCII 32-127, 8 x 16 cells, rasterised from Noto Sans Mono Regular at 13 px
// (Copyright 2022 The Noto Project Authors, SIL Open Font License 1.1). Four rows a word,
// bit x = column x.
layout(set=0,binding=3,std430) readonly buffer MenuText { uint words[]; } menuText;
const uint menuFont[384] = uint[](
    0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x18181800u,0x00181818u,0x00001818u,
    0x00000000u,0x24243400u,0x00000000u,0x00000000u,0x00000000u,0xfe282800u,0x147f3424u,0x00001216u,
    0x00000000u,0x0a0a3c08u,0x6868381cu,0x0000083eu,0x00000000u,0x3d2d6600u,0x94680816u,0x00006294u,
    0x00000000u,0x16161c00u,0x33724e0cu,0x00005e72u,0x00000000u,0x08081800u,0x00000000u,0x00000000u,
    0x00000000u,0x08181000u,0x08080808u,0x10180808u,0x00000000u,0x18080c00u,0x10101010u,0x0c081810u,
    0x00000000u,0x187e0808u,0x00000034u,0x00000000u,0x00000000u,0x08080000u,0x08087e08u,0x00000000u,
    0x00000000u,0x00000000u,0x00000000u,0x08181800u,0x00000000u,0x00000000u,0x003c0000u,0x00000000u,
    0x00000000u,0x00000000u,0x00000000u,0x00001818u,0x00000000u,0x10302000u,0x0c081810u,0x00000404u,
    0x00000000u,0x72263c00u,0x464e5a52u,0x00003c66u,0x00000000u,0x101e1800u,0x10101010u,0x00007c10u,
    0x00000000u,0x60223c00u,0x0c103060u,0x00007e06u,0x00000000u,0x60223c00u,0x60603c20u,0x00003e60u,
    0x00000000u,0x28383000u,0x7e222424u,0x00002020u,0x00000000u,0x06063e00u,0x6060203eu,0x00001e20u,
    0x00000000u,0x02043800u,0x4242663eu,0x00003c66u,0x00000000u,0x20607e00u,0x18103020u,0x00000c08u,
    0x00000000u,0x66663c00u,0x42661c24u,0x00003c66u,0x00000000u,0x42663c00u,0x607c6642u,0x00001c30u,
    0x00000000u,0x18000000u,0x00000018u,0x00001818u,0x00000000u,0x18000000u,0x00000010u,0x08181800u,
    0x00000000u,0x30400000u,0x701c060cu,0x00000000u,0x00000000u,0x00000000u,0x007e007eu,0x00000000u,
    0x00000000u,0x0c020000u,0x06186030u,0x00000000u,0x00000000u,0x60603e00u,0x00081020u,0x00000808u,
    0x00000000u,0x7a663c00u,0x75a5a5e5u,0x003c067bu,0x00000000u,0x1c181800u,0x623e2424u,0x00004342u,
    0x00000000u,0x62623e00u,0x42623e62u,0x00003e62u,0x00000000u,0x06047800u,0x06020202u,0x00007804u,
    0x00000000u,0x62221e00u,0x62424242u,0x00001e22u,0x00000000u,0x06067e00u,0x06067e06u,0x00007e06u,
    0x00000000u,0x06067e00u,0x06067e06u,0x00000606u,0x00000000u,0x02067c00u,0x42427302u,0x00007c46u,
    0x00000000u,0x42424200u,0x42427e42u,0x00004242u,0x00000000u,0x18183e00u,0x18181818u,0x00003e18u,
    0x00000000u,0x20202000u,0x20202020u,0x00001e30u,0x00000000u,0x12326200u,0x321e0e1au,0x00006222u,
    0x00000000u,0x06060600u,0x06060606u,0x00007e06u,0x00000000u,0x66666600u,0x5a5a5a76u,0x00004242u,
    0x00000000u,0x4e464600u,0x72525a4au,0x00006262u,0x00000000u,0x42663c00u,0x42424342u,0x00003c66u,
    0x00000000u,0x46663e00u,0x06063e66u,0x00000606u,0x00000000u,0x42663c00u,0x42424342u,0x60203c66u,
    0x00000000u,0x66663e00u,0x26361e26u,0x00004666u,0x00000000u,0x06063c00u,0x4060380cu,0x00003e60u,
    0x00000000u,0x18187f00u,0x18181818u,0x00001818u,0x00000000u,0x42424200u,0x42424242u,0x00003c66u,
    0x00000000u,0x62424300u,0x1c342426u,0x00001818u,0x00000000u,0x5a43c300u,0x665e5a5au,0x00006666u,
    0x00000000u,0x34264200u,0x24181818u,0x00004266u,0x00000000u,0x24664200u,0x18181834u,0x00001818u,
    0x00000000u,0x30207e00u,0x04081810u,0x00007e04u,0x00000000u,0x08083800u,0x08080808u,0x38080808u,
    0x00000000u,0x0c040400u,0x10101808u,0x00002030u,0x00000000u,0x18181c00u,0x18181818u,0x1c181818u,
    0x00000000u,0x14180800u,0x00422224u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0xff000000u,
    0x00000000u,0x00001008u,0x00000000u,0x00000000u,0x00000000u,0x3c000000u,0x667c6060u,0x00007e62u,
    0x00000000u,0x3e020202u,0x42424266u,0x00003a66u,0x00000000u,0x3c000000u,0x06020606u,0x00003c06u,
    0x00000000u,0x7c404040u,0x62626266u,0x00007c66u,0x00000000u,0x3c000000u,0x027e4266u,0x00007c06u,
    0x00000000u,0x7e081870u,0x08080808u,0x00000808u,0x00000000u,0x7c000000u,0x42426266u,0x60607c66u,
    0x00000000u,0x3a020202u,0x42424266u,0x00004242u,0x00000000u,0x1e001818u,0x18181818u,0x00007e18u,
    0x00000000u,0x1c001010u,0x10101010u,0x10101010u,0x00000000u,0x66060606u,0x361e1e36u,0x00004626u,
    0x00000000u,0x1818181eu,0x18181818u,0x00007e18u,0x00000000u,0x7e000000u,0x5a5a5a5au,0x00005a5au,
    0x00000000u,0x3a000000u,0x42424266u,0x00004242u,0x00000000u,0x3c000000u,0x42424266u,0x00003c66u,
    0x00000000u,0x3a000000u,0x42424266u,0x02023e66u,0x00000000u,0x5c000000u,0x62626266u,0x40407c66u,
    0x00000000u,0x6e000000u,0x08080818u,0x00003e08u,0x00000000u,0x3c000000u,0x20180406u,0x00003e20u,
    0x00000000u,0x7e080800u,0x08080808u,0x00007808u,0x00000000u,0x62000000u,0x62626262u,0x00007c66u,
    0x00000000u,0x42000000u,0x34242662u,0x0000181cu,0x00000000u,0xc1000000u,0x765a5b5bu,0x00006666u,
    0x00000000u,0x62000000u,0x1c181c24u,0x00006224u,0x00000000u,0x42000000u,0x3c242462u,0x08081818u,
    0x00000000u,0x7e000000u,0x0c181020u,0x00007e04u,0x00000000u,0x18183000u,0x180c0818u,0x30181818u,
    0x00000000u,0x08080808u,0x08080808u,0x08080808u,0x00000000u,0x08080c00u,0x18301808u,0x0c080808u,
    0x00000000u,0x00000000u,0x0000324eu,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u
);
uint menuGlyphRow(uint ch, uint row) {
    uint word = menuFont[(ch - 32u) * 4u + row / 4u];
    return (word >> ((row % 4u) * 8u)) & 0xffu;
}
uint menuChar(uint index) {
    uint word = menuText.words[8u + index / 4u];
    return (word >> ((index % 4u) * 8u)) & 0xffu;
}
// FPS counter graph (runtime/gs/performance.h FrameTimes), under the counter: the last 120
// frame times, oldest on the left, on a 0-50 ms scale with lines at 16.7 ms (60 fps) and
// 33.3 ms (30 fps). Green up to 17.5 ms, yellow up to 34 ms, red above. The samples follow the
// HUD block (modern_settings::overlay_word_count), two tenths-of-a-millisecond values a word;
// the presenter sets bit 31 of frameMs when it wrote them.
const uint frameTimesAt = 304u;
vec4 frameTimeGraph(vec4 color, uvec2 destination, uint fps, uint frameMs) {
    if ((fps & 0x80000000u) == 0u || (frameMs & 0x80000000u) == 0u) return color;
    int scale = clamp(int(destination.y) / 480, 2, 4);
    ivec2 size = ivec2(104, 28) * scale;
    ivec2 origin = ivec2(int(destination.x) - size.x - 8 * scale, 45 * scale);
    ivec2 p = ivec2(gl_FragCoord.xy) - origin;
    if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) return color;
    vec4 background = vec4(color.rgb * 0.22, 1);
    ivec2 area = ivec2(96, 20) * scale;
    ivec2 q = p - 4 * scale;
    if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, area))) return background;
    uint index = min(uint(q.x * 120 / area.x), 119u);
    uint word = menuText.words[frameTimesAt + index / 2u];
    float ms = float((word >> ((index & 1u) * 16u)) & 0xffffu) / 10.0;
    float row = (float(area.y - q.y) - 0.5) * 50.0 / float(area.y);  // ms at this pixel row
    float half_ = 25.0 / float(area.y);
    if (ms > 0.0 && row <= ms)
        return ms <= 17.5 ? vec4(0.45, 0.9, 0.5, 1) : ms <= 34.0 ? vec4(0.95, 0.8, 0.3, 1) : vec4(0.95, 0.35, 0.3, 1);
    if (abs(row - 16.7) <= half_ || abs(row - 33.3) <= half_) return vec4(color.rgb * 0.22 + 0.18, 1);
    return background;
}

// HUD (runtime/input/hud.h): its block follows the menu text (modern_settings::hud_at). Lower
// right: a health ring coloured by status, the loaded rounds inside it, the reserve to its left,
// the weapon name and the virus level above.
const uint hudAt = 272u;
uint hudChar(uint text, uint index) {
    uint word = menuText.words[hudAt + 4u + text * 6u + index / 4u];
    return (word >> ((index % 4u) * 8u)) & 0xffu;
}
uint hudLength(uint text) {
    uint n = 0u;
    for (uint i = 0u; i < 24u; ++i) { if (hudChar(text, i) == 0u) break; n = i + 1u; }
    return n;
}
// 1: ink, 2: shadow, 0: nothing. Text `text` at pixel scale s, its right end at x = right
// (centre when centred), its top at y = top.
int hudText(ivec2 p, uint text, int right, int top, int s, bool centred) {
    uint n = hudLength(text);
    if (n == 0u) return 0;
    ivec2 cell = ivec2(8, 16) * s;
    int width = int(n) * cell.x;
    int left = centred ? right - width / 2 : right - width;
    for (int pass = 0; pass < 2; ++pass) {
        ivec2 q = p - ivec2(left, top) - (pass == 1 ? ivec2(s) : ivec2(0));
        if (q.x < 0 || q.y < 0 || q.x >= width || q.y >= cell.y) continue;
        uint ch = hudChar(text, uint(q.x / cell.x));
        if (ch < 33u || ch > 126u) continue;
        ivec2 g = (q % cell) / s;
        if (((menuGlyphRow(ch, uint(g.y)) >> uint(g.x)) & 1u) != 0u) return pass == 0 ? 1 : 2;
    }
    return 0;
}
vec4 hudOverlay(vec4 color, uvec2 destination) {
    uint flags = menuText.words[hudAt];
    if ((flags & 1u) == 0u) return color;
    int s = clamp(int(destination.y) / 480, 1, 4);
    ivec2 p = ivec2(gl_FragCoord.xy);
    // Everything the HUD draws sits in this lower-right box; other pixels skip the text lookups.
    if (any(lessThan(p, ivec2(destination) - ivec2(224, 168) * s))) return color;
    ivec2 centre = ivec2(destination) - ivec2(64, 60) * s;
    bool health = (flags & 4u) != 0u, weapon = (flags & 8u) != 0u, firearm = (flags & 16u) != 0u;
    vec3 result = color.rgb;
    float outer = 34.0 * float(s), inner = 27.0 * float(s);
    vec2 d = vec2(p - centre) + 0.5;
    float r = length(d);
    if (health || firearm) {
        if (r < inner) result = mix(result, vec3(0.02, 0.03, 0.04), 0.55);
        if (health && r >= inner && r < outer) {
            uint status = menuText.words[hudAt + 2u];
            vec3 fill = status == 0u ? vec3(0.35, 0.90, 0.40) : status == 1u ? vec3(1.00, 0.72, 0.20)
                                                                : vec3(0.95, 0.22, 0.18);
            float turn = atan(d.x, -d.y) / 6.28318531;
            if (turn < 0.0) turn += 1.0;
            float share = float(menuText.words[hudAt + 1u]) / 1000.0;
            float edge = min(r - inner, outer - r);
            vec3 ring = turn <= share ? fill : vec3(0.16, 0.17, 0.18);
            result = mix(result, ring, edge < float(s) ? 0.65 : 0.92);
        }
    }
    int ink = 0;
    vec3 inkColor = vec3(0.92);
    int top = centre.y - int(outer) - 20 * s;
    if (weapon) {
        int t = firearm ? hudText(p, 2u, centre.x, centre.y - 16 * s, 2 * s, true) : 0;
        if (t != 0) { ink = t; inkColor = vec3(1.0); }
        if (ink == 0) { t = hudText(p, 3u, centre.x - int(outer) - 6 * s, centre.y - 2 * s, s, false); if (t != 0) { ink = t; inkColor = vec3(0.72, 0.74, 0.76); } }
        if (ink == 0) { t = hudText(p, 1u, int(destination.x) - 16 * s, top, s, false); if (t != 0) { ink = t; inkColor = vec3(0.88, 0.88, 0.86); } }
        if (hudLength(1u) != 0u) top -= 18 * s;
    }
    if (ink == 0 && (flags & 2u) != 0u) {
        int t = hudText(p, 0u, int(destination.x) - 16 * s, top, s, false);
        if (t != 0) { ink = t; inkColor = vec3(1.0, 0.45, 0.72); }  // the status screen's virus pink
    }
    if (ink == 1) result = inkColor;
    else if (ink == 2) result = mix(result, vec3(0.0), 0.75);
    return vec4(result, color.a);
}
vec4 menuOverlay(vec4 color, uvec2 destination) {
    color = hudOverlay(color, destination);
    if (menuText.words[0] == 0u) return color;
    uint cols = menuText.words[1], rows = menuText.words[2], highlight = menuText.words[3];
    uint anchor = menuText.words[4], titles = menuText.words[5];
    if (cols == 0u || rows == 0u || cols > 64u || rows > 32u) return color;
    int scale = clamp(int(destination.y) / 480, 1, 4);
    ivec2 cell = ivec2(8, 16) * scale;
    ivec2 margin = ivec2(6, 4) * scale;
    ivec2 size = ivec2(int(cols), int(rows)) * cell + margin * 2;
    ivec2 origin = anchor == 1u ? ivec2(destination) - size - ivec2(16, 16) * scale
                                : (ivec2(destination) - size) / 2;
    ivec2 p = ivec2(gl_FragCoord.xy) - origin;
    if (any(lessThan(p, ivec2(0))) || any(greaterThanEqual(p, size))) {
        // The open panel dims the game behind it.
        return anchor == 0u ? vec4(color.rgb * 0.45, color.a) : color;
    }
    vec3 panel = vec3(0.05, 0.06, 0.07);
    vec3 border = vec3(0.86, 0.45, 0.36);  // the game's menu frame colour
    if (any(lessThan(p, ivec2(scale))) || any(greaterThanEqual(p, size - ivec2(scale)))) return vec4(border, 1.0);
    ivec2 q = p - margin;
    vec3 result = mix(color.rgb, panel, 0.88);
    if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, ivec2(int(cols), int(rows)) * cell))) return vec4(result, 1.0);
    uint row = uint(q.y / cell.y), col = uint(q.x / cell.x);
    bool selected = row == highlight;
    if (selected) result = mix(result, vec3(0.30, 0.22, 0.12), 0.85);
    uint ch = menuChar(row * cols + col);
    if (ch < 33u || ch > 126u) return vec4(result, 1.0);
    ivec2 g = (q % cell) / scale;
    if (((menuGlyphRow(ch, uint(g.y)) >> uint(g.x)) & 1u) == 0u) return vec4(result, 1.0);
    vec3 ink = row < titles ? vec3(0.45, 0.95, 0.55)   // titles: the game's green
             : selected ? vec3(1.0, 0.85, 0.45) : vec3(0.88, 0.88, 0.86);
    return vec4(ink, 1.0);
}
