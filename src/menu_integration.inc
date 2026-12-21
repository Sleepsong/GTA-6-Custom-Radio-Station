// Game tick integration. All UI and persistence changes are serialized on the tick.
std::string key_label(int vk) {
    if (!vk)
        return "Off";
    if (auto name=fm::menu::key_name(vk); !name.empty()) return name;
    char s[10];
    std::snprintf(s, sizeof s, "0x%02X", vk);
    return s;
}
// The live levels change immediately. g_cfg retains the last saved values for
// the same optimistic file check used by Settings. Only the tick owns this queue.
static constexpr const char* outside_edit="Changed outside the menu. Close and reopen.";
struct VolumeSaves {
    struct Pending {
        uint64_t due=0;
        unsigned failures=0;
    } custom, builtin;
    int adjust(bool is_custom, int delta, uint64_t now){
        const int before=is_custom?g_engine.volume():g_game_vol;
        if(is_custom)g_engine.change_volume(delta);
        else g_game_vol=std::clamp(g_game_vol+delta,0,100);
        const int level=is_custom?g_engine.volume():g_game_vol;
        if(level!=before){
            auto& pending=is_custom?custom:builtin;
            pending={};
            if(level!=(is_custom?g_cfg.volume:g_cfg.game_radio_volume))pending.due=now+550;
            logf("custom-radio: %s volume %d",is_custom?"Custom":"built-in",level);
        }
        return level;
    }
    void flush(uint64_t now,bool force=false);
};
static VolumeSaves volume_saves;

