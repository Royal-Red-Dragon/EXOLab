#ifndef EXOLAB_COOP_H
#define EXOLAB_COOP_H
#include "ml_deploy_pool.h"
#include "ml_coop_crew.h"
#include "sdk/hellforge_rpcs.h"

#define ML_COOP_PROFILE_MESSAGE UINT32_C(0x45587401)
#define ML_COOP_SCOUT_VFX_MESSAGE UINT32_C(0x45587402)
#define ML_COOP_UTILITY_MESSAGE UINT32_C(0x45587403)
#define ML_COOP_FROZEN_PROFILE_MESSAGE UINT32_C(0x45587404)
typedef struct MlCoopProfileMessage {
 uint32_t kind,locked;
 MlProfile profile;
} MlCoopProfileMessage;
_Static_assert(sizeof(MlCoopProfileMessage)<=HF_MESSAGE_MAX,"profile exceeds mod channel");

static MlProfile ml_coop_profile;
static unsigned ml_coop_profile_valid,ml_coop_locked,ml_coop_icon_frame;
static uint32_t ml_coop_role;
static uint32_t ml_coop_local_slot;
static unsigned ml_coop_local_assault_denied;
#define ML_DEPLOY_ROSTER_KEY UINT64_C(0x45587501)
_Static_assert(sizeof(MlDeployRoster)<=HF_SHARE_VALUE_MAX,"roster exceeds shared row");
static MlDeployRoster ml_coop_roster,ml_coop_shared_roster;
static MlProfile ml_coop_deploy_profiles[EXOLAB_SQUAD_SIZE];
static uint32_t ml_coop_tags[EXOLAB_SQUAD_SIZE],ml_coop_versions[EXOLAB_SQUAD_SIZE];
#define ML_DEPLOY_SELECTION_KEY UINT64_C(0x45587702)
_Static_assert(sizeof(MlCoopDeployment)<=HF_SHARE_VALUE_MAX,"deployment exceeds shared row");
static MlCoopDeployment ml_coop_selection,ml_coop_shared_selection;
unsigned exolab_local_deploy_slot(void){
 return __atomic_load_n(&ml_coop_local_slot,__ATOMIC_ACQUIRE);
}
static float ml_coop_clock,ml_coop_sync_delay;
static struct MlCoopPeerProfile {
 uint64_t peer;
 float seen;
 MlCoopProfileMessage message;
} ml_coop_remote[3];

static unsigned ml_coop_frame(const char *id){
 return exolab_deploy_frame_index(id);
}
unsigned exolab_coop_slot_frame(unsigned slot){
 if(!slot || slot>EXOLAB_SQUAD_SIZE)return 0;
 if(ml_coop_role==HF_SESSION_HOST &&
    __builtin_memcmp(&ml_coop_shared_selection,&ml_coop_selection,sizeof ml_coop_selection))return 0;
 return ml_coop_selection.frames[slot-1u];
}
unsigned exolab_coop_slot_variant(unsigned slot){
 return exolab_coop_slot_frame(slot)?ml_coop_selection.variants[slot-1u]:0;
}
static uint32_t ml_coop_profile_tag(const MlProfile *profile){
 const uint8_t *bytes=(const uint8_t*)profile;
 uint32_t hash=2166136261u;
 for(unsigned i=0;i<sizeof *profile;i++)hash=(hash^bytes[i])*16777619u;
 return hash?hash:1u;
}
static const MlProfile *ml_saved_profile(void){
 return g_active_profile>=0 && g_active_profile<g_profile_count?&g_profiles[g_active_profile]:NULL;
}
static const MlProfile *ml_running_profile(void){
 return ml_coop_profile_valid?&ml_coop_profile:ml_saved_profile();
}
static const MlProfile *ml_coop_slot_profile(unsigned frame,unsigned slot){
 if(!frame || !slot || slot>EXOLAB_SQUAD_SIZE)return NULL;
 const MlProfile *profile=&ml_coop_deploy_profiles[slot-1u];
 return ml_coop_frame(profile->frame_id)==frame &&
        ml_coop_tags[slot-1u]==ml_coop_selection.profile_tags[slot-1u]?profile:NULL;
}
/* Read the roster only on the host. The game can compact or reorder player
 * rows independently on clients, so only the published peer-to-seat map
 * decides deployment identities. */
static int ml_coop_present_peers(HfMod *mod,uint64_t host,MlDeployRoster *present){
 const HfApi *api=HF_API(mod);
 const HfPlayerManager *players=hf_global_PlayerManager(mod);
 uint32_t count=0;
 if(!players || api->read((uintptr_t)&players->count,&count,sizeof count) ||
    !count || count>EXOLAB_SQUAD_SIZE)return 0;
 for(unsigned row=0;row<count;row++){
  const uintptr_t peer=(uintptr_t)players+0x2c8u+0x38u*row;
  if(api->read(peer,&present->peers[row],sizeof present->peers[row]))return 0;
 }
 return ml_deploy_slot(present,host)!=0;
}

