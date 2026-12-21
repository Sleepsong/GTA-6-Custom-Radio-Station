// Tests the DJ at work (src/dj_service.cpp) against a small HTTP server in this process that answers as Claude,
// a Kokoro server and ElevenLabs would. Only 127.0.0.1 is used; nothing goes to the internet.
#include "../src/dj_service.hpp"
#include "../src/json_lite.hpp"

#include <winsock2.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {
int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << "  FAIL line " << __LINE__ << ": " #expr "\n"; ++failures; } } while (0)

std::mutex log_mu;
std::string log_text;
void log_line(const char* fmt, ...)
{
    char b[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lk(log_mu);
    log_text += std::string(b) + "\n";
}
std::string logged() { std::lock_guard<std::mutex> lk(log_mu); return log_text; }
bool in_log(const std::string& s) { return logged().find(s) != std::string::npos; }
void clear_log() { std::lock_guard<std::mutex> lk(log_mu); log_text.clear(); }

std::string lower(std::string s)
{
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
std::string unescape(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) { out += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else out += s[i];
    }
    return out;
}

struct Request {
    std::string verb, target, path, raw, body;
    std::map<std::string, std::string> headers;   // by lower case name
    std::string header(const char* k) const { const auto it = headers.find(k); return it == headers.end() ? "" : it->second; }
};
struct Response {
    std::string body;
    int status = 200;
};

class Server {
public:
    std::function<Response(const Request&)> answer;
    explicit Server(std::function<Response(const Request&)> a) : answer(std::move(a))
    {
        listen_ = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in sa{};
        sa.sin_family = AF_INET;
        sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(listen_, (sockaddr*)&sa, sizeof sa) || listen(listen_, 16)) { std::cerr << "no test port\n"; exit(2); }
        int n = sizeof sa;
        getsockname(listen_, (sockaddr*)&sa, &n);
        port = ntohs(sa.sin_port);
        thread_ = std::thread([this] { run(); });
    }
    ~Server() { closesocket(listen_); thread_.join(); }
    std::string url() const { return "http://127.0.0.1:" + std::to_string(port); }
    std::vector<Request> seen() { std::lock_guard<std::mutex> lk(mu_); return seen_; }
    size_t count(const std::string& path_start)
    {
        const auto s = seen();
        return std::count_if(s.begin(), s.end(), [&](const Request& r) { return r.path.rfind(path_start, 0) == 0; });
    }
    Request last(const std::string& path_start)
    {
        const auto s = seen();
        for (size_t i = s.size(); i-- > 0;)
            if (s[i].path.rfind(path_start, 0) == 0) return s[i];
        return {};
    }
    int port = 0;

private:
    void run()
    {
        for (;;) {
            const SOCKET s = accept(listen_, nullptr, nullptr);
            if (s == INVALID_SOCKET) return;
            Request r;
            std::string in;
            char b[4096];
            while (in.find("\r\n\r\n") == std::string::npos) {
                const int n = recv(s, b, sizeof b, 0);
                if (n <= 0) break;
                in.append(b, n);
            }
            const size_t end = in.find("\r\n\r\n");
            r.raw = in.substr(0, end);
            r.body = end == std::string::npos ? std::string() : in.substr(end + 4);
            for (size_t at = r.raw.find("\r\n"); at != std::string::npos;) {
                const size_t next = r.raw.find("\r\n", at + 2);
                const std::string line = r.raw.substr(at + 2, next == std::string::npos ? next : next - at - 2);
                const size_t colon = line.find(':');
                if (colon != std::string::npos)
                    r.headers[lower(line.substr(0, colon))] = line.substr(line.find_first_not_of(' ', colon + 1));
                at = next;
            }
            const size_t want = (size_t)atoll(r.header("content-length").c_str());
            while (r.body.size() < want) {
                const int n = recv(s, b, sizeof b, 0);
                if (n <= 0) break;
                r.body.append(b, n);
            }
            r.verb = r.raw.substr(0, r.raw.find(' '));
            const size_t from = r.raw.find(' ') + 1;
            r.target = r.raw.substr(from, r.raw.find(' ', from) - from);
            r.path = unescape(r.target.substr(0, r.target.find('?')));
            const Response res = answer(r);
            { std::lock_guard<std::mutex> lk(mu_); seen_.push_back(r); }
            const std::string out = "HTTP/1.1 " + std::to_string(res.status) + " X\r\nConnection: close\r\nContent-Length: " +
                                    std::to_string(res.body.size()) + "\r\n\r\n" + res.body;
            send(s, out.data(), (int)out.size(), 0);
            shutdown(s, SD_SEND);
            closesocket(s);
        }
    }
    SOCKET listen_;
    std::thread thread_;
    std::mutex mu_;
    std::vector<Request> seen_;
};

