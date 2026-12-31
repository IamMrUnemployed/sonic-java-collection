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

extern void a___clinit_____V();
extern void kart___clinit_____V();

extern void kart___init_____V(jref);
extern void kart__startApp____V(jref);
extern void kart__pauseApp____V(jref);
extern void kart__destroyApp___Z_V(jref, jint);

extern void a__keyPressed___I_V(jref, jint);
extern void a__keyReleased___I_V(jref, jint);
extern void a__paint___Ljavax_microedition_lcdui_Graphics__V(jref, jref);

static void init_all_classes() {
    a___clinit_____V();
    kart___clinit_____V();
}

static int CANVAS_W = 240;
static int CANVAS_H = 320;

SDL_AudioDeviceID g_audio_device = 0;
static SDL_Window*   g_window   = nullptr;
static SDL_Renderer* g_renderer = nullptr;
static SDL_Texture*  g_texture  = nullptr;
static SDL_Gamepad*  g_gamepad  = nullptr;

bool g_running = false;
static bool g_fullscreen = false;
static int  g_aspect_mode = 0; // 0=16:9 Widescreen, 1=4:3 Letterbox, 2=Integer
static int  g_scale_mode = 1;  // 0=Nearest, 1=Bilinear
static bool g_show_fps = true;
static bool g_vsync = false;   // Unlimited FPS by default!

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
    return g_current_displayable;
}

static std::vector<jint> sjc_kart_held;
static void dispatch_press(jint key) {
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    if (!canvas) return;
    sjc_kart_held.erase(std::remove(sjc_kart_held.begin(), sjc_kart_held.end(), key), sjc_kart_held.end());
    sjc_kart_held.push_back(key);
    a__keyPressed___I_V(canvas, key);
}

static void dispatch_release(jint key) {
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    if (!canvas) return;
    a__keyReleased___I_V(canvas, key);
    sjc_kart_held.erase(std::remove(sjc_kart_held.begin(), sjc_kart_held.end(), key), sjc_kart_held.end());
    if (!sjc_kart_held.empty()) a__keyPressed___I_V(canvas, sjc_kart_held.back());
}

static void handle_gamepad_button(Uint8 button, bool down) {
    jint k = 0;
    switch (button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP:    k = KEY_UP; break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN:  k = KEY_DOWN; break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT:  k = KEY_LEFT; break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: k = KEY_RIGHT; break;
        case SDL_GAMEPAD_BUTTON_SOUTH:      k = KEY_FIRE; break;
        case SDL_GAMEPAD_BUTTON_EAST:       k = KEY_NUM5; break;
        case SDL_GAMEPAD_BUTTON_WEST:       k = KEY_NUM5; break;
        case SDL_GAMEPAD_BUTTON_NORTH:      k = KEY_FIRE; break;
        case SDL_GAMEPAD_BUTTON_START:      k = KEY_FIRE; break;
        case SDL_GAMEPAD_BUTTON_BACK:       k = KEY_SOFT2; break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  k = KEY_SOFT1; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: k = KEY_SOFT2; break;
        default: break;
    }
    if (k) {
        if (down) dispatch_press(k); else dispatch_release(k);
    }
}

struct ScriptedInput {
    int frame;
    jint key;
};
static std::vector<ScriptedInput> g_scripted_presses;
static int g_shot_every = 0;

#define SJC_PAUSE_KEY KEY_SOFT1
#define SJC_GAME_ID "kart"
#define SJC_DEFAULT_SPEED 1.4
#define SJC_HAS_PAINT_MUTEX 1
#include "collection_host.h"

