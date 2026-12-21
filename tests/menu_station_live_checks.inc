// The Stations menu: it lists the station files, saves a station's settings to its own file, and makes and
// removes stations, keeping the player's own lines.
static int check_station_live(const fs::path& root) {
    const auto dir=root/L"station settings";
    const auto st=dir/L"stations";
    fs::create_directories(st);
    struct Restore {   // remember_position is saved below, and applies at once
        std::wstring dir;
        fm::menu::Actions act;
        std::string station;
        bool remember;
        ~Restore(){g_dir=dir;g_menu.act=act;g_menu_station=station;g_cfg.remember_position=remember;}
    } restore{g_dir,g_menu.act,g_menu_station,g_cfg.remember_position};
    g_dir=dir.wstring();
    setup_radio_menu();
    put(dir/L"radio.ini","volume=80\r\n");
    const std::wstring rock_file=L"Rock \u0416.ini";
    const auto rock=narrow(rock_file);
    put(st/rock_file,"\xEF\xBB\xBF; mine\r\nname = Rock\r\norder = 5\r\ngenre = Rock; Metal\r\n");
    put(st/L"Jazz.ini","enabled=0\nname=Jazz\norder=1\n");
    put(st/L"notes.txt","not a station");
    put(st/L"Rock \u0416.png","png");
    auto field=[](const char* key)->const fm::menu::Field&{return *fm::menu::field(key);};
    // Every station file, in wheel order, the ones that are off too.
    auto list=g_menu.act.stations();
    REQUIRE(list.size()==2 && list[0].file=="Jazz.ini" && !list[0].enabled && list[0].name=="Jazz");
    REQUIRE(list[1].file==rock && list[1].name=="Rock" && list[1].enabled);
    // A station's values and the picture it shows. Only file names in the stations folder are opened.
    std::map<std::string,std::string> m;
    REQUIRE(!g_menu.act.station_load("..\\radio.ini",m) && !g_menu.act.station_load("Gone.ini",m));
    REQUIRE(!g_menu.act.station_load("notes.txt",m));
    REQUIRE(g_menu.act.station_load(rock,m) && m.at("st_name")=="Rock" && m.at("st_genre")=="Rock; Metal");
    REQUIRE(m.at("st_order")=="5" && m.at("st_enabled")=="1" && m.at("st_icon").empty());
    REQUIRE(m.at("@icon")==narrow(L"stations\\Rock \u0416.png"));
    // Saves go to its file, keeping the player's lines, the BOM and the line endings. radio.ini stays as it is.
    REQUIRE(save_option(field("st_artist"),"","Queen ;AC/DC").empty());
    REQUIRE(save_option(field("st_genre"),"Rock; Metal","Rock").empty());
    auto text=get(st/rock_file);
    REQUIRE(text.starts_with("\xEF\xBB\xBF; mine\r\nname = Rock\r\norder = 5\r\n"));
    REQUIRE(std::count(text.begin(),text.end(),'\n')==std::count(text.begin(),text.end(),'\r'));
    auto parsed=fm::parse_station(rock,text);
    REQUIRE((parsed.artist==std::vector<std::string>{"Queen","AC/DC"}) && (parsed.genre==std::vector<std::string>{"Rock"}));
    REQUIRE(parsed.order==5 && parsed.problems.empty() && get(dir/L"radio.ini")=="volume=80\r\n");
    // A change made in the file meanwhile is not overwritten.
    REQUIRE(save_option(field("st_genre"),"Rock; Metal","Jazz")==outside_edit);
    // One batch over radio.ini and the station's file. When either part fails, neither file changes.
    REQUIRE(save_options({{&field("remember_position"),"0","1"},{&field("st_enabled"),"1","0"}}).empty());
    REQUIRE(fm::menu::values(get(dir/L"radio.ini")).at("remember_position")=="1" && !fm::parse_station(rock,get(st/rock_file)).enabled);
    const auto radio_before=get(dir/L"radio.ini"), rock_before=get(st/rock_file);
    REQUIRE(!save_options({{&field("remember_position"),"1","0"},{&field("st_enabled"),"1","0"}}).empty());
    REQUIRE(!save_options({{&field("remember_position"),"0","1"},{&field("st_enabled"),"0","1"}}).empty());
    REQUIRE(get(dir/L"radio.ini")==radio_before && get(st/rock_file)==rock_before);
    // A new station: every song, after the others on the wheel, never over a file that's there.
    std::string made, second;
    REQUIRE(g_menu.act.station_new(made).empty() && made=="New Station.ini");
    const auto fresh=fm::parse_station(made,get(st/L"New Station.ini"));
    REQUIRE(fresh.enabled && fresh.shown_name()=="New Station" && fresh.order==15 && !fresh.filters_songs() && fresh.problems.empty());
    REQUIRE(g_menu.act.station_new(second).empty() && second=="New Station 2.ini");
    REQUIRE(fm::parse_station(second,get(st/L"New Station 2.ini")).order==25 && g_menu.act.stations().size()==4);
    // Removing moves the file to stations\removed, never over one removed before.
    REQUIRE(g_menu.act.station_remove(made).empty() && !fs::exists(st/L"New Station.ini"));
    REQUIRE(fs::exists(st/L"removed"/L"New Station.ini"));
    put(st/L"New Station.ini","name=Again\r\n");
    REQUIRE(g_menu.act.station_remove("New Station.ini").empty() && get(st/L"removed"/L"New Station (2).ini")=="name=Again\r\n");
    REQUIRE(g_menu.act.station_remove("New Station.ini")=="This station's file is gone already.");
    REQUIRE(!g_menu.act.station_remove("..\\radio.ini").empty() && fs::exists(dir/L"radio.ini"));
    REQUIRE(g_menu.act.stations().size()==3);
    // A station whose file went meanwhile: nothing is written.
    REQUIRE(g_menu.act.station_load(second,m) && m.at("st_name")=="New Station 2");
    fs::remove(st/L"New Station 2.ini");
    REQUIRE(!save_option(field("st_name"),"New Station 2","Gone").empty() && !fs::exists(st/L"New Station 2.ini"));
    std::cout<<"PASS Stations menu: station files listed, saves kept to the station's file, new and removed stations.\n";
    return 0;
}
