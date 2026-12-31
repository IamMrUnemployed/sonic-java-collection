#include <SDL3/SDL.h>
#include "j2me_glue.h"
#include <map>
#include <set>

#include <windows.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <iostream>
extern void c___clinit_____V();
extern void d___clinit_____V();
extern void f___clinit_____V();
extern void h___clinit_____V();
extern void j___clinit_____V();
extern void k___clinit_____V();
extern void m___clinit_____V();
extern void n___clinit_____V();
extern void r___clinit_____V();
extern void t___clinit_____V();
extern void z___clinit_____V();
static void on_paint(jref self,jref g){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"f")) { z__paint___Ljavax_microedition_lcdui_Graphics__V(self,g); return; }if(!strcmp(type,"v")) { v__paint___Ljavax_microedition_lcdui_Graphics__V(self,g); return; }if(!strcmp(type,"w")) { w__paint___Ljavax_microedition_lcdui_Graphics__V(self,g); return; }if(!strcmp(type,"z")) { z__paint___Ljavax_microedition_lcdui_Graphics__V(self,g); return; }}
static void on_run(jref self){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"f")) { z__run____V(self); return; }if(!strcmp(type,"g")) { g__run____V(self); return; }if(!strcmp(type,"z")) { z__run____V(self); return; }}
static void on_keyPressed(jref self,jint k){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"f")) { z__keyPressed___I_V(self,k); return; }if(!strcmp(type,"z")) { z__keyPressed___I_V(self,k); return; }}
static void on_keyReleased(jref self,jint k){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"f")) { z__keyReleased___I_V(self,k); return; }if(!strcmp(type,"z")) { z__keyReleased___I_V(self,k); return; }}

static constexpr int BASE_W=240,BASE_H=320;
static const wchar_t* TITLE=L"Sonic Cricket - Native preview";

