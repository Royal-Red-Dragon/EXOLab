#include "core/sdk/hellforge_mod.h"
#include "core/sdk/hellforge_rpcs.h"
#include "core/ml_coop_projectile_fx.h"
#include "core/ml_api.h"
#include "core/ml_assault_mobility.h"
#include "core/ml_assault_chin.h"
#include "core/ml_frv_chin.h"
#include <stdint.h>

#define ASSAULT_UNIT UINT64_C(0xEECB77AF0F13582A)
#define BASE_GATLING UINT64_C(0x08F6089289C83D22)
#define MOTION_PROBE_LABEL "ASSAULT MOBILITY"
static HfRef g_chassis;
#include "frames/player_chassis.h"
unsigned exolab_assault_registration(void){return frame_registration_state();}
const char *exolab_assault_registration_issue(unsigned slot,uint64_t *resource){
 return frame_registration_issue(slot,resource);
}
HfRef exolab_assault_variant(unsigned slot){
 const unsigned state=frame_registration_state();
 return slot<EXOLAB_SQUAD_SIZE && (!(state&0x100u) || (state&(1u<<slot)))?frame_chassis[slot]:0;
}
static int assault_assets_ready;

#include "soldier/motion_probe.h"
#include "frames/sprint_bridge.h"
#define SC_ML_FRAME_ID "somethinglurks.frame.assault"
#define SC_ML_FEATURES (ML_FEATURE_SPRINT|ML_FEATURE_RESERVES_HUD)
#include "soldier/mechlab_scout_adapter.h"
#include "frames/nightly_registry.h"
#define NM_WALK ML_ASSAULT_WALK_DIVISOR
#define NM_SPRINT ML_ASSAULT_SPRINT_DIVISOR
#define NM_SPRINT_RAMP_SECONDS 1.50f
#define NM_SPRINT_DECEL_SECONDS .55f
#define NM_ASSET_WALK_DIVISOR ML_ASSAULT_ASSET_WALK_DIVISOR
#define NM_MOBILITY_LABEL "ASSAULT"
#define EXOLAB_ASSAULT_CREW_GAIT
#include "soldier/native_mobility.h"
#include "soldier/native_sprint_input.h"
/* The native FRV chin gun uses slot 2. Slot 3 is free in that configuration. */
#define SC_AUTO_RIGHT_SLOT() (exolab_frv_chin_resource()?3:2)
#include "frames/scout_weapon_adapter.h"
#undef SC_AUTO_RIGHT_SLOT
#include "assault_camera.h"

/* Observe the mounted arm entities only while this local Assault is piloted.
 * Physical mouse states are evidence for the input diagnosis, never a gate. */
int exolab_component_index(const HfApi*,uintptr_t,uint32_t,uint32_t*);
static HfMod *assault_fire_mod;
static HfFn_ProjectileFire assault_fire_next;
static uint64_t assault_arm_pair;
static uint32_t assault_right_traces,assault_chin_traces;
static HfRef chin_mg_entity;
uint64_t exolab_chin_mg_resource(void){return chin_mg_entity;}
static HfFn_RealizePellet assault_pellet_next;
static HfFn_SendFireSingleRoundAdvanced assault_send_next;
static int chin_mg_shot_pose(HfMod *mod,uint32_t weapon,float pose[16]);
static int chin_mg_local_shot(uint32_t weapon);
static int chin_mg_matches(HfMod *mod,uint32_t entity,uint32_t *unit);
static void chin_observer_native_fire(uint32_t weapon);

typedef struct {
 uint32_t weapon,round;
 int native_sent;
 _Alignas(16) float pose[16];
} AssaultShot;
static _Thread_local AssaultShot *assault_active_shot;
static uint32_t assault_aim_traces,assault_send_traces;
static uint32_t assault_shot_token,assault_fallback_reports;
static unsigned assault_rpc_reports;

