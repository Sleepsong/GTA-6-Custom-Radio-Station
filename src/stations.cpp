// stations.cpp  --  station files and which songs each station plays (see stations.hpp).
#include "stations.hpp"

#include <algorithm>
#include <cstdlib>
#include <unordered_set>

namespace fm {
namespace {

std::string trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string unquote(std::string s)
{
    s = trim(s);
    if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')))
        s = trim(s.substr(1, s.size() - 2));
    return s;
}

// "Rock; Metal ;; Punk" -> {"Rock", "Metal", "Punk"}, added to out.
void add_values(std::vector<std::string>& out, const std::string& v)
{
    size_t start = 0;
    for (size_t i = 0; i <= v.size(); ++i) {
        if (i == v.size() || v[i] == ';') {
            const std::string one = unquote(v.substr(start, i - start));
            if (!one.empty()) out.push_back(one);
            start = i + 1;
        }
    }
}

// 1 / 0, or -1 when it isn't a yes or a no.
int yes_no(const std::string& v)
{
    const std::string s = lower_ascii(unquote(v));
    if (s == "1" || s == "yes" || s == "true" || s == "on") return 1;
    if (s == "0" || s == "no" || s == "false" || s == "off") return 0;
    return -1;
}

bool has_wildcard(const std::string& s) { return s.find_first_of("*?") != std::string::npos; }

// Whole-string match with * (any run) and ? (one byte); both strings already in lower case.
bool glob(const std::string& p, const std::string& s)
{
    size_t pi = 0, si = 0, star = std::string::npos, mark = 0;
    while (si < s.size()) {
        if (pi < p.size() && (p[pi] == '?' || p[pi] == s[si])) { ++pi; ++si; }
        else if (pi < p.size() && p[pi] == '*') { star = pi++; mark = si; }
        else if (star != std::string::npos) { pi = star + 1; si = ++mark; }
        else return false;
    }
    while (pi < p.size() && p[pi] == '*') ++pi;
    return pi == p.size();
}

bool any_value(const std::vector<std::string>& values, const std::string& field, bool exact)
{
    for (const auto& v : values)
        if (value_matches(v, field, exact)) return true;
    return false;
}

bool any_value(const std::vector<std::string>& values, const std::vector<std::string>& fields, bool exact)
{
    for (const auto& f : fields)
        if (any_value(values, f, exact)) return true;
    return false;
}

std::vector<std::string> artists_of(const Track& t)
{
    std::vector<std::string> a = t.artists;
    if (!t.artist.empty()) a.push_back(t.artist);
    return a;
}

std::string folder_form(std::string s)
{
    for (char& c : s)
        if (c == '\\') c = '/';
    s = lower_ascii(trim(s));
    while (!s.empty() && (s.front() == '/' || s.front() == ' ')) s.erase(s.begin());
    while (!s.empty() && (s.back() == '/' || s.back() == ' ')) s.pop_back();
    return s;
}

} // namespace

std::string lower_ascii(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}

std::string StationConfig::shown_name() const
{
    if (!name.empty()) return name;
    std::string n = file;
    if (n.size() > 4 && lower_ascii(n.substr(n.size() - 4)) == ".ini") n.resize(n.size() - 4);
    return n.empty() ? std::string("Custom") : n;
}

bool StationConfig::filters_songs() const
{
    return !title.empty() || !artist.empty() || !album.empty() || !genre.empty() || !not_title.empty() ||
           !not_artist.empty() || !not_album.empty() || !not_genre.empty();
}

StationConfig parse_station(const std::string& file_name, const std::string& text)
{
    StationConfig s;
    s.file = file_name;
    size_t start = 0;
    int line_no = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        ++line_no;
        if (line_no == 1 && line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
            (unsigned char)line[2] == 0xBF)
            line = line.substr(3);   // UTF-8 mark Notepad may put at the start
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
            if (end == text.size()) break;
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            s.problems.push_back("line " + std::to_string(line_no) + " has no '=': " + line);
            if (end == text.size()) break;
            continue;
        }
        std::string key = lower_ascii(trim(line.substr(0, eq)));
        for (char& c : key)
            if (c == ' ' || c == '-') c = '_';
        const std::string value = trim(line.substr(eq + 1));
        auto flag = [&](bool& dst) {
            const int b = yes_no(value);
            if (b >= 0) dst = b == 1;
            else if (!value.empty()) s.problems.push_back(key + " should be 1 or 0, not '" + value + "'");
        };
        if (key == "name") s.name = unquote(value);
        else if (key == "icon" || key == "logo") s.icon = unquote(value);
        else if (key == "enabled") flag(s.enabled);
        else if (key == "shuffle") {
            const int b = yes_no(value);
            const std::string v = lower_ascii(unquote(value));
            if (b >= 0) s.shuffle = b;
            else if (v.empty() || v == "default") s.shuffle = -1;
            else s.problems.push_back("shuffle should be 1, 0 or empty, not '" + value + "'");
        } else if (key == "order") {
            const std::string v = unquote(value);
            char* e = nullptr;
            const long n = strtol(v.c_str(), &e, 10);
            if (!v.empty() && e && *e == 0 && n > -100000 && n < 100000) s.order = (int)n;
            else if (!v.empty()) s.problems.push_back("order should be a whole number, not '" + value + "'");
        } else if (key == "local" || key == "music_folder") flag(s.local);
        else if (key == "jellyfin") flag(s.jellyfin);
        else if (key == "folder" || key == "folders") add_values(s.folders, value);
        else if (key == "jellyfin_playlist" || key == "jellyfin_playlists" || key == "playlist" || key == "playlists")
            add_values(s.jellyfin_playlists, value);
        else if (key == "library_source" || key == "jellyfin_library" || key == "jellyfin_libraries")
            add_values(s.jellyfin_libraries, value);
        else if (key == "title" || key == "titles" || key == "song") add_values(s.title, value);
        else if (key == "artist" || key == "artists") add_values(s.artist, value);
        else if (key == "album" || key == "albums") add_values(s.album, value);
        else if (key == "genre" || key == "genres") add_values(s.genre, value);
        else if (key == "exclude_title" || key == "exclude_titles" || key == "not_title") add_values(s.not_title, value);
        else if (key == "exclude_artist" || key == "exclude_artists" || key == "not_artist") add_values(s.not_artist, value);
        else if (key == "exclude_album" || key == "exclude_albums" || key == "not_album") add_values(s.not_album, value);
        else if (key == "exclude_genre" || key == "exclude_genres" || key == "not_genre") add_values(s.not_genre, value);
        else if (key == "dj") {
            std::string v = unquote(value);
            if (v.size() > 4 && lower_ascii(v.substr(v.size() - 4)) == ".ini") v.resize(v.size() - 4);   // dj = Bandit.ini
            if (v.find_first_of("\\/:") != std::string::npos) s.problems.push_back("dj should be the name of a file in the dj folder, not '" + value + "'");
            else s.dj = v;
        } else if (key == "dj_every") {
            const std::string v = unquote(value);
            char* e = nullptr;
            const long n = strtol(v.c_str(), &e, 10);
            if (!v.empty() && e && *e == 0 && n >= 1 && n <= 50) s.dj_every = (int)n;
            else if (!v.empty()) s.problems.push_back("dj_every should be a whole number from 1 to 50, not '" + value + "'");
        } else if (key == "match") {
            const std::string v = lower_ascii(unquote(value));
            if (v == "exact" || v == "whole") s.exact = true;
            else if (v == "contains" || v == "part" || v.empty()) s.exact = false;
            else s.problems.push_back("match should be contains or exact, not '" + value + "'");
        } else {
            s.problems.push_back("unknown key '" + trim(line.substr(0, eq)) + "'");
        }
        if (end == text.size()) break;
    }
    return s;
}

