// SPDX-License-Identifier: GPL-3.0-only
// Main menu > QUIT GAME (File #1).
//
// The title main menu (overlay id 2 at 570000) has room for six rows: SINGLE PLAY, NETWORK PLAY,
// COLLECTION, CHARACTER LOG, OPTIONS and the PS2's HDD INSTALL, shown only with a hard drive
// (reo_bootstrap.cpp reports none, so the menu has five). The sixth row becomes QUIT GAME:
// - 57F240 initialises the menu workspace (pointer 5D4898) and stores the row count in +20C
//   (5, or 6 with a drive). Afterwards the count is set to 6.
// - 5809E0 draws each row as a sprite from the title atlas, a 512 x 512 8-bit TIM2; the sixth
//   (slot 9) uses the area (128,432)-(256,452), which holds the HDD INSTALL label. Before
//   18DE40 makes the texture from that TIM2, the area is repainted as QUIT GAME
//   (reo_quit_label.h) in the label's own colours, matched to the atlas palette. The game then
//   draws, animates, highlights and fades the row itself.
// - Confirming a row stores it in +64 and, after the menu's own fade, 57FC20 dispatches it
//   (row 5 went to 573FA0, the HDD installer). Row 5 now asks the runtime to stop: the same
//   orderly shutdown as closing the window, so the launcher sees a normal exit.
// The atlas is recognised by its picture header and a hash of the replaced area; another
// atlas (another edition, a mod) keeps HDD INSTALL hidden and the menu at five rows.
// REO_QUIT_GAME=0 turns it off. File #2 (overlay 58D000) is not done yet.
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "reo_quit_label.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if !defined(REO_GAME_FILE2)
void o1_0057F240_0x57f240(uint8_t*, R5900Context*, PS2Runtime*);
void o1_0057FC20_0x57fc20(uint8_t*, R5900Context*, PS2Runtime*);
void sub_0018DE40_0x18de40(uint8_t*, R5900Context*, PS2Runtime*);

namespace reo_main_menu_quit {
namespace {
constexpr uint32_t OverlayBase = 0x570000, OverlayMagic = 0x336F574Du, FrontendOverlay = 2;
constexpr uint32_t MenuInit = 0x57F240, MenuDispatch = 0x57FC20, MakeTexture = 0x18DE40;
constexpr uint32_t MenuPointer = 0x5D4898, RowCount = 0x20C, ChosenRow = 0x64;
constexpr uint32_t QuitRow = 5, Rows = 6;
// Title atlas: the HDD INSTALL label area and the FNV-1a hash of its original indices.
constexpr int AtlasSize = 512, LabelX = 128, LabelY = 432;
constexpr uint32_t LabelHash = 0xD6FB0CB9u;
constexpr uint32_t RamBytes = 0x02000000;

std::atomic<bool> labelReady{false};

bool enabled() {
    static const bool value = [] {
        const char* setting = std::getenv("REO_QUIT_GAME");
        return !(setting && std::strcmp(setting, "0") == 0);
    }();
    return value;
}
bool inRam(uint32_t address, uint32_t bytes) {
    return address >= 0x100000 && address < RamBytes && bytes <= RamBytes - address;
}
uint32_t word(const uint8_t* rdram, uint32_t at) { uint32_t v; std::memcpy(&v, rdram + at, 4); return v; }
uint16_t half(const uint8_t* rdram, uint32_t at) { uint16_t v; std::memcpy(&v, rdram + at, 2); return v; }
int coverage(const char* const* mask, int x, int y) {
    const char c = mask[y][x];
    return (c <= '9' ? c - '0' : c - 'a' + 10) * 17;  // 0-255
}

struct Rgba { int r, g, b, a; };
int luma(const Rgba& c) { return (c.r * 2 + c.g * 5 + c.b) / 8; }

// Repaints the HDD INSTALL label as QUIT GAME inside the TIM2 at `tim2`, if it is the title atlas.
bool paintLabel(uint8_t* rdram, uint32_t tim2) {
    if (!inRam(tim2, 0x100) || std::memcmp(rdram + tim2, "TIM2", 4) != 0 || half(rdram, tim2 + 6) != 1)
        return false;
    const uint32_t picture = tim2 + (rdram[tim2 + 5] == 1 ? 0x80u : 0x10u);  // 128-byte aligned or packed
    const uint32_t clutBytes = word(rdram, picture + 4), imageBytes = word(rdram, picture + 8);
    const uint16_t headerBytes = half(rdram, picture + 12), colours = half(rdram, picture + 14);
    const uint8_t clutType = rdram[picture + 18], imageType = rdram[picture + 19];
    if (imageType != 5 || clutType != 3 || colours != 256 || clutBytes != 1024 ||
        half(rdram, picture + 20) != AtlasSize || half(rdram, picture + 22) != AtlasSize ||
        imageBytes != AtlasSize * AtlasSize || !inRam(picture + headerBytes, imageBytes + clutBytes))
        return false;
    uint8_t* image = rdram + picture + headerBytes;
    const uint8_t* clut = image + imageBytes;
    uint8_t* area = image + LabelY * AtlasSize + LabelX;
    uint32_t hash = 0x811C9DC5u;
    for (int y = 0; y < LabelHeight; ++y)
        for (int x = 0; x < LabelWidth; ++x) hash = (hash ^ area[y * AtlasSize + x]) * 0x01000193u;
    if (hash != LabelHash) return false;

    // 256-colour CLUTs are stored in the GS's CSM1 order: index bits 3 and 4 swapped.
    std::array<Rgba, 256> palette{};
    for (int i = 0; i < 256; ++i) {
        const int at = ((i & 0xE7) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)) * 4;
        palette[i] = {clut[at], clut[at + 1], clut[at + 2], clut[at + 3]};
    }
    // The replaced label's style: its brightest opaque colour on each row (the rows alternate,
    // like scanlines) and the average of its dark outline.
    std::array<Rgba, LabelHeight> core{};
    std::array<bool, LabelHeight> found{};
    long edge[4] = {}, edges = 0;
    for (int y = 0; y < LabelHeight; ++y)
        for (int x = 0; x < LabelWidth; ++x) {
            const Rgba& c = palette[area[y * AtlasSize + x]];
            if (c.a >= 0x70 && luma(c) > 140) {
                if (!found[y] || luma(c) > luma(core[y])) core[y] = c;
                found[y] = true;
            } else if (c.a >= 0x10 && luma(c) < 60) {
                edge[0] += c.r; edge[1] += c.g; edge[2] += c.b; edge[3] += c.a; ++edges;
            }
        }
    if (!edges) return false;
    const Rgba outline{int(edge[0] / edges), int(edge[1] / edges), int(edge[2] / edges), int(edge[3] / edges)};
    for (int y = 0; y < LabelHeight; ++y)
        if (!found[y])
            for (int d = 1; d < LabelHeight && !found[y]; ++d)
                for (int k : {y - d, y + d})
                    if (k >= 0 && k < LabelHeight && found[k] && !found[y]) { core[y] = core[k]; found[y] = true; }

