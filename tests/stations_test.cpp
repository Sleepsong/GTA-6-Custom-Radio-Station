// stations_test.cpp  --  station files, song filters and the album / genre tags (no game, no Windows).
#include "../src/stations.hpp"
#include "../src/tags.hpp"
#include "../src/library.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

int g_fail = 0, g_pass = 0;
#define CHECK(c)                                                                  \
    do {                                                                          \
        if (c) ++g_pass;                                                          \
        else { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } \
    } while (0)

fm::Track song(std::string id, std::string title, std::string artist, std::string album,
               std::vector<std::string> genres, std::vector<std::string> artists = {})
{
    fm::Track t;
    t.id = std::move(id);
    t.title = std::move(title);
    t.artist = std::move(artist);
    t.album = std::move(album);
    t.genres = std::move(genres);
    t.artists = std::move(artists);
    return t;
}

std::vector<std::string> ids(const std::vector<fm::Track>& t)
{
    std::vector<std::string> out;
    for (const auto& x : t) out.push_back(x.id);
    return out;
}

void parse_tests()
{
    const auto s = fm::parse_station("Rock Radio.ini",
        "\xEF\xBB\xBF; comment\r\n"
        "[station]\r\n"
        "Name = \"Rock Radio\"\r\n"
        "icon = rock.png\r\n"
        "enabled = yes\r\n"
        "shuffle = 0\r\n"
        "order = -5\r\n"
        "genre = Rock; Metal ;; Punk\r\n"
        "genre = Grunge\r\n"
        "exclude-artist = Nickelback\r\n"
        "jellyfin_playlist = Road Trip; Gym\r\n"
        "folder = Rock\\Classic\r\n"
        "match = exact\r\n"
        "library_source = Music; Vinyl\r\n"
        "colour = red\r\n"
        "this line is wrong\r\n"
        "local = maybe\r\n");
    CHECK(s.name == "Rock Radio");
    CHECK(s.shown_name() == "Rock Radio");
    CHECK(s.icon == "rock.png");
    CHECK(s.enabled);
    CHECK(s.shuffle == 0);
    CHECK(s.order == -5);
    CHECK((s.genre == std::vector<std::string>{"Rock", "Metal", "Punk", "Grunge"}));
    CHECK((s.not_artist == std::vector<std::string>{"Nickelback"}));
    CHECK((s.jellyfin_playlists == std::vector<std::string>{"Road Trip", "Gym"}));
    CHECK((s.folders == std::vector<std::string>{"Rock\\Classic"}));
    CHECK(s.exact);
    CHECK((s.jellyfin_libraries == std::vector<std::string>{"Music", "Vinyl"}));
    CHECK(s.local);   // "maybe" isn't a yes or a no: kept, and told
    CHECK(s.problems.size() == 3);
    CHECK(s.filters_songs());

    const auto d = fm::parse_station("Chill Out.INI", "");
    CHECK(d.shown_name() == "Chill Out");
    CHECK(d.enabled && d.local && d.jellyfin && d.shuffle == -1 && !d.exact);
    CHECK(!d.filters_songs());
    CHECK(d.problems.empty());

    const auto e = fm::parse_station("x.ini", "shuffle =\nenabled=0\nlocal=off\njellyfin=false");
    CHECK(e.shuffle == -1 && !e.enabled && !e.local && !e.jellyfin);

    // Every starter file reads without a problem; only Custom.ini is on.
    int on = 0;
    for (int i = 0; i < fm::kStarterStationCount; ++i) {
        const auto st = fm::parse_station(fm::kStarterStations[i].file, fm::kStarterStations[i].text);
        CHECK(st.problems.empty());
        if (st.enabled) ++on;
    }
    CHECK(on == 1);
    CHECK(std::strcmp(fm::kStarterStations[0].file, "Custom.ini") == 0);
}

void order_tests()
{
    std::vector<fm::StationConfig> all;
    for (int i = 0; i < 15; ++i) {
        fm::StationConfig s;
        s.file = "s" + std::string(i < 10 ? "0" : "") + std::to_string(i) + ".ini";
        s.enabled = i != 3;
        s.order = i == 14 ? -1 : 0;
        all.push_back(s);
    }
    std::vector<std::string> left;
    const auto w = fm::wheel_stations(all, &left);
    CHECK((int)w.size() == fm::kMaxWheelStations);
    CHECK(w[0].file == "s14.ini");   // lowest order first
    CHECK(w[1].file == "s00.ini");
    CHECK(w[3].file == "s02.ini");
    CHECK(w[4].file == "s04.ini");   // s03 is off
    CHECK(left.size() == 2);
}