std::vector<StationConfig> wheel_stations(std::vector<StationConfig> all, std::vector<std::string>* left_out)
{
    std::vector<StationConfig> on;
    for (auto& s : all)
        if (s.enabled) on.push_back(std::move(s));
    std::stable_sort(on.begin(), on.end(), [](const StationConfig& a, const StationConfig& b) {
        if (a.order != b.order) return a.order < b.order;
        return lower_ascii(a.file) < lower_ascii(b.file);
    });
    if ((int)on.size() > kMaxWheelStations) {
        if (left_out)
            for (size_t i = kMaxWheelStations; i < on.size(); ++i) left_out->push_back(on[i].shown_name());
        on.resize(kMaxWheelStations);
    }
    return on;
}

std::vector<StationConfig> sorted_stations(std::vector<StationConfig> all)
{
    std::stable_sort(all.begin(), all.end(), [](const StationConfig& a, const StationConfig& b) {
        if (a.order != b.order) return a.order < b.order;
        return lower_ascii(a.file) < lower_ascii(b.file);
    });
    return all;
}

// ---- the in-game Stations menu ---------------------------------------------------------------------------------
namespace {

struct MenuKey {
    const char* menu;      // the menu's key
    const char* file;      // how a new line spells it
    const char* aliases;   // every spelling parse_station takes, ' ' between them
    bool list;             // ';'-separated values
};
constexpr MenuKey kMenuKeys[] = {
    {"st_name", "name", "name", false},
    {"st_icon", "icon", "icon logo", false},
    {"st_enabled", "enabled", "enabled", false},
    {"st_shuffle", "shuffle", "shuffle", false},
    {"st_order", "order", "order", false},
    {"st_local", "local", "local music_folder", false},
    {"st_jellyfin", "jellyfin", "jellyfin", false},
    {"st_folder", "folder", "folder folders", true},
    {"st_playlist", "jellyfin_playlist", "jellyfin_playlist jellyfin_playlists playlist playlists", true},
    {"st_libraries", "library_source", "library_source jellyfin_library jellyfin_libraries", true},
    {"st_title", "title", "title titles song", true},
    {"st_artist", "artist", "artist artists", true},
    {"st_album", "album", "album albums", true},
    {"st_genre", "genre", "genre genres", true},
    {"st_not_title", "exclude_title", "exclude_title exclude_titles not_title", true},
    {"st_not_artist", "exclude_artist", "exclude_artist exclude_artists not_artist", true},
    {"st_not_album", "exclude_album", "exclude_album exclude_albums not_album", true},
    {"st_not_genre", "exclude_genre", "exclude_genre exclude_genres not_genre", true},
    {"st_match", "match", "match", false},
    {"st_dj", "dj", "dj", false},
    {"st_dj_every", "dj_every", "dj_every", false},
};

const MenuKey* menu_key_of(const std::string& key)
{
    for (const auto& k : kMenuKeys)
        if (key == k.menu) return &k;
    return nullptr;
}

bool spelled(const MenuKey& k, const std::string& file_key)
{
    const std::string all = std::string(" ") + k.aliases + " ";
    return all.find(" " + file_key + " ") != std::string::npos;
}

std::string joined(const std::vector<std::string>& v)
{
    std::string out;
    for (const auto& x : v) {
        if (!out.empty()) out += "; ";
        out += x;
    }
    return out;
}

} // namespace

