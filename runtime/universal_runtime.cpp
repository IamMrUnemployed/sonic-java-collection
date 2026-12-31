// Shared phone runtime: memory, timing, strings, resources, save data and drawing.
// Pixel rules (rounding, clip, wide-screen backdrop stretch) are what the ports were tuned against.
#include "j2me_stubs.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ASSERT(x) ((void)0)
#include "stb_image.h"

using J2METhreadRunner = void(*)(jref);
jref j2me_new_object(const char* class_name); // generated with each game

J2MECanvasPainter g_canvas_painter = nullptr;
J2METimerTaskRunner g_timer_task_runner = nullptr;
J2METhreadRunner g_thread_runner = nullptr;
jref g_current_displayable = nullptr;
J2MEImage* g_canvas_buffer = nullptr;
std::recursive_mutex g_paint_mutex;
J2MEGraphics g_screen_graphics;
static std::unordered_map<std::string, J2MERecordStore*> g_open_record_stores;

static const uint8_t FONT8x8[96][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x18,0x3c,0x3c,0x18,0x18,0x00,0x18,0x00}, // '!'
    {0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00}, // '"'
    {0x6c,0x6c,0xfe,0x6c,0xfe,0x6c,0x6c,0x00}, // '#'
    {0x18,0x3e,0x60,0x3c,0x06,0x7c,0x18,0x00}, // '$'
    {0x00,0x66,0xa6,0xd8,0x1b,0x65,0x66,0x00}, // '%'
    {0x30,0x48,0x30,0x6e,0xd9,0xce,0x79,0x00}, // '&'
    {0x18,0x18,0x10,0x00,0x00,0x00,0x00,0x00}, // "'"
    {0x0c,0x18,0x30,0x30,0x30,0x18,0x0c,0x00}, // '('
    {0x30,0x18,0x0c,0x0c,0x0c,0x18,0x30,0x00}, // ')'
    {0x00,0x66,0x3c,0xff,0x3c,0x66,0x00,0x00}, // '*'
    {0x00,0x18,0x18,0x7e,0x18,0x18,0x00,0x00}, // '+'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, // ','
    {0x00,0x00,0x00,0x7e,0x00,0x00,0x00,0x00}, // '-'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, // '.'
    {0x06,0x0c,0x18,0x30,0x60,0xc0,0x80,0x00}, // '/'
    {0x3c,0x66,0x6e,0x76,0x66,0x66,0x3c,0x00}, // '0'
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7e,0x00}, // '1'
    {0x3c,0x66,0x06,0x0c,0x18,0x30,0x7e,0x00}, // '2'
    {0x3c,0x66,0x06,0x1c,0x06,0x66,0x3c,0x00}, // '3'
    {0x06,0x0e,0x1e,0x36,0x66,0x7f,0x06,0x00}, // '4'
    {0x7e,0x60,0x7c,0x06,0x06,0x66,0x3c,0x00}, // '5'
    {0x1c,0x30,0x60,0x7c,0x66,0x66,0x3c,0x00}, // '6'
    {0x7e,0x66,0x06,0x0c,0x18,0x18,0x18,0x00}, // '7'
    {0x3c,0x66,0x66,0x3c,0x66,0x66,0x3c,0x00}, // '8'
    {0x3c,0x66,0x66,0x3e,0x06,0x0c,0x38,0x00}, // '9'
    {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}, // ':'
    {0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00}, // ';'
    {0x06,0x0c,0x18,0x30,0x18,0x0c,0x06,0x00}, // '<'
    {0x00,0x00,0x7e,0x00,0x7e,0x00,0x00,0x00}, // '='
    {0x60,0x30,0x18,0x0c,0x18,0x30,0x60,0x00}, // '>'
    {0x3c,0x66,0x0c,0x18,0x18,0x00,0x18,0x00}, // '?'
    {0x3c,0x42,0x99,0xbd,0xa5,0x42,0x3c,0x00}, // '@'
    {0x18,0x3c,0x66,0x66,0x7e,0x66,0x66,0x00}, // 'A'
    {0x7c,0x66,0x66,0x7c,0x66,0x66,0x7c,0x00}, // 'B'
    {0x3c,0x66,0x60,0x60,0x60,0x66,0x3c,0x00}, // 'C'
    {0x78,0x6c,0x66,0x66,0x66,0x6c,0x78,0x00}, // 'D'
    {0x7e,0x60,0x60,0x7c,0x60,0x60,0x7e,0x00}, // 'E'
    {0x7e,0x60,0x60,0x7c,0x60,0x60,0x60,0x00}, // 'F'
    {0x3c,0x66,0x60,0x6e,0x66,0x66,0x3a,0x00}, // 'G'
    {0x66,0x66,0x66,0x7e,0x66,0x66,0x66,0x00}, // 'H'
    {0x3c,0x18,0x18,0x18,0x18,0x18,0x3c,0x00}, // 'I'
    {0x1e,0x0c,0x0c,0x0c,0x0c,0x6c,0x38,0x00}, // 'J'
    {0x66,0x6c,0x78,0x70,0x78,0x6c,0x66,0x00}, // 'K'
    {0x60,0x60,0x60,0x60,0x60,0x60,0x7e,0x00}, // 'L'
    {0x63,0x77,0x7f,0x6b,0x63,0x63,0x63,0x00}, // 'M'
    {0x66,0x76,0x7e,0x7e,0x6e,0x66,0x66,0x00}, // 'N'
    {0x3c,0x66,0x66,0x66,0x66,0x66,0x3c,0x00}, // 'O'
    {0x7c,0x66,0x66,0x7c,0x60,0x60,0x60,0x00}, // 'P'
    {0x3c,0x66,0x66,0x66,0x6a,0x6c,0x36,0x00}, // 'Q'
    {0x7c,0x66,0x66,0x7c,0x6c,0x66,0x66,0x00}, // 'R'
    {0x3c,0x66,0x60,0x3c,0x06,0x66,0x3c,0x00}, // 'S'
    {0x7e,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, // 'T'
    {0x66,0x66,0x66,0x66,0x66,0x66,0x3c,0x00}, // 'U'
    {0x66,0x66,0x66,0x66,0x66,0x3c,0x18,0x00}, // 'V'
    {0x63,0x63,0x63,0x6b,0x7f,0x77,0x63,0x00}, // 'W'
    {0x66,0x66,0x3c,0x18,0x3c,0x66,0x66,0x00}, // 'X'
    {0x66,0x66,0x66,0x3c,0x18,0x18,0x18,0x00}, // 'Y'
    {0x7e,0x06,0x0c,0x18,0x30,0x60,0x7e,0x00}, // 'Z'
    {0x3c,0x30,0x30,0x30,0x30,0x30,0x3c,0x00}, // '['
    {0xc0,0x60,0x30,0x18,0x0c,0x06,0x02,0x00}, // 'backslash backslash '
    {0x3c,0x0c,0x0c,0x0c,0x0c,0x0c,0x3c,0x00}, // ']'
    {0x10,0x38,0x6c,0xc6,0x00,0x00,0x00,0x00}, // '^'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xff}, // '_'
    {0x30,0x18,0x0c,0x00,0x00,0x00,0x00,0x00}, // '`'
    {0x00,0x00,0x3c,0x06,0x3e,0x66,0x3b,0x00}, // 'a'
    {0x60,0x60,0x7c,0x66,0x66,0x66,0x7c,0x00}, // 'b'
    {0x00,0x00,0x3c,0x66,0x60,0x66,0x3c,0x00}, // 'c'
    {0x06,0x06,0x3e,0x66,0x66,0x66,0x3e,0x00}, // 'd'
    {0x00,0x00,0x3c,0x66,0x7e,0x60,0x3c,0x00}, // 'e'
    {0x1c,0x30,0x30,0x7c,0x30,0x30,0x30,0x00}, // 'f'
    {0x00,0x00,0x3b,0x66,0x66,0x3e,0x06,0x3c}, // 'g'
    {0x60,0x60,0x7c,0x66,0x66,0x66,0x66,0x00}, // 'h'
    {0x18,0x00,0x38,0x18,0x18,0x18,0x3c,0x00}, // 'i'
    {0x06,0x00,0x0e,0x06,0x06,0x66,0x3c,0x00}, // 'j'
    {0x60,0x60,0x66,0x6c,0x78,0x6c,0x66,0x00}, // 'k'
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3c,0x00}, // 'l'
    {0x00,0x00,0x66,0x7f,0x7f,0x6b,0x63,0x00}, // 'm'
    {0x00,0x00,0x7c,0x66,0x66,0x66,0x66,0x00}, // 'n'
    {0x00,0x00,0x3c,0x66,0x66,0x66,0x3c,0x00}, // 'o'
    {0x00,0x00,0x7c,0x66,0x66,0x7c,0x60,0x60}, // 'p'
    {0x00,0x00,0x3e,0x66,0x66,0x3e,0x06,0x06}, // 'q'
    {0x00,0x00,0x7c,0x66,0x60,0x60,0x60,0x00}, // 'r'
    {0x00,0x00,0x3e,0x60,0x3c,0x06,0x7c,0x00}, // 's'
    {0x18,0x18,0x7e,0x18,0x18,0x18,0x0c,0x00}, // 't'
    {0x00,0x00,0x66,0x66,0x66,0x66,0x3b,0x00}, // 'u'
    {0x00,0x00,0x66,0x66,0x66,0x3c,0x18,0x00}, // 'v'
    {0x00,0x00,0x63,0x6b,0x7f,0x3e,0x36,0x00}, // 'w'
    {0x00,0x00,0x66,0x3c,0x18,0x3c,0x66,0x00}, // 'x'
    {0x00,0x00,0x66,0x66,0x66,0x3e,0x06,0x3c}, // 'y'
    {0x00,0x00,0x7e,0x0c,0x18,0x30,0x7e,0x00}, // 'z'
    {0x0e,0x18,0x18,0x70,0x18,0x18,0x0e,0x00}, // '{'
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, // '|'
    {0x70,0x18,0x18,0x0e,0x18,0x18,0x70,0x00}, // '}'
    {0x76,0xdc,0x00,0x00,0x00,0x00,0x00,0x00}, // '~'
    {0x00,0x70,0xd8,0xda,0x70,0x00,0x00,0x00}, // 'backslash x7f'
};
// U+00A1..U+00FF folded to ASCII.
static const char LATIN1[] = "!?""??""??""??""??""??""??""??""??""??""??""??""??""??""??""?AAAAAA?CEEEEIIII?NOOOOO?""?UUUUY?saaaaaa?ceeeeiiii?nooooo?""?uuuuy?y";

