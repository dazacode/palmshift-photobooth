// Palmshift Photo Booth (Keystone mod dazacode.palmshift-photobooth).
// Copyright (C) 2026 dazacode. GPL-3.0-or-later (see LICENSE): built on the trainer engine of
// ScriptHook VI (https://github.com/modpapi/scripthook-vi), (C) modpapi, in src/trainer/, unchanged.
// src/catalog.inc is Palmshift's car list (MIT, (C) 2026 Marco Morra, see LICENSE-PALMSHIFT).
//
// Palmshift shows illustrations until a photo of each car is in <VISE>\palmshift\photos\<id>.jpg.
// F7 starts the booth: for every car without a photo it spawns the car a few metres in front of
// the player, turns it to a three-quarter view, hides the player, takes a picture of the middle of
// the game window, and removes the car. F7 again stops it. Stand on open, flat ground, with the
// camera behind the player and nothing in front. Photos stay on this PC; delete one to retake it.

#include "trainer/trainer.hpp"
#include <shvi/platform.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace A = shvi::nativedb::all;

namespace {

struct Car { const char* id; const char* name; const char* make; const char* cls; int price; };
const Car kCars[] = {
#include "catalog.inc"
};

std::atomic<bool> g_toggle{false};
void OnKey(std::uint32_t vk, int isDown, void*) {
    if (vk == VK_F7 && isDown) g_toggle = true;
}

std::uint32_t NowMs() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void Log(const std::string& s) { shvi::api()->log(("photobooth: " + s).c_str()); }
void Notify(const std::string& s) {
    Log(s);
    if (SHVI_API_HAS(shvi::api(), notify)) shvi::api()->notify(s.c_str(), 0);
}

bool IsFile(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
std::wstring Wide(const char* s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

// <game>\mods\<VISE mod>\palmshift\photos\: the mods folder is the first "mods" above this plugin
// (Keystone hands it to ScriptHook VI at <game>\mods\<ScriptHook VI mod>\shvi\plugins\), and the
// VISE mod is the one with vise_core.dll and Palmshift's plugin folder.
std::wstring PhotosDir() {
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), self, MAX_PATH);
    std::wstring d(self);
    for (;;) {
        size_t s = d.find_last_of(L'\\');
        if (s == std::wstring::npos) return L"";
        d.resize(s);
        size_t t = d.find_last_of(L'\\');
        if (t != std::wstring::npos && _wcsicmp(d.c_str() + t + 1, L"mods") == 0) break;
    }
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring found;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.') continue;
        std::wstring m = d + L"\\" + fd.cFileName;
        if (IsFile(m + L"\\vise_core.dll") && IsFile(m + L"\\plugins\\palmshift.asi")) { found = m; break; }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return found.empty() ? L"" : found + L"\\palmshift\\photos";
}

bool HasPhoto(const std::wstring& dir, const char* id) {
    std::wstring b = dir + L"\\" + Wide(id);
    return IsFile(b + L".jpg") || IsFile(b + L".jpeg") || IsFile(b + L".png");
}

HWND GameWindow() {
    struct Best { HWND h = nullptr; long area = 0; } best;
    EnumWindows([](HWND h, LPARAM p) -> BOOL {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid != GetCurrentProcessId() || !IsWindowVisible(h)) return TRUE;
        RECT r;
        GetClientRect(h, &r);
        long a = (r.right - r.left) * (r.bottom - r.top);
        auto* b = reinterpret_cast<Best*>(p);
        if (a > b->area) { b->area = a; b->h = h; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&best));
    return best.h;
}

int JpegClsid(CLSID* out) {
    UINT n = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&n, &size);
    if (!size) return -1;
    std::vector<unsigned char> buf(size);
    auto* codecs = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(n, size, codecs);
    for (UINT i = 0; i < n; ++i)
        if (wcscmp(codecs[i].MimeType, L"image/jpeg") == 0) { *out = codecs[i].Clsid; return 0; }
    return -1;
}

// The middle of the game window, as Palmshift's cards show it (about 1.85 : 1), from the screen as
// Windows composes it: the game must be the window on top, in windowed or borderless mode.
bool Capture(const std::wstring& file) {
    HWND game = GameWindow();
    if (!game) return false;
    RECT c;
    GetClientRect(game, &c);
    POINT o{0, 0};
    ClientToScreen(game, &o);
    const int gw = c.right, gh = c.bottom;
    const int w = gw * 56 / 100, h = static_cast<int>(w / 1.85f);
    const int x = o.x + (gw - w) / 2, y = o.y + gh * 50 / 100 - h / 2;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    BOOL ok = BitBlt(mem, 0, 0, w, h, screen, x, y, SRCCOPY | CAPTUREBLT);
    SelectObject(mem, old);
    bool saved = false;
    if (ok) {
        Gdiplus::Bitmap image(bmp, nullptr);
        CLSID jpeg;
        if (JpegClsid(&jpeg) == 0) {
            Gdiplus::EncoderParameters ep{};
            ULONG quality = 90;
            ep.Count = 1;
            ep.Parameter[0].Guid = Gdiplus::EncoderQuality;
            ep.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
            ep.Parameter[0].NumberOfValues = 1;
            ep.Parameter[0].Value = &quality;
            saved = image.Save(file.c_str(), &jpeg, &ep) == Gdiplus::Ok;
        }
    }
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return saved;
}

