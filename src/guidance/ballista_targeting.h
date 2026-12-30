#ifndef EXOLAB_BALLISTA_TARGETING_H
#define EXOLAB_BALLISTA_TARGETING_H
int exolab_utility_camera(HfMod*,float[16],float*);

static int sl_aim(HfMod *mod,uint32_t weapon,float origin[3],float dir[3]){
 SlEntity gun;uintptr_t manager,rows;uint32_t index;float target[3];
 if(!sl_position||!sl_descriptor(mod,weapon,&gun)||!gun.unit||
  !sl_ptr(mod,sl_game+0x3326CE0,&manager)||!sl_lookup(mod,manager+0x30,weapon,&index)||index>0xFFFFF||
  !sl_ptr(mod,manager+0x58,&rows)||HF_API(mod)->read(rows+(uintptr_t)index*0x3F0,target,12))return 0;
 const float *pos=sl_position(gun.unit,0);
 if(!pos||HF_API(mod)->read((uintptr_t)pos,origin,12))return 0;
 float d2=0;
 for(unsigned i=0;i<3;i++){if(!sl_valid(origin[i])||!sl_valid(target[i]))return 0;dir[i]=target[i]-origin[i];d2+=dir[i]*dir[i];}
 if(d2<0.0001f)return 0;
 float inv=1.f/sl_sqrt(d2);for(unsigned i=0;i<3;i++)dir[i]*=inv;
 return 1;
}
static int sl_target_for(HfMod *mod,uint32_t id,uint32_t avatar,float *out){
 SlEntity d;uintptr_t health,rows;uint32_t i;int32_t hp;uint32_t life;
 if(!id||!sl_descriptor(mod,id,&d)||id==avatar||!d.unit||d.network>=0x7FFF||
  !sl_ptr(mod,sl_game+0x3326688,&health)||!sl_lookup(mod,health+0x1030,id,&i)||i>0xFFFFF||
  !sl_ptr(mod,health+0x1058,&rows)||
  HF_API(mod)->read(rows+(uintptr_t)i*0x1B8+0x14,&hp,4)||
  HF_API(mod)->read(rows+(uintptr_t)i*0x1B8+0x19C,&life,4)||hp<=0||life>=2)return 0;
 uint32_t theirs=0,ours=0;
 if(!sl_faction(mod,avatar,&ours)||!sl_faction(mod,id,&theirs)||(ours&theirs))return 0;
 const float *pos=sl_position?sl_position(d.unit,0):NULL;
 if(!pos||HF_API(mod)->read((uintptr_t)pos,out,12))return 0;
 for(unsigned j=0;j<3;j++)if(!sl_valid(out[j]))return 0;
 out[2]+=2.f;
 return 1;
}
static int sl_valid_target(HfMod *mod,uint32_t id,float *out){
 return sl_target_for(mod,id,sl_avatar,out);
}
static int sl_chassis_aim(HfMod *mod,uint32_t chassis,float origin[3],float direction[3]){
 if(!sl_game || !sl_position || !chassis)return 0;
 const HfApi *api=HF_API(mod);
 HfMountManager *mounts=hf_global_MountManager(mod);
 uintptr_t rows;
 uint32_t index,arms[2];
 if(!mounts || !sl_lookup(mod,(uintptr_t)mounts+0x20,chassis,&index) ||
    api->read((uintptr_t)&mounts->records,&rows,sizeof rows) || !rows ||
    api->read(rows+24ull*index,arms,sizeof arms))return 0;
 return sl_aim(mod,arms[0],origin,direction)||sl_aim(mod,arms[1],origin,direction);
}
int exolab_utility_aim(HfMod *mod,uint32_t chassis,float attachment[3],float direction[3]){
 float gun[3],aim[3],view[16],focal;
 if(exolab_utility_camera(mod,view,&focal)){
  for(int i=0;i<3;i++){gun[i]=view[12+i];aim[i]=view[4+i];}
 }else if(!sl_chassis_aim(mod,chassis,gun,aim))return 0;
 float mag2=0.f;
 for(int i=0;i<3;i++){direction[i]=gun[i]+90.f*aim[i]-attachment[i];mag2+=direction[i]*direction[i];}
 if(!(mag2>1.f && mag2<30000.f))return 0;
 float mag=sl_sqrt(mag2);
 for(int i=0;i<3;i++)direction[i]/=mag;
 return 1;
}
unsigned exolab_seer_scan(HfMod *mod,uint32_t chassis,uint32_t unit,uint32_t markers[10]){
 if(!sl_native_los_ready || !unit)return 0;
 const HfApi *api=HF_API(mod);
 float view[16],focal;
 uint32_t avatar=sl_local_avatar(mod),count;
 uintptr_t health,rows;
 if(!avatar || !exolab_utility_camera(mod,view,&focal) ||
    !sl_ptr(mod,sl_game+0x3326688,&health) || api->read(health+0x1020,&count,4) ||
    count>20000 || !sl_ptr(mod,health+0x1048,&rows))return 0;
 (void)chassis;
 const float *right=view,*f=view+4,*up=view+8,*origin=view+12;
 struct {uint32_t entity,marker;float xyz[3],rank;} candidates[24];
 unsigned used=0;
 for(uint32_t i=0;i<count&&i<6000;i++){
  uintptr_t ptr;SlEntity target;float xyz[3];
  if(!sl_ptr(mod,rows+(uintptr_t)i*8,&ptr)||api->read(ptr,&target,sizeof target)||
     !sl_target_for(mod,target.entity,avatar,xyz))continue;
  float length2=0,front=0,side=0,high=0;
  for(int k=0;k<3;k++){
   float value=xyz[k]-origin[k];
   length2+=value*value;front+=value*f[k];side+=value*right[k];high+=value*up[k];
  }
  if(length2>22500.f || front<2.f)continue;
  float x=.5f+.5f*focal*side/front,y=.5f-focal*high/front;
  if(x<.06f||x>.94f||y<.05f||y>.95f)continue;
  float rank=side*side/front/front+high*high/front/front+length2/225000.f;
  unsigned j=used;
  while(j && candidates[j-1].rank>rank)j--;
  if(j>=24)continue;
  if(used<24)used++;
  for(unsigned k=used-1;k>j;k--)candidates[k]=candidates[k-1];
  candidates[j].entity=target.entity;candidates[j].rank=rank;
  unsigned heavy=sl_target_class(mod,target.resource)==SL_PROFILE_HEAVY;
  candidates[j].marker=(uint32_t)(x*65535.f)|((uint32_t)(y*16383.f)<<16)|(heavy<<31);
  for(int k=0;k<3;k++)candidates[j].xyz[k]=xyz[k];
 }
 unsigned marks=0;
 unsigned old_budget=sl_native_los_budget;
 uint32_t old_suit=sl_suit_unit;
 sl_suit_unit=unit;sl_native_los_budget=48;
 uint32_t behind_cover[10];
 unsigned covered=0;
 for(unsigned i=0;i<used && marks<10;i++){
  int sight=sl_native_los_clear(mod,origin,candidates[i].xyz,candidates[i].entity,0,NULL);
  if(sight==1)markers[marks++]=candidates[i].marker;
  if(sight==0 && covered<10)behind_cover[covered++]=candidates[i].marker|(1u<<30);
  if(sight==-2)break;
 }
 for(unsigned i=0;i<covered && marks<10;i++)markers[marks++]=behind_cover[i];
 sl_suit_unit=old_suit;sl_native_los_budget=old_budget;
 return marks;
}
int exolab_utility_repulse(HfMod *mod,uint32_t chassis,const float origin[3]){
 const HfApi *api=HF_API(mod);
 if(!sl_game || !sl_position || !api->apply_status)return 0;
 uint32_t avatar=sl_local_avatar(mod),ours=0,count;
 uintptr_t health,rows;
 if(!sl_faction(mod,chassis,&ours) && (!avatar || !sl_faction(mod,avatar,&ours)))return 0;
 if(!sl_ptr(mod,sl_game+0x3326688,&health) ||
    api->read(health+0x1020,&count,4) || count>20000 || !sl_ptr(mod,health+0x1048,&rows))return 0;
 unsigned attempted=0,accepted=0;
 for(uint32_t i=0;i<count&&i<6000;i++){
  uintptr_t ptr;
  SlEntity target;
  float position[3];
  if(!sl_ptr(mod,rows+(uintptr_t)i*8,&ptr)||api->read(ptr,&target,sizeof target)||
     !target.entity || target.entity==chassis || target.entity==avatar || !target.unit ||
     !(target.flags&1))continue;
  const float *pos=sl_position(target.unit,0);
  if(!pos || api->read((uintptr_t)pos,position,sizeof position))continue;
  float distance2=0;
  for(int k=0;k<3;k++){float delta=position[k]-origin[k];distance2+=delta*delta;}
  if(!(distance2<=64.f))continue;
  int32_t hp=0;uint32_t life=0,theirs=0;uintptr_t records;
  if(!sl_ptr(mod,health+0x1058,&records) ||
     api->read(records+0x1b8ull*i+0x14,&hp,4) ||
     api->read(records+0x1b8ull*i+0x19c,&life,4) ||
     hp<=0 || life>=2 || !sl_faction(mod,target.entity,&theirs) || (ours&theirs))continue;
  attempted++;
  int status=api->apply_status(mod,target.entity,HF_STATUS_STUN_LARGE,100.f);
  if(status==HF_ACT_DONE || status==HF_ACT_REQUESTED || status==HF_ACT_QUEUED)accepted++;
 }
 api->log(mod,"EXOLAB REPULSOR: chassis=%u hostiles=%u accepted=%u",chassis,attempted,accepted);
 return !attempted || accepted;
}
/* A *supplemental* upper-body trace is accepted only when its first real
 * obstructing physics hit belongs to the target unit. A ray passing through
 * empty sky over a ridge is NOT proof of visibility. Root LOS retains the
 * original v0.6.4 semantics and all external-provider / test-box behavior.
 * Heights are conservative hypotheses, not actual render-mesh bounds. */
