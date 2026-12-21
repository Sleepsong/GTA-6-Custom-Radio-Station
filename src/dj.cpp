// dj.cpp  --  The DJ (preview): settings, lines, Claude's and the voice services' requests, and the clip.
// See dj.hpp. No Windows here.
#include "dj.hpp"
#include "json_lite.hpp"

#include "../third_party/dr_mp3.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace fm::dj {

using json::Json;
using json::JsonParser;

const char* const kDefaultIni = R"INI(; dj.ini  --  The DJ (preview): a voice that talks between songs.
;
; Give a station a DJ with  dj = Bandit  in its file (stations\Rock.ini), or in
; Pause > Custom Radio Settings > Sources > Stations > (the station) > DJ.
; The DJs are files in the dj folder (dj\Bandit.ini): their name, how they talk, their lines and
; their voice. Changes here take effect when you restart the game.

; 1 = DJs talk on the stations that have one. 0 = no DJ anywhere.
enabled = 1

; WHAT IT SAYS
; lines  = the lines in its file, with the songs filled in. Free, and works offline.
; claude = Claude writes each one fresh, about the songs that play. Needs an Anthropic API key
;          (console.anthropic.com). Each one sends the station's name and the two songs' titles,
;          artists, albums and genres to Anthropic, and costs about half a US cent. When Claude
;          can't be reached, the DJ says one of its lines instead.
writer = lines
; Your Anthropic API key. Empty: the ANTHROPIC_API_KEY environment variable, if it is set.
claude_api_key =
claude_model = claude-opus-5-5

; ITS VOICE
; kokoro     = a Kokoro server on this PC: free, and nothing leaves the PC. Start one with Docker:
;                docker run -p 8880:8880 ghcr.io/remsky/kokoro-fastapi-cpu:latest
;              (kokoro-fastapi-gpu with --gpus all on an NVIDIA card). See "DJ (preview)" in README.
; elevenlabs = ElevenLabs, online. Needs an API key and a voice in your account (any voice: one from
;              its Voice Library, one you made with Voice Design, ...). Each line's text is sent to
;              ElevenLabs and uses your ElevenLabs credits.
; server     = any other speech server with the common OpenAI-style speech API (POST /v1/audio/speech),
;              on this PC or online, with any voice it has: one you run yourself and set up with the
;              voice you want, or a paid service. The DJ's file names the voice (server_voice).
voice = kokoro
kokoro_url = http://127.0.0.1:8880
elevenlabs_api_key =
elevenlabs_model = eleven_multilingual_v2
; voice = server: its address (without /v1/...), its key if it needs one, and its model name.
server_url = http://127.0.0.1:8000
server_api_key =
server_model = tts-1

; How loud the DJ is next to the music, in dB (-20 to 20). Its voice is evened out first.
volume = 0
)INI";

const char* const kStarterName = "Bandit";

const char* const kStarterIni = R"INI(; Bandit  --  a DJ for your stations (an original character made for this mod).
; Put it on a station with  dj = Bandit  in the station's file, or in the Stations menu.
; To make another DJ, copy this file: its file name is what stations use (dj\Rex.ini is dj = Rex).

name = Bandit

; Who it is and how it talks, for Claude (dj.ini: writer = claude). One line.
style = You are Bandit, the DJ of a pirate radio station heard on car radios. Bandit is a small, scrappy, wisecracking raccoon who runs the station out of a van full of stolen gear: cocky, sarcastic and quick, with a soft spot for his listeners that he would never admit to. He loves shiny things, snacks, loud music and taking apart anything with wires in it, and hates being told what to do. He talks fast, in short punchy sentences, like a streetwise American with a gravelly voice.

