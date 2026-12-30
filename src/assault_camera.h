#ifndef EXOLAB_ASSAULT_CAMERA_H
#define EXOLAB_ASSAULT_CAMERA_H

enum {
 AC_PRESET_TABLE=0x32f9990, AC_PRESET_STRIDE=0x90, AC_CONTROLLER=0x346d560,
 AC_REQUEST_COUNT=32, AC_REQUEST_CURSOR=0x1fc, AC_REQUESTS=0x200, AC_REQUEST_STRIDE=0xe8,
 AC_DISTANCE=0, AC_OFFSET=3, AC_FOV=6, AC_FIELDS=9
};
static const unsigned ac_fields[]={0x24,0x28,0x2c,0x34,0x38,0x3c,0x5c,0x60,0x64};
/* Each authored optics node is a child of cockpit. These are its local
   Y/Z coordinates, in Scout, Patriot, Assault order. */
static const float ac_optic_cockpit_offsets[][2]={
 {1.23857790f,.92071500f},
 {1.20564079f,.43168378f},
 {2.44989061f,-.49064660f}
};
static const float ac_default_optics_limit=2.f;
static uintptr_t ac_controller_slot,ac_table,ac_record;
static unsigned ac_changed;
static uint32_t ac_original[AC_FIELDS],ac_last[AC_FIELDS],ac_seat;
static int ac_optics,ac_optics_down,ac_missing_node,ac_lens_supported;
static float ac_zoom_distance,ac_zoom_optics=1.f;
static uint32_t ac_optical_unit,ac_amc_unit,ac_scope_socket;
static uintptr_t ac_amc_main_camera;
static uint32_t ac_bore_ready;
static HfFn_CameraSetLocal ac_amc_camera_next;
static float ac_zoom_scope=1.f,ac_scope_base_focal=.714f;
int exolab_amc_scope_active(uint32_t unit){return unit && unit==__atomic_load_n(&ac_amc_unit,__ATOMIC_ACQUIRE);}
static float ac_anchor_adjust[3],ac_anchor_wait;
static unsigned ac_anchor_samples;

static HfMod *ac_mod;
static HfFn_TurretSettings ac_turret_next;
static HfFn_RotationSettings ac_rotation_next;
static uintptr_t ac_held_targets[3];
static unsigned ac_freelook;
static unsigned ac_free_consumed;
static int ac_free_key;
static _Thread_local HfTurret ac_turret_copy[2];
static _Thread_local HfRotation ac_rotation_copy;

int exolab_rig_socket_pose(HfMod*,uint32_t,uint32_t,float[16]);
int exolab_rig_root_pose(HfMod*,uint32_t,float[16]);
int exolab_utility_camera(HfMod*,float[16],float*);

int exolab_optics_active(uint32_t unit){
 return unit && unit==__atomic_load_n(&ac_optical_unit,__ATOMIC_ACQUIRE);
}

static uint32_t ac_bits(float f){
 uint32_t bits;
 __builtin_memcpy(&bits,&f,sizeof bits);
 return bits;
}
static float ac_value(uint32_t bits){
 float f;
 __builtin_memcpy(&f,&bits,sizeof f);
 return f;
}
static float ac_clamp(float f,float lo,float hi){
 return f<lo?lo:f>hi?hi:f;
}

static int ac_holds(unsigned slot,const void *descriptor){
 return descriptor && __atomic_load_n(&ac_freelook,__ATOMIC_ACQUIRE) &&
        (uintptr_t)descriptor==__atomic_load_n(&ac_held_targets[slot],__ATOMIC_RELAXED);
}

static void *ac_turret_settings(void *descriptor){
 void *settings=ac_turret_next(descriptor);
 if(!settings || !__atomic_load_n(&ac_freelook,__ATOMIC_ACQUIRE))return settings;
 for(unsigned i=0;i<2;i++){
  if(!ac_holds(i+1,descriptor))continue;
  HfTurret *copy=&ac_turret_copy[i];
  if(!HF_API(ac_mod)->read((uintptr_t)settings,copy,sizeof *copy)){
   if(copy->pitch_speed>0.f)copy->pitch_speed=.001f;
   if(copy->yaw_speed>0.f)copy->yaw_speed=.001f;
   __atomic_fetch_or(&ac_free_consumed,1u<<i,__ATOMIC_RELAXED);
   return copy;
  }
 }
 return settings;
}

