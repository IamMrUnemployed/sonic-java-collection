#pragma once
#include "j2me_runtime.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <thread>
#include <chrono>
#include <mutex>

extern std::recursive_mutex g_paint_mutex;

// ─────────────────────────────────────────────────────────────────────────────
// Forward declarations & Core Types
// ─────────────────────────────────────────────────────────────────────────────
struct J2MEObject;
struct J2MEImage;
jref sjc_translate_string(jref text);
const char* sjc_translate_text(const char* text);
void sjc_raise(const char* exc_class) __attribute__((weak));
#define SJC_RAISE(name) do { if (sjc_raise) sjc_raise(name); } while (0)
struct J2MEGraphics;
struct J2MEStream;
struct J2MEPlayer;
void sjc_sleep_ms(jlong ms);
void sjc_midi_start(J2MEPlayer*);
void sjc_midi_stop(J2MEPlayer*);
bool sjc_midi_playing(J2MEPlayer*);

jint    j2me_get_field_jint   (jref obj, const char* key);
jref    j2me_get_field_jref   (jref obj, const char* key);
void    j2me_put_field_jint   (jref obj, const char* key, jint    val);
void    j2me_put_field_jref   (jref obj, const char* key, jref    val);
jint    j2me_get_static_jint  (const char* key);
void    j2me_put_static_jint  (const char* key, jint    val);

const char* j2me_get_string_utf8(jref r);
jref j2me_alloc_string(const std::string& str);
jref j2me_alloc_string_utf8(const char* s, size_t len);

// ─────────────────────────────────────────────────────────────────────────────
// Graphic / Image declarations
// ─────────────────────────────────────────────────────────────────────────────
struct J2MEImage {
    int width = 0;
    int height = 0;
    bool is_mutable = false;
    uint32_t* pixels = nullptr; // 0xAARRGGBB format

    J2MEImage(int w, int h, bool mut = false) : width(w), height(h), is_mutable(mut) {
        if (w > 0 && h > 0) {
            pixels = (uint32_t*)malloc((size_t)w * h * sizeof(uint32_t));
            if (pixels) {
                uint32_t init_color = 0x00000000;
                std::fill_n(pixels, (size_t)w * h, init_color);
            }
        }
    }
    ~J2MEImage() {
        if (pixels) { free(pixels); pixels = nullptr; }
    }
};

struct J2MEGraphics {
    uint32_t* target = nullptr;
    int target_w = 640;
    int target_h = 480;
    int clip_x = 0;
    int clip_y = 0;
    int clip_w = 640;
    int clip_h = 480;
    uint32_t color = 0xFFFFFFFF;
    int trans_x = 0;
    int trans_y = 0;
};

// Global primary screen graphics context
extern J2MEGraphics g_screen_graphics;
extern J2MEImage* g_canvas_buffer;

void j2me_gfx_set_color(jref g, jint rgb);
void j2me_gfx_fill_rect(jref g, jint x, jint y, jint w, jint h);
void j2me_gfx_draw_rect(jref g, jint x, jint y, jint w, jint h);
void j2me_gfx_draw_line(jref g, jint x1, jint y1, jint x2, jint y2);
void j2me_gfx_draw_string(jref g, jref str, jint x, jint y, jint anchor);
void j2me_gfx_draw_image(jref g, jref img, jint x, jint y, jint anchor);
void j2me_gfx_draw_region(jref g, jref src, jint x_src, jint y_src, jint w, jint h,
                          jint transform, jint x_dest, jint y_dest, jint anchor);
void j2me_gfx_draw_rgb(jref g, jref rgbData, jint offset, jint scanlength,
                       jint x, jint y, jint width, jint height, jint processAlpha);
void j2me_gfx_set_clip(jref g, jint x, jint y, jint w, jint h);
void j2me_gfx_fill_triangle(jref g, jint x1, jint y1, jint x2, jint y2, jint x3, jint y3);
void j2me_gfx_draw_round_rect(jref g, jint x, jint y, jint w, jint h, jint arcW, jint arcH);
void j2me_gfx_draw_arc(jref g, jint x, jint y, jint w, jint h, jint sa, jint arc);
void j2me_gfx_fill_arc(jref g, jint x, jint y, jint w, jint h, jint sa, jint arc);
jref j2me_gfx_get();

// ─────────────────────────────────────────────────────────────────────────────
// Stream & Resource declarations
// ─────────────────────────────────────────────────────────────────────────────
struct J2MEStream {
    std::vector<uint8_t> buf;
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t pos = 0;

    J2MEStream() = default;
    J2MEStream(const uint8_t* src, size_t sz, bool copy = false) {
        size = sz;
        pos = 0;
        if (copy && sz > 0) {
            buf.assign(src, src + sz);
            buf.resize(sz + 64, 0);
            data = buf.data();
        } else {
            data = src;
        }
    }
    ~J2MEStream() = default;

    int read_byte() {
        if (pos >= size || !data) return -1;
        return (int)data[pos++];
    }
    int read_bytes(uint8_t* dst, int off, int len) {
        if (pos >= size || !data) return -1;
        size_t avail = size - pos;
        size_t to_read = std::min((size_t)len, avail);
        memcpy(dst + off, data + pos, to_read);
        pos += to_read;
        return (int)to_read;
    }
};

jref j2me_load_resource_stream(const char* name);

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/Object
// ─────────────────────────────────────────────────────────────────────────────
inline void  java_lang_Object___init_____V(jref) {}
inline jint  java_lang_Object__hashCode____I(jref s) { return (jint)(intptr_t)s; }
inline jref  java_lang_Object__toString____Ljava_lang_String_(jref s) { return s; }
inline jbool java_lang_Object__equals___Ljava_lang_Object__Z(jref a, jref b) { return a == b ? 1 : 0; }
inline jref  java_lang_Object__getClass____Ljava_lang_Class_(jref s) { return (jref)1; }

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/Class
// ─────────────────────────────────────────────────────────────────────────────
inline jref java_lang_Class__getResourceAsStream___Ljava_lang_String__Ljava_io_InputStream_(jref cls, jref name) {
    const char* str = j2me_get_string_utf8(name);
    return j2me_load_resource_stream(str);
}

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/String
// ─────────────────────────────────────────────────────────────────────────────
inline void java_lang_String___init_____BII_V(jref s, jref bytes, jint off, jint len) {
    if (!bytes || len <= 0) return;
    const char* src = (const char*)bytes + off;
    char* buf = (char*)malloc(len + 1);
    memcpy(buf, src, len);
    buf[len] = 0;
    if (const char* t = sjc_translate_text(buf); t != buf) { free(buf); buf = strdup(t); }
    j2me_put_field_jref(s, "str_ptr", (jref)buf);
}
inline void java_lang_String___init_____B_V(jref s, jref bytes) {
    if (!bytes) return;
    int len = j2me_array_length((jbyte*)bytes);
    java_lang_String___init_____BII_V(s, bytes, 0, len);
}
inline void java_lang_String___init_____BIILjava_lang_String__V(jref s, jref bytes, jint off, jint len, jref) {
    java_lang_String___init_____BII_V(s, bytes, off, len);
}
inline void java_lang_String___init_____BLjava_lang_String__V(jref s, jref bytes, jref) {
    if (!bytes) return;
    int len = j2me_array_length((jbyte*)bytes);
    java_lang_String___init_____BII_V(s, bytes, 0, len);
}
inline void java_lang_String___init_____CII_V(jref s, jref chars, jint off, jint len) {
    if (!chars || len <= 0) return;
    const uint16_t* src = (const uint16_t*)chars + off;
    char* buf = (char*)malloc(len + 1);
    for (int i = 0; i < len; ++i) buf[i] = (char)(src[i] & 0xFF);
    buf[len] = 0;
    j2me_put_field_jref(s, "str_ptr", (jref)buf);
}
inline void java_lang_String___init_____C_V(jref s, jref chars) {
    if (!chars) return;
    int len = j2me_array_length((jchar*)chars);
    java_lang_String___init_____CII_V(s, chars, 0, len);
}
inline void java_lang_String___init____Ljava_lang_StringBuffer__V(jref s, jref sb);

