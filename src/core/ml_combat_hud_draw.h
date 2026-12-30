#ifndef EXOLAB_ML_COMBAT_HUD_DRAW_H
#define EXOLAB_ML_COMBAT_HUD_DRAW_H
#include "ml_climate_icons.h"

/* A front-view outline is drawn in small individually tinted parts, so health
 * can color each region and the vector edges stay sharp at any resolution. */
static const struct {uint32_t hash;const char *name;} ml_combat_zone_names[]={
 {0xca47a7a9u,"Cockpit front L"},{0x2739dfacu,"Cockpit front R"},
 {0xe1b844f5u,"Cockpit rear"},{0x668f6a68u,"Hips"},
 {0x64a3fa1du,"Left leg"},{0x87b05ff4u,"Right leg"},
};
static MlHudHp ml_combat_zone(const MlCombatHud *hud,unsigned part){
 for(unsigned i=0;i<hud->count;i++)
  if(!hud->regions[i].owner && hud->regions[i].name==ml_combat_zone_names[part].hash)
   return hud->regions[i].hp;
 return (MlHudHp){0};
}
static HfColour ml_combat_tone(MlHudHp hp){
 if(!hp.maximum)return HF_RGBA(104,123,130,160);
 if(!hp.current)return HF_RGBA(242,73,75,255);
 if(4*hp.current<=hp.maximum)return HF_RGBA(255,113,68,255);
 if(2*hp.current<=hp.maximum)return HF_RGBA(245,175,69,255);
 if(4*hp.current<=3*hp.maximum)return HF_RGBA(242,218,112,255);
 return HF_RGBA(241,244,246,245);
}
static void ml_combat_number(char *out,unsigned size,MlHudHp hp){
 if(!hp.maximum){ml_copy(out,size,"--");return;}
 char n[16];
 ui_uint(out,size,hp.current);ml_cat(out,size," / ");
 ui_uint(n,sizeof n,hp.maximum);ml_cat(out,size,n);
}
static void ml_combat_shape(const HfDraw *d,float x,float y,float w,float h,
                            float bevel,MlHudHp hp){
 if(!d->lines)return;
 const HfPoint shape[]={{x+bevel,y},{x+w-bevel,y},{x+w,y+bevel},
  {x+w,y+h-bevel},{x+w-bevel,y+h},{x+bevel,y+h},{x,y+h-bevel},{x,y+bevel}};
 d->lines(shape,8,ml_combat_tone(hp),1.5f,1);
 if(hp.current && hp.maximum){
  float end=x+3.f+(w-6.f)*hp.current/hp.maximum;
  d->rect(x+3.f,y+h*.52f,end,y+h*.61f,ml_combat_tone(hp),0,0);
 }
}
static void ml_combat_schematic(const HfDraw *d,const MlCombatHud *hud,float cx,float y){
 /* Scout, Soldier and Assault proportions. Each part uses the same verified
  * native zone hash across the three registered chassis. */
 static const float silhouette[3][4]={{65,22,23,53},{76,27,27,50},{91,34,33,43}};
 const float *p=silhouette[hud->frame-1];
 float torso=p[0],arm=p[1],leg=p[2];
 float half=torso*.5f;
 ml_combat_shape(d,cx-half+4,y,torso-8,13,4,ml_combat_zone(hud,2));
 ml_combat_shape(d,cx-half,y+16,half-1,29,6,ml_combat_zone(hud,0));
 ml_combat_shape(d,cx+1,y+16,half-1,29,6,ml_combat_zone(hud,1));
 ml_combat_shape(d,cx-half+8,y+53,torso-16,15,5,ml_combat_zone(hud,3));
 ml_combat_shape(d,cx-half-arm-5,y+17,arm,47,6,hud->arms[0].hp);
 ml_combat_shape(d,cx+half+5,y+17,arm,47,6,hud->arms[1].hp);
 ml_combat_shape(d,cx-leg-5,y+72,leg,p[3],6,ml_combat_zone(hud,4));
 ml_combat_shape(d,cx+5,y+72,leg,p[3],6,ml_combat_zone(hud,5));
}
/* All layers use the same authored canvas and are positioned by one rect. */
enum {ML_HUD_IMAGE_COUNT=7,ML_HUD_LAYER_MAX_BYTES=465*550*4};
typedef struct MlHudArtwork {
 const char *prefix;
 unsigned width,height;
 float anchors[6][2];
} MlHudArtwork;
static const MlHudArtwork ml_hud_artwork[]={
 {"scout",346,550,{{.50f,.41f},{.72f,.32f},{.28f,.34f},{.50f,.58f},{.75f,.72f},{.24f,.72f}}},
 {"soldier",346,550,{{.50f,.37f},{.70f,.35f},{.29f,.36f},{.50f,.58f},{.75f,.71f},{.24f,.71f}}},
 {"assault",465,534,{{.49f,.31f},{.79f,.20f},{.21f,.20f},{.49f,.51f},{.72f,.72f},{.26f,.72f}}},
};
static uint8_t ml_hud_layer_pixels[3][ML_HUD_IMAGE_COUNT][ML_HUD_LAYER_MAX_BYTES];
static HfImage *ml_hud_layer_images[3][ML_HUD_IMAGE_COUNT];
static uint32_t ml_hud_layers_loaded[3];

