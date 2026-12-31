#include "j2me_runtime.h"
#include "j2me_stubs.h"
#include "j2me_glue.h"

#include <SDL3/SDL.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include <iostream>
#include <chrono>
#include <thread>
#include <string>
#include <algorithm>
#include <cmath>
#include <vector>

// Forward declarations from generated classes
extern void GloftSONJ___init_____V(jref);
extern void GloftSONJ__startApp____V(jref);
extern void GloftSONJ__pauseApp____V(jref);
extern void GloftSONJ__destroyApp___Z_V(jref, jint);

extern void a___clinit_____V();
extern void b___clinit_____V();
extern void c___clinit_____V();
extern void d___clinit_____V();
extern void f___clinit_____V();
extern void g___clinit_____V();
extern void GloftSONJ___clinit_____V();
extern void h___clinit_____V();
extern void i___clinit_____V();
extern void j___clinit_____V();
extern void k___clinit_____V();
extern void l___clinit_____V();
extern void m___clinit_____V();
extern void n___clinit_____V();

static void init_all_classes() {
    h___clinit_____V();
    g___clinit_____V();
    n___clinit_____V();
    b___clinit_____V();
    a___clinit_____V();
    c___clinit_____V();
    d___clinit_____V();
    f___clinit_____V();
    GloftSONJ___clinit_____V();
    i___clinit_____V();
    j___clinit_____V();
    k___clinit_____V();
    l___clinit_____V();
    m___clinit_____V();

    j2me_put_static_jint("b.aq:Z", 1);
    j2me_put_static_jint("g.aM:Z", 1);
}

extern void b__keyPressed___I_V(jref, jint);
extern void b__keyReleased___I_V(jref, jint);
extern void b__pointerPressed___II_V(jref, jint, jint);
extern void b__pointerReleased___II_V(jref, jint, jint);
extern void b__pointerDragged___II_V(jref, jint, jint);
extern void g__paint___Ljavax_microedition_lcdui_Graphics__V(jref, jref);
extern void g__run____V(jref);

static int CANVAS_W = 640;
static int CANVAS_H = 360;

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
        case SDLK_Q:     case SDLK_1: case SDLK_C: return KEY_SOFT1;
        case SDLK_E:     case SDLK_2: case SDLK_V: return KEY_SOFT2;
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

static bool sjc_touch_point(jint key,int& px,int& py){
    bool confirm=key==KEY_FIRE||key==KEY_NUM5||key==KEY_SOFT1;
    if(j2me_get_static_jint("b.b:I")==6){
        if(confirm){px=35;py=335;return true;}
        if(key==KEY_SOFT2){px=603;py=335;return true;}
        if(key==KEY_LEFT){px=65;py=135;return true;}
        if(key==KEY_RIGHT){px=570;py=135;return true;}
        return false;
    }
    // In a run (state 10) the softkeys tap the pause button; on results (15) Space retries
    // and the softkeys open the map.
    if(j2me_get_static_jint("b.b:I")==10 && (key==KEY_SOFT1||key==KEY_SOFT2)){px=604;py=30;return true;}
    // Pause menu (9): Space or the softkeys resume, Up/Down scroll the menu.
    if(j2me_get_static_jint("b.b:I")==9){
        // Space/E resume: d(10) from the pause state continues the run (b.L checks previous state 9).
        if(confirm||key==KEY_SOFT2){ b__b___I_V(29); b__d___I_V(10); return false; }
        if(key==KEY_UP){px=320;py=142;return true;}
        if(key==KEY_DOWN){px=320;py=334;return true;}
        return false;
    }
    if(j2me_get_static_jint("b.b:I")==15){
        if(confirm){px=611;py=335;return true;}
        if(key==KEY_SOFT1||key==KEY_SOFT2){px=35;py=333;return true;}
    }
    // The sound prompt (state 3) is answered yes with its check button.
    if(confirm && j2me_get_static_jint("b.b:I")==3){px=35;py=332;return true;}
    if(confirm){px=CANVAS_W/2;py=CANVAS_H/2;return true;}
    return false;
}
extern void b__d___I_V(jint);
static void dispatch_press(jint key) {
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    // Translate the fully loaded touch-confirm screen into a PC action.
    if((key==KEY_FIRE || key==KEY_NUM5 || key==KEY_SOFT1) && j2me_get_static_jint("b.b:I")==4
       && j2me_get_static_jint("b.J:Z") && j2me_get_static_jint("b.K:Z")) {
        int next=j2me_get_static_jint("b.bP:I");
        if(next>0){b__d___I_V(next);return;}
    }
    jref canvas = get_active_canvas();
    if (canvas) {
        if (key == KEY_FIRE && (j2me_get_static_jint("b.b:I") == 3 || j2me_get_static_jint("b.x:Z") != 0)) {
            key = KEY_SOFT1;
        }
        { int s = j2me_get_static_jint("b.b:I"); if (s != 6 && s != 9) b__keyPressed___I_V(canvas, key); }
        int px = 0, py = 0;
        if (sjc_touch_point(key, px, py)) b__pointerPressed___II_V(canvas, px, py);
    }
}

