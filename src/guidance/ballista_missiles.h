#ifndef EXOLAB_BALLISTA_MISSILES_H
#define EXOLAB_BALLISTA_MISSILES_H

static void sl_enable_seek(HfMod *mod,uint32_t missile,int enable){
 uintptr_t seek;
 if(sl_native&&sl_ptr(mod,sl_game+0x3326DF0,&seek)){
  typedef void (*SlEnable)(void*,uint32_t,uint8_t);
  ((SlEnable)(sl_game+0x645D90))((void*)seek,missile,(uint8_t)(enable!=0));
 }
}
/* SAFETY: Do not invoke SetGuidanceTarget on a Spear-derived missile.
 * The SDK function requires a GuidanceTargets-manager entry. Crash bundle
 * 0e21d... conclusively places the access violation at game.dll+0x9199E5
 * inside SetGuidanceTarget on the initial waypoint call. Neither cloned
 * missile has a verified GuidanceTargets entry. Both must use mode 2. */
static void sl_bind_missile(HfMod *mod,SlPendingLaunch *launch){
 if(!launch->missile||!launch->target||!sl_native||sl_age-launch->launched_at>0.7f)return;
 const HfApi *api=HF_API(mod);SlEntity d,target;
 if(!sl_descriptor(mod,launch->missile,&d)||!sl_private_missile(d.resource)||!(d.flags&1)||
  !sl_descriptor(mod,launch->target,&target)||!target.network||target.network>=0x7FFF)return;
 uintptr_t seek,rows,owners,ptr,entitymgr,net;uint32_t index;
 if(!sl_ptr(mod,sl_game+0x3326DF0,&seek)||
  !sl_lookup(mod,seek+0x20,launch->missile,&index)||index>0xFFFFF||
  !sl_ptr(mod,seek+0x50,&rows)||!sl_ptr(mod,seek+0x38,&owners)||
  !sl_ptr(mod,owners+(uintptr_t)index*8,&ptr))return;
 SlEntity record;
 if(api->read(ptr,&record,sizeof record)||record.entity!=d.entity||record.unit!=d.unit||record.resource!=d.resource)return;
 if(!sl_ptr(mod,sl_game+0x346BF98,&entitymgr)||!sl_ptr(mod,entitymgr+8,&net))return;
 uintptr_t state=rows+(uintptr_t)index*0x38;
 uint32_t values[2]={target.network,16};
 if(api->write(state,values,8))return;
 typedef void (*SlNetworkMark)(void*,uint32_t,uint32_t,const void*);
 if(d.network<0x7FFF){
  ((SlNetworkMark)(sl_game+0xFDDF80))((void*)net,d.network,0xAC08FE53u,(void*)state);
  ((SlNetworkMark)(sl_game+0xFDDF80))((void*)net,d.network,0x69A47345u,(void*)(state+4));
 }
 api->log(mod,"EXOLAB SPEARHEAD LOCK: BOUND missile_instance=%u target_instance=%u network=%u part=16",launch->missile,launch->target,target.network);
 sl_enable_seek(mod,launch->missile,1);
 *launch=(SlPendingLaunch){0};
}
/* Previous experiment: the native fire call's optional direction pointer was NULL in
 * every observed test. No vector injection is attempted in this build. */
static void sl_native_fire(void *manager,uint32_t weapon,uint8_t flag,uint64_t direction,
 uint32_t a5,uint32_t a6,uint64_t r,uint32_t a8,float a9,float a10,float a11){
 if(!sl_original_fire)return;
 if(!sl_mod||!sl_hook||!sl_ready||!sl_native){sl_original_fire(manager,weapon,flag,direction,a5,a6,r,a8,a9,a10,a11);return;}
 SlEntity d;uint32_t suit=0;
 if(!sl_descriptor(sl_mod,weapon,&d)||d.entity!=weapon||!sl_private_arm(d.resource)||!sl_piloting_this_arm(sl_mod,weapon,&suit)){
  sl_original_fire(manager,weapon,flag,direction,a5,a6,r,a8,a9,a10,a11);return;
 }
 int slot=sl_arm_slot(d.resource);
 if(slot<0){sl_original_fire(manager,weapon,flag,direction,a5,a6,r,a8,a9,a10,a11);return;}
 sl_remember_arm(weapon);
 if(!sl_acknowledge(sl_mod,manager,weapon,d.unit) && sl_no_target_logs++<3)
  HF_API(sl_mod)->log(sl_mod,"EXOLAB SPEARHEAD LOCK: native fire acknowledgement unavailable for arm=%u",weapon);
}