static unsigned ml_coop_read_roster(HfMod *mod){
 const HfApi *api=HF_API(mod);
 if(ml_coop_role==HF_SESSION_SOLO){
  ml_coop_roster=(MlDeployRoster){.peers={ML_DEPLOY_SOLO_PEER}};
  return 1;
 }
 const HfLocalUser *user=hf_global_LocalUser(mod);
 uint64_t self=0;
 if(!user || api->read((uintptr_t)&user->peer,&self,sizeof self) || !self)return 0;
 if(ml_coop_role==HF_SESSION_HOST){
  MlDeployRoster present={0};
  if(!ml_coop_present_peers(mod,self,&present)){
   /* The mod channel can be ready before the game creates its player manager. */
   present=(MlDeployRoster){.peers={self}};
   for(unsigned i=0;i<sizeof ml_coop_remote/sizeof *ml_coop_remote;i++)
    if(ml_coop_clock-ml_coop_remote[i].seen<=6.f)
     present.peers[i+1u]=ml_coop_remote[i].peer;
  }
  ml_coop_roster=ml_deploy_roster_refresh(ml_coop_roster,&present,self);
  if(api->share_set && __builtin_memcmp(&ml_coop_shared_roster,&ml_coop_roster,sizeof ml_coop_roster) &&
     !api->share_set(mod,ML_DEPLOY_ROSTER_KEY,&ml_coop_roster,sizeof ml_coop_roster))
   ml_coop_shared_roster=ml_coop_roster;
 }else{
  MlDeployRoster roster={0};
  uint64_t host=0;
  if(!api->share_get ||
     api->read((uintptr_t)&user->host_peer,&host,sizeof host) ||
     !host)return 0;
  if(api->share_get(mod,ML_DEPLOY_ROSTER_KEY,&roster,sizeof roster)!=sizeof roster ||
     roster.peers[0]!=host)return 0;
  ml_coop_roster=roster;
 }
 return ml_deploy_slot(&ml_coop_roster,self);
}

static void ml_coop_publish_profiles(HfMod *mod,unsigned local_slot,int locked){
 for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++){
  MlProfile *dest=&ml_coop_deploy_profiles[slot];
  const MlProfile *source=NULL;
  if(local_slot==slot+1u){
   source=&ml_coop_profile;
  }else{
   const uint64_t peer=ml_coop_roster.peers[slot];
   if(peer)for(unsigned i=0;i<sizeof ml_coop_remote/sizeof *ml_coop_remote;i++)
    if(ml_coop_remote[i].peer==peer){source=&ml_coop_remote[i].message.profile;break;}
  }
  if(source){
   if(!__builtin_memcmp(dest,source,sizeof *dest))continue;
   uint32_t tag=ml_coop_profile_tag(source);
   if(locked && tag!=ml_coop_selection.profile_tags[slot])continue;
   *dest=*source;
   ml_coop_tags[slot]=tag;
  }else{
   if(locked || !ml_coop_tags[slot])continue;
   *dest=(MlProfile){0};
   ml_coop_tags[slot]=0;
  }
  ++ml_coop_versions[slot];
 }
 const unsigned before=__atomic_exchange_n(&ml_coop_local_slot,local_slot,__ATOMIC_ACQ_REL);
 if(before!=local_slot)HF_API(mod)->log(mod,"EXOLAB DEPLOY: local player slot=%u",local_slot);
}

/* HellForge replicates this row from the host. Match the roster too, so a
 * newly occupied seat can never inherit a departed player's cargo. */
