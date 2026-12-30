#ifndef EXOLAB_ML_BINDINGS_H
#define EXOLAB_ML_BINDINGS_H
#include "ml_bindings_api.h"

/* Vanilla Plus Megapack 0.2.7, native Mod Bindings Menu v1. */
typedef struct MlMbmSpec {
 const char *label;
 uint32_t label_id,padding;
 const char *category;
 uint32_t slot,backend;
} MlMbmSpec;
typedef struct MlMbmApi {
 uint32_t version,size,capacity,padding;
 int32_t (*register_binding)(const char *id,const MlMbmSpec *spec,const char **error);
 int32_t (*is_down)(const char *id);
 int32_t (*binding_info)(const char *id,void *out);
 uint32_t (*revision)(void);
 int32_t (*ready)(void);
} MlMbmApi;
typedef const MlMbmApi *(*MlMbmGet)(uint32_t version);

static const struct {
 const char *id,*label,*key_name;
 int key;
} ml_bindings[ML_BIND_COUNT]={
 {"somethinglurks.exolab.menu","Open EXOLab (default unbound)",NULL,0},
 {"somethinglurks.exolab.sprint","Sprint (default Left Shift)","LEFT SHIFT",0xa0},
 {"somethinglurks.exolab.jump_jets","Jump-Jets (default Space)","SPACE",0x20},
 {"somethinglurks.exolab.tertiary","Fire Tertiary Weapons (default Space)","SPACE",0x20},
 {"somethinglurks.exolab.support","Use Support Utility (default G)","G",'G'},
 {"somethinglurks.exolab.auxiliary","Use Auxiliary Utility (default T)","T",'T'},
 {"somethinglurks.exolab.horn","Horn (default H)","H",'H'},
 {"somethinglurks.exolab.camera.freelook","Freelook (hold, default Left Alt)","LEFT ALT",0xa4},
 {"somethinglurks.exolab.camera.optics","Toggle Optics View (default B)","B",'B'},
 {"somethinglurks.exolab.arm.left.secondary","Left Arm Secondary (default 1)","1",'1'},
 {"somethinglurks.exolab.arm.right.secondary","Right Arm Secondary (default 2)","2",'2'},
};
static const MlMbmApi *ml_mbm;
static void *ml_mbm_dll;
static uintptr_t ml_mbm_game,ml_mbm_buckets;
static uint32_t ml_mbm_registered,ml_mbm_revision;
static uint32_t ml_mbm_codes[ML_BIND_COUNT],ml_mbm_mapped;
static uintptr_t ml_mbm_rows[ML_BIND_COUNT];
static uint32_t ml_binding_down_mask,ml_binding_remap_mask;
static float ml_mbm_retry,ml_mbm_refresh;
static char ml_mbm_ini[256*1024+1];
enum {ML_MBM_RECORD_COUNT=256,ML_MBM_RECORD_BYTES=328,ML_MBM_BATCH=16};
static uint8_t ml_mbm_batch[ML_MBM_BATCH*ML_MBM_RECORD_BYTES];

HF_MOD_EXPORT int exolab_binding_down(unsigned binding){
 return binding<ML_BIND_COUNT &&
        (__atomic_load_n(&ml_binding_down_mask,__ATOMIC_ACQUIRE)&(1u<<binding))!=0;
}

static const char *ml_binding_hint(MlBinding binding){
 return (__atomic_load_n(&ml_binding_remap_mask,__ATOMIC_ACQUIRE)&(1u<<binding))?
        NULL:ml_bindings[binding].key_name;
}

static unsigned ml_mbm_number(char **at){
 unsigned n=0;
 for(;**at>='0' && **at<='9';++*at){
  if(n<10000000u)n=n*10u+(unsigned)(**at-'0');
 }
 return n;
}