static int assault_shot_rpc(HfMod *mod,const HfRpcEvent *event,void *unused){
 (void)unused;
 const HfApi *api=HF_API(mod);
 HfRpc_fire_single_round_advanced shot;
 if(assault_rpc_reports>=12u || !api->entity_of_network ||
    hf_rpc_fire_single_round_advanced_read(event,&shot) || shot.entity<0 || shot.entity>=0x7fff)
  return HF_RPC_KEEP;
 const uint32_t weapon=api->entity_of_network(mod,(uint32_t)shot.entity);
 uint32_t unit=0;
 const int chin=chin_mg_matches(mod,weapon,&unit);
 if(chin || (!weapon && shot.arg3==HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN)){
  assault_rpc_reports++;
  api->log(mod,"EXOLAB ASSAULT CHIN MG206: received native shot network=%u weapon=%u round=%u resolved=%d",
           (unsigned)shot.entity,weapon,(unsigned)shot.arg3,chin);
 }
 return HF_RPC_KEEP;
}

static void assault_aim_pellet(void *manager,uint32_t index,uint32_t type,const uint8_t *transform,
 uint32_t owner,float s6,uint32_t s7,uint8_t s8,float s9,float s10,float s11,uint8_t s12){
 AssaultShot *shot=assault_active_shot;
 if(shot&&transform){
  if(type==HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN)shot->round=type;
  transform=(const uint8_t *)shot->pose;
  if(__atomic_fetch_add(&assault_aim_traces,1u,__ATOMIC_RELAXED)<8u)
   HF_API(assault_fire_mod)->log(assault_fire_mod,
    "EXOLAB ASSAULT CHIN AIM: pellet weapon=%u type=%u dir=%.3f/%.3f/%.3f",
    shot->weapon,type,(double)shot->pose[4],(double)shot->pose[5],(double)shot->pose[6]);
 }
 assault_pellet_next(manager,index,type,transform,owner,s6,s7,s8,s9,s10,s11,s12);
}
static void assault_aim_send(uint64_t context,uint32_t weapon,const float *direction,uint32_t token,
 uint32_t type,uint64_t s6,uint32_t s7,float speed,float damage,float penetration){
 AssaultShot *shot=assault_active_shot;
 if(shot&&shot->weapon==weapon&&direction){
  shot->native_sent=1;
  direction=shot->pose+4;
  if(__atomic_fetch_add(&assault_send_traces,1u,__ATOMIC_RELAXED)<4u)
   HF_API(assault_fire_mod)->log(assault_fire_mod,"EXOLAB ASSAULT CHIN AIM: outgoing direction weapon=%u",weapon);
 }
 assault_send_next(context,weapon,direction,token,type,s6,s7,speed,damage,penetration);
}
static uint32_t assault_coax_traces,assault_native_arm_traces;
static HfFn_EntityDescriptor assault_fire_descriptor;
#include "assault_combat.h"
static void assault_trace_fire(void *projectiles,uint32_t weapon,uint8_t r8,uint64_t r9,
 uint32_t s5,uint32_t type,uint64_t s7,uint32_t s8,float s9,float s10,float s11){
 AssaultShot shot={.weapon=weapon};
 AssaultShot *previous=assault_active_shot;
 assault_active_shot=assault_pellet_next&&chin_mg_shot_pose(assault_fire_mod,weapon,shot.pose)?&shot:0;
 assault_fire_next(projectiles,weapon,r8,r9,s5,type,s7,s8,s9,s10,s11);
 assault_active_shot=previous;
 if(shot.round && !chin_mg_local_shot(weapon))chin_observer_native_fire(weapon);
 if(shot.round && chin_mg_local_shot(weapon) &&
    !exolab_coop_projectile_fx(assault_fire_mod,ML_PROJECTILE_FX_CHIN,weapon,shot.pose+12,shot.pose+4) &&
    !shot.native_sent){
  HfMod *mod=assault_fire_mod;
  const HfApi *api=HF_API(mod);
  HfSession session={0};
  if(api->session)api->session(mod,&session);
  HfFn_EntityToNetwork network_of=hf_fn_EntityToNetwork(mod);
  uint32_t network=network_of?network_of(weapon):0x7fffu;
  if(session.role!=HF_SESSION_SOLO && api->is_authority && api->is_authority(mod,weapon)==1 &&
     network<0x7fffu && api->entity_of_network && api->entity_of_network(mod,network)==weapon &&
     api->size>=offsetof(HfApi,rpc_send)+sizeof api->rpc_send && api->rpc_send){
   const HfRpc_fire_single_round_advanced fire={.entity=(int32_t)network,
    .vector3={shot.pose[4],shot.pose[5],shot.pose[6]},.arg2=(int32_t)(++assault_shot_token&1023u),
    .arg3=(int32_t)shot.round,.float_value=1.f,.float_value_2=1.f,.float_value_3=1.f};
   const int status=hf_rpc_fire_single_round_advanced_send(mod,HF_TO_ALL,&fire);
   if(assault_fallback_reports++<10u)api->log(mod,
    "EXOLAB ASSAULT CHIN MG206: native shot RPC network=%u round=%u result=%d",network,shot.round,status);
  }
 }
}
enum {
 ASSAULT_STOMP_BASE_DAMAGE=200,
 ASSAULT_STOMP_DAMAGE=1000,
 ASSAULT_DAMAGE_ABILITY=6,
 ASSAULT_DAMAGE_FLAT=7
};
static uint32_t assault_stomp_traces;