static void ml_combat_load_images(HfMod *mod){
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_outline_path);
 int base=ml_str_len(path);
 while(base && path[base-1]!='/' && path[base-1]!='\\')--base;
 if(!base)return;
 for(unsigned frame=0;frame<3;frame++){
  if(ml_hud_layers_loaded[frame]==ML_HUD_IMAGE_COUNT)continue;
  const MlHudArtwork *art=&ml_hud_artwork[frame];
  unsigned bytes=art->width*art->height*4;
  ml_hud_layers_loaded[frame]=0;
  for(unsigned i=0;i<ML_HUD_IMAGE_COUNT;i++){
   path[base]=0;
   char name[]="_hud_0.rgba";
   name[5]=(char)('0'+i);
   ml_cat(path,sizeof path,art->prefix);
   ml_cat(path,sizeof path,name);
   void *file=CreateFileA(path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
   if(file==ML_INVALID_HANDLE)break;
   unsigned long received=0;
   int ok=ReadFile(file,ml_hud_layer_pixels[frame][i],bytes,&received,0);
   CloseHandle(file);
   if(!ok || received!=bytes)break;
   ++ml_hud_layers_loaded[frame];
  }
  HF_API(mod)->log(mod,"EXOLAB HUD: %s layers loaded %u/%u",
                   art->prefix,ml_hud_layers_loaded[frame],ML_HUD_IMAGE_COUNT);
 }
}

static void ml_combat_overlay_value(const HfDraw *d,float x,float y,MlHudHp hp){
 char value[24];
 ml_combat_number(value,sizeof value,hp);
 d->text(x+1.f,y+1.f,value,13,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(0,0,0,255));
 d->text(x,y,value,13,HF_FACE_TITLE,HF_ALIGN_CENTRE,ml_combat_tone(hp));
}

enum {ML_HUD_EDGE=24,ML_HUD_PANEL_GAP=22,ML_HUD_METER_LANE=76,ML_HUD_AMMO_WIDTH=252,ML_HUD_AMMO_OFFSET=267};
enum {ML_HUD_ARM_ROWS_ABOVE_UTILITY=63,ML_HUD_CLIMATE_GAP=4};

static int ml_hud_has_climate_icon(const HfDraw *d,uint32_t climate){
 return (climate==ML_CLIMATE_COLD || climate==ML_CLIMATE_HOT) && d->image && d->image_create;
}

static float ml_hud_ammo_width(float screen,float ammo_x){
 float available=screen-ML_HUD_EDGE-ammo_x;
 return available<ML_HUD_AMMO_WIDTH?available:ML_HUD_AMMO_WIDTH;
}