std::map<std::string, std::string> station_menu_values(const std::string& file_name, const std::string& text)
{
    const StationConfig s = parse_station(file_name, text);
    return {
        {"st_name", s.name},
        {"st_icon", s.icon},
        {"st_enabled", s.enabled ? "1" : "0"},
        {"st_shuffle", s.shuffle < 0 ? "default" : s.shuffle ? "1" : "0"},
        {"st_order", std::to_string(s.order)},
        {"st_local", s.local ? "1" : "0"},
        {"st_jellyfin", s.jellyfin ? "1" : "0"},
        {"st_folder", joined(s.folders)},
        {"st_playlist", joined(s.jellyfin_playlists)},
        {"st_libraries", joined(s.jellyfin_libraries)},
        {"st_title", joined(s.title)},
        {"st_artist", joined(s.artist)},
        {"st_album", joined(s.album)},
        {"st_genre", joined(s.genre)},
        {"st_not_title", joined(s.not_title)},
        {"st_not_artist", joined(s.not_artist)},
        {"st_not_album", joined(s.not_album)},
        {"st_not_genre", joined(s.not_genre)},
        {"st_match", s.exact ? "exact" : "contains"},
        {"st_dj", s.dj},
        {"st_dj_every", std::to_string(s.dj_every)},
    };
}

