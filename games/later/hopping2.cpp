#define HOP_MENU
#include <SDL3/SDL.h>
#include "j2me_glue.h"
#include <map>
#include <set>

#include <windows.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <iostream>
static std::atomic<bool> hopPaused{false};
static std::atomic<int> hopLevel{35};
static int lastLevel=35;
static void adjustHop(jint);
static std::map<jref,J2MEPlayer> players;
static std::set<jref> active;
void hopTick(){while(hopPaused.load())SDL_Delay(8);
 for(auto &entry:players){
 auto a=entry.first;
 if(!active.count(a)||sjc_midi_playing(&entry.second))continue;
 auto target=j2me_get_field_jref(a,"listener");
 if(!target||j2me_get_field_jint(target,"hopping2/screen.PlBufF:Z"))continue;
 active.erase(a);
 hopping2_screen__mediaAction___Lcom_nttdocomo_ui_MediaPresenter_II_V(target,a,3,0);
 }}
void hopAudio(jref a,bool play){
 active.erase(a);
 auto* p=&players[a];sjc_midi_stop(p);if(!play)return;
 jref ref=j2me_get_field_jref(a,"sound");if(!ref)return;
 std::string name=j2me_get_string_utf8(ref);name=name.substr(name.find_last_of('/')+1);
 if(name.size()<5||name.substr(name.size()-4)!=".mld")return;
 p->midi_path="sound/"+name.substr(0,name.size()-4)+".mid";p->is_midi=true;
 p->volume=hopLevel.load();p->loop_count=1;active.insert(a);
 if(std::getenv("SJC_AUDIO_LOG"))std::cerr<<p->midi_path<<std::endl;
 sjc_midi_start(p);}
static void on_run(jref self){hopping2_screen__run____V(self);}
static void on_paint(jref self,jref g){hopping2_screen__paint___Lcom_nttdocomo_ui_Graphics__V(self,g);}
static void on_keyPressed(jref,jint k){dojaKeys|=dojaMask(k);}
static void on_keyReleased(jref,jint k){dojaKeys&=~dojaMask(k);}
static constexpr int BASE_W=240,BASE_H=240;
static const wchar_t* TITLE=L"Sonic Hopping 2 - Native preview";

bool g_running=true;
SDL_AudioDeviceID g_audio_device=0;
extern void (*g_thread_runner)(jref);
extern jref g_current_displayable;
std::atomic<unsigned> paints{0};
static std::atomic<unsigned> keyState{0};
static unsigned mask(jint k){switch(k){case KEY_UP:return 2;case KEY_LEFT:return 4;case KEY_RIGHT:return 32;case KEY_DOWN:return 64;case KEY_FIRE:return 256;default:return 0;}}
unsigned int j2me_get_key_states(){return keyState;}
void j2me_dispatch_key_pressed(jint k){keyState.fetch_or(mask(k));on_keyPressed(g_current_displayable,k);}
void j2me_dispatch_key_released(jint k){keyState.fetch_and(~mask(k));on_keyReleased(g_current_displayable,k);}
static void sendkey(jint k,bool down){if(k==KEY_SOFT2||hopPaused){if(down)adjustHop(k);return;}if(k==KEY_SOFT1)k=KEY_FIRE;if(down)j2me_dispatch_key_pressed(k);else j2me_dispatch_key_released(k);}
#define SJC_GAME_ID "hopping2"
static int CANVAS_W=BASE_W,CANVAS_H=BASE_H;
#define SJC_HAS_PAINT_MUTEX 1
static SDL_Window* g_window;
static SDL_Renderer* g_renderer;
static SDL_Texture* g_texture;
static SDL_Gamepad* g_gamepad;
static int g_aspect_mode,g_scale_mode;
static bool g_vsync,g_fullscreen,g_sound_enabled=true,g_show_fps=true;
static void dispatch_press(jint k){sendkey(k,true);}
static void dispatch_release(jint k){sendkey(k,false);}
static jint sdl_key_to_j2me(SDL_Keycode k){switch(k){case SDLK_UP:return KEY_UP;case SDLK_DOWN:return KEY_DOWN;case SDLK_LEFT:return KEY_LEFT;case SDLK_RIGHT:return KEY_RIGHT;case SDLK_Q:return KEY_SOFT1;}return k>=48&&k<=57?k:0;}
#include "collection_host.h"
#include "hopmenu.h"
#include "region.h"
#include "wide.h"
int main(int argc,char** argv){if(std::getenv("CHECKTRANS"))checkTransforms();
 char path[MAX_PATH];GetModuleFileNameA(nullptr,path,MAX_PATH);if(auto* end=strrchr(path,92)){*end=0;SetCurrentDirectoryA(path);}
 int cap=0;for(int i=1;i+1<argc;i++)if(!strcmp(argv[i],"--frames"))cap=atoi(argv[i+1]);
 struct Event{int at,down,x,y;};std::vector<Event> events;Event ev{};size_t idx=0;
 std::ifstream script("actions.txt");bool scripted=cap&&script.good();
 if(scripted)while(script>>ev.at>>ev.down>>ev.x>>ev.y)events.push_back(ev);

 sjc_prepare();if(cap){sjc_settings["fullscreen"]="0";sjc_settings["resolution"]="1280x720";}
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))return 2;
 g_window=SDL_CreateWindow("Sonic Hopping 2",1280,720,SDL_WINDOW_RESIZABLE|(cap?SDL_WINDOW_HIDDEN:0));
 g_renderer=SDL_CreateRenderer(g_window,nullptr);
 g_texture=SDL_CreateTexture(g_renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,CANVAS_W,CANVAS_H);
 if(!g_texture){std::cerr<<SDL_GetError();return 3;}
 sjc_start();
 {std::ifstream file("volume.ini");int n;if(file>>n){hopLevel=std::clamp(n,0,100);if(n>0&&n<=100)lastLevel=n;}}
 g_canvas_buffer=new J2MEImage(BASE_W,BASE_H,true);
 g_screen_graphics.target=g_canvas_buffer->pixels;g_screen_graphics.target_w=BASE_W;g_screen_graphics.target_h=BASE_H;g_screen_graphics.clip_w=BASE_W;g_screen_graphics.clip_h=BASE_H;
 g_thread_runner=on_run;g_timer_task_runner=on_run;g_canvas_painter=[](jref self,jref g){on_paint(self,g);++paints;};
