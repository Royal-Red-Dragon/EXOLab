/* EXO-45S Scout v0.6.1l — lift/dodge, gentler fuel-limited ascent,
 * chassis-relative lift-flight steering, fuel-free controlled descent.
 * SDK17 MotionManager row layout: game build 25480438, stride 0x84.
 * The user-supplied Exo Dodge addon indicates jump activation requires BOTH
 * row +8 vertical velocity and row +13 an airborne marker. The marker is
 * unexposed by the SDK and therefore experimental; never touch other entities.
 * Uses only guarded single-Scout runtime records, cooldown, cleanup, and logs.
 * Sprint/HUD continue to use native_mobility.h unchanged.
 */
#ifndef SCOUT_JUMP_JET_H
#define SCOUT_JUMP_JET_H
#include <stdint.h>
#define JT_JUMP_VZ 7.50f
#define JT_LIFT_LAUNCH_VZ 5.20f
#define JT_DIRECTIONAL_IMPULSE 4.0f
#define JT_HORIZONTAL_SPEED_CAP 12.0f
#define JT_VZ_LIMIT 9.00f
#define JT_LIFT_VZ_CAP 6.50f
#define JT_LAUNCH_COOLDOWN 2.50f
#define JT_FORCE_RESET_AGE 20.00f
#define JT_LAND_RECOVERY 0.24f
#define JT_CONTACT_SAMPLES 7u
/* Flight reserve and mode separation. This replaces v0.6.1j's 120%/s
 * 0.62-second fixed burn with velocity-bounded, fuel-bounded flight controls.
 * Space only: soft lift / repeatable thrust. Space+WASD: fast 33% dodge.
 * Release Space: fuel-free controlled descent, not hover or gravity disable. */
#define JT_FUEL_CAPACITY 100.0f
#define JT_LIFT_LAUNCH_FUEL 8.0f
#define JT_DODGE_LAUNCH_FUEL 33.0f
#define JT_FUEL_REGEN (100.0f/8.0f)
#define JT_FUEL_DELAY 1.25f
#define JT_HOLD_DELAY 0.15f
#define JT_REIGNITE_DELAY 0.07f
#define JT_BURN_ACCEL 12.0f
#define JT_BURN_RATE 40.0f
#define JT_GLIDE_DESCENT_CAP 3.5f
#define JT_GLIDE_BRAKE_ACCEL 15.0f
#define JT_DODGE_DESCENT_SECONDS 1.35f
/* Gentle, fuel-free chassis-relative lift-flight steering. A fast directional
 * dodge remains committed to its launch vector (no dodge air steering). */
#define JT_AIR_STEER_ACCEL 3.50f
#define JT_AIR_STEER_SPEED_CAP 8.00f

typedef struct {
 uint32_t entity,unit,active,stable,missing_logged;
 uint32_t saw_descent,contact_frames,landing_count;
 float cooldown,age,origin_z,peak_z,last_z,last_vz,recover;
 float fuel,regen_delay,burn_time,hold_time,flight_fuel_spent;
 float dodge_descent_elapsed;
 uint8_t jet_armed,jet_burning,fuel_initialized,dodge_mode,glide_active;
 uint8_t pressed_once,empty_logged,steer_logged,steer_basis_logged;
 uint8_t dodge_descent_finished;
} JtState;
static JtState jt_state[NR_MAX];
static uint32_t jt_last_space,jt_attempts,jt_successes,jt_denials,jt_restores;
/* Deliberately NO animation-resource calls in v0.6.1h. The v0.6.1g
 * crash dump proves ResourceManagerCanGet at game+0x5F2197 accessed NULL
 * after touchdown; the SDK17 UnitCrossfadeAnimation wasn't mapped either.
 * Built-in landing animation already plays naturally (user verified). */

/* Resolve an entity-owned, live motion row. No blind array indexing.
 * Re-read the pointer and validate its descriptor before every write. */
