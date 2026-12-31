using jlong=long long;
struct J2MEPlayer{string midi_path;int loop_count=1;atomic<int> volume{48};jlong duration_us=0;};
#include "sjc_midi.h"
J2MEPlayer tune,effect;
int song=0,level=60;bool japanese=false,audioReady=false,probe=false;
SDL_AudioStream *samples=nullptr;
string tr(string en,string jp){return japanese?jp:en;}
void savePreferences(){if(!probe)ofstream("preferences.ini")<<level<<" "<<japanese;}
string soundname(int id){return string("sound/se")+(id<10?"0":"")+to_string(id);}
void music(int id){
 song=id;if(!audioReady)return;
 sjc_midi_stop(&tune);
 if(level&&id){tune.volume=level*2/3;tune.loop_count=-1;tune.midi_path="sound/bgm0"+to_string(id)+".mid";sjc_midi_start(&tune);}
}
void sound(int id){
 if(!audioReady||!level)return;
 auto name=soundname(id);
 if(ifstream(name+".wav").good()){
 SDL_AudioSpec fmt{};Uint8 *raw=nullptr;Uint32 n=0;
 if(samples&&SDL_LoadWAV((name+".wav").c_str(),&fmt,&raw,&n)){
 SDL_ClearAudioStream(samples);SDL_SetAudioStreamGain(samples,level*.008f);
 bool ok=SDL_PutAudioStreamData(samples,raw,n);SDL_FlushAudioStream(samples);SDL_free(raw);
 if(probe)cerr<<name<<" bytes "<<n<<" queued "<<ok<<endl;
 }
 }else{sjc_midi_stop(&effect);effect.midi_path=name+".mid";effect.volume=level;sjc_midi_start(&effect);}
}
void volume(int value){
 level=clamp(value,0,100);savePreferences();
 if(samples)SDL_SetAudioStreamGain(samples,level*.008f);
 if(!level){sjc_midi_stop(&effect);music(song);}else if(!sjc_midi_playing(&tune))music(song);
 else tune.volume=level*2/3;
}
void startSound(){
 SDL_AudioSpec pcm{SDL_AUDIO_S16,1,16000};
 if(SDL_InitSubSystem(SDL_INIT_AUDIO))samples=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&pcm,nullptr,nullptr);
 if(samples)SDL_ResumeAudioStreamDevice(samples);
 audioReady=true;music(1);
 if(probe)cerr<<"Audio output: MIDI "<<(sjc_midi_out!=nullptr)<<" PCM "<<(samples!=nullptr)<<endl;
}
void closeGame(){
 if(audioReady){sjc_midi_stop(&tune);sjc_midi_stop(&effect);}
 if(samples)SDL_DestroyAudioStream(samples);
 ExitProcess(0);
}
