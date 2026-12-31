#include <SDL3/SDL.h>
#include "j2me_glue.h"
#include <map>
#include <set>

#include <windows.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <iostream>
extern void a___clinit_____V();
extern void b___clinit_____V();
extern void c___clinit_____V();
extern void d___clinit_____V();
extern void e___clinit_____V();
static void on_paint(jref self,jref g){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"d")) { d__paint___Ljavax_microedition_lcdui_Graphics__V(self,g); return; }}
static void on_run(jref self){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"d")) { d__run____V(self); return; }if(!strcmp(type,"e")) { e__run____V(self); return; }}
static void on_keyPressed(jref self,jint k){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"d")) { d__keyPressed___I_V(self,k); return; }}
static void on_keyReleased(jref self,jint k){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"d")) { d__keyReleased___I_V(self,k); return; }}

static constexpr int BASE_W=240,BASE_H=320;
static const wchar_t* TITLE=L"Sonic at the Olympic Games - Native preview";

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
static std::mutex displayLock;
static uint32_t sideDraw[568*320],sideFront[568*320];
static bool hasSide=false,stage=false,frontStage=false;
static unsigned layers=0;
void skyBand(int y,int height,int color){
 int a=std::clamp(y,0,320),b=std::clamp(y+height,0,320);
 if(a<b){std::fill(sideDraw+a*568,sideDraw+b*568,0xff000000u|color);hasSide=true;}
}
void tileDraw(int line,jref g,jref s,int x,int y,int a){
 auto draw=javax_microedition_lcdui_Graphics__drawImage___Ljavax_microedition_lcdui_Image_III_V;
 draw(g,s,x,y,a);
 if(!s||!g)return;
 auto im=(J2MEImage*)s;auto gr=(J2MEGraphics*)g;

 if(gr->target!=g_canvas_buffer->pixels)return;
 int step=0,bit=0;
 // Extend each parallax plane using its actual origin, vertical anchor and texture.
 switch(line){
 case 20293: case 20322:step=j2me_get_static_jint("b.aB:I");bit=1;break;
 case 20534:step=im->width;bit=2;break;
 case 20574:step=im->width;bit=4;break;
 case 20610:step=im->width;bit=8;break;
 case 20696:step=im->width;stage=true;bit=16;break;
 case 20712:step=282;bit=32;break;
 case 20733:step=282;bit=64;break;
 case 20746:step=282;bit=128;break;
 case 20759:return;
 case 20768:step=282;bit=256;break;
 case 20827:step=j2me_get_static_jint("b.bk:I");bit=512;break;
 case 20919:if(x< -164||x>404)return;break;
 case 21994:step=im->width;bit=1024;break;
 case 3400:case 27560:case 27576:case 21907:case 28442:break;
 case 22298:case 4950:case 5091:case 5411:break;
 default:return;
 }
 if(layers&bit)return;
 layers|=bit;
 J2MEGraphics ext=*gr;ext.target=sideDraw;ext.target_w=568;ext.target_h=320;
 ext.clip_x=0;ext.clip_w=568;ext.clip_y=0;ext.clip_h=320;
 int left=x+164;
 if(step>0){
 if(line==21994&&x>=0){ext.clip_x=std::clamp(left,0,568);ext.clip_w=568-ext.clip_x;}
 left=(left%step+step)%step;
 if(left)left-=step;
 for(int i=left;i<568;i+=step)draw(&ext,s,i,y,a);
 }else draw(&ext,s,left,y,a);
 hasSide=true;
}
static bool hasHurdles=false;static bool drawingSide=false,hasGauge=false,frontGauge=false;
extern void b__a___Ljavax_microedition_lcdui_Graphics_IIZ_V(jref,jint,jint,jint);
void hurdleExtra(jref g,int x,int y,int hit){
 if(drawingSide)return;
 hasHurdles=true;
 if(x < -205 || x>445)return;
 drawingSide=true;
 J2MEGraphics ext{};ext.target=sideDraw;ext.target_w=ext.clip_w=568;ext.target_h=ext.clip_h=320;
 b__a___Ljavax_microedition_lcdui_Graphics_IIZ_V((jref)&ext,x+164,y,hit);
 drawingSide=false;hasSide=true;
 if(getenv("RACELOG")){static int last=-999;if(abs(x-last)>6){fprintf(stderr,"hurdle %d %d %d\n",x,y,hit);last=x;}}
}
extern void b__a___Ljavax_microedition_lcdui_Graphics_IIIIIILjavax_microedition_lcdui_Image__V(jref,int,int,int,int,int,int,jref);
void worldSprite(jref g,int x,int y,int a,int b,int c,int d,jref image){
 if(getenv("FLIGHT_LOG")&&image&&image==j2me_get_static_jref("b.w:Ljavax/microedition/lcdui/Image;")){static int last=-999;if(abs(x-last)>3){last=x;fprintf(stderr,"plate %d %d\n",x,y);}}
 auto draw=b__a___Ljavax_microedition_lcdui_Graphics_IIIIIILjavax_microedition_lcdui_Image__V;
 draw(g,x,y,a,b,c,d,image);
 if(x < -230||x>460||!image|| (x>=64&&x<176))return;
 J2MEGraphics ext{};ext.target=sideDraw;ext.target_w=ext.clip_w=568;ext.target_h=ext.clip_h=320;
 draw(&ext,x+164,y,a,b,c,d,image);hasSide=true;
}
extern jint b__b___I_I(jint);
extern void g__a___Ljavax_microedition_lcdui_Graphics_IIIIIILjavax_microedition_lcdui_Image_I_V(jref,int,int,int,int,int,int,jref,int);
static void trackLog(const char* tag,int x,int y){
 if(!getenv("FLIGHT_LOG"))return;
 static std::map<std::string,int> last;
 if(abs(last[tag]-x)>4){last[tag]=x;fprintf(stderr,"%s %d %d\n",tag,x,y);}
}
void wideFlight(jref g,int x,int y,int cols,int rows,int u,int v,jref img,int flip){
 auto paint=g__a___Ljavax_microedition_lcdui_Graphics_IIIIIILjavax_microedition_lcdui_Image_I_V;
 paint(g,x,y,cols,rows,u,v,img,flip);
 if(!img||x< -320||x>404)return;
 J2MEGraphics ext{};ext.target=sideDraw;ext.target_w=ext.clip_w=568;ext.target_h=ext.clip_h=320;
 paint(&ext,x+164,y,cols,rows,u,v,img,flip);
 trackLog("spear",x,y);hasSide=true;
}
void futureSpots(int index,int y,jref img){
 if(!img||index<0)return;
 int mode=j2me_get_static_jint("b.a:I");
 if(mode!=1&&mode!=2&&mode!=4)return;
 int cam=j2me_get_static_jint("b.p:I");
 int w=((J2MEImage*)img)->width;
 for(int j=index+1;j<=index+4;j++){
 int pos=b__b___I_I(j);if(pos<0)break;
 int x=((int64_t(pos)*15)>>8)-w/2-cam;
 if(x>404)break;
 if(x+w<=240)continue;
 J2MEGraphics ext{};ext.target=sideDraw;ext.target_w=ext.clip_w=568;ext.target_h=ext.clip_h=320;
 b__a___Ljavax_microedition_lcdui_Graphics_IIIIIILjavax_microedition_lcdui_Image__V(&ext,x+164,y,1,4,0,3,img);
 hasSide=true;trackLog("future",x,y);
 }}
