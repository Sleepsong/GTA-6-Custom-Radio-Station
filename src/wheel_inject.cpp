// wheel_inject.cpp  --  put the stations on the radio wheel, one slot each (PC / Xbox build 1.0.2.1).
//
// Port of GTA6-FM's PS5 game_add_custom() + game_ui_entry() (src/player/game.c), with offsets
// confirmed by the wheel probe on the user's PC build:
//
//                         PS5 (PPSA38500)   PC 1.0.2.1   probe evidence
//   radio object ptr      eboot+0xDCEC6C0   +0x0AB5CDF8  object found, list/counts valid
//   UI table / count      +0x008 / +0x010   same         24 entries, fd094486 + 914c61b6 present
//   station list          +0x040            same         22 wheel stations in order
//   total count           +0x840            same         141
//   wheel count           +0x964            same         22
//   list-changed flag     +0x978            +0x978?      (byte written, see below)
//   current station       +0xF68            +0xF60       current-station pointer
//   station asset ptr     +0x368            +0x360       hashes resolve at +0x360
//   station self-ptrs     0/18/198/270      0/18/190/268
//
// The clone lives in memory this plugin allocates (PS5 had to borrow an unused BSS page).
// Instead of the PS5's field-by-field reset (its offsets before +0x190 are not known on PC yet),
// the template station is copied whole, its self-pointers are rebased, and the cloned asset
// gets the Custom hash with its track lists cleared, so the game has nothing to play on it.
//
// Several stations: one clone per station, each in its own 0x1000-byte block with its own asset copy, hash
// (custom_slot_hash) and order key. The order key (asset +0xC) is set above the stock stations', 1000 apart, the
// way ViceRadio puts its stations after the stock ones (see VISE docs/ui/radio.md), so they keep the order of
// the station files on the wheel.