int main(int argc, char* argv[]) {
    sjc_prepare();
    int max_test_frames = -1;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) {
            max_test_frames = std::stoi(argv[++i]);
        } else if (arg == "--shot-every" && i + 1 < argc) {
            g_shot_every = std::stoi(argv[++i]);
        } else if (arg == "--press" && i + 1 < argc) {
            std::string spec = argv[++i];
            size_t colon = spec.find(':');
            if (colon != std::string::npos) {
                int f = std::stoi(spec.substr(0, colon));
                int k = std::stoi(spec.substr(colon + 1));
                g_scripted_presses.push_back({f, (jint)k});
            }
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << std::endl;
        return 1;
    }

    int win_w = 960;
    int win_h = 720;
    g_window = SDL_CreateWindow("Sonic Racing Kart", win_w, win_h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!g_window) return 1;

    g_renderer = SDL_CreateRenderer(g_window, nullptr);
    if (!g_renderer) return 1;

    SDL_SetRenderVSync(g_renderer, g_vsync ? 1 : 0);
    SDL_SetRenderLogicalPresentation(g_renderer, CANVAS_W, CANVAS_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CANVAS_W, CANVAS_H);
    SDL_SetTextureScaleMode(g_texture, SDL_SCALEMODE_LINEAR);

    int num_gamepads = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&num_gamepads);
    if (gamepads && num_gamepads > 0) {
        g_gamepad = SDL_OpenGamepad(gamepads[0]);
        if (g_gamepad) {
            std::cout << "[Input] Controller connected: " << SDL_GetGamepadName(g_gamepad) << std::endl;
        }
        SDL_free(gamepads);
    }

    // Initialize global framebuffer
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

    // Launch Sonic Kart MIDlet
    using J2METhreadRunner = void(*)(jref);
    extern J2METhreadRunner g_thread_runner;
    extern void a__run____V(jref);
    g_thread_runner = a__run____V;

    using J2MECanvasPainter = void(*)(jref, jref);
    extern J2MECanvasPainter g_canvas_painter;
    sjc_start();
    g_canvas_painter = [](jref c, jref g) { sjc_frame_width=sjc_base_w; ++sjc_paints; Uint64 t0 = SDL_GetTicksNS(); a__paint___Ljavax_microedition_lcdui_Graphics__V(c, g); g_screen_graphics.trans_x=0; sjc_paint_ns += SDL_GetTicksNS() - t0; sjc_boundary("paint"); };

    init_all_classes();

    g_midlet_inst = j2me_new_object("kart");
    kart___init_____V(g_midlet_inst);
    kart__startApp____V(g_midlet_inst);

    g_running = true;

    using clock = std::chrono::high_resolution_clock;
    auto prev_time = clock::now();
    double accumulator = 0.0;
    const double TICK_STEP = 1.0 / 60.0;

    int frame_count = 0;
    static int total_frames = 0;
    int fps = 0;
    auto fps_time = clock::now();

    while (g_running) {
        auto now = clock::now();
        std::chrono::duration<double> dt = now - prev_time;
        prev_time = now;
        accumulator += dt.count();
        if (accumulator > 0.2) accumulator = 0.2;

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (sjc_event(ev)) continue;
            switch (ev.type) {
                case SDL_EVENT_QUIT:
                    g_running = false;
                    break;
                case SDL_EVENT_KEY_DOWN: {
                    if (ev.key.key == SDLK_ESCAPE) { g_running = false; break; }
                    if (ev.key.key == SDLK_F11) {
                        g_fullscreen = !g_fullscreen;
                        SDL_SetWindowFullscreen(g_window, g_fullscreen);
                        break;
                    }
                    if (ev.key.key == SDLK_F1) {
                        g_scale_mode = (g_scale_mode + 1) % 2;
                        SDL_SetTextureScaleMode(g_texture, g_scale_mode == 0 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
                        break;
                    }
                    if (ev.key.key == SDLK_F2) {
                        g_aspect_mode = (g_aspect_mode + 1) % 3;
                        SDL_RendererLogicalPresentation pres = SDL_LOGICAL_PRESENTATION_LETTERBOX;
                        if (g_aspect_mode == 1) pres = SDL_LOGICAL_PRESENTATION_LETTERBOX;
                        if (g_aspect_mode == 2) pres = SDL_LOGICAL_PRESENTATION_INTEGER_SCALE;
                        SDL_SetRenderLogicalPresentation(g_renderer, CANVAS_W, CANVAS_H, pres);
                        break;
                    }
                    if (ev.key.key == SDLK_F4) {
                        g_vsync = !g_vsync;
                        SDL_SetRenderVSync(g_renderer, g_vsync ? 1 : 0);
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
                    handle_gamepad_button(ev.gbutton.button, true);
                    break;
                case SDL_EVENT_GAMEPAD_BUTTON_UP:
                    handle_gamepad_button(ev.gbutton.button, false);
                    break;
                default: break;
            }
        }

        while (accumulator >= TICK_STEP) {
            accumulator -= TICK_STEP;
        }

        // Render (background thread paints synchronously via repaint() under g_paint_mutex)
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
            fps = frame_count;
            frame_count = 0;
            fps_time = now;
            sjc_update_title("Sonic Racing Kart");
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

extern "C" int sjc_kart_view(int world) {
    if(world==3 || (world==2 && sjc_frame_width!=CANVAS_W)) return CANVAS_W;
    sjc_frame_width=CANVAS_W;
    g_screen_graphics.trans_x=world ? (CANVAS_W-240)/2 : 0;
    return CANVAS_W;
}