static int jt_motion(HfMod* mod,uint32_t entity,float vel[3],uint8_t* airborne,uintptr_t* rowptr,uint32_t* rowidx){
 HfMotionManager* manager=hf_global_MotionManager(mod);
 if(!manager)return 1;
 uintptr_t p=(uintptr_t)manager,slots=0,descs=0,records=0;
 uint32_t count=0,cap=0,empty=0,mult=0;
 if(!scout_read(mod,p+0x4880u,&count,4)||!count||count>200000u)return 2;
 if(!scout_ptr(mod,p+0x48A0u,&slots)||!scout_ptr(mod,p+0x48B8u,&descs)||!scout_ptr(mod,p+0x48C8u,&records))return 3;
 if(!scout_read(mod,p+0x48A8u,&cap,4)||!scout_read(mod,p+0x48ACu,&empty,4)||
    !scout_read(mod,p+0x48B0u,&mult,4)||!cap||(cap&(cap-1u))||cap>131072u||!mult)return 4;
 uint32_t start=entity*mult;
 for(uint32_t i=0;i<cap;i++){
  uint32_t hashrow[2]={0,0};
  if(!scout_read(mod,slots+(uintptr_t)((start+i)&(cap-1u))*8u,hashrow,sizeof hashrow))return 5;
  if(hashrow[0]==empty)return 6;
  if(hashrow[0]!=entity)continue;
  uint32_t ix=hashrow[1];if(ix>=count)return 7;
  uintptr_t desc=0;
  uint32_t owner=0,flags=0;
  if(!scout_ptr(mod,descs+(uintptr_t)ix*8u,&desc)||
     !scout_read(mod,desc+8u,&owner,4)||!scout_read(mod,desc+0x14u,&flags,4)||
     owner!=entity||!(flags&1u))return 8;
  uintptr_t row=records+(uintptr_t)ix*0x84u;
  if(!scout_read(mod,row,vel,12)||!scout_read(mod,row+13u,airborne,1))return 9;
  for(int j=0;j<3;j++)if(!(vel[j]==vel[j])||vel[j]<-90.f||vel[j]>90.f)return 10;
  *rowptr=row;*rowidx=ix;return 0;
 }
 return 11;
}

/* Read chassis root's XY basis only after validating live Unit handle and
 * game-build scene-graph layout. A 4x4 pose has right in row 0 and forward
 * in row 1 (SDK17 UnitSetLocalPose documentation), translation in row 3.
 * No writes to a pose, state machine or scene graph are ever performed.
 * Fail closed if the basis is stale, degenerate, tilted or incompatible. */
static int jt_root_basis(HfMod* mod,uint32_t unit,float right[2],float forward[2]){
 size_t n=0;uintptr_t exe=HF_API(mod)->module_base("helldivers2.exe",&n),registry=0;
 if(!exe||n<=0x1a100f8u||!scout_ptr(mod,exe+0x1a100f0u,&registry))return 0;
 uint32_t count=0,index=unit&0x3fffffu,named=0;uint8_t generation=0;
 uintptr_t generations=0,objects=0,obj=0,vt=0,method=0,graph=0,pose=0;
 if(!scout_read(mod,registry+0x98u,&count,4)||index>=count||
    !scout_ptr(mod,registry+0xa0u,&generations)||
    !scout_read(mod,generations+index,&generation,1)||
    generation!=(uint8_t)((unit>>22)&0xffu)||
    !scout_ptr(mod,registry+0x88u,&objects)||
    !scout_ptr(mod,objects+(uintptr_t)index*8u,&obj)||
    !scout_read(mod,obj+8u,&named,4)||named!=unit||
    !scout_ptr(mod,obj,&vt)||!scout_ptr(mod,vt+0xe8u,&method))return 0;
 uint8_t instr[5]={0};
 if(!scout_read(mod,method,instr,5))return 0;
 const uint8_t expected_a[5]={0x48,0x8d,0x41,0x48,0xc3};
 const uint8_t expected_b[5]={0x48,0x8d,0x41,0x60,0xc3};
 int a=1,b=1;
 for(int i=0;i<5;i++){if(instr[i]!=expected_a[i])a=0;if(instr[i]!=expected_b[i])b=0;}
 if(vt==exe+0x16770e0u&&method==exe+0x2cac50u&&a)graph=obj+0x48u;
 else if(method==exe+0x2bd870u&&b)graph=obj+0x60u;
 else return 0;
 float matrix[16]={0};
 if(!scout_ptr(mod,graph+0x28u,&pose)||!scout_read(mod,pose,matrix,sizeof matrix))return 0;
 float rx=matrix[0],ry=matrix[1],fx=matrix[4],fy=matrix[5];
 for(int i=0;i<16;i++)if(!(matrix[i]==matrix[i])||matrix[i]>100000.f||matrix[i]<-100000.f)return 0;
 float rn=__builtin_sqrtf(rx*rx+ry*ry),fn=__builtin_sqrtf(fx*fx+fy*fy);
 if(rn<.60f||fn<.60f||rn>1.6f||fn>1.6f)return 0;
 rx/=rn;ry/=rn;fx/=fn;fy/=fn;
 float dot=rx*fx+ry*fy;
 if(dot<-.30f||dot>.30f)return 0;
 right[0]=rx;right[1]=ry;forward[0]=fx;forward[1]=fy;
 return 1;
}

static int jt_reset_flag(HfMod* mod,JtState* state,const char* why){
 if(!state->active)return 0;
 /* Every non-touchdown reset also clears looping stock thruster audio. */
 if(why[0]!='t' || why[1]!='o') sj_terminate(mod,(int)(state-jt_state),state->entity,state->unit,0);
 float v[3]={0,0,0};uint8_t airborne=255;uintptr_t row=0;uint32_t ix=0;
 int check=jt_motion(mod,state->entity,v,&airborne,&row,&ix);
 int verified=nm_resolve(mod,state->entity,state->unit);
 int wrote=0;
 if(check==0&&verified&&airborne==1){
  const uint8_t value=0;
  wrote=HF_API(mod)->write(row+13u,&value,1)==0;
  if(wrote)jt_restores++;
 }
 HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FLAG RESET: entity=%u why=%s age=%.3f check=%d verified=%d original_flag=%u wrote=%d peak_gain=%.4f",
  state->entity,why,(double)state->age,check,verified,(unsigned)airborne,wrote,(double)state->peak_z);
 nm_in_flight[state-jt_state]=0;nm_jet_burning[state-jt_state]=0;
 state->active=0;state->stable=0;state->jet_armed=0;state->jet_burning=0;state->glide_active=0;state->regen_delay=JT_FUEL_DELAY;
 return wrote||(!check&&airborne==0);
}