void put16(std::string& o, uint16_t v) { o += (char)(v & 255); o += (char)(v >> 8); }
void put32(std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o += (char)((v >> (8 * i)) & 255); }
// Half a second of a tone: bare 16-bit samples at 24 kHz, or the same in a WAV file.
std::string tone_pcm()
{
    std::string o;
    for (int i = 0; i < 12000; ++i) put16(o, (uint16_t)(int16_t)(8000 * std::sin(i * 0.06)));
    return o;
}
std::string tone_wav()
{
    const std::string pcm = tone_pcm();
    std::string o = "RIFF";
    put32(o, (uint32_t)(36 + pcm.size()));
    o += "WAVEfmt ";
    put32(o, 16);
    put16(o, 1);
    put16(o, 1);
    put32(o, 24000);
    put32(o, 48000);
    put16(o, 2);
    put16(o, 16);
    o += "data";
    put32(o, (uint32_t)pcm.size());
    return o + pcm;
}

fm::json::Json parse(const std::string& s)
{
    fm::json::Json j;
    fm::json::JsonParser p{s.data(), s.data() + s.size()};
    p.value(j);
    return j;
}

// How the fake services answer (changed by each test).
struct Behaviour {
    std::mutex mu;
    int claude_status = 200;
    int voice_status = 200;
    std::string claude_text = "Fresh words from Claude.";
} behave;

Response answer(const Request& r)
{
    std::lock_guard<std::mutex> lk(behave.mu);
    if (r.verb == "POST" && r.path == "/v1/messages") {
        if (r.header("x-api-key") != "sk-test" || behave.claude_status == 401)
            return {R"({"type":"error","error":{"type":"authentication_error","message":"invalid x-api-key"}})", 401};
        return {R"({"model":"claude-opus-5-5","stop_reason":"end_turn","content":[{"type":"thinking","thinking":""},{"type":"text","text":")" +
                behave.claude_text + "\"}]}"};
    }
    if (r.verb == "POST" && r.path == "/v1/audio/speech") {   // Kokoro, or a speech server (with a key)
        if (!r.header("authorization").empty() && r.header("authorization") != "Bearer srv-test")
            return {R"({"error":{"message":"Incorrect API key provided: )" + r.header("authorization").substr(7) +
                    R"(","type":"invalid_request_error"}})", 401};
        if (behave.voice_status != 200) return {R"({"detail":"Voice 'am_nobody' not found"})", behave.voice_status};
        return {tone_wav()};
    }
    if (r.verb == "POST" && r.path.rfind("/v1/text-to-speech/", 0) == 0) {   // ElevenLabs
        if (r.header("xi-api-key") != "el-test") return {R"({"detail":{"status":"invalid_api_key","message":"Invalid API key"}})", 401};
        return {tone_pcm()};
    }
    return {"{}", 404};
}

fm::Track track(const std::string& id, const std::string& title, const std::string& artist = "Band")
{
    fm::Track t;
    t.id = id;
    t.title = title;
    t.artist = artist;
    t.album = "Album";
    t.genres = {"Rock"};
    return t;
}

template<class P> bool wait_for(P p, std::chrono::milliseconds limit = 8000ms)
{
    const auto until = std::chrono::steady_clock::now() + limit;
    while (std::chrono::steady_clock::now() < until) {
        if (p()) return true;
        std::this_thread::sleep_for(10ms);
    }
    return p();
}

