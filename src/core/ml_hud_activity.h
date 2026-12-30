#ifndef MECHLAB_HUD_ACTIVITY_H
#define MECHLAB_HUD_ACTIVITY_H
#include "ml_api.h"
#include <stdint.h>
#define ML_HUD_AUTOHIDE_SECONDS 1.65f
/* Game-thread HUD activity tracker. State changes wake immediately; stable
 * resource values hide after 1.65 seconds. Critical heat stays visible.
 * This logic is independent of the overlay renderer and can be unit tested. */
typedef struct MlHudActivity {
 uint32_t unit, heat, fuel, flags;
 float idle;
} MlHudActivity;
static int ml_hud_activity_step(MlHudActivity*s,float dt,uint32_t unit,
 uint32_t heat,uint32_t fuel,uint32_t flags){
 if(!unit){s->unit=0;s->idle=0.f;return 0;}
 if(unit!=s->unit||heat!=s->heat||fuel!=s->fuel||flags!=s->flags){
  s->unit=unit;s->heat=heat;s->fuel=fuel;s->flags=flags;s->idle=0.f;
 }else if(dt>0.f&&dt<.35f){s->idle+=dt;}
 return s->idle<ML_HUD_AUTOHIDE_SECONDS || (flags&ML_FLAG_OVERHEAT)!=0;
}
/* Independent meter activity. Changes to one reserve never wake the other.
 * Each meter's state is deliberately independent of screen visibility. */
#define ML_HUD_HEAT 1u
#define ML_HUD_FUEL 2u
typedef struct MlHudMeters {
 uint32_t unit,heat,fuel,flags;
 float heat_idle,fuel_idle;
} MlHudMeters;
static uint32_t ml_hud_meters_step(MlHudMeters*s,float dt,uint32_t unit,
 uint32_t heat,uint32_t fuel,uint32_t flags){
 if(!s)return 0;
 if(!unit){*s=(MlHudMeters){0};return 0;}
 if(unit!=s->unit){
  s->unit=unit;s->heat=heat;s->fuel=fuel;s->flags=flags;
  s->heat_idle=0.f; /* show heat briefly upon entering the mech */
  s->fuel_idle=ML_HUD_AUTOHIDE_SECONDS; /* full, unused reserve stays hidden */
 }else{
  int heat_changed=heat!=s->heat ||
   ((flags^s->flags)&(ML_FLAG_SPRINTING|ML_FLAG_OVERHEAT));
  int fuel_changed=fuel!=s->fuel ||
   ((flags^s->flags)&(ML_FLAG_JETS_BURNING));
  if(heat_changed)s->heat_idle=0.f;
  else if(dt>0.f&&dt<.35f)s->heat_idle+=dt;
  if(fuel_changed)s->fuel_idle=0.f;
  else if(dt>0.f&&dt<.35f)s->fuel_idle+=dt;
  s->heat=heat;s->fuel=fuel;s->flags=flags;
 }
 uint32_t result=0;
 if(s->heat_idle<ML_HUD_AUTOHIDE_SECONDS ||
    (flags&(ML_FLAG_SPRINTING|ML_FLAG_OVERHEAT)))result|=ML_HUD_HEAT;
 if(s->fuel_idle<ML_HUD_AUTOHIDE_SECONDS ||
    (flags&(ML_FLAG_JETS_BURNING)))result|=ML_HUD_FUEL;
 return result;
}
#endif