/* Contact cleanup: grounded friction resumes immediately. A short, optional
 * ground-contact recovery damps residual horizontal sliding without touching
 * the Scout's native animation sprint variable. */
static void jt_touchdown(HfMod* mod,JtState* state,float v[3],uintptr_t row,uint32_t index){
 float vz=v[2],vx=v[0],vy=v[1],age=state->age;
 uint32_t ent=state->entity,unit=state->unit;
 int audio_slot=(int)(state-jt_state);
 int cleared=jt_reset_flag(mod,state,"touchdown");
 if(!cleared){
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS LANDING: entity=%u flag_reset_failed; no brake or animation",ent);
  return;
 }
 float zero[2]={0.f,0.f};
 int brake=HF_API(mod)->write(row,zero,sizeof zero)==0;
 state->recover=brake?JT_LAND_RECOVERY:0.f;
 state->landing_count++;
 sj_terminate(mod,audio_slot,ent,unit,1);
 HF_API(mod)->log(mod,"EXOLAB SCOUT JETS TOUCHDOWN: entity=%u unit=%u age=%.3f motion_index=%u before_xy=(%.3f,%.3f) vz=%.3f brake=%d recovery=%.2f peak=%.3f",
  ent,unit,(double)age,index,(double)vx,(double)vy,(double)vz,brake,(double)state->recover,(double)state->peak_z);

}

