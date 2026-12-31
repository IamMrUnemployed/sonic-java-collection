#define SJC_HUD_RECTS 1
#include "j2me_runtime.h"
#include "j2me_stubs.h"
#include "j2me_glue.h"

#include <SDL3/SDL.h>
#include <iostream>
#include <chrono>
#include <thread>
#include <string>
#include <algorithm>
#include <cmath>
#include <vector>

// Forward declarations of class initializers (<clinit>)
extern void a___clinit_____V();
extern void aa___clinit_____V();
extern void ab___clinit_____V();
extern void ac___clinit_____V();
extern void c___clinit_____V();
extern void d___clinit_____V();
extern void e___clinit_____V();
extern void f___clinit_____V();
extern void g___clinit_____V();
extern void GloftSORA___clinit_____V();
extern void h___clinit_____V();
extern void i___clinit_____V();
extern void j___clinit_____V();
extern void k___clinit_____V();
extern void l___clinit_____V();
extern void m___clinit_____V();
extern void n___clinit_____V();
extern void o___clinit_____V();
extern void q___clinit_____V();
extern void r___clinit_____V();
extern void s___clinit_____V();
extern void t___clinit_____V();
extern void u___clinit_____V();
extern void v___clinit_____V();
extern void w___clinit_____V();
extern void x___clinit_____V();
extern void y___clinit_____V();
extern void z___clinit_____V();

// MIDlet lifecycle
extern void GloftSORA___init_____V(jref);
extern void GloftSORA__startApp____V(jref);
extern void GloftSORA__pauseApp____V(jref);
extern void GloftSORA__destroyApp___Z_V(jref, jint);

// Canvas methods in o
extern void o__keyPressed___I_V(jref, jint);
extern void o__keyReleased___I_V(jref, jint);
extern void o__paint___Ljavax_microedition_lcdui_Graphics__V(jref, jref);
extern void o__run____V(jref);

static void init_all_classes() {
    e___clinit_____V();
    j2me_put_static_jint("e.a:I", g_screen_graphics.target_w);
    t___clinit_____V();
    a___clinit_____V();
    o___clinit_____V();
    h___clinit_____V();
    aa___clinit_____V();
    ab___clinit_____V();
    ac___clinit_____V();
    c___clinit_____V();
    d___clinit_____V();
    f___clinit_____V();
    g___clinit_____V();
    GloftSORA___clinit_____V();
    i___clinit_____V();
    j___clinit_____V();
    k___clinit_____V();
    l___clinit_____V();
    m___clinit_____V();
    n___clinit_____V();
    q___clinit_____V();
    r___clinit_____V();
    s___clinit_____V();
    u___clinit_____V();
    v___clinit_____V();
    w___clinit_____V();
    x___clinit_____V();
    y___clinit_____V();
    z___clinit_____V();

    j2me_put_static_jint("t.a:Z", 0);
    j2me_put_static_jint("h.ag:I", 800);
    j2me_put_static_jint("h.ah:I", 480);
}

static int CANVAS_W = 800;
static int CANVAS_H = 480;

SDL_AudioDeviceID g_audio_device = 0;
static SDL_Window*   g_window   = nullptr;
static SDL_Renderer* g_renderer = nullptr;
static SDL_Texture*  g_texture  = nullptr;
static SDL_Gamepad*  g_gamepad  = nullptr;

bool g_running = false;
static bool g_fullscreen = false;
static int  g_aspect_mode = 0; // 0=16:9 / 5:3 Widescreen Stretch, 1=Letterbox 4:3, 2=Integer
static int  g_scale_mode = 1;  // 0=Nearest (Pixel Art), 1=Bilinear (Smooth HD)
static bool g_show_fps = true;
static bool g_vsync = false;   // Unlimited FPS by default!

using J2METhreadRunner = void(*)(jref);
extern J2METhreadRunner g_thread_runner;

using J2MECanvasPainter = void(*)(jref, jref);
extern J2MECanvasPainter g_canvas_painter;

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
        case SDLK_7: return KEY_NUM7;
        case SDLK_8: return KEY_NUM8;
        case SDLK_9: return KEY_NUM9;
        default: return 0;
    }
}

static jref g_midlet_inst = nullptr;

static jref get_active_canvas() {
    extern jref g_current_displayable;
    if (g_current_displayable) return g_current_displayable;
    return j2me_get_static_jref("GloftSORA.a:Lh;");
}

static bool sjc_touch_controls_visible();   // sjc_draw.h
static jint sjc_as_sent[16] = {};
static jint sjc_as_key(jint key, bool down) {
    const int slot = key & 15;
    if (!down && sjc_as_sent[slot]) { jint k = sjc_as_sent[slot]; sjc_as_sent[slot] = 0; return k; }
    const bool race = sjc_touch_controls_visible();
    jint k = key;
    if (key == KEY_LEFT) k = KEY_NUM4; else if (key == KEY_RIGHT) k = KEY_NUM6;
    else if (key == KEY_UP) k = KEY_NUM2;
    else if (key == KEY_DOWN) k = race ? KEY_STAR : KEY_NUM8;
    else if (key == KEY_FIRE) k = race ? KEY_NUM8 : KEY_NUM5;
    else if (key == KEY_NUM5) k = race ? KEY_NUM5 : KEY_STAR;
    if (down) sjc_as_sent[slot] = k;
    return k;
}
static void dispatch_press(jint key) {
    key = sjc_as_key(key, true);
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    if (canvas) {
        o__keyPressed___I_V(canvas, key);
    }
}

