#define SJC_HUD_RECTS 1
#include "j2me_runtime.h"
#include "j2me_stubs.h"
#include "j2me_glue.h"

#include <SDL3/SDL.h>
#include <iostream>
#include <map>
#include <chrono>
#include <thread>
#include <string>
#include <algorithm>
#include <cmath>
#include <vector>

// Forward declarations from generated classes
extern void a___clinit_____V();
extern void b___clinit_____V();
extern void c___clinit_____V();
extern void d___clinit_____V();
extern void e___clinit_____V();
extern void f___clinit_____V();
extern void g___clinit_____V();
extern void h___clinit_____V();
extern void GloftSOUN___clinit_____V();

extern void GloftSOUN___init_____V(jref);
extern void GloftSOUN__startApp____V(jref);
extern void GloftSOUN__pauseApp____V(jref);
extern void GloftSOUN__destroyApp___Z_V(jref, jint);

extern void g__keyPressed___I_V(jref, jint);
extern void g__keyReleased___I_V(jref, jint);
extern void e__paint___Ljavax_microedition_lcdui_Graphics__V(jref, jref);
extern void e__run____V(jref);

static void init_all_classes() {
    a___clinit_____V();
    b___clinit_____V();
    c___clinit_____V();
    d___clinit_____V();
    e___clinit_____V();
    f___clinit_____V();
    g___clinit_____V();
    h___clinit_____V();
    GloftSOUN___clinit_____V();
}

static int CANVAS_W = 640;
static int CANVAS_H = 480;

SDL_AudioDeviceID g_audio_device = 0;
static SDL_Window*   g_window   = nullptr;
static SDL_Renderer* g_renderer = nullptr;
static SDL_Texture*  g_texture  = nullptr;
static SDL_Gamepad*  g_gamepad  = nullptr;

bool g_running = false;
static bool g_fullscreen = false;
static int  g_aspect_mode = 0; // 0=16:9 Widescreen Stretch, 1=Letterbox 4:3, 2=Integer
static int  g_scale_mode = 1;  // 0=Nearest (Crisp Pixel Art), 1=Bilinear (Smooth HD)
static bool g_show_fps = true;
static bool g_vsync = false;   // Unlimited FPS by default!
static bool g_sound_enabled = true;

static uint32_t g_key_state = 0;

static jint sdl_key_to_j2me(SDL_Keycode k) {
    switch (k) {
        case SDLK_UP:    case SDLK_W: return KEY_UP;
        case SDLK_DOWN:  case SDLK_S: return KEY_DOWN;
        case SDLK_LEFT:  case SDLK_A: return KEY_LEFT;
        case SDLK_RIGHT: case SDLK_D: return KEY_RIGHT;
        case SDLK_RETURN: case SDLK_SPACE: case SDLK_J: case SDLK_Z: return KEY_FIRE;
        case SDLK_K:     case SDLK_X: return KEY_NUM5;
        case SDLK_Q:     case SDLK_1: return KEY_SOFT1;
        case SDLK_E:     case SDLK_2: return KEY_SOFT2;
        case SDLK_0: return KEY_NUM0;
        case SDLK_3: return KEY_NUM3;
        case SDLK_4: return KEY_NUM4;
        case SDLK_5: return KEY_NUM5;
        case SDLK_6: return KEY_NUM6;
        case SDLK_7: case SDLK_C: case SDLK_L: return KEY_NUM7;
        case SDLK_8: return KEY_NUM8;
        case SDLK_9: return KEY_NUM9;
        default: return 0;
    }
}

static jref g_midlet_inst = nullptr;

static jref get_active_canvas() {
    extern jref g_current_displayable;
    return g_current_displayable;
}