static void jt_attempt(HfMod* mod,int slot,uint32_t bits){
 if(slot<0||slot>=NR_MAX)return;
 NmState* nm=&nm_states[slot];JtState* st=&jt_state[slot];
 if(!nm->initialized||nm->blocked||nm->variable_index<0||!nm_resolve(mod,nm->entity,nm->unit))return;
 if(st->entity!=nm->entity||st->unit!=nm->unit){
  if(st->active)jt_reset_flag(mod,st,"slot_reassigned");
  *st=(JtState){0};st->entity=nm->entity;st->unit=nm->unit;
  st->fuel=JT_FUEL_CAPACITY;st->fuel_initialized=1;
 }
 if(st->active||st->cooldown>0.f)return;
 if(!st->fuel_initialized){st->fuel=JT_FUEL_CAPACITY;st->fuel_initialized=1;}
 MlSnapshot ml_launch={0};
 int ml_linked=sc_ml_snap(st->entity,st->unit,&ml_launch);
 if(ml_linked)st->fuel=ml_launch.fuel;
 float lift_required=JT_LIFT_LAUNCH_FUEL*(ml_linked?ml_launch.fuel_use_mul:1.f);
 if(st->fuel+0.0001f<lift_required){HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: LAUNCH DENIED entity=%u reserve=%.1f need=%.1f",nm->entity,(double)st->fuel,(double)lift_required);sj_low_fuel(mod,slot,nm->entity,nm->unit);st->cooldown=.30f;return;}
 jt_attempts++;
 float vel[3]={0,0,0},pose[3]={0,0,0};uint8_t flag=255;uintptr_t row=0;uint32_t ix=0;
 int check=jt_motion(mod,nm->entity,vel,&flag,&row,&ix);
 int pose_ok=scout_root_xyz(mod,nm->unit,pose);
 if(check||!pose_ok||flag!=0||vel[2] < -1.5f||vel[2] > 1.5f){
  jt_denials++;
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GROUNDED: DENIED entity=%u unit=%u check=%d pose=%d flag=%u vz=%.4f (requires grounded, flag=0)",
   nm->entity,nm->unit,check,pose_ok,(unsigned)flag,(double)vel[2]);
  st->cooldown=.30f;return;
 }
 /* Bit 5..8 carry WASD independently of the existing sprint bits.
  * Direction is chassis-relative, not camera-relative. Diagonals normalize.
  * The old vertical-only Space behavior is retained if no valid direction
  * was requested or if the guarded pose-basis read fails. */
 float speed=JT_JUMP_VZ; /* changed below after directional basis validation */
 float target_xy[2]={vel[0],vel[1]};
 float right[2]={0,0},forward[2]={0,0};
 float fwd=((bits&32u)?1.f:0.f)-((bits&64u)?1.f:0.f);
 float side=((bits&256u)?1.f:0.f)-((bits&128u)?1.f:0.f);
 int requested=(bits&4u) && (fwd!=0.f||side!=0.f);
 int basis_ok=requested?jt_root_basis(mod,nm->unit,right,forward):0;
 int directional=requested&&basis_ok;
 if(directional){
  float input_len=__builtin_sqrtf(fwd*fwd+side*side);
  float ux=(fwd*forward[0]+side*right[0])/input_len;
  float uy=(fwd*forward[1]+side*right[1])/input_len;
  float unit_len=__builtin_sqrtf(ux*ux+uy*uy);
  if(unit_len<.60f)directional=0;
  else{
   ux/=unit_len;uy/=unit_len;
   target_xy[0]+=ux*JT_DIRECTIONAL_IMPULSE;
   target_xy[1]+=uy*JT_DIRECTIONAL_IMPULSE;
   float resulting=__builtin_sqrtf(target_xy[0]*target_xy[0]+target_xy[1]*target_xy[1]);
   if(resulting>JT_HORIZONTAL_SPEED_CAP){
    float scale=JT_HORIZONTAL_SPEED_CAP/resulting;
    target_xy[0]*=scale;target_xy[1]*=scale;
   }
  }
 }
 /* Select the mode only after the guarded chassis basis check. Invalid
  * direction falls back to the low-cost soft lift, never a blind vector. */
 float cost=directional?JT_DODGE_LAUNCH_FUEL:JT_LIFT_LAUNCH_FUEL;
 float effective_cost=cost*(ml_linked?ml_launch.fuel_use_mul:1.f);
 if(st->fuel+0.0001f<effective_cost){
  jt_denials++;
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: %s DENIED entity=%u reserve=%.1f need=%.1f",
   directional?"DODGE":"LIFT",nm->entity,(double)st->fuel,(double)effective_cost);
  sj_low_fuel(mod,slot,nm->entity,nm->unit);
  st->cooldown=.30f;return;
 }
 speed=directional?JT_JUMP_VZ:JT_LIFT_LAUNCH_VZ;
 if(vel[2]>0.f)speed+=vel[2];
 if(speed>JT_VZ_LIMIT)speed=JT_VZ_LIMIT;
 HF_API(mod)->log(mod,"EXOLAB SCOUT JETS DIRECTION: entity=%u input=0x%x fwd=%.1f side=%.1f basis_ok=%d mode=%s before_xy=(%.3f,%.3f) target_xy=(%.3f,%.3f) right_xy=(%.3f,%.3f) forward_xy=(%.3f,%.3f)",
  nm->entity,bits,(double)fwd,(double)side,basis_ok,directional?"directional":"vertical",(double)vel[0],(double)vel[1],
  (double)target_xy[0],(double)target_xy[1],(double)right[0],(double)right[1],(double)forward[0],(double)forward[1]);
 /* Reserve framework fuel BEFORE performing any physical launch writes.
  * A denied spend cannot yield free propulsion. On any failed motion write,
  * refund the EXACT effective cost (including fuel-use modifiers). */
 float paid_cost=cost;
 int ml_paid=0;
 if(ml_linked){
  paid_cost=cost*ml_launch.fuel_use_mul;
  if(!sc_ml->spend_fuel(st->entity,st->unit,cost)){
   jt_denials++;st->cooldown=.30f;
   HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB JETS: launch fuel denied entity=%u required=%.2f available=%.2f",
    nm->entity,(double)paid_cost,(double)st->fuel);
   sj_low_fuel(mod,slot,nm->entity,nm->unit);return;
  }
  ml_paid=1;
 }
 /* Preserve the v0.6.1h activation mechanism: velocity at +8 and the
  * airborne bit at +13. On directional jumps write XY before the flag.
  * Restore the original velocity if either activation write fails. */
 uint8_t mark=1;
 int speed_written=(HF_API(mod)->write(row+8u,&speed,4)==0);
 int horizontal_written=!directional;
 if(speed_written&&directional)horizontal_written=HF_API(mod)->write(row,target_xy,8)==0;
 int flag_written=0;
 if(speed_written&&horizontal_written)flag_written=HF_API(mod)->write(row+13u,&mark,1)==0;
 if(!speed_written||!horizontal_written||!flag_written){
  if(speed_written)(void)HF_API(mod)->write(row+8u,&vel[2],4);
  if(directional)(void)HF_API(mod)->write(row,vel,8);
  if(ml_paid)(void)sc_ml->adjust(st->entity,st->unit,0.f,paid_cost);
  jt_denials++;st->cooldown=.5f;
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GROUNDED: WRITE FAILURE entity=%u motion_idx=%u speed_written=%d xy_written=%d flag_written=%d",nm->entity,ix,speed_written,horizontal_written,flag_written);
  return;
 }
 st->active=1;st->cooldown=JT_LAUNCH_COOLDOWN;st->age=0.f;st->origin_z=pose[2];st->last_z=pose[2];
 st->stable=0;st->missing_logged=0;st->saw_descent=0;st->contact_frames=0;
 st->peak_z=0.f;st->last_vz=speed;st->recover=0.f;jt_successes++;
 if(ml_paid){MlSnapshot m={0};if(sc_ml_snap(st->entity,st->unit,&m))st->fuel=m.fuel;}
 else {st->fuel-=cost;if(st->fuel<0.f)st->fuel=0.f;}
 st->flight_fuel_spent=ml_paid?paid_cost:cost;
 st->regen_delay=JT_FUEL_DELAY;st->burn_time=0.f;st->hold_time=0.f;
 st->jet_armed=1;st->jet_burning=0;st->dodge_mode=(uint8_t)directional;
 st->dodge_descent_elapsed=0.f;st->dodge_descent_finished=0;
 nm_in_flight[slot]=1;
 sj_launch(mod,slot,st->entity,st->unit,directional);
 st->glide_active=0;st->pressed_once=0;st->empty_logged=0;st->steer_logged=0;st->steer_basis_logged=0;
 HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: LAUNCH entity=%u mode=%s reserve=%.1f%% cost=%.1f%% vz=%.2f hold_delay=%.2fs burn_rate=%.1f%%/s glide_cap=-%.2fm/s free_descent=1",
  nm->entity,directional?"DODGE":"LIFT",(double)st->fuel,(double)cost,(double)speed,(double)JT_HOLD_DELAY,(double)JT_BURN_RATE,(double)JT_GLIDE_DESCENT_CAP);
 float now[3]={0,0,0};uint8_t af=255;uintptr_t row2=0;uint32_t ix2=0;
 int reread=jt_motion(mod,nm->entity,now,&af,&row2,&ix2);
 HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GROUNDED: LAUNCH entity=%u unit=%u motion_idx=%u before_vz=%.3f requested_vz=%.3f immediate_vz=%.3f airborne_before=%u airborne_now=%u check=%d row_same=%d origin_z=%.3f",
   nm->entity,nm->unit,ix,(double)vel[2],(double)speed,(double)now[2],(unsigned)flag,(unsigned)af,reread,row==row2,(double)pose[2]);
}

