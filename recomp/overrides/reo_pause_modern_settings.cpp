// SPDX-License-Identifier: GPL-3.0-only
// PAUSE > MODERN SETTINGS (File #1).
//
// The in-game PAUSE screen (Select / Back; gameplay UI type 4, overlay o2) lists CONTROLLER
// SETTINGS, SOUND SETTINGS, BRIGHTNESS ADJUST, SCREEN ADJUST, DEFAULT SETTING, QUIT GAME and EXIT.
// This adds MODERN SETTINGS between SCREEN ADJUST and DEFAULT SETTING; choosing it opens the
// Modern settings panel (runtime/input/modern_settings.h), which takes the controller until B
// closes it and returns to this screen.
// - o2 6EBA50 draws the screen: the window (sprite list 733930 when 1B0300 is 1, else 7337D0), the
//   seven row labels 733AB0 at the positions 733A90 (y 60 ... 400, 20 a line) in green when
//   selected, grey otherwise, and the current values (positions 733AD0 and 733AF0). The window
//   has no room for another line (its bottom is at the screen's edge), so before it runs the
//   brightness value moves up beside its label and SCREEN ADJUST with X and Y follow it (data only,
//   and only while every value is the original); after it, the new row is drawn in the freed
//   line, y 340, with the game's own font (1B56A0, state at *234768).
// - o2 6ECDE0 runs the screen: the cursor 755EC1 steps 0..A on up / down (324210 | 324228 bits
//   1 / 2; 7 is SCREEN ADJUST's Y, 8 DEFAULT SETTING) and 4BAE90 bit 20 confirms. The new row is
//   one more stop between 7 and 8: while it is selected the game's tick runs without input (and
//   draws with the cursor at C, which highlights nothing), up / down leave it with the game's
//   cursor sound (1B8820) and confirm opens the panel.
// See docs/SYMBOLS_MAP_OPTIONS_RENDER_CALLBACK.md and docs/SYMBOLS_OPTIONS_INPUT_SAVE_FLOW.md.
// REO_PAUSE_MODERN_SETTINGS=0 turns it off (game started without the launcher). File #2 is not done yet.
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/input/modern_settings.h"
#include <algorithm>
#include <array>
#include <initializer_list>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#if !defined(REO_GAME_FILE2)
void o2_006EBA50_0x6eba50(uint8_t*, R5900Context*, PS2Runtime*);
void o2_006ECDE0_0x6ecde0(uint8_t*, R5900Context*, PS2Runtime*);
void o2_006E8B00_0x6e8b00(uint8_t*, R5900Context*, PS2Runtime*);
void o2_006EC710_0x6ec710(uint8_t*, R5900Context*, PS2Runtime*);
void o2_006E89F0_0x6e89f0(uint8_t*, R5900Context*, PS2Runtime*);
void o2_006EC510_0x6ec510(uint8_t*, R5900Context*, PS2Runtime*);
void sub_001B0300_0x1b0300(uint8_t*, R5900Context*, PS2Runtime*);
void sub_001B56A0_0x1b56a0(uint8_t*, R5900Context*, PS2Runtime*);
void sub_001B8820_0x1b8820(uint8_t*, R5900Context*, PS2Runtime*);
void sub_001AF780_0x1af780(uint8_t*, R5900Context*, PS2Runtime*);
void sub_001AF1E0_0x1af1e0(uint8_t*, R5900Context*, PS2Runtime*);

