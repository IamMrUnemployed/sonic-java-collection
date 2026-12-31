#pragma once

// Called instead of SDL_UpdateTexture for the game frame, while the game's paint lock is
// held: only copy here. Uploading happens in sjc_render_game, after the lock is
// released, so the game thread never waits on them.
static std::vector<uint32_t> sjc_frame;
static std::atomic<bool> sjc_resume_panel{false};
static SDL_Texture* sjc_frame_texture = nullptr;
static SDL_Texture* sjc_scaled_texture = nullptr;
static std::vector<uint32_t> sjc_last_scaled, sjc_pixels2x;
static int sjc_frame_width = 0;
static int sjc_trim_top = 0, sjc_trim_bottom = 0;
static int sjc_active_top = 0, sjc_active_bottom = 0;
// The Kart intro uses a fixed 240px logo card. Keep its lettering intact
// and lay out the additional sky, stands, verge and track in menu space only.
static void sjc_kart_title() {
    constexpr int margin=165;
    auto at=[](int x,int y){return sjc_frame[y*570+x]&0xffffffu;};
    bool circuit=(at(0,0)&255)>160 && ((at(0,0)>>16)&255)<125 &&
                 at(0,0)!=at(0,280);
    static std::vector<uint32_t> card;
    if(circuit) card=sjc_frame;
    for(int y=0;y<320;++y) {
        auto row=sjc_frame.data()+y*570;
        std::memmove(row+margin,row,240*sizeof(uint32_t));
        for(int side=0;side<2;++side) {
            auto src=row+margin;
            for(int d=0;d<margin;++d) {
                uint32_t c=src[side?239:0];
                if(circuit) {
                    // Project the stands and rail from the same vanishing point
                    // as the original title. Preserve each side's own palette.
                    const int depth=120+d;
                    const int sy=240+(y-240)*120/depth;
                    if(y>=301) c=src[(side?240+d:175-d)%40];
                    else if(sy>=258) {
                        int u=(d*17+y*13+(d*y)%23)%39;
                        c=src[side?239-u:u];
                    } else if(sy>=244) {
                        if(sy<248) c=0xff39b44fu;
                        else if(sy<252) c=0xffffffffu;
                        else c=((depth*3/(y-240))%8<4)?0xfffc1313u:0xfff65d50u;
                    } else if(sy>=(side?207:184)) {
                        int u=(d*3+y*7)%12;
                        int sample=sy+(240-sy)*u/120;
                        c=card[sample*570+(side?239-u:u)];
                    } else if(y>=136) {
                        c=0xff2ad1ffu;
                        int cloud=154+(side?10:0)+(d%76-38)*(d%76-38)/120;
                        if((d+y)%2 && y>=cloud && y<cloud+10) c=0xffcaf2fdu;
                    } else {
                        int q=std::max(0,100-d*(side?1:5));
                        auto edge=src[side?239:0];
                        auto fade=[&](int k){return (((edge>>k)&255)*q+((0x1cc7f4>>k)&255)*(100-q))/100;};
                        c=0xff000000u|(fade(16)<<16)|(fade(8)<<8)|fade(0);
                    }
                }
                row[side?405+d:164-d]=c;
            }
        }
    }
}
// The tennis simulation uses one fixed 240px court. Preserve all line and
// player coordinates and project the two blue side walls beyond the old court.
static void sjc_tennis_stadium() {
    constexpr int pad=132;
    bool court=(sjc_frame[22*504]&0xffffff)==0x02398e ||
        (sjc_frame[22*504+239]&0xffffff)==0x02398e;
    for(int y=0;y<320;++y) {
        auto r=sjc_frame.data()+y*504;
        std::memmove(r+pad,r,240*sizeof(uint32_t));
        auto src=r+pad;
        for(int side=0;side<2;++side) {
            auto edge=src[side?239:0];
            if(court && y>=249 && y<=269) {
                auto a=sjc_frame[248*504+pad], b=sjc_frame[270*504];
                int t=y-248;
                edge=0xff000000u;
                for(int k:{0,8,16}) edge|=((((a>>k)&255)*(22-t)+((b>>k)&255)*t)/22)<<k;
            }
            for(int d=0;d<pad;++d) {
                auto c=edge;
                if(court && y>=20 && y<303) {
                    int wall=82+2*d;
                    if(y<wall) {
                        int t=wall-y;
                        c=t<=3?0xff6c2800u:t<14?0xff034994u:t<21?0xff135eb1u:0xff02398eu;
                        if(t>66) {
                            int row=(t-66)/15, seat=(y+side*3+row*4)%10;
                            int light=(row*13+(y+row*4)/10*17)%7;
                            c=t<72?0xff4086c7u:0xff102e61u;
                            if((t-66)%15>4 && seat<8 && t>78)
                                c=light<2?0xff5582bdu:light<5?0xff2e65a6u:0xff1c508eu;
                        }
                    }
                }
                r[side?372+d:131-d]=c;
            }
        }
    }
}
static Uint64 sjc_menu_paint=~0ull;
static std::vector<uint32_t> sjc_menu_art;
static bool sjc_menu_wide=false;
static void sjc_menu_layers() {
    // Only crop the decorative background to cover 16:9. Keep the entire
    // foreground at native resolution and the original pointer coordinates.
    constexpr int W=854, margin=107;
    bool art=sjc_menu_paint==sjc_paints.load() && sjc_menu_art.size()==W*480;
    for(int y=0;y<480;++y) {
        auto r=sjc_frame.data()+y*W;
        std::memmove(r+margin,r,640*sizeof(uint32_t));
        int sy=60+y*640/W;
        for(int x=0;x<W;++x) {
            int u=x-margin;
            if(art) {
                if(u>=0 && u<640 && r[x]!=sjc_menu_art[y*W+u]) continue;
                r[x]=sjc_menu_art[sy*W+x*640/W];
            } else if(u<0 || u>=640) {
                // Intro and cutscenes have flat fields and animated caption bars.
                auto p=r+margin;
                r[x]=((p[0]&0xffffff)==0xffffff && (p[639]&0xffffff)==0xffffff &&
                      (p[15]&0xffffff)==0xffffff && (p[624]&0xffffff)==0xffffff)
                      ?0xffffffffu:0xff000000u;
            }
        }
    }
}
// All-Stars title is one flattened 800x480 card with text flush to the
// top and bottom. Insert 27 low-contrast seams in each outer strip once,
// leaving the logo, prompt, center car and credits at their native size.
static void sjc_race_card() {
    static std::vector<uint8_t> insert;
    if(insert.empty()) {
        insert.assign(800*480,0);
        constexpr int span=8;
        int cost[480][span], prev[480][span];
        for(int side:{0,1}) for(int band=0;band<27;++band) {
            int left=(side?583:1)+band*span;
            for(int y=0;y<480;++y) for(int j=0;j<span;++j) {
                int x=left+j, i=y*854+x;
                int best=0,prior=j;
                if(y) {
                    best=cost[y-1][j];
                    for(int k:{j-1,j+1}) if(k>=0 && k<span && cost[y-1][k]+18<best) {
                        best=cost[y-1][k]+18;
                        prior=k;
                    }
                }
                prev[y][j]=prior;
                for(int shift:{0,8,16}) best+=std::abs(int((sjc_frame[i]>>shift)&255)-int((sjc_frame[i+1]>>shift)&255));
                cost[y][j]=best;
            }
            int j=int(std::min_element(cost[479],cost[479]+span)-cost[479]);
            for(int y=479;y>=0;--y) {
                insert[y*800+left+j]=1;
                j=prev[y][j];
            }
        }
    }
    for(int y=0;y<480;++y) {
        auto r=sjc_frame.data()+854*y;
        int dst=853;
        for(int x=799;x>=0;--x) {
            auto color=r[x];
            if(insert[y*800+x]) r[dst--]=color;
            r[dst--]=color;
        }
    }
}
static bool sjc_frame_dirty = false;
static bool sjc_boot_frame(const uint32_t* px);   // sjc_boot.h
static bool sjc_upload(SDL_Texture* texture, const SDL_Rect* rect, const void* pixels, int pitch) {
    if (rect || !pixels) return SDL_UpdateTexture(texture, rect, pixels, pitch);
    sjc_frame.resize((size_t)CANVAS_W * CANVAS_H);
    for (int y = 0; y < CANVAS_H; ++y)
        std::memcpy(&sjc_frame[(size_t)y * CANVAS_W], (const uint8_t*)pixels + (size_t)y * pitch, std::min(pitch,CANVAS_W * 4));
    // Test native pixels before the stadium and filters move the menu.
    if (!std::strcmp(SJC_GAME_ID,"tennis") && CANVAS_W>=240 && CANVAS_H>=270)
        sjc_resume_panel=(sjc_frame[70*CANVAS_W+35]&0xffffff)==0x306457 &&
                         (sjc_frame[70*CANVAS_W+200]&0xffffff)==0x306457;
    if (!std::strcmp(SJC_GAME_ID,"hopping") && CANVAS_W>=180 && CANVAS_H>=180)
        sjc_resume_panel=(sjc_frame[177*CANVAS_W+66]&0xffffff)==0xff3399 &&
                         (sjc_frame[177*CANVAS_W+114]&0xffffff)==0xff3399;
    // The racing title is one authored 800px picture. Center it before the race.
    if (!std::strcmp(SJC_GAME_ID,"allstars") && CANVAS_W > sjc_base_w) {
        uint64_t hash=14695981039346656037ULL;
        for (int y=12; y<24; ++y)
            for (int x=350; x<374; ++x) hash=(hash^(sjc_frame[y*CANVAS_W+x]&0xffffff))*1099511628211ULL;
        sjc_frame_width = hash == 0xe49a28a2055187b5ULL ? sjc_base_w : CANVAS_W;
    }
    // In-level dialogue uses two 35px black bands. Keep the Skip touch zone
    // anchored left and center only the caption and keyboard prompt.
    if (!std::strcmp(SJC_GAME_ID,"unleashed") && sjc_frame_width==CANVAS_W &&
        sjc_base_w==640 && CANVAS_W>=660 && CANVAS_H==480) {
        auto row=[](int y){return sjc_frame.data()+y*CANVAS_W;};
        auto black=[](uint32_t c){return !(c&0xffffff);};
        const int offset=(CANVAS_W-640)/2;
        bool bands=true;
        for(int y=2;y<32 && bands;++y)
            for(int line:{y,448+y})
                bands &= std::all_of(row(line)+650,row(line)+CANVAS_W,black);
        if(bands && std::count_if(row(16),row(16)+640,black)<200) {
            for(int y=0;y<35;++y) {
                for(int line:{y,445+y}) {
                    int start=line<35 ? 0 : 160;
                    auto r=row(line);
                    std::memmove(r+start+offset,r+start,(650-start)*sizeof(uint32_t));
                    std::fill_n(r+start,offset,0xff000000u);
                }
            }
        }
    }
    sjc_frame_texture = texture;
    if (sjc_boot_frame(sjc_frame.data())) return true;   // boot prompt: keep the last frame
    if (!std::strcmp(SJC_GAME_ID,"kart") && CANVAS_W==570 && sjc_frame_width==240)
        sjc_kart_title();
    if (!std::strcmp(SJC_GAME_ID,"tennis") && CANVAS_W==504)
        sjc_tennis_stadium();
    sjc_menu_wide=!std::strcmp(SJC_GAME_ID,"unleashed") && CANVAS_W==854 && sjc_frame_width==640;
    if(sjc_menu_wide) sjc_menu_layers();
    if(!std::strcmp(SJC_GAME_ID,"allstars") && CANVAS_W==854 && sjc_frame_width==800) {
        sjc_race_card();
        sjc_menu_wide=true;
    }
    sjc_frame_dirty = true;
    return true;
}

