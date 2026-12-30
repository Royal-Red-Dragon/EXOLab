/* EXO-45S v0.6.1x: isolated, OPT-IN stock particle experiment.
 * This file never creates, destroys, or mutates game units/effects.
 * It copies a validated Scout pose and flight state to Lua via a seqlock.
 * Only the Lua Stingray particle API actually creates local visuals.
 */
#ifndef SCOUT_VFX_H
#define SCOUT_VFX_H
#include <stdint.h>
#define SV_PACKAGE "somethinglurks/scout031/stock_jet_particles"
typedef struct SvFrame {
 uint32_t entity,unit,mode,ready;
 float xyz[3],right[2],forward[2],jet[2][3];
 uint32_t jet_mask;
} SvFrame;
static SvFrame sv_frame;
static uint32_t sv_sequence,sv_last_mode,sv_last_entity;
static float sv_poll_timer=1.5f,sv_log_timer=0.f;
static int sv_package_status=-1;
static uint64_t sv_package_id;
/* Called by the Lua update thread. No game reads or SDK calls here. */
HF_MOD_EXPORT int scout_native_vfx_socket_snapshot(SvFrame* dest){
 if(!dest)return 0;
 for(int i=0;i<6;i++){
  uint32_t s1=__atomic_load_n(&sv_sequence,__ATOMIC_ACQUIRE);
  if(s1&1u)continue;
  SvFrame snapshot=sv_frame;
  uint32_t s2=__atomic_load_n(&sv_sequence,__ATOMIC_ACQUIRE);
  if(s1==s2 && !(s2&1u)){
   *dest=snapshot;
   return snapshot.unit!=0u;
  }
 }
 return 0;
}
/* Optional Lua VFX diagnostics, delivered to this mod's native log on the
 * normal game-thread tick. The Lua update callback does not invoke HF APIs. */
static uint32_t sv_lua_diag_seq=0u,sv_lua_diag_code=0u,sv_lua_diag_detail=0u;
static uint32_t sv_lua_diag_seen=0u;
HF_MOD_EXPORT void scout_native_vfx_report(uint32_t code,uint32_t detail){
 __atomic_store_n(&sv_lua_diag_detail,detail,__ATOMIC_RELEASE);
 __atomic_store_n(&sv_lua_diag_code,code,__ATOMIC_RELEASE);
 __atomic_add_fetch(&sv_lua_diag_seq,1u,__ATOMIC_RELEASE);
}
void exolab_coop_scout_remote(HfMod*,unsigned,uint32_t*,uint32_t*);
static SvFrame sv_remote[3];
static uint32_t sv_remote_seq;
static float sv_relay_elapsed;
static uint32_t sv_relay_mode,sv_relay_network;
HF_MOD_EXPORT int scout_native_remote_vfx(unsigned index,SvFrame *out){
 if(index>=3 || !out)return 0;
 const uint32_t before=__atomic_load_n(&sv_remote_seq,__ATOMIC_ACQUIRE);
 if(before&1u)return 0;
 *out=sv_remote[index];
 return before==__atomic_load_n(&sv_remote_seq,__ATOMIC_ACQUIRE) && out->unit!=0;
}
static void sv_fill_pose(HfMod *mod,uint32_t entity,uint32_t unit,SvFrame *out){
   out->entity=entity;
   out->unit=unit;
   static const uint32_t jet_sockets[]={0xddc6ca16u,0xb8cdb85bu};
   for(unsigned i=0;i<2;i++){
    _Alignas(16) float pose[16];
    if(!exolab_rig_socket_pose(mod,unit,jet_sockets[i],pose))continue;
    int valid=1;
    for(unsigned axis=0;axis<3;axis++){
     float position=pose[12+axis];
     if(!(position>=-100000.f && position<=100000.f))valid=0;
     out->jet[i][axis]=position;
    }
    if(valid)out->jet_mask|=1u<<i;
   }
}
/* Each observer owns only its local Wwise voices. The existing Scout
 * heartbeat carries the pilot mode and expires on loss of contact. */
