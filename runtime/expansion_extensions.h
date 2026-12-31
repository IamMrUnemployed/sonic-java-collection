#pragma once
const char* sjc_classof(jref);
extern jref g_current_displayable;
inline jref java_lang_Integer__valueOf___Ljava_lang_String__Ljava_lang_Integer_(jref s) {
  auto obj=j2me_new_object("java/lang/Integer");
  java_lang_Integer___init____I_V(obj,java_lang_Integer__parseInt___Ljava_lang_String__I(s));return obj;
}
inline void javax_microedition_lcdui_game_GameCanvas___init____Z_V(jref self,jint suppress){javax_microedition_lcdui_Canvas___init_____V(self);j2me_put_field_jint(self,"suppressKeyEvents",suppress);}
inline jint javax_microedition_lcdui_Displayable__isShown____Z(jref self){return self==g_current_displayable;}
inline jint java_io_DataInputStream__readChar____C(jref s){return (uint16_t)java_io_DataInputStream__readShort____S(s);}
inline void java_io_PrintStream__println___I_V(jref,jint n){std::cout<<n<<std::endl;}
inline void javax_microedition_media_Player__addPlayerListener___Ljavax_microedition_media_PlayerListener__V(jref self,jref listener){if(self)((J2MEPlayer*)self)->listener=listener;}
inline jref java_lang_StringBuffer__deleteCharAt___I_Ljava_lang_StringBuffer_(jref sb,jint i){return java_lang_StringBuffer__delete___II_Ljava_lang_StringBuffer_(sb,i,i+1);}
inline void java_lang_StringBuffer__setCharAt___IC_V(jref sb,jint i,jint c){auto* s=(std::string*)j2me_get_field_jref(sb,"sb_data");if(!s||i<0||i>=(jint)s->size()){sjc_raise("IndexOutOfBoundsException");return;}(*s)[i]=(char)c;}
inline jref java_lang_StringBuffer__insert___II_Ljava_lang_StringBuffer_(jref sb,jint i,jint v){char buf[32];snprintf(buf,sizeof(buf),"%d",v);return java_lang_StringBuffer__insert___ILjava_lang_String__Ljava_lang_StringBuffer_(sb,i,j2me_alloc_string(buf));}
inline jdouble java_lang_Math__sqrt___D_D(jdouble n){return std::sqrt(n);}
inline jref java_lang_String__valueOf___Ljava_lang_Object__Ljava_lang_String_(jref o){if(!o)return j2me_alloc_string("null");const char* t=sjc_classof(o);if(t&&!strcmp(t,"java/lang/Integer"))return java_lang_Integer__toString___I_Ljava_lang_String_(java_lang_Integer__intValue____I(o));if(!t||!strcmp(t,"java/lang/String"))return j2me_alloc_string(j2me_get_string_utf8(o));return j2me_alloc_string(t);}
inline std::vector<jref>* sjc_vector(jref v){return v?(std::vector<jref>*)j2me_get_field_jref(v,"vec_data"):nullptr;}
inline void java_util_Vector__removeAllElements____V(jref v){if(auto* a=sjc_vector(v))a->clear();}
inline jint java_util_Vector__isEmpty____Z(jref v){auto* a=sjc_vector(v);return !a||a->empty();}
inline jref java_util_Vector__elementAt___I_Ljava_lang_Object_(jref v,jint i){auto* a=sjc_vector(v);if(!a||i<0||i>=(jint)a->size()){sjc_raise("IndexOutOfBoundsException");return nullptr;}return (*a)[i];}
inline void java_util_Vector__removeElementAt___I_V(jref v,jint i){auto* a=sjc_vector(v);if(!a||i<0||i>=(jint)a->size()){sjc_raise("IndexOutOfBoundsException");return;}a->erase(a->begin()+i);}
inline jint java_util_Vector__contains___Ljava_lang_Object__Z(jref v,jref x){auto* a=sjc_vector(v);return a&&std::find(a->begin(),a->end(),x)!=a->end();}
inline jint java_util_Vector__removeElement___Ljava_lang_Object__Z(jref v,jref x){auto* a=sjc_vector(v);if(!a)return 0;auto i=std::find(a->begin(),a->end(),x);if(i==a->end())return 0;a->erase(i);return 1;}
inline void java_util_Vector__insertElementAt___Ljava_lang_Object_I_V(jref v,jref o,jint i){auto* a=sjc_vector(v);if(!a||i<0||i>(jint)a->size()){sjc_raise("IndexOutOfBoundsException");return;}a->insert(a->begin()+i,o);}
inline jint java_io_DataInputStream__markSupported____Z(jref){return 1;}
inline void java_io_DataInputStream__mark___I_V(jref d,jint){auto* s=(J2MEStream*)j2me_get_field_jref(d,"is");if(s)j2me_put_field_jint(d,"mark_pos",(jint)s->pos);}
inline void java_io_DataInputStream__reset____V(jref d){auto* s=(J2MEStream*)j2me_get_field_jref(d,"is");if(s)s->pos=std::min((size_t)j2me_get_field_jint(d,"mark_pos"),s->size);}
inline void javax_microedition_lcdui_Canvas__keyReleased___I_V(jref,jint){}
inline void javax_microedition_lcdui_Canvas__keyRepeated___I_V(jref,jint){}
inline jref javax_microedition_lcdui_game_GameCanvas__getGraphics____Ljavax_microedition_lcdui_Graphics_(jref){return j2me_gfx_get();}
inline void javax_microedition_lcdui_game_GameCanvas__flushGraphics____V(jref){}
inline void javax_microedition_lcdui_Graphics__drawChars____CIIIII_V(jref g,jref chars,jint off,jint len,jint x,jint y,jint a){if(!chars||off<0||len<0||off+len>j2me_array_length((jchar*)chars))return;std::string s;for(int i=0;i<len;i++)s+=(char)((jchar*)chars)[off+i];j2me_gfx_draw_string(g,j2me_alloc_string(s),x,y,a);}
inline void javax_microedition_media_Player__removePlayerListener___Ljavax_microedition_media_PlayerListener__V(jref self,jref listener){if(self&&((J2MEPlayer*)self)->listener==listener)((J2MEPlayer*)self)->listener=nullptr;}
extern void (*g_thread_runner)(jref);
inline void java_lang_Runnable__run____V(jref self){if(g_thread_runner)g_thread_runner(self);}

