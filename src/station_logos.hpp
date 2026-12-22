// station_logos.hpp  --  each station's logo on the radio wheel, through VISE's pictures.
//
// A station with an icon (icon= in its file, or a picture named like the file) gets a wheel record whose texture
// is the key of a picture of ours named gta6cr/station_<n>, once VISE has that picture (picture_load, VISE 0.4 and
// later): VISE's picture override answers the wheel's ask for that texture with the picture, as it does a VISE
// phone app's icon. Until then, and when VISE's status line says its override isn't on, the station shows the
// default logo. Stations without an icon show the default logo: Thrillbilly Mud Club
// Radio's logo (radio_mudclub), a texture the game has, which VISE answers with custom_logo= from radio.ini (or the
// bundled CUSTOM artwork) through picture_bind.
//
// VISE loads pictures only from its scripts folder: a square JPEG copy of each picture (cut from its middle, so one
// that isn't 1:1 isn't squeezed) is put into scripts\gta6-custom-radio-logo while the game runs.
// VISE keeps 16 pictures for all its scripts: the default logo and one per station with an icon take one each.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct vise_host_api_v1;

namespace fm {

using LogFn = void (*)(const char* fmt, ...);

// The low 64 bits of MurmurHash3 x64-128 (seed 0) of a name in lower case with '\' as '/': how the game keys
// its UI textures, and how VISE keys its pictures.
constexpr uint64_t ui_texture_key(std::string_view name)
{
    constexpr uint64_t c1 = 0x87C37B91114253D5ull, c2 = 0x4CF5AD432745937Full;
    const auto rotl = [](uint64_t x, int r) { return x << r | x >> (64 - r); };
    const auto fmix = [](uint64_t k) {
        k ^= k >> 33; k *= 0xFF51AFD7ED558CCDull; k ^= k >> 33; k *= 0xC4CEB9FE1A85EC53ull; k ^= k >> 33;
        return k;
    };
    const auto at = [&](size_t i) -> uint64_t {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        else if (c == '\\') c = '/';
        return (unsigned char)c;
    };
    const auto word = [&](size_t i, size_t n) {   // up to 8 bytes from i, little endian
        uint64_t k = 0;
        for (size_t j = 0; j < n; ++j) k |= at(i + j) << (8 * j);
        return k;
    };
    const size_t len = name.size(), blocks = len / 16;
    uint64_t h1 = 0, h2 = 0;
    for (size_t b = 0; b < blocks; ++b) {
        uint64_t k1 = word(b * 16, 8), k2 = word(b * 16 + 8, 8);
        k1 *= c1; k1 = rotl(k1, 31); k1 *= c2; h1 ^= k1;
        h1 = rotl(h1, 27); h1 += h2; h1 = h1 * 5 + 0x52DCE729;
        k2 *= c2; k2 = rotl(k2, 33); k2 *= c1; h2 ^= k2;
        h2 = rotl(h2, 31); h2 += h1; h2 = h2 * 5 + 0x38495AB5;
    }
    const size_t tail = len - blocks * 16, t = blocks * 16;
    if (tail > 8) { uint64_t k2 = word(t + 8, tail - 8); k2 *= c2; k2 = rotl(k2, 33); k2 *= c1; h2 ^= k2; }
    if (tail > 0) { uint64_t k1 = word(t, tail < 8 ? tail : 8); k1 *= c1; k1 = rotl(k1, 31); k1 *= c2; h1 ^= k1; }
    h1 ^= len; h2 ^= len;
    h1 += h2; h2 += h1;
    h1 = fmix(h1); h2 = fmix(h2);
    h1 += h2;
    return h1;
}
// The keys VISE's documentation gives, and radio_mudclub as it is in the game's ttdb_ui.ttpf (1.0.2.1).
static_assert(ui_texture_key("loading_screen_01") == 0x4139DEC467B6636Bull);
static_assert(ui_texture_key("radio_mudclub") == 0x4565E7460CD71E92ull);
// radio_mudclub: the default logo on the wheel.
constexpr uint64_t kCustomLogoAsset = ui_texture_key("radio_mudclub");

// The texture name of station `slot`'s own logo (slot from 0): "gta6cr/station_1" ... "gta6cr/station_12".
uint64_t station_logo_asset(int slot);

// VISE's scripts folder, the only place its overlay reads fonts and pictures from. "" without VISE.
std::wstring vise_scripts_folder();

// Once, at the start: the default logo (empty: the CUSTOM artwork) and each station's icon (icons[i] for the
// station in slot i; empty: it shows the default logo). False when this VISE has no game UI pictures at all.
// Each station keeps the default logo until VISE has its picture (station_logos_tick).
// `host`: VISE's host table, for copying VISE's own lines about its game UI and pictures into the plugin's log
// (read_log, VISE 0.6 and later; nullptr: not copied).
bool station_logos_start(LogFn log, const std::wstring& default_logo, const std::vector<std::wstring>& icons,
                         const vise_host_api_v1* host = nullptr);
// VISE can't show the default logo: the plugin's own logo hook (custom_logo.hpp) takes over.
bool station_logos_failed();

// True once VISE has handed over its game UI (normally already when station_logos_start returns). While false the
// default logo needs the plugin's own logo hook.
bool station_logos_ui_ready();

// VISE's vise_core_get_gameui_api from the VISE core that hands its game UI over (several can be loaded: one a
// runner brought, one running the game); before any does, the first core's. nullptr: no VISE core is loaded.
void* vise_gameui_getter(const vise_host_api_v1* host);
// From the game's script thread, every tick: loads the pictures once VISE's game UI is there (checks 4 times
// a second). A station whose picture can't be shown goes back to the default logo.
void station_logos_tick(double dt);
// At the end: gives the logos back to the game (best effort: VISE takes pictures back only on the script thread).
void station_logos_stop();

} // namespace fm
