#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <atomic>
#include <fstream>
inline std::atomic<unsigned> dojaKeys{0};
inline unsigned dojaMask(int k){switch(k){case KEY_UP:return 131072;case KEY_LEFT:return 65536;case KEY_RIGHT:return 262144;case KEY_DOWN:return 524288;case KEY_FIRE:return 1048576;case KEY_SOFT1:return 2097152;case KEY_SOFT2:return 4194304;default:return k>=48&&k<=57?1u<<(k-48):0;}}
inline jref dojaApp=nullptr;
extern bool g_running;
inline jref decodeGif(const unsigned char* data,size_t n){
 static ULONG_PTR token=[](){ULONG_PTR t=0;Gdiplus::GdiplusStartupInput input;Gdiplus::GdiplusStartup(&t,&input,nullptr);return t;}();
 if(!n||n>4000000)return nullptr;
 auto m=GlobalAlloc(GMEM_MOVEABLE,n);if(!m)return nullptr;
 memcpy(GlobalLock(m),data,n);GlobalUnlock(m);IStream* stream=nullptr;
 if(FAILED(CreateStreamOnHGlobal(m,TRUE,&stream))){GlobalFree(m);return nullptr;}
 J2MEImage* img=nullptr;
 {Gdiplus::Bitmap bmp(stream);int w=bmp.GetWidth(),h=bmp.GetHeight();
 if(w>0&&h>0&&w<=2048&&h<=2048){img=new J2MEImage(w,h);Gdiplus::Color c;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){bmp.GetPixel(x,y,&c);img->pixels[y*w+x]=c.GetValue();}}}
 stream->Release();if(!img)std::cerr<<"GIF decode failed "<<n<<std::endl;return img;
}
inline jref com_nttdocomo_ui_MediaManager__getImage___Ljava_io_InputStream__Lcom_nttdocomo_ui_MediaImage_(jref o){auto* s=(J2MEStream*)j2me_get_field_jref(o,"stream_ptr");return s?decodeGif(s->data,s->size):nullptr;}
inline jref com_nttdocomo_ui_MediaManager__getImage___Ljava_lang_String__Lcom_nttdocomo_ui_MediaImage_(jref name){std::string f=j2me_get_string_utf8(name);f=f.substr(f.find_last_of('/')+1);if(f!="logo.gif"&&f!="copy.gif"&&f!="logo_2.gif")return nullptr;std::ifstream in(f,std::ios::binary);std::vector<unsigned char> b((std::istreambuf_iterator<char>(in)),{});return decodeGif(b.data(),b.size());}
inline jref com_nttdocomo_ui_MediaImage__getImage____Lcom_nttdocomo_ui_Image_(jref i){return i;}
inline void com_nttdocomo_ui_Graphics__drawImage___Lcom_nttdocomo_ui_Image_II_V(jref g,jref i,jint x,jint y){if(i)j2me_gfx_draw_image(g,i,x,y,20);}
inline void com_nttdocomo_ui_Graphics__drawString___Ljava_lang_String_II_V(jref g,jref s,jint x,jint y){j2me_gfx_draw_string(g,s,x,y-12,20);}
inline void com_nttdocomo_ui_Graphics__fillRect___IIII_V(jref g,int x,int y,int w,int h){j2me_gfx_fill_rect(g,x,y,w,h);}
inline jint com_nttdocomo_ui_Graphics__getColorOfRGB___III_I(int r,int g,int b){return (r<<16)|(g<<8)|b;}
inline void com_nttdocomo_ui_Graphics__setColor___I_V(jref g,int c){j2me_gfx_set_color(g,c);}
inline void com_nttdocomo_ui_Graphics__lock____V(jref){g_paint_mutex.lock();}
inline void com_nttdocomo_ui_Graphics__unlock___Z_V(jref,int){g_paint_mutex.unlock();}
inline void com_nttdocomo_ui_Graphics__setFont___Lcom_nttdocomo_ui_Font__V(jref,jref){}
inline jref com_nttdocomo_ui_Font__getFont___I_Lcom_nttdocomo_ui_Font_(int){return j2me_new_object("Font");}
inline jint com_nttdocomo_ui_Font__stringWidth___Ljava_lang_String__I(jref,jref s){return strlen(j2me_get_string_utf8(s))*8;}
inline void com_nttdocomo_ui_Frame__setSoftLabel___ILjava_lang_String__V(jref a,int i,jref s){j2me_put_field_jref(a,i?"right":"left",s);}
inline void com_nttdocomo_ui_Canvas___init_____V(jref self){javax_microedition_lcdui_Canvas___init_____V(self);}
inline jref com_nttdocomo_ui_Canvas__getGraphics____Lcom_nttdocomo_ui_Graphics_(jref){return j2me_gfx_get();}
inline jint com_nttdocomo_ui_Canvas__getKeypadState____I(jref){return dojaKeys.load();}
inline void com_nttdocomo_ui_Display__setCurrent___Lcom_nttdocomo_ui_Frame__V(jref a){g_current_displayable=a;}
inline void com_nttdocomo_ui_IApplication___init_____V(jref a){dojaApp=a;}
inline jref com_nttdocomo_ui_IApplication__getCurrentApp____Lcom_nttdocomo_ui_IApplication_(){return dojaApp;}
inline jref com_nttdocomo_ui_IApplication__getArgs_____Ljava_lang_String_(jref){auto a=j2me_new_array<jref>(1);a[0]=j2me_alloc_string("NULLGWDOCOMO");return a;}
inline jref com_nttdocomo_ui_IApplication__getSourceURL____Ljava_lang_String_(jref){return j2me_alloc_string("file:///hopping2.jar");}
inline void com_nttdocomo_ui_IApplication__terminate____V(jref){g_running=false;}
inline void com_nttdocomo_ui_PhoneSystem__setAttribute___II_V(int,int){}
inline int spPos(jref uri){std::string s=j2me_get_string_utf8(uri);auto i=s.find("pos=");return i==std::string::npos?0:std::clamp(atoi(s.c_str()+i+4),0,30720);}
inline jref javax_microedition_io_Connector__openDataInputStream___Ljava_lang_String__Ljava_io_DataInputStream_(jref uri){
 std::ifstream f("scratch.bin",std::ios::binary);f.seekg(spPos(uri));std::vector<unsigned char>b((std::istreambuf_iterator<char>(f)),{});
 auto o=j2me_new_object("java/io/InputStream");auto st=new J2MEStream(b.data(),b.size(),true);((J2MEObject*)o)->slots[0].r=st;j2me_put_field_jref(o,"stream_ptr",st);
 auto d=j2me_new_object("java/io/DataInputStream");j2me_put_field_jref(d,"is",o);return d;}