/* Keep the preferred map-side margin when it fits. On narrower viewports
 * use more of the right edge or move the health panel left of the ammo. */
static float ml_hud_health_right(const HfDraw *d,float ammo_x,float *width){
 const float screen=d->width,height=d->height;
 const uint32_t climate=__atomic_load_n(&ml_climate_hud_profile,__ATOMIC_ACQUIRE);
 const float meter_lane=ML_HUD_METER_LANE+
      (ml_hud_has_climate_icon(d,climate)?ML_CLIMATE_ICON_SIZE+ML_HUD_CLIMATE_GAP:0);
 float right_edge=screen-ML_HUD_EDGE;
 float start=ammo_x+ml_hud_ammo_width(screen,ammo_x)+ML_HUD_PANEL_GAP;
 start+=meter_lane;
 float right_room=right_edge-start;
 float left_edge=ammo_x-ML_HUD_AMMO_OFFSET-ML_HUD_PANEL_GAP;
 float left_room=left_edge-ML_HUD_EDGE-meter_lane;
 if(right_room>=*width){
  float right=screen-.46f*height-22.f;
  if(right<start+*width)right=start+*width;
  return right;
 }
 if(left_room>=right_room){
  if(*width>left_room)*width=left_room;
  return left_edge;
 }
 *width=right_room;
 return right_edge;
}

static void ml_hud_ammo_text(const HfDraw *d,float x,float y,const char *value,float size,
                             float width,HfColour colour){
 if(width<=0.f)return;
 if(d->text_width){
  float measured=d->text_width(value,size,HF_FACE_TITLE);
  if(measured>width)size*=width/measured;
 }
 d->text(x,y,value,size,HF_FACE_TITLE,HF_ALIGN_LEFT,colour);
}

static void ml_combat_climate_icon(const HfDraw *d,float x,float y){
 const uint32_t climate=__atomic_load_n(&ml_climate_hud_profile,__ATOMIC_ACQUIRE);
 if(!ml_hud_has_climate_icon(d,climate))return;
 static HfImage *icons[2];
 const unsigned index=climate==ML_CLIMATE_HOT;
 if(!icons[index])
  icons[index]=d->image_create(ML_CLIMATE_ICON_SIZE,ML_CLIMATE_ICON_SIZE,ml_climate_icons[index]);
 if(icons[index]){
  const float radius=ML_CLIMATE_ICON_SIZE*.5f;
  const HfRect destination={x-radius,y-radius,x+radius,y+radius};
  d->image(icons[index],&destination,0,HF_RGBA(255,255,255,255));
 }
}

static void ml_combat_meters_draw(const HfDraw *d,float health_x,float y,float height){
 uint32_t available=__atomic_load_n(&g_hud_meters_available,__ATOMIC_ACQUIRE);
 const char *const labels[]={"HEAT","FUEL"};
 const uint32_t levels[]={__atomic_load_n(&g_hud_heat,__ATOMIC_ACQUIRE),
                          __atomic_load_n(&g_hud_fuel,__ATOMIC_ACQUIRE)};
 const HfColour colors[]={ml_heat_colour(levels[0],__atomic_load_n(&g_hud_flags,__ATOMIC_ACQUIRE)),
                          HF_RGBA(100,198,237,240)};
 for(unsigned i=0;i<2;i++){
  if(!(available&(1u<<i)))continue;
  float center=health_x-(i==0 && (available&ML_HUD_FUEL)?56.f:23.f);
  float bottom=y+height-18.f;
  if(i==0){
   const float radius=ML_CLIMATE_ICON_SIZE*.5f;
   ml_combat_climate_icon(d,center-6.f-ML_HUD_CLIMATE_GAP-radius,bottom-radius);
  }
  d->rect(center-6.f,y,center+6.f,bottom,HF_RGBA(15,24,25,170),C_BORDER,1.f);
  if(levels[i]){
   float fill=(bottom-y-2.f)*levels[i]/1000.f;
   d->rect(center-5.f,bottom-1.f-fill,center+5.f,bottom-1.f,colors[i],0,0);
  }
  d->text(center,bottom+5.f,labels[i],11,HF_FACE_TITLE,HF_ALIGN_CENTRE,C_TEXT);
 }
}