static void *ac_rotation_settings(void *descriptor){
 void *settings=ac_rotation_next(descriptor);
 if(settings && ac_holds(0,descriptor) &&
    !HF_API(ac_mod)->read((uintptr_t)settings,&ac_rotation_copy,sizeof ac_rotation_copy)){
  if(ac_rotation_copy.rotation_turn_speed>0.f)ac_rotation_copy.rotation_turn_speed=.001f;
  __atomic_fetch_or(&ac_free_consumed,4u,__ATOMIC_RELAXED);
  return &ac_rotation_copy;
 }
 return settings;
}

static void ac_set_freelook(HfMod *mod,int enabled,uint32_t chassis,uint32_t left,uint32_t right){
 if(!enabled || !ac_turret_next || !ac_rotation_next){
  if(__atomic_exchange_n(&ac_freelook,0,__ATOMIC_ACQ_REL)){
   unsigned seen=__atomic_exchange_n(&ac_free_consumed,0,__ATOMIC_RELAXED);
   HF_API(mod)->log(mod,"EXOLAB FREELOOK: released chassis=%d left=%d right=%d",
                    !!(seen&4u),!!(seen&1u),!!(seen&2u));
  }
  return;
 }
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 if(!describe){
  __atomic_store_n(&ac_freelook,0,__ATOMIC_RELEASE);
  return;
 }
 const uint32_t entities[]={chassis,left,right};
 for(unsigned i=0;i<3;i++){
  const void *descriptor=entities[i] && entities[i]!=UINT32_MAX?describe(entities[i]):NULL;
  uint32_t id=0;
  if(!descriptor || HF_API(mod)->read((uintptr_t)descriptor+8,&id,4) || id!=entities[i])
   descriptor=NULL;
  __atomic_store_n(&ac_held_targets[i],(uintptr_t)descriptor,__ATOMIC_RELAXED);
 }
 __atomic_store_n(&ac_freelook,1,__ATOMIC_RELEASE);
}

static void assault_camera_restore(HfMod *mod){
 __atomic_store_n(&ac_optical_unit,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&ac_amc_unit,0u,__ATOMIC_RELEASE);
 const HfApi *api=HF_API(mod);
 for(unsigned i=0;i<AC_FIELDS;i++){
  if(!(ac_changed&(1u<<i)))continue;
  uintptr_t field=ac_record+ac_fields[i];
  uint32_t current;
  if(!scout_read(mod,field,&current,4))continue;
  if(current==ac_last[i] && api->write_u32_if(mod,field,current,ac_original[i]))continue;
  ac_changed&=~(1u<<i);
 }
 if(!ac_changed)ac_record=0;
}

static uintptr_t ac_active_record(HfMod *mod,uint32_t unit){
 uintptr_t controller;
 uint32_t cursor,request[4],cursor_after,id;
 if(!ac_table || !unit || !scout_ptr(mod,ac_controller_slot,&controller) ||
    !scout_read(mod,controller+AC_REQUEST_CURSOR,&cursor,4) || !cursor)return 0;
 uint32_t slot=(cursor-1)&(AC_REQUEST_COUNT-1);
 if(!scout_read(mod,controller+AC_REQUESTS+slot*AC_REQUEST_STRIDE,request,sizeof request) ||
    !scout_read(mod,controller+AC_REQUEST_CURSOR,&cursor_after,4) ||
    cursor!=cursor_after || request[0]!=4 || request[2]!=unit || request[3]>=128)return 0;
 uintptr_t row=ac_table+(uintptr_t)request[3]*AC_PRESET_STRIDE;
 return scout_read(mod,row,&id,4) && id==request[3]?row:0;
}

