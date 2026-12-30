/* EXOLab v0.13.18 -- FRV turret exported-resource + rear top hinge attachment TEST.
 * - Use only verified private chassis mounts. Slot 3 can serve as the right
 *   shoulder when the Assault's native chin gun uses slot 2.
 * - Examine the vanilla M-103's mount records read-only.
 * - Fail closed if the donor's native autonomous weapon cannot be proven.
 * - Use the user-identified Patriot bone exolab_utility_attach_shoulder_right, hashed as the
 *   Stingray IdString32, and verify its presence on the runtime unit when the
 *   SDK exposes UnitHasNode. This mount is intentionally still experimental.
 * - Setting entity/node uses the SDK's checked set_live / RESPAWN path only.
 * The M-103 gun is a native autonomous AR-23P turret, not the M-102 manual HMG.
 */
#ifndef EXOLAB_AUTO_TURRET_H
#define EXOLAB_AUTO_TURRET_H
#include "../core/ml_auto_turret_rules.h"
#define SC_AUTO_UTILITY_ID ML_AUTO_TURRET_UTILITY_ID
#define SC_AUTO_DONOR HF_ENTITY_M103_SUPPLY_FRV
/* Lives in the same DLL; the core registers and validates this private clone. */
extern uint64_t exolab_auto_turret_resource(void);
extern uint64_t exolab_aux_turret_resource(void);
static uint64_t sc_auto_donor_gun;
static struct ScAutoMount {
 uint64_t gun;
 uint32_t node,anchor;
 int slot;
 float retry;
 int safe,relay_wait_logged;
} sc_auto_mount[EXOLAB_SQUAD_SIZE][2];
static int sc_auto_last_reason=-1;
static int sc_auto_donor_package_checked;
static int sc_auto_root_logged;
static uint32_t sc_auto_checked_pilot_unit;
static uint64_t sc_auto_static_mounts[5];

