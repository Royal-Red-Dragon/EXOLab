#ifndef EXOLAB_BALLISTA_HUD_H
#define EXOLAB_BALLISTA_HUD_H

/* Like EXOLab's own HUD: native MenuStates presenter is nonzero while
 * pause/inventory menus are open. Sample on the game thread only. */
static int sl_menu_is_open(HfMod *mod){
 HfMenuStates *ui=hf_global_MenuStates(mod);
 uint32_t presenter=0,depth=0;
 if(ui && !HF_API(mod)->read((uintptr_t)ui+offsetof(HfMenuStates,presenter),&presenter,4) &&
    !HF_API(mod)->read((uintptr_t)ui+offsetof(HfMenuStates,depth),&depth,4) &&
    presenter<=10000u && depth<=5u)return presenter!=0u;
 return 0;
}
/* Native MagazineRounds and OwnSpareAmmo take WeaponManager as first arg.
 * Consult every targeting launcher attached to the SAME piloted chassis,
 * including a second Spearhead mount. Unknown readings never masquerade as
 * confirmed zero ammunition. */
static int sl_arm_ammo(HfMod *mod,uint32_t arm,int *known){
 *known=0;
 if(!sl_rounds_fn || !sl_spares_fn)return 1;
 void *manager=hf_global_WeaponManager(mod);
 if(!manager)return 1;
 int32_t loaded=sl_rounds_fn(manager,arm);
 if(loaded<0||loaded>2047)return 1;
 uint32_t spare=sl_spares_fn(manager,arm);
 if(spare>100000u)return 1;
 *known=1;
 return loaded>0||spare>0;
}

typedef struct SlTargetTelemetry {
 char name[64];
 int32_t current,maximum;
} SlTargetTelemetry;
int exolab_component_index(const HfApi *api,uintptr_t map,uint32_t entity,uint32_t *index);

static SlTargetTelemetry sl_target_telemetry(HfMod *mod,uint32_t entity){
 SlTargetTelemetry out={0};
 const HfApi *api=HF_API(mod);
 SlEntity target;
 if(!sl_descriptor(mod,entity,&target))return out;
 const HfFn_EncyclopediaRecord lookup=hf_fn_EncyclopediaRecord(mod);
 const HfFn_EngineText text=hf_fn_EngineText(mod);
 const uint8_t *record=lookup?lookup(target.resource):NULL;
 uint32_t key=0;
 if(record && text && !api->read((uintptr_t)record,&key,sizeof key) && key){
  const uint8_t *label=text(key);
  if(label && !api->read((uintptr_t)label,out.name,sizeof out.name-1))
   out.name[sizeof out.name-1]=0;
  else out.name[0]=0;
 }

 HfHealthManager *h=hf_global_HealthManager(mod);
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 const uint8_t *descriptor=describe?describe(entity):NULL;
 uint32_t index,count;
 uintptr_t owners,owner,records,ext;
 int32_t current,maximum;
 if(h && descriptor && exolab_component_index(api,(uintptr_t)h+0x1030,entity,&index) &&
    !api->read((uintptr_t)&h->count,&count,sizeof count) && index<count &&
    !api->read((uintptr_t)&h->descriptors,&owners,sizeof owners) && owners &&
    !api->read(owners+8ull*index,&owner,sizeof owner) && owner==(uintptr_t)descriptor &&
    !api->read((uintptr_t)&h->records,&records,sizeof records) && records &&
    !api->read((uintptr_t)&h->ext,&ext,sizeof ext) && ext &&
    !api->read(records+0x1b8ull*index+0x14,&current,sizeof current) &&
    !api->read(ext+0x1cull*index+0x14,&maximum,sizeof maximum) &&
    maximum>0 && maximum<=1000000 && current<=maximum){
  out.current=current>0?current:0;
  out.maximum=maximum;
 }
 return out;
}

typedef struct SlHudFrame {
 SlArmTrack arms[2];
 SlSwarmContact swarms[2][SL_SWARM_LOCKS];
 unsigned swarm_count[2],swarm_locked[2],swarm_limit[2],swarm_mask;
 SlTargetTelemetry targets[2];
 uint32_t profile[2];
 float dead_zone[2],range[2],view[16],focal;
 int have_camera;
} SlHudFrame;
static SlHudFrame sl_hud;
static unsigned sl_hud_busy;

