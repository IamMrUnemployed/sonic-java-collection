#pragma once
// Image draws pass through here (linker --wrap). SJC_DRAWLOG=<n> logs every draw of each n-th
// game frame. The listed touch controls are omitted at their original draw positions.
struct SjcHiddenSprite { const char* game; int img_w, img_h, sx, sy, sw, sh; uint32_t screens = 0; const char* key = nullptr; };
// Sprite dimensions and screen states identify the original touch buttons.
static const SjcHiddenSprite sjc_hidden[] = {
    // Sonic & SEGA All-Stars Racing (touch edition): steering arrows, boost button.
    {"allstars", 91, 51, 0, 0, 91, 51, 0, "steer"},
    {"allstars", 49, 98, 0, 0, 49, 98, 0, "up"},
    {"allstars", 55, 51, 0, 0, 55, 51, 0, "pause"},
    {"runners", 48, 48, 0, 0, 48, 48, 1u << 10, "top"},
    // Sonic Unleashed (Nokia E6 touch edition), in a level only: d-pad pieces, action buttons,
    // boost, attack and pause icons.
    {"unleashed", 56, 56, 0, 0, 56, 56, 1u << 1, "unleashed_dpad"},
    {"unleashed", 61, 57, 0, 0, 61, 57, 1u << 1, "unleashed_dpad"},
    {"unleashed", 61, 61, 0, 0, 61, 61, 1u << 1, "unleashed_dpad"},
    {"unleashed", 77, 61, 0, 0, 77, 61, 1u << 1, "unleashed_dpad"},
    {"unleashed", 86, 61, 0, 0, 86, 61, 1u << 1, "unleashed_dpad"},
    {"unleashed", 55, 57, 0, 0, 55, 57, 1u << 1, "unleashed_dpad"},
    {"unleashed", 95, 95, 0, 0, 95, 95, 1u << 1, "unleashed_button"},
    {"unleashed", 65, 49, 0, 0, 65, 49, 1u << 1, "unleashed_button"},
    {"unleashed", 59, 70, 0, 0, 59, 70, 1u << 1, "unleashed_button"},
    {"unleashed", 54, 54, 0, 0, 54, 54, 1u << 1, "pause"},
};
// Screen state of the running game (Unleashed: 1 inside a level; Runners: its b.b state).
static int (*sjc_screen_state)() = nullptr;
static std::atomic<Uint64> sjc_hidden_paint{~0ull >> 1};   // paint count when one was last drawn

// True while the game is drawing its touch controls (All-Stars: during a race).
static bool sjc_touch_controls_visible() { return sjc_paints - sjc_hidden_paint.load() < 8; }

static bool sjc_draw_hidden(jref g, jref img, int sx, int sy, int sw, int sh, int x, int y, int anchor) {
#ifdef SJC_GAME_ID
    if (!img) return false;
    auto* im = (J2MEImage*)img;
    const int screen = sjc_screen_state ? sjc_screen_state() : 0;
    // The night attack hand is a separate layer over the same circular
    // touch pad. Match it by the pad just drawn, never by sprite size alone.
    if(screen==1 && !std::strcmp(SJC_GAME_ID,"unleashed")) {
        static thread_local int padX=0,padY=0;
        static thread_local Uint64 padFrame=~0ull;
        auto ctx=g?(J2MEGraphics*)g:&g_screen_graphics;
        if(ctx->target==g_screen_graphics.target) {
            int left=x+ctx->trans_x-((anchor&8)?sw:(anchor&1)?sw/2:0);
            int top=y+ctx->trans_y-((anchor&32)?sh:(anchor&2)?sh/2:0);
            if(sw==95 && sh==95 && left>=340 && top>=220) {
                padX=left+47;padY=top+47;padFrame=sjc_paints.load();return true;
            }
            if(padFrame==sjc_paints.load() && sw>=18 && sw<=96 && sh>=18 && sh<=96 &&
               std::abs(left+sw/2-padX)<=18 && std::abs(top+sh/2-padY)<=18) return true;
        }
    }
    for (const auto& h : sjc_hidden)
        if (!std::strcmp(h.game, SJC_GAME_ID) && (!h.screens || (screen >= 0 && screen < 32 && (h.screens >> screen & 1))) && h.img_w == im->width && h.img_h == im->height
            && h.sx == sx && h.sy == sy && h.sw == sw && h.sh == sh) {
            auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
            bool racing_backbuffer = !std::strcmp(SJC_GAME_ID,"allstars") &&
                ctx->target_w == CANVAS_W && ctx->target_h == CANVAS_H;
            if (ctx->target != g_screen_graphics.target && !racing_backbuffer) return false;
            x += ctx->trans_x;
            y += ctx->trans_y;
            if (anchor & 8) x -= sw; else if (anchor & 1) x -= sw / 2;
            if (anchor & 32) y -= sh; else if (anchor & 2) y -= sh / 2;
            int cx = x + sw / 2, cy = y + sh / 2;
            if (!std::strcmp(h.key, "top") && (cx < 575 || cy > 55)) return false;
            if (!std::strcmp(h.key, "unleashed_dpad") && (cx < 5 || cx > 190 || cy < 280 || cy > 470)) return false;
            if (!std::strcmp(h.key, "unleashed_button") && (cx < 410 || cy < 240 || cy > 470)) return false;
            // All-Stars also uses the presence of these touch sprites to select its race bindings.
            sjc_hidden_paint = sjc_paints.load();
            return true;
        }
#endif
    return false;
}

