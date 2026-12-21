// Included in menu_ui.cpp: share the model's formatting, units, defaults,
// field visibility, validation and exact numeric increments. No drawing here.
namespace fm::menu {
void NativePane::Library::load(Entries entries){
    cancel();
    const auto old=items.empty()?std::string{}:items[index].first;
    items=std::move(entries);
    index=std::clamp(index,0,std::max(0,int(items.size())-1));
    if(!old.empty()) for(int i=0;i<int(items.size());++i)
        if(items[i].first==old){index=i;break;}
}
// These two tabs are organized by where a control works, not by the INI
// field order. The layout must stay stable even if a dependency is off.
namespace {
constexpr int appearance_tab=3,controls_tab=4;
constexpr char wheel_section[]="Controller - Radio wheel";
constexpr char keyboard_section[]="Keyboard shortcuts";
constexpr char pad_section[]="Controller - Anytime";
constexpr char preset_section[]="Preset";
struct Placement {
    const char* key;
    int tab;
    const char* heading;
    const char* label;
    const char* wheel_key=nullptr;
};
constexpr Placement settings_order[]={
    {"controls_preset",controls_tab,preset_section,"Controls preset"},

    {"pad_wheel_next_track",controls_tab,wheel_section,"Next song"},
    {"pad_wheel_prev_track",controls_tab,wheel_section,"Previous song"},
    {"scrub_step_seconds",controls_tab,wheel_section,"Seek step (seconds)"},
    {"pad_wheel_source",controls_tab,wheel_section,"Next station"},
    {"pad_wheel_hold_next_source",controls_tab,wheel_section,"Next station (hold)"},
    {"pad_wheel_hold_prev_source",controls_tab,wheel_section,"Previous station (hold)"},
    {"source_hold_seconds",controls_tab,wheel_section,"Station hold (seconds)"},
    {"pad_wheel_pause",controls_tab,wheel_section,"Play / pause (hold)"},
    {"pause_hold_seconds",controls_tab,wheel_section,"Play / pause hold (seconds)"},
    {"pad_wheel_hold_repeat",controls_tab,wheel_section,"Repeat song (hold)"},
    {"repeat_hold_seconds",controls_tab,wheel_section,"Repeat hold (seconds)"},
    {"wheel_volume",controls_tab,wheel_section,"Wheel volume controls"},
    {"pad_wheel_vol_up",controls_tab,wheel_section,"Volume up"},
    {"pad_wheel_vol_down",controls_tab,wheel_section,"Volume down"},
    {"volume_step",controls_tab,wheel_section,"Volume step (%)"},

    {"key_pause",controls_tab,keyboard_section,"Play / pause"},
    {"key_next_track",controls_tab,keyboard_section,"Next song"},
    {"key_prev_track",controls_tab,keyboard_section,"Previous song"},
    {"key_next_source",controls_tab,keyboard_section,"Next station"},
    {"key_prev_source",controls_tab,keyboard_section,"Previous station"},
    {"key_vol_up",controls_tab,keyboard_section,"Volume up"},
    {"key_vol_down",controls_tab,keyboard_section,"Volume down"},
    {"key_scrub_fwd",controls_tab,keyboard_section,"Seek forward"},
    {"key_scrub_back",controls_tab,keyboard_section,"Rewind"},
    {"key_shuffle",controls_tab,keyboard_section,"Toggle shuffle"},
    {"key_repeat",controls_tab,keyboard_section,"Repeat song"},
    {"key_toggle",controls_tab,keyboard_section,"Toggle Custom Radio"},

    {"music_boost",advanced_tab,"Audio","Music boost"},
    {"level_mode",advanced_tab,"Audio","Loudness mode"},
    {"level_target",advanced_tab,"Audio","Target loudness"},
    {"now_playing_seconds",advanced_tab,"Playback","Now Playing time (ms)"},
    {"jellyfin_api_key",advanced_tab,"Jellyfin","API key"},
    {"jellyfin_max_bitrate",advanced_tab,"Jellyfin","Max bitrate (kbit/s)"},
    {"jellyfin_cache_mb",advanced_tab,"Jellyfin","Cache size (MiB)"},

    {"pad_pause",advanced_tab,pad_section,"Play / pause"},
    {"pad_next_track",advanced_tab,pad_section,"Next song","pad_wheel_next_track"},
    {"pad_prev_track",advanced_tab,pad_section,"Previous song","pad_wheel_prev_track"},
    {"pad_next_source",advanced_tab,pad_section,"Next station","pad_wheel_source"},
    {"pad_prev_source",advanced_tab,pad_section,"Previous station"},
    {"pad_vol_up",advanced_tab,pad_section,"Volume up","pad_wheel_vol_up"},
    {"pad_vol_down",advanced_tab,pad_section,"Volume down","pad_wheel_vol_down"},
    {"pad_shuffle",advanced_tab,pad_section,"Toggle shuffle"},
    {"pad_repeat",advanced_tab,pad_section,"Repeat song"},
    {"pad_toggle",advanced_tab,pad_section,"Toggle Custom Radio"},
};
// The stock meter uses Value for the handle AND its integer readout.
// Negative minima split the fill at zero and displace the handle. Keep
// physical units in the label/editor and send only a percentage to the game.
bool audio_meter(const Field& f){
    return f.key=="music_boost" || f.key=="level_target";
}
constexpr int full_scale=100;
// The Jellyfin cache slider spans up to 16 GiB (further for a larger saved size); Select enters any size.
constexpr int cache_slider_mib=16*1024;
// Wheel hold times move in tenths of a second; Now Playing time in milliseconds.
bool hold_time(const Field& f){
    return f.key=="pause_hold_seconds" || f.key=="repeat_hold_seconds" || f.key=="source_hold_seconds";
}
int slider_scale(const Field& f){return f.key=="now_playing_seconds"?1000:hold_time(f)?10:1;}
const Placement* placement(const Field& f){
    for(const auto& p:settings_order)if(f.key==p.key)return &p;
    return nullptr;
}
// Use keycap names on screen, not the tokens stored in the settings file.
std::string keycap(const Field& f,std::string name){
    if(f.kind!="key" || name.size()<2 || name=="Unassigned" || name.starts_with("0x"))return name;
    static constexpr std::pair<const char*,const char*> keys[]={
        {"PGUP","Page Up"},{"PGDN","Page Down"},{"NUMPLUS","Numpad +"},{"NUMMINUS","Numpad -"},
        {"CAPSLOCK","Caps Lock"},{"NUMLOCK","Num Lock"},{"SCROLLLOCK","Scroll Lock"},
        {"PRINTSCREEN","Print Screen"},{"LSHIFT","Left Shift"},{"RSHIFT","Right Shift"},
        {"LCTRL","Left Ctrl"},{"RCTRL","Right Ctrl"},{"LALT","Left Alt"},{"RALT","Right Alt"}
    };
    for(auto [token,label]:keys)if(name==token)return label;
    for(size_t i=1;i<name.size();++i)name[i]=char(std::tolower((unsigned char)name[i]));
    return name;
}
// Restore All on a tab leaves the Jellyfin login and its library names alone: retyping them is no default.
bool kept_on_restore_all(const Field& f){
    return f.key=="jellyfin_server" || f.key=="jellyfin_username" || f.key=="jellyfin_password" ||
           f.key=="jellyfin_api_key" || f.key=="jellyfin_library_source";
}
std::string control_name(const Field& f){
    const auto p=placement(f);
    return p?std::string(p->heading)+": "+p->label:f.label;
}
} // namespace
void NativePane::layout(){
    if(!pages[0].empty())return;
    for(const auto& p:settings_order){
        if(auto f=field(p.key); f && f->tier!=Tier::ini)pages[p.tab].push_back(f);
    }
    for(const auto& f:fields()){
        // A station's settings are on its own page (Sources > Stations), read from its file.
        if(f.tier==Tier::ini || placement(f) || station_setting(f))continue;
        int t=advanced_tab;
        if(f.tier!=Tier::advanced){
            t=0;
            while(t<advanced_tab && groups[t]!=f.group)++t;
        }
        // Prompt style controls the wheel legend, not a key binding.
        if(f.key=="button_names")t=appearance_tab;
        pages[t].push_back(&f);
    }
}
void NativePane::seed(){layout();refresh();}
void NativePane::open(const Actions& a){
    close();
    menu.act=a;
    menu.open();
    layout();
    current_tab=-1;
    jellyfin_due=0;
    refresh();
}
void NativePane::cancel(){
    files.cancel();
    page=Page::root;focus_id.clear();return_id.clear();
    value_parent=Page::root;
    menu.station_mode=false;
    ++edit_token;
    menu.spec=nullptr;
    menu.draft.clear();
    if(menu.visible())menu.go(4);
    menu.message.clear();
    feedback.clear();
    picker=0;fine=false;review=false;
}
void NativePane::close(){
    menu.close();
    cancel();
    files.load({});
    rows.clear();
    current_tab=-1;
}
void NativePane::tab(unsigned t){
    if(!active() || t>=pages.size() || int(t)==current_tab)return;
    menu.flush_slider();
    cancel();
    current_tab=int(t);
    refresh();
}
// Use the same comparison for the prompt, native footer and actual write.
static bool differs_from_default(const Field& f,const std::string& value){
    if(value==f.def)return false;
    if(numeric(f) && valid(f,value))
        return std::strtod(value.c_str(),nullptr)!=std::strtod(f.def.c_str(),nullptr);
    if(shortcut(f) || f.kind=="choice" || f.kind=="color")return upper(value)!=upper(f.def);
    return true;
}
void NativePane::add(int t,const std::string& section,const std::string& id,
                     std::string label,std::string help,NativeRow::Kind kind,
                     int value,int max,bool enabled){
    if(!menu.loaded && active() && field(id))
        help="Could not load your settings. Close and reopen this menu.";
    const bool child=rows.size()>=roots;
    if((id==feedback || child) && !menu.message.empty())help=menu.message+"\n\n"+help;
    rows.push_back({id,upper(std::string(stock::tabs[t].title)),upper(section),std::move(label),
                    std::move(help),kind,value,std::max(1,max),enabled && active(),edit_token});
    auto& item=rows.back();
    if(child)item.flags|=NativeRow::child;
    if(id==focus_id)item.flags|=NativeRow::focus;
}
void NativePane::refresh(){
    rows.clear();
    roots=~0u;
    for(int t=0;t<=advanced_tab;++t){
        const auto begin=rows.size();
        bool modified=false;
        if(t==sources_tab){
            add(t,"Library","stations.open","Stations","Make and change your stations: their songs, name and logo.\n\nChanges take effect after you restart the game.",NativeRow::action,0,1,true);
            add(t,"Library","files.open","Local Files","Browse your songs, open the music folder or remove a song from your library.",NativeRow::action,0,1,true);
        }
        for(const auto f:pages[t]){
            auto p=placement(*f);
            auto section=p?std::string(p->heading):short_tab(f->group);
            if(f->key=="volume" || f->key=="game_radio_volume")section="Volume";
            if(f->key=="button_names")section=short_tab(groups[appearance_tab]);
            auto label=p?std::string(p->label):f->label;
            // Sources has a Jellyfin section of its own: "Jellyfin server" is "Server" there.
            if(t==sources_tab && jellyfin_setting(*f)){
                section="Jellyfin";
                if(label.starts_with("Jellyfin "))label=label.substr(9);
            }
            if(f->key=="volume")label="Custom Radio";
            if(f->key=="game_radio_volume")label="Built-in stations";
            if(!label.empty())label[0]=(char)std::toupper((unsigned char)label[0]);
            const auto v=menu.numeric_value(*f);
            const auto display=keycap(*f,menu.display(*f,v));
            const bool enabled=menu.loaded && menu.show_field(*f,f->tier);
            // Keep the explanation, controls and default visually separate.
            const auto& key=f->key;
            auto value=[&](const char* id){return menu.setting(*field(id));};
            auto button=[&](const char* id){
                const auto& opt=*field(id);
                return menu.display(opt,menu.setting(opt));
            };
            std::string help=f->description;
            auto paragraph=[&](const std::string& text){
                if(!text.empty())help+="\n\n"+text;
            };
            const bool original_text=key=="song_lines" && value("custom_text")=="0";
            if(enabled && !original_text)paragraph(f->note);
            if(key=="jellyfin"){
                jellyfin_seen=menu.jellyfin_state();
                paragraph("Status: "+jellyfin_seen);
            }
            if(key=="wheel_volume"){
                paragraph("Volume up: "+button("pad_wheel_vol_up")+
                    "\nVolume down: "+button("pad_wheel_vol_down")+
                    "\nStep: "+menu.numeric_value(*field("volume_step"))+"%");
            }else if(key=="scrub_step_seconds"){
                paragraph(menu.binding_xbox()?"RT: Fast-forward\nLT: Rewind":"R2: Fast-forward\nL2: Rewind");
            }else if(enabled && key=="world_genre"){
                paragraph("Applies the next time a station is chosen.");
            }else if(original_text){
                paragraph("Custom station text is off. The wheel will keep its original text.");
            }else if(enabled && shortcut(*f) && !key.starts_with("key_scrub_")){
                if(key.starts_with("pad_wheel_"))
                    paragraph("Assign the button only, not the one that opens the wheel.");
                else{
                    paragraph("Works without opening the wheel.");
                    if(p && p->wheel_key)help+="\nWheel shortcut: "+button(p->wheel_key);
                }
            }
            if(!enabled){
                if(shortcut(*f) && menu.preset_active() && preset_binding(key))
                    paragraph("Set Controls preset to Custom to change this.");
                else if(key.starts_with("pad_wheel_vol_") || key=="volume_step")
                    paragraph("Turn on \"Wheel volume controls\" first.");
                else if(key=="level_target" || key=="level_mode")
                    paragraph("Turn on \"Even out song volume\" in Playback.");
                else if(key.starts_with("jellyfin_") && value("jellyfin")!="1")
                    paragraph(t==sources_tab?"Turn on Jellyfin first.":"Turn on Jellyfin in Sources.");
                else if(key=="key_toggle" || key=="pad_toggle")
                    paragraph("Custom Radio already plays when the car radio is off.");
                else if(menu.audio_path()!=AudioPath::game)
                    paragraph(menu.audio_path()==AudioPath::starting
                        ?"Game audio is starting. Reopen Settings in a moment."
                        :"Only available when music plays through the game.");
                else if(key=="world_share")
                    paragraph("Set the genre filter to Any taste first.");
            }
            int now=0,max=1,minimum=0,stride=1;
            auto kind=NativeRow::slider;
            if(f->kind=="bool"){
                now=v=="1";kind=NativeRow::toggle;
            }else if(f->kind=="choice"){
                kind=NativeRow::choice;
                auto choices=split(f->choices);
                max=int(choices.size())-1;
                for(int i=0;i<=max;++i)if(upper(v)==upper(choices[i]))now=i;
                label+=": "+display;
            }else if(numeric(*f)){
                const double x=std::strtod((valid(*f,v)?v:f->def).c_str(),nullptr);
                const bool duration=f->key=="now_playing_seconds";
                const int scale=slider_scale(*f);
                if(audio_meter(*f)){
                    max=full_scale;
                    auto position=[&](double val){
                        return std::clamp(int(std::round((val-f->low)*max/(f->high-f->low))),0,max);
                    };
                    now=position(x);
                    label+=std::string(": ")+(x>0?"+":"")+number(x)+unit(*f);
                    // The game shows a 0-100 scale next to the actual dB/LUFS value.
                    if(enabled)paragraph("Current: "+display+" ("+std::to_string(now)+"% on the slider)");
                    if(enabled && f->high>0 && x!=0)help+="\nNo boost: "+std::to_string(position(0))+"% (0 dB)";
                }else{
                    minimum=int(std::round(f->low*scale));
                    max=int(std::round(f->high*scale))-minimum;
                    now=std::clamp(int(std::round(x*scale))-minimum,0,max);
                    if(!p && !unit(*f).empty())label+=" ("+unit(*f)+")";
                }
                if(f->key=="jellyfin_cache_mb"){
                    // Useful pointer travel: room up to 16 GiB, more for a larger saved size. Never clip
                    // or rewrite an exact size.
                    const auto& saved=menu.setting(*f);
                    const int previous=valid(*f,saved)?std::atoi(saved.c_str())-minimum:0;
                    max=std::min(max,std::max(cache_slider_mib-minimum,((std::max(now,previous)+1023)/1024)*1024));
                    stride=256;
                    if(enabled)help+="\nSelect to enter an exact size.";
                }else if(f->key=="jellyfin_max_bitrate"){
                    stride=32;
                    if(enabled)help+="\nSelect to enter an exact value.";
                }else if(hold_time(*f)){
                    stride=5;   // half a second
                    if(enabled)paragraph("Current: "+display+"\nSelect to enter a time in seconds.");
                }else if(duration){
                    stride=100;
                    if(enabled)paragraph("Current: "+display+"\nSelect to enter a time in seconds.");
                }else if(enabled)help+="\nSelect to enter an exact value.";
                if(v!=menu.setting(*f) && menu.pending_slider!=f)
                    paragraph("The closest allowed value is shown. Your original setting has not changed.");
            }else{
                kind=NativeRow::action;
                label+=": "+display;
            }
            if(f->key=="controls_preset")paragraph("Restart the game after choosing a preset. Until then your current controls stay active.");
            else if(f->restart)paragraph("Restart the game for this change to take effect.");
            paragraph("Default: "+keycap(*f,menu.display(*f,f->def)));
            add(t,section,f->key,label,help,kind,now,max,enabled);
            if(menu.loaded && differs_from_default(*f,menu.pending_slider==f?menu.pending_value:menu.setting(*f))){
                if(!kept_on_restore_all(*f))modified=true;
                if(enabled)rows.back().flags|=NativeRow::reset;
            }
            if(numeric(*f))rows.back().flags|=NativeRow::exact;
            rows.back().minimum=minimum;
            rows.back().step=stride;
        }
        // Restore All belongs to the category, even when the Local Files entry is focused.
        if(modified)for(auto i=begin;i<rows.size();++i)rows[i].flags|=NativeRow::reset_all;
    }
    roots=unsigned(rows.size());
    if(page!=Page::root && current_tab>=0)context_rows();
}
void NativePane::action(std::string section,std::string id,std::string label,std::string help,bool enabled){
    add(current_tab,section,id,std::move(label),std::move(help),NativeRow::action,0,1,enabled);
}
void NativePane::navigate(Page next,std::string focus){
    page=next;focus_id=std::move(focus);++edit_token;
}
void NativePane::back(){
    if(page==Page::value && value_parent==Page::station){
        // Leave the editor for the station's page; the station stays open.
        const auto id=return_id;
        ++edit_token;
        menu.spec=nullptr;menu.draft.clear();menu.go(4);
        picker=0;fine=false;review=false;value_parent=Page::root;
        navigate(Page::station,id);
    }
    else if(page==Page::station_remove)navigate(Page::station,"station.remove");
    else if(page==Page::station){
        menu.station_mode=false;
        menu.refresh_stations();
        int at=-1;
        for(size_t i=0;i<menu.station_list.size();++i)if(menu.station_list[i].file==menu.station_file)at=int(i);
        navigate(Page::stations,at<0?"stations.new":"station."+std::to_string(at));
    }
    else if(page==Page::stations){cancel();navigate(Page::root,"stations.open");}
    else if(page==Page::remove){files.cancel();navigate(Page::item,"item.remove");}
    else if(page==Page::item){
        navigate(Page::library,"entry."+std::to_string(files.index));
    }else{
        auto id=return_id;
        cancel();navigate(Page::root,id);
    }
}
void NativePane::restore(const Field* f,std::string from){
    // A pending drag is superseded by a reset of that row/tab. Never write
    // its transient value first (especially when shrinking a disk cache).
    if(!f || menu.pending_slider==f)menu.pending_slider=nullptr;
    else menu.flush_slider();
    if(current_tab<0 || current_tab>advanced_tab)return;
    std::vector<SettingEdit> edits;
    // Under a preset the shortcut rows show the preset, not the file: reset the preset to
    // Custom and leave them. Your own shortcuts then reappear and can be reset in turn.
    const bool preset=menu.preset_active();
    for(const auto* entry:pages[current_tab]){
        if(preset && preset_binding(entry->key))continue;
        if(!f && kept_on_restore_all(*entry))continue;
        if((!f || entry==f) && differs_from_default(*entry,menu.setting(*entry)))
            edits.push_back({entry,menu.setting(*entry),entry->def});
    }
    std::string failure;
    if(!edits.empty()){
        failure=menu.act.save_batch ? menu.act.save_batch(edits) : "Settings unavailable.";
        if(failure.empty()){
            for(const auto& edit:edits){
                menu.data[edit.field->key]=edit.after;
                if(menu.failed_inline==edit.field){
                    menu.failed_inline=nullptr;
                    menu.inline_error.clear();
                }
            }
            for(const auto& edit:edits)menu.reload_after(*edit.field);
        }
    }
    cancel();navigate(Page::root,from);feedback=from;
    menu.message=!failure.empty()?"Could not restore defaults. "+failure:
        (f?"Default restored.":"Defaults restored for this tab.");
}
void NativePane::load_library(){
    files.cancel();
    if(menu.act.local_files)files.load(menu.act.local_files());
}
// Bound the number of live native widgets. Overflow is navigable in both directions.
static constexpr int library_window=128;
void NativePane::context_rows(){
    if(page==Page::value){draft_rows();return;}
    if(station_page()){station_rows();return;}
    auto& lib=files;
    const std::string title="Local files";
    if(page==Page::library){
        action(title,"files.folder","Open music folder","Add songs to this folder, then refresh the list.");
        action(title,"refresh","Refresh list","Check for new or removed songs.");
        const int total=int(lib.items.size());
        const int start=lib.index/library_window*library_window;
        if(!total)action(title,"empty","No music found","Open the music folder to add songs, then refresh the list.",false);
        if(start)action(title,"prev","Previous songs","Go back to the previous part of the list.");
        for(int i=start;i<std::min(total,start+library_window);++i){
            const auto& [key,name]=lib.items[i];
            action(title,"entry."+std::to_string(i),name.empty()?key:name,
                std::to_string(i+1)+" / "+std::to_string(total)+"\n\n"+key+"\n\nSelect to manage this song.");
        }
        if(start+library_window<total)action(title,"next","More songs","Show the next part of the list.");
        return;
    }
    if(lib.items.empty())return;
    const auto& [key,name]=lib.items[lib.index];
    const auto info=name.empty() || name==key ? key : name+"\n"+key;
    if(page==Page::remove){
        const std::string warning=info+"\n\nMove this song to removed-music? To restore it, move it back to the music folder.";
        action("Confirm removal","no","Cancel",warning);
        action("Confirm removal","yes","Move song",warning);
    }else{
        action(title,"list","Return to list",info);
        action(title,"item.remove","Remove song...",info);
    }
}
void NativePane::library_event(const std::string& id){
    auto& lib=files;
    auto& a=menu.act;
    if(id=="list" || id=="no"){back();return;}
    if(id=="files.folder" && a.folder)menu.message=a.folder();
    if(id=="refresh"){
        menu.message="List refreshed.";
        load_library();
        navigate(Page::library,id);
    }
    if(id=="prev" || id=="next"){
        lib.index=(lib.index/library_window+(id=="next"?1:-1))*library_window;
        navigate(Page::library,"entry."+std::to_string(lib.index));
    }
    if(id.starts_with("entry.")){
        lib.index=std::stoi(id.substr(6)); // IDs are generated above, never filenames.
        navigate(Page::item,"list");
    }
    if(lib.items.empty())return;
    auto key=lib.items[lib.index].first;
    if(id=="item.remove"){
        if(a.prepare_local_move)lib.move=a.prepare_local_move(key);
        if(lib.move)navigate(Page::remove,"no");
        else menu.message="This song is no longer available. Refresh the list.";
    }
    if(page==Page::remove && id=="yes"){
        auto move=std::move(lib.move);
        if(move){
            menu.message=move();
            if(menu.message.empty())menu.message="Moved to removed-music.";
        }
        load_library();
        navigate(Page::library,lib.items.empty()?"refresh":"entry."+std::to_string(lib.index));
    }
}

// Sources > Stations: the list, then one station's settings, from its file in the stations folder.
bool NativePane::open_station(const std::string& file,int list_index){
    if(!menu.open_station(file,list_index))return false;
    navigate(Page::station,"station.list");
    return true;
}
void NativePane::station_rows(){
    const std::string restart="Changes take effect after you restart the game.";
    if(page==Page::stations){
        const std::string title="Stations";
        const auto& list=menu.station_list;
        int on=0;
        for(const auto& st:list)on+=st.enabled;
        auto note=restart;
        if(on>12)note+="\nOnly the first 12 stations that are on fit on the wheel.";
        action(title,"stations.folder","Open stations folder","Opens the stations folder: station files and logo pictures.\n\n"+note);
        action(title,"stations.new","New station","Makes a station with every song, then opens it to choose its songs.\n\n"+note);
        if(list.empty())action(title,"stations.empty","No stations yet","New station makes one.",false);
        for(size_t i=0;i<list.size();++i){
            const auto& st=list[i];
            action(title,"station."+std::to_string(i),(st.name.empty()?st.file:st.name)+(st.enabled?"":" (off)"),
                std::to_string(i+1)+" / "+std::to_string(list.size())+"\n\n"+st.file+"\n\nSelect to change this station.\n\n"+note);
        }
        return;
    }
    const auto title=menu.station_heading();
    if(page==Page::station_remove){
        const auto warning=menu.station_file+"\n\nMove this station's file to stations\\removed? To bring it back, move it back to the stations folder and restart the game.";
        action(title,"no","Cancel",warning);
        action(title,"yes","Remove station",warning);
        return;
    }
    action(title,"station.list","Return to list",menu.station_file+"\n\n"+restart);
    for(const auto& f:fields()){
        if(!station_setting(f))continue;
        const bool enabled=menu.loaded && menu.show_field(f,f.tier);
        const auto& v=menu.setting(f);
        const auto display=menu.display(f,v);
        std::string help=f.description;
        auto paragraph=[&](const std::string& text){if(!text.empty())help+="\n\n"+text;};
        if(f.key=="st_name")paragraph("File: "+menu.station_file);
        if(enabled)paragraph(f.note);
        if(f.key=="st_icon"){
            const auto it=menu.data.find("@icon");
            paragraph(it!=menu.data.end() && !it->second.empty()?"Shows "+it->second+".":"No picture found: it shows the default logo.");
        }
        if(!enabled)paragraph(f.key=="st_folder"?"Turn on Music folder first.":"Turn on Jellyfin first.");
        paragraph("Restart the game for this change to take effect.");
        paragraph("Default: "+menu.display(f,f.def));
        if(f.kind=="bool")add(current_tab,title,f.key,f.label,help,NativeRow::toggle,v=="1",1,enabled);
        else if(f.kind=="choice"){
            const auto choices=split(f.choices);
            int now=0;
            for(int i=0;i<int(choices.size());++i)if(upper(v)==upper(choices[i]))now=i;
            add(current_tab,title,f.key,f.label+": "+display,help,NativeRow::choice,now,int(choices.size())-1,enabled);
        }else{
            if(enabled)help+="\nSelect to change it.";
            action(title,f.key,f.label+": "+display,help,enabled);
        }
    }
    action(title,"station.remove","Remove station...","Takes this station off the wheel by moving its file out of the stations folder.\n\n"+menu.station_file);
}
void NativePane::station_event(const std::string& id,int value){
    auto& a=menu.act;
    if(page==Page::stations){
        if(id=="stations.folder" && a.stations_folder)menu.message=a.stations_folder();
        else if(id=="stations.new"){
            std::string file;
            const auto failure=a.station_new?a.station_new(file):std::string("Stations unavailable.");
            if(!failure.empty()){menu.message=failure;return;}
            menu.refresh_stations();
            int at=0;
            for(size_t i=0;i<menu.station_list.size();++i)if(menu.station_list[i].file==file)at=int(i);
            if(open_station(file,at+2))
                menu.message="Made "+file+". Choose its songs, then restart the game to put it on the wheel.";
        }else if(id.starts_with("station.")){
            const auto i=std::stoul(id.substr(8));   // IDs are generated above, never file names.
            if(i<menu.station_list.size())open_station(menu.station_list[i].file,int(i)+2);
        }
        return;
    }
    if(page==Page::station_remove){
        if(id=="no"){back();return;}
        if(id!="yes")return;
        auto message=a.station_remove?a.station_remove(menu.station_file):std::string("Stations unavailable.");
        menu.station_mode=false;
        menu.refresh_stations();
        const int at=std::min(std::max(0,menu.station_index-2),int(menu.station_list.size())-1);
        navigate(Page::stations,at<0?"stations.new":"station."+std::to_string(at));
        menu.message=message.empty()?"Moved to stations\\removed. Restart the game to take it off the wheel.":message;
        return;
    }
    if(id=="station.list"){back();return;}
    if(id=="station.remove"){navigate(Page::station_remove,"no");return;}
    const auto f=field(id);
    if(!f || !station_setting(*f) || !menu.show_field(*f,f->tier))return;
    if(f->kind=="bool")menu.write_inline(*f,value?"1":"0");
    else if(f->kind=="choice")menu.write_inline(*f,split(f->choices)[value]);
    else{select_edit(*f);return;}
    focus_id=id;
}

void NativePane::select_edit(const Field& f){
    menu.flush_slider();
    const bool station=page==Page::station;
    cancel();return_id=f.key;
    if(station){menu.station_mode=true;value_parent=Page::station;}
    menu.start_edit(f,4);
    menu.capture=false; // no input is consumed until Change is selected
    navigate(Page::value,shortcut(f)?"record":"save");
}
void NativePane::binding_rows(const Field& f){
    const bool pad=f.kind=="pad";
    const auto name=control_name(f);
    const auto current=keycap(f,menu.display(f,menu.original));
    const auto draft=keycap(f,menu.display(f,menu.draft));
    std::string detail="Current: "+current+"\nDefault: "+keycap(f,menu.display(f,f.def));
    if(menu.capturing()){
        detail=std::string(pad?"Release all buttons, then press and release the new button or combination.":
            "Release all keys, then press the new key.")+"\n\nPress Esc to cancel.\n\n"+detail;
        action(name,"listen",pad?"Press your buttons":"Press a key",detail);
    }else if(review){
        const bool clearing=menu.draft.empty();
        detail=(clearing?"Remove this shortcut?":"New: "+draft)+"\n"+detail;
        if(clearing)action(name,"cancel","Cancel",detail);
        action(name,"save",clearing?"Remove shortcut":"Save: "+draft,detail);
        if(!clearing){
            action(name,"record","Try again",detail);
            action(name,"cancel","Cancel",detail);
        }
    }else{
        detail=std::string(pad?"Choose a button or press several buttons together.":"Choose a new key for this action.")+"\n\n"+detail;
        action(name,"record",pad?"Change button":"Change key",detail);
        if(!menu.original.empty())action(name,"clear","Unassign",detail);
        action(name,"cancel","Cancel",detail);
    }
}
void NativePane::mark_input(){
    for(size_t i=roots;i<rows.size();++i){
        if(menu.capturing()){
            rows[i].flags|=NativeRow::recording;
            if(menu.spec->kind=="pad")rows[i].flags|=NativeRow::pad_capture;
        }
        if(typing())rows[i].flags|=NativeRow::typing;
    }
}
void NativePane::draft_rows(){
    const auto f=menu.spec;
    if(shortcut(*f)){binding_rows(*f);mark_input();return;}
    const std::string title=f->label;
    if(f->kind=="text"){
        // A controller can't type: pick characters one at a time, as the number fields do.
        std::string detail="Type it, paste it, or pick characters with Character and Insert character.\n\nEnter: Save\nEsc: Cancel\nBackspace: Delete a character\n\nNew: "+
            typed(*f,menu.draft)+"\nCurrent: "+typed(*f,menu.original)+"\nDefault: "+typed(*f,f->def);
        if(f->restart)detail+="\n\nRestart the game for this change to take effect.";
        action(title,"save","Save: "+typed(*f,menu.draft),detail);
        add(current_tab,title,"picker","Character: "+picker_label(picker),detail,
            NativeRow::choice,picker,backspace_key,true);
        action(title,"append","Insert character",detail);
        action(title,"paste","Paste",detail);
        action(title,"clear","Clear",detail);
        action(title,"cancel","Cancel",detail);
        mark_input();
        return;
    }
    auto detail="Type a number or use the controls below.\n\nRange: "+number(f->low)+" to "+
        number(f->high)+unit(*f)+"\nNew value: "+(menu.draft.empty()?std::string("Not set"):menu.draft+unit(*f))+
        "\nDefault: "+menu.display(*f,f->def)+"\n\nEnter: Save\nEsc: Cancel";
    action(title,"save",menu.draft.empty()?"Enter a number":"Save: "+menu.display(*f,menu.draft),detail);
    action(title,"cancel","Cancel",detail);
    if(numeric(*f)){
        add(current_tab,title,"fine","Fine adjustment",detail+"\n\nStep: "+number(increment(*f,fine))+unit(*f),NativeRow::toggle,fine,1,true);
        action(title,"less","Decrease",detail);
        action(title,"more","Increase",detail);
    }
    add(current_tab,title,"picker","Character: "+picker_label(picker),detail,
        NativeRow::choice,picker,backspace_key,true);
    action(title,"append","Insert character",detail);
    action(title,"paste","Paste",detail);
    action(title,"clear","Clear",detail);
    action(title,"default","Restore default",detail,!menu.capturing() &&
           (differs_from_default(*f,menu.setting(*f)) || differs_from_default(*f,menu.draft)));
    mark_input();
}
void NativePane::draft_event(const std::string& id,int value){
    auto f=menu.spec;
    if(!f)return;
    if(id=="record"){
        menu.capture=true;menu.replace_input=true;review=false;
        navigate(Page::value,"listen");return;
    }
    if(id=="clear" && shortcut(*f)){
        menu.draft.clear();review=true;navigate(Page::value,"cancel");return;
    }
    if(id=="cancel"){back();return;}
    if(id=="default"){
        // A station's setting is restored in the editor, then saved to its file.
        if(station_setting(*f)){menu.draft=f->def;menu.replace_input=true;return;}
        restore(f,f->key);return;
    }
    if(id=="picker"){picker=value;menu.capture=false;}
    if(id=="append"){
        menu.capture=false;
        if(picker==clear_key){menu.draft.clear();menu.replace_input=false;}
        else if(picker==backspace_key)menu.erase();
        else menu.type(std::string(1,alphabet[picker]));
    }
    if(id=="paste" && menu.act.paste){
        auto s=menu.act.paste();
        if(s.empty() || s.size()>1024 || s.find_first_of("\r\n")!=s.npos)menu.message="Copy one line of text first.";
        else{menu.draft=s;menu.capture=false;menu.replace_input=false;}
    }
    if(id=="clear"){menu.draft.clear();menu.capture=false;menu.replace_input=false;}
    if(id=="fine"){menu.fine=fine=value!=0;}
    if(id=="more" || id=="less")menu.adjust_number(id=="more"?1:-1);
    if(id=="save" && !menu.capture){
        menu.save();
        if(!menu.editing()){
            const auto msg=menu.message;
            back();menu.message=msg;
            feedback=f->key;
        }
    }
}

bool NativePane::command(unsigned event,unsigned ix,uint32_t token){
    if(!active() || current_tab<0 || token!=edit_token)return false;
    if(event==7){
        if(page==Page::root)return false;
        menu.message.clear();
        if(page==Page::value && menu.capturing()){
            menu.capture=false;review=false;menu.draft=menu.original;navigate(Page::value,"record");
        }
        else back();
        refresh();return true;
    }
    if(page!=Page::root || !menu.loaded || ix>=roots)return false;
    const auto row=rows[ix];
    if(row.tab!=upper(std::string(stock::tabs[current_tab].title)))return false;
    const auto f=field(row.id);
    if(event==9 && (row.flags & NativeRow::reset_all)){
        restore(nullptr,row.id);
    }else if(event==8 && f && row.enabled && (row.flags & NativeRow::reset))restore(f,row.id);
    else if(event==6 && f && row.enabled && (row.flags & NativeRow::exact))select_edit(*f);
    else return false;
    refresh();return true;
}
bool NativePane::apply(unsigned ix,int value,uint32_t token){
    if(!active() || ix>=rows.size() || current_tab<0 || (ix<roots)!=(page==Page::root))return false;
    const auto row=rows[ix];
    const auto& id=row.id;
    if(row.tab!=upper(std::string(stock::tabs[current_tab].title)) ||
       !row.enabled || value<0 || value>row.maximum || row.token!=token ||
       (row.kind==NativeRow::action && value!=1))return false;
    const auto f=field(id);
    if(menu.pending_slider && menu.pending_slider!=f)menu.flush_slider();
    feedback=id; menu.message.clear();

    if(page==Page::value)draft_event(id,value);
    else if(station_page())station_event(id,value);
    else if(page!=Page::root)library_event(id);
    else if(id=="stations.open"){
        cancel();return_id=id;
        menu.refresh_stations();
        navigate(Page::stations,menu.station_list.empty()?"stations.new":"station.0");
    }else if(id=="files.open"){
        cancel();return_id=id;
        load_library();navigate(Page::library,"files.folder");
    }else if(f && menu.loaded && menu.show_field(*f,f->tier)){
        if(row.kind==NativeRow::action)select_edit(*f);
        else {
            if(menu.editing())cancel();
            feedback=id;
            if(f->kind=="bool")menu.write_inline(*f,value?"1":"0");
            else if(f->kind=="choice")menu.write_inline(*f,split(f->choices)[value]);
            else if(numeric(*f)){
                const int offset=std::min(row.maximum,((value+row.step/2)/row.step)*row.step);
                const int raw=row.minimum+offset;
                menu.pending_slider=f;
                double result=raw;
                if(audio_meter(*f))result=f->low+(f->high-f->low)*offset/full_scale;
                else result/=slider_scale(*f);
                menu.pending_value=number(result);
                menu.slider_due=GetTickCount64()+190;
            }
        }
    }else return false;
    if(feedback.empty())feedback=id;
    refresh();
    return true;
}
bool NativePane::input(std::string text,bool erase,bool recorded){
    if(!active() || !menu.editing())return false;
    if(recorded && menu.capturing()){
        review=!text.empty() && valid(*menu.spec,text);
        menu.captured(text);menu.replace_input=false;
        if(review)menu.message.clear();
        else menu.message="That shortcut is not supported. Try another.";
        navigate(Page::value,review?"save":"record");
    }
    else if(typing()){if(erase)menu.erase();else menu.type_from_keyboard(text);}
    else return false;
    feedback=menu.spec->key;
    refresh();
    return true;
}
bool NativePane::update(uint64_t now){
    if(!active())return false;
    bool changed=false;
    if(menu.pending_slider && now>=menu.slider_due){
        feedback=menu.pending_slider->key;
        menu.flush_slider();
        changed=true;
    }
    // The Jellyfin status changes as the connection made at startup goes on.
    if(page==Page::root && current_tab==sources_tab && now>=jellyfin_due){
        jellyfin_due=now+std::min<uint64_t>(1000,UINT64_MAX-now);
        if(menu.jellyfin_state()!=jellyfin_seen)changed=true;
    }
    if(changed)refresh();
    return changed;
}
} // namespace fm::menu