; ITS VOICE
; Kokoro (dj.ini: voice = kokoro): a voice of your Kokoro server, or a mix of them such as
; am_puck(2)+am_fenrir(1). Your server lists its voices at http://127.0.0.1:8880/v1/audio/voices
kokoro_voice = am_puck(2)+am_fenrir(1)
; ElevenLabs (dj.ini: voice = elevenlabs): the voice id of any voice in your ElevenLabs account (in
; ElevenLabs: My Voices, the voice's menu, Copy voice ID). To make one for Bandit, open Voice Design
; and describe him, for example:
;   A small, scrappy, fast-talking male creature in his thirties, a tough little mercenary. Gravelly,
;   raspy, slightly nasal voice, a bit higher than most men's, with a rough edge. Cocky, sarcastic and
;   impatient, working-class East Coast American accent, rapid-fire delivery, quick comic timing.
; or search its Voice Library for voices like "raspy", "gravelly" or "cartoon character".
elevenlabs_voice =
; A speech server (dj.ini: voice = server): the name of one of its voices, as the server calls it.
server_voice =
; 1 = the voice as it is. Above 1 it sounds higher and smaller: 1.12 is about two semitones up.
; With Kokoro and a speech server the speed stays the same; with ElevenLabs it also talks that much
; faster. A voice that already sounds right: pitch = 1.
pitch = 1.12
speed = 1.08

; WHAT IT SAYS without Claude (and when Claude can't be reached): one line each.
; {title} {artist} {album} {genre}: the song that just played. {next_title} {next_artist} {next_album}
; {next_genre}: the one coming up. {station}: the station's name. {dj}: this DJ's name.
; A line is left out when a song has nothing for one of them (no album tag, say).
line = That was {title} by {artist}. {dj} here, broadcasting from a van I definitely paid for.
line = {artist}, everybody. Keep your hands where I can see 'em, here comes {next_title}.
line = You're locked on {station}. I'm {dj}, and no, you can't have the antenna back.
line = {title}. Now that's what I call loot.
line = Up next, {next_artist} with {next_title}. Skip it and I'll know. I always know.
line = Somebody call the cops, {artist} just stole that whole song. Actually, don't call the cops. Please.
line = That was {title}, off {album}. Found the CD in a dumpster. Best day of my life.
line = A little {genre} for the road. Buckle up, I've seen how you drive.
line = {station}. All hits, no refunds. Here's {next_title}.
line = {dj} on the mic. I got snacks, a soldering iron and {next_artist} coming up. Life is good.
line = Who picked {title}? Me. I did. You're welcome.
line = I rewired this whole station with a paperclip and spite. Anyway, here's {next_title} by {next_artist}.
line = Rule one of this station: nobody touches my stuff. Rule two: {next_artist}, loud.
line = {title} by {artist}. If that didn't move you, check your pulse.
line = This is {station}. Stay in your lane, unless the cops are behind you. Then do whatever.
line = Shiny. That song was shiny. I want it. Here's {next_title}.
line = That was {artist}. I'd tip my hat, but somebody stole my hat. It was me. I stole it.
line = Keep it locked on {station}. The last guy who changed the station still can't find his car keys.
line = {next_title} is up next, and I'm turning it up whether you like it or not.
line = Still here? Good. {dj} doesn't do commercials. {dj} does whatever {dj} wants.
)INI";

namespace {

// The rules every DJ follows when Claude writes for it (after the persona's own `style`).
const char* const kRules =
    "You are on the air, between two songs. Write only the words you say out loud: one or two short "
    "sentences, at most 35 words. React to the song that just played or introduce the one coming up, using "
    "the details given. No stage directions, sound effects, emojis, hashtags or quotation marks, and don't "
    "put your name in front. Don't state facts about a song or an artist unless you are sure of them. Keep "
    "it fit for the radio: no slurs and nothing hateful. You are an original character: don't name or quote "
    "characters from films, comics or games. Say something different from what you said the last times.";

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') ++a;
    while (b > a && (unsigned char)s[b - 1] <= ' ') --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    return s;
}

std::string unquote(const std::string& s)
{
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')))
        return s.substr(1, s.size() - 2);
    return s;
}

bool number(const std::string& s, double& out)
{
    const std::string t = trim(s);
    if (t.empty()) return false;
    const char* b = t.data() + (t[0] == '+' ? 1 : 0);
    const auto r = std::from_chars(b, t.data() + t.size(), out);
    return r.ec == std::errc() && r.ptr == t.data() + t.size() && std::isfinite(out);
}

bool flag(const std::string& v, bool& out)
{
    const std::string l = lower(trim(v));
    if (l == "1" || l == "true" || l == "yes" || l == "on") { out = true; return true; }
    if (l == "0" || l == "false" || l == "no" || l == "off") { out = false; return true; }
    return false;
}

// Calls each(key, value, line_no) for every "key = value" line; lines without '=' go to problems.
template<class F> void ini_lines(const std::string& text, std::vector<std::string>& problems, F each)
{
    size_t pos = 0;
    int line_no = 0;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) pos = 3;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(pos, end - pos));
        ++line_no;
        pos = end + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            problems.push_back("line " + std::to_string(line_no) + " has no '=': " + line);
            continue;
        }
        each(lower(trim(line.substr(0, eq))), trim(line.substr(eq + 1)), line_no);
    }
}

