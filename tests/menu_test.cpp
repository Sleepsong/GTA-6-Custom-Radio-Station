#include "../src/menu_settings.hpp"
#include "../src/wheel_hold.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
using namespace fm::menu;
#define T(x)                                                                                                           \
    if (!(x)) {                                                                                                        \
        std::cerr << "FAIL line " << __LINE__ << ": " << #x << "\n";                                                   \
        return 1;                                                                                                      \
    }
#include "menu_ux_checks.inc"
#include "../src/menu_motion.hpp"
static int save_help_flow() {
    Menu m;
    m.act.load=[](auto &){return true;};
    m.open();
    auto help=[&] {
        std::string out;
        paint(m.view(), [](auto...){}, [&](float x,float y,const std::string &s,unsigned){
            if(x==info_x && y>info_heading_y) {if(!out.empty()) out+=" "; out+=s;}
        });
        return out;
    };
    T(focus_row(m,"Shuffle") && help().find("Saves immediately.")!=std::string::npos);
    T(focus_row(m,"Even out song volume") && help().find("next song")!=std::string::npos);
    T(select_category(m,"Music sources") && focus_row(m,"Jellyfin libraries"));
    m.choose();
    T(help().find("Select Save to keep your edit.")!=std::string::npos);
    T(help().find("A station can narrow this")!=std::string::npos);
    m.back();
    T(select_category(m,"World radios") && focus_row(m,"Genre filter"));
    m.choose();
    T(help().find("Choosing an option saves it.")!=std::string::npos);
    std::cout<<"Save guidance: instant switches, explicit edits, choice commits and restart notices passed.\n";
    return 0;
}
static int audio_range_and_text_edits() {
    Menu m;
    std::map<std::string,std::string> disk{{"music_boost","24"},{"level_target","-29"}};
    int writes=0;
    m.act.load=[&](auto &dst){dst=disk;return true;};
    m.act.save=[&](auto &f,auto &before,auto &after)->std::string{
        ++writes;
        if((disk.count(f.key)?disk[f.key]:f.def)!=before) return "Conflict";
        disk[f.key]=after;return {};
    };
    T(browse_settings(m,"Playback & volume",true));
    T(focus_row(m,field("music_boost")->label));
    auto viewed=[&]{auto v=m.view();return v.values.at(v.selected-v.first);};
    T(viewed()=="18 dB" && m.adjusting_slider());
    m.change(1);m.flush_slider();T(writes==0);
    m.choose();m.choose();T(writes==0 && disk["music_boost"]=="24");
    m.change(-1);m.flush_slider();T(writes==1 && disk["music_boost"]=="17");
    T(focus_row(m,field("level_target")->label) && viewed()=="-20 LUFS");
    m.change(1);m.flush_slider();T(writes==2 && disk["level_target"]=="-19");
    T(browse_settings(m,"Music sources"));
    // Blank means every library: the default, so nothing is written.
    T(focus_row(m,"Jellyfin libraries") && viewed()=="All");m.choose();m.type("   ");m.choose();
    T(!m.editing() && m.message=="No changes." && writes==2);
    m.choose();m.type("  Music; Soundtracks  ");m.choose();
    T(!m.editing() && disk["jellyfin_library_source"]=="Music; Soundtracks" && writes==3);
    T(viewed()=="Music; Soundtracks" && valid(*field("jellyfin_library_source"),""));
    std::cout<<"Effective boost ranges, legacy INI preservation and text normalization passed.\n";
    return 0;
}
// Sources > Jellyfin: the login is typed in, never shown, and kept as typed; the status says what to do.
static int jellyfin_flow() {
    Menu m;
    std::map<std::string,std::string> disk;
    std::string status;
    m.act.load=[&](auto &dst){dst=disk;return true;};
    m.act.save=[&](auto &f,auto &before,auto &after)->std::string{
        if((disk.count(f.key)?disk[f.key]:f.def)!=before) return "Conflict";
        disk[f.key]=after;return {};
    };
    m.act.jellyfin_status=[&]{return status;};
    auto viewed=[&]{auto v=m.view();return v.values.at(v.selected-v.first);};
    T(browse_settings(m,"Music sources"));
    T(focus_row(m,"Jellyfin") && viewed()=="On");
    T(m.view().note.find("Status: Fill in Server and Username, then restart the game.")!=std::string::npos);
    T(focus_row(m,"Jellyfin server") && viewed()=="(empty)");
    m.choose();m.type(" 192.168.1.20:8096 ");m.choose();
    T(!m.editing() && disk["jellyfin_server"]=="192.168.1.20:8096" && m.message=="Saved. Takes effect after restart.");
    T(focus_row(m,"Jellyfin username"));m.choose();m.type("dj");m.choose();
    T(focus_row(m,"Jellyfin password"));m.choose();m.type(" a ;b");
    T(m.view().value=="*****");
    m.choose();
    T(!m.editing() && disk["jellyfin_password"]==" a ;b" && viewed()=="********");
    T(m.view().value=="Saved: ********");
    T(focus_row(m,"Jellyfin") && m.view().note.find("Status: Restart the game to connect.")!=std::string::npos);
    status="Connected (Jellyfin 10.11.5): 2 libraries, 4 playlists.";
    T(m.view().note.find("Status: "+status)!=std::string::npos);
    status.clear();
    m.choose();
    T(disk["jellyfin"]=="0" && !focus_row(m,"Jellyfin server") && !focus_row(m,"Jellyfin libraries"));
    T(focus_row(m,"Jellyfin") && m.view().note.find("Status: Off.")!=std::string::npos);
    m.choose();
    T(disk["jellyfin"]=="1" && focus_row(m,"Jellyfin libraries") && viewed()=="All");
    m.choose();m.type("Music;Audiobooks ;x");m.choose();
    T(!m.editing() && disk["jellyfin_library_source"]=="Music;Audiobooks ;x" && viewed()=="Music;Audiobooks ;x");
    T(browse_settings(m,"Music sources",true));
    T(focus_row(m,"Jellyfin API key") && viewed()=="(empty)");
    T(focus_row(m,"Jellyfin max bitrate") && viewed()=="No limit" && m.adjusting_slider());
    m.change(1);m.flush_slider();
    T(disk["jellyfin_max_bitrate"]=="32" && viewed()=="32 kbit/s");
    T(focus_row(m,"Jellyfin cache size") && viewed()=="2048 MiB");
    m.change(-1);m.flush_slider();
    T(disk["jellyfin_cache_mb"]=="1792");
    const Field &bitrate=*field("jellyfin_max_bitrate"), &password=*field("jellyfin_password");
    T(valid(bitrate,"0") && valid(bitrate,"32") && valid(bitrate,"320") && !valid(bitrate,"31") && !valid(bitrate,"321"));
    T(valid(password,"x ;y") && !valid(*field("custom_logo"),"x ;y") && !valid(password,"two\nlines"));
    std::cout<<"Jellyfin: Sources section, hidden login, untrimmed password, status and steps passed.\n";
    return 0;
}
// Sources > Stations: the list, one station's settings saved to its own file, a new station, and removing one.
static int station_menu_flow() {
    Menu m;
    std::map<std::string,std::string> disk;
    std::map<std::string,std::map<std::string,std::string>> files{
        {"Rock.ini",{{"st_name","Rock Radio"},{"st_genre","Rock; Metal"},{"st_icon",""}}},
        {"Jazz.ini",{{"st_enabled","0"}}}};
    std::string open_file;
    int folder_opened=0, loads=0;
    auto value=[&](const std::string &file,const Field &f){
        auto &v=files[file];
        return v.count(f.key) ? v[f.key] : f.def;
    };
    m.act.load=[&](auto &dst){dst=disk;return true;};
    m.act.stations=[&]{
        std::vector<StationEntry> out;
        for (auto &[file,v]:files)
            out.push_back({file,v["st_name"].empty() ? file.substr(0,file.size()-4) : v["st_name"],value(file,*field("st_enabled"))=="1"});
        return out;
    };
    m.act.station_load=[&](const std::string &file,auto &dst){
        if (!files.count(file)) return false;
        ++loads;
        dst.clear();
        for (auto &f:fields()) if (f.group=="Station") dst[f.key]=value(file,f);
        dst["@icon"]=file=="Rock.ini" ? "stations\\Rock.png" : "";
        open_file=file;
        return true;
    };
    m.act.save=[&](const Field &f,const auto &before,const auto &after)->std::string{
        if (f.group!="Station") {disk[f.key]=after;return {};}
        if (value(open_file,f)!=before) return "Conflict";
        files[open_file][f.key]=after;
        return {};
    };
    m.act.station_new=[&](std::string &file){
        file="New Station.ini";
        files[file]={{"st_name","New Station"},{"st_order","10"}};
        return std::string();
    };
    m.act.station_remove=[&](const std::string &file){files.erase(file);return std::string();};
    m.act.stations_folder=[&]{++folder_opened;return std::string("Opened the stations folder.");};
    auto viewed=[&]{auto v=m.view();return v.values.at(v.selected-v.first);};
    T(browse_settings(m,"Music sources") && focus_row(m,"Stations"));
    T(m.view().description.find("stations")!=std::string::npos);
    m.choose();
    T(m.view().title=="Stations" && m.view().tabs.empty() && m.view().rows.size()==4);
    T(m.view().rows.at(0)=="Open Stations Folder" && m.view().rows.at(1)=="New Station");
    T(m.view().rows.at(2)=="Jazz" && m.view().rows.at(3)=="Rock Radio");
    T(focus_row(m,"Jazz") && viewed()=="Off" && focus_row(m,"Rock Radio") && viewed()=="On");
    T(m.view().note.find("restart")!=std::string::npos);
    T(focus_row(m,"Open Stations Folder"));m.choose();
    T(folder_opened==1 && m.message=="Opened the stations folder." && m.view().title=="Stations");
    // One station: its own page, no tabs, its file's values.
    T(focus_row(m,"Rock Radio"));m.choose();
    T(m.view().title=="Rock Radio" && m.view().tabs.empty() && loads==1);
    T(!m.switch_tab(1) || m.view().title=="Rock Radio");
    T(focus_row(m,"Genre") && viewed()=="Rock; Metal");
    T(focus_row(m,"Artist") && viewed()=="Any" && focus_row(m,"Leave out artists") && viewed()=="None");
    T(focus_row(m,"Jellyfin playlists") && viewed()=="Whole library" && focus_row(m,"Jellyfin libraries") && viewed()=="All");
    T(focus_row(m,"Logo") && viewed()=="Named like the file" && m.view().note.find("Shows stations\\Rock.png.")!=std::string::npos);
    T(focus_row(m,"Shuffle") && viewed()=="As Shuffle is set" && focus_row(m,"Matching") && viewed()=="Part of it");
    T(focus_row(m,"Name") && m.view().note.find("File: Rock.ini")!=std::string::npos);
    // Lists keep their ;. A text edit saves to the station's file, not radio.ini.
    T(focus_row(m,"Artist"));m.choose();m.type("Queen ;AC/DC");m.choose();
    T(!m.editing() && files["Rock.ini"]["st_artist"]=="Queen ;AC/DC" && disk.empty() && viewed()=="Queen ;AC/DC");
    T(m.message=="Saved. Takes effect after restart." && m.view().title=="Rock Radio");
    T(focus_row(m,"Matching"));m.change(1);
    T(files["Rock.ini"]["st_match"]=="exact" && viewed()=="Whole field");
    // Music folder off hides its folders; Jellyfin off hides its playlists and libraries.
    T(focus_row(m,"Folders") && focus_row(m,"Music folder"));m.choose();
    T(files["Rock.ini"]["st_local"]=="0" && !focus_row(m,"Folders"));
    T(focus_row(m,"Jellyfin"));m.choose();
    T(files["Rock.ini"]["st_jellyfin"]=="0" && !focus_row(m,"Jellyfin playlists") && !focus_row(m,"Jellyfin libraries"));
    T(focus_row(m,"Place on the wheel") && viewed()=="0" && !m.adjusting_slider());
    m.choose();m.type("-5");m.choose();
    T(!m.editing() && files["Rock.ini"]["st_order"]=="-5");
    // A new name shows at once in the title; Back returns to the list on that station.
    T(focus_row(m,"Name"));m.choose();m.type("Heavy Rock");m.choose();
    T(m.view().title=="Heavy Rock");
    m.back();
    T(m.view().title=="Stations" && m.view().rows.at(m.view().selected)=="Heavy Rock");
    // A new station opens at once.
    T(focus_row(m,"New Station"));m.choose();
    T(m.view().title=="New Station" && open_file=="New Station.ini" && m.message.find("Made New Station.ini")==0);
    T(focus_row(m,"Remove Station..."));m.choose();
    T(m.view().title=="Remove station?" && m.view().detail=="New Station.ini" && m.view().selected==0);
    m.choose();
    T(m.view().title=="New Station" && files.count("New Station.ini"));
    T(focus_row(m,"Remove Station..."));m.choose();m.move(1);m.choose();
    T(m.view().title=="Stations" && !files.count("New Station.ini") && m.message.find("stations\\removed")!=std::string::npos);
    T(m.view().rows.size()==4);
    m.back();
    T(m.view().title=="Music sources" && m.view().rows.at(m.view().selected)=="Stations");
    // Without the station's file, its page doesn't open.
    m.act.station_load=[](const std::string &,auto &){return false;};
    T(focus_row(m,"Stations"));m.choose();T(focus_row(m,"Jazz"));m.choose();
    T(m.view().title=="Stations" && m.message.find("Could not read")==0);
    m.close();
    std::cout<<"Stations: list, per-station page, file saves, new and remove passed.\n";
    return 0;
}
static int audited_layout_flow() {
    Menu m;
    std::map<std::string,std::string> disk;
    m.act.load=[&](auto &dst){dst=disk;return true;};
    m.act.save=[&](auto &f,auto &,auto &after)->std::string{disk[f.key]=after;return {};};
    m.act.xbox_prompts=[] {return true;};
    auto footer=[&](const std::string &token) {
        bool found=false;
        paint(m.view(),[](auto...){},[&](float,float y,const std::string &s,unsigned,Face){
            if(y>=footer_y && s==token) found=true;
        }); return found;
    };
    m.open();
    // Stations and Local Files head the list, with no section headings.
    T(select_category(m,"Music sources") && !m.view().services_sections);
    T(m.view().rows.at(0)=="Stations" && m.view().rows.at(1)=="Local Files" && m.view().rows.at(2)=="Remember song position");
    T(select_category(m,"Wheel & appearance") && focus_row(m,"Now Playing"));
    auto arrow=[&](bool right) {
        const auto v=m.view();
        auto a=choice_arrow(row_area(v.selected-v.first,false,v.first),right);
        m.click(a.x+a.w/2,a.y+a.h/2);
    };
    arrow(true);T(!m.editing() && disk["now_playing"]=="2");
    arrow(false);T(!m.editing() && disk["now_playing"]=="1");
    m.change(-1);T(disk["now_playing"]=="0");
    m.choose();T(m.editing() && m.view().rows.size()==3);m.back();
    T(select_category(m,"Music sources") && focus_row(m,"Jellyfin server"));m.choose();
    T(m.view().text_entry && footer("Tab") && footer("Move focus") && !footer("WASD"));m.back();
    T(select_category(m,"Controls") && focus_row(m,"Play / pause"));m.choose();
    T(focus_row(m,"Keyboard"));m.choose();
    T(m.view().recording_key && footer("Stop recording") && !footer("WASD"));m.back();m.back();m.back();
    T(select_category(m,"World radios") && focus_row(m,"Genre filter"));
    const auto v=m.view();T(v.widgets.at(v.selected-v.first).choices==0);
    m.change(1);T(!disk.count("world_genre"));
    m.choose();T(m.editing());
    for (const auto [w,h]:{std::pair{3440.f,1440.f},std::pair{1024.f,768.f},std::pair{2560.f,1440.f}}) {
        Shape s=Shape::switch_part;
        const auto a=viewport_shape({.455f,.4f,42.f/3840.f,42.f/2160.f},s,w,h);
        T(s==Shape::capsule && std::abs(a.w*w-a.h*h)<.01f);
    }
    std::cout<<"In-list choice chevrons, hierarchical picker, contextual prompts, the Sources list and round switches across three aspect ratios passed.\n";
    return 0;
}
int main(int argc, char **argv) {
    T(audited_layout_flow()==0);
    T(station_menu_flow()==0);
    T(audio_range_and_text_edits()==0);
    {
        fm::surface::Scene scene{};scene.count=2; scene.items[1].x=.25f;
        scene.glides=1;scene.thumb[0]={1,.125f,1000};
        auto first=scene,mid=scene,last=scene;
        T(fm::surface::animate_scene(first,1000)==1150 && first.items[1].x==.25f);
        T(fm::surface::animate_scene(mid,1075)==1150 && mid.items[1].x==.34375f);
        T(fm::surface::animate_scene(last,1200)==1150 && last.items[1].x==.375f);
        std::cout<<"Helper-time thumb interpolation: three visual frames from one model snapshot.\n";
    }
    T(save_help_flow() == 0);
    T(jellyfin_flow() == 0);
    T(direct_settings_flow() == 0);
    T(inline_slider_flow() == 0);
    {
        fm::surface::Scene s{};s.total=25;s.generation=1;
        fm::surface::ListMotion anim;
        anim.accept(s,1000);
        T(anim.opacity(1000)==0 && anim.opacity(1080)>0 && anim.opacity(1180)==1);
        T(anim.row_age(0,1060)>anim.row_age(4,1060) && !anim.moving(1400));
        s.selected=1;
        anim.accept(s,1500);
        T(anim.focus.value(1540)>row_y && anim.focus.value(1540)<row_y+row_h);
        T(!anim.moving(1600));
        s.selected=8;s.first=1;anim.accept(s,1700);
        const float old=anim.first.value(1740);
        T(old>0 && old<1 && anim.first.value(1756)>old);
        s.first=2;s.selected=9;anim.accept(s,1740);
        T(anim.first.value(1740)==old && anim.first.value(1756)>old);
        const float before=anim.first.value(1810);
        s.first=1;s.selected=8;anim.accept(s,1810);
        T(anim.first.value(1810)==before && anim.first.value(1826)<before);
        T(anim.first.value(2010)==1 && !anim.moving(2010));
        s.generation=2;s.first=s.selected=0;anim.accept(s,2070);
        T(anim.first.value(2070)==0 && anim.row_age(0,2070)==0 && anim.opacity(2070)==1);
        std::cout<<"Helper-clock opening, stagger, highlight, smooth scroll retarget and reversal passed.\n";
    }
    T(wheel_flow()==0);
    T(footer_and_slider_flow() == 0);
    T(settings_flow() == 0);
    T(setting_description_flow() == 0);
    T(stock_settings_layout() == 0);
    T(stock_reference_geometry() == 0);
    T(stock_exit_flow<Menu>() == 0);
    T(organized_settings_flow() == 0);
    T(argc == 2);
    std::string cfg, err;
    T(read_file(std::filesystem::path(argv[1]), cfg));
    std::set<std::string> keys;
    for (auto &f : fields()) {
        T(keys.insert(f.key).second);
        T(valid(f, f.def));
        T(!f.description.empty() && f.description.size() <= 74);
    }
    // In the menu the controls preset waits for a restart (the menu says so when it saves).
    // Jellyfin connects, and the stations are read, when the game starts.
    for(const auto &f:fields()) if(f.tier!=Tier::ini) { T(!f.restart || f.key == "controls_preset" ||
                                                          f.key.starts_with("jellyfin") || f.group == "Station"); }
    // A station's settings are kept in its own file: all on its page, all read at the next start.
    int station_keys=0;
    for(const auto &f:fields()) if(f.key.starts_with("st_")) {
        ++station_keys;
        T(f.group == "Station" && f.tier == Tier::regular && f.restart);
    } else T(f.group != "Station");
    T(station_keys == 19 && valid(*field("st_genre"), "Rock ;Jazz") && valid(*field("st_icon"), "C:\\Logos\\rock.png"));
    T(field("radio_clock")->label=="Radio Clock" && field("radio_clock")->def=="1");
    T(field("pause_when_unfocused")->label=="Pause when unfocused" && field("pause_when_unfocused")->def=="0");
    T(values(cfg).at("radio_clock")=="1" && values(cfg).at("pause_when_unfocused")=="0");
    T(keys.size() == 118 && !keys.count("pad_scrub_hold"));
    T(keys.count("key_add_youtube") == 0 && keys.count("pad_add_youtube") == 0);
    // Only the music folder and Jellyfin are left: no setting of the removed sources, and every station
    // names itself in its own file.
    for (const auto &key : keys)
        for (const char *gone : {"youtube", "spotify", "soloist", "apple", "tidal", "plex", "subsonic", "soundcloud"})
            T(key.find(gone) == std::string::npos);
    for (const char *k : {"station_name", "hide_uninstalled", "jellyfin_library", "jellyfin_shuffle", "jellyfin_playlists"})
        T(!field(k));
    T(field("jellyfin_library_source") && field("jellyfin_library_source")->kind == "text" &&
      field("jellyfin_library_source")->def.empty() && field("jellyfin_library_source")->group == "Music sources");
    T(field("now_playing") && field("now_playing")->def == "1" && valid(*field("now_playing"), "2"));
    T(field("now_playing_x")->tier == Tier::ini && field("now_playing_y")->tier == Tier::ini);
    for (const char *k : {"silence_clone", "long_show", "mute_game_radio", "play_outside_car", "outside_range", "outside_volume",
                          "car_muffle", "play_from_radios", "radio_range", "radio_volume", "spatial_sound", "mode",
                          "game_sound", "media_slider", "station_icon", "custom_logo"})
        T(field(k) && field(k)->tier == Tier::ini);
    // The controls preset and the held wheel actions live in Settings -> Controls and apply at once.
    for (const char *k : {"controls_preset", "pad_wheel_pause", "pad_wheel_hold_next_source",
                          "pad_wheel_hold_prev_source", "pause_hold_seconds", "repeat_hold_seconds",
                          "source_hold_seconds"})
        T(field(k) && field(k)->tier == Tier::regular && field(k)->group == "Controls" &&
          field(k)->restart == (std::string(k) == "controls_preset"));
    for (const char *k : {"level_mode", "level_target", "music_boost", "volume_step", "jellyfin_api_key",
                          "jellyfin_max_bitrate", "jellyfin_cache_mb", "key_toggle"})
        T(field(k) && field(k)->tier == Tier::advanced);
    for (const char *k : {"volume", "shuffle", "world_genre", "world_share", "key_pause", "pad_pause", "wheel_volume", "jellyfin",
                          "jellyfin_library_source"})
        T(field(k) && field(k)->tier == Tier::regular);
    const auto packaged = values(cfg);
    for (auto &kv : packaged)
        T(keys.count(kv.first));
    // The remaining catalog keys are unshipped compatibility settings, the Jellyfin ones, kept in jellyfin.ini,
    // and the station ones, kept in each station's file.
    for (const auto &key : keys)
        T(packaged.count(key) || key == "media_slider" || key == "speaker_bar_x" || key == "speaker_bar_y" ||
          key.starts_with("jellyfin") || key.starts_with("st_"));
    for (auto &kv : packaged)
        T(!kv.first.starts_with("jellyfin") && !kv.first.starts_with("st_"));
    T(!field("key_menu") && !field("pad_menu"));
    {
        // Tap / hold on one wheel button (src/wheel_hold.hpp).
        using G = fm::WheelHold;
        constexpr uint16_t start = 0x0010, rs = 0x0080, rb = 0x0200;
        G s;
        // Tap shorter than the hold time: the song skip fires on release, never the hold.
        T(s.poll(start, true, true, 4000, true, start, 1000) == G::none);
        T(s.poll(start, true, true, 4000, true, start, 4999) == G::none);
        T(s.poll(start, true, true, 4000, true, 0, 5000) == G::tap);
        // Held for the hold time: the hold fires once, and releasing does not also skip.
        s = {};
        T(s.poll(start, true, true, 4000, true, start, 1000) == G::none);
        T(s.poll(start, true, true, 4000, true, start, 5000) == G::hold);
        T(s.poll(start, true, true, 4000, true, start, 9000) == G::none);
        T(s.poll(start, true, true, 4000, true, 0, 9100) == G::none);
        // No hold action on the button: the tap fires on press, as wheel buttons always did.
        s = {};
        T(s.poll(start, true, false, 0, true, start, 1000) == G::tap);
        T(s.poll(start, true, false, 0, true, 0, 1100) == G::none);
        // Hold only (R3 play / pause): nothing on a short press, the hold after two seconds.
        s = {};
        T(s.poll(rs, false, true, 2000, true, rs, 1000) == G::none);
        T(s.poll(rs, false, true, 2000, true, 0, 2500) == G::none);
        T(s.poll(rs, false, true, 2000, true, rs, 3000) == G::none);
        T(s.poll(rs, false, true, 2000, true, rs, 5000) == G::hold);
        // 0 seconds = on press.
        s = {};
        T(s.poll(rs, false, true, 0, true, rs, 1000) == G::hold);
        // Closing the wheel cancels; a press that started with the wheel closed never counts.
        s = {};
        T(s.poll(start, true, true, 4000, true, start, 1000) == G::none);
        T(s.poll(start, true, true, 4000, false, start, 2000) == G::none);
        T(s.poll(start, true, true, 4000, true, start, 6000) == G::none);
        T(s.poll(start, true, true, 4000, true, 0, 6100) == G::none);
        s = {};
        T(s.poll(start, true, true, 4000, false, start, 1000) == G::none);
        T(s.poll(start, true, true, 4000, true, start, 6000) == G::none);
        // An extra bumper makes it a different shortcut; unbound never fires.
        s = {};
        T(s.poll(start, true, false, 0, true, start | rb, 1000) == G::none);
        T(G{}.poll(0, true, true, 0, true, 0xffff, 1000) == G::none);
        // The legend shows the hold time from radio.ini; 0 s acts on press, so no "hold".
        T(fm::hold_label("Next station", 4) == "Next station (hold 4s)");
        T(fm::hold_label("Play / pause", 2) == "Play / pause (hold 2s)");
        T(fm::hold_label("Play / pause", 1.5f) == "Play / pause (hold 1.5s)");
        T(fm::hold_label("Play / pause", 0.25f) == "Play / pause (hold 0.3s)");
        T(fm::hold_label("Next station", 0) == "Next station");
    }
    {
        // Every preset is a complete, valid binding set, built for the hold D-pad Left radio wheel.
        size_t bindings = 0;
        for (auto &f : fields()) bindings += f.kind == "key" || f.kind == "pad";
        T(bindings == 31);
        // Shuffle and Custom on/off stay the user's own under every preset.
        for (const char *kept : {"key_shuffle", "pad_shuffle", "key_toggle", "pad_toggle"})
            T(field(kept) && !preset_binding(kept));
        T(preset_binding("key_pause") && preset_binding("pad_wheel_vol_up"));
        // Repeat belongs to the preset; the anytime controller repeat is only for Custom.
        T(preset_binding("key_repeat") && preset_binding("pad_wheel_hold_repeat") && preset_binding("pad_repeat"));
        bindings = binding_keys().size();
        T(bindings == 27);
        std::string choices = "custom";
        for (auto &p : controls_presets()) {
            choices += "|" + p.name;
            T(p.bindings.size() == bindings);
            for (size_t i = 0; i < bindings; ++i) {
                const auto &[key, value] = p.bindings[i];
                T(key == binding_keys()[i] && valid(*field(key), value));
                const bool pad = field(key)->kind == "pad";
                // A preset only binds its own device: no stray keyboard keys on a controller preset.
                // auto is the one preset with both: the keyboard keys and the controller wheel buttons.
                T(value.empty() || p.name == "auto" || pad == (p.name != "keyboard"));
                if (!pad || value.empty()) continue;
                T(key.starts_with("pad_wheel_"));   // wheel closed = driving: no anytime pad shortcuts
                // D-pad Left is held, the bumpers change stations and A / Cross turns the radio off.
                // R3 is only for the held play / pause, where clicking the right stick is deliberate.
                for (const char *busy : {"LEFT", "RIGHT", "UP", "DOWN", "RB", "LB", "R1", "L1", "LS", "L3", "A", "CROSS",
                                         "RS", "R3"}) {
                    std::string chord = "+" + value + "+";
                    const bool r3 = std::string(busy) == "RS" || std::string(busy) == "R3";
                    if (r3 && key == "pad_wheel_pause") continue;
                    T(chord.find(std::string("+") + busy + "+") == std::string::npos);
                }
            }
        }
        T(field("controls_preset")->choices == choices && field("controls_preset")->def == "custom");
        T(controls_preset(" XBox ") && controls_preset(" XBox ")->name == "xbox");
        T(!controls_preset("custom") && !controls_preset("") && !controls_preset("xbox360"));
        std::map<std::string, std::string> m{{"controls_preset", "dualsense"}, {"pad_wheel_vol_up", "UP"}, {"volume", "5"}};
        apply_controls_preset(m);
        T(m.at("pad_wheel_vol_up") == "TRIANGLE" && m.at("pad_wheel_next_track") == "OPTIONS" && m.at("key_pause").empty() && m.at("volume") == "5");
        // Songs on a tap, sources on a hold of the same button, play / pause on a held R3.
        for (auto &p : controls_presets()) {
            if (p.name == "keyboard") continue;
            std::map<std::string, std::string> b(p.bindings.begin(), p.bindings.end());
            T(b.at("pad_wheel_hold_next_source") == b.at("pad_wheel_next_track"));
            T(b.at("pad_wheel_hold_prev_source") == b.at("pad_wheel_prev_track"));
            T(b.at("pad_wheel_pause") == (p.name == "dualsense" ? "R3" : "RS"));
            T(b.at("pad_wheel_source").empty());   // sources are on the held song buttons
            // Repeat on its own face button, never sharing R3 with play / pause.
            T(b.at("pad_wheel_hold_repeat") == (p.name == "dualsense" ? "SQUARE" : "X"));
        }
        // No two actions of a preset on the same key or button, except a song tap and its source hold.
        for (auto &p : controls_presets()) {
            std::map<std::string, std::string> owner;
            for (auto &[key, value] : p.bindings) {
                if (value.empty()) continue;
                const bool held_source = key.starts_with("pad_wheel_hold_") && key.ends_with("_source");
                if (!held_source) {
                    T(!owner.count(value));
                    owner[value] = key;
                }
            }
        }
        {
            const auto &kb = controls_preset("keyboard")->bindings;
            const std::map<std::string, std::string> keyboard(kb.begin(), kb.end());
            T(keyboard.at("key_repeat") == "[");
        }
        // auto = the keyboard preset's keys plus the Xbox preset's buttons (DualSense: the same buttons).
        for (size_t i = 0; i < bindings; ++i) {
            const auto &a = controls_preset("auto")->bindings[i].second;
            const auto &x = controls_preset("xbox")->bindings[i].second;
            const auto &k = controls_preset("keyboard")->bindings[i].second;
            T((x.empty() || k.empty()) && a == x + k);
        }
        T(field("pause_hold_seconds")->def == "2" && field("source_hold_seconds")->def == "4");
        T(field("repeat_hold_seconds")->def == "2" && valid(*field("repeat_hold_seconds"), "0") &&
          !valid(*field("repeat_hold_seconds"), "11"));
        for (auto &p : controls_presets())
            for (auto &[key, value] : p.bindings)
                if (key == "pad_repeat") T(value.empty());
        T(valid(*field("source_hold_seconds"), "0") && !valid(*field("source_hold_seconds"), "11"));
        m = {{"controls_preset", "custom"}, {"pad_wheel_vol_up", "UP"}};
        apply_controls_preset(m);
        T(m.size() == 2 && m.at("pad_wheel_vol_up") == "UP");
    }
    T(!packaged.count("key_menu") && !packaged.count("pad_menu"));
    T(!valid(*field("volume"), "nan"));
    T(!valid(*field("volume"), "1.5"));
    T(!valid(*field("volume"), "101"));
    T(valid(*field("pad_pause"), "CREATE+R3"));
    T(!valid(*field("pad_pause"), "R3+TYPO"));
    T(valid(*field("jellyfin_library_source"), "abc" /* utf8 tested on disk below */));
    T(!valid(*field("jellyfin_library_source"), "A\nB"));
    T(!valid(*field("key_pause"), "F7junk"));
    std::string a = "\xef\xbb\xbf; header\r\nVolume = 11 ; quiet\r\nunknown=z\r\nvolume=20\r\n";
    auto b = edited(a, "volume", "72");
    T(b == "\xef\xbb\xbf; header\r\nVolume = 72 ; quiet\r\nunknown=z\r\nvolume=72\r\n");
    T(values(b).at("volume") == "72");
    T(edited("test=yes", "key_pause", "F7") == "test=yes\r\nkey_pause=F7\r\n");
    const std::string old_binds = "key_next_source=PGDN\r\nKey_Next = F9 ; keep\r\npad_prev=LEFT\r\nkey_skip=F8\r\n";
    T(values(old_binds).at("key_next_source") == "F9");
    T(values(old_binds).at("pad_prev_source") == "LEFT" && values(old_binds).at("key_next_track") == "F8");
    T(values("key_next=F9\nkey_next_source=F10\n").at("key_next_source") == "F10");
    T(edited(old_binds, "key_next_source", "F10") ==
        "key_next_source=F10\r\nKey_Next = F10 ; keep\r\npad_prev=LEFT\r\nkey_skip=F8\r\n");

    T(!field("song_lines")->restart && field("play_from_radios")->restart && field("show_song")->restart);
    auto path = std::filesystem::temp_directory_path() /
                std::filesystem::path(L"Radio menu test \u0416 " + std::to_wstring(GetCurrentProcessId()) + L".ini");
    {
        std::ofstream o(path, std::ios::binary);
        o << a;
    }
    T(replace_file(path, a, b, err));
    std::string got;
    T(read_file(path, got) && got == b);
    T(read_file(path.wstring() + L".before-menu", got) && got == a);
    T(!replace_file(path, a, "bad", err));
    T(read_file(path, got) && got == b);
    std::filesystem::remove(path);
    std::filesystem::remove(path.wstring() + L".before-menu");
    std::cout << "Menu file, validation and catalog checks passed (" << keys.size() << " settings).\n";
}
