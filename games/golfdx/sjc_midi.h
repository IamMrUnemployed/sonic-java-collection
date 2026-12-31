#pragma once
// MIDI playback for J2ME Players: a small Standard MIDI File sequencer on the Windows synth.
// Phones mix several MIDI players (music + effects); MCI allows one, so each playing song gets
// its own MIDI channels here. Percussion (channel 10) is shared.
#include <windows.h>
#include <mmsystem.h>
#include <thread>
#include <atomic>

struct SjcMidiEvent { double ms; DWORD msg; };
struct SjcMidiSong {
    std::vector<SjcMidiEvent> events;
    size_t pos = 0;
    double start = 0, duration_ms = 0;
    int loops_left = 1;      // -1: forever
    int channel[16];
    bool playing = false;
};

static std::mutex sjc_midi_lock;
static std::map<J2MEPlayer*, SjcMidiSong> sjc_midi_songs;
static HMIDIOUT sjc_midi_out = nullptr;

static double sjc_midi_now() { return SDL_GetTicksNS() / 1e6; }

static uint32_t sjc_midi_varlen(const uint8_t*& p, const uint8_t* end) {
    uint32_t v = 0;
    while (p < end) { uint8_t b = *p++; v = (v << 7) | (b & 0x7f); if (!(b & 0x80)) break; }
    return v;
}

static std::vector<SjcMidiEvent> sjc_midi_parse(const std::vector<uint8_t>& f, double& duration_ms) {
    struct Raw { uint64_t tick; int order; DWORD msg; uint32_t tempo; };
    std::vector<Raw> raw;
    if (f.size() < 14 || memcmp(f.data(), "MThd", 4)) return {};
    int tracks = (f[10] << 8) | f[11];
    int division = (f[12] << 8) | f[13];
    if (division <= 0 || (division & 0x8000)) division = 96;  // SMPTE timing: not used by these games
    size_t at = 8 + ((f[4] << 24) | (f[5] << 16) | (f[6] << 8) | f[7]);
    int order = 0;
    for (int t = 0; t < tracks && at + 8 <= f.size(); ++t) {
        uint32_t len = (uint32_t(f[at+4]) << 24) | (f[at+5] << 16) | (f[at+6] << 8) | f[at+7];
        const uint8_t* p = f.data() + at + 8;
        if (len > f.size() - at - 8) break;
        const uint8_t* end = p + len;
        at += 8 + len;
        if (memcmp(f.data() + at - 8 - len, "MTrk", 4)) continue;
        uint64_t tick = 0; uint8_t status = 0;
        while (p < end) {
            tick += sjc_midi_varlen(p, end);
            if (p >= end) break;
            uint8_t b = *p;
            if (b == 0xff) {
                if (p + 2 > end) break;
                uint8_t type = p[1]; p += 2;
                uint32_t n = sjc_midi_varlen(p, end);
                if (n > size_t(end - p)) break;
                if (type == 0x51 && n == 3 && p + 3 <= end)
                    raw.push_back({tick, order++, 0, (uint32_t)((p[0] << 16) | (p[1] << 8) | p[2])});
                p += n;
                if (type == 0x2f) break;
                continue;
            }
            if (b == 0xf0 || b == 0xf7) { ++p; auto n = sjc_midi_varlen(p, end); if (n > size_t(end - p)) break; p += n; continue; }
            if (b & 0x80) { status = b; ++p; }
            if (!status) break;
            int kind = status & 0xf0;
            int size = (kind == 0xc0 || kind == 0xd0) ? 1 : 2;
            if (p + size > end) break;
            DWORD msg = status | (p[0] << 8) | (size == 2 ? p[1] << 16 : 0);
            p += size;
            raw.push_back({tick, order++, msg, 0});
        }
        raw.push_back({tick, order++, 0, 0}); // end-of-track time, including trailing rests
    }
    std::stable_sort(raw.begin(), raw.end(), [](const Raw& a, const Raw& b) { return a.tick < b.tick; });
    std::vector<SjcMidiEvent> out;
    double ms = 0, per_tick = 500.0 / division;  // 120 bpm default
    uint64_t last = 0;
    for (const auto& r : raw) {
        ms += (r.tick - last) * per_tick; last = r.tick;
        if (r.tempo) per_tick = r.tempo / 1000.0 / division;
        else if (r.msg) out.push_back({ms, r.msg});
    }
    duration_ms = ms;
    return out;
}

static void sjc_midi_silence(const SjcMidiSong& s) {
    std::set<int> used;
    for (const auto& e : s.events) used.insert(s.channel[e.msg & 0x0f]);
    for (int c : used) {
        bool shared = false;
        for (const auto& [other, song] : sjc_midi_songs) {
            if (&song == &s || !song.playing) continue;
            for (const auto& e : song.events) if (song.channel[e.msg & 15] == c) { shared = true; break; }
            if (shared) break;
        }
        if (shared) continue;
        midiOutShortMsg(sjc_midi_out, 0xb0 | c | (123 << 8));  // all notes off
        midiOutShortMsg(sjc_midi_out, 0xb0 | c | (121 << 8));  // reset controllers
    }
}

