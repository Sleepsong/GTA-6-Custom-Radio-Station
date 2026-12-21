// library.hpp  --  the songs of the music folder with their tags, for the stations (no game code).
//
// Stations pick songs by title, artist, album and genre, so every song's tags are needed before the stations can
// be filled. Reading them means opening every file; the tags are kept in a cache file (cache\tags.txt) so the next
// game session reads only the songs that are new or were changed (another size or time).
#pragma once
#include "stations.hpp"
#include "tags.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace fm {

class TagCache {
public:
    // Reads the cache file (nothing happens when it's missing or isn't one).
    void load(const std::filesystem::path& file);
    // Writes it, when something was read or a song has gone since; songs not asked for since load() are left out.
    bool save(const std::filesystem::path& file);
    // A song's tags: from the cache when its size and time are unchanged, otherwise read from the file now.
    TrackTags get(const std::filesystem::path& song);
    size_t files_read() const { return read_; }   // songs get() had to open
    size_t size() const { return entries_.size(); }

private:
    struct Entry {
        uint64_t size = 0;
        int64_t time = 0;
        TrackTags tags;
        bool used = false;   // asked for since load()
    };
    std::map<std::string, Entry> entries_;   // by the song's path (UTF-8)
    bool changed_ = false;
    size_t read_ = 0;
};

// The music folder's songs as the stations see them. files: what the scan found (inside music_dir, or elsewhere
// through a shortcut). A song's folder is its folder relative to music_dir with '/' between folders ("" for
// music_dir itself); a song outside music_dir has the name of the folder it is in. Untagged songs get the file
// name (without its extension) as their title. Stops early, with what it has, when quit is set.
std::vector<LibrarySong> library_songs(const std::filesystem::path& music_dir,
                                       const std::vector<std::filesystem::path>& files, TagCache& cache,
                                       const std::atomic<bool>* quit = nullptr);

// UTF-8 text of a path (std::filesystem::path::u8string, as a std::string).
std::string path_utf8(const std::filesystem::path& p);

} // namespace fm