extern void g__pointerPressed___II_V(jref, jint, jint);
extern void g__pointerReleased___II_V(jref, jint, jint);
// Touch edition (Nokia E6). Confirm also taps the screen centre ("Touch the Screen", dialogue);
// the softkeys tap the Skip corner. During gameplay the keypad drives movement.
static bool sjc_in_level() { int f = j2me_get_static_jint("g.F:I"); return f == 7 || f == 12; }
static bool sjc_touch_for(jint key, int& x, int& y) {
    if (sjc_in_level()) {
        switch (key) {
            // Boost already receives keypad 5. A simulated tap here would cancel steering.
            case KEY_NUM7:  x = 480; y = 410; return true;
            case KEY_SOFT1: case KEY_SOFT2: x = 36; y = 176; return true;
            default: return false;
        }
    }
    // Pause already handles confirm. A second center tap selects Restart.
    if (key == KEY_FIRE && j2me_get_static_jint("g.F:I")==10) return false;
    if (key == KEY_FIRE) { x = 320; y = 240; return true; }
    if (key == KEY_SOFT1 || key == KEY_SOFT2) { x = 50; y = 450; return true; }
    return false;
}
static std::map<jint, std::pair<int, int>> sjc_unleashed_touches;
static std::map<jint, jint> sjc_unleashed_keys;

// The original touch D-pad emits these keypad codes. Its pointer handler clears
// all held keys when a touch changes, so desktop movement goes directly to the
// same keypad actions. Jump and a held direction can then coexist.
static jint sjc_level_key(jint key) {
    switch (key) {
        case KEY_LEFT: return KEY_NUM4;
        case KEY_RIGHT: return KEY_NUM6;
        case KEY_UP: case KEY_FIRE: return KEY_NUM2;
        case KEY_DOWN: return KEY_NUM8;
        default: return key;
    }
}

static bool sjc_key_is_delivered(jint key) {
    for (const auto& binding : sjc_unleashed_keys)
        if (binding.second == key) return true;
    return false;
}
static void dispatch_press(jint key) {
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    if (canvas) {
        if (sjc_unleashed_keys.count(key)) return;
        const jint delivered = sjc_in_level() ? sjc_level_key(key) : key;
        const bool already_held = sjc_key_is_delivered(delivered);
        sjc_unleashed_keys.emplace(key, delivered);
        if (!already_held) g__keyPressed___I_V(canvas, delivered);
        int x, y;
        if (sjc_touch_for(key, x, y)) {
            sjc_unleashed_touches[key] = {x, y};
            g__pointerPressed___II_V(canvas, x, y);
        }
    }
}

static void dispatch_release(jint key) {
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    auto binding = sjc_unleashed_keys.find(key);
    if (binding != sjc_unleashed_keys.end()) {
        const jint delivered = binding->second;
        sjc_unleashed_keys.erase(binding);
        if (canvas && !sjc_key_is_delivered(delivered))
            g__keyReleased___I_V(canvas, delivered);
    }
    auto touch = sjc_unleashed_touches.find(key);
    if (touch != sjc_unleashed_touches.end()) {
        const auto [x, y] = touch->second;
        sjc_unleashed_touches.erase(touch);
        if (canvas) g__pointerReleased___II_V(canvas, x, y);
    }
}

static void handle_gamepad_button(SDL_GamepadButton btn, bool down) {
    jint k = 0;
    switch (btn) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:    k = KEY_UP; break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:  k = KEY_DOWN; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:  k = KEY_LEFT; break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: k = KEY_RIGHT; break;
        case SDL_GAMEPAD_BUTTON_SOUTH:      k = KEY_FIRE; break;
        case SDL_GAMEPAD_BUTTON_EAST:       k = KEY_NUM5; break;
        case SDL_GAMEPAD_BUTTON_WEST:       k = KEY_NUM5; break;
        case SDL_GAMEPAD_BUTTON_NORTH:      k = KEY_NUM7; break;
        case SDL_GAMEPAD_BUTTON_START:      k = KEY_FIRE; break;
        case SDL_GAMEPAD_BUTTON_BACK:       k = KEY_SOFT2; break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  k = KEY_SOFT1; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: k = KEY_SOFT2; break;
        default: break;
    }
    if (k != 0) {
        if (down) dispatch_press(k);
        else dispatch_release(k);
    }
}