std::string station_menu_edit(const std::string& text, const std::string& menu_key, const std::string& value)
{
    const MenuKey* k = menu_key_of(menu_key);
    if (!k) return text;
    std::string v = trim(value);
    if (k->list) {
        std::vector<std::string> parts;
        add_values(parts, v);
        v = joined(parts);
    } else if (menu_key == "st_shuffle" && lower_ascii(v) == "default") {
        v.clear();
    }
    const std::string eol = text.find("\r\n") != std::string::npos || text.empty() ? "\r\n" : "\n";
    std::string out;
    bool done = false;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        const bool last = end == std::string::npos;
        if (last) end = text.size();
        const std::string raw = text.substr(start, end - start + (last ? 0 : 1));   // with its line ending
        start = end + 1;
        std::string body = raw;
        std::string bom;
        if (out.empty() && body.size() >= 3 && (unsigned char)body[0] == 0xEF && (unsigned char)body[1] == 0xBB &&
            (unsigned char)body[2] == 0xBF) {
            bom = body.substr(0, 3);
            body = body.substr(3);
        }
        const std::string line = trim(body);
        const size_t eq = line.find('=');
        bool ours = false;
        if (!line.empty() && line[0] != ';' && line[0] != '#' && line[0] != '[' && eq != std::string::npos) {
            std::string key = lower_ascii(trim(line.substr(0, eq)));
            for (char& c : key)
                if (c == ' ' || c == '-') c = '_';
            ours = spelled(*k, key);
        }
        if (!ours) { out += raw; continue; }
        if (done) continue;   // the key's other lines would add to the value
        done = true;
        const std::string ending = raw.size() >= 2 && raw.compare(raw.size() - 2, 2, "\r\n") == 0 ? "\r\n"
                                   : !raw.empty() && raw.back() == '\n'                            ? "\n"
                                                                                                   : "";
        out += bom + trim(line.substr(0, eq)) + " = " + v + ending;
    }
    if (!done) {
        if (!out.empty() && out.back() != '\n') out += eol;
        out += std::string(k->file) + " = " + v + eol;
    }
    return out;
}

std::string new_station_text(const std::string& name, int order)
{
    return "; A radio station on the wheel, made in the Stations menu. Custom.ini explains every key.\r\n"
           "name = " + trim(name) + "\r\n"
           "icon =\r\n"
           "enabled = 1\r\n"
           "shuffle =\r\n"
           "order = " + std::to_string(order) + "\r\n"
           "local = 1\r\n"
           "jellyfin = 1\r\n"
           "folder =\r\n"
           "jellyfin_playlist =\r\n"
           "library_source =\r\n"
           "title =\r\n"
           "artist =\r\n"
           "album =\r\n"
           "genre =\r\n"
           "exclude_title =\r\n"
           "exclude_artist =\r\n"
           "exclude_album =\r\n"
           "exclude_genre =\r\n"
           "match = contains\r\n"
           "dj =\r\n"
           "dj_every = 3\r\n";
}