// Memory, timing, errors ------------------------------------------------------
void* j2me_alloc(size_t size) { return calloc(1, size ? size : 1); }
void j2me_free(void* ptr) { free(ptr); }
void j2me_array_oob(int, int) {}
void j2me_null_deref() {}
void j2me_throw_stub(const char* name, const char* msg) {
    std::cerr << "[J2ME Exception] " << (name ? name : "Exception") << ": " << (msg ? msg : "") << std::endl;
}
jlong j2me_current_time_millis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void j2me_sleep(jlong ms) {
    if (ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// Strings ---------------------------------------------------------------------
jref j2me_alloc_string_utf8(const char* s, size_t len) {
    jref obj = j2me_new_object("java/lang/String");
    char* copy = (char*)malloc(len + 1);
    memcpy(copy, s, len);
    copy[len] = 0;
    j2me_put_field_jref(obj, "str_ptr", copy);
    return obj;
}
jref j2me_alloc_string(const std::string& str) { return j2me_alloc_string_utf8(str.data(), str.size()); }

const char* j2me_get_string_utf8(jref r) {
    if (!r) return "";
    auto* obj = (J2MEObject*)r;
    if (obj->magic != 0x4A324D45 || !obj->class_name) return (const char*)r; // already a C string
    const bool is_string = !strcmp(obj->class_name, "java/lang/String");
    if (!is_string && strcmp(obj->class_name, "java/lang/StringBuffer")) return (const char*)r;
    auto it = obj->field_map.find(is_string ? "str_ptr" : "sb_data");
    if (it == obj->field_map.end()) return (const char*)r;
    jref value = obj->slots[it->second].r;
    if (!value) return "";
    return is_string ? (const char*)value : ((std::string*)value)->c_str();
}

// Resources -------------------------------------------------------------------
jref j2me_load_resource_stream(const char* name) {
    if (!name || !*name) return nullptr;
    const std::string clean = name[0] == '/' ? name + 1 : name;
    std::cout << "[Resource] Loading: " << name << " -> " << std::flush;
    for (const std::string& path : {"mods/" + clean, "res/" + clean, "extracted_assets/" + clean,
                                    clean, "sonic_unleashed_java/" + clean}) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f.is_open()) continue;
        const size_t size = (size_t)f.tellg();
        f.seekg(0);
        auto* s = new J2MEStream();
        s->buf.resize(size + 64); // zero padding: some decoders read slightly past the end
        f.read((char*)s->buf.data(), size);
        s->data = s->buf.data();
        s->size = size;
        jref obj = j2me_new_object("java/io/InputStream");
        if (obj) ((J2MEObject*)obj)->slots[0].r = s;
        j2me_put_field_jref(obj, "stream_ptr", s);
        std::cout << "OK (" << path << ", " << size << " bytes)" << std::endl;
        return obj;
    }
    std::cout << "FAILED (Not found)" << std::endl;
    return nullptr;
}