bool g_running=true;
SDL_AudioDeviceID g_audio_device=0;
extern void (*g_thread_runner)(jref);
extern jref g_current_displayable;
std::atomic<unsigned> paints{0};
static std::atomic<unsigned> keyState{0};
static unsigned mask(jint k){switch(k){case KEY_UP:return 2;case KEY_LEFT:return 4;case KEY_RIGHT:return 32;case KEY_DOWN:return 64;case KEY_FIRE:return 256;default:return 0;}}
unsigned int j2me_get_key_states(){return keyState;}
void j2me_dispatch_key_pressed(jint k){keyState.fetch_or(mask(k));if(g_current_displayable)on_keyPressed(g_current_displayable,k);}
void j2me_dispatch_key_released(jint k){keyState.fetch_and(~mask(k));if(g_current_displayable)on_keyReleased(g_current_displayable,k);}
#include <deque>
static std::mutex displayLock,inputLock;
static std::deque<std::pair<int,bool>> pendingKeys;
static uint32_t hud[240*320],shown[240*320];
static bool hasMap=false,hasMeter=false,wideBat=false,showMap=false,showMeter=false;
static int activeScreen=0;
static J2MEGraphics hudTarget;
extern "C" void __real__Z56sjc_virtual_f__c___Ljavax_microedition_lcdui_Graphics__VPvS_(jref,jref);
extern "C" void __wrap__Z56sjc_virtual_f__c___Ljavax_microedition_lcdui_Graphics__VPvS_(jref obj,jref g){
 if(wideBat&&g&&static_cast<J2MEGraphics*>(g)->target_w==240){
 hudTarget=*(J2MEGraphics*)g;hudTarget.target=hud;hasMap=true;g=&hudTarget;
 }
 __real__Z56sjc_virtual_f__c___Ljavax_microedition_lcdui_Graphics__VPvS_(obj,g);
}
#define BAT
static uint32_t front[BASE_W*BASE_H]={},copyBuffer[BASE_W*BASE_H]={};
static std::atomic<unsigned> published{0};
static void publish(){
 static uint64_t prev=0;auto now=SDL_GetTicksNS();
 if(now-prev<8000000)return;
 prev=now;std::lock_guard<std::mutex> l(displayLock);
 memcpy(front,g_canvas_buffer->pixels,sizeof(front));
 activeScreen=j2me_get_static_jint("f.SCREEN:I");showMap=hasMap;showMeter=hasMeter;
 if(hasMap||hasMeter)memcpy(shown,hud,sizeof(hud));++published;
}
void sjc_commit(){
 publish();if(hasMeter||hasMap)memset(hud,0,sizeof(hud));hasMap=hasMeter=false;
 // Only the simulation thread mutates the port's MIDP key table. Preserve a short tap for one tick.
 std::lock_guard<std::mutex> lock(inputLock);
 std::set<int> tick;
 while(!pendingKeys.empty()){
 auto [key,down]=pendingKeys.front();if(!tick.insert(key).second)break;
 pendingKeys.pop_front();
 if(down)j2me_dispatch_key_pressed(key);else j2me_dispatch_key_released(key);
 }
}
static void sendkey(jint k,bool down){if(k==KEY_NUM7)k=35;if(k==KEY_NUM5)k=42;std::lock_guard<std::mutex> lock(inputLock);pendingKeys.emplace_back(k,down);}
#define SJC_GAME_ID "cricket"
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
static jint sdl_key_to_j2me(SDL_Keycode k){switch(k){case SDLK_UP:return KEY_UP;case SDLK_DOWN:return KEY_DOWN;case SDLK_LEFT:return KEY_LEFT;case SDLK_RIGHT:return KEY_RIGHT;case SDLK_Q:return KEY_SOFT1;case SDLK_KP_MULTIPLY:case SDLK_ASTERISK:return 42;case SDLK_HASH:return 35;}return k>=48&&k<=57?k:0;}
#include "collection_host.h"
#include "region.h"
#include "wide.h"
int main(int argc,char** argv){if(std::getenv("CHECKTRANS"))checkTransforms();
 char path[MAX_PATH];GetModuleFileNameA(nullptr,path,MAX_PATH);if(auto* end=strrchr(path,92)){*end=0;SetCurrentDirectoryA(path);}
 int width=BASE_W;for(int i=1;i<argc;i++)if(!strcmp(argv[i],"--wide-experiment"))width=568;
 int cap=0;for(int i=1;i+1<argc;i++)if(!strcmp(argv[i],"--frames"))cap=atoi(argv[i+1]);
 struct Event{int at,down,x,y;};std::vector<Event> events;Event ev{};size_t idx=0;
 std::ifstream script("actions.txt");bool scripted=cap&&script.good();
 if(scripted)while(script>>ev.at>>ev.down>>ev.x>>ev.y)events.push_back(ev);

 sjc_prepare();if(sjc_ambient){sjc_ambient=false;sjc_edge_fit=true;sjc_present_width=CANVAS_W=(BASE_H==240?426:568);}wideBat=CANVAS_W==568;if(cap){sjc_settings["fullscreen"]="0";sjc_settings["resolution"]="1280x720";}
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))return 2;
 g_window=SDL_CreateWindow("Sonic Cricket",1280,720,SDL_WINDOW_RESIZABLE|(cap?SDL_WINDOW_HIDDEN:0));
 g_renderer=SDL_CreateRenderer(g_window,nullptr);
 g_texture=SDL_CreateTexture(g_renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,CANVAS_W,CANVAS_H);
 if(!g_texture){std::cerr<<SDL_GetError();return 3;}
 sjc_start();
 g_canvas_buffer=new J2MEImage(width,BASE_H,true);
 g_screen_graphics.target=g_canvas_buffer->pixels;g_screen_graphics.target_w=width;g_screen_graphics.target_h=BASE_H;g_screen_graphics.clip_w=width;g_screen_graphics.clip_h=BASE_H;
 g_thread_runner=on_run;g_timer_task_runner=on_run;g_canvas_painter=[](jref self,jref g){on_paint(self,g);++paints;};