static int ml_combat_layers_draw(const HfDraw *d,const MlCombatHud *hud,float ammo_x){
 unsigned frame=hud->frame-1;
 const MlHudArtwork *art=&ml_hud_artwork[frame];
 if(!d->image || !d->image_create ||
    ml_hud_layers_loaded[frame]!=ML_HUD_IMAGE_COUNT)return 0;
 HfImage **images=ml_hud_layer_images[frame];
 for(unsigned i=0;i<ML_HUD_IMAGE_COUNT;i++){
  if(!images[i])images[i]=d->image_create(art->width,art->height,ml_hud_layer_pixels[frame][i]);
  if(!images[i])return 0;
 }
 float height=d->height*.28f;
 if(height>293.f)height=293.f;
 float width=height*art->width/art->height;
 float right=ml_hud_health_right(d,ammo_x,&width);
 if(width<100.f)return 0;
 height=width*art->height/art->width;
 float y=d->height-height-100.f;
 float x=right-width;
 ml_combat_meters_draw(d,x,y,height);
 HfRect destination={x,y,right,y+height};
 int clip=d->clip_push && d->clip_pop;
 if(clip)d->clip_push(x,0.f,right,d->height);
 MlHudHp health[]={hud->hull,ml_combat_zone(hud,0),ml_combat_zone(hud,1),
                   ml_combat_zone(hud,3),ml_combat_zone(hud,4),ml_combat_zone(hud,5)};
 for(unsigned i=0;i<6;i++){
  HfColour tint=ml_combat_tone(health[i])&0x00ffffffu;
  unsigned alpha=health[i].current==health[i].maximum?72u:148u;
  d->image(images[i],&destination,0,tint|(alpha<<24));
 }
 d->image(images[6],&destination,0,HF_RGBA(255,255,255,218));
 static const char *const labels[]={"SCOUT FRAME","PATRIOT FRAME","ASSAULT FRAME"};
 d->text(x+width*.5f,y-12.f,hud->name[0]?hud->name:labels[frame],
         15,HF_FACE_TITLE,HF_ALIGN_CENTRE,C_TEXT);
 for(unsigned i=0;i<6;i++)
  ml_combat_overlay_value(d,x+width*art->anchors[i][0],y+height*art->anchors[i][1],health[i]);
 /* The supplied front plate has no arm or rear-cockpit fills. */
 const char *const extra_labels[]={"R ARM","REAR","L ARM"};
 MlHudHp extra[]={hud->arms[1].hp,ml_combat_zone(hud,2),hud->arms[0].hp};
 for(unsigned i=0;i<3;i++){
  float column=x+width*(1.f+2.f*i)/6.f;
  d->text(column,y+height+3.f,extra_labels[i],10,HF_FACE_BODY,HF_ALIGN_CENTRE,C_TEXT);
  ml_combat_overlay_value(d,column,y+height+18.f,extra[i]);
 }
 unsigned remaining=0;
 for(unsigned i=0;i<hud->count;i++){
  const MlHudRegion *z=&hud->regions[i];
  if(!z->owner) {
   int depicted=0;
   for(unsigned n=0;n<sizeof ml_combat_zone_names/sizeof *ml_combat_zone_names;n++)
    if(z->name==ml_combat_zone_names[n].hash){depicted=1;break;}
   if(depicted)continue;
  }else if(z->hp.current==hud->arms[z->owner-1].hp.current &&
           z->hp.maximum==hud->arms[z->owner-1].hp.maximum)continue;
  char label[22],n[8],value[24];
  ml_copy(label,sizeof label,z->owner==1?"L zone ":z->owner==2?"R zone ":"Zone ");
  ui_uint(n,sizeof n,z->index+1);
  ml_cat(label,sizeof label,n);
  ml_combat_number(value,sizeof value,z->hp);
  float column=x+(remaining%2)*width*.5f;
  float line=y+height+38.f+(remaining/2)*15.f;
  d->text(column,line,label,10,HF_FACE_BODY,HF_ALIGN_LEFT,C_TEXT);
  d->text(column+width*.48f,line,value,10,HF_FACE_BODY,HF_ALIGN_RIGHT,ml_combat_tone(z->hp));
  if(++remaining==6)break;
 }
 if(clip)d->clip_pop();
 return 1;
}


