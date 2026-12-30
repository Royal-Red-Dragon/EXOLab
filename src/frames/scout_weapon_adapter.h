/* Scout v0.6.8 / Mech Lab v0.7 private ten-attachment arsenal adapter.
 * All ten selectable arm attachments have their OWN entity identities and
 * applicable component records in Mech Lab (shield: Health; flak: rounds feed). Vanilla arm entities are READ ONLY.
 * Previously saved v0.5 autocannon equipment IDs still resolve unchanged.
 * No live detach, unverified node writes, or mutation of original weapons. */
#ifndef SCOUT_WEAPON_ADAPTER_H
#define SCOUT_WEAPON_ADAPTER_H
#include <stdint.h>
#include "../core/ml_arsenal_api.h"
typedef const MlArsenalApi* (*ScMlGetArsenal)(uint32_t);
static const MlArsenalApi*sc_w_api;
static uint64_t sc_w_current[EXOLAB_SQUAD_SIZE][5];
static int sc_w_slot_ready[EXOLAB_SQUAD_SIZE];
static int sc_w_right=-1,sc_w_left=-1,sc_w_ready=0,sc_w_initialized=0;
static int sc_w_error_reported=0;
static float sc_w_retry[EXOLAB_SQUAD_SIZE];
static uint32_t sc_w_node(const HfMount *m,int n){
 if(!m||n<0||n>4)return 0;
 switch(n){case 0:return m->slot0_attach_node;case 1:return m->slot1_attach_node;
 case 2:return m->slot2_attach_node;case 3:return m->slot3_attach_node;
 default:return m->slot4_attach_node;}
}
static uint64_t sc_w_slot(const HfMount *m,int n){
 if(!m||n<0||n>4)return 0;
 switch(n){case 0:return m->slot0_entity;case 1:return m->slot1_entity;
 case 2:return m->slot2_entity;case 3:return m->slot3_entity;
 default:return m->slot4_entity;}
}
static HfField sc_w_field(int n){
 switch(n){
 case 0:return HF_LITERAL(HfField) HF_FIELD(Mount,slot0_entity);
 case 1:return HF_LITERAL(HfField) HF_FIELD(Mount,slot1_entity);
 case 2:return HF_LITERAL(HfField) HF_FIELD(Mount,slot2_entity);
 case 3:return HF_LITERAL(HfField) HF_FIELD(Mount,slot3_entity);
 default:return HF_LITERAL(HfField) HF_FIELD(Mount,slot4_entity);
 }
}
#include "scout_auto_turret.h"
static void sc_w_entities_ready(HfMod *mod){
 const HfApi*a=HF_API(mod);
 const HfMount*patriot=hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfMount);
 sc_w_ready=0;
 sc_w_left=0;sc_w_right=1;
 __builtin_memset(sc_w_slot_ready,0,sizeof sc_w_slot_ready);
 const unsigned verified=frame_registration_state();
 for(unsigned player=0;player<EXOLAB_SQUAD_SIZE;player++){
  if(!(verified&(1u<<player)))continue;
  const HfMount *own=hf_record(mod,frame_chassis[player],HfMount);
  if(!own || own==patriot)continue;
  for(int i=0;i<5;i++)sc_w_current[player][i]=sc_w_slot(own,i);
  sc_w_slot_ready[player]=sc_w_ready=1;
  sc_auto_entities_ready(mod,own,player);
 }
 if(sc_w_ready)a->log(mod,"EXOLAB SCOUT WEAPON LAB: READY left_slot=%d right_slot=%d: all deployment weapons will use private Mech Lab entities",
  sc_w_left,sc_w_right);
}
static int sc_w_find_arsenal(HfMod*mod){
 if(sc_w_api)return 1;
 if(!sc_ml_find(mod))return 0;
 void*module=GetModuleHandleA("mechlab.dll");
 if(!module)return 0;
 ScMlGetArsenal get=(ScMlGetArsenal)GetProcAddress(module,"mechlab_get_arsenal_api");
 const MlArsenalApi*api=get?get(ML_ARSENAL_ABI):0;
 if(!api||api->size<sizeof(MlArsenalApi)||api->abi!=ML_ARSENAL_ABI||!api->resolve||!api->magazine_capacity||!api->supports_position){
  if(!sc_w_error_reported){sc_w_error_reported=1;HF_API(mod)->log(mod,"EXOLAB SCOUT WEAPON LAB: no compatible independent arsenal API; mounts retained unchanged");}
  return 0;
 }
 sc_w_api=api;
 HF_API(mod)->log(mod,"EXOLAB SCOUT WEAPON LAB: independent arsenal ABI %u connected",api->abi);
 return 1;
}
/* No static whitelist: only IDs with a verified, registered physical
 * attachment and the correct side can pass through to next-spawn mounting.
 * A saved ID for a removed add-on always fails closed to the stock arm. */