static uint64_t sc_auto_read_mount(HfMod*mod,int slot){
 const HfApi*a=HF_API(mod);
 HfField f=sc_w_field(slot);
 HfLiveValue v={0};
 if(!a->get_live || !a->get_live(mod,SC_AUTO_DONOR,&f,&v) || v.now.type!=HF_TYPE_U64)return 0;
 return v.now.u64;
}
static uint32_t sc_auto_read_number(HfMod*mod,HfRef entity,HfField f){
 const HfApi*a=HF_API(mod);
 HfLiveValue v={0};
 if(!entity||!a->get_live||!a->get_live(mod,entity,&f,&v)||v.now.type!=f.type)return 0;
 if(v.now.number<0 || v.now.number>=10000000)return 0;
 return (uint32_t)(v.now.number+.5);
}
static void sc_auto_log_static_donor(HfMod*mod){
 if(sc_auto_root_logged)return;
 sc_auto_root_logged=1;
 const HfApi*a=HF_API(mod);
 const HfMount *m=hf_record(mod,SC_AUTO_DONOR,HfMount);
 if(m){
  sc_auto_static_mounts[0]=m->slot0_entity;sc_auto_static_mounts[1]=m->slot1_entity;
  sc_auto_static_mounts[2]=m->slot2_entity;sc_auto_static_mounts[3]=m->slot3_entity;
  sc_auto_static_mounts[4]=m->slot4_entity;
  a->log(mod,"EXOLAB AUTOTURRET DIAG: M103 static Mount record present children=%016llx/%016llx/%016llx/%016llx/%016llx",
       (unsigned long long)m->slot0_entity,(unsigned long long)m->slot1_entity,
       (unsigned long long)m->slot2_entity,(unsigned long long)m->slot3_entity,
       (unsigned long long)m->slot4_entity);
 }else a->log(mod,"EXOLAB AUTOTURRET DIAG: M103 has NO own static Mount record; in-game gun may be a separately spawned entity");
 const HfBehavior *b=hf_record(mod,ML_M103_GUN_UNIT,HfBehavior);
 const HfWeaponMagazine *w=hf_record(mod,ML_M103_GUN_UNIT,HfWeaponMagazine);
 const HfWeaponRounds *r=hf_record(mod,ML_M103_GUN_UNIT,HfWeaponRounds);
 a->log(mod,"EXOLAB AUTOTURRET DIAG: exported M103 turret unit=%016llx AI=%u magazine=%u rounds=%u records=%d/%d/%d",
   (unsigned long long)ML_M103_GUN_UNIT,b?b->behavior_id:0u,
   w?w->capacity:0u,r?r->starting_rounds:0u,!!b,!!w,!!r);
}
static void sc_auto_probe(HfMod*mod){
 const HfApi*a=HF_API(mod);
 sc_auto_log_static_donor(mod);
 uint64_t found=0;int found_slot=-1, count=0;
 for(int i=0;i<5;i++){
  uint64_t child=sc_auto_read_mount(mod,i);
  if(!child)child=sc_auto_static_mounts[i]; /* SDK read-only own-record fallback */
  if(!child)continue;
  HfField behaviour=HF_LITERAL(HfField) HF_FIELD(Behavior,behavior_id);
  HfField capacity=HF_LITERAL(HfField) HF_FIELD(WeaponMagazine,capacity);
  HfField rounds=HF_LITERAL(HfField) HF_FIELD(WeaponRounds,starting_rounds);
  uint32_t b=sc_auto_read_number(mod,child,behaviour);
  uint32_t c=sc_auto_read_number(mod,child,capacity);
  uint32_t r=sc_auto_read_number(mod,child,rounds);
  if(!b){const HfBehavior *v=hf_record(mod,child,HfBehavior);if(v)b=v->behavior_id;}
  if(!c){const HfWeaponMagazine *v=hf_record(mod,child,HfWeaponMagazine);if(v)c=v->capacity;}
  if(!r){const HfWeaponRounds *v=hf_record(mod,child,HfWeaponRounds);if(v)r=v->starting_rounds;}
  a->log(mod,"EXOLAB AUTOTURRET: donor M-103 mount %d child=%016llx AI=%u magazine=%u rounds=%u",
       i,(unsigned long long)child,b,c,r);
  /* The source's authoritative turret is autonomous and armed. Do not
   * accidentally mount a supply rack or one of the FRV's other children. */
  if(child==ML_M103_GUN_UNIT && ml_auto_turret_candidate(b,c,r)){count++;found=child;found_slot=i;}
 }
 if(count==1){
  if(sc_auto_donor_gun!=found)a->log(mod,"EXOLAB AUTOTURRET: VERIFIED native gun from M-103 slot=%d entity=%016llx",
       found_slot,(unsigned long long)found);
  sc_auto_donor_gun=found;
 }else{
  sc_auto_donor_gun=0;
  if(sc_auto_last_reason!=count){
   sc_auto_last_reason=count;
   a->log(mod,"EXOLAB AUTOTURRET: M-103 donor NOT verified (autonomous armed mount candidates=%d)",count);
  }
  a->log(mod,"EXOLAB AUTOTURRET: verified exported M-103 gun not found; no surrogate mount will be installed");

 }
}
static void sc_auto_ensure_package(HfMod*mod){
 if(sc_auto_donor_package_checked)return;
 const HfApi*a=HF_API(mod);
 if(!a->load_package)return;
 /* The complete FRV's stock package can contain supporting materials, meshes,
    and state-machines absent from the gun's inherited LoadoutPackage record.
    The separately installed HD2SDK export supplies the turret unit itself. */
 const HfLoadoutPackage*root=hf_record(mod,SC_AUTO_DONOR,HfLoadoutPackage);
 if(root && root->package){
  int ok=a->load_package(mod,root->package);
  a->log(mod,"EXOLAB AUTOTURRET: stock M103 donor package=%016llx request=%d",
    (unsigned long long)root->package,ok);
 }else a->log(mod,"EXOLAB AUTOTURRET: stock M103 root has no direct package (export companion must supply unit)");
 const HfLoadoutPackage*gun=hf_record(mod,ML_M103_GUN_UNIT,HfLoadoutPackage);
 if(gun && gun->package){
  int ok=a->load_package(mod,gun->package);
  a->log(mod,"EXOLAB AUTOTURRET: gun package=%016llx request=%d",
      (unsigned long long)gun->package,ok);
 }else a->log(mod,"EXOLAB AUTOTURRET: gun has no direct package; needs exported unit + its GPU resource companion");
 sc_auto_donor_package_checked=1;
}
/* Diagnostics only: verify the named skeleton bone on a PILOTED unit; no
   animation, transform, or pose writes. Missing mapping must not crash. */