static void dispatch_release(jint key) {
    key = sjc_as_key(key, false);
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    if (canvas) {
        o__keyReleased___I_V(canvas, key);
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
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  k = KEY_SOFT1; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: k = KEY_SOFT2; break;
        case SDL_GAMEPAD_BUTTON_START:      k = KEY_FIRE; break;
        default: break;
    }
    if (down) dispatch_press(k);
    else dispatch_release(k);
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

#define SJC_PAUSE_KEY KEY_SOFT1
#define SJC_GAME_ID "allstars"
#define SJC_HAS_PAINT_MUTEX 1
#include "collection_host.h"

extern void h__pointerPressed___II_V(jref, jint, jint);
extern void h__pointerReleased___II_V(jref, jint, jint);
extern void h__pointerDragged___II_V(jref, jint, jint);
int main(int argc, char* argv[]) {
    sjc_prepare();
    sjc_pointer = [](int kind, int x, int y) {
        jref canvas = get_active_canvas();
        if (!canvas) return;
        if (kind == 0) h__pointerPressed___II_V(canvas, x, y);
        else if (kind == 1) h__pointerReleased___II_V(canvas, x, y);
        else h__pointerDragged___II_V(canvas, x, y);
    };
    int max_test_frames = 0;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) {
            max_test_frames = std::atoi(argv[++i]);
        } else if (arg == "--shot-every" && i + 1 < argc) {
            g_shot_every = std::atoi(argv[++i]);
        } else if (arg == "--press" && i + 1 < argc) {
            std::string spec = argv[++i];
            size_t cpos = spec.find(':');
            if (cpos != std::string::npos) {
                int f = std::stoi(spec.substr(0, cpos));
                jint k = (jint)std::stoi(spec.substr(cpos + 1));
                g_scripted_presses.push_back({f, k});
            } else if (i + 1 < argc) {
                int f = std::atoi(spec.c_str());
                jint k = (jint)std::atoi(argv[++i]);
                g_scripted_presses.push_back({f, k});
            }
        }
    }

    std::cout << "========================================\n";
    std::cout << " Sonic & All-Stars Racing PC (Native SDL3)\n";
    std::cout << " True 16:9 Widescreen & Unlimited FPS\n";
    std::cout << "========================================\n";

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::cerr << "[SDL] Init failed: " << SDL_GetError() << std::endl;
        return 1;
    }

    g_window = SDL_CreateWindow("Sonic & All-Stars Racing", 1280, 768, SDL_WINDOW_RESIZABLE);
    if (!g_window) {
        std::cerr << "[SDL] Window creation failed: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return 1;
    }

    g_renderer = SDL_CreateRenderer(g_window, nullptr);
    if (!g_renderer) {
        std::cerr << "[SDL] Renderer creation failed: " << SDL_GetError() << std::endl;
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
        CANVAS_W,
        CANVAS_H
    );
    if (!g_texture) {
        std::cerr << "[SDL] Texture creation failed: " << SDL_GetError() << std::endl;
        SDL_DestroyRenderer(g_renderer);
        SDL_DestroyWindow(g_window);
        SDL_Quit();
        return 1;
    }

    update_scale_mode();

    // Universal runtime framebuffer setup
    extern J2MEImage* g_canvas_buffer;
    extern J2MEGraphics g_screen_graphics;
    if (!g_canvas_buffer) {
        g_canvas_buffer = new J2MEImage(CANVAS_W, CANVAS_H, true);
    }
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
    g_thread_runner = o__run____V;
    sjc_start();
    g_canvas_painter = [](jref c, jref g) { ++sjc_paints; Uint64 t0 = SDL_GetTicksNS(); o__paint___Ljavax_microedition_lcdui_Graphics__V(c, g); sjc_paint_ns += SDL_GetTicksNS() - t0; sjc_boundary("paint"); };

    // Initialize all classes static members (<clinit>)
    init_all_classes();

    // Allocate & initialize MIDlet
    g_midlet_inst = j2me_new_object("GloftSORA");
    GloftSORA___init_____V(g_midlet_inst);
    GloftSORA__startApp____V(g_midlet_inst);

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

        // Ticks
        while (accumulator >= TICK_STEP) {
            accumulator -= TICK_STEP;
        }

        // Render (background thread paints synchronously via repaint() under g_paint_mutex)
        extern J2MEImage* g_canvas_buffer;
        {
            std::unique_lock<std::recursive_mutex> lock(g_paint_mutex, std::try_to_lock);
            if (lock.owns_lock() && g_canvas_buffer && g_canvas_buffer->pixels) {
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
            fps = (int)(frame_count / fps_elapsed.count());
            frame_count = 0;
            fps_time = now;
            sjc_update_title("Sonic & All-Stars Racing");
        }

        
    }

    if (g_gamepad) SDL_CloseGamepad(g_gamepad);
    if (g_texture) sjc_finish();
    SDL_DestroyTexture(g_texture);
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    SDL_Quit();
    ExitProcess(0);
    return 0;
}
