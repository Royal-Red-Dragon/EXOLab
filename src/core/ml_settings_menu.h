#pragma once
static int ml_settings_open,ml_settings_error;
static MlSettings ml_draft;
#include "ml_tuning_menu.h"
static void ui_pref_row(const HfDraw*d,const HfInput*in,float x,float y,const char*label,unsigned *value,unsigned cap){
 ui_txt(d,x,y+20,label,17,C_TEXT);
 if(!cap){
  if(ui_button(d,in,x+448,y,106,40,"ON",*value!=0))*value=1;
  if(ui_button(d,in,x+564,y,106,40,"OFF",!*value))*value=0;
  return;
 }
 unsigned floor=cap==100?10:50;
 char percent[12];ui_uint(percent,sizeof percent,*value);ml_cat(percent,sizeof percent,"%");
 if(ui_button(d,in,x+448,y,52,40,"-",0) && *value>floor)*value-=10;
 d->text(x+559,y+20,percent,17,HF_FACE_TITLE,HF_ALIGN_CENTRE,C_GOLD);
 if(ui_button(d,in,x+618,y,52,40,"+",0) && *value<cap)*value+=10;
}
static void ui_settings_page(const HfDraw*d,const HfInput*in){
 if(d->backdrop)d->backdrop(.88f,.68f,3.f);
 ui_rect(d,0,0,d->width,d->height,C_BG,0);
 float x=d->width*.5f-335,y=d->height*.5f-350;
 ui_rect(d,x-32,y-28,734,756,C_PANEL,C_BORDER);
 ui_txt(d,x,y+16,"EXOLAB SETTINGS",28,C_TEXT);
 if(ui_button(d,in,x+424,y-4,246,42,"EQUIPMENT EDITOR",0))tune_begin();
 ui_txt(d,x,y+58,"SUPER DESTROYER",15,C_GOLD);
 if(ui_button(d,in,x,y+82,325,48,"STANDARD   /   4 TERMINALS",!ml_draft.compact))ml_draft.compact=0;
 if(ui_button(d,in,x+340,y+82,330,48,"COMPACT   /   RIGHTMOST ONLY",ml_draft.compact))ml_draft.compact=1;
 ui_txt(d,x,y+154,"Compact keeps the rightmost terminal clear of the firing range entrance.",15,C_DIM);
 ui_txt(d,x,y+178,"Restart the game after changing layouts to reload the ship.",15,C_TEXT);
 ui_txt(d,x,y+228,"RETICLES AND HIT FEEDBACK",15,C_GOLD);
 ui_pref_row(d,in,x,y+250,"Dynamic reticle scale",&ml_draft.dynamic,200);
 ui_pref_row(d,in,x,y+304,"Center reticle scale",&ml_draft.center,200);
 ui_pref_row(d,in,x,y+358,"Reticle opacity",&ml_draft.opacity,100);
 ui_pref_row(d,in,x,y+412,"Reticle animations",&ml_draft.animate,0);
 ui_pref_row(d,in,x,y+466,"Left and right arm identifiers",&ml_draft.labels,0);
 ui_pref_row(d,in,x,y+520,"Precision hit notifications",&ml_draft.precision,0);
 ui_txt(d,x,y+578,ml_settings_error?"" : g_feedback,12,C_GOLD);
 ui_txt(d,x,y+602,ml_settings_error?"Save failed. Check write access to the MechLab folder.":"These settings apply to all your loadouts on this PC.",15,ml_settings_error?C_GOLD:C_DIM);
 if(ui_button(d,in,x,y+642,214,48,"RESTORE DEFAULTS",0)){
  ml_draft=(MlSettings)ML_PREF_DEFAULT;ml_settings_error=0;
 }
 if(ui_button(d,in,x+350,y+642,130,48,"CANCEL",0))ml_settings_open=0;
 if(ui_button(d,in,x+492,y+642,178,48,"SAVE SETTINGS",1)){
  int changed=ml_draft.compact!=ml_prefs().compact;
  if(ml_pref_save(ml_draft)){
   ml_settings_open=0;
   ml_copy(g_feedback,sizeof g_feedback,changed?"SETTINGS SAVED - RESTART THE GAME TO APPLY TERMINAL LAYOUT":"SETTINGS SAVED");
  }else{ml_settings_error=1;ml_sound_request(ML_SFX_DENY);}
 }
}