static void update_scale_mode() {
    if (g_texture) {
        SDL_SetTextureScaleMode(g_texture, g_scale_mode == 0 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    }
}

struct ScriptedPress {
    int frame;
    jint key;
};
static std::vector<ScriptedPress> g_scripted_presses;
static int g_shot_every = 0;

#define SJC_PAUSE_KEY KEY_SOFT2
#define SJC_GAME_ID "unleashed"
#define SJC_HAS_PAINT_MUTEX 1
#include "collection_host.h"
static bool sjc_wide_scene() { return sjc_in_level() || j2me_get_static_jint("g.F:I")==10; } // pause uses menu controls
extern "C" int sjc_unleashed_width(bool loading_level, int original) { return loading_level || sjc_wide_scene() ? CANVAS_W : original; }

extern void g__pointerPressed___II_V(jref, jint, jint);
extern void g__pointerReleased___II_V(jref, jint, jint);
extern void g__pointerDragged___II_V(jref, jint, jint);
int main(int argc, char* argv[]) {
    sjc_prepare();
    sjc_pointer = [](int kind, int x, int y) {
        jref canvas = get_active_canvas();
        if (!canvas) return;
        if (kind == 0) g__pointerPressed___II_V(canvas, x, y);
        else if (kind == 1) g__pointerReleased___II_V(canvas, x, y);
        else g__pointerDragged___II_V(canvas, x, y);
    };
    int max_test_frames = -1;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) {
            max_test_frames = std::stoi(argv[++i]);
        } else if (arg == "--shot-every" && i + 1 < argc) {
            g_shot_every = std::stoi(argv[++i]);
        } else if (arg == "--press" && i + 1 < argc) {
            std::string spec = argv[++i];
            size_t cpos = spec.find(':');
            if (cpos != std::string::npos) {
                int frame = std::stoi(spec.substr(0, cpos));
                int key = std::stoi(spec.substr(cpos + 1));
                g_scripted_presses.push_back({frame, (jint)key});
            }
        } else if (arg == "--widescreen") {
            g_aspect_mode = 0;
        } else if (arg == "--original") {
            g_aspect_mode = 1;
        } else if (arg == "--vsync") {
            g_vsync = true;
        }
    }

    std::cout << "====================================================\n";
    std::cout << "     Sonic Unleashed - Native Port (SDL3)\n";
    std::cout << "====================================================\n";

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::cerr << "Failed to init SDL3: " << SDL_GetError() << std::endl;
        return 1;
    }

    int win_w = 960;
    int win_h = 720;
    g_window = SDL_CreateWindow("Sonic Unleashed",
        win_w, win_h,
        SDL_WINDOW_RESIZABLE
    );
    if (!g_window) {
        std::cerr << "Window creation failed: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    g_renderer = SDL_CreateRenderer(g_window, nullptr);
    if (!g_renderer) {
        std::cerr << "Renderer creation failed: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(g_window);
        SDL_Quit();
        return 1;
    }

    SDL_SetRenderVSync(g_renderer, g_vsync ? 1 : 0);

    SDL_SetRenderLogicalPresentation(g_renderer, CANVAS_W, CANVAS_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    g_texture = SDL_CreateTexture(
        g_renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        CANVAS_W, CANVAS_H
    );
    update_scale_mode();

    // Initialize global framebuffer and screen graphics context
    extern J2MEImage* g_canvas_buffer;
    extern J2MEGraphics g_screen_graphics;
    g_canvas_buffer = new J2MEImage(CANVAS_W, CANVAS_H, true);
    g_screen_graphics.target   = g_canvas_buffer->pixels;
    g_screen_graphics.target_w = CANVAS_W;
    g_screen_graphics.target_h = CANVAS_H;
    g_screen_graphics.clip_x   = 0;
    g_screen_graphics.clip_y   = 0;
    g_screen_graphics.clip_w   = CANVAS_W;
    g_screen_graphics.clip_h   = CANVAS_H;

    int num_gamepads = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&num_gamepads);
    if (gamepads && num_gamepads > 0) {
        g_gamepad = SDL_OpenGamepad(gamepads[0]);
        if (g_gamepad) {
            std::cout << "[Input] Controller connected: " << SDL_GetGamepadName(g_gamepad) << std::endl;
        }
        SDL_free(gamepads);
    }

    // Set thread runner and canvas painter callbacks
    using J2METhreadRunner = void(*)(jref);
    extern J2METhreadRunner g_thread_runner;
    g_thread_runner = e__run____V;

    using J2MECanvasPainter = void(*)(jref, jref);
    extern J2MECanvasPainter g_canvas_painter;
    sjc_start();
    g_canvas_painter = [](jref c, jref g) { ++sjc_paints; Uint64 t0 = SDL_GetTicksNS(); e__paint___Ljavax_microedition_lcdui_Graphics__V(c, g); sjc_paint_ns += SDL_GetTicksNS() - t0; sjc_boundary("paint"); };

    sjc_screen_state = [] { return sjc_in_level() ? 1 : 0; };
    // Initialize static fields (<clinit>)
    init_all_classes();

    // Allocate & initialize MIDlet
    g_midlet_inst = j2me_new_object("GloftSOUN");
    GloftSOUN___init_____V(g_midlet_inst);
    GloftSOUN__startApp____V(g_midlet_inst);

    g_running = true;

    auto last_time = std::chrono::high_resolution_clock::now();
    double accumulator = 0.0;
    constexpr double TICK_STEP = 1.0 / 60.0;

    int frame_count = 0;
    int fps = 0;
    auto fps_time = std::chrono::high_resolution_clock::now();
    int total_frames = 0;

    while (g_running) {
        auto now = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> delta = now - last_time;
        last_time = now;
        accumulator += delta.count();

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (sjc_event(ev)) continue;
            switch (ev.type) {
                case SDL_EVENT_QUIT:
                    g_running = false;
                    break;
                case SDL_EVENT_KEY_DOWN: {
                    if (ev.key.repeat) break;
                    if (ev.key.key == SDLK_F1) {
                        g_scale_mode = 1 - g_scale_mode;
                        update_scale_mode();
                        std::cout << "[Video] Filter: " << (g_scale_mode == 0 ? "Crisp Pixel Art" : "Smooth HD Bilinear") << std::endl;
                        break;
                    }
                    if (ev.key.key == SDLK_F2) {
                        g_aspect_mode = (g_aspect_mode + 1) % 3;
                        SDL_RendererLogicalPresentation pres = SDL_LOGICAL_PRESENTATION_LETTERBOX;
                        if (g_aspect_mode == 1) pres = SDL_LOGICAL_PRESENTATION_LETTERBOX;
                        if (g_aspect_mode == 2) pres = SDL_LOGICAL_PRESENTATION_INTEGER_SCALE;
                        SDL_SetRenderLogicalPresentation(g_renderer, CANVAS_W, CANVAS_H, pres);
                        std::cout << "[Video] Aspect mode: " << g_aspect_mode << std::endl;
                        break;
                    }
                    if (ev.key.key == SDLK_F11) {
                        g_fullscreen = !g_fullscreen;
                        SDL_SetWindowFullscreen(g_window, g_fullscreen);
                        break;
                    }
                    if (ev.key.key == SDLK_F4) {
                        g_vsync = !g_vsync;
                        SDL_SetRenderVSync(g_renderer, g_vsync ? 1 : 0);
                        std::cout << "[Video] VSync: " << (g_vsync ? "LOCKED" : "UNLIMITED FPS") << std::endl;
                        break;
                    }
                    jint k = sdl_key_to_j2me(ev.key.key);
                    dispatch_press(k);
                    break;
                }
                case SDL_EVENT_KEY_UP: {
                    jint k = sdl_key_to_j2me(ev.key.key);
                    dispatch_release(k);
                    break;
                }
                case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                    handle_gamepad_button((SDL_GamepadButton)ev.gbutton.button, true);
                    break;
                case SDL_EVENT_GAMEPAD_BUTTON_UP:
                    handle_gamepad_button((SDL_GamepadButton)ev.gbutton.button, false);
                    break;
                default: break;
            }
        }

        // The game caps itself at 62 ms per frame (16 fps); its updates scale with the elapsed
        // time, so 33 ms (30 fps) is smoother at the same speed. Below ~33 ms its fixed-point
        // physics loses precision (the old port clamped its delta to 33 for that reason).

        // Ticks
        while (accumulator >= TICK_STEP) {
            accumulator -= TICK_STEP;
        }

        // Render (background thread paints synchronously via repaint() under g_paint_mutex)
        extern J2MEImage* g_canvas_buffer;
        {
            std::unique_lock<std::recursive_mutex> lock(g_paint_mutex, std::try_to_lock);
            if (lock.owns_lock() && g_canvas_buffer && g_canvas_buffer->pixels) {
                sjc_frame_width = sjc_wide_scene() ? CANVAS_W : sjc_base_w;
                sjc_upload(g_texture, nullptr, g_canvas_buffer->pixels, CANVAS_W * (int)sizeof(uint32_t));
            }
        }

        SDL_SetRenderDrawColor(g_renderer, 10, 15, 30, 255);
        SDL_RenderClear(g_renderer);
        sjc_render_game(g_texture);
        sjc_capture_window();
        sjc_present_window(g_renderer);
        sjc_pace();

        ++total_frames;
        if (g_shot_every > 0 && total_frames % g_shot_every == 0 && total_frames >= (std::getenv("SJC_SHOT_FROM") ? std::atoi(std::getenv("SJC_SHOT_FROM")) : 0)) {
            std::unique_lock<std::recursive_mutex> lock(g_paint_mutex, std::try_to_lock);
            if (lock.owns_lock() && g_canvas_buffer && g_canvas_buffer->pixels) {
                SDL_Surface* surf = SDL_CreateSurfaceFrom(CANVAS_W, CANVAS_H, SDL_PIXELFORMAT_ARGB8888, g_canvas_buffer->pixels, CANVAS_W * (int)sizeof(uint32_t));
                if (surf) {
                    std::string path = "frame_" + std::to_string(total_frames) + ".bmp";
                    SDL_SaveBMP(surf, path.c_str());
                    SDL_DestroySurface(surf);
                    std::cout << "[Video] Captured " << path << std::endl;
                }
            }
        }

        if (max_test_frames > 0 && total_frames >= max_test_frames) {
            std::cout << "[Engine] Test frames reached: " << max_test_frames << ". Exiting..." << std::endl;
            g_running = false;
        }

        for (auto& sp : g_scripted_presses) {
            if (sp.frame == total_frames) {
                sjc_send_key(sp.key, true);
            } else if (sp.frame + sjc_hold(10) == total_frames) {
                sjc_send_key(sp.key, false);
            }
        }

        ++frame_count;
        std::chrono::duration<double> fps_elapsed = now - fps_time;
        if (fps_elapsed.count() >= 1.0) {
            fps = frame_count;
            frame_count = 0;
            fps_time = now;
            sjc_update_title("Sonic Unleashed");
        }

        
    }

    sjc_finish();
    SDL_DestroyTexture(g_texture);
    SDL_DestroyRenderer(g_renderer);
    SDL_DestroyWindow(g_window);
    SDL_Quit();
    ExitProcess(0);
    return 0;
}
