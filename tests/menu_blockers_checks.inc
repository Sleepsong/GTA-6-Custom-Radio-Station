// No external apps, audio devices or game sessions. Use a fresh profile so failure paths cannot touch
// the real files.
static int check_blockers(const fs::path& root) {
    REQUIRE(!fs::exists(root));
    fs::create_directories(root);
    {
        const auto bin=root/L"runner"/L"bin";
        const auto host=bin/L"script-host";
        fs::create_directories(bin);
        put(bin.parent_path()/L"BUILD.txt","LarpCity v1.3.1\n");
        REQUIRE(radio_host_layout(bin.wstring())==RadioHost::standalone);
        put(bin.parent_path()/L"BUILD.txt","\xef\xbb\xbf" "larp-frontier v1\n");
        REQUIRE(radio_host_layout(bin.wstring())==RadioHost::incomplete);
        put(bin.parent_path()/L"BUILD.txt","larp.exe built locally\r\n(larp frontier; local build)\r\n");
        REQUIRE(radio_host_layout(bin.wstring())==RadioHost::incomplete);
        put(bin.parent_path()/L"BUILD.txt","ordinary runner");
        fs::create_directory(host);
        REQUIRE(radio_host_layout(bin.wstring())==RadioHost::incomplete);
        fs::create_directory(host/L"profiles");
        REQUIRE(radio_host_layout(bin.wstring())==RadioHost::incomplete);
        fs::create_directory(host/L"gta6-custom-radio");
        REQUIRE(radio_host_layout(bin.wstring())==RadioHost::integrated);
        const auto other=root/L"other";
        fs::create_directories(other/L"script-host"/L"gta6-custom-radio");
        REQUIRE(radio_host_layout(other.wstring())==RadioHost::incomplete);
        put(other/L"script-host"/L"profiles","not a directory");
        REQUIRE(radio_host_layout(other.wstring())==RadioHost::incomplete);
        std::cout<<"PASS radio startup: standalone, integrated and incomplete Frontier layouts.\n";
    }
    g_dir=root.wstring();
    g_state_path=(root/L"state.ini").wstring();
    const auto ini=root/L"radio.ini";
    const std::string text="; custom\r\nvolume=65\r\ngame_radio_volume=80\r\nsong_max_chars=33\r\n";
    put(ini,text);
    g_cfg=load_config(ini.wstring());
    g_game_vol=g_cfg.game_radio_volume;
    setup_radio_menu();
    const auto volume=fm::menu::field("volume"), builtin=fm::menu::field("game_radio_volume");
    REQUIRE(volume && builtin);
    std::vector<fm::menu::SettingEdit> edits{{volume,"65",volume->def},{builtin,"81",builtin->def}};
    REQUIRE(save_options(edits)==outside_edit);
    REQUIRE(get(ini)==text && g_cfg.volume==65 && g_cfg.game_radio_volume==80);
    REQUIRE(!fs::exists(root/L"radio.ini.before-menu"));
    edits.back().before="80";
    REQUIRE(save_options(edits).empty());
    REQUIRE(get(root/L"radio.ini.before-menu")==text);
    const auto after=load_config(ini.wstring());
    REQUIRE(after.volume==90 && after.game_radio_volume==100 && g_cfg.volume==90 && g_game_vol==100);
    REQUIRE(get(ini).find("song_max_chars=33")!=std::string::npos);

    // Station recall: by its id, which survives a rename or a new place on the wheel; older state
    // files by the station's name.
    std::vector<fm::Station> stations{{L"Rock Radio"},{L"Chill"}};
    source_ids.fill({});
    source_ids[0]="station:rock radio.ini";source_ids[1]="station:chill.ini";
    g_saved_source="Chill";g_saved_station=0;g_saved_id.clear();
    REQUIRE(initial_source(stations)==1);
    g_saved_id="station:rock radio.ini";
    save_state();
    g_saved_id.clear();load_state();
    REQUIRE(g_saved_id=="station:rock radio.ini");
    REQUIRE(get(root/L"state.ini").find("custom_source_id=station:rock radio.ini")!=std::string::npos);
    std::swap(source_ids[0],source_ids[1]);
    stations[1].name=L"New name";
    REQUIRE(initial_source(stations)==1);
    g_saved_id="station:gone.ini";   // a station whose file was removed: the first one
    REQUIRE(initial_source(stations)==0);
    source_ids.fill({});g_saved_id.clear();g_saved_source.clear();g_saved_station=-1;

    PlaybackGate gate;
    REQUIRE(!gate.sample(false,1) && !gate.sample(true,1));
    REQUIRE(gate.sample(true,1) && gate.blocked==1);
    REQUIRE(gate.sample(true,0) && !gate.blocked);
    REQUIRE(!gate.sample(false,0));
    g_cfg.custom_text=false;
    REQUIRE(playback_input_allowed(true,false,false));
    REQUIRE(!playback_input_allowed(false,false,false) && !playback_input_allowed(true,true,false));
    REQUIRE(!playback_input_allowed(true,false,true));
    REQUIRE(wheel_input_open(true,100,219) && !wheel_input_open(true,100,220));
    REQUIRE(!wheel_input_open(true,0,40) && !wheel_input_open(false,100,105));
    REQUIRE(!wheel_input_open(true,110,100));
    std::cout<<"PASS: station recall, atomic tab reset, wheel gate with text off, input timing.\n";
    return 0;
}
