#pragma once
#include <windows.h>
#include <map>
#include <set>
#include <vector>
#include <mutex>
#include <unordered_map>
#include <algorithm>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <atomic>
#include <cmath>

// Shared host behavior. Original game simulation clocks remain in their own runtimes.
static std::map<std::string, std::string> sjc_settings;
static std::map<std::string, std::string, std::less<>> sjc_english;
// "~"-prefixed dictionary keys: substring rules, applied longest first.
static std::vector<std::pair<std::string, std::string>> sjc_substrings;
static std::atomic<bool> sjc_controller{false};
static std::atomic<bool> sjc_playstation{false};
static std::map<int, jint> sjc_sources;
static std::map<jint, int> sjc_held;
static int sjc_rate = 60;
static std::mutex sjc_settings_lock;
static Uint64 sjc_frame_deadline = 0;
static Uint64 sjc_presents = 0;
static std::atomic<Uint64> sjc_paints{0};
static std::atomic<Uint64> sjc_paint_ns{0};
static double sjc_tail_fps = 0;
static Uint64 sjc_started = 0;
static int sjc_base_w = CANVAS_W;
static int sjc_base_h = CANVAS_H;
static int sjc_present_width = CANVAS_W;
#include "sjc_midi.h"
#include "sjc_hd.h"

// Java exceptions that escape game code into the host are dropped, as the phone's VM would
// for paint/key callbacks. Weak: games still on pre-exception object sets lack the symbol.
jref sjc_take_pending() __attribute__((weak));
static void sjc_boundary(const char* where) {
    if (!sjc_take_pending) return;
    if (jref e = sjc_take_pending()) {
        auto* o = (J2MEObject*)e;
        std::cout << "[J2ME Exception] uncaught " << (o && o->class_name ? o->class_name : "?")
                  << " in " << where << std::endl;
    }
}

static std::string sjc_option(const std::string& key, const std::string& fallback) {
    std::lock_guard<std::mutex> guard(sjc_settings_lock);
    auto i = sjc_settings.find(key);
    return i == sjc_settings.end() ? fallback : i->second;
}