fm::DjStation station(const std::string& name, std::vector<std::string> lines, int every = 2)
{
    fm::DjStation s;
    s.on = true;
    s.every = every;
    s.name = name;
    s.persona.name = "Bandit";
    s.persona.lines = std::move(lines);
    s.persona.kokoro_voice = "am_puck(2)+am_fenrir(1)";
    s.persona.elevenlabs_voice = "voice 1";
    s.persona.pitch = 1.12;
    return s;
}

uint32_t le32(const std::string& s, size_t at)
{
    return (uint32_t)(unsigned char)s[at] | (uint32_t)(unsigned char)s[at + 1] << 8 | (uint32_t)(unsigned char)s[at + 2] << 16 |
           (uint32_t)(unsigned char)s[at + 3] << 24;
}

// Its lines, spoken by Kokoro: after the first song, then every second one; a clip is used once.
void lines_and_kokoro(Server& srv, const fs::path& clips)
{
    fm::dj::Config c;
    c.kokoro_url = srv.url() + "/";
    fm::dj_start(log_line, c, clips.wstring(), {station("Rock", {"That was {title} by {artist}."}), fm::DjStation{}});
    const fm::DjHooks h = fm::dj_hooks();
    const fm::Track a = track("a", "Song A"), b = track("b", "Song B"), cc = track("c", "Song C"), d = track("d", "Song D");
    h.song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("dj: [Rock] Bandit: \"That was Song A by Band.\""); }));
    const fm::json::Json k = parse(srv.last("/v1/audio/speech").body);
    CHECK(k.s("input") == "That was Song A by Band." && k.s("voice") == "am_puck(2)+am_fenrir(1)" && k.s("response_format") == "wav");
    fm::Talk t = h.song_ended(0, &b);
    CHECK(t.label == "Bandit on the mic" && !t.file.empty());
    std::string clip;
    {
        std::ifstream f(fs::path(t.file), std::ios::binary);
        clip.assign(std::istreambuf_iterator<char>(f), {});
    }
    CHECK(clip.size() > 44 && clip.compare(0, 4, "RIFF") == 0 && le32(clip, 24) == fm::dj::kClipRate);
    CHECK(h.song_ended(0, &b).file.empty());              // used once
    h.song_started(0, b, &cc);                            // its turn comes every second song
    std::this_thread::sleep_for(300ms);
    CHECK(srv.count("/v1/audio/speech") == 1);
    CHECK(h.song_ended(0, &cc).file.empty());
    h.song_started(0, cc, &d);
    CHECK(wait_for([&] { return srv.count("/v1/audio/speech") == 2; }));
    CHECK(wait_for([&] { return !h.song_ended(0, &d).file.empty(); }));
    // A station without a DJ: nothing.
    h.song_started(1, a, &b);
    CHECK(h.song_ended(1, &b).file.empty());
    fm::dj_stop();
}

// A clip made for a song you skipped isn't played; one that names the next song isn't played when that changed.
void skipped_and_changed(Server& srv, const fs::path& clips)
{
    fm::dj::Config c;
    c.kokoro_url = srv.url();
    fm::dj_start(log_line, c, clips.wstring(), {station("Mix", {"Next: {next_title}."}, 1)});
    const fm::DjHooks h = fm::dj_hooks();
    const fm::Track a = track("a", "Song A"), b = track("b", "Song B"), cc = track("c", "Song C"), x = track("x", "Song X");
    h.song_started(0, a, &b);
    h.song_started(0, b, &cc);                            // A skipped before its clip was ready
    std::this_thread::sleep_for(600ms);                   // its clip is made (or dropped) meanwhile
    CHECK(h.song_ended(0, &cc).file.empty());             // the clip for A (or none) never plays after B
    h.song_started(0, cc, &x);
    CHECK(wait_for([&] { return in_log("dj: [Mix] Bandit: \"Next: Song X.\""); }));
    std::this_thread::sleep_for(100ms);
    CHECK(h.song_ended(0, &a).file.empty());              // the next song is now another one
    CHECK(in_log("dj: [Mix] the next song changed"));
    fm::dj_stop();
}