static void sl_publish_hud(HfMod *mod,int interactive){
 SlHudFrame frame={0};
 if(interactive){
  for(unsigned i=0;i<2;i++){
   frame.arms[i]=sl_arm_tracks[i];
   SlEntity weapon;
   if(sl_descriptor(mod,frame.arms[i].weapon,&weapon) && sl_arm_index(weapon.resource)>=2){
    const SlSwarmArm *swarm=&sl_swarm[i];
    frame.swarm_mask|=1u<<i;
    frame.swarm_count[i]=swarm->count;
    frame.swarm_locked[i]=swarm->locked;
    frame.swarm_limit[i]=swarm->limit;
    sl_copy(frame.swarms[i],swarm->contacts,swarm->count*sizeof swarm->contacts[0]);
   }
   if(sl_uplink_active==1 && frame.arms[i].target && frame.arms[i].state>=2 && frame.arms[i].state<=4)
    frame.targets[i]=i && frame.arms[0].target==frame.arms[i].target?
      frame.targets[0]:sl_target_telemetry(mod,frame.arms[i].target);
   frame.profile[i]=sl_weapon_profiles[i];
   frame.dead_zone[i]=sl_weapon_dead_zones[i];
   frame.range[i]=sl_uplink_range(sl_weapon_ranges[i],sl_uplink_active);
  }
  if(frame.arms[0].aim_valid || frame.arms[1].aim_valid)
   frame.have_camera=exolab_utility_camera(mod,frame.view,&frame.focal);
 }
 if(__atomic_exchange_n(&sl_hud_busy,1,__ATOMIC_ACQUIRE))return;
 sl_hud=frame;
 __atomic_store_n(&sl_hud_busy,0,__ATOMIC_RELEASE);
}

static int sl_project(const SlHudFrame *frame,const HfDraw *draw,const float point[3],HfPoint *out){
 float front=0.f,side=0.f,high=0.f;
 for(unsigned i=0;i<3;i++){
  const float delta=point[i]-frame->view[12+i];
  side+=delta*frame->view[i];
  front+=delta*frame->view[4+i];
  high+=delta*frame->view[8+i];
 }
 if(!(front>1.f))return 0;
 out->x=(.5f+.5f*frame->focal*side/front)*draw->width;
 out->y=(.5f-frame->focal*high/front)*draw->height;
 return sl_valid(out->x) && sl_valid(out->y);
}

static void sl_draw_search_ring(const SlHudFrame *frame,const HfDraw *draw,const SlArmTrack *track){
 const float *forward=track->forward;
 /* Build a basis normal to the weapon's aim and project its 12-degree
  * search cone. At distance, weapon-to-camera parallax becomes small. */
 const float *axis=frame->view;
 float dot=0.f,right[3],up[3];
 for(unsigned i=0;i<3;i++)dot+=axis[i]*forward[i];
 for(unsigned i=0;i<3;i++)right[i]=axis[i]-dot*forward[i];
 const float length=sl_sqrt(right[0]*right[0]+right[1]*right[1]+right[2]*right[2]);
 if(!(length>.05f))return;
 for(unsigned i=0;i<3;i++)right[i]/=length;
 for(unsigned i=0;i<3;i++)up[i]=right[(i+1)%3]*forward[(i+2)%3]-right[(i+2)%3]*forward[(i+1)%3];
 const float depth=120.f;
 const float radius=depth*sl_sqrt(1.f-SL_COS_CONE*SL_COS_CONE)/SL_COS_CONE;
 HfPoint ring[32];
 float c=1.f,s=0.f;
 for(unsigned j=0;j<32;j++){
  float point[3];
  for(unsigned i=0;i<3;i++)point[i]=track->origin[i]+depth*forward[i]+radius*(c*right[i]+s*up[i]);
  if(!sl_project(frame,draw,point,&ring[j]))return;
  const float next_c=.98078528f*c-.19509032f*s;
  s=.19509032f*c+.98078528f*s;c=next_c;
 }
 draw->lines(ring,32,HF_RGBA(255,255,255,65),1,1);
}

extern int exolab_game_hud_hidden(void);
extern void exolab_hud_weapon_anchor(float width,float height,float *x,float *y);