static void sjc_prepare() {
    // Thread.sleep maps to Sleep(); at the default 15.6 ms tick a sleep(20) took ~31 ms,
    // running timer-paced games at half speed. 1 ms matches the phones.
    timeBeginPeriod(1);
    {
        std::ifstream input("mods/english.sjc", std::ios::binary);
        char magic[4]{}; input.read(magic,4);
        uint32_t count=0;input.read((char*)&count,4);
        if(input && memcmp(magic,"SJC1",4)==0 && count<=4096) {
            for(uint32_t i=0;i<count&&input;i++) {
                uint32_t a=0,b=0;input.read((char*)&a,4);input.read((char*)&b,4);
                if(a>65536 || b>65536)break;
                std::string key(a,'\0'),value(b,'\0');
                input.read(key.data(),a);input.read(value.data(),b);
                if(input && !key.empty() && key[0]=='~') sjc_substrings.emplace_back(key.substr(1), std::move(value));
                else if(input)sjc_english.emplace(std::move(key),std::move(value));
            }
        }
    }
    std::sort(sjc_substrings.begin(), sjc_substrings.end(),
        [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    const wchar_t* root = _wgetenv(L"SJC_ROOT");
    if (root) {
        std::ifstream input(std::filesystem::path(root) / "settings.ini");
        std::string line;
        while (std::getline(input, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto equals = line.find('=');
            if (equals != std::string::npos) sjc_settings[line.substr(0, equals)] = line.substr(equals + 1);
        }
    }
    g_aspect_mode = sjc_option("presentation", "original") == "integer" ? 2 : 1;
    
    g_scale_mode = sjc_option("filter", "hd") == "nearest" ? 0 : 1;
    g_vsync = true;
    sjc_ambient = sjc_base_w <= sjc_base_h && sjc_option("presentation","adaptive")=="adaptive";
    if (sjc_option("presentation","adaptive") == "adaptive" &&
        (!std::strcmp(SJC_GAME_ID,"unleashed") || !std::strcmp(SJC_GAME_ID,"allstars")))
        CANVAS_W = (CANVAS_H*16+8)/9;
    if (!std::strcmp(SJC_GAME_ID,"kart") && sjc_ambient) {
        CANVAS_W=570;
        sjc_ambient=false;
    }
    if (!std::strcmp(SJC_GAME_ID,"shadow") && sjc_ambient) {
        CANVAS_W=428;
        sjc_ambient=false;
    }
    if (!std::strcmp(SJC_GAME_ID,"golf") && sjc_ambient) {
        CANVAS_W=284;
        sjc_ambient=false;
    }
    if (!std::strcmp(SJC_GAME_ID,"tennis") && sjc_ambient) {
        CANVAS_W=504;
        sjc_ambient=false;
    }
    sjc_edge_fit = sjc_option("presentation","adaptive")=="adaptive" && !sjc_ambient;
    sjc_present_width = CANVAS_W;
    if (sjc_option("presentation","adaptive") == "adaptive") {
        if (!std::strcmp(SJC_GAME_ID,"shadow")) sjc_trim_top = 40;
        if (!std::strcmp(SJC_GAME_ID,"tennis")) { sjc_trim_top = 20; sjc_trim_bottom = 16; }
        if (!std::strcmp(SJC_GAME_ID,"hopping")) sjc_trim_top = 8;
    }
}

// Key events go through a queue: dispatch_* takes the paint lock, which a game can hold for
// seconds while loading. Blocking on it froze the window; now events wait and the frame goes on.
// The Unleashed port's runtime has no shared paint lock (SJC_HAS_PAINT_MUTEX unset there);
// its events go straight through.
// Mouse: touch-edition games set sjc_pointer (0 press, 1 release, 2 drag; canvas coordinates).
static void (*sjc_pointer)(int kind, int x, int y) = nullptr;
static bool sjc_mouse_held = false;
static int sjc_mouse_x = 0, sjc_mouse_y = 0;
struct SjcInput { int kind; jint key; int x, y; };   // kind: 0 key up, 1 key down, 2+ pointer
static std::vector<SjcInput> sjc_key_queue;
static void sjc_flush_keys() {
    if (sjc_key_queue.empty()) return;
#ifdef SJC_HAS_PAINT_MUTEX
    std::unique_lock<std::recursive_mutex> lock(g_paint_mutex, std::try_to_lock);
    if (!lock.owns_lock()) return;
#endif
    auto events = std::move(sjc_key_queue);
    sjc_key_queue.clear();
    for (const auto& e : events) {
        if (e.kind == 1) dispatch_press(e.key);
        else if (e.kind == 0) dispatch_release(e.key);
        else if (sjc_pointer) sjc_pointer(e.kind - 2, e.x, e.y);
    }
    sjc_boundary("key event");
}
static void sjc_send_key(jint key, bool down) { sjc_key_queue.push_back({down ? 1 : 0, key, 0, 0}); sjc_flush_keys(); }

static void sjc_release_all() {
    for (const auto& key : sjc_held) if (key.second > 0) sjc_send_key(key.first, false);
    sjc_sources.clear();
    sjc_held.clear();
    if (sjc_mouse_held) {
        sjc_mouse_held = false;
        sjc_key_queue.push_back({3, 0, sjc_mouse_x, sjc_mouse_y});
        sjc_flush_keys();
    }
}

static void sjc_button(int source, jint key, bool down) {
    auto old = sjc_sources.find(source);
    if (!down || (old != sjc_sources.end() && old->second != key)) {
        if (old != sjc_sources.end()) {
            jint released = old->second;
            sjc_sources.erase(old);
            if (--sjc_held[released] == 0) sjc_send_key(released, false);
        }
    }
    if (down && key && !sjc_sources.count(source)) {
        sjc_sources[source] = key;
        if (sjc_held[key]++ == 0) sjc_send_key(key, true);
    }
}

static void sjc_open_pad(SDL_JoystickID id) {
    if (g_gamepad) return;
    g_gamepad = SDL_OpenGamepad(id);
    if (g_gamepad) {
        SDL_GamepadType type = SDL_GetGamepadType(g_gamepad);
        sjc_playstation = type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
    }
}

static void sjc_reload_keys() {
    const wchar_t* root = _wgetenv(L"SJC_ROOT");
    if (!root) return;
    static std::filesystem::file_time_type loaded{};
    auto path = std::filesystem::path(root) / "settings.ini";
    std::error_code error;
    auto modified = std::filesystem::last_write_time(path, error);
    if (error || modified == loaded) return;
    std::ifstream input(path);
    if (!input) return;
    loaded = modified;
    static const std::set<std::string> keys = {"up","down","left","right","action","secondary","accept","back","attack","pause"};
    std::lock_guard<std::mutex> guard(sjc_settings_lock);
    for (std::string line; std::getline(input, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto sep = line.find('=');
        if (sep != std::string::npos && keys.count(line.substr(0, sep)))
            sjc_settings[line.substr(0, sep)] = line.substr(sep + 1);
    }
}
// Keep the left softkey (often Yes/Select) out of menu Back commands.
static std::atomic<Uint64> sjc_play_paint{~0ull >> 1};
static jint sjc_escape_key() {
    if(sjc_resume_panel) return KEY_SOFT1;
    bool playing=sjc_paints.load()-sjc_play_paint.load()<=1;
    if(!std::strcmp(SJC_GAME_ID,"kart")) playing=sjc_frame_width>sjc_base_w;
    if(!std::strcmp(SJC_GAME_ID,"allstars") || !std::strcmp(SJC_GAME_ID,"kart") ||
       !std::strcmp(SJC_GAME_ID,"shadow") ||
       !std::strcmp(SJC_GAME_ID,"tennis") || !std::strcmp(SJC_GAME_ID,"hopping"))
        return playing?KEY_SOFT1:KEY_SOFT2;
    return KEY_SOFT2;
}
static bool sjc_event(const SDL_Event& ev) {
    if (ev.type == SDL_EVENT_WINDOW_FOCUS_GAINED) sjc_reload_keys();
    if (ev.type == SDL_EVENT_WINDOW_FOCUS_LOST) { sjc_release_all(); return false; }
    if (ev.type == SDL_EVENT_GAMEPAD_ADDED) { sjc_open_pad(ev.gdevice.which); return true; }
    if (ev.type == SDL_EVENT_GAMEPAD_REMOVED) {
        if (g_gamepad && SDL_GetGamepadID(g_gamepad) == ev.gdevice.which) {
            sjc_release_all();
            SDL_CloseGamepad(g_gamepad);
            g_gamepad = nullptr;
            int count = 0;
            SDL_JoystickID* pads = SDL_GetGamepads(&count);
            if (pads && count) sjc_open_pad(pads[0]);
            SDL_free(pads);
        }
        return true;
    }
    if (ev.type == SDL_EVENT_KEY_DOWN || ev.type == SDL_EVENT_KEY_UP) {
        bool down = ev.type == SDL_EVENT_KEY_DOWN;
        if (down && ev.key.repeat) return true;
        // Keep the host's display shortcuts out of the gameplay mapping.
        if (ev.key.key >= SDLK_F1 && ev.key.key <= SDLK_F12) return false;
        sjc_controller = false;
        jint key = 0;
        const std::pair<const char*, const char*> defaults[] = {
            {"up", "W"}, {"down", "S"}, {"left", "A"}, {"right", "D"},
            {"action", "Space"}, {"secondary", "X"}, {"accept", "Return"}, {"back", "E"}
        };
        const jint codes[] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_FIRE, KEY_NUM5, KEY_SOFT1, KEY_SOFT2};
        for (size_t i = 0; i < 8; ++i) {
            SDL_Keycode bound = SDL_GetKeyFromName(sjc_option(defaults[i].first, defaults[i].second).c_str());
            if (bound && bound == ev.key.key) key = codes[i];
        }
        if (!key && ev.key.key == SDL_GetKeyFromName(sjc_option("pause","Escape").c_str())) key = sjc_escape_key();
        if (!key && (!strcmp(SJC_GAME_ID,"cricket")||!strcmp(SJC_GAME_ID,"unleashed")) && ev.key.key == SDL_GetKeyFromName(sjc_option("attack","F").c_str())) key = KEY_NUM7;
        bool old_binding = false;
        for (const auto& binding : defaults) old_binding |= ev.key.key == SDL_GetKeyFromName(binding.second);
        if (!key && !old_binding && !(ev.key.key == SDLK_C && std::strcmp(SJC_GAME_ID,"unleashed")==0))
            key = sdl_key_to_j2me(ev.key.key);
        if(ev.key.key==SDLK_RETURN || ev.key.key==SDLK_KP_ENTER ||
           ev.key.key==SDL_GetKeyFromName(sjc_option("accept","Return").c_str()))
            key= !std::strcmp(SJC_GAME_ID,"hopping2") ? KEY_FIRE : KEY_SOFT1;
        if(ev.key.key==SDLK_SPACE && !key) key=KEY_FIRE;
        if(!strcmp(SJC_GAME_ID,"cricket")&&ev.key.key==SDLK_5)key=KEY_FIRE;
        if(ev.key.key==SDLK_ESCAPE || ev.key.key==SDLK_BACKSPACE) key=sjc_escape_key();
        if(key==KEY_FIRE && sjc_resume_panel) key=KEY_SOFT1;
        sjc_button(1000 + (int)ev.key.scancode, key, down);
        return true;
    }
    if (ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || ev.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
        if (g_gamepad && SDL_GetGamepadID(g_gamepad) != ev.gbutton.which) return true;
        sjc_controller = true;
        const std::map<int, jint> buttons = {
            {SDL_GAMEPAD_BUTTON_DPAD_UP, KEY_UP}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, KEY_DOWN},
            {SDL_GAMEPAD_BUTTON_DPAD_LEFT, KEY_LEFT}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, KEY_RIGHT},
            {SDL_GAMEPAD_BUTTON_SOUTH, KEY_FIRE}, {SDL_GAMEPAD_BUTTON_WEST, KEY_NUM5},
            {SDL_GAMEPAD_BUTTON_EAST, KEY_SOFT2}, {SDL_GAMEPAD_BUTTON_NORTH, KEY_NUM7},
            {SDL_GAMEPAD_BUTTON_START, sjc_escape_key()}, {SDL_GAMEPAD_BUTTON_BACK, KEY_SOFT1},
            {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, KEY_SOFT1}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, KEY_SOFT2}
        };
        auto k = buttons.find(ev.gbutton.button);
        if (k != buttons.end()) sjc_button(2000 + ev.gbutton.button, k->second, ev.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
        return true;
    }
    if (sjc_pointer && (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP || ev.type == SDL_EVENT_MOUSE_MOTION)) {
        bool motion = ev.type == SDL_EVENT_MOUSE_MOTION;
        if (motion ? !sjc_mouse_held : ev.button.button != SDL_BUTTON_LEFT) return true;
        const bool press = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        float x = motion ? ev.motion.x : ev.button.x, y = motion ? ev.motion.y : ev.button.y;
        if (!SDL_RenderCoordinatesFromWindow(g_renderer, x, y, &x, &y)) return true;
        x -= (CANVAS_W - sjc_present_width) * 0.5f;
        const bool inside = x >= 0 && y >= 0 && x < sjc_present_width && y < CANVAS_H;
        if (press ? !inside || sjc_mouse_held : !sjc_mouse_held) return true;
        sjc_mouse_held = press || motion;
        sjc_mouse_x = std::clamp(static_cast<int>(x), 0, sjc_present_width - 1);
        sjc_mouse_y = std::clamp(static_cast<int>(y), 0, CANVAS_H - 1);
        int kind = motion ? 4 : press ? 2 : 3;
        sjc_key_queue.push_back({kind, 0, sjc_mouse_x, sjc_mouse_y});
        sjc_flush_keys();
        return true;
    }
    if (ev.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        if (g_gamepad && SDL_GetGamepadID(g_gamepad) != ev.gaxis.which) return true;
        int axis = ev.gaxis.axis;
        int value = ev.gaxis.value;
        if (std::abs(value) > 14000) sjc_controller = true;
        if (axis == SDL_GAMEPAD_AXIS_LEFTX) {
            sjc_button(3000, KEY_LEFT, value < -14000);
            sjc_button(3001, KEY_RIGHT, value > 14000);
        } else if (axis == SDL_GAMEPAD_AXIS_LEFTY) {
            sjc_button(3002, KEY_UP, value < -14000);
            sjc_button(3003, KEY_DOWN, value > 14000);
        }
        return true;
    }
    return false;
}

static void sjc_start() {
    int numDevices=0;auto devices=SDL_GetGamepads(&numDevices);
    if(devices&&numDevices)sjc_open_pad(devices[0]);
    SDL_free(devices);
    std::string rate_option = sjc_option("frame_rate","display");
    const SDL_DisplayMode* display = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(g_window));
    int requested_rate = rate_option == "display" && display ? (int)std::round(display->refresh_rate) : std::atoi(rate_option.c_str());
    if (rate_option == "display" && std::getenv("SJC_PROBE")) requested_rate = 60;
    if (requested_rate >= 30 && requested_rate <= 240) sjc_rate = requested_rate;
    HWND hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(g_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    if (hwnd) for (int slot : {ICON_SMALL, ICON_BIG}) {
        int size = GetSystemMetrics(slot == ICON_SMALL ? SM_CXSMICON : SM_CXICON);
        HICON icon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, size, size, LR_SHARED);
        if (icon) SendMessageW(hwnd, WM_SETICON, slot, (LPARAM)icon);
    }
    if (sjc_option("filter","hd") == "scale2x") {
        sjc_scaled_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CANVAS_W*2, CANVAS_H*2);
        if (sjc_scaled_texture) SDL_SetTextureScaleMode(sjc_scaled_texture, SDL_SCALEMODE_PIXELART);
    }
    int w = 1280, h = 720;
    std::string res = sjc_option("resolution", "1280x720");
    if (res == "1920x1080") { w = 1920; h = 1080; }
    if (res == "2560x1440") { w = 2560; h = 1440; }
    if (res == "3840x2160") { w = 3840; h = 2160; }
    SDL_SetWindowSize(g_window, w, h);
    g_fullscreen = sjc_option("fullscreen", "0") == "1";
    SDL_SetWindowFullscreen(g_window, g_fullscreen);
    SDL_SetRenderLogicalPresentation(g_renderer, CANVAS_W, CANVAS_H,
        g_aspect_mode == 2 ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX);
    SDL_SetTextureScaleMode(g_texture, g_scale_mode == 0 ? SDL_SCALEMODE_NEAREST :
        sjc_option("filter", "hd") == "hd" ? SDL_SCALEMODE_PIXELART : SDL_SCALEMODE_LINEAR);
    if (g_gamepad) {
        auto type = SDL_GetGamepadType(g_gamepad);
        sjc_playstation = type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
    }
    // Automated probes pace with sjc_pace alone: vsync stalls when the display is off or idle.
    if (std::getenv("SJC_PROBE")) SDL_SetRenderVSync(g_renderer, 0);
    // Most generated hosts declare the device but never open it, which silenced WAV effects.
    if (!g_audio_device) {
        SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 44100};
        g_audio_device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    }
    sjc_started = SDL_GetTicksNS();
    std::cout << "[Collection] Canvas=" << CANVAS_W << "x" << CANVAS_H << " target=" << sjc_rate << "Hz original="
              << sjc_base_w << "x" << sjc_base_h << std::endl;
}