static void assault_stomp_damage(HfMod *mod,HfDamagePreEvent *event,void *user){
 (void)user;
 if(!event||event->cancel||!g_chassis||!assault_fire_descriptor)return;
 HfDamageEvent *damage=&event->damage;
 /* The stock stomp has equal standard and durable damage. Require a
  * direct, neutral chassis hit. Mounted weapons have their own dealer
  * entities, and walking collisions and chassis explosions have other kinds. */
 if(damage->kind<4u||damage->kind>ASSAULT_DAMAGE_FLAT||
    damage->dealer==0x7fffu||damage->dealer==UINT32_MAX)return;
 const HfApi *api=HF_API(mod);
 if(!api->entity_of_network)return;
 uint32_t dealer=api->entity_of_network(mod,damage->dealer);
 if(!dealer||dealer==UINT32_MAX||dealer==damage->target)return;
 const void *descriptor=assault_fire_descriptor(dealer);
 struct {uint64_t resource;uint32_t entity,unit,network;} source={0};
 if(!descriptor||api->read((uintptr_t)descriptor,&source,sizeof source)||
    source.entity!=dealer||source.network!=damage->dealer)return;
 int32_t before=damage->amount;
 if((damage->kind==ASSAULT_DAMAGE_ABILITY||damage->kind==ASSAULT_DAMAGE_FLAT)&&
    !damage->element&&before==ASSAULT_STOMP_BASE_DAMAGE){
  MlPassiveRule rule=ml_runtime_passives(dealer,source.unit);
  if(!frame_matches_chassis(source.resource) && rule.stomp_mul==1.f)return;
  int base=frame_matches_chassis(source.resource)?ASSAULT_STOMP_DAMAGE:ASSAULT_STOMP_BASE_DAMAGE;
  damage->amount=(int32_t)(base*rule.stomp_mul+.5f);

 }
 if(frame_matches_chassis(source.resource) && __atomic_fetch_add(&assault_stomp_traces,1u,__ATOMIC_RELAXED)<16u)
  api->log(mod,"EXOLAB ASSAULT STOMP: chassis=%u target=%u kind=%u element=%u damage=%d->%d",
    dealer,damage->target,damage->kind,damage->element,before,damage->amount);
}

static void assault_trace_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 if(assault_fire_next)return;
 assault_fire_mod=mod;
 assault_fire_descriptor=hf_fn_EntityDescriptor(mod);
 assault_combat_hooks(mod);
 /* Only the legacy MG needs the pellet, direction and observer hooks. */
 if(!chin_mg_entity)return;
 const HfApi *api=HF_API(mod);
 if(api->size>=offsetof(HfApi,rpc_listen)+sizeof api->rpc_listen && api->rpc_listen){
  const int listen=api->rpc_listen(mod,HF_RPC_FIRE_SINGLE_ROUND_ADVANCED,assault_shot_rpc,NULL,0);
  api->log(mod,"EXOLAB ASSAULT CHIN MG206: native observer shot listener=%d",listen);
 }
 int status=hf_hook_ProjectileFire(mod,assault_trace_fire,&assault_fire_next,0);
 HF_API(mod)->log(mod,"EXOLAB ASSAULT ARM TRACE: ProjectileFire diagnostic status=%d",status);
 if(status==0){
  int pellet=hf_hook_RealizePellet(mod,assault_aim_pellet,&assault_pellet_next,0);
  int send=pellet==0?hf_hook_SendFireSingleRoundAdvanced(mod,assault_aim_send,&assault_send_next,0):-1;
  HF_API(mod)->log(mod,"EXOLAB ASSAULT CHIN AIM: hooks pellet=%d outgoing=%d",pellet,send);
 }
}
static void assault_trace_mounts(HfMod *mod){
 const HfApi *api=HF_API(mod);
 uint64_t pair=0;
 uint32_t index=0;
 uintptr_t rows=0;
 if(ss_active_entity&&ss_unit){
  HfMountManager *mounts=hf_global_MountManager(mod);
  if(mounts&&exolab_component_index(api,(uintptr_t)mounts+0x20,ss_active_entity,&index)&&
     !api->read((uintptr_t)&mounts->records,&rows,sizeof rows)&&rows)
   api->read(rows+24ull*index,&pair,sizeof pair);
 }
 uint64_t prior=__atomic_exchange_n(&assault_arm_pair,pair,__ATOMIC_ACQ_REL);
 if(pair&&pair!=prior)api->log(mod,"EXOLAB ASSAULT ARM TRACE: chassis=%u left=%u right=%u",
    ss_active_entity,(uint32_t)pair,(uint32_t)(pair>>32));
}

