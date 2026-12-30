#include "ml_amc_solution.h"
#include "ml_gr8_backblast.h"
typedef struct {uint32_t weapon,unit,hull,own[5];} AmcBinding;
typedef struct {uint32_t weapon;_Alignas(16) float pose[16];} AmcShot;
static AmcBinding amc_binding;
static uint32_t amc_status,amc_lock,amc_reports;
static _Thread_local AmcShot *amc_current;
static HfFn_RealizePellet amc_pellet_next;
static HfFn_SendFireSingleRoundAdvanced amc_send_next;

static int amc_compute(HfMod *mod,const AmcBinding *b,float pose[16]){
 float camera[16],lens,target[3],point[3],travel=500.f,dist=500.f;
 if(!b->weapon || !exolab_amc_reticle_camera(mod,b->hull,pose,&lens) ||
    !exolab_utility_camera(mod,camera,&lens))return AMC_UNKNOWN;
 int world=exolab_reticle_world(mod);
 if(world<0)return AMC_UNKNOWN;
 int focus=exolab_reticle_world_hit(world,camera+12,camera+4,500.f,b->own,target,NULL,NULL);
 if(focus<0)return AMC_UNKNOWN;
 if(!focus)for(unsigned i=0;i<3;i++)target[i]=camera[12+i]+500.f*camera[4+i];
 int aligned=amc_converge(pose,target,&travel);
 int hit=exolab_reticle_world_hit(world,pose+12,pose+4,aligned?travel+.1f:12.f,b->own,point,&dist,NULL);
 return amc_path_status(aligned,hit,dist,travel);
}
static void amc_sight_update(HfMod *mod,uint32_t hull,uint32_t scope,const uint32_t children[5]){
 if(!scope && !__atomic_load_n(&amc_status,__ATOMIC_ACQUIRE) && !amc_binding.weapon)return;
 AmcBinding b={.hull=hull,.own={hull}};
 if(scope && exolab_amc_scope_active(hull) && amc_send_next && amc_pellet_next){
  for(unsigned i=0;i<4;i++){
   MlCombatOwner arm;
   if(!ml_combat_owner(mod,children[i],&arm))continue;
   b.own[i+1]=arm.unit;
   if(i<2 && arm.unit==scope && ml_expansion_feed(arm.resource)==MLA_AMC_FEED){
    __atomic_store_n(&rt_scope_side,i,__ATOMIC_RELEASE);
    b.weapon=children[i];b.unit=scope;
   }
  }
 }
 _Alignas(16) float pose[16];
 int status=amc_compute(mod,&b,pose);
 if(!__atomic_exchange_n(&amc_lock,1,__ATOMIC_ACQUIRE)){
  amc_binding=b;
  __atomic_store_n(&amc_lock,0,__ATOMIC_RELEASE);
 }
 __atomic_store_n(&amc_status,status,__ATOMIC_RELEASE);
}
#include "ml_hsg_fire.h"
static void amc_pellet(void *manager,uint32_t index,uint32_t type,const uint8_t *transform,
 uint32_t owner,float s6,uint32_t s7,uint8_t s8,float s9,float s10,float s11,uint8_t s12){
 _Alignas(16) float hsg_transform[16];
 /* Only expand the first callback for a verified Carronade shot. */
 if(hsg_current && type==hsg_round[hsg_current->mode]){
  HsgShot *shot=hsg_current;
  if(!transform || shot->calls++)return;
  unsigned count=hsg_count(shot->mode);
  for(unsigned i=0;i<count;i++){
   if(!hsg_pattern(type,transform,hsg_transform))break;
   amc_pellet_next(manager,index,type,(const uint8_t*)hsg_transform,owner,s6,s7,s8,s9,s10,s11,s12);
  }
  return;
 }
 if(amc_current && transform && type==ml_amc_projectile){
  transform=(const uint8_t*)amc_current->pose;
  if(__atomic_fetch_add(&amc_reports,1,__ATOMIC_RELAXED)<24)
   HF_API(g_mod)->log(g_mod,"EXOLAB AMC: corrected pellet weapon=%u type=%u",amc_current->weapon,type);
 }
 amc_pellet_next(manager,index,type,transform,owner,s6,s7,s8,s9,s10,s11,s12);
}
static void amc_send(uint64_t ctx,uint32_t weapon,const float *direction,uint32_t token,
 uint32_t type,uint64_t s6,uint32_t s7,float speed,float damage,float penetration){
 if(amc_current && weapon==amc_current->weapon && direction && (!type || type==ml_amc_projectile))
  direction=amc_current->pose+4;
 if(hsg_current && weapon==hsg_current->weapon)type=hsg_round[hsg_current->mode];
 amc_send_next(ctx,weapon,direction,token,type,s6,s7,speed,damage,penetration);
}
void exolab_amc_dispatch(HfFn_ProjectileFire next,uint64_t resource,uint32_t unit,void *manager,uint32_t weapon,uint8_t r8,uint64_t r9,
 uint32_t s5,uint32_t type,uint64_t s7,uint32_t s8,float s9,float s10,float s11){
 AmcShot *prev=amc_current,shot={.weapon=weapon};
 amc_current=NULL;
 if(unit && resource && hsg_ready && (resource==hsg_resources[0] || resource==hsg_resources[1])){
  hsg_dispatch(next,unit,manager,weapon,r8,r9,s5,type,s7,s8,s9,s10,s11);
  amc_current=prev;
  return;
 }
 if(unit && weapon && (!type || type==ml_amc_projectile) && __atomic_load_n(&amc_status,__ATOMIC_ACQUIRE) &&
    !__atomic_exchange_n(&amc_lock,1,__ATOMIC_ACQUIRE)){
  AmcBinding b=amc_binding;
  __atomic_store_n(&amc_lock,0,__ATOMIC_RELEASE);
  if(b.weapon==weapon && b.unit==unit && exolab_amc_scope_active(b.hull)){
   int status=amc_compute(g_mod,&b,shot.pose);
   if(status)amc_current=&shot;
   __atomic_store_n(&amc_status,status,__ATOMIC_RELEASE);
  }
 }
 Gr8Fire previous_fire=gr8_fire;
 gr8_fire=(Gr8Fire){resource,weapon};
 next(manager,weapon,r8,r9,s5,type,s7,s8,s9,s10,s11);
 gr8_fire=previous_fire;
 amc_current=prev;
}
static void amc_sight_init(HfMod *mod){
 int pellet=hf_hook_RealizePellet(mod,amc_pellet,&amc_pellet_next,0);
 int send=pellet?-1:hf_hook_SendFireSingleRoundAdvanced(mod,amc_send,&amc_send_next,0);
 HF_API(mod)->log(mod,"EXOLAB AMC: sight hooks pellet=%d send=%d",pellet,send);
}
static void amc_indicator(const HfDraw *d){
 unsigned s=__atomic_load_n(&amc_status,__ATOMIC_ACQUIRE);
 const char *names[]={"SIGHT CHECK","TRAVERSING","ALIGNED","MUZZLE BLOCKED","MUZZLE NEAR HIT"};
 if(s>AMC_NEAR)return;
 HfColour ink=s==AMC_ALIGNED?HF_RGBA(105,245,176,255):s==AMC_BLOCKED?HF_RGBA(255,88,69,255):HF_RGBA(255,195,79,255);
 float x=d->width*.5f,y=d->height*.5f+34;
 d->text(x,y,names[s],14,HF_FACE_TITLE,HF_ALIGN_CENTRE,ink);
}
