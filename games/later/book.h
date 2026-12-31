static int guidePage=0,guideScroll=0,guideMax=0;
static std::atomic<int> screenCode{0};
struct GuideText {std::string title,body;};
static std::vector<GuideText> loadGuide(bool about){
 std::ifstream input(about?"extracted_assets/about":"extracted_assets/help");std::vector<GuideText> pages;
 std::string line;
 while(std::getline(input,line)){
 if(line.empty())continue;
 auto replace=[&](std::string a,std::string b){size_t i;while((i=line.find(a))!=std::string::npos)line.replace(i,a.size(),b);};
 replace("<H>","");replace("<L>","");replace("VERSION YYY|","");replace("cSEGA","(c) SEGA");replace("c 2011","(c) 2011");
 std::string title="About";
 if(!about){auto i=line.find('|');title=line.substr(0,i);line.erase(0,i+1);replace("[","");replace("]","");}
 replace("||","|");replace("|","\n");
 pages.push_back({title,line});
 }
 if(pages.empty())pages.push_back({"Help","Use arrows to move, Space to jump and Esc to pause."});
 return pages;
}
static const std::vector<GuideText>& guide(){
 static const auto help=loadGuide(false),about=loadGuide(true);
 return screenCode==12||j2me_get_static_jint("di.a:B")==6?help:about;
}
static void book(std::vector<uint32_t>& f,int w){
 const auto& pages=guide();guidePage=std::clamp(guidePage,0,int(pages.size()-1));
 const auto& page=pages[guidePage];
 BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-480;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 HDC dc=CreateCompatibleDC(nullptr);void* px=nullptr;auto b=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&px,nullptr,0);
 if(!b){DeleteDC(dc);return;}auto old=SelectObject(dc,b);
 auto box=[&](int x,int y,int r,int t,COLORREF color){RECT rect{x,y,r,t};auto br=CreateSolidBrush(color);FillRect(dc,&rect,br);DeleteObject(br);};
 auto blue=RGB(8,39,108),gold=RGB(255,204,0);
 box(0,0,w,480,RGB(240,248,255));
 for(int x=0;x<w;x+=24)for(int y=0;y<480;y+=24)if((x/24+y/24)%2)box(x,y,x+24,y+24,RGB(209,237,255));
 box(44,19,w-44,461,blue);box(48,23,w-48,457,RGB(255,255,255));box(48,23,w-48,79,gold);box(48,409,w-48,457,blue);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,blue);
 auto label=[&](const std::string& text,int top,int size,COLORREF ink){
 auto font=CreateFontA(-size,0,0,0,800,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");auto prev=SelectObject(dc,font);RECT rect{48,top,w-48,top+48};SetTextColor(dc,ink);
 DrawTextA(dc,text.c_str(),-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);SelectObject(dc,prev);DeleteObject(font);};
 label(page.title+"     "+std::to_string(guidePage+1)+" / "+std::to_string(pages.size()),26,26,blue);
 auto font=CreateFontA(-19,0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");auto prev=SelectObject(dc,font);
 RECT area{76,96,w-76,394};int fmt=DT_WORDBREAK|DT_NOPREFIX;
 DrawTextA(dc,page.body.c_str(),-1,&area,fmt|DT_CALCRECT);
 guideMax=std::max(0,int(area.bottom)-394);guideScroll=std::clamp(guideScroll,0,guideMax);
 IntersectClipRect(dc,76,96,w-76,394);area={76,96-guideScroll,w-76,399+guideMax};
 DrawTextA(dc,page.body.c_str(),-1,&area,fmt);SelectClipRgn(dc,nullptr);SelectObject(dc,prev);DeleteObject(font);
 label(guideMax?"Left / Right   Page      Up / Down   Scroll      Esc / B   Back":"Left / Right   Page          Esc / B   Back",409,18,gold);
 GdiFlush();for(int i=0;i<w*480;i++)f[i]=((uint32_t*)px)[i]|0xff000000;
 SelectObject(dc,old);DeleteObject(b);DeleteDC(dc);
}