static int sl_body_sample_visible(HfMod *mod,const float muzzle[3],const float sample[3],uint32_t entity,float actual_hit[3]){
 if(!sl_native_los_ready||sl_los_provider||(sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION))return 0;
 if(sl_los_test_enabled&&sl_segment_hits_box(muzzle,sample,sl_los_test_min,sl_los_test_max))return 0;
 float end[3],delta[3],dist2=0.f;
 for(int k=0;k<3;k++){delta[k]=sample[k]-muzzle[k];dist2+=delta[k]*delta[k];}
 if(!(dist2>0.01f))return 0;
 float dist=sl_sqrt(dist2),extension=5.0f;
 if(dist+extension>sl_config_range+22.f)extension=2.f;
 for(int k=0;k<3;k++)end[k]=sample[k]+delta[k]*(extension/dist);
 sl_body_sample_attempts++;
 int result=sl_native_los_clear(mod,muzzle,end,entity,1,actual_hit);
 if(result==1){
  sl_body_sample_successes++;
  if(sl_verbose_telemetry&&(sl_body_sample_log_count++<20 || sl_age>=sl_body_miss_next_log)){
   sl_body_miss_next_log=sl_age+3.0f;
   HF_API(mod)->log(mod,
   "BALLISTA LOS BODY: target=%u hit=(%.2f,%.2f,%.2f) sample_z=%.2f hits=%u attempts=%u [target-actor VERIFIED]",
   entity,(double)actual_hit[0],(double)actual_hit[1],(double)actual_hit[2],
   (double)sample[2],sl_body_sample_successes,sl_body_sample_attempts);
  }
  return 1;
 }
 return 0;
}
/* v0.6.6: choose candidate sightlines by how closely their POSSIBLE body
 * intersects the aiming cone, not native entity iteration order. We still
 * need a VERIFIED physics ray before any upper-body point is usable. */
