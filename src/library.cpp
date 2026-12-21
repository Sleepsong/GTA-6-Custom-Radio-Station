// library.cpp  --  see library.hpp.
#include "library.hpp"

#include <cstdio>
#include <fstream>
#include <limits>
#include <system_error>

namespace fm {
namespace fs = std::filesystem;

namespace {

constexpr const char* kCacheHead = "gta6-custom-radio tags 1";

// Tabs and line breaks would break the cache file's lines: they become spaces.
std::string clean(std::string s)
{
    for (char& c : s)
        if (c == '\t' || c == '\r' || c == '\n') c = ' ';
    return s;
}

std::vector<std::string> split(const std::string& line, char sep)
{
    std::vector<std::string> out;
    size_t at = 0;
    for (;;) {
        const size_t next = line.find(sep, at);
        out.push_back(line.substr(at, next == std::string::npos ? std::string::npos : next - at));
        if (next == std::string::npos) break;
        at = next + 1;
    }
    return out;
}

bool file_stamp(const fs::path& p, uint64_t& size, int64_t& time)
{
    std::error_code ec;
    size = (uint64_t)fs::file_size(p, ec);
    if (ec) return false;
    const auto t = fs::last_write_time(p, ec);
    if (ec) return false;
    time = (int64_t)t.time_since_epoch().count();
    return true;
}

FILE* open_read(const fs::path& p)
{
#ifdef _WIN32
    return _wfopen(p.c_str(), L"rb");
#else
    return fopen(p.c_str(), "rb");
#endif
}

} // namespace

std::string path_utf8(const fs::path& p)
{
    const std::u8string u = p.u8string();
    return std::string(u.begin(), u.end());
}

void TagCache::load(const fs::path& file)
{
    entries_.clear();
    changed_ = false;
    read_ = 0;
    std::ifstream in(file, std::ios::binary);
    std::string line;
    if (!in || !std::getline(in, line) || line.rfind(kCacheHead, 0) != 0) return;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto f = split(line, '\t');
        if (f.size() < 7 || f[0].empty()) continue;
        Entry e;
        e.size = std::strtoull(f[1].c_str(), nullptr, 10);
        e.time = std::strtoll(f[2].c_str(), nullptr, 10);
        e.tags.title = f[3];
        e.tags.artist = f[4];
        e.tags.album = f[5];
        if (!f[6].empty()) e.tags.genres = split(f[6], ';');
        entries_[f[0]] = std::move(e);
    }
}

bool TagCache::save(const fs::path& file)
{
    for (const auto& [path, e] : entries_)
        if (!e.used) changed_ = true;   // a song that has gone: drop it
    if (!changed_) return true;
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    fs::path tmp = file;
    tmp += ".new";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << kCacheHead << "\n";
        for (const auto& [path, e] : entries_) {
            if (!e.used) continue;
            std::string genres;
            for (const std::string& g : e.tags.genres) genres += (genres.empty() ? "" : ";") + clean(g);
            out << path << '\t' << e.size << '\t' << e.time << '\t' << clean(e.tags.title) << '\t'
                << clean(e.tags.artist) << '\t' << clean(e.tags.album) << '\t' << genres << "\n";
        }
        if (!out) return false;
    }
    fs::rename(tmp, file, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    for (auto it = entries_.begin(); it != entries_.end();)
        it = it->second.used ? std::next(it) : entries_.erase(it);
    changed_ = false;
    return true;
}

TrackTags TagCache::get(const fs::path& song)
{
    const std::string key = clean(path_utf8(song));
    uint64_t size = 0;
    int64_t time = 0;
    const bool stamped = file_stamp(song, size, time);
    auto it = entries_.find(key);
    if (it != entries_.end() && stamped && it->second.size == size && it->second.time == time) {
        it->second.used = true;
        return it->second.tags;
    }
    Entry e;
    e.size = size;
    e.time = time;
    e.used = true;
    if (FILE* f = open_read(song)) {
        read_tags(f, e.tags);
        fclose(f);
    }
    ++read_;
    e.tags.rg_track = e.tags.rg_album = std::numeric_limits<float>::quiet_NaN();   // not kept: level.cpp reads those
    if (stamped) {
        entries_[key] = e;
        changed_ = true;
    }
    return e.tags;
}

std::vector<LibrarySong> library_songs(const fs::path& music_dir, const std::vector<fs::path>& files, TagCache& cache,
                                       const std::atomic<bool>* quit)
{
    std::vector<LibrarySong> out;
    out.reserve(files.size());
    const fs::path base = music_dir.lexically_normal();
    for (const fs::path& file : files) {
        if (quit && quit->load()) break;
        const TrackTags tags = cache.get(file);
        LibrarySong s;
        s.track.id = path_utf8(file);
        s.track.file = file.wstring();
        s.track.title = tags.title.empty() ? path_utf8(file.stem()) : tags.title;
        s.track.artist = tags.artist;
        s.track.album = tags.album;
        s.track.genres = tags.genres;
        // "A, B" (several artists, as tags.cpp joins them): each one can be picked on its own too.
        if (tags.artist.find(", ") != std::string::npos)
            for (std::string& a : split(tags.artist, ','))
                if (const size_t b = a.find_first_not_of(' '); b != std::string::npos) s.track.artists.push_back(a.substr(b));
        const fs::path folder = file.parent_path().lexically_normal();
        const fs::path rel = folder.lexically_relative(base);
        const std::string r = path_utf8(rel);
        if (!rel.empty() && r != ".." && r.rfind("../", 0) != 0 && r.rfind("..\\", 0) != 0) {
            const std::u8string g = rel.generic_u8string();
            s.folder = r == "." ? std::string() : std::string(g.begin(), g.end());
        } else {
            s.folder = path_utf8(folder.filename());
        }
        out.push_back(std::move(s));
    }
    return out;
}

} // namespace fm
