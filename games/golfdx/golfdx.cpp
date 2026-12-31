#define NOMINMAX
#include <windows.h>
#include <SDL3/SDL.h>
#include <bits/stdc++.h>
using namespace std;
string viewKey="Left Shift";
#include "dxsound.h"
constexpr int W=848,H=480;
using U=unsigned;
U *buf;
HDC dc;
map<int,HFONT> fonts;
void box(int x,int y,int w,int h,U c){
 RECT r{x,y,x+w,y+h};SetDCBrushColor(dc,RGB(c>>16,c>>8,c));FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void oval(int x,int y,int w,int h,U c){
 SetDCBrushColor(dc,RGB(c>>16,c>>8,c));Ellipse(dc,x-w,y-h,x+w+1,y+h+1);
}
void label(int x,int y,string t,int n=20,U c=0xffffff,int align=TA_LEFT){
 int face=japanese?-n:n;if(!fonts[face])fonts[face]=CreateFontA(-n,0,0,0,800,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,japanese?"Yu Gothic":"Segoe UI");
 SelectObject(dc,fonts[face]);SetTextAlign(dc,align);SetTextColor(dc,RGB(c>>16,c>>8,c));wstring str(t.size(),0);int count=MultiByteToWideChar(CP_UTF8,0,t.data(),t.size(),str.data(),str.size());TextOutW(dc,x,y,str.data(),count);
}
struct Sprite{
 int w,h;vector<U> a;
 void load(ifstream&f){f.read((char*)&w,4);f.read((char*)&h,4);if(!f||w<1||h<1||w>1024||h>1024)exit(3);a.resize(w*h);f.read((char*)a.data(),w*h*4);}
 void draw(int cx,int y,int height){
 GdiFlush();int width=w*height/h;
 for(int j=0;j<height;j++)for(int i=0;i<width;i++){
 int xx=cx+i-width/2,yy=y+j;U c=a[(j*h/height)*w+i*w/width];
 if(xx>=0&&xx<W&&yy>=0&&yy<H&&(c>>24)&&(c&0xffffff)!=0xff00ff)buf[yy*W+xx]=c;
 }}
 void part(int x,int y,int sx,int sy,int sw,int sh,int dw,int dh){
 GdiFlush();for(int j=0;j<dh;j++)for(int i=0;i<dw;i++){
 int u=sx+i*sw/dw,v=sy+j*sh/dh;
 if(u<0||u>=w||v<0||v>=h||x+i<0||x+i>=W||y+j<0||y+j>=H)continue;
 U c=a[v*w+u];if((c>>24)&&(c&0xffffff)!=0xff00ff)buf[(y+j)*W+x+i]=c;
 }}
}art[9],hud[12];
int timing=0;
void enlarge(const U* src,U* out,bool smooth){
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){
 int i=y*W+x,j=4*y*W+2*x;
 U c=src[i]&0xffffff,t=src[y?i-W:i]&0xffffff,b=src[y+1<H?i+W:i]&0xffffff,l=src[x?i-1:i]&0xffffff,r=src[x+1<W?i+1:i]&0xffffff;
 bool edge=l!=r&&t!=b;
 auto mix=[&](U d){if(!smooth)return d;return ((d&0xfefefe)>>1)+((c&0xfefefe)>>1)+(c&d&0x010101);};
 out[j]=edge&&l==t?mix(l):c;out[j+1]=edge&&r==t?mix(r):c;
 out[j+2*W]=edge&&l==b?mix(l):c;out[j+2*W+1]=edge&&r==b?mix(r):c;
 }}
string wording(const string& str){
 if(!japanese)return str;
 static map<string,string> jp={{"Driver","ドライバー"},{"3 wood","３番ウッド"},{"5 iron","５番アイアン"},{"9 iron","９番アイアン"},{"Wedge","ウェッジ"},{"Putter","パター"},{"Power","パワー"},{"Speed","スピード"},{"Impact","インパクト"},{"Penalty +1   /   Retry","ペナルティ ＋１"},{"Miss","ミス"},{"Stroke limit","打数上限"},{"Hole in one!","ホールインワン！"},{"Under par!","アンダーパー！"},{"Par","パー"},{"Holed out","ホールアウト"},{"SONIC","ソニック"},{"TAILS","テイルス"},{"AMY","エミー"},{"KNUCKLES","ナックルズ"}};
 auto i=jp.find(str);return i==jp.end()?str:i->second;
}