bool value_matches(const std::string& value, const std::string& field, bool exact)
{
    const std::string v = lower_ascii(trim(value));
    if (v.empty()) return false;
    const std::string f = lower_ascii(field);
    if (has_wildcard(v)) return glob(v, f);
    return exact ? f == v : f.find(v) != std::string::npos;
}

bool folder_matches(const std::string& value, const std::string& folder)
{
    const std::string v = folder_form(value), f = folder_form(folder);
    if (v.empty()) return true;   // "folder = \" : the music folder and everything in it
    if (has_wildcard(v)) return glob(v, f);
    return f == v || (f.size() > v.size() && f.compare(0, v.size(), v) == 0 && f[v.size()] == '/');
}

bool song_matches(const StationConfig& s, const Track& t)
{
    const bool x = s.exact;
    if (!s.title.empty() && !any_value(s.title, t.title, x)) return false;
    if (!s.artist.empty() && !any_value(s.artist, artists_of(t), x)) return false;
    if (!s.album.empty() && !any_value(s.album, t.album, x)) return false;
    if (!s.genre.empty() && !any_value(s.genre, t.genres, x)) return false;
    if (!s.not_title.empty() && any_value(s.not_title, t.title, x)) return false;
    if (!s.not_artist.empty() && any_value(s.not_artist, artists_of(t), x)) return false;
    if (!s.not_album.empty() && any_value(s.not_album, t.album, x)) return false;
    if (!s.not_genre.empty() && any_value(s.not_genre, t.genres, x)) return false;
    return true;
}

std::vector<Track> station_tracks(const StationConfig& s, const std::vector<LibrarySong>& local,
                                  const std::vector<Track>* jellyfin_library,
                                  const std::map<std::string, std::vector<Track>>& jellyfin_playlists)
{
    std::vector<Track> out;
    std::unordered_set<std::string> seen;
    auto take = [&](const Track& t) {
        if (song_matches(s, t) && seen.insert(t.id).second) out.push_back(t);
    };
    if (s.local)
        for (const LibrarySong& song : local) {
            if (!s.folders.empty() &&
                std::none_of(s.folders.begin(), s.folders.end(), [&](const std::string& f) { return folder_matches(f, song.folder); }))
                continue;
            take(song.track);
        }
    if (s.jellyfin) {
        if (s.jellyfin_playlists.empty()) {
            if (jellyfin_library)
                for (const Track& t : *jellyfin_library) {
                    if (!s.jellyfin_libraries.empty() &&
                        std::none_of(s.jellyfin_libraries.begin(), s.jellyfin_libraries.end(),
                                     [&](const std::string& l) { return l == "*" || value_matches(l, t.library, true); }))
                        continue;
                    take(t);
                }
        } else {
            for (const std::string& p : s.jellyfin_playlists) {
                const auto it = jellyfin_playlists.find(lower_ascii(p));
                if (it != jellyfin_playlists.end())
                    for (const Track& t : it->second) take(t);
            }
        }
    }
    return out;
}

bool station_jellyfin_ready(const StationConfig& s, bool library_read,
                            const std::map<std::string, std::vector<Track>>& jellyfin_playlists)
{
    if (!s.jellyfin) return true;
    if (s.jellyfin_playlists.empty()) return library_read;
    for (const std::string& p : s.jellyfin_playlists)
        if (!jellyfin_playlists.count(lower_ascii(p))) return false;
    return true;
}

JellyfinWants jellyfin_wants(const std::vector<StationConfig>& stations)
{
    JellyfinWants w;
    std::unordered_set<std::string> named;
    for (const StationConfig& s : stations) {
        if (!s.jellyfin) continue;
        if (s.jellyfin_playlists.empty()) w.library = true;
        for (const std::string& p : s.jellyfin_playlists)
            if (named.insert(lower_ascii(p)).second) w.playlists.push_back(p);
    }
    return w;
}