#include "sjc_boot.h"


// Game speed. Several games tick at 10-12.5 frames per second by design; "auto" runs those
// faster (SJC_DEFAULT_SPEED) by scaling the clock they read and their Thread.sleep calls.
// speed=1 keeps the phone timing.
#ifndef SJC_DEFAULT_SPEED
#define SJC_DEFAULT_SPEED 1.0
#endif
static double sjc_speed() {
    static double speed = [] {
        std::string s = sjc_option("speed", "auto");
        double v = s == "auto" ? SJC_DEFAULT_SPEED : std::atof(s.c_str());
        return v >= 0.5 && v <= 3 ? v : 1.0;
    }();
    return speed;
}
extern "C" jlong __real__Z24j2me_current_time_millisv();
extern "C" jlong __wrap__Z24j2me_current_time_millisv() {
    static const jlong base = __real__Z24j2me_current_time_millisv();
    jlong now = __real__Z24j2me_current_time_millisv();
    return base + (jlong)((now - base) * sjc_speed());
}
void sjc_sleep_ms(jlong ms) {
    if (ms > 0) SDL_DelayPrecise((Uint64)(ms * 1e6 / sjc_speed()));
}
void sjc_dump_statics(FILE*) __attribute__((weak));
// SJC_STATICS=<folder>: write every int/boolean static field once a second (state discovery).
static void sjc_statics_snapshot() {
    static const char* folder = std::getenv("SJC_STATICS");
    if (!folder || !sjc_dump_statics || sjc_presents % 60) return;
    std::string path = std::string(folder) + "/statics_" + std::to_string(sjc_presents) + ".txt";
    if (FILE* f = std::fopen(path.c_str(), "w")) { sjc_dump_statics(f); std::fclose(f); }
}