    for (int y = 0; y < LabelHeight; ++y)
        for (int x = 0; x < LabelWidth; ++x) {
            const float c = coverage(LabelCore, x, y) / 255.0f, o = coverage(LabelOutline, x, y) / 255.0f;
            const float coreAlpha = core[y].a * c, edgeAlpha = outline.a * (1 - c) * o, alpha = coreAlpha + edgeAlpha;
            Rgba want{0, 0, 0, 0};
            if (alpha >= 1) {
                const auto mix = [&](int a, int b) { return int((a * coreAlpha + b * edgeAlpha) / alpha + 0.5f); };
                want = {mix(core[y].r, outline.r), mix(core[y].g, outline.g), mix(core[y].b, outline.b), int(alpha + 0.5f)};
            }
            int best = 0, bestDistance = 1 << 30;
            for (int i = 0; i < 256; ++i) {
                const Rgba& p = palette[i];
                const int dr = p.r - want.r, dg = p.g - want.g, db = p.b - want.b, da = (p.a - want.a) * 2;
                const int distance = dr * dr + dg * dg + db * db + da * da;
                if (distance < bestDistance) { bestDistance = distance; best = i; }
            }
            area[y * AtlasSize + x] = uint8_t(best);
        }
    return true;
}

void makeTexture(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    if (!labelReady.load(std::memory_order_relaxed) && paintLabel(rdram, GPR_U32(ctx, 4) & 0x1FFFFFFu)) {
        labelReady.store(true, std::memory_order_relaxed);
        std::fprintf(stderr, "[QUIT-GAME] main menu row 6 is QUIT GAME (title atlas label repainted)\n");
    }
    sub_0018DE40_0x18de40(rdram, ctx, runtime);
}

void menuInit(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint32_t returnPc = GPR_U32(ctx, 31);
    o1_0057F240_0x57f240(rdram, ctx, runtime);
    if (ctx->pc != returnPc || !labelReady.load(std::memory_order_relaxed)) return;
    const uint32_t menu = word(rdram, MenuPointer);
    if (inRam(menu, RowCount + 4) && word(rdram, menu + RowCount) == Rows - 1) {
        const uint32_t rows = Rows;
        std::memcpy(rdram + menu + RowCount, &rows, 4);
    }
}

void menuDispatch(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint32_t menu = GPR_U32(ctx, 4) & 0x1FFFFFFu;
    if (labelReady.load(std::memory_order_relaxed) && inRam(menu, ChosenRow + 4) &&
        word(rdram, menu + ChosenRow) == QuitRow) {
        static bool asked = false;
        if (!asked) {
            asked = true;
            std::fprintf(stderr, "[QUIT-GAME] quit chosen on the main menu; stopping the game\n");
            runtime->requestStop();
        }
        ctx->pc = GPR_U32(ctx, 31);  // the HDD installer (573FA0) is never entered
        return;
    }
    o1_0057FC20_0x57fc20(rdram, ctx, runtime);
}
} // namespace

// Call after all generated (and overlay) registration.
void install(PS2Runtime& runtime) {
    if (!enabled()) {
        std::fprintf(stderr, "[QUIT-GAME] off (REO_QUIT_GAME=0)\n");
        return;
    }
    runtime.registerFunction(MakeTexture, makeTexture);
    runtime.registerOverlayFunction(OverlayBase, OverlayMagic, 4u, FrontendOverlay, MenuInit, menuInit);
    runtime.registerOverlayFunction(OverlayBase, OverlayMagic, 4u, FrontendOverlay, MenuDispatch, menuDispatch);
}
} // namespace reo_main_menu_quit
#endif
