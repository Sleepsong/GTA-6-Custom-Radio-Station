// The DJ's settings, lines, Claude's and the voice services' requests and answers, and the clip it plays
// (src/dj.cpp). Nothing is sent anywhere: dj_service_test.cpp tests the sending.
#include "../src/dj.hpp"
#include "../src/json_lite.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <set>

using namespace fm::dj;
using fm::json::Json;
using fm::json::JsonParser;

namespace {
int failures = 0, checks = 0;
#define CHECK(expr) do { ++checks; if (!(expr)) { std::cerr << "  FAIL line " << __LINE__ << ": " #expr "\n"; ++failures; } } while (0)

bool parse(const std::string& s, Json& j)
{
    JsonParser p{s.data(), s.data() + s.size()};
    return p.value(j);
}

Moment moment(bool next = true)
{
    Moment m;
    m.station = "Rock Radio";
    m.played = {"Highway Song", "The Band", "Roads", "Rock"};
    m.has_next = next;
    if (next) m.next = {"Night Drive", "Other Band", "", "Synthwave"};
    return m;
}

void put16(std::string& o, uint16_t v) { o += (char)(v & 255); o += (char)(v >> 8); }
void put32(std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o += (char)((v >> (8 * i)) & 255); }
std::string wav(uint16_t format, uint16_t channels, uint32_t rate, uint16_t bits, const std::string& data, uint32_t data_len)
{
    std::string o = "RIFF";
    put32(o, (uint32_t)(36 + data.size()));
    o += "WAVEfmt ";
    put32(o, 16);
    put16(o, format);
    put16(o, channels);
    put32(o, rate);
    put32(o, rate * channels * bits / 8);
    put16(o, (uint16_t)(channels * bits / 8));
    put16(o, bits);
    o += "LIST";                           // a chunk that is passed over
    put32(o, 4);
    o += "INFO";
    o += "data";
    put32(o, data_len);
    return o + data;
}
uint32_t get32(const std::string& s, size_t at)
{
    return (uint32_t)(unsigned char)s[at] | (uint32_t)(unsigned char)s[at + 1] << 8 | (uint32_t)(unsigned char)s[at + 2] << 16 |
           (uint32_t)(unsigned char)s[at + 3] << 24;
}

void settings()
{
    Config d = parse_config(kDefaultIni);
    CHECK(d.problems.empty());
    CHECK(d.enabled && d.writer == "lines" && d.voice == "kokoro");
    CHECK(d.claude_model == "claude-opus-5-5" && d.claude_key.empty());
    CHECK(d.kokoro_url == "http://127.0.0.1:8880" && d.volume_db == 0);
    CHECK(d.server_url == "http://127.0.0.1:8000" && d.server_key.empty() && d.server_model == "tts-1");
    // A speech server: its address however it's pasted, a key and a model; "openai" means the same.
    for (const char* url : {"http://pc:5000", "http://pc:5000/", "http://pc:5000/v1", "http://pc:5000/V1/audio/speech/"}) {
        Config s = parse_config(std::string("voice = server\nserver_url = ") + url + "\nserver_api_key = srv\nserver_model = xtts\n");
        CHECK(s.problems.empty() && s.voice == "server" && s.server_url == "http://pc:5000");
        CHECK(s.server_key == "srv" && s.server_model == "xtts");
    }
    CHECK(parse_config("voice = OpenAI\n").voice == "server");
    CHECK(parse_config("voice = robot\n").problems.size() == 1);

    Config c = parse_config("\xEF\xBB\xBF" "enabled = 0\nwriter = Claude\nclaude_api_key = \"sk-test\"\nvoice = ElevenLabs\n"
                            "kokoro_url = http://pc:8880/\nelevenlabs_api_key = el-test\nvolume = -30\n"
                            "nonsense = 1\nno equals here\nwriter = poems\n");
    CHECK(!c.enabled && c.writer == "claude" && c.claude_key == "sk-test" && c.voice == "elevenlabs");
    CHECK(c.kokoro_url == "http://pc:8880" && c.elevenlabs_key == "el-test" && c.volume_db == -20);
    CHECK(c.problems.size() == 3);

    Persona b = parse_persona(std::string(kStarterName) + ".ini", kStarterIni);
    CHECK(b.problems.empty());
    CHECK(b.name == "Bandit" && b.lines.size() == 20 && !b.style.empty());
    CHECK(b.kokoro_voice == "am_puck(2)+am_fenrir(1)" && b.elevenlabs_voice.empty() && b.server_voice.empty());
    CHECK(parse_persona("Rex.ini", "server_voice = Gravel Mix\n").server_voice == "Gravel Mix");
    CHECK(std::fabs(b.pitch - 1.12) < 1e-9 && std::fabs(b.speed - 1.08) < 1e-9);
    for (const std::string& l : b.lines) {   // every starter line fits a song with all its tags
        bool complete = false;
        fill(l, moment(), b.name, &complete);
        CHECK(complete);
    }

    Persona n = parse_persona("dj\\Rex.ini", "pitch = 9\nspeed = fast\nline = Hi {title}\nline =\n");
    CHECK(n.name == "Rex" && n.pitch == 2.0 && n.speed == 1.0 && n.lines.size() == 1 && n.problems.size() == 1);
}

void lines()
{
    bool complete = false, next = false;
    CHECK(fill("{title} by {artist} on {station}, {dj}", moment(), "Bandit", &complete, &next) ==
          "Highway Song by The Band on Rock Radio, Bandit");
    CHECK(complete && !next);
    CHECK(fill("Next: {next_title} ({next_genre}) {unknown}", moment(), "B", &complete, &next) == "Next: Night Drive (Synthwave) {unknown}");
    CHECK(complete && next);
    fill("{next_album}", moment(), "B", &complete);
    CHECK(!complete);                                 // the next song has no album
    fill("{next_title}", moment(false), "B", &complete, &next);
    CHECK(!complete && next);                         // no next song known
    CHECK(fill("{TITLE} {", moment(), "B") == "Highway Song {");

    Persona p;
    p.name = "Bandit";
    p.lines = {"A {title}", "B {next_title}", "C {next_album}", "D {artist}", "E", "F {genre}"};
    std::vector<size_t> recent;
    std::set<std::string> heard;
    std::string last[3];
    uint32_t seed = 12345;
    for (int r = 0; r < 60; ++r) {
        bool uses_next = false;
        seed = seed * 1664525u + 1013904223u;
        const std::string l = pick_line(p, moment(), recent, seed >> 8, &uses_next);
        CHECK(!l.empty() && l[0] != 'C');             // C never fits: the next song has no album
        CHECK(uses_next == (l[0] == 'B'));
        CHECK(l != last[0] && l != last[1]);          // five fit: the last two said are left out
        last[1] = last[0];
        last[0] = l;
        heard.insert(l);
    }
    CHECK(heard.size() == 5);
    recent.clear();
    for (uint32_t r = 0; r < 20; ++r) {
        const std::string l = pick_line(p, moment(false), recent, r);
        CHECK(l[0] != 'B' && l[0] != 'C');            // no next song: lines that name it are left out
    }
    Persona none;
    none.lines = {"{album} only", "{next_title}"};
    Moment bare = moment(false);
    bare.played.album.clear();
    CHECK(pick_line(none, bare, recent, 1).empty());

    CHECK(clean_line("  \"Bandit: *adjusts mic* That was loud.\n[laughs] Next up!\"  ", "Bandit") == "That was loud. Next up!");
    CHECK(clean_line("Bandit: Hey there", "Bandit") == "Hey there");
    CHECK(clean_line("\xE2\x80\x9CQuoted words.\xE2\x80\x9D") == "Quoted words.");
    CHECK(clean_line("A *half-open star stays") == "A *half-open star stays");
    std::string longer;
    for (int i = 0; i < 40; ++i) longer += "Sentence number " + std::to_string(i) + " here. ";
    const std::string cut = clean_line(longer);
    CHECK(cut.size() <= 400 && cut.size() > 300 && cut.back() == '.');
}

void claude()
{
    Config c;
    c.claude_model = "claude-opus-5-5";
    Persona p = parse_persona("Bandit.ini", kStarterIni);
    Moment m = moment();
    m.played.title = "Say \"Hi\"\\";
    const std::string body = claude_body(c, p, m, {"one", "two", "three", "four"});
    Json j;
    CHECK(parse(body, j) && j.kind == Json::Obj);
    CHECK(j.s("model") == "claude-opus-5-5" && j.n("max_tokens") == 2000);
    CHECK(j.s("fallbacks") == "default");
    CHECK(j.get("output_config") && j.get("output_config")->s("effort") == "low");
    CHECK(!j.get("thinking") && !j.get("temperature"));
    const Json* sys = j.get("system");
    CHECK(sys && sys->kind == Json::Arr && sys->arr.size() == 1);
    if (sys && !sys->arr.empty()) {
        const std::string text = sys->arr[0].s("text");
        CHECK(text.find("You are Bandit") == 0 && text.find("at most 35 words") != std::string::npos);
        CHECK(sys->arr[0].get("cache_control") && sys->arr[0].get("cache_control")->s("type") == "ephemeral");
    }
    const Json* msgs = j.get("messages");
    CHECK(msgs && msgs->kind == Json::Arr && msgs->arr.size() == 1);
    if (msgs && !msgs->arr.empty()) {
        const std::string u = msgs->arr[0].s("content");
        CHECK(msgs->arr[0].s("role") == "user");
        CHECK(u.find("Station: Rock Radio") != std::string::npos);
        CHECK(u.find("\"Say \"Hi\"\\\" by The Band (album: Roads; genre: Rock)") != std::string::npos);
        CHECK(u.find("\"Night Drive\" by Other Band (genre: Synthwave)") != std::string::npos);
        CHECK(u.find("- two") != std::string::npos && u.find("- one") == std::string::npos);   // the last three only
    }
    Persona plain;
    plain.name = "Rex";
    Json k;
    CHECK(parse(claude_body(c, plain, moment(false), {}), k));
    CHECK(k.get("system") && k.get("system")->arr[0].s("text").find("You are Rex, the DJ") == 0);
    CHECK(k.get("messages")->arr[0].s("content").find("a surprise") != std::string::npos);

    Written w = claude_answer(200, R"({"model":"claude-opus-5-5","stop_reason":"end_turn","content":[)"
                                   R"({"type":"thinking","thinking":""},{"type":"text","text":"*grins* That was loud!"}]})");
    CHECK(w.ok && w.text == "That was loud!");
    w = claude_answer(200, R"({"stop_reason":"end_turn","content":[{"type":"text","text":"cut"},)"
                           R"({"type":"fallback","from":{"model":"a"},"to":{"model":"b"}},{"type":"text","text":"From the fallback."}]})");
    CHECK(w.ok && w.text == "From the fallback.");
    w = claude_answer(200, R"({"stop_reason":"refusal","content":[],"stop_details":{"category":"cyber"}})");
    CHECK(!w.ok && w.why == "Claude declined to write this one");
    w = claude_answer(200, R"({"stop_reason":"max_tokens","content":[{"type":"thinking","thinking":""}]})");
    CHECK(!w.ok && w.why == "Claude's answer was cut off");
    w = claude_answer(401, R"({"type":"error","error":{"type":"authentication_error","message":"invalid x-api-key"}})");
    CHECK(!w.ok && w.why == "HTTP 401 (the API key was turned down): invalid x-api-key");
    w = claude_answer(0, "");
    CHECK(!w.ok && w.why.find("no answer") == 0);
    w = claude_answer(200, "not json");
    CHECK(!w.ok);
}

void voices()
{
    Config c;
    c.kokoro_url = "http://127.0.0.1:8880/";
    c.elevenlabs_key = "el-key";
    Persona p = parse_persona("Bandit.ini", kStarterIni);
    p.elevenlabs_voice = "ab c/1";
    Request k = kokoro_request(c, p, "Hi \"there\"");
    CHECK(k.url == "http://127.0.0.1:8880/v1/audio/speech" && k.headers.empty() && k.raw_rate == 24000);
    Json j;
    CHECK(parse(k.body, j) && j.s("model") == "kokoro" && j.s("input") == "Hi \"there\"");
    CHECK(j.s("voice") == "am_puck(2)+am_fenrir(1)" && j.s("response_format") == "wav");
    CHECK(std::fabs(j.n("speed") - 1.08 / 1.12) < 0.001);   // made slower; the pitch speeds it up again
    Request e = elevenlabs_request(c, p, "Hi");
    CHECK(e.url == "https://api.elevenlabs.io/v1/text-to-speech/ab%20c%2F1?output_format=pcm_24000");
    CHECK(e.headers.size() == 1 && e.headers[0].first == "xi-api-key" && e.headers[0].second == "el-key");
    CHECK(parse(e.body, j) && j.s("text") == "Hi" && j.s("model_id") == "eleven_multilingual_v2");
    // A speech server: the same speech request as Kokoro, its model and voice, its key only when there is one.
    c.server_url = "http://pc:5000/v1/";
    p.server_voice = "gravel";
    Request s = server_request(c, p, "Yo");
    CHECK(s.url == "http://pc:5000/v1/audio/speech" && s.headers.empty() && s.raw_rate == 24000);
    Json sj;
    CHECK(parse(s.body, sj) && sj.s("model") == "tts-1" && sj.s("voice") == "gravel" && sj.s("input") == "Yo");
    CHECK(sj.s("response_format") == "wav" && std::fabs(sj.n("speed") - 1.08 / 1.12) < 0.001);
    c.server_key = "srv-key";
    c.server_model = "xtts";
    s = server_request(c, p, "Yo");
    CHECK(s.headers.size() == 1 && s.headers[0].first == "Authorization" && s.headers[0].second == "Bearer srv-key");
    Json kj;
    CHECK(parse(s.body, kj) && kj.s("model") == "xtts");

    CHECK(refusal(400, R"({"detail":"Voice 'am_nobody' not found"})") == "HTTP 400 (the request was turned down): Voice 'am_nobody' not found");
    CHECK(refusal(401, R"({"detail":{"status":"invalid_api_key","message":"Invalid API key"}})") ==
          "HTTP 401 (the API key was turned down): Invalid API key");
    CHECK(refusal(422, R"({"detail":[{"loc":["body","input"],"msg":"Field required"}]})").find(": Field required") != std::string::npos);
    CHECK(refusal(503, "<html>down</html>") == "HTTP 503 (the service had a problem)");
    CHECK(refusal(0, "").find("no answer") == 0);
}

void sound()
{
    // 16-bit stereo at 24 kHz: the two channels are mixed.
    std::string pcm;
    for (int i = 0; i < 2400; ++i) { put16(pcm, (uint16_t)(int16_t)16384); put16(pcm, (uint16_t)(int16_t)0); }
    Sound s;
    std::string why;
    CHECK(decode(wav(1, 2, 24000, 16, pcm, (uint32_t)pcm.size()), 0, s, &why));
    CHECK(s.rate == 24000 && s.samples.size() == 2400 && std::fabs(s.samples[10] - 0.25f) < 1e-4);
    // A server that speaks while it sends doesn't know the length: the rest of the file.
    CHECK(decode(wav(1, 2, 24000, 16, pcm, 0xFFFFFFFFu), 0, s, &why) && s.samples.size() == 2400);
    // 32-bit float, mono.
    std::string fl;
    for (int i = 0; i < 100; ++i) { float v = -0.5f; uint32_t u; std::memcpy(&u, &v, 4); put32(fl, u); }
    CHECK(decode(wav(3, 1, 22050, 32, fl, (uint32_t)fl.size()), 0, s, &why) && s.rate == 22050 && s.samples.size() == 100 &&
          std::fabs(s.samples[5] + 0.5f) < 1e-6);
    // Bare samples (ElevenLabs' pcm_24000).
    std::string raw;
    for (int i = 0; i < 480; ++i) put16(raw, (uint16_t)(int16_t)-8192);
    CHECK(decode(raw, 24000, s, &why) && s.rate == 24000 && s.samples.size() == 480 && std::fabs(s.samples[0] + 0.25f) < 1e-4);
    // Not sound.
    CHECK(!decode(R"({"detail":"nope"})", 24000, s, &why) && why == "the answer was text, not sound");
    CHECK(!decode("", 24000, s, &why));
    CHECK(!decode(wav(2, 1, 24000, 4, "xxxx", 4), 0, s, &why));   // ADPCM: not read
    CHECK(!decode("ID3 not an mp3 at all", 0, s, &why));

    // The clip: 44.1 kHz mono, evened out, a breath at both ends, and `pitch` times shorter.
    Sound v;
    v.rate = 24000;
    for (int i = 0; i < 24000; ++i) v.samples.push_back(0.3f * (float)std::sin(i * 0.05));
    const std::string clip = make_clip(v, 1.2, 0);
    CHECK(clip.compare(0, 4, "RIFF") == 0 && clip.compare(8, 8, "WAVEfmt ") == 0);
    CHECK(get32(clip, 24) == kClipRate && get32(clip, 40) == clip.size() - 44 && get32(clip, 4) == clip.size() - 8);
    const size_t frames = (clip.size() - 44) / 2;
    const size_t voice = (size_t)(23999 / (1.2 * 24000.0 / kClipRate)) + 1;
    CHECK(frames == kClipRate / 4 + voice + kClipRate * 45 / 100);
    int peak = 0, first = 0;
    for (size_t i = 0; i < frames; ++i) {
        const int16_t x = (int16_t)((unsigned char)clip[44 + 2 * i] | (unsigned char)clip[45 + 2 * i] << 8);
        peak = std::max(peak, std::abs((int)x));
        if (i < kClipRate / 4) first = std::max(first, std::abs((int)x));
    }
    CHECK(first == 0);                                       // silence before it speaks
    CHECK(std::abs(peak - (int)(0.89 * 32767)) < 120);
    const std::string quiet = make_clip(v, 1.0, -6.0206);
    int qpeak = 0;
    for (size_t i = 44; i + 1 < quiet.size(); i += 2)
        qpeak = std::max(qpeak, std::abs((int)(int16_t)((unsigned char)quiet[i] | (unsigned char)quiet[i + 1] << 8)));
    CHECK(std::abs(qpeak - (int)(0.445 * 32767)) < 120);
    Sound silent;
    silent.rate = 24000;
    silent.samples.assign(1000, 0.0f);
    const std::string hush = make_clip(silent, 1.0, 10);
    bool all_zero = true;
    for (size_t i = 44; i < hush.size(); ++i) all_zero = all_zero && hush[i] == 0;
    CHECK(all_zero);
    CHECK(make_clip(Sound{}, 1.0, 0).size() == 44 + 2 * (kClipRate / 4 + kClipRate * 45 / 100));

    CHECK(json_string("a\"b\\c\n\x01" "\xC3\xA9") == "\"a\\\"b\\\\c\\n\\u0001\xC3\xA9\"");
}
} // namespace

int main()
{
    settings();
    lines();
    claude();
    voices();
    sound();
    std::cout << "dj: " << checks - failures << " passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
