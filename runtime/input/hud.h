#pragma once
// HUD (File #1; launcher Game options > HUD, in game PAUSE > RB > HUD): the player's virus level
// always on, health in the lower right and the equipped weapon with its ammo, drawn over the
// picture during play by tools/parallel_gs_backend/present_menu.glsl (hudOverlay).
//
// update() runs on the controller thread (16 ms) and reads guest RAM (File #1 US, measured
// 2026-12-19 against RAM dumps and the status screen):
//   character records    0x4A5C30 + 0x10E0 each; +0 active, +0xFF0 nonzero while the computer
//                        controls the character (the partner AI tests it with 0x1B02D0, see
//                        SYMBOLS_ACTOR_RECIPROCAL_CONTROL_627770.md)
//   the player           single play: the active record with +0xFF0 == 0. 0x4BADED is not
//                        usable from this thread: the game sets it to each character it
//                        updates (sampled at 16 ms it cycles 0, 1, 2 several times a second),
//                        so online, where people's records also read 0, the value it holds
//                        most often over the last quarter second is used
//   health               record +0x544 current, +0x546 maximum (int16)
//   virus                record +0xBAC (int32) / limit 0x71ADB0[character +0xB98] (int32),
//                        as o2 0x667F90 computes the status screen's percent
//   equipped item        record +0xC7C (item instance id, 0 = none); carried +0xC84..+0xC8C
//   item instances       0x3C5630 + id * 60: +0 active, +6 type, +0x24 quantity (loaded rounds),
//                        +0x2B info index
//   item info            0x74BB50 + index * 24: word +0 flags (firearm: & 0x100005 == 0x100001),
//                        +4 first pairing entry (halfwords), +6 pairing count
//   pairings             0x74C970 + 2 * first: six bytes (type, -, code); codes 1 and 12 are the
//                        weapon's ammo (o2 0x5B3E40, o9 0x826410)
//   item names           o2 0x6DF550 (types below 10000): base *0x755778; nine ranges at
//                        0x732A30 (start, size), ordinal bounds 0x732A58/59, four-byte records
//                        at base + 4 (byte 3 = type - start), name at base + 0x204 + 64 * ordinal,
//                        each byte XOR 0xFF (o2 0x6DE220)
// The HUD block (modern_settings::hud_at): word 0 flags (bit 0 shown, 1 virus, 2 health,
// 3 weapon, 4 firearm), 1 health permille, 2 status (0 fine, 1 caution, 2 danger), 3 reserved;
// then four 24-character strings of six words: virus, weapon name, loaded rounds, reserve.
#include "modern_settings.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace reo::hud {
inline constexpr unsigned text_words = 6, text_chars = text_words * 4, first_text = 4;
enum : std::uint32_t { Shown = 1, Virus = 2, Health = 4, Weapon = 8, Firearm = 16 };

#if !defined(REO_GAME_FILE2)
struct Ram {
    const std::uint8_t* r;
    std::uint8_t u8(std::uint32_t a) const { return a < 0x2000000u ? r[a] : 0; }
    std::uint16_t u16(std::uint32_t a) const { std::uint16_t v = 0; if (a + 2 <= 0x2000000u) std::memcpy(&v, r + a, 2); return v; }
    std::int16_t s16(std::uint32_t a) const { return std::int16_t(u16(a)); }
    std::int32_t s32(std::uint32_t a) const { std::int32_t v = 0; if (a + 4 <= 0x2000000u) std::memcpy(&v, r + a, 4); return v; }
};
inline constexpr std::uint32_t characters_at = 0x4a5c30u, character_stride = 0x10e0u, selected_at = 0x4badedu;
inline constexpr std::uint32_t items_at = 0x3c5630u, item_stride = 60u, info_at = 0x74bb50u, info_stride = 24u;
inline constexpr std::uint32_t pairings_at = 0x74c970u, virus_limits_at = 0x71adb0u;
inline constexpr std::uint32_t session_mode_at = 0x3243f2u, computer_controlled = 0xff0u;

// The player's character slot (0-3), or -1. Call once per controller sample.
inline int find_player(const Ram& m) {
    if (m.u8(session_mode_at) == 0) {
        for (unsigned i = 0; i < 4; ++i) {
            const std::uint32_t c = characters_at + i * character_stride;
            if (m.u8(c) && !m.u8(c + computer_controlled)) return int(i);
        }
        return -1;
    }
    static std::array<std::uint8_t, 16> recent{};
    static unsigned next = 0;
    recent[next++ % recent.size()] = m.u8(selected_at);
    std::array<unsigned, 4> votes{};
    for (const auto slot : recent)
        if (slot < 4) ++votes[slot];
    const auto best = std::max_element(votes.begin(), votes.end());
    return *best ? int(best - votes.begin()) : -1;
}

