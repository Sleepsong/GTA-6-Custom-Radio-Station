// dj_service.hpp  --  The DJ (preview) at work: a thread that writes and speaks what the DJ says while a song
// plays, so it is ready when the song ends. See dj.hpp for the settings, lines and requests.
#pragma once

#include "dj.hpp"
#include "radio_engine.hpp"

#include <string>
#include <vector>

namespace fm {

// One engine station's DJ.
struct DjStation {
    bool on = false;          // this station has a DJ
    dj::Persona persona;
    int every = 3;            // it talks after the first song, then after every this many songs
    std::string name;         // the station's name, as on the wheel
};

// Starts the DJ thread. clips: the folder its sound files go to (cache\dj). One entry per engine station.
void dj_start(LogFn log, const dj::Config& config, const std::wstring& clips, std::vector<DjStation> stations);
void dj_stop();
// The engine's hooks into it (RadioEngine::set_dj). They never wait for the network.
DjHooks dj_hooks();

} // namespace fm