/* Lift may be paused and reignited while airborne and fuel remains.
 * Directional dodges keep their fast 7.5 m/s launch but do not keep climbing.
 * Both modes receive FREE controlled descent after Space is released.
 * The game's normal physics, touchdown and animation remain authoritative. */
static void jt_flight_control(HfMod* mod,JtState* s,int slot,uint32_t input,float dt,float vel[3],uint8_t flag,uintptr_t row){
 if(!s->active||flag!=1)return;
 int selected=(nm_current==slot && nm_heartbeat_age<.30f);
 int held=selected && (input&16u)!=0;
 if(!selected)held=0;
 if(held && !s->dodge_mode){
  if(!s->jet_armed){s->jet_armed=1;s->hold_time=0.f;}
  s->hold_time+=dt;
  float wait=s->pressed_once?JT_REIGNITE_DELAY:JT_HOLD_DELAY;
  if(s->hold_time>=wait && s->fuel>0.0001f){
   float step=dt;
   MlSnapshot ml_burn={0};
   int ml_linked=sc_ml_snap(s->entity,s->unit,&ml_burn);
   if(ml_linked)s->fuel=ml_burn.fuel;
   float burn_per_second=JT_BURN_RATE*(ml_linked?ml_burn.fuel_use_mul:1.f);
   float available_time=s->fuel/burn_per_second;
   if(step>available_time)step=available_time;
   float target=vel[2]+JT_BURN_ACCEL*step;
   if(target>JT_LIFT_VZ_CAP)target=JT_LIFT_VZ_CAP;
   /* Charge per real burning frame, even when at velocity cap. Otherwise a
    * controller that idles at its cap could maintain lift for free. */
   float paid=JT_BURN_RATE*step*(ml_linked?ml_burn.fuel_use_mul:1.f);
   int burn_paid=0;
   if(step>0.f && ml_linked){
    if(sc_ml->spend_fuel(s->entity,s->unit,JT_BURN_RATE*step))burn_paid=1;
    else step=0.f; /* Never write powered thrust for a denied spend. */
   }
   if(step>0.f && HF_API(mod)->write(row+8u,&target,4)==0){
    s->burn_time+=step;
    if(ml_linked){MlSnapshot m={0};if(sc_ml_snap(s->entity,s->unit,&m))s->fuel=m.fuel;}
    else {s->fuel-=JT_BURN_RATE*step;if(s->fuel<0.f)s->fuel=0.f;}
    s->flight_fuel_spent+=paid;
    s->regen_delay=JT_FUEL_DELAY;
    s->pressed_once=1;
    s->empty_logged=0;
    if(!s->jet_burning){
     s->jet_burning=1;
     sj_lift_burn(mod,slot,s->entity,s->unit);
     HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: THRUST START entity=%u age=%.3f vz_before=%.3f vz_after=%.3f reserve=%.1f%% burn_rate=%.1f%%/s",
      s->entity,(double)s->age,(double)vel[2],(double)target,(double)s->fuel,(double)JT_BURN_RATE);
    }
    s->glide_active=0;
    return;
   }
   if(burn_paid)(void)sc_ml->adjust(s->entity,s->unit,0.f,paid);
   if(step>0.f){
    HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: WRITE REJECTED entity=%u during=thrust",s->entity);
   }
  }
 }
 if(s->jet_burning){
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: THRUST STOP entity=%u reason=%s burned=%.2fs reserve=%.1f%%",
   s->entity,!selected?"pilot_switched":!held?"space_released":s->fuel<=.0001f?"empty":"no_thrust",(double)s->burn_time,(double)s->fuel);
  s->jet_burning=0;
  sj_lift_stop(mod,slot,s->entity,s->unit);
 }
 if(!held){s->jet_armed=0;s->hold_time=0.f;}
 if(s->fuel<=.0001f && !s->empty_logged){
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS FUEL: EMPTY entity=%u flight_age=%.2f (powered lift unavailable, free descent remains active)",
   s->entity,(double)s->age);
  s->empty_logged=1;
 }
 /* A boost/dodge jump must never be able to glide indefinitely down a
  * hillside. Count from the first activation of the descent Wwise layer,
  * not from launch: the flight may still be ascending for a while. */
 if(s->dodge_mode){
  if(!s->dodge_descent_finished && sj_audio[slot].descent_layer){
   s->dodge_descent_elapsed+=dt;
   if(s->dodge_descent_elapsed>=JT_DODGE_DESCENT_SECONDS){
    s->dodge_descent_finished=1;s->glide_active=0;
    sj_descent_stop(mod,slot,s->entity,s->unit);
    HF_API(mod)->log(mod,"EXOLAB SCOUT JETS DODGE: descent assist timed out entity=%u age=%.2f assist=%.2fs",
     s->entity,(double)s->age,(double)s->dodge_descent_elapsed);
   }
  }
  if(s->dodge_descent_finished){s->glide_active=0;return;}
 }
 /* Free aerodynamic braking. Even an empty reserve can gently brake the
  * descent, provided the Scout is actively piloted and Space is released.
  * No hover state, gravity override, or fuel changes occur here. */
 if(!selected||held||vel[2]>=-JT_GLIDE_DESCENT_CAP){
  s->glide_active=0;
  return;
 }
 float target=vel[2]+JT_GLIDE_BRAKE_ACCEL*dt;
 if(target>-JT_GLIDE_DESCENT_CAP)target=-JT_GLIDE_DESCENT_CAP;
 if(target>vel[2] && HF_API(mod)->write(row+8u,&target,4)==0){
  if(!s->glide_active){
   s->glide_active=1;
   sj_descent(mod,slot,s->entity,s->unit);
   HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GLIDE: FREE BRAKING entity=%u age=%.3f before_vz=%.3f target_vz=%.3f fuel=%.1f%% cap=-%.1fm/s",
    s->entity,(double)s->age,(double)vel[2],(double)target,(double)s->fuel,(double)JT_GLIDE_DESCENT_CAP);
  }
 }else{
  s->glide_active=0;
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GLIDE: WRITE REJECTED entity=%u",s->entity);
 }
}