static void sjc_draw_log(const char* kind, jref img, int sx, int sy, int sw, int sh, int dx, int dy, int t) {
    static const int every = std::getenv("SJC_DRAWLOG") ? std::atoi(std::getenv("SJC_DRAWLOG")) : 0;
    if (!every || !img || sjc_paints % every) return;
    auto* im = (J2MEImage*)img;
    std::fprintf(stderr, "[Draw] %llu %s img=%dx%d src=%d,%d,%d,%d dst=%d,%d t=%d\n", (unsigned long long)(uint64_t)sjc_paints,
        kind, im->width, im->height, sx, sy, sw, sh, dx, dy, t);
}


// drawRegion with the MIDP transform constants (javax.microedition.lcdui.game.Sprite):
// 0 NONE, 1 MIRROR_ROT180 (vertical flip), 2 MIRROR, 3 ROT180, 4 MIRROR_ROT270 (transpose),
// 5 ROT90, 6 ROT270, 7 MIRROR_ROT90. The shared runtime numbered these differently (1 as
// ROT90, 2 as ROT180, ...), so flipped sprites came out rotated or upside down.
static void sjc_draw_region(jref g, jref img, int x_src, int y_src, int w, int h, int t, int x_dest, int y_dest, int anchor) {
    auto* src = (J2MEImage*)img;
    auto* ctx = g ? (J2MEGraphics*)g : &g_screen_graphics;
    if (!src || !src->pixels || !ctx->target || w <= 0 || h <= 0 || t < 0 || t > 7) return;
    const bool swap = t >= 4;
    const int tw = swap ? h : w, th = swap ? w : h;
    int x = x_dest + ctx->trans_x, y = y_dest + ctx->trans_y;
    if (anchor & 8) x -= tw; else if (anchor & 1) x -= tw / 2;
    if (anchor & 32) y -= th; else if (anchor & 2) y -= th / 2;
    const int y0 = std::max({0, y, ctx->clip_y}), y1 = std::min({y + th, ctx->target_h, ctx->clip_y + ctx->clip_h});
    const int x0 = std::max({0, x, ctx->clip_x}), x1 = std::min({x + tw, ctx->target_w, ctx->clip_x + ctx->clip_w});
    for (int py = y0; py < y1; ++py) {
        const int dy = py - y;
        uint32_t* row = ctx->target + py * ctx->target_w;
        for (int px = x0; px < x1; ++px) {
            const int dx = px - x;
            int sx, sy;
            switch (t) {
                case 0: sx = dx;         sy = dy;         break;
                case 1: sx = dx;         sy = h - 1 - dy; break;
                case 2: sx = w - 1 - dx; sy = dy;         break;
                case 3: sx = w - 1 - dx; sy = h - 1 - dy; break;
                case 4: sx = dy;         sy = dx;         break;
                case 5: sx = dy;         sy = h - 1 - dx; break;
                case 6: sx = w - 1 - dy; sy = dx;         break;
                default: sx = w - 1 - dy; sy = h - 1 - dx; break;
            }
            const int X = x_src + sx, Y = y_src + sy;
            if (X < 0 || Y < 0 || X >= src->width || Y >= src->height) continue;
            const uint32_t s = src->pixels[Y * src->width + X], a = s >> 24;
            if (a == 255) { row[px] = s; continue; }
            if (!a) continue;
            uint32_t& d = row[px];
            auto mix = [&](int sh) { return ((((s >> sh) & 255) * a + ((d >> sh) & 255) * (255 - a)) / 255) << sh; };
            d = 0xff000000u | mix(16) | mix(8) | mix(0);
        }
    }
}