namespace reo_pause_modern_settings {
namespace {
constexpr uint32_t OverlayBase = 0x570000, OverlayMagic = 0x336F574Du, InRoomOverlay = 3;
constexpr uint32_t DrawEntry = 0x6EBA50, TickEntry = 0x6ECDE0, DrawText = 0x1B56A0, CursorSound = 0x1B8820;
constexpr uint32_t UiRender = 0x6EC510;  // shared UI render callback (photo mode)
constexpr uint32_t Screen = 0x755EC0;  // +0 phase, +1 cursor, +2 sub-dialog, +4 gameplay UI type
constexpr uint32_t PadA = 0x324210, PadB = 0x324228, Actions = 0x4BAE90, FontState = 0x234768;
constexpr uint32_t RowPositions = 0x733A90, RowLabels = 0x733AB0, FirstLabel = 0x7426F0;
constexpr uint8_t ScreenAdjustY = 7, DefaultSetting = 8, NoRow = 0xC, PauseScreen = 4;
constexpr uint32_t ValuePositions = 0x733AD0;  // 16 (x, y): 0-5 controller, 8-15 sound to screen
constexpr int32_t RowX = 144, RowY = 340;
constexpr uint32_t Green = 0x80008000u, Grey = 0x80404040u, White = 0x80808080u;
constexpr uint32_t CountSprites = 0x6E8B00, DrawSprites = 0x6EC710, DrawBorders = 0x6E89F0, Variant = 0x1B0300;
constexpr uint32_t RenderFlag = 0x1AF780, RenderMode = 0x1AF1E0;
constexpr uint32_t PauseWindow = 0x733930, OtherWindow = 0x7337D0;  // PAUSE plate when 1B0300 is 1
// The page, between the PAUSE rows' first and last places (y 60 and 400): the title, 13 lines of
// sections and rows 24 apart (scrolled to keep the selected row in view) and the hint. The font
// draws at most 256 letters a frame (1B56A0's budget; spaces are free), so the page stays under
// it: the longest 13 lines are 184 letters, the title, MORE marks and hint 42.
constexpr int32_t PageTop = 60, BodyTop = 88, PageLine = 24, PageBodyLines = 13, HintY = 400;
constexpr int32_t SectionX = 144, LabelX = 160, ValueX = 352, MoreX = 448;
constexpr uint32_t RamBytes = 0x02000000;

// The data edits: address of a signed halfword, its original value and the new one.
struct Edit { uint32_t at; int16_t from, to; };
// BRIGHTNESS ADJUST's value has a line to itself (336, 280); it moves onto the label's line at the
// volumes' column (408, 260), and SCREEN ADJUST with its X and Y move up into the freed line. The
// window, the title and the rows below keep the game's own places.
constexpr std::array<Edit, 5> RowEdits{{
    {RowPositions + 3 * 4 + 2, 300, 280},     // SCREEN ADJUST
    {ValuePositions + 13 * 4, 336, 408},      // brightness value x
    {ValuePositions + 13 * 4 + 2, 280, 260},  // brightness value y
    {ValuePositions + 14 * 4 + 2, 320, 300},  // X
    {ValuePositions + 15 * 4 + 2, 340, 320},  // Y
}};

std::atomic<bool> selected{false};

bool enabled() {
    static const bool value = [] {
        const char* setting = std::getenv("REO_PAUSE_MODERN_SETTINGS");
        return !(setting && std::strcmp(setting, "0") == 0);
    }();
    return value;
}
uint16_t half(const uint8_t* rdram, uint32_t at) { uint16_t v; std::memcpy(&v, rdram + at, 2); return v; }
uint32_t word(const uint8_t* rdram, uint32_t at) { uint32_t v; std::memcpy(&v, rdram + at, 4); return v; }
void putHalf(uint8_t* rdram, uint32_t at, uint16_t v) { std::memcpy(rdram + at, &v, 2); }
void putWord(uint8_t* rdram, uint32_t at, uint32_t v) { std::memcpy(rdram + at, &v, 4); }

// Applies every edit when all still hold their original values; true when the layout is (now)
// the new one. Anything else (another edition, a mod, the overlay not loaded) is left alone.
template <size_t N>
bool applyEdits(uint8_t* rdram, const std::array<Edit, N>& edits) {
    bool original = true, done = true;
    for (const Edit& e : edits) {
        const int16_t v = int16_t(half(rdram, e.at));
        original &= v == e.from;
        done &= v == e.to;
    }
    if (done) return true;
    if (!original) return false;
    for (const Edit& e : edits) putHalf(rdram, e.at, uint16_t(e.to));
    return true;
}
bool layout(uint8_t* rdram) {
    if (word(rdram, RowLabels) != FirstLabel || std::memcmp(rdram + FirstLabel, "CONTROLLER SETTINGS", 20) != 0)
        return false;
    const bool ok = applyEdits(rdram, RowEdits);
    reo::modern_settings::pause_row.store(ok);
    static bool reported = false;
    if (!reported) {
        reported = true;
        std::fprintf(stderr, "[PAUSE-MODERN] %s\n", ok ? "PAUSE screen has a MODERN SETTINGS row"
                                                       : "PAUSE screen layout not recognised; row not added");
    }
    return ok;
}

using GameFunction = void (*)(uint8_t*, R5900Context*, PS2Runtime*);
// Calls a game function with up to three arguments on a frame 0x100 below the caller's stack,
// then puts the caller's registers back; v0 receives its result.
bool call(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime, GameFunction fn, uint32_t entry, uint32_t back,
          std::initializer_list<uint32_t> args = {}, uint32_t* v0 = nullptr) {
    const R5900Context saved = *ctx;
    const uint32_t sp = GPR_U32(ctx, 29);
    if (sp < 0x400 || sp >= RamBytes) return false;
    SET_GPR_U32(ctx, 29, (sp - 0x100) & ~15u);
    SET_GPR_U32(ctx, 31, back);
    int reg = 4;
    for (uint32_t a : args) { SET_GPR_U32(ctx, reg, a); ++reg; }
    ctx->pc = entry;
    ctx->in_delay_slot = false;
    bool ok = false;
    try {
        fn(rdram, ctx, runtime);
        ok = ctx->pc == back && !ctx->in_delay_slot;
        if (ok && v0) *v0 = GPR_U32(ctx, 2);
    } catch (...) {
        *ctx = saved;
        throw;
    }
    *ctx = saved;
    return ok;
}

// Draws one string with the game's font at (x, y) in colour. The text sits between the caller's
// stack and the frame call() makes 0x100 below it.
void text(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime, uint32_t back, int32_t x, int32_t y,
          uint32_t colour, const std::string& s) {
    const uint32_t font = word(rdram, FontState) & 0x1FFFFFFu;
    const uint32_t sp = GPR_U32(ctx, 29);
    if (font < 0x100000 || font + 0xA0 > RamBytes || sp < 0x400 || sp >= RamBytes || s.empty()) return;
    const uint32_t at = (sp - 0x80) & ~15u;
    const size_t n = std::min<size_t>(s.size(), 0x60);
    for (size_t i = 0; i < n; ++i) {
        const char c = s[i];
        rdram[at + i] = uint8_t(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);  // the menus' capitals
    }
    rdram[at + n] = 0;
    putWord(rdram, font + 0x70, uint32_t(x));
    putWord(rdram, font + 0x74, uint32_t(y));
    putWord(rdram, font + 0x80, colour);
    call(rdram, ctx, runtime, sub_001B56A0_0x1b56a0, DrawText, back, {at});
}

// The open Modern settings panel as a PAUSE page: the PAUSE window without its three button
// icons (as the game's own quit question draws it), then the page in the game's font and the
// PAUSE screen's colours (selected row green with its value white, the rest grey). The render
// state is restored as 6EBA50 restores it.
void drawPage(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime, unsigned row) {
    namespace ms = reo::modern_settings;
    uint32_t variant = 0, count = 0;
    call(rdram, ctx, runtime, sub_001B0300_0x1b0300, Variant, DrawEntry, {}, &variant);
    const uint32_t window = variant == 1 ? PauseWindow : OtherWindow;
    if (call(rdram, ctx, runtime, o2_006E8B00_0x6e8b00, CountSprites, DrawEntry, {window}, &count) && count > 3)
        call(rdram, ctx, runtime, o2_006EC710_0x6ec710, DrawSprites, DrawEntry, {window, count - 3, 0xFFFFFFFFu});
    call(rdram, ctx, runtime, o2_006E89F0_0x6e89f0, DrawBorders, DrawEntry);
    const uint32_t font = word(rdram, FontState) & 0x1FFFFFFu;
    if (font >= 0x100000 && font + 0xA0 <= RamBytes) {  // as 6EBA50 sets the font up
        putWord(rdram, font + 0x78, uint32_t(-2));
        putWord(rdram, font + 0x6C, 0x14);
        putWord(rdram, font + 0x98, 0x14);
        putWord(rdram, font + 0x7C, 0);
    }
    const auto lines = ms::page_lines(ms::get(), row);
    unsigned selected_line = 0;
    for (unsigned i = 0; i < lines.size(); ++i)
        if (lines[i].selected) selected_line = i;
    unsigned first = 0;
    if (lines.size() > unsigned(PageBodyLines)) {
        first = selected_line > unsigned(PageBodyLines / 2) ? selected_line - unsigned(PageBodyLines / 2) : 0;
        first = std::min(first, unsigned(lines.size()) - unsigned(PageBodyLines));
    }
    const bool above = first > 0, below = first + unsigned(PageBodyLines) < lines.size();
    text(rdram, ctx, runtime, DrawEntry, SectionX, PageTop, White, "MODERN SETTINGS");
    if (above) text(rdram, ctx, runtime, DrawEntry, MoreX, PageTop, Grey, "MORE");
    for (unsigned k = 0; k < unsigned(PageBodyLines) && first + k < lines.size(); ++k) {
        const auto& line = lines[first + k];
        const int32_t y = BodyTop + PageLine * int32_t(k);
        if (line.kind == ms::PageLine::row) {
            text(rdram, ctx, runtime, DrawEntry, LabelX, y, line.selected ? Green : Grey, line.label);
            text(rdram, ctx, runtime, DrawEntry, ValueX, y, line.selected ? White : Grey, line.value);
        } else {
            text(rdram, ctx, runtime, DrawEntry, SectionX, y, line.kind == ms::PageLine::note ? White : Grey, line.label);
        }
    }
    text(rdram, ctx, runtime, DrawEntry, SectionX, HintY, Grey, "LEFT/RIGHT: CHANGE   B: BACK");
    if (below) text(rdram, ctx, runtime, DrawEntry, MoreX, HintY, Grey, "MORE");
    call(rdram, ctx, runtime, sub_001AF780_0x1af780, RenderFlag, DrawEntry, {0x6C, 1});
    call(rdram, ctx, runtime, sub_001AF1E0_0x1af1e0, RenderMode, DrawEntry, {4, 5});
    ms::native_ms.store(ms::steady_ms());
}

void draw(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint32_t back = GPR_U32(ctx, 31);
    const bool ours = rdram[Screen + 4] == PauseScreen && layout(rdram);
    const uint8_t cursor = rdram[Screen + 1];
    const bool asking = cursor == 0xB || (cursor == 9 && rdram[Screen + 2] != 0);  // the quit question
    if (const int page = reo::modern_settings::page_row.load(); ours && !asking && page >= 0) {
        drawPage(rdram, ctx, runtime, unsigned(page));
        ctx->pc = back;  // the PAUSE list itself is not drawn under the page
        ctx->in_delay_slot = false;
        return;
    }
    const bool hide = ours && selected.load() && !asking;
    if (hide) rdram[Screen + 1] = NoRow;
    try {
        o2_006EBA50_0x6eba50(rdram, ctx, runtime);
    } catch (...) {
        if (hide && rdram[Screen + 1] == NoRow) rdram[Screen + 1] = cursor;
        throw;
    }
    if (hide && rdram[Screen + 1] == NoRow) rdram[Screen + 1] = cursor;
    if (ctx->pc != back || !ours || asking) return;
    text(rdram, ctx, runtime, DrawEntry, RowX, RowY, selected.load() ? Green : Grey, "MODERN SETTINGS");
}

// Photo mode (runtime/input/photo_mode.h): the room alone. The shared UI render callback o2
// 6EC510 draws the dimmed, lined background (6EC440) under every page and then the page (PAUSE:
// 6EBA50); while photo mode is on over PAUSE it draws neither.
void uiRender(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    if (rdram[Screen + 4] == PauseScreen && reo::photo_mode::active()) {
        ctx->pc = GPR_U32(ctx, 31);
        ctx->in_delay_slot = false;
        return;
    }
    o2_006EC510_0x6ec510(rdram, ctx, runtime);
}

// The game's tick with no buttons this frame (the new row is selected or was just left).
void tickWithoutInput(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint16_t a = half(rdram, PadA), b = half(rdram, PadB), act = half(rdram, Actions);
    putHalf(rdram, PadA, 0); putHalf(rdram, PadB, 0); putHalf(rdram, Actions, 0);
    try {
        o2_006ECDE0_0x6ecde0(rdram, ctx, runtime);
    } catch (...) {
        putHalf(rdram, PadA, a); putHalf(rdram, PadB, b); putHalf(rdram, Actions, act);
        throw;
    }
    putHalf(rdram, PadA, a); putHalf(rdram, PadB, b); putHalf(rdram, Actions, act);
}

void tick(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint32_t back = GPR_U32(ctx, 31);
    const uint8_t phase = rdram[Screen], cursor = rdram[Screen + 1];
    const bool menu = phase == 1 && rdram[Screen + 2] == 0 && rdram[Screen + 4] == PauseScreen && layout(rdram);
    if (!menu) {
        if (phase != 1) selected.store(false);
        o2_006ECDE0_0x6ecde0(rdram, ctx, runtime);
        return;
    }
    const uint16_t pad = uint16_t(half(rdram, PadA) | half(rdram, PadB));
    const bool up = pad & 1, down = pad & 2, confirm = half(rdram, Actions) & 0x20;
    const auto sound = [&] {
        if (ctx->pc == back) call(rdram, ctx, runtime, sub_001B8820_0x1b8820, CursorSound, TickEntry);
    };
    if (!selected.load()) {
        if ((cursor == ScreenAdjustY && down && !up) || (cursor == DefaultSetting && up && !down)) {
            selected.store(true);
            tickWithoutInput(rdram, ctx, runtime);
            sound();
            return;
        }
        o2_006ECDE0_0x6ecde0(rdram, ctx, runtime);
        return;
    }
    // On the new row: the game's cursor keeps 7 or 8 for its own bookkeeping.
    if (up != down) {
        selected.store(false);
        rdram[Screen + 1] = up ? ScreenAdjustY : DefaultSetting;
        tickWithoutInput(rdram, ctx, runtime);
        sound();
        return;
    }
    if (confirm) {
        reo::modern_settings::request_open();
        tickWithoutInput(rdram, ctx, runtime);
        sound();
        std::fprintf(stderr, "[PAUSE-MODERN] MODERN SETTINGS chosen; panel opened\n");
        return;
    }
    tickWithoutInput(rdram, ctx, runtime);
}
} // namespace

// Call after all generated (and overlay) registration.
void install(PS2Runtime& runtime) {
    if (!enabled()) {
        std::fprintf(stderr, "[PAUSE-MODERN] off (REO_PAUSE_MODERN_SETTINGS=0)\n");
        return;
    }
    runtime.registerOverlayFunction(OverlayBase, OverlayMagic, 4u, InRoomOverlay, DrawEntry, draw);
    runtime.registerOverlayFunction(OverlayBase, OverlayMagic, 4u, InRoomOverlay, TickEntry, tick);
    runtime.registerOverlayFunction(OverlayBase, OverlayMagic, 4u, InRoomOverlay, UiRender, uiRender);
}
} // namespace reo_pause_modern_settings
#endif
