#ifndef EXOLAB_ML_HUD_H
#define EXOLAB_ML_HUD_H

int exolab_optics_active(uint32_t unit);
enum {ML_OPTICS_WIDTH=2048,ML_OPTICS_HEIGHT=1152};
static uint8_t ml_optics_pixels[ML_OPTICS_WIDTH*ML_OPTICS_HEIGHT*4];
static HfImage *ml_optics_image;
static int ml_optics_loaded;
int exolab_amc_scope_active(uint32_t);

static void ml_optics_overlay_load(HfMod *mod){
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_outline_path);
 int base=ml_str_len(path);
 while(base && path[base-1]!='/' && path[base-1]!='\\')--base;
 if(!base)return;
 path[base]=0;
 ml_cat(path,sizeof path,"exolab_optic_view_overlay.rgba");
 void *file=CreateFileA(path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
 if(file==ML_INVALID_HANDLE)return;
 unsigned long received=0;
 ml_optics_loaded=ReadFile(file,ml_optics_pixels,sizeof ml_optics_pixels,&received,0) &&
                  received==sizeof ml_optics_pixels;
 CloseHandle(file);
 HF_API(mod)->log(mod,"EXOLAB OPTICS: overlay loaded=%d",ml_optics_loaded);
}

static void ml_optics_overlay_draw(const HfDraw *d,uint32_t unit){
 if(!ml_optics_loaded || !exolab_optics_active(unit) || !d->image || !d->image_create)return;
 if(!ml_optics_image)ml_optics_image=d->image_create(ML_OPTICS_WIDTH,ML_OPTICS_HEIGHT,ml_optics_pixels);
 if(ml_optics_image){
  const HfRect screen={0.f,0.f,d->width,d->height};
  d->image(ml_optics_image,&screen,0,HF_RGBA(255,255,255,255));
 }
}

static HfColour ml_utility_ammo_colour(uint32_t count,uint32_t capacity){
 if(!count)return HF_RGBA(255,62,54,240);
 if(count<=capacity/5)return HF_RGBA(255,213,75,240);
 return HF_RGBA(225,233,237,240);
}
static void ml_hud_chin_reticle(const HfDraw *d){
 uint64_t packed=exolab_assault_chin_reticle();
 if(!packed)return;
 float offset_x,offset_y,radius;
 unsigned state=ml_chin_unpack_reticle(packed,&offset_x,&offset_y,&radius);
 float x=.5f*d->width+(offset_x-.5f)*d->height,y=offset_y*d->height;
 float margin=radius+2.f;
 if(!(x>=margin&&x<=d->width-margin&&y>=margin&&y<=d->height-margin))return;
 HfColour color=state==ML_CHIN_NEAR_HIT?HF_RGBA(255,194,76,245):
                state==ML_CHIN_HIT?HF_RGBA(117,217,249,235):HF_RGBA(146,179,192,190);
 float width=(radius<8.f?16.f:radius*2.f)*d->height/1080.f;
 if(exolab_reticle_tile(d,RT_CHIN,x,y,width*exolab_dynamic_scale(),color) || !d->circle)return;
 d->circle(x,y,radius,0,HF_RGBA(5,16,22,220),3.4f);
 d->circle(x,y,radius,0,color,1.45f);
 if(state!=ML_CHIN_CLEAR)d->circle(x,y,1.f,color,0,0.f);
}
static void ml_hud_binding_suffix(char *label,int size,MlBinding binding){
 const char *hint=ml_binding_hint(binding);
 if(hint){ml_cat(label,size," (");ml_cat(label,size,hint);ml_cat(label,size,")");}
}
static float ml_hud_utility_y(float height,int32_t chin){
 float y=height<788.f?height-106.f:682.f;
 if(chin && y>height-137.f)y=height-137.f;
 return y;
}
void exolab_hud_weapon_anchor(float width,float height,float *x,float *y){
 *x=(width-220.f)*.5f+ML_HUD_AMMO_OFFSET;
 *y=ml_hud_utility_y(height,__atomic_load_n(&g_hud_chin_ammo,__ATOMIC_ACQUIRE))-
    ML_HUD_ARM_ROWS_ABOVE_UTILITY;
}
static void ml_hud_center_reticle(const HfDraw *d){
 const float x=d->width*.5f,y=d->height*.5f;
 const HfColour white=HF_RGBA(255,255,255,177);
 if(exolab_reticle_tile(d,RT_CENTER,x,y,48*d->height/1080.f*(ml_prefs().center*.01f),white))return;
 if(d->lines){
  const HfPoint ring[]={{x-4,y},{x-2.8f,y-2.8f},{x,y-4},{x+2.8f,y-2.8f},
                        {x+4,y},{x+2.8f,y+2.8f},{x,y+4},{x-2.8f,y+2.8f}};
  d->lines(ring,8,white,1.f,1);
 }else d->rect(x-1,y-1,x+1,y+1,white,0,0);
}