void match_tests()
{
    CHECK(fm::value_matches("rock", "Indie Rock", false));
    CHECK(!fm::value_matches("rock", "Indie Rock", true));
    CHECK(fm::value_matches("INDIE ROCK", "indie rock", true));
    CHECK(fm::value_matches("The *", "The Beatles", false));
    CHECK(!fm::value_matches("The *", "Beatles, The", false));
    CHECK(fm::value_matches("*love*", "Crazy Little Thing Called Love", false));
    CHECK(fm::value_matches("19?0s", "1980s", false));
    CHECK(!fm::value_matches("", "anything", false));
    CHECK(!fm::value_matches("rock", "", false));

    CHECK(fm::folder_matches("Rock", "rock"));
    CHECK(fm::folder_matches("Rock", "Rock/Classic"));
    CHECK(fm::folder_matches("Rock\\Classic\\", "rock/classic"));
    CHECK(!fm::folder_matches("Rock", "Rockabilly"));
    CHECK(!fm::folder_matches("Rock/Classic", "Rock"));
    CHECK(fm::folder_matches("*/Live", "Rock/Live"));
    CHECK(fm::folder_matches("\\", ""));
}

void build_tests()
{
    std::vector<fm::LibrarySong> local = {
        {song("C:/m/Rock/a.mp3", "Highway", "AC/DC", "Back", {"Hard Rock"}), "Rock"},
        {song("C:/m/Rock/Classic/b.mp3", "Jingle Bell Rock", "Bobby Helms", "Xmas", {"Rock & Roll", "Holiday"}), "Rock/Classic"},
        {song("C:/m/Pop/c.mp3", "Snow Song", "Some Pop Act", "", {"Pop"}), "Pop"},
        {song("C:/m/d.mp3", "Untagged", "", "", {}), ""},
    };
    std::vector<fm::Track> jf_lib = {
        song("jellyfin-1", "Around the World", "Daft Punk", "Homework", {"Electronic"}, {"Daft Punk"}),
        song("jellyfin-2", "D.A.N.C.E.", "Justice", "Cross", {"Electronic", "Dance"}, {"Justice"}),
        song("jellyfin-3", "Thunderstruck", "AC/DC", "The Razors Edge", {"Rock"}, {"AC/DC"}),
        song("jellyfin-4", "Feat", "A, B", "", {"Pop"}, {"A", "B", "Album Artist"}),
    };
    jf_lib[0].library = "Music";
    jf_lib[1].library = "Music";
    jf_lib[2].library = "Vinyl Rips";
    std::map<std::string, std::vector<fm::Track>> jf_lists = {
        {"road trip", {jf_lib[2], jf_lib[0]}},
    };

    fm::StationConfig all;   // no filters: everything, local songs first
    CHECK((ids(fm::station_tracks(all, local, &jf_lib, jf_lists)) ==
           std::vector<std::string>{"C:/m/Rock/a.mp3", "C:/m/Rock/Classic/b.mp3", "C:/m/Pop/c.mp3", "C:/m/d.mp3",
                                    "jellyfin-1", "jellyfin-2", "jellyfin-3", "jellyfin-4"}));
    CHECK(fm::station_tracks(all, local, nullptr, jf_lists).size() == 4);   // Jellyfin not read yet

    fm::StationConfig rock;
    rock.genre = {"rock"};
    rock.not_genre = {"holiday"};
    CHECK((ids(fm::station_tracks(rock, local, &jf_lib, jf_lists)) ==
           std::vector<std::string>{"C:/m/Rock/a.mp3", "jellyfin-3"}));

    fm::StationConfig holiday;   // any title value is enough
    holiday.title = {"Jingle", "Snow"};
    holiday.jellyfin = false;
    CHECK((ids(fm::station_tracks(holiday, local, &jf_lib, jf_lists)) ==
           std::vector<std::string>{"C:/m/Rock/Classic/b.mp3", "C:/m/Pop/c.mp3"}));

    fm::StationConfig both;   // several keys: each has to match
    both.title = {"Jingle", "Snow"};
    both.genre = {"Pop"};
    CHECK((ids(fm::station_tracks(both, local, &jf_lib, jf_lists)) == std::vector<std::string>{"C:/m/Pop/c.mp3"}));

    fm::StationConfig folder;   // folder limits local songs only
    folder.folders = {"Rock"};
    folder.jellyfin = false;
    CHECK((ids(fm::station_tracks(folder, local, &jf_lib, jf_lists)) ==
           std::vector<std::string>{"C:/m/Rock/a.mp3", "C:/m/Rock/Classic/b.mp3"}));

    fm::StationConfig exact;
    exact.artist = {"daft punk", "JUSTICE"};
    exact.exact = true;
    exact.local = false;
    CHECK((ids(fm::station_tracks(exact, local, &jf_lib, jf_lists)) == std::vector<std::string>{"jellyfin-1", "jellyfin-2"}));

    fm::StationConfig album_artist;   // each artist on its own, and the album artist
    album_artist.artist = {"Album Artist"};
    album_artist.exact = true;
    CHECK((ids(fm::station_tracks(album_artist, local, &jf_lib, jf_lists)) == std::vector<std::string>{"jellyfin-4"}));

    fm::StationConfig vinyl;   // library_source: library songs from those libraries only (case ignored, * works)
    vinyl.local = false;
    vinyl.jellyfin_libraries = {"vinyl rips"};
    CHECK((ids(fm::station_tracks(vinyl, local, &jf_lib, jf_lists)) == std::vector<std::string>{"jellyfin-3"}));
    vinyl.jellyfin_libraries = {"Vinyl*", "music"};
    CHECK((ids(fm::station_tracks(vinyl, local, &jf_lib, jf_lists)) ==
           std::vector<std::string>{"jellyfin-1", "jellyfin-2", "jellyfin-3"}));
    vinyl.jellyfin_libraries = {"Music"};
    vinyl.jellyfin_playlists = {"road trip"};   // playlists are taken as they are
    CHECK((ids(fm::station_tracks(vinyl, local, &jf_lib, jf_lists)) == std::vector<std::string>{"jellyfin-3", "jellyfin-1"}));

    fm::StationConfig road;   // a playlist, in its order; another playlist not read yet gives nothing
    road.local = false;
    road.jellyfin_playlists = {"Road TRIP", "Gym"};
    CHECK((ids(fm::station_tracks(road, local, &jf_lib, jf_lists)) == std::vector<std::string>{"jellyfin-3", "jellyfin-1"}));
    CHECK(!fm::station_jellyfin_ready(road, true, jf_lists));
    road.jellyfin_playlists = {"road trip"};
    CHECK(fm::station_jellyfin_ready(road, false, jf_lists));
    CHECK(!fm::station_jellyfin_ready(all, false, jf_lists));
    CHECK(fm::station_jellyfin_ready(all, true, jf_lists));
    CHECK(fm::station_jellyfin_ready(holiday, false, jf_lists));

    std::vector<fm::StationConfig> st = {all, road, holiday};
    st[1].jellyfin_playlists = {"Road Trip", "Gym"};
    st.push_back(st[1]);
    st.back().jellyfin_playlists = {"gym", "Chill"};
    const auto w = fm::jellyfin_wants(st);
    CHECK(w.library);
    CHECK((w.playlists == std::vector<std::string>{"Road Trip", "Gym", "Chill"}));
    CHECK(!fm::jellyfin_wants({holiday, road}).library);
}