// Claude writes the words; when it turns the key down, the DJ says its lines. The key is never logged.
void claude(Server& srv, const fs::path& clips)
{
    fm::dj::Config c;
    c.writer = "claude";
    c.claude_key = "sk-test";
    c.claude_url = srv.url();
    c.kokoro_url = srv.url();
    fm::dj_start(log_line, c, clips.wstring(), {station("Rock", {"Line about {title}."}, 1)});
    const fm::DjHooks h = fm::dj_hooks();
    const fm::Track a = track("a", "Song \"A\""), b = track("b", "Song B");
    h.song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("Bandit: \"Fresh words from Claude.\""); }));
    const Request q = srv.last("/v1/messages");
    CHECK(q.header("anthropic-version") == "2026-10-21");
    CHECK(q.header("anthropic-beta") == "server-side-fallback-2026-07-01");
    CHECK(q.header("content-type") == "application/json");
    const fm::json::Json body = parse(q.body);
    CHECK(body.s("model") == "claude-opus-5-5" && body.s("fallbacks") == "default");
    CHECK(body.get("messages") && body.get("messages")->arr[0].s("content").find("\"Song \"A\"\" by Band") != std::string::npos);
    CHECK(parse(srv.last("/v1/audio/speech").body).s("input") == "Fresh words from Claude.");
    CHECK(wait_for([&] { return !h.song_ended(0, &b).file.empty(); }));
    {
        std::lock_guard<std::mutex> lk(behave.mu);
        behave.claude_status = 401;
    }
    h.song_started(0, b, &a);
    CHECK(wait_for([&] { return in_log("Bandit: \"Line about Song B.\""); }));
    CHECK(in_log("dj: Claude: HTTP 401 (the API key was turned down): invalid x-api-key; the DJ says one of its lines instead"));
    CHECK(!in_log("sk-test"));
    {
        std::lock_guard<std::mutex> lk(behave.mu);
        behave.claude_status = 200;
    }
    fm::dj_stop();
}

// A voice service that says no, or isn't there: the DJ stays quiet and the log says why.
void voice_trouble(Server& srv, const fs::path& clips)
{
    {
        std::lock_guard<std::mutex> lk(behave.mu);
        behave.voice_status = 400;
    }
    fm::dj::Config c;
    c.kokoro_url = srv.url();
    fm::dj_start(log_line, c, clips.wstring(), {station("Rock", {"Hi."}, 1)});
    fm::DjHooks h = fm::dj_hooks();
    const fm::Track a = track("a", "Song A"), b = track("b", "Song B");
    h.song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("dj: Kokoro: HTTP 400 (the request was turned down): Voice 'am_nobody' not found; the DJ stays quiet this time"); }));
    CHECK(h.song_ended(0, &b).file.empty());
    fm::dj_stop();
    {
        std::lock_guard<std::mutex> lk(behave.mu);
        behave.voice_status = 200;
    }
    // Nothing listens on this port.
    SOCKET probe = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in sa{};
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(probe, (sockaddr*)&sa, sizeof sa);
    int n = sizeof sa;
    getsockname(probe, (sockaddr*)&sa, &n);
    const int closed_port = ntohs(sa.sin_port);
    closesocket(probe);
    c.kokoro_url = "http://127.0.0.1:" + std::to_string(closed_port);
    fm::dj_start(log_line, c, clips.wstring(), {station("Rock", {"Hi."}, 1)});
    h = fm::dj_hooks();
    h.song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("is the Kokoro server running at http://127.0.0.1:" + std::to_string(closed_port) + "?"); }, 30000ms));
    fm::dj_stop();
}

