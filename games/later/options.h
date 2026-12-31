static void optionsPanel(std::vector<uint32_t>& f,int w,bool main){
 const int width=520,height=main?364:185;
 BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
 HDC dc=CreateCompatibleDC(nullptr);void* px=nullptr;HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&px,nullptr,0);
 if(!bmp){DeleteDC(dc);return;}
 auto old=SelectObject(dc,bmp);
 auto box=[&](int x,int y,int r,int b,COLORREF c){RECT rect{x,y,r,b};auto br=CreateSolidBrush(c);FillRect(dc,&rect,br);DeleteObject(br);};
 COLORREF gold=RGB(255,204,0),blue=RGB(8,39,108),orange=RGB(255,151,65);
 box(0,0,width,height,blue);box(4,4,width-4,height-4,gold);box(4,12,516,54,orange);
 SetBkMode(dc,TRANSPARENT);SetTextAlign(dc,TA_CENTER);
 auto text=[&](int x,int y,const char* str,int size,COLORREF color){
 auto font=CreateFontA(-size,0,0,0,FW_HEAVY,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");auto previous=SelectObject(dc,font);
 SetTextColor(dc,color);TextOutA(dc,x,y,str,int(strlen(str)));SelectObject(dc,previous);DeleteObject(font);};
 text(260,12,"OPTIONS",32,blue);
 const char* labels[]={"DIFFICULTY","SOUND","TIME LIMIT","RESET GAME"};
 for(int i=0;i<(main?4:1);i++){
 int y=75+i*60;bool active=!main||optionRow==i;
 box(22,y,498,y+46,active?RGB(255,253,230):orange);
 auto ink=blue;
 text(i==3?260:148,y+6,labels[main?i:1],25,ink);
 if(i!=3){text(292,y+5,"<",25,ink);text(470,y+5,">",25,ink);}
 }
 text(260,height-42,"Left / Right   Change       Esc / B   Back",18,blue);
 GdiFlush();
 auto raw=f;
 for(int y=0;y<480;y++)for(int x=0;x<w;x++)f[y*w+x]=((x/24+y/24)%2)?0xffffffff:0xffeeeeee;
 int top=(480-height)/2,left=(w-width)/2;
 for(int y=0;y<height;y++)for(int x=0;x<width;x++)f[(top+y)*w+left+x]=0xff000000|((uint32_t*)px)[y*width+x];
 for(int i=0;i<(main?3:1);i++){
 int cy=main?(i==0?135:i==1?205:345):240;
 int right=w/2+(main?(i==2?160:140):150);
 for(int j=-19;j<=19;j++)for(int k=-111;k<=5;k++){
 auto q=raw[(cy+j)*w+right+k]&0xffffff;
 if(q==0||q==0xffffff||q==0xeeeeee) {
 if(q==0)f[(top+98+60*i+j)*w+left+420+k]=0xff000000;
 }
 }
 }
 SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
