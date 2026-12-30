#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <stdint.h>
#include "ml_pilot_audio.h"

typedef struct MlPilotVoice {
 char *pcm;
 DWORD bytes;
 WAVEFORMATEX format;
 WAVEHDR buffer;
 HWAVEOUT output;
 int prepared,stopping;
} MlPilotVoice;
static MlPilotVoice ml_pilot_voices[ML_CUE_COUNT];
enum {ML_AUDIO_STOP=1,ML_AUDIO_PLAY,ML_AUDIO_LOOP};
static volatile LONG ml_pilot_audio_pending[ML_CUE_COUNT];
static HANDLE ml_pilot_audio_event;

static uint32_t ml_wave_u32(const unsigned char *bytes){
 return (uint32_t)bytes[0]|(uint32_t)bytes[1]<<8|(uint32_t)bytes[2]<<16|(uint32_t)bytes[3]<<24;
}
static uint16_t ml_wave_u16(const unsigned char *bytes){
 return (uint16_t)(bytes[0]|bytes[1]<<8);
}

int ml_pilot_audio_load(MlPilotCue cue,const char *path){
 MlPilotVoice *voice=&ml_pilot_voices[cue];
 if(voice->pcm)return 1;
 HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(file==INVALID_HANDLE_VALUE)return 0;
 /* Skip padded metadata chunks between PCM fmt and data. */
 unsigned char header[44];
 DWORD got=0;
 LARGE_INTEGER size;
 int ok=GetFileSizeEx(file,&size) && ReadFile(file,header,sizeof header,&got,NULL) &&
        got==sizeof header && ml_wave_u32(header)==0x46464952u &&
        ml_wave_u32(header+8)==0x45564157u && ml_wave_u32(header+12)==0x20746d66u &&
        ml_wave_u32(header+16)==16u && ml_wave_u16(header+20)==WAVE_FORMAT_PCM &&
        ml_wave_u16(header+34)==16u;
 uint64_t offset=44;
 while(ok && ml_wave_u32(header+36)!=0x61746164u){
  DWORD skip=ml_wave_u32(header+40);
  offset+=(uint64_t)skip+(skip&1u)+8;
  LARGE_INTEGER pos;pos.QuadPart=offset-8;
  ok=offset<=(uint64_t)size.QuadPart && offset<=33554432 &&
     SetFilePointerEx(file,pos,NULL,FILE_BEGIN) &&
     ReadFile(file,header+36,8,&got,NULL) && got==8;
 }
 if(ok){
  DWORD bytes=ml_wave_u32(header+40),rate=ml_wave_u32(header+24);
  WORD channels=ml_wave_u16(header+22),alignment=(WORD)(2u*channels);
  ok=(channels==1 || channels==2) && rate>=8000 && rate<=96000 &&
     bytes>0 && bytes<=32u*1024u*1024u && (uint64_t)size.QuadPart>=offset+bytes &&
     bytes%alignment==0 && ml_wave_u16(header+32)==alignment &&
     ml_wave_u32(header+28)==rate*alignment;
  if(ok){
   char *samples=VirtualAlloc(NULL,bytes,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
   ok=samples && ReadFile(file,samples,bytes,&got,NULL) && got==bytes;
   if(ok){
    voice->pcm=samples;
    voice->bytes=bytes;
    voice->format=(WAVEFORMATEX){WAVE_FORMAT_PCM,channels,rate,rate*alignment,alignment,16,0};
   }else if(samples)VirtualFree(samples,0,MEM_RELEASE);
  }
 }
 CloseHandle(file);
 return ok;
}

static void ml_pilot_audio_close(MlPilotVoice *voice){
 if(!voice->output)return;
 if(voice->prepared){
  if(waveOutUnprepareHeader(voice->output,&voice->buffer,sizeof voice->buffer)!=MMSYSERR_NOERROR)return;
  voice->prepared=0;
 }
 if(waveOutClose(voice->output)==MMSYSERR_NOERROR){
  voice->output=NULL;
  voice->stopping=0;
 }
}
static void ml_pilot_voice_stop(MlPilotCue cue){
 MlPilotVoice *voice=&ml_pilot_voices[cue];
 if(!voice->output)return;
 voice->stopping=1;
 if(voice->prepared)waveOutReset(voice->output);
 ml_pilot_audio_close(voice);
}
static void ml_pilot_voice_poll(void){
 for(unsigned i=0;i<ML_CUE_COUNT;i++){
  MlPilotVoice *voice=&ml_pilot_voices[i];
  if(!voice->output)continue;
  if(voice->stopping)ml_pilot_voice_stop((MlPilotCue)i);
  else if(((volatile WAVEHDR*)&voice->buffer)->dwFlags&WHDR_DONE)
   ml_pilot_audio_close(voice);
 }
}
static void ml_pilot_voice_start(MlPilotCue cue,int loop){
 MlPilotVoice *voice=&ml_pilot_voices[cue];
 if(!voice->pcm)return;
 ml_pilot_voice_stop(cue);
 if(voice->output)return;
 HWAVEOUT output=NULL;
 if(waveOutOpen(&output,WAVE_MAPPER,&voice->format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return;
 voice->output=output;
 voice->buffer=(WAVEHDR){.lpData=voice->pcm,.dwBufferLength=voice->bytes};
 if(waveOutPrepareHeader(voice->output,&voice->buffer,sizeof voice->buffer)==MMSYSERR_NOERROR){
  voice->prepared=1;
  if(loop){
   voice->buffer.dwFlags|=WHDR_BEGINLOOP|WHDR_ENDLOOP;
   voice->buffer.dwLoops=UINT32_MAX;
  }
  if(waveOutWrite(voice->output,&voice->buffer,sizeof voice->buffer)==MMSYSERR_NOERROR)return;
 }
 ml_pilot_voice_stop(cue);
}

/* Driver calls can wait on audio callbacks. A stalled device must never stall
 * the game thread at a warning, overheat, or pilot exit transition. */
static DWORD WINAPI ml_pilot_audio_worker(LPVOID event){
 for(;;){
  WaitForSingleObject(event,20);
  for(unsigned i=0;i<ML_CUE_COUNT;i++){
   const LONG act=InterlockedExchange(&ml_pilot_audio_pending[i],0);
   if(act==ML_AUDIO_STOP)ml_pilot_voice_stop((MlPilotCue)i);
   else if(act)ml_pilot_voice_start((MlPilotCue)i,act==ML_AUDIO_LOOP);
  }
  ml_pilot_voice_poll();
 }
}

int ml_pilot_audio_initialize(void){
 if(ml_pilot_audio_event)return 1;
 HANDLE event=CreateEventA(NULL,FALSE,FALSE,NULL);
 if(!event)return 0;
 HANDLE worker=CreateThread(NULL,0,ml_pilot_audio_worker,event,0,NULL);
 if(!worker){
  CloseHandle(event);
  return 0;
 }
 CloseHandle(worker);
 ml_pilot_audio_event=event;
 return 1;
}
static void ml_pilot_audio_post(MlPilotCue cue,LONG command){
 if(!ml_pilot_audio_event)return;
 InterlockedExchange(&ml_pilot_audio_pending[cue],command);
 SetEvent(ml_pilot_audio_event);
}
void ml_pilot_audio_start(MlPilotCue cue,int loop){
 ml_pilot_audio_post(cue,loop?ML_AUDIO_LOOP:ML_AUDIO_PLAY);
}
void ml_pilot_audio_stop(MlPilotCue cue){
 ml_pilot_audio_post(cue,ML_AUDIO_STOP);
}