typedef struct {uint32_t entity,unit,mode;} SvJetVoice;
static SvJetVoice sv_remote_voice[3];
static void sv_remote_audio(HfMod *mod,unsigned i,uint32_t entity,uint32_t unit,uint32_t mode){
 SvJetVoice *old=&sv_remote_voice[i];
 if(mode==3)mode=2; /* Ignition and held lift use the same Silo loop. */
 if(old->entity==entity && old->unit==unit && old->mode==mode)return;
 const uint32_t stop=old->mode==1?SJ_EV_BOOST_CUT:old->mode==2?SJ_EV_SILO_LIFT_CUT:
                     old->mode==4?SJ_EV_LIFT_LAUNCH:0;
 if(stop)sj_post(mod,old->entity,old->unit,stop,"remote_jet_stop");
 *old=(SvJetVoice){0};
 const uint32_t start=mode==1?SJ_EV_SILO_BOOST:mode==2?SJ_EV_SILO_LIFT:
                      mode==4?SJ_EV_DESCENT_START:mode==5?SJ_EV_LANDING:0;
 if(start && sj_post(mod,entity,unit,start,"remote_jet_start"))*old=(SvJetVoice){entity,unit,mode};
}
static void sv_update_remote(HfMod *mod,const SvFrame *local,float dt){
 const HfApi *api=HF_API(mod);
 HfSession session={0};
 if(api->session)api->session(mod,&session);
 if(session.role!=HF_SESSION_SOLO && api->send){
  sv_relay_elapsed+=dt;
  if(local->mode!=sv_relay_mode || (local->mode && sv_relay_elapsed>=.2f)){
   HfFn_EntityToNetwork network=hf_fn_EntityToNetwork(mod);
   const uint32_t id=local->entity && network?network(local->entity):sv_relay_network;
   if(id<0x7fffu){
    const uint32_t message[]={0x45587402u,id,local->mode};
    if(!api->send(mod,HF_TO_ALL,message,sizeof message)){
     sv_relay_mode=local->mode;
     sv_relay_network=id;
     sv_relay_elapsed=0.f;
    }
   }
  }
 }
 SvFrame remote[3]={{0}};
 const int mission=session.role!=HF_SESSION_SOLO && api->game_state(mod)==HF_STATE_MISSION;
 for(unsigned i=0;i<3;i++){
  uint32_t entity=0,mode=0,unit=0;
  if(mission)exolab_coop_scout_remote(mod,i,&entity,&mode);
  if(entity && entity!=local->entity && scout_entity_unit(mod,entity,&unit)){
   sv_remote_audio(mod,i,entity,unit,mode);
   if(local->ready && scout_root_xyz(mod,unit,remote[i].xyz) &&
      jt_root_basis(mod,unit,remote[i].right,remote[i].forward)){
    sv_fill_pose(mod,entity,unit,&remote[i]);
    remote[i].ready=1;remote[i].mode=mode;
   }
  }else sv_remote_audio(mod,i,0,0,0);
 }
 __atomic_add_fetch(&sv_remote_seq,1u,__ATOMIC_ACQ_REL);
 __builtin_memcpy(sv_remote,remote,sizeof remote);
 __atomic_add_fetch(&sv_remote_seq,1u,__ATOMIC_RELEASE);
}
static void sv_tick(HfMod* mod,float dt,void* unused){
 (void)unused;
 if(dt<=0.f||dt>.3f)return;
 uint32_t diag_seq=__atomic_load_n(&sv_lua_diag_seq,__ATOMIC_ACQUIRE);
 if(diag_seq!=sv_lua_diag_seen){
  sv_lua_diag_seen=diag_seq;
  uint32_t code=__atomic_load_n(&sv_lua_diag_code,__ATOMIC_ACQUIRE);
  uint32_t detail=__atomic_load_n(&sv_lua_diag_detail,__ATOMIC_ACQUIRE);
  HF_API(mod)->log(mod,"EXOLAB SCOUT VFX LUA DIAG: code=%u detail=%u seq=%u",
   code,detail,diag_seq);
 }
 sv_poll_timer+=dt;
 if(sv_package_status!=HF_PACKAGE_RESIDENT && sv_poll_timer>=1.5f){
  sv_poll_timer=0.f;
  if(!sv_package_id)sv_package_id=HF_API(mod)->resource_hash(SV_PACKAGE);
  int status=HF_API(mod)->load_package(mod,sv_package_id);
  if(status!=sv_package_status){
   HF_API(mod)->log(mod,"EXOLAB SCOUT VFX BANK: id=%016llx state=%d",(unsigned long long)sv_package_id,status);
   sv_package_status=status;
  }
 }
 SvFrame next={0};
 next.ready=sv_package_status==HF_PACKAGE_RESIDENT?1u:0u;
 if(nm_current>=0 && nm_current<NR_MAX && nm_heartbeat_age<.30f){
  int slot=nm_current;
  NmState* n=&nm_states[slot];
  JtState* j=&jt_state[slot];
  if(n->initialized && n->entity && n->unit &&
     nr_scouts[slot].entity==n->entity &&
     nm_resolve(mod,n->entity,n->unit) &&
     scout_root_xyz(mod,n->unit,next.xyz) &&
     jt_root_basis(mod,n->unit,next.right,next.forward)){
   sv_fill_pose(mod,n->entity,n->unit,&next);
   /* 1 dodge burst, 2 initial lift, 3 held burn,
    * 4 fuel-free descent, 5 landing transient, 0 idle. */
   if(j->active && j->entity==n->entity && j->unit==n->unit){
    if(j->dodge_mode){
     if(j->age<.48f)next.mode=1u;
     else if(sj_audio[slot].descent_layer && !j->dodge_descent_finished)next.mode=4u;
    }
    else if(j->jet_burning){next.mode=3u;}
    else if(sj_audio[slot].descent_layer){next.mode=4u;}
    else if(j->age<.32f){next.mode=2u;}
   }else if(j->recover>.03f){next.mode=5u;}
  }
 }
 __atomic_add_fetch(&sv_sequence,1u,__ATOMIC_ACQ_REL);
 sv_frame=next;
 __atomic_add_fetch(&sv_sequence,1u,__ATOMIC_RELEASE);
 sv_update_remote(mod,&next,dt);
 if(next.mode!=sv_last_mode || (next.entity!=sv_last_entity && next.mode)){
  HF_API(mod)->log(mod,"EXOLAB SCOUT VFX MODE: entity=%u unit=%u mode=%u ready=%u pos=(%.2f,%.2f,%.2f)",
   next.entity,next.unit,next.mode,next.ready,(double)next.xyz[0],(double)next.xyz[1],(double)next.xyz[2]);
  sv_last_mode=next.mode;sv_last_entity=next.entity;
 }

}
#endif