jref j2me_image_create_from_png(const uint8_t* data, int len) {
    if (!data || len <= 0) return nullptr;
    int w = 0, h = 0, channels = 0;
    unsigned char* rgba = stbi_load_from_memory(data, len, &w, &h, &channels, 4);
    if (!rgba) return nullptr;
    auto* img = new J2MEImage(w, h);
    for (int i = 0; i < w * h; ++i) {
        const unsigned char* p = rgba + i * 4;
        img->pixels[i] = (uint32_t)p[3] << 24 | p[0] << 16 | p[1] << 8 | p[2];
    }
    stbi_image_free(rgba);
    return (jref)img;
}

// Drawing ---------------------------------------------------------------------
static J2MEGraphics* gfx(jref g) { return g ? (J2MEGraphics*)g : &g_screen_graphics; }

static uint32_t blend(uint32_t dst, uint32_t src, uint32_t a) {
    const uint32_t inv = 255 - a;
    const uint32_t r = ((src >> 16 & 255) * a + (dst >> 16 & 255) * inv) / 255;
    const uint32_t g = ((src >> 8 & 255) * a + (dst >> 8 & 255) * inv) / 255;
    const uint32_t b = ((src & 255) * a + (dst & 255) * inv) / 255;
    return 0xFF000000 | r << 16 | g << 8 | b;
}
static bool in_clip_x(const J2MEGraphics* c, int x) { return x >= c->clip_x && x < c->clip_x + c->clip_w; }
static bool in_clip_y(const J2MEGraphics* c, int y) { return y >= c->clip_y && y < c->clip_y + c->clip_h; }
// Full-width phone backdrops (x=0, w>=600) cover the whole wide canvas.
static int wide(const J2MEGraphics* c, int x, int w) {
    return x == 0 && w >= 600 && c->target_w > 640 ? c->target_w : w;
}