static void ml_coop_deploy_selection(HfMod *mod,uint32_t state){
 const HfApi *api=HF_API(mod);
 if(ml_coop_role==HF_SESSION_JOINER){

  MlCoopDeployment next={0};
  if(!api->share_get ||
     api->share_get(mod,ML_DEPLOY_SELECTION_KEY,&next,sizeof next)!=sizeof next ||
     __builtin_memcmp(&next.roster,&ml_coop_roster,sizeof next.roster) ||
     !ml_deploy_selection_valid(&next) ||
     (state==HF_STATE_MISSION && !next.locked)){
   if(state==HF_STATE_SHIP || !ml_coop_selection.locked)ml_coop_selection=(MlCoopDeployment){0};
   return;
  }
  ml_coop_selection=next;
  return;
 }
 if(state==HF_STATE_SHIP){
  MlCoopDeployment next={0};
  next.roster=ml_coop_roster;
  for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
   if(!next.roster.peers[i])continue;
   next.frames[i]=(uint8_t)ml_coop_frame(ml_coop_deploy_profiles[i].frame_id);
   if(next.frames[i])next.profile_tags[i]=ml_coop_tags[i];
  }
  ml_deploy_reserve(&next,&ml_coop_selection);
  ml_coop_selection=next;
 }else ml_coop_selection.locked=1;
 if(ml_coop_role==HF_SESSION_HOST && api->share_set &&
    __builtin_memcmp(&ml_coop_shared_selection,&ml_coop_selection,sizeof ml_coop_selection) &&
    !api->share_set(mod,ML_DEPLOY_SELECTION_KEY,&ml_coop_selection,sizeof ml_coop_selection))
  ml_coop_shared_selection=ml_coop_selection;
}
static int ml_coop_from_host(HfMod *mod,uint64_t peer);
static void ml_coop_profile_receive(HfMod *mod,const HfMessageEvent *e){
 if(!e->from || e->bytes!=sizeof(MlCoopProfileMessage))return;
 MlCoopProfileMessage incoming;
 __builtin_memcpy(&incoming,e->data,sizeof incoming);
 if(incoming.kind!=ML_COOP_PROFILE_MESSAGE && incoming.kind!=ML_COOP_FROZEN_PROFILE_MESSAGE)return;
 const MlProfile *p=&incoming.profile;
 if(p->name[sizeof p->name-1] || !ml_safe_text(p->name) ||
    p->frame_id[sizeof p->frame_id-1] || (p->frame_id[0] && !ml_coop_frame(p->frame_id)))return;
 for(unsigned i=0;i<ML_SLOTS;i++)
  if(p->item_ids[i][sizeof p->item_ids[i]-1] ||
     (p->item_ids[i][0] && !ml_safe_id(p->item_ids[i])))return;
 if(incoming.kind==ML_COOP_FROZEN_PROFILE_MESSAGE){
  const unsigned slot=incoming.locked;
  if(ml_coop_role==HF_SESSION_JOINER && ml_coop_locked && ml_coop_selection.locked &&
     slot && slot<=EXOLAB_SQUAD_SIZE && ml_coop_from_host(mod,e->from) &&
     ml_coop_profile_tag(p)==ml_coop_selection.profile_tags[slot-1u])
   if(__builtin_memcmp(&ml_coop_deploy_profiles[slot-1u],p,sizeof *p)){
    ml_coop_deploy_profiles[slot-1u]=*p;
    ml_coop_tags[slot-1u]=ml_coop_selection.profile_tags[slot-1u];
    ++ml_coop_versions[slot-1u];
   }
  return;
 }
 if(incoming.locked>1)return;
 struct MlCoopPeerProfile *slot=NULL,*previous=NULL;
 for(unsigned i=0;i<3;i++){
  struct MlCoopPeerProfile *peer=&ml_coop_remote[i];
  if(peer->peer==e->from){previous=peer;break;}
  if(!slot && (!peer->peer || ml_coop_clock-peer->seen>6.f))slot=peer;
 }
 if(previous)slot=previous;
 if(!slot)return;
 *slot=(struct MlCoopPeerProfile){e->from,ml_coop_clock,incoming};
 /* A live mod-channel sender can reach the picker before its player-manager row exists. */
 if(ml_coop_role==HF_SESSION_HOST && ml_coop_locked && ml_coop_selection.locked){
  unsigned existing=ml_deploy_slot(&ml_coop_selection.roster,e->from);
  if(existing && ml_coop_selection.frames[existing-1u])return;
  uint32_t tag=ml_coop_profile_tag(p);
  unsigned seat=ml_deploy_join(&ml_coop_selection,e->from,ml_coop_frame(p->frame_id),tag);
  if(seat){
   ml_coop_roster=ml_coop_selection.roster;
   ml_coop_deploy_profiles[seat-1u]=*p;
   ml_coop_tags[seat-1u]=tag;
   ++ml_coop_versions[seat-1u];
   ml_coop_sync_delay=0.f;
  }
 }
}
typedef struct MlCoopScoutEffect {uint32_t kind,network,mode;} MlCoopScoutEffect;
static struct MlCoopScoutPeer {
 uint64_t peer;
 uint32_t network,mode;
 float seen;
} ml_coop_scout[3];
static void ml_coop_scout_receive(const HfMessageEvent *e){
 if(e->bytes!=sizeof(MlCoopScoutEffect) || !e->from)return;
 MlCoopScoutEffect msg;
 __builtin_memcpy(&msg,e->data,sizeof msg);
 if(msg.kind!=ML_COOP_SCOUT_VFX_MESSAGE || msg.network>=0x7fffu || msg.mode>5u)return;
 for(unsigned i=0;i<3;i++)if(ml_coop_scout[i].peer==e->from){
  ml_coop_scout[i]=(struct MlCoopScoutPeer){e->from,msg.network,msg.mode,ml_coop_clock};
  return;
 }
 if(!msg.mode)return;
 for(unsigned i=0;i<3;i++)if(!ml_coop_scout[i].peer || ml_coop_clock-ml_coop_scout[i].seen>1.f){
  ml_coop_scout[i]=(struct MlCoopScoutPeer){e->from,msg.network,msg.mode,ml_coop_clock};
  return;
 }
}
void exolab_coop_scout_remote(HfMod *mod,unsigned index,uint32_t *entity,uint32_t *mode){
 *entity=*mode=0;
 if(index>=3)return;
 const struct MlCoopScoutPeer *slot=&ml_coop_scout[index];
 const HfApi *api=HF_API(mod);
 if(!slot->mode || ml_coop_clock-slot->seen>.8f || !api->entity_of_network ||
    api->game_state(mod)!=HF_STATE_MISSION)return;
 const uint32_t candidate=api->entity_of_network(mod,slot->network);
 MlTurretEntity d;
 if(ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),candidate,&d) &&
    exolab_chassis_frame(d.resource)==1u){
  *entity=candidate;
  *mode=slot->mode;
 }
}
static struct MlCoopAvatar {uint64_t peer;uint32_t entity;} ml_coop_avatars[EXOLAB_SQUAD_SIZE];
static unsigned ml_coop_seat_reports;
static unsigned ml_coop_rpc_reports,ml_coop_crew_reports;
static int ml_coop_peer_row(HfMod *mod,uint64_t peer,uintptr_t *base,unsigned *row){
 const HfApi *api=HF_API(mod);
 const HfPlayerManager *players=hf_global_PlayerManager(mod);
 uint32_t count=0;
 if(!peer || !players || api->read((uintptr_t)&players->count,&count,4) ||
    !count || count>EXOLAB_SQUAD_SIZE)return 0;
 for(unsigned i=0;i<count;i++){
  uint64_t candidate=0;
  if(api->read((uintptr_t)players+0x2c8u+0x38u*i,&candidate,8) || candidate!=peer)continue;
  *base=(uintptr_t)players;
  *row=i;
  return 1;
 }
 return 0;
}
static void ml_coop_player_avatar(HfMod *mod,const HfPlayerEvent *event,void *unused){
 (void)mod;(void)unused;
 if(!event || !event->peer)return;
 struct MlCoopAvatar *free_slot=NULL;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  struct MlCoopAvatar *slot=&ml_coop_avatars[i];
  if(slot->peer==event->peer){
   *slot=event->info.kind==HF_ON_PLAYER_DOWN?(struct MlCoopAvatar){0}:
         (struct MlCoopAvatar){event->peer,event->entity};
   return;
  }
  if(!slot->peer && !free_slot)free_slot=slot;
 }
 if(free_slot && event->info.kind==HF_ON_PLAYER_SPAWN && event->entity)
  *free_slot=(struct MlCoopAvatar){event->peer,event->entity};
}