#define ASSAULT_ZONE(armor, health, constitution, value, hp) \
 {HF_FIELD(Health,armor),HF_U32(value)}, \
 {HF_FIELD(Health,health),HF_I32(hp)}, \
 {HF_FIELD(Health,constitution),HF_I32(hp)}

static HfSet assault_stats[]={
 {HF_FIELD(Health,health),HF_I32(6400)},
 {HF_FIELD(Health,constitution),HF_I32(6400)},
 {HF_FIELD(Health,armor_118),HF_U32(6)},
 ASSAULT_ZONE(armor,health_2f0,zone_0_constitution,6,650),
 ASSAULT_ZONE(armor_2,health_2,zone_1_constitution,6,650),
 ASSAULT_ZONE(zone_2_armor,zone_2_health,zone_2_constitution,6,650),
 ASSAULT_ZONE(zone_3_armor,zone_3_health,zone_3_constitution,6,650),
 ASSAULT_ZONE(zone_4_armor,zone_4_health,zone_4_constitution,5,1200),
 ASSAULT_ZONE(zone_5_armor,zone_5_health,zone_5_constitution,5,1200),
 {HF_FIELD(Rotation,rotation_turn_speed),HF_F32(32.5f)},
 {0},{0}, /* Private chin mount filled once the weapon is registered. */
 {0}
};

HF_MOD_EXPORT HfRef exolab_assault_chassis(void){return g_chassis;}
int exolab_assault_ready(void){return assault_assets_ready;}

static void assault_load_donor(HfMod *mod,HfRef donor){
 const HfLoadoutPackage *p=hf_record(mod,donor,HfLoadoutPackage);
 if(p&&p->package)HF_API(mod)->load_package(mod,p->package);
}

void exolab_assault_warm_donors(HfMod *mod){
 assault_load_donor(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT);
 assault_load_donor(mod,BASE_GATLING);
}

#include "assault_chin_gun.h"
/* Shared checked unit attachment path. Uses the same engine calls as the
 * Assault chin turret and places the child's root on the complete socket pose. */
int exolab_rig_live(HfMod *mod,uint32_t unit,uint64_t resource) {
    return unit && chin_resolve_nodes(mod) && chin_alive(unit) && chin_resource(unit)==resource;
}

int exolab_rig_socket_info(HfMod *mod,uint32_t unit,uint32_t socket,uint32_t *index,float pose[16]) {
    if(!unit || !chin_resolve_nodes(mod) || !chin_alive(unit) || !chin_has(unit,socket))return 0;
    uint32_t node=chin_node(unit,socket);
    if(node==UINT32_MAX || !scout_read(mod,(uintptr_t)chin_pose(unit,(int)node),pose,16*sizeof(float)))return 0;
    if(index)*index=node;
    return 1;
}
int exolab_rig_socket_pose(HfMod *mod,uint32_t unit,uint32_t socket,float pose[16]) {
    return exolab_rig_socket_info(mod,unit,socket,NULL,pose);
}
int exolab_rig_root_pose(HfMod *mod,uint32_t unit,float pose[16]){
    return unit && chin_resolve_nodes(mod) && chin_alive(unit) &&
           scout_read(mod,(uintptr_t)chin_pose(unit,0),pose,16*sizeof(float));
}