jref j2me_gfx_get() { return &g_screen_graphics; }
void j2me_gfx_set_color(jref g, jint rgb) { gfx(g)->color = (uint32_t)rgb; }

void j2me_gfx_set_clip(jref g, jint x, jint y, jint w, jint h) {
    auto* c = gfx(g);
    w = std::max(0, wide(c, x, w));
    h = std::max(0, h);
    x += c->trans_x;
    y += c->trans_y;
    c->clip_x = std::max(0, x);
    c->clip_y = std::max(0, y);
    c->clip_w = std::max(0, std::min(x + w, c->target_w) - c->clip_x);
    c->clip_h = std::max(0, std::min(y + h, c->target_h) - c->clip_y);
}

void j2me_gfx_fill_rect(jref g, jint x, jint y, jint w, jint h) {
    auto* c = gfx(g);
    if (!c->target || w <= 0 || h <= 0) return;
    w = wide(c, x, w);
    x += c->trans_x;
    y += c->trans_y;
    const int x0 = std::max(x, c->clip_x), x1 = std::min(x + w, c->clip_x + c->clip_w);
    const int y0 = std::max(y, c->clip_y), y1 = std::min(y + h, c->clip_y + c->clip_h);
    const uint32_t a = c->color >> 24;
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = c->target + (ptrdiff_t)py * c->target_w;
        for (int px = x0; px < x1; ++px)
            row[px] = a == 0 || a == 255 ? c->color | 0xFF000000 : blend(row[px], c->color, a);
    }
}