void WaitMs(trainer::Trainer& t, std::uint32_t ms) {
    for (std::uint32_t end = NowMs() + ms; NowMs() < end;) {
        t.Tick();
        shvi::wait(0);
    }
}

void Remove(trainer::Ref r) {
    if (!trainer::Valid(r)) return;
    A::FREEZE_ENTITY_POSITION(r, false);
    trainer::Ref held = r;
    A::DELETE_ENTITY(shvi_p2u(&held));
}

// One pass over the catalog. Returns early when F7 is pressed again.
void RunBooth(trainer::Trainer& t, const std::wstring& dir) {
    CreateDirectoryW((dir.substr(0, dir.find_last_of(L'\\'))).c_str(), nullptr);
    CreateDirectoryW(dir.c_str(), nullptr);
    int todo = 0;
    for (const Car& c : kCars) todo += HasPhoto(dir, c.id) ? 0 : 1;
    if (!todo) { Notify("Photo booth: every car already has a photo"); return; }
    Notify("Photo booth: " + std::to_string(todo) + " car(s) to photograph. F7 stops.");

    t.Tick();
    trainer::Ref ped = t.Context().ped;
    if (!trainer::Valid(ped)) return;
    trainer::Vec3 at = A::GET_ENTITY_COORDS(ped, true);
    trainer::Vec3 fwd = A::GET_ENTITY_FORWARD_VECTOR(ped);
    float heading = A::GET_ENTITY_HEADING(ped);
    A::SET_ENTITY_VISIBLE(ped, false);
    A::FREEZE_ENTITY_POSITION(ped, true);

    const trainer::Vec3 spot = trainer::V(at.x + fwd.x * 6.5f, at.y + fwd.y * 6.5f, at.z);
    const float carHeading = heading + 1.92f;  // radians: side on, nose a little towards the camera
    int done = 0, failed = 0;
    for (const Car& c : kCars) {
        if (g_toggle.exchange(false)) { Notify("Photo booth stopped"); break; }
        if (HasPhoto(dir, c.id)) continue;
        trainer::Ref before = t.LastSpawned();
        if (!t.SpawnNearby("spawn.vehicle", c.id)) { ++failed; Log(std::string("cannot spawn ") + c.id); continue; }
        trainer::Ref car{};
        for (std::uint32_t end = NowMs() + 10000; NowMs() < end;) {
            t.Tick();
            trainer::Ref now = t.LastSpawned();
            if (trainer::Valid(now) && (now.lo != before.lo || now.hi != before.hi)) { car = now; break; }
            shvi::wait(0);
        }
        if (!trainer::Valid(car)) { ++failed; Log(std::string("no car appeared for ") + c.id); continue; }
        A::SET_ENTITY_COORDS(car, spot, false, false, false, false, -1.0f);
        A::SET_ENTITY_HEADING(car, carHeading);
        A::SET_VEHICLE_ON_GROUND_PROPERLY(car, true, 0, false);
        WaitMs(t, 400);
        A::FREEZE_ENTITY_POSITION(car, true);
        WaitMs(t, 1200);  // let it settle and its textures load
        std::wstring file = dir + L"\\" + Wide(c.id) + L".jpg";
        if (Capture(file)) ++done;
        else { ++failed; Log(std::string("could not take the photo of ") + c.id); }
        Remove(car);
        WaitMs(t, 300);
    }
    A::FREEZE_ENTITY_POSITION(ped, false);
    A::SET_ENTITY_VISIBLE(ped, true);
    Notify("Photo booth: " + std::to_string(done) + " photo(s) taken" + (failed ? ", " + std::to_string(failed) + " failed" : "") +
           ". Close and reopen Palmshift to see them.");
}

void ScriptMain(void*) {
    trainer::Trainer t;
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &in, nullptr);
    std::wstring dir = PhotosDir();
    if (dir.empty()) Log("Palmshift (in a VISE mod) not found: nothing to do");
    else Log("ready: F7 photographs the cars without a photo");
    std::uint32_t lastRefresh = 0;
    for (;;) {
        std::uint32_t now = NowMs();
        if (now - lastRefresh > 2000) { lastRefresh = now; t.Refresh(); }
        t.Tick();
        if (g_toggle.exchange(false)) {
            if (dir.empty()) Notify("Photo booth: Palmshift is not installed");
            else RunBooth(t, dir);
        }
        shvi::wait(0);
    }
}

}  // namespace

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* a) {
    if (!shvi_api_compatible(a)) return SHVI_E_ABI_MISMATCH;
    shvi::api() = a;
    int rc = a->keyboard_register(&OnKey, nullptr);
    if (rc != SHVI_OK) return rc;
    return a->script_register(SHVI_THIS_MODULE, ScriptMain, nullptr);
}
