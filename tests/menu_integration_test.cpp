// Runs the actual game-tick menu actions against disposable settings. No VISE host or game memory is used.
#include "../src/plugin.cpp"
// These old surface models remain test-only; there is no desktop entry in the plugin.
#undef small // RPC macro conflicts with menu::Face::small.
#include "../src/menu_surface_host.hpp"
#include "../src/menu_desktop.inc"
#include "../src/menu_capture.inc"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
#define REQUIRE(expr)                                                                                                  \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            std::cerr << "FAIL " << __LINE__ << " " << #expr << std::endl;                                             \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)
static void put(const fs::path &p, const std::string &s) {
    std::ofstream f(p, std::ios::binary);
    f << s;
}
static std::string get(const fs::path &p) {
    std::string s;
    fm::menu::read_file(p, s);
    return s;
}
#include "menu_capture_checks.inc"
#include "menu_desktop_checks.inc"
#include "menu_local_files_checks.inc"
#include "menu_level_live_checks.inc"
#include "menu_jellyfin_live_checks.inc"
#include "menu_focus_live_checks.inc"
#include "menu_pause_checks.inc"
#include "menu_native_checks.inc"
#include "menu_native_station_checks.inc"
#include "menu_station_live_checks.inc"
static int check_volume_saves(const fs::path& root) {
    // The second '=' is the binding itself, not an empty value or a second delimiter.
    const auto defaults = parse_config(kDefaultIni);
    REQUIRE(defaults.key_vol_down == VK_OEM_MINUS && defaults.key_vol_up == VK_OEM_PLUS);
    REQUIRE(Config{}.key_vol_down == VK_OEM_MINUS && Config{}.key_vol_up == VK_OEM_PLUS);
    const std::string legacy = "key_vol_up=]\r\nkey_vol_down=[\r\n";
    const auto oldKeys = parse_config(legacy);
    REQUIRE(oldKeys.key_vol_up == VK_OEM_6 && oldKeys.key_vol_down == VK_OEM_4);
    const auto rebound = fm::menu::edited(fm::menu::edited(legacy, "key_vol_down", "-"), "key_vol_up", "=");
    REQUIRE(rebound == "key_vol_up==\r\nkey_vol_down=-\r\n");
    const auto keys = fm::menu::values(rebound);
    REQUIRE(keys.at("key_vol_up") == "=" && keys.at("key_vol_down") == "-");
    REQUIRE(parse_config(rebound).key_vol_up == VK_OEM_PLUS && parse_config(rebound).key_vol_down == VK_OEM_MINUS);
    std::cout << "PASS volume keys: down=- up==; defaults, INI round trip and legacy overrides.\n";
    REQUIRE(!fs::exists(root));
    fs::create_directories(root);
    {
        const auto file=root/L"bindings.ini";
        const auto second=root/L"controls.ini";
        const auto native=root/L"truekeys.ini";
        WheelBindings mapping;
        mapping.paths={{file.wstring()},{second.wstring()},{native.wstring(),true}};
        put(second,"dpad_left=F9\n");
        mapping.update(10);
        REQUIRE(mapping.keys.arrows==std::vector<int>{VK_F9});
        put(file,"\xef\xbb\xbf" "DpadLeft=Mouse4\n");
        mapping.update(500);
        REQUIRE(mapping.keys.arrows==std::vector<int>{VK_F9});
        mapping.update(1100);
        REQUIRE(mapping.keys.arrows==std::vector<int>{VK_XBUTTON1});
        put(file,"DpadLeft=\n");
        mapping.update(2200);
        REQUIRE(mapping.keys.arrows.empty());
        put(native,"[vehicle]\nR=toggle:key:F15 toggle:layer:radio\n");
        mapping.update(3300);
        REQUIRE(mapping.keys.toggles==std::vector<int>{'R'});
        REQUIRE(get(file)=="DpadLeft=\n");
        std::cout<<"PASS live controls: priority, refresh throttle, BOM, unbind, TrueKeys override and read-only input.\n";
    }
    g_dir=root.wstring();
    const auto path=root/L"radio.ini";
    const std::string original="; Keep me\r\nvolume=90\r\ngame_radio_volume=100\r\nstation_name=Untouched\r\ncustom_logo=test.png\r\n";
    put(path,original);
    g_cfg=load_config(path.wstring());
    g_game_vol=g_cfg.game_radio_volume;
    g_engine.change_volume(g_cfg.volume-g_engine.volume());
    setup_radio_menu();
    REQUIRE(volume_saves.adjust(true,-5,100)==85);
    REQUIRE(volume_saves.adjust(true,-5,550)==80);
    REQUIRE(volume_saves.adjust(false,-7,600)==93);
    volume_saves.flush(1099);
    REQUIRE(get(path)==original && g_cfg.volume==90);
    volume_saves.flush(1100);
    auto saved=fm::menu::edited(original,"volume","80");
    REQUIRE(get(path)==saved && g_cfg.volume==80 && g_game_vol==93);
    volume_saves.flush(1150);
    saved=fm::menu::edited(saved,"game_radio_volume","93");
    REQUIRE(get(path)==saved && !volume_saves.custom.due && !volume_saves.builtin.due);
    const auto after_restart=load_config(path.wstring());
    REQUIRE(after_restart.volume==80 && after_restart.game_radio_volume==93);
    REQUIRE(volume_saves.adjust(true,5,1200)==85 && volume_saves.adjust(true,-5,1210)==80);
    REQUIRE(!volume_saves.custom.due && get(path)==saved);
    // Opening Settings before the timeout must show the just-adjusted values.
    REQUIRE(volume_saves.adjust(true,5,1220)==85 && volume_saves.adjust(false,20,1221)==100);
    std::map<std::string,std::string> snapshot;
    REQUIRE(g_menu.act.load(snapshot));
    REQUIRE(snapshot.at("volume")=="85" && snapshot.at("game_radio_volume")=="100");
    REQUIRE(volume_saves.adjust(false,10,1400)==100 && !volume_saves.builtin.due);
    // A menu change, external change, or concurrent write may supersede a shortcut.
    REQUIRE(volume_saves.adjust(true,5,1500)==90);
    REQUIRE(save_option(*fm::menu::field("volume"),"85","71").empty());
    REQUIRE(!volume_saves.custom.due && g_engine.volume()==71);
    REQUIRE(volume_saves.adjust(true,5,1600)==76);
    REQUIRE(volume_saves.adjust(false,-5,1600)==95);
    const auto manual=fm::menu::edited(get(path),"volume","32");
    put(path,manual);
    volume_saves.flush(1650,true);
    REQUIRE(get(path)==fm::menu::edited(manual,"game_radio_volume","95"));
    REQUIRE(!volume_saves.custom.due && !volume_saves.builtin.due);
    // A transient sharing failure must not change the file or lose the adjustment.
    REQUIRE(volume_saves.adjust(false,-5,1700)==90);
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    REQUIRE(h!=INVALID_HANDLE_VALUE);
    volume_saves.flush(2300);
    CloseHandle(h);
    REQUIRE(volume_saves.builtin.due>2300 && g_cfg.game_radio_volume==95);
    volume_saves.flush(4000);
    REQUIRE(!volume_saves.builtin.due && g_cfg.game_radio_volume==90);
    REQUIRE(get(path)==fm::menu::edited(manual,"game_radio_volume","90"));
    const std::string bom="\xef\xbb\xbf";
    put(path,bom+"volume=090 ; existing\r\ngame_radio_volume=090\r\n");
    g_cfg=load_config(path.wstring());
    g_engine.change_volume(90-g_engine.volume());
    g_game_vol=90;
    REQUIRE(volume_saves.adjust(true,-5,5000)==85 && volume_saves.adjust(false,-10,5000)==80);
    volume_saves.flush(6000);
    REQUIRE(get(path)==bom+"volume=85 ; existing\r\ngame_radio_volume=80\r\n");
    REQUIRE(g_cfg.volume==85 && g_engine.volume()==85 && g_game_vol==80);
    REQUIRE(load_config(path.wstring()).volume==85);
    put(path,bom+"volume=85oops\r\n");
    REQUIRE(!save_option(*fm::menu::field("volume"),"85","80").empty());
    REQUIRE(get(path)==bom+"volume=85oops\r\n");
    std::cout<<"PASS volume persistence: hold debounce, independent groups, restart readback, menu flush, manual override, conflict protection, retry and shutdown flush.\n";
    return 0;
}
static int check_default_logo(const fs::path& png) {
    std::string error;
    const auto bundled=fm::custom_logo_encode(L"",error);
    REQUIRE(error.empty() && bundled.size()==65536);
    REQUIRE(fm::custom_logo_encode(png.wstring(),error)==bundled && error.empty());
    std::cout<<"PASS embedded CUSTOM matches source artwork after native image decoding and encoding.\n";
    return 0;
}
#include "menu_blockers_checks.inc"
int wmain(int argc, wchar_t **argv) {
    // Unbuffered, so a crash still shows the last check that passed.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::cout << std::unitbuf;
    if(argc==3 && std::wstring(argv[1])==L"--check-blockers")return check_blockers(argv[2]);
    if(argc==3 && std::wstring(argv[1])==L"--check-logo")return check_default_logo(argv[2]);
    if(argc==3 && std::wstring(argv[1])==L"--check-volume")return check_volume_saves(argv[2]);
    if((argc==2 && std::wstring(argv[1])==L"--check-native") ||
       (argc==3 && std::wstring(argv[1])==L"--check-pause")){
        if(const int failed=check_native_radio())return failed;
        return check_native_stations();
    }
    if(argc==2 && std::wstring(argv[1])==L"--check-focus")return check_menu_focus_lifecycle();
    if(argc==3 && std::wstring(argv[1])==L"--mock-desktop")return mock_desktop_client(argv[2]);
    REQUIRE(argc >= 2);
    fs::path root = fs::path(argv[1]) / L"Music folder test \u0416";
    REQUIRE(!fs::exists(root));
    fs::create_directories(root / L"music");
    {
        const auto current=root/L"radio.log", previous=root/L"radio.log.1";
        const auto read=[](const fs::path& p){
            std::ifstream in(p);std::string s;std::getline(in,s);return s;
        };
        FILE* f=start_radio_log(root.wstring());
        REQUIRE(f && !fs::exists(previous));
        std::fputs("first",f);std::fclose(f);
        f=start_radio_log(root.wstring());
        REQUIRE(f && read(previous)=="first");std::fclose(f);
        f=start_radio_log(root.wstring());
        REQUIRE(f && read(previous)=="first");
        std::fputs("second",f);std::fclose(f);
        f=start_radio_log(root.wstring());
        REQUIRE(f && read(previous)=="second");std::fclose(f);
        REQUIRE(fs::file_size(current)==0);
        // A busy destination must not cost the log we are trying to preserve.
        {std::ofstream out(current);out<<"retained";}
        const auto busy=CreateFileW(previous.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        REQUIRE(busy!=INVALID_HANDLE_VALUE);
        f=start_radio_log(root.wstring());
        CloseHandle(busy);
        REQUIRE(f);std::fputs("+more",f);std::fclose(f);
        REQUIRE(read(previous)=="second" && read(current)=="retained+more");
        std::cout<<"PASS radio log: first run, restart, empty run, replace and locked backup.\n";
    }
    g_dir = g_data_dir = root.wstring();
    g_state_path = (root / L"state.ini").wstring();
    const std::string hidden = "mode=wheel\r\nsilence_clone=0 ; user override\r\n"
                               "outside_volume=0.42\r\nplay_from_radios=0\r\nforeign=yes\r\n";
    put(root / L"radio.ini", "; preserve\r\nvolume=35\r\nkey_menu=F7\r\npad_menu=CREATE+R3\r\n" + hidden);
    put(root / L"music" / L"untouched.mp3", "sentinel");
    // Four stations, as if read from the stations folder (station i is wheel slot i).
    g_stations.clear();
    for (const char* file : {"Custom.ini", "Rock.ini", "Jazz.ini", "Pop.ini"}) g_stations.push_back(fm::parse_station(file, ""));
    std::vector<fm::Station> st;
    for (size_t i = 0; i < g_stations.size(); ++i) {
        st.push_back({widen(g_stations[i].shown_name())});
        source_ids[i] = "station:" + fm::lower_ascii(g_stations[i].file);
    }
    g_engine.start(&logf, st, false, 35, 2);
    struct Guard {
        ~Guard() { g_engine.stop(); }
    } guard;
    setup_radio_menu();
    // Removed menu bindings are not generated on either first install or upgrade.
    const auto defaults = fm::menu::values(kDefaultIni);
    REQUIRE(defaults.at("station_icon")=="-1" && defaults.at("custom_logo")=="logo.png");
    REQUIRE(fm::menu::field("station_icon")->def=="-1");
    {
        Config logo;
        const auto path=(root/L"logo.png").wstring();
        REQUIRE(logo.station_icon==-1 && choose_logo(logo,path)==LogoChoice::bundled);
        std::string error;
        REQUIRE(fm::custom_logo_encode(L"",error).size()==65536 && error.empty());
        logo.station_icon=0;
        REQUIRE(choose_logo(logo,path)==LogoChoice::bundled);
        logo.station_icon=3;
        REQUIRE(choose_logo(logo,path)==LogoChoice::station);
        logo.station_icon=-1;
        logo.custom_logo="other.png";
        REQUIRE(choose_logo(logo,(root/L"other.png").wstring())==LogoChoice::station);
        logo.custom_logo="logo.png";
        put(root/L"logo.png","personal file sentinel");
        REQUIRE(choose_logo(logo,path)==LogoChoice::personal);
        logo.wheel_mode=false;
        REQUIRE(choose_logo(logo,path)==LogoChoice::station);
        logo.wheel_mode=true;
        logo.custom_logo.clear();
        REQUIRE(choose_logo(logo,path)==LogoChoice::station && get(path)=="personal file sentinel");
        std::cout<<"PASS logo selection: fresh, previous default, custom file, disabled, missing and numbered icon.\n";
    }
    REQUIRE(!defaults.count("key_menu") && !defaults.count("pad_menu"));
    REQUIRE(Config{}.radio_clock && !Config{}.pause_unfocused);
    REQUIRE(defaults.at("radio_clock")=="1" && defaults.at("pause_when_unfocused")=="0");
    REQUIRE(defaults.at("volume") == "90" && defaults.at("now_playing") == "1");
    for (const char* gone : {"key_add_youtube", "pad_add_youtube", "station_name", "spotify", "youtube_cache_mb", "tidal",
                             "apple_music", "soloist_game_volume", "spotify_auto_car", "hide_uninstalled"})
        REQUIRE(defaults.count(gone) == 0 && !fm::menu::field(gone));
    REQUIRE(!Config{}.key_toggle && !Config{}.pad_pause && !Config{}.pad_next_track && !Config{}.pad_prev_track);
    for(auto key:{"key_toggle","pad_pause","pad_next_track","pad_prev_track"})
        REQUIRE(defaults.at(key).empty() && fm::menu::field(key)->def.empty());
    const auto limits=root/L"range-check.ini";
    const std::string tooHigh="level_target=-5\nnow_playing_seconds=30\nvol_bar_seconds=60\n"
        "outside_range=1000\nradio_range=101\nsong_max_chars=512\npad_pause=RB+X\nkey_toggle=F8\n";
    put(limits,tooHigh);
    const auto high=load_config(limits.wstring());
    REQUIRE(high.level_target==-10 && high.now_playing_seconds==10 && high.vol_bar_seconds==10);
    REQUIRE(high.outside_range==100 && high.radio_range==100 && high.song_max_chars==128);
    REQUIRE(high.key_toggle==VK_F8 && high.pad_pause==parse_pad("RB+X") && get(limits)==tooHigh);
    put(limits,"level_target=-30\nnow_playing_seconds=0.1\nvol_bar_seconds=-1\noutside_range=1\nradio_range=0\nsong_max_chars=0\n");
    const auto low=load_config(limits.wstring());
    REQUIRE(low.level_target==-20 && low.now_playing_seconds==0.5f && low.vol_bar_seconds==0);
    REQUIRE(low.outside_range==5 && low.radio_range==5 && low.song_max_chars==0);
    REQUIRE(!low.key_toggle && !low.pad_pause && !low.pad_next_track && !low.pad_prev_track);
    const auto step_file=root/L"step-limits.ini";
    put(step_file,"scrub_step_seconds=600\nvolume_step=100\n");
    const auto capped=load_config(step_file.wstring());
    REQUIRE(capped.scrub_step==20 && capped.volume_step==10);
    REQUIRE(get(step_file)=="scrub_step_seconds=600\nvolume_step=100\n");
    put(step_file,"scrub_step_seconds=0\nvolume_step=-1\n");
    const auto floor=load_config(step_file.wstring());
    REQUIRE(floor.scrub_step==1 && floor.volume_step==1);
    REQUIRE(Config{}.scrub_step==5 && Config{}.volume_step==5);
    {
        // controls_preset replaces every binding; custom, empty and unknown values keep the lines.
        const std::string lines="pad_wheel_next_track=LB\nkey_pause=F7\npad_pause=LB+B\n";
        const auto xbox=parse_config("controls_preset=xbox\n"+lines);
        REQUIRE(xbox.pad_wheel_next_track==XINPUT_GAMEPAD_START && xbox.pad_wheel_prev_track==XINPUT_GAMEPAD_BACK &&
                xbox.pad_wheel_vol_up==XINPUT_GAMEPAD_Y && xbox.pad_wheel_vol_down==XINPUT_GAMEPAD_B &&
                !xbox.pad_wheel_source && xbox.pad_wheel_pause==XINPUT_GAMEPAD_RIGHT_THUMB &&
                xbox.pad_wheel_hold_next_source==XINPUT_GAMEPAD_START &&
                xbox.pad_wheel_hold_prev_source==XINPUT_GAMEPAD_BACK &&
                xbox.pad_wheel_hold_repeat==XINPUT_GAMEPAD_X && !xbox.key_repeat);
        REQUIRE(xbox.pause_hold_seconds==2.0f && xbox.repeat_hold_seconds==2.0f && xbox.source_hold_seconds==4.0f);
        const auto timed=parse_config("controls_preset=dualsense\npause_hold_seconds=1.5\nsource_hold_seconds=60\n"
                                      "repeat_hold_seconds=0.5\npad_repeat=SQUARE\nkey_repeat=R\n");
        // Repeat has its own hold time; a preset ignores the user's pad_repeat / key_repeat lines.
        REQUIRE(timed.repeat_hold_seconds==0.5f && !timed.pad_repeat && !timed.key_repeat);
        REQUIRE(parse_config("pad_repeat=SQUARE\nkey_repeat=R\n").pad_repeat==XINPUT_GAMEPAD_X &&
                parse_config("controls_preset=custom\nkey_repeat=R\n").key_repeat=='R');
        REQUIRE(timed.pause_hold_seconds==1.5f && timed.source_hold_seconds==10.0f &&
                timed.pad_wheel_pause==XINPUT_GAMEPAD_RIGHT_THUMB && timed.pad_wheel_hold_repeat==XINPUT_GAMEPAD_X);
        REQUIRE(!Config{}.pad_wheel_pause && !Config{}.pad_wheel_hold_next_source && !Config{}.pad_wheel_hold_prev_source);
        REQUIRE(!xbox.key_pause && !xbox.pad_pause && !xbox.key_vol_up && !xbox.key_next && !xbox.key_scrub_fwd);
        // The preset wins wherever its line is, and the last controls_preset line wins.
        const auto late=parse_config(lines+"controls_preset=custom\nControls_Preset = DualSense ; pad\n");
        REQUIRE(late.pad_wheel_next_track==xbox.pad_wheel_next_track && late.pad_wheel_prev_track==xbox.pad_wheel_prev_track &&
                late.pad_wheel_vol_up==xbox.pad_wheel_vol_up && late.pad_wheel_vol_down==xbox.pad_wheel_vol_down &&
                late.pad_wheel_source==xbox.pad_wheel_source && !late.key_pause && !late.pad_pause);
        const auto keys=parse_config("controls_preset=keyboard\n"+lines);
        REQUIRE(keys.key_pause=='P' && keys.key_next_track==VK_OEM_PLUS && keys.key_prev_track==VK_OEM_MINUS &&
                keys.key_vol_up=='0' && keys.key_vol_down=='9' && keys.key_next==VK_OEM_PERIOD &&
                keys.key_prev==VK_OEM_COMMA && keys.key_scrub_fwd=='O' && keys.key_scrub_back=='U' &&
                keys.key_repeat==VK_OEM_4 && !keys.pad_wheel_hold_repeat && !keys.key_toggle && !keys.key_shuffle);
        // Shuffle and Custom on/off keep their own lines under a preset.
        const auto kept=parse_config("controls_preset=keyboard\nkey_shuffle=M\npad_toggle=LB+Y\nkey_toggle=B\n");
        REQUIRE(kept.key_shuffle=='M' && kept.key_toggle=='B' &&
                kept.pad_toggle==(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_Y) && kept.key_pause=='P');
        REQUIRE(!keys.pad_wheel_next_track && !keys.pad_wheel_vol_up && !keys.pad_wheel_source && !keys.pad_pause);
        // auto: the keyboard keys and the controller wheel buttons at once; the controls box picks by device.
        const auto both=parse_config("controls_preset=auto\n"+lines);
        REQUIRE(both.pad_wheel_next_track==xbox.pad_wheel_next_track && both.pad_wheel_pause==xbox.pad_wheel_pause &&
                both.pad_wheel_hold_prev_source==xbox.pad_wheel_hold_prev_source && both.pad_wheel_vol_up==xbox.pad_wheel_vol_up &&
                both.key_next_track==keys.key_next_track && both.key_pause==keys.key_pause &&
                both.key_scrub_fwd==keys.key_scrub_fwd && both.key_repeat==keys.key_repeat &&
                both.pad_wheel_hold_repeat==xbox.pad_wheel_hold_repeat && !both.pad_pause && !both.key_toggle);
        REQUIRE(both.controls_device==3 && keys.controls_device==1 && xbox.controls_device==2 &&
                timed.controls_device==2 && Config{}.controls_device==0);
        for(const char* kept:{"controls_preset=custom\n","controls_preset=\n","controls_preset=steamdeck\n",""}){
            const auto c=parse_config(kept+lines);
            REQUIRE(c.controls_device==0);
            REQUIRE(c.pad_wheel_next_track==XINPUT_GAMEPAD_LEFT_SHOULDER && c.key_pause==VK_F7 &&
                    c.pad_pause==(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_B));
        }
        const auto shipped=parse_config(kDefaultIni);
        REQUIRE(fm::menu::values(kDefaultIni).at("controls_preset")=="custom" &&
                shipped.pad_wheel_next_track==Config{}.pad_wheel_next_track && shipped.key_pause==Config{}.key_pause);
        std::cout<<"PASS controls preset: auto, xbox, dualsense and keyboard replace every binding; custom keeps the lines.\n";
    }
    // First startup may append defaults, but existing settings (including spaces and a BOM) remain authoritative.
    const auto migration = root / L"upgrade.ini";
    const std::string profile = "\xef\xbb\xbfVolume = 73 ; tuned\r\nPaD_SkIp=L1+SQUARE ; old mapping\r\n    now_playing = 2\r\nkey_add_youtube=INSERT\r\nforeign=yes\r\n";
    put(migration, profile);
    add_missing_ini_keys(migration.wstring());
    const auto migrated = get(migration);
    REQUIRE(migrated.rfind(profile, 0) == 0);
    auto upgraded = fm::menu::values(migrated);
    REQUIRE(upgraded.at("key_toggle").empty() && upgraded.at("pad_pause").empty() &&
            upgraded.at("pad_prev_track").empty());
    REQUIRE(upgraded.at("volume") == "73" && upgraded.at("now_playing") == "2" &&
            upgraded.at("key_add_youtube") == "INSERT" && upgraded.at("foreign") == "yes");
    REQUIRE(!upgraded.count("key_menu") && !upgraded.count("pad_menu"));
    const auto upgrade_config = load_config(migration.wstring());
    REQUIRE(migrated.find("pad_next_track=")==std::string::npos &&
            upgraded.at("pad_next_track")=="L1+SQUARE" && upgrade_config.pad_next_track==parse_pad("L1+SQUARE"));
    const auto rebound=fm::menu::edited(migrated,"pad_next_track","R1+CIRCLE");
    REQUIRE(rebound.find("PaD_SkIp=R1+CIRCLE ; old mapping")!=std::string::npos);
    REQUIRE(upgrade_config.volume == 73 && upgrade_config.now_playing == 2);
    auto oldProfile = load_config((root / L"radio.ini").wstring());
    REQUIRE(!fm::menu::field("key_menu") && !fm::menu::field("pad_menu"));
    REQUIRE(oldProfile.wheel_mode && !oldProfile.silence_clone && !oldProfile.play_from_radios &&
            oldProfile.outside_volume > 0.419f && oldProfile.outside_volume < 0.421f);
    REQUIRE(check_menu_capture() == 0);
    REQUIRE(check_desktop_input() == 0);
    g_menu.open();
    REQUIRE(g_menu.view().title=="Playback & volume" && g_menu.switch_tab(1));
    REQUIRE(g_menu.view().rows[0]=="Stations" && g_menu.view().rows[1]=="Local Files");
    // Test a real folder-open request only in explicitly selected smoke runs.
    if (argc >= 3) {
        g_menu.move(1);g_menu.choose();g_menu.choose();
        REQUIRE(g_menu.message == "Opened your music folder.");g_menu.back();
    }
    g_menu.close();
    // The station played last is kept by its file, not its place: another station added in front doesn't move it.
    REQUIRE(g_engine.station_index() == 2);
    remember_source();
    REQUIRE(g_saved_station == 2 && g_saved_source == "Jazz" && g_saved_id == "station:jazz.ini");
    g_saved_id.clear(); g_saved_source.clear(); g_saved_station = -1;
    load_state();
    REQUIRE(g_saved_id == "station:jazz.ini" && g_saved_source == "Jazz");
    {
        std::vector<fm::Station> more = {{L"Blues"}, {L"Custom"}, {L"Rock"}, {L"Jazz"}, {L"Pop"}};
        const auto ids = source_ids;
        source_ids[0] = "station:blues.ini";
        for (size_t i = 0; i < 4; ++i) source_ids[i + 1] = ids[i];
        REQUIRE(initial_source(more) == 3);
        const auto saved_id = g_saved_id, saved_source = g_saved_source;
        g_saved_id = "station:gone.ini"; g_saved_source = "Gone";
        REQUIRE(initial_source(more) == 0);   // a station that has gone: the first one
        g_saved_id = saved_id; g_saved_source = saved_source;
        source_ids = ids;
    }
    REQUIRE(get(root / L"music" / L"untouched.mp3") == "sentinel");
    std::cout<<"PASS stations: the last one played is kept by its file name.\n";

    REQUIRE(defaults.at("pad_wheel_next_track")=="UP" && defaults.at("pad_wheel_prev_track")=="DOWN");
    REQUIRE(upgrade_config.pad_wheel_next_track==parse_pad("UP") && upgrade_config.pad_wheel_prev_track==parse_pad("DOWN"));
    REQUIRE(save_option(*fm::menu::field("pad_wheel_prev_track"),"DOWN","L1+DOWN").empty());
    REQUIRE(g_cfg.pad_wheel_prev_track==parse_pad("L1+DOWN"));
    REQUIRE(save_option(*fm::menu::field("pad_wheel_prev_track"),"L1+DOWN","DOWN").empty());
    REQUIRE(save_option(*fm::menu::field("pad_wheel_next_track"),"UP","").empty());
    REQUIRE(g_cfg.pad_wheel_next_track==0);
    REQUIRE(save_option(*fm::menu::field("pad_wheel_next_track"),"","UP").empty());
    {
        // controls_preset: the menu shows the preset's bindings and refuses to rebind them.
        const auto ini=root/L"radio.ini";
        const auto before=get(ini);
        put(ini,fm::menu::edited(fm::menu::edited(before,"pad_wheel_vol_up","LB"),"controls_preset","xbox"));
        std::map<std::string,std::string> shown;
        REQUIRE(g_menu.act.load(shown));
        REQUIRE(shown.at("pad_wheel_next_track")=="START" && shown.at("pad_wheel_prev_track")=="BACK" &&
                shown.at("pad_wheel_vol_up")=="Y" && shown.at("pad_wheel_source").empty() &&
                shown.at("key_pause").empty() && shown.at("pad_pause").empty());
        const auto locked=get(ini);
        const auto refused=save_option(*fm::menu::field("pad_wheel_vol_up"),"Y","LB");
        REQUIRE(refused.find("xbox preset")!=std::string::npos && get(ini)==locked);
        REQUIRE(!save_option(*fm::menu::field("key_pause"),"","F7").empty() && get(ini)==locked);
        // Choosing a preset in the menu saves it for the next start; the running controls stay.
        const auto& preset=*fm::menu::field("controls_preset");
        const auto device=g_cfg.controls_device;
        const auto next_track=g_cfg.pad_wheel_next_track;
        REQUIRE(save_option(preset,"xbox","auto").empty() && fm::menu::values(get(ini)).at("controls_preset")=="auto");
        REQUIRE(g_cfg.controls_device==device && g_cfg.pad_wheel_next_track==next_track);
        REQUIRE(parse_config(get(ini)).controls_device==3);
        // Back to Custom and a rebind in one save (Restore all): the new preset decides.
        REQUIRE(save_options({{&preset,"auto","custom"},{fm::menu::field("pad_wheel_vol_up"),"LB","Y"}}).empty());
        REQUIRE(g_cfg.pad_wheel_vol_up==XINPUT_GAMEPAD_Y && parse_config(get(ini)).controls_device==0);
        // Hold times save from the menu and apply at once.
        REQUIRE(save_option(*fm::menu::field("source_hold_seconds"),"4","2.5").empty() && g_cfg.source_hold_seconds==2.5f);
        REQUIRE(save_option(*fm::menu::field("source_hold_seconds"),"2.5","4").empty() && g_cfg.source_hold_seconds==4.0f);
        put(ini,before);
        REQUIRE(g_menu.act.load(shown) && shown.at("pad_wheel_next_track")=="UP" &&
                shown.find("pad_wheel_vol_up")==shown.end());
        std::cout<<"PASS controls preset: menu shows the preset, saves it for the next start and refuses to rebind; custom restores the lines.\n";
    }
    // Settings save updates the live value but not other pending or unrelated keys.
    REQUIRE(save_option(*fm::menu::field("volume"), "35", "64").empty());
    REQUIRE(g_engine.volume() == 64);
    REQUIRE(get(root / L"radio.ini").find(hidden) != std::string::npos);
    REQUIRE(!save_option(*fm::menu::field("volume"), "35", "90").empty());
    REQUIRE(g_engine.volume() == 64);
    REQUIRE(!save_option(*fm::menu::field("mode"), "wheel", "hotkey").empty());
    REQUIRE(!save_option(*fm::menu::field("silence_clone"), "0", "1").empty());
    REQUIRE(get(root / L"radio.ini").find(hidden) != std::string::npos);
    REQUIRE(g_cfg.wheel_mode);
    REQUIRE(save_option(*fm::menu::field("now_playing"), "1", "2").empty());
    REQUIRE(g_cfg.now_playing == 2 &&
            fm::menu::values(get(root / L"radio.ini")).at("now_playing") == "2");
    g_np_card_ms = g_np_skip_ms = g_np_radio_ms = g_np_src_ms = 123;
    REQUIRE(save_option(*fm::menu::field("now_playing"), "2", "0").empty());
    REQUIRE(g_cfg.now_playing == 0 && !(g_np_card_ms || g_np_skip_ms || g_np_radio_ms || g_np_src_ms));
    // An old INI may still contain obsolete keys. They are inert and ordinary
    // option edits must not rewrite unrelated entries on disk.
    REQUIRE(get(root / L"radio.ini").find("key_menu=F7\r\npad_menu=CREATE+R3")!=std::string::npos);
    REQUIRE(save_option(*fm::menu::field("song_lines"),"1","0").empty() && !g_cfg.song_lines);
    REQUIRE(save_option(*fm::menu::field("world_share"),"10","22").empty() && g_cfg.world_share==22);
    REQUIRE(save_option(*fm::menu::field("world_genre"),"any","none").empty() && g_cfg.world_genre=="none");
    REQUIRE(!save_option(*fm::menu::field("custom_logo"),"logo.png","next.png").empty() && g_cfg.custom_logo=="logo.png");
    auto saved = get(root / L"radio.ini");
    HANDLE lock =
        CreateFileW((root / L"radio.ini").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    REQUIRE(lock != INVALID_HANDLE_VALUE);
    REQUIRE(!save_option(*fm::menu::field("volume"), "64", "88").empty());
    CloseHandle(lock);
    REQUIRE(get(root / L"radio.ini") == saved && g_engine.volume() == 64);
    // Keyboard/controller navigation and mouse hit testing use the same menu state.
    g_menu.close();
    g_menu.open();
    REQUIRE(g_menu.view().title=="Playback & volume");
    g_menu.scroll(-100);
    for (int i=0; i<g_menu.view().total; ++i) {
        const auto v=g_menu.view();
        if (v.rows[v.selected-v.first]=="Volume") break;
        g_menu.scroll(1);
    }
    g_menu.choose();
    REQUIRE(g_menu.view().title=="Playback & volume" && g_menu.adjusting_slider());
    g_menu.change(1);
    REQUIRE(get(root/L"radio.ini")==saved);
    g_menu.flush_slider();
    REQUIRE(g_engine.volume()==65 && get(root/L"radio.ini")==fm::menu::edited(saved,"volume","65"));
    g_menu.back();
    g_menu.close();
    REQUIRE(check_local_library(root)==0);
    REQUIRE(check_menu_level_live(root)==0);
    fm::level_start(nullptr,(root/L"level").wstring(),{true,-12,false},{});
    const bool level_saved = save_option(*fm::menu::field("level_mode"),"track","album").empty() &&
        save_option(*fm::menu::field("level_target"),"-12","-15").empty() &&
        fm::level_track_config().album && fm::level_track_config().target==-15 &&
        save_option(*fm::menu::field("level_songs"),"1","0").empty() && !fm::level_track_config().on;
    fm::level_stop(); REQUIRE(level_saved);
    REQUIRE(check_jellyfin_live(root)==0);
    REQUIRE(check_station_live(root)==0);
    // Station icons: each station's own picture, as a texture of its own.
    REQUIRE(fm::station_logo_asset(0) == fm::ui_texture_key("gta6cr/station_1"));
    REQUIRE(fm::station_logo_asset(11) == fm::ui_texture_key("gta6cr/station_12") && fm::station_logo_asset(0) != fm::kCustomLogoAsset);
    std::cout << "PASS: menu navigation, cancel, v1.6.1 settings migration, Now Playing, stations kept by file name, "
                 "station icons, no network.\n";
    return 0;
}