void j2me_gfx_draw_rect(jref g, jint x, jint y, jint w, jint h) {
    if (w <= 0 || h <= 0) return;
    j2me_gfx_fill_rect(g, x, y, w, 1);
    j2me_gfx_fill_rect(g, x, y + h - 1, w, 1);
    j2me_gfx_fill_rect(g, x, y, 1, h);
    j2me_gfx_fill_rect(g, x + w - 1, y, 1, h);
}
void j2me_gfx_draw_round_rect(jref g, jint x, jint y, jint w, jint h, jint, jint) { j2me_gfx_draw_rect(g, x, y, w, h); }
void j2me_gfx_draw_arc(jref g, jint x, jint y, jint w, jint h, jint, jint) { j2me_gfx_draw_rect(g, x, y, w, h); }
void j2me_gfx_fill_arc(jref g, jint x, jint y, jint w, jint h, jint, jint) { j2me_gfx_fill_rect(g, x, y, w, h); }

void j2me_gfx_draw_line(jref g, jint x1, jint y1, jint x2, jint y2) {
    auto* c = gfx(g);
    if (!c->target) return;
    const int dx = abs(x2 - x1), dy = abs(y2 - y1);
    const int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1;
    x1 += c->trans_x; x2 += c->trans_x;
    y1 += c->trans_y; y2 += c->trans_y;
    for (int err = dx - dy;;) {
        if (in_clip_x(c, x1) && in_clip_y(c, y1))
            c->target[y1 * c->target_w + x1] = c->color | 0xFF000000;
        if (x1 == x2 && y1 == y2) break;
        const int e2 = 2 * err;
        if (e2 >= -dy) { err -= dy; x1 += sx; }
        if (e2 <= dx) { err += dx; y1 += sy; }
    }
}

void j2me_gfx_fill_triangle(jref g, jint x1, jint y1, jint x2, jint y2, jint x3, jint y3) {
    auto* c = gfx(g);
    if (!c->target) return;
    x1 += c->trans_x; x2 += c->trans_x; x3 += c->trans_x;
    y1 += c->trans_y; y2 += c->trans_y; y3 += c->trans_y;
    const int left = std::max(std::min({x1, x2, x3}), c->clip_x);
    const int right = std::min(std::max({x1, x2, x3}), c->clip_x + c->clip_w - 1);
    const int top = std::max(std::min({y1, y2, y3}), c->clip_y);
    const int bottom = std::min(std::max({y1, y2, y3}), c->clip_y + c->clip_h - 1);
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x) {
            const int a = (x - x1) * (y2 - y1) - (y - y1) * (x2 - x1);
            const int b = (x - x2) * (y3 - y2) - (y - y2) * (x3 - x2);
            const int d = (x - x3) * (y1 - y3) - (y - y3) * (x1 - x3);
            if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0))
                c->target[y * c->target_w + x] = c->color | 0xFF000000;
        }
}

