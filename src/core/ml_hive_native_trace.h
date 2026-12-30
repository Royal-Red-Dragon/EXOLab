#ifndef EXOLAB_ML_HIVE_NATIVE_TRACE_H
#define EXOLAB_ML_HIVE_NATIVE_TRACE_H

enum { ML_HIVE_NATIVE_THROW_RVA=0xa9476a, ML_HIVE_REQUEST_RVA=0xfdc122 };
static unsigned ml_hive_native_samples[2];
static int ml_hive_native_code_logged;

static void ml_hive_native_trace_reset(void){
 ml_hive_native_samples[0]=ml_hive_native_samples[1]=0;
}

/* Keep captures in game.dll and start at validated function entry points. */
static void ml_hive_trace_helper(HfMod *mod,uintptr_t base,size_t size,uintptr_t rva,const char *label){
 enum { BYTES=512, ROW=32 };
 const HfApi *api=HF_API(mod);
 if(rva>=size || size-rva<BYTES)return;
 uint8_t code[BYTES];
 if(api->read(base+rva,code,sizeof code))return;
 static const char hex[]="0123456789abcdef";
 for(unsigned i=0;i<sizeof code;i+=ROW){
  char encoded[2*ROW+1];
  for(unsigned j=0;j<ROW;j++){
   encoded[2*j]=hex[code[i+j]>>4];
   encoded[2*j+1]=hex[code[i+j]&15];
  }
  encoded[2*ROW]=0;
  api->log(mod,"EXOLAB HIVE HELPER: block=%s entry=%llx code=%llx bytes=%s",
           label,(unsigned long long)rva,(unsigned long long)(rva+i),encoded);
 }
}

static void ml_hive_trace_native_helpers(HfMod *mod,uintptr_t base,size_t size){
 /* Each call site below is a decoded direct call from the v0.14.137 trace.
  * Capture a callee only if the live call still resolves to that address. */
 static const struct { uintptr_t caller,callee; const char *label; } calls[]={
  {0xa94c7f,0x9ab950,"post_spawn_1"},
  {0xa94cb5,0xb7d530,"post_spawn_2"},
  {0xa94cc9,0xbeb660,"post_spawn_3"},
  {0x42728e,0x5a2e80,"pre_1227_1"},
  {0x427298,0x4c0e20,"pre_1227_2"},
  {0x4272ad,0x61dde0,"pre_1227_3"}
 };
 const HfApi *api=HF_API(mod);
 for(unsigned i=0;i<sizeof calls/sizeof calls[0];i++){
  const uintptr_t caller=calls[i].caller;
  uint8_t instruction[5];
  int32_t displacement;
  if(caller>=size || size-caller<sizeof instruction ||
     api->read(base+caller,instruction,sizeof instruction) || instruction[0]!=0xe8)continue;
  __builtin_memcpy(&displacement,instruction+1,sizeof displacement);
  if((int64_t)caller+(int64_t)sizeof instruction+displacement!=(int64_t)calls[i].callee)continue;
  ml_hive_trace_helper(mod,base,size,calls[i].callee,calls[i].label);
 }
}

/* Log only presence for the undocumented trailing arguments and header
 * words. These may be pointers. Never treat them as launch data or dereference them. */
static unsigned ml_hive_trace_word(const HfApi *api,uintptr_t address){
 uint64_t word=0;
 if(api->read(address,&word,sizeof word))return 2;
 return word!=0;
}

static void ml_hive_trace_spawn_input(HfMod *mod,uint32_t entity,const uint8_t *info,
                                      uintptr_t caller,uint64_t s5,uint64_t s6){
 const HfApi *api=HF_API(mod);
 if(!info || ml_coop_role!=HF_SESSION_SOLO || api->game_state(mod)!=HF_STATE_MISSION ||
    !api->build_id || !ml_equal(api->build_id(),"25480438"))return;
 size_t size=0;
 const uintptr_t base=api->module_base("game.dll",&size);
 if(!base || caller<base || caller-base>=size)return;
 const uintptr_t rva=caller-base;
 if(rva!=ML_HIVE_NATIVE_THROW_RVA && rva!=ML_HIVE_REQUEST_RVA)return;
 const unsigned path=rva==ML_HIVE_REQUEST_RVA;
 if(ml_hive_native_samples[path]>=2)return;

 const uintptr_t header=(uintptr_t)info;
 uint8_t authority=0;
 uint32_t network=0;
 float pose[16];
 if(api->read(header,&authority,sizeof authority) || authority!=1 ||
    api->read(header+4,&network,sizeof network))return;
 int pose_read=!api->read(header+8,pose,sizeof pose);
 if(pose_read)for(unsigned i=0;i<16;i++){
  if(!(pose[i]>=-10000.f && pose[i]<=10000.f)){pose_read=0;break;}
 }
 ++ml_hive_native_samples[path];
 api->log(mod,"EXOLAB HIVE INPUT: path=%s entity=%u net=%u s5=%d s6=%d word48=%u word50=%u pose=%d",
          path?"hive":"native",entity,network,s5!=0,s6!=0,
          ml_hive_trace_word(api,header+0x48),ml_hive_trace_word(api,header+0x50),pose_read);
 if(pose_read)
  api->log(mod,"EXOLAB HIVE INPUT: entity=%u pose=(%.3f,%.3f,%.3f,%.3f)/(%.3f,%.3f,%.3f,%.3f)/(%.3f,%.3f,%.3f,%.3f)/(%.3f,%.3f,%.3f,%.3f)",
           entity,pose[0],pose[1],pose[2],pose[3],pose[4],pose[5],pose[6],pose[7],
           pose[8],pose[9],pose[10],pose[11],pose[12],pose[13],pose[14],pose[15]);
 if(!path && !ml_hive_native_code_logged){
  ml_hive_native_code_logged=1;
  ml_hive_trace_native_helpers(mod,base,size);
 }
}
#endif