static void sjc_present_frame() {
    if (!sjc_frame_dirty || !sjc_frame_texture) return;
    sjc_frame_dirty = false;
    if (sjc_trim_top || sjc_trim_bottom) {
        auto black = [](uint32_t p) { return !(p & 0xffffff); };
        int top = std::all_of(sjc_frame.begin(),sjc_frame.begin()+sjc_trim_top*CANVAS_W,black) ? sjc_trim_top : 0;
        int bottom = std::all_of(sjc_frame.end()-sjc_trim_bottom*CANVAS_W,sjc_frame.end(),black) ? sjc_trim_bottom : 0;
        if (CANVAS_W==428 && !std::strcmp(SJC_GAME_ID,"shadow")) {
            // The handset keeps its softkeys in two 40px strips. Anchor the labels
            // in the free HUD corners so showing them cannot resize the stage.
            top=bottom=40;
            for(int strip:{0,280}) {
                int first=40,last=-1;
                for(int y=0;y<40;++y) {
                    auto r=sjc_frame.data()+(strip+y)*CANVAS_W;
                    if(!std::all_of(r,r+240,black)){first=std::min(first,y); last=y;}
                }
                if(last<first || last-first>=20) continue;
                for(int y=first;y<=last;++y) {
                    auto r=sjc_frame.data()+(strip+y)*CANVAS_W;
                    int dy=strip ? 276-last+y : 44+y-first;
                    auto dst=sjc_frame.data()+dy*CANVAS_W;
                    for(int x=0;x<240;++x) if(!black(r[x]))
                        dst[x<120 ? x+3 : x+185]=r[x];
                }
            }
        }
        if (CANVAS_W==504 && !std::strcmp(SJC_GAME_ID,"tennis") && top==20 && bottom==16)
            bottom=17;
        if (top != sjc_active_top || bottom != sjc_active_bottom) {
            sjc_active_top=top;
            sjc_active_bottom=bottom;
            SDL_SetRenderLogicalPresentation(g_renderer,CANVAS_W,CANVAS_H-top-bottom,SDL_LOGICAL_PRESENTATION_LETTERBOX);
        }
    }
    if (!sjc_scaled_texture) {
        SDL_UpdateTexture(sjc_frame_texture, nullptr, sjc_frame.data(), CANVAS_W * 4);
        return;
    }
    if (sjc_last_scaled == sjc_frame) return;
    const int w = CANVAS_W, h = CANVAS_H;
    sjc_pixels2x.resize((size_t)4 * w * h);
    for (int y=0; y<h; ++y) {
        const auto* row = sjc_frame.data() + y*w;
        const auto* above = y ? row-w : row;
        const auto* below = y+1<h ? row+w : row;
        auto* top = sjc_pixels2x.data()+4*y*w;
        auto* bottom = top+2*w;
        for (int x=0; x<w; ++x) {
            auto e=row[x], b=above[x], f=row[std::min(w-1,x+1)], d=row[std::max(0,x-1)], h2=below[x];
            bool edge=b!=h2 && d!=f;
            top[2*x]=edge && d==b ? d : e;
            top[2*x+1]=edge && b==f ? f : e;
            bottom[2*x]=edge && d==h2 ? d : e;
            bottom[2*x+1]=edge && h2==f ? f : e;
        }
    }
    if (SDL_UpdateTexture(sjc_scaled_texture,nullptr,sjc_pixels2x.data(),w*8))
        sjc_last_scaled=sjc_frame;
}

