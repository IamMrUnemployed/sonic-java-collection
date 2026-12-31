extern "C" void __real__Z20j2me_gfx_draw_regionPvS_iiiiiiii(jref,jref,int,int,int,int,int,int,int,int);
extern "C" void __wrap__Z20j2me_gfx_draw_regionPvS_iiiiiiii(jref g,jref s,int x,int y,int w,int h,int t,int dx,int dy,int a){
 if(!g||!s||w<=0||h<=0||t<0||t>7)return;
#ifdef ADVANCE_HOST
 if(static_cast<J2MEImage*>(s)->width==498&&static_cast<J2MEImage*>(s)->height==572&&menuState!=17){
 // The original Advance framebuffer is rotated; dy is horizontal on the monitor.
 int origin=BASE_H-192;
 if(dx==468&&x==96&&y==136&&w==50&&h==52&&dy==origin){dy=8;dx=402;}
 else if(dx==464&&w==28&&h==16&&dy>=origin+48&&dy<origin+90){dy=8+dy-origin;dx=398;}
 }
#endif
#ifdef BAT
 if(wideBat&&static_cast<J2MEImage*>(s)->width==45&&static_cast<J2MEImage*>(s)->height==226&&dx<90&&dy>209&&dy<300&&((J2MEGraphics*)g)->target_w==240){
 hudTarget=*(J2MEGraphics*)g;hudTarget.target=hud;hasMeter=true;g=&hudTarget;
 }
#endif
 if(t==0){__real__Z20j2me_gfx_draw_regionPvS_iiiiiiii(g,s,x,y,w,h,0,dx,dy,a);return;}
 auto* src=static_cast<J2MEImage*>(s);
 if(!src->pixels||x<0||y<0||x>src->width-w||y>src->height-h)return;
 // MIDP Sprite flags: reflect Y, reflect X, then transpose axes.
 int tw=(t&4)?h:w,th=(t&4)?w:h;
 static thread_local std::vector<uint32_t> pixels;
 pixels.resize(size_t(w)*h);
 for(int j=0;j<h;j++){
   auto* row=src->pixels+(y+j)*src->width+x;
   int v=(t&1)?h-1-j:j;
   for(int i=0;i<w;i++){
     int u=(t&2)?w-1-i:i;
     pixels[(t&4)?u*tw+v:v*tw+u]=row[i];
   }
 }
 J2MEImage tmp(0,0);tmp.width=tw;tmp.height=th;tmp.pixels=pixels.data();
 __real__Z20j2me_gfx_draw_regionPvS_iiiiiiii(g,&tmp,0,0,tw,th,0,dx,dy,a);
 tmp.pixels=nullptr;
}
static void checkTransforms(){
 J2MEImage im(3,2);for(int j=0;j<6;j++)im.pixels[j]=0xff000001+j;
 unsigned px[16]={};J2MEGraphics g;g.target=px;g.target_w=g.target_h=g.clip_w=g.clip_h=4;
 for(int t=0;t<8;t++){
 memset(px,0,sizeof(px));j2me_gfx_draw_region(&g,&im,0,0,3,2,t,0,0,20);
 const char* expected[]={"123456","456123","321654","654321","142536","415263","362514","635241"};
 int n=0;for(int y=0;y<4;y++)for(int x=0;x<4;x++){
 int want=(x<(t<4?3:2)&&y<(t<4?2:3))?expected[t][n++]-48:0;
 if((px[y*4+x]&255)!=want){std::cerr<<"transform failed "<<t<<std::endl;ExitProcess(10+t);}
 }std::cerr<<"transform "<<t<<" passed"<<std::endl;}
}