static int ml_coop_peer_driving(HfMod *mod,uint64_t peer,uint32_t vehicle){
 const HfApi *a=HF_API(mod);
 size_t dll_size=0,exe_size=0;
 uintptr_t game=a->module_base("game.dll",&dll_size);
 if(!game || dll_size!=74727424u || !a->module_base("helldivers2.exe",&exe_size) ||
    exe_size!=60719104u || !a->entity_of_network)return 0;
 uintptr_t player_base=0;
 unsigned i=0;
 uint32_t count=0,avatar=0,player_entity=0,spawn_avatar=0;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)
  if(ml_coop_avatars[i].peer==peer)spawn_avatar=ml_coop_avatars[i].entity;
 if(ml_coop_peer_row(mod,peer,&player_base,&i)){
  uint32_t network=UINT32_MAX;
  uintptr_t player=0;
  if(!a->read(player_base+0xe8u+8u*i,&player,8) && player)
   a->read(player+8,&player_entity,4);
  if(!a->read(player_base+0x3a8u+0x20u*i,&network,4) && network<0x7fffu)
   avatar=a->entity_of_network(mod,network);
 }
 if(!avatar && !player_entity && !spawn_avatar){
  if(ml_coop_seat_reports<8u){
   ml_coop_seat_reports++;
   a->log(mod,"EXOLAB COOP: no player identity for driver check hull=%u",vehicle);
  }
  return 0;
 }
 /* Same occupied seat table and build guard as the local sprint adapter. */
 uintptr_t bus=0,manager=0,seaters=0,rows=0;
 if(a->read(game+0x3326e68u,&bus,8) || !bus ||
    a->read(bus+7948u,&count,4) || count>512)return 0;
 for(unsigned i=0;i<count && !manager;i++){
  const uintptr_t entry=bus+7952u+16u*i;
  uint32_t type=0;
  if(!a->read(entry+8,&type,4) && type==117u)a->read(entry,&manager,8);
 }
 if(!manager || a->read(manager+12,&count,4) || count>4096 ||
    a->read(manager+56,&seaters,8) || !seaters || a->read(manager+72,&rows,8) || !rows)return 0;
 uint32_t seat_actor=0,seat_flags=0;
 unsigned seat_index=UINT32_MAX;
 for(unsigned i=0;i<count;i++){
  uintptr_t obj=0;
  uint32_t actor=0,flags=0,occupied=0;
  uint8_t seat=1;
  if(!a->read(seaters+8u*i,&obj,8) && obj &&
     !a->read(obj+8,&actor,4) && actor &&
     !a->read(obj+20,&flags,4) &&
     !a->read(rows+64u*i,&occupied,4) && occupied==vehicle &&
     !a->read(rows+64u*i+48,&seat,1)){
   /* A replica need not set the local controller's active bit. Match
      the live driver row to this peer's avatar and exact vehicle instance. */
   if(!seat && (actor==avatar || actor==player_entity || actor==spawn_avatar))return 1;
   seat_actor=actor;seat_flags=flags;seat_index=seat;
  }
 }
 if(ml_coop_seat_reports<8u){
  ml_coop_seat_reports++;
  a->log(mod,"EXOLAB COOP: driver seat mismatch hull=%u actor=%u seat=%u flags=%x player=%u network_avatar=%u spawn_avatar=%u",
         vehicle,seat_actor,seat_index,seat_flags,player_entity,avatar,spawn_avatar);
 }
 return 0;
}

static void ml_tesla_pose_seat(uint32_t hull);
static void ml_tesla_pose_track(uint32_t hull,uint64_t resource);
static int ml_coop_seat_rpc(HfMod *mod,const HfRpcEvent *event,void *unused){
 (void)unused;
 const HfApi *api=HF_API(mod);
 if(api->game_state(mod)!=HF_STATE_MISSION || !api->entity_of_network)
  return HF_RPC_KEEP;
 int32_t first,second,seat;
 HfRpc_request_enter_seat_collection enter;
 HfRpc_request_seat_success success;
 if(!hf_rpc_request_enter_seat_collection_read(event,&enter)){
  first=enter.entity;second=enter.entity_2;seat=enter.arg2;
 }else if(!hf_rpc_request_seat_success_read(event,&success)){
  first=success.entity;second=success.entity_2;seat=success.seat_index;
 }else return HF_RPC_KEEP;
 if(first<0 || first>=0x7fff || second<0 || second>=0x7fff)return HF_RPC_KEEP;
 const uint32_t a=api->entity_of_network(mod,(uint32_t)first);
 const uint32_t b=api->entity_of_network(mod,(uint32_t)second);
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 MlTurretEntity entity;
 if((ml_turret_describe(mod,describe,a,&entity) && exolab_chassis_frame(entity.resource)) ||
    (ml_turret_describe(mod,describe,b,&entity) && exolab_chassis_frame(entity.resource))){
  if(ML_ENABLE_TESLA && event->rpc==HF_RPC_REQUEST_SEAT_SUCCESS && seat==0)
   ml_tesla_pose_seat(entity.entity);
  if(ml_coop_rpc_reports<32u){
   ml_coop_rpc_reports++;
   api->log(mod,"EXOLAB COOP SEAT RPC: %s net=%u/%u local=%u/%u seat_or_role=%d hull=%u",
            event->rpc==HF_RPC_REQUEST_SEAT_SUCCESS?"success":"enter",first,second,a,b,seat,entity.entity);
  }
 }
 return HF_RPC_KEEP;
}