static void sl_replicated_trigger(void *weapons,uint32_t weapon,const uint8_t *buffer,uint32_t *cursor){
 SlEntity arm;
 if(!cursor || !buffer || !sl_hook || !sl_ready || !sl_native ||
    !sl_descriptor(sl_mod,weapon,&arm) || arm.entity!=weapon || !sl_private_arm(arm.resource)){
  sl_replicated_trigger_next(weapons,weapon,buffer,cursor);
  return;
 }
 /* Held input on a replica would drive its recurring launch effects.
  * Ballista release shots use the native single-shot RPC, independently
  * of this replicated held byte. Preserve the packet layout and cursor. */
 const uint32_t released=0;
 uint32_t consumed=0;
 sl_replicated_trigger_next(weapons,weapon,(const uint8_t*)&released,&consumed);
 *cursor+=consumed;
}

static int sl_fire_locked_release(HfMod *mod,uint32_t weapon,uint32_t target){
 SlEntity arm;
 uint32_t suit=0,index=0;
 float point[3];
 HfProjectileWeapons *projectiles=hf_global_ProjectileWeapons(mod);
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 if(!sl_release_fire_supported || !sl_original_fire || !projectiles || !weapons || !sl_rounds_fn ||
    !sl_piloting_this_arm(mod,weapon,&suit) || suit!=sl_suit_unit ||
    !sl_descriptor(mod,weapon,&arm) || !sl_private_arm(arm.resource) ||
    !sl_lookup(mod,(uintptr_t)projectiles+0x50,weapon,&index) || index>0xfffffu ||
    !sl_valid_target(mod,target,point))return 0;
 const int32_t rounds=sl_rounds_fn(weapons,weapon);
 if(rounds<=0 || rounds>2047)return 0;
 const int index_arm=sl_arm_index(arm.resource);
 if(index_arm<0)return 0;
 SlPendingLaunch *launch=&sl_pending_launches[index_arm];
 if(launch->target)return 0;
 *launch=(SlPendingLaunch){.weapon=weapon,.target=target,.avatar=sl_avatar,
                          .chassis=sl_suit_entity,.launched_at=sl_age};
 sl_scope_firing=index_arm+1;
 /* Native single shot resolves the projectile and debits its magazine. */
 sl_original_fire(projectiles,weapon,0,0,UINT32_MAX,0,0,0,0.f,0.f,0.f);
 sl_scope_firing=0;sl_launched++;
 sl_bind_missile(mod,launch);
 if(sl_launched<=30)HF_API(mod)->log(mod,"EXOLAB SPEARHEAD LOCK: RELEASE FIRE locked_target=%u weapon=%u",target,weapon);
 return 1;
}
static void sl_on_spawn(HfMod *mod,const HfSpawnEvent *ev){
 if(ev&&sl_private_arm(ev->resource)&&ev->entity){
  sl_remember_arm(ev->entity);
  if(sl_status_log++<30)HF_API(mod)->log(mod,
   "EXOLAB SPEARHEAD DIAG: SPAWN arm_instance=%u variant=%s resource=%016llx authority=%u",
   ev->entity,sl_arm_index(ev->resource)>=2?"SWARM":"BALLISTA",(unsigned long long)ev->resource,ev->authority);
 }
 if(!ev || !sl_private_missile(ev->resource) || !ev->authority)return;
 const int arm_index=sl_missile_index(ev->resource);
 SlPendingLaunch *launch=&sl_pending_launches[arm_index];
 if(!launch->target || launch->missile || sl_age-launch->launched_at>.7f)return;
 if(sl_scope_firing!=arm_index+1){
  uintptr_t owner_mgr,rows;
  uint32_t index,owner=0;
  if(!sl_ptr(mod,sl_game+0x3326DC0,&owner_mgr) ||
     !sl_lookup(mod,owner_mgr+0x20,ev->entity,&index) || index>0xFFFFF ||
     !sl_ptr(mod,owner_mgr+0x40,&rows) || HF_API(mod)->read(rows+(uintptr_t)index*48+4,&owner,4) ||
     !owner || (owner!=launch->weapon && owner!=launch->avatar && owner!=launch->chassis))return;
 }
 SlEntity missile_desc;
 if(!sl_descriptor(mod,ev->entity,&missile_desc)||!sl_private_missile(missile_desc.resource))return;
 launch->missile=ev->entity;
 if(arm_index<2){
  sl_launch_history[sl_launch_history_cursor++%SL_LAUNCH_HISTORY]=
   (SlLaunchEvent){ev->entity,launch->target,launch->weapon,sl_age};
  uint32_t slot=SL_TRACK_CAPACITY;
  int duplicate=0;
  /* Ignore duplicate spawn notifications for an already tracked entity. */
  for(uint32_t i=0;i<SL_TRACK_CAPACITY;i++){
   if(sl_tracks[i].entity==ev->entity){duplicate=1;break;}
   if(!sl_tracks[i].entity&&slot==SL_TRACK_CAPACITY)slot=i;
  }
  if(duplicate){
   HF_API(mod)->log(mod,"EXOLAB SPEARHEAD CLIMB: DUPLICATE SPAWN entity=%u; existing track retained",ev->entity);
  }else if(slot<SL_TRACK_CAPACITY){
   SlMissileTrack *t=&sl_tracks[slot];
   sl_copy(t,&(SlMissileTrack){0},sizeof *t);
   t->entity=ev->entity;t->unit=missile_desc.unit;t->trial=++sl_track_trials;
   t->target_entity=launch->target;t->closest_target_m=99999.f;
   t->begin=sl_age;t->next=sl_age;
   HF_API(mod)->log(mod,"EXOLAB SPEARHEAD MOTION: T missile SPAWN entity=%u unit=%u flags=%u authority=%u trial=%u slot=%u; climb pulse on EVERY experimental missile",
      missile_desc.entity,missile_desc.unit,missile_desc.flags,ev->authority,t->trial,slot);
  }else{
   HF_API(mod)->log(mod,"EXOLAB SPEARHEAD CLIMB: TRACK CAPACITY entity=%u slots=%u; native guidance only / no writes",ev->entity,SL_TRACK_CAPACITY);
  }
 }
 if(sl_missile_logs++<10)HF_API(mod)->log(mod,"EXOLAB SPEARHEAD LOCK: verified missile spawn instance=%u target=%u scoped=%d",ev->entity,launch->target,sl_scope_firing);
}
/* Read-only kill attribution experiment. No HUD kill marker is generated:
 * launch/target proximity is insufficient to prove projectile attribution.
 * A true missile dealer match is stronger evidence, but explosion damage may
 * be attributed to a different entity; report exact SDK event IDs. */
