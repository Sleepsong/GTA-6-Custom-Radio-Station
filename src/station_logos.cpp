// station_logos.cpp  --  each station's logo on the wheel through VISE's pictures (see station_logos.hpp).
#include "station_logos.hpp"
#include "wheel_inject.hpp"

#include <vise.h>
#include <windows.h>
#include <wincodec.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace fm {

namespace {

// The start of VISE's game UI table, vise_gameui_api_v1 (core/include/vise/game_ui.hpp; the same layout in VISE
// 0.4 to 0.9), up to picture_bind. The table only grows at its end. The 32 entries from notice_show to
// radio_tile_set aren't used.
struct GameUi {
    uint32_t size, version, available, reserved;
    void* ctx;
    // One line of what each part of VISE's game UI can do here, e.g. "...; pictures=ready (verified 9 of 9,
    // override=ready); ...".
    vise_status_t (VISE_CALL* status)(void* ctx, const char** out_text);
    void* unused[32];
    vise_status_t (VISE_CALL* picture_load)(void* ctx, const char* path, const char* name, uint64_t* out_key);
    vise_status_t (VISE_CALL* picture_release)(void* ctx, uint64_t key);
    vise_status_t (VISE_CALL* picture_bind)(void* ctx, uint64_t asset_key, uint64_t picture_key);
};
static_assert(offsetof(GameUi, picture_load) == 0x18 + 33 * sizeof(void*), "VISE game UI table layout");
using GetGameUi = int (VISE_CALL*)(void* out_api, uint32_t api_size);

LogFn g_log = nullptr;
bool g_started = false;
// The pictures VISE shows on the wheel (issue #101: no DirectStorage hook where VISE can do this).
struct Picture {
    std::wstring source;     // the user's file; empty: the CUSTOM artwork inside this plugin
    std::wstring file;       // its square copy in VISE's scripts folder
    std::string name;        // VISE's name for it
    uint64_t asset = 0;      // the texture it answers for on the wheel
    int slot = -1;           // the station it is the logo of (-1: the default logo)
    uint64_t key = 0;        // loaded into VISE (0 = not yet)
    uint64_t bound = 0;      // shown: the picture bound to `asset` (the default logo), or the station's own key
    bool alias = false;      // true: answers a texture the game has (radio_mudclub) through picture_bind
    bool failed = false;     // can't be used; not tried again
};
std::vector<Picture> g_pics;   // [0] the default logo, then one per station with an icon
GameUi g_ui{};
bool g_ui_ok = false;
bool g_ui_off = false;       // this VISE has no pictures: the plugin's own logo hook takes over
bool g_override_ok = false;  // VISE answers the wheel with our pictures (its picture override is on)
double g_timer = 0, g_ui_wait = 0;
// How long the logos have waited for VISE (its game UI, its picture override, or a picture it keeps putting
// off), so a wait that doesn't end is said once in radio.log instead of leaving a blank or old logo unexplained.
double g_waited = 0;
bool g_said_waiting = false;
constexpr double kWaitTooLong = 60;

#define LOG(...) do { if (g_log) g_log(__VA_ARGS__); } while (0)

template <typename T> void release(T*& p) { if (p) { p->Release(); p = nullptr; } }

std::string utf8(const std::wstring& w)
{
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n : 0, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring trim(std::wstring s)
{
    while (!s.empty() && (s.back() == L' ' || s.back() == L'\t' || s.back() == L'\r' || s.back() == L'"')) s.pop_back();
    size_t a = 0;
    while (a < s.size() && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'"')) ++a;
    return s.substr(a);
}

// VISE's scripts folder: scripts_dir= in vise.ini beside vise_core.dll, "scripts" when it isn't set.
std::wstring scripts_folder(const std::wstring& root)
{
    std::wstring dir = L"scripts";
    if (FILE* f = _wfopen((root + L"\\vise.ini").c_str(), L"rb")) {
        char line[1024];
        while (fgets(line, sizeof line, f)) {
            std::string s(line);
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            const size_t eq = s.find('=');
            if (eq == std::string::npos) continue;
            std::string k = s.substr(0, eq);
            while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
            while (!k.empty() && (k.front() == ' ' || k.front() == '\t')) k.erase(k.begin());
            if (k != "scripts_dir") continue;
            const std::string v = s.substr(eq + 1);
            std::wstring w(v.size(), L'\0');
            w.resize(MultiByteToWideChar(CP_UTF8, 0, v.data(), (int)v.size(), w.data(), (int)w.size()));
            w = trim(w);
            if (!w.empty()) dir = w;
        }
        fclose(f);
    }
    return dir.size() > 1 && dir[1] == L':' ? dir : root + L"\\" + dir;
}

// The picture in `file` cut to a square from its middle (one that isn't 1:1 isn't squeezed), at most px wide, as
// JPEG bytes. Empty when it can't be read.
std::string square_jpeg(const std::wstring& file, int px, float quality)
{
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::string out;
    IWICImagingFactory* f = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICBitmapClipper* clip = nullptr;
    IWICBitmapScaler* scaler = nullptr;
    IWICFormatConverter* conv = nullptr;
    IStream* mem = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* fe = nullptr;
    IPropertyBag2* props = nullptr;
    UINT w = 0, h = 0;
    if (px > 0 &&
        SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) &&
        SUCCEEDED(f->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&w, &h)) && w && h) {
        const UINT side = std::min(w, h);
        const WICRect middle{(INT)((w - side) / 2), (INT)((h - side) / 2), (INT)side, (INT)side};
        const UINT to = std::min<UINT>(side, (UINT)px);
        WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
        if (SUCCEEDED(f->CreateBitmapClipper(&clip)) && SUCCEEDED(clip->Initialize(frame, &middle)) &&
            SUCCEEDED(f->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(clip, to, to, WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(f->CreateFormatConverter(&conv)) &&
            SUCCEEDED(conv->Initialize(scaler, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0,
                                       WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &mem)) &&
            SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(mem, WICBitmapEncoderNoCache)) && SUCCEEDED(enc->CreateNewFrame(&fe, &props))) {
            PROPBAG2 opt{};
            opt.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
            VARIANT v;
            VariantInit(&v);
            v.vt = VT_R4;
            v.fltVal = quality;
            props->Write(1, &opt, &v);
            HGLOBAL g = nullptr;
            STATSTG st{};
            if (SUCCEEDED(fe->Initialize(props)) && SUCCEEDED(fe->SetSize(to, to)) && SUCCEEDED(fe->SetPixelFormat(&fmt)) &&
                IsEqualGUID(fmt, GUID_WICPixelFormat24bppBGR) && SUCCEEDED(fe->WriteSource(conv, nullptr)) &&
                SUCCEEDED(fe->Commit()) && SUCCEEDED(enc->Commit()) && SUCCEEDED(GetHGlobalFromStream(mem, &g)) &&
                SUCCEEDED(mem->Stat(&st, STATFLAG_NONAME)))
                if (const void* p = GlobalLock(g)) {
                    out.assign((const char*)p, (size_t)st.cbSize.QuadPart);
                    GlobalUnlock(g);
                }
        }
    }
    release(props); release(fe); release(enc); release(mem); release(conv); release(scaler); release(clip);
    release(frame); release(dec); release(f);
    if (SUCCEEDED(init)) CoUninitialize();
    return out;
}