void genre_tests()
{
    std::vector<std::string> g;
    fm::split_genres("(17)(31)Rock", g);
    CHECK((g == std::vector<std::string>{"Rock", "Trance"}));
    g.clear();
    fm::split_genres("Rock; Pop/Funk | Jazz", g);
    CHECK((g == std::vector<std::string>{"Rock", "Pop", "Funk", "Jazz"}));
    g.clear();
    fm::split_genres("13", g);
    CHECK((g == std::vector<std::string>{"Pop"}));
    g.clear();
    fm::split_genres("(RX)", g);
    CHECK((g == std::vector<std::string>{"Remix"}));
    g.clear();
    fm::split_genres("((Weird) Genre", g);
    CHECK((g == std::vector<std::string>{"(Weird) Genre"}));
    g.clear();
    fm::split_genres("999", g);
    CHECK((g == std::vector<std::string>{"999"}));
}

// A small MP3-like file: an ID3v2.3 tag with title, artist, album and genre, then an ID3v1 tag.
void tag_file_tests(const char* dir)
{
    auto frame = [](const char* id, const std::string& text) {
        std::string body = std::string(1, '\0') + text;   // Latin-1
        std::string f(id, 4);
        const uint32_t n = (uint32_t)body.size();
        f += char(n >> 24); f += char(n >> 16); f += char(n >> 8); f += char(n);
        f += std::string(2, '\0');
        return f + body;
    };
    std::string frames = frame("TIT2", "Song") + frame("TPE1", "Band") + frame("TALB", "Record") + frame("TCON", "(9)Grindcore");
    std::string tag = "ID3";
    tag += char(3); tag += char(0); tag += char(0);
    const uint32_t n = (uint32_t)frames.size();
    tag += char(n >> 21 & 0x7F); tag += char(n >> 14 & 0x7F); tag += char(n >> 7 & 0x7F); tag += char(n & 0x7F);
    tag += frames;
    std::string v1(128, '\0');
    memcpy(&v1[0], "TAG", 3);
    memcpy(&v1[63], "Other Album", 11);
    v1[127] = (char)17;
    const std::string path = std::string(dir) + "/stations_test_tags.mp3";
    FILE* f = std::fopen(path.c_str(), "wb");
    CHECK(f != nullptr);
    if (!f) return;
    const std::string data = tag + std::string(64, '\0') + v1;
    std::fwrite(data.data(), 1, data.size(), f);
    std::fclose(f);
    f = std::fopen(path.c_str(), "rb");
    fm::TrackTags t;
    CHECK(fm::read_tags(f, t));
    std::fclose(f);
    std::remove(path.c_str());
    CHECK(t.title == "Song");
    CHECK(t.artist == "Band");
    CHECK(t.album == "Record");   // ID3v2 wins over ID3v1
    CHECK((t.genres == std::vector<std::string>{"Metal", "Grindcore"}));

    // ID3v1 only.
    const std::string path1 = std::string(dir) + "/stations_test_v1.mp3";
    f = std::fopen(path1.c_str(), "wb");
    if (!f) return;
    std::string only(64, '\0');
    std::string v = v1;
    memcpy(&v[3], "Title One", 9);
    only += v;
    std::fwrite(only.data(), 1, only.size(), f);
    std::fclose(f);
    f = std::fopen(path1.c_str(), "rb");
    fm::TrackTags t1;
    CHECK(fm::read_tags(f, t1));
    std::fclose(f);
    std::remove(path1.c_str());
    CHECK(t1.title == "Title One");
    CHECK(t1.album == "Other Album");
    CHECK((t1.genres == std::vector<std::string>{"Rock"}));
}

