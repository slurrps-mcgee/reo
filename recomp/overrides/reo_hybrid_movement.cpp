// SPDX-License-Identifier: GPL-3.0-only
// Hybrid control layout, fixed camera: keep walking the same way through camera cuts (File #1).
//
// The game's own analog movement, o2 6621F0, already moves by screen direction: it adds the stick
// angle (+0xF9A, 0x10000 a turn, size +0xF98, used from 16) to the camera's heading (eye 324138
// to aim 324144) and turns the character toward that while walking. When the camera cuts to
// another angle (one-shot latch 3DDDB4) it remembers the stick angle (+0xFA8) and sets +0xFAA;
// while the stick stays within +-10 degrees of it (0x71C / 0xE39) the character keeps walking
// straight instead of following the new camera, until the stick is let go (+0xF98 < 16 clears
// +0xFAA). A thumb rarely holds 10 degrees, so a cut usually turns the walk round.
//
// With Hybrid and the fixed camera (modern_settings::hybrid_fixed) this widens that window to
// +-35 degrees for the player's character (+0xFF0 == 0): while the stick is inside it, the game
// sees the remembered angle, so its own hold applies; a push further away ends the hold and the
// new camera's directions apply at once. Nothing changes for partners, Modern, Original or the
// third and first person cameras. REO_NATIVE_ANALOG (the opt-in native reconstruction of 6621F0,
// native_gameplay/analog_control_adapter.cpp) takes the function instead, without this.
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/input/modern_settings.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if !defined(REO_GAME_FILE2)
void o2_006621F0_0x6621f0(uint8_t*, R5900Context*, PS2Runtime*);

namespace reo_hybrid_movement {
namespace {
constexpr uint32_t OverlayBase = 0x570000, OverlayMagic = 0x336F574Du, InRoomOverlay = 3, Movement = 0x6621F0;
constexpr uint32_t Actors = 0x4A5C30, ActorStride = 0x10E0, ActorCount = 4;
constexpr uint32_t StickSize = 0xF98, StickAngle = 0xF9A, HeldAngle = 0xFA8, Holding = 0xFAA, Computer = 0xFF0;
constexpr int16_t MinimumSize = 16;  // the game's own gate for analog movement
constexpr int GameWindow = 0x71C;    // the game's own +-10 degrees
// +-35 degrees: a drifting thumb stays inside, a deliberate diagonal (45) turns the walk.
constexpr int Window = 0x18E4;

int16_t half(const uint8_t* rdram, uint32_t at) { int16_t v; std::memcpy(&v, rdram + at, 2); return v; }
void putHalf(uint8_t* rdram, uint32_t at, int16_t v) { std::memcpy(rdram + at, &v, 2); }
int degrees(int angle) { return angle * 360 / 0x10000; }

// For the log: one line when a hold first keeps a walk the game alone would have turned, and
// one when a hold ends because the stick turned away.
struct Hold { bool active = false, widened = false; int widest = 0; } hold;

void movement(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime) {
    const uint32_t actor = GPR_U32(ctx, 4) & 0x1FFFFFFu;
    const bool player = actor >= Actors && actor < Actors + ActorCount * ActorStride &&
                        (actor - Actors) % ActorStride == 0 && rdram[actor + Computer] == 0;
    if (!player) {
        o2_006621F0_0x6621f0(rdram, ctx, runtime);
        return;
    }
    if (!rdram[actor + Holding] || half(rdram, actor + StickSize) < MinimumSize ||
        !reo::modern_settings::hybrid_fixed(reo::modern_settings::get())) {
        if (hold.active && hold.widened)
            std::fprintf(stderr, "[HYBRID-MOVE] hold ended: stick let go (widest %d degrees off)\n", hold.widest);
        hold = {};
        o2_006621F0_0x6621f0(rdram, ctx, runtime);
        return;
    }
    const int16_t stick = half(rdram, actor + StickAngle), held = half(rdram, actor + HeldAngle);
    const int turn = int16_t(uint16_t(stick) - uint16_t(held));
    if (!hold.active) {
        hold.active = true;
        std::fprintf(stderr, "[HYBRID-MOVE] camera cut: holding the walk (stick %d degrees off)\n", degrees(turn));
    }
    if (turn > Window || turn < -Window) {
        // The stick turned away: the new camera's directions apply from now on.
        rdram[actor + Holding] = 0;
        std::fprintf(stderr, "[HYBRID-MOVE] hold ended: stick turned %d degrees\n", degrees(turn));
        hold = {};
        o2_006621F0_0x6621f0(rdram, ctx, runtime);
        return;
    }
    if (turn > GameWindow || turn < -GameWindow) {
        if (!hold.widened)
            std::fprintf(stderr, "[HYBRID-MOVE] kept a walk the game would have turned (stick %d degrees off)\n",
                         degrees(turn));
        hold.widened = true;
        hold.widest = std::max(hold.widest, std::abs(degrees(turn)));
    }
    // Inside the window: the game sees the remembered angle, so its own hold keeps the walk.
    putHalf(rdram, actor + StickAngle, held);
    try {
        o2_006621F0_0x6621f0(rdram, ctx, runtime);
    } catch (...) {
        if (half(rdram, actor + StickAngle) == held) putHalf(rdram, actor + StickAngle, stick);
        throw;
    }
    if (half(rdram, actor + StickAngle) == held) putHalf(rdram, actor + StickAngle, stick);
}
}  // namespace

// Call after all generated (and overlay) registration.
void install(PS2Runtime& runtime) {
    if (const char* native = std::getenv("REO_NATIVE_ANALOG"); native && *native) {
        std::fprintf(stderr, "[HYBRID-MOVE] off: REO_NATIVE_ANALOG takes the movement function\n");
        return;
    }
    runtime.registerOverlayFunction(OverlayBase, OverlayMagic, 4u, InRoomOverlay, Movement, movement);
}
}  // namespace reo_hybrid_movement
#endif