extern float exolab_dynamic_scale(void);
extern unsigned exolab_arm_labels(void);
extern int exolab_reticle_tile(const HfDraw*,unsigned,float,float,float,HfColour);
static void sl_draw_swarm(const SlHudFrame *frame,const HfDraw *d,unsigned side,float x,float y){
 const SlArmTrack *track=&frame->arms[side];
 const unsigned locked=frame->swarm_locked[side],limit=frame->swarm_limit[side];
 const char *arm=side?"R":"L";
 const HfColour green=HF_RGBA(110,255,110,235),gold=HF_RGBA(255,210,72,220);
 const HfColour tint=locked?green:frame->swarm_count[side]?gold:HF_RGBA(155,207,215,205);
 char count[]="0/0 LOCKED";
 count[0]+=(char)locked;
 count[2]+=(char)limit;
 const char *status=track->state==6?"DEPLETED":track->state==5?"UNAVAILABLE":track->state==4?"SALVO":
    track->input.down?count:"HOLD FIRE TO LOCK";
 d->text(x,y,arm,13,HF_FACE_TITLE,HF_ALIGN_LEFT,tint);
 d->text(x+18.f,y,"SWARM",13,HF_FACE_TITLE,HF_ALIGN_LEFT,tint);
 d->text(x+75.f,y,status,13,HF_FACE_TITLE,HF_ALIGN_LEFT,tint);
 if(!frame->have_camera)return;
 if(track->input.down && track->aim_valid)sl_draw_search_ring(frame,d,track);
 for(unsigned i=0;i<frame->swarm_count[side];i++){
  const SlSwarmContact *contact=&frame->swarms[side][i];
  HfPoint point;
  if(!sl_project(frame,d,contact->point,&point))continue;
  const float width=(side?22.f:18.f)*exolab_dynamic_scale();
  const HfColour marker=contact->progress>=1.f?green:gold;
  const HfPoint bracket[]={{point.x-width,point.y-8.f},{point.x-width,point.y+8.f},
    {point.x-width+6.f,point.y+8.f}};
  const HfPoint right[]={{point.x+width,point.y-8.f},{point.x+width,point.y+8.f},
    {point.x+width-6.f,point.y+8.f}};
  if(!exolab_reticle_tile(d,contact->progress>=1.f?12:14,point.x,point.y,width*1.35f,marker)){
  d->lines(bracket,3,marker,2,0);
  d->lines(right,3,marker,2,0);
  }
  d->text(point.x+(side?4.f:-4.f),point.y-width*.675f-9.f,
   !exolab_arm_labels()?(contact->progress>=1.f?"LOCKED":"LOCKING"):
   contact->progress>=1.f?(side?"R LOCKED":"L LOCKED"):(side?"R LOCKING":"L LOCKING"),
   11,HF_FACE_TITLE,side?HF_ALIGN_LEFT:HF_ALIGN_RIGHT,marker);
  if(contact->progress<1.f)
   d->rect(point.x-width,point.y+width*.675f+3.f,point.x-width+2.f*width*contact->progress,point.y+width*.675f+6.f,marker,0,0);
 }
}