// The music folder's songs with their tags, and the cache that keeps them between sessions.
void library_tests(const char* dir)
{
    namespace fs = std::filesystem;
    const fs::path root = fs::path(dir) / "library_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root / "music" / "Rock" / "Classic");
    fs::create_directories(root / "elsewhere" / "Linked");
    auto v1 = [](const std::string& title, const std::string& artist, int genre) {
        std::string t(128, '\0');
        memcpy(&t[0], "TAG", 3);
        memcpy(&t[3], title.data(), title.size());
        memcpy(&t[33], artist.data(), artist.size());
        t[127] = (char)genre;
        return std::string(64, '\0') + t;
    };
    auto put = [](const fs::path& p, const std::string& data) { std::ofstream(p, std::ios::binary) << data; };
    put(root / "music" / "Rock" / "Classic" / "a.mp3", v1("Highway", "AC, DC", 17));
    put(root / "music" / "untagged song.mp3", std::string(200, '\0'));
    put(root / "elsewhere" / "Linked" / "b.mp3", v1("Far", "Away", 13));
    const std::vector<fs::path> files = {root / "music" / "Rock" / "Classic" / "a.mp3", root / "music" / "untagged song.mp3",
                                         root / "elsewhere" / "Linked" / "b.mp3"};
    const fs::path cache_file = root / "cache" / "tags.txt";

    fm::TagCache cache;
    cache.load(cache_file);   // missing: nothing
    auto songs = fm::library_songs(root / "music", files, cache);
    CHECK(songs.size() == 3);
    if (songs.size() != 3) return;
    CHECK(cache.files_read() == 3);
    CHECK(songs[0].track.title == "Highway" && songs[0].track.artist == "AC, DC");
    CHECK((songs[0].track.artists == std::vector<std::string>{"AC", "DC"}));
    CHECK((songs[0].track.genres == std::vector<std::string>{"Rock"}));
    CHECK(songs[0].folder == "Rock/Classic");
    CHECK(songs[0].track.id == fm::path_utf8(files[0]) && songs[0].track.file == files[0].wstring());
    CHECK(songs[1].track.title == "untagged song" && songs[1].folder.empty() && songs[1].track.artist.empty());
    CHECK(songs[2].folder == "Linked" && songs[2].track.title == "Far");
    CHECK(cache.save(cache_file));

    // The next session: nothing is read again.
    fm::TagCache again;
    again.load(cache_file);
    CHECK(again.size() == 3);
    auto songs2 = fm::library_songs(root / "music", files, again);
    CHECK(again.files_read() == 0);
    CHECK(songs2.size() == 3 && songs2[0].track.title == "Highway" && songs2[0].track.genres == songs[0].track.genres &&
          songs2[2].track.artist == "Away");

    // A changed song is read again; a song that has gone leaves the cache.
    put(root / "music" / "Rock" / "Classic" / "a.mp3", "x" + v1("Highway to Somewhere", "AC, DC", 17));
    fm::TagCache third;
    third.load(cache_file);
    auto songs3 = fm::library_songs(root / "music", {files[0], files[1]}, third);
    CHECK(third.files_read() == 1);
    CHECK(songs3.size() == 2 && songs3[0].track.title == "Highway to Somewhere");
    CHECK(third.save(cache_file));
    fm::TagCache fourth;
    fourth.load(cache_file);
    CHECK(fourth.size() == 2);

    // A station built from them.
    std::vector<fm::Track> none;
    fm::StationConfig rock;
    rock.genre = {"rock"};
    auto tracks = fm::station_tracks(rock, songs3, &none, {});
    CHECK(tracks.size() == 1 && tracks[0].title == "Highway to Somewhere");
    fs::remove_all(root, ec);
}