inline jint java_lang_String__length____I(jref s) {
    const char* str = j2me_get_string_utf8(s);
    return str ? (jint)strlen(str) : 0;
}
inline jint java_lang_String__charAt___I_C(jref s, jint i) {
    const char* str = j2me_get_string_utf8(s);
    if (!str || i < 0) return 0;
    size_t len = strlen(str);
    return (size_t)i < len ? (uint8_t)str[i] : 0;
}
inline jref java_lang_String__getBytes_____B(jref s) {
    const char* str = j2me_get_string_utf8(s);
    if (!str) return (jref)j2me_new_array<jbyte>(0);
    int len = (int)strlen(str);
    jbyte* arr = j2me_new_array<jbyte>(len);
    memcpy(arr, str, len);
    return (jref)arr;
}
inline jref java_lang_String__getBytes___Ljava_lang_String_____B(jref s, jref) {
    return java_lang_String__getBytes_____B(s);
}
inline jref java_lang_String__getBytes___Ljava_lang_String___B(jref s, jref) {
    return java_lang_String__getBytes_____B(s);
}
inline jref java_lang_String__valueOf___I_Ljava_lang_String_(jint v) {
    char buf[32]; snprintf(buf, sizeof(buf), "%d", v);
    return j2me_alloc_string(buf);
}
inline jref java_lang_String__valueOf___Z_Ljava_lang_String_(jbool v) {
    return j2me_alloc_string(v ? "true" : "false");
}
inline jref java_lang_String__valueOf____C_Ljava_lang_String_(jref chars) {
    if (!chars) return j2me_alloc_string("");
    int len = j2me_array_length((jchar*)chars);
    const uint16_t* src = (const uint16_t*)chars;
    std::string s;
    s.resize(len);
    for (int i = 0; i < len; ++i) s[i] = (char)(src[i] & 0xFF);
    return j2me_alloc_string_utf8(s.c_str(), len);
}
inline void java_lang_String__getChars___II_CI_V(jref s, jint srcBegin, jint srcEnd, jref dst, jint dstBegin) {
    if (!s || !dst) return;
    const char* str = j2me_get_string_utf8(s);
    if (!str) return;
    int len = (int)strlen(str);
    int count = srcEnd - srcBegin;
    if (count <= 0 || srcBegin < 0 || srcEnd > len) return;
    jchar* d = (jchar*)dst;
    for (int i = 0; i < count; ++i) {
        d[dstBegin + i] = (jchar)(uint8_t)str[srcBegin + i];
    }
}
inline jref java_lang_String__concat___Ljava_lang_String__Ljava_lang_String_(jref a, jref b) {
    std::string s1 = j2me_get_string_utf8(a);
    std::string s2 = j2me_get_string_utf8(b);
    return j2me_alloc_string(s1 + s2);
}
inline jbool java_lang_String__equals___Ljava_lang_Object__Z(jref a, jref b) {
    if (a == b) return 1;
    if (!a || !b) return 0;
    const char* s1 = j2me_get_string_utf8(a);
    const char* s2 = j2me_get_string_utf8(b);
    return strcmp(s1, s2) == 0 ? 1 : 0;
}
inline jint java_lang_String__compareTo___Ljava_lang_String__I(jref a, jref b) {
    if (a == b) return 0;
    const char* s1 = j2me_get_string_utf8(a);
    const char* s2 = j2me_get_string_utf8(b);
    return (jint)strcmp(s1, s2);
}
inline jref java_lang_String__substring___I_Ljava_lang_String_(jref s, jint from) {
    const char* str = j2me_get_string_utf8(s);
    if (!str) return j2me_alloc_string("");
    size_t len = strlen(str);
    if ((size_t)from >= len) return j2me_alloc_string("");
    return j2me_alloc_string(str + from);
}
inline jref java_lang_String__substring___II_Ljava_lang_String_(jref s, jint from, jint to) {
    const char* str = j2me_get_string_utf8(s);
    if (!str || to <= from || from < 0) return j2me_alloc_string("");
    size_t len = strlen(str);
    if ((size_t)from >= len) return j2me_alloc_string("");
    size_t count = std::min((size_t)(to - from), len - from);
    return j2me_alloc_string_utf8(str + from, count);
}
inline jint java_lang_String__indexOf___I_I(jref s, jint c) {
    const char* str = j2me_get_string_utf8(s);
    if (!str) return -1;
    const char* p = strchr(str, c);
    return p ? (jint)(p - str) : -1;
}
inline jint java_lang_String__indexOf___II_I(jref s, jint c, jint from) {
    const char* str = j2me_get_string_utf8(s);
    if (!str || from < 0) return -1;
    size_t len = strlen(str);
    if ((size_t)from >= len) return -1;
    const char* p = strchr(str + from, c);
    return p ? (jint)(p - str) : -1;
}
inline jint java_lang_String__lastIndexOf___I_I(jref s, jint c) {
    const char* str = j2me_get_string_utf8(s);
    if (!str) return -1;
    const char* p = strrchr(str, c);
    return p ? (jint)(p - str) : -1;
}
inline jint java_lang_String__lastIndexOf___II_I(jref s, jint c, jint from) {
    return java_lang_String__lastIndexOf___I_I(s, c);
}
inline jint java_lang_String__indexOf___Ljava_lang_String__I(jref s, jref sub) {
    const char* str = j2me_get_string_utf8(s);
    const char* sub_str = j2me_get_string_utf8(sub);
    if (!str || !sub_str) return -1;
    const char* p = strstr(str, sub_str);
    return p ? (jint)(p - str) : -1;
}
inline jint java_lang_String__indexOf___Ljava_lang_String_I_I(jref s, jref sub, jint from) {
    const char* str = j2me_get_string_utf8(s);
    const char* sub_str = j2me_get_string_utf8(sub);
    if (!str || !sub_str || from < 0) return -1;
    size_t len = strlen(str);
    if ((size_t)from >= len) return -1;
    const char* p = strstr(str + from, sub_str);
    return p ? (jint)(p - str) : -1;
}
inline jref java_lang_String__toCharArray_____C(jref s) {
    const char* str = j2me_get_string_utf8(s);
    int len = str ? (int)strlen(str) : 0;
    jchar* arr = j2me_new_array<jchar>(len);
    for (int i = 0; i < len; ++i) arr[i] = (uint8_t)str[i];
    return (jref)arr;
}
inline jref java_lang_String__toUpperCase____Ljava_lang_String_(jref s) {
    std::string str = j2me_get_string_utf8(s);
    for (char& c : str) c = (char)toupper(c);
    return j2me_alloc_string(str);
}
inline jref java_lang_String__trim____Ljava_lang_String_(jref s) {
    std::string str = j2me_get_string_utf8(s);
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return j2me_alloc_string("");
    size_t last = str.find_last_not_of(" \t\r\n");
    return j2me_alloc_string(str.substr(first, (last - first + 1)));
}

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/StringBuffer
// ─────────────────────────────────────────────────────────────────────────────
inline void java_lang_StringBuffer___init_____V(jref sb) {
    if (!sb) return;
    auto* s = new std::string();
    j2me_put_field_jref(sb, "sb_data", (jref)s);
}
inline void java_lang_StringBuffer___init____Ljava_lang_String__V(jref sb, jref str) {
    if (!sb) return;
    auto* s = new std::string(j2me_get_string_utf8(str));
    j2me_put_field_jref(sb, "sb_data", (jref)s);
}
inline jref java_lang_StringBuffer__append___Ljava_lang_String__Ljava_lang_StringBuffer_(jref sb, jref str) {
    if (!sb) return sb;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (!s) { java_lang_StringBuffer___init_____V(sb); s = (std::string*)j2me_get_field_jref(sb, "sb_data"); }
    if (s) s->append(j2me_get_string_utf8(str));
    return sb;
}
inline jref java_lang_StringBuffer__append___C_Ljava_lang_StringBuffer_(jref sb, jint c) {
    if (!sb) return sb;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (!s) { java_lang_StringBuffer___init_____V(sb); s = (std::string*)j2me_get_field_jref(sb, "sb_data"); }
    if (s) s->push_back((char)(c & 0xFF));
    return sb;
}
inline jref java_lang_StringBuffer__append___I_Ljava_lang_StringBuffer_(jref sb, jint i) {
    if (!sb) return sb;
    char buf[32]; snprintf(buf, sizeof(buf), "%d", i);
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (!s) { java_lang_StringBuffer___init_____V(sb); s = (std::string*)j2me_get_field_jref(sb, "sb_data"); }
    if (s) s->append(buf);
    return sb;
}
inline jref java_lang_StringBuffer__append___J_Ljava_lang_StringBuffer_(jref sb, jlong val) {
    if (!sb) return sb;
    char buf[64]; snprintf(buf, sizeof(buf), "%lld", (long long)val);
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (!s) { java_lang_StringBuffer___init_____V(sb); s = (std::string*)j2me_get_field_jref(sb, "sb_data"); }
    if (s) s->append(buf);
    return sb;
}
inline jref java_lang_StringBuffer__append___Ljava_lang_Object__Ljava_lang_StringBuffer_(jref sb, jref o) {
    return java_lang_StringBuffer__append___Ljava_lang_String__Ljava_lang_StringBuffer_(sb, o);
}
inline jref java_lang_StringBuffer__insert___IC_Ljava_lang_StringBuffer_(jref sb, jint idx, jint c) {
    if (!sb) return sb;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (s && idx >= 0 && (size_t)idx <= s->size()) {
        s->insert(s->begin() + idx, (char)(c & 0xFF));
    }
    return sb;
}
inline jref java_lang_StringBuffer__toString____Ljava_lang_String_(jref sb) {
    if (!sb) return j2me_alloc_string("");
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    return j2me_alloc_string(s ? *s : "");
}
inline jref java_lang_StringBuffer__delete___II_Ljava_lang_StringBuffer_(jref sb, jint start, jint end) {
    if (!sb) return sb;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (!s) { java_lang_StringBuffer___init_____V(sb); s = (std::string*)j2me_get_field_jref(sb, "sb_data"); }
    if (s && start >= 0 && start <= (jint)s->length()) {
        if (end > (jint)s->length()) end = (jint)s->length();
        if (start < end) s->erase(start, end - start);
    }
    return sb;
}