#include "wheel_inject.hpp"
#include "wheel_probe.hpp"
#include "world_mix.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace fm {
namespace {

constexpr uintptr_t kRadioPtrRva = 0x0AB5CDF8;
constexpr uint32_t O_TAB = 0x8, O_TAB_CNT = 0x10, O_LIST = 0x40, O_COUNT = 0x840, O_WHEEL = 0x964;
constexpr uint32_t O_CHANGE = 0x978, O_CUR = 0xF60;
constexpr uint32_t ST_SIZE = 0x668;     // PS5 0x670, minus the 8-byte shift seen on PC
constexpr uint32_t ST_ASSET = 0x360;
constexpr uint32_t AS_OFF = 0x700, AS_MAX = 0x400;
constexpr uint32_t ICON_DONOR = 0x914C61B6u;
constexpr uint32_t kTemplateStationHash = 0xFD094486u;   // joaat("radio_mudclub"), Thrillbilly Mud Club Radio

uintptr_t g_obj = 0;
int g_n = 1;                              // stations on the wheel
uint8_t* g_clones[kMaxCustomSlots] = {};  // 0x1000 bytes each: station at +0, asset at +0x700
uint8_t* g_clone = nullptr;               // the first station's (world mix, genre)
bool g_built = false;                     // every clone built
int g_icon_slot = -1;
uint32_t g_labels[kMaxCustomSlots] = {};  // text label for each station's name (0 = the template's, set by the plugin)
uint64_t g_logos[kMaxCustomSlots] = {};   // each station's own logo texture (0 = the default)
uint64_t g_default_logo = 0;              // the default logo's texture, found at the first ui_entry
uint8_t* g_tab = nullptr;
bool g_silence = true;
// Long show: the station whose track list Custom takes instead of the template's (0 = the template's).
// The Vault, Worldwide FM and On U each hold a single show of 50 min to 2 h, so with one of those lists
// Custom's hidden track changes about once an hour instead of every few minutes (each change starts a new
// stream, which is where your music has to move over).
uint32_t g_carrier = 0;

// World mix: the genre Custom carries, so passing cars and world radios can pick it (see
// wheel_set_world_genre). Station +0x380 points at the station's genre object (game metadata type
// 0x15: header "15 xx aa aa aa 00 00 00", name hash joaat("RADIO_GENRE_<name>") at +8). Every
// genre-based pick in the game (a driver's taste, a shop's or bar's genre list) compares this
// pointer, so while it is empty the game never chooses Custom by itself.
constexpr uint32_t ST_GENRE = 0x380;
std::string g_genre_name;         // as written in radio.ini ("" = none)
uint64_t g_genre_want = 0;        // genre object Custom should carry (0 = none)
uint64_t g_tpl_genre = 0;         // the template station's own genre object (a known good one)
bool g_genre_resolved = false;

bool rd(uintptr_t a, void* out, size_t n)
{
    if (a < 0x10000) return false;
    __try { memcpy(out, reinterpret_cast<const void*>(a), n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool wr(uintptr_t a, const void* in, size_t n)
{
    if (a < 0x10000) return false;
    __try { memcpy(reinterpret_cast<void*>(a), in, n); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
uint64_t rq(uintptr_t a) { uint64_t v = 0; rd(a, &v, 8); return v; }
uint32_t rd32(uintptr_t a) { uint32_t v = 0; rd(a, &v, 4); return v; }

uint32_t station_hash(uintptr_t s)
{
    const uint64_t a = rq(s + ST_ASSET);
    return a ? rd32(a + 8) : 0;
}

void hexdump(LogFn L, const char* tag, uintptr_t a, size_t n)
{
    for (size_t off = 0; off < n; off += 32) {
        uint8_t b[32] = {};
        rd(a + off, b, 32);
        char line[128];
        int k = snprintf(line, sizeof line, "%s +%03zX:", tag, off);
        for (int i = 0; i < 32; ++i) k += snprintf(line + k, sizeof line - k, i % 8 ? "%02x" : " %02x", b[i]);
        L("%s", line);
    }
}

bool is_ours(uintptr_t s)
{
    if (!s) return false;
    for (int i = 0; i < kMaxCustomSlots; ++i)
        if (g_clones[i] && (uintptr_t)g_clones[i] == s) return true;
    return false;
}

bool is_genre_obj(uint64_t p)
{
    uint8_t h[8];
    return rd((uintptr_t)p, h, 8) && h[0] == 0x15 && h[2] == 0xAA && h[3] == 0xAA && h[4] == 0xAA &&
           h[5] == 0 && h[6] == 0 && h[7] == 0;
}

// A genre object the game is using, to search the others from: they all sit together in the game's
// radio data (about 1.5 KB for the 79 genres of 1.0.2.1).
uint64_t known_genre()
{
    if (is_genre_obj(g_tpl_genre)) return g_tpl_genre;
    const uint32_t wheel = g_obj ? rd32(g_obj + O_WHEEL) : 0;
    for (uint32_t i = 0; i < wheel && i < 64; ++i) {
        const uint64_t s = rq(g_obj + O_LIST + 8ull * i);
        if (s && !is_ours((uintptr_t)s) && is_genre_obj(rq((uintptr_t)s + ST_GENRE)))
            return rq((uintptr_t)s + ST_GENRE);
    }
    return 0;
}

// The genre object with this name hash, searched near a known one.
uint64_t find_genre(uint64_t from, uint32_t hash)
{
    constexpr uint64_t kSpan = 0x4000;
    static uint8_t buf[2 * kSpan + 16];
    const uint64_t lo = (from - kSpan) & ~0xFFFull;
    const size_t n = sizeof buf - 16;
    for (size_t off = 0; off < n; off += 0x1000)   // page by page: an unreadable page stays zero
        if (!rd((uintptr_t)(lo + off), buf + off, 0x1000)) memset(buf + off, 0, 0x1000);
    memset(buf + n, 0, 16);
    for (size_t i = 0; i + 12 <= n; ++i) {
        if (buf[i] != 0x15 || buf[i + 2] != 0xAA || buf[i + 3] != 0xAA || buf[i + 4] != 0xAA ||
            buf[i + 5] || buf[i + 6] || buf[i + 7])
            continue;
        uint32_t h;
        memcpy(&h, buf + i + 8, 4);
        if (h == hash) return lo + i;
    }
    return 0;
}

void resolve_genre(LogFn L)
{
    g_genre_resolved = true;
    g_genre_want = 0;
    std::string name;
    for (char ch : g_genre_name) name += (ch >= 'A' && ch <= 'Z') ? char(ch - 'A' + 'a') : ch;
    if (name.empty() || name == "none" || name == "off" || name == "0") {
        L("world mix: Custom has no genre (world_genre=none)");
        return;
    }
    if (name == "any") {
        L("world mix: Custom has no genre of its own (world_genre=any): world_share decides how often");
        return;
    }
    const uint64_t from = known_genre();
    if (!from) { L("world mix: no station genre found to start from; Custom stays out of the mix"); return; }
    g_genre_want = find_genre(from, world_genre_hash(name.c_str()));
    if (g_genre_want)
        L("world mix: Custom has the genre '%s': cars and world radios that like it may play Custom",
          name.c_str());
    else
        L("world mix: the game has no genre '%s' (see the list in radio.ini); Custom stays out of the mix",
          name.c_str());
}

bool find_object(LogFn L)
{
    uint8_t* base = find_game_base();
    static bool said = false;
    if (!base) { if (!said) L("wheel: game image not found"); said = true; return false; }
    g_obj = (uintptr_t)rq((uintptr_t)base + kRadioPtrRva);
    if (!g_obj) { if (!said) L("wheel: radio object not created yet, waiting"); said = true; return false; }
    return true;
}

// The stations' own name/logo records in the wheel's UI table ({station hash, text label, logo, 0}).
// The PS5 mod re-labelled the fd094486 (Thrillbilly) record instead; this appends new ones so
// every existing record stays exactly as the game made it.
void ui_entry(LogFn L, uint32_t wheel)
{
    const uintptr_t tab = (uintptr_t)rq(g_obj + O_TAB);
    uint16_t cnt = 0, cap = 0;
    rd(g_obj + O_TAB_CNT, &cnt, 2);
    rd(g_obj + O_TAB_CNT + 2, &cap, 2);
    if (!tab || !cnt || cnt > 400) { L("wheel: ui table not as expected (%u)", cnt); return; }

    // Default logo: copied by value from another record (that record is not changed).
    // station_icon = -1: the logo of the hidden station Custom is copied from (Thrillbilly Mud Club
    // Radio, not on the wheel); custom_logo.cpp gives that texture the user's own logo.
    uint32_t want = ICON_DONOR;
    if (g_icon_slot == -1)
        want = kTemplateStationHash;
    else if (g_icon_slot > 0 && (uint32_t)g_icon_slot < wheel)
        want = station_hash((uintptr_t)rq(g_obj + O_LIST + 8ull * (g_icon_slot - 1)));
    auto find_logo = [&](uint32_t hash) -> uint64_t {
        for (uint16_t i = 0; i < cnt; ++i)
            if (rd32(tab + i * 0x18u) == hash) return rq(tab + i * 0x18u + 8);
        return 0;
    };
    uint64_t logo = find_logo(want);
    if (!logo && want != ICON_DONOR) {
        L("wheel: no logo for station %08X (station_icon=%d), using the default", want, g_icon_slot);
        logo = find_logo(ICON_DONOR);
    }
    g_default_logo = logo;

    // Records already there (the game kept our table): refreshed in place.
    bool have[kMaxCustomSlots] = {};
    int missing = 0;
    for (int k = 0; k < g_n; ++k) {
        const uint32_t h = custom_slot_hash(k);
        const uint32_t lbl = g_labels[k] ? g_labels[k] : kTemplateStationHash;
        const uint64_t tex = g_logos[k] ? g_logos[k] : logo;
        for (uint16_t i = 0; i < cnt && !have[k]; ++i)
            if (rd32(tab + i * 0x18u) == h) {
                wr(tab + i * 0x18u + 4, &lbl, 4);
                if (tex) wr(tab + i * 0x18u + 8, &tex, 8);
                have[k] = true;
            }
        if (!have[k]) ++missing;
    }
    if (!missing) { L("wheel: station ui records already present, refreshed"); return; }

    std::vector<uint8_t> recs;
    for (int k = 0; k < g_n; ++k) {
        if (have[k]) continue;
        uint8_t rec[0x18] = {};
        const uint32_t h = custom_slot_hash(k);
        const uint32_t lbl = g_labels[k] ? g_labels[k] : kTemplateStationHash;
        const uint64_t tex = g_logos[k] ? g_logos[k] : logo;
        memcpy(rec, &h, 4);
        memcpy(rec + 4, &lbl, 4);
        memcpy(rec + 8, &tex, 8);
        recs.insert(recs.end(), rec, rec + sizeof rec);
    }
    L("wheel: ui table %llx count %u capacity %u, %d record(s) to add", (unsigned long long)tab, cnt, cap, missing);
    if (cap >= cnt + missing && cap < 1024) {
        // Room in the game's own array: append in place.
        const uint16_t c1 = uint16_t(cnt + missing);
        if (wr(tab + cnt * 0x18u, recs.data(), recs.size()) && wr(g_obj + O_TAB_CNT, &c1, 2))
            L("wheel: %d station ui record(s) appended at %u", missing, cnt);
        return;
    }
    // Full: move the table to our own (larger) copy. The game's array is left allocated.
    if (!g_tab) g_tab = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x4000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!g_tab || (cnt + (uint32_t)missing) * 0x18u > 0x4000) { L("wheel: ui table copy failed"); return; }
    if ((uintptr_t)g_tab != tab && !rd(tab, g_tab, cnt * 0x18u)) { L("wheel: ui table unreadable"); return; }
    memcpy(g_tab + cnt * 0x18u, recs.data(), recs.size());
    const uint64_t nt = (uint64_t)(uintptr_t)g_tab;
    const uint16_t c1 = uint16_t(cnt + missing);
    bool ok = wr(g_obj + O_TAB, &nt, 8) && wr(g_obj + O_TAB_CNT, &c1, 2);
    if (ok && cap >= cnt && cap < 1024) { const uint16_t nc = c1; ok = wr(g_obj + O_TAB_CNT + 2, &nc, 2); }
    L("wheel: ui table moved to %p with %d station record(s) %s", g_tab, missing, ok ? "ok" : "FAILED");
}

// Rewrites a station's logo in the UI table (after a picture for it got ready, or stopped working).
void ui_set_logo(int slot)
{
    if (!g_obj || slot < 0 || slot >= g_n) return;
    const uintptr_t tab = (uintptr_t)rq(g_obj + O_TAB);
    uint16_t cnt = 0;
    rd(g_obj + O_TAB_CNT, &cnt, 2);
    if (!tab || !cnt || cnt > 400) return;
    const uint64_t tex = g_logos[slot] ? g_logos[slot] : g_default_logo;
    if (!tex) return;
    const uint32_t h = custom_slot_hash(slot);
    for (uint16_t i = 0; i < cnt; ++i)
        if (rd32(tab + i * 0x18u) == h) { wr(tab + i * 0x18u + 8, &tex, 8); return; }
}

// The largest order key (asset +0xC) of the game's own stations.
uint32_t stock_order_max(uint32_t count)
{
    uint32_t top = 0;
    for (uint32_t i = 0; i < count && i < 256; ++i) {
        const uintptr_t s = (uintptr_t)rq(g_obj + O_LIST + 8ull * i);
        if (!s || is_ours(s)) continue;
        const uint64_t a = rq(s + ST_ASSET);
        uint8_t head[0x10];
        if (!a || !rd((uintptr_t)a, head, sizeof head) || head[0] != 0x10) continue;
        uint32_t k;
        memcpy(&k, head + 0xC, 4);
        if (k > top && k < 0x10000000u) top = k;
    }
    return top;
}

bool build_clone(LogFn L, uintptr_t tpl, int slot, uint32_t order_key)
{
    uint8_t*& mem = g_clones[slot];
    if (!mem) {
        mem = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        if (!mem) { L("wheel: VirtualAlloc failed"); return false; }
    }
    uint8_t* const g_clone = mem;   // this station's block (the code below was written for one)
    const uint32_t hash = custom_slot_hash(slot);
    memset(g_clone, 0, 0x1000);
    if (!rd(tpl, g_clone, ST_SIZE)) { L("wheel: template unreadable"); return false; }

    // Rebase pointers that point inside the template onto the clone.
    const uintptr_t c = (uintptr_t)g_clone;
    int rebased = 0;
    for (uint32_t k = 0; k + 8 <= ST_SIZE; k += 8) {
        uint64_t v;
        memcpy(&v, g_clone + k, 8);
        if (v >= tpl && v < tpl + ST_SIZE) { v = c + (v - tpl); memcpy(g_clone + k, &v, 8); ++rebased; }
    }

    // PS5 game_add_custom() resets the clone to an empty, idle station. Offsets mapped to PC using the
    // template dumps (PS5 +0x14/+0x20/+0x120 unchanged on PC; PS5 +0x338.. and +0x370.. are 8 lower).
    auto put32 = [&](uint32_t o, uint32_t v) { memcpy(g_clone + o, &v, 4); };
    auto put64 = [&](uint32_t o, uint64_t v) { memcpy(g_clone + o, &v, 8); };
    put32(0x14, 0);                                   // inline list count
    memset(g_clone + 0x20, 0, 0x100);                 // inline list storage (+0x18 still points here)
    put32(0x120, 10); put64(0x124, 0); put32(0x12C, 0);
    put64(0x330, 0xFFFFFFFFull); put32(0x338, 0); put64(0x340, 0x7F); put64(0x348, 0x7F);
    memset(g_clone + 0x350, 0, 0x10);
    if (slot == 0) memcpy(&g_tpl_genre, g_clone + ST_GENRE, 8);   // the template's genre, before it is cleared
    memset(g_clone + 0x368, 0, 0x38);                 // playback state after the asset pointer
                                                      // (the genre at +0x380 too: set again below)
    put64(0x3A0, 0xBFF0000000000000ull);              // -1.0
    memset(g_clone + 0x3E7, 0, 0x60A - 0x3E7);
    put32(0x61C, 0xFFFFFFFFu);                        // no physical slot
    if (g_silence) {
        // Runtime track lists copied from the template (pointer + count pairs): empty them so the
        // game has no song to stream on Custom.
        put64(0x3C0, 0);
        put64(0x3D8, 0);
    } else if (g_carrier) {
        // Long show: take the carrier station's first runtime track list (pointer +0x3B8, count +0x3C0, state
        // +0x3C8; the template has 11 entries there), so the hidden track Custom's music plays over is its
        // long show. The second list (+0x3D0) stays the template's. The list is shared with that station.
        uintptr_t src = 0;
        const uint32_t n = rd32(g_obj + O_COUNT);
        for (uint32_t i = 0; i < n && i < 256 && !src; ++i) {
            const uintptr_t s = (uintptr_t)rq(g_obj + O_LIST + 8ull * i);
            if (s && s != tpl && station_hash(s) == g_carrier) src = s;
        }
        uint8_t a[0x18];
        if (!src) {
            if (slot == 0) L("wheel: long show: station %08X not found; the stations keep the template's songs", g_carrier);
        } else if (!rd(src + 0x3B8, a, sizeof a) || !rq(src + 0x3B8) || !rd32(src + 0x3C0)) {
            if (slot == 0) L("wheel: long show: station %08X has no track list yet; the stations keep the template's songs", g_carrier);
        } else {
            memcpy(g_clone + 0x3B8, a, sizeof a);
            if (slot == 0) L("wheel: long show: the stations play station %08X's track list (%u entries)", g_carrier, rd32(src + 0x3C0));
        }
    }

    // Asset (RadioStationSettings): copy, give it the Custom hash, drop its track lists (PS5 logic).
    const uintptr_t asset = (uintptr_t)rq(tpl + ST_ASSET);
    uint8_t as[AS_MAX] = {};
    if (!asset || !rd(asset, as, AS_MAX)) { L("wheel: template asset unreadable"); return false; }
    uint32_t alen = AS_MAX;
    for (uint32_t k = 12; k + 5 <= AS_MAX; ++k)
        if (as[k] == 0x10 && as[k + 2] == 0xa0 && as[k + 3] == 0xaa && as[k + 4] == 0xaa) { alen = k; break; }
    if (slot == 0) hexdump(L, "wheel: tpl-asset", asset, alen < 0x80 ? alen : 0x80);
    memcpy(as + 8, &hash, 4);
    if (order_key) memcpy(as + 0xC, &order_key, 4);   // after the stock stations, in the station files' order
    if (alen > 0x48) { memset(as + 0x3c, 0, 4); memset(as + 0x40, 0, alen - 0x40); }
    memset(as + 0x38, 0, 4);
    memcpy(g_clone + AS_OFF, as, alen);
    const uint64_t ca = c + AS_OFF;
    memcpy(g_clone + ST_ASSET, &ca, 8);

    L("wheel: station %d: clone %p (hash %08X, order %u) from template %llx (%d self-pointers rebased, asset %u bytes)",
      slot + 1, g_clone, hash, order_key, (unsigned long long)tpl, rebased, alen);
    // World mix: only the first station carries a genre; the others are only ever tuned to by the player.
    if (slot == 0) {
        resolve_genre(L);
        memcpy(g_clone + ST_GENRE, &g_genre_want, 8);
    } else {
        memset(g_clone + ST_GENRE, 0, 8);
    }
    return true;
}

} // namespace

void wheel_set_world_genre(const char* name)
{
    g_genre_name = name ? name : "";
    g_genre_want = 0;
    g_genre_resolved = false;
}

void wheel_keep_genre(LogFn L)
{
    if (!g_built) return;
    if (!g_genre_resolved) resolve_genre(L);
    uint64_t cur = 0;
    if (!rd((uintptr_t)g_clone + ST_GENRE, &cur, 8) || cur == g_genre_want) return;
    wr((uintptr_t)g_clone + ST_GENRE, &g_genre_want, 8);
    static int s_said = 0;
    if (s_said++ < 3) L("world mix: the game changed Custom's genre (%llx); set back", (unsigned long long)cur);
}

void wheel_set_station_count(int n) { if (!g_built) g_n = n < 1 ? 1 : n > kMaxCustomSlots ? kMaxCustomSlots : n; }
int wheel_station_count() { return g_n; }
void wheel_set_icon_slot(int slot) { g_icon_slot = slot; }
void wheel_set_silence(bool on) { g_silence = on; }
void wheel_set_carrier(uint32_t station_hash) { g_carrier = station_hash; }
void wheel_set_label(int slot, uint32_t label) { if (slot >= 0 && slot < kMaxCustomSlots) g_labels[slot] = label; }
void wheel_set_logo(int slot, uint64_t texture_key)
{
    if (slot < 0 || slot >= kMaxCustomSlots || g_logos[slot] == texture_key) return;
    g_logos[slot] = texture_key;
    if (g_built) ui_set_logo(slot);
}

void* wheel_custom_settings(int slot)
{
    return g_built && slot >= 0 && slot < g_n && g_clones[slot] ? g_clones[slot] + AS_OFF : nullptr;
}

uintptr_t wheel_clone(int slot) { return g_built && slot >= 0 && slot < g_n ? (uintptr_t)g_clones[slot] : 0; }
bool wheel_is_clone(uint64_t station) { return g_built && is_ours((uintptr_t)station); }

bool wheel_custom_on_wheel()
{
    if (!g_obj || !g_built) return false;
    const uint32_t wheel = rd32(g_obj + O_WHEEL);
    if (wheel == 0 || wheel > 64) return false;
    for (uint32_t i = 0; i < wheel; ++i)
        if (is_ours((uintptr_t)rq(g_obj + O_LIST + 8ull * i))) return true;
    return false;
}

int wheel_current_slot()
{
    if (!g_obj || !g_built) return -1;
    const uintptr_t cur = (uintptr_t)rq(g_obj + O_CUR);
    for (int i = 0; i < g_n; ++i)
        if (cur && (uintptr_t)g_clones[i] == cur) return i;
    return -1;
}

bool wheel_custom_is_current() { return wheel_current_slot() >= 0; }

bool wheel_inject(LogFn L)
{
    if (!find_object(L)) return false;
    if (wheel_custom_on_wheel()) return true;

    const uint32_t count = rd32(g_obj + O_COUNT), wheel = rd32(g_obj + O_WHEEL);
    L("wheel: obj %llx count %u wheel %u, %d station(s) to add", (unsigned long long)g_obj, count, wheel, g_n);
    if (count < 100 || count > 250 || wheel < 10 || wheel > 40) {
        L("wheel: unexpected count/wheel, not touching anything");
        return false;
    }
    // The list holds 256 pointers (+0x40 up to the count at +0x840).
    const int n = (int)std::min<uint32_t>((uint32_t)g_n, 255u - count);
    if (n < 1) { L("wheel: the station list is full"); return false; }
    uint64_t list[256] = {};
    if (!rd(g_obj + O_LIST, list, 8ull * count)) { L("wheel: list unreadable"); return false; }

    // Already in the list beyond the wheel (e.g. game rebuilt the wheel)? Then treat as fresh.
    if (!g_built) {
        const uintptr_t cur = (uintptr_t)rq(g_obj + O_CUR);
        uintptr_t tpl = 0;
        for (uint32_t i = 1; i < wheel && !tpl; ++i) {
            const uintptr_t s = (uintptr_t)list[i];
            if (!s || s == cur) continue;
            if (rq(s) == s && rq(s + 0x18) == s + 0x20 && rq(s + 0x190) == s + 0x198 && rq(s + 0x268) == s + 0x270)
                tpl = s;
        }
        if (!tpl) { L("wheel: no idle wheel station matched the template layout"); return false; }
        hexdump(L, "wheel: tpl", tpl, ST_SIZE);
        // Order keys: one station alone keeps the template's (where Custom always was); several go after the
        // stock stations, 1000 apart.
        const uint32_t top = n > 1 ? stock_order_max(count) : 0;
        if (n > 1) L("wheel: stock stations' order keys go up to %u", top);
        for (int k = 0; k < n; ++k)
            if (!build_clone(L, tpl, k, n > 1 ? top + 1000u * (uint32_t)(k + 1) : 0)) return false;
        g_clone = g_clones[0];
        g_n = n;
        g_built = true;
    }

    for (uint32_t i = 0; i < count; ++i)
        if (is_ours((uintptr_t)list[i])) {
            L("wheel: a station is in the station list at %u but off the wheel (%u); not re-adding", i, wheel);
            return false;
        }

    // Insert at list[wheel..] and shift the off-wheel stations up by n (their order is kept).
    uint64_t clones[kMaxCustomSlots] = {};
    for (int k = 0; k < g_n; ++k) clones[k] = (uint64_t)(uintptr_t)g_clones[k];
    const uint32_t c1 = count + (uint32_t)g_n, w1 = wheel + (uint32_t)g_n;
    bool ok = wr(g_obj + O_LIST + 8ull * (wheel + g_n), &list[wheel], 8ull * (count - wheel));
    ok = ok && wr(g_obj + O_COUNT, &c1, 4);
    ok = ok && wr(g_obj + O_LIST + 8ull * wheel, clones, 8ull * g_n);
    ok = ok && wr(g_obj + O_WHEEL, &w1, 4);
    const uint8_t one = 1;
    ok = ok && wr(g_obj + O_CHANGE, &one, 1);
    if (!ok) { L("wheel: list write failed"); return false; }
    L("wheel: %d station(s) added to the wheel from slot %u (wheel now %u, total %u)", g_n, wheel, w1, c1);
    hexdump(L, "wheel: obj", g_obj + 0x960, 0x40);
    ui_entry(L, w1);
    return true;
}

} // namespace fm
