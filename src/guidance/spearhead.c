/* MLS/FAF-7 Ballista v0.7.1 (EXOLab unified) — left and right arm launchers.
 * The native target-bound launch and 30-degree loft algorithm originate in
 * the verified v0.5.3 source/spearhead_lock.h, kept as a separate module.
 * HellForge SDK 18, game build 25480438, EXOLab Arsenal ABI 1.
 * No vanilla assets are edited and no legacy weapon tests are registered.
 */
#include "sdk/hellforge_mod.h"
#include "../core/ml_arsenal_api.h"
#include "../core/ml_frv_chin.h"
#include <stdint.h>
#include <stddef.h>

#define PATRIOT_ROCKET UINT64_C(0x824B7E0C4C879EB5)
#define SPEAR_ENTITY HF_ENTITY_FAF14_SPEAR
#define SPEAR_TYPE HF_PROJECTILE_FAF14_SPEAR

__declspec(dllimport) void* __stdcall GetModuleHandleA(const char*);
__declspec(dllimport) void* __stdcall GetProcAddress(void*,const char*);
__declspec(dllimport) void* __stdcall GetForegroundWindow(void);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void*,unsigned long*);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
typedef const MlArsenalApi* (*MlGetArsenal)(uint32_t);
#include "spearhead_lock.h"
#include "exolab_guidance_runtime.h"

/* Same verified physics query as Ballista LOS, used to converge the chin
 * gun's muzzle onto the local camera's center ray. */
int exolab_reticle_world(HfMod *mod){
 const HfApi *api=HF_API(mod);
 uintptr_t world=0,physics=0;
 if(!sl_native_los_ready||!sl_ptr(mod,sl_game+0x346BFA0,&world))return -1;
 uint32_t id=0;
 for(;id<4;id++){
  uintptr_t candidate=0;
  if(!api->read(sl_exe+0x27BAB30+(uintptr_t)id*8,&candidate,8)&&candidate==world)break;
 }
 if(id==4||!sl_ptr(mod,sl_exe+0x27BA870+(uintptr_t)id*0xB0+0x20,&physics))return -1;
 return (int)id;
}

int exolab_reticle_world_hit(uint32_t id,const float camera[3],const float forward[3],
                           float distance,const uint32_t own[5],float target[3],
                           float *hit_distance,uint32_t *hit_unit){
 BallistaRayFn raycast=(BallistaRayFn)(sl_exe+0x7F4590);
 float start[3]={camera[0],camera[1],camera[2]}, travelled=0.f;
 for(unsigned pass=0;pass<10&&distance>0.03f;pass++){
  BallistaPhysicsHit hit={0};
  uint32_t count=raycast(id,start,forward,distance,1,5,0x6AC38F0Cu,0x80000001u,own[0],&hit,1);
  if(!count)return 0;
  if(count!=1||!(hit.distance>=0.f&&hit.distance<=distance))return -1;
  int skip=0;
  for(unsigned i=0;i<5;i++)skip|=own[i]&&own[i]==hit.unit;
  if(!skip){
   if(!sl_valid(hit.point[0])||!sl_valid(hit.point[1])||!sl_valid(hit.point[2]))return -1;
   for(unsigned i=0;i<3;i++)target[i]=hit.point[i];
   if(hit_distance)*hit_distance=travelled+hit.distance;
   if(hit_unit)*hit_unit=hit.unit;
   return 1;
  }
  float step=hit.distance+0.03f;
  travelled+=step;
  for(unsigned i=0;i<3;i++)start[i]+=step*forward[i];
  distance-=step;
 }
 return -1;
}

int exolab_reticle_hit_unit(HfMod *mod,const float camera[3],const float forward[3],
                           float distance,const uint32_t own[5],float target[3],
                           float *hit_distance,uint32_t *hit_unit){
 const int world=exolab_reticle_world(mod);
 return world<0?-1:exolab_reticle_world_hit((uint32_t)world,camera,forward,distance,own,target,hit_distance,hit_unit);
}
int exolab_reticle_hit(HfMod *mod,const float camera[3],const float forward[3],
                      float distance,const uint32_t own[5],float target[3],float *hit_distance){
 return exolab_reticle_hit_unit(mod,camera,forward,distance,own,target,hit_distance,NULL);
}