// A station's own picture can't be shown: its wheel record goes back to the default logo.
void give_up(Picture& p)
{
    p.failed = true;
    if (p.slot >= 0) wheel_set_logo(p.slot, 0);
}

void all_off()
{
    g_ui_off = true;
    for (Picture& p : g_pics) give_up(p);
}

// The word after `key=` in VISE's status line ("ready", "symbols_ok", "unavailable"...); "" when it isn't there
// (VISE versions before the picture override don't say).
std::string status_word(const std::string& status, const char* key)
{
    const std::string k = std::string(key) + "=";
    for (size_t at = status.find(k); at != std::string::npos; at = status.find(k, at + 1)) {
        if (at > 0 && status[at - 1] != ' ' && status[at - 1] != ';' && status[at - 1] != ',' && status[at - 1] != '(')
            continue;
        size_t end = at + k.size();
        while (end < status.size() && status[end] != ')' && status[end] != ';' && status[end] != ',' && status[end] != ' ')
            ++end;
        return status.substr(at + k.size(), end - at - k.size());
    }
    return {};
}

std::string vise_status()
{
    const char* text = nullptr;
    if (!g_ui.status || g_ui.status(g_ui.ctx, &text) != VISE_OK || !text) return {};
    return text;
}

// A wait for VISE that goes on: said once, after a minute.
void waited(const char* what)
{
    g_waited += 0.25;
    if (g_waited < kWaitTooLong || g_said_waiting) return;
    g_said_waiting = true;
    LOG("logo: still waiting after a minute: %s. Stations show the default logo until then; vise.log (beside "
        "vise_core.dll) says more on its lines starting \"game ui\"", what);
}