static void ml_mbm_parse_assignments(char *line,uint32_t codes[ML_BIND_COUNT]){
 int in_bindings=0;
 while(*line){
  char *end=line;
  while(*end && *end!='\n')end++;
  char *next=*end?end+1:end;
  while(end>line && (end[-1]=='\r'||end[-1]==' '||end[-1]=='\t'))end--;
  *end=0;
  while(*line==' '||*line=='\t')line++;
  if(*line=='[')in_bindings=ml_equal(line,"[mod_bindings_menu]");
  if(in_bindings && line[0]=='a' && line[1]=='u' && line[2]=='t' && line[3]=='o' && line[4]=='.'){
   char *at=line+5;
   unsigned group=ml_mbm_number(&at);
   if(*at==':'){
    at++;
    unsigned action=ml_mbm_number(&at);
    while(*at==' '||*at=='\t')at++;
    if(*at=='=' && group>0 && group<32 && action<97){
     at++;
     while(*at==' '||*at=='\t')at++;
     ml_mbm_number(&at); /* assignment's last-seen session */
     while(*at==' '||*at=='\t')at++;
     for(unsigned i=0;i<ML_BIND_COUNT;i++)
      if(ml_equal(at,ml_bindings[i].id))codes[i]=(group<<16)|action;
    }
   }
  }
  line=next;
 }
}

static void ml_mbm_assignments(void){
 char path[ML_PATH];
 unsigned long length=GetEnvironmentVariableA("LOCALAPPDATA",path,sizeof path);
 const char suffix[]="\\CowboyBingus\\VanillaPlusMegapack\\settings.ini";
 if(!length || length+sizeof suffix>sizeof path)return;
 ml_cat(path,sizeof path,suffix);
 if(ml_read_file(path,ml_mbm_ini,sizeof ml_mbm_ini)<=0)return;
 uint32_t codes[ML_BIND_COUNT]={0};
 ml_mbm_parse_assignments(ml_mbm_ini,codes);
 for(unsigned i=0;i<ML_BIND_COUNT;i++){
  if(ml_mbm_codes[i]==codes[i])continue;
  ml_mbm_codes[i]=codes[i];
  ml_mbm_rows[i]=0;
  ml_mbm_mapped&=~(1u<<i);
 }
}

/* API v1 says whether a binding is down, but 0 also means unassigned.
 * Read only the validated live mapping count for the rows assigned to us.
 * This lets an assigned key replace the fallback even when it is released. */
static void ml_mbm_mapping_counts(const HfApi *api){
 uintptr_t owner=0,buckets=0;
 uint32_t count=0;
 if(!ml_mbm_game || api->read(ml_mbm_game+0x347cf18u,&owner,8) || !owner ||
    api->read(owner+686800u,&buckets,8) || !buckets ||
    api->read(owner+686808u,&count,4) || count!=ML_MBM_RECORD_COUNT)return;
 if(buckets!=ml_mbm_buckets){
  ml_mbm_buckets=buckets;
  for(unsigned i=0;i<ML_BIND_COUNT;i++)ml_mbm_rows[i]=0;
 }
 int need_index=0;
 for(unsigned i=0;i<ML_BIND_COUNT;i++)
  if(ml_mbm_codes[i] && !ml_mbm_rows[i])need_index=1;
 if(need_index){
  for(unsigned row=0;row<ML_MBM_RECORD_COUNT;row+=ML_MBM_BATCH){
   uintptr_t base=buckets+row*ML_MBM_RECORD_BYTES;
   if(api->read(base,ml_mbm_batch,sizeof ml_mbm_batch))break;
   for(unsigned r=0;r<ML_MBM_BATCH;r++){
    uint32_t code;
    __builtin_memcpy(&code,ml_mbm_batch+r*ML_MBM_RECORD_BYTES,sizeof code);
    if(!code)continue;
    for(unsigned i=0;i<ML_BIND_COUNT;i++)
     if(code==ml_mbm_codes[i])ml_mbm_rows[i]=base+r*ML_MBM_RECORD_BYTES;
   }
  }
 }
 for(unsigned i=0;i<ML_BIND_COUNT;i++){
  uintptr_t row=ml_mbm_rows[i];
  uint32_t header[2];
  if(!row)continue;
  if(api->read(row,header,sizeof header) || header[0]!=ml_mbm_codes[i] || header[1]>16){
   ml_mbm_rows[i]=0;
   continue;
  }
  if(header[1])ml_mbm_mapped|=1u<<i;
  else ml_mbm_mapped&=~(1u<<i);
 }
}

