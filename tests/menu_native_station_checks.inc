// Sources > Stations in the game's own pane: the list, a station's rows, edits saved to its file, new and remove.
// Only the native model: no game, files or Rust publication.
static int check_native_stations(){
    using namespace fm::menu;
    std::map<std::string,std::string> data;
    std::map<std::string,std::map<std::string,std::string>> files{
        {"Rock.ini",{{"st_name","Rock Radio"},{"st_genre","Rock"}}},{"Jazz.ini",{{"st_enabled","0"}}}};
    std::string open_file;
    int made=0,removed=0,folders=0;
    auto value=[&](const std::string& file,const Field& f){
        auto& v=files[file];
        return v.count(f.key)?v[f.key]:f.def;
    };
    Actions a;
    a.load=[&](auto& out){out=data;return true;};
    a.save=[&](const Field& f,const std::string& old,const std::string& v)->std::string{
        if(!valid(f,v))return "Invalid";
        if(f.group!="Station"){data[f.key]=v;return {};}
        if(value(open_file,f)!=old)return "Concurrent edit";
        files[open_file][f.key]=v;return {};
    };
    a.save_batch=[&](const std::vector<SettingEdit>& edits)->std::string{
        for(const auto& e:edits)if(auto r=a.save(*e.field,e.before,e.after);!r.empty())return r;
        return {};
    };
    a.stations=[&]{
        std::vector<StationEntry> out;
        for(auto& [file,v]:files)
            out.push_back({file,v.count("st_name")?v["st_name"]:file.substr(0,file.size()-4),value(file,*field("st_enabled"))=="1"});
        return out;
    };
    a.station_load=[&](const std::string& file,auto& out){
        if(!files.count(file))return false;
        out.clear();
        for(const auto& f:fields())if(f.group=="Station")out[f.key]=value(file,f);
        out["@icon"]="";
        open_file=file;
        return true;
    };
    a.station_new=[&](std::string& file){++made;file="New Station.ini";files[file]={{"st_name","New Station"}};return std::string();};
    a.station_remove=[&](const std::string& file){++removed;files.erase(file);return std::string();};
    a.stations_folder=[&]{++folders;return std::string("Opened the stations folder.");};
    NativePane n;
    n.open(a);n.tab(1);
    auto ix=[&](const std::string& key){
        auto& rows=n.items();
        return unsigned(std::find_if(rows.begin(),rows.end(),[&](auto& x){return key==x.id;})-rows.begin());
    };
    auto row=[&](const std::string& key){return n.items().at(ix(key));};
    auto change=[&](const std::string& key,int value=1){
        const auto i=ix(key);
        return i<n.items().size() && n.apply(i,value,n.items()[i].token);
    };
    auto command=[&](unsigned event,const std::string& key){
        const auto i=ix(key);
        return i<n.items().size() && n.command(event,i,n.items()[i].token);
    };
    const auto roots=n.items().size();
    // The Stations entry heads Sources. A station's settings have no rows of their own there.
    REQUIRE(row("stations.open").kind==NativeRow::action && row("stations.open").label=="Stations");
    REQUIRE(ix("stations.open")<ix("files.open") && row("stations.open").section=="LIBRARY");
    for(const auto& f:fields())if(f.group=="Station")REQUIRE(ix(f.key)==n.items().size());
    REQUIRE(change("stations.open") && n.items().size()==roots+4);   // folder, new, Jazz, Rock
    REQUIRE(row("station.0").label=="Jazz (off)" && row("station.1").label=="Rock Radio");
    REQUIRE((row("station.0").flags & NativeRow::focus) && (row("station.1").flags & NativeRow::child));
    REQUIRE(row("station.1").help.find("Rock.ini")!=std::string::npos);
    REQUIRE(change("stations.folder") && folders==1 && row("stations.folder").help.starts_with("Opened the stations folder."));
    // A station: its settings as rows, read from its file.
    REQUIRE(change("station.1") && open_file=="Rock.ini" && (row("station.list").flags & NativeRow::focus));
    REQUIRE(row("st_enabled").kind==NativeRow::toggle && row("st_enabled").current==1 && (row("st_enabled").flags & NativeRow::child));
    REQUIRE(row("st_genre").kind==NativeRow::action && row("st_genre").label=="Genre: Rock" && row("st_genre").section=="ROCK RADIO");
    REQUIRE(row("st_match").kind==NativeRow::choice && row("st_match").label=="Matching: Part of it");
    REQUIRE(row("st_artist").label=="Artist: Any" && row("st_artist").help.find("Default: Any")!=std::string::npos);
    REQUIRE(row("st_name").help.find("File: Rock.ini")!=std::string::npos);
    REQUIRE(row("st_icon").help.find("default logo")!=std::string::npos);
    REQUIRE(ix("station.remove")+1==n.items().size());
    // A switch and a choice save to the station's file at once.
    REQUIRE(change("st_match",1) && files["Rock.ini"]["st_match"]=="exact" && row("st_match").label=="Matching: Whole field");
    REQUIRE(change("st_local",0) && files["Rock.ini"]["st_local"]=="0" && !row("st_folder").enabled);
    REQUIRE(row("st_folder").help.find("Turn on Music folder first.")!=std::string::npos && !change("st_folder"));
    // A text value is typed in the editor, then it's back to the station's page.
    REQUIRE(change("st_artist") && n.typing() && n.input("Queen ;AC/DC") && change("save"));
    REQUIRE(files["Rock.ini"]["st_artist"]=="Queen ;AC/DC" && row("st_artist").label=="Artist: Queen ;AC/DC");
    REQUIRE(!n.typing() && ix("station.list")<n.items().size() && (row("st_artist").flags & NativeRow::focus));
    REQUIRE(change("st_order") && n.input("-5") && change("save") && files["Rock.ini"]["st_order"]=="-5");
    REQUIRE(change("st_order") && change("default") && change("save") && files["Rock.ini"]["st_order"]=="0");
    REQUIRE(data.empty());
    // A new name heads the page at once.
    REQUIRE(change("st_name") && n.input("Heavy Rock") && change("save") && row("st_name").section=="HEAVY ROCK");
    // Back: from the editor to the station, from the station to the list, on that station.
    REQUIRE(change("st_genre") && command(7,"save") && ix("station.list")<n.items().size() && !n.typing());
    REQUIRE(files["Rock.ini"]["st_genre"]=="Rock");
    REQUIRE(command(7,"station.list") && (row("station.1").flags & NativeRow::focus) && row("station.1").label=="Heavy Rock");
    // A new station opens at once; removing one asks first.
    REQUIRE(change("stations.new") && made==1 && open_file=="New Station.ini");
    REQUIRE(row("station.list").help.find("Made New Station.ini")!=std::string::npos);
    REQUIRE(change("station.remove") && row("yes").help.find("stations\\removed")!=std::string::npos);
    REQUIRE(change("no") && ix("station.remove")<n.items().size() && files.count("New Station.ini"));
    REQUIRE(change("station.remove") && command(7,"no") && ix("station.remove")<n.items().size());
    REQUIRE(change("station.remove") && change("yes") && removed==1 && !files.count("New Station.ini"));
    REQUIRE(n.items().size()==roots+4 && row("stations.new").help.find("Moved to stations\\removed")!=std::string::npos);
    // Switching tabs leaves the stations; nothing is left half open.
    REQUIRE(change("station.0"));n.tab(0);n.tab(1);
    REQUIRE(ix("st_enabled")==n.items().size() && n.items().size()==roots && !n.typing());
    // Back from the list returns to the Stations entry.
    REQUIRE(change("stations.open") && command(7,"stations.new") && (row("stations.open").flags & NativeRow::focus));
    REQUIRE(n.items().size()==roots && files.size()==2);
    n.close();
    std::cout<<"PASS native stations: list, station rows, saves to its file, editor and Back, new and remove.\n";
    return 0;
}