static void sjc_midi_thread() {
    for (;;) {
        double wait = 5;
        {
            std::lock_guard<std::mutex> l(sjc_midi_lock);
            double now = sjc_midi_now();
#ifdef HOP_MENU
            if(!hopPaused)
#endif
            for (auto& [player, s] : sjc_midi_songs) {
                if (!s.playing) continue;
                while (s.pos < s.events.size() && s.start + s.events[s.pos].ms <= now) {
                    DWORD m = s.events[s.pos++].msg;
                    if ((m & 0xf0) == 0x90) {
                        unsigned velocity = (m >> 16) & 127;
                        m = (m & 0xffff) | ((velocity * player->volume / 100) << 16);
                    }
                    midiOutShortMsg(sjc_midi_out, (m & ~0x0fu) | s.channel[m & 0x0f]);
                }
                if (s.pos >= s.events.size() && now >= s.start + s.duration_ms) {
                    if (s.loops_left == -1 || --s.loops_left > 0) {
                        s.pos = 0; s.start += std::max(1.0, s.duration_ms);
                    } else { s.playing = false; sjc_midi_silence(s); continue; }
                }
                if (s.pos < s.events.size()) wait = std::min(wait, s.start + s.events[s.pos].ms - now);
            }
        }
        SDL_DelayPrecise((Uint64)(std::max(0.5, wait) * 1e6));
    }
}

static void sjc_midi_log(const char* what, J2MEPlayer* p) {
    static const bool on = std::getenv("SJC_AUDIO_LOG") != nullptr;
    if (on) std::fprintf(stderr, "[Audio] midi %s %p loops=%d%c", what, (void*)p, p ? p->loop_count : 0, 10);
}
void sjc_midi_start(J2MEPlayer* p) {
    sjc_midi_log("start", p);
    if (!p || p->midi_path.empty()) return;
    std::lock_guard<std::mutex> l(sjc_midi_lock);
    if (!sjc_midi_out) {
        if (midiOutOpen(&sjc_midi_out, MIDI_MAPPER, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { sjc_midi_out = nullptr; return; }
        std::thread(sjc_midi_thread).detach();
    }
    auto& s = sjc_midi_songs[p];
    if (s.events.empty()) {
        std::ifstream in(p->midi_path, std::ios::binary);
        s.events = sjc_midi_parse(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}), s.duration_ms);
    }
    if (s.playing) sjc_midi_silence(s);
    // Keep the song's own channels where free; move clashing ones to channels nobody uses.
    bool taken[16] = {};
    for (auto& [other, o] : sjc_midi_songs)
        if (other != p && o.playing) for (const auto& e : o.events) taken[o.channel[e.msg & 0x0f]] = true;
    bool wants[16] = {};
    for (const auto& e : s.events) wants[e.msg & 0x0f] = true;
    for (int c = 0; c < 16; ++c) {
        s.channel[c] = c;
        if (!wants[c] || c == 9 || !taken[c]) { if (wants[c]) taken[c] = true; continue; }
        for (int n = 15; n >= 0; --n) if (n != 9 && !taken[n] && !wants[n]) { s.channel[c] = n; taken[n] = true; break; }
    }
    s.loops_left = p->loop_count == -1 ? -1 : std::max(1, p->loop_count);
    s.pos = 0;
    s.start = sjc_midi_now();
    p->duration_us = (jlong)(s.duration_ms * 1000);
    s.playing = !s.events.empty();
    if (std::getenv("SJC_AUDIO_LOG")) std::fprintf(stderr, "[Audio] midi events=%d last_ms=%.0f%c", (int)s.events.size(), s.events.empty() ? 0.0 : (double)s.events.back().ms, 10);
}

void sjc_midi_stop(J2MEPlayer* p) {
    sjc_midi_log("stop", p);
    std::lock_guard<std::mutex> l(sjc_midi_lock);
    auto found = sjc_midi_songs.find(p);
    if (found == sjc_midi_songs.end()) return;
    if (found->second.playing && sjc_midi_out) sjc_midi_silence(found->second);
    sjc_midi_songs.erase(found);  // close() frees p; stop() restarts from the top on start()
}

bool sjc_midi_playing(J2MEPlayer* p) {
    std::lock_guard<std::mutex> l(sjc_midi_lock);
    auto found = sjc_midi_songs.find(p);
    return found != sjc_midi_songs.end() && found->second.playing;
}

jlong sjc_midi_time(J2MEPlayer* p) {
    std::lock_guard<std::mutex> lock(sjc_midi_lock);
    auto i = sjc_midi_songs.find(p);
    if (i == sjc_midi_songs.end()) return 0;
    return i->second.playing ? std::clamp<jlong>((jlong)((sjc_midi_now()-i->second.start)*1000),0,p->duration_us) : p->duration_us;
}
void sjc_midi_seek(J2MEPlayer* p, jlong time_us) {
    std::lock_guard<std::mutex> lock(sjc_midi_lock);
    auto it = sjc_midi_songs.find(p);
    if (it == sjc_midi_songs.end()) return;
    auto& song = it->second;
    sjc_midi_silence(song);
    song.pos = 0;
    const double target = time_us / 1000.0;
    while (song.pos < song.events.size() && song.events[song.pos].ms < target) {
        DWORD m = song.events[song.pos++].msg;
        if ((m & 0xf0) >= 0xb0) midiOutShortMsg(sjc_midi_out,(m & ~15u) | song.channel[m & 15]);
    }
    song.start = sjc_midi_now() - target;
    song.playing = !song.events.empty();
}