// The wheel shows a picture of ours only through VISE's picture override (VISE answers the texture the wheel asks
// for with our picture). VISE takes pictures and aliases without it, so without this check a station would wait
// for a picture that never shows: a blank tile. True when the logos can go on.
bool override_ready()
{
    if (g_override_ok) return true;
    const std::string status = vise_status();
    const std::string pictures = status_word(status, "pictures"), override = status_word(status, "override");
    if (override.empty() || override == "ready") {   // ready, or a VISE that doesn't say: try
        LOG("logo: VISE's pictures: %s, its picture override for the wheel: %s",
            pictures.empty() ? "(not said)" : pictures.c_str(), override.empty() ? "(not said)" : override.c_str());
        g_override_ok = true;
        g_waited = 0;
        g_said_waiting = false;
        return true;
    }
    if (pictures == "unavailable" || g_waited + 0.25 >= kWaitTooLong) {
        LOG("logo: VISE can't put pictures on the wheel in this game (pictures: %s, override: %s), so every station "
            "shows the default logo. vise.log (beside vise_core.dll) says why, on its line \"game ui: picture asset "
            "override not installed\" or \"game ui picture override\"; a newer VISE may fix it",
            pictures.empty() ? "(not said)" : pictures.c_str(), override.c_str());
        all_off();
        return false;
    }
    waited("VISE's picture override for the wheel isn't on yet");
    return false;
}

bool get_ui()
{
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const auto get = core ? reinterpret_cast<GetGameUi>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    if (!get) {
        LOG("logo: this VISE has no game UI pictures");
        all_off();
        return false;
    }
    GameUi ui{};
    if (!get(&ui, (uint32_t)sizeof ui)) {   // not published yet
        waited("VISE's game UI hasn't started");
        return false;
    }
    if (ui.version != 1 || ui.size < offsetof(GameUi, picture_bind) + sizeof ui.picture_bind || !ui.ctx ||
        !ui.picture_load || !ui.picture_release || !ui.picture_bind) {
        LOG("logo: this VISE can't show pictures on the wheel (VISE 0.4 or later can)");
        all_off();
        return false;
    }
    g_ui = ui;
    g_ui_ok = true;
    g_waited = 0;
    g_said_waiting = false;
    return true;
}