inline jref javax_microedition_io_Connector__openDataOutputStream___Ljava_lang_String__Ljava_io_DataOutputStream_(jref uri){auto o=j2me_new_object("java/io/ByteArrayOutputStream");java_io_ByteArrayOutputStream___init_____V(o);auto d=j2me_new_object("java/io/DataOutputStream");j2me_put_field_jref(d,"os",o);j2me_put_field_jint(d,"pos",spPos(uri));return d;}
inline void spClose(jref d){auto o=j2me_get_field_jref(d,"os");auto b=(std::vector<uint8_t>*)j2me_get_field_jref(o,"bos_data");int pos=j2me_get_field_jint(d,"pos");if(b&&pos+b->size()<=30720){std::fstream f("scratch.bin",std::ios::binary|std::ios::in|std::ios::out);f.seekp(pos);f.write((char*)b->data(),b->size());}}
#define java_io_DataOutputStream__close____V spClose
inline jref javax_microedition_io_Connector__open___Ljava_lang_String_IZ_Ljavax_microedition_io_Connection_(jref,int,int){sjc_raise("java/io/IOException");return nullptr;}
inline jref javax_microedition_io_InputConnection__openDataInputStream____Ljava_io_DataInputStream_(jref){return nullptr;}
inline void com_nttdocomo_io_HttpConnection__close____V(jref){}
inline void com_nttdocomo_io_HttpConnection__connect____V(jref){sjc_raise("java/io/IOException");}
inline jlong com_nttdocomo_io_HttpConnection__getLength____J(jref){return -1;}
inline jref com_nttdocomo_io_HttpConnection__openInputStream____Ljava_io_InputStream_(jref){return nullptr;}
inline void com_nttdocomo_io_HttpConnection__setRequestMethod___Ljava_lang_String__V(jref,jref){}
inline jref com_nttdocomo_ui_AudioPresenter__getAudioPresenter___I_Lcom_nttdocomo_ui_AudioPresenter_(int){return j2me_new_object("AudioPresenter");}
inline void com_nttdocomo_ui_AudioPresenter__play____V(jref){}
inline void com_nttdocomo_ui_AudioPresenter__stop____V(jref){}
inline void com_nttdocomo_ui_AudioPresenter__setMediaListener___Lcom_nttdocomo_ui_MediaListener__V(jref a,jref l){j2me_put_field_jref(a,"listener",l);}
inline void com_nttdocomo_ui_AudioPresenter__setSound___Lcom_nttdocomo_ui_MediaSound__V(jref a,jref s){j2me_put_field_jref(a,"sound",s);}
inline jref com_nttdocomo_ui_MediaManager__getSound___Ljava_lang_String__Lcom_nttdocomo_ui_MediaSound_(jref s){return s;}
inline void com_nttdocomo_ui_MediaResource__unuse____V(jref){}
inline void com_nttdocomo_ui_MediaResource__use____V(jref){}