/* Air steering runs only during LIFT flights, not during 33%-fuel DODGE.
 * Rotate WASD into live Scout chassis coordinates each frame. The controlled
 * horizontal velocity write does not touch vertical velocity or flag.
 * Starting above the nominal steering cap (e.g. a sprinting launch) never
 * causes an abrupt slowdown: max magnitude is the greater of initial speed
 * and the steering cap. Steering can still redirect / counter the motion. */
static void jt_air_steer(HfMod* mod,JtState* s,int slot,uint32_t bits,float dt,const float vel[3],uint8_t flag,uintptr_t row){
 if(!s->active || flag!=1 || s->dodge_mode ||
    nm_current!=slot || nm_heartbeat_age>=.30f || !(bits&4u))return;
 float fwd=((bits&32u)?1.f:0.f)-((bits&64u)?1.f:0.f);
 float side=((bits&256u)?1.f:0.f)-((bits&128u)?1.f:0.f);
 if(fwd==0.f&&side==0.f)return;
 float right[2]={0.f,0.f},forward[2]={0.f,0.f};
 if(!nm_resolve(mod,s->entity,s->unit)||!jt_root_basis(mod,s->unit,right,forward)){
  if(!s->steer_basis_logged){
   HF_API(mod)->log(mod,"EXOLAB SCOUT JETS AIR CONTROL: BASIS UNAVAILABLE entity=%u (steer skipped)",s->entity);
   s->steer_basis_logged=1;
  }
  return;
 }
 float input_norm=__builtin_sqrtf(fwd*fwd+side*side);
 float ux=(forward[0]*fwd+right[0]*side)/input_norm;
 float uy=(forward[1]*fwd+right[1]*side)/input_norm;
 float axis_norm=__builtin_sqrtf(ux*ux+uy*uy);
 if(axis_norm<.60f)return;
 ux/=axis_norm;uy/=axis_norm;
 float impulse=JT_AIR_STEER_ACCEL*dt;
 float desired[2]={vel[0]+impulse*ux,vel[1]+impulse*uy};
 float current_speed=__builtin_sqrtf(vel[0]*vel[0]+vel[1]*vel[1]);
 float new_speed=__builtin_sqrtf(desired[0]*desired[0]+desired[1]*desired[1]);
 float cap=current_speed>JT_AIR_STEER_SPEED_CAP?current_speed:JT_AIR_STEER_SPEED_CAP;
 if(new_speed>cap){
  float k=cap/new_speed;desired[0]*=k;desired[1]*=k;
 }
 if(HF_API(mod)->write(row,desired,sizeof desired)==0){
  if(!s->steer_logged){
   s->steer_logged=1;
   HF_API(mod)->log(mod,"EXOLAB SCOUT JETS AIR CONTROL: ACTIVE entity=%u accel=%.2fm/s2 cap=%.2fm/s (higher pre-existing speed preserved) input=(%.0f,%.0f) before_xy=(%.2f,%.2f) after_xy=(%.2f,%.2f) fuel_free=1",
    s->entity,(double)JT_AIR_STEER_ACCEL,(double)JT_AIR_STEER_SPEED_CAP,(double)fwd,(double)side,
    (double)vel[0],(double)vel[1],(double)desired[0],(double)desired[1]);
  }
 }else{
  HF_API(mod)->log(mod,"EXOLAB SCOUT JETS AIR CONTROL: WRITE REJECTED entity=%u",s->entity);
 }
}