void noteGauge(int value,int y,int style){
 hasGauge=true;
 if(getenv("RACELOG")){static int last[2]={-999,-999};if(value!=last[!!y]){fprintf(stderr,"power %d %d %d\n",value,y,style);last[!!y]=value;}}
}
static uint32_t front[BASE_W*BASE_H]={},copyBuffer[BASE_W*BASE_H]={};
static std::atomic<unsigned> published{0};
static std::atomic<bool> autoAnswers{true};
static void renderTrack(){
 if(!hasHurdles)return;
 auto a=(jint*)j2me_get_static_jref("b.u:[I");auto hits=(jint*)j2me_get_static_jref("b.x:[I");
 if(!a||!hits)return;
 int n=std::min(j2me_array_length(a),j2me_array_length(hits));
 int cam=j2me_get_static_jint("b.p:I");
 int y=j2me_get_static_jint("b.v:I")+2*j2me_get_static_jint("b.w:I")+2-j2me_get_static_jint("b.ap:I")-j2me_get_static_jint("b.aD:I")-j2me_get_static_jint("b.q:I");
 for(int i=0;i<n;i++){
 int x=((int64_t(j2me_array_get(a,i))*15)>>8)-cam;
 if(x < -205||x>425||(x>=50&&x<=190))continue;
 hurdleExtra(nullptr,x,y,j2me_array_get(hits,i)==1);
 }
}
static void publish(){
 static uint64_t prev=0;auto now=SDL_GetTicksNS();
 if(now-prev<8000000)return;
 prev=now;
 if(autoAnswers&&g_current_displayable){
 static Uint64 last=0,first=now;
 auto *px=g_canvas_buffer->pixels;
 uint64_t hash=14695981039346656037ULL;
 for(int y=53;y<93;y++)for(int x=52;x<194;x++){hash^=px[y*240+x]&0xffffff;hash*=1099511628211ULL;}
 if(now-first>30000000000ULL)autoAnswers=false;
 if((hash==0x52c44341a7127725ULL||hash==0x469d7029a5334373ULL)&&now-last>300000000ULL){
  auto self=g_current_displayable;
  auto n=j2me_get_field_jint(self,"d.F:I");auto selected=j2me_get_field_jint(self,"d.G:I");
  if(std::getenv("SJC_AUDIO_LOG"))std::cerr<<"boot selection "<<selected<<" of "<<n<<std::endl;
  if(n==2||n==6)j2me_put_field_jint(self,"d.G:I",0);
  d__keyPressed___I_V(self,KEY_SOFT1);
  d__keyReleased___I_V(self,KEY_SOFT1);
  last=now;
 }
 }
 std::lock_guard<std::mutex> l(displayLock);
 if(hasSide)memcpy(sideFront,sideDraw,sizeof(sideDraw));
 else memset(sideFront,0,sizeof(sideFront));
 frontStage=stage;frontGauge=hasGauge;memcpy(front,g_canvas_buffer->pixels,sizeof(front));++published;
}
#include <deque>
static std::mutex inputLock;
static std::deque<std::pair<jint,bool>> keys;
static std::atomic<bool> pending{false};
static void sendkey(jint k,bool down){
 std::lock_guard<std::mutex> l(inputLock);keys.emplace_back(k,down);pending=true;
}
void olympicKeys(){
 if(!pending)return;
 std::lock_guard<std::mutex> l(inputLock);
 std::set<jint> changed;
 while(!keys.empty()){
 auto [k,down]=keys.front();
 if(!changed.insert(k).second)break;
 keys.pop_front();
 if(down)j2me_dispatch_key_pressed(k);else j2me_dispatch_key_released(k);
 }
 pending=!keys.empty();
}
#define SJC_GAME_ID "olympic"
static int CANVAS_W=BASE_W,CANVAS_H=BASE_H;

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
#include "region.h"
#include "wide.h"
int main(int argc,char** argv){if(std::getenv("CHECKTRANS"))checkTransforms();
 char path[MAX_PATH];GetModuleFileNameA(nullptr,path,MAX_PATH);if(auto* end=strrchr(path,92)){*end=0;SetCurrentDirectoryA(path);}
 int cap=0;for(int i=1;i+1<argc;i++)if(!strcmp(argv[i],"--frames"))cap=atoi(argv[i+1]);
 struct Event{int at,down,x,y;};std::vector<Event> events;Event ev{};size_t idx=0;
 std::ifstream script("actions.txt");bool scripted=cap&&script.good();
 if(scripted)while(script>>ev.at>>ev.down>>ev.x>>ev.y)events.push_back(ev);

 sjc_prepare();if(sjc_ambient){sjc_ambient=false;sjc_edge_fit=true;sjc_present_width=CANVAS_W=(BASE_H==240?426:568);}if(cap){sjc_settings["fullscreen"]="0";sjc_settings["resolution"]="1280x720";}
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))return 2;
 g_window=SDL_CreateWindow("Sonic at the Olympic Games",1280,720,SDL_WINDOW_RESIZABLE|(cap?SDL_WINDOW_HIDDEN:0));
 g_renderer=SDL_CreateRenderer(g_window,nullptr);
 g_texture=SDL_CreateTexture(g_renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,CANVAS_W,CANVAS_H);
 if(!g_texture){std::cerr<<SDL_GetError();return 3;}
 sjc_start();autoAnswers=sjc_boot_enabled();
 g_canvas_buffer=new J2MEImage(BASE_W,BASE_H,true);
 g_screen_graphics.target=g_canvas_buffer->pixels;g_screen_graphics.target_w=BASE_W;g_screen_graphics.target_h=BASE_H;g_screen_graphics.clip_w=BASE_W;g_screen_graphics.clip_h=BASE_H;
 g_thread_runner=on_run;g_timer_task_runner=on_run;g_canvas_painter=[](jref self,jref g){if(hasSide)memset(sideDraw,0,sizeof(sideDraw));layers=0;stage=false;hasSide=false;hasGauge=false;hasHurdles=false;on_paint(self,g);renderTrack();++paints;publish();};