void icon_tests()
{
    const std::string st = "C:\\Radio\\stations", radio = "C:\\Radio";
    // No icon=: a picture named like the file, in the stations folder.
    auto c = fm::station_icon_candidates(fm::parse_station("Rock Radio.ini", ""), st, radio);
    CHECK(!c.empty() && c[0] == st + "\\Rock Radio.png");
    CHECK(c.size() == std::size(fm::kPictureExtensions) + 1 && c.back() == st + "\\Rock Radio");   // last: no extension
    // icon= with an extension: the stations folder, then the radio folder.
    c = fm::station_icon_candidates(fm::parse_station("a.ini", "icon = logos/Rock.PNG"), st, radio);
    CHECK(c.size() == 2 && c[0] == st + "\\logos\\Rock.PNG" && c[1] == radio + "\\logos\\Rock.PNG");
    // A full path as it is.
    c = fm::station_icon_candidates(fm::parse_station("a.ini", "icon = D:\\Pics\\rocket.jpg"), st, radio);
    CHECK(c.size() == 1 && c[0] == "D:\\Pics\\rocket.jpg");
    c = fm::station_icon_candidates(fm::parse_station("a.ini", "icon = \\\\nas\\pics\\r.webp"), st, radio);
    CHECK(c.size() == 1 && c[0] == "\\\\nas\\pics\\r.webp");
    // No extension: each picture extension, then the name as it is, in both folders.
    c = fm::station_icon_candidates(fm::parse_station("a.ini", "icon = rocket"), st, radio);
    CHECK(c.size() == 2 * (std::size(fm::kPictureExtensions) + 1));
    CHECK(c[0] == st + "\\rocket.png" && c.back() == radio + "\\rocket");
    // Quotes are taken off by the parser; an icon of only slashes is no icon.
    c = fm::station_icon_candidates(fm::parse_station("a.ini", "icon = \"My Logo.gif\""), st, radio);
    CHECK(c.size() == 2 && c[0] == st + "\\My Logo.gif");
    c = fm::station_icon_candidates(fm::parse_station("a.ini", "icon = //"), st, radio);
    CHECK(c.empty());
}