static void sl_on_kill(HfMod *mod,const HfKillEvent *event){
 if(!event||event->info.size<sizeof(HfKillEvent)||!event->victim)return;
 const SlLaunchEvent *candidate=NULL;
 int best_evidence=-1;
 for(unsigned i=0;i<SL_LAUNCH_HISTORY;i++){
  const SlLaunchEvent *e=&sl_launch_history[i];
  float elapsed=sl_age-e->launched_at;
  if(!e->missile||e->target!=event->victim||elapsed<0.f||elapsed>10.f)continue;
  int evidence=event->dealer==e->missile?2:event->dealer==e->launcher?1:0;
  /* Prefer a direct missile/dealer identity over a later non-matching launch. */
  if(!candidate||evidence>best_evidence||
     (evidence==best_evidence&&e->launched_at>candidate->launched_at)){
   candidate=e;best_evidence=evidence;
  }
 }
 if(!candidate)return;
 const char *evidence=best_evidence==2?"MISSILE_DEALER_MATCH":
  best_evidence==1?"LAUNCHER_DEALER_MATCH":
  "TARGET_DIED_ATTRIBUTION_UNVERIFIED";
 HF_API(mod)->log(mod,
  "EXOLAB SPEARHEAD KILL PROBE: victim=%u dealer=%u recent_missile=%u launcher=%u seconds_since_launch=%.2f evidence=%s (temporal match alone is not impact confirmation)",
  event->victim,event->dealer,candidate->missile,candidate->launcher,
  (double)(sl_age-candidate->launched_at),evidence);
}
/* v0.5.3: Experimental altitude-limited loft phase for every T missile.
 * Rather than +10deg relative to the initial missile bearing, maintain a
 * fixed +30deg world-up elevation for up to 1.35 seconds after launch.
 * Limit to 32 paired writes at least 30ms apart, 18m gain from scene-root
 * spawn altitude, or 70m horizontal displacement, whichever comes FIRST.
 * No native point-guidance calls, projectile transform/velocity writes, or
 * retargeting. Native seeker takes over after the capped climb phase.
 * All offsets are private game-build 25480438 internals, never a public ABI.
 */
