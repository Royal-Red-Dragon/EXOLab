#ifndef EXOLAB_ML_HIVE_TRACE_H
#define EXOLAB_ML_HIVE_TRACE_H

static int ml_smoke_read_node(HfMod *mod,uint32_t unit,int32_t node,float out[3]);
static int ml_hive_requesting_spawn;
typedef struct MlHivePoseTrace {
 uint32_t entity,unit;
 unsigned launches,sample;
 float age,initial[3];
 int initial_valid;
} MlHivePoseTrace;
static MlHivePoseTrace ml_hive_pose_trace[2];

static void ml_hive_trace_reset(void){
 __builtin_memset(ml_hive_pose_trace,0,sizeof ml_hive_pose_trace);
}

static void ml_hive_trace_spawn(HfMod *mod,const HfSpawnEvent *event,void *user){
 (void)user;
 const HfApi *api=HF_API(mod);
 if(!event || event->resource!=HF_ENTITY_G50_SEEKER || !event->entity ||
    event->authority!=1 || ml_coop_role!=HF_SESSION_SOLO ||
    !api->build_id || !ml_equal(api->build_id(),"25480438") ||
    api->game_state(mod)!=HF_STATE_MISSION)return;
 const unsigned path=ml_hive_requesting_spawn!=0;
 MlHivePoseTrace *trace=&ml_hive_pose_trace[path];
 if(trace->entity || trace->launches>=2)return;
 *trace=(MlHivePoseTrace){.entity=event->entity,.launches=trace->launches+1};
}

static void ml_hive_trace_tick(HfMod *mod,float dt){
 static const float samples[]={0.f,.10f,.30f,.38f,.44f,.48f,.52f,.60f,.68f,.72f,.76f,.80f,1.00f};
 if(!(dt>0.f && dt<=.3f))return;
 for(unsigned path=0;path<2;path++){
  MlHivePoseTrace *trace=&ml_hive_pose_trace[path];
  if(!trace->entity)continue;
  if(ml_coop_role!=HF_SESSION_SOLO){trace->entity=0;continue;}
  trace->age+=dt;
  if(trace->age<samples[trace->sample])continue;
  MlCombatOwner owner;
  float point[3]={0},distance=0.f;
  int valid=ml_combat_owner(mod,trace->entity,&owner) && owner.resource==HF_ENTITY_G50_SEEKER &&
            owner.unit && (!trace->unit || trace->unit==owner.unit) &&
            ml_smoke_read_node(mod,owner.unit,0,point);
  if(valid){
   trace->unit=owner.unit;
   if(!trace->initial_valid){
    for(unsigned i=0;i<3;i++)trace->initial[i]=point[i];
    trace->initial_valid=1;
   }
   for(unsigned i=0;i<3;i++){
    float delta=point[i]-trace->initial[i];
    distance+=delta*delta;
   }
  }
  HF_API(mod)->log(mod,"EXOLAB HIVE POSE: path=%s entity=%u ms=%u valid=%d pos=(%.3f,%.3f,%.3f) displacement=%.3f",
                   path?"hive":"native",trace->entity,(unsigned)(trace->age*1000.f),
                   valid,point[0],point[1],point[2],__builtin_sqrtf(distance));
  /* Use one current pose when a slow frame crosses several sample times. */
  do{++trace->sample;}while(trace->sample<sizeof samples/sizeof samples[0] &&
                             trace->age>=samples[trace->sample]);
  if(trace->sample==sizeof samples/sizeof samples[0])trace->entity=0;
 }
}
#endif