hopping2_screen___clinit_____V();
 dojaApp=j2me_new_object("hopping2/hopping2");hopping2_hopping2___init_____V(dojaApp);hopping2_hopping2__start____V(dojaApp);
 if(*sjc_pending_slot())std::cerr<<"startup exception"<<std::endl;

 int frames=0;auto start=SDL_GetTicksNS();
 std::vector<uint32_t> frame(BASE_W*BASE_H);
 while(g_running){
 SDL_Event e;while(SDL_PollEvent(&e)){
 if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)g_running=false;
 else if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_F11)SDL_SetWindowFullscreen(g_window,g_fullscreen=!g_fullscreen);
 else if(hopPaused && e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_M)adjustHop(KEY_FIRE);else sjc_event(e);}
 sjc_flush_keys();
 {std::unique_lock<std::recursive_mutex> l(g_paint_mutex,std::try_to_lock);if(l.owns_lock())memcpy(frame.data(),g_canvas_buffer->pixels,frame.size()*4);}

 static std::vector<uint32_t> prior;bool changed=prior!=frame;if(changed){++sjc_paints;prior=frame;}sjc_frame_width=CANVAS_W;
 static std::vector<uint32_t> scene;landscape(scene,frame);hopMenu(scene,CANVAS_W);
 sjc_upload(g_texture,nullptr,scene.data(),CANVAS_W*4);SDL_RenderClear(g_renderer);sjc_render_game(g_texture);
 ++frames;
 if(cap&&scripted&&(frames%60==0||(frames>1600&&frames<1800&&frames%10==0))){
 auto surf=SDL_CreateSurfaceFrom(CANVAS_W,CANVAS_H,SDL_PIXELFORMAT_ARGB8888,scene.data(),CANVAS_W*4);
 SDL_SaveBMP(surf,("f"+std::to_string(frames)+".bmp").c_str());SDL_DestroySurface(surf);}
 if(cap&&scripted&&frames%180==0){
 auto snap=SDL_RenderReadPixels(g_renderer,nullptr);
 if(snap){SDL_SaveBMP(snap,("window"+std::to_string(frames)+".bmp").c_str());SDL_DestroySurface(snap);}
 }
 sjc_present_window(g_renderer);sjc_pace();
 if(frames%std::max(1,(int)sjc_rate)==0)sjc_update_title("Sonic Hopping 2");
 if(cap&&scripted)while(idx<events.size()&&events[idx].at<=frames){auto t=events[idx++];if(t.y<0){
 SDL_Event event{};event.type=t.down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;event.key.down=t.down;
 event.key.key=t.x==13?SDLK_RETURN:t.x==32?SDLK_SPACE:t.x==27?SDLK_ESCAPE:t.x==39?SDLK_RIGHT:t.x==37?SDLK_LEFT:t.x==38?SDLK_UP:t.x==77?SDLK_M:t.x==88?SDLK_X:t.x==70?SDLK_F:SDLK_DOWN;
 event.key.scancode=SDL_GetScancodeFromKey(event.key.key,nullptr);event.key.windowID=SDL_GetWindowID(g_window);if(std::getenv("PADTEST")&&(t.x==13||t.x==32||t.x==27||(t.x>=37&&t.x<=40))){
 SDL_Event pad{};pad.type=t.down?SDL_EVENT_GAMEPAD_BUTTON_DOWN:SDL_EVENT_GAMEPAD_BUTTON_UP;
 pad.gbutton.which=g_gamepad?SDL_GetGamepadID(g_gamepad):1;
 pad.gbutton.button=t.x==13?SDL_GAMEPAD_BUTTON_BACK:t.x==32?SDL_GAMEPAD_BUTTON_SOUTH:t.x==27?SDL_GAMEPAD_BUTTON_START:t.x==37?SDL_GAMEPAD_BUTTON_DPAD_LEFT:t.x==38?SDL_GAMEPAD_BUTTON_DPAD_UP:t.x==39?SDL_GAMEPAD_BUTTON_DPAD_RIGHT:SDL_GAMEPAD_BUTTON_DPAD_DOWN;
 SDL_PushEvent(&pad);}else SDL_PushEvent(&event);}else if(sjc_pointer)sjc_pointer(!t.down,t.x,t.y);}
 if(cap&&frames>=cap){std::cout<<"Hz "<<frames*1e9/(SDL_GetTicksNS()-start)<<" paints "<<paints.load()<<" audio "<<g_audio_device<<std::endl;break;}
 }
 ExitProcess(0);}