#define ML_COOP_CREW_MESSAGE UINT32_C(0x45588801)
typedef struct MlCrewMessage {
 uint32_t kind,network;
 MlCrewPose pose;
} MlCrewMessage;
static struct MlCrewPeer {
 uint64_t peer;
 uint32_t entity,unit;
 float seen;
 MlCrewPose pose;
} ml_coop_crew[EXOLAB_SQUAD_SIZE-1];
static void ml_coop_crew_receive(HfMod *mod,const HfMessageEvent *event){
 if(!event->from || event->bytes!=sizeof(MlCrewMessage))return;
 MlCrewMessage msg;
 __builtin_memcpy(&msg,event->data,sizeof msg);
 const HfApi *api=HF_API(mod);
 if(msg.kind!=ML_COOP_CREW_MESSAGE || msg.network>=0x7fffu || !api->entity_of_network ||
    (msg.pose.flags&~(ML_CREW_HORN|ML_CREW_CHIN|ML_CREW_SHOT|ML_CREW_GAIT|
                     ML_CREW_GLADIUS_LEFT|ML_CREW_GLADIUS_RIGHT|ML_CREW_STRIDE_MASK)) ||
    ((msg.pose.flags&ML_CREW_STRIDE_MASK) && !(msg.pose.flags&ML_CREW_GAIT)) ||
    ((msg.pose.flags&ML_CREW_GAIT) &&
     !(msg.pose.gait>=.5f && msg.pose.gait<=10.f && msg.pose.walk_gait>=.5f && msg.pose.walk_gait<=10.f)) ||
    !(msg.pose.yaw>=-1.58f && msg.pose.yaw<=1.58f && msg.pose.pitch>=-.97f && msg.pose.pitch<=.71f))return;
 uint32_t entity=api->entity_of_network(mod,msg.network);
 MlTurretEntity hull;
 uintptr_t player_base;
 unsigned player_row;
 /* This channel drives presentation only. Gameplay utility requests
    continue to require the native driver row on the host. */
 if(!ml_coop_peer_row(mod,event->from,&player_base,&player_row) ||
    !ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&hull) ||
    hull.network!=msg.network || !hull.unit || !exolab_chassis_frame(hull.resource))return;
 struct MlCrewPeer *target=NULL,*available=NULL;
 for(unsigned i=0;i<sizeof ml_coop_crew/sizeof *ml_coop_crew;i++){
  struct MlCrewPeer *slot=&ml_coop_crew[i];
  if(slot->peer && slot->peer!=event->from && slot->entity==entity &&
     slot->unit==hull.unit && ml_coop_clock-slot->seen<=.45f && slot->pose.flags)return;
  if(slot->peer==event->from)target=slot;
  if(!available && (!slot->peer || ml_coop_clock-slot->seen>.45f))available=slot;
 }
 if(!target)target=available;
 if(target){
  if(ml_coop_crew_reports<12u && target->pose.flags!=msg.pose.flags){
   ml_coop_crew_reports++;
   api->log(mod,"EXOLAB COOP CREW: received flags=%x hull=%u net=%u",msg.pose.flags,entity,msg.network);
  }
  *target=(struct MlCrewPeer){event->from,entity,hull.unit,ml_coop_clock,msg.pose};
 }
}
int exolab_coop_crew_remote(HfMod *mod,unsigned index,uint32_t *unit,MlCrewPose *pose){
 if(index>=sizeof ml_coop_crew/sizeof *ml_coop_crew || HF_API(mod)->game_state(mod)!=HF_STATE_MISSION)return 0;
 const struct MlCrewPeer *slot=&ml_coop_crew[index];
 MlTurretEntity hull;
 if(!slot->peer || ml_coop_clock-slot->seen>.45f ||
    !ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),slot->entity,&hull) ||
    hull.unit!=slot->unit || !exolab_chassis_frame(hull.resource))return 0;
 *unit=slot->unit;
 *pose=slot->pose;
 if(ml_coop_clock-slot->seen>.085f)pose->flags&=~ML_CREW_SHOT;
 return 1;
}
enum {ML_COOP_SUPPORT=1,ML_COOP_SMOKE=2,ML_COOP_UTILITY_STATE=3,ML_COOP_MELTDOWN=4,ML_COOP_MELTDOWN_ACK=5,
      ML_COOP_SHEPHERD=6};