struct Pos{
 double x,z;
 Pos operator+(Pos p)const{return{x+p.x,z+p.z};}
 Pos operator-(Pos p)const{return{x-p.x,z-p.z};}
 Pos operator*(double v)const{return{x*v,z*v};}
 double dot(Pos p)const{return x*p.x+z*p.z;}
 double len()const{return hypot(x,z);}
};
struct Hole{
 int par;Pos tee,cup;vector<Pos> trees;unsigned char m[90000];signed char h[90000];
 int index(Pos p){return clamp(int((p.z+301)/2),0,299)*300+clamp(int((p.x+301)/2),0,299);}
 void load(ifstream&f){
 auto num=[&](){int n=0;f.read((char*)&n,4);return n;};
 auto point=[&](){return Pos{num()/100.,num()/100.};};
 par=num();tee=point();cup=point();int n=num();if(n<0||n>1000)exit(3);while(n--)trees.push_back(point());
 f.read((char*)m,90000);f.read((char*)h,90000);if(!f||m[index(cup)]!=5||m[index(tee)]!=0)exit(3);
 }
}course[2][9];
int view=1,player=0,hole=0,strokes=0,total=0,club=0,phase=0,tick=0,best=0;
int card[9],power[]={3,1,4,2},speed[]={3,2,4,3},impact[]={3,4,2,4};
string names[]={"SONIC","TAILS","KNUCKLES","AMY"},clubs[]={"Driver","3 wood","5 iron","9 iron","Wedge","Putter"};
int ranges[]={245,202,158,108,58,24};
bool paused=false;
double angle=0,meter=0,flight=0;Pos ball,endpos;
Hole& field(){return course[view][hole];}
double dist(){return (field().cup-ball).len();}
Pos dir(){return{sin(angle),-cos(angle)};}
double reach(){
 int m=field().m[field().index(ball)];
 return ranges[club]*(club==5?1:(.88+.04*power[player])*(m==3?.55:m==7?.67:m==1?.84:1));
}
void aim(){Pos d=field().cup-ball;angle=atan2(d.x,-d.z);club=5;if(field().m[field().index(ball)]!=5)while(club&&reach()<dist())club--;}
void beginHole(){strokes=0;ball=field().tee;phase=1;meter=0;aim();}
void swing(){sound(club==5?39:club<=1?7:club<=3?8:9);endpos=ball+dir()*(reach()*meter);strokes++;flight=0;phase=3;}
string msg;
void land(){
 auto& h=field();int k=h.index(endpos);msg="";sound(h.m[k]==4?19:h.m[k]==3?16:13);
 if(h.h[k]<0||h.m[k]==6||h.m[k]==4){strokes=min(12,strokes+1);msg="Penalty +1   /   Retry";}
 else ball=endpos;
 if(dist()<.65+.24*impact[player]||strokes>=12){
  msg=dist()>2?"Stroke limit":strokes==1?"Hole in one!":strokes<h.par?"Under par!":strokes==h.par?"Par":"Holed out";
  sound(22);total+=strokes;card[hole]=strokes;phase=4;
 }else{phase=1;meter=0;aim();}
}
void key(int k){
 if(!k)return;
 
 if(k==77){volume(level?0:60);return;}
 if(paused&&(k==37||k==39)){volume(level+(k==37?-10:10));return;}
 if(!phase||paused||k==27||k==88)sound(k==27?3:(k==32||k==13)?2:1);

 if(k==27){if(phase==5){phase=0;music(1);return;}if(phase)paused=!paused;return;}
 bool fire=k==13||k==32;
 if(paused){if(k==69){phase=0;paused=false;music(1);}else if(fire)paused=false;return;}
 if(k==88){view^=1;return;}
 if(!phase){
 if(k==37||k==39)player=(player+(k==37?3:1))%4;
 if(k==38||k==40)view^=1;
 if(fire){music(2);hole=total=0;msg="";beginHole();}return;}
 if(phase==5){if(fire){phase=0;music(1);}return;}
 if(phase==4&&fire){
 if(hole==8){music(3);phase=5;if(!best||total<best){best=total;ofstream("best.txt")<<best;}}
 else{hole++;msg="";beginHole();}return;}
 if(phase==1){
 meter=0;
 if((k==38||k==40)&&field().m[field().index(ball)]!=5)club=(club+(k==38?5:1))%6;
 if(k==37||k==39)angle+=(k==37?-1:1)*.018;
 if(fire){tick=0;meter=0;phase=2;sound(1);msg="";}
 }else if(phase==2&&fire){
 if(club==5)swing();else{phase=6;timing=-36;sound(club<=1?4:5);}
 }else if(phase==6&&fire){
 int hit=abs(timing);
 if(hit>7+impact[player]*2){msg="Miss";sound(12);strokes++;meter=0;phase=1;
 if(strokes>=12){card[hole]=strokes;total+=strokes;phase=4;msg="Stroke limit";}return;}
 if(hit>impact[player]){angle+=timing*.006;meter*=1-.012*hit;}
 else msg="Nice shot!";
 swing();
 }
}
void step(){
 if(paused)return;
 if(phase==6&&++timing>36)key(32);
 if(phase==2){tick++;meter=1-abs(fmod(tick/(78.-speed[player]*4),2.)-1);}
 if(phase==3){flight+=1./(30+.25*(endpos-ball).len());if(flight>=1)land();}
}
constexpr U navy=0x082552,blue=0x0b53a9,gold=0xffdc39;
string num(int n){return to_string(n);}
void center(int y,string s,int n=22,U c=0xffffff){label(W/2,y,s,n,c,TA_CENTER);}
void draw(){
 GdiFlush();auto& h=field();Pos p=phase?ball:h.tee;
 Pos f=phase?dir():Pos{0,-1},r={-f.z,f.x};
 double scale=338./max(65.,(h.cup-p).len()+24);
 double zoom=phase?clamp(60./max(1.,(h.cup-p).len()),1.,6.):1.;
 auto project=[&](Pos a,double up=0.)->pair<int,int>{
 Pos b=a-p;double z=b.dot(f),x=b.dot(r);
 if(!view)return{int(424+x*scale),int(381-z*scale-up)};
 if(z*zoom<-14)return{-1000,-1000};
 double s=420/(z*zoom+19);
 return {int(424+x*zoom*s),int(119+(11.8-up)*s)};
 };
 U colors[]={0x76c942,0x45ae49,0xadca66,0xffdc85,0x188ed0,0xa1e85c,0x237f58,0x228141};
 for(int y=0;y<H;y++){
 if(view&&y<131){fill_n(buf+y*W,W,0x22a3ef+(y*132/131)*0x010000+(y/2)*256);continue;}
 double s=view?(y-119)/11.8:scale;
 Pos a=p+f*(view?(420/s-19)/zoom:(381-y)/s)-r*(424/s/(view?zoom:1)),delta=r*(1/s/(view?zoom:1));
 for(int x=0;x<W;x++,a=a+delta){
 int i=h.index(a);U c=colors[h.m[i]];
 if(h.m[i]==4)c+=int(4+3*sin(a.z*.7+sin(a.x*.09)))*0x10100;
 else if(h.m[i]==0||h.m[i]==5)c+=((int(a.z+500)/9)%2)*0x050605;
 if(phase&&club==5&&h.m[i]==5&&(fabs(remainder(a.x,2))<.032||fabs(remainder(a.z,2))<.032)){
 int shade=clamp(235-(h.h[i]-h.h[h.index(ball)])*11,65,235);c=0xff0000+shade*257;
 }
 if(h.h[i]>=0)c+=min(13,h.h[i]/9)*0x010101;
 buf[y*W+x]=c;
 }}
 if(view){
 for(int x=0;x<W;x+=19)oval(x,139,35,14+int(11*sin(x*.049)),0x288665);
 for(int x:{110,650,760}){oval(x,79,53,9,0xe5faff);oval(x-13,71,26,13,0xe5faff);}
 }
 for(auto t:h.trees){auto [x,y]=project(t);if(y<0||y>470)continue;
 int n=view?max(4,(y-119)/3):7;box(x-n/7,y-n,n/3+1,n,0x814838);oval(x,y-n,n/2,n/2,0x075934);oval(x-n/8,y-n-2,n/3,n/3,0x34ad4b);}
 auto [fx,fy]=project(h.cup);
 if(fx>=0&&fx<W&&fy>55&&fy<425){oval(fx,fy,6,3,0x0b432d);box(fx-1,fy-44,3,44,0xffffff);box(fx+1,fy-44,22,13,0xf83536);}
 if(!phase){
 box(43,39,385,391,navy);box(43,39,385,5,gold);art[4].draw(233,52,177);
 label(236,241,tr("NINE HOLES    /    STROKE PLAY","ストロークモード   9ホール"),19,gold,TA_CENTER);
 label(236,280,view?tr("3D   /   COURSE VIEW","３Ｄ   コース表示"):tr("2D   /   OVERHEAD","２Ｄ   上空表示"),26,0xffffff,TA_CENTER);
 label(236,322,tr(viewKey+"   Change view","X   視点変更"),17,0xbde8ff,TA_CENTER);
 box(76,363,316,45,gold);label(234,369,tr("ENTER    Start round","ENTER   スタート"),23,navy,TA_CENTER);
 box(480,57,313,354,blue);art[player].draw(636,72,222);
 label(636,296,"<     "+wording(names[player])+"     >",22,gold,TA_CENTER);
 for(int j=0;j<3;j++){label(514,331+21*j,wording(vector<string>{"Power","Speed","Impact"}[j]),16);int n=j==0?power[player]:j==1?speed[player]:impact[player];for(int a=0;a<4;a++)box(611+37*a,336+j*21,32,9,a<n?gold:navy);}
 }else{
 if(view&&phase!=5){
 // Use the supplied character art, separated from its name strip.
 int gh=club==5?105:145,gx=424-gh*42/100-29,gy=380-gh;
 oval(gx,378,gh*32/100,8,0x2b753d);
 art[player].part(gx-gh*42/100,gy,0,0,118,139,gh*84/100,gh);
 int hx=gx+gh*24/100,hy=gy+gh*48/100;
 double swingAngle=phase==2?meter*1.75:phase==6?1.75:phase==3?(-1.9*max(0.,1.-flight*2)):0;
 double arm=atan2(419-hx,373-hy)+swingAngle;
 int len=int(hypot(419-hx,373-hy)),xx=hx+int(sin(arm)*len),yy=hy+int(cos(arm)*len);
 auto pen=CreatePen(PS_SOLID,3,RGB(30,47,72));auto old=SelectObject(dc,pen);
 MoveToEx(dc,hx,hy,NULL);LineTo(dc,xx,yy);SelectObject(dc,old);DeleteObject(pen);
 oval(xx,yy,6,4,0x203252);oval(xx,yy-1,5,2,0xbfc7cb);
 }
 auto [bx,by]=project(phase==3?ball+(endpos-ball)*flight:ball);
 oval(bx,by,8,3,0x246526);
 if(phase==3&&club!=5)by-=int(106*4*flight*(1-flight));
 oval(bx,by-6,8,8,navy);oval(bx,by-6,7,7,0xffffff);
 if(phase<3||phase==6){auto [x,y]=project(ball+f*(reach()*(phase==1?1:meter)));oval(x,y,7,4,navy);oval(x,y,5,2,gold);}
 box(0,0,W,46,navy);box(0,45,W,3,gold);hud[0].part(12,10,0,0,15,14,28,26);label(50,9,"HOLE  "+num(hole+1)+" / 9     PAR  "+num(h.par),21,gold);
 center(7,num(round(dist()))+tr(" yd  to pin"," yd   ピンまで"),23);
 label(830,9,wording(names[player])+tr("     SHOT  ","     打数  ")+num(strokes+(phase<3||phase==6)),20,0xffffff,TA_RIGHT);
 int surface=h.m[h.index(ball)];
 int sy=surface==3?32:surface==5?48:surface==0?0:16;
 if(phase!=5){hud[3].part(19,385,club==5?64:club<2?0:32,0,32,24,44,33);
 hud[1].part(74,387,0,0,29,29,30,30);art[8].part(114,392,0,sy,65,16,98,24);}
 if(phase==3&&msg=="Nice shot!")art[8].part(324,74,0,208,128,16,200,25);
 box(0,427,W,53,navy);box(0,427,W,2,0x1586ed);
 label(14,441,wording(clubs[club])+"   "+num(round(reach()))+" yd",19);
 box(183,446,306,16,0x030e31);box(185,448,302,12,0x3361a8);
 if(phase==6){
 int w=(7+impact[player]*2)*4;box(336-w,448,w*2,12,0xe3283b);box(336-impact[player]*4,448,impact[player]*8,12,0xff99c8);box(334+timing*4,441,4,26,0xffffff);
 }else{
 box(185,448,int(meter*302),12,gold);box(185+min(300,int(dist()/reach()*302)),442,3,24,0xffffff);
 }
 string cue=phase==2?tr("Set power","パワー決定"):phase==6?tr("Set impact","インパクト決定"):phase==3?tr("In flight","飛行中"):tr("Swing   "+viewKey+"  View","ショット     X  視点");
 label(749,441,cue,19,gold,TA_RIGHT);hud[4].draw(796,435,38);hud[5].draw(796,436,33);
 if(phase==1&&!msg.empty()){box(300,68,248,34,navy);center(73,wording(msg),19,gold);}
 if(phase==4||paused){box(190,151,468,178,navy);box(190,151,468,4,gold);center(166,paused?tr("Paused","一時停止"):wording(msg),32,gold);
 if(paused){center(218,tr("Sound","音量")+"   <  "+num(level)+"%  >",20);center(253,tr("Enter   Resume      E   Title","Enter   再開      E   タイトル"),18);center(290,tr("M   Mute","M   ミュート"),16,0x88d8ff);}
 else {center(232,tr("Score   ","スコア   ")+num(total)+"      Enter   "+tr("Continue","次へ"),20);}}
 if(phase==5){box(94,99,660,272,navy);center(119,tr("ROUND COMPLETE","ラウンド終了"),31,gold);for(int i=0;i<9;i++){label(160+i*66,184,num(i+1),19,0xadeaff);label(160+i*66,213,num(card[i]),26);}
 center(263,tr("Total   ","合計   ")+num(total)+tr("      Best   ","   ベスト   ")+num(best),24,gold);center(320,tr("Enter   Return to title","Enter   タイトルへ"));}
 }}
