// radio_engine.hpp  --  GTA6 Custom Radio: audio side (no game code here).
//
// Owns one worker thread that decodes the current station and feeds it to the
// Windows waveOut device (or the game's sound engine). Every station is a list of songs
// (local files and Jellyfin songs, see track.hpp). The game thread only sends commands
// through the thread-safe methods below; nothing here touches game memory.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "spatial_dsp.hpp"
#include "track.hpp"

namespace fm {

using LogFn = void (*)(const char* fmt, ...);

struct Station {
    std::wstring name;   // shown in the log (its songs come from set_tracks)
    int shuffle = -1;    // 1 shuffled, 0 in list order, -1 = the shuffle setting (set_shuffle)
};

struct NowPlaying {
    std::string text;     // "Artist - Title" (or the title / file name alone)
    std::string title;    // song title alone
    std::string artist;   // empty when the file has no artist tag
    double pos_s = 0, len_s = 0;   // position / length of the current song in seconds (0 = unknown)
    std::wstring file;    // the file the sound comes from
    std::shared_ptr<const std::vector<uint8_t>> art;   // an encoded cover picture, if any (not used now)
};

// The DJ (dj_service.hpp): something to say between two songs.
struct Talk {
    std::wstring file;   // a sound file to play before the next song ("" = nothing)
    std::string label;   // shown as now playing while it plays
};
struct DjHooks {
    // A song starts on a station: the song and the one after it (null when not known yet).
    std::function<void(int station, const Track& now, const Track* next)> song_started;
    // A song ended by itself (not skipped, not repeated): what to say before the next one.
    std::function<Talk(int station, const Track* next)> song_ended;
};

class RadioEngine {
public:
    void start(LogFn log, std::vector<Station> stations, bool shuffle, int volume, int start_station);
    // The DJ's hooks, called on the engine's own thread (they must not wait). Set before start().
    void set_dj(DjHooks hooks) { dj_ = std::move(hooks); }
    void stop();

    // Commands (any thread).
    void set_playing(bool playing);   // false = paused
    bool select_station(int index); // play this station (no-op if it already plays)
    void next_station();
    void prev_station();
    void next_track();                // next song
    void prev_track();                // previous song (restart if >3 s in)
    void change_volume(int delta);
    void set_gain(float g) { gain_ = g; }
    // true: the music goes to the game's sound engine (game_audio.cpp) and this engine's own output is silent.
    void set_game_feed(bool on) { game_feed_ = on; }   // extra 0..1 factor (e.g. distance to the car), smoothed
    // Where the sound comes from, for playback heard from outside (see spatial_dsp.hpp); smoothed.
    void set_spatial(const SpatialParams& p) { std::lock_guard<std::mutex> lk(spatial_mx_); spatial_ = p; }
    void seek_by(int ms);             // scrub the current song; negative = back
    void set_shuffle(bool on);
    // Repeat (issue #57): the song playing now is marked to play again, repeat_count times (0 = until
    // the mark is taken off). Changing the song or the source takes it off; so does using it up.
    void set_repeat(bool on) { repeat_left_ = repeat_count_.load(); repeat_ = on; }
    void set_repeat_count(int n) { repeat_count_ = n < 0 ? 0 : n; repeat_left_ = repeat_count_.load(); }
    bool repeat() const { return repeat_; }
    // Radio clock: while Custom isn't heard but the game runs on (another station, out of the car,
    // radio off), its music "keeps playing"; coming back skips ahead by that time, across songs.
    void set_radio_clock(bool on) { clock_on_ = on; }
    // false while the time shouldn't count: paused by you, the pause menu, the game in the background.
    void set_clock_running(bool on) { clock_running_ = on; }
    void heartbeat();                 // called every game tick; audio pauses if ticks stop (game paused)
    // A station's songs (any thread). A new list for the station that plays takes over at its next song.
    void set_tracks(int station, std::vector<Track> tracks);
    int track_list_state(int station); // 0 not known yet, 1 has songs, 2 no songs
    // Remember song position (#94): the song to start a source on, and where in it. Used once, on that source.
    void set_resume(int station, std::wstring song, double pos_s) {
        std::lock_guard<std::mutex> lk(resume_mu_);
        resume_station_ = station; resume_song_ = std::move(song); resume_pos_ = pos_s;
    }
    // The song playing now (its id: a file's path, or a server song's id) and where in it.
    bool now_song(int& station, std::wstring& song, double& pos_s) const {
        std::lock_guard<std::mutex> lk(resume_mu_);
        if (cur_song_.empty() || cur_station_ < 0) return false;
        const unsigned rate = np_rate_.load();
        station = cur_station_; song = cur_song_; pos_s = rate ? (double)np_pos_.load() / rate : 0.0;
        return true;
    }

