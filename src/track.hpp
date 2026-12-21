// track.hpp  --  one song a station can play (no game code here).
//
// A station's songs are a list of these. A song is either a file on this PC (`file` set: local music) or a
// song on the Jellyfin server (`id` starts with "jellyfin-"; it is downloaded into the song cache as it comes
// up and then plays like a local file).
#pragma once

#include <string>
#include <vector>

namespace fm {

using LogFn = void (*)(const char* fmt, ...);

struct Track {
    std::string id;        // "jellyfin-..." for a server song; for a local song its path in UTF-8
    std::wstring file;     // local song: the file to play (empty for a server song)
    std::string title;
    std::string artist;    // as shown: the song's artists, ", " between them
    std::string album;
    std::vector<std::string> artists;   // each artist on its own (the song's, then its album artist's)
    std::vector<std::string> genres;
    std::string library;   // a Jellyfin song: the Jellyfin library it is in ("" = a local song, or not known)
    double duration = 0;   // seconds, 0 = unknown
};

} // namespace fm