int main(int argc,char**argv){
 ifstream ui("hud.dat",ios::binary);for(auto &s:hud)s.load(ui);
 ifstream a("sprites.dat",ios::binary);for(auto& s:art)s.load(a);
 for(int v=0;v<2;v++){ifstream d(v?"3D.dat":"2D.dat",ios::binary);for(auto& h:course[v])h.load(d);}
 ifstream("best.txt")>>best;
 if(argc>1&&string(argv[1])=="--test"){
 for(view=0;view<2;view++)for(player=0;player<4;player++){
 total=0;for(hole=0;hole<9;hole++){beginHole();while(phase==1){
 double base=angle,bestCost=1e6;
 int ticks=1,turn=0,steps=78-speed[player]*4;
 for(int j=-85;j<=85;j++){
 angle=base+.018*j;
 for(int t=1;t<=steps;t++){
 Pos next=ball+dir()*(reach()*(double(t)/steps));int idx=field().index(next);int mat=field().m[idx];
 if(field().h[idx]<0||mat==4||mat==6)continue;
 double cost=(next-field().cup).len()+(mat==3?45:mat==7?35:mat==1?10:0);
 if(cost<bestCost){bestCost=cost;turn=j;ticks=t;}
 }}
 angle=base;for(int j=0;j<abs(turn);j++)key(turn<0?37:39);
 key(32);while(tick<ticks)step();key(32);if(phase==6){while(timing<0)step();key(32);}while(phase==3)step();}
 cout<<strokes<<" ";if(strokes>=12){cout<<" failed "<<hole+1<<" "<<dist()<<endl;return 6;}}cout<<"total "<<total<<endl;}return 0;}
 int limit=argc>2?atoi(argv[2]):0;
 map<string,string> cfg;string line;ifstream ini(filesystem::path(_wgetenv(L"SJC_ROOT")?_wgetenv(L"SJC_ROOT"):L"../..")/L"settings.ini");
 while(getline(ini,line)){auto i=line.find('=');if(i!=string::npos)cfg[line.substr(0,i)]=line.substr(i+1);}
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))return 2;
 if(!cfg["secondary"].empty())viewKey=cfg["secondary"];probe=limit>0;ifstream("preferences.ini")>>level;japanese=cfg["golf_language"]=="ja";level=clamp(level,0,100);
 if(!limit||limit>120)startSound();
 int w=1280,h=720;sscanf(cfg["resolution"].c_str(),"%dx%d",&w,&h);
 SDL_Window* win=SDL_CreateWindow("Sonic Golf 3D DX | Windows adaptation",limit?W:w,limit?H:h,limit?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE);
 if(!limit&&cfg["fullscreen"]=="1")SDL_SetWindowFullscreen(win,true);
 auto icon=SDL_CreateSurfaceFrom(hud[11].w,hud[11].h,SDL_PIXELFORMAT_ARGB8888,hud[11].a.data(),hud[11].w*4);
 if(icon){SDL_SetWindowIcon(win,icon);SDL_DestroySurface(icon);}
 auto rend=SDL_CreateRenderer(win,NULL);if(!rend)return 4;
 SDL_SetRenderLogicalPresentation(rend,W,H,cfg["presentation"]=="integer"&&w>=W&&h>=H?SDL_LOGICAL_PRESENTATION_INTEGER_SCALE:SDL_LOGICAL_PRESENTATION_LETTERBOX);
 int upscale=(cfg["filter"]=="hd"||cfg["filter"]=="scale2x")?2:1;
 vector<U> big(W*H*4);
 auto tex=SDL_CreateTexture(rend,SDL_PIXELFORMAT_XRGB8888,SDL_TEXTUREACCESS_STREAMING,W*upscale,H*upscale);if(!tex)return 7;
 SDL_SetTextureScaleMode(tex,cfg["filter"]=="nearest"?SDL_SCALEMODE_NEAREST:SDL_SCALEMODE_LINEAR);
 BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),W,-H,1,32,BI_RGB};
 dc=CreateCompatibleDC(NULL);SelectObject(dc,CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&buf,NULL,0));
 SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));SetBkMode(dc,TRANSPARENT);
 map<SDL_Keycode,int> keys={{SDLK_M,77},{SDLK_LEFT,37},{SDLK_RIGHT,39},{SDLK_UP,38},{SDLK_DOWN,40},{SDLK_ESCAPE,27},{SDLK_RETURN,13},{SDLK_SPACE,32},{SDLK_X,88},{SDLK_E,69}};
 for(auto [s,k]:map<string,int>{{"left",37},{"up",38},{"right",39},{"down",40},{"action",32},{"secondary",88},{"accept",13},{"pause",27},{"back",69}})if(auto c=SDL_GetKeyFromName(cfg[s].c_str()))keys[c]=k;
 map<int,int> pad={{SDL_GAMEPAD_BUTTON_SOUTH,32},{SDL_GAMEPAD_BUTTON_WEST,88},{SDL_GAMEPAD_BUTTON_START,27},{SDL_GAMEPAD_BUTTON_EAST,69},{SDL_GAMEPAD_BUTTON_DPAD_LEFT,37},{SDL_GAMEPAD_BUTTON_DPAD_RIGHT,39},{SDL_GAMEPAD_BUTTON_DPAD_UP,38},{SDL_GAMEPAD_BUTTON_DPAD_DOWN,40}};
 map<int,vector<int>> actions;
 if(limit){ifstream f("actions.txt");int n,b,k,q;while(f>>n>>b>>k>>q)if(b)actions[n].push_back(k);}
 auto start=SDL_GetTicksNS();int axis[2]={};int frames=0;int rate=clamp(atoi(cfg["frame_rate"].c_str()),30,240);if(!cfg.count("frame_rate")||!atoi(cfg["frame_rate"].c_str())||limit)rate=60;
 double pace=atof(cfg["speed"].c_str());if(pace<.75||pace>2)pace=1;
 if(cfg["frame_rate"]=="display"&&!limit){auto dm=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(win));if(dm&&dm->refresh_rate>=30)rate=clamp(int(round(dm->refresh_rate)),30,240);}
 double clockTicks=0;int ticksDone=0;
 for(int i=1;!limit||i<=limit;i++){
 auto now=SDL_GetTicksNS();
 SDL_Event e;while(SDL_PollEvent(&e)){
 if(e.type==SDL_EVENT_QUIT)closeGame();
 if(e.type==SDL_EVENT_GAMEPAD_ADDED)SDL_OpenGamepad(e.gdevice.which);
 if(e.type==SDL_EVENT_GAMEPAD_REMOVED){auto g=SDL_GetGamepadFromID(e.gdevice.which);if(g)SDL_CloseGamepad(g);}
 if(e.type==SDL_EVENT_GAMEPAD_AXIS_MOTION&&e.gaxis.axis<2){
 int a=e.gaxis.axis,v=e.gaxis.value>17000?1:e.gaxis.value< -17000?-1:0;
 if(v&&axis[a]!=v)key((a?39:38)+v);axis[a]=v;
 }
 if(e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN)key(pad[e.gbutton.button]);
 if(e.type==SDL_EVENT_KEY_DOWN){if(!e.key.repeat&&e.key.key==SDLK_F11)SDL_SetWindowFullscreen(win,!(SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN));int k=keys[e.key.key];if(!e.key.repeat||(phase==1&& (k==37||k==39)))key(k);}
 if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST&&phase&&!limit)paused=true;}
 if(limit&&actions.count(i))for(int k:actions[i])key(k);
 clockTicks+=60*pace/rate;while(clockTicks>=1){step();ticksDone++;clockTicks--;}
 draw();GdiFlush();
 if(limit>120&&i%60==0){auto surf=SDL_CreateSurfaceFrom(W,H,SDL_PIXELFORMAT_XRGB8888,buf,W*4);SDL_SaveBMP(surf,("f"+num(i)+".bmp").c_str());SDL_DestroySurface(surf);}
 if(upscale==2)enlarge(buf,big.data(),cfg["filter"]=="hd");SDL_UpdateTexture(tex,NULL,upscale==2?big.data():buf,W*upscale*4);SDL_RenderClear(rend);SDL_RenderTexture(rend,tex,NULL,NULL);SDL_RenderPresent(rend);
 frames++;if(now-start>=1000000000){if(cfg["title_stats"]!="0"){
 int rw=0,rh=0;SDL_GetRenderOutputSize(rend,&rw,&rh);char title[200];double sec=(now-start)*1e-9;
 snprintf(title,sizeof title,"Sonic Golf 3D DX | %.1f FPS (game %.1f) | %d × %d",frames/sec,ticksDone/sec,rw,rh);
 SDL_SetWindowTitle(win,title);
 }start=now;frames=0;ticksDone=0;}
 auto dt=SDL_GetTicksNS()-now;if(!limit&&dt<1000000000/rate)SDL_DelayPrecise(1000000000/rate-dt);
 }
 closeGame();
}
