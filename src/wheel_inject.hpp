#pragma once

#include "radio_engine.hpp"

#include <cstdint>

namespace fm {

// The stations' slots on the radio wheel. Each has its own station hash, which is also its text label:
// joaat("VIP_RADIO_CUSTOM") for the first (the same as the single Custom station before, so a game saved on it
// comes back to it), joaat("VIP_RADIO_CUSTOM_2") ... joaat("VIP_RADIO_CUSTOM_12") for the others.
inline constexpr int kMaxCustomSlots = 12;
inline constexpr uint32_t kCustomHashes[kMaxCustomSlots] = {
    0xF60CF1EAu, 0x5F194C38u, 0x35F179E5u, 0x437D9501u, 0xFC6C86DCu, 0x0A2F2261u,
    0xE0C9CF97u, 0xEE836B0Au, 0xC4A4974Du, 0xD072DBD0u, 0xB55AA5A0u, 0xA3F102CDu,
};
inline constexpr uint32_t kCustomHash = kCustomHashes[0];   // joaat("VIP_RADIO_CUSTOM"), same as PS5

constexpr uint32_t joaat_const(const char* s)
{
    uint32_t h = 0;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
        h += (uint8_t)c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
static_assert(kCustomHashes[0] == joaat_const("VIP_RADIO_CUSTOM"));
static_assert(kCustomHashes[1] == joaat_const("VIP_RADIO_CUSTOM_2"));
static_assert(kCustomHashes[11] == joaat_const("VIP_RADIO_CUSTOM_12"));

// The slot a station hash belongs to, or -1 when it isn't one of ours (any thread; doesn't read game memory).
constexpr int custom_slot_of(uint32_t hash)
{
    if (!hash) return -1;
    for (int i = 0; i < kMaxCustomSlots; ++i)
        if (kCustomHashes[i] == hash) return i;
    return -1;
}
constexpr bool is_custom_hash(uint32_t hash) { return custom_slot_of(hash) >= 0; }
constexpr uint32_t custom_slot_hash(int slot) { return slot >= 0 && slot < kMaxCustomSlots ? kCustomHashes[slot] : 0; }

// How many stations go on the wheel (1..kMaxCustomSlots). Set before wheel_inject.
void wheel_set_station_count(int n);
int wheel_station_count();
// Adds the stations to the radio wheel (no-op once they are there). Logs every step.
bool wheel_inject(LogFn log);
// Any of the stations is on the wheel.
bool wheel_custom_on_wheel();
// 0 = default donor logo, N = use the logo of wheel station N (1-based), -1 = Custom's own logo slot (radio_mudclub).
// The logo of a station that has no picture of its own. Applies on next inject.
void wheel_set_icon_slot(int slot);
// A station's own logo: the texture key its wheel record shows (0 = the default above). Can be changed after
// wheel_inject (the record is rewritten; the wheel shows it the next time it's opened).
void wheel_set_logo(int slot, uint64_t texture_key);
// Empty the clones' copied track lists so the game plays nothing on them (default on).
void wheel_set_silence(bool on);
// Long show: the stations take this station's track list instead of the template's (0 = the template's).
void wheel_set_carrier(uint32_t station_hash);
// World mix: the game genre the first station carries ("hip_hop", "country", ...; "none" = no genre, so only the
// player ever tunes to it). Set before wheel_inject.
void wheel_set_world_genre(const char* name);
// Puts the first station's genre back if the game changed it (cheap; the plugin calls it every 2 seconds).
void wheel_keep_genre(LogFn log);
// Text label for a station's name on the wheel.
void wheel_set_label(int slot, uint32_t label);
// The slot of the station the wheel has as current, or -1 when it isn't one of ours.
int wheel_current_slot();
bool wheel_custom_is_current();
// A station's copy in memory (0 = not built). wheel_is_clone: whether a station pointer is one of them.
uintptr_t wheel_clone(int slot = 0);
bool wheel_is_clone(uint64_t station);
// A station's RadioStationSettings copy (what the game resolves its hash to), or null.
void* wheel_custom_settings(int slot);

} // namespace fm