// Probe presses are held for SJC_HOLD frames (default: the host's own value).
static int sjc_hold(int fallback) {
    static const int hold = std::getenv("SJC_HOLD") ? std::atoi(std::getenv("SJC_HOLD")) : 0;
    return hold > 0 ? hold : fallback;
}

// SJC_INPUT="frame:Key:hold;frame:click:x:y:hold" pushes real SDL keyboard/mouse events (probes
// exercise the same path as a player). x,y are canvas coordinates.
static void sjc_probe_input() {
    static std::vector<std::tuple<Uint64, std::string, int, int, int>> script = [] {
        std::vector<std::tuple<Uint64, std::string, int, int, int>> s;
        const char* env = std::getenv("SJC_INPUT");
        std::string all = env ? env : "", item;
        for (size_t p = 0; p <= all.size(); ++p) {
            if (p < all.size() && all[p] != ';') { item += all[p]; continue; }
            std::vector<std::string> f; std::string cur;
            for (char c : item) { if (c == ':') { f.push_back(cur); cur.clear(); } else cur += c; }
            f.push_back(cur); item.clear();
            if (f.size() == 3) s.emplace_back(std::stoull(f[0]), f[1], 0, 0, std::stoi(f[2]));
            if (f.size() == 5) s.emplace_back(std::stoull(f[0]), "click", std::stoi(f[2]), std::stoi(f[3]), std::stoi(f[4]));
        }
        return s;
    }();
    for (const auto& [frame, name, x, y, hold] : script) {
        bool down = sjc_presents == frame, up = sjc_presents == frame + hold;
        if (!down && !up) continue;
        SDL_Event e{};
        if (name == "click") {
            float wx = 0, wy = 0;
            SDL_RenderCoordinatesToWindow(g_renderer, (float)x + (CANVAS_W-sjc_present_width)*0.5f, (float)y, &wx, &wy);
            e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            e.button.button = SDL_BUTTON_LEFT; e.button.x = wx; e.button.y = wy; e.button.down = down;
            e.button.windowID = SDL_GetWindowID(g_window);
        } else {
            e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            e.key.key = SDL_GetKeyFromName(name.c_str());
            e.key.scancode = SDL_GetScancodeFromKey(e.key.key, nullptr);
            e.key.down = down;
            e.key.windowID = SDL_GetWindowID(g_window);
        }
        SDL_PushEvent(&e);
    }
}

