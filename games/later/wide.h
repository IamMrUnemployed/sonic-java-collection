#include "scenes.h"
#pragma once
// Keep the original game coordinates for input, physics and scoring.
static void landscape(std::vector<uint32_t>& dst,const std::vector<uint32_t>& src){
 int W=CANVAS_W,H=BASE_H,L=(W-240)/2;
 if(W==240){dst=src;return;}
 dst.resize(W*H);
 if(H==240){
 std::fill(dst.begin(),dst.end(),0xff0000ff);
 for(int y=0;y<H;y++)std::copy_n(src.data()+240*y,240,dst.data()+W*y+L);
 return;
 }
 if(!strcmp(SJC_GAME_ID,"olympic")){olympicSides(dst,src,W,L);return;}
 auto at=[&](int x,int y){return src[y*240+x]&0xffffff;};
 auto count=[&](int rgb){int n=0;for(int y=0;y<H;y+=4)for(int x=0;x<240;x+=4)n+=(at(x,y)==rgb);return n;};
 bool hop=H==240,cr=!strcmp(SJC_GAME_ID,"cricket");
 bool board=hop&&count(0xff)>90&&count(0xff)<2400;
 bool titleBoard=board&&at(7,50)==255&&at(235,50)==255&&at(7,130)==255;
 static uint32_t steel[28*32]={};static bool cached=false;
 if(titleBoard&&!cached&&count(0)>100&&at(14,27)!=255){for(int y=0;y<28;y++)for(int x=0;x<32;x++)steel[y*32+x]=at(11+x,26+y);cached=true;}
 bool field=cr&&count(0x698f00)>300;
 bool track=!hop&&!cr&&(count(0xa86858)>35||count(0xec0025)>37);
 bool sky=!hop&&!cr&&(count(0x0f81eb)>80||count(0x218df1)>80||count(0x2d99fd)>80);
 static std::vector<uint32_t> stadium;
 if((sky||track)&&stadium.empty()){
  std::ifstream in("stadium.bin",std::ios::binary);stadium.resize(94*330);
  if(!in.read((char*)stadium.data(),stadium.size()*4))stadium.clear();
 }
 int offset=0,vertical=125,score=0;
 if((sky||track)&&!stadium.empty()){
  // Identify the source tile phase in the original scrolling stadium.
  for(int y=32;y<315&&score<28;y+=17){
    if(at(0,y)==at(3,y)&&at(3,y)==at(6,y))continue;
    for(int j=0;j<323;j++){
     const auto* tex=stadium.data()+94*j;
     for(int phase=0;phase<94;phase++){
        if((tex[phase]&0xffffff)!=at(0,y)||(tex[(phase+6)%94]&0xffffff)!=at(6,y))continue;
        int n=0;for(int dy:{0,4})for(int x=0;x<240;x+=13)n+=((tex[94*dy+(x+phase)%94]&0xffffff)==at(x,y+dy));
        if(n>score){score=n;offset=phase;vertical=j-y;}
     }
    }
  }
 }
 auto tile=[&](int dx,int y){return stadium[(vertical+y)*94+(dx-L+offset+940)%94]&0xffffff;};
 bool hub=!hop&&!cr&&!track&&!sky&&count(0x0080ff)>25;
 bool menu=cr&&count(0x3d84c1)>200;
 bool options=!hop&&!cr&&count(0xa8ba78)>200;
 auto fill=[&](int y,int start,int end,int rgb){std::fill(dst.begin()+y*W+start,dst.begin()+y*W+end,0xff000000u|rgb);};
 bool dark=count(0)>2600,white=count(0xffffff)>2600;
 
 for(int y=0;y<H;y++){
 auto row=dst.data()+W*y;
 int strip=y+vertical;
 bool banner=(strip>=148&&strip<=160)||(strip>=211&&strip<=223)||(strip>=275&&strip<288);
 std::copy_n(src.data()+240*y,240,row+L);
 for(int side=0;side<2;side++){
 int edge=side?239:0,dir=side?-1:1;
 int rgb=at(edge,y);
 // Find the row's background shade without carrying lettering into the wings.
 int best=0;
 for(int k=0;k<16;k+=2){
 int col=at(edge+k*dir,y),n=0;
 for(int j=0;j<20;j++)n+=at(edge+j*dir,y)==col;
 if(n>best){best=n;rgb=col;}
 }
 for(int x=0;x<L+side*(W%2);x++){
 int dx=side?L+240+x:L-1-x;
 int color=rgb;
 if(field){
 color=0x698f00;
 if(y>=302)color=y<=303?0xffba00:0xed532e;
 }else if(menu){color=0x3d84c1;}
 else if(board){
 if(y>=25&&y<220){
 // The solid steel surround is outside the playable grid.
 int sx=11+((dx-L-11+640)%32);
 color=cached?steel[((y-26+280)%28)*32+sx-11]:at(11+(sx-11)%14,26+(y-26+280)%28);
 if(y<26||y>=218)color=0x090c43;
 }else if(y>=220)color=at(11+((dx+128)%32),y);
 else color=255;
 }else if((track||sky)&&score>=12&&strip>=0&&strip<330){
 color=banner?at(39+dx%8,y):tile(dx,y);
 }else if(track&&score>=12&&strip>=330){
 if(strip<359)color=at(145+(dx%72),y);
 else if(strip<382)color=at(133+(dx%12),y);
 else color=at(126+dx%64,y<285?y:std::min(319,std::max(0,390-vertical+y%12)));
 }else if(sky){
 int colors[]={0x0f81eb,0x218df1,0x2d99fd,0x419efd,0x59a6fe};
 color=colors[std::min(4,y/54)];
 for(int j=0;j<230;j+=12){int q=at(j,y);if(q==at(j+7,y)&&(q&255)>205&&(q>>16)<140&&((q>>8)&255)>105){color=q;break;}}
 }else if(track){
 if(y<23)color=at(45+((dx+80)%15),y);
 else if(y<163){
 if((y>=23&&y<=35)||(y>=86&&y<=98)||(y>=150))color=at(39+(dx%8),y);
 else color=at(6+((dx-L+672)%48),y);
 }else if(y<234)color=at(145+(dx%72),y);
 else if(y<257)color=at(133+(dx%12),y);
 else color=at(126+dx%64,y<285?y:264+y%20);
 }else if(options){color=0x67c72f;}
 else if(hub){color=y<54?0x13a46e:0x146ccc;}
 else if(dark)color=0;
 else if(white)color=0xffffff;
 else if(!hop){
 // Continue menu background bands with a solid panel and game-coloured border on cover art.
 if(!cr&&((at(0,200)>>16)>230||(at(239,200)>>16)>230)&&((at(0,200)&255)<50)){
 int dy=std::clamp(y+(side?-x:x)/5,0,H-1);
 int sample=at(edge,dy);
 color=((sample>>16)>220&&(sample&255)<70)?sample:0xff3200;
 }else{
 int band=((x+y/2)/24)%2;
 color=cr?(band?0x113768:0x103263):(band?0x193b8e:0x173783);
 if(x<3)color=0xffbe23;
 }
 }else if(best<6){
 int rr=0,gg=0,bb=0;
 for(int j=0;j<12;j++){int q=at(edge+dir*j,y);rr+=q>>16;gg+=q>>8&255;bb+=q&255;}
 color=(rr/12<<16)|(gg/12<<8)|(bb/12);
 }
 row[dx]=0xff000000u|color;
 }
 }
 }
 if(titleBoard&&cached)for(int y=25;y<219;y++)for(int x=0;x<240;x++)if(x<11||x>=233)dst[W*y+L+x]=0xff000000|steel[((y-26+280)%28)*32+(x-11+256)%32];
 // Move independently drawn score panels to the outer edges.
 auto relocate=[&](int x,int y,int w,int h,int dest,int bg){
 for(int j=y;j<y+h;j++){
 auto row=dst.data()+j*W;
 std::copy_n(src.data()+240*j+x,w,row+dest);
 fill(j,L+x,L+x+w,bg);
 }};
 if(board&&!titleBoard){
 relocate(0,0,50,23,5,255);
 relocate(161,0,79,23,W-84,255);
 }
 if(field){
 relocate(0,0,91,22,4,0x698f00);
 relocate(182,0,58,32,W-62,0x698f00);
 }
 if(track||sky){
 for(int j=0;j<23;j++){
 auto row=dst.data()+j*W;
 std::copy_n(src.data()+240*j,45,row+3);
 std::copy_n(src.data()+240*j+202,38,row+W-41);
 for(int x=0;x<240;x++)if(x<45||x>=202)row[L+x]=(score>=9&&vertical+j>=0&&vertical+j<330)?(0xff000000|tile(x+L,j)):src[j*240+90];
 }
 }
}