a___clinit_____V();
b___clinit_____V();
c___clinit_____V();
d___clinit_____V();
e___clinit_____V();
 jref app=j2me_new_object("MIDletBasic");MIDletBasic___init_____V(app);MIDletBasic__startApp____V(app);


 int frames=0;auto start=SDL_GetTicksNS();
 std::vector<uint32_t> frame(BASE_W*BASE_H);
 while(g_running){
 SDL_Event e;while(SDL_PollEvent(&e)){
 if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)g_running=false;
 else if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_F11)SDL_SetWindowFullscreen(g_window,g_fullscreen=!g_fullscreen);
 else sjc_event(e);}
 sjc_flush_keys();
 static std::vector<uint32_t> extra(568*320);bool gauge,live;
 {std::lock_guard<std::mutex> l(displayLock);live=frontStage;gauge=frontGauge;memcpy(extra.data(),sideFront,sizeof(sideFront));memcpy(frame.data(),front,sizeof(front));}

 static std::vector<uint32_t> prior;bool changed=prior!=frame;if(changed){++sjc_paints;prior=frame;}sjc_frame_width=CANVAS_W;
 static std::vector<uint32_t> scene,clean;
 if(live&&CANVAS_W==568){
 scene=extra;
 for(int y=0;y<320;y++)memcpy(scene.data()+568*y+164,frame.data()+240*y,960);
 for(auto &p:scene)p|=0xff000000;
 clean.clear();
 }else{
 if(changed||clean.empty())landscape(clean,frame);
 scene=clean;
 if(CANVAS_W==568)for(int y=0;y<320;y++)for(int x=0;x<568;x++){
 if(x>=164&&x<404)continue;
 auto px=extra[y*568+x];if(px)scene[y*568+x]=px|0xff000000;
 }
 }
 sjc_upload(g_texture,nullptr,scene.data(),CANVAS_W*4);SDL_RenderClear(g_renderer);sjc_render_game(g_texture);
 ++frames;
 if(cap&&scripted&&((getenv("SIDETEST")&&frames>=2700&&frames%6==0)||frames%60==0||(frames>1600&&frames<1800&&frames%10==0))){
 auto surf=SDL_CreateSurfaceFrom(CANVAS_W,CANVAS_H,SDL_PIXELFORMAT_ARGB8888,scene.data(),CANVAS_W*4);
 SDL_SaveBMP(surf,("f"+std::to_string(frames)+".bmp").c_str());SDL_DestroySurface(surf);}
 sjc_present_window(g_renderer);sjc_pace();
 if(frames%std::max(1,(int)sjc_rate)==0)sjc_update_title("Sonic at the Olympic Games");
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