std::vector<std::string> station_icon_candidates(const StationConfig& s, const std::string& stations_dir,
                                                 const std::string& radio_dir)
{
    std::vector<std::string> out;
    const auto picture = [](const std::string& path) {
        const std::string low = lower_ascii(path);
        for (const char* ext : kPictureExtensions) {
            const std::string e(ext);
            if (low.size() > e.size() && low.compare(low.size() - e.size(), e.size(), e) == 0) return true;
        }
        return false;
    };
    const auto add = [&](const std::string& path) {
        if (picture(path)) { out.push_back(path); return; }
        for (const char* ext : kPictureExtensions) out.push_back(path + ext);
        out.push_back(path);   // a picture without an extension: Windows reads it by its content
    };
    if (!s.icon.empty()) {
        std::string icon = s.icon;
        for (char& c : icon) if (c == '/') c = '\\';
        while (!icon.empty() && icon.back() == '\\') icon.pop_back();
        if (icon.empty()) return out;
        const bool absolute = (icon.size() > 1 && icon[1] == ':') || icon.rfind("\\\\", 0) == 0;
        if (absolute) {
            add(icon);
        } else {
            add(stations_dir + "\\" + icon);
            add(radio_dir + "\\" + icon);
        }
        return out;
    }
    const std::string stem = s.file.size() > 4 ? s.file.substr(0, s.file.size() - 4) : s.file;
    for (const char* ext : kPictureExtensions) out.push_back(stations_dir + "\\" + stem + ext);
    // Saved without an extension (some file managers and browsers do that): Windows reads it by its content.
    out.push_back(stations_dir + "\\" + stem);
    return out;
}