static int ac_begin(HfMod *mod,uintptr_t row){
 for(unsigned i=0;i<AC_FIELDS;i++){
  if(!scout_read(mod,row+ac_fields[i],&ac_original[i],4))return 0;
  ac_last[i]=ac_original[i];
 }
 for(unsigned i=0;i<3;i++){
  float distance=ac_value(ac_original[AC_DISTANCE+i]);
  float offset=ac_value(ac_original[AC_OFFSET+i]);
  if(!(distance>=0.f && distance<=35.f && offset>=-20.f && offset<=20.f))return 0;
 }
 ac_lens_supported=1;
 for(unsigned i=0;i<3;i++){
  float fov=ac_value(ac_original[AC_FOV+i]);
  if(!(fov>.04f && fov<5.f))ac_lens_supported=0;
 }
 ac_record=row;
 HF_API(mod)->log(mod,"EXOLAB CAMERA: follow preset=%u optics_zoom_fields=%d",
                  (unsigned)((row-ac_table)/AC_PRESET_STRIDE),ac_lens_supported);
 return 1;
}

static int ac_apply(HfMod *mod,const float requested[AC_FIELDS]){
 const HfApi *api=HF_API(mod);
 uint32_t fields[(0x64-0x24)/4+1];
 if(!scout_read(mod,ac_record+0x24,fields,sizeof fields))return 0;
 for(unsigned i=0;i<AC_FIELDS;i++){
  uint32_t value=ac_bits(requested[i]);
  uint32_t current=fields[(ac_fields[i]-0x24)/4];
  if(current!=value){
   if((current!=ac_last[i] && current!=ac_original[i]) ||
      api->write_u32_if(mod,ac_record+ac_fields[i],current,value)){
    assault_camera_restore(mod);
    return 0;
   }
  }
  ac_last[i]=value;
  if(value==ac_original[i])ac_changed&=~(1u<<i);
  else ac_changed|=1u<<i;
 }
 return 1;
}

static void ac_reset_anchor(unsigned frame){
 ac_anchor_adjust[0]=ac_anchor_adjust[1]=0.f;
 /* Preset 33 lifts the rendered view above the requested point. Seed its
    vertical correction from the measured preset error before the first frame. */
 ac_anchor_adjust[2]=frame==3?-4.f:-5.f;
 ac_anchor_wait=.45f;
 ac_anchor_samples=0;
}