c___clinit_____V();
d___clinit_____V();
f___clinit_____V();
h___clinit_____V();
j___clinit_____V();
k___clinit_____V();
m___clinit_____V();
n___clinit_____V();
r___clinit_____V();
t___clinit_____V();
z___clinit_____V();
 jref app=j2me_new_object("CricketMIDlet");CricketMIDlet___init_____V(app);CricketMIDlet__startApp____V(app);
 if(g_current_displayable&&!(*sjc_pending_slot()))z__showNotify____V(g_current_displayable);
 if(*sjc_pending_slot())std::cerr<<"MIDlet exception: "<<sjc_classof(*sjc_pending_slot())<<std::endl;


 int frames=0;auto start=SDL_GetTicksNS();
 std::vector<uint32_t> frame(BASE_W*BASE_H);
 while(g_running){
 SDL_Event e;while(SDL_PollEvent(&e)){
 if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)g_running=false;
 else if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_F11)SDL_SetWindowFullscreen(g_window,g_fullscreen=!g_fullscreen);
 else if((e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_KEY_UP)&&e.key.key==SDL_GetKeyFromName(sjc_option("attack","C").c_str())){if(!e.key.repeat)sjc_button(1000+(int)e.key.scancode,35,e.type==SDL_EVENT_KEY_DOWN);}else sjc_event(e);}
 sjc_flush_keys();
 static uint32_t overlay[240*320];bool map,meter;int screen;
 {std::lock_guard<std::mutex> l(displayLock);memcpy(frame.data(),front,sizeof(front));map=showMap;meter=showMeter;screen=activeScreen;
 if(map||meter)memcpy(overlay,shown,sizeof(shown));}

 static std::vector<uint32_t> prior;bool changed=prior!=frame;if(changed){++sjc_paints;prior=frame;}sjc_frame_width=CANVAS_W;
 static std::vector<uint32_t> scene,bg;if(changed||bg.empty())landscape(bg,frame);scene=bg;
 if(wideBat&&(map||meter)){
 for(int y=201;y<301;y++)for(int x=0;x<240;x++){
 auto pixel=overlay[y*240+x];if(!pixel)continue;
 if(map&&x>=150)scene[y*568+320+x]=pixel|0xff000000;
 if(meter&&x<100)scene[y*568+x]=pixel|0xff000000;
 }}
 if(wideBat&&screen==14){
 static uint32_t label[108*17]={};static std::string before;
 std::string key=sjc_controller?"Start":sjc_option("pause","Escape");if(key=="Escape")key="Esc";
 std::string title=key+"   Menu";
 if(before!=title){
 before=title;BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=108;bi.bmiHeader.biHeight=-17;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 HDC dc=CreateCompatibleDC(nullptr);void* ptr=nullptr;auto bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&ptr,nullptr,0);
 if(bitmap){auto old=SelectObject(dc,bitmap);auto font=CreateFontA(-13,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");auto of=SelectObject(dc,font);
 RECT r{0,0,108,17};auto br=CreateSolidBrush(RGB(237,83,46));FillRect(dc,&r,br);DeleteObject(br);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));TextOutA(dc,8,0,title.c_str(),int(title.size()));GdiFlush();memcpy(label,ptr,sizeof(label));
 SelectObject(dc,of);DeleteObject(font);SelectObject(dc,old);DeleteObject(bitmap);}DeleteDC(dc);}
 for(int y=0;y<17;y++)for(int x=0;x<108;x++)scene[(303+y)*568+x]=label[y*108+x]|0xff000000;
 }
 sjc_upload(g_texture,nullptr,scene.data(),CANVAS_W*4);SDL_RenderClear(g_renderer);sjc_render_game(g_texture);
 ++frames;
 if(cap&&scripted&&(frames%60==0||(frames>1600&&frames<1800&&frames%10==0))){
 auto surf=SDL_CreateSurfaceFrom(CANVAS_W,CANVAS_H,SDL_PIXELFORMAT_ARGB8888,scene.data(),CANVAS_W*4);
 SDL_SaveBMP(surf,("f"+std::to_string(frames)+".bmp").c_str());SDL_DestroySurface(surf);}
 sjc_present_window(g_renderer);sjc_pace();
 if(frames%std::max(1,(int)sjc_rate)==0)sjc_update_title("Sonic Cricket");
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