    int          volume() const { return volume_.load(); }
    int          station_index() const { return station_.load(); }
    size_t       station_count() const { return (size_t)count(); }
    // Adds a station while running (any thread). Returns its index, or -1 when the list is full (kMaxStations).
    int          add_station(Station s);
    static constexpr int kMaxStations = 32;
    std::wstring station_name(int i) const;
    // Takes a station off (or puts it back). Its place stays (indices don't move); switching stations skips
    // it. Taking off the station that plays moves to the next one.
    void         set_station_off(int i, bool off);
    bool         station_off(int i) const { return i >= 0 && i < kMaxStations && off_[i].load(); }
    int          visible_count() const;          // stations not taken off
    int          visible_pos(int i) const;       // its place among them, from 0

    // Now playing, from the song's tags (or the file name).
    // now_playing_seq() changes every time it changes, so callers can poll cheaply.
    NowPlaying   now_playing() const;
    unsigned     now_playing_seq() const { return title_seq_.load(); }

private:
    void worker();
    void publish_title(const std::string& text, const std::string& song, const std::string& artist,
                       const std::wstring& file = {}, std::shared_ptr<const std::vector<uint8_t>> art = {});

    mutable std::mutex title_mx_;
    NowPlaying np_;
    std::atomic<unsigned> title_seq_{0};

    LogFn log_ = nullptr;
    // Room for kMaxStations is reserved at start, so adding one never moves the others: readers on
    // other threads use count() and the entries below it, which never change once counted.
    std::vector<Station> stations_;
    std::atomic<int> nst_{0};
    std::mutex add_mu_;
    int count() const { return nst_.load(std::memory_order_acquire); }
    bool shuffled(int station) const {
        const int s = station >= 0 && station < count() ? stations_[station].shuffle : -1;
        return s < 0 ? shuffle_.load() : s != 0;
    }
    std::mutex lists_mu_;
    using Playlist = std::shared_ptr<const std::vector<Track>>;
    std::vector<Playlist> lists_;   // immutable per-station snapshots; null = not known yet, empty = no songs
    std::atomic<bool> shuffle_{true};
    std::atomic<bool> repeat_{false};
    std::atomic<int> repeat_count_{1}, repeat_left_{1};
    std::atomic<bool> clock_on_{false};
    std::atomic<bool> clock_running_{false};
    std::atomic<bool> reshuffle_req_{false};

    std::thread thread_;
    std::atomic<bool> quit_{false};
    std::atomic<bool> playing_{false};
    std::atomic<int>  volume_{90};
    std::atomic<float> gain_{1.0f};
    std::atomic<bool> game_feed_{false};
    mutable std::mutex spatial_mx_;
    SpatialParams spatial_{};
    SpatialParams spatial() const { std::lock_guard<std::mutex> lk(spatial_mx_); return spatial_; }
    std::atomic<int>  station_{0};
    std::array<std::atomic<bool>, kMaxStations> off_{};
    std::atomic<int>  station_gen_{0};   // bumped on station change / skip
    std::atomic<unsigned long long> hb_ms_{0};
    std::atomic<int>  track_cmd_{0};
    std::atomic<int>  seek_ms_{0};     // 0 = next file, 2 = previous file
    std::atomic<unsigned long long> np_pos_{0}, np_len_{0};   // frames
    std::atomic<unsigned> np_rate_{0};
    mutable std::mutex resume_mu_;
    int resume_station_ = -1;
    std::wstring resume_song_;
    double resume_pos_ = 0;
    int cur_station_ = -1;
    std::wstring cur_song_;
    DjHooks dj_;
};

} // namespace fm