inline jint java_lang_Integer__hashCode____I(jref o){return java_lang_Integer__intValue____I(o);}
inline jref java_util_Hashtable__keys____Ljava_util_Enumeration_(jref self){auto e=j2me_new_object("java/util/Enumeration");auto* items=new std::vector<jref>();auto* keys=(std::unordered_map<std::string,jref>*)j2me_get_field_jref(self,"key_ptr");if(keys)for(auto& kv:*keys)items->push_back(kv.second);j2me_put_field_jref(e,"enum_items",(jref)items);return e;}
inline jint java_util_Enumeration__hasMoreElements____Z(jref e){auto* v=(std::vector<jref>*)j2me_get_field_jref(e,"enum_items");return v&&j2me_get_field_jint(e,"enum_index")<(jint)v->size();}
inline jref java_util_Enumeration__nextElement____Ljava_lang_Object_(jref e){if(!java_util_Enumeration__hasMoreElements____Z(e)){sjc_raise("NoSuchElementException");return nullptr;}auto* v=(std::vector<jref>*)j2me_get_field_jref(e,"enum_items");auto i=j2me_get_field_jint(e,"enum_index");j2me_put_field_jint(e,"enum_index",i+1);return (*v)[i];}
inline jint java_io_DataInputStream__readUnsignedShort____I(jref s){return (uint16_t)java_io_DataInputStream__readShort____S(s);}
inline jint java_io_DataInput__readUnsignedShort____I(jref s){return java_io_DataInputStream__readUnsignedShort____I(s);}
inline void java_io_DataInput__readFully____BII_V(jref s,jref a,jint i,jint n){java_io_DataInputStream__readFully____BII_V(s,a,i,n);}
