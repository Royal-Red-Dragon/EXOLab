#ifndef EXOLAB_BALLISTA_SWARM_H
#define EXOLAB_BALLISTA_SWARM_H

#define SL_SWARM_LOCKS BALLISTA_MAX_LOS_CANDIDATES
#define SL_SWARM_SALVO_INTERVAL .08f
#define SL_SWARM_SCAN_INTERVAL .10f
#define SL_SWARM_LOCK_FIRST_S (SL_SWARM_ACQUIRE-.05f)
#define SL_SWARM_LOCK_FIRST_VARIATION_S .025f
#define SL_SWARM_LOCK_GAP_MIN_S .055f
#define SL_SWARM_LOCK_GAP_VARIATION_S .025f

typedef struct SlSwarmContact {
 uint32_t entity,network;
 float progress,lock_delay_s,point[3],offset[3];
} SlSwarmContact;
typedef struct SlSwarmArm {
 SlSwarmContact contacts[SL_SWARM_LOCKS],salvo[SL_SWARM_LOCKS];
 unsigned count,salvo_next,salvo_count,locked,limit;
 float next_scan,next_shot;
} SlSwarmArm;
static SlSwarmArm sl_swarm[2];
static unsigned sl_swarm_cue_pending,sl_swarm_cue_index;
static float sl_swarm_cue_at;

static float sl_swarm_lock_variation(void){
 static uint32_t state=UINT32_C(0x57a319d5);
 state=state*UINT32_C(1664525)+UINT32_C(1013904223);
 return (float)(state>>16)*(1.f/65535.f);
}

static void sl_swarm_selector(void){
 sl_selector_slot=-1;
 sl_config_range=sl_uplink_range(SL_SWARM_RANGE,sl_uplink_active);
 sl_config_acquire_s=sl_uplink_acquire(SL_SWARM_LOCK_FIRST_S,sl_uplink_active);
 sl_native_los_budget=48;
}

static int sl_swarm_contact_live(HfMod *mod,SlSwarmContact *contact,const float origin[3]){
 SlEntity desc;
 float point[3];
 if(!sl_descriptor(mod,contact->entity,&desc) || desc.network!=contact->network ||
    !sl_valid_target(mod,contact->entity,point))return 0;
 float distance2=0.f;
 for(unsigned i=0;i<3;i++){
  contact->point[i]=point[i]+contact->offset[i];
  const float delta=contact->point[i]-origin[i];
  distance2+=delta*delta;
 }
 return distance2>=SL_MIN_RANGE*SL_MIN_RANGE && distance2<=sl_config_range*sl_config_range &&
        sl_line_clear(mod,origin,contact->point,contact->entity);
}

static void sl_swarm_scan(HfMod *mod,SlArmTrack *track,SlSwarmArm *swarm){
 SlSwarmContact next[SL_SWARM_LOCKS];
 unsigned kept=0;
 sl_swarm_selector();
 for(unsigned i=0;i<swarm->count && kept<swarm->limit;i++){
  SlSwarmContact row=swarm->contacts[i];
  if(row.progress>=1.f && sl_swarm_contact_live(mod,&row,track->origin))next[kept++]=row;
 }
 if(kept<swarm->limit){
  SlAimCandidate visible[SL_SWARM_LOCKS];
  unsigned count=0;
  float unused,next_delay_s=-1.f;
  const uint32_t previous_target=sl_target,previous_contact=sl_last_body_contact_entity;
  sl_target=sl_last_body_contact_entity=0;
  sl_choose_contacts(mod,track->weapon,&unused,visible,&count);
  sl_target=previous_target;
  sl_last_body_contact_entity=previous_contact;
  for(unsigned i=0;i<count && kept<swarm->limit;i++){
   const SlAimCandidate *candidate=&visible[i];
   int duplicate=0;
   for(unsigned k=0;k<kept;k++)duplicate|=next[k].entity==candidate->entity;
   SlEntity desc;
   float root[3];
   if(duplicate || !sl_descriptor(mod,candidate->entity,&desc) || !desc.network ||
      desc.network>=0x7FFF || !sl_valid_target(mod,candidate->entity,root))continue;
   SlSwarmContact row={.entity=candidate->entity,.network=desc.network};
   unsigned prior=0;
   for(;prior<swarm->count;prior++)
    if(swarm->contacts[prior].entity==row.entity && swarm->contacts[prior].network==row.network)break;
   /* Vary the gaps within each group of new contacts and keep their assigned
    * timing when a later scan changes the ranking. */
   if(prior<swarm->count)row=swarm->contacts[prior];
   else{
    if(next_delay_s<0.f)next_delay_s=SL_SWARM_LOCK_FIRST_VARIATION_S*sl_swarm_lock_variation();
    row.lock_delay_s=next_delay_s;
    next_delay_s+=SL_SWARM_LOCK_GAP_MIN_S+SL_SWARM_LOCK_GAP_VARIATION_S*sl_swarm_lock_variation();
   }
   for(unsigned k=0;k<3;k++){
    row.point[k]=candidate->xyz[k];
    row.offset[k]=row.point[k]-root[k];
   }
   next[kept++]=row;
  }
 }
 swarm->count=kept;
 for(unsigned i=0;i<kept;i++)swarm->contacts[i]=next[i];
}