std::string song_text(const Song& s)
{
    std::string t = s.title.empty() ? std::string("an untitled song") : "\"" + s.title + "\"";
    if (!s.artist.empty()) t += " by " + s.artist;
    std::string more;
    if (!s.album.empty()) more += "album: " + s.album;
    if (!s.genre.empty()) more += (more.empty() ? "" : "; ") + std::string("genre: ") + s.genre;
    if (!more.empty()) t += " (" + more + ")";
    return t;
}

std::string url_part(const std::string& s)
{
    static const char* hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
        else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
    }
    return o;
}

std::string no_slash(std::string u)
{
    while (!u.empty() && u.back() == '/') u.pop_back();
    return u;
}

// A speech server's address as people paste it: http://pc:8000, .../v1 or the whole .../v1/audio/speech.
std::string server_base(std::string u)
{
    u = no_slash(u);
    for (const char* tail : {"/v1/audio/speech", "/v1"})
        if (u.size() >= strlen(tail) && lower(u.substr(u.size() - strlen(tail))) == tail) {
            u.resize(u.size() - strlen(tail));
            break;
        }
    return no_slash(u);
}

std::string num(double v)
{
    char b[32];
    snprintf(b, sizeof b, "%.3g", v);
    return b;
}

// Removes every part from `open` to the next `close` (inclusive).
std::string drop_between(const std::string& s, const std::string& open, const std::string& close)
{
    std::string o;
    size_t pos = 0;
    while (pos < s.size()) {
        const size_t a = s.find(open, pos);
        if (a == std::string::npos) { o += s.substr(pos); break; }
        const size_t b = s.find(close, a + open.size());
        if (b == std::string::npos) { o += s.substr(pos); break; }
        o += s.substr(pos, a - pos);
        o += ' ';
        pos = b + close.size();
    }
    return o;
}