int exolab_chin_converge(HfMod *mod,const MlSupportMount *mount,float muzzle[3],float direction[3]){
 float view[16],focal;
 if(!exolab_utility_camera(mod,view,&focal))
  return exolab_utility_aim(mod,mount->chassis,muzzle,direction);
 float forward[3]={view[4],view[5],view[6]}, target[3];
 const float length2=forward[0]*forward[0]+forward[1]*forward[1]+forward[2]*forward[2];
 if(!(length2>.5f && length2<2.f))return 0;
 const float inv=1.f/sl_sqrt(length2);
 for(unsigned i=0;i<3;i++)forward[i]*=inv;
 uint32_t own[5]={mount->chassis_unit,mount->weapon_unit,0,0,0};
 SlEntity avatar;
 if(sl_descriptor(mod,sl_local_avatar(mod),&avatar))own[2]=avatar.unit;
 HfMountManager *mounts=hf_global_MountManager(mod);
 uintptr_t rows=0;
 uint32_t index=0,arms[2];
 if(mounts && sl_lookup(mod,(uintptr_t)mounts+0x20,mount->chassis,&index) && index<0x100000u &&
    !HF_API(mod)->read((uintptr_t)&mounts->records,&rows,sizeof rows) && rows &&
    !HF_API(mod)->read(rows+24ull*index,arms,sizeof arms)){
  for(unsigned i=0;i<2;i++){
   SlEntity arm;
   if(sl_descriptor(mod,arms[i],&arm))own[3+i]=arm.unit;
  }
 }
 const int hit=exolab_reticle_hit(mod,view+12,forward,250.f,own,target,NULL);
 float ahead=0.f;
 if(hit==1)for(unsigned i=0;i<3;i++)ahead+=(target[i]-muzzle[i])*forward[i];
 if(hit!=1 || ahead<1.f)for(unsigned i=0;i<3;i++)target[i]=view[12+i]+120.f*forward[i];
 float distance2=0.f;
 for(unsigned i=0;i<3;i++){direction[i]=target[i]-muzzle[i];distance2+=direction[i]*direction[i];}
 if(!(distance2>.01f && distance2<90000.f))return 0;
 const float normalize=1.f/sl_sqrt(distance2);
 for(unsigned i=0;i<3;i++)direction[i]*=normalize;
 return 1;
}

static void on_entities_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;sl_entities_ready(mod);
}
static void on_projectiles_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 if(sl_ready){
  sl_swarm_ready=sl_swarm_registered=0;
  sl_pair_problem(1,"Swarm is waiting for launcher and seeker verification.");
  sl_swarm_configure(mod);
 }
}
static void on_spawn(HfMod *mod,const HfEventInfo *event,void *user){
 (void)user;sl_on_spawn(mod,(const HfSpawnEvent*)event);
}
static void on_kill(HfMod *mod,const HfEventInfo *event,void *user){
 (void)user;sl_on_kill(mod,(const HfKillEvent*)event);
}
static void on_mission_end(HfMod *mod,const HfEventInfo *event,void *user){
 (void)event;(void)user;sl_uplink_reset_mission(mod);
 for(unsigned i=0;i<2;i++)sl_swarm_cancel(i);
 for(unsigned i=2;i<4;i++)sl_pending_launches[i]=(SlPendingLaunch){0};
 sl_swarm_cue_pending=0;
}
static void on_tick(HfMod *mod,float dt,void *user){
 (void)user;sl_tick(mod,dt);sl_audio_tick(mod,dt);sl_swarm_audio_tick(mod);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi *api,HfMod *mod){
 if(!api||!mod||api->version<18||api->size<offsetof(HfApi,screen_show)+sizeof(api->screen_show)||
    !api->add_entity||!api->modify_shots||!api->on||!api->subscribe||
    !api->screen_show||!api->add_screen)return 1;
 if(sl_init(api,mod))return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,on_entities_ready,NULL))return 1;
 sl_spawn_listener=!hf_on_spawn(mod,(HfSpawnListener)on_spawn,NULL,0);
 if(!sl_spawn_listener)
  api->log(mod,"EXOLAB SPEARHEAD: spawn listener unavailable; target binding cannot be guaranteed");
 hf_on_projectiles_ready(mod,on_projectiles_ready,NULL);
 /* SDK subscribe returns a nonzero listener handle on SUCCESS. Using its
  * bool return directly as an error previously printed a false warning, even
  * when HF_ON_KILL callbacks were firing in v0.6.0. */
 if(hf_on_kill(mod,(HfKillListener)on_kill,NULL,0))
  api->log(mod,"BALLISTA KILL PROBE: kill event listener unavailable; attribution telemetry disabled");
 else
  api->log(mod,"BALLISTA KILL PROBE: SDK kill event listener installed");
 if(hf_on_mission_end(mod,(HfStateListener)on_mission_end,NULL,0))
  api->log(mod,"BALLISTA UPLINK: mission-end listener unavailable; chassis cache will persist until DLL reload");
 if(hf_on_game_thread(mod,on_tick,NULL))return 1;
 api->log(mod,"BALLISTA v0.6.9: private model + Super Destroyer Guidance Uplink (+15% range, +1.0s lock, terrain LOS bypass); loft preserved");
 return 0;
}