static void sl_draw_track(const SlHudFrame *frame,const HfDraw *d,unsigned i,float x,float y){
 const SlArmTrack *track=&frame->arms[i];
 if(!track->weapon)return;
 if(frame->swarm_mask&(1u<<i)){sl_draw_swarm(frame,d,i,x,y);return;}
 const char *side=i?"R":"L";
 static const char *const profiles[]={"HEAVY","ELITE","CHAFF"};
 const unsigned profile=frame->profile[i]>=1 && frame->profile[i]<=3?frame->profile[i]-1:0;
 const char *status=track->state==6?"DEPLETED":track->state==5?"UNAVAILABLE":
  track->state==4?"MISSILE LAUNCHED":track->state==3?"LOCKED | RELEASE TO FIRE":
  track->state==2?"LOCKING":track->input.down?"SEARCHING":"HOLD FIRE TO LOCK";
 const HfColour color=track->state==3?HF_RGBA(110,255,110,235):
  track->state==2?HF_RGBA(255,210,72,220):HF_RGBA(155,207,215,205);
 d->text(x,y,side,13,HF_FACE_TITLE,HF_ALIGN_LEFT,color);
 d->text(x+18.f,y,profiles[profile],13,HF_FACE_TITLE,HF_ALIGN_LEFT,color);
 d->text(x+75.f,y,status,13,HF_FACE_TITLE,HF_ALIGN_LEFT,color);
 if(!frame->have_camera)return;
 if(track->input.down && track->aim_valid)sl_draw_search_ring(frame,d,track);
 if(!track->target || (track->state!=2 && track->state!=3 && track->state!=4))return;
 HfPoint point;
 if(!sl_project(frame,d,track->point,&point))return;
 const int both=frame->arms[1u-i].target==track->target &&
                frame->arms[1u-i].state>=2 && frame->arms[1u-i].state<=4;
 const int danger=frame->dead_zone[i]>0.f && track->distance>SL_MIN_RANGE && track->distance<frame->dead_zone[i];
 const HfColour marker=danger?HF_RGBA(255,75,75,235):color;
 float ratio=track->distance/frame->range[i];if(ratio>1.f)ratio=1.f;
 const float size=(47.f-27.f*ratio+(both && i?5.f:0.f))*exolab_dynamic_scale();
 HfPoint line[2];
 if(!both || !i){
  const SlTargetTelemetry *target=&frame->targets[i];
  const float y_top=point.y-size-12.f;
  if(target->name[0])d->text(point.x,y_top-7.f,target->name,14,HF_FACE_TITLE,HF_ALIGN_CENTRE,marker);
  if(target->maximum){
   const float fraction=(float)target->current/(float)target->maximum;
   d->rect(point.x-30.f,y_top,point.x+30.f,y_top+3.f,HF_RGBA(0,0,0,200),0,0);
   if(fraction>0.f)d->rect(point.x-30.f,y_top,point.x-30.f+60.f*fraction,y_top+3.f,marker,0,0);
  }
 }
 if(!exolab_reticle_tile(d,track->state==2?13:11,point.x,point.y,2*size,marker))
 for(int sx=-1;sx<=1;sx+=2)for(int sy=-1;sy<=1;sy+=2){
  if(both && (sx==1)!=(i==1))continue;
  const float px=point.x+sx*size,py=point.y+sy*size;
  line[0]=(HfPoint){px,py};line[1]=(HfPoint){px-sx*11.f,py};d->lines(line,2,marker,2,0);
  line[1]=(HfPoint){px,py-sy*11.f};d->lines(line,2,marker,2,0);
 }
 if(danger)exolab_reticle_tile(d,6,point.x,point.y,2*size,HF_RGBA(255,55,55,255));
 const float label_x=point.x+(both?(i?42.f:-42.f):0.f);
 d->text(label_x,point.y+size+27.f,!exolab_arm_labels()?(track->state==2?"LOCKING":track->state==3?"LOCKED":""):
    track->state==2?(i?"R LOCKING":"L LOCKING"):
    track->state==3?(i?"R LOCKED":"L LOCKED"):side,12,HF_FACE_TITLE,HF_ALIGN_CENTRE,marker);
 if(danger)d->text(label_x,point.y+size+12.f,"DEAD ZONE",13,HF_FACE_TITLE,HF_ALIGN_CENTRE,marker);
 else if(track->state==2)d->rect(label_x-20.f,point.y+size+8.f,label_x-20.f+40.f*track->progress,
                                 point.y+size+11.f,marker,0,0);
}

static int sl_draw(void *user,const HfDraw *d,const HfInput *input,float dt){
 (void)user;(void)dt;
 if(input && input->closing)return 0;
 if(exolab_game_hud_hidden() || __atomic_exchange_n(&sl_hud_busy,1,__ATOMIC_ACQUIRE))return 1;
 const SlHudFrame frame=sl_hud;
 __atomic_store_n(&sl_hud_busy,0,__ATOMIC_RELEASE);
 float x,y;
 exolab_hud_weapon_anchor(d->width,d->height,&x,&y);
 float first_y=y-(frame.arms[0].weapon && frame.arms[1].weapon?36.f:20.f);
 sl_draw_track(&frame,d,0,x,first_y);
 sl_draw_track(&frame,d,1,x,first_y+(frame.arms[0].weapon?16.f:0.f));
 return 1;
}
#endif