static void sc_auto_runtime_bone_diag(HfMod*mod){
 if(!ss_unit || sc_auto_checked_pilot_unit==ss_unit)return;
 sc_auto_checked_pilot_unit=ss_unit;
 HfFn_UnitHasNode has_node=hf_fn_UnitHasNode(mod);
 HfFn_UnitNode get_node=hf_fn_UnitNode(mod);
 if(!has_node){
  HF_API(mod)->log(mod,"EXOLAB AUTOTURRET BONE: unit=%u exolab_utility_attach_shoulder_right id32=%08x has_node UNMAPPED; inspect mount in game",
    ss_unit,ML_M103_RIGHT_SHOULDER);
  return;
 }
 int found=(has_node(ss_unit,ML_M103_RIGHT_SHOULDER)&0xffu)!=0;
 if(found && get_node){
  uint32_t index=get_node(ss_unit,ML_M103_RIGHT_SHOULDER);
  HF_API(mod)->log(mod,"EXOLAB AUTOTURRET BONE: unit=%u exolab_utility_attach_shoulder_right FOUND id32=%08x index=%u",
    ss_unit,ML_M103_RIGHT_SHOULDER,index);
 }else HF_API(mod)->log(mod,"EXOLAB AUTOTURRET BONE: unit=%u exolab_utility_attach_shoulder_right %s id32=%08x node_lookup=%d",
    ss_unit,found?"PRESENT":"MISSING",ML_M103_RIGHT_SHOULDER,!!get_node);
}
uint64_t exolab_external_support_resource(const char *equipment_id);
static void sc_auto_update(HfMod*mod,float dt,unsigned player,int side){
 const HfApi *a=HF_API(mod);
 struct ScAutoMount *mount=&sc_auto_mount[player][side];
 const HfRef chassis=frame_chassis[player];
 if(!mount->safe)return;
 if(mount->retry>0.f){mount->retry-=dt;return;}
 char selected[96]={0};
 exolab_chassis_item(chassis,side?"utility.2":"utility.1",selected,sizeof selected);
 int equipped=sc_ml_string_eq(selected,side?ML_U_AUX_TURRET:SC_AUTO_UTILITY_ID);
 if(equipped&&!sc_auto_donor_gun)sc_auto_probe(mod);
 if(equipped&&sc_auto_donor_gun)sc_auto_ensure_package(mod);
 uint64_t private_turret=side?exolab_aux_turret_resource():exolab_auto_turret_resource();
 uint64_t desired=(equipped&&sc_auto_donor_gun)?private_turret:
                  side?0:exolab_external_support_resource(selected);
 uint32_t node=desired?mount->anchor:0u;
 if(side && sc_ml_string_eq(selected,ML_U_RELAY_SHIELD)){
  /* The native stratagem loads its full package for the mission.
     Check the unit directly because HellForge does not know its package hash. */
  const HfUnit *relay=hf_record(mod,HF_ENTITY_FX12_SHIELD_GENERATOR_RELAY,HfUnit);
  HfFn_CanGetResource available=hf_fn_CanGetResource(mod);
  if(!relay || !relay->unit || !available ||
     !available(UINT64_C(0xe0a48d0be9a7453f),relay->unit) ||
     !hf_record(mod,HF_ENTITY_FX12_SHIELD_GENERATOR_RELAY,HfShield)){
   mount->retry=1.f;
   if(!mount->relay_wait_logged){
    mount->relay_wait_logged=1;
    a->log(mod,"EXOLAB FX-12: waiting for the native relay asset and Shield record");
   }
  }else{
   desired=HF_ENTITY_FX12_SHIELD_GENERATOR_RELAY;
   node=ML_SOCKET_TOP;
   mount->relay_wait_logged=0;
  }
 }else mount->relay_wait_logged=0;
 if(equipped&&!desired){mount->retry=7.f;return;}
 if(desired==mount->gun && node==mount->node)return;
 const int slot=mount->slot;
 const HfField entity_field=sc_w_field(slot);
 const HfField node_field=slot==4?(HfField)HF_FIELD(Mount,slot4_attach_node):
                          slot==3?(HfField)HF_FIELD(Mount,slot3_attach_node):
                                  (HfField)HF_FIELD(Mount,slot2_attach_node);
 /* For removal, clear the entity first while its original parent node is
  * still valid. For installation, set the checked parent node first. */
 if(!desired){
  HfField ef=entity_field;
  HfValue ev=HF_LITERAL(HfValue) HF_U64(0);
  int er=a->set_live(mod,chassis,&ef,&ev,0);
  if(er!=HF_APPLIES_RESPAWN){mount->retry=10.f;return;}
  mount->gun=0;
 }
 if(mount->node!=node){
  HfField nf=node_field;
  HfValue nv=HF_LITERAL(HfValue) HF_U32(node);
  int nr=a->set_live(mod,chassis,&nf,&nv,0);
  if(nr!=HF_APPLIES_RESPAWN){
   a->log(mod,"EXOLAB AUTOTURRET: REFUSED slot%d node update status=%d",slot,nr);
   mount->retry=10.f;return;
  }
  mount->node=node;
 }
 if(desired){
  HfField ef=entity_field;
  HfValue ev=HF_LITERAL(HfValue) HF_U64(desired);
  int er=a->set_live(mod,chassis,&ef,&ev,0);
  if(er!=HF_APPLIES_RESPAWN){
   a->log(mod,"EXOLAB AUTOTURRET: REFUSED slot%d entity update status=%d; safe retry",slot,er);
   mount->retry=10.f;return;
  }
  mount->gun=desired;
 }
 a->log(mod,"EXOLAB AUTOTURRET: %s chassis=%016llx slot=%d private_turret=%016llx node=%08x next-spawn only",
        desired?"ARMED":"REMOVED",(unsigned long long)chassis,slot,(unsigned long long)desired,node);
}
static void sc_auto_tick(HfMod*mod,float dt,unsigned player){
 sc_auto_update(mod,dt,player,0);
 sc_auto_update(mod,dt,player,1);
}
static void sc_auto_entities_ready(HfMod*mod,const HfMount*ours,unsigned player){
 const HfApi *a=HF_API(mod);
 for(int side=0;side<2;side++){
  struct ScAutoMount *mount=&sc_auto_mount[player][side];
  int right_slot=2;
#ifdef SC_AUTO_RIGHT_SLOT
  right_slot=SC_AUTO_RIGHT_SLOT();
#endif
  const int slot=side?4:right_slot;
  *mount=(struct ScAutoMount){.slot=slot};
  if(!ours || !sc_w_ready || sc_w_slot(ours,slot) || sc_w_node(ours,slot) ||
     sc_w_left==slot || sc_w_right==slot)continue;
  mount->anchor=side?ML_SOCKET_LEFT:ML_SOCKET_RIGHT;

  mount->safe=mount->anchor!=0;
  a->log(mod,"EXOLAB AUTOTURRET: slot=%d mount=%08x usable=%d",slot,mount->anchor,mount->safe);
 }
}
#endif