#define SL_LOFT_TARGET_SIN 0.500000000f   /* sin(30deg) */
#define SL_LOFT_MAX_ALTITUDE 18.0f
#define SL_LOFT_MAX_TRAVEL 70.0f
#define SL_LOFT_CUTOFF_S 1.35f
#define SL_LOFT_MAX_STEPS 32u
/* v0.6.3: from a high ledge, native seeking pitches steeply DOWN before
 * the first verified climb update at age ~0.12 s. v0.6.2 skipped such
 * missiles when forward_z < -0.35 despite valid paired orientations.
 * Accept steep but nonvertical flight; keep all quaternion checks and
 * pitch-writing invariants. In-flight tolerance is slightly wider because
 * native homing can pitch between pulses. These are WORLD-FORWARD SINES,
 * not a fixed world-space altitude or a change to the relative 18m cap. */
#define SL_LOFT_INITIAL_MIN_Z (-0.75f)
#define SL_LOFT_ACTIVE_MIN_Z  (-0.85f)
static float sl_quat_forward_z(const float q[4]){
 return 2.f*(q[1]*q[2]+q[3]*q[0]);
}
static int sl_quat_valid(const float q[4]){
 float sq=0.f;
 for(unsigned j=0;j<4;j++){
  if(!sl_valid(q[j])||q[j]<-1.05f||q[j]>1.05f)return 0;
  sq+=q[j]*q[j];
 }
 return sq>0.97f&&sq<1.03f;
}
static void sl_quat_read(const uint32_t raw[48],unsigned offset,float out[4]){
 for(unsigned j=0;j<4;j++)sl_copy(out+j,(const uint8_t*)raw+offset+j*4,4);
}
static void sl_climb_pulse(HfMod *mod,SlMissileTrack *t,const SlEntity *d,float age,uintptr_t row,uint32_t raw[48]){
 const HfApi *api=HF_API(mod);
 if(t->climb_aborted||t->climb_completed||age<0.12f)return;
 if(!t->climb_initialized){
  t->climb_initialized=1;
  if(age>0.24f||!sl_native){
   t->climb_aborted=1;
   api->log(mod,"EXOLAB SPEARHEAD CLIMB: SKIPPED trial=%u entity=%u age=%.3f native=%u; late/unverified state",t->trial,d->entity,(double)age,(unsigned)sl_native);
   return;
  }
  float q[4],qb[4];
  sl_quat_read(raw,0x14,q);sl_quat_read(raw,0x38,qb);
  if(!sl_quat_valid(q)||!sl_quat_valid(qb)){
   t->climb_aborted=1;api->log(mod,"EXOLAB SPEARHEAD CLIMB: SKIPPED entity=%u invalid initial quaternions",d->entity);return;
  }
  float dot=q[0]*qb[0]+q[1]*qb[1]+q[2]*qb[2]+q[3]*qb[3];
  if(dot<0.f)dot=-dot;
  float fz=sl_quat_forward_z(q);
  float fx=2.f*(q[0]*q[1]-q[2]*q[3]);
  float fy=1.f-2.f*(q[0]*q[0]+q[2]*q[2]);
  float horiz=sl_sqrt(fx*fx+fy*fy);
  /* Allow the steeper negative launch angles measured in the v0.5.3
   * log; +10deg relative pitching left some of them descending. */
  if(dot<0.98f||horiz<0.15f||fz<SL_LOFT_INITIAL_MIN_Z||fz>.65f){
   t->climb_aborted=1;
   api->log(mod,"EXOLAB SPEARHEAD CLIMB: SKIPPED entity=%u initial dot=%.5f horiz=%.5f forward_z=%.5f",d->entity,(double)dot,(double)horiz,(double)fz);
   return;
  }
  /* Absolute +30deg elevation: makes launches climb even from a
   * downward-facing tube. Not added again on subsequent steps. */
  t->climb_target_z=SL_LOFT_TARGET_SIN;
  t->climb_start_age=age;
  api->log(mod,"EXOLAB SPEARHEAD CLIMB: BEGIN trial=%u entity=%u age=%.3f start_z=%.5f target_z=%.5f cutoff=1.350 max_steps=32 alt_cap=18.0 travel_cap=70.0",
   t->trial,d->entity,(double)age,(double)fz,(double)t->climb_target_z);
 }
 if(age>=SL_LOFT_CUTOFF_S||t->climb_steps>=SL_LOFT_MAX_STEPS||
    t->last_delta_z>=SL_LOFT_MAX_ALTITUDE||t->climb_travel_xy>=SL_LOFT_MAX_TRAVEL){
  const char *why=age>=SL_LOFT_CUTOFF_S?"TIME":
   t->climb_steps>=SL_LOFT_MAX_STEPS?"WRITE_BUDGET":
   t->last_delta_z>=SL_LOFT_MAX_ALTITUDE?"ALTITUDE_CAP":"TRAVEL_CAP";
  t->climb_completed=1;
  api->log(mod,"EXOLAB SPEARHEAD CLIMB: HANDOFF trial=%u entity=%u age=%.3f writes=%u peak_delta_z=%.3f travel=%.2f target_z=%.5f reason=%s; native guidance only",
   t->trial,d->entity,(double)age,t->climb_steps,(double)t->climb_peak_dz,
   (double)t->climb_travel_xy,(double)t->climb_target_z,why);
  return;
 }
 if(!sl_native){t->climb_aborted=1;api->log(mod,"EXOLAB SPEARHEAD CLIMB: ABORT entity=%u native signature lost",d->entity);return;}
 /* At least 30ms between steps, even if the game tick rate increases. */
 if(t->climb_steps&&age-t->climb_last_step_age<0.030f)return;
 float q[4],qb[4],result[4];
 sl_quat_read(raw,0x14,q);sl_quat_read(raw,0x38,qb);
 if(!sl_quat_valid(q)||!sl_quat_valid(qb)){
  t->climb_aborted=1;api->log(mod,"EXOLAB SPEARHEAD CLIMB: ABORT entity=%u quaternion norm invalid at age=%.3f",d->entity,(double)age);return;
 }
 float dot=q[0]*qb[0]+q[1]*qb[1]+q[2]*qb[2]+q[3]*qb[3];
 if(dot<0.f)dot=-dot;
 float fx=2.f*(q[0]*q[1]-q[2]*q[3]);
 float fy=1.f-2.f*(q[0]*q[0]+q[2]*q[2]);
 float fz=sl_quat_forward_z(q);
 float horizontal=sl_sqrt(fx*fx+fy*fy);
 if(dot<0.98f||horizontal<0.15f||fz>0.72f||fz<SL_LOFT_ACTIVE_MIN_Z){
  t->climb_aborted=1;
  api->log(mod,"EXOLAB SPEARHEAD CLIMB: ABORT entity=%u invalid orientation dot=%.5f horiz=%.5f forward_z=%.5f",d->entity,(double)dot,(double)horizontal,(double)fz);return;
 }
 if(t->climb_target_z-fz<0.01f)return; /* Already at desired heading. */
 /* Find the positive pitch increment toward the FIXED 30deg world-up
  * heading. Per-update clamp is 15deg, not 15deg added to the target.
  * Rotation axis = cross(current world-forward, world-up). */
 float target_h=sl_sqrt(1.f-t->climb_target_z*t->climb_target_z);
 float cos_d=horizontal*target_h+fz*t->climb_target_z;
 if(cos_d>1.f)cos_d=1.f;
 if(cos_d<-1.f)cos_d=-1.f;
 float ss,cc;
 if(cos_d<0.9659258263f){ss=0.1305261922f;cc=0.9914448614f;}
 else {ss=sl_sqrt((1.f-cos_d)*0.5f);cc=sl_sqrt((1.f+cos_d)*0.5f);}
 if(ss<0.001f)return;
 float dx=fy/horizontal*ss,dy=-fx/horizontal*ss;
 result[0]=cc*q[0]+dx*q[3]+dy*q[2];
 result[1]=cc*q[1]-dx*q[2]+dy*q[3];
 result[2]=cc*q[2]+dx*q[1]-dy*q[0];
 result[3]=cc*q[3]-dx*q[0]-dy*q[1];
 float norm=sl_sqrt(result[0]*result[0]+result[1]*result[1]+result[2]*result[2]+result[3]*result[3]);
 if(norm<0.98f||norm>1.02f){t->climb_aborted=1;api->log(mod,"EXOLAB SPEARHEAD CLIMB: ABORT entity=%u output norm invalid",d->entity);return;}
 for(unsigned j=0;j<4;j++)result[j]/=norm;
 float new_fz=sl_quat_forward_z(result);
 if(new_fz<=fz+0.001f||new_fz>0.520f){
  t->climb_aborted=1;api->log(mod,"EXOLAB SPEARHEAD CLIMB: ABORT entity=%u pitch invariant rejected before=%.5f after=%.5f",d->entity,(double)fz,(double)new_fz);return;
 }
 /* Both writes are sequential and both are read back. A failed write forces
  * immediate termination for this missile, with a best-effort rollback. */
 float readbackA[4],readbackB[4];int failed=0;
 if(api->write(row+0x14,result,sizeof result))failed=1;
 if(!failed&&api->write(row+0x38,result,sizeof result))failed=2;
 if(!failed&&(api->read(row+0x14,readbackA,sizeof readbackA)||api->read(row+0x38,readbackB,sizeof readbackB)))failed=3;
 if(!failed){
  float errA=0.f,errB=0.f;
  for(unsigned j=0;j<4;j++){float da=readbackA[j]-result[j],db=readbackB[j]-result[j];errA+=da*da;errB+=db*db;}
  if(errA>0.000001f||errB>0.000001f)failed=4;
 }
 if(failed){
  int restoreA=api->write(row+0x14,q,sizeof q),restoreB=api->write(row+0x38,qb,sizeof qb);
  t->climb_aborted=1;
  api->log(mod,"EXOLAB SPEARHEAD CLIMB: ABORT trial=%u entity=%u write_error=%d rollbackA=%d rollbackB=%d no further writes",
   t->trial,d->entity,failed,restoreA,restoreB);
  return;
 }
 for(unsigned j=0;j<4;j++){
  sl_copy((uint8_t*)raw+0x14+4*j,readbackA+j,4);
  sl_copy((uint8_t*)raw+0x38+4*j,readbackB+j,4);
 }
 t->climb_steps++;
 t->climb_last_step_age=age;
 if(sl_verbose_telemetry)api->log(mod,"EXOLAB SPEARHEAD CLIMB: STEP trial=%u entity=%u age=%.3f step=%u before_z=%.5f applied_z=%.5f target_z=%.5f verified=1",
  t->trial,d->entity,(double)age,t->climb_steps,(double)fz,(double)new_fz,(double)t->climb_target_z);
}
/* Observations stay read-only except for the bounded paired climb pulse above.
 * SeekingMissileManager is an engine
 * internal and offsets are documented for build 25480438, not a public ABI.
 * Validate map membership, live entity descriptor, and owner descriptor before
 * reading bounded snapshots. No pointer in an unknown row is dereferenced. */