// Count completed game paints so the readout reflects each game's own frame rate.
static void sjc_update_title(const char* game) {
    static const bool enabled = sjc_option("title_stats", "1") != "0";
    if (!enabled) return;
    static Uint64 last = sjc_started, paints = 0, presents = 0;
    Uint64 now = SDL_GetTicksNS(), current = sjc_paints.load();
    int w = 0, h = 0;
    if (now > last && SDL_GetRenderOutputSize(g_renderer, &w, &h)) {
        char title[200];
        std::snprintf(title, sizeof(title), "%s | %.1f FPS (game %.1f) | %d \xC3\x97 %d", game,
                      (sjc_presents - presents) * 1e9 / (now - last), (current - paints) * 1e9 / (now - last), w, h);
        SDL_SetWindowTitle(g_window, title);
    }
    last = now;
    paints = current;
    presents = sjc_presents;
}

static void sjc_pace() {
    static Uint64 next_binding_check = 0;
    Uint64 ticks = SDL_GetTicks();
    if (ticks >= next_binding_check) {
        sjc_reload_keys();
        next_binding_check = ticks + 500;
    }
    sjc_probe_input();
    const Uint64 frame = 1000000000ULL / sjc_rate;
    Uint64 now = SDL_GetTicksNS();
    if (!sjc_frame_deadline || now > sjc_frame_deadline + frame * 4) sjc_frame_deadline = now;
    sjc_frame_deadline += frame;
    if (sjc_frame_deadline > now) SDL_DelayPrecise(sjc_frame_deadline - now);
    ++sjc_presents;
    // Probe statistic: game frames per second over the last 8 seconds of the run.
    static Uint64 tail_mark = 0, tail_paints = 0;
    if (sjc_presents % 480 == 0) { tail_mark = SDL_GetTicksNS(); tail_paints = sjc_paints; }
    sjc_tail_fps = tail_mark ? (sjc_paints - tail_paints) / ((SDL_GetTicksNS() - tail_mark) / 1e9 + 1e-9) : 0;
    sjc_statics_snapshot();
    sjc_boot_step();
    sjc_flush_keys();
    sjc_boundary("host frame");
}

