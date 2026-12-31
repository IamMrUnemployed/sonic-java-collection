#define ADVANCE_HOST
#include <SDL3/SDL.h>
#include "j2me_glue.h"
 #include <map>
#include <set>

#include <windows.h>
#include <atomic>
#include <mutex>
#include <vector>
#include <iostream>
extern void ab___clinit_____V();
extern void ae___clinit_____V();
extern void ah___clinit_____V();
extern void ai___clinit_____V();
extern void al___clinit_____V();
extern void ao___clinit_____V();
extern void ap___clinit_____V();
extern void au___clinit_____V();
extern void b___clinit_____V();
extern void ba___clinit_____V();
extern void bc___clinit_____V();
extern void be___clinit_____V();
extern void bj___clinit_____V();
extern void bl___clinit_____V();
extern void bn___clinit_____V();
extern void bq___clinit_____V();
extern void br___clinit_____V();
extern void by___clinit_____V();
extern void cc___clinit_____V();
extern void cd___clinit_____V();
extern void cg___clinit_____V();
extern void ci___clinit_____V();
extern void cj___clinit_____V();
extern void cm___clinit_____V();
extern void cp___clinit_____V();
extern void ct___clinit_____V();
extern void cu___clinit_____V();
extern void dh___clinit_____V();
extern void di___clinit_____V();
extern void dj___clinit_____V();
extern void do___clinit_____V();
extern void dr___clinit_____V();
extern void ds___clinit_____V();
extern void dw___clinit_____V();
extern void dx___clinit_____V();
extern void eg___clinit_____V();
extern void eh___clinit_____V();
extern void ei___clinit_____V();
extern void ek___clinit_____V();
extern void el___clinit_____V();
extern void en___clinit_____V();
extern void eo___clinit_____V();
extern void ep___clinit_____V();
extern void eq___clinit_____V();
extern void es___clinit_____V();
extern void ex___clinit_____V();
extern void fc___clinit_____V();
extern void fd___clinit_____V();
extern void fh___clinit_____V();
extern void fi___clinit_____V();
extern void fo___clinit_____V();
extern void fp___clinit_____V();
extern void fq___clinit_____V();
extern void fr___clinit_____V();
extern void g___clinit_____V();
extern void h___clinit_____V();
extern void k___clinit_____V();
extern void l___clinit_____V();
extern void r___clinit_____V();
extern void t___clinit_____V();
extern void u___clinit_____V();
extern void v___clinit_____V();
extern void x___clinit_____V();
extern void y___clinit_____V();
static void on_paint(jref self,jref g){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"fj")) { fj__paint___Ljavax_microedition_lcdui_Graphics__V(self,g); return; }}
static void on_run(jref self){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"br")) { br__run____V(self); return; }if(!strcmp(type,"fb")) { fb__run____V(self); return; }}
static void on_keyPressed(jref self,jint k){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"fj")) { fj__keyPressed___I_V(self,k); return; }}
static void on_keyReleased(jref self,jint k){ if(!self)return;const char* type=sjc_classof(self);if(!type)return;if(!strcmp(type,"fj")) { fj__keyReleased___I_V(self,k); return; }}

static constexpr int BASE_W=480;int BASE_H=800;
static const wchar_t* TITLE=L"Sonic Advance - Native preview";