static void sl_seek_snapshot(HfMod *mod,SlMissileTrack *t,const SlEntity *d,float age,const float root[3]){
 const HfApi *api=HF_API(mod);
 uintptr_t manager,instances,rows,owners,ownerptr;
 uint32_t index;
 SlEntity owner;
 if(!sl_ptr(mod,sl_game+0x3326DF0,&manager)||
    !sl_lookup(mod,manager+0x20,d->entity,&index)||index>0xFFFFF||
    !sl_ptr(mod,manager+0x50,&instances)||
    !sl_ptr(mod,manager+0x48,&rows)||
    !sl_ptr(mod,manager+0x38,&owners)||
    !sl_ptr(mod,owners+(uintptr_t)index*8,&ownerptr)||
    api->read(ownerptr,&owner,sizeof owner)||
    owner.entity!=d->entity||owner.unit!=d->unit||owner.resource!=d->resource){
  if(t->seek_missing_logged++<2)api->log(mod,
   "EXOLAB SPEARHEAD SEEK: T entity=%u state UNAVAILABLE / manager ownership not verified (read skipped)",d->entity);
  return;
 }
 uint32_t raw[48]={0};
 uint8_t inst[0x38]={0};
 if(api->read(rows+(uintptr_t)index*0xC0,raw,sizeof raw)||
    api->read(instances+(uintptr_t)index*0x38,inst,sizeof inst)){
  if(t->seek_missing_logged++<2)api->log(mod,
   "EXOLAB SPEARHEAD SEEK: T entity=%u row=%u read FAILED (no writes)",d->entity,index);
  return;
 }
 /* Scope and ownership have already been validated for this live missile.
  * Apart from the bounded paired pulse, snapshots remain read-only. */
 sl_climb_pulse(mod,t,d,age,rows+(uintptr_t)index*0xC0,raw);
 if(!sl_verbose_telemetry)return;
 float qa[4],qb[4];
 sl_quat_read(raw,0x14,qa);sl_quat_read(raw,0x38,qb);
 if(sl_quat_valid(qa)&&sl_quat_valid(qb)){
  float dot=qa[0]*qb[0]+qa[1]*qb[1]+qa[2]*qb[2]+qa[3]*qb[3];
  if(dot<0.f)dot=-dot;
  api->log(mod,"EXOLAB SPEARHEAD ORIENT: T entity=%u t=%.3f trial=%u forwardZ_A=%.5f forwardZ_B=%.5f qDot=%.6f probe=%s",d->entity,(double)age,t->trial,(double)sl_quat_forward_z(qa),(double)sl_quat_forward_z(qb),(double)dot,"PULSE");
 }
 uint32_t iw[4]={0};
 for(unsigned i=0;i<4;i++)sl_copy(&iw[i],inst+i*4,4);
 float rowpos[3]={0};
 for(unsigned i=0;i<3;i++)sl_copy(&rowpos[i],(uint8_t*)raw+0x48+4*i,4);
 int rowpos_ok=sl_valid(rowpos[0])&&sl_valid(rowpos[1])&&sl_valid(rowpos[2]);
 api->log(mod,
  "EXOLAB SPEARHEAD SEEK: T ent=%u t=%.3f row=%u inst00=%08x inst04=%08x link08=%08x guidance0C=%08x engine35=%u launched36=%u rowpos=(%.2f,%.2f,%.2f) delta_root=(%.2f,%.2f,%.2f) pos_ok=%u",
  d->entity,(double)age,index,iw[0],iw[1],iw[2],iw[3],
  (unsigned)inst[0x35],(unsigned)inst[0x36],
  (double)rowpos[0],(double)rowpos[1],(double)rowpos[2],
  (double)(rowpos[0]-root[0]),(double)(rowpos[1]-root[1]),(double)(rowpos[2]-root[2]),(unsigned)rowpos_ok);
 /* Full 0xC0 row dump at a few milestones for the first four tracked
  * T missiles only. The experimental paired climb pulse applies to all flights.
  * Offsets other than +0x48 position are deliberately RAW:
  * assign no undocumented meaning until correlated with observed flight. */
 static const float stages[5]={0.f,0.50f,1.25f,2.25f,3.25f};
 if(t->trial<=4&&t->seek_dump_stage<5&&age>=stages[t->seek_dump_stage]){
  api->log(mod,"EXOLAB SPEARHEAD SEEK DUMP: T entity=%u stage=%u t=%.3f row bytes=0xC0, uint32 raw little endian; qA and qB may receive bounded climb pulse on all T flights",
   d->entity,t->seek_dump_stage,(double)age);
  for(unsigned j=0;j<48;j+=8){
   api->log(mod,"EXOLAB SPEARHEAD SEEK RAW: T entity=%u off=%02x %08x %08x %08x %08x %08x %08x %08x %08x",
    d->entity,j*4,raw[j],raw[j+1],raw[j+2],raw[j+3],raw[j+4],raw[j+5],raw[j+6],raw[j+7]);
  }
  t->seek_dump_stage++;
 }
}
/* Concurrency-safe within the game-thread callback: one independent record
 * per T missile, each carrying its own budget, history, and handoff state. */
