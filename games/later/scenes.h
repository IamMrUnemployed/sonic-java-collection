#include <unordered_map>
struct SceneRows{
 struct Row{int w,phase;const uint32_t* px;};
 std::vector<std::vector<uint32_t>> data;
 std::unordered_multimap<uint64_t,Row> index;
 static uint64_t signature(const uint32_t* p,int w,int i){
 uint64_t a=0;for(int j:{0,1,3,6})a=a*16777619u+(p[(i+j)%w]&0xffffff);return a;
 }
 SceneRows(){
 std::ifstream in("scenery.bin",std::ios::binary);
 int w,h;while(in.read((char*)&w,4)&&in.read((char*)&h,4)&&w>0&&w<=240&&h>0&&h<=330&&data.size()<10){
 data.emplace_back(w*h);if(!in.read((char*)data.back().data(),4*w*h))break;
 for(int y=0;y<h;y++){
 auto p=data.back().data()+w*y;
 for(int i=0;i<w;i++){
 auto sig=signature(p,w,i);
 if(sig==0||sig==signature(p,w,(i+1)%w))continue;
 index.emplace(sig,Row{w,i,p});
 }}}
 }
 Row match(const uint32_t* line){
 Row best{};int high=0;
 for(int x:{2,223,51,181,106,25,150,74,199,120,11,231}){
 auto range=index.equal_range(signature(line,240,x));int tries=0;
 for(auto it=range.first;it!=range.second&&tries++<18;++it){
 auto r=it->second;r.phase=(r.phase+2400*r.w-x)%r.w;
 int agree=0;for(int j=0;j<240;j+=7)agree+=((line[j]^r.px[(r.phase+j)%r.w])&0xffffff)==0;
 if(agree>high){high=agree;best=r;if(high>=29)return best;}
 }}
 return high>=9?best:Row{};
 }
};
static void olympicSides(std::vector<uint32_t>& out,const std::vector<uint32_t>& src,int W,int L){
 static SceneRows rows;
 static std::vector<uint32_t> art=[](){
 std::vector<uint32_t> v(240*640+59*64+122*64+94*330);
 std::ifstream file("menu.bin",std::ios::binary);
 if(!file.read((char*)v.data(),v.size()*4))v.clear();return v;}();
 int hub=0,menu=0;
 if(!art.empty())for(int y=0;y<320;y+=5)for(int x:{0,3,12,224,235,239}){
 int i=y*240+x;
 hub+=((src[i]^art[i])&0xffffff)==0;
 menu+=((src[i]^art[i+76800])&0xffffff)==0;}
 static std::vector<uint32_t> back=[](){
 std::vector<uint32_t> v(568*640);std::ifstream in("stadium-wide.bin",std::ios::binary);
 if(!in.read((char*)v.data(),v.size()*4))v.clear();return v;}();
 if(!back.empty()&&(hub>55||menu>42)){
 const auto* base=back.data()+(menu>hub?568*320:0);
 const auto* ref=art.data()+(menu>hub?240*320:0);
 for(int y=0;y<320;y++){
 auto d=out.data()+W*y;std::copy_n(base+y*568,568,d);
 for(int x=0;x<240;x++){
 int at=y*240+x;
 if(((src[at]^ref[at])&0xffffff)!=0)d[L+x]=src[at];
 }
 }return;
 }
 int floorWidth=0,baseY=0,phase=0,quality=0;
 if(!art.empty())for(int wi:{59,122}){
 const uint32_t* floor=art.data()+153600+(wi==122?59*64:0);
 for(int y=250;y<320;y+=4){
 auto p=src.data()+y*240;
 for(int i=0;i<wi*64;i++){
 if(((p[3]^floor[i])&0xffffff)!=0)continue;
 int off=(i%wi+wi-3)%wi,by=i/wi;
 int n=0;for(int x=0;x<240;x+=5)n+=((p[x]^floor[by*wi+(x+off)%wi])&0xffffff)==0;
 if(n>quality){quality=n;floorWidth=wi;baseY=y-by;phase=off;}
 }
 if(quality>=44)break;
 }
 if(quality>=44)break;
 }
 int field=0,orange=0,opts=0;
 for(int i=0;i<76800;i+=13){
 int c=src[i]&0xffffff;
 field+=c==0xa86858||c==0xec0025||c==0x0f81eb||c==0x218df1||c==0x2d99fd||c==0xeb1336;
 orange+=(c>>16)>238&&(c&255)<48;opts+=c==0xa8ba78;}
 SceneRows::Row prev{};int run=0;
 for(int y=0;y<320;y++){
 auto p=src.data()+240*y;auto d=out.data()+W*y;
 std::copy_n(p,240,d+L);
 auto r=rows.match(p);
 // Keep the surface scrolling through foreground occlusion by the score bars.
 if(prev.w==122 && !r.w && run>2 && y>=265 && rows.data.size()>4 &&
 prev.px>=rows.data[4].data()&&prev.px+122<rows.data[4].data()+rows.data[4].size()){
 r=prev;r.px+=122;
 }
 run=(r.w&&r.w==prev.w)?run+1:1;prev=r;
 for(int side=0;side<2;side++){
 int edge=side?239:0,dir=side?-1:1;
 int color=p[edge]&0xffffff;
 if(field>27){
 int high=0;
 for(int x=0;x<40;x+=3){int n=0;auto c=p[edge+x*dir];for(int j=0;j<44;j++)n+=p[edge+j*dir]==c;
 if(n>high){high=n;color=c&0xffffff;}}
 }else if(opts>160)color=0x67c72f;
 else if(orange<300&&color!=0&&color!=0xffffff)color=0x173783;
 for(int x=0;x<L;x++){
 int xx=side?240+x:-1-x;
 int c=color;
 if(quality>=13&&y>=baseY&&y>=245&&y<baseY+64&&field>27){
 c=art[153600+(floorWidth==122?59*64:0)+(y-baseY)*floorWidth+(xx+phase+1024*floorWidth)%floorWidth];
 }else if(r.w&&field>27)c=r.px[(xx+r.phase+256*r.w)%r.w];
 else if(orange>=300&&field<=27){int j=std::clamp(y-dir*x/5,0,319);c=src[j*240+edge];if(((c>>16)&255)<205||(c&255)>98)c=0xff3800;}
 d[L+xx]=0xff000000|c;
 }}}
}
