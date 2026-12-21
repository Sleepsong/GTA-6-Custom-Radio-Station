// stations.hpp  --  the radio stations: one .ini file each in the stations folder (no game or Windows code).
//
// Every station is its own slot on the radio wheel, with its own name and icon. Its songs come from the music
// folder, from Jellyfin, or both, picked by song title, artist, album, genre, folder or Jellyfin playlist:
//
//     name   = Rock Radio
//     icon   = Rock Radio.png
//     genre  = Rock; Metal; Punk
//     exclude_artist = Nickelback
//
// Several values in one key are separated by ';' (a key may also be written on several lines). A song is on
// the station when, for each key that has values, one of them matches it; then any exclude_ key that matches
// takes it off again. Matching ignores case and takes a value anywhere in the field ("rock" matches
// "Indie Rock"); match = exact wants the whole field, and * and ? are wildcards for the whole field.
#pragma once

#include "track.hpp"

#include <map>
#include <string>
#include <vector>

namespace fm {

// Stations on the wheel at most. VISE keeps 16 pictures for all its scripts; each station's icon is one.
inline constexpr int kMaxWheelStations = 12;

struct StationConfig {
    std::string file;               // its file name in the stations folder, e.g. "Rock Radio.ini" (UTF-8)
    std::string name;               // on the wheel; "" = the file name without .ini
    std::string icon;               // picture in the stations folder (or a full path); "" = <file name>.png etc.
    bool enabled = true;
    int shuffle = -1;               // 1 shuffled, 0 in order, -1 = radio.ini's shuffle setting
    int order = 0;                  // place on the wheel: lower first, then by file name
    bool local = true;              // songs from the music folder
    bool jellyfin = true;           // songs from Jellyfin (when Jellyfin is set up)
    std::vector<std::string> folders;             // music folder: only songs in these folders of it (all when empty)
    std::vector<std::string> jellyfin_playlists;  // Jellyfin: only songs in these playlists (the whole library when empty)
    std::vector<std::string> jellyfin_libraries;  // library_source: Jellyfin library songs only from these libraries
                                                  // (all when empty; playlists are taken as they are)
    std::vector<std::string> title, artist, album, genre;                 // songs that match
    std::vector<std::string> not_title, not_artist, not_album, not_genre; // songs taken off again
    bool exact = false;             // match = exact: the whole field, not a part of it
    std::string dj;                 // a DJ that talks between songs: its file in the dj folder ("Bandit"); "" = none
    int dj_every = 3;               // the DJ talks after the first song, then after every this many songs (1..50)
    std::vector<std::string> problems;   // lines it didn't understand, for the log

    // The name shown on the wheel.
    std::string shown_name() const;
    bool filters_songs() const;     // has a title / artist / album / genre key (needs the songs' tags)
};

// A station file's text. file_name is its name in the stations folder (it gives the default name).
StationConfig parse_station(const std::string& file_name, const std::string& text);

// The stations that go on the wheel: the enabled ones, in wheel order, at most kMaxWheelStations.
// `left_out` gets the names of enabled ones that didn't fit.
std::vector<StationConfig> wheel_stations(std::vector<StationConfig> all, std::vector<std::string>* left_out = nullptr);

// One value of a key against one field of a song (case ignored; see the top of this file).
bool value_matches(const std::string& value, const std::string& field, bool exact);
// A folder value against a song's folder ('/' between folders, relative to the music folder): the folder
// itself or any folder inside it; with * or ? the whole path is matched.
bool folder_matches(const std::string& value, const std::string& folder);

// A song from the music folder: its track (file, tags) and its folder relative to the music folder.
struct LibrarySong {
    Track track;
    std::string folder;   // "" = the music folder itself, "Rock/Classic" = a folder inside it
};

// Whether a song passes the station's title / artist / album / genre keys (not the folder / playlist ones).
bool song_matches(const StationConfig& s, const Track& t);

// The songs of a station. jellyfin_library: the whole Jellyfin library (null = not read yet);
// jellyfin_playlists: the playlists read so far, by name in lower case. Local songs first, in their order, then
// Jellyfin's; a song is in it once.
std::vector<Track> station_tracks(const StationConfig& s, const std::vector<LibrarySong>& local,
                                  const std::vector<Track>* jellyfin_library,
                                  const std::map<std::string, std::vector<Track>>& jellyfin_playlists);

// Whether every Jellyfin list the station takes songs from has been read (or it takes none).
bool station_jellyfin_ready(const StationConfig& s, bool library_read,
                            const std::map<std::string, std::vector<Track>>& jellyfin_playlists);

// What to ask Jellyfin for: whether any station wants the whole library, and the playlists stations name
// (each once, as first written).
struct JellyfinWants {
    bool library = false;
    std::vector<std::string> playlists;
};
JellyfinWants jellyfin_wants(const std::vector<StationConfig>& stations);

// The picture files a station's icon can be (UTF-8, '\\' between folders), best first: icon= as a full path, else
// in the stations folder, then in the radio folder; an icon= without a picture extension tries each of them. With no
// icon=, a picture named like the station's file (Rock.ini: Rock.png, Rock.jpg, ...) in the stations folder.
std::vector<std::string> station_icon_candidates(const StationConfig& s, const std::string& stations_dir,
                                                 const std::string& radio_dir);
// The picture formats a logo can be (Windows decodes them; WebP needs its codec, part of Windows 10 1809 and later).
inline constexpr const char* kPictureExtensions[] = {".png", ".jpg", ".jpeg", ".bmp", ".gif", ".tif", ".tiff", ".webp"};

// All the station files in wheel order (order, then file name), the ones that are off too.
std::vector<StationConfig> sorted_stations(std::vector<StationConfig> all);

// ---- the in-game Stations menu ---------------------------------------------------------------------------------
// The menu shows a station's settings under keys of its own (st_name, st_genre, ...; see menu_catalog.inc), as the
// menu shows them: lists joined with "; ", 1 / 0 for yes and no, shuffle as default / 1 / 0, match as contains /
// exact.
std::map<std::string, std::string> station_menu_values(const std::string& file_name, const std::string& text);
// The file after the menu sets one of them: the first line of that key (in any of its spellings) takes the value and
// the key's other lines go (a key on several lines adds up, so they would add to it); with no line, one is added at
// the end. Comments, other keys and the file's line endings stay as they are. Lists are written "a; b; c".
std::string station_menu_edit(const std::string& text, const std::string& menu_key, const std::string& value);
// The file of a station made in the menu: every key, with every song (local and Jellyfin), on the wheel.
std::string new_station_text(const std::string& name, int order);

// Lower case for ASCII letters (other bytes as they are).
std::string lower_ascii(std::string s);

// The station files written into an empty stations folder: Custom.ini (every song, on) and examples (off).
struct StationFile {
    const char* file;
    const char* text;
};
extern const StationFile kStarterStations[];
extern const int kStarterStationCount;

} // namespace fm