static int ac_amc_scope_pose(HfMod *,uint32_t,float[16]);
static int ac_optics_offset(HfMod *mod,uint32_t unit,unsigned frame,uint32_t scope,float dt,float out[3]){
 _Alignas(16) float root[16],socket[16];
 const HfApi *api=HF_API(mod);
 const int align_assault=frame==3;
 const uint32_t cockpit=(uint32_t)(api->resource_hash("cockpit")>>32);
 if(frame<1 || frame>3 || !exolab_rig_root_pose(mod,unit,root))return 0;
 /* Use the same origin for the native follow preset and the render hook. */
 int muzzle=scope && exolab_rig_socket_pose(mod,scope,(uint32_t)(api->resource_hash("muzzle")>>32),socket);
 if(!muzzle && !exolab_rig_socket_pose(mod,scope?scope:unit,
       scope?(uint32_t)(api->resource_hash("exolab_amc_scope_view")>>32):cockpit,socket))return 0;
 const float *local=ac_optic_cockpit_offsets[frame-1];
 float delta[3];
 for(unsigned i=0;i<3;i++){
  if(!scope)socket[12+i]+=local[0]*socket[4+i]+local[1]*socket[8+i];
  delta[i]=socket[12+i]-root[12+i];
 }
 float camera[16],focal;
 if(dt>0.f && dt<=.3f)ac_anchor_wait-=dt;
 int adjust=ac_anchor_wait<=0.f && exolab_utility_camera(mod,camera,&focal);
 if(adjust)ac_anchor_wait=scope?.08f:.16f;
 const float max_correction=align_assault?4.f:8.f;
 float errors[3]={0};
 for(unsigned i=0;i<3;i++){
  const float *axis=root+4*i;
  float length2=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
  if(!(length2>.25f && length2<9.f))return 0;
  out[i]=(delta[0]*axis[0]+delta[1]*axis[1]+delta[2]*axis[2])/length2;
  const float limit=scope?24.f:12.f;
  if(!(out[i]>=-limit && out[i]<=limit))return 0;
  if(adjust){
   for(unsigned j=0;j<3;j++)errors[i]+=(socket[12+j]-camera[12+j])*axis[j];
   errors[i]/=length2;
   if(errors[i]>-.12f && errors[i]<.12f)errors[i]=0.f;
   if(errors[i]>=-8.f && errors[i]<=8.f){
    const float cap=scope?.55f:.3f;
    float step=ac_clamp(errors[i]*.38f,-cap,cap);
    ac_anchor_adjust[i]=ac_clamp(ac_anchor_adjust[i]+step,-max_correction,max_correction);
   }
  }
  out[i]+=ac_anchor_adjust[i];
 }
 if(adjust && scope && (ac_anchor_samples==0 || ac_anchor_samples==12 || ac_anchor_samples==30)){
  float axis[16],dot=0.f,offset2=0.f;
  if(ac_amc_scope_pose(mod,scope,axis)){
   for(unsigned i=0;i<3;i++){
    float off=axis[12+i]-camera[12+i];
    offset2+=off*off;
    dot+=axis[4+i]*camera[4+i];
   }
  }
  api->log(mod,"EXOLAB SIGHT: muzzle=%d render=%d zoom=%.1f distance=%.3f axis=%.6f",
    muzzle,scope==__atomic_load_n(&ac_bore_ready,__ATOMIC_ACQUIRE),(double)ac_zoom_scope,
    (double)__builtin_sqrtf(offset2),(double)dot);
 }
 if(adjust && ++ac_anchor_samples<=4u)
  api->log(mod,"EXOLAB OPTICS: frame=%u authored cockpit point error %.2f/%.2f/%.2f m (chassis axes)",
                   frame,(double)errors[0],(double)errors[1],(double)errors[2]);
 return 1;
}

#include "core/ml_hsg_camera.h"
static HsgKick ac_hsg_kick;
static uint32_t ac_hsg_pending,ac_hsg_unit,ac_hsg_pulse;
void exolab_hsg_kick(uint32_t unit,unsigned side){
 if(unit && side<2){
  ac_hsg_unit=unit;
  ac_hsg_pending|=1u<<side;
 }
}

