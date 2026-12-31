#pragma once
static Uint64 sjc_boot_ticks() { return sjc_presents * 60 / sjc_rate; }
// Boot prompts (language, "enable sound?") are answered automatically: English, sound on.
// Each prompt is recognised by an exact hash of a static part of the screen; the table comes
// from tools/boot_signatures.py. Setting skip_boot_menus=0 shows them as on the phone.
extern J2MEImage* g_canvas_buffer;
struct SjcBootMenu { const char* game; int x, y, w, h; uint64_t hash; std::vector<jint> keys; Uint64 settle_frames = 1; };
static const SjcBootMenu sjc_boot_menus[] = {
    {"olympic",52,53,142,40,0x52c44341a7127725ULL,{KEY_SOFT1},4},
{"advance",300,230,200,88,0x2ab53b8b91f3b71dULL,{KEY_SOFT1},4},
{"cricket",85,145,72,60,0x7ba7b34e294c2542ULL,{KEY_SOFT1},4},
{"olympic",52,53,142,40,0x469d7029a5334373ULL,{KEY_UP},14},
{"advance",326,230,200,88,0xf1789e7298e1e9edULL,{KEY_SOFT1},4},
// Native wide layouts reposition their prompt graphics.
    {"tennis",195,126,110,65,0x74be70a8307de7caULL,{KEY_FIRE},8},
    {"golf",70,22,140,96,0x4e6c3074848ee059ULL,{KEY_FIRE},8},
    {"golf",82,35,120,69,0xa7fecd90f3c80fc5ULL,{KEY_SOFT1},8},
    {"shadow",148,140,134,63,0xae0eb200fc4928a0ULL,{KEY_SOFT1},8},
    {"kart", 85, 117, 70, 33, 0x036fce3aab0b6e8aULL, {KEY_FIRE}},
    {"jump", 140, 278, 80, 18, 0xaad1ce853ecb2a56ULL, {KEY_LEFT,KEY_FIRE}, 30},
    {"jump2", 64, 122, 112, 16, 0x81ce0d2f6bc7549fULL, {KEY_FIRE}},
    {"jump2", 64, 122, 112, 16, 0xaa868d4d92e94b0eULL, {KEY_UP,KEY_FIRE}, 30},
    {"golf", 8, 100, 112, 14, 0x062e0fadca3ea606ULL, {KEY_SOFT1}},
    {"runners", 217, 155, 210, 22, 0x1094e4dd3b6a11c5ULL, {KEY_FIRE}},
    {"allstars", 277, 160, 290, 25, 0xd7710b7204733abdULL, {KEY_DOWN,KEY_FIRE}},
    {"allstars", 250, 160, 290, 25, 0xd7710b7204733abdULL, {KEY_DOWN,KEY_FIRE}},
    {"tennis", 75, 137, 90, 13, 0x48083f2353745c93ULL, {KEY_FIRE}},
    {"golf", 10, 30, 108, 18, 0xfc85e8b81940f00dULL, {KEY_FIRE}},
    {"shadow", 64, 177, 112, 12, 0xdabe266c9e6cd17cULL, {KEY_SOFT1}},
    {"unleashed", 176, 168, 288, 21, 0x7c75e4777c1a4231ULL, {KEY_FIRE}},
    // Backdrops (no keys): the plain blue behind the Jump prompts, hidden while they slide in.
    {"jump", 0, 0, 360, 24, 0x31b920fe78c49c65ULL, {}},
    {"jump2", 0, 0, 240, 24, 0x1f66d98b4da83ea5ULL, {}},
};

static std::vector<std::pair<Uint64, std::pair<jint, bool>>> sjc_boot_pending;
static Uint64 sjc_boot_hide_until = 0;
static bool sjc_boot_enabled() { static bool on = sjc_option("skip_boot_menus", "1") == "1"; return on; }