// The CUSTOM artwork inside this plugin (a PNG resource), written out so it can be cut square like a user's file.
bool write_bundled(const std::wstring& to)
{
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&write_bundled), &self))
        return false;
    const HRSRC info = FindResourceW(self, L"RADIO_DEFAULT_LOGO", MAKEINTRESOURCEW(10));   // RCDATA
    const HGLOBAL data = info ? LoadResource(self, info) : nullptr;
    const void* bytes = data ? LockResource(data) : nullptr;
    const DWORD size = info ? SizeofResource(self, info) : 0;
    if (!bytes || !size) return false;
    FILE* f = _wfopen(to.c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(bytes, 1, size, f) == size;
    ok = fclose(f) == 0 && ok;
    return ok;
}

// Loads one picture into VISE (once). True when it is loaded; a lasting failure marks it unusable.
bool load(Picture& p)
{
    if (p.key) return true;
    if (p.failed) return false;
    if (GetFileAttributesW(p.file.c_str()) == INVALID_FILE_ATTRIBUTES) {
        CreateDirectoryW(p.file.substr(0, p.file.find_last_of(L'\\')).c_str(), nullptr);
        std::wstring source = p.source;
        const std::wstring bundled = p.file + L".png";
        if (source.empty()) source = write_bundled(bundled) ? bundled : std::wstring{};
        // Square, cut from the middle: the wheel would squeeze a picture that isn't 1:1.
        const std::string jpeg = source.empty() ? std::string{} : square_jpeg(source, 256, 0.92f);
        if (p.source.empty()) DeleteFileW(bundled.c_str());
        bool written = false;
        if (!jpeg.empty())
            if (FILE* f = _wfopen(p.file.c_str(), L"wb")) {
                written = fwrite(jpeg.data(), 1, jpeg.size(), f) == jpeg.size();
                written = fclose(f) == 0 && written;
            }
        if (!written) {
            DeleteFileW(p.file.c_str());
            LOG(jpeg.empty() ? "logo: couldn't read the picture for %s" : "logo: couldn't put %s into VISE's scripts folder",
                p.name.c_str());
            give_up(p);
            return false;
        }
    }
    const vise_status_t st = g_ui.picture_load(g_ui.ctx, utf8(p.file).c_str(), p.name.c_str(), &p.key);
    if (st == VISE_OK && p.key) return true;
    p.key = 0;
    if (st == VISE_ERR_UNAVAILABLE) {   // not this moment, again next time
        waited(("VISE keeps putting off " + p.name).c_str());
    } else {
        LOG("logo: VISE didn't take %s (status %d%s)", p.name.c_str(), (int)st,
            st == VISE_ERR_OUT_OF_MEMORY ? ": its pictures are all in use" : "");
        give_up(p);
        DeleteFileW(p.file.c_str());
    }
    return false;
}

// Puts a loaded picture on the wheel.
void show(Picture& p)
{
    if (p.failed || !load(p) || p.bound == p.key) return;
    if (!p.alias) {
        // A station's own logo: its wheel record gets the picture's own key now that VISE has the picture (until
        // then it shows the default logo, so the wheel never asks for a texture nobody has), and VISE's picture
        // override answers the wheel with it. Nothing to bind.
        if (p.key != p.asset)
            LOG("logo: station %d's picture came back under key %016llX, not %016llX", p.slot + 1,
                (unsigned long long)p.key, (unsigned long long)p.asset);
        p.asset = p.key;
        wheel_set_logo(p.slot, p.key);
        LOG("logo: station %d's logo is ready (%s, key %016llX)", p.slot + 1, p.name.c_str(), (unsigned long long)p.key);
        p.bound = p.key;
        return;
    }
    const vise_status_t st = g_ui.picture_bind(g_ui.ctx, p.asset, p.key);
    if (st == VISE_ERR_UNAVAILABLE) return;
    if (st != VISE_OK) {
        LOG("logo: VISE couldn't put %s on the wheel (status %d)", p.name.c_str(), (int)st);
        give_up(p);
        if (p.slot < 0) g_ui_off = true;   // the default logo: the plugin's own hook takes over
        return;
    }
    LOG("logo: the default logo comes from VISE's pictures");
    p.bound = p.key;
}

} // namespace

