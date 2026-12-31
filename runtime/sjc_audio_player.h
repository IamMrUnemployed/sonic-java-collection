#pragma once

inline void javax_microedition_media_Player__realize____V(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (p && p->state < 200) p->state = 200;
}
inline void javax_microedition_media_Player__prefetch____V(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (p && p->state < 300) p->state = 300;
}

// SDL requests source-format bytes. Queue one device request at a time, even
// when the game asks a short sample to repeat indefinitely.
inline void SDLCALL sjc_feed_wav(void* ctx, SDL_AudioStream* stream, int needed, int) {
    auto* p = (J2MEPlayer*)ctx;
    while (needed > 0 && p->wav_remaining && p->wav_len) {
        Uint32 n = std::min<Uint32>(needed, p->wav_len - p->wav_cursor);
        if (n && !SDL_PutAudioStreamData(stream, p->wav_buf + p->wav_cursor, n)) {
            p->wav_remaining = 0;
            break;
        }
        needed -= n;
        p->wav_cursor += n;
        if (p->wav_cursor == p->wav_len) {
            p->wav_cursor = 0;
            if (p->wav_remaining > 0 && --p->wav_remaining == 0) SDL_FlushAudioStream(stream);
        }
    }
}

inline jint javax_microedition_media_Player__getState____I(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (!p) return 0;
    if (p->state != 400) return p->state;
    bool playing = false;
    if (p->is_midi) playing = sjc_midi_playing(p);
    else if (p->wav_stream) {
        SDL_LockAudioStream(p->wav_stream);
        playing = p->wav_remaining || SDL_GetAudioStreamAvailable(p->wav_stream) > 0;
        SDL_UnlockAudioStream(p->wav_stream);
    }
    if (!playing) { p->state = 300; p->position_us = p->duration_us; }
    return p->state;
}
inline jlong javax_microedition_media_Player__getDuration____J(jref r) {
    return r ? ((J2MEPlayer*)r)->duration_us : 0;
}
inline jlong javax_microedition_media_Player__getMediaTime____J(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (!p || p->state != 400) return p ? p->position_us : 0;
    if (p->is_midi) return sjc_midi_time(p);
    if (!p->wav_stream || !p->wav_len) return 0;
    SDL_LockAudioStream(p->wav_stream);
    int queued = std::max(0, SDL_GetAudioStreamQueued(p->wav_stream));
    jlong cursor = p->wav_cursor ? p->wav_cursor : p->wav_len;
    jlong t = std::max<jlong>(0, cursor - queued) * p->duration_us / p->wav_len;
    SDL_UnlockAudioStream(p->wav_stream);
    return t;
}
inline void javax_microedition_media_Player__start____V(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (!p || javax_microedition_media_Player__getState____I(r) == 400) return;
    if (p->position_us >= p->duration_us) p->position_us = 0;
    if (p->is_midi) {
        sjc_midi_start(p);
        if (p->position_us > 0) sjc_midi_seek(p, p->position_us);
    } else if (p->wav_stream && p->wav_len && p->duration_us > 0) {
        SDL_LockAudioStream(p->wav_stream);
        SDL_ClearAudioStream(p->wav_stream);
        p->wav_cursor = (Uint32)(p->position_us * p->wav_len / p->duration_us);
        p->wav_cursor -= p->wav_cursor % p->wav_frame_size;
        p->wav_remaining = p->loop_count < 0 ? -1 : std::max(1,p->loop_count);
        SDL_SetAudioStreamGetCallback(p->wav_stream,sjc_feed_wav,p);
        SDL_UnlockAudioStream(p->wav_stream);
        if (std::getenv("SJC_AUDIO_LOG")) std::fprintf(stderr,"[Audio] wav start bytes=%u loops=%d\n",p->wav_len,p->loop_count);
    } else return;
    p->state = 400;
}
inline void javax_microedition_media_Player__stop____V(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (!p || p->state != 400) return;
    p->position_us = javax_microedition_media_Player__getMediaTime____J(r);
    if (p->is_midi) sjc_midi_stop(p);
    else if (p->wav_stream) {
        SDL_LockAudioStream(p->wav_stream);
        p->wav_remaining = 0;
        SDL_SetAudioStreamGetCallback(p->wav_stream,nullptr,nullptr);
        SDL_ClearAudioStream(p->wav_stream);
        SDL_UnlockAudioStream(p->wav_stream);
    }
    p->state = 300;
}
inline jlong javax_microedition_media_Player__setMediaTime___J_J(jref r, jlong t) {
    auto* p = (J2MEPlayer*)r;
    if (!p) return 0;
    t = std::max<jlong>(0,std::min(t,p->duration_us));
    bool active = p->state == 400;
    if (active && p->is_midi) sjc_midi_seek(p,t);
    else if (active) javax_microedition_media_Player__stop____V(r);
    p->position_us = t;
    if (active && !p->is_midi) javax_microedition_media_Player__start____V(r);
    return t;
}
inline void javax_microedition_media_Player__deallocate____V(jref r) {
    if (!r) return;
    javax_microedition_media_Player__stop____V(r);
    if (((J2MEPlayer*)r)->state >= 300) ((J2MEPlayer*)r)->state = 200;
}
inline void javax_microedition_media_Player__close____V(jref r) {
    auto* p = (J2MEPlayer*)r;
    if (!p) return;
    if (p->is_midi) {
        sjc_midi_stop(p);
        if (!p->midi_path.empty()) DeleteFileA(p->midi_path.c_str());
    }
    if (p->wav_stream) SDL_DestroyAudioStream(p->wav_stream);
    if (p->wav_buf) SDL_free(p->wav_buf);
    delete p;
}
inline void javax_microedition_media_Player__setLoopCount___I_V(jref r,jint count) {
    if (r && count != 0) ((J2MEPlayer*)r)->loop_count = count;
}
inline jref javax_microedition_media_Controllable__getControl___Ljava_lang_String__Ljavax_microedition_media_Control_(jref r,jref name) {
    if (!r || !name) return nullptr;
    const char* s = j2me_get_string_utf8(name);
    return s && (!std::strcmp(s,"VolumeControl") || !std::strcmp(s,"javax.microedition.media.control.VolumeControl")) ? r : nullptr;
}
inline jint javax_microedition_media_control_VolumeControl__setLevel___I_I(jref r,jint level) {
    level = std::max(0,std::min(100,level));
    if (auto* p = (J2MEPlayer*)r) {
        p->volume = level;
        if (p->wav_stream) SDL_SetAudioStreamGain(p->wav_stream,level / 100.0f);
    }
    return level;
}