#define BALLISTA_MAX_LOS_CANDIDATES 6
#define BALLISTA_AIM_FORWARD_MARGIN_M 18.f
typedef struct SlAimCandidate {
 uint32_t entity;
 float xyz[3],distance,root_dot,potential;
} SlAimCandidate;
static float sl_body_dot(const float origin[3],const float forward[3],const float sample[3]){
 float v[3],d2=0.f,dot=0.f;
 for(int k=0;k<3;k++){v[k]=sample[k]-origin[k];d2+=v[k]*v[k];}
 if(d2<=0.01f)return -2.f;
 float len=sl_sqrt(d2);
 for(int k=0;k<3;k++)dot+=forward[k]*v[k]/len;
 return dot;
}
/* Multi-contact scans use the same ranked shortlist and sightline checks. */
static uint32_t sl_choose_contacts(HfMod *mod,uint32_t arm,float *range,
                                   SlAimCandidate *contacts,unsigned *found){
 float origin[3],forward[3],best=-1.f;uintptr_t health,records;uint32_t num=0,best_id=0;
 SlAimCandidate candidates[BALLISTA_MAX_LOS_CANDIDATES];unsigned count=0;
 float selected_offset[3]={0.f,0.f,0.f};
 float best_body_offset[3]={0.f,0.f,0.f};int best_contact=0;
 *range=0.f;
 if(found)*found=0;
 if(!sl_aim(mod,arm,origin,forward)||!sl_ptr(mod,sl_game+0x3326688,&health)||
  HF_API(mod)->read(health+0x1020,&num,4)||num>20000||!sl_ptr(mod,health+0x1048,&records))return 0;
 /* No Havok calls in this pass; shortlist in crosshair priority order. */
 for(uint32_t i=0;i<num&&i<6000;i++){
  uintptr_t ptr;SlEntity d;float xyz[3],vec[3],distance2=0.f;
  if(!sl_ptr(mod,records+(uintptr_t)i*8,&ptr)||HF_API(mod)->read(ptr,&d,sizeof d)||
   !sl_valid_target(mod,d.entity,xyz)||(!contacts && !sl_profile_accepts(mod,d.resource)))continue;
  for(int k=0;k<3;k++){vec[k]=xyz[k]-origin[k];distance2+=vec[k]*vec[k];}
  if(distance2<SL_MIN_RANGE*SL_MIN_RANGE||distance2>sl_config_range*sl_config_range)continue;
  float dist=sl_sqrt(distance2),dot=0.f;
  for(int k=0;k<3;k++)dot+=forward[k]*vec[k]/dist;
  /* A high torso can lie under the reticle even if its root is far below it.
   * Check hypothetical silhouette heights cheaply before any native calls. */
  float potential=dot;
  if(sl_native_los_ready&&!sl_los_provider&&!(sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION)){
   if(dot<0.70f)continue; /* reject targets beyond ~45 degrees off-axis */
   float samples[BALLISTA_BODY_SAMPLES][3];
   ballista_body_make_samples(xyz,origin,samples);
   for(unsigned k=0;k<BALLISTA_BODY_SAMPLES;k++){
    float a=sl_body_dot(origin,forward,samples[k]);
    if(a>potential)potential=a;
   }
  }
  /* The fixed sample lattice is only a guess. A rendered torso can still
   * lie precisely under the crosshair BETWEEN all samples. Admit a candidate
   * whose coarse upright collision capsule intersects the aim ray; the real
   * Havok target-UNIT hit is still mandatory before it may be selected. */
  if(potential<SL_COS_CONE && sl_native_los_ready&&!sl_los_provider&&
     !(sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION)){
   float mid[3]={xyz[0],xyz[1],xyz[2]+10.f},proj=0.f,ray2=0.f;
   for(int k=0;k<3;k++){float delta=mid[k]-origin[k];proj+=delta*forward[k];ray2+=delta*delta;}
   float nearest2=ray2-proj*proj;
   if(proj>1.f&&proj<=sl_config_range+23.f&&nearest2<=14.f*14.f)
    potential=SL_COS_CONE+0.00001f;
  }
  if(potential<SL_COS_CONE)continue;
  /* Favor an existing lock slightly to reduce rapid candidate switching. */
  float priority=potential+(d.entity==sl_target?0.014f:0.f);
  unsigned insert=0;
  while(insert<count &&
   candidates[insert].potential+(candidates[insert].entity==sl_target?0.014f:0.f)>=priority)insert++;
  if(insert>=BALLISTA_MAX_LOS_CANDIDATES)continue;
  if(count<BALLISTA_MAX_LOS_CANDIDATES)count++;
  for(unsigned k=count-1;k>insert;k--)candidates[k]=candidates[k-1];
  SlAimCandidate c={0};c.entity=d.entity;c.distance=dist;c.root_dot=dot;c.potential=potential;
  for(int k=0;k<3;k++)c.xyz[k]=xyz[k];
  candidates[insert]=c;
 }
 /* Native raycasts are now reserved for the best aiming candidates rather
  * than the arbitrary order of the engine's entity list. */
 for(unsigned idx=0;idx<count;idx++){
  const SlAimCandidate *c=&candidates[idx];
  float visible[3]={c->xyz[0],c->xyz[1],c->xyz[2]},chosen_dot=-2.f;
  int seen=0,body_contact=0;
  if(c->root_dot>=SL_COS_CONE && sl_line_clear(mod,origin,c->xyz,c->entity)){
   seen=1;chosen_dot=c->root_dot;
  }
  /* Cached hit re-trace: a previous contact point is a PROBE LOCATION,
   * never proof of visibility. Handles moving or partially exposed bodies. */
  if(!seen && sl_last_body_contact_entity==c->entity && sl_native_los_budget){
   float probe[3],hit[3];
   for(int k=0;k<3;k++)probe[k]=c->xyz[k]+sl_last_body_contact_offset[k];
   float angle=sl_body_dot(origin,forward,probe);
   if(angle>=SL_COS_CONE&&sl_body_sample_visible(mod,origin,probe,c->entity,hit)){
    seen=1;body_contact=1;chosen_dot=angle;
    for(int k=0;k<3;k++)visible[k]=hit[k];
   }
  }
  /* Aim-aligned ray: unlike fixed-height guesses, tests the precise
   * direction the player is pointing through the target's visible body. */
  if(!seen&&sl_native_los_ready&&!sl_los_provider&&sl_native_los_budget&&
     !(sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION)){
   float probe[3],hit[3];
   float len=c->distance+BALLISTA_AIM_FORWARD_MARGIN_M;
   for(int k=0;k<3;k++)probe[k]=origin[k]+forward[k]*len;
   if(sl_body_sample_visible(mod,origin,probe,c->entity,hit)){
    /* Reject a physically unassociated hit very far beyond the target root. */
    float separation2=0.f;
    for(int k=0;k<3;k++){float delta=hit[k]-c->xyz[k];separation2+=delta*delta;}
    if(separation2<=28.f*28.f){
     seen=1;body_contact=1;chosen_dot=1.f;
     for(int k=0;k<3;k++)visible[k]=hit[k];
    }
   }
  }
  if(!seen&&sl_native_los_ready&&!sl_los_provider&&sl_native_los_budget&&
     !(sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION)){
   float samples[BALLISTA_BODY_SAMPLES][3];
   ballista_body_make_samples(c->xyz,origin,samples);
   for(unsigned n=0;n<BALLISTA_BODY_SAMPLES&&sl_native_los_budget;n++){
    float angle=sl_body_dot(origin,forward,samples[n]),hit[3];
    if(angle<SL_COS_CONE)continue;
    if(!sl_body_sample_visible(mod,origin,samples[n],c->entity,hit))continue;
    seen=1;body_contact=1;chosen_dot=angle;
    for(int k=0;k<3;k++)visible[k]=hit[k];
    break;
   }
  }
  if(!seen)continue;
  if(contacts){
   SlAimCandidate *contact=&contacts[(*found)++];
   *contact=*c;
   for(unsigned k=0;k<3;k++)contact->xyz[k]=visible[k];
   continue;
  }
  float score=chosen_dot+(c->entity==sl_target?0.014f:0.f);
  if(score>best){
   best=score;best_id=c->entity;*range=c->distance;best_contact=body_contact;
   for(int k=0;k<3;k++){
    selected_offset[k]=visible[k]-c->xyz[k];
    best_body_offset[k]=visible[k]-c->xyz[k];
   }
  }
  /* A direct crosshair-to-collider hit is maximal alignment; no other
   * candidate can win unless it was already locked. */
  if(best>=1.014f)break;
 }
 if(contacts)return 0;
 sl_visible_offset_entity=best_id;
 for(int k=0;k<3;k++)sl_visible_target_offset[k]=selected_offset[k];
 if(sl_verbose_telemetry&&!best_id&&count&&sl_age>=sl_scan_report_next_log){
  sl_scan_report_next_log=sl_age+4.f;
  HF_API(mod)->log(mod,
   "BALLISTA LOS SCAN: no target; shortlisted=%u first=%u potential=%.4f used_queries=%u remaining_budget=%u (candidate collision/cover not visible)",
   count,candidates[0].entity,(double)candidates[0].potential,
   (unsigned)(48-sl_native_los_budget),sl_native_los_budget);
 }
 if(best_id&&best_contact){
  sl_last_body_contact_entity=best_id;
  for(int k=0;k<3;k++)sl_last_body_contact_offset[k]=best_body_offset[k];
 }else if(!best_id){
  /* Keep previous sample briefly only as a hint if the enemy returns. */
 }
 return best_id;
}
static uint32_t sl_choose_target(HfMod *mod,uint32_t arm,float *range){
 return sl_choose_contacts(mod,arm,range,NULL,NULL);
}

#endif