static int ml_coop_from_host(HfMod *mod,uint64_t peer){
 const HfLocalUser *user=hf_global_LocalUser(mod);
 uint64_t host=0;
 return peer && user && !HF_API(mod)->read((uintptr_t)&user->host_peer,&host,sizeof host) && peer==host;
}
#include "ml_coop_effects.h"
typedef struct MlCoopUtilityMessage {
 uint32_t kind,network,action,charges;
 float direction[3],cooldown;
} MlCoopUtilityMessage;
static int ml_coop_utility_send(HfMod *mod,uint32_t action,uint32_t network,const float *direction){
 if(network>=0x7fffu || !HF_API(mod)->send)return 0;
 MlCoopUtilityMessage msg={.kind=ML_COOP_UTILITY_MESSAGE,.network=network,.action=action};
 if(direction)__builtin_memcpy(msg.direction,direction,sizeof msg.direction);
 return HF_API(mod)->send(mod,HF_TO_HOST,&msg,sizeof msg)==0;
}
static void ml_coop_utility_state(HfMod *mod,uint64_t peer,uint32_t network,uint32_t utility,
                                  uint32_t charges,float cooldown){
 if(!HF_API(mod)->send)return;
 const MlCoopUtilityMessage msg={.kind=ML_COOP_UTILITY_MESSAGE,.network=network,
  .action=ML_COOP_UTILITY_STATE,.charges=charges,.direction={(float)utility,0,0},.cooldown=cooldown};
 HF_API(mod)->send(mod,peer,&msg,sizeof msg);
}
static void ml_coop_utility_receive(HfMod *mod,const HfMessageEvent *event);
static void ml_guillotine_release_receive(HfMod *mod,const HfMessageEvent *event);
static void ml_piledriver_receive(HfMod *mod,const HfMessageEvent *event);
static void ml_coop_message(HfMod *mod,const HfEventInfo *event,void *unused){
 (void)unused;
 if(!event || event->kind!=HF_ON_MESSAGE || event->size<sizeof(HfMessageEvent))return;
 const HfMessageEvent *message=(const HfMessageEvent*)event;
 const uint32_t state=HF_API(mod)->game_state(mod);
 if(state==HF_STATE_SHIP || state==HF_STATE_PREPARE_MISSION || state==HF_STATE_MISSION)
  ml_coop_profile_receive(mod,message);
 if(state==HF_STATE_MISSION){
  ml_coop_scout_receive(message);
  ml_coop_crew_receive(mod,message);
  ml_coop_utility_receive(mod,message);
  ml_guillotine_release_receive(mod,message);
  ml_coop_effect_receive(mod,message);
  ml_piledriver_receive(mod,message);
 }
}
static void ml_coop_reset(void){
 ml_coop_effect_reset();
 ml_coop_seat_reports=0;
 ml_coop_rpc_reports=ml_coop_crew_reports=0;
 ml_coop_profile_valid=ml_coop_locked=ml_coop_icon_frame=0;
 __builtin_memset(ml_coop_remote,0,sizeof ml_coop_remote);
 __builtin_memset(ml_coop_scout,0,sizeof ml_coop_scout);
 __builtin_memset(ml_coop_crew,0,sizeof ml_coop_crew);
 __builtin_memset(ml_coop_avatars,0,sizeof ml_coop_avatars);
 ml_coop_roster=(MlDeployRoster){0};
 ml_coop_shared_roster=(MlDeployRoster){0};
 ml_coop_selection=(MlCoopDeployment){0};
 ml_coop_shared_selection=(MlCoopDeployment){0};
 __builtin_memset(ml_coop_tags,0,sizeof ml_coop_tags);
 __builtin_memset(ml_coop_deploy_profiles,0,sizeof ml_coop_deploy_profiles);
 __atomic_store_n(&ml_coop_local_slot,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&ml_coop_local_assault_denied,0u,__ATOMIC_RELEASE);
 ml_coop_sync_delay=0.f;
}
static void ml_editor_session(HfMod*,unsigned,uint64_t,float);
static void tune_session(HfMod*,unsigned,uint64_t,unsigned,float);
static void ml_coop_tick(HfMod *mod,uint32_t state,float dt){
 const HfApi *api=HF_API(mod);
 HfSession session={0};
 if(api->session)api->session(mod,&session);
 uint64_t tune_peer=0;
 const HfLocalUser *tune_user=hf_global_LocalUser(mod);
 if(tune_user && session.role!=HF_SESSION_SOLO &&
    api->read((uintptr_t)(session.role==HF_SESSION_HOST?&tune_user->peer:&tune_user->host_peer),&tune_peer,sizeof tune_peer))tune_peer=0;
 tune_session(mod,session.role,tune_peer,session.version,dt);
 ml_editor_session(mod,session.role,tune_peer,dt);
 if(ml_coop_role!=session.role){
  /* A host change during a mission must never reassign existing hulls. */
  if((state!=HF_STATE_MISSION && state!=HF_STATE_PREPARE_MISSION) || !ml_coop_locked)ml_coop_reset();
  else if(session.role==HF_SESSION_HOST){
   ml_coop_shared_roster=(MlDeployRoster){0};
   ml_coop_shared_selection=(MlCoopDeployment){0};
   ml_coop_sync_delay=0.f;
  }
  if(state==HF_STATE_MISSION || state==HF_STATE_PREPARE_MISSION)
   api->log(mod,"EXOLAB SESSION: role %u -> %u state=%u roster_locked=%d",
            ml_coop_role,session.role,state,ml_coop_locked);
  ml_coop_role=session.role;
 }
 if(dt>0.f && dt<=1.f)ml_coop_clock+=dt;
 if(state==HF_STATE_NONE || state==HF_STATE_TITLE || state==HF_STATE_SPLASH){
  ml_coop_reset();
  return;
 }
 if(state!=HF_STATE_SHIP && state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION)return;
 ml_coop_locked=state!=HF_STATE_SHIP;
 int changed=0;
 if(!ml_coop_locked){
  const MlProfile *saved=ml_saved_profile();
  const MlProfile selected=saved?*saved:(MlProfile){0};
  changed=__builtin_memcmp(&selected,&ml_coop_profile,sizeof selected)!=0;
  ml_coop_profile=selected;
  ml_coop_icon_frame=ml_coop_frame(selected.frame_id);
  ml_coop_profile_valid=ml_coop_icon_frame!=0;
  /* Keep the last ship mapping and deployed equipment throughout the mission. */
  ml_coop_publish_profiles(mod,ml_coop_read_roster(mod),0);
 }
 if(ml_coop_locked && ml_coop_role==HF_SESSION_JOINER && !ml_coop_profile_valid){
  const MlProfile *saved=ml_saved_profile();
  if(saved){ml_coop_profile=*saved;ml_coop_icon_frame=ml_coop_frame(saved->frame_id);ml_coop_profile_valid=ml_coop_icon_frame!=0;}
 }
 if(ml_coop_locked && ml_coop_role==HF_SESSION_JOINER){
  /* A reconnect can enter straight into the mission without an F6/ship tick. */
  const HfLocalUser *user=hf_global_LocalUser(mod);
  uint64_t local=0,host=0;
  MlDeployRoster roster={0};
  if(user && api->share_get &&
     !api->read((uintptr_t)&user->peer,&local,sizeof local) &&
     !api->read((uintptr_t)&user->host_peer,&host,sizeof host) &&
     api->share_get(mod,ML_DEPLOY_ROSTER_KEY,&roster,sizeof roster)==sizeof roster &&
     ml_deploy_slot(&roster,host)){
   ml_coop_roster=roster;
   __atomic_store_n(&ml_coop_local_slot,ml_deploy_slot(&roster,local),__ATOMIC_RELEASE);
  }
 }
 if(ml_coop_locked && ml_coop_role==HF_SESSION_HOST && ml_coop_selection.locked &&
    ml_deploy_roster_is_solo(&ml_coop_roster) && ml_deploy_roster_is_solo(&ml_coop_selection.roster)){
  const HfLocalUser *user=hf_global_LocalUser(mod);
  uint64_t self=0;
  if(!user || api->read((uintptr_t)&user->peer,&self,sizeof self) ||
     !ml_deploy_rebind_solo_host(&ml_coop_selection,&ml_coop_roster,self))return;
  if(self!=ML_DEPLOY_SOLO_PEER){
   ml_coop_sync_delay=0.f;
   api->log(mod,"EXOLAB DEPLOY: solo deployment bound to multiplayer host in slot 1");
  }
 }
 if(ml_coop_locked && ml_coop_role==HF_SESSION_HOST && ml_coop_selection.locked &&
    api->share_set && __builtin_memcmp(&ml_coop_shared_roster,&ml_coop_roster,sizeof ml_coop_roster) &&
    !api->share_set(mod,ML_DEPLOY_ROSTER_KEY,&ml_coop_roster,sizeof ml_coop_roster))
  ml_coop_shared_roster=ml_coop_roster;
 ml_coop_deploy_selection(mod,state);
 const unsigned slot=exolab_local_deploy_slot();
 if(ml_coop_locked && ml_coop_role==HF_SESSION_JOINER && ml_coop_selection.locked)
  ml_coop_publish_profiles(mod,slot,1);
 __atomic_store_n(&ml_coop_local_assault_denied,
  exolab_coop_slot_frame(slot)==EXOLAB_ASSAULT_FRAME && !exolab_coop_slot_variant(slot),__ATOMIC_RELEASE);
 if(dt>0.f && dt<=1.f)ml_coop_sync_delay-=dt;
 if(!changed && ml_coop_sync_delay>0.f)return;
 if(session.role!=HF_SESSION_SOLO && api->send){
  /* Failed sends are throttled and logged only when their status changes. */
  static int previous_send_status;
  const MlCoopProfileMessage message={ML_COOP_PROFILE_MESSAGE,ml_coop_locked,ml_coop_profile};
  const int status=api->send(mod,HF_TO_ALL,&message,sizeof message);
  if(status!=previous_send_status){
   api->log(mod,"EXOLAB SESSION: profile send status=%d role=%u slot=%u",status,session.role,slot);
   previous_send_status=status;
  }
  if(status){ml_coop_sync_delay=1.f;return;}
  if(session.role==HF_SESSION_HOST && ml_coop_selection.locked)
   for(unsigned seat=1;seat<=EXOLAB_SQUAD_SIZE;seat++){
    const MlProfile *profile=ml_coop_slot_profile(exolab_coop_slot_frame(seat),seat);
    if(profile && exolab_coop_slot_variant(seat)){
     const MlCoopProfileMessage frozen={ML_COOP_FROZEN_PROFILE_MESSAGE,seat,*profile};
     if(api->send(mod,HF_TO_ALL,&frozen,sizeof frozen)){ml_coop_sync_delay=1.f;return;}
    }
   }
 }
 ml_coop_sync_delay=1.f;
}
uint32_t exolab_coop_deployment_icon_frame(void){return ml_coop_icon_frame;}
const char *exolab_coop_deployment_name(void){
 const MlProfile *p=ml_running_profile();
 return p && p->name[0]?p->name:"unverified";
}
uint32_t exolab_coop_deployment_frame(void){
 const MlProfile *p=ml_running_profile();
 return p?ml_coop_frame(p->frame_id):0;
}
static unsigned ml_coop_chassis_frame(uint64_t resource){
 return exolab_chassis_frame(resource);
}
static const MlProfile *ml_coop_chassis_profile(uint64_t resource){
 return ml_coop_slot_profile(exolab_chassis_frame(resource),exolab_chassis_slot(resource));
}
uint64_t exolab_chassis_loadout_revision(uint64_t resource){
 unsigned slot=exolab_chassis_slot(resource);
 if(!ml_coop_slot_profile(exolab_chassis_frame(resource),slot))return 0;
 return ((uint64_t)ml_coop_versions[slot-1u]<<32)|slot;
}
int exolab_chassis_arms_ready(uint64_t resource){
 return !ml_profile_arm_problem(ml_coop_chassis_profile(resource),NULL);
}
int exolab_chassis_profile_ready(uint64_t resource){
 return ml_coop_chassis_profile(resource)!=NULL;
}
const char *exolab_coop_chassis_name(uint64_t resource){
 const MlProfile *profile=ml_coop_chassis_profile(resource);
 return profile && profile->name[0]?profile->name:NULL;
}
static void ml_coop_event(HfMod *mod,const char *event,uint32_t entity,uint32_t network,
                          uint64_t resource,const char *view,const char *detail){
 const MlProfile *p=ml_coop_chassis_profile(resource);
 unsigned frame=ml_coop_chassis_frame(resource);
 HF_API(mod)->log(mod,"EXOLAB COOP event=%s role=%s view=%s entity=%u net=%u frame=%s loadout=\"%s\" detail=%s",
  event,ml_coop_role==HF_SESSION_HOST?"host":ml_coop_role==HF_SESSION_JOINER?"client":"solo",
   view,entity,network,frame?exolab_frame_label(frame):"unknown",p?p->name:"unverified",detail);
}
static void ml_coop_spawn(HfMod *mod,const HfSpawnEvent *e,void *unused){
 (void)unused;
 if(e && ml_coop_chassis_frame(e->resource)){
  if(ML_ENABLE_TESLA){
   const uint32_t state=HF_API(mod)->game_state(mod);
   if(state==HF_STATE_MISSION || state==HF_STATE_PREPARE_MISSION)
    ml_tesla_pose_track(e->entity,e->resource);
  }
  __atomic_store_n(&ml_effect_yard_spawn,1u,__ATOMIC_RELEASE);
  ml_coop_event(mod,"deployed",e->entity,e->network,e->resource,"observer",e->authority?"authority":"replica");
 }
}
static void ml_coop_entity_event(HfMod *mod,const char *event,uint32_t entity,const char *view,const char *detail){
 MlTurretEntity d;
 if(ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d) && ml_coop_chassis_frame(d.resource))
  ml_coop_event(mod,event,entity,d.network,d.resource,view,detail);
}
static void ml_coop_destroyed(HfMod *mod,const HfKillEvent *e,void *unused){
 (void)unused;
 if(e)ml_coop_entity_event(mod,"destroyed",e->victim,"observer","kill event");
}
static MlTurretEntity ml_coop_last_pilot;
static void ml_coop_crew_send(HfMod *mod,MlCrewPose pose,float dt){
 static float delay;
 static uint32_t last_flags,last_shots;
 static uint32_t last_network=UINT32_MAX;
 const HfApi *api=HF_API(mod);
 if(ml_coop_role==HF_SESSION_SOLO || !api->send){last_flags=0;delay=0.f;return;}
 uint32_t network=ml_coop_last_pilot.entity?ml_coop_last_pilot.network:UINT32_MAX;
 if(network>=0x7fffu || !pose.flags){
  if(!last_flags || last_network>=0x7fffu)return;
  network=last_network;
  pose=(MlCrewPose){0};
 }
 if(dt>0.f && dt<=1.f)delay-=dt;
 if(delay>0.f && (last_flags&~(ML_CREW_SHOT|ML_CREW_STRIDE_MASK))==(pose.flags&~(ML_CREW_SHOT|ML_CREW_STRIDE_MASK)) &&
    last_network==network && last_shots==pose.shots)return;
 const MlCrewMessage msg={ML_COOP_CREW_MESSAGE,network,pose};
 if(api->send(mod,HF_TO_ALL,&msg,sizeof msg))return;
 delay=.06f;
 last_flags=pose.flags;
 last_shots=pose.shots;
 last_network=network;
}
static void ml_coop_pilot(HfMod *mod,uint32_t entity,uint32_t unit){
 if(entity==ml_coop_last_pilot.entity && unit==ml_coop_last_pilot.unit){
  if(entity){
   MlTurretEntity current;
   if(ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&current) &&
      current.unit==unit && current.resource==ml_coop_last_pilot.resource)
    ml_coop_last_pilot=current;
  }
  return;
 }
 if(ml_coop_last_pilot.entity)
  ml_coop_event(mod,"pilot_exit",ml_coop_last_pilot.entity,ml_coop_last_pilot.network,
   ml_coop_last_pilot.resource,"pilot","local seat released");
 ml_coop_last_pilot=(MlTurretEntity){0};
 MlTurretEntity d;
 if(ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d) &&
    d.unit==unit && ml_coop_chassis_frame(d.resource)){
  ml_coop_last_pilot=d;
  ml_coop_event(mod,"pilot_enter",entity,d.network,d.resource,"pilot","local seat acquired");
 }
}
static struct {uint32_t entity;float last;} ml_coop_service[64];
void exolab_coop_resupply(HfMod *mod,uint32_t entity){
 unsigned i=entity%64;
 if(ml_coop_service[i].entity!=entity || ml_coop_clock-ml_coop_service[i].last>1.6f)
  ml_coop_entity_event(mod,"resupply",entity,ml_coop_last_pilot.entity==entity?"pilot":"observer","service rack");
 ml_coop_service[i].entity=entity;
 ml_coop_service[i].last=ml_coop_clock;
}
#endif