static void ml_bore_sight(const HfDraw *d){
 float x=d->width*.5f,y=d->height*.5f;
 float edge;
 if(rt_weapon(d,__atomic_load_n(&rt_scope_side,__ATOMIC_ACQUIRE),x,y,0,HF_RGBA(217,242,247,250),1,0,&edge))return;
 if(!d->lines){
  d->rect(x-10,y-1,x+10,y+1,HF_RGBA(217,242,247,250),0,0);
  d->rect(x-1,y-10,x+1,y+10,HF_RGBA(217,242,247,250),0,0);
  return;
 }
 float size=d->height/1080.f;
 if(size<.85f)size=.85f;
 for(int axis=0;axis<2;axis++)for(int sign=-1;sign<=1;sign+=2){
  float dx=axis?0.f:sign*size,dy=axis?sign*size:0.f;
  HfPoint line[]={{x+dx*2.5f,y+dy*2.5f},{x+dx*15.f,y+dy*15.f}};
  d->lines(line,2,HF_RGBA(3,10,14,230),3.1f,0);
  d->lines(line,2,HF_RGBA(217,242,247,250),1.25f,0);
 }
 if(d->circle)d->circle(x,y,1.15f,HF_RGBA(255,106,61,255),0,0.f);
}
static int ml_hud_draw(void*user,const HfDraw*d,const HfInput*in,float dt){
 (void)user;(void)dt;
 if(!d||!d->rect||!d->text||(in&&in->closing))return 0;
 /* The game thread closes the screen. A transient pilot reset on the render
  * thread must not close it behind the game thread's visibility cache. */
 uint32_t unit=__atomic_load_n(&g_hud_unit,__ATOMIC_ACQUIRE);
 if(!unit)return 1;
 const int scoped=exolab_amc_scope_active(unit);

 if(exolab_game_hud_hidden())return 1;
 ml_optics_overlay_draw(d,unit);
 if(scoped){ml_bore_sight(d);amc_indicator(d);}
 if(ml_prefs().precision)precision_draw(d,unit);
 int32_t chin=__atomic_load_n(&g_hud_chin_ammo,__ATOMIC_ACQUIRE);
 if(chin && !scoped)ml_hud_chin_reticle(d);
 if(!scoped){
  ml_arm_reticle_draw(d,0,dt);
  if(unit==__atomic_load_n(&g_hud_aim_unit,__ATOMIC_ACQUIRE))ml_hud_center_reticle(d);
 }
 unsigned seer=__atomic_load_n(&g_seer_count,__ATOMIC_ACQUIRE);
 if(d->lines)for(unsigned i=0;i<seer && i<10;i++){
  uint32_t mark=__atomic_load_n(&g_seer_marks[i],__ATOMIC_ACQUIRE);
  if(!mark)continue;
  float cx=d->width*.5f+(((mark&65535u)/65535.f)-.5f)*d->height*2.f;
  float cy=d->height*(((mark>>16)&16383u)/16383.f);
  if(cx<15 || cy<15 || cx>d->width-15 || cy>d->height-15)continue;
  int big=mark>>31,hidden=(mark>>30)&1;
  HfColour tint=big?HF_RGBA(255,165,55,hidden?140:235):HF_RGBA(102,206,226,hidden?130:235);
  if(exolab_reticle_tile(d,big?RT_HEAVY:RT_LIGHT,cx,cy,(big?26:16)*d->height/1080.f*exolab_dynamic_scale(),tint))continue;
  if(mark&(1u<<30)){
   int heavy=(mark>>31)!=0;
   float half=heavy?12.f:7.f;
   float corner=heavy?4.f:2.5f;
   HfColour dim=heavy?HF_RGBA(255,165,55,150):HF_RGBA(102,206,226,140);
   for(int sx=-1;sx<=1;sx+=2)for(int sy=-1;sy<=1;sy+=2){
    float x=cx+sx*half,y=cy+sy*half;
    const HfPoint segment[]={{x-sx*corner,y},{x,y},{x,y-sy*corner}};
    d->lines(segment,3,dim,1.25f,0);
   }
  }else if(mark>>31){
   HfColour orange=HF_RGBA(255,165,55,235);
   const HfPoint left[]={{cx-7,cy-12},{cx-13,cy-12},{cx-13,cy+12},{cx-7,cy+12}};
   const HfPoint right[]={{cx+7,cy-12},{cx+13,cy-12},{cx+13,cy+12},{cx+7,cy+12}};
   d->lines(left,4,orange,1.7f,0);d->lines(right,4,orange,1.7f,0);
  }else{
   const HfPoint diamond[]={{cx,cy-6},{cx+6,cy},{cx,cy+6},{cx-6,cy}};
   d->lines(diamond,4,HF_RGBA(102,206,226,206),1.3f,1);
  }
 }
 float x=(d->width-220.f)*.5f,y=ml_hud_utility_y(d->height,chin);
 float ammo_x=x+ML_HUD_AMMO_OFFSET;
 float ammo_width=ml_hud_ammo_width(d->width,ammo_x);
 ml_combat_draw(d,unit,ammo_x,y);
 uint32_t flags=__atomic_load_n(&g_hud_flags,__ATOMIC_ACQUIRE);
 const unsigned smoke_slot=__atomic_load_n(&g_smoke_display,__ATOMIC_ACQUIRE);
 if(smoke_slot){
  char amount[16],cooldown[16],label[80];
  ml_copy(label,sizeof label,"SMOKE CURTAIN");
  ml_cat(label,sizeof label,"  ");
  uint32_t charges=__atomic_load_n(&g_smoke_charges,__ATOMIC_ACQUIRE);
  uint32_t maximum=__atomic_load_n(&g_smoke_maximum,__ATOMIC_ACQUIRE);
  ui_uint(amount,sizeof amount,charges);
  ml_cat(label,sizeof label,amount);ml_cat(label,sizeof label," / ");
  ui_uint(amount,sizeof amount,maximum);ml_cat(label,sizeof label,amount);
  uint32_t cd=__atomic_load_n(&g_smoke_cd_seconds,__ATOMIC_ACQUIRE);
  ml_hud_ammo_text(d,ammo_x,y+5.f,label,14.f,ammo_width,ml_utility_ammo_colour(charges,maximum));
  int smoke_active=__atomic_load_n(&g_smoke_active,__ATOMIC_ACQUIRE);
  if(smoke_active==2)ml_hud_ammo_text(d,ammo_x,y+28.f,"HOST REQUIRED",12.f,ammo_width,C_DIM);
  else if(smoke_active)ml_hud_ammo_text(d,ammo_x,y+28.f,"ACTIVE",12.f,ammo_width,C_GOLD);
  else if(!charges)ml_hud_ammo_text(d,ammo_x,y+28.f,"EMPTY",12.f,ammo_width,C_DIM);
  else if(cd){
   ml_copy(label,sizeof label,"COOLING  ");
   ui_uint(cooldown,sizeof cooldown,cd);ml_cat(label,sizeof label,cooldown);
   ml_cat(label,sizeof label," s");
   d->text(x+267.f,y+28.f,label,12,HF_FACE_BODY,HF_ALIGN_LEFT,C_DIM);
  }else d->text(x+267.f,y+28.f,"READY",12,HF_FACE_BODY,HF_ALIGN_LEFT,C_GOLD);
 }
 const unsigned external=__atomic_load_n(&ml_external_support_status,__ATOMIC_ACQUIRE);
 static const char *const external_states[]={"","LOADING ASSETS","READY","FIRING","EMPTY",
    "VALIDATION FAILED","MOUNT MISSING","AIM UNAVAILABLE","WAITING FOR HOST","TRIGGER UNAVAILABLE"};
 if(external && external<sizeof external_states/sizeof *external_states){
  char label[112];
  ml_copy(label,sizeof label,ml_external_support_label);
  ml_cat(label,sizeof label,"  ");
  ml_cat(label,sizeof label,external_states[external]);
  ml_hud_ammo_text(d,ammo_x,y-20.f,label,14.f,ammo_width,
                  external==ML_SUPPORT_READY?C_GOLD:C_DIM);
 }
 uint32_t support=__atomic_load_n(&g_support_display,__ATOMIC_ACQUIRE);
 static const char *const names[]={"","REPULSOR","FUMIGATOR","THERMAL PURGE","STASIS",
    "HIVE","COOLANT RESERVES","PERIMETER BURN"};
 if(support>0 && support<sizeof names/sizeof *names){
  uint32_t cooldown=__atomic_load_n(&g_support_cooldown,__ATOMIC_ACQUIRE);
  uint32_t maximum=__atomic_load_n(&g_support_maximum,__ATOMIC_ACQUIRE);
  char label[100],number[16];ml_copy(label,sizeof label,names[support]);
  if(maximum){
   ui_uint(number,sizeof number,__atomic_load_n(&g_support_charges,__ATOMIC_ACQUIRE));
   ml_cat(label,sizeof label,"  ");ml_cat(label,sizeof label,number);ml_cat(label,sizeof label," / ");
   ui_uint(number,sizeof number,maximum);ml_cat(label,sizeof label,number);
  }
  static const char *const states[]={"","READY","ACTIVE","COOLING","EMPTY","UNAVAILABLE","HOST REQUIRED"};
  uint32_t runtime=__atomic_load_n(&g_support_runtime_state,__ATOMIC_ACQUIRE);
  if(runtime>0 && runtime<sizeof states/sizeof *states){
   ml_cat(label,sizeof label,"  ");ml_cat(label,sizeof label,states[runtime]);
  }
  if(cooldown && runtime==3){
   ui_uint(number,sizeof number,cooldown);ml_cat(label,sizeof label,"   ");ml_cat(label,sizeof label,number);ml_cat(label,sizeof label,"s");
  }
  ml_hud_ammo_text(d,ammo_x,y-20.f,label,14.f,ammo_width,cooldown?C_DIM:C_GOLD);
 }
 for(int side=0;side<2;side++){
  MlTurretStatus *status=&g_turret_status[side];
  if(!__atomic_load_n(&status->show,__ATOMIC_ACQUIRE))continue;
  char label[80],count[20];
  ml_copy(label,sizeof label,side?"A/M-103_L  ":"A/M-103_R  ");
  int valid=__atomic_load_n(&status->valid,__ATOMIC_ACQUIRE);
  uint32_t rounds=__atomic_load_n(&status->rounds,__ATOMIC_ACQUIRE);
  if(valid)
   ui_uint(count,sizeof count,rounds);
  else ml_copy(count,sizeof count,"--");
  ml_cat(label,sizeof label,count);ml_cat(label,sizeof label," / ");
  uint32_t capacity=__atomic_load_n(&status->capacity,__ATOMIC_ACQUIRE);
  if(valid)ui_uint(count,sizeof count,capacity);else ml_copy(count,sizeof count,"--");
  ml_cat(label,sizeof label,count);
  if(valid && rounds)ml_cat(label,sizeof label,"  FIRE AT WILL");
  else if(valid)ml_cat(label,sizeof label,"  EMPTY");
  ml_hud_ammo_text(d,ammo_x,y+63.f+side*22.f,label,14.f,ammo_width,
    valid?ml_utility_ammo_colour(rounds,capacity):C_DIM);
 }
 if(chin){
  char label[80]="CHIN GUN",count[20];
  ml_hud_binding_suffix(label,sizeof label,ML_BIND_TERTIARY);
  ml_cat(label,sizeof label,"  ");
  uint32_t rounds=chin>0?(uint32_t)(chin-1):0;
  if(chin>0)ui_uint(count,sizeof count,rounds);
  else ml_copy(count,sizeof count,"--");
  ml_cat(label,sizeof label,count);ml_cat(label,sizeof label," / ");
  ui_uint(count,sizeof count,ML_CHIN_CAPACITY);ml_cat(label,sizeof label,count);
  ml_hud_ammo_text(d,ammo_x,y+110.f,label,14.f,ammo_width,
    chin>0?ml_utility_ammo_colour(rounds,ML_CHIN_CAPACITY):C_DIM);
 }
 if(flags&ML_FLAG_OVERHEAT){
  int remaining=__atomic_load_n(&g_hud_meltdown,__ATOMIC_ACQUIRE);
  char warning[48]="HEAT CRITICAL";
  if(remaining){
   char seconds[16];ui_uint(seconds,sizeof seconds,(unsigned)(remaining-1));
   ml_copy(warning,sizeof warning,"CORE MELTDOWN IN ");ml_cat(warning,sizeof warning,seconds);ml_cat(warning,sizeof warning,"s");
  }
  d->text(d->width*.5f,590,warning,17,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(255,62,54,240));
 }
 else if(flags&ML_FLAG_SPRINTING)d->text(d->width*.5f,590,"VELOCITY OVERRIDE",18,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(255,62,54,240));
 if(flags&ML_FLAG_JETS_BURNING)d->text(d->width*.5f,556,"JUMP JETS FIRING",16,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(90,210,245,240));
 return 1;
}

#endif