static std::string sjc_prompt(const std::string& action) {
    if (!sjc_controller) return sjc_option(action, action == "action" ? "Space" : action == "secondary" ? "X" : action == "accept" ? "Enter" : "E");
    if (action == "action") return sjc_playstation ? "Cross" : "A";
    if (action == "secondary") return sjc_playstation ? "Square" : "X";
    if (action == "accept") return sjc_playstation ? "L1" : "LB";
    return sjc_playstation ? "Circle" : "B";
}

// English text and PC/controller key names for every string the game shows. Applied where
// Java strings are created (code literals, readUTF data) and again when drawn with the system
// font, because most games draw through their own bitmap fonts.
// Cheap pre-check: most strings are neither in the dictionary nor contain a prompt marker.
// get_string_utf8 runs per character in some games, so this must not allocate.
static bool sjc_may_localize(const char* s) {
    if (sjc_english.count(s)) return true;
    for (const auto& r : sjc_substrings) if (std::strstr(s, r.first.c_str())) return true;
    static const char* const markers[] = {" 5", "FIRE", "ouch", "OUCH", "ACTION_KEY", "SECONDARY_KEY", "ATTACK_KEY", "DOWN_KEY", "4/6", "LEFT/RIGHT"};
    for (const char* m : markers) if (std::strstr(s, m)) return true;
    return false;
}
static bool sjc_localize(std::string& text) {
    if (!sjc_may_localize(text.c_str())) return false;
    bool changed = false;
    auto translated = sjc_english.find(text);
    if (translated != sjc_english.end()) { text = translated->second; changed = true; }
    for (const auto& r : sjc_substrings) {
        size_t pos = 0;
        while ((pos = text.find(r.first, pos)) != std::string::npos) {
            text.replace(pos, r.first.size(), r.second); pos += r.second.size(); changed = true;
        }
    }
    if (text.size() > 1500) return changed;
    // Bitmap fonts in these games are often upper-case only: match the text's case.
    bool upper = std::none_of(text.begin(), text.end(), [](unsigned char c) { return c >= 'a' && c <= 'z'; });
    auto fit = [&](std::string v) { if (upper) for (auto& c : v) c = (char)std::toupper((unsigned char)c); return v; };
    const std::string action = fit(sjc_prompt("action"));
    const std::string steer = fit(sjc_controller ? "D-Pad" : "Arrows");
    const std::pair<const char*, std::string> replacements[] = {
        {"Press 5/OK", "Press " + action}, {"PRESS 5/OK", "PRESS " + action},
        {"Press 5", "Press " + action}, {"PRESS 5", "PRESS " + action},
        {"Press FIRE", "Press " + action}, {"PRESS FIRE", "PRESS " + action},
        {"Touch the Screen", "Press " + action}, {"Touch the screen", "Press " + action},
        {"TOUCH THE SCREEN", "PRESS " + action},
        {"ACTION_KEY", action}, {"4/6", steer}, {"LEFT/RIGHT", steer},
        {"SECONDARY_KEY", fit(sjc_prompt("secondary"))},
        {"ATTACK_KEY", fit(sjc_controller ? (sjc_playstation ? "Triangle" : "Y") : "C")},
        {"DOWN_KEY", fit(sjc_controller ? "D-Pad Down" : "Down")},
    };
    for (const auto& r : replacements) {
        size_t pos = 0, len = std::strlen(r.first);
        while ((pos = text.find(r.first, pos)) != std::string::npos) {
            text.replace(pos, len, r.second); pos += r.second.size(); changed = true;
        }
    }
    return changed;
}

