// tags.hpp  --  read song title / artist / album / genre from music file tags (no game code, no Windows code).
//
// Supported: MP3 (ID3v2.2/2.3/2.4, ID3v1), FLAC (Vorbis comment block), OGG Vorbis (comment
// header), WAV (RIFF LIST/INFO and an embedded "id3 " chunk), MP4 / M4A (iTunes-style ilst tags).
// Text comes back as UTF-8.
// Also reads ReplayGain values from the same tags.
#pragma once

#include <cstdio>
#include <limits>
#include <string>
#include <vector>

namespace fm {

struct TrackTags {
    std::string title;
    std::string artist;                 // as shown: several artists joined with ", "
    std::string album;
    std::vector<std::string> genres;    // each genre on its own ("Rock; Pop" and ID3v1 numbers are split and named)
    // ReplayGain: dB to apply so the song (or its album) sits at the ReplayGain reference, -18 LUFS.
    // NaN when the file has no such tag. Read from REPLAYGAIN_TRACK_GAIN / REPLAYGAIN_ALBUM_GAIN
    // (ID3 TXXX frames, Vorbis comments) and R128_TRACK_GAIN / R128_ALBUM_GAIN (Opus, relative to -23 LUFS).
    float rg_track = std::numeric_limits<float>::quiet_NaN();
    float rg_album = std::numeric_limits<float>::quiet_NaN();
};

// Reads tags from an open file (any position; the file position is changed). Returns true if a
// title, an artist, an album or a genre was found. Never throws; a damaged or truncated tag just yields nothing.
bool read_tags(FILE* f, TrackTags& out);

// "Artist - Title", "Title", or fallback (usually the file name) when the tags are empty.
std::string format_track(const TrackTags& t, const std::string& fallback);

// One genre field as it was written ("Rock", "(17)", "17", "(17)Rock", "Rock; Pop/Funk") as separate names.
// Numbers are ID3v1 genre numbers. Adds to out, skipping ones it already has (case is ignored).
void split_genres(const std::string& field, std::vector<std::string>& out);

} // namespace fm
