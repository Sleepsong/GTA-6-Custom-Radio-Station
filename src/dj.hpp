// dj.hpp  --  The DJ (preview): a voice that talks between songs on the stations you give it.
//
// What it says comes from its persona file (dj\Bandit.ini: a list of lines with the songs filled in), or is
// written fresh by Claude when dj.ini asks for that and has an API key. A voice service then speaks it: a
// Kokoro server on your own PC (free, nothing leaves the PC), ElevenLabs (online, needs a key), or any other
// speech server with the common OpenAI-style speech API, with whatever voice it has. Windows' own voices are
// not used.
//
// No Windows in this file: it reads the settings, builds the requests and reads the answers, and makes the
// sound file that plays. dj_service.cpp sends the requests and hands the sound to the engine.
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace fm::dj {

// dj.ini: the services the DJ uses (the DJs themselves are persona files in the dj folder).
struct Config {
    bool enabled = true;
    std::string writer = "lines";                        // lines | claude
    std::string claude_key;                              // "" = the ANTHROPIC_API_KEY environment variable
    std::string claude_model = "claude-opus-5-5";
    std::string claude_url = "https://api.anthropic.com";
    std::string voice = "kokoro";                        // kokoro | elevenlabs | server
    std::string kokoro_url = "http://127.0.0.1:8880";
    std::string elevenlabs_key;
    std::string elevenlabs_model = "eleven_multilingual_v2";
    std::string elevenlabs_url = "https://api.elevenlabs.io";
    // voice = server: any speech server with POST <server_url>/v1/audio/speech (the OpenAI-style speech API).
    std::string server_url = "http://127.0.0.1:8000";
    std::string server_key;                              // sent as Authorization: Bearer, when there is one
    std::string server_model = "tts-1";
    double volume_db = 0;                                // added after the voice is evened out, -20..20
    std::vector<std::string> problems;                   // lines it didn't understand, for the log
};
Config parse_config(const std::string& text);
extern const char* const kDefaultIni;

// A DJ: a persona file in the dj folder (dj\Bandit.ini). A station gets one with  dj = Bandit  in its file.
struct Persona {
    std::string name;                     // said on the wheel while it talks; "" = the file name
    std::string style;                    // who it is and how it talks, for Claude
    std::vector<std::string> lines;       // what it says without Claude ({title} etc. filled in)
    std::string kokoro_voice = "am_michael";   // a Kokoro voice, or a mix: am_puck(2)+am_fenrir(1)
    std::string elevenlabs_voice;         // the voice id of a voice in your ElevenLabs account
    std::string server_voice;             // the name of a voice of your speech server (dj.ini: voice = server)
    double pitch = 1.0;                   // 0.5..2: above 1 higher and smaller (and as much faster)
    double speed = 1.0;                   // 0.5..2 (with Kokoro the pitch doesn't change it)
    std::vector<std::string> problems;
};
Persona parse_persona(const std::string& file_name, const std::string& text);
extern const char* const kStarterName;    // "Bandit": dj\Bandit.ini, written when the dj folder has no DJ
extern const char* const kStarterIni;

struct Song { std::string title, artist, album, genre; };
// A moment between two songs on a station.
struct Moment {
    std::string station;
    Song played;            // the song that just finished
    bool has_next = false;
    Song next;              // the one coming up
};

// A line with {title} {artist} {album} {genre} (the song that played), {next_title} {next_artist} {next_album}
// {next_genre} (the next one), {station} and {dj} filled in. *complete is false when one of them has nothing
// to fill in here; *uses_next is true when it names the next song.
std::string fill(const std::string& line, const Moment& m, const std::string& dj, bool* complete = nullptr,
                 bool* uses_next = nullptr);
// One of the persona's lines for this moment, not one of the last few it said (`recent` keeps their places in
// the list and is kept up to date). "" when none fits.
std::string pick_line(const Persona& p, const Moment& m, std::vector<size_t>& recent, uint32_t random,
                      bool* uses_next = nullptr);

// Claude: the request body for the Messages API, and what to say from its answer.
std::string claude_body(const Config& c, const Persona& p, const Moment& m, const std::vector<std::string>& said);
struct Written {
    bool ok = false;
    std::string text;       // the words to speak
    std::string why;        // when not ok, for the log (never holds a key)
};
Written claude_answer(unsigned long status, const std::string& body);
// The spoken words alone: no *actions*, [tags], quotes around it or "Name:" in front; one line, at most ~400
// characters (cut at the end of a sentence).
std::string clean_line(const std::string& text, const std::string& name = {});

// A voice service's request (sent as POST, Content-Type: application/json).
struct Request {
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    unsigned raw_rate = 0;   // an answer of bare 16-bit samples: their rate
};
Request kokoro_request(const Config& c, const Persona& p, const std::string& text);
Request elevenlabs_request(const Config& c, const Persona& p, const std::string& text);
Request server_request(const Config& c, const Persona& p, const std::string& text);
// Why a voice service (or Claude) turned a request down, from its status and answer. Never holds a key.
std::string refusal(unsigned long status, const std::string& body);

// Sound: mono, -1..1.
struct Sound {
    unsigned rate = 0;
    std::vector<float> samples;
};
// A WAV or MP3 file's bytes, or bare 16-bit samples at raw_rate. false (and why) when it isn't sound.
bool decode(const std::string& bytes, unsigned raw_rate, Sound& out, std::string* why = nullptr);
constexpr unsigned kClipRate = 44100;
// The clip that plays: `pitch` times higher (and as much faster), evened out to just below full scale with
// volume_db added, short fades and a little silence at both ends. A 16-bit mono WAV file at kClipRate.
std::string make_clip(const Sound& s, double pitch, double volume_db);

std::string json_string(const std::string& s);   // in quotes, escaped for JSON

} // namespace fm::dj