static void dispatch_release(jint key) {
    if (!key) return;
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    jref canvas = get_active_canvas();
    if (canvas) {
        int px = 0, py = 0;
        // Menus (6 map/level card, 9 pause) act on a key only together with the touch release.
        if (j2me_get_static_jint("b.b:I") == 6 || j2me_get_static_jint("b.b:I") == 9) {
            if (sjc_touch_point(key, px, py)) b__pointerReleased___II_V(canvas, px, py);
            b__keyPressed___I_V(canvas, key);
            b__keyReleased___I_V(canvas, key);
            return;
        }
        if (key == KEY_FIRE) {
            b__keyReleased___I_V(canvas, KEY_SOFT1);
        }
        b__keyReleased___I_V(canvas, key);
        if (sjc_touch_point(key, px, py)) b__pointerReleased___II_V(canvas, px, py);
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

#define SJC_PAUSE_KEY KEY_SOFT2
#define SJC_GAME_ID "runners"
#define SJC_HAS_PAINT_MUTEX 1
#include "collection_host.h"

extern void b__pointerPressed___II_V(jref, jint, jint);
extern void b__pointerReleased___II_V(jref, jint, jint);
extern void b__pointerDragged___II_V(jref, jint, jint);
int main(int argc, char* argv[]) {
    sjc_prepare();
    sjc_pointer = [](int kind, int x, int y) {
        jref canvas = get_active_canvas();
        if (!canvas) return;
        if (kind == 0) b__pointerPressed___II_V(canvas, x, y);
        else if (kind == 1) b__pointerReleased___II_V(canvas, x, y);
        else b__pointerDragged___II_V(canvas, x, y);
    };
    int max_test_frames = 0;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) {
            max_test_frames = std::atoi(argv[++i]);
        } else if (arg == "--shot-every" && i + 1 < argc) {
            g_shot_every = std::atoi(argv[++i]);
        } else if (arg == "--press" && i + 1 < argc) {
            std::string next_arg = argv[i + 1];
            auto colon = next_arg.find(':');
            if (colon != std::string::npos) {
                ++i;
                int f = std::atoi(next_arg.substr(0, colon).c_str());
                jint k = (jint)std::atoi(next_arg.substr(colon + 1).c_str());
                g_scripted_presses.push_back({f, k});
            } else if (i + 2 < argc) {
                int f = std::atoi(argv[++i]);
                jint k = (jint)std::atoi(argv[++i]);
                g_scripted_presses.push_back({f, k});
            }
        }
    }

    std::cout << "========================================\n";
    std::cout << " Sonic Runners Adventure PC (Native SDL3)\n";
    std::cout << " True 16:9 Widescreen & Unlimited FPS\n";
    std::cout << "========================================\n";

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        std::cerr << "[SDL] Init failed: " << SDL_GetError() << std::endl;
        return 1;
    }

    g_window = SDL_CreateWindow("Sonic Runners Adventure", 1280, 720, SDL_WINDOW_RESIZABLE);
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

    // Set thread runner callback so runtime can start game loop thread
    g_thread_runner = g__run____V;
    sjc_start();
    g_canvas_painter = [](jref c, jref g) { ++sjc_paints; Uint64 t0 = SDL_GetTicksNS(); g__paint___Ljavax_microedition_lcdui_Graphics__V(c, g); sjc_paint_ns += SDL_GetTicksNS() - t0; sjc_boundary("paint"); };

    // Initialize all classes static members (<clinit>)
    sjc_screen_state = [] { return (int)j2me_get_static_jint("b.b:I"); };
    init_all_classes();

    // Allocate & initialize MIDlet
    g_midlet_inst = j2me_new_object("GloftSONJ");
    GloftSONJ___init_____V(g_midlet_inst);
    GloftSONJ__startApp____V(g_midlet_inst);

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
                        SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_LETTERBOX;
                        if (g_aspect_mode == 1) mode = SDL_LOGICAL_PRESENTATION_LETTERBOX;
                        else if (g_aspect_mode == 2) mode = SDL_LOGICAL_PRESENTATION_INTEGER_SCALE;
                        SDL_SetRenderLogicalPresentation(g_renderer, CANVAS_W, CANVAS_H, mode);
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
                case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
                    jref canvas = get_active_canvas();
                    if (canvas && ev.button.button == SDL_BUTTON_LEFT) {
                        float fx = ev.button.x;
                        float fy = ev.button.y;
                        SDL_RenderCoordinatesFromWindow(g_renderer, fx, fy, &fx, &fy);
                        b__pointerPressed___II_V(canvas, (jint)fx, (jint)fy);
                    }
                    break;
                }
                case SDL_EVENT_MOUSE_BUTTON_UP: {
                    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
                    jref canvas = get_active_canvas();
                    if (canvas && ev.button.button == SDL_BUTTON_LEFT) {
                        float fx = ev.button.x;
                        float fy = ev.button.y;
                        SDL_RenderCoordinatesFromWindow(g_renderer, fx, fy, &fx, &fy);
                        b__pointerReleased___II_V(canvas, (jint)fx, (jint)fy);
                    }
                    break;
                }
                case SDL_EVENT_MOUSE_MOTION: {
                    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
                    jref canvas = get_active_canvas();
                    if (canvas && (ev.motion.state & SDL_BUTTON_LMASK)) {
                        float fx = ev.motion.x;
                        float fy = ev.motion.y;
                        SDL_RenderCoordinatesFromWindow(g_renderer, fx, fy, &fx, &fy);
                        b__pointerDragged___II_V(canvas, (jint)fx, (jint)fy);
                    }
                    break;
                }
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
        if (total_frames % 50 == 0) {
            int nonWhite = 0;
            uint32_t sampleOther = 0;
            int sampleX = 0, sampleY = 0;
            if (g_canvas_buffer && g_canvas_buffer->pixels) {
                for (int y = 0; y < CANVAS_H; ++y) {
                    for (int x = 0; x < CANVAS_W; ++x) {
                        uint32_t px = g_canvas_buffer->pixels[y * CANVAS_W + x];
                        if (px != 0xFFFFFFFF && px != 0x00FFFFFF) {
                            nonWhite++;
                            if (!sampleOther) { sampleOther = px; sampleX = x; sampleY = y; }
                        }
                    }
                }
            }
            printf("[FRAME %d] state=%d nonWhite=%d sample(0x%08X at %d,%d) clip=(%d,%d,%d,%d) trans=(%d,%d)\n",
                total_frames,
                (int)j2me_get_static_jint("b.b:I"),
                nonWhite, sampleOther, sampleX, sampleY,
                g_screen_graphics.clip_x, g_screen_graphics.clip_y, g_screen_graphics.clip_w, g_screen_graphics.clip_h,
                g_screen_graphics.trans_x, g_screen_graphics.trans_y);
            fflush(stdout);
        }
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
#ifdef _WIN32
            ExitProcess(0);
#endif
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
            sjc_update_title("Sonic Runners Adventure");
        }

        
    }

    if (g_midlet_inst) {
        GloftSONJ__pauseApp____V(g_midlet_inst);
        GloftSONJ__destroyApp___Z_V(g_midlet_inst, 1);
    }

    if (g_gamepad) SDL_CloseGamepad(g_gamepad);
    if (g_texture) sjc_finish();
    SDL_DestroyTexture(g_texture);
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    SDL_Quit();

    std::cout << "[Engine] Main loop cleanly terminated.\n";
    return 0;
}
