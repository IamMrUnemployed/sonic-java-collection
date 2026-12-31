#pragma once
// MIDP/JDK operations used by the supplied games and absent from the old helper set.
inline void java_lang_StringBuffer___init____I_V(jref object,jint capacity) {
    java_lang_StringBuffer___init_____V(object);
    auto* value=(std::string*)j2me_get_field_jref(object,"sb_data");
    if(value && capacity>0)value->reserve((size_t)capacity);
}
inline void java_lang_StringBuffer__getChars___II_CI_V(jref object,jint begin,jint end,jref target,jint offset) {
    auto* value=(std::string*)j2me_get_field_jref(object,"sb_data");
    if(!value || !target || begin<0 || end<begin || end>(jint)value->size() || offset<0 || end-begin>j2me_array_length((jchar*)target)-offset) {
        j2me_throw_stub("IndexOutOfBoundsException","StringBuffer.getChars");return;
    }
    for(int i=begin;i<end;i++)((jchar*)target)[offset+i-begin]=(unsigned char)(*value)[i];
}
inline jint java_io_DataInputStream__readByte____B(jref stream) {
    int value=java_io_DataInputStream__read____I(stream);
    if(value<0){j2me_throw_stub("EOFException","DataInputStream.readByte");return 0;}
    return (jbyte)value;
}
inline jref javax_microedition_lcdui_Font__getDefaultFont____Ljavax_microedition_lcdui_Font_() {
    return javax_microedition_lcdui_Font__getFont___III_Ljavax_microedition_lcdui_Font_(0,0,0);
}
inline void java_lang_Exception___init_____V(jref) {}
inline void java_lang_IllegalArgumentException___init_____V(jref) {}
inline void java_lang_IllegalStateException___init_____V(jref) {}
inline void java_lang_IllegalStateException___init____Ljava_lang_String__V(jref,jref) {}
inline void java_lang_IllegalArgumentException___init____Ljava_lang_String__V(jref,jref) {}
inline void java_lang_RuntimeException___init_____V(jref) {}
inline void java_lang_RuntimeException___init____Ljava_lang_String__V(jref,jref) {}
inline void java_lang_Exception___init____Ljava_lang_String__V(jref,jref) {}
inline void java_io_IOException___init_____V(jref) {}
inline void java_io_IOException___init____Ljava_lang_String__V(jref,jref) {}
inline void java_lang_ArithmeticException___init____Ljava_lang_String__V(jref,jref) {}
inline jint java_util_Random__nextInt___I_I(jref self,jint bound) {
    if(bound<=0){j2me_throw_stub("IllegalArgumentException","Random.nextInt");return 0;}
    return (jint)((uint32_t)java_util_Random__nextInt____I(self)%(uint32_t)bound);
}
inline jref java_lang_StringBuffer__insert___ILjava_lang_String__Ljava_lang_StringBuffer_(jref sb,jint offset,jref str) {
    auto* value=(std::string*)j2me_get_field_jref(sb,"sb_data");
    if(!value){java_lang_StringBuffer___init_____V(sb);value=(std::string*)j2me_get_field_jref(sb,"sb_data");}
    if(!value || offset<0 || offset>(jint)value->size()){j2me_throw_stub("StringIndexOutOfBoundsException","StringBuffer.insert");return sb;}
    value->insert((size_t)offset,str?j2me_get_string_utf8(str):"null");
    return sb;
}
inline void java_util_Hashtable___init____I_V(jref self,jint) { java_util_Hashtable___init_____V(self); }
inline jint java_util_Hashtable__containsKey___Ljava_lang_Object__Z(jref self,jref key) {
    auto* map=(std::unordered_map<std::string,jref>*)j2me_get_field_jref(self,"map_ptr");
    return map && map->count(j2me_hashtable_key(key)) ? 1 : 0;
}
inline jint java_io_DataInputStream__read____BII_I(jref dis,jref b,jint off,jint len) {
    return java_io_InputStream__read____BII_I(dis?j2me_get_field_jref(dis,"is"):nullptr,b,off,len);
}
inline void java_io_DataOutputStream__writeByte___I_V(jref dos,jint v) { java_io_DataOutputStream__write___I_V(dos,v); }
// Games only hand OutputStream a ByteArrayOutputStream in this runtime.
inline void java_io_OutputStream__write____B_V(jref os,jref bytes) { java_io_ByteArrayOutputStream__write____B_V(os,bytes); }
inline void javax_microedition_lcdui_Canvas__repaint___IIII_V(jref canvas,jint,jint,jint,jint) { javax_microedition_lcdui_Canvas__repaint____V(canvas); }
inline jref javax_microedition_media_Manager__getSupportedContentTypes___Ljava_lang_String___Ljava_lang_String_(jref) {
    const char* types[]={"audio/midi","audio/x-wav","audio/mpeg"};
    auto* result=j2me_new_array<jref>(3);
    for(int i=0;i<3;i++)result[i]=j2me_alloc_string(types[i]);
    return (jref)result;
}
// ponytail: deletes the saved file only; a store still open in this process keeps its cached records.
inline void javax_microedition_rms_RecordStore__deleteRecordStore___Ljava_lang_String__V(jref name) {
    const char* n=name?j2me_get_string_utf8(name):nullptr;
    if(n && *n)std::remove((std::string("save/")+n+".rms").c_str());
}
inline jref java_lang_Throwable__toString____Ljava_lang_String_(jref object) {
    if(!object)return j2me_alloc_string("null");
    auto* value=(J2MEObject*)object;
    return j2me_alloc_string(value->class_name?value->class_name:"java/lang/Throwable");
}