uint32_t exolab_rig_attach(HfMod *mod,uint32_t parent,uint32_t socket,uint64_t model) {
    HfFn_CanGetResource available=hf_fn_CanGetResource(mod);
    _Alignas(16) float pose[16];
    _Alignas(16) float offset[4]={0};
    if(!available || !available(UINT64_C(0xe0a48d0be9a7453f),model) ||
       !parent || !chin_resolve_nodes(mod) || !chin_alive(parent))return 0;
    /* For the shipped frames the right shoulder is an unrotated child of cockpit.
     * Use its authored rest transform even when boarding replaces its animation. */
    int shoulder=0;
    if(socket==0x98b3b9beu){
        const uint64_t hull=chin_resource(parent);
        shoulder=hull==ASSAULT_UNIT || hull==UINT64_C(0xd2c219a2d6170c15) || hull==UINT64_C(0x6441aa457bc27f7c);
        if(shoulder){
            socket=0x51c902bfu;
            offset[0]=.6f; offset[1]=-.821608f;
            offset[2]=hull==ASSAULT_UNIT?.8387568f:.8213742f;
        }
    }
    if(!exolab_rig_socket_pose(mod,parent,socket,pose))return 0;
    if(shoulder)for(unsigned axis=0;axis<3;axis++)
        pose[12+axis]+=offset[0]*pose[axis]+offset[1]*pose[4+axis]+offset[2]*pose[8+axis];
    void *world=chin_world(mod,parent);
    if(!world)return 0;
    uint64_t name=0;
    void *object=chin_spawn(world,&model,&name,pose,0,0,1,0);
    uint32_t child=0;
    if(!object || !scout_read(mod,(uintptr_t)object+8u,&child,sizeof child) ||
       !chin_alive(child) || chin_object(child)!=object)return 0;
    _Alignas(16) const float identity[4]={0,0,0,1};
    chin_link(world,child,0,parent,chin_node(parent,socket));
    chin_position(child,0,offset);
    chin_rotation(child,0,identity);
    if(shoulder){
        HfFn_UnitSetUnitVisibility show=hf_fn_UnitSetUnitVisibility(mod);
        if(show)show(child,1,1);
    }
    return child;
}

/* Each gun keeps its native entity, AI, ammo and mount ownership.
 * Seat its existing unit after boarding, once the chassis link is known. */
int exolab_rig_place_turret(HfMod *mod,uint32_t parent,uint32_t child,uint32_t socket){
    if(!parent || !child || parent==child || !chin_resolve_nodes(mod) ||
       !chin_alive(parent) || !chin_alive(child) || !chin_has(parent,socket) || !chin_unlink)return 0;
    void *world=chin_world(mod,parent),*object=chin_object(child);
    void *parent_object=chin_object(parent),*linked_parent=0;
    if(!world || !object || !parent_object || chin_world(mod,child)!=world ||
       !scout_read(mod,(uintptr_t)object+0x1d0u,&linked_parent,sizeof linked_parent) ||
       (linked_parent && linked_parent!=parent_object))return 0;
    if(linked_parent)chin_unlink(world,object);
    chin_link(world,child,0,parent,chin_node(parent,socket));
    _Alignas(16) const float position[3]={0,0,.10f};
    _Alignas(16) const float rotation[4]={0,0,0,1};
    chin_position(child,0,position);
    chin_rotation(child,0,rotation);
    HfFn_UnitSetUnitVisibility show=hf_fn_UnitSetUnitVisibility(mod);
    if(show)show(child,1,1);
    return 1;
}

void exolab_rig_detach(HfMod *mod,uint32_t child,uint64_t resource) {
    if(!exolab_rig_live(mod,child,resource))return;
    void *world=chin_world(mod,child);
    if(world)chin_destroy(world,&child,1);
}



#include "assault_visuals.h"