static void jt_game_loaded(HfMod* mod,HfEvent e,void* u){
 (void)e;(void)u;

}
static void jt_tick(HfMod* mod,float dt,void* u){
 (void)u;
 if(dt<=0.f||dt>.3f)return;

 uint32_t bits=__atomic_load_n(&nm_input_bits,__ATOMIC_ACQUIRE);
 for(int i=0;i<NR_MAX;i++){
  JtState* s=&jt_state[i];
  /* Keep distinct per-Scout fuel/cooldown across pilot switches; clear only
   * if a registry slot is truly reassigned or the mission ended. */
  if(s->entity && (i>=(int)nr_count||nr_scouts[i].entity!=s->entity)){
   if(s->active)(void)jt_reset_flag(mod,s,"registry_reassigned");
   *s=(JtState){0};nm_in_flight[i]=0;nm_jet_burning[i]=0;
  }
  if(s->cooldown>0.f){s->cooldown-=dt;if(s->cooldown<0.f)s->cooldown=0.f;}
  MlSnapshot ml_fuel={0};
  int ml_linked=s->fuel_initialized&&sc_ml_snap(s->entity,s->unit,&ml_fuel);
  if(ml_linked)s->fuel=ml_fuel.fuel; /* Shared authority, NEVER local regen. */
  if(!ml_linked && s->fuel_initialized && !s->active && s->recover<=0.f){
   if(s->regen_delay>0.f){s->regen_delay-=dt;if(s->regen_delay<0.f)s->regen_delay=0.f;}
   else if(s->fuel<JT_FUEL_CAPACITY){s->fuel+=JT_FUEL_REGEN*dt;if(s->fuel>JT_FUEL_CAPACITY)s->fuel=JT_FUEL_CAPACITY;}
  }
  if(s->recover>0.f){
   s->recover-=dt;
   if(s->recover<0.f)s->recover=0.f;
   float v[3]={0};uint8_t flag=255;uintptr_t row=0;uint32_t idx=0;
   int ck=jt_motion(mod,s->entity,v,&flag,&row,&idx);
   if(!ck && nm_resolve(mod,s->entity,s->unit) && flag==0 && v[2]<1.2f){
    const float still[2]={0.f,0.f};
    (void)HF_API(mod)->write(row,still,sizeof still);
   }else if(ck||flag!=0){s->recover=0.f;}
   if(s->recover==0.f){HF_API(mod)->log(mod,"EXOLAB SCOUT JETS RECOVERY COMPLETE: entity=%u landings=%u",s->entity,s->landing_count);}
  }
  if(s->fuel_initialized && s->entity && s->unit){
   float fuel_cap=ml_linked&&ml_fuel.max_fuel>0.f?ml_fuel.max_fuel:JT_FUEL_CAPACITY;
   sj_fuel_status(mod,i,s->entity,s->unit,s->fuel,fuel_cap,
    nm_current==i && nm_heartbeat_age<.30f);
  }
  if(!s->active)continue;
  s->age+=dt;
  float vel[3]={0,0,0},pose[3]={0,0,0};uint8_t flag=255;uintptr_t row=0;uint32_t idx=0;
  int check=jt_motion(mod,s->entity,vel,&flag,&row,&idx);
  int valid=nm_resolve(mod,s->entity,s->unit),poseok=valid&&scout_root_xyz(mod,s->unit,pose);
  if(!valid||check){
   if(!s->missing_logged){s->missing_logged=1;HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GROUNDED: interrupted entity=%u valid=%d motion_check=%d",s->entity,valid,check);}
   if(!valid||s->age>JT_FORCE_RESET_AGE){(void)jt_reset_flag(mod,s,"missing_unit_or_motion");}
   continue;
  }
  float gain=poseok?pose[2]-s->origin_z:0.f;
  if(poseok&&gain>s->peak_z)s->peak_z=gain;
  if(flag==0){
   sj_terminate(mod,i,s->entity,s->unit,1);
   s->jet_armed=0;s->jet_burning=0;s->glide_active=0;
   s->regen_delay=JT_FUEL_DELAY;
   HF_API(mod)->log(mod,"EXOLAB SCOUT JETS GROUNDED: engine cleared airborne flag entity=%u age=%.2f peak=%.4f",s->entity,(double)s->age,(double)s->peak_z);
   s->active=0;nm_in_flight[i]=0;nm_jet_burning[i]=0;continue;
  }
  jt_flight_control(mod,s,i,bits,dt,vel,flag,row);
  nm_jet_burning[i]=s->jet_burning;
  jt_air_steer(mod,s,i,bits,dt,vel,flag,row);
  if(s->jet_burning){s->contact_frames=0;s->saw_descent=0;}
  /* A colliding mech can retain strong negative velocity (as seen at -7.4 m/s
   * in the v0.6.1g crash report). Do not treat a single small pose delta as
   * proof of ground contact. Instead demand sustained decoupling of pose
   * movement from the falling velocity for seven consecutive physics frames.
   * This works on higher/lower terrain because it doesn't rely on launch Z. */
  if(s->age>.80f && vel[2]<-1.80f)s->saw_descent=1;
  float dz=poseok?pose[2]-s->last_z:999.f;
  float adz=dz<0.f?-dz:dz;
  float down=vel[2]<0.f?-vel[2]:0.f;
  float expected_dz=down*dt;
  /* In a genuine descent at ~7m/s, 25ms entails ~0.18m. A grounded
   * pose barely moves even while its stale velocity remains very negative. */
  float stationary_limit=expected_dz*.28f;
  if(stationary_limit<.016f)stationary_limit=.016f;
  if(stationary_limit>.055f)stationary_limit=.055f;
  int pose_stationary=adz<stationary_limit;
  int past_apex=(gain<s->peak_z-.35f && s->peak_z>.65f);
  int descent_or_collided=(vel[2]<-1.80f || (vel[2]>-.80f && vel[2]<1.20f));
  if(s->saw_descent && poseok && s->age>1.05f && past_apex && pose_stationary && descent_or_collided)
   s->contact_frames++;
  else s->contact_frames=0;
  if(poseok)s->last_z=pose[2];
  s->last_vz=vel[2];
  if(s->contact_frames>=JT_CONTACT_SAMPLES){jt_touchdown(mod,s,vel,row,idx);continue;}
  if(s->age>=JT_FORCE_RESET_AGE)(void)jt_reset_flag(mod,s,"timeout");
 }
 /* HUD: independent propulsion reserve, selected occupied Scout only.
  * Store atomically because overlay drawing may be on another thread. */
 uint32_t jet_level=1000u,jet_flags=0u;
 if(nm_current>=0&&nm_current<NR_MAX){
  JtState* viewed=&jt_state[nm_current];
  if(viewed->fuel_initialized && viewed->entity==ss_active_entity && viewed->unit==ss_unit){
   float level=viewed->fuel;if(level<0.f)level=0.f;if(level>100.f)level=100.f;
   jet_level=(uint32_t)(level*10.f+0.5f);
   if(viewed->jet_burning)jet_flags|=1u;
   if(level<JT_LIFT_LAUNCH_FUEL)jet_flags|=2u;
   if(viewed->recover>0.f)jet_flags|=4u;
  }
 }
 __atomic_store_n(&nm_jet_draw_percent,jet_level,__ATOMIC_RELEASE);
 __atomic_store_n(&nm_jet_draw_flags,jet_flags,__ATOMIC_RELEASE);
 int space=nm_heartbeat_age<.30f&&(bits&16u)!=0;
 if(space&&!jt_last_space&&nm_current>=0&&nm_current<NR_MAX)jt_attempt(mod,nm_current,bits);
 jt_last_space=space;
}
static void jt_mission_end(HfMod* mod,const HfStateEvent* e,void* u){
 (void)e;(void)u;
 for(int i=0;i<NR_MAX;i++){
  if(jt_state[i].active)jt_reset_flag(mod,&jt_state[i],"mission_end");
  jt_state[i]=(JtState){0};nm_in_flight[i]=0;nm_jet_burning[i]=0;
 }
 jt_last_space=jt_attempts=jt_successes=jt_denials=jt_restores=0;
 __atomic_store_n(&nm_jet_draw_percent,1000u,__ATOMIC_RELEASE);
 __atomic_store_n(&nm_jet_draw_flags,0u,__ATOMIC_RELEASE);
}
#endif
