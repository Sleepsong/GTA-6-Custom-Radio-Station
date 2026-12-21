#pragma once
#include "menu_ui.hpp"
#include <array>
#include <cstdint>

namespace fm::menu {
struct NativeRow {
    enum Kind : unsigned { toggle, slider, action, choice };
    std::string id,tab,section,label,help;
    Kind kind;
    int current, maximum;
    bool enabled;
    uint32_t token;
    enum Flag : unsigned { reset=1, exact=2, child=4, focus=8, recording=16, typing=32, reset_all=64, pad_capture=256 };
    unsigned flags=0;
    // The event index stays nonnegative. Native meters display minimum+index.
    int minimum=0, step=1;
};

// Tick-owned model. Native items retain an index for the entire session.
// Never insert, remove or reorder items in response to a value change.
class NativePane {
public:
    void open(const Actions&);
    void close();
    void tab(unsigned);
    bool apply(unsigned row,int value,uint32_t token);
    // Native Accept, Back, Restore default and Restore all, respectively.
    bool command(unsigned event,unsigned row,uint32_t token);
    bool input(std::string text,bool erase=false,bool recorded=false);
    bool update(uint64_t now);
    bool active() const {return menu.visible();}
    std::string recording() const {return menu.capturing()?menu.capture_kind():"";}
    bool typing() const {return page==Page::value && menu.editing() && !menu.capturing() && menu.spec && menu.spec->kind!="pad" && menu.spec->kind!="key";}
    const auto& items() const {return rows;}
    void seed(); // Layout only, without loading a profile or opening any files.
private:
    Menu menu;
    using Entries=std::vector<std::pair<std::string,std::string>>;
    struct Library {
        Entries items;
        int index=0;
        LocalMove move;
        void cancel(){move={};}
        void load(Entries entries);
    } files;
    std::vector<NativeRow> rows;
    std::array<std::vector<const Field*>,6> pages;
    enum class Page { root, library, item, remove, value, stations, station, station_remove };
    Page page=Page::root;
    Page value_parent=Page::root;   // where Back from a value editor goes: a station's page, or the tab
    std::string return_id,focus_id;
    unsigned roots=0;
    void navigate(Page,std::string focus={});
    void back();
    void restore(const Field*,std::string);
    void context_rows();
    void load_library();
    void library_event(const std::string&);
    void station_rows();
    void station_event(const std::string&,int);
    bool open_station(const std::string& file,int list_index);
    bool station_page() const {return page==Page::stations || page==Page::station || page==Page::station_remove;}
    void draft_rows();
    void binding_rows(const Field&);
    void mark_input();
    void draft_event(const std::string&,int);
    void action(std::string,std::string,std::string,std::string,bool=true);
    uint32_t edit_token=1;
    uint64_t jellyfin_due=0;
    std::string feedback,jellyfin_seen;
    int current_tab=-1;
    int picker=0;
    bool fine=false,review=false;
    void layout();
    void refresh();
    void cancel();
    void select_edit(const Field&);
    void add(int,const std::string&,const std::string&,std::string,std::string,
             NativeRow::Kind,int,int,bool);
};
} // namespace fm::menu