// ElevenLabs: the voice id in the address, the key in xi-api-key, bare samples back. No key: it says so.
void elevenlabs(Server& srv, const fs::path& clips)
{
    fm::dj::Config c;
    c.voice = "elevenlabs";
    c.elevenlabs_key = "el-test";
    c.elevenlabs_url = srv.url();
    fm::dj_start(log_line, c, clips.wstring(), {station("Rock", {"Hello from {station}."}, 1)});
    const fm::DjHooks h = fm::dj_hooks();
    const fm::Track a = track("a", "Song A"), b = track("b", "Song B");
    h.song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("Bandit: \"Hello from Rock.\""); }));
    const Request q = srv.last("/v1/text-to-speech/");
    CHECK(q.path == "/v1/text-to-speech/voice 1" && q.target.find("output_format=pcm_24000") != std::string::npos);
    CHECK(q.header("xi-api-key") == "el-test" && parse(q.body).s("model_id") == "eleven_multilingual_v2");
    CHECK(wait_for([&] { return !h.song_ended(0, &b).file.empty(); }));
    CHECK(!in_log("el-test"));
    fm::dj_stop();
    c.elevenlabs_key.clear();
    fm::dj_start(log_line, c, clips.wstring(), {station("Rock", {"Hi."}, 1)});
    fm::dj_hooks().song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("voice = elevenlabs needs elevenlabs_api_key"); }));
    fm::dj_stop();
}
// A speech server (voice = server): the OpenAI-style speech request with its model, the DJ's server_voice and the
// key as a bearer token (never logged). A wrong key, and no voice name, are said.
void speech_server(Server& srv, const fs::path& clips)
{
    fm::dj::Config c;
    c.voice = "server";
    c.server_url = srv.url() + "/v1";
    c.server_key = "srv-test";
    c.server_model = "xtts";
    fm::DjStation s = station("Rock", {"Hello from {station}."}, 1);
    s.persona.server_voice = "gravel";
    fm::dj_start(log_line, c, clips.wstring(), {s});
    fm::DjHooks h = fm::dj_hooks();
    const fm::Track a = track("a", "Song A"), b = track("b", "Song B");
    h.song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("Bandit: \"Hello from Rock.\""); }));
    const Request q = srv.last("/v1/audio/speech");
    CHECK(q.header("authorization") == "Bearer srv-test");
    const fm::json::Json j = parse(q.body);
    CHECK(j.s("model") == "xtts" && j.s("voice") == "gravel" && j.s("input") == "Hello from Rock.");
    CHECK(wait_for([&] { return !h.song_ended(0, &b).file.empty(); }));
    fm::dj_stop();

    c.server_key = "wrong-key";
    fm::dj_start(log_line, c, clips.wstring(), {s});
    fm::dj_hooks().song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("The speech server: HTTP 401 (the API key was turned down): Incorrect API key provided: (your key)"); }));
    fm::dj_stop();

    s.persona.server_voice.clear();
    fm::dj_start(log_line, c, clips.wstring(), {s});
    fm::dj_hooks().song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("voice = server needs server_voice in dj\\Bandit.ini"); }));
    fm::dj_stop();

    c.server_url = "http://127.0.0.1:1";   // nothing there
    s.persona.server_voice = "gravel";
    fm::dj_start(log_line, c, clips.wstring(), {s});
    fm::dj_hooks().song_started(0, a, &b);
    CHECK(wait_for([&] { return in_log("is the speech server running at http://127.0.0.1:1?"); }));
    fm::dj_stop();
    CHECK(!in_log("srv-test") && !in_log("wrong-key"));
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2 || !fs::create_directories(argv[1])) {
        std::cerr << "Supply a fresh directory.\n";
        return 2;
    }
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    const fs::path clips = fs::path(argv[1]) / L"dj";
    Server srv(answer);
    auto run = [&](const char* name, void (*test)(Server&, const fs::path&)) {
        const int before = failures;
        clear_log();
        test(srv, clips);
        std::cout << (failures == before ? "PASS " : "FAIL ") << name << "\n";
        if (failures != before) std::cerr << logged();
    };
    run("lines spoken by Kokoro, on its turn, once", lines_and_kokoro);
    run("skipped songs and a next song that changed", skipped_and_changed);
    run("Claude writes, and its lines when Claude says no", claude);
    run("a voice service that says no or isn't there", voice_trouble);
    run("ElevenLabs", elevenlabs);
    run("a speech server with a key", speech_server);
    WSACleanup();
    std::cout << (failures ? "dj service: FAILED\n" : "dj service: all passed\n");
    return failures ? 1 : 0;
}
