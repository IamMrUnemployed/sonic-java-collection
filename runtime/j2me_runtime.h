#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <unordered_map>
#include <string>

// ── Java primitive typedefs ───────────────────────────────────────────────────
using jbyte   = int8_t;
using jshort  = int16_t;
using jint    = int32_t;
using jlong   = int64_t;
using jfloat  = float;
using jdouble = double;
using jchar   = uint16_t;
using jbool   = uint8_t;
using jref    = void*;

// ── Flat Object Layout ────────────────────────────────────────────────────────
struct J2MEObject {
    uint32_t magic = 0x4A324D45;
    const char* class_name = nullptr;
    static constexpr int NSLOTS = 512;
    union Slot { jint i; jlong l; jfloat f; jdouble d; jref r; };
    Slot slots[NSLOTS] = {};
    std::unordered_map<std::string, int> field_map;
};

// ── Lifecycle ─────────────────────────────────────────────────────────────────
bool j2me_runtime_init(int screen_w, int screen_h, int scale, const char* title);
void j2me_runtime_run();
void j2me_runtime_quit();

using MIDletStartFn = void(*)();
void j2me_register_midlet(MIDletStartFn start_fn, MIDletStartFn pause_fn,
                           MIDletStartFn destroy_fn);
void j2me_repaint_stub();

// ── Timing ────────────────────────────────────────────────────────────────────
jlong j2me_current_time_millis();
void  j2me_sleep(jlong ms);

// ── Key codes (MIDP 2.0) ──────────────────────────────────────────────────────
enum J2MEKey : jint {
    KEY_NUM0 = 48, KEY_NUM1 = 49, KEY_NUM2 = 50, KEY_NUM3 = 51,
    KEY_NUM4 = 52, KEY_NUM5 = 53, KEY_NUM6 = 54, KEY_NUM7 = 55,
    KEY_NUM8 = 56, KEY_NUM9 = 57, KEY_STAR = 42, KEY_POUND = 35,
    KEY_UP   = -1, KEY_DOWN = -2, KEY_LEFT = -3, KEY_RIGHT = -4,
    KEY_FIRE = -5, KEY_SOFT1 = -6, KEY_SOFT2 = -7,
};

// ── Allocator ─────────────────────────────────────────────────────────────────
void* j2me_alloc(size_t size);
void  j2me_free(void* ptr);

void j2me_array_oob(int idx, int len);
void j2me_null_deref();
void j2me_throw_stub(const char* exc_name, const char* msg);

// ── Array helpers ─────────────────────────────────────────────────────────────
struct J2MEArrayHeader {
    uint32_t magic;      // 0x41525259 ("ARRY")
    uint32_t elem_size;  // sizeof(T)
    int32_t  padding;    // 0
    int32_t  length;     // length
};

template<typename T>
inline T* j2me_new_array(int length) {
    if (length < 0) length = 0;
    size_t sz = sizeof(J2MEArrayHeader) + sizeof(T) * static_cast<size_t>(length);
    auto* buf = static_cast<uint8_t*>(j2me_alloc(sz));
    auto* hdr = reinterpret_cast<J2MEArrayHeader*>(buf);
    hdr->magic = 0x41525259;
    hdr->elem_size = static_cast<uint32_t>(sizeof(T));
    hdr->padding = 0;
    hdr->length = length;
    return reinterpret_cast<T*>(buf + sizeof(J2MEArrayHeader));
}

template<typename T>
inline int j2me_array_length(T* arr) {
    if (!arr) return 0;
    return *reinterpret_cast<const int*>(
        reinterpret_cast<const uint8_t*>(arr) - sizeof(int));
}

template<typename T>
struct J2MEDummy {
    static inline T val{};
};

template<typename T>
inline T& j2me_array_get(T* arr, int idx) {
    if (!arr) {
        return J2MEDummy<T>::val;
    }
    int len = j2me_array_length(arr);
    if (idx < 0 || idx >= len) {
        return J2MEDummy<T>::val;
    }
    return arr[idx];
}

// ── Key state / Gamepad helpers ───────────────────────────────────────────────
unsigned int j2me_get_key_states();
void j2me_dispatch_key_pressed(jint key);
void j2me_dispatch_key_released(jint key);