void exolab_camera_tick(HfMod *mod,uint32_t chassis,uint32_t unit,unsigned frame,
                        int blocked,int optics_down,int free_down,int wheel,
                        uint32_t left,uint32_t right,uint32_t scope,float dt){
 unsigned fired=ac_hsg_unit==unit?ac_hsg_pending:0;
 ac_hsg_pending=0;
 __atomic_store_n(&ac_hsg_pulse,0u,__ATOMIC_RELEASE);
 if(!unit || unit!=ac_seat || blocked || scope)ac_hsg_kick=(HsgKick){0};
 int optics_edge=optics_down&&!ac_optics_down;
 ac_optics_down=optics_down;
 if(unit!=ac_seat){
  ac_seat=unit;
  ac_optics=ac_missing_node=0;
  ac_zoom_distance=0.f;ac_zoom_optics=1.f;
  ac_reset_anchor(frame);
 }
 uintptr_t row=!blocked && frame>=1 && frame<=3?ac_active_record(mod,unit):0;
 if(free_down!=ac_free_key){
  ac_free_key=free_down;
  if(unit)HF_API(mod)->log(mod,"EXOLAB FREELOOK: key=%d frame=%u follow_view=%d blocked=%d",
                           free_down,frame,row!=0,blocked);
 }
 if(row!=ac_record)assault_camera_restore(mod);
 if(!row || (ac_record && ac_record!=row)){
  __atomic_store_n(&ac_optical_unit,0u,__ATOMIC_RELEASE);
  ac_set_freelook(mod,0,0,0,0);
  return;
 }
 if(!ac_record){
  if(!ac_begin(mod,row)){
   __atomic_store_n(&ac_optical_unit,0u,__ATOMIC_RELEASE);
   ac_set_freelook(mod,0,0,0,0);
   return;
  }
  if(ac_optics)ac_reset_anchor(frame);
 }
 if(scope!=ac_scope_socket){
  if(scope && !ac_scope_socket){
   float view[16],focal;
   if(exolab_utility_camera(mod,view,&focal))ac_scope_base_focal=focal;
  }
  __atomic_store_n(&ac_bore_ready,0,__ATOMIC_RELEASE);
  __atomic_store_n(&ac_scope_socket,scope,__ATOMIC_RELEASE);
  ac_zoom_scope=1.f;
  ac_reset_anchor(frame);
 }
 if(optics_edge && !scope){
  ac_optics=!ac_optics;
  ac_missing_node=0;
  ac_reset_anchor(frame);
 }
 float optical_offset[3];
 if((scope || ac_optics) && !ac_optics_offset(mod,unit,frame,scope,dt,optical_offset)){
  if(!ac_missing_node){
   HF_API(mod)->log(mod,"EXOLAB CAMERA: optics anchor unavailable frame=%u scope_unit=%u",frame,scope);
   ac_missing_node=1;
  }
  scope=0;ac_optics=0;
 }
 if(scope)ac_zoom_scope=ac_clamp(ac_zoom_scope+.5f*(float)wheel,1.f,8.f);
 else if(ac_optics)ac_zoom_optics=ac_clamp(ac_zoom_optics+.25f*(float)wheel,1.f,ac_default_optics_limit);
 else ac_zoom_distance=ac_clamp(ac_zoom_distance-.75f*(float)wheel,-3.f,7.f);

 float requested[AC_FIELDS];
 for(unsigned i=0;i<AC_FIELDS;i++)requested[i]=ac_value(ac_original[i]);
 if(scope || ac_optics){
  for(unsigned i=0;i<3;i++){
   requested[AC_DISTANCE+i]=.08f;
   requested[AC_OFFSET+i]=optical_offset[i];
   if(ac_lens_supported)requested[AC_FOV+i]/=scope?ac_zoom_scope:ac_zoom_optics;
  }
 }else{
  float assault=frame==3?1.75f:0.f;
  for(unsigned i=0;i<3;i++){
   if(ac_zoom_distance!=0.f || assault!=0.f)
    requested[AC_DISTANCE+i]=ac_clamp(requested[AC_DISTANCE+i]+assault+ac_zoom_distance,
                                      frame==3?3.5f:2.5f,28.f);
  }
  if(frame==3)requested[AC_OFFSET+2]+=1.5f;
 }
 int applied=ac_apply(mod,requested);
 float pulse=hsg_kick_step(&ac_hsg_kick,fired,dt,applied && unit && !scope && !blocked,
                            ac_optics?ac_zoom_optics:1.f);
 __atomic_store_n(&ac_hsg_pulse,ac_bits(pulse),__ATOMIC_RELEASE);
 __atomic_store_n(&ac_optical_unit,applied && ac_optics && !scope?unit:0u,__ATOMIC_RELEASE);
 __atomic_store_n(&ac_amc_unit,applied && scope?unit:0u,__ATOMIC_RELEASE);
 ac_set_freelook(mod,free_down,chassis,left,right);
}

static int ac_scope_axis(float out[3],const float a[3],const float b[3]){
 float squared=0.f;
 for(unsigned i=0;i<3;i++){out[i]=a[i]-b[i];squared+=out[i]*out[i];}
 if(!(squared>.0001f && squared<100.f))return 0;
 const float norm=1.f/__builtin_sqrtf(squared);
 for(unsigned i=0;i<3;i++)out[i]*=norm;
 return 1;
}

