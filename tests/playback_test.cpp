// Tests the real decoder and worker. Replace the waveOut endpoint (CI need not have speakers)
// and have a server's song cache "download" a local WAV; no external players or downloaders are started.
#include "../src/radio_engine.hpp"
#include "../src/server_music.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>

namespace {
DWORD rate_hz, frame_size;
MMRESULT test_open(HWAVEOUT* dev, UINT, LPCWAVEFORMATEX fmt, DWORD_PTR, DWORD_PTR, DWORD) {
    rate_hz = fmt->nSamplesPerSec;
    frame_size = fmt->nBlockAlign;
    *dev = reinterpret_cast<HWAVEOUT>(1);
    return MMSYSERR_NOERROR;
}
MMRESULT test_device(HWAVEOUT) { return MMSYSERR_NOERROR; }
MMRESULT test_header(HWAVEOUT, WAVEHDR*, UINT) { return MMSYSERR_NOERROR; }
MMRESULT test_write(HWAVEOUT, WAVEHDR* hdr, UINT) {
    Sleep(hdr->dwBufferLength * 1000 / (rate_hz * frame_size));
    hdr->dwFlags |= WHDR_DONE;
    return MMSYSERR_NOERROR;
}
}
namespace fm {
SongCache fixture_jellyfin("jellyfin-");
SongCache* test_server_songs(const std::string& id) {
    return fixture_jellyfin.owns(id) ? &fixture_jellyfin : nullptr;
}
}
#define server_songs test_server_songs
#define waveOutOpen test_open
#define waveOutClose test_device
#define waveOutPause test_device
#define waveOutRestart test_device
#define waveOutReset test_device
#define waveOutPrepareHeader test_header
#define waveOutUnprepareHeader test_header
#define waveOutWrite test_write
#include "../src/radio_engine.cpp"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {
void silent(const char*, ...) {}
void write_silence(const fs::path& path, uint32_t seconds = 12) {
    std::ofstream f(path, std::ios::binary);
    auto u16 = [&](uint16_t n) { f.write(reinterpret_cast<const char*>(&n), 2); };
    auto u32 = [&](uint32_t n) { f.write(reinterpret_cast<const char*>(&n), 4); };
    const uint32_t rate = 22050, bytes = rate * 2 * seconds;
    f.write("RIFF", 4); u32(36 + bytes); f.write("WAVEfmt ", 8); u32(16);
    u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16);
    f.write("data", 4); u32(bytes); f << std::string(bytes, '\0');
}
// A local song, as the stations give them to the engine.
fm::Track local(const std::wstring& file) {
    fm::Track t;
    t.id = fm::narrow(file);
    t.file = file;
    t.title = fm::narrow(fs::path(file).stem().wstring());
    return t;
}
std::vector<fm::Track> locals(const std::vector<std::wstring>& files) {
    std::vector<fm::Track> out;
    for (const auto& f : files) out.push_back(local(f));
    return out;
}
// A Jellyfin song, 12 s long.
fm::Track remote(const std::string& id, const std::string& title, const std::string& artist = "") {
    fm::Track t;
    t.id = id;
    t.title = title;
    t.artist = artist;
    t.duration = 12;
    return t;
}
// Station 0: the music folder's songs. Station 1: a station with no songs (a detour that plays nothing).
// Station 2: a station of Jellyfin songs, set by each test.
struct Fixture {
    fm::RadioEngine engine;
    explicit Fixture(const std::vector<std::wstring>& files, fm::DjHooks dj = {}) {
        engine.set_dj(std::move(dj));
        engine.start(silent, {{L"Local"}, {L"Nothing here"}, {L"Jellyfin"}}, false, 0, 0);
        engine.set_tracks(0, locals(files));
        engine.set_tracks(1, {});
        engine.set_radio_clock(true);
        engine.set_clock_running(true);
        engine.heartbeat();
        engine.set_playing(true);
    }
    ~Fixture() { engine.stop(); }
    void pump(std::chrono::milliseconds ms) {
        auto until = std::chrono::steady_clock::now() + ms;
        do { engine.heartbeat(); Sleep(10); } while (std::chrono::steady_clock::now() < until);
    }
    template<class P> bool until(P accepts) {
        auto deadline = std::chrono::steady_clock::now() + 2500ms;
        do {
            if (accepts(engine.now_playing())) return true;
            pump(10ms);
        } while (std::chrono::steady_clock::now() < deadline);
        auto n = engine.now_playing();
        std::cerr << " (observed " << n.title << " at " << n.pos_s << " s)";
        return false;
    }
    bool hear(const char* title, double after = 0) {
        return until([&](const fm::NowPlaying& n) { return n.title == title && n.pos_s >= after && n.len_s > 0; });
    }
};
#define CHECK(expr) do { if (!(expr)) { std::cerr << " FAIL line " << __LINE__ << ": " #expr << '\n'; return false; } } while (0)
bool refresh(const std::vector<std::wstring>& files, bool ready) {
    Fixture f(files);
    CHECK(f.hear("A", 0.1));
    f.engine.next_track(); CHECK(f.hear("B"));
    f.engine.set_tracks(2, ready ? std::vector<fm::Track>{remote("jellyfin-fixture","Fixture")}
                                : std::vector<fm::Track>{});
    CHECK(f.engine.track_list_state(2) == (ready ? 1 : 2));
    f.pump(150ms); f.engine.next_track();
    CHECK(f.hear("C"));
    return true;
}
// The station's songs change while one plays (a song added to or taken out of the music folder).
bool songs_changed(const std::vector<std::wstring>& files, const std::wstring& added, int scenario) {
    Fixture f(files);
    CHECK(f.hear("A", 0.1));
    if (scenario == 0) {
        // A song added in front of the one playing: the next one is still the one after it.
        f.engine.set_tracks(0, locals({added, files[0], files[1], files[2]}));
        f.pump(160ms); f.engine.next_track();
        CHECK(f.hear("B"));
    } else if (scenario == 1) {
        // The song playing is taken out: it plays on, then the list starts from its top.
        f.engine.set_tracks(0, locals({files[1], files[2]}));
        f.pump(160ms); CHECK(f.hear("A"));
        f.engine.next_track(); CHECK(f.hear("B"));
    } else {
        // Two changes while it plays: still the song after it.
        f.engine.set_tracks(0, locals({files[0], files[2]}));
        f.pump(160ms); f.engine.set_tracks(0, locals({added, files[0], files[2]}));
        f.pump(160ms); f.engine.next_track();
        CHECK(f.hear("C"));
    }
    return true;
}
bool remote_refresh(const std::vector<std::wstring>& files, const std::string& server) {
    Fixture f(files);
    CHECK(f.hear("A", 0.1));
    std::vector<fm::Track> list = {remote(server + "a","Remote A"), remote(server + "b","Remote B")};
    f.engine.set_tracks(2, list);
    f.engine.prev_station();   // station 0 back to 2, the Jellyfin one
    CHECK(f.hear("Remote A"));
    f.engine.set_tracks(1, {remote(server + "x","Elsewhere")});   // another station's songs: no change here
    f.engine.next_track(); CHECK(f.hear("Remote B"));
    f.engine.set_tracks(2, {remote(server + "c","Remote C")});
    f.engine.next_track(); CHECK(f.hear("Remote C"));
    return true;
}
// Songs the server can't give are passed over, and seeking works in the ones it can.
bool server_trouble(const std::vector<std::wstring>& files) {
    Fixture f(files);
    f.engine.set_tracks(2, {remote("jellyfin-a","Remote A","Band"), remote("jellyfin-broken","Broken"), remote("jellyfin-b","Remote B")});
    f.engine.prev_station();   // station 0 back to 2, the Jellyfin one
    CHECK(f.hear("Remote A", 0.1));
    CHECK(f.engine.now_playing().artist == "Band" && f.engine.now_playing().len_s == 12);
    f.engine.seek_by(5000); CHECK(f.hear("Remote A", 4.5));
    f.engine.next_track(); CHECK(f.hear("Remote B"));
    f.engine.set_tracks(2, {remote("jellyfin-broken","Broken")});
    f.engine.next_track(); f.pump(300ms);
    f.engine.next_station(); CHECK(f.hear("A"));   // nothing playable there: other stations still work
    return true;
}
bool clock_off(const std::vector<std::wstring>& files, bool empty) {
    Fixture f(files);
    f.engine.set_radio_clock(false);
    CHECK(f.hear("A", 0.1));
    f.engine.next_track(); CHECK(f.hear("B"));
    f.engine.seek_by(3200); CHECK(f.hear("B", 3.0));
    const double before = f.engine.now_playing().pos_s;
    if (empty) {
        f.engine.next_station();
        CHECK(f.until([](const fm::NowPlaying& n) { return n.len_s == 0; }));
    } else {
        f.engine.set_tracks(2, {remote("jellyfin-x","Remote X")});
        f.engine.prev_station(); CHECK(f.hear("Remote X"));
    }
    f.pump(950ms);
    if (empty) f.engine.prev_station(); else f.engine.next_station();
    CHECK(f.hear("B"));
    double moved = f.engine.now_playing().pos_s - before;
    CHECK(moved >= -0.10 && moved < 0.50);
    f.engine.next_track(); CHECK(f.hear("C"));
    return true;
}
bool detour(const std::vector<std::wstring>& files, bool pause, bool cross_end) {
    Fixture f(files);
    CHECK(f.hear("A", 0.15));
    if (cross_end) { f.engine.seek_by(10700); CHECK(f.hear("A", 10.7)); }
    const auto before = f.engine.now_playing().pos_s;
    f.engine.next_station();
    CHECK(f.until([](const fm::NowPlaying& n) { return n.len_s == 0; }));
    if (pause) f.engine.set_clock_running(false);
    f.pump(cross_end ? 1900ms : 1300ms);
    f.engine.set_clock_running(true);
    f.engine.prev_station();
    if (cross_end) { CHECK(f.hear("B")); CHECK(f.engine.now_playing().pos_s > 0.25); }
    else {
        // Check the first restored position, not where the song eventually gets to.
        CHECK(f.hear("A"));
        double moved = f.engine.now_playing().pos_s - before;
        std::cout << " detour progress=" << moved << " s";
        CHECK(pause ? moved < 0.50 : moved >= 1.0 && moved < 2.0);
    }
    return true;
}
// The DJ: what the engine told it, and what it said.
struct DjLog {
    std::mutex mu;
    std::vector<std::string> started;    // "A>B": a song started, and the one after it
    std::vector<std::string> ended;      // the next song, each time a song ended by itself
    std::wstring clip;                   // "" = nothing to say
    fm::DjHooks hooks() {
        fm::DjHooks h;
        h.song_started = [this](int station, const fm::Track& now, const fm::Track* next) {
            std::lock_guard<std::mutex> lk(mu);
            started.push_back(std::to_string(station) + ":" + now.title + ">" + (next ? next->title : "?"));
        };
        h.song_ended = [this](int, const fm::Track* next) {
            std::lock_guard<std::mutex> lk(mu);
            ended.push_back(next ? next->title : "?");
            return fm::Talk{clip, "Bandit on the mic"};
        };
        return h;
    }
    size_t ends() { std::lock_guard<std::mutex> lk(mu); return ended.size(); }
    bool was_started(const std::string& s) { return times_started(s) > 0; }
    int times_started(const std::string& s) {
        std::lock_guard<std::mutex> lk(mu);
        int n = 0;
        for (const auto& x : started) n += x == s;
        return n;
    }
};
// A song that ends by itself is followed by the DJ's clip, then the next song; a skipped one isn't.
bool dj_talks(const std::vector<std::wstring>& files, const std::wstring& clip) {
    DjLog dj;
    dj.clip = clip;
    Fixture f(files, dj.hooks());
    CHECK(f.hear("A", 0.1));
    CHECK(dj.was_started("0:A>B") && dj.ends() == 0);
    f.engine.seek_by(11500);
    CHECK(f.hear("Bandit on the mic"));
    CHECK(dj.ends() == 1 && dj.ended[0] == "B");
    CHECK(f.engine.now_playing().len_s > 0.9 && f.engine.now_playing().len_s < 2.5);
    int station = -1; std::wstring song; double pos = 0;
    CHECK(!f.engine.now_song(station, song, pos));   // nothing to remember in the middle of the DJ's talk
    CHECK(f.hear("B"));                               // after the clip, the next song from its start
    CHECK(f.engine.now_playing().pos_s < 1.0);
    CHECK(dj.ends() == 1 && dj.was_started("0:B>C"));   // the clip's own end doesn't call the DJ
    f.engine.next_track(); CHECK(f.hear("C"));
    CHECK(dj.ends() == 1);                            // skipped: no DJ
    return true;
}
// Skipping the DJ goes straight to the next song; nothing to say goes straight on too.
bool dj_skipped(const std::vector<std::wstring>& files, const std::wstring& clip) {
    DjLog dj;
    dj.clip = clip;
    Fixture f(files, dj.hooks());
    CHECK(f.hear("A", 0.1));
    f.engine.seek_by(11500); CHECK(f.hear("Bandit on the mic"));
    f.engine.next_track(); CHECK(f.hear("B"));
    CHECK(f.engine.now_playing().pos_s < 0.5);
    {
        std::lock_guard<std::mutex> lk(dj.mu);
        dj.clip.clear();                              // the DJ has nothing ready
    }
    f.engine.seek_by(11500); CHECK(f.hear("C"));
    CHECK(dj.ends() == 2);
    return true;
}
// Repeat: no DJ before the same song again; after the repeat is used up, the DJ talks.
bool dj_repeat(const std::vector<std::wstring>& files, const std::wstring& clip) {
    DjLog dj;
    dj.clip = clip;
    Fixture f(files, dj.hooks());
    CHECK(f.hear("A", 0.1));
    f.engine.set_repeat_count(1);
    f.engine.set_repeat(true);
    f.engine.seek_by(11500);
    // A has started again (not just: A near its start, which it still is until the seek is done).
    CHECK(f.until([&](const fm::NowPlaying&) { return dj.times_started("0:A>B") == 2; }));
    CHECK(f.until([](const fm::NowPlaying& n) { return n.title == "A" && n.pos_s < 1.0 && n.len_s > 0; }));
    CHECK(dj.ends() == 0);
    f.engine.seek_by(11500); CHECK(f.hear("Bandit on the mic"));
    CHECK(dj.ends() == 1);
    return true;
}
// Leaving the station while the DJ talks: coming back, the next song plays (not the clip, not the last song).
bool dj_detour(const std::vector<std::wstring>& files, const std::wstring& clip) {
    DjLog dj;
    dj.clip = clip;
    Fixture f(files, dj.hooks());
    CHECK(f.hear("A", 0.1));
    f.engine.seek_by(11500); CHECK(f.hear("Bandit on the mic"));
    f.engine.next_station();
    CHECK(f.until([](const fm::NowPlaying& n) { return n.len_s == 0; }));
    f.pump(400ms);
    f.engine.prev_station(); CHECK(f.hear("B"));
    CHECK(dj.ends() == 1);
    return true;
}
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 2 || !fs::create_directories(argv[1])) {
        std::cerr << "Supply a fresh fixture directory.\n"; return 2;
    }
    fs::path root = argv[1];
    std::vector<std::wstring> files;
    for (auto name : {L"A.wav", L"B.wav", L"C.wav"}) {
        write_silence(root / name); files.push_back((root / name).wstring());
    }
    auto added = (root / L"0.wav").wstring(); write_silence(added);
    auto clip = (root / L"dj-clip.wav").wstring(); write_silence(clip, 1);
    const auto download = [&](const std::string& id, const std::wstring& to) -> std::string {
        std::error_code ec;
        return id.ends_with("broken") || !fs::copy_file(files[0], to, ec) ? "" : ".wav";
    };
    fm::fixture_jellyfin.start(silent, (root / L"jellyfin").wstring(), 256, download);
    int failures = 0;
    auto run = [&](const char* name, bool pass) {
        std::cout << ' ' << name << (pass ? ": PASS\n" : ": FAIL\n"); failures += !pass;
    };
    run("unrelated playlist ready", refresh(files, true));
    run("unrelated playlist empty", refresh(files, false));
    run("song added in front of the one playing", songs_changed(files, added, 0));
    run("song playing taken out", songs_changed(files, added, 1));
    run("two changes while a song plays", songs_changed(files, added, 2));
    run("detour to a station with no songs", detour(files, false, false));
    run("paused detour", detour(files, true, false));
    run("detour across track end", detour(files, false, true));
    run("current versus other station's songs refresh", remote_refresh(files, "jellyfin-"));
    run("Jellyfin songs that can't be had", server_trouble(files));
    run("clock Off, empty-station detour holds position and order", clock_off(files, true));
    run("clock Off, Jellyfin detour holds position and order", clock_off(files, false));
    run("DJ talks between songs that end by themselves", dj_talks(files, clip));
    run("DJ skipped, and nothing to say", dj_skipped(files, clip));
    run("DJ waits for a repeat to be used up", dj_repeat(files, clip));
    run("leaving the station while the DJ talks", dj_detour(files, clip));
    fm::fixture_jellyfin.stop();
    return failures ? 1 : 0;
}