// Only reposition HUD layers, keeping world sprites in camera coordinates.
// Group delimiters are unique art drawn before/after the numeric glyphs.
static int sjc_hud_delta(int w,int h,int x,int y) {
    static thread_local Uint64 meter=~0ull, rank=~0ull, speed=~0ull;
    auto frame=sjc_paints.load();
    if(!std::strcmp(SJC_GAME_ID,"runners") && sjc_edge_fit) {
        if(w==17 && h==16 && x==201 && y==25 && sjc_screen_state && sjc_screen_state()==10) meter=frame;
        if(meter==frame && x>=200 && x<=405 && y>=0 && y<60) return 20;
    }
    if(!std::strcmp(SJC_GAME_ID,"allstars") && CANVAS_W>800) {
        if(w==64 && h==64 && x==414 && y==5) rank=frame;
        if(rank==frame && x>=350 && x<620 && y>=80 && y<=105 && w<=48 && h<=46)
            return CANVAS_W-620;
    }
    if(!std::strcmp(SJC_GAME_ID,"unleashed") && CANVAS_W>640) {
        if(w==59 && h==43 && x==139 && y==2 && sjc_screen_state && sjc_screen_state()==1) return -84;
        if(speed==frame && y==13 && x>=90 && x<=130 && h==20) return -84;
        if(((w==168 && x==125)||(w==20 && x==107)) && h==42 && y==48 && sjc_screen_state && sjc_screen_state()==1) return -100;
        if(w==210 && h==60 && x==300 && y==34 && sjc_screen_state && sjc_screen_state()==1) speed=frame;
        if(speed==frame && x>=250 && x<=290 && y==71 && h==20) return CANVAS_W-594;
        if(speed==frame && x>=300 && x<=684 && y>=34 && y<=74 && h<=60) return CANVAS_W-696;
    }
    return 0;
}
extern "C" void __real__Z20j2me_gfx_draw_regionPvS_iiiiiiii(jref, jref, jint, jint, jint, jint, jint, jint, jint, jint);
extern "C" void __wrap__Z20j2me_gfx_draw_regionPvS_iiiiiiii(jref g, jref img, jint sx, jint sy, jint w, jint h, jint t, jint dx, jint dy, jint a) {
    sjc_draw_log("region", img, sx, sy, w, h, dx, dy, t);
    if (sjc_draw_hidden(g, img, sx, sy, w, h, dx, dy, a)) return;
    sjc_draw_region(g, img, sx, sy, w, h, t, dx+sjc_hud_delta(w,h,dx,dy), dy, a);
}
extern "C" void __real__Z19j2me_gfx_draw_imagePvS_iii(jref, jref, jint, jint, jint);
extern "C" void __wrap__Z19j2me_gfx_draw_imagePvS_iii(jref g, jref img, jint x, jint y, jint a) {
    if (img) {
        auto* im = (J2MEImage*)img;
        int iw=im->width,ih=im->height;
        if((iw==178 && ih==21 && !std::strcmp(SJC_GAME_ID,"tennis")) ||
           (iw==192 && ih==60 && !std::strcmp(SJC_GAME_ID,"golf")) ||
           (iw==128 && ih==100 && !std::strcmp(SJC_GAME_ID,"shadow")) ||
           (iw==32 && ih==22 && !std::strcmp(SJC_GAME_ID,"hopping")) ||
           (iw==55 && ih==51 && !std::strcmp(SJC_GAME_ID,"allstars")))
            sjc_play_paint=sjc_paints.load();
        if (!std::strcmp(SJC_GAME_ID,"kart") && sjc_frame_width>240 && im->width==240 && im->height==19 && y==301)
        {
            g_screen_graphics.trans_x=0;
            // Continue the check pattern and draw the original logo just once.
            for(int dx=0;dx<CANVAS_W;dx+=32)
                sjc_draw_region(g,img,0,0,32,19,0,dx,y,a);
            x=(CANVAS_W-240)/2;
        }
        // Golf's logo and lists already use the new center. Rebuild the blue
        // cloth backdrop from its clean corner, then place the silhouette once.
        if (!std::strcmp(SJC_GAME_ID,"golf") && CANVAS_W>128 && im->width==128 &&
            im->height==160 && x==0 && y==0 && im->pixels) {
            auto ctx=g?(J2MEGraphics*)g:&g_screen_graphics;
            if(ctx->target_w==CANVAS_W && ctx->target_h==160) {
                for(int j=0;j<160;++j)
                    for(int i=0;i<CANVAS_W;++i)
                        ctx->target[j*CANVAS_W+i]=im->pixels[(j%8)*128+(i%8)];
                x=(CANVAS_W-128)/2;
            }
        }
        // Shadow draws its scrolling city, lane and curb as separate tile strips.
        // Continue their own scroll phases in the larger stage buffer.
        if (!std::strcmp(SJC_GAME_ID,"shadow") && CANVAS_W>240 && g &&
            ((J2MEGraphics*)g)->target_w==CANVAS_W && ((J2MEGraphics*)g)->target_h==240) {
            int w=im->width,h=im->height,margin=(CANVAS_W-240)/2;
            if ((w==240 && (h==12 || h==60)) || (w==80 && h==10) || (w==128 && h==100)) {
                if(x<=0) for(int px=x-w;px+w>-margin;px-=w)
                    __real__Z19j2me_gfx_draw_imagePvS_iii(g,img,px,y,a);
                if(x+w>=240) for(int px=x+w;px<240+margin;px+=w)
                    __real__Z19j2me_gfx_draw_imagePvS_iii(g,img,px,y,a);
            }
        }
        // The menu background ends with a repeatable tile at the old right edge.
        if (!std::strcmp(SJC_GAME_ID,"allstars") && CANVAS_W > 800 && im->width == 72 &&
            im->height == 69 && x >= 728 && x < 800 && y >= 0 && y % 69 == 0)
            __real__Z19j2me_gfx_draw_imagePvS_iii(g,img,x+72,y,a);
        sjc_draw_log("image", img, 0, 0, im->width, im->height, x, y, a);
        if (sjc_draw_hidden(g, img, 0, 0, im->width, im->height, x, y, a)) return;
        int delta=sjc_hud_delta(im->width,im->height,x,y);
        if(delta) {
            auto ctx=g?(J2MEGraphics*)g:&g_screen_graphics;
            int saved=ctx->clip_x;
            if(ctx->clip_w<ctx->target_w && ctx->clip_x>=x-8) ctx->clip_x+=delta;
            __real__Z19j2me_gfx_draw_imagePvS_iii(g,img,x+delta,y,a);
            ctx->clip_x=saved;
            return;
        }
    }
    __real__Z19j2me_gfx_draw_imagePvS_iii(g, img, x, y, a);
    // Save the clean backdrop after the last tile, before text and buttons.
    if(img && !std::strcmp(SJC_GAME_ID,"unleashed") && CANVAS_W==854 &&
       x==512 && y==385 && ((J2MEImage*)img)->width==128 && ((J2MEImage*)img)->height==96) {
        auto ctx=g?(J2MEGraphics*)g:&g_screen_graphics;
        if(ctx->target==g_screen_graphics.target && ctx->target_w==854 && ctx->target_h==480) {
            sjc_menu_paint=sjc_paints.load();
            sjc_menu_art.assign(ctx->target,ctx->target+854*480);
        }
    }
}