static int ac_amc_scope_pose(HfMod *mod,uint32_t scope,float view[16]){
 _Alignas(16) float barrel[16],muzzle[16],forward[3],right[3];
 const float zero[3]={0.f,0.f,0.f};
 const uint32_t muzzle_node=(uint32_t)(HF_API(mod)->resource_hash("muzzle")>>32);
 if(!exolab_rig_socket_pose(mod,scope,1771891094u,barrel) ||
    !exolab_rig_socket_pose(mod,scope,muzzle_node,muzzle) ||
    !ac_scope_axis(forward,muzzle+12,barrel+12))return 0;
 const float cross[3]={forward[1],-forward[0],0.f};
 if(!ac_scope_axis(right,cross,zero))return 0;
 /* The render camera and the bore now share a line at every zoom.
    Keep the native follow anchor and weapon transforms untouched. */
 for(unsigned i=0;i<3;i++){
  view[i]=right[i];view[4+i]=forward[i];view[12+i]=muzzle[12+i];
 }
 view[8]=right[1]*forward[2];
 view[9]=-right[0]*forward[2];
 view[10]=right[0]*forward[1]-right[1]*forward[0];
 view[3]=view[7]=view[11]=0.f;
 view[15]=1.f;
 return 1;
}

int exolab_amc_reticle_camera(HfMod *mod,uint32_t unit,float view[16],float *focal){
 const uint32_t scope=__atomic_load_n(&ac_scope_socket,__ATOMIC_ACQUIRE);
 if(!scope || !exolab_amc_scope_active(unit) || !ac_amc_scope_pose(mod,scope,view))return 0;
 *focal=ac_scope_base_focal*ac_zoom_scope;
 return 1;
}

static void ac_amc_camera_pose(void *camera,const float *pose,uint32_t flags){
 const uint32_t scope=__atomic_load_n(&ac_scope_socket,__ATOMIC_ACQUIRE);
 const uint32_t active=__atomic_load_n(&ac_amc_unit,__ATOMIC_ACQUIRE);
 _Alignas(16) float view[16];
 if(active && scope && (uintptr_t)camera==__atomic_load_n(&ac_amc_main_camera,__ATOMIC_ACQUIRE)){
  int valid=ac_amc_scope_pose(ac_mod,scope,view);
  if(valid)pose=view;
  __atomic_store_n(&ac_bore_ready,valid?scope:0,__ATOMIC_RELEASE);
 }
 float kick=ac_value(__atomic_load_n(&ac_hsg_pulse,__ATOMIC_ACQUIRE));
 if(!active && kick!=0.f && camera && pose &&
    (uintptr_t)camera==__atomic_load_n(&ac_amc_main_camera,__ATOMIC_ACQUIRE)){
  hsg_camera_pose(pose,view,kick);
  pose=view;
 }
 ac_amc_camera_next(camera,pose,flags);
}

static void assault_camera_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 const HfApi *api=HF_API(mod);
 size_t size=0;
 uintptr_t image=api->module_base("game.dll",&size);
 uint32_t pe,stamp,id[3];
 uintptr_t table=image+AC_PRESET_TABLE;
 if(!image || size!=0x4744000u || !api->write_u32_if ||
    !scout_read(mod,image+0x3c,&pe,4) || pe>0x1000 ||
    !scout_read(mod,image+pe+8,&stamp,4) || stamp!=0x6ab3b43fu){
  api->log(mod,"EXOLAB CAMERA: unsupported preset layout");
  return;
 }
 for(unsigned i=0;i<3;i++){
  if(!scout_read(mod,table+(32u+i)*AC_PRESET_STRIDE,&id[i],4) || id[i]!=32u+i){
   api->log(mod,"EXOLAB CAMERA: preset table validation failed");
   return;
  }
 }
 ac_table=table;
 ac_controller_slot=image+AC_CONTROLLER;
 ac_mod=mod;
 int camera_ok=hf_hook_CameraSetLocal(mod,ac_amc_camera_pose,&ac_amc_camera_next,0)==0;
 api->log(mod,"EXOLAB SIGHT: render hook=%d",camera_ok);
 int arms=hf_hook_TurretSettings(mod,ac_turret_settings,&ac_turret_next,0)==0;
 int chassis=hf_hook_RotationSettings(mod,ac_rotation_settings,&ac_rotation_next,0)==0;
 api->log(mod,"EXOLAB CAMERA: preset table verified; freelook hooks arms=%d chassis=%d",arms,chassis);
}

#endif
