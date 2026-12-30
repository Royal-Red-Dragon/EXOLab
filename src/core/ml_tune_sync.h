#pragma once
/* HellForge accepts writes only from the lobby host. Publish the manifest
   last. Its owner rejects stale rows on migration, its checksum detects
   partially replicated snapshots (including right after hotjoin). */
#define TUNE_SHARE UINT64_C(0x45584f54554e0200)
typedef struct {uint64_t host;uint32_t count,checksum;} TuneManifest;
_Static_assert(sizeof(MlTune)==110,"wire format changed");
static uint32_t tune_checksum(const MlTuneFile*f){
 const unsigned char *p=(const unsigned char*)f->rows;
 uint32_t h=2166136261u;
 for(unsigned i=0;i<f->count*sizeof(MlTune);i++)h=(h^p[i])*16777619u;
 return h;
}
static TuneManifest tune_manifest(uint64_t host,const MlTuneFile*f){
 return (TuneManifest){host,f->count,tune_checksum(f)};
}
static int tune_publish(HfMod*mod,TuneManifest m,const MlTuneFile*f){
 const HfApi *api=HF_API(mod);
 if(!m.host || !api->share_set)return 0;
 const unsigned char *data=(const unsigned char*)f->rows;
 for(unsigned i=0;i<m.count*2;i++)
  if(api->share_set(mod,TUNE_SHARE+1+i,data+i*55,55))return 0;
 return !api->share_set(mod,TUNE_SHARE,&m,sizeof m);
}
static int tune_receive(HfMod*mod,TuneManifest m,MlTuneFile*f){
 if(!m.host || m.count>192)return 0;
 f->version=1;f->count=m.count;
 unsigned char *data=(unsigned char*)f->rows;
 for(unsigned i=0;i<m.count*2;i++)
  if(HF_API(mod)->share_get(mod,TUNE_SHARE+1+i,data+i*55,55)!=55)return 0;
 if(!tune_valid(f,8+m.count*sizeof(MlTune)) || tune_checksum(f)!=m.checksum)return 0;
 for(unsigned i=0;i<m.count;i++)if(tune_key(f->rows[i].id)!=f->rows[i].id)return 0;
 return 1;
}
enum {TUNE_LOCAL,TUNE_WAIT,TUNE_GUEST};
static unsigned tune_state,tune_lock;
static int tune_activate(HfMod*mod,const MlTuneFile*f,unsigned state){
 if(__atomic_exchange_n(&tune_lock,1u,__ATOMIC_ACQUIRE))return 0;
 tune_live=*f;
 __atomic_store_n(&tune_state,state,__ATOMIC_RELEASE);
 __atomic_store_n(&tune_lock,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&g_native_refresh,1u,__ATOMIC_RELEASE);
 ml_external_stats_dirty();
 HF_API(mod)->log(mod,"EXOLAB TUNING: %s entries=%u",state==TUNE_LOCAL?"personal":state==TUNE_WAIT?"waiting for host":"host override",f->count);
 return 1;
}
static void tune_session(HfMod*mod,unsigned role,uint64_t peer,unsigned version,float dt){
 static unsigned previous,revision;
 static uint64_t owner;
 static float poll;
 static TuneManifest current;
 static MlTuneFile pending;
 static const MlTuneFile empty={.version=1};
 const HfApi *api=HF_API(mod);
 int changed=role!=previous || peer!=owner || revision!=version;
 if(changed){current=(TuneManifest){0};previous=role;owner=peer;revision=version;poll=0;}
 unsigned state=__atomic_load_n(&tune_state,__ATOMIC_ACQUIRE);
 if(role!=HF_SESSION_JOINER && state!=TUNE_LOCAL)tune_activate(mod,&tune_personal,TUNE_LOCAL);
 if(!changed && (poll-=dt)>0)return;
 poll=.25f;
 TuneManifest m={0};
 int found=peer && api->share_get && api->share_get(mod,TUNE_SHARE,&m,sizeof m)==sizeof m && m.host==peer;
 if(role==HF_SESSION_HOST){
  if(!peer)return;
  if(!current.host)current=tune_manifest(peer,&tune_personal);
  if(!found || __builtin_memcmp(&current,&m,sizeof m))tune_publish(mod,current,&tune_personal);
  poll=1.f;
 }else if(role==HF_SESSION_JOINER){
  if(found && state==TUNE_GUEST && !__builtin_memcmp(&m,&current,sizeof m))return;
  if(found && tune_receive(mod,m,&pending)){
   if(tune_activate(mod,&pending,TUNE_GUEST))current=m;
   else poll=0;
  }else if(state!=TUNE_WAIT)tune_activate(mod,&empty,TUNE_WAIT);
 }
}