void j2me_gfx_draw_region(jref g, jref src, jint x_src, jint y_src, jint w, jint h,
                          jint transform, jint x, jint y, jint anchor) {
    auto* c = gfx(g);
    auto* img = (J2MEImage*)src;
    if (!img || !c->target || !img->pixels || w <= 0 || h <= 0) return;
    const int dw = transform & 1 ? h : w, dh = transform & 1 ? w : h; // odd transforms are quarter turns
    x += c->trans_x;
    y += c->trans_y;
    if (anchor & 8) x -= dw; else if (anchor & 1) x -= dw / 2;
    if (anchor & 32) y -= dh; else if (anchor & 2) y -= dh / 2;
    for (int j = 0; j < dh; ++j) {
        if (!in_clip_y(c, y + j)) continue;
        for (int i = 0; i < dw; ++i) {
            if (!in_clip_x(c, x + i)) continue;
            int u = i, v = j;
            switch (transform) {
                case 1: u = j;         v = w - 1 - i; break;
                case 2: u = w - 1 - i; v = h - 1 - j; break;
                case 3: u = h - 1 - j; v = i;         break;
                case 4: u = w - 1 - i; v = j;         break;
                case 5: u = j;         v = i;         break;
                case 6: u = i;         v = h - 1 - j; break;
                case 7: u = h - 1 - j; v = w - 1 - i; break;
            }
            u += x_src;
            v += y_src;
            if (u < 0 || u >= img->width || v < 0 || v >= img->height) continue;
            const uint32_t p = img->pixels[v * img->width + u], a = p >> 24;
            uint32_t& d = c->target[(y + j) * c->target_w + x + i];
            if (a == 255) d = p;
            else if (a) d = blend(d, p, a);
        }
    }
}
void j2me_gfx_draw_image(jref g, jref img, jint x, jint y, jint anchor) {
    if (img) j2me_gfx_draw_region(g, img, 0, 0, ((J2MEImage*)img)->width, ((J2MEImage*)img)->height, 0, x, y, anchor);
}

void j2me_gfx_draw_rgb(jref g, jref rgb, jint offset, jint scan, jint x, jint y, jint w, jint h, jint alpha) {
    auto* c = gfx(g);
    if (!rgb || !c->target || w <= 0 || h <= 0) return;
    x += c->trans_x;
    y += c->trans_y;
    for (int j = 0; j < h; ++j) {
        if (!in_clip_y(c, y + j)) continue;
        const uint32_t* row = (const uint32_t*)rgb + offset + (ptrdiff_t)(j * scan);
        for (int i = 0; i < w; ++i) {
            if (!in_clip_x(c, x + i)) continue;
            const uint32_t p = row[i], a = p >> 24;
            uint32_t& d = c->target[(y + j) * c->target_w + x + i];
            if (!alpha) d = p | 0xFF000000;
            else if (a == 255) d = p;
            else if (a) d = blend(d, p, a);
        }
    }
}

void j2me_gfx_draw_string(jref g, jref str, jint x, jint y, jint anchor) {
    if (!str) return;
    const uint8_t* s = (const uint8_t*)j2me_get_string_utf8(str);
    auto* c = gfx(g);
    if (!s || !*s || !c->target) return;
    std::string text;
    while (*s) {
        unsigned cp = *s;
        if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
            cp = (s[0] & 31) << 6 | (s[1] & 63);
            s += 2;
        } else if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
            cp = (s[0] & 15) << 12 | (s[1] & 63) << 6 | (s[2] & 63);
            s += 3;
        } else ++s;
        text += cp >= 32 && cp < 128 ? (char)cp : cp >= 0xA1 && cp <= 0xFF ? LATIN1[cp - 0xA1] : '?';
    }
    const int w = (int)text.size() * 8;
    x += c->trans_x;
    y += c->trans_y;
    if (anchor & 8) x -= w; else if (anchor & 1) x -= w / 2;
    if (anchor & 32) y -= 8; else if (anchor & 2) y -= 4;
    for (char ch : text) {
        for (int j = 0; j < 8; ++j) {
            if (!in_clip_y(c, y + j)) continue;
            for (int i = 0; i < 8; ++i)
                if ((FONT8x8[ch - 32][j] & (0x80 >> i)) && in_clip_x(c, x + i))
                    c->target[(y + j) * c->target_w + x + i] = c->color | 0xFF000000;
        }
        x += 8;
    }
}