uint64_t station_logo_asset(int slot)
{
    char name[32];
    snprintf(name, sizeof name, "gta6cr/station_%d", slot + 1);
    return ui_texture_key(name);
}

std::wstring vise_scripts_folder()
{
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    wchar_t path[MAX_PATH * 2] = {};
    const DWORD n = core ? GetModuleFileNameW(core, path, (DWORD)std::size(path)) : 0;
    if (!n || n >= std::size(path)) return {};
    const std::wstring file(path);
    return scripts_folder(file.substr(0, file.find_last_of(L"\\/")));
}

bool station_logos_start(LogFn log, const std::wstring& default_logo, const std::vector<std::wstring>& icons)
{
    g_log = log;
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    wchar_t path[MAX_PATH * 2] = {};
    if (!core || !GetProcAddress(core, "vise_core_get_gameui_api") || !GetModuleFileNameW(core, path, (DWORD)std::size(path)))
        return false;
    std::wstring root(path);
    root = root.substr(0, root.find_last_of(L"\\/"));
    const std::wstring dir = scripts_folder(root) + L"\\gta6-custom-radio-logo\\";
    g_pics.clear();
    Picture def;
    def.source = default_logo;
    def.file = dir + L"logo.jpg";
    def.name = "gta6cr_logo";
    def.asset = kCustomLogoAsset;
    def.alias = true;
    g_pics.push_back(def);
    for (size_t i = 0; i < icons.size() && i < (size_t)kMaxCustomSlots; ++i) {
        if (icons[i].empty()) continue;
        Picture p;
        p.source = icons[i];
        p.file = dir + L"station-" + std::to_wstring(i + 1) + L".jpg";
        // Named so that the picture's own key (VISE keys a picture by its name, as the game keys its textures) is
        // the texture the station's wheel record names. The game then finds the picture itself, in its texture
        // store, as it does a VISE phone app's icon; an alias for a texture the game doesn't have (what this did
        // before) showed nothing.
        p.name = "gta6cr/station_" + std::to_string(i + 1);
        p.asset = station_logo_asset((int)i);
        p.slot = (int)i;
        g_pics.push_back(p);
        // The station keeps the default logo until VISE has the picture (show).
    }
    // Made again from the user's pictures, which may have changed.
    for (const Picture& p : g_pics) DeleteFileW(p.file.c_str());
    g_ui_ok = g_ui_off = g_override_ok = false;
    g_waited = 0;
    g_said_waiting = false;
    g_started = true;
    return true;
}

bool station_logos_failed() { return g_started && g_ui_off; }

void station_logos_tick(double dt)
{
    if (!g_started || g_ui_off) return;
    g_timer -= dt;
    if (g_timer > 0) return;
    g_timer = 0.25;
    if (!g_ui_ok) {
        g_ui_wait -= 0.25;
        if (g_ui_wait > 0) return;
        g_ui_wait = 2.0;
        if (!get_ui()) return;
    }
    if (!override_ready()) return;
    for (Picture& p : g_pics) show(p);
}

void station_logos_stop()
{
    if (!g_started) return;
    g_started = false;
    if (!g_ui_ok) return;
    for (Picture& p : g_pics) {
        if (p.bound && !p.alias) {
            wheel_set_logo(p.slot, 0);   // back to the default logo before the picture goes
            p.bound = 0;
        }
        if (p.bound && g_ui.picture_bind(g_ui.ctx, p.asset, 0) == VISE_OK) p.bound = 0;
        for (int tries = 0; p.key && !p.bound && tries < 4; ++tries) {
            if (g_ui.picture_release(g_ui.ctx, p.key) != VISE_ERR_UNAVAILABLE) p.key = 0;
            else Sleep(50);
        }
        if (!p.key) DeleteFileW(p.file.c_str());
    }
}

} // namespace fm
