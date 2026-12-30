#pragma once
static int tune_open,tune_tab,tune_top,tune_selected,tune_error;
static const char *tune_id(int i){return i<ML_FRAMES?g_frames[i].id:g_equip[i-ML_FRAMES].id;}
static const char *tune_title(int i){
 if(i<ML_FRAMES)return g_frames[i].name;
 const char *name=g_equip[i-ML_FRAMES].name;
 int n=ml_str_len(name);
 if(tune_tab!=1 || n<7 || !ml_equal(name+n-7," / Left"))return name;
 static char title[ML_EQUIPMENT][160];
 char *out=title[i-ML_FRAMES];ml_copy(out,160,name);
 if(n-7<160)out[n-7]=0;
 return out;
}
static int tune_list(int ids[ML_FRAMES+ML_EQUIPMENT]){
 static const char *kinds[]={"","weapon","utility","reactor","passive"};
 int n=0;
 if(!tune_tab){
  for(int i=0;i<g_frame_count;i++)if(!ml_frame_paused(g_frames[i].id))ids[n++]=i;
 }else for(int i=0;i<g_equip_count;i++)
  if((tune_tab!=1 || tune_key(g_equip[i].id)==g_equip[i].id) && ml_equal(g_equip[i].kind,kinds[tune_tab]) && !ml_equal(g_equip[i].id,"none"))ids[n++]=ML_FRAMES+i;
 return n;
}
static void tune_begin(void){
 tune_open=1;tune_tab=tune_top=tune_selected=tune_error=0;tune_work=tune_saved;
}
static void tune_page(const HfDraw*d,const HfInput*in){
 static unsigned was_guest;
 if(__atomic_exchange_n(&tune_lock,1u,__ATOMIC_ACQUIRE))return;
 unsigned guest=__atomic_load_n(&tune_state,__ATOMIC_ACQUIRE);
 if(guest)tune_work=tune_live;
 else if(was_guest)tune_work=tune_saved;
 was_guest=guest;
 __atomic_store_n(&tune_lock,0u,__ATOMIC_RELEASE);
 const char *tabs[]={"FRAMES","WEAPONS","UTILITIES","REACTORS","PASSIVES"};
 static const char *field[]={"Integrity","Armor class bonus","Fire rate","Ammunition","Spread","Weapon damage","Heat capacity","Cooling","Fuel capacity","Utility capacity","Utility cooldown","Reload duration","Turn speed","Auxiliary strength"};
 static const int keys[][10]={
  {T_HP,T_ARMOR,T_SPEED,T_HEAT,T_COOL,T_FUEL,T_RELOAD,T_UTILITY,-1},
  {T_HP,T_ARMOR,T_HIT,T_RATE,T_AMMO,T_SPREAD,-1},
  {T_UTILITY,T_DELAY,T_REACH,T_FUEL,T_COOL,T_HP,T_ARMOR,-1},
  {T_HEAT,T_COOL,T_FUEL,T_HP,T_SPEED,T_HIT,T_RELOAD,-1},
  {T_HP,T_ARMOR,T_AMMO,T_HIT,T_RATE,T_SPREAD,T_RELOAD,T_SPEED,T_COOL,-1}};
 if(d->backdrop)d->backdrop(.88f,.68f,3.f);
 ui_rect(d,0,0,d->width,d->height,C_BG,0);
 float x=d->width*.5f-532,y=d->height*.5f-408;
 ui_rect(d,x-24,y-24,1112,864,C_PANEL,C_BORDER);
 ui_txt(d,x,y+16,"EXOLAB EQUIPMENT EDITOR",27,C_GOLD);
 ui_txt(d,x,y+53,guest==TUNE_WAIT?"Waiting for host tuning. Personal settings are on standby.":guest?"Host tuning (read only). Your personal settings resume when you leave.":"Save and restart to apply. Your tuning governs the lobby when you host.",16,C_TEXT);
 for(int i=0;i<5;i++)if(ui_button(d,in,x+i*214,y+82,205,44,tabs[i],i==tune_tab)){
  tune_tab=i;tune_top=tune_selected=0;
 }
 int ids[ML_FRAMES+ML_EQUIPMENT];int n=tune_list(ids);
 if(in->wheel && ui_hot(in,x,y+146,420,535))tune_top-=in->wheel>0?2:-2;
 if(ui_button(d,in,x,y+680,122,40,"PREVIOUS",0))tune_top-=11;
 if(ui_button(d,in,x+284,y+680,122,40,"NEXT",0))tune_top+=11;
 if(tune_top>n-11)tune_top=n-11;if(tune_top<0)tune_top=0;
 if(tune_selected>=n)tune_selected=0;
 char page[40],total[16];ui_uint(page,sizeof page,n?tune_top+1:0);ml_cat(page,sizeof page," / ");
 ui_uint(total,sizeof total,n);ml_cat(page,sizeof page,total);
 ui_txt(d,x+165,y+700,page,15,C_DIM);
 for(int j=0;j<11 && tune_top+j<n;j++){
  int i=tune_top+j,idx=ids[i];
  if(ui_button(d,in,x,y+146+47*j,406,43,tune_title(idx),i==tune_selected))tune_selected=i;
  if(tune_find(&tune_work,tune_id(idx)))ui_rect(d,x+409,y+154+47*j,4,27,C_GOLD,0);
 }
 if(n){
  int idx=ids[tune_selected];const char *id=tune_id(idx);
  float a=x+450;
  ui_marquee(d,a,y+166,603,tune_title(idx),21,C_TEXT);
  ui_txt(d,a,y+201,tune_tab==1?"Applies to both arms of this weapon.":"Loadout modifiers while equipped. Values stack with existing bonuses.",15,C_DIM);
  MlTune row={0};const MlTune *found=tune_find(&tune_work,id);
  if(found)row=*found;else ml_copy(row.id,sizeof row.id,id);
  const MlArsenalDef *arm=tune_tab==1?ml_arsenal_find(id):NULL;
  int pos=0,dirty=0;
  for(int j=0;keys[tune_tab][j]>=0;j++){
   int k=keys[tune_tab][j];
   if(arm && arm->ammo_type==MLA_DEFENSIVE && k!=T_HP && k!=T_ARMOR)continue;
   if(arm && (ml_heat_feed(arm->ammo_type)||ml_is_plasma_repeater(arm)||arm->ammo_type==MLA_TESLA_FEED||arm->ammo_type==MLA_CHEMICAL_FEED) && k==T_AMMO)continue;
   if(arm && (arm->ammo_type==MLA_HEAT_FEED||arm->ammo_type==MLA_TESLA_FEED||arm->ammo_type==MLA_CHEMICAL_FEED) && (k==T_RATE||k==T_SPREAD))continue;
   float yy=y+230+47*pos++;
   ui_txt(d,a,yy+19,field[k],16,C_TEXT);
   int limit=tune_bounds(k);
   if(!guest && ui_button(d,in,a+372,yy,50,38,"-",0) && row.value[k]>-limit){row.value[k]--;dirty=1;}
   if(!guest && ui_button(d,in,a+554,yy,50,38,"+",0) && row.value[k]<limit){row.value[k]++;dirty=1;}
   char text[20];int v=row.value[k];
   if(k==T_ARMOR){text[0]=v<0?'-':'+';text[1]=(char)('0'+(v<0?-v:v));text[2]=0;}
   else{ui_uint(text,sizeof text,100+5*v);ml_cat(text,sizeof text,"%");}
   d->text(a+488,yy+19,text,16,HF_FACE_TITLE,HF_ALIGN_CENTRE,v?C_GOLD:C_TEXT);
  }
  if(!guest && ui_button(d,in,a,y+680,172,40,"RESET ITEM",0)){__builtin_memset(row.value,0,sizeof row.value);dirty=1;}
  if(dirty && !tune_update(&tune_work,&row))tune_error=1;
 }
 if(guest){
  if(ui_button(d,in,x+870,y+756,192,48,"BACK",0))tune_open=0;
  return;
 }
 if(ui_button(d,in,x,y+756,178,48,"RESET ALL",0))tune_work=(MlTuneFile){1,0};
 if(ui_button(d,in,x+714,y+756,140,48,"CANCEL",0))tune_open=0;
 if(ui_button(d,in,x+870,y+756,192,48,"SAVE TUNING",1)){
  if(!__atomic_load_n(&tune_state,__ATOMIC_ACQUIRE) && tune_save()){
   tune_open=0;
   ml_copy(g_feedback,sizeof g_feedback,"TUNING SAVED - RESTART THE GAME TO APPLY");
  }else tune_error=1;
 }
 ui_txt(d,x+199,y+780,tune_error?"Could not save tuning.":tune_fault?"Invalid tuning file. Defaults loaded.":"Gold bars mark modified items. Armor is capped at 6.",15,tune_error||tune_fault?C_GOLD:C_DIM);
}