static void ml_combat_health_draw(const HfDraw *d,const MlCombatHud *data,float ammo_x){
 const MlCombatHud hud=*data;
 if(ml_combat_layers_draw(d,data,ammo_x))return;
 static const char *const frames[]={"SCOUT FRAME","PATRIOT FRAME","ASSAULT FRAME"};
 float width=hud.count<=18?316.f:440.f;
 float right=ml_hud_health_right(d,ammo_x,&width);
 if(width<230.f)return;
 unsigned cols=hud.count<=18?2u:hud.count<=54?3u:4u;
 unsigned rows=(hud.count+cols-1)/cols;
 float step=16.f;
 /* Keep the map's side of the screen free even when native map state
  * cannot be observed on this build. */
 float x=right-width;
 float y=d->height*.53f;
 float latest=d->height-50.f-231.f-rows*step;
 if(y>latest)y=latest;
 if(y<40.f)y=40.f;
 if(rows && y+231.f+rows*step>d->height-35.f)
  step=(d->height-35.f-y-231.f)/rows;
 if(step<9.f)step=9.f;
 ml_combat_meters_draw(d,x,y+32.f,145.f);
 int clip=d->clip_push && d->clip_pop;
 if(clip)d->clip_push(x,0.f,right,d->height);
 d->text(x+12,y+17,hud.name[0]?hud.name:frames[hud.frame-1],15,HF_FACE_TITLE,HF_ALIGN_LEFT,C_TEXT);
 ml_combat_schematic(d,&hud,x+width*.5f,y+32.f);
 char value[24];
 ml_combat_number(value,sizeof value,hud.hull);
 d->text(x+12,y+171,"Hull",14,HF_FACE_TITLE,HF_ALIGN_LEFT,C_TEXT);
 d->text(x+width-12,y+171,value,14,HF_FACE_TITLE,HF_ALIGN_RIGHT,ml_combat_tone(hud.hull));
 for(unsigned i=0;i<2;i++){
  ml_combat_number(value,sizeof value,hud.arms[i].hp);
  d->text(x+12,y+191+i*17,i?"Right arm":"Left arm",12,HF_FACE_BODY,HF_ALIGN_LEFT,C_TEXT);
  d->text(x+width-12,y+191+i*17,value,12,HF_FACE_BODY,HF_ALIGN_RIGHT,ml_combat_tone(hud.arms[i].hp));
 }
 for(unsigned i=0;i<hud.count;i++){
  const MlHudRegion *region=&hud.regions[i];
  const char *label=0;
  if(!region->owner)for(unsigned j=0;j<sizeof ml_combat_zone_names/sizeof *ml_combat_zone_names;j++)
   if(region->name==ml_combat_zone_names[j].hash){label=ml_combat_zone_names[j].name;break;}
  char part[32],number[9];
  if(!label){
   ml_copy(part,sizeof part,region->owner==1?"L zone ":region->owner==2?"R zone ":"Zone ");
   ui_uint(number,sizeof number,region->index+1);
   ml_cat(part,sizeof part,number);label=part;
  }
  ml_combat_number(value,sizeof value,region->hp);
  float col=(width-20.f)/cols;
  float left=x+10.f+(i%cols)*col,line=y+231.f+(i/cols)*step;
  d->text(left,line,label,step>12.f?11.f:9.f,HF_FACE_BODY,HF_ALIGN_LEFT,C_TEXT);
  d->text(left+col-7.f,line,value,step>12.f?11.f:9.f,HF_FACE_BODY,HF_ALIGN_RIGHT,ml_combat_tone(region->hp));
 }
 if(clip)d->clip_pop();
}
static void ml_combat_draw(const HfDraw *d,uint32_t unit,float utility_x,float utility_y){
 MlCombatHud hud;
 if(!ml_combat_snapshot(&hud) || hud.unit!=unit || hud.frame<1 || hud.frame>3)return;
 if(!ml_health_map_open())ml_combat_health_draw(d,&hud,utility_x);
 float width=ml_hud_ammo_width(d->width,utility_x);
 static const char *const energy_status[]={"READY","CHARGING","FIRING","COOLING"};
 static const HfColour energy_colors[]={HF_RGBA(100,223,139,255),HF_RGBA(255,223,87,255),
                                       HF_RGBA(242,73,75,255),HF_RGBA(104,184,255,255)};
 char value[40];
 for(unsigned i=0;i<2;i++){
  const MlHudArm *arm=&hud.arms[i];
  float line=utility_y-ML_HUD_ARM_ROWS_ABOVE_UTILITY+i*19.f;
  const float count_x=width*.44f;
  if(arm->reload_seconds && !arm->lost){
   char message[96],seconds[12];
   ml_copy(message,sizeof message,"RELOADING ");
   ml_cat(message,sizeof message,arm->designation[0]?arm->designation:(i?"R ARM":"L ARM"));
   ml_cat(message,sizeof message,"  ");
   ui_uint(seconds,sizeof seconds,arm->reload_seconds);
   ml_cat(message,sizeof message,seconds);ml_cat(message,sizeof message,"s");
   ml_hud_ammo_text(d,utility_x,line,message,13.f,width,C_GOLD);
   continue;
  }
  if(arm->lost)ml_copy(value,sizeof value,"ERROR - WEAPON LOST");
  else if(!arm->present)ml_copy(value,sizeof value,"OFFLINE");
  else if(arm->frame_heat==3u){
   ml_combat_number(value,sizeof value,arm->ammo);
   if(arm->energy_state!=ML_ENERGY_READY){
    ml_cat(value,sizeof value,"  ");
    ml_cat(value,sizeof value,energy_status[arm->energy_state]);
   }
  }else if(arm->frame_heat)ml_copy(value,sizeof value,
   arm->frame_heat==2u && arm->energy_state==ML_ENERGY_COOLING?"FUEL LOCK":energy_status[arm->energy_state]);
  else if(arm->feed_capacity && !arm->ammo.maximum){
   char capacity[10];
   ui_uint(capacity,sizeof capacity,arm->feed_capacity);
   ml_copy(value,sizeof value,"--/");
   ml_cat(value,sizeof value,capacity);
  }else if(arm->reserve_only)value[0]=0;
  else ml_combat_number(value,sizeof value,arm->ammo);
  if(!arm->lost && arm->reserve_kind){
   char spare[10];ui_uint(spare,sizeof spare,arm->spare);
   if(value[0])ml_cat(value,sizeof value," + ");
   ml_cat(value,sizeof value,spare);
   ml_cat(value,sizeof value,arm->reserve_kind==1u?" MAG":" RES");
  }
  const char *label=arm->designation[0]?arm->designation:(i?"R ARM":"L ARM");
  ml_hud_ammo_text(d,utility_x,line,label,13.f,count_x-8.f,C_TEXT);
  HfColour colour=ml_combat_tone(arm->ammo);
  if(arm->lost)colour=HF_RGBA(242,73,75,255);
  else if(arm->frame_heat && (arm->frame_heat!=3u || arm->energy_state!=ML_ENERGY_READY))
   colour=energy_colors[arm->energy_state];
  ml_hud_ammo_text(d,utility_x+count_x,line,value,13.f,width-count_x,colour);
 }
}
#endif


