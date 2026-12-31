static void adjustHop(jint k){
 static double since=0;
 std::lock_guard<std::mutex> l(sjc_midi_lock);
 if(k==KEY_SOFT2||k==KEY_SOFT1){
    if(hopPaused){
       for(auto& pair:sjc_midi_songs)if(pair.second.playing)pair.second.start+=sjc_midi_now()-since;
       hopPaused=false;
    }else{
       dojaKeys=0;since=sjc_midi_now();hopPaused=true;
       if(sjc_midi_out)for(int ch=0;ch<16;ch++)midiOutShortMsg(sjc_midi_out,0xb0|ch|(123<<8));
    }
 }else{
   int n=hopLevel;
   if(k==KEY_FIRE)n=n?0:lastLevel;
   else if(k==KEY_LEFT||k==KEY_DOWN)n=std::max(0,n-5);
   else if(k==KEY_RIGHT||k==KEY_UP)n=std::min(100,n+5);
   else return;
   if(n)lastLevel=n;
   hopLevel=n;
   for(auto& pair:sjc_midi_songs)pair.first->volume=n;
   std::ofstream("volume.ini")<<n;
 }
 if(std::getenv("SJC_AUDIO_LOG"))std::cerr<<"pause="<<hopPaused<<" volume="<<hopLevel<<std::endl;
}
static void hopMenu(std::vector<uint32_t>& f,int w){
 if(!hopPaused)return;
 for(auto& v:f)v=((v>>2)&0x3f3f3f)|0xff000000;
 const int width=224,height=120;
 BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 HDC dc=CreateCompatibleDC(nullptr);void* px=nullptr;HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&px,nullptr,0);
 if(!bmp){DeleteDC(dc);return;}
 auto old=SelectObject(dc,bmp);
 auto box=[&](int x,int y,int r,int b,COLORREF c){RECT rect{x,y,r,b};auto br=CreateSolidBrush(c);FillRect(dc,&rect,br);DeleteObject(br);};
 COLORREF gold=RGB(255,202,22),blue=RGB(8,30,108);
 box(0,0,width,height,gold);box(2,2,width-2,height-2,blue);
 SetBkMode(dc,TRANSPARENT);SetTextAlign(dc,TA_CENTER);
 auto line=[&](const std::string& str,int y,int size,COLORREF color){
 auto font=CreateFontA(-size,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");auto previous=SelectObject(dc,font);
 SetTextColor(dc,color);TextOutA(dc,112,y,str.c_str(),int(str.size()));SelectObject(dc,previous);DeleteObject(font);};
 line("PAUSED",6,22,gold);line(hopLevel?"<    Volume   "+std::to_string(hopLevel.load())+"%    >":"<    Muted    >",33,16,RGB(255,255,255));
 box(22,59,202,67,RGB(46,76,146));box(22,59,22+180*hopLevel/100,67,gold);
 line("Left / Right   Volume     M   Mute",77,12,RGB(255,255,255));line("Esc   Resume",95,13,gold);
 GdiFlush();for(int y=0;y<height;y++)for(int x=0;x<width;x++)f[(60+y)*w+(w-width)/2+x]=0xff000000|((uint32_t*)px)[y*width+x];
 SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