static void sl_finish_track(HfMod *mod,SlMissileTrack *t,const char *reason,float age){
 if(!t->entity)return;
 const char *status=t->climb_aborted?"ABORTED":t->climb_completed?"HANDOFF":t->climb_initialized?"INTERRUPTED":"NOT_STARTED";
 HF_API(mod)->log(mod,
  "EXOLAB SPEARHEAD CLIMB: SUMMARY trial=%u entity=%u age=%.3f reason=%s status=%s writes=%u peak_delta_z=%.3f last_delta_z=%.3f samples=%u target=%u closest_measured_m=%.2f target_samples=%d (NOT impact confirmation)",
  t->trial,t->entity,(double)age,reason,status,t->climb_steps,
  (double)t->climb_peak_dz,(double)t->last_delta_z,t->samples,t->target_entity,
  t->target_samples?t->closest_target_m:-1.f,t->target_samples);
 t->entity=0; /* free slot: no future reads/writes for this missile */
}
static void sl_track_missile_motion(HfMod *mod){
 if(!sl_position)return;
 const HfApi *api=HF_API(mod);
 for(uint32_t i=0;i<SL_TRACK_CAPACITY;i++){
  SlMissileTrack *t=&sl_tracks[i];
  if(!t->entity)continue;
  float age=sl_age-t->begin;
  if(age>3.55f||t->samples>=64){sl_finish_track(mod,t,"OBSERVATION_LIMIT",age);continue;}
  if(sl_age<t->next)continue;
  t->next=sl_age+(age<1.60f?0.040f:0.125f);
  SlEntity d;
  if(!sl_descriptor(mod,t->entity,&d)||d.entity!=t->entity||!sl_private_missile(d.resource)||
     d.unit!=t->unit||!d.unit||!(d.flags&1)){
   sl_finish_track(mod,t,"ENTITY_GONE_OR_REPLACED",age);continue;
  }
  const float *src=sl_position(d.unit,0);
  float pos[3];
  if(!src||api->read((uintptr_t)src,pos,sizeof pos)||
     !sl_valid(pos[0])||!sl_valid(pos[1])||!sl_valid(pos[2])){
   sl_finish_track(mod,t,"ROOT_UNREADABLE",age);continue;
  }
  /* Closest approach is sampled in world space. This is NOT a hit test,
   * and does not change target eligibility or native missile guidance. */
  if(t->target_entity){
   float xyz[3];
   /* Reuse the exact validated/alive-target path used by lock acquisition;
    * never call the native unit-position function on a stale descriptor. */
   if(sl_valid_target(mod,t->target_entity,xyz)){
    float d0=pos[0]-xyz[0],d1=pos[1]-xyz[1],d2=pos[2]-xyz[2];
    float distance=sl_sqrt(d0*d0+d1*d1+d2*d2);
    if(distance<t->closest_target_m)t->closest_target_m=distance;
    t->target_samples++;
   }
  }
  float dz=0,dx=0,dy=0,dt=0,horiz=0,speed=0,vz=0;
  if(t->have_previous){
   dx=pos[0]-t->previous[0];dy=pos[1]-t->previous[1];dz=pos[2]-t->previous[2];
   dt=sl_age-t->last_sample;
   horiz=sl_sqrt(dx*dx+dy*dy);
   if(dt>0.0001f){speed=sl_sqrt(dx*dx+dy*dy+dz*dz)/dt;vz=dz/dt;}
  }else {
   t->climb_origin_z=pos[2];
   t->climb_origin_x=pos[0];
   t->climb_origin_y=pos[1];
  }
  float total_x=pos[0]-t->climb_origin_x, total_y=pos[1]-t->climb_origin_y;
  t->climb_travel_xy=sl_sqrt(total_x*total_x+total_y*total_y);
  float climb_dz=pos[2]-t->climb_origin_z;
  t->last_delta_z=climb_dz;
  if(climb_dz>t->climb_peak_dz)t->climb_peak_dz=climb_dz;
  if(sl_verbose_telemetry)api->log(mod,
   "EXOLAB SPEARHEAD MOTION: T entity=%u trial=%u t=%.3f xyz=(%.2f,%.2f,%.2f) delta=(%.2f,%.2f,%.2f) dt=%.3f speed=%.2f vz=%.2f horiz=%.2f",
   d.entity,t->trial,(double)age,(double)pos[0],(double)pos[1],(double)pos[2],
   (double)dx,(double)dy,(double)dz,(double)dt,(double)speed,(double)vz,(double)horiz);
  sl_seek_snapshot(mod,t,&d,age,pos);
  if(!t->climb_post_logged&&age>=1.60f){
   t->climb_post_logged=1;
   if(sl_verbose_telemetry)api->log(mod,"EXOLAB SPEARHEAD CLIMB: POST trial=%u entity=%u age=%.3f current_delta_z=%.3f peak_delta_z=%.3f steps=%u mode=PULSE",
    t->trial,d.entity,(double)age,(double)climb_dz,(double)t->climb_peak_dz,t->climb_steps);
  }
  t->previous[0]=pos[0];t->previous[1]=pos[1];t->previous[2]=pos[2];
  t->last_sample=sl_age;t->have_previous=1;t->samples++;
 }
}

#endif