// Item instance id -> its row, or 0 when it is not an active item.
inline std::uint32_t item_row(const Ram& m, unsigned id) {
    if (!id) return 0;
    const std::uint32_t row = items_at + id * item_stride;
    return m.u8(row) == 1 && m.u16(row + 2) == id ? row : 0;
}
inline std::uint32_t item_info(const Ram& m, std::uint32_t row) {
    const unsigned index = m.u8(row + 0x2b);
    return index < 129 ? info_at + index * info_stride : 0;  // the catalogue holds 129 entries
}
// The game's own item name (o2 0x6DF550), without a "FOR <character>" ending.
inline std::string item_name(const Ram& m, unsigned type) {
    if (type >= 10000) return {};
    const std::uint32_t base = std::uint32_t(m.s32(0x755778)) & 0x1fffffffu;
    if (!base || base >= 0x2000000u) return {};
    unsigned range = 8;
    for (unsigned k = 0; k < 9; ++k)
        if (type < unsigned(m.u16(0x732a30 + k * 4) + m.u16(0x732a32 + k * 4))) { range = k; break; }
    const unsigned relative = (type - m.u16(0x732a30 + range * 4)) & 0xffu;
    for (unsigned ordinal = m.u8(0x732a58 + range), last = m.u8(0x732a59 + range); ordinal <= last; ++ordinal) {
        if (m.u8(base + 4 + ordinal * 4 + 3) != relative) continue;
        std::string name;
        for (std::uint32_t a = base + 0x204 + ordinal * 64; name.size() < 63 && m.u8(a) != 0; ++a) {
            const unsigned ch = m.u8(a) ^ 0xffu;
            name.push_back(ch >= 32 && ch < 127 ? char(ch) : ' ');
        }
        if (const auto at = name.find(" FOR "); at != std::string::npos) name.resize(at);
        return name;
    }
    return {};
}

// The last find_player result, for this thread's other readers (the quick attack's aim test).
inline std::atomic<int> current_player{-1};

struct Snapshot {
    std::uint32_t flags = 0, health = 0, status = 0;
    std::string text[4];
};
inline Snapshot read(const std::uint8_t* ram, const modern_settings::Values& v) {
    Snapshot s;
    const Ram m{ram};
    const int player = current_player.load(std::memory_order_relaxed);
    if (player < 0) return s;
    const std::uint32_t c = characters_at + unsigned(player) * character_stride;
    if (!m.u8(c)) return s;
    const int hp = m.s16(c + 0x544), max_hp = m.s16(c + 0x546);
    if (v.hud_health && max_hp > 0) {
        const int permille = std::clamp(hp * 1000 / max_hp, 0, 1000);
        s.flags |= Health;
        s.health = std::uint32_t(permille);
        // The status screen's Fine / Caution / Danger, by the share of health left.
        s.status = permille >= 600 ? 0u : permille >= 250 ? 1u : 2u;
    }
    if (v.hud_virus) {
        const unsigned character = m.u8(c + 0xb98);
        const std::int32_t limit = character < 16 ? m.s32(virus_limits_at + character * 4) : 0;
        if (limit > 0) {
            const long long hundredths = std::clamp<long long>(100LL * 100 * m.s32(c + 0xbac) / limit, 0, 10000);
            char t[32];
            std::snprintf(t, sizeof t, "VIRUS %lld.%02lld%%", hundredths / 100, hundredths % 100);
            s.text[0] = t;
            s.flags |= Virus;
        }
    }
    if (v.hud_weapon) {
        s.flags |= Weapon;
        const std::uint32_t row = item_row(m, m.u8(c + 0xc7c));
        if (row) {
            const unsigned type = m.u16(row + 6);
            s.text[1] = item_name(m, type);
            const std::uint32_t info = item_info(m, row);
            if (info && m.u16(info + 18) == type && (std::uint32_t(m.s32(info)) & 0x100005u) == 0x100001u) {
                s.flags |= Firearm;
                s.text[2] = std::to_string(std::max<int>(0, m.s16(row + 0x24)));
                // Reserve: carried items the weapon's pairings name as its ammo (codes 1, 12).
                const int first = m.s16(info + 4), count = m.s16(info + 6);
                int reserve = 0;
                for (unsigned slot = 0; slot < 9; ++slot) {
                    const std::uint32_t other = item_row(m, m.u8(c + 0xc84 + slot));
                    if (!other || other == row) continue;
                    const unsigned other_type = m.u16(other + 6);
                    for (int k = 0; first >= 0 && k < count && k < 16; ++k) {
                        const std::uint32_t e = pairings_at + 2u * unsigned(first) + 6u * unsigned(k);
                        const int code = m.s16(e + 4);
                        if (m.s16(e) == int(other_type) && (code == 1 || code == 12)) {
                            reserve += std::max<int>(0, m.s16(other + 0x24));
                            break;
                        }
                    }
                }
                if (first >= 0 && count > 0) s.text[3] = std::to_string(reserve);
            }
        }
    }
    if (s.flags) s.flags |= Shown;
    return s;
}

// Controller thread, every sample. in_play: the player controls the character (no menu, status
// screen, dialogue or cutscene).
inline void update(const std::uint8_t* ram, bool in_play) {
    const auto v = modern_settings::get();
    current_player.store(ram ? find_player(Ram{ram}) : -1, std::memory_order_relaxed);
    Snapshot s;
    if (ram && in_play && (v.hud_virus || v.hud_health || v.hud_weapon)) s = read(ram, v);
    std::array<std::uint32_t, modern_settings::hud_words> words{};
    words[0] = s.flags; words[1] = s.health; words[2] = s.status;
    for (unsigned t = 0; t < 4; ++t)
        for (unsigned i = 0; i < text_chars && i < s.text[t].size(); ++i)
            words[first_text + t * text_words + i / 4] |= std::uint32_t((unsigned char)s.text[t][i]) << ((i % 4) * 8);
    std::lock_guard lock(modern_settings::overlay_mutex());
    auto& store = modern_settings::overlay_store();
    if (!std::equal(words.begin(), words.end(), store.begin() + modern_settings::hud_at)) {
        std::copy(words.begin(), words.end(), store.begin() + modern_settings::hud_at);
        modern_settings::overlay_version.fetch_add(1);
    }
    modern_settings::hud_ms.store(modern_settings::steady_ms());
}
#else
inline std::atomic<int> current_player{-1};
inline void update(const std::uint8_t*, bool) {}  // File #2: not mapped yet
#endif
}  // namespace reo::hud