void menu_edit_tests()
{
    const std::string text =
        "\xEF\xBB\xBF; my station\r\n"
        "Name = Rock Radio\r\n"
        "genre = Rock; Metal\r\n"
        "; a note about genres\r\n"
        "Genres = Punk\r\n"
        "logo = rock.png\r\n"
        "shuffle = 0\r\n"
        "not_artist = Nickelback\r\n";
    auto v = fm::station_menu_values("Rock.ini", text);
    CHECK(v.at("st_name") == "Rock Radio" && v.at("st_genre") == "Rock; Metal; Punk" && v.at("st_icon") == "rock.png");
    CHECK(v.at("st_shuffle") == "0" && v.at("st_enabled") == "1" && v.at("st_local") == "1");
    CHECK(v.at("st_not_artist") == "Nickelback" && v.at("st_match") == "contains" && v.at("st_order") == "0");
    CHECK(v.at("st_title").empty() && v.size() == 21);
    CHECK(v.at("st_dj").empty() && v.at("st_dj_every") == "3");
    // The DJ keys.
    {
        auto d = fm::parse_station("Talk.ini", "dj = Bandit.ini\ndj_every = 5\n");
        CHECK(d.dj == "Bandit" && d.dj_every == 5 && d.problems.empty());
        d = fm::parse_station("Talk.ini", "dj = ..\\secret\ndj_every = 0\ndj_every = lots\n");
        CHECK(d.dj.empty() && d.dj_every == 3 && d.problems.size() == 3);
        CHECK(fm::station_menu_values("Talk.ini", "DJ = \"Rex\"\ndj_every=2").at("st_dj") == "Rex");
        CHECK(fm::station_menu_edit("name = x\r\n", "st_dj", "Bandit") == "name = x\r\ndj = Bandit\r\n");
        CHECK(fm::station_menu_edit("dj = Rex\ndj_every = 2\n", "st_dj_every", "4") == "dj = Rex\ndj_every = 4\n");
        const auto n = fm::parse_station("New Station.ini", fm::new_station_text("New Station", 10));
        CHECK(n.problems.empty() && n.dj.empty() && n.dj_every == 3);
    }
    // The key's first line takes the value, its other lines go; comments and other keys stay.
    std::string e = fm::station_menu_edit(text, "st_genre", " Jazz ;; Blues ;");
    CHECK(e == "\xEF\xBB\xBF; my station\r\nName = Rock Radio\r\ngenre = Jazz; Blues\r\n; a note about genres\r\n"
               "logo = rock.png\r\nshuffle = 0\r\nnot_artist = Nickelback\r\n");
    CHECK(fm::station_menu_values("Rock.ini", e).at("st_genre") == "Jazz; Blues");
    // Another spelling of the key is kept as it is written.
    e = fm::station_menu_edit(text, "st_icon", "new.png");
    CHECK(e.find("logo = new.png\r\n") != std::string::npos && e.find("rock.png") == std::string::npos);
    // shuffle: default writes it empty.
    e = fm::station_menu_edit(text, "st_shuffle", "default");
    CHECK(e.find("shuffle = \r\n") != std::string::npos && fm::station_menu_values("Rock.ini", e).at("st_shuffle") == "default");
    // A key the file doesn't have goes at the end, with the file's line ending.
    e = fm::station_menu_edit(text, "st_artist", "AC/DC");
    CHECK(e == text + "artist = AC/DC\r\n");
    e = fm::station_menu_edit("name = x\nmatch = exact", "st_title", "Love");
    CHECK(e == "name = x\nmatch = exact\ntitle = Love\n");
    // A BOM on the key's own line stays in front of it.
    e = fm::station_menu_edit("\xEF\xBB\xBFname = a\r\n", "st_name", "b");
    CHECK(e == "\xEF\xBB\xBFname = b\r\n");
    CHECK(fm::station_menu_values("x.ini", e).at("st_name") == "b");
    // Unknown keys change nothing; an empty file gets CRLF.
    CHECK(fm::station_menu_edit(text, "volume", "1") == text);
    CHECK(fm::station_menu_edit("", "st_enabled", "0") == "enabled = 0\r\n");
    // A new station's file reads back as every song, on, at its order.
    const auto n = fm::parse_station("New Station.ini", fm::new_station_text(" Late Night ", 40));
    CHECK(n.name == "Late Night" && n.enabled && n.order == 40 && n.local && n.jellyfin && n.problems.empty());
    CHECK(!n.filters_songs() && n.shuffle == -1 && !n.exact);
    // The list order: order, then file name, the ones that are off too.
    std::vector<fm::StationConfig> all = {fm::parse_station("b.ini", "order = 5"),
                                          fm::parse_station("a.ini", "order = 5\nenabled = 0"),
                                          fm::parse_station("z.ini", "order = -1")};
    const auto sorted = fm::sorted_stations(all);
    CHECK(sorted.size() == 3 && sorted[0].file == "z.ini" && sorted[1].file == "a.ini" && sorted[2].file == "b.ini");
}

} // namespace

int main(int argc, char** argv)
{
    // CI passes a fresh path: make it before the file tests write into it.
    const char* dir = argc > 1 ? argv[1] : ".";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    parse_tests();
    order_tests();
    match_tests();
    build_tests();
    genre_tests();
    icon_tests();
    menu_edit_tests();
    tag_file_tests(dir);
    library_tests(dir);
    std::printf("stations: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