inline void java_lang_StringBuffer__setLength___I_V(jref sb, jint len) {
    if (!sb) return;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (s) {
        if (len < 0) len = 0;
        s->resize((size_t)len);
    }
}
inline jint java_lang_StringBuffer__length____I(jref sb) {
    if (!sb) return 0;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    return s ? (jint)s->size() : 0;
}
inline jint java_lang_StringBuffer__charAt___I_C(jref sb, jint idx) {
    if (!sb) return 0;
    auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
    if (s && idx >= 0 && (size_t)idx < s->size()) return (jint)(unsigned char)(*s)[idx];
    return 0;
}
inline void java_lang_String___init____Ljava_lang_StringBuffer__V(jref s, jref sb) {
    if (!s) return;
    auto* b = sb ? (std::string*)j2me_get_field_jref(sb, "sb_data") : nullptr;
    const std::string& str = b ? *b : "";
    char* buf = (char*)malloc(str.size() + 1);
    memcpy(buf, str.data(), str.size());
    buf[str.size()] = 0;
    j2me_put_field_jref(s, "str_ptr", (jref)buf);
}

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/Integer
// ─────────────────────────────────────────────────────────────────────────────
inline void java_lang_Integer___init____I_V(jref self, jint val) {
    j2me_put_field_jint(self, "val", val);
}
inline jint java_lang_Integer__byteValue____B(jref self) {
    return (jbyte)(j2me_get_field_jint(self, "val") & 0xFF);
}
inline jint java_lang_Integer__parseInt___Ljava_lang_String__I(jref s) {
    const char* str = j2me_get_string_utf8(s);
    return str ? (jint)atoi(str) : 0;
}
inline jref java_lang_Integer__toHexString___I_Ljava_lang_String_(jint val) {
    char buf[32]; snprintf(buf, sizeof(buf), "%x", (unsigned int)val);
    return j2me_alloc_string(buf);
}
inline jref java_lang_Integer__toString___I_Ljava_lang_String_(jint val) {
    return j2me_alloc_string(std::to_string(val));
}
inline jint java_lang_Integer__intValue____I(jref self) {
    return j2me_get_field_jint(self, "val");
}

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/Runtime
// ─────────────────────────────────────────────────────────────────────────────
inline jref java_lang_Runtime__getRuntime____Ljava_lang_Runtime_() {
    static int dummy_rt = 0;
    return (jref)&dummy_rt;
}
inline jlong java_lang_Runtime__totalMemory____J(jref) {
    return (jlong)(32 * 1024 * 1024);
}
inline jlong java_lang_Runtime__freeMemory____J(jref) {
    return (jlong)(16 * 1024 * 1024);
}

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/Math
// ─────────────────────────────────────────────────────────────────────────────
inline jint java_lang_Math__abs___I_I(jint v) { return v < 0 ? -v : v; }
inline jint java_lang_Math__max___II_I(jint a, jint b) { return a > b ? a : b; }
inline jint java_lang_Math__min___II_I(jint a, jint b) { return a < b ? a : b; }
inline jlong java_lang_Math__max___JJ_J(jlong a, jlong b) { return a > b ? a : b; }
inline jlong java_lang_Math__min___JJ_J(jlong a, jlong b) { return a < b ? a : b; }

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/System
// ─────────────────────────────────────────────────────────────────────────────
inline jlong java_lang_System__currentTimeMillis____J() {
    return j2me_current_time_millis();
}
inline void java_lang_System__arraycopy___Ljava_lang_Object_ILjava_lang_Object_II_V(
    jref src, jint sp, jref dst, jint dp, jint len)
{
    if (!src || !dst || len <= 0 || sp < 0 || dp < 0) return;

    size_t src_elem_size = 4;
    size_t dst_elem_size = 4;
    int src_len = 0x7FFFFFFF;
    int dst_len = 0x7FFFFFFF;

    const uint32_t* u_src = (const uint32_t*)src;
    const uint32_t* u_dst = (const uint32_t*)dst;

    if (u_src[-4] == 0x41525259) {
        src_elem_size = u_src[-3];
        src_len = ((const int32_t*)src)[-1];
    } else {
        src_len = j2me_array_length((int*)src);
    }

    if (u_dst[-4] == 0x41525259) {
        dst_elem_size = u_dst[-3];
        dst_len = ((const int32_t*)dst)[-1];
    } else {
        dst_len = j2me_array_length((int*)dst);
    }

    size_t elem_size = src_elem_size;
    if (dst_elem_size < elem_size) elem_size = dst_elem_size;
    if (elem_size == 0) elem_size = 1;

    if (sp >= src_len || dp >= dst_len) return;
    if (sp + len > src_len) len = src_len - sp;
    if (dp + len > dst_len) len = dst_len - dp;
    if (len <= 0) return;

    memmove((char*)dst + (size_t)dp * elem_size,
            (const char*)src + (size_t)sp * elem_size,
            (size_t)len * elem_size);
}
inline void java_lang_System__gc____V() {}

// ─────────────────────────────────────────────────────────────────────────────
// java/io/PrintStream
// ─────────────────────────────────────────────────────────────────────────────
inline void java_io_PrintStream__println___Ljava_lang_String__V(jref, jref s) {
    std::cout << j2me_get_string_utf8(s) << std::endl;
}
inline void java_io_PrintStream__println___Ljava_lang_Object__V(jref, jref o) {
    std::cout << j2me_get_string_utf8(o) << std::endl;
}

