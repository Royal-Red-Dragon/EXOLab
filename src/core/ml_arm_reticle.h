#ifndef EXOLAB_ML_ARM_RETICLE_H
#define EXOLAB_ML_ARM_RETICLE_H

int exolab_rig_socket_pose(HfMod*,uint32_t,uint32_t,float[16]);
int exolab_utility_camera(HfMod*,float[16],float*);
int exolab_amc_scope_active(uint32_t);
int exolab_amc_reticle_camera(HfMod*,uint32_t,float[16],float*);
void exolab_arm_camera_use(int);
uint64_t exolab_muzzle_marker_at_depth(HfMod*,const float[3],const float[3],const float[16],float,const uint32_t[5],float);
int exolab_reticle_hit(HfMod*,const float[3],const float[3],float,const uint32_t[5],float[3],float*);
int exolab_reticle_hit_unit(HfMod*,const float[3],const float[3],float,const uint32_t[5],float[3],float*,uint32_t*);
int exolab_reticle_world(HfMod*);
int exolab_reticle_world_hit(uint32_t,const float[3],const float[3],float,const uint32_t[5],float[3],float*,uint32_t*);
float sqrtf(float);

static uint64_t ml_arm_reticles[2];
static uint32_t ml_howitzer_ranges[2];
static float ml_arm_reticle_interval;
static unsigned ml_howitzer_range_interval;
static uint32_t ml_arm_reticle_unit;

static void ml_arm_reticle_clear(void){
 for(unsigned side=0;side<2;side++){
  __atomic_store_n(&ml_arm_reticles[side],0,__ATOMIC_RELEASE);
  __atomic_store_n(&ml_howitzer_ranges[side],0,__ATOMIC_RELEASE);
 }
 ml_howitzer_range_interval=0;
}

static int ml_arm_muzzle(HfMod *mod,const MlCombatOwner *arm,float pose[16]){
 const HfProjectileWeapon *weapon=hf_record(mod,arm->resource,HfProjectileWeapon);
 const uint32_t rocket_muzzle=ml_expansion_feed(arm->resource)==MLA_MICRO_ROCKET_FEED?0x51c7f869u:0u; /* muzzle_01 */
 const uint32_t nodes[]={weapon?weapon->fire_node:0u,rocket_muzzle,0x57520abfu,0x2c8ece2bu};
 for(unsigned i=0;i<sizeof nodes/sizeof *nodes;i++)
  if(nodes[i] && exolab_rig_socket_pose(mod,arm->unit,nodes[i],pose) && pose[15]==1.f)return 1;
 return 0;
}