void put16(std::string& o, uint16_t v) { o += (char)(v & 255); o += (char)(v >> 8); }
void put32(std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o += (char)((v >> (8 * i)) & 255); }
uint16_t get16(const unsigned char* p) { return (uint16_t)(p[0] | p[1] << 8); }
uint32_t get32(const unsigned char* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

bool decode_wav(const unsigned char* b, size_t n, Sound& out, std::string* why)
{
    unsigned format = 0, channels = 0, rate = 0, bits = 0;
    const unsigned char* data = nullptr;
    size_t data_len = 0;
    for (size_t pos = 12; pos + 8 <= n;) {
        const uint32_t len = get32(b + pos + 4);
        const size_t body = pos + 8;
        if (!memcmp(b + pos, "fmt ", 4) && len >= 16 && body + 16 <= n) {
            format = get16(b + body);
            channels = get16(b + body + 2);
            rate = get32(b + body + 4);
            bits = get16(b + body + 14);
            if (format == 0xFFFE && len >= 26 && body + 26 <= n) format = get16(b + body + 24);   // extensible
        } else if (!memcmp(b + pos, "data", 4)) {
            data = b + body;
            // A server that sends while it speaks can't know the length yet (0 or 0xFFFFFFFF): the rest.
            data_len = (len == 0 || len > n - body) ? n - body : len;
            break;
        }
        if (len > n - body) break;
        pos = body + len + (len & 1);
    }
    const unsigned bytes = bits / 8;
    const bool known = (format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (format == 3 && bits == 32);
    if (!data || !known || channels == 0 || channels > 8 || rate < 4000 || rate > 384000) {
        if (why) *why = "a WAV file in a form the DJ can't read";
        return false;
    }
    const size_t frames = data_len / (bytes * channels);
    out.rate = rate;
    out.samples.assign(frames, 0.0f);
    for (size_t f = 0; f < frames; ++f) {
        float sum = 0;
        for (unsigned c = 0; c < channels; ++c) {
            const unsigned char* p = data + (f * channels + c) * bytes;
            float v = 0;
            if (format == 3) { uint32_t u = get32(p); memcpy(&v, &u, 4); }
            else if (bits == 8) v = ((int)p[0] - 128) / 128.0f;
            else if (bits == 16) v = (int16_t)get16(p) / 32768.0f;
            else if (bits == 24) v = (float)((int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) >> 8) / 8388608.0f;
            else v = (float)((double)(int32_t)get32(p) / 2147483648.0);
            sum += std::isfinite(v) ? v : 0.0f;
        }
        out.samples[f] = std::clamp(sum / channels, -1.0f, 1.0f);
    }
    return true;
}

bool decode_mp3(const unsigned char* b, size_t n, Sound& out, std::string* why)
{
    drmp3 mp3;
    if (!drmp3_init_memory(&mp3, b, n, nullptr)) {
        if (why) *why = "an MP3 file the DJ can't read";
        return false;
    }
    const unsigned channels = mp3.channels ? mp3.channels : 1;
    out.rate = mp3.sampleRate;
    out.samples.clear();
    std::vector<float> buf(4096 * channels);
    for (;;) {
        const drmp3_uint64 got = drmp3_read_pcm_frames_f32(&mp3, 4096, buf.data());
        if (!got) break;
        for (drmp3_uint64 f = 0; f < got; ++f) {
            float sum = 0;
            for (unsigned c = 0; c < channels; ++c) sum += buf[f * channels + c];
            out.samples.push_back(std::clamp(sum / channels, -1.0f, 1.0f));
        }
    }
    drmp3_uninit(&mp3);
    if (out.samples.empty() || out.rate == 0) {
        if (why) *why = "an MP3 file with no sound in it";
        return false;
    }
    return true;
}

} // namespace

std::string json_string(const std::string& s)
{
    std::string o = "\"";
    for (char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if ((unsigned char)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", (unsigned char)c); o += b; }
            else o += c;
        }
    }
    return o + "\"";
}

Config parse_config(const std::string& text)
{
    Config c;
    ini_lines(text, c.problems, [&](const std::string& key, const std::string& raw, int line_no) {
        const std::string value = unquote(raw);
        const std::string where = "line " + std::to_string(line_no) + ": ";
        if (key == "enabled") {
            if (!value.empty() && !flag(value, c.enabled)) c.problems.push_back(where + "enabled should be 1 or 0, not '" + value + "'");
        } else if (key == "writer") {
            const std::string v = lower(value);
            if (v == "lines" || v == "claude") c.writer = v;
            else if (!v.empty()) c.problems.push_back(where + "writer should be lines or claude, not '" + value + "'");
        } else if (key == "claude_api_key" || key == "anthropic_api_key") c.claude_key = value;
        else if (key == "claude_model") { if (!value.empty()) c.claude_model = value; }
        else if (key == "claude_url") { if (!value.empty()) c.claude_url = no_slash(value); }
        else if (key == "voice") {
            const std::string v = lower(value);
            if (v == "kokoro" || v == "elevenlabs" || v == "server") c.voice = v;
            else if (v == "openai") c.voice = "server";
            else if (!v.empty()) c.problems.push_back(where + "voice should be kokoro, elevenlabs or server, not '" + value + "'");
        } else if (key == "kokoro_url") { if (!value.empty()) c.kokoro_url = no_slash(value); }
        else if (key == "elevenlabs_api_key") c.elevenlabs_key = value;
        else if (key == "elevenlabs_model") { if (!value.empty()) c.elevenlabs_model = value; }
        else if (key == "elevenlabs_url") { if (!value.empty()) c.elevenlabs_url = no_slash(value); }
        else if (key == "server_url") { if (!value.empty()) c.server_url = server_base(value); }
        else if (key == "server_api_key") c.server_key = value;
        else if (key == "server_model") { if (!value.empty()) c.server_model = value; }
        else if (key == "volume") {
            double v = 0;
            if (number(value, v)) c.volume_db = std::clamp(v, -20.0, 20.0);
            else if (!value.empty()) c.problems.push_back(where + "volume should be a number of dB, not '" + value + "'");
        } else {
            c.problems.push_back(where + "unknown setting '" + key + "'");
        }
    });
    return c;
}

Persona parse_persona(const std::string& file_name, const std::string& text)
{
    Persona p;
    ini_lines(text, p.problems, [&](const std::string& key, const std::string& raw, int line_no) {
        const std::string value = unquote(raw);
        const std::string where = "line " + std::to_string(line_no) + ": ";
        auto ranged = [&](double& out, const char* what) {
            double v = 0;
            if (number(value, v)) out = std::clamp(v, 0.5, 2.0);
            else if (!value.empty()) p.problems.push_back(where + what + " should be a number such as 1.1, not '" + value + "'");
        };
        if (key == "name") p.name = value;
        else if (key == "style") p.style = value;
        else if (key == "line" || key == "lines") { if (!value.empty()) p.lines.push_back(value); }
        else if (key == "kokoro_voice") { if (!value.empty()) p.kokoro_voice = value; }
        else if (key == "elevenlabs_voice" || key == "elevenlabs_voice_id") p.elevenlabs_voice = value;
        else if (key == "server_voice") p.server_voice = value;
        else if (key == "pitch") ranged(p.pitch, "pitch");
        else if (key == "speed") ranged(p.speed, "speed");
        else p.problems.push_back(where + "unknown setting '" + key + "'");
    });
    if (p.name.empty()) {
        std::string n = file_name;
        const size_t slash = n.find_last_of("\\/");
        if (slash != std::string::npos) n = n.substr(slash + 1);
        if (n.size() > 4 && lower(n.substr(n.size() - 4)) == ".ini") n.resize(n.size() - 4);
        p.name = n;
    }
    return p;
}

std::string fill(const std::string& line, const Moment& m, const std::string& dj, bool* complete, bool* uses_next)
{
    bool all = true, next = false;
    std::string o;
    size_t pos = 0;
    while (pos < line.size()) {
        const size_t a = line.find('{', pos);
        const size_t b = a == std::string::npos ? std::string::npos : line.find('}', a);
        if (b == std::string::npos) { o += line.substr(pos); break; }
        o += line.substr(pos, a - pos);
        const std::string key = lower(line.substr(a + 1, b - a - 1));
        const std::string* v = nullptr;
        const bool is_next = key.rfind("next_", 0) == 0;
        const Song& s = is_next ? m.next : m.played;
        const std::string field = is_next ? key.substr(5) : key;
        static const std::string none;
        if (field == "title") v = &s.title;
        else if (field == "artist") v = &s.artist;
        else if (field == "album") v = &s.album;
        else if (field == "genre") v = &s.genre;
        else if (key == "station") v = &m.station;
        else if (key == "dj") v = &dj;
        if (!v) { o += line.substr(a, b - a + 1); pos = b + 1; continue; }   // not one of ours: as it is
        if (is_next) {
            next = true;
            if (!m.has_next) v = &none;
        }
        if (v->empty()) all = false;
        o += *v;
        pos = b + 1;
    }
    if (complete) *complete = all;
    if (uses_next) *uses_next = next;
    return o;
}

std::string pick_line(const Persona& p, const Moment& m, std::vector<size_t>& recent, uint32_t random, bool* uses_next)
{
    std::vector<size_t> fits;
    for (size_t i = 0; i < p.lines.size(); ++i) {
        bool complete = false;
        fill(p.lines[i], m, p.name, &complete);
        if (complete) fits.push_back(i);
    }
    if (fits.empty()) return {};
    // The last few said are left out (at most half of the lines that fit, so there is always a choice).
    const size_t keep_out = std::min<size_t>(4, fits.size() / 2);
    std::vector<size_t> fresh;
    for (size_t i : fits) {
        bool said = false;
        for (size_t k = recent.size() > keep_out ? recent.size() - keep_out : 0; k < recent.size(); ++k)
            if (recent[k] == i) said = true;
        if (!said) fresh.push_back(i);
    }
    const std::vector<size_t>& from = fresh.empty() ? fits : fresh;
    const size_t chosen = from[random % from.size()];
    recent.push_back(chosen);
    if (recent.size() > 8) recent.erase(recent.begin());
    return fill(p.lines[chosen], m, p.name, nullptr, uses_next);
}

std::string clean_line(const std::string& text, const std::string& name)
{
    std::string s = drop_between(drop_between(text, "*", "*"), "[", "]");
    for (char& c : s)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    // One space between words.
    std::string o;
    for (char c : s) {
        if (c == ' ' && (o.empty() || o.back() == ' ')) continue;
        o += c;
    }
    o = trim(o);
    // Quotes around all of it, and "Bandit: ..." in front, in either order.
    for (bool again = true; again;) {
        again = false;
        if (!name.empty() && o.size() > name.size() && lower(o.substr(0, name.size())) == lower(name) && o[name.size()] == ':') {
            o = trim(o.substr(name.size() + 1));
            again = true;
        } else if (o.size() >= 2 && ((o.front() == '"' && o.back() == '"') || (o.front() == '\'' && o.back() == '\''))) {
            o = trim(o.substr(1, o.size() - 2));
            again = true;
        } else if (o.size() >= 6 && o.compare(0, 3, "\xE2\x80\x9C") == 0 && o.compare(o.size() - 3, 3, "\xE2\x80\x9D") == 0) {
            o = trim(o.substr(3, o.size() - 6));
            again = true;
        }
    }
    constexpr size_t kMax = 400;
    if (o.size() > kMax) {
        size_t cut = std::string::npos;
        for (size_t i = 0; i < kMax; ++i)
            if (o[i] == '.' || o[i] == '!' || o[i] == '?') cut = i + 1;
        if (cut == std::string::npos || cut < 40) {
            cut = o.rfind(' ', kMax);
            if (cut == std::string::npos) cut = kMax;
        }
        while (cut > 0 && cut < o.size() && ((unsigned char)o[cut] & 0xC0) == 0x80) --cut;   // not inside a letter
        o = trim(o.substr(0, cut));
    }
    return o;
}

std::string claude_body(const Config& c, const Persona& p, const Moment& m, const std::vector<std::string>& said)
{
    std::string system = p.style.empty() ? "You are " + p.name + ", the DJ of a radio station heard on car radios." : p.style;
    system += "\n\n";
    system += kRules;
    std::string user = "Station: " + (m.station.empty() ? std::string("(no name)") : m.station) + "\n";
    user += "The song that just played: " + song_text(m.played) + "\n";
    user += "Coming up next: " + (m.has_next ? song_text(m.next) : std::string("a surprise (you don't know it yet)")) + "\n";
    if (!said.empty()) {
        user += "What you said the last times (say something different):\n";
        for (size_t i = said.size() > 3 ? said.size() - 3 : 0; i < said.size(); ++i) user += "- " + said[i] + "\n";
    }
    user += "What do you say now?";
    // Refusal fallbacks are on ("fallbacks": "default", with its beta header in dj_service.cpp): a line Claude's
    // safety checks decline is written by the model Anthropic recommends for that case instead.
    std::string b = "{\"model\":" + json_string(c.claude_model) + ",\"max_tokens\":2000";
    b += ",\"output_config\":{\"effort\":\"low\"},\"fallbacks\":\"default\"";
    b += ",\"system\":[{\"type\":\"text\",\"text\":" + json_string(system) + ",\"cache_control\":{\"type\":\"ephemeral\"}}]";
    b += ",\"messages\":[{\"role\":\"user\",\"content\":" + json_string(user) + "}]}";
    return b;
}

std::string refusal(unsigned long status, const std::string& body)
{
    if (status == 0) return "no answer (no connection, or it took too long)";
    std::string what;
    switch (status) {
    case 400: what = "the request was turned down"; break;
    case 401: what = "the API key was turned down"; break;
    case 402: what = "payment needed"; break;
    case 403: what = "not allowed"; break;
    case 404: what = "not found"; break;
    case 413: what = "too long"; break;
    case 422: what = "the request was turned down"; break;
    case 429: what = "too many requests, or no credits left"; break;
    case 529: what = "the service is busy"; break;
    default: what = status >= 500 ? "the service had a problem" : "it said no";
    }
    std::string msg;
    Json root;
    JsonParser ps{body.data(), body.data() + body.size()};
    if (!body.empty() && ps.value(root) && root.kind == Json::Obj) {
        if (const Json* e = root.get("error"); e && e->kind == Json::Obj) msg = e->s("message");   // Anthropic
        else if (e && e->kind == Json::Str) msg = e->str;
        if (const Json* d = root.get("detail"); msg.empty() && d) {
            if (d->kind == Json::Str) msg = d->str;                                                // Kokoro
            else if (d->kind == Json::Obj) msg = !d->s("message").empty() ? d->s("message") : d->s("error");   // ElevenLabs
            else if (d->kind == Json::Arr && !d->arr.empty() && d->arr[0].kind == Json::Obj) msg = d->arr[0].s("msg");
        }
        if (msg.empty()) msg = root.s("message");
    }
    msg = clean_line(msg);
    if (msg.size() > 200) msg = msg.substr(0, 200) + "...";
    return "HTTP " + std::to_string(status) + " (" + what + ")" + (msg.empty() ? "" : ": " + msg);
}

Written claude_answer(unsigned long status, const std::string& body)
{
    Written w;
    if (status != 200) {
        w.why = refusal(status, body);
        return w;
    }
    Json root;
    JsonParser ps{body.data(), body.data() + body.size()};
    if (!ps.value(root) || root.kind != Json::Obj) {
        w.why = "Claude's answer couldn't be read";
        return w;
    }
    const std::string stop = root.s("stop_reason");
    if (stop == "refusal") {
        w.why = "Claude declined to write this one";
        return w;
    }
    // The words: the text blocks (after the last switch to a fallback model, if there was one).
    std::string text;
    if (const Json* content = root.get("content"); content && content->kind == Json::Arr) {
        for (const Json& block : content->arr) {
            const std::string type = block.s("type");
            if (type == "fallback") text.clear();
            else if (type == "text") text += (text.empty() ? "" : " ") + block.s("text");
        }
    }
    w.text = clean_line(text);
    if (w.text.empty()) {
        w.why = stop == "max_tokens" ? "Claude's answer was cut off" : "Claude's answer had no words";
        return w;
    }
    w.ok = true;
    return w;
}

// The OpenAI-style speech request Kokoro's server and other speech servers take: a WAV file back (bare 16-bit
// samples at 24 kHz, OpenAI's "pcm", and MP3 are read too).
Request speech_request(const std::string& base, const std::string& model, const std::string& voice, const Persona& p,
                       const std::string& text)
{
    Request r;
    r.url = no_slash(base) + "/v1/audio/speech";
    // make_clip speeds the voice up by `pitch`: ask for it that much slower, so it ends at `speed`.
    const double speed = std::clamp(p.speed / std::clamp(p.pitch, 0.5, 2.0), 0.5, 2.0);
    r.body = "{\"model\":" + json_string(model) + ",\"input\":" + json_string(text) + ",\"voice\":" + json_string(voice) +
             ",\"response_format\":\"wav\",\"speed\":" + num(speed) + "}";
    r.raw_rate = 24000;
    return r;
}

Request kokoro_request(const Config& c, const Persona& p, const std::string& text)
{
    return speech_request(c.kokoro_url, "kokoro", p.kokoro_voice, p, text);
}

Request server_request(const Config& c, const Persona& p, const std::string& text)
{
    Request r = speech_request(server_base(c.server_url), c.server_model, p.server_voice, p, text);
    if (!c.server_key.empty()) r.headers.push_back({"Authorization", "Bearer " + c.server_key});
    return r;
}

Request elevenlabs_request(const Config& c, const Persona& p, const std::string& text)
{
    Request r;
    r.url = no_slash(c.elevenlabs_url) + "/v1/text-to-speech/" + url_part(p.elevenlabs_voice) + "?output_format=pcm_24000";
    r.headers.push_back({"xi-api-key", c.elevenlabs_key});
    r.body = "{\"text\":" + json_string(text) + ",\"model_id\":" + json_string(c.elevenlabs_model) + "}";
    r.raw_rate = 24000;
    return r;
}

bool decode(const std::string& bytes, unsigned raw_rate, Sound& out, std::string* why)
{
    const auto* b = reinterpret_cast<const unsigned char*>(bytes.data());
    const size_t n = bytes.size();
    out = {};
    bool ok = false;
    if (n >= 12 && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WAVE", 4)) ok = decode_wav(b, n, out, why);
    else if (n >= 4 && (!memcmp(b, "ID3", 3) || (b[0] == 0xFF && (b[1] & 0xE0) == 0xE0))) ok = decode_mp3(b, n, out, why);
    else if (n >= 1 && (b[0] == '{' || b[0] == '<')) {
        if (why) *why = "the answer was text, not sound";
        return false;
    } else if (raw_rate && n >= 2) {
        out.rate = raw_rate;
        out.samples.resize(n / 2);
        for (size_t i = 0; i < n / 2; ++i) out.samples[i] = (int16_t)get16(b + 2 * i) / 32768.0f;
        ok = true;
    } else if (why) {
        *why = n ? "the answer wasn't sound" : "the answer was empty";
    }
    if (ok && out.samples.empty()) {
        if (why) *why = "the answer had no sound in it";
        ok = false;
    }
    return ok;
}

std::string make_clip(const Sound& s, double pitch, double volume_db)
{
    pitch = std::clamp(pitch, 0.5, 2.0);
    std::vector<float> y;
    if (s.rate && s.samples.size() >= 2) {
        // Read the voice faster than it was made, and at the clip's rate: higher and smaller.
        const double step = pitch * s.rate / kClipRate;
        const size_t n = s.samples.size();
        const size_t out = (size_t)((double)(n - 1) / step) + 1;
        y.resize(out);
        for (size_t i = 0; i < out; ++i) {
            const double x = i * step;
            const size_t k = std::min((size_t)x, n - 1);
            const double f = x - (double)k;
            const float a = s.samples[k], b = s.samples[std::min(k + 1, n - 1)];
            y[i] = (float)(a + (b - a) * f);
        }
    }
    float peak = 0;
    for (float v : y) peak = std::max(peak, std::fabs(v));
    const double gain = (peak > 1e-5f ? 0.89 / peak : 0.0) * std::pow(10.0, std::clamp(volume_db, -20.0, 20.0) / 20.0);
    const size_t fade = kClipRate / 100;   // 10 ms
    for (size_t i = 0; i < y.size(); ++i) {
        double v = y[i] * gain;
        if (i < fade) v *= (double)i / fade;
        if (y.size() - i <= fade) v *= (double)(y.size() - i - 1) / fade;
        y[i] = (float)std::clamp(v, -1.0, 1.0);
    }
    const size_t lead = kClipRate / 4, tail = kClipRate * 45 / 100;   // a breath before and after
    const size_t frames = lead + y.size() + tail;
    std::string o;
    o.reserve(44 + frames * 2);
    o += "RIFF";
    put32(o, (uint32_t)(36 + frames * 2));
    o += "WAVEfmt ";
    put32(o, 16);
    put16(o, 1);                    // PCM
    put16(o, 1);                    // mono
    put32(o, kClipRate);
    put32(o, kClipRate * 2);
    put16(o, 2);
    put16(o, 16);
    o += "data";
    put32(o, (uint32_t)(frames * 2));
    o.append(lead * 2, '\0');
    for (float v : y) put16(o, (uint16_t)(int16_t)std::lrint(v * 32767.0f));
    o.append(tail * 2, '\0');
    return o;
}

} // namespace fm::dj
