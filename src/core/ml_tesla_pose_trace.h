#ifndef EXOLAB_TESLA_POSE_TRACE_H
#define EXOLAB_TESLA_POSE_TRACE_H

/* Track by local identity so a solo hull survives acquiring a network
   ID. The live descriptor is checked before every transform sample. */
static struct MlTeslaPoseTrace {
 uint64_t resource;
 uint32_t entity,unit;
 float next,burst_until,expires;
 unsigned samples;
} ml_tesla_pose_traces[64];
static uint32_t ml_tesla_pose_seat_hull;
static float ml_tesla_pose_poll;
static int ml_tesla_pose_mission;
int exolab_rig_root_pose(HfMod*,uint32_t,float[16]);

static void ml_tesla_pose_track(uint32_t hull,uint64_t resource){
 if(!hull || hull==UINT32_MAX || !resource)return;
 struct MlTeslaPoseTrace *free_slot=NULL;
 for(unsigned i=0;i<sizeof ml_tesla_pose_traces/sizeof *ml_tesla_pose_traces;i++){
  struct MlTeslaPoseTrace *trace=&ml_tesla_pose_traces[i];
  if(trace->entity==hull && trace->resource==resource)return;
  if(!free_slot && (!trace->entity || trace->expires<=ml_coop_clock))free_slot=trace;
 }
 if(free_slot)*free_slot=(struct MlTeslaPoseTrace){.entity=hull,.resource=resource,
                                                .expires=ml_coop_clock+5.f};
}

static void ml_tesla_pose_seat(uint32_t hull){
 __atomic_store_n(&ml_tesla_pose_seat_hull,hull,__ATOMIC_RELEASE);
}