// ---- the files an empty stations folder starts with ---------------------------------------------------------
namespace {

#define STATION_HELP_SOURCES                                                                                      \
    "; Where its songs come from: the music folder (local = 1) and Jellyfin (jellyfin = 1, set up in jellyfin.ini).\r\n" \
    "; folder             only songs in these folders of the music folder, e.g. folder = Rock; Old\\Sixties\r\n"   \
    "; jellyfin_playlist  only songs in these Jellyfin playlists, by name (empty: the whole Jellyfin library)\r\n"   \
    "; library_source     only Jellyfin library songs from these Jellyfin libraries, by name (empty: all of the\r\n" \
    ";                    ones jellyfin.ini's library_source reads). Playlists are taken as they are.\r\n"

#define STATION_HELP_FILTERS                                                                                      \
    "; Which songs: leave a key empty to not filter on it. Several values are separated by ';' and any one of\r\n" \
    "; them is enough; with several keys, a song has to match each of them. The exclude_ keys then take songs\r\n" \
    "; off. Case doesn't matter, and a value matches anywhere in the field (\"rock\" matches \"Indie Rock\");\r\n"   \
    "; match = exact wants the whole field. * and ? are wildcards for the whole field (\"The *\": starts with\r\n" \
    "; \"The \"). Artist matches each of a song's artists (and a Jellyfin song's album artist).\r\n"

const char kCustomStation[] =
    "; Custom.ini  --  a radio station on the wheel. Every .ini file in this folder is one station (12 at most).\r\n"
    "; To make another one, choose New Station in Pause > Custom Radio Settings > Sources > Stations, where you can\r\n"
    "; change every station too. Or copy this file under another name ending in .ini. Then restart the game.\r\n"
    ";\r\n"
    "; name     its name on the radio wheel (empty: the file name)\r\n"
    "; icon     a picture for its logo on the wheel, in this folder (or a full path): PNG, JPG, BMP, GIF, TIFF or\r\n"
    ";          WebP, best square (empty: a picture named like this file, e.g. Custom.png; else the CUSTOM logo)\r\n"
    "; enabled  1 = on the wheel, 0 = not\r\n"
    "; shuffle  1 = songs in random order, 0 = in order, empty = the shuffle setting in radio.ini\r\n"
    "; order    its place on the wheel among these stations: lower first (the same number: by file name)\r\n"
    "name = Custom\r\n"
    "icon =\r\n"
    "enabled = 1\r\n"
    "shuffle =\r\n"
    "order = 0\r\n"
    "\r\n" STATION_HELP_SOURCES
    "local = 1\r\n"
    "jellyfin = 1\r\n"
    "folder =\r\n"
    "jellyfin_playlist =\r\n"
    "library_source =\r\n"
    "\r\n" STATION_HELP_FILTERS
    "title =\r\n"
    "artist =\r\n"
    "album =\r\n"
    "genre =\r\n"
    "exclude_title =\r\n"
    "exclude_artist =\r\n"
    "exclude_album =\r\n"
    "exclude_genre =\r\n"
    "match = contains\r\n"
    "\r\n"
    "; The DJ (preview): a voice that talks between songs. dj = the name of a file in the dj folder (dj = Bandit\r\n"
    "; for dj\\Bandit.ini; empty: no DJ). dj_every: it talks after the first song, then after every this many\r\n"
    "; songs. Its voice and what writes its words are set in dj.ini.\r\n"
    "dj =\r\n"
    "dj_every = 3\r\n";

const char kRockStation[] =
    "; An example station: songs whose genre has rock, metal or punk in it. Off (enabled = 0): set enabled = 1\r\n"
    "; and restart the game to put it on the wheel. Custom.ini explains every key.\r\n"
    "name = Rock Radio\r\n"
    "icon =\r\n"
    "enabled = 0\r\n"
    "order = 10\r\n"
    "local = 1\r\n"
    "jellyfin = 1\r\n"
    "genre = Rock; Metal; Punk; Grunge\r\n"
    "exclude_genre = Pop Rock\r\n";

const char kHolidayStation[] =
    "; An example station: songs with Christmas words in the title, or a holiday genre. Off (enabled = 0).\r\n"
    "; Several title values: any one of them is enough. Custom.ini explains every key.\r\n"
    "name = Holiday Hits\r\n"
    "icon =\r\n"
    "enabled = 0\r\n"
    "order = 20\r\n"
    "title = Christmas; Xmas; Jingle; Santa; Snow; Sleigh\r\n";

const char kArtistStation[] =
    "; An example station: two artists, from one folder of the music folder and from Jellyfin. Off (enabled = 0).\r\n"
    "; match = exact: the artist has to be exactly one of these (so \"Daft Punk\" doesn't also bring \"Daft Punk Tribute\").\r\n"
    "; folder only limits songs from the music folder; Jellyfin songs come from its whole library here.\r\n"
    "name = French Touch\r\n"
    "icon =\r\n"
    "enabled = 0\r\n"
    "order = 30\r\n"
    "folder = Electronic\r\n"
    "artist = Daft Punk; Justice\r\n"
    "match = exact\r\n";

const char kPlaylistStation[] =
    "; An example station: one Jellyfin playlist, in its own order. Off (enabled = 0).\r\n"
    "; local = 0: no songs from the music folder. Custom.ini explains every key.\r\n"
    "name = Road Trip\r\n"
    "icon =\r\n"
    "enabled = 0\r\n"
    "order = 40\r\n"
    "shuffle = 0\r\n"
    "local = 0\r\n"
    "jellyfin = 1\r\n"
    "jellyfin_playlist = Road Trip\r\n";

} // namespace

const StationFile kStarterStations[] = {
    {"Custom.ini", kCustomStation},
    {"Example - Rock Radio.ini", kRockStation},
    {"Example - Holiday Hits.ini", kHolidayStation},
    {"Example - French Touch.ini", kArtistStation},
    {"Example - Road Trip.ini", kPlaylistStation},
};
const int kStarterStationCount = (int)(sizeof(kStarterStations) / sizeof(kStarterStations[0]));

} // namespace fm