// The file, live config and menu all use the same committed snapshot.
static void apply_live_option(const fm::menu::Field& f) {
    if (g_game_sound && (f.key=="world_genre" || f.key=="world_share")) {
        const char *genre=g_cfg.world_genre.c_str();
        if (f.key=="world_genre") {
            fm::wheel_set_world_genre(genre);
            fm::wheel_keep_genre(&logf);
        }
        fm::world_mix_set_policy(&logf,genre,g_cfg.world_share,g_cfg.wheel_mode);
    }
    if (f.key=="song_lines" && g_cfg.wheel_mode && g_cfg.custom_text && fm::text_hook_ready()) {
        const auto np=g_engine.now_playing();
        fm::text_hook_set_song(g_cfg.song_lines ? cut_text(np.title) : "",g_cfg.song_lines ? cut_text(np.artist) : "");
    }
    if (f.key=="level_songs" || f.key=="level_mode" || f.key=="level_target")
        fm::level_configure({g_cfg.level_songs,g_cfg.level_target,g_cfg.level_album});
    if (f.key == "wheel_text" || f.key == "song_max_chars")
        g_song_seq = ~0u;
    if (f.key == "volume") {
        volume_saves.custom={};
        g_engine.change_volume(g_cfg.volume - g_engine.volume());
    }
    if (f.key == "now_playing" && g_cfg.now_playing == 0) {
        g_np_card_ms = g_np_skip_ms = g_np_radio_ms = g_np_src_ms = 0;
    }
    if (f.key == "shuffle")
        g_engine.set_shuffle(g_cfg.shuffle);
    if (f.key == "repeat_count")
        g_engine.set_repeat_count(g_cfg.repeat_count);
    if (f.key == "radio_clock")
        g_engine.set_radio_clock(g_cfg.radio_clock);
    if (f.key == "game_radio_volume") {
        volume_saves.builtin={};
        g_game_vol = g_cfg.game_radio_volume;
    }
    if (f.key == "music_boost")
        fm::game_feed_set_boost_db(g_cfg.music_boost);
}
// The Jellyfin settings are kept in jellyfin.ini, beside the rest of what the player wrote there
// (comments, keys the menu doesn't show). They take effect at the next start.
static bool jellyfin_option(const fm::menu::Field& f) { return f.key=="jellyfin" || f.key.starts_with("jellyfin_"); }
static std::wstring jellyfin_ini() { return g_dir + L"\\jellyfin.ini"; }
static std::map<std::string,std::string> jellyfin_options() {
    std::string text;
    if (!fm::menu::read_file(jellyfin_ini(),text)) text=fm::kDefaultJellyfinIni;
    return fm::jellyfin_menu_values(text);
}
struct JellyfinSave {
    std::string text, next;
    // Checks the edits against the file as it is now, and works out the file after them.
    std::string prepare(const std::vector<fm::menu::SettingEdit>& edits) {
        if (edits.empty()) return {};
        write_text_if_missing(jellyfin_ini(), fm::kDefaultJellyfinIni);
        if (!fm::menu::read_file(jellyfin_ini(),text)) return "Could not load jellyfin.ini.";
        const auto current=fm::jellyfin_menu_values(text);
        next=text;
        for (const auto& edit:edits) {
            const auto& f=*edit.field;
            if (!fm::menu::valid(f,edit.after)) return "Invalid setting.";
            const auto it=current.find(f.key);
            if ((it==current.end()?f.def:it->second)!=edit.before) return outside_edit;
            next=fm::jellyfin_menu_edit(next,f.key,edit.after);
        }
        return {};
    }
    std::string commit() {
        std::string err;
        if (next==text || fm::menu::replace_file(jellyfin_ini(),text,next,err)) return {};
        return err;
    }
};
// Settings > Music sources > Stations. Each station's settings (st_*) are kept in its own file in the
// stations folder, beside whatever else the player wrote there. They take effect at the next start.
static std::wstring stations_dir() { return g_dir + L"\\stations"; }
static std::string g_menu_station;   // the station file the menu has open, e.g. "Rock.ini" (UTF-8)
// A file name the menu hands back: one .ini file in the stations folder, never a path.
static bool station_file_name(const std::string& name) {
    return name.size() > 4 && name.find_first_of("\\/:*?\"<>|") == name.npos && name.front() != '.' &&
           fm::lower_ascii(name).ends_with(".ini");
}
static std::vector<fm::StationConfig> menu_station_files() {
    std::vector<fm::StationConfig> all;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((stations_dir() + L"\\*.ini").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return all;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const auto name = narrow(fd.cFileName);
        std::string text;
        if (!station_file_name(name) || !read_text(stations_dir() + L"\\" + fd.cFileName, text)) continue;
        all.push_back(fm::parse_station(name, text));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return fm::sorted_stations(std::move(all));
}
struct StationSave {
    std::wstring path;
    std::string text, next;
    // Checks the edits against the station's file as it is now, and works out the file after them.
    std::string prepare(const std::vector<fm::menu::SettingEdit>& edits) {
        if (edits.empty()) return {};
        if (!station_file_name(g_menu_station)) return "Open a station first.";
        path = stations_dir() + L"\\" + widen(g_menu_station);
        if (!fm::menu::read_file(path, text)) return "Could not read this station's file. It may have been moved.";
        const auto current = fm::station_menu_values(g_menu_station, text);
        next = text;
        for (const auto& edit : edits) {
            const auto& f = *edit.field;
            if (!fm::menu::valid(f, edit.after)) return "Invalid setting.";
            const auto it = current.find(f.key);
            if ((it == current.end() ? f.def : it->second) != edit.before) return outside_edit;
            next = fm::station_menu_edit(next, f.key, edit.after);
        }
        return {};
    }
    std::string commit() {
        std::string err;
        if (next == text || fm::menu::replace_file(path, text, next, err)) return {};
        return err;
    }
};
static std::string save_radio_ini(const std::vector<fm::menu::SettingEdit>& edits);
static std::string save_options(const std::vector<fm::menu::SettingEdit>& all) {
    std::vector<fm::menu::SettingEdit> edits, jellyfin, station;
    for (const auto& edit:all)
        (fm::menu::station_setting(*edit.field) ? station : jellyfin_option(*edit.field) ? jellyfin : edits).push_back(edit);
    JellyfinSave js;
    StationSave ss;
    if (auto failure=js.prepare(jellyfin); !failure.empty()) return failure;
    if (auto failure=ss.prepare(station); !failure.empty()) return failure;
    if (auto failure=save_radio_ini(edits); !failure.empty()) return failure;
    if (auto failure=js.commit(); !failure.empty()) return failure;
    return ss.commit();
}
static std::string save_radio_ini(const std::vector<fm::menu::SettingEdit>& edits) {
    if (edits.empty()) return {};
    const auto path = g_dir + L"\\radio.ini";
    std::string text, err;
    if (!fm::menu::read_file(path,text)) return "Could not load your radio settings.";
    const auto current = fm::menu::values(text);
    // The preset after this save: a batch that also sets Controls preset uses its new value.
    auto preset_value=current.count("controls_preset")?current.at("controls_preset"):std::string{};
    for(const auto& edit:edits) if(edit.field->key=="controls_preset") preset_value=edit.after;
    const auto* preset=fm::menu::controls_preset(preset_value);
    auto next=text;
    for(const auto& edit:edits){
        const auto& f=*edit.field;
        if(f.tier==fm::menu::Tier::ini) return "This setting is managed in radio.ini.";
        if(preset && fm::menu::preset_binding(f.key))
            return "Controls come from the "+preset->name+" preset. Set Controls preset to Custom to change them.";
        if(!fm::menu::valid(f,edit.after)) return "Invalid setting.";
        const auto it=current.find(f.key);
        const auto& actual=it==current.end()?f.def:it->second;
        if(actual!=edit.before){
            // The volume queue holds integers, while an INI may spell 90 as 090.
            // Still reject malformed tokens and genuine concurrent changes.
            if((f.key!="volume" && f.key!="game_radio_volume") ||
               !fm::menu::valid(f,actual) || !fm::menu::valid(f,edit.before) ||
               std::atoi(actual.c_str())!=std::atoi(edit.before.c_str()))return outside_edit;
        }
        next=fm::menu::edited(next,f.key,edit.after);
    }
    const Config c=parse_config(next);
    if(!fm::menu::replace_file(path,text,next,err))return err;
    // Do not activate unrelated startup-only or externally edited fields.
    for(const auto& edit:edits){
        if(edit.field->restart)continue;
        const auto& f=*edit.field;
#define LIVE(name, member) if(f.key==name) g_cfg.member=c.member;
#include "menu_live.inc"
#undef LIVE
    }
    for(const auto& edit:edits) if(!edit.field->restart)apply_live_option(*edit.field);
    return {};
}
std::string save_option(const fm::menu::Field &f, const std::string &expected, const std::string &value) {
    return save_options({{&f,expected,value}});
}
std::string clipboard_text() {
    if (!OpenClipboard(nullptr)) return {};
    std::string out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t *data = static_cast<const wchar_t *>(GlobalLock(h))) {
            const auto len = (std::min)(GlobalSize(h) / sizeof(*data), size_t{32768});
            const wchar_t *end = std::find(data, data + len, L'\0');
            if (end != data + len) out = narrow(std::wstring(data, end));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

// Coalesce holds, including the wheel's first 450 ms repeat delay. Before
// Settings reads its snapshot and on clean shutdown, drain both fields now.
void VolumeSaves::flush(uint64_t now,bool force){
    auto persist=[&](Pending& pending,const char* key,int saved,int live){
        if(!pending.due || (!force && now<pending.due))return;
        if(saved==live){pending={};return;}
        const auto err=save_option(*fm::menu::field(key),std::to_string(saved),std::to_string(live));
        if(err.empty())return; // save_option also clears a superseded queued edit.
        logf("custom-radio: %s not saved: %s",key,err.c_str());
        // Never keep trying over an external change, or while Settings owns the file.
        if(!force && err!=outside_edit && ++pending.failures<=2)
            pending.due=now+1500;
        else pending={};
    };
    persist(custom,"volume",g_cfg.volume,g_engine.volume());
    persist(builtin,"game_radio_volume",g_cfg.game_radio_volume,g_game_vol);
}

#include "menu_local_files.inc"
void setup_radio_menu() {
    auto &a = g_menu.act;
    a.load = [](auto &m) {
        volume_saves.flush(GetTickCount64(),true);
        std::string t;
        if (!fm::menu::read_file(g_dir + L"\\radio.ini", t))
            return false;
        m = fm::menu::values(t);
        // Show the bindings in effect, not lines a preset overrides.
        fm::menu::apply_controls_preset(m);
        for (auto& [key, value] : jellyfin_options()) m[key] = value;
        return true;
    };
    a.save = save_option;
    a.save_batch = save_options;
    a.audio = [] {
        using fm::menu::AudioPath;
        if (g_game_sound) return AudioPath::game;
        if (g_game_sound_tries > 0) return AudioPath::starting;
        return g_cfg.wheel_mode && g_cfg.game_sound ? AudioPath::fallback : AudioPath::compatibility;
    };
    a.xbox_prompts=xbox_names;
    a.pad_label=[](const std::string &value,int xbox){
        return xbox<0 ? pad_name(parse_pad(value)) : pad_name(parse_pad(value),xbox==1);
    };
    a.paste = clipboard_text;
    a.jellyfin_status = [] { return g_jellyfin_on ? fm::jellyfin_status() : std::string(); };
    a.local_files=[] {return menu_local_files(g_dir);};
    a.prepare_local_move=[](const std::string &path) {return prepare_local_move(g_dir,path);};
    a.folder = []() -> std::string {
        auto folder = g_dir + L"\\music";
        DWORD attr = GetFileAttributesW(folder.c_str());
        if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
            return "Music folder not found.";
        auto result = ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return (INT_PTR)result > 32 ? "Opened your music folder." : "Could not open the music folder.";
    };
    a.stations = [] {
        std::vector<fm::menu::StationEntry> out;
        for (const auto& st : menu_station_files()) out.push_back({st.file, st.shown_name(), st.enabled});
        return out;
    };
    a.station_load = [](const std::string& file, auto& m) {
        std::string text;
        if (!station_file_name(file) || !fm::menu::read_file(stations_dir() + L"\\" + widen(file), text)) return false;
        m = fm::station_menu_values(file, text);
        g_menu_station = file;
        // The picture it shows, found as at startup; shown from the radio folder when it's in there.
        auto& icon = m["@icon"];
        const auto radio = narrow(g_dir);
        for (const auto& c : fm::station_icon_candidates(fm::parse_station(file, text), narrow(stations_dir()), radio)) {
            const DWORD attr = GetFileAttributesW(widen(c).c_str());
            if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) continue;
            icon = c.size() > radio.size() + 1 && fm::lower_ascii(c.substr(0, radio.size() + 1)) == fm::lower_ascii(radio + "\\")
                       ? c.substr(radio.size() + 1) : c;
            break;
        }
        return true;
    };
    a.station_new = [](std::string& file) -> std::string {
        CreateDirectoryW(stations_dir().c_str(), nullptr);
        const auto all = menu_station_files();
        int order = 0;
        for (size_t i = 0; i < all.size(); ++i) order = i ? (std::max)(order, all[i].order) : all[i].order;
        if (!all.empty()) order = order > 99989 ? 99999 : order + 10;   // after the others on the wheel
        for (int n = 1; n < 1000; ++n) {
            const auto name = n == 1 ? std::string("New Station") : "New Station " + std::to_string(n);
            const auto path = stations_dir() + L"\\" + widen(name + ".ini");
            // CREATE_NEW: never over a file that is there, a station that's off included.
            HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h == INVALID_HANDLE_VALUE) {
                const auto e = GetLastError();
                if (e == ERROR_FILE_EXISTS || e == ERROR_ALREADY_EXISTS) continue;
                return "Could not make a station file in the stations folder.";
            }
            const auto text = fm::new_station_text(name, order);
            DWORD wrote = 0;
            const bool ok = WriteFile(h, text.data(), DWORD(text.size()), &wrote, nullptr) && wrote == text.size();
            CloseHandle(h);
            if (!ok) {
                DeleteFileW(path.c_str());
                return "Could not write the new station's file.";
            }
            file = name + ".ini";
            logf("custom-radio: the Stations menu made stations\\%s", file.c_str());
            return {};
        }
        return "There are too many new stations. Rename some first.";
    };
    a.station_remove = [](const std::string& file) -> std::string {
        if (!station_file_name(file)) return "Could not move this station's file.";
        const auto removed = stations_dir() + L"\\removed";
        CreateDirectoryW(removed.c_str(), nullptr);
        const auto from = stations_dir() + L"\\" + widen(file);
        const auto stem = file.substr(0, file.size() - 4);
        for (int n = 1; n < 1000; ++n) {
            const auto name = n == 1 ? file : stem + " (" + std::to_string(n) + ").ini";
            // Never over a station removed before: the next free name.
            if (MoveFileExW(from.c_str(), (removed + L"\\" + widen(name)).c_str(), 0)) {
                if (g_menu_station == file) g_menu_station.clear();
                logf("custom-radio: the Stations menu moved stations\\%s to stations\\removed\\%s", file.c_str(), name.c_str());
                return {};
            }
            const auto e = GetLastError();
            if (e == ERROR_FILE_NOT_FOUND) return "This station's file is gone already.";
            if (e != ERROR_ALREADY_EXISTS && e != ERROR_FILE_EXISTS) return "Could not move this station's file.";
        }
        return "Could not move this station's file.";
    };
    a.stations_folder = []() -> std::string {
        CreateDirectoryW(stations_dir().c_str(), nullptr);
        auto result = ShellExecuteW(nullptr, L"open", stations_dir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return (INT_PTR)result > 32 ? "Opened the stations folder." : "Could not open the stations folder.";
    };
}
#include "menu_native_input.inc"