static void ml_mbm_connect(const HfApi *api){
 if(!ml_mbm){
  void *dll=GetModuleHandleA("vanilla_plus_megapack.dll");
  MlMbmGet get=dll?(MlMbmGet)GetProcAddress(dll,"vpm_mbm_api"):NULL;
  const MlMbmApi *provider=get?get(1u):NULL;
  if(provider && provider->version==1 && provider->size>=sizeof *provider &&
     provider->register_binding && provider->is_down && provider->revision && provider->ready)
   {ml_mbm=provider;ml_mbm_dll=dll;}
 }
 if(ml_mbm && !ml_mbm_game && api->size>=offsetof(HfApi,code_matches)+sizeof api->code_matches && api->code_matches){
  size_t size=0;
  uintptr_t game=api->module_base("game.dll",&size);
  if(game && size>=0x347cf20u &&
     api->code_matches(game+0x1812940u,"48 8B C4 53 41 56 48 81 EC D8 00 00 00"))
   ml_mbm_game=game;
 }
}

static void ml_bindings_tick(HfMod *mod,float dt){
 const HfApi *api=HF_API(mod);
 if(ml_mbm && GetModuleHandleA("vanilla_plus_megapack.dll")!=ml_mbm_dll){
  ml_mbm=NULL;
  ml_mbm_registered=ml_mbm_mapped=0;
  ml_mbm_retry=0.f;
 }
 if(ml_mbm && !ml_mbm->ready())ml_mbm_registered=0;
 ml_mbm_retry-=dt;
 if(ml_mbm_retry<=0.f){
  ml_mbm_retry=1.f;
  ml_mbm_connect(api);
  if(ml_mbm && ml_mbm_game && ml_mbm->ready()){
   for(unsigned i=0;i<ML_BIND_COUNT;i++){
    if(ml_mbm_registered&(1u<<i))continue;
    MlMbmSpec spec={.label=ml_bindings[i].label,.category="EXOLab",.backend=1};
    if(ml_mbm->register_binding(ml_bindings[i].id,&spec,NULL)==1)
     ml_mbm_registered|=1u<<i;
   }
  }
 }
 int ready=ml_mbm && ml_mbm_game && ml_mbm->ready() && ml_mbm_registered;
 if(ready){
  uint32_t revision=ml_mbm->revision();
  ml_mbm_refresh-=dt;
  if(revision!=ml_mbm_revision || ml_mbm_refresh<=0.f){
   ml_mbm_revision=revision;
   ml_mbm_refresh=1.f;
   ml_mbm_assignments();
  }
  ml_mbm_mapping_counts(api);
 }
 uint32_t mapped=ready?ml_mbm_mapped&ml_mbm_registered:0,down=0;
 unsigned long process=0;
 void *window=ml_horn_foreground?ml_horn_foreground():NULL;
 if(window && ml_horn_window_process && ml_horn_window_process(window,&process) &&
    process==GetCurrentProcessId()){
  for(unsigned i=0;i<ML_BIND_COUNT;i++){
   unsigned bit=1u<<i;
   int pressed;
   if(i==ML_BIND_MENU)
    pressed=ready && (ml_mbm_registered&bit) && ml_mbm->is_down(ml_bindings[i].id)==1;
   else
    pressed=(mapped&bit)?ml_mbm->is_down(ml_bindings[i].id)==1:
     g_smoke_key_query && (g_smoke_key_query(ml_bindings[i].key)&0x8000);
   if(pressed)down|=bit;
  }
 }
 __atomic_store_n(&ml_binding_remap_mask,mapped,__ATOMIC_RELEASE);
 __atomic_store_n(&ml_binding_down_mask,down,__ATOMIC_RELEASE);
}
#endif

