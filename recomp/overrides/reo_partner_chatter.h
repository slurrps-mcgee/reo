#pragma once
// Game options > Partners > Partner chatter (File #1; also PAUSE > RB in game): how often the AI
// partners speak their ad-lib lines ("Help!", "Over here!").
//
// o2 0x6B7930 builds one SPK line, its voice and text, for a character record (a0)
// (docs/SYMBOLS_SPK_SEQUENCE_CONSTRUCTION_AND_DISPATCH.md). 0x6B8440 calls it for the character's
// pending trigger and clears the trigger whatever it returns, so a line left out here is not
// tried again. The partners are the character records (0x4A5C30 + 0x10E0 each) the computer
// controls (+0xFF0 nonzero, the test the partner AI makes); the player's own lines and the other
// characters of a scene always play. Not 0x4BADED: the game sets it to each character it updates. Normal keeps every
// line, Less one per partner every less_interval_ms, Off none. Only single play (session mode
// byte 0x3243F2 == 0, as 0x1B02D0 tests; measured 0 in single play) is changed: online, the other
// characters are people.
#include "ps2_runtime.h"
#ifndef GPR_U32
#include "ps2_runtime_macros.h"
#endif
#include "../../runtime/input/modern_settings.h"
#include <array>
#include <cstdio>

extern void o2_006B7930_0x6b7930(uint8_t*, R5900Context*, PS2Runtime*);

namespace reo::partner_chatter {
inline constexpr uint32_t speak_entry = 0x6b7930u;
inline constexpr uint32_t overlay_base = 0x570000u, overlay_magic = 0x336f574du, overlay_id_offset = 4u, overlay_o2 = 3u;
inline constexpr uint32_t session_mode = 0x3243f2u, computer_controlled = 0xff0u;
inline constexpr uint32_t characters_at = 0x4a5c30u, character_stride = 0x10e0u, characters = 4;
inline constexpr std::int64_t less_interval_ms = 20000;

inline void speak(uint8_t* ram, R5900Context* ctx, PS2Runtime* runtime) {
    if (ctx->pc == speak_entry) {
        const uint32_t actor = GPR_U32(ctx, 4) & 0x1fffffffu;
        const int chatter = reo::modern_settings::get().chatter;
        const bool single_play = ram[session_mode] == 0;
        const bool character = actor >= characters_at && actor < characters_at + characters * character_stride &&
                               (actor - characters_at) % character_stride == 0;
        const bool partner = character && ram[actor + computer_controlled] != 0;
        if (chatter != 0 && single_play && partner) {
            bool drop = chatter == 2;
            if (chatter == 1) {
                // The last line each character was let speak (a few characters at most).
                static std::array<std::pair<uint32_t, std::int64_t>, 8> last{};
                const std::int64_t now = reo::modern_settings::steady_ms();
                auto* slot = &last[0];
                for (auto& entry : last) {
                    if (entry.first == actor) { slot = &entry; break; }
                    if (entry.second < slot->second) slot = &entry;  // else the oldest
                }
                if (slot->first == actor && now - slot->second < less_interval_ms) drop = true;
                else *slot = {actor, now};
            }
            if (drop) {
                static unsigned reported = 0;
                if (reported < 8) { ++reported; std::fprintf(stderr, "[PARTNER-CHATTER] %s: line left out (actor %06x)\n", chatter == 2 ? "off" : "less", actor); }
                SET_GPR_U32(ctx, 2, 0);
                ctx->pc = GPR_U32(ctx, 31);
                return;
            }
        }
    }
    o2_006B7930_0x6b7930(ram, ctx, runtime);
}

inline void install(PS2Runtime& runtime) {
    runtime.registerOverlayFunction(overlay_base, overlay_magic, overlay_id_offset, overlay_o2, speak_entry, speak);
}
}  // namespace reo::partner_chatter