bool g_running=true;
SDL_AudioDeviceID g_audio_device=0;
extern void (*g_thread_runner)(jref);
extern jref g_current_displayable;
std::atomic<unsigned> paints{0};
static int keyState=0;
unsigned int j2me_get_key_states(){return keyState;}
void j2me_dispatch_key_pressed(jint k){if(g_current_displayable)on_keyPressed(g_current_displayable,k);}
void j2me_dispatch_key_released(jint k){if(g_current_displayable)on_keyReleased(g_current_displayable,k);}
static std::mutex swapLock;
static uint32_t complete[480*854];
static bool firstZoneVisible(){
 if(!g_canvas_buffer)return false;
 auto rgb=[](int x,int y){return g_canvas_buffer->pixels[x*BASE_W+BASE_W-1-y]&0xffffff;};
 return rgb(145,60)==0x13b2ff && rgb(210,95)==0xc70055 && rgb(180,130)==0xebe3ad;
}
static std::atomic<int> optionRow{0};
#include "options.h"
#include "book.h"
static std::atomic<bool> wantPause{false};
bool pcPause(){return wantPause.exchange(false);}
static std::atomic<int> answer{-1},dialog{0};
static bool yes=false;
int pcAnswer(){return dialog?answer.exchange(-1):-2;}
static int pauseRow=0;
static int pauseCount(){return screenCode==7?7:5;}
static int pauseY(){return (pauseCount()==7?91:149)+58*pauseRow;}static std::atomic<int> menuState{0};
static void pointer(int kind,int x,int y){UINT m=kind==0?WM_LBUTTONDOWN:kind==1?WM_LBUTTONUP:WM_MOUSEMOVE;if(!g_current_displayable)return; int sx=BASE_W-1-y,sy=x;std::lock_guard<std::recursive_mutex> lk(g_paint_mutex);
 static bool zoneTap=false;
 if(m==WM_LBUTTONDOWN)zoneTap=x>=140&&x<228&&y>=50&&y<138&&firstZoneVisible();
 if(zoneTap){sx=402;sy=405;if(m==WM_LBUTTONUP)zoneTap=false;}
 if(m==WM_LBUTTONDOWN)fj__pointerPressed___II_V(g_current_displayable,sx,sy);
 else if(m==WM_LBUTTONUP)fj__pointerReleased___II_V(g_current_displayable,sx,sy);
 else fj__pointerDragged___II_V(g_current_displayable,sx,sy);
}
extern void fp__c___I_V(jint);extern void fp__d___I_V(jint);static void sendkey(jint k,bool down){int w=k==KEY_SOFT2?VK_ESCAPE:VK_RETURN;static std::set<int> menuKeys;
 static std::map<int,std::pair<int,int>> taps;
 if(!down&&taps.count(k)){auto pair=taps[k];taps.erase(k);pointer(1,pair.first,pair.second);return;}
 static std::map<int,int> heldOptions;
 if(!down&&heldOptions.count(k)){j2me_dispatch_key_released(heldOptions[k]);heldOptions.erase(k);return;}
 if(!down&&menuKeys.erase(k))return;
 if(down&&dialog){
 menuKeys.insert(k);
 if(k==KEY_LEFT||k==KEY_RIGHT)yes=k==KEY_LEFT;
 if(k==KEY_SOFT2)answer=1;
 if(k==KEY_SOFT1||k==KEY_FIRE)answer=yes?0:1;
 return;
 }
 if(down&&k==KEY_SOFT2&&menuState==12){
 menuKeys.insert(k);pauseRow=0;
 for(int held:{4,8,16,32,64})fp__d___I_V(held);
 wantPause=true;return;
 }
 if(down&&menuState==21&&k!=KEY_SOFT2){
 menuKeys.insert(k);int n=guide().size();
 if(k==KEY_UP||k==KEY_DOWN)guideScroll=std::clamp(guideScroll+(k==KEY_UP?-65:65),0,guideMax);
 else{guidePage=(guidePage+(k==KEY_LEFT?n-1:1))%n;guideScroll=0;}
 return;
 }
 if(down&&menuState==25&&k!=KEY_SOFT2){
 menuKeys.insert(k);
 if(k==KEY_UP||k==KEY_DOWN){optionRow=(optionRow+(k==KEY_UP?3:1))%4;return;}
 if(k==KEY_LEFT||k==KEY_RIGHT||k==KEY_FIRE||k==KEY_SOFT1){
 if(optionRow==1){int key=k==KEY_LEFT?KEY_LEFT:KEY_RIGHT;menuKeys.erase(k);heldOptions[k]=key;j2me_dispatch_key_pressed(key);}
 else if(optionRow!=3||k==KEY_FIRE||k==KEY_SOFT1){
 int x=BASE_H/2+(optionRow==0?80:optionRow==2?-27:0),y=optionRow==0?135:optionRow==2?345:415;
 menuKeys.erase(k);taps[k]={x,y};pointer(0,x,y);}
 }
 return;
 }
 if(down&&k==KEY_SOFT2){for(int held:{4,8,16,32,64})fp__d___I_V(held);}
 if(menuState==12&&k==KEY_SOFT1)k=KEY_FIRE;
 if(g_current_displayable&&down&&(k==KEY_DOWN||k==KEY_UP)){
 auto vec=sjc_vector(j2me_get_static_jref("be.a:Ljava/util/Vector;"));
 if(menuState==22){pauseRow=(pauseRow+(k==KEY_UP?pauseCount()-1:1))%pauseCount();menuKeys.insert(k);return;}}
 if(k==KEY_SOFT2||k==KEY_FIRE||k==KEY_SOFT1){  if(g_current_displayable&&(w==VK_RETURN||w==VK_ESCAPE)){
    std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
    static int tx[3]={},ty[3]={};int i=k==KEY_FIRE?2:w==VK_ESCAPE;
     static bool jumping=false;
     if(k==KEY_FIRE){
       if(!down&&jumping){fp__d___I_V(4);jumping=false;return;}
       auto buttons=sjc_vector(j2me_get_static_jref("be.a:Ljava/util/Vector;"));
       if(down&&menuState==12){jumping=true;fp__c___I_V(4);return;}
     }
    if(down){
     auto vec=sjc_vector(j2me_get_static_jref("be.a:Ljava/util/Vector;"));
     bool playing=menuState==12;
     if(std::getenv("SJC_AUDIO_LOG"))std::cerr<<"action "<<k<<" listeners "<<(vec?vec->size():0)<<std::endl;
     bool zone=firstZoneVisible();
     auto pixel=[](int x,int y){x+=(BASE_H-800)/2;return g_canvas_buffer->pixels[x*BASE_W+BASE_W-1-y]&0xffffff;};
     bool paused=pixel(265,75)==0xffcc00 && pixel(265,110)==0xff9944 && pixel(528,350)==0xffcc00 && pixel(305,200)==0xffcc00;
     paused=paused||(menuState==22);if(playing||i==1)pauseRow=0;
     int x=paused?BASE_H/2:i==1?(playing?BASE_H-50:BASE_H-75):zone?405:playing?680:vec&&vec->size()>10?600:65;
     int y=paused?pauseY():i==1?(playing?40:410):zone?78:playing?375:vec&&vec->size()>10?300:420;
     if(menuState==20&&i!=1){x=BASE_H-75;y=410;}
     tx[i]=BASE_W-1-y;ty[i]=x;
     fj__pointerPressed___II_V(g_current_displayable,tx[i],ty[i]);
    }else fj__pointerReleased___II_V(g_current_displayable,tx[i],ty[i]);
    return;}
}if(down)j2me_dispatch_key_pressed(k);else j2me_dispatch_key_released(k);}
#define SJC_GAME_ID "advance"
static int CANVAS_W=BASE_H,CANVAS_H=BASE_W;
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
#include "region.h"
int main(int argc,char** argv){if(std::getenv("CHECKTRANS"))checkTransforms();
 char path[MAX_PATH];GetModuleFileNameA(nullptr,path,MAX_PATH);if(auto* end=strrchr(path,92)){*end=0;SetCurrentDirectoryA(path);}
 int cap=0;for(int i=1;i+1<argc;i++)if(!strcmp(argv[i],"--frames"))cap=atoi(argv[i+1]);
 struct Event{int at,down,x,y;};std::vector<Event> events;Event ev{};size_t idx=0;
 std::ifstream script("actions.txt");bool scripted=cap&&script.good();
 if(scripted)while(script>>ev.at>>ev.down>>ev.x>>ev.y)events.push_back(ev);
 // Keep truncated saves from early previews for recovery instead of reading beyond EOF.
 {std::ifstream file("save/rms.rms",std::ios::binary);
 std::vector<unsigned char> raw((std::istreambuf_iterator<char>(file)),{});file.close();
 if(raw.size()>=12 && raw[0]==1 && raw[1]==0 && raw[2]==0 && raw[3]==0){
  auto read32=[&](size_t k){return (uint32_t(raw[k])<<24)|(uint32_t(raw[k+1])<<16)|(uint32_t(raw[k+2])<<8)|raw[k+3];};
  size_t at=12;uint32_t count=read32(8);bool bad=false;
  for(uint32_t j=0;j<count;j++){
   if(at+2>raw.size()){bad=true;break;}
   size_t n=raw[at]*256+raw[at+1];at+=2;
   if(at+n+4>raw.size()){bad=true;break;}
   at+=n;size_t size=read32(at);at+=4;
   if(size>raw.size()-at){bad=true;break;}at+=size;
  }
  if(bad){auto backup="save/rms.truncated."+std::to_string(GetTickCount64())+".bak";
   if(!MoveFileA("save/rms.rms",backup.c_str())){std::cerr<<"Cannot preserve damaged save"<<std::endl;return 3;}
   std::cerr<<"Truncated save preserved in "<<backup<<std::endl;
   if(!cap)MessageBoxA(nullptr,"An incomplete save from an earlier preview was backed up in the save folder. Starting a new save.","Sonic Advance",MB_OK);}
 }}

 sjc_prepare();if(sjc_option("presentation","adaptive")=="adaptive"){sjc_present_width=CANVAS_W=BASE_H=854;}if(cap){sjc_settings["fullscreen"]="0";sjc_settings["resolution"]="1280x720";}
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD))return 2;
 g_window=SDL_CreateWindow("Sonic Advance",1280,720,SDL_WINDOW_RESIZABLE|(cap?SDL_WINDOW_HIDDEN:0));
 g_renderer=SDL_CreateRenderer(g_window,nullptr);
 g_texture=SDL_CreateTexture(g_renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,CANVAS_W,CANVAS_H);
 if(!g_texture){std::cerr<<SDL_GetError();return 3;}
 sjc_start();
 sjc_pointer=[](int kind,int x,int y){
 static int mouseKey=0;
 if(kind==1&&mouseKey){sendkey(mouseKey,false);mouseKey=0;return;}
 if(dialog){if(kind==0&&y>=228&&y<284)answer=x<BASE_H/2?0:1;return;}
 if(menuState==21){
 if(kind==0){mouseKey=y>409?KEY_SOFT2:x<BASE_H/2?KEY_LEFT:KEY_RIGHT;sendkey(mouseKey,true);}return;}
 if(menuState==25||menuState==20){
 if(kind!=0)return;
 int top=menuState==25?58:147;
 if(y>=top+75&&y<top+75+(menuState==25?240:60)&&abs(x-BASE_H/2)<240){
 if(menuState==25)optionRow=(y-top-75)/60;
 mouseKey=menuState==25&&optionRow==3?KEY_FIRE:x<BASE_H/2+80?KEY_LEFT:KEY_RIGHT;
 }else if(y>top+(menuState==25?310:135))mouseKey=KEY_SOFT2;
 if(mouseKey)sendkey(mouseKey,true);
 return;
 }
 pointer(kind,x,y);};sjc_ambient=false;
 g_canvas_buffer=new J2MEImage(BASE_W,BASE_H,true);
 g_screen_graphics.target=g_canvas_buffer->pixels;g_screen_graphics.target_w=BASE_W;g_screen_graphics.target_h=BASE_H;g_screen_graphics.clip_w=BASE_W;g_screen_graphics.clip_h=BASE_H;
 g_thread_runner=on_run;g_timer_task_runner=on_run;g_canvas_painter=[](jref self,jref g){on_paint(self,g);++paints;
 auto buttons=sjc_vector(j2me_get_static_jref("be.a:Ljava/util/Vector;"));if(getenv("TRACEKEYS")&&buttons&&int(buttons->size())!=menuState)fprintf(stderr,"MENU %d key %d\n",int(buttons->size()),j2me_get_static_jint("fp.a:I"));
 screenCode=j2me_get_static_jint("es.Z:I");
 if(getenv("TRACEKEYS")){static int was=-1,di=-1;int next=j2me_get_static_jint("di.a:B");if(was!=screenCode||di!=next){was=screenCode;di=next;fprintf(stderr,"STATE %d %d %d\n",was,di,buttons?int(buttons->size()):0);}}
 int state=screenCode,level=j2me_get_static_jint("di.a:B");
 int next=buttons?int(buttons->size()):0;
 if(state==3)next=17;
 else if(state==11)next=25;
 else if(state==12||state==13)next=21;
 else if((state==16||state==7)){
 if(level==0)next=12;
 else if(level==1)next=22;
 else if(level==6)next=21;
 else if(level==7)next=20;
 else if(next==12)next=10;
 }
 if(state==16||state==7){
 if(level!=0)wantPause=false;
 }
 if(next!=25)optionRow=0;
 int confirm=state==19?1:state==14?2:(state==16||state==7)&&level>=8&&level<=11?level-5:state==29?7:0;
 if(confirm!=dialog){yes=false;answer=-1;dialog=confirm;}
 menuState=next;
 {std::lock_guard<std::mutex> lock(swapLock);memcpy(complete,g_canvas_buffer->pixels,480*BASE_H*4);}};