static void assault_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 assault_assets_ready=0;
 chin_entities_ready(mod);
 if(!frame_ready_slots(mod,ASSAULT_UNIT))return;
 sc_w_entities_ready(mod);
 assault_assets_ready=1;
 HfUnit *unit=hf_record(mod,g_chassis,HfUnit);
 const HfUnit *patriot=hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfUnit);
 const HfHealth *health=hf_record(mod,g_chassis,HfHealth);
 const HfRotation *rotation=hf_record(mod,g_chassis,HfRotation);
 if(!unit||unit==patriot||!health||!rotation){
  HF_API(mod)->log(mod,"EXOLAB ASSAULT FRAME: missing private chassis records; deployment unavailable");
  return;
 }
 HF_API(mod)->log(mod,"EXOLAB ASSAULT FRAME: entity=%016llx unit=%016llx hull=%d armor=%u turn=%.2f",
  (unsigned long long)g_chassis,(unsigned long long)unit->unit,
  health->health,health->armor_118,(double)rotation->rotation_turn_speed);
}

static void assault_tick(HfMod *mod,float dt,void *user){
 if(!assault_assets_ready||dt<=0.f||dt>1.f)return;
 if(sc_ml_find(mod))sc_w_tick(mod,dt,user);
 nm_check_game_menu(mod);
 native_sprint_keys_tick(mod,dt,user);
 nm_tick(mod,dt,user);
 assault_trace_mounts(mod);
 chin_tick(mod,dt);
 frame_visual_tick(mod,dt,user);
 
}

static void assault_end(HfMod *mod,const HfStateEvent *event,void *user){
 scout_probe_entity=0;
 assault_camera_restore(mod);
 ac_set_freelook(mod,0,0,0,0);
 frame_visual_end(mod,event,user);
 chin_end(mod);
 __atomic_store_n(&assault_arm_pair,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&assault_right_traces,0u,__ATOMIC_RELAXED);
 __atomic_store_n(&assault_stomp_traces,0u,__ATOMIC_RELAXED);
 __atomic_store_n(&assault_coax_traces,0u,__ATOMIC_RELAXED);
 __atomic_store_n(&assault_native_arm_traces,0u,__ATOMIC_RELAXED);
 nm_mission_end(mod,event,user);
}

int exolab_assault_init(const HfApi *api,HfMod *mod){
 static const HfEntityDef chassis={
  .size=sizeof(HfEntityDef),
  .name="somethinglurks/exolab/assault/chassis",
  .base=HF_ENTITY_EXO45_PATRIOT_EXOSUIT,
  .unit="somethinglurks/exolab/assault/staging_unit",
  .designation="EXO-45A",
  .title="Assault Frame",
  .description="Heavy armor and reinforced hull. Deliberate walking and turning.",
  .set=assault_stats,
  .own_all=1
 };
 if(exolab_frv_chin_init(api,mod))return 1;
 if(!exolab_frv_chin_resource())chin_mg_register(mod);
 if(chin_mg_entity){
  unsigned i=sizeof assault_stats/sizeof assault_stats[0]-3;
  assault_stats[i]=(HfSet){HF_FIELD(Mount,slot3_attach_node),HF_U32(CHIN_SOCKET)};
  assault_stats[i+1]=(HfSet){HF_FIELD(Mount,slot3_entity),HF_U64(chin_mg_entity)};
 }
 if(!frame_register_chassis(mod,&chassis,(1u<<EXOLAB_ASSAULT_POOL)-1u))return 1;
 assault_combat_register(mod);
 if(hf_on_projectiles_ready(mod,assault_combat_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,assault_ready,NULL))return 1;
 
 if(hf_on_spawn(mod,nr_spawn,NULL,0))return 1;
 if(hf_on_game_loaded(mod,ss_game_loaded,NULL))return 1;
 if(hf_on_game_loaded(mod,nm_game_loaded,NULL))return 1;
 if(hf_on_game_loaded(mod,assault_camera_ready,NULL))return 1;
 if(hf_on_game_loaded(mod,chin_game_loaded,NULL))return 1;
 if(hf_on_game_loaded(mod,assault_trace_ready,NULL))return 1;
 if(hf_on_player_spawn(mod,ss_player,NULL,0))return 1;
 if(hf_on_player_down(mod,ss_down,NULL,0))return 1;
 if(hf_on_weapon(mod,ss_weapon,NULL,0))return 1;
 if(hf_on_damage_pre(mod,assault_stomp_damage,NULL,0))
  api->log(mod,"EXOLAB ASSAULT STOMP: pre-damage event unavailable");
 if(hf_on_game_thread(mod,ss_tick,NULL))return 1;
 if(hf_on_game_thread(mod,assault_tick,NULL))return 1;
 return hf_on_mission_end(mod,assault_end,NULL,0)!=0;
}
