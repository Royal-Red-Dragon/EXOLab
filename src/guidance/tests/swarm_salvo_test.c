#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../ballista_fire_latch.h"

#define BALLISTA_MAX_LOS_CANDIDATES 6
#define SL_SWARM_RANGE 180.f
#define SL_SWARM_ACQUIRE .35f
#define SL_MIN_RANGE 3.f
typedef struct HfMod {int unused;} HfMod;
typedef struct {int unused;} HfWeaponManager;
typedef struct {uint32_t entity,network;} SlEntity;
typedef struct {uint32_t weapon;int state,aim_valid;SlFireLatch input;float origin[3],forward[3];} SlArmTrack;
typedef struct {uint32_t target;} SlPendingLaunch;
typedef struct {uint32_t entity;float xyz[3];} SlAimCandidate;
static SlPendingLaunch sl_pending_launches[4];
static float sl_age,sl_config_range,sl_config_acquire_s;
static unsigned sl_native_los_budget;
static uint32_t sl_target,sl_last_body_contact_entity;
static int sl_selector_slot,sl_uplink_active,held[2],ammo[2]={36,2},blocked[8];
static int reverse_scan;
static unsigned shots[2],shot_targets[2][6];
static void log_event(HfMod *mod,const char *fmt,...){(void)mod;(void)fmt;}
typedef struct {void (*log)(HfMod *,const char *,...);} HfApi;
static const HfApi mock_api={log_event};
#define HF_API(mod) (&mock_api)
static HfWeaponManager manager;
static HfWeaponManager *hf_global_WeaponManager(HfMod *mod){(void)mod;return &manager;}
static int rounds(HfWeaponManager *weapons,uint32_t arm){assert(weapons==&manager);return ammo[arm-1];}
static int (*sl_rounds_fn)(HfWeaponManager *,uint32_t)=rounds;
static int sl_fire_button_held(HfMod *m,unsigned side,int *pressed){(void)m;*pressed=held[side];return 1;}
static float sl_uplink_range(float base,int enabled){(void)enabled;return base;}
static float sl_uplink_acquire(float base,int enabled){(void)enabled;return base;}
static int sl_descriptor(HfMod *m,uint32_t id,SlEntity *out){(void)m;*out=(SlEntity){id,100+id};return 1;}
static int sl_valid_target(HfMod *m,uint32_t id,float *out){(void)m;out[0]=20.f+id;out[1]=out[2]=0;return id>=1 && id<=7;}
static int sl_aim(HfMod *m,uint32_t arm,float *origin,float *forward){(void)m;(void)arm;origin[0]=origin[1]=origin[2]=0.f;forward[0]=1.f;return 1;}
static int sl_line_clear(HfMod *m,const float *from,const float *to,uint32_t id){(void)m;(void)from;(void)to;return !blocked[id];}
static uint32_t sl_choose_contacts(HfMod *m,uint32_t arm,float *unused,SlAimCandidate *out,unsigned *count){
 (void)arm;(void)unused;
 static const uint32_t candidates[]={1,1,2,3,4,5};
 *count=6;
 for(unsigned i=0;i<*count;i++){
  out[i].entity=candidates[reverse_scan?*count-1-i:i];
  sl_valid_target(m,out[i].entity,out[i].xyz);
 }
 return 0;
}
static void sl_reset_track(SlArmTrack *track){*track=(SlArmTrack){.weapon=track->weapon};}
static int sl_fire_locked_release(HfMod *m,uint32_t arm,uint32_t target){
 (void)m;
 const unsigned side=arm-1;
 for(unsigned i=0;i<shots[side];i++)assert(shot_targets[side][i]!=target);
 shot_targets[side][shots[side]++]=target;
 ammo[side]--;
 sl_pending_launches[2+side].target=target;
 return 1;
}
#include "../ballista_swarm.h"

int main(void){
 SlArmTrack arms[2]={{.weapon=1},{.weapon=2}};
 held[0]=held[1]=1;
 float initial_delays[6]={0};
 for(unsigned i=0;i<75;i++){
  sl_age+=.01f;
  sl_swarm_tick_arm(NULL,&arms[1],1,.01f);
  reverse_scan=i>=18 && i<=28;
  sl_swarm_tick_arm(NULL,&arms[0],0,.01f);
  reverse_scan=0;
  if(i==0){
   assert(sl_swarm[0].count==5);
   for(unsigned j=0;j<sl_swarm[0].count;j++){
    const SlSwarmContact *contact=&sl_swarm[0].contacts[j];
    initial_delays[contact->entity]=contact->lock_delay_s;
    if(j==0)assert(contact->lock_delay_s>=0.f && contact->lock_delay_s<=.0251f);
    else{
     const float gap=contact->lock_delay_s-sl_swarm[0].contacts[j-1].lock_delay_s;
     assert(gap>=.0549f && gap<=.0801f);
    }
   }
   assert(initial_delays[2]-initial_delays[1]!=initial_delays[3]-initial_delays[2]);
  }
  if(i==24)for(unsigned j=0;j<sl_swarm[0].count;j++){
   const SlSwarmContact *contact=&sl_swarm[0].contacts[j];
   assert(contact->lock_delay_s==initial_delays[contact->entity]);
  }
  if(i==33)assert(sl_swarm[0].locked==1);
  if(i==39)assert(sl_swarm[0].locked>=1 && sl_swarm[0].locked<=2);
 }
 assert(sl_swarm[0].locked==5 && sl_swarm[1].locked==2 && sl_swarm_cue_pending);
 assert(shots[0]==0 && shots[1]==0);
 blocked[2]=1;
 held[0]=held[1]=0;
 for(unsigned i=0;i<8;i++){
  sl_age+=.1f;
  for(unsigned side=0;side<2;side++){
   sl_swarm_tick_arm(NULL,&arms[side],side,.1f);
   sl_swarm_tick_arm(NULL,&arms[side],side,.01f);
   sl_pending_launches[2+side].target=0;
  }
 }
 assert(shots[0]==4 && shots[1]==1);
 assert(shot_targets[0][0]==1 && shot_targets[1][0]==1);
 assert(ammo[0]==32 && ammo[1]==1);
 puts("Swarm: staggered lock completion through scan reordering, per-arm deduplication, ammo limits, release-only salvos, and lost-contact filtering passed.");
 return 0;
}