static bool sjc_edge_fit=false, sjc_ambient=false, sjc_physical=false;
static SDL_Texture* sjc_glow=nullptr;
static bool sjc_present_window(SDL_Renderer* renderer) {
    bool ok=SDL_RenderPresent(renderer);
    if(sjc_physical) {
        SDL_SetRenderLogicalPresentation(renderer,CANVAS_W,CANVAS_H-sjc_active_top-sjc_active_bottom,SDL_LOGICAL_PRESENTATION_LETTERBOX);
        sjc_physical=false;
    }
    return ok;
}
static bool sjc_render_game(SDL_Texture* texture) {
    bool changed=sjc_frame_dirty;
    sjc_present_frame();
    SDL_Texture* source = sjc_scaled_texture ? sjc_scaled_texture : texture;
    sjc_present_width = sjc_frame_width ? sjc_frame_width : CANVAS_W;
    if(!std::strcmp(SJC_GAME_ID,"kart")) sjc_present_width=CANVAS_W;
    int w=sjc_present_width,h=CANVAS_H-sjc_active_top-sjc_active_bottom;
    int ow=0,oh=0;
    // Fractional logical sizes round down to a narrow border in SDL letterbox mode.
    // Correct only sub-percent aspect differences, preserving non-16:9 displays.
    if(sjc_edge_fit && SDL_GetRenderOutputSize(g_renderer,&ow,&oh) && ow>0 && oh>0) {
        auto mode=std::abs(double(ow)*h/(oh*double(CANVAS_W))-1.0)<0.009 ?
            SDL_LOGICAL_PRESENTATION_STRETCH : SDL_LOGICAL_PRESENTATION_LETTERBOX;
        int lw,lh; SDL_RendererLogicalPresentation current;
        if(SDL_GetRenderLogicalPresentation(g_renderer,&lw,&lh,&current) &&
           (lw!=CANVAS_W || lh!=h || current!=mode))
            SDL_SetRenderLogicalPresentation(g_renderer,CANVAS_W,h,mode);
    }
    if(sjc_ambient && !sjc_frame.empty() && SDL_GetRenderOutputSize(g_renderer,&ow,&oh) && ow>0 && oh>0) {
        // Sample the composited frame so overlays, fades and menu changes stay synchronized.
        constexpr int nx=18,ny=14;
        if(!sjc_glow) {
            sjc_glow=SDL_CreateTexture(g_renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,nx,ny);
            if(sjc_glow) SDL_SetTextureScaleMode(sjc_glow,SDL_SCALEMODE_LINEAR);
            changed=true;
        }
        if(sjc_glow && changed) {
            uint32_t colors[nx*ny];
            for(int j=0;j<ny;j++) for(int i=0;i<nx;i++) {
                int r=0,g=0,b=0,n=0;
                int cx=(2*i+1)*w/(2*nx),cy=(2*j+1)*h/(2*ny);
                for(int y=std::max(0,cy-h/9);y<std::min(h,cy+h/9);y+=std::max(1,h/80))
                for(int x=std::max(0,cx-w/8);x<std::min(w,cx+w/8);x+=std::max(1,w/80)){
                    auto c=sjc_frame[(y+sjc_active_top)*CANVAS_W+x];
                    r+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;++n;
                }
                colors[j*nx+i]=0xff000000u|((r*3/(5*n))<<16)|((g*3/(5*n))<<8)|(b*3/(5*n));
            }
            SDL_UpdateTexture(sjc_glow,nullptr,colors,4*nx);
        }
        if(sjc_glow && SDL_SetRenderLogicalPresentation(g_renderer,0,0,SDL_LOGICAL_PRESENTATION_DISABLED)){
            sjc_physical=true;
            SDL_RenderTexture(g_renderer,sjc_glow,nullptr,nullptr);
            float k=std::min(float(ow)/w,float(oh)/h),m=sjc_scaled_texture?2.f:1.f;
            SDL_FRect area{0,m*sjc_active_top,m*w,m*h};
            SDL_FRect target{(ow-w*k)/2,(oh-h*k)/2,w*k,h*k};
            return SDL_RenderTexture(g_renderer,source,&area,&target);
        }
    }
    if (sjc_menu_wide) return SDL_RenderTexture(g_renderer,source,nullptr,nullptr);
    if (sjc_present_width == CANVAS_W && !sjc_active_top && !sjc_active_bottom) return SDL_RenderTexture(g_renderer,source,nullptr,nullptr);
    float scale = sjc_scaled_texture ? 2.f : 1.f;
    int height = CANVAS_H-sjc_active_top-sjc_active_bottom;
    SDL_FRect src{0,sjc_active_top*scale,sjc_present_width*scale,height*scale};
    SDL_FRect dst{(CANVAS_W-sjc_present_width)*0.5f,0,(float)sjc_present_width,(float)height};
    return SDL_RenderTexture(g_renderer,source,&src,&dst);
}