// ─────────────────────────────────────────────────────────────────────────────
// java/io/InputStream & ByteArrayInputStream
// ─────────────────────────────────────────────────────────────────────────────
inline void java_io_ByteArrayInputStream___init_____B_V(jref self, jref buf) {
    if (!buf) return;
    int len = j2me_array_length((jbyte*)buf);
    auto* stream = new J2MEStream((const uint8_t*)buf, (size_t)len, false);
    if (self) ((J2MEObject*)self)->slots[0].r = (jref)stream;
    j2me_put_field_jref(self, "stream_ptr", (jref)stream);
}
inline void java_io_ByteArrayInputStream___init_____BII_V(jref self, jref buf, jint off, jint len) {
    if (!buf || len <= 0) return;
    auto* stream = new J2MEStream((const uint8_t*)buf + off, (size_t)len, false);
    if (self) ((J2MEObject*)self)->slots[0].r = (jref)stream;
    j2me_put_field_jref(self, "stream_ptr", (jref)stream);
}
inline jint java_io_ByteArrayInputStream__read____I(jref stream);
inline jint java_io_ByteArrayInputStream__read____BII_I(jref stream, jref b, jint off, jint len);
inline jint java_io_ByteArrayInputStream__read____B_I(jref stream, jref b);
inline jint java_io_ByteArrayInputStream__available____I(jref stream);
inline jint java_io_InputStream__read____I(jref stream) {
    if (!stream) return -1;
    auto* s = (J2MEStream*)(((J2MEObject*)stream)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(stream, "stream_ptr");
    if (!s && ((J2MEObject*)stream)->magic != 0x4A324D45) s = (J2MEStream*)stream;
    return s ? s->read_byte() : -1;
}
inline jint java_io_InputStream__read____BII_I(jref stream, jref b, jint off, jint len) {
    if (!stream || !b || len <= 0) return -1;
    auto* s = (J2MEStream*)(((J2MEObject*)stream)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(stream, "stream_ptr");
    if (!s && ((J2MEObject*)stream)->magic != 0x4A324D45) s = (J2MEStream*)stream;
    return s ? s->read_bytes((uint8_t*)b, off, len) : -1;
}
inline void java_io_InputStream__close____V(jref stream) {
    if (!stream) return;
    auto* s = (J2MEStream*)(((J2MEObject*)stream)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(stream, "stream_ptr");
    if (s) {
        delete s;
        ((J2MEObject*)stream)->slots[0].r = nullptr;
        j2me_put_field_jref(stream, "stream_ptr", nullptr);
    }
}
inline jint java_io_InputStream__available____I(jref stream) {
    if (!stream) return 0;
    auto* s = (J2MEStream*)(((J2MEObject*)stream)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(stream, "stream_ptr");
    if (!s && ((J2MEObject*)stream)->magic != 0x4A324D45) s = (J2MEStream*)stream;
    return s && s->pos < s->size ? (jint)(s->size - s->pos) : 0;
}
inline jbool java_io_InputStream__markSupported____Z(jref) { return 0; }
inline void java_io_InputStream__mark___I_V(jref, jint) {}
inline void java_io_InputStream__reset____V(jref) {}
inline jlong java_io_InputStream__skip___J_J(jref stream, jlong n) {
    if (!stream || n <= 0) return 0;
    auto* s = (J2MEStream*)(((J2MEObject*)stream)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(stream, "stream_ptr");
    if (!s && ((J2MEObject*)stream)->magic != 0x4A324D45) s = (J2MEStream*)stream;
    if (!s) return 0;
    jlong act = ((size_t)(s->pos + n) > s->size) ? (s->size - s->pos) : n;
    s->pos += act;
    return act;
}
inline jint java_io_InputStream__read____B_I(jref stream, jref b) {
    if (!stream || !b) return -1;
    int blen = j2me_array_length((jbyte*)b);
    return java_io_InputStream__read____BII_I(stream, b, 0, blen);
}
inline jint java_io_ByteArrayInputStream__read____I(jref stream) {
    return java_io_InputStream__read____I(stream);
}
inline jint java_io_ByteArrayInputStream__read____BII_I(jref stream, jref b, jint off, jint len) {
    return java_io_InputStream__read____BII_I(stream, b, off, len);
}
inline jint java_io_ByteArrayInputStream__read____B_I(jref stream, jref b) {
    return java_io_InputStream__read____B_I(stream, b);
}
inline jint java_io_ByteArrayInputStream__available____I(jref stream) {
    if (!stream) return 0;
    auto* s = (J2MEStream*)(((J2MEObject*)stream)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(stream, "stream_ptr");
    if (!s && ((J2MEObject*)stream)->magic != 0x4A324D45) s = (J2MEStream*)stream;
    return s && s->pos < s->size ? (jint)(s->size - s->pos) : 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// java/util/Hashtable
// ─────────────────────────────────────────────────────────────────────────────
inline std::string j2me_hashtable_key(jref k) {
    if (!k) return "null";
    auto* obj = (J2MEObject*)k;
    if (obj->magic == 0x4A324D45 && obj->class_name) {
        if (std::strcmp(obj->class_name, "java/lang/String") == 0) {
            return std::string("S:") + j2me_get_string_utf8(k);
        } else if (std::strcmp(obj->class_name, "java/lang/Integer") == 0) {
            return std::string("I:") + std::to_string(j2me_get_field_jint(k, "val"));
        } else if (std::strcmp(obj->class_name, "Coral/Util/crlInt") == 0) {
            return std::string("I:") + std::to_string(j2me_get_field_jint(k, "Coral/Util/crlInt.mValue:I"));
        }
    }
    return std::string("P:") + std::to_string((intptr_t)k);
}
inline void java_util_Hashtable___init_____V(jref self) {
    auto* map = new std::unordered_map<std::string, jref>();
    j2me_put_field_jref(self, "map_ptr", (jref)map);
    j2me_put_field_jref(self, "key_ptr", (jref)new std::unordered_map<std::string,jref>());
}
inline jref java_util_Hashtable__put___Ljava_lang_Object_Ljava_lang_Object__Ljava_lang_Object_(jref self, jref k, jref v) {
    auto* map = (std::unordered_map<std::string, jref>*)j2me_get_field_jref(self, "map_ptr");
    if (!map) { java_util_Hashtable___init_____V(self); map = (std::unordered_map<std::string, jref>*)j2me_get_field_jref(self, "map_ptr"); }
    std::string key = j2me_hashtable_key(k);
    jref old = (*map)[key];
    (*map)[key] = v;
    auto* keys=(std::unordered_map<std::string,jref>*)j2me_get_field_jref(self,"key_ptr");if(keys)(*keys)[key]=k;
    return old;
}
inline jref java_util_Hashtable__get___Ljava_lang_Object__Ljava_lang_Object_(jref self, jref k) {
    auto* map = (std::unordered_map<std::string, jref>*)j2me_get_field_jref(self, "map_ptr");
    if (!map) return nullptr;
    std::string key = j2me_hashtable_key(k);
    auto it = map->find(key);
    return it != map->end() ? it->second : nullptr;
}
inline jref java_util_Hashtable__remove___Ljava_lang_Object__Ljava_lang_Object_(jref self, jref k) {
    auto* map = (std::unordered_map<std::string, jref>*)j2me_get_field_jref(self, "map_ptr");
    if (!map) return nullptr;
    std::string key = j2me_hashtable_key(k);
    auto it = map->find(key);
    if (it != map->end()) {
        jref old = it->second;
        map->erase(it);
        auto* keys=(std::unordered_map<std::string,jref>*)j2me_get_field_jref(self,"key_ptr");if(keys)keys->erase(key);
        return old;
    }
    return nullptr;
}
inline void java_util_Hashtable__clear____V(jref self) {
    auto* map = (std::unordered_map<std::string, jref>*)j2me_get_field_jref(self, "map_ptr");
    if (map) map->clear();
    auto* keys=(std::unordered_map<std::string,jref>*)j2me_get_field_jref(self,"key_ptr");if(keys)keys->clear();
}
inline jint java_util_Hashtable__size____I(jref self) {
    auto* map = (std::unordered_map<std::string, jref>*)j2me_get_field_jref(self, "map_ptr");
    return map ? (jint)map->size() : 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// java/util/Random
// ─────────────────────────────────────────────────────────────────────────────
inline void java_util_Random___init_____V(jref) {}
inline void java_util_Random___init____J_V(jref, jlong seed) { srand((unsigned int)seed); }
inline void java_util_Random__setSeed___J_V(jref, jlong seed) { srand((unsigned int)seed); }
inline jint java_util_Random__nextInt____I(jref) {
    return (jint)(rand() & 0x7FFFFFFF);
}

// ─────────────────────────────────────────────────────────────────────────────
// java/lang/Thread
// ─────────────────────────────────────────────────────────────────────────────
inline void java_lang_Thread___init____Ljava_lang_Runnable__V(jref self, jref runnable) {
    j2me_put_field_jref(self, "runnable", runnable);
}
void java_lang_Thread__start____V(jref self);
inline void java_lang_Thread__sleep___J_V(jlong ms) {
    sjc_sleep_ms(ms);
}
inline void java_lang_Thread__yield____V() {
    std::this_thread::yield();
}
inline jint java_lang_Thread__activeCount____I() {
    return 1;
}
inline jref java_lang_Thread__currentThread____Ljava_lang_Thread_() {
    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// javax/microedition/lcdui/Canvas & Display
// ─────────────────────────────────────────────────────────────────────────────
inline void javax_microedition_lcdui_Canvas___init_____V(jref) {}
using J2MECanvasPainter = void(*)(jref, jref);
extern J2MECanvasPainter g_canvas_painter;
inline void j2me_repaint_stub() {}

inline void javax_microedition_lcdui_Canvas__repaint____V(jref canvas) {
    if (g_canvas_painter && canvas) {
        std::lock_guard<std::recursive_mutex> lock(g_paint_mutex);
        g_screen_graphics.trans_x = 0;
        g_screen_graphics.trans_y = 0;
        g_screen_graphics.clip_x = 0;
        g_screen_graphics.clip_y = 0;
        g_screen_graphics.clip_w = g_screen_graphics.target_w;
        g_screen_graphics.clip_h = g_screen_graphics.target_h;
        g_canvas_painter(canvas, (jref)&g_screen_graphics);
    }
}
inline void javax_microedition_lcdui_Canvas__serviceRepaints____V(jref) {
}
inline void javax_microedition_lcdui_Canvas__setFullScreenMode___Z_V(jref, jint) {}
inline jint javax_microedition_lcdui_Canvas__getWidth____I(jref) { return g_screen_graphics.target_w; }
inline jint javax_microedition_lcdui_Canvas__getHeight____I(jref) { return g_screen_graphics.target_h; }
inline void javax_microedition_lcdui_Canvas__keyPressed___I_V(jref, jint) {}
inline jint javax_microedition_lcdui_Canvas__getKeyCode___I_I(jref, jint a) {
    switch (a) {
        case 1:  return -1; // UP
        case 6:  return -2; // DOWN
        case 2:  return -3; // LEFT
        case 5:  return -4; // RIGHT
        case 8:  return -5; // FIRE
        case 9:  return 49; // GAME_A
        case 10: return 51; // GAME_B
        case 11: return 55; // GAME_C
        case 12: return 57; // GAME_D
        default: return a;
    }
}
inline jint javax_microedition_lcdui_Canvas__getGameAction___I_I(jref, jint keyCode) {
    switch (keyCode) {
        case -1: case 1:  return 1;  // Canvas.UP
        case -2: case 6:  return 6;  // Canvas.DOWN
        case -3: case 2:  return 2;  // Canvas.LEFT
        case -4: case 5:  return 5;  // Canvas.RIGHT
        case -5: case 8: case 10: case 32: return 8; // Canvas.FIRE
        case -6: case 9:  return 9;  // Canvas.GAME_A
        case -7:          return 10; // Canvas.GAME_B
        case -8: case 11: return 11; // Canvas.GAME_C
        case -9: case 12: return 12; // Canvas.GAME_D
        case 50: return 1;  // '2' -> UP
        case 56: return 6;  // '8' -> DOWN
        case 52: return 2;  // '4' -> LEFT
        case 54: return 5;  // '6' -> RIGHT
        case 53: return 8;  // '5' -> FIRE
        case 49: return 9;  // '1' -> GAME_A
        case 51: return 10; // '3' -> GAME_B
        case 55: return 11; // '7' -> GAME_C
        case 57: return 12; // '9' -> GAME_D
        default: return 0;
    }
}
inline jint javax_microedition_lcdui_Displayable__getWidth____I(jref) { return g_screen_graphics.target_w; }
inline jint javax_microedition_lcdui_Displayable__getHeight____I(jref) { return g_screen_graphics.target_h; }

inline jref javax_microedition_lcdui_Display__getDisplay___Ljavax_microedition_midlet_MIDlet__Ljavax_microedition_lcdui_Display_(jref) {
    return (jref)0x1000;
}
inline jref javax_microedition_lcdui_Display__getCurrent____Ljavax_microedition_lcdui_Displayable_(jref) {
    extern jref g_current_displayable;
    return g_current_displayable;
}
inline void javax_microedition_lcdui_Display__setCurrent___Ljavax_microedition_lcdui_Displayable__V(jref, jref c) {
    extern jref g_current_displayable;
    g_current_displayable = c;
}
inline jbool javax_microedition_lcdui_Display__vibrate___I_Z(jref, jint) { return 1; }

inline void javax_microedition_lcdui_Displayable__addCommand___Ljavax_microedition_lcdui_Command__V(jref, jref) {}
inline void javax_microedition_lcdui_Displayable__removeCommand___Ljavax_microedition_lcdui_Command__V(jref, jref) {}
inline void javax_microedition_lcdui_Displayable__setCommandListener___Ljavax_microedition_lcdui_CommandListener__V(jref, jref) {}
inline void javax_microedition_lcdui_Command___init____Ljava_lang_String_II_V(jref self, jref label, jint, jint) {
    if (self) j2me_put_field_jref(self, "label", label);
}
inline jref javax_microedition_lcdui_Command__getLabel____Ljava_lang_String_(jref self) {
    jref l = self ? j2me_get_field_jref(self, "label") : nullptr;
    return l ? l : j2me_alloc_string("");
}
inline jint javax_microedition_lcdui_Command__getCommandType____I(jref) { return 1; }

inline jint javax_microedition_lcdui_Font__getHeight____I(jref) { return 16; }
inline jint javax_microedition_lcdui_Font__getBaselinePosition____I(jref) { return 12; }

// ─────────────────────────────────────────────────────────────────────────────
// javax/microedition/lcdui/Image
// ─────────────────────────────────────────────────────────────────────────────
jref j2me_image_create_from_png(const uint8_t* data, int len);

inline jref javax_microedition_lcdui_Image__createImage____BII_Ljavax_microedition_lcdui_Image_(jref bytes, jint off, jint len) {
    if (!bytes || len <= 0) return nullptr;
    const uint8_t* p = (const uint8_t*)bytes + off;
    return j2me_image_create_from_png(p, len);
}
inline jref javax_microedition_lcdui_Image__createImage___II_Ljavax_microedition_lcdui_Image_(jint w, jint h) {
    auto* img = new J2MEImage(w, h, true);
    return (jref)img;
}
inline jref javax_microedition_lcdui_Image__createImage___Ljava_io_InputStream__Ljavax_microedition_lcdui_Image_(jref is) {
    if (!is) return nullptr;
    auto* s = (J2MEStream*)(((J2MEObject*)is)->slots[0].r);
    if (!s) s = (J2MEStream*)j2me_get_field_jref(is, "stream_ptr");
    if (!s && ((J2MEObject*)is)->magic != 0x4A324D45) s = (J2MEStream*)is;
    if (!s || s->pos >= s->size) return nullptr;
    return j2me_image_create_from_png(s->data + s->pos, (int)(s->size - s->pos));
}
inline jref javax_microedition_lcdui_Image__createImage___Ljava_lang_String__Ljavax_microedition_lcdui_Image_(jref name) {
    const char* p = j2me_get_string_utf8(name);
    jref stream_obj = j2me_load_resource_stream(p);
    if (!stream_obj) { SJC_RAISE("IOException"); return nullptr; }
    auto* s = (J2MEStream*)j2me_get_field_jref(stream_obj, "stream_ptr");
    if (!s) s = (J2MEStream*)stream_obj;
    jref img = s ? j2me_image_create_from_png(s->data, (int)s->size) : nullptr;
    java_io_InputStream__close____V(stream_obj);
    return img;
}
inline void javax_microedition_lcdui_Image__getRGB____IIIIIII_V(jref img, jref rgbData, jint offset, jint scanlength, jint x, jint y, jint width, jint height) {
    if (!img || !rgbData) return;
    auto* image = (J2MEImage*)img;
    jint* dst = (jint*)rgbData;
    int dst_len = j2me_array_length((jint*)rgbData);
    for (int r = 0; r < height; ++r) {
        int sy = y + r;
        if (sy < 0 || sy >= image->height) continue;
        for (int c = 0; c < width; ++c) {
            int sx = x + c;
            if (sx < 0 || sx >= image->width) continue;
            int idx = offset + r * scanlength + c;
            if (idx >= 0 && (dst_len == 0 || idx < dst_len)) {
                dst[idx] = (jint)image->pixels[sy * image->width + sx];
            }
        }
    }
}
inline void java_lang_Throwable__printStackTrace____V(jref) {}
inline jref javax_microedition_lcdui_Image__createRGBImage____IIIZ_Ljavax_microedition_lcdui_Image_(jref rgb, jint w, jint h, jint alpha) {
    if (w <= 0 || h <= 0) return nullptr;
    auto* img = new J2MEImage(w, h, alpha != 0);
    if (rgb && img->pixels) {
        size_t available_pixels = (size_t)j2me_array_length((int*)rgb);
        size_t needed_pixels = (size_t)w * (size_t)h;
        size_t copy_pixels = (available_pixels > 0 && available_pixels < needed_pixels) ? available_pixels : needed_pixels;
        const uint32_t* src = (const uint32_t*)rgb;
        if (!alpha) {
            for (size_t i = 0; i < copy_pixels; ++i) {
                img->pixels[i] = src[i] | 0xFF000000;
            }
        } else {
            memcpy(img->pixels, rgb, copy_pixels * sizeof(uint32_t));
        }
    }
    return (jref)img;
}
inline jref javax_microedition_lcdui_Image__getGraphics____Ljavax_microedition_lcdui_Graphics_(jref img_ref) {
    auto* img = (J2MEImage*)img_ref;
    auto* g = new J2MEGraphics();
    if (img) {
        g->target = img->pixels;
        g->target_w = img->width;
        g->target_h = img->height;
        g->clip_w = img->width;
        g->clip_h = img->height;
    }
    return (jref)g;
}
inline jint javax_microedition_lcdui_Image__getWidth____I(jref img_ref) {
    auto* img = (J2MEImage*)img_ref;
    return img ? img->width : 0;
}
inline jint javax_microedition_lcdui_Image__getHeight____I(jref img_ref) {
    auto* img = (J2MEImage*)img_ref;
    return img ? img->height : 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// javax/microedition/lcdui/Graphics
// ─────────────────────────────────────────────────────────────────────────────
inline void javax_microedition_lcdui_Graphics__setColor___I_V(jref g, jint c) { j2me_gfx_set_color(g, c); }
inline void javax_microedition_lcdui_Graphics__setColor___III_V(jref g, jint r, jint gv, jint b) {
    j2me_gfx_set_color(g, 0xFF000000 | ((r & 0xFF) << 16) | ((gv & 0xFF) << 8) | (b & 0xFF));
}
inline void javax_microedition_lcdui_Graphics__fillRect___IIII_V(jref g, jint x, jint y, jint w, jint h) { j2me_gfx_fill_rect(g, x, y, w, h); }
inline void javax_microedition_lcdui_Graphics__drawRect___IIII_V(jref g, jint x, jint y, jint w, jint h) { j2me_gfx_draw_rect(g, x, y, w, h); }
inline void javax_microedition_lcdui_Graphics__drawLine___IIII_V(jref g, jint x1, jint y1, jint x2, jint y2) { j2me_gfx_draw_line(g, x1, y1, x2, y2); }
inline void javax_microedition_lcdui_Graphics__drawString___Ljava_lang_String_III_V(jref g, jref s, jint x, jint y, jint a) { j2me_gfx_draw_string(g, s, x, y, a); }
inline void javax_microedition_lcdui_Graphics__drawImage___Ljavax_microedition_lcdui_Image_III_V(jref g, jref img, jint x, jint y, jint a) { j2me_gfx_draw_image(g, img, x, y, a); }
inline void javax_microedition_lcdui_Graphics__drawRegion___Ljavax_microedition_lcdui_Image_IIIIIIII_V(
    jref g, jref src, jint xs, jint ys, jint w, jint h, jint trans, jint xd, jint yd, jint a) {
    j2me_gfx_draw_region(g, src, xs, ys, w, h, trans, xd, yd, a);
}
inline void javax_microedition_lcdui_Graphics__drawRGB____IIIIIIIZ_V(
    jref g, jref rgb, jint off, jint scanlen, jint x, jint y, jint w, jint h, jint alpha) {
    if (!rgb || !g || w <= 0 || h <= 0) return;
    int arrlen = j2me_array_length((jint*)rgb);
    if (off < 0 || off >= arrlen) return;
    if (scanlen > 0) {
        int max_h = (arrlen - off) / scanlen;
        if (h > max_h) h = max_h;
    }
    if (h <= 0) return;
    static int s_drgb_cnt = 0;
    if (s_drgb_cnt < 20) {
        std::cout << "[drawRGB] x=" << x << " y=" << y << " w=" << w << " h=" << h << " alpha=" << alpha << std::endl;
        s_drgb_cnt++;
    }
    static int s_drgb10_cnt = 0;
    if (j2me_get_static_jint("b.b:I") == 10 && ++s_drgb10_cnt % 30 == 1) {
        uint32_t first_px = rgb ? ((const uint32_t*)rgb)[off] : 0;
        printf("[drawRGB State 10] g=%p rgb=%p off=%d x=%d y=%d w=%d h=%d alpha=%d first_px=0x%08X\n",
            g, rgb, (int)off, (int)x, (int)y, (int)w, (int)h, (int)alpha, first_px);
        fflush(stdout);
    }
    j2me_gfx_draw_rgb(g, rgb, off, scanlen, x, y, w, h, alpha);
}
inline void javax_microedition_lcdui_Graphics__fillTriangle___IIIIII_V(jref g, jint x1, jint y1, jint x2, jint y2, jint x3, jint y3) {
    j2me_gfx_fill_triangle(g, x1, y1, x2, y2, x3, y3);
}
inline void javax_microedition_lcdui_Graphics__drawRoundRect___IIIIII_V(jref g, jint x, jint y, jint w, jint h, jint rw, jint rh) {
    j2me_gfx_draw_round_rect(g, x, y, w, h, rw, rh);
}
inline void javax_microedition_lcdui_Graphics__drawArc___IIIIII_V(jref g, jint x, jint y, jint w, jint h, jint sa, jint arc) {
    j2me_gfx_draw_arc(g, x, y, w, h, sa, arc);
}
inline void javax_microedition_lcdui_Graphics__fillArc___IIIIII_V(jref g, jint x, jint y, jint w, jint h, jint sa, jint arc) {
    j2me_gfx_fill_arc(g, x, y, w, h, sa, arc);
}
inline void javax_microedition_lcdui_Graphics__setClip___IIII_V(jref g, jint x, jint y, jint w, jint h) { j2me_gfx_set_clip(g, x, y, w, h); }
inline void javax_microedition_lcdui_Graphics__clipRect___IIII_V(jref g, jint x, jint y, jint w, jint h) {
    auto* gr = g ? (J2MEGraphics*)g : &g_screen_graphics;
    int px = (int)x + gr->trans_x;
    int py = (int)y + gr->trans_y;
    int nx1 = std::max(gr->clip_x, px);
    int ny1 = std::max(gr->clip_y, py);
    int nx2 = std::min(gr->clip_x + gr->clip_w, px + std::max(0, (int)w));
    int ny2 = std::min(gr->clip_y + gr->clip_h, py + std::max(0, (int)h));
    gr->clip_x = std::max(0, nx1);
    gr->clip_y = std::max(0, ny1);
    gr->clip_w = std::max(0, std::min(gr->target_w, nx2) - gr->clip_x);
    gr->clip_h = std::max(0, std::min(gr->target_h, ny2) - gr->clip_y);
}
inline jint javax_microedition_lcdui_Graphics__getClipX____I(jref g) {
    auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return ctx->clip_x - ctx->trans_x;
}
inline jint javax_microedition_lcdui_Graphics__getClipY____I(jref g) {
    auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return ctx->clip_y - ctx->trans_y;
}
inline jint javax_microedition_lcdui_Graphics__getClipWidth____I(jref g) {
    auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return ctx->clip_w;
}
inline jint javax_microedition_lcdui_Graphics__getClipHeight____I(jref g) {
    auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return ctx->clip_h;
}
inline jint javax_microedition_lcdui_Graphics__getColor____I(jref g) {
    auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return (jint)(ctx->color & 0x00FFFFFF);
}
inline void javax_microedition_lcdui_Graphics__setFont___Ljavax_microedition_lcdui_Font__V(jref, jref) {}

// ─────────────────────────────────────────────────────────────────────────────
// javax/microedition/media (Audio: WAV SFX + MIDI BGM)
// ─────────────────────────────────────────────────────────────────────────────
#include <SDL3/SDL.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

extern SDL_AudioDeviceID g_audio_device;

#include <atomic>
jlong sjc_midi_time(J2MEPlayer*);
void sjc_midi_seek(J2MEPlayer*, jlong);
struct J2MEPlayer {
    std::atomic<int> volume{100};
    jlong duration_us = 0;
    jlong position_us = 0;
    int wav_remaining = 0;
    Uint32 wav_cursor = 0;
    Uint32 wav_frame_size = 1;
    int state = 100; // 100=CLOSED, 200=REALIZED, 300=PREFETCHED, 400=STARTED
    bool is_midi = false;
    std::string midi_path;
    std::string mci_alias;
    int loop_count = 1;

    // WAV SFX
    SDL_AudioStream* wav_stream = nullptr;
    Uint8* wav_buf = nullptr;
    Uint32 wav_len = 0;
    jref listener=nullptr;
};

inline jref javax_microedition_media_Manager__createPlayer___Ljava_io_InputStream_Ljava_lang_String__Ljavax_microedition_media_Player_(jref is, jref type) {
    auto* p = new J2MEPlayer();
    p->state = 100; // UNREALIZED

    std::string mime = type ? j2me_get_string_utf8(type) : "";
    J2MEStream* s = nullptr;
    if (is) {
        s = (J2MEStream*)j2me_get_field_jref(is, "stream_ptr");
        if (!s) s = (J2MEStream*)(((J2MEObject*)is)->slots[0].r);
    }

    const uint8_t* d = s ? s->data + std::min(s->pos, s->size) : nullptr;
    size_t n = s ? s->size - std::min(s->pos, s->size) : 0;
    if (d && n >= 4) {
        bool is_mid = (memcmp(d, "MThd", 4) == 0) || (mime.find("midi") != std::string::npos);
        if (is_mid) {
            p->is_midi = true;
            static int s_midi_idx = 0;
            char temp_dir[MAX_PATH] = {0};
            GetTempPathA(MAX_PATH, temp_dir);
            int idx = ++s_midi_idx;
            p->midi_path = std::string(temp_dir) + "j2me_mid_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(idx) + ".mid";
            p->mci_alias = "jmid_" + std::to_string(idx);
            FILE* f = fopen(p->midi_path.c_str(), "wb");
            if (f) {
                fwrite(d, 1, n, f);
                fclose(f);
            }
        } else {
            p->is_midi = false;
            SDL_IOStream* io = SDL_IOFromConstMem(d, n);
            if (io) {
                SDL_AudioSpec wav_spec;
                if (SDL_LoadWAV_IO(io, true, &wav_spec, &p->wav_buf, &p->wav_len)) {
                    p->wav_frame_size = SDL_AUDIO_FRAMESIZE(wav_spec);
                    if (p->wav_frame_size && wav_spec.freq > 0)
                        p->duration_us = (jlong)p->wav_len * 1000000 / (p->wav_frame_size * wav_spec.freq);
                    if (g_audio_device) {
                        SDL_AudioSpec dev_spec;
                        SDL_GetAudioDeviceFormat(g_audio_device, &dev_spec, NULL);
                        p->wav_stream = SDL_CreateAudioStream(&wav_spec, &dev_spec);
                        if (p->wav_stream) {
                            SDL_BindAudioStream(g_audio_device, p->wav_stream);
                        }
                    }
                }
            }
        }
    }
    if (std::getenv("SJC_AUDIO_LOG")) fprintf(stderr, "[Audio] create %s bytes=%d magic=%.4s midi=%d wav=%d\n", mime.c_str(), s ? (int)n : -1, (s && d && n >= 4) ? (const char*)d : "----", (int)p->is_midi, (int)(p->wav_len > 0));
    return (jref)p;
}
#include "sjc_audio_player.h"

// ─────────────────────────────────────────────────────────────────────────────
// javax/microedition/midlet
// ─────────────────────────────────────────────────────────────────────────────
inline void javax_microedition_midlet_MIDlet___init_____V(jref) {}
inline jref javax_microedition_midlet_MIDlet__getAppProperty___Ljava_lang_String__Ljava_lang_String_(jref, jref key) {
    std::string k = j2me_get_string_utf8(key);
    if (k == "MIDlet-Version") return j2me_alloc_string("1.0.2");
    if (k == "MIDlet-Name") return j2me_alloc_string("Sonic Unleashed");
    return nullptr;
}
inline jint javax_microedition_midlet_MIDlet__platformRequest___Ljava_lang_String__Z(jref, jref) { return 0; }
inline void javax_microedition_midlet_MIDlet__notifyDestroyed____V(jref) {
    extern bool g_running;
    g_running = false;
}
inline jint java_lang_String__startsWith___Ljava_lang_String__Z(jref str, jref prefix) {
    std::string s = j2me_get_string_utf8(str);
    std::string p = j2me_get_string_utf8(prefix);
    return (s.rfind(p, 0) == 0) ? 1 : 0;
}
inline jref java_lang_String__toLowerCase____Ljava_lang_String_(jref str) {
    std::string s = j2me_get_string_utf8(str);
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return j2me_alloc_string(s);
}
inline jref java_lang_StringBuffer__append___Z_Ljava_lang_StringBuffer_(jref sb, jint b) {
    if (sb) {
        auto* s = (std::string*)j2me_get_field_jref(sb, "sb_data");
        if (!s) { java_lang_StringBuffer___init_____V(sb); s = (std::string*)j2me_get_field_jref(sb, "sb_data"); }
        if (s) s->append(b ? "true" : "false");
    }
    return sb;
}
inline jref javax_microedition_lcdui_Font__getFont___III_Ljavax_microedition_lcdui_Font_(jint, jint, jint) {
    return (jref)0x3000;
}

// ─────────────────────────────────────────────────────────────────────────────
// javax/microedition/rms (Save Data)
// ─────────────────────────────────────────────────────────────────────────────
struct J2MERecordStore {
    std::string name;
    std::vector<std::vector<uint8_t>> records;
};

jref j2me_rms_open(const char* name, bool create);
void j2me_rms_close(jref rs);
jint j2me_rms_add_record(jref rs, const uint8_t* data, int off, int len);
void j2me_rms_set_record(jref rs, jint id, const uint8_t* data, int off, int len);
jint j2me_rms_get_record(jref rs, jint id, uint8_t* buf, int off);
jint j2me_rms_get_num_records(jref rs);

inline jref javax_microedition_rms_RecordStore__openRecordStore___Ljava_lang_String_Z_Ljavax_microedition_rms_RecordStore_(jref name, jbool create) {
    const char* str = j2me_get_string_utf8(name);
    return j2me_rms_open(str, create != 0);
}
inline void javax_microedition_rms_RecordStore__closeRecordStore____V(jref rs) {
    // Flush to disk but keep the store alive: J2ME games commonly close twice
    // (try + finally) and the runtime's open() caches stores by name.
    if (!rs) return;
    auto* s = (J2MERecordStore*)rs;
    std::error_code ec; std::filesystem::create_directories("save", ec);
    std::ofstream f("save/" + s->name + ".rms", std::ios::binary);
    if (!f.is_open()) return;
    uint32_t count = (uint32_t)s->records.size();
    f.write((const char*)&count, sizeof(count));
    for (const auto& rec : s->records) {
        uint32_t rlen = (uint32_t)rec.size();
        f.write((const char*)&rlen, sizeof(rlen));
        if (rlen) f.write((const char*)rec.data(), rlen);
    }
}
inline jint javax_microedition_rms_RecordStore__addRecord____BII_I(jref rs, jref b, jint off, jint len) {
    jint res = j2me_rms_add_record(rs, (const uint8_t*)b, off, len);
    javax_microedition_rms_RecordStore__closeRecordStore____V(rs);
    return res;
}
inline void javax_microedition_rms_RecordStore__setRecord___I_BII_V(jref rs, jint id, jref b, jint off, jint len) {
    j2me_rms_set_record(rs, id, (const uint8_t*)b, off, len);
    javax_microedition_rms_RecordStore__closeRecordStore____V(rs);
}
inline jint javax_microedition_rms_RecordStore__getRecord___I_BI_I(jref rs, jint id, jref b, jint off) {
    return j2me_rms_get_record(rs, id, (uint8_t*)b, off);
}
inline jint javax_microedition_rms_RecordStore__getNumRecords____I(jref rs) {
    return j2me_rms_get_num_records(rs);
}
inline jint javax_microedition_rms_RecordStore__getNextRecordID____I(jref rs) {
    return j2me_rms_get_num_records(rs) + 1;
}
inline jref javax_microedition_rms_RecordStore__getRecord___I__B(jref rs, jint id) {
    auto* s = (J2MERecordStore*)rs;
    if (!s || id <= 0 || (size_t)id > s->records.size()) return nullptr;
    const auto& rec = s->records[id - 1];
    jref arr = (jref)j2me_new_array<jbyte>((int)rec.size());
    if (!rec.empty()) memcpy((void*)arr, rec.data(), rec.size());
    return arr;
}
inline jint javax_microedition_rms_RecordStore__getRecordSize___I_I(jref rs, jint id) {
    auto* s = (J2MERecordStore*)rs;
    if (!s || id <= 0 || (size_t)id > s->records.size()) return 0;
    return (jint)s->records[id - 1].size();
}

// ── Generic Exception & Stream Stubs ──────────────────────────────────────────
inline void java_lang_Exception__printStackTrace____V(jref) {}
inline void java_io_IOException__printStackTrace____V(jref) {}
inline void java_util_Timer___init_____V(jref) {}
inline void java_util_TimerTask___init_____V(jref) {}
inline void java_util_Timer__cancel____V(jref) {}
using J2METimerTaskRunner = void(*)(jref);
extern J2METimerTaskRunner g_timer_task_runner;
inline void java_util_Timer__schedule___Ljava_util_TimerTask_JJ_V(jref, jref task, jlong, jlong period) {
    if (g_timer_task_runner && task) {
        std::thread([task, period]() {
            if (period <= 0) return;
            while (true) {
                auto start = std::chrono::steady_clock::now();
                if (g_timer_task_runner) g_timer_task_runner(task);
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
                long sleep_ms = (long)period - (long)elapsed;
                if (sleep_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
                else std::this_thread::yield();
            }
        }).detach();
    }
}
inline void java_util_Timer__schedule___Ljava_util_TimerTask_J_V(jref timer, jref task, jlong delay) {
    java_util_Timer__schedule___Ljava_util_TimerTask_JJ_V(timer, task, delay, 20);
}

inline jref java_lang_System__getProperty___Ljava_lang_String__Ljava_lang_String_(jref key) {
    std::string k = j2me_get_string_utf8(key);
    if (k == "microedition.platform") return j2me_alloc_string("j2me");
    if (k == "microedition.configuration") return j2me_alloc_string("CLDC-1.1");
    if (k == "microedition.profiles") return j2me_alloc_string("MIDP-2.0");
    if (k == "microedition.locale") return j2me_alloc_string("en-US");
    if (k == "microedition.encoding") return j2me_alloc_string("UTF-8");
    return nullptr;
}

inline jref javax_microedition_lcdui_Graphics__getFont____Ljavax_microedition_lcdui_Font_(jref) {
    return (jref)0x3000;
}
inline jint javax_microedition_lcdui_Font__stringWidth___Ljava_lang_String__I(jref, jref s) {
    const char* str = j2me_get_string_utf8(s);
    return str ? (jint)(strlen(str) * 8) : 0;
}
inline jint javax_microedition_lcdui_Font__charsWidth____CII_I(jref, jref, jint, jint len) {
    return len * 8;
}


inline void javax_microedition_lcdui_Graphics__fillRoundRect___IIIIII_V(jref g, jint x, jint y, jint w, jint h, jint aw, jint ah) {
    j2me_gfx_fill_rect(g, x, y, w, h);
}
inline void javax_microedition_lcdui_Graphics__translate___II_V(jref g, jint dx, jint dy) {
    auto* gr = g ? (J2MEGraphics*)g : &g_screen_graphics;
    gr->trans_x += dx;
    gr->trans_y += dy;
}
inline jint javax_microedition_lcdui_Graphics__getTranslateX____I(jref g) {
    auto* gr = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return gr->trans_x;
}
inline jint javax_microedition_lcdui_Graphics__getTranslateY____I(jref g) {
    auto* gr = g ? (J2MEGraphics*)g : &g_screen_graphics;
    return gr->trans_y;
}
inline jint javax_microedition_lcdui_Graphics__getDisplayColor___I_I(jref, jint color) {
    return color;
}
inline void java_io_DataInputStream___init____Ljava_io_InputStream__V(jref dis, jref is) {
    if (dis) j2me_put_field_jref(dis, "is", is);
}
inline jint java_io_DataInputStream__read____I(jref dis) {
    jref is = dis ? j2me_get_field_jref(dis, "is") : nullptr;
    return java_io_InputStream__read____I(is);
}
inline jint java_io_DataInputStream__read____B_I(jref dis, jref b) {
    if (!dis || !b) return -1;
    int len = j2me_array_length((jbyte*)b);
    jref is = j2me_get_field_jref(dis, "is");
    return java_io_InputStream__read____BII_I(is, b, 0, len);
}
inline jint java_io_DataInputStream__available____I(jref dis) {
    if (!dis) return 0;
    jref is = j2me_get_field_jref(dis, "is");
    if (!is) is = (jref)((J2MEObject*)dis)->slots[0].r;
    auto* s = (J2MEStream*)(is ? ((J2MEObject*)is)->slots[0].r : nullptr);
    if (!s && is) s = (J2MEStream*)j2me_get_field_jref(is, "stream_ptr");
    if (!s && is) s = (J2MEStream*)is;
    return s && s->pos < s->size ? (jint)(s->size - s->pos) : 0;
}
inline jint java_io_DataInputStream__readInt____I(jref dis) {
    int b1 = java_io_DataInputStream__read____I(dis);
    int b2 = java_io_DataInputStream__read____I(dis);
    int b3 = java_io_DataInputStream__read____I(dis);
    int b4 = java_io_DataInputStream__read____I(dis);
    if (b1 < 0 || b2 < 0 || b3 < 0 || b4 < 0) return 0;
    return (b1 << 24) | (b2 << 16) | (b3 << 8) | b4;
}
inline jint java_io_DataInputStream__readShort____S(jref dis) {
    int b1 = java_io_DataInputStream__read____I(dis);
    int b2 = java_io_DataInputStream__read____I(dis);
    if (b1 < 0 || b2 < 0) return 0;
    return (short)((b1 << 8) | b2);
}
inline jint java_io_DataInputStream__readBoolean____Z(jref dis) {
    int b = java_io_DataInputStream__read____I(dis);
    return b > 0 ? 1 : 0;
}
inline jlong java_io_DataInputStream__readLong____J(jref dis) {
    jlong high = (uint32_t)java_io_DataInputStream__readInt____I(dis);
    jlong low = (uint32_t)java_io_DataInputStream__readInt____I(dis);
    return (high << 32) | low;
}
inline jlong java_io_DataInputStream__skip___J_J(jref dis, jlong n) {
    jref is = dis ? j2me_get_field_jref(dis, "is") : nullptr;
    return java_io_InputStream__skip___J_J(is, n);
}
inline jint java_io_DataInputStream__skipBytes___I_I(jref dis, jint n) {
    return (jint)java_io_DataInputStream__skip___J_J(dis, n);
}
inline void java_io_DataInputStream__readFully____B_V(jref dis, jref b) {
    java_io_DataInputStream__read____B_I(dis, b);
}
inline void java_io_DataInputStream__readFully____BII_V(jref dis, jref b, jint off, jint len) {
    jref is = dis ? j2me_get_field_jref(dis, "is") : nullptr;
    java_io_InputStream__read____BII_I(is, b, off, len);
}
inline jref java_io_DataInputStream__readUTF____Ljava_lang_String_(jref dis) {
    int len = java_io_DataInputStream__readShort____S(dis);
    if (len <= 0) return j2me_alloc_string("");
    std::string s;
    s.resize(len);
    for (int i = 0; i < len; ++i) {
        int c = java_io_DataInputStream__read____I(dis);
        if (c < 0) break;
        s[i] = (char)c;
    }
    return sjc_translate_string(j2me_alloc_string(s));
}
inline void java_io_DataInputStream__close____V(jref dis) {
    jref is = dis ? j2me_get_field_jref(dis, "is") : nullptr;
    java_io_InputStream__close____V(is);
}
inline void java_io_ByteArrayInputStream__close____V(jref) {}
inline void java_io_ByteArrayOutputStream___init_____V(jref bos) {
    if (bos) j2me_put_field_jref(bos, "bos_data", (jref)new std::vector<uint8_t>());
}
inline void java_io_ByteArrayOutputStream__reset____V(jref bos) {
    if (!bos) return;
    auto* vec = (std::vector<uint8_t>*)j2me_get_field_jref(bos, "bos_data");
    if (vec) vec->clear();
}
inline void java_io_ByteArrayOutputStream__write___I_V(jref bos, jint b) {
    if (!bos) return;
    auto* vec = (std::vector<uint8_t>*)j2me_get_field_jref(bos, "bos_data");
    if (!vec) { java_io_ByteArrayOutputStream___init_____V(bos); vec = (std::vector<uint8_t>*)j2me_get_field_jref(bos, "bos_data"); }
    if (vec) vec->push_back((uint8_t)b);
}
inline void java_io_ByteArrayOutputStream__write____BII_V(jref bos, jref bytes, jint off, jint len) {
    if (!bos || !bytes || len <= 0) return;
    auto* vec = (std::vector<uint8_t>*)j2me_get_field_jref(bos, "bos_data");
    if (!vec) { java_io_ByteArrayOutputStream___init_____V(bos); vec = (std::vector<uint8_t>*)j2me_get_field_jref(bos, "bos_data"); }
    const uint8_t* src = (const uint8_t*)bytes + off;
    if (vec) vec->insert(vec->end(), src, src + len);
}
inline void java_io_ByteArrayOutputStream__write____B_V(jref bos, jref bytes) {
    if (!bos || !bytes) return;
    int len = j2me_array_length((jbyte*)bytes);
    java_io_ByteArrayOutputStream__write____BII_V(bos, bytes, 0, len);
}
inline jref java_io_ByteArrayOutputStream__toByteArray_____B(jref bos) {
    if (!bos) return (jref)j2me_new_array<jbyte>(0);
    auto* vec = (std::vector<uint8_t>*)j2me_get_field_jref(bos, "bos_data");
    if (!vec || vec->empty()) return (jref)j2me_new_array<jbyte>(0);
    jref arr = (jref)j2me_new_array<jbyte>((int)vec->size());
    memcpy((void*)arr, vec->data(), vec->size());
    return arr;
}
inline void java_io_ByteArrayOutputStream__close____V(jref) {}
inline void java_io_DataOutputStream___init____Ljava_io_OutputStream__V(jref dos, jref os) {
    if (dos) j2me_put_field_jref(dos, "os", os);
}
inline void java_io_DataOutputStream__write___I_V(jref dos, jint b) {
    jref os = dos ? j2me_get_field_jref(dos, "os") : nullptr;
    if (os) java_io_ByteArrayOutputStream__write___I_V(os, b & 0xFF);
}
inline void java_io_DataOutputStream__writeShort___I_V(jref dos, jint v) {
    java_io_DataOutputStream__write___I_V(dos, (v >> 8) & 0xFF);
    java_io_DataOutputStream__write___I_V(dos, v & 0xFF);
}
inline void java_io_DataOutputStream__writeChar___I_V(jref dos, jint v) {
    java_io_DataOutputStream__writeShort___I_V(dos, v);
}
inline void java_io_DataOutputStream__writeInt___I_V(jref dos, jint v) {
    java_io_DataOutputStream__write___I_V(dos, (v >> 24) & 0xFF);
    java_io_DataOutputStream__write___I_V(dos, (v >> 16) & 0xFF);
    java_io_DataOutputStream__write___I_V(dos, (v >> 8) & 0xFF);
    java_io_DataOutputStream__write___I_V(dos, v & 0xFF);
}
inline void java_io_DataOutputStream__writeLong___J_V(jref dos, jlong v) {
    java_io_DataOutputStream__writeInt___I_V(dos, (jint)((uint64_t)v >> 32));
    java_io_DataOutputStream__writeInt___I_V(dos, (jint)(v & 0xFFFFFFFFULL));
}
inline void java_io_DataOutputStream__writeBoolean___Z_V(jref dos, jint v) {
    java_io_DataOutputStream__write___I_V(dos, v ? 1 : 0);
}
inline void java_io_DataOutputStream__write____BII_V(jref dos, jref b, jint off, jint len) {
    jref os = dos ? j2me_get_field_jref(dos, "os") : nullptr;
    if (os) java_io_ByteArrayOutputStream__write____BII_V(os, b, off, len);
}
inline void java_io_DataOutputStream__write____B_V(jref dos, jref b) {
    jref os = dos ? j2me_get_field_jref(dos, "os") : nullptr;
    if (os) java_io_ByteArrayOutputStream__write____B_V(os, b);
}
inline void java_io_DataOutputStream__writeUTF___Ljava_lang_String__V(jref dos, jref s) {
    const char* str = j2me_get_string_utf8(s);
    int len = str ? (int)strlen(str) : 0;
    java_io_DataOutputStream__writeShort___I_V(dos, len);
    for (int i = 0; i < len; ++i) {
        java_io_DataOutputStream__write___I_V(dos, (uint8_t)str[i]);
    }
}
inline void java_io_DataOutputStream__flush____V(jref) {}
inline void java_io_DataOutputStream__close____V(jref) {}

// java/util/Vector
inline void java_util_Vector___init_____V(jref v) {
    if (v) j2me_put_field_jref(v, "vec_data", (jref)new std::vector<jref>());
}
inline void java_util_Vector__addElement___Ljava_lang_Object__V(jref v, jref o) {
    if (!v) return;
    auto* vec = (std::vector<jref>*)j2me_get_field_jref(v, "vec_data");
    if (!vec) { java_util_Vector___init_____V(v); vec = (std::vector<jref>*)j2me_get_field_jref(v, "vec_data"); }
    if (vec) vec->push_back(o);
}
inline jint java_util_Vector__size____I(jref v) {
    if (!v) return 0;
    auto* vec = (std::vector<jref>*)j2me_get_field_jref(v, "vec_data");
    return vec ? (jint)vec->size() : 0;
}
inline void java_util_Vector__copyInto____Ljava_lang_Object__V(jref v, jref arr) {
    if (!v || !arr) return;
    auto* vec = (std::vector<jref>*)j2me_get_field_jref(v, "vec_data");
    if (!vec) return;
    jref* target = (jref*)arr;
    for (size_t i = 0; i < vec->size(); i++) {
        target[i] = (*vec)[i];
    }
}

// Nokia FullCanvas & DirectGraphics & DeviceControl
inline void com_nokia_mid_ui_FullCanvas___init_____V(jref) {}
inline jint com_nokia_mid_ui_FullCanvas__getGameAction___I_I(jref self, jint k) {
    return javax_microedition_lcdui_Canvas__getGameAction___I_I(self, k);
}
inline jref com_nokia_mid_ui_DirectUtils__getDirectGraphics___Ljavax_microedition_lcdui_Graphics__Lcom_nokia_mid_ui_DirectGraphics_(jref g) { return g; }
inline void com_nokia_mid_ui_DirectGraphics__setARGBColor___I_V(jref dg, jint argb) { javax_microedition_lcdui_Graphics__setColor___I_V(dg, argb); }
inline void com_nokia_mid_ui_DeviceControl__setLights___II_V(jint, jint) {}

inline jref java_lang_Throwable__getMessage____Ljava_lang_String_(jref) { return j2me_alloc_string(""); }
#define java_io_IOException__getMessage____Ljava_lang_String_ java_lang_Throwable__getMessage____Ljava_lang_String_
#define java_lang_Exception__getMessage____Ljava_lang_String_ java_lang_Throwable__getMessage____Ljava_lang_String_
#define java_lang_StringIndexOutOfBoundsException__getMessage____Ljava_lang_String_ java_lang_Throwable__getMessage____Ljava_lang_String_
#define java_lang_Throwable__getMessage____Ljava_lang_String_ java_lang_Throwable__getMessage____Ljava_lang_String_

inline void javax_microedition_lcdui_Form___init____Ljava_lang_String__V(jref, jref) {}
inline jint javax_microedition_lcdui_Form__append___Ljava_lang_String__I(jref, jref) { return 0; }
inline jint javax_microedition_lcdui_Form__append___Ljavax_microedition_lcdui_Item__I(jref, jref) { return 0; }
inline jint javax_microedition_lcdui_Form__append___Ljavax_microedition_lcdui_Image__I(jref, jref) { return 0; }

inline void javax_microedition_lcdui_ImageItem___init____Ljava_lang_String_Ljavax_microedition_lcdui_Image_ILjava_lang_String__V(jref, jref, jref, jint, jref) {}
inline void javax_microedition_lcdui_ImageItem__setLayout___I_V(jref, jint) {}

inline void javax_microedition_lcdui_StringItem___init____Ljava_lang_String_Ljava_lang_String_I_V(jref, jref, jref, jint) {}
inline void javax_microedition_lcdui_StringItem__setFont___Ljavax_microedition_lcdui_Font__V(jref, jref) {}
inline void javax_microedition_lcdui_StringItem__setLayout___I_V(jref, jint) {}
inline jref javax_microedition_lcdui_StringItem__getText____Ljava_lang_String_(jref) { return j2me_alloc_string(""); }

#define c__addCommand___Ljavax_microedition_lcdui_Command__V javax_microedition_lcdui_Displayable__addCommand___Ljavax_microedition_lcdui_Command__V
#define c__setCommandListener___Ljavax_microedition_lcdui_CommandListener__V javax_microedition_lcdui_Displayable__setCommandListener___Ljavax_microedition_lcdui_CommandListener__V
#define c__removeCommand___Ljavax_microedition_lcdui_Command__V javax_microedition_lcdui_Displayable__removeCommand___Ljavax_microedition_lcdui_Command__V
#define c__append___Ljavax_microedition_lcdui_Item__I javax_microedition_lcdui_Form__append___Ljavax_microedition_lcdui_Item__I
#define c__append___Ljava_lang_String__I javax_microedition_lcdui_Form__append___Ljava_lang_String__I
#define c__append___Ljavax_microedition_lcdui_Image__I javax_microedition_lcdui_Form__append___Ljavax_microedition_lcdui_Image__I

// Canvas base forwarding stubs
inline void hopping_a__setFullScreenMode___Z_V(jref, jint) {}
inline jint hopping_a__getWidth____I(jref) { return g_screen_graphics.target_w > 0 ? g_screen_graphics.target_w : 240; }
inline jint hopping_a__getHeight____I(jref) { return g_screen_graphics.target_h > 0 ? g_screen_graphics.target_h : 320; }
inline void hopping_a__repaint____V(jref c) {
    javax_microedition_lcdui_Canvas__repaint____V(c);
}
inline void hopping_a__serviceRepaints____V(jref) {}
inline jint hopping_a__getGameAction___I_I(jref self, jint k) {
    return javax_microedition_lcdui_Canvas__getGameAction___I_I(self, k);
}

#define hopping_hopping__notifyDestroyed____V javax_microedition_midlet_MIDlet__notifyDestroyed____V
#define a__setFullScreenMode___Z_V hopping_a__setFullScreenMode___Z_V
#define a__repaint____V hopping_a__repaint____V
#define a__serviceRepaints____V hopping_a__serviceRepaints____V
#define a__getGameAction___I_I hopping_a__getGameAction___I_I
#define a__getHeight____I hopping_a__getHeight____I
#define a__getWidth____I hopping_a__getWidth____I
#define kart__notifyDestroyed____V javax_microedition_midlet_MIDlet__notifyDestroyed____V
#define kart__getAppProperty___Ljava_lang_String__Ljava_lang_String_ javax_microedition_midlet_MIDlet__getAppProperty___Ljava_lang_String__Ljava_lang_String_
#define tennis__notifyDestroyed____V javax_microedition_midlet_MIDlet__notifyDestroyed____V
#define tennis__getAppProperty___Ljava_lang_String__Ljava_lang_String_ javax_microedition_midlet_MIDlet__getAppProperty___Ljava_lang_String__Ljava_lang_String_
#define b__setFullScreenMode___Z_V hopping_a__setFullScreenMode___Z_V
#define b__repaint____V hopping_a__repaint____V
#define b__serviceRepaints____V hopping_a__serviceRepaints____V
#define b__getGameAction___I_I hopping_a__getGameAction___I_I
#define b__getHeight____I hopping_a__getHeight____I
#define b__getWidth____I hopping_a__getWidth____I
#define javax_microedition_media_Player__getControl___Ljava_lang_String__Ljavax_microedition_media_Control_ javax_microedition_media_Controllable__getControl___Ljava_lang_String__Ljavax_microedition_media_Control_

#define Shell__notifyDestroyed____V javax_microedition_midlet_MIDlet__notifyDestroyed____V
#define Shell__getAppProperty___Ljava_lang_String__Ljava_lang_String_ javax_microedition_midlet_MIDlet__getAppProperty___Ljava_lang_String__Ljava_lang_String_
#define f__removeCommand___Ljavax_microedition_lcdui_Command__V javax_microedition_lcdui_Displayable__removeCommand___Ljavax_microedition_lcdui_Command__V
#define f__addCommand___Ljavax_microedition_lcdui_Command__V javax_microedition_lcdui_Displayable__addCommand___Ljavax_microedition_lcdui_Command__V
#define f__setFullScreenMode___Z_V hopping_a__setFullScreenMode___Z_V
#define f__repaint____V hopping_a__repaint____V
#define f__serviceRepaints____V hopping_a__serviceRepaints____V
#define f__getGameAction___I_I hopping_a__getGameAction___I_I
#define f__getHeight____I hopping_a__getHeight____I
#define f__getWidth____I hopping_a__getWidth____I
extern void c__a___ILjavax_microedition_lcdui_Display__V(jint, jref);
#define f__a___ILjavax_microedition_lcdui_Display__V c__a___ILjavax_microedition_lcdui_Display__V
#define Shell__platformRequest___Ljava_lang_String__Z javax_microedition_midlet_MIDlet__platformRequest___Ljava_lang_String__Z
#define c__setFullScreenMode___Z_V hopping_a__setFullScreenMode___Z_V

inline jint hopping_a__getKeyCode___I_I(jref self, jint action) {
    return javax_microedition_lcdui_Canvas__getKeyCode___I_I(self, action);
}
#define f__getKeyCode___I_I hopping_a__getKeyCode___I_I
inline void c__keyPressed___I_V(jref, jint) {}
extern void c__a___Ljava_lang_String__V(jref);
#define f__a___Ljava_lang_String__V c__a___Ljava_lang_String__V

#define SOCD2_MainMidlet__notifyDestroyed____V javax_microedition_midlet_MIDlet__notifyDestroyed____V
#define SOCD2_MainMidlet__getAppProperty___Ljava_lang_String__Ljava_lang_String_ javax_microedition_midlet_MIDlet__getAppProperty___Ljava_lang_String__Ljava_lang_String_
#define SOCD2_a__setFullScreenMode___Z_V hopping_a__setFullScreenMode___Z_V
#define SOCD2_a__repaint____V hopping_a__repaint____V
#define SOCD2_a__serviceRepaints____V hopping_a__serviceRepaints____V
#define SOCD2_a__getGameAction___I_I hopping_a__getGameAction___I_I
#define SOCD2_a__getHeight____I hopping_a__getHeight____I
#define SOCD2_a__getWidth____I hopping_a__getWidth____I
#define e__setFullScreenMode___Z_V hopping_a__setFullScreenMode___Z_V
#define e__repaint____V hopping_a__repaint____V
#define e__serviceRepaints____V hopping_a__serviceRepaints____V
#define e__getGameAction___I_I hopping_a__getGameAction___I_I
#define e__getHeight____I hopping_a__getHeight____I
#define e__getWidth____I hopping_a__getWidth____I




#include "sjc_runtime_extensions.h"