ab___clinit_____V();
ae___clinit_____V();
ah___clinit_____V();
ai___clinit_____V();
al___clinit_____V();
ao___clinit_____V();
ap___clinit_____V();
au___clinit_____V();
b___clinit_____V();
ba___clinit_____V();
bc___clinit_____V();
be___clinit_____V();
bj___clinit_____V();
bl___clinit_____V();
bn___clinit_____V();
bq___clinit_____V();
br___clinit_____V();
by___clinit_____V();
cc___clinit_____V();
cd___clinit_____V();
cg___clinit_____V();
ci___clinit_____V();
cj___clinit_____V();
cm___clinit_____V();
cp___clinit_____V();
ct___clinit_____V();
cu___clinit_____V();
dh___clinit_____V();
di___clinit_____V();
dj___clinit_____V();
do___clinit_____V();
dr___clinit_____V();
ds___clinit_____V();
dw___clinit_____V();
dx___clinit_____V();
eg___clinit_____V();
eh___clinit_____V();
ei___clinit_____V();
ek___clinit_____V();
el___clinit_____V();
en___clinit_____V();
eo___clinit_____V();
ep___clinit_____V();
eq___clinit_____V();
es___clinit_____V();
ex___clinit_____V();
fc___clinit_____V();
fd___clinit_____V();
fh___clinit_____V();
fi___clinit_____V();
fo___clinit_____V();
fp___clinit_____V();
fq___clinit_____V();
fr___clinit_____V();
g___clinit_____V();
h___clinit_____V();
k___clinit_____V();
l___clinit_____V();
r___clinit_____V();
t___clinit_____V();
u___clinit_____V();
v___clinit_____V();
x___clinit_____V();
y___clinit_____V();
 jref app=j2me_new_object("GloftSOAD");GloftSOAD___init_____V(app);GloftSOAD__startApp____V(app);


 int frames=0;auto start=SDL_GetTicksNS();
 std::vector<uint32_t> frame(BASE_W*BASE_H);
 while(g_running){
 SDL_Event e;while(SDL_PollEvent(&e)){
 if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)g_running=false;
 else if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_F11)SDL_SetWindowFullscreen(g_window,g_fullscreen=!g_fullscreen);
 else sjc_event(e);}
 sjc_flush_keys();
 {std::lock_guard<std::mutex> l(swapLock);for(int x=0;x<BASE_H;x++)for(int y=0;y<480;y++)frame[y*BASE_H+x]=complete[x*480+479-y];}

 if(dialog){
 const char* prompts[]={"","Delete all saved game data?","Exit Sonic Advance?","Retry this act?","Change act?","Return to the main menu?","Exit Sonic Advance?","Overwrite saved progress?"};
 const int w=BASE_H;int code=dialog;
 if(code>0&&code<=7){
 for(int y=0;y<480;y++)for(int x=0;x<w;x++)frame[y*w+x]=((x/24+y/24)%2)?0xffd1edff:0xfff0f8ff;
 HDC dc=CreateCompatibleDC(nullptr);BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=540;bi.bmiHeader.biHeight=-180;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 void* px=nullptr;auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&px,nullptr,0);
 if(bmp){auto old=SelectObject(dc,bmp);
 auto line=[&](int x,int y,int width,int height,const char* str,bool blue,int size){
 auto font=CreateFontA(-size,0,0,0,800,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");auto prev=SelectObject(dc,font);
 RECT rect{x,y,x+width,y+height};auto brush=CreateSolidBrush(blue?RGB(8,39,108):RGB(255,204,0));FillRect(dc,&rect,brush);DeleteObject(brush);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,blue?RGB(255,255,255):RGB(8,39,108));DrawTextA(dc,str,-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);SelectObject(dc,prev);DeleteObject(font);};
 line(0,0,540,78,prompts[code],true,27);line(0,78,270,56,"YES",!yes,23);line(270,78,270,56,"NO",yes,23);line(0,134,540,46,"Left / Right   Select      Enter   Confirm      Esc   Cancel",true,17);
 GdiFlush();for(int y=0;y<180;y++)for(int x=0;x<540;x++)frame[(150+y)*w+(w-540)/2+x]=0xff000000|((uint32_t*)px)[y*540+x];SelectObject(dc,old);DeleteObject(bmp);}
 DeleteDC(dc);}
 }
 if(menuState==21&&!dialog)book(frame,BASE_H);else guidePage=guideScroll=0;
 if(menuState==22){
 for(int j=-9;j<=9;j++)for(int x=0;x<12-abs(j);x++)frame[(pauseY()+j)*BASE_H+BASE_H/2-130+x]=0xff003276;
 }
 if(menuState==20||menuState==25){
 auto white=[](uint32_t q){q&=0xffffff;return q==0xeeeeee||q==0xffffff;};
 if(!dialog&&(screenCode==11||menuState==25||(white(frame[110*BASE_H+200])&&white(frame[310*BASE_H+200]))))optionsPanel(frame,BASE_H,menuState==25);
 }
 static std::vector<uint32_t> prior;if(prior!=frame){++sjc_paints;prior=frame;}sjc_frame_width=CANVAS_W;
 sjc_upload(g_texture,nullptr,frame.data(),CANVAS_W*4);SDL_RenderClear(g_renderer);sjc_render_game(g_texture);
 ++frames;
 if(cap&&scripted&&(frames%60==0||(frames>1600&&frames<1800&&frames%10==0))){
 auto surf=SDL_CreateSurfaceFrom(CANVAS_W,CANVAS_H,SDL_PIXELFORMAT_ARGB8888,frame.data(),CANVAS_W*4);
 SDL_SaveBMP(surf,("f"+std::to_string(frames)+".bmp").c_str());SDL_DestroySurface(surf);}
 sjc_present_window(g_renderer);sjc_pace();
 if(frames%std::max(1,(int)sjc_rate)==0)sjc_update_title("Sonic Advance");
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
