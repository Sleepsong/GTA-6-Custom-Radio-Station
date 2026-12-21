// dj_service.cpp  --  The DJ (preview) at work. See dj_service.hpp.
//
// When a song starts on a station with a DJ (and it is the DJ's turn), a job goes to this thread: write what
// the DJ says (its lines, or Claude), have the voice service speak it, and make the clip. When the song ends
// by itself, the engine asks for the clip and plays it before the next song. A clip made for a song you
// skipped, or naming a next song that changed, is never played.
#include "dj_service.hpp"
#include "server_music.hpp"

#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <random>
#include <thread>

namespace fm {

namespace {

struct Slot {
    DjStation cfg;
    int count = 0;                  // songs since it last talked
    std::string song;               // the song playing now (its id)
    bool busy = false;              // a clip is being made
    bool ready = false;             // a clip is ready for the end of `for_song`
    std::string for_song;
    std::string next_id;            // the next song it names ("" = it names none)
    std::wstring file;
    std::vector<size_t> recent;     // its lines said last
    std::vector<std::string> said;  // what it said last (for Claude: say something else)
};

struct Job {
    int station = -1;
    std::string song, next_id;
    dj::Moment moment;
};

LogFn g_log = nullptr;
dj::Config g_cfg;
std::wstring g_dir;
std::mutex g_mu;
std::condition_variable g_cv;
std::deque<Job> g_jobs;
std::vector<Slot> g_slots;
std::thread g_thread;
std::atomic<bool> g_quit{false};
unsigned g_clip_no = 0;
std::string g_last_problem;
int g_problem_repeats = 0;

// The same problem again and again (a server that isn't running): said the first time, then every 10th.
void problem(std::string text)
{
    // A service's answer can repeat the key it was sent (a speech server saying which key it turned down): never
    // into radio.log.
    const char* env = getenv("ANTHROPIC_API_KEY");
    const std::string env_key = env ? env : "";
    const std::string* keys[] = {&g_cfg.claude_key, &g_cfg.elevenlabs_key, &g_cfg.server_key, &env_key};
    for (const std::string* key : keys)
        if (key->size() >= 4)
            for (size_t at = text.find(*key); at != std::string::npos; at = text.find(*key, at))
                text.replace(at, key->size(), "(your key)");
    if (text == g_last_problem && ++g_problem_repeats % 10 != 0) return;
    if (text != g_last_problem) g_problem_repeats = 0;
    g_last_problem = text;
    g_log("dj: %s", text.c_str());
}

dj::Song song_of(const Track& t)
{
    dj::Song s;
    s.title = t.title;
    s.artist = t.artist;
    s.album = t.album;
    if (!t.genres.empty()) s.genre = t.genres[0];
    return s;
}

unsigned long post(const std::string& url, const std::wstring& headers, const std::string& body, const wchar_t* accept,
                   std::string* answer)
{
    server::Get g;
    g.url = url;
    g.agent = L"GTA6CustomRadio-DJ/1.0";
    g.verb = L"POST";
    g.headers = L"Content-Type: application/json\r\n" + headers;
    g.data = body;
    g.accept = accept;
    g.receive_ms = 60000;
    g.quit = &g_quit;
    g.error_body = true;
    return server::http_get(g, answer);
}

std::wstring header(const std::string& name, const std::string& value)
{
    return server::widen(name) + L": " + server::widen(value) + L"\r\n";
}

// What the DJ says: Claude's words, or one of its lines.
std::string write(const Job& j, const dj::Persona& p, std::vector<size_t>& recent, const std::vector<std::string>& said,
                  bool& uses_next, std::mt19937& rng)
{
    if (g_cfg.writer == "claude") {
        std::string key = g_cfg.claude_key;
        if (key.empty())
            if (const char* env = getenv("ANTHROPIC_API_KEY")) key = env;
        if (key.empty()) {
            problem("writer = claude needs claude_api_key in dj.ini (or ANTHROPIC_API_KEY); the DJ says its lines");
        } else {
            std::string answer;
            const unsigned long status = post(g_cfg.claude_url + "/v1/messages",
                                              header("x-api-key", key) + header("anthropic-version", "2026-10-21") +
                                                  header("anthropic-beta", "server-side-fallback-2026-07-01"),
                                              dj::claude_body(g_cfg, p, j.moment, said), L"application/json", &answer);
            if (g_quit) return {};
            const dj::Written w = dj::claude_answer(status, answer);
            if (w.ok) {
                uses_next = j.moment.has_next;
                return dj::clean_line(w.text, p.name);
            }
            problem("Claude: " + w.why + "; the DJ says one of its lines instead");
        }
    }
    return dj::pick_line(p, j.moment, recent, (uint32_t)rng(), &uses_next);
}

bool save(const std::wstring& file, const std::string& bytes)
{
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(h, bytes.data(), (DWORD)bytes.size(), &put, nullptr) && put == bytes.size();
    CloseHandle(h);
    return ok;
}

void work()
{
    std::mt19937 rng((unsigned)GetTickCount64());
    while (!g_quit) {
        Job j;
        dj::Persona p;
        std::vector<size_t> recent;
        std::vector<std::string> said;
        std::string station_name;
        {
            std::unique_lock<std::mutex> lk(g_mu);
            g_cv.wait(lk, [] { return g_quit || !g_jobs.empty(); });
            if (g_quit) break;
            j = std::move(g_jobs.front());
            g_jobs.pop_front();
            Slot& s = g_slots[(size_t)j.station];
            if (s.song != j.song) {   // skipped before its turn came
                s.busy = false;
                continue;
            }
            p = s.cfg.persona;
            recent = s.recent;
            said = s.said;
            station_name = s.cfg.name;
        }
        bool uses_next = false;
        const std::string text = write(j, p, recent, said, uses_next, rng);
        auto done = [&](bool ok, const std::wstring& file) {
            std::lock_guard<std::mutex> lk(g_mu);
            Slot& s = g_slots[(size_t)j.station];
            s.busy = false;
            if (!ok) return;
            s.recent = recent;
            s.said.push_back(text);
            if (s.said.size() > 5) s.said.erase(s.said.begin());
            if (s.song != j.song) return;   // the song was skipped meanwhile
            s.ready = true;
            s.for_song = j.song;
            s.next_id = uses_next ? j.next_id : std::string();
            s.file = file;
        };
        if (g_quit) break;
        if (text.empty()) {
            problem(p.name + " has no line that fits these songs (its lines need tags they don't have)");
            done(false, {});
            continue;
        }
        // Its voice.
        dj::Request r;
        if (g_cfg.voice == "elevenlabs") {
            if (g_cfg.elevenlabs_key.empty() || p.elevenlabs_voice.empty()) {
                problem("voice = elevenlabs needs elevenlabs_api_key in dj.ini and elevenlabs_voice in dj\\" + p.name + ".ini");
                done(false, {});
                continue;
            }
            r = dj::elevenlabs_request(g_cfg, p, text);
        } else if (g_cfg.voice == "server") {
            if (p.server_voice.empty()) {
                problem("voice = server needs server_voice in dj\\" + p.name + ".ini: the name of one of your speech server's voices");
                done(false, {});
                continue;
            }
            r = dj::server_request(g_cfg, p, text);
        } else {
            r = dj::kokoro_request(g_cfg, p, text);
        }
        std::wstring headers;
        for (const auto& [k, v] : r.headers) headers += header(k, v);
        std::string answer;
        const unsigned long status = post(r.url, headers, r.body, L"*/*", &answer);
        if (g_quit) break;
        const char* service = g_cfg.voice == "elevenlabs" ? "ElevenLabs" : g_cfg.voice == "server" ? "The speech server" : "Kokoro";
        if (status != 200) {
            std::string why = dj::refusal(status, answer);
            if (status == 0 && g_cfg.voice == "kokoro")
                why += " - is the Kokoro server running at " + g_cfg.kokoro_url + "?";
            if (status == 0 && g_cfg.voice == "server")
                why += " - is the speech server running at " + g_cfg.server_url + "?";
            problem(std::string(service) + ": " + why + "; the DJ stays quiet this time");
            done(false, {});
            continue;
        }
        dj::Sound sound;
        std::string why;
        if (!dj::decode(answer, r.raw_rate, sound, &why)) {
            problem(std::string(service) + ": " + why + "; the DJ stays quiet this time");
            done(false, {});
            continue;
        }
        const std::wstring file = g_dir + L"\\dj-" + std::to_wstring(g_clip_no++ % 6) + L".wav";
        if (!save(file, dj::make_clip(sound, p.pitch, g_cfg.volume_db))) {
            problem("couldn't write the DJ's clip into cache\\dj");
            done(false, {});
            continue;
        }
        g_last_problem.clear();
        done(true, file);
        g_log("dj: [%s] %s: \"%s\" (%.1f s)", station_name.c_str(), p.name.c_str(), text.c_str(),
              sound.rate ? (double)sound.samples.size() / sound.rate / p.pitch : 0.0);
    }
}

void song_started(int station, const Track& now, const Track* next)
{
    std::lock_guard<std::mutex> lk(g_mu);
    if (station < 0 || (size_t)station >= g_slots.size() || !g_slots[(size_t)station].cfg.on) return;
    Slot& s = g_slots[(size_t)station];
    s.song = now.id;
    if (s.ready && s.for_song != now.id) s.ready = false;   // made for a song that was skipped
    if (++s.count < s.cfg.every || s.busy) return;
    s.count = 0;
    s.busy = true;
    Job j;
    j.station = station;
    j.song = now.id;
    j.next_id = next ? next->id : std::string();
    j.moment.station = s.cfg.name;
    j.moment.played = song_of(now);
    j.moment.has_next = next != nullptr;
    if (next) j.moment.next = song_of(*next);
    g_jobs.push_back(std::move(j));
    g_cv.notify_one();
}

Talk song_ended(int station, const Track* next)
{
    std::lock_guard<std::mutex> lk(g_mu);
    if (station < 0 || (size_t)station >= g_slots.size()) return {};
    Slot& s = g_slots[(size_t)station];
    if (!s.ready) return {};
    s.ready = false;
    if (s.for_song != s.song) return {};
    if (!s.next_id.empty() && (!next || next->id != s.next_id)) {
        g_log("dj: [%s] the next song changed; %s's words were about another one", s.cfg.name.c_str(), s.cfg.persona.name.c_str());
        return {};
    }
    return {s.file, s.cfg.persona.name + " on the mic"};
}

} // namespace

void dj_start(LogFn log, const dj::Config& config, const std::wstring& clips, std::vector<DjStation> stations)
{
    dj_stop();
    g_log = log;
    g_cfg = config;
    g_dir = clips;
    CreateDirectoryW(clips.c_str(), nullptr);
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_slots.clear();
        g_jobs.clear();
        for (DjStation& st : stations) {
            Slot s;
            if (st.every < 1) st.every = 1;
            s.count = st.every - 1;   // its first words come after the first song
            s.cfg = std::move(st);
            g_slots.push_back(std::move(s));
        }
    }
    g_quit = false;
    g_last_problem.clear();
    g_thread = std::thread(work);
}

void dj_stop()
{
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_quit = true;
    }
    g_cv.notify_all();
    if (g_thread.joinable()) g_thread.join();
    std::lock_guard<std::mutex> lk(g_mu);
    g_jobs.clear();
    g_slots.clear();
}

DjHooks dj_hooks()
{
    DjHooks h;
    h.song_started = song_started;
    h.song_ended = song_ended;
    return h;
}

} // namespace fm