// Called with every finished game frame (sjc_upload). A frame showing a boot prompt is never
// presented: the previous frame stays on screen while the answer is sent.
static bool sjc_boot_frame(const uint32_t* px) {
#if defined(SJC_GAME_ID) && defined(SJC_HAS_PAINT_MUTEX)
    static int fired[sizeof(sjc_boot_menus) / sizeof(sjc_boot_menus[0])] = {};
    static Uint64 answered_at = 0, hidden_since = 0;
    static std::vector<uint32_t> snapshot;
    if (!sjc_boot_enabled() || !px) return false;
    for (size_t m = 0; m < sizeof(sjc_boot_menus) / sizeof(sjc_boot_menus[0]); ++m) {
        const auto& menu = sjc_boot_menus[m];
        if (std::strcmp(menu.game, SJC_GAME_ID) || fired[m] >= 10 || sjc_boot_ticks()>3600 || menu.x + menu.w > CANVAS_W || menu.y + menu.h > CANVAS_H) continue;
        uint64_t v = 14695981039346656037ULL;
        for (int j = menu.y; j < menu.y + menu.h; ++j)
            for (int i = menu.x; i < menu.x + menu.w; ++i) { v ^= px[j * CANVAS_W + i + (sjc_base_w==240?(CANVAS_W-240)/2:0)] & 0xffffff; v *= 1099511628211ULL; }
        if (v != menu.hash) continue;
        if(!strcmp(SJC_GAME_ID,"olympic")&&sjc_boot_ticks()<1800)return true;
        if (menu.keys.empty()) {   // backdrop: only during boot
            if (sjc_boot_ticks() > 3600 || (answered_at && sjc_boot_ticks() > answered_at + 300)) continue;
            if (!sjc_boot_hide_until) { snapshot.assign(px, px + CANVAS_W * CANVAS_H); hidden_since = sjc_boot_ticks(); }
            sjc_boot_hide_until = 1;
            return true;
        }
        // Answer once, then again only if the prompt is still up a second later.
        if (sjc_boot_pending.empty() && (!fired[m] || sjc_boot_ticks() > answered_at + 36)) {
            ++fired[m];
            answered_at = sjc_boot_ticks();
            Uint64 at = sjc_boot_ticks() + menu.settle_frames;
            for (jint key : menu.keys) {
             if(!strcmp(SJC_GAME_ID,"olympic") && key==KEY_UP){
                auto yellow=[&](int y){int n=0;for(int j=y-6;j<=y+6;j++)for(int x=74;x<104;x++){auto rgb=px[j*CANVAS_W+x+(CANVAS_W-240)/2];if(((rgb>>16)&255)>235&&((rgb>>8)&255)>208&&(rgb&255)<90)n++;}return n;};
                int up=yellow(107),down=yellow(133);
                if(std::getenv("SJC_AUDIO_LOG"))std::cerr<<"Sound arrows "<<up<<" "<<down<<std::endl;
                if(up>down)key=KEY_SOFT1;
                else if(up==down)continue;
             }
             sjc_boot_pending.push_back({at, {key, true}}); sjc_boot_pending.push_back({at + (!strcmp(SJC_GAME_ID,"olympic")?12:6), {key, false}}); at += 8; }
            std::cout << "[Collection] Boot prompt answered (" << SJC_GAME_ID << ") frame " << sjc_boot_ticks() << std::endl;
        }
        if (!sjc_boot_hide_until) { snapshot.assign(px, px + CANVAS_W * CANVAS_H); hidden_since = sjc_boot_ticks(); }
        sjc_boot_hide_until = 1;
        return true;
    }
    // Keep hiding while the screen still looks like the prompt (cursor moves, a follow-up
    // prompt on the same backdrop, the game's reaction delay); a new screen ends it.
    if (!sjc_boot_hide_until) return false;
    int same = 0, total = 0;
    for (int i = 0; i < CANVAS_W * CANVAS_H; i += 7, ++total) same += ((px[i] ^ snapshot[i]) & 0xffffff) == 0;
    if (same * 10 > total * 6 && sjc_boot_ticks() < hidden_since + 600) return true;
    sjc_boot_hide_until = 0;
    return false;
#else
    (void)px; return false;
#endif
}

static void sjc_boot_step() {
    for (size_t i = 0; i < sjc_boot_pending.size();)
        if (sjc_boot_pending[i].first <= sjc_boot_ticks()) { sjc_send_key(sjc_boot_pending[i].second.first, sjc_boot_pending[i].second.second); sjc_boot_pending.erase(sjc_boot_pending.begin() + i); }
        else ++i;
}