// Save data -------------------------------------------------------------------
static std::string rms_path(const std::string& name) {
    std::filesystem::create_directories("save");
    return "save/" + name + ".rms";
}
jref j2me_rms_open(const char* name, bool create) {
    if (!name || !*name) return nullptr;
    auto it = g_open_record_stores.find(name);
    if (it != g_open_record_stores.end()) return it->second;
    std::ifstream f(rms_path(name), std::ios::binary);
    if (!f.is_open() && !create) return nullptr;
    auto* s = new J2MERecordStore{name, {}};
    if (f.is_open()) {
        uint32_t count = 0;
        f.read((char*)&count, sizeof(count));
        s->records.resize(count);
        for (auto& rec : s->records) {
            uint32_t len = 0;
            f.read((char*)&len, sizeof(len));
            rec.resize(len);
            if (len) f.read((char*)rec.data(), len);
        }
    }
    g_open_record_stores[name] = s;
    return s;
}
void j2me_rms_close(jref rs) {
    if (!rs) return;
    auto* s = (J2MERecordStore*)rs;
    std::ofstream f(rms_path(s->name), std::ios::binary);
    if (f.is_open()) {
        uint32_t count = (uint32_t)s->records.size();
        f.write((const char*)&count, sizeof(count));
        for (const auto& rec : s->records) {
            uint32_t len = (uint32_t)rec.size();
            f.write((const char*)&len, sizeof(len));
            if (len) f.write((const char*)rec.data(), len);
        }
    }
    g_open_record_stores.erase(s->name);
    delete s;
}
jint j2me_rms_add_record(jref rs, const uint8_t* data, int off, int len) {
    if (!rs || len < 0) return -1;
    auto& records = ((J2MERecordStore*)rs)->records;
    std::vector<uint8_t> rec(len);
    if (data && len) memcpy(rec.data(), data + off, len);
    records.push_back(std::move(rec));
    return (jint)records.size();
}
void j2me_rms_set_record(jref rs, jint id, const uint8_t* data, int off, int len) {
    if (!rs || id <= 0 || len < 0) return;
    auto& records = ((J2MERecordStore*)rs)->records;
    if ((size_t)id > records.size()) return;
    records[id - 1].resize(len);
    if (data && len) memcpy(records[id - 1].data(), data + off, len);
}
jint j2me_rms_get_record(jref rs, jint id, uint8_t* buf, int off) {
    if (!rs || id <= 0 || !buf) return -1;
    const auto& records = ((J2MERecordStore*)rs)->records;
    if ((size_t)id > records.size()) return -1;
    const auto& rec = records[id - 1];
    if (!rec.empty()) memcpy(buf + off, rec.data(), rec.size());
    return (jint)rec.size();
}
jint j2me_rms_get_num_records(jref rs) {
    return rs ? (jint)((J2MERecordStore*)rs)->records.size() : 0;
}

// Threads ---------------------------------------------------------------------
void java_lang_Thread__start____V(jref self) {
    jref runnable = j2me_get_field_jref(self, "runnable");
    if (!runnable || !g_thread_runner) return;
    std::thread([runnable] {
        std::cout << "[Engine] Started background game loop thread" << std::endl;
        g_thread_runner(runnable);
    }).detach();
}