static void sl_swarm_cancel(unsigned side){
 sl_swarm[side]=(SlSwarmArm){0};
}

static void sl_swarm_tick_arm(HfMod *mod,SlArmTrack *track,unsigned side,float dt){
 SlSwarmArm *swarm=&sl_swarm[side];
 const HfApi *api=HF_API(mod);
 HfWeaponManager *manager=hf_global_WeaponManager(mod);
 SlPendingLaunch *pending=&sl_pending_launches[2+side];
 int held=0;
 if(!manager || !sl_rounds_fn || !sl_fire_button_held(mod,side,&held)){
  sl_swarm_cancel(side);
  sl_reset_track(track);
  track->state=5;
  return;
 }
 const int rounds=sl_rounds_fn(manager,track->weapon);
 swarm->limit=rounds>0 && rounds<=2047?(unsigned)rounds:0;
 if(swarm->limit>SL_SWARM_LOCKS)swarm->limit=SL_SWARM_LOCKS;
 const int released=sl_fire_latch_poll(&track->input,held,swarm->locked!=0);
 track->aim_valid=sl_aim(mod,track->weapon,track->origin,track->forward);
 if(released && swarm->salvo_next==swarm->salvo_count){
  swarm->salvo_next=swarm->salvo_count=0;
  for(unsigned i=0;i<swarm->count && swarm->salvo_count<swarm->limit;i++)
   if(swarm->contacts[i].progress>=1.f)swarm->salvo[swarm->salvo_count++]=swarm->contacts[i];
  swarm->next_shot=sl_age;
 }
 if(swarm->salvo_next<swarm->salvo_count && !swarm->limit)
  swarm->salvo_next=swarm->salvo_count;
 if(swarm->salvo_next<swarm->salvo_count && !pending->target && sl_age>=swarm->next_shot){
  sl_swarm_selector();
  while(track->aim_valid && swarm->salvo_next<swarm->salvo_count){
   SlSwarmContact *shot=&swarm->salvo[swarm->salvo_next++];
   if(!sl_swarm_contact_live(mod,shot,track->origin))continue;
   if(sl_fire_locked_release(mod,track->weapon,shot->entity)){
    swarm->next_shot=sl_age+SL_SWARM_SALVO_INTERVAL;
    api->log(mod,"EXOLAB SWARM: fired %s arm at target=%u",side?"right":"left",shot->entity);
   }else swarm->salvo_next=swarm->salvo_count;
   break;
  }
 }
 if(!held || !track->aim_valid || !swarm->limit || swarm->salvo_next<swarm->salvo_count){
  swarm->count=swarm->locked=0;
  swarm->next_scan=0.f;
  track->state=!swarm->limit?6:!track->aim_valid?5:pending->target || swarm->salvo_next<swarm->salvo_count?4:1;
  return;
 }
 if(sl_age>=swarm->next_scan || swarm->count>swarm->limit){
  sl_swarm_scan(mod,track,swarm);
  swarm->next_scan=sl_age+SL_SWARM_SCAN_INTERVAL;
 }
 swarm->locked=0;
 const float first_lock_s=sl_uplink_acquire(SL_SWARM_LOCK_FIRST_S,sl_uplink_active);
 for(unsigned i=0;i<swarm->count;i++){
  SlSwarmContact *contact=&swarm->contacts[i];
  if(contact->progress<1.f){
   contact->progress+=dt/(first_lock_s+contact->lock_delay_s);
   if(contact->progress>=1.f){
    contact->progress=1.f;
    sl_swarm_cue_pending=1;
   }
  }
  swarm->locked+=contact->progress>=1.f;
 }
 track->state=swarm->locked?3:swarm->count?2:1;
}

#endif