#ifdef SJC_HUD_RECTS
static int sjc_panel_x(int x,int y,int w,int h) {
    if (!std::strcmp(SJC_GAME_ID,"allstars") && CANVAS_W>800 && sjc_touch_controls_visible() &&
        x>=350 && x<=490 && y>=85 && y<=120 && w<=75 && h<=32) return x+CANVAS_W-620;
    if (!std::strcmp(SJC_GAME_ID,"unleashed") && CANVAS_W>640 && sjc_screen_state && sjc_screen_state()==1 &&
        x>=380 && x<=510 && y>=38 && y<=65 && w<=285 && h<=14) return x+CANVAS_W-696;
    return x;
}
extern "C" void __real__Z18j2me_gfx_fill_rectPviiii(jref,int,int,int,int);
extern "C" void __real__Z18j2me_gfx_draw_rectPviiii(jref,int,int,int,int);
extern "C" void __wrap__Z18j2me_gfx_fill_rectPviiii(jref g,int x,int y,int w,int h) {
    __real__Z18j2me_gfx_fill_rectPviiii(g,sjc_panel_x(x,y,w,h),y,w,h);
}
extern "C" void __wrap__Z18j2me_gfx_draw_rectPviiii(jref g,int x,int y,int w,int h) {
    __real__Z18j2me_gfx_draw_rectPviiii(g,sjc_panel_x(x,y,w,h),y,w,h);
}
#endif