static float ml_tesla_pose_dot(const float a[3],const float b[3]){
 return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

static int ml_tesla_pose_axes(const float pose[16],float axes[3][3]){
 if(pose[15]!=1.f)return 0;
 for(unsigned axis=0;axis<3;axis++){
  const float *row=pose+4*axis;
  const float length2=ml_tesla_pose_dot(row,row);
  if(!(length2>.0001f && length2<10000.f))return 0;
  const float scale=1.f/__builtin_sqrtf(length2);
  for(unsigned i=0;i<3;i++)axes[axis][i]=row[i]*scale;
 }
 return 1;
}

static int ml_tesla_pose_relative(const float pose[16],const float hull[3][3],float result[6]){
 float axes[3][3];
 if(!ml_tesla_pose_axes(pose,axes))return 0;
 for(unsigned i=0;i<3;i++){
  result[i]=ml_tesla_pose_dot(axes[1],hull[i]);
  result[3+i]=ml_tesla_pose_dot(axes[2],hull[i]);
 }
 return 1;
}

static void ml_tesla_pose_sample(HfMod *mod,const MlTurretEntity *hull,
                                  const MlTurretEntity *arm,unsigned side,uint32_t socket,
                                  const float hull_axes[3][3],uint32_t pilot,unsigned sample){
 _Alignas(16) float pose[16];
 float mount[6]={0},root[6]={0},muzzle[6]={0};
 const int mount_ok=socket && exolab_rig_socket_pose(mod,hull->unit,socket,pose) &&
                    ml_tesla_pose_relative(pose,hull_axes,mount);
 const int root_ok=exolab_rig_root_pose(mod,arm->unit,pose) && ml_tesla_pose_relative(pose,hull_axes,root);
 const int muzzle_ok=exolab_rig_socket_pose(mod,arm->unit,0x2c8ece2bu,pose) &&
                     ml_tesla_pose_relative(pose,hull_axes,muzzle);
 HfFn_EntityToNetwork network_of=hf_fn_EntityToNetwork(mod);
 const uint32_t network=network_of?network_of(hull->entity):hull->network;
 const uint32_t arm_network=network_of?network_of(arm->entity):arm->network;
 HF_API(mod)->log(mod,"EXOLAB TESLA POSE: t=%.2f sample=%u role=%s view=%s hull=%u/%u net=%u "
  "side=%s arm=%u/%u arm_net=%u valid=%d%d%d "
  "mount=%.3f,%.3f,%.3f/%.3f,%.3f,%.3f root=%.3f,%.3f,%.3f/%.3f,%.3f,%.3f "
  "muzzle=%.3f,%.3f,%.3f/%.3f,%.3f,%.3f",
  (double)ml_coop_clock,sample,ml_coop_role==HF_SESSION_HOST?"host":
  ml_coop_role==HF_SESSION_JOINER?"client":"solo",
  pilot==hull->entity?"pilot":"observer",hull->entity,hull->unit,network,
  side?"right":"left",arm->entity,arm->unit,arm_network,mount_ok,root_ok,muzzle_ok,
  (double)mount[0],(double)mount[1],(double)mount[2],(double)mount[3],(double)mount[4],(double)mount[5],
  (double)root[0],(double)root[1],(double)root[2],(double)root[3],(double)root[4],(double)root[5],
  (double)muzzle[0],(double)muzzle[1],(double)muzzle[2],(double)muzzle[3],(double)muzzle[4],(double)muzzle[5]);
}

static void ml_tesla_pose_tick(HfMod *mod,uint32_t state,uint32_t pilot){
 if(state!=HF_STATE_MISSION){
  if(ml_tesla_pose_mission){
   __builtin_memset(ml_tesla_pose_traces,0,sizeof ml_tesla_pose_traces);
   __atomic_store_n(&ml_tesla_pose_seat_hull,0u,__ATOMIC_RELEASE);
   ml_tesla_pose_poll=0.f;
   ml_tesla_pose_mission=0;
  }
  return;
 }
 ml_tesla_pose_mission=1;
 const uint32_t seat=__atomic_exchange_n(&ml_tesla_pose_seat_hull,0u,__ATOMIC_ACQ_REL);
 const float now=ml_coop_clock;
 if(!seat && now<ml_tesla_pose_poll)return;
 ml_tesla_pose_poll=now+.10f;
 const HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 MlTurretEntity occupant;
 if(ml_turret_describe(mod,lookup,seat?seat:pilot,&occupant) && exolab_chassis_frame(occupant.resource))
  ml_tesla_pose_track(occupant.entity,occupant.resource);
 for(unsigned i=0;i<sizeof ml_tesla_pose_traces/sizeof *ml_tesla_pose_traces;i++){
  struct MlTeslaPoseTrace *trace=&ml_tesla_pose_traces[i];
  MlTurretEntity hull;
  if(!ml_turret_describe(mod,lookup,trace->entity,&hull) || !hull.unit || hull.resource!=trace->resource)
   continue;
  trace->expires=now+5.f;
  if(trace->unit!=hull.unit)
   *trace=(struct MlTeslaPoseTrace){.entity=hull.entity,.unit=hull.unit,.resource=hull.resource,
                                   .burst_until=now+12.f,.expires=now+5.f};
  if(seat==hull.entity){trace->next=now;trace->burst_until=now+12.f;}
  if(now<trace->next || trace->samples>=1200u)continue;
  trace->next=now+(now<trace->burst_until?.10f:1.f);
  uint32_t children[5]={0};
  if(!ml_turret_mount_children(mod,hull.entity,children))continue;
  MlTurretEntity arms[2];
  unsigned mask=0;
  for(unsigned side=0;side<2;side++)
   if(ml_turret_describe(mod,lookup,children[side],&arms[side]) && arms[side].unit &&
      ml_expansion_feed(arms[side].resource)==MLA_TESLA_FEED)mask|=1u<<side;
  if(!mask)continue;
  _Alignas(16) float pose[16];
  float axes[3][3];
  if(!exolab_rig_root_pose(mod,hull.unit,pose) || !ml_tesla_pose_axes(pose,axes))continue;
  const HfMount *mount=hf_record(mod,hull.resource,HfMount);
  trace->samples++;
  for(unsigned side=0;side<2;side++)if(mask&(1u<<side)){
   const uint32_t socket=mount?(side?mount->slot1_attach_node:mount->slot0_attach_node):0;
   ml_tesla_pose_sample(mod,&hull,&arms[side],side,socket,axes,pilot,trace->samples);
  }
 }
}

#endif