static const char*sc_w_desired(const char*saved,int left){
 const char*stock=left?ML_W_PATRIOT_ROCKET_L:ML_W_PATRIOT_GATLING_R;
 if(!saved||!saved[0]||sc_ml_string_eq(saved,"none"))return stock;
 uint32_t side=left?ML_W_POSITION_LEFT:ML_W_POSITION_RIGHT;
 if(sc_w_api&&sc_w_api->supports_position&&sc_w_api->supports_position(saved,side))return saved;
 return stock;
}
uint64_t exolab_chassis_loadout_revision(uint64_t resource);
static uint64_t sc_w_revision[EXOLAB_SQUAD_SIZE];
static float sc_w_elapsed[EXOLAB_SQUAD_SIZE];
static void sc_w_apply(HfMod *mod,float dt,unsigned player){
 const HfApi *a=HF_API(mod);
 if(!sc_w_slot_ready[player])return;
 const HfRef chassis=frame_chassis[player];
 const uint64_t revision=exolab_chassis_loadout_revision(chassis);
 if(!revision){sc_w_revision[player]=0;sc_w_elapsed[player]=0.f;return;}
 sc_w_elapsed[player]+=dt;
 if(revision==sc_w_revision[player] && sc_w_elapsed[player]<.25f)return;
 /* Late external registrations still retry. Use elapsed time for mount timers. */
 dt=sc_w_elapsed[player];
 sc_w_elapsed[player]=0.f;
 sc_w_revision[player]=revision;
 uint64_t *current=sc_w_current[player];
 sc_auto_tick(mod,dt,player);
 if(sc_w_retry[player]>0.f){sc_w_retry[player]-=dt;return;}
 char lbuf[96]={0},rbuf[96]={0};
 exolab_chassis_item(chassis,"weapon.left_arm",lbuf,sizeof lbuf);
 exolab_chassis_item(chassis,"weapon.right_arm",rbuf,sizeof rbuf);
 const char*lid=sc_w_desired(lbuf,1),*rid=sc_w_desired(rbuf,0);
 uint64_t left=sc_w_api->resolve(lid),right=sc_w_api->resolve(rid);
 if(!left||!right){
  if(!sc_w_error_reported){sc_w_error_reported=1;
   a->log(mod,"EXOLAB SCOUT WEAPON LAB: PRIVATE ARM NOT READY left=%s [%016llx] right=%s [%016llx]; ORIGINAL MOUNTS PRESERVED",
    lid,(unsigned long long)left,rid,(unsigned long long)right);}
  sc_w_retry[player]=3.f;return;
 }
 if(!sc_w_initialized){
  sc_w_initialized=1;
  a->log(mod,"EXOLAB SCOUT WEAPON LAB: private donor identities validated; replacing initial vanilla mounts on next deployment");
 }
 if(left==current[sc_w_left] && right==current[sc_w_right])return;
 int slots[2]={sc_w_left,sc_w_right};uint64_t targets[2]={left,right};
 for(int i=0;i<2;i++){
  if(current[slots[i]]==targets[i])continue;
  HfField f=sc_w_field(slots[i]);
  HfValue value=HF_LITERAL(HfValue) HF_U64(targets[i]);
  int res=a->set_live(mod,chassis,&f,&value,0);
  a->log(mod,"EXOLAB SCOUT WEAPON LAB: private next-spawn slot=%d choice=%s entity=%016llx applies=%d",
   slots[i],i?rid:lid,(unsigned long long)targets[i],res);
  if(res!=HF_APPLIES_RESPAWN){
   a->log(mod,"EXOLAB SCOUT WEAPON LAB: REFUSED mount update. No unverified fallback writes; retry later");
   sc_w_retry[player]=10.f;return;
  }
  current[slots[i]]=targets[i];
 }
 a->log(mod,"EXOLAB WEAPON LAB APPLIED: chassis=%016llx left=%s [%016llx] right=%s [%016llx] PRIVATE=1 next spawn",
  (unsigned long long)chassis,lid,(unsigned long long)current[sc_w_left],rid,(unsigned long long)current[sc_w_right]);
}
static void sc_w_tick(HfMod *mod,float dt,void *unused){
 (void)unused;

 const uint32_t state=HF_API(mod)->game_state(mod);
 if(!sc_w_ready || (state!=HF_STATE_SHIP && state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION) ||
    !sc_w_find_arsenal(mod))return;
 for(unsigned player=0;player<EXOLAB_SQUAD_SIZE;player++)sc_w_apply(mod,dt,player);
}
#endif