/* Zero is hidden, UINT32_MAX is unavailable, and a distance is stored as metres plus one. */
static uint32_t ml_howitzer_impact_range(HfMod *mod,const MlCombatOwner *arm,const float pose[16],const uint32_t own[5]){
 const HfApi *api=HF_API(mod);
 const HfProjectileWeapon *weapon=hf_record(mod,arm->resource,HfProjectileWeapon);
 const uintptr_t row=weapon && weapon->projectile==ml_howitzer_round && ml_howitzer_round?
                     api->projectile_row(ml_howitzer_round):0;
 HfProjectileSettings shell;
 if(!row || api->read(row,&shell,sizeof shell) || shell.type!=ml_howitzer_round)return UINT32_MAX;
 const float speed=shell.velocity*weapon->speed_multiplier;
 const float gravity=9.81f*shell.gravity;
 const float *origin=pose+12,*forward=pose+4;
 const float norm=sqrtf(forward[0]*forward[0]+forward[1]*forward[1]+forward[2]*forward[2]);
 if(!(speed>0.f && speed<1000.f && gravity>0.f && gravity<100.f &&
      norm>.01f && norm<100.f && shell.lifetime>0.f))return UINT32_MAX;
 const float lifetime=shell.lifetime<15.f?shell.lifetime:15.f;
 const float velocity[]={speed*forward[0]/norm,speed*forward[1]/norm,speed*forward[2]/norm};
 float start[]={origin[0],origin[1],origin[2]};
 /* Every segment is queried synchronously on the same game thread. */
 const int world=exolab_reticle_world(mod);
 if(world<0)return UINT32_MAX;
 for(float time=0.f;time<lifetime;){
  time+=time<1.5f?.10f:.18f;
  if(time>lifetime)time=lifetime;
  const float end[]={origin[0]+velocity[0]*time,
                     origin[1]+velocity[1]*time,
                     origin[2]+velocity[2]*time-.5f*gravity*time*time};
  float direction[]={end[0]-start[0],end[1]-start[1],end[2]-start[2]};
  const float length=sqrtf(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
  if(length>.03f){
   for(unsigned axis=0;axis<3;axis++)direction[axis]/=length;
   float hit[3];
   const int result=exolab_reticle_world_hit((uint32_t)world,start,direction,length,own,hit,NULL,NULL);
   if(result<0)return UINT32_MAX;
   if(result>0){
    const float dx=hit[0]-origin[0],dy=hit[1]-origin[1];
    return (uint32_t)(sqrtf(dx*dx+dy*dy)+.5f)+1u;
   }
  }
  for(unsigned axis=0;axis<3;axis++)start[axis]=end[axis];
 }
 return UINT32_MAX;
}

static void ml_arm_reticle_tick(HfMod *mod,const MlSnapshot *pilot,int active,float dt){
 exolab_arm_camera_use(active);
 if(!active && !ml_arm_reticle_unit)return;
 if(!active || pilot->unit!=ml_arm_reticle_unit){
  ml_arm_reticle_clear();
  ml_arm_reticle_interval=0.f;
  ml_arm_reticle_unit=active?pilot->unit:0;
 }
 if(!active)return;
 ml_arm_reticle_interval-=dt;
 if(ml_arm_reticle_interval>0.f)return;
 ml_arm_reticle_interval+=1.f/60.f;
 if(ml_arm_reticle_interval<0.f)ml_arm_reticle_interval=0.f;
 uint32_t children[5]={0},own[5]={pilot->unit};
 MlCombatOwner identities[2]={{0}};
 float camera[16],focal;
 if(!ml_turret_mount_children(mod,pilot->entity,children) || (!exolab_amc_reticle_camera(mod,pilot->unit,camera,&focal) &&
     !exolab_utility_camera(mod,camera,&focal))){
  ml_arm_reticle_clear();
  return;
 }
 for(unsigned i=0;i<4;i++){
  MlCombatOwner identity;
  if(!ml_combat_owner(mod,children[i],&identity))continue;
  own[i+1]=identity.unit;
  if(i<2)identities[i]=identity;
 }
 const int have_hud=ml_reticle_hull==pilot->unit;
 const int bore=exolab_amc_scope_active(pilot->unit);
 const unsigned range_phase=ml_howitzer_range_interval;
 ml_howitzer_range_interval=(ml_howitzer_range_interval+1u)%3u;
 uint32_t camera_hit_unit=0;
 float camera_hit[3],focus=0.f;
 if(bore || exolab_reticle_hit_unit(mod,camera+12,camera+4,75.f,own,camera_hit,&focus,&camera_hit_unit)!=1 ||
    !camera_hit_unit || camera_hit_unit==UINT32_MAX)focus=0.f;
 for(unsigned side=0;side<2;side++){
  const MlCombatOwner *arm=&identities[side];
  uint64_t packed=0;
  _Alignas(16) float pose[16];
  const int mounted=arm->unit && (!have_hud || !ml_reticle_lost[side]);
  if(mounted)rt_publish(mod,arm,side,have_hud);
  const int have_muzzle=mounted && ml_arm_muzzle(mod,arm,pose);
  if(have_muzzle && !bore){
   float direction[3]={pose[4],pose[5],pose[6]},breech[16];
   if(ml_expansion_feed(arm->resource)==MLA_HSG_FEED &&
      exolab_rig_socket_pose(mod,arm->unit,2255276308u,breech))
    for(unsigned i=0;i<3;i++)direction[i]=breech[4+i];
   if(ml_expansion_feed(arm->resource)==MLA_AMC_FEED &&
      exolab_rig_socket_pose(mod,arm->unit,1771891094u,breech))
    for(unsigned i=0;i<3;i++)direction[i]=pose[12+i]-breech[12+i];
   packed=exolab_muzzle_marker_at_depth(mod,pose+12,direction,camera,focal,own,focus);
  }
  __atomic_store_n(&ml_arm_reticles[side],packed,__ATOMIC_RELEASE);
  if(!mounted || ml_expansion_feed(arm->resource)!=MLA_HOWITZER_FEED)
   __atomic_store_n(&ml_howitzer_ranges[side],0,__ATOMIC_RELEASE);
  else if(range_phase==side){
   const uint32_t range=have_muzzle?ml_howitzer_impact_range(mod,arm,pose,own):UINT32_MAX;
   __atomic_store_n(&ml_howitzer_ranges[side],range,__ATOMIC_RELEASE);
  }
 }
}

static uint32_t ml_howitzer_range_label(unsigned side,char label[24]){
 const uint32_t range=__atomic_load_n(&ml_howitzer_ranges[side],__ATOMIC_ACQUIRE);
 if(!range)return 0;
 ml_copy(label,24,"RNG ");
 if(range==UINT32_MAX)ml_cat(label,24,"---");
 else{
  char metres[12];
  ui_uint(metres,sizeof metres,range-1u);
  ml_cat(label,24,metres);
  ml_cat(label,24,"m");
 }
 return range;
}

static void ml_arm_reticle_draw(const HfDraw *d,int crosshair,float dt){
 if(!d->lines)return;
 for(unsigned side=0;side<2;side++){
  const uint64_t packed=__atomic_load_n(&ml_arm_reticles[side],__ATOMIC_ACQUIRE);
  if(!packed)continue;
  float x,y,radius;
  const unsigned hit=ml_chin_unpack_reticle(packed,&x,&y,&radius);
  x=.5f*d->width+(x-.5f)*d->height;
  y*=d->height;
  radius*=d->height/1080.f;
  const float margin=radius+6.f;
  if(!(x>=margin && y>=margin && x<=d->width-margin && y<=d->height-margin))continue;
  const float sign=side?1.f:-1.f;
  const HfPoint points[]={
   {x+sign*2.f,y-radius},{x+sign*(radius+2.f),y-radius},
   {x+sign*(radius+2.f),y+radius},{x+sign*2.f,y+radius}
  };
  const HfColour color=hit==ML_CHIN_NEAR_HIT?HF_RGBA(255,194,76,245):
                       hit==ML_CHIN_HIT?HF_RGBA(117,217,249,235):HF_RGBA(181,206,215,205);
  if(crosshair){
   const float length=radius>7.f?radius:7.f;
   const HfPoint strokes[][2]={
    {{x-length,y},{x-2.f,y}},{{x+2.f,y},{x+length,y}},
    {{x,y-length},{x,y-2.f}},{{x,y+2.f},{x,y+length}}
   };
   for(unsigned i=0;i<4;i++){
    d->lines(strokes[i],2,HF_RGBA(5,16,22,235),3.2f,0);
    d->lines(strokes[i],2,color,1.35f,0);
   }
   if(d->text && x+length+14.f<d->width)
    d->text(x+length+3.f,y-7.f,side?"R":"L",12.f,HF_FACE_BODY,HF_ALIGN_LEFT,color);
   continue;
  }
  float edge=x+sign*(radius+10.f);
  if(!rt_weapon(d,side,x,y,radius,color,0,dt,&edge)){
  d->lines(points,4,HF_RGBA(5,16,22,220),3.2f,0);
  d->lines(points,4,color,1.35f,0);
  }
  char label[24];
  const uint32_t range=ml_howitzer_range_label(side,label);
  if(range && d->text){

   if(side?edge+72.f<d->width:edge>72.f)
    d->text(edge,y,label,13.f,HF_FACE_BODY,side?HF_ALIGN_LEFT:HF_ALIGN_RIGHT,
            range==UINT32_MAX?C_DIM:C_GOLD);
  }
 }
}
#endif