// Code literals are C-string pointers compared by identity, so each one maps to one result.
static const char* sjc_translate_cstr(const char* s) {
    if (!s) return s;
    static std::mutex lock_;
    static std::unordered_map<const char*, const char*> cache;
    std::lock_guard<std::mutex> l(lock_);
    auto found = cache.find(s);
    if (found != cache.end()) return found->second;
    std::string text(s);
    const char* result = sjc_localize(text) ? (new std::string(text))->c_str() : s;
    cache.emplace(s, result);
    return result;
}
jref sjc_translate_literal(const char* s) { return (jref)(uintptr_t)sjc_translate_cstr(s); }
// Strings built from bytes (language tables): keyed by content, returns the input if unchanged.
// SJC_TEXTLOG=1 prints game text that mentions touch controls (for writing PC wording).
static void sjc_text_log(const char* s) {
    static const bool on = std::getenv("SJC_TEXTLOG") != nullptr;
    if (!on || !s) return;
    static std::mutex m; static std::set<std::string> seen;
    std::lock_guard<std::mutex> l(m);
    if (seen.insert(s).second) std::cout << "[Text] " << s << std::endl;
}
const char* sjc_translate_text(const char* s) {
    sjc_text_log(s);
    if (!s || !sjc_may_localize(s)) return s;
    static std::mutex lock_;
    static std::unordered_map<std::string, std::string> cache;
    std::lock_guard<std::mutex> l(lock_);
    auto found = cache.find(s);
    if (found == cache.end()) {
        std::string text(s);
        found = cache.emplace(s, sjc_localize(text) ? text : std::string()).first;
    }
    return found->second.empty() ? s : found->second.c_str();
}

extern "C" const char* __real__Z20j2me_get_string_utf8Pv(jref);
// Strings read from game data (readUTF): a new string object is fine here.
jref sjc_translate_string(jref ref) {
    const char* original = ref ? __real__Z20j2me_get_string_utf8Pv(ref) : nullptr;
    sjc_text_log(original);
    if (!original || !sjc_may_localize(original)) return ref;
    std::string text(original);
    return sjc_localize(text) ? j2me_alloc_string(text) : ref;
}

extern "C" const char* __wrap__Z20j2me_get_string_utf8Pv(jref ref) {
    const char* original = __real__Z20j2me_get_string_utf8Pv(ref);
    sjc_text_log(original);
    if (!original || !sjc_may_localize(original)) return original;
    std::string text(original);
    if (!sjc_localize(text)) return original;
    // Keep returned UTF-8 storage stable for callers; each game uses two threads.
    static thread_local std::map<std::string, std::string> strings;
    auto found = strings.emplace(text, text);
    return found.first->second.c_str();
}

extern "C" jref __real__Z26j2me_image_create_from_pngPKhi(const uint8_t*,int);
extern "C" jref __wrap__Z26j2me_image_create_from_pngPKhi(const uint8_t* data,int length) {
    jref result=__real__Z26j2me_image_create_from_pngPKhi(data,length);
    if(!result || sjc_english.empty())return result;
    uint64_t hash=14695981039346656037ULL;
    for(int i=0;i<length;i++){hash^=data[i];hash*=1099511628211ULL;}
    char key[40];snprintf(key,sizeof(key),"@png:%016llx",(unsigned long long)hash);
    auto found=sjc_english.find(key);if(found==sjc_english.end())return result;
    auto* image=(J2MEImage*)result;
    const int w=image->width,h=image->height;
    if(w<=0||h<=0)return result;
    std::string text=found->second;
    if(text=="START(Q)") text="START";
    if(text=="RESUME(Q)") text="RESUME";
    bool panel=text.rfind("LED:",0)==0;
    if(panel)text=text.substr(4);
    HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bitmap||!pixels){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return result;}
    auto old=SelectObject(dc,bitmap);
    RECT rect{0,0,w,h};HBRUSH bg=CreateSolidBrush(panel?RGB(10,10,10):RGB(255,0,255));FillRect(dc,&rect,bg);DeleteObject(bg);
    if(panel){
        // Preserve the original scoreboard frame and its grid; localize its text at runtime.
        auto* px=(uint32_t*)pixels;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            if(x<7||x>=w-7||y<7||y>=h-7)px[y*w+x]=image->pixels[y*w+x];
            else px[y*w+x]=(x%6==0||y%6==0)?0x00333333:0x00080808;
        }
    }
    int size=panel?std::min(36,h-20):std::max(8,h-2);
    HFONT font=nullptr;HGDIOBJ previous=nullptr;
    while(size>=6){
        font=CreateFontA(-size,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,NONANTIALIASED_QUALITY,0,"Arial");
        previous=SelectObject(dc,font);SIZE extent{};GetTextExtentPoint32A(dc,text.c_str(),(int)text.size(),&extent);
        if(extent.cx<=w-(panel?18:2)||size==6)break;
        SelectObject(dc,previous);DeleteObject(font);font=nullptr;--size;
    }
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,panel?RGB(255,240,0):RGB(80,235,255));
    DrawTextA(dc,text.c_str(),-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    auto* px=(uint32_t*)pixels;
    for(int i=0;i<w*h;i++)image->pixels[i]=(!panel&&(px[i]&0xffffff)==0xff00ff)?0:(px[i]|0xff000000u);
    SelectObject(dc,previous);DeleteObject(font);SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    return result;
}

// SJC_WINDOW_SHOT=<frame>: save the whole window (game + hints) as window.bmp for probes.
static void sjc_capture_window() {
    // SJC_WINDOW_SHOT=<frame> saves window.bmp; SJC_WINDOW_EVERY=<n> saves window_<frame>.bmp.
    static const char* shot = std::getenv("SJC_WINDOW_SHOT");
    static const int every = std::getenv("SJC_WINDOW_EVERY") ? std::atoi(std::getenv("SJC_WINDOW_EVERY")) : 0;
    static const Uint64 from = std::getenv("SJC_WINDOW_FROM") ? std::atoll(std::getenv("SJC_WINDOW_FROM")) : 0;
    const bool one = shot && sjc_presents == (Uint64)std::atoll(shot), periodic = every > 0 && sjc_presents >= from && sjc_presents < from + every * 40 && sjc_presents % every == 0;
    if (!one && !periodic) return;
    int logical_w, logical_h; SDL_RendererLogicalPresentation mode;
    SDL_GetRenderLogicalPresentation(g_renderer, &logical_w, &logical_h, &mode);
    SDL_SetRenderLogicalPresentation(g_renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    if (SDL_Surface* s = SDL_RenderReadPixels(g_renderer, nullptr)) {
        SDL_SaveBMP(s, one ? "window.bmp" : ("window_" + std::to_string(sjc_presents) + ".bmp").c_str());
        SDL_DestroySurface(s);
    }
    SDL_SetRenderLogicalPresentation(g_renderer,logical_w,logical_h,mode);
}
static void sjc_finish() {
    if(sjc_glow) SDL_DestroyTexture(sjc_glow);
    if (sjc_scaled_texture) SDL_DestroyTexture(sjc_scaled_texture);
    if (g_gamepad) { SDL_CloseGamepad(g_gamepad); g_gamepad = nullptr; }
    double elapsed = double(SDL_GetTicksNS() - sjc_started) / 1e9;
    if (elapsed > 0) std::cout << "[Collection] Presents=" << sjc_presents << " elapsed=" << elapsed
        << " average_hz=" << (sjc_presents/elapsed) << " game_fps=" << (sjc_paints/elapsed) << " recent_fps=" << sjc_tail_fps << " paint_ms=" << (sjc_paints ? sjc_paint_ns / 1e6 / sjc_paints : 0);
    FILETIME c, e, k, u;
    if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u) && elapsed > 0)
        std::cout << " cpu=" << (((ULARGE_INTEGER{{u.dwLowDateTime, u.dwHighDateTime}}.QuadPart) / 1e7) / elapsed) * 100 << "%";
    std::cout << std::endl;
}

