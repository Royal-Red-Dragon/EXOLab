#ifndef EXOLAB_ML_MENU_H
#define EXOLAB_ML_MENU_H

static void ui_colors(void){
 C_BG=HF_RGBA(8,10,12,255);C_PANEL=HF_RGBA(28,30,33,255);
 C_BORDER=HF_RGBA(91,95,99,235);C_ACCENT=HF_RGBA(255,211,59,255);
 C_GOLD=HF_RGBA(255,226,112,255);C_TEXT=HF_RGBA(234,236,237,255);
 C_DIM=HF_RGBA(167,170,174,255);C_SELECT=HF_RGBA(81,70,27,255);
}
static int ui_hit(const HfInput*in,float x,float y,float w,float h){
 return in&&(in->pressed&HF_MOUSE_LEFT)&&in->x>=x&&in->x<=x+w&&in->y>=y&&in->y<=y+h;
}
static int ui_hot(const HfInput*in,float x,float y,float w,float h){
 return in&&in->x>=x&&in->x<=x+w&&in->y>=y&&in->y<=y+h;
}
static void ui_rect(const HfDraw*d,float x,float y,float w,float h,HfColour fill,HfColour border){
 d->rect(x,y,x+w,y+h,fill,border,1.1f);
}
static void ui_txt(const HfDraw*d,float x,float y,const char*s,float size,HfColour c){
 if(s&&s[0])d->text(x,y,s,size,HF_FACE_BODY,HF_ALIGN_LEFT,c);
}
/* An overflow-safe marquee. Text remains stationary when it fits; otherwise
 * pause at the beginning, glide to the end, pause, and reset after a cycle.
 * clip_push/pop stop labels from drawing beyond adjacent controls. */
static void ui_marquee(const HfDraw*d,float x,float y,float w,const char*s,float size,HfColour c){
 if(!s||!s[0]||w<=1.f)return;
 if(!d->text_width||!d->clip_push||!d->clip_pop){ui_txt(d,x,y,s,size,c);return;}
 float tw=d->text_width(s,size,HF_FACE_BODY);
 if(tw<=w){ui_txt(d,x,y,s,size,c);return;}
 float distance=tw-w+4.f,travel=distance/32.f;
 float period=1.55f+travel+1.15f;
 float elapsed=g_ui_time;
 while(elapsed>=period)elapsed-=period;
 float shift=0.f;
 if(elapsed>1.55f){shift=(elapsed-1.55f)*32.f;if(shift>distance)shift=distance;}
 d->clip_push(x,y-size*.8f,x+w,y+size*.8f);
 ui_txt(d,x-shift,y,s,size,c);
 d->clip_pop();
}
static void ui_trunc(const HfDraw*d,float x,float y,const char*s,float size,HfColour c,int chars){
 ui_marquee(d,x,y,(float)chars*size*.54f,s,size,c);
}
/* The card is rendered once at the end of the frame, above every panel.
 * The hover key must remain stable while the pointer stays over a control. */
static void ui_hover_offer(int key,const char*name,const char*body,const char*category,int preview,int external){
 g_hover_candidate.valid=1;g_hover_candidate.key=key;
 g_hover_candidate.preview_index=preview;g_hover_candidate.external=external;
 ml_copy(g_hover_candidate.title,sizeof g_hover_candidate.title,name);
 ml_copy(g_hover_candidate.body,sizeof g_hover_candidate.body,body);
 ml_copy(g_hover_candidate.category,sizeof g_hover_candidate.category,category);
}
static void ui_external_marker(const HfDraw*d,float x,float y,const char*key){
 d->circle(x,y,9.f,HF_RGBA(65,53,22,250),HF_RGBA(255,212,63,255),1.7f);
 d->text(x,y+0.5f,"!",15,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(255,212,63,255));
 if(ui_hot(g_ui_input,x-12,y-12,24,24)){
  /* Position and field name define a stable key; never based on pointer lifetime. */
  int hk=1000000+(int)(x*3.f)+(int)(y*491.f);
  ui_hover_offer(hk,"Externally Modified Value",
   "Current scanned value is the new baseline. This warning does not change its stat color.",
   "EXTERNAL MODIFICATION",-1,1);
 }
 (void)key;
}
static float ui_wrapped(const HfDraw*d,float x,float y,float max_w,const char*s,float size,int max_lines,HfColour color){
 if(!s)return y;
 char line[208];int pos=0,lines=0;
 while(*s&&lines<max_lines){
  int n=0,line_end=0;
  while(s[n]&&s[n]!='\n'&&n<204){
   line[n]=s[n];line[n+1]=0;
   float width=d->text_width?d->text_width(line,size,HF_FACE_BODY):(float)(n+1)*size*.55f;
   if(width>max_w&&n>0)break;
   if(s[n]==' '||s[n]=='-')line_end=n+1;
   n++;
  }
  if(s[n]=='\n'&&n==0){s++;y+=size+6.f;lines++;continue;}
  int taken=n;
  if(s[n]&&s[n]!='\n'&&line_end>0&&line_end<n)taken=line_end;
  if(taken<1)taken=1;
  for(int i=0;i<taken;i++)line[i]=s[i];line[taken]=0;
  d->text(x,y,line,size,HF_FACE_BODY,HF_ALIGN_LEFT,color);
  y+=size+7.f;lines++;
  s+=taken;
  if(*s=='\n')s++;
  while(*s==' ')s++;
  pos++;
 }
 (void)pos;
 return y;
}
static void ui_hover_draw(const HfDraw*d,const HfInput*in){
 if(!in)return;
 if(g_hover_candidate.valid){
  if(g_hover_key==g_hover_candidate.key){if(g_hover_time<60.f)g_hover_time+=g_frame_dt;}
  else {g_hover_key=g_hover_candidate.key;g_hover_time=0.f;}
 }else{g_hover_key=-1;g_hover_time=0.f;}
 if(!g_hover_candidate.valid||g_hover_time<.40f)return;
 const MlHoverCard*c=&g_hover_candidate;
 const int long_body=ml_str_len(c->body)>160;
 float w=c->external?310.f:long_body?550.f:462.f;
 float h=c->external?96.f:long_body?289.f:237.f;
 float x=in->x+24.f,y=in->y+23.f;
 if(x+w>d->width-10.f)x=in->x-w-22.f;
 if(y+h>d->height-12.f)y=in->y-h-21.f;
 if(x<8.f)x=8.f;if(y<8.f)y=8.f;
 ui_rect(d,x,y,w,h,HF_RGBA(26,28,30,252),c->external?C_GOLD:C_ACCENT);
 ui_txt(d,x+13,y+18,c->category,12,c->external?C_GOLD:C_DIM);
 d->rect(x+12,y+33,x+w-12,y+34,HF_RGBA(98,102,107,220),0,0);
 if(c->external){
  ui_wrapped(d,x+13,y+58,w-26.f,c->title,17,2,C_GOLD);
  ui_txt(d,x+13,y+81,"Read-only scan; edited value = comparison baseline",12,C_DIM);
  return;
 }
 float textx=x+157.f;
 ui_rect(d,x+13,y+49,126.f,126.f,HF_RGBA(17,19,21,255),C_BORDER);
 int index=c->preview_index;
 if(index>=0&&index<g_equip_count&&ml_preview_w[index]){
  ml_preview_draw(d,index,x+15,y+51,122.f,122.f);
 }else{
  /* Light category silhouette: avoids depending on nonexistent art assets. */
  HfColour ic=HF_RGBA(222,187,78,255);
  d->lines((HfPoint[]){{x+37,y+120},{x+110,y+120},{x+110,y+108},{x+37,y+108}},4,ic,3.f,1);
  if(ml_equal(c->category,"weapon")||ml_equal(c->category,"STOCK ARM")){
   d->lines((HfPoint[]){{x+40,y+88},{x+80,y+88},{x+102,y+102},{x+102,y+108}},4,ic,5.f,0);
  }else if(ml_equal(c->category,"passive")){
   d->circle(x+76,y+95,22.f,0,ic,3.f);
   d->circle(x+76,y+95,7.f,ic,0,0);
  }else{
   d->circle(x+76,y+95,25.f,0,ic,2.f);
  }
  d->text(x+76,y+154,"NO IMAGE",12,HF_FACE_BODY,HF_ALIGN_CENTRE,C_DIM);
 }
 float title_end=ui_wrapped(d,textx,y+56,w-(textx-x)-17.f,c->title,18,3,C_ACCENT);
 ui_wrapped(d,textx,title_end+6.f,w-(textx-x)-19.f,c->body,14,long_body?8:5,C_TEXT);
 d->rect(x+13,y+h-42.f,x+w-13,y+h-41.f,HF_RGBA(59,62,66,200),0,0);
 ui_txt(d,x+14,y+h-19.f,"Equipment information / pre-deployment preview",12,C_DIM);
}

static int ui_button(const HfDraw*,const HfInput*,float,float,float,float,const char*,int);
static const char*ui_slot_selected_name(int slot);
/* No CRT: bounded numeric formatting for the UI, with fixed-point precision. */
static void ui_uint(char*out,int cap,unsigned int n){
 char temp[20];int k=0;do{temp[k++]=(char)('0'+n%10u);n/=10u;}while(n&&k<18);
 int p=0;while(k&&p<cap-1)out[p++]=temp[--k];out[p]=0;
}
static void ui_number(char*out,int cap,float f,int decimals){
 if(cap<3)return;
 if(!(f>=-9999999.f&&f<=9999999.f)){ml_copy(out,cap,"N/A");return;}
 int negative=f<0.f;if(negative)f=-f;
 unsigned scale=decimals==2?100u:decimals==1?10u:1u;
 unsigned v=(unsigned)(f*(float)scale+.5f);
 unsigned whole=v/scale;unsigned frac=v%scale;
 char temp[32];ui_uint(temp,sizeof temp,whole);out[0]=0;
 if(negative)ml_cat(out,cap,"-");ml_cat(out,cap,temp);
 if(decimals>0){
  ml_cat(out,cap,".");
  if(decimals==2 && frac<10u)ml_cat(out,cap,"0");
  ui_uint(temp,sizeof temp,frac);ml_cat(out,cap,temp);
 }
}
static void ui_stat_row_ex(const HfDraw*d,float x,float y,float w,const char*label,float base,float effective,int dp,int higher_good,const char*unit,int known,int external){
 external=0; /* External-change marks are paused while attribution is verified. */
 ui_txt(d,x,y,label,15,C_DIM);
 char a[42],b[42],whole[114]={0};
 if(!known){ml_copy(whole,sizeof whole,"NOT AVAILABLE");}
 else{
  ui_number(a,sizeof a,base,dp);ui_number(b,sizeof b,effective,dp);
  if(effective>base+.0001f||effective<base-.0001f){
   ml_copy(whole,sizeof whole,a);ml_cat(whole,sizeof whole," > ");ml_cat(whole,sizeof whole,b);
  }else ml_copy(whole,sizeof whole,b);
  if(unit&&unit[0]){ml_cat(whole,sizeof whole," ");ml_cat(whole,sizeof whole,unit);}
 }
 HfColour c=C_TEXT;
 if(known){
  int delta=effective>base+.0001f?1:effective<base-.0001f?-1:0;
  if(delta)c=(delta==higher_good)?HF_RGBA(119,240,162,255):HF_RGBA(255,117,104,255);
 }
 d->text(x+w-(external?28.f:0.f),y,whole,16,HF_FACE_BODY,HF_ALIGN_RIGHT,c);
 if(external)ui_external_marker(d,x+w-17.f,y,label);
 d->rect(x,y+12,x+w,y+13,HF_RGBA(55,57,59,120),0,0);
}
static const char*ui_selected_stats_id(int slot){
 if(!g_frame_count)return "";
 const MlFrame*f=&g_frames[g_frame_index];
 if(slot<0||slot>=f->slots)return "";
 const char*id=g_work.item_ids[slot];
 /* Combat passives affect weapons but have no WeaponData record of their own.
  * Show the first installed arm's effective statistics instead. */
 if(ml_equal(f->slot[slot].kind,"passive")&&g_stats_tab==2){
  for(int k=0;k<f->slots;k++)if(ml_equal(f->slot[k].kind,"weapon"))
   return ui_selected_stats_id(k);
 }
 if(!id[0]&&(ml_is_builtin_frame(f->id))){
  if(ml_equal(f->slot[slot].id,"weapon.left_arm"))return ML_W_PATRIOT_ROCKET_L;
  if(ml_equal(f->slot[slot].id,"weapon.right_arm"))return ML_W_PATRIOT_GATLING_R;
 }
 return id;
}
static MlPassiveRule ui_preview_passive(void){
 return ml_native_profile_passives(&g_work);
}
static MlReactorValues ui_preview_reactor(MlReactorRule rule){
 MlReactorValues standard=ml_reactor_resources(ml_reactor_standard(),rule);
 if(g_frame_index<0||g_frame_index>=g_frame_count)return standard;
 const MlFrame*f=&g_frames[g_frame_index];
 for(int i=0;i<f->slots;i++)if(ml_equal(f->slot[i].kind,"reactor")){
  const char*id=g_work.item_ids[i];
  for(int e=0;e<g_equip_count;e++)if(ml_equal(g_equip[e].id,id)&&ml_equal(g_equip[e].kind,"reactor"))
   return ml_reactor_resources(g_equip[e].reactor,rule);
 }
 return standard;
}
/* A selected passive can modify more than one system. Keep a cross-system
 * impact summary visible ABOVE the scrolling stat list, so movement penalties
 * on a magazine upgrade are not hidden behind another stats tab. */
static void ui_impact_value(char*line,int cap,const char*name,float value,int multiplied){
 char number[30];ui_number(number,sizeof number,value,2);
 if(line[0])ml_cat(line,cap,", ");
 ml_cat(line,cap,name);ml_cat(line,cap,multiplied?" x":" +");ml_cat(line,cap,number);
}
static float ui_component_impact(const HfDraw*d,float x,float y,float w){
 if(!g_frame_count||g_slot_index<0||g_slot_index>=g_frames[g_frame_index].slots)return 0.f;
 const MlFrame*f=&g_frames[g_frame_index];
 if(!ml_equal(f->slot[g_slot_index].kind,"passive") || !g_work.item_ids[g_slot_index][0])return 0.f;
 MlPassiveRule r=ml_passive_rule(g_work.item_ids[g_slot_index]);
 char frame[200]={0},reactor[200]={0},fuel[200]={0},arms[200]={0};
 if(r.health_mul!=1.f)ui_impact_value(frame,sizeof frame,"Health",r.health_mul,1);
 if(r.armor_add)ui_impact_value(frame,sizeof frame,"Hull armor",(float)r.armor_add,0);
 if(r.distributed_armor_add)ui_impact_value(frame,sizeof frame,"Zone / arm armor",(float)r.distributed_armor_add,0);
 if(r.walk_mul!=1.f)ui_impact_value(frame,sizeof frame,"Walk",r.walk_mul,1);
 if(r.sprint_mul!=1.f)ui_impact_value(frame,sizeof frame,"Sprint",r.sprint_mul,1);
 if(r.turn_mul!=1.f)ui_impact_value(frame,sizeof frame,"Turning",r.turn_mul,1);
 if(r.blast_mul!=1.f)ui_impact_value(frame,sizeof frame,"Incoming blast",r.blast_mul,1);
 if(r.stomp_mul!=1.f)ui_impact_value(frame,sizeof frame,"Stomp damage",r.stomp_mul,1);
 if(r.omni_sprint){if(frame[0])ml_cat(frame,sizeof frame,", ");ml_cat(frame,sizeof frame,"Omnidirectional sprint");}
 if(r.cooling_mul!=1.f)ui_impact_value(reactor,sizeof reactor,"Cooling",r.cooling_mul,1);
 if(r.heat_mul!=1.f)ui_impact_value(reactor,sizeof reactor,"Heat input",r.heat_mul,1);
 if(r.heat_capacity_mul!=1.f)ui_impact_value(reactor,sizeof reactor,"Heat capacity",r.heat_capacity_mul,1);
 if(r.heat_capacity_add!=0.f)ui_impact_value(reactor,sizeof reactor,"Heat capacity",r.heat_capacity_add,0);
 if(r.fuel_capacity_add!=0.f)ui_impact_value(fuel,sizeof fuel,"Fuel capacity",r.fuel_capacity_add,0);
 if(r.fuel_regen_mul!=1.f)ui_impact_value(fuel,sizeof fuel,"Fuel recharge",r.fuel_regen_mul,1);
 if(r.ammo_mul!=1.f)ui_impact_value(arms,sizeof arms,"Both arm ammo",r.ammo_mul,1);
 if(r.rate_mul!=1.f)ui_impact_value(arms,sizeof arms,"Ballistic rate",r.rate_mul,1);
 if(r.all_rate_mul!=1.f)ui_impact_value(arms,sizeof arms,"Fire rate",r.all_rate_mul,1);
 if(r.velocity_mul!=1.f)ui_impact_value(arms,sizeof arms,"Projectile velocity",r.velocity_mul,1);
 if(r.ballistic_velocity_mul!=1.f)ui_impact_value(arms,sizeof arms,"Ballistic velocity",r.ballistic_velocity_mul,1);
 if(r.reload_mul!=1.f)ui_impact_value(arms,sizeof arms,"Reload duration",r.reload_mul,1);
 if(r.weapon_damage_mul!=1.f)ui_impact_value(arms,sizeof arms,"Damage",r.weapon_damage_mul,1);
 if(r.spread_mul!=1.f)ui_impact_value(arms,sizeof arms,"Spread",r.spread_mul,1);
 int count=0;
 if(frame[0])count++;if(reactor[0])count++;if(fuel[0])count++;if(arms[0])count++;
 if(!count)return 0.f;
 float top=y+94.f;
 ui_txt(d,x,top,"SELECTED PASSIVE / CROSS-SYSTEM CHANGES",13,C_GOLD);
 float line=top+24.f;
 if(frame[0]){ui_txt(d,x,line,"CHASSIS",12,C_GOLD);ui_marquee(d,x+95.f,line,w-95.f,frame,13,C_TEXT);line+=21.f;}
 if(reactor[0]){ui_txt(d,x,line,"REACTOR",12,C_GOLD);ui_marquee(d,x+95.f,line,w-95.f,reactor,13,C_TEXT);line+=21.f;}
 if(fuel[0]){ui_txt(d,x,line,"FUEL",12,C_GOLD);ui_marquee(d,x+95.f,line,w-95.f,fuel,13,C_TEXT);line+=21.f;}
 if(arms[0]){ui_txt(d,x,line,"BOTH ARMS",12,C_GOLD);ui_marquee(d,x+95.f,line,w-95.f,arms,13,C_TEXT);line+=21.f;}
 return line-(y+89.f)+11.f;
}

/* Continuous, scrollable statistics. Keep every field visible in a single
 * tab: chassis, heat, fuel and zones; or both mounted arms. */
static float ui_stats_section(const HfDraw*d,float x,float y,float w,const char*heading){
 d->rect(x,y-7,x+w,y-6,C_BORDER,0,0);
 ui_txt(d,x,y+16,heading,16,C_GOLD);
 return y+49.f;
}
static float ui_stats_row(const HfDraw*d,float x,float y,float w,const char*label,
 float base,float effect,int decimals,int good,const char*unit,int known,int external){
 ui_stat_row_ex(d,x,y,w,label,base,effect,decimals,good,unit,known,external);
 return y+33.f;
}
static float ui_stats_message(const HfDraw*d,float x,float y,const char*message){
 ui_txt(d,x,y+4,message,13,C_DIM);return y+31.f;
}
static void ui_stats_scrollbar(const HfDraw*d,const HfInput*in,
 float x,float y,float w,float h,float total,float head){
 float view=h-head-23.f;
 if(view<70.f)view=70.f;
 float max=total-view;
 if(max<0.f)max=0.f;
 if(ui_hot(in,x+4,y+head,w-8,h-head-14.f)&&in->wheel!=0.f){
  g_stats_scroll-=in->wheel*56.f;
 }
 if(g_stats_scroll<0.f)g_stats_scroll=0.f;
 if(g_stats_scroll>max)g_stats_scroll=max;
 if(max>0.f){
  float track=y+head,track_h=h-head-16.f;
  float thumb=track_h*view/total;
  if(thumb<36.f)thumb=36.f;
  float offset=(track_h-thumb)*g_stats_scroll/max;
  d->rect(x+w-9,track,x+w-6,track+track_h,C_BORDER,0,0);
  d->rect(x+w-12,track+offset,x+w-3,track+offset+thumb,C_ACCENT,0,0);
 }
}
static void ui_stats_frame(const HfDraw*d,const HfInput*in,float x,float y,float w,float h){
 ui_rect(d,x,y,w,h,HF_RGBA(17,19,21,255),C_BORDER);
 ui_txt(d,x+18,y+64,"FRAME SYSTEMS / CONFIGURED VALUES",18,C_ACCENT);
 if(!g_frame_count){ui_txt(d,x+20,y+110,"NO FRAME SELECTED",15,C_DIM);return;}
 int soldier=ml_equal(g_frames[g_frame_index].id,"somethinglurks.frame.soldier");
 int assault=ml_equal(g_frames[g_frame_index].id,"somethinglurks.frame.assault");
 if(!ml_is_builtin_frame(g_frames[g_frame_index].id)){
  ui_txt(d,x+20,y+108,"FRAME STATS ADAPTER NOT PROVIDED",15,C_GOLD);return;
 }
 const MlChassisStat*fs=assault?&ml_assault_stats:soldier?&ml_soldier_stats:&ml_scout_stats;
 int ready=__atomic_load_n(&ml_stats_ready,__ATOMIC_ACQUIRE)&&fs->known;
 MlPassiveRule e=ui_preview_passive();
 MlReactorRule power=ml_profile_reactor(&g_work);
 MlReactorValues r=ui_preview_reactor(power);
 for(int i=0;i<g_frames[g_frame_index].slots;i++)if(ml_equal(g_frames[g_frame_index].slot[i].id,"utility.2")){
  if(ml_equal(g_work.item_ids[i],ML_U_ARCTIC))r.heat_dissipation*=1.8f;
  if(ml_equal(g_work.item_ids[i],ML_U_MULE))r.fuel_capacity*=2.f;
 }

 e.health_mul*=power.core_health;
 e.walk_mul*=power.movement;
 e.sprint_mul*=power.movement;
 e.heat_mul*=power.heat;
 float a=x+20.f,ww=w-53.f,extra=ui_component_impact(d,a,y,ww);
 float head=extra>0.f?98.f+extra:90.f;
 float first=y+head+24.f,cy=first-g_stats_scroll;
 if(d->clip_push)d->clip_push(x+13,y+head,x+w-17,y+h-14);
 cy=ui_stats_section(d,a,cy,ww,"CHASSIS / MOBILITY");
 float hull=(float)fs->base_health,constitution=(float)fs->base_constitution,armor=(float)fs->base_armor;
 MlArmorBalance hull_balance=ml_armor_balance(fs->base_armor,e.armor_add,e.health_mul);
 cy=ui_stats_row(d,a,cy,ww,"Hull",hull,(float)(int)(hull*hull_balance.integrity+.5f),0,1,"HP",ready,!!(fs->external&MLX_HEALTH));
 cy=ui_stats_row(d,a,cy,ww,"Constitution",constitution,(float)(int)(constitution*hull_balance.integrity+.5f),0,1,"HP",ready,!!(fs->external&MLX_CONSTITUTION));
 cy=ui_stats_row(d,a,cy,ww,"Main armor",armor,(float)hull_balance.armor,0,1,"class",ready,!!(fs->external&MLX_ARMOR));
 cy=ui_stats_row(d,a,cy,ww,"Turning",fs->turning,fs->turning*power.turn*e.turn_mul,1,1,"deg/s",ready&&fs->turning>0,!!(fs->external&MLX_TURNING));
 float walk=assault?ML_ASSAULT_WALK_SPEED_MPS:5.f;
 cy=ui_stats_row(d,a,cy,ww,"Walk speed (est.)",walk,exolab_gait_speed(walk*e.walk_mul),2,1,"m/s",1,0);
 float sprint=assault?ML_ASSAULT_SPRINT_SPEED_MPS:soldier?10.f:12.5f;
 cy=ui_stats_row(d,a,cy,ww,"Sprint speed (est.)",sprint,exolab_gait_speed(sprint*e.sprint_mul),2,1,"m/s",1,0);
 if(e.omni_sprint)cy=ui_stats_message(d,a,cy,"Omnidirectional sprint enabled");
 cy=ui_stats_section(d,a,cy+16.f,ww,"REACTOR / THERMAL SYSTEMS");
 cy=ui_stats_row(d,a,cy,ww,"Heat capacity",100.f,r.heat_capacity*e.heat_capacity_mul+e.heat_capacity_add,0,1,"HU",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Sprint heat input",16.6667f,16.6667f*e.heat_mul,2,-1,"HU/s",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Cooling rate",12.5f,r.heat_dissipation*e.cooling_mul,2,1,"HU/s",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Cooling delay",1.5f,r.heat_cooling_delay,2,-1,"s",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Overheat threshold",100.f,r.heat_capacity*e.heat_capacity_mul+e.heat_capacity_add,0,1,"HU",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Recovery below",50.f,(r.heat_capacity*e.heat_capacity_mul+e.heat_capacity_add)*r.restart_fraction,1,1,"HU",1,0);
 if(power.meltdown_seconds>0.f)
  cy=ui_stats_message(d,a,cy,"Hellbomb on destruction or 10 seconds of overheat");
 if(power.utility_cooldown!=1.f)
  cy=ui_stats_row(d,a,cy,ww,"Smoke cooldown",12.f,12.f*power.utility_cooldown,1,-1,"s",1,0);
 if(power.energy_damage!=1.f || power.energy_charge!=1.f){
  cy=ui_stats_row(d,a,cy,ww,"Energy damage (future)",1.f,power.energy_damage,2,1,"x",1,0);
  cy=ui_stats_row(d,a,cy,ww,"Energy charge time (future)",1.f,power.energy_charge,2,-1,"x",1,0);
 }
 cy=ui_stats_section(d,a,cy+16.f,ww,"FUEL / PROPULSION SYSTEMS");
 cy=ui_stats_row(d,a,cy,ww,"Fuel capacity",100.f,r.fuel_capacity+e.fuel_capacity_add,0,1,"units",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Fuel recharge",12.5f,r.fuel_recharge*e.fuel_regen_mul,2,1,"/s",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Recharge delay",1.25f,r.fuel_recharge_delay,2,-1,"s",1,0);
 if(!soldier&&!assault){
  cy=ui_stats_row(d,a,cy,ww,"Jump-jet launch",8.f,8.f,0,-1,"fuel",1,0);
  cy=ui_stats_row(d,a,cy,ww,"Dodge launch",33.f,33.f,0,-1,"fuel",1,0);
  cy=ui_stats_row(d,a,cy,ww,"Powered thrust",40.f,40.f,0,-1,"fuel/s",1,0);
 }else cy=ui_stats_message(d,a,cy,"No built-in jump-jets; fuel can support add-ons");
 cy=ui_stats_section(d,a,cy+16.f,ww,"DAMAGE ZONES / GAME DATA");
 if(!ready)cy=ui_stats_message(d,a,cy,"Private chassis records not yet available");
 else for(int i=0;i<fs->zones;i++){
  const MlZoneStat*z=&fs->zone[i];
  static const char*labels[]={"Cockpit front left","Cockpit front right","Cockpit rear","Hips","Leg right","Leg left","Light right front","Light left front"};
  char name[60],num[16];
  if(z->id>=0 && z->id<8)ml_copy(name,sizeof name,labels[z->id]);
  else{ui_uint(num,sizeof num,(unsigned)z->id);ml_copy(name,sizeof name,"ZONE ");ml_cat(name,sizeof name,num);}
  float factor=e.zone_health_mul*(z->id<8?power.module_health:1.f)*(z->id<3?e.cockpit_mul:1.f);
  MlArmorBalance balance=ml_armor_balance(z->armor,e.distributed_armor_add,factor);
  char val[80],hp[16],ar[16];
  ui_uint(hp,sizeof hp,(unsigned)(z->health*balance.integrity+.5f));
  ui_uint(ar,sizeof ar,balance.armor);
  ml_copy(val,sizeof val,hp);ml_cat(val,sizeof val," HP / ARMOR ");ml_cat(val,sizeof val,ar);
  ui_txt(d,a,cy,name,14,C_DIM);
  d->text(a+ww,cy,val,14,HF_FACE_BODY,HF_ALIGN_RIGHT,C_TEXT);
  
  d->rect(a,cy+12.f,a+ww,cy+13.f,C_BORDER,0,0);
  cy+=32.f;
 }
 if(d->clip_pop)d->clip_pop();
 ui_stats_scrollbar(d,in,x,y,w,h,cy-(first-g_stats_scroll)+20.f,head);
}
/* Only a saved profile changes engine records; draft stats are read-only. */
static int ui_stats_has_draft(void){
 if(g_active_profile<0||g_active_profile>=g_profile_count)return 1;
 const MlProfile *saved=&g_profiles[g_active_profile];
 if(!ml_equal(saved->frame_id,g_work.frame_id))return 1;
 for(int i=0;i<ML_SLOTS;i++)if(!ml_equal(saved->item_ids[i],g_work.item_ids[i]))return 1;
 return 0;
}
static float ui_arm_stats_rows(const HfDraw*d,float a,float cy,float ww,const MlArmStat*s,
 const MlPassiveRule*rule,MlReactorRule power,int ballistic,int provider,int draft,int assault){
 if(!s||!s->known)return ui_stats_message(d,a,cy,"No readable private arm record");
 MlWeaponPreview projection=ml_weapon_preview(s,rule,provider&&draft);
 if(s->health>0){
  MlArmorBalance arm=ml_armor_balance(s->armor,rule->arm_armor_add+rule->distributed_armor_add+assault,
                                       power.arm_health*rule->arm_mul*(assault?2.5f:1.f));
  cy=ui_stats_row(d,a,cy,ww,"Arm health",(float)s->health,(float)(int)(s->health*arm.integrity+.5f),0,1,"HP",1,!!(s->external&MLX_HEALTH));
  cy=ui_stats_row(d,a,cy,ww,"Arm armor",(float)s->armor,(float)arm.armor,0,1,"class",1,!!(s->external&MLX_ARMOR));
 }else if(s->feed==MLA_RAIL_FEED || ml_single_round_reload(s->feed) || s->feed==MLA_TESLA_FEED){
  cy=ui_stats_message(d,a,cy,"Arm health / armor: no separate native record");
 }
 if(ml_spray_uses_fuel(s->feed)){
  cy=ui_stats_message(d,a,cy,"Ammunition / fuel: Reactor Fuel");
  cy=ui_stats_row(d,a,cy,ww,"Fuel consumption",ML_CHEMICAL_FUEL_PER_SECOND,
                  ML_CHEMICAL_FUEL_PER_SECOND,1,-1,"units/s",1,0);
  cy=ui_stats_message(d,a,cy,"Effects: Gas and Acid Storm");
 }
 if(s->feed==MLA_TESLA_FEED){
  cy=ui_stats_message(d,a,cy,"Ammunition / fuel: Reactor Heat");
  cy=ui_stats_row(d,a,cy,ww,"Heat purge per shot",ML_TESLA_FIRING_HEAT_PURGE,
                  ML_TESLA_FIRING_HEAT_PURGE,0,1,"HU",1,0);
 }
 if(s->reload_seconds>0.f)
  cy=ui_stats_row(d,a,cy,ww,"Reload time",s->reload_seconds,s->reload_seconds*rule->reload_mul,2,-1,"s",1,0);
 if(s->frame_heat){
  cy=ui_stats_row(d,a,cy,ww,s->feed==MLA_TESLA_FEED?"Heat while charging":"Frame heat while firing",s->heat_per_second,
                  s->heat_per_second*power.heat*rule->heat_mul,1,-1,"HU/s",1,0);
  if(s->feed==MLA_TESLA_FEED)cy=ui_stats_row(d,a,cy,ww,"Heat while holding",ML_TESLA_HELD_HEAT_PER_SECOND,
                  ML_TESLA_HELD_HEAT_PER_SECOND*power.heat*rule->heat_mul,1,-1,"HU/s",1,0);
  if(s->charge_seconds>0.f)
   cy=ui_stats_row(d,a,cy,ww,"Charge time",s->charge_seconds,
                   s->charge_seconds*power.energy_charge*rule->charge_mul,2,-1,"s",1,0);
  if(power.meltdown_seconds>0.f)cy=ui_stats_message(d,a,cy,"Prometheus allows firing during overheat");
 }
 if(s->is_shield)return ui_stats_message(d,a,cy,"Defensive shield - no ballistic data");
 if(s->ammo){
  float base=s->base_ammo>0.f?s->base_ammo:(float)s->ammo;
  float value=ml_single_round_reload(s->feed)?base:provider?projection.ammo:(float)(uint32_t)(base*rule->ammo_mul+.5f);if(value>2047.f)value=2047.f;
  cy=ui_stats_row(d,a,cy,ww,"Ammunition / feed",base,value,0,1,"rounds",1,!!(s->external&MLX_AMMO));
 }
 if(ml_single_round_reload(s->feed) && s->base_spare>0.f){
  float reserve=(float)(uint32_t)(s->base_spare*ml_profile_reserve_mul(&g_work,rule->ammo_mul)+.5f);
  cy=ui_stats_row(d,a,cy,ww,"Reserve shells",s->base_spare,reserve>2047.f?2047.f:reserve,0,1,"",1,!!(s->external&MLX_SPARE));
 }else if(s->magazines>0&&s->spare>0)cy=ui_stats_row(d,a,cy,ww,"Reserve magazines",(float)s->spare,(float)s->spare,0,1,"",1,!!(s->external&MLX_SPARE));
 if(!s->magazines&&s->spare>0){
  float baseline=s->base_spare>0.f?s->base_spare:(float)s->spare;
  float reserve=(provider&&draft&&(s->preview_mask&MLPV_AMMO))?(float)(uint32_t)(baseline*rule->ammo_mul+.5f):(float)s->spare;
  if(reserve>2047.f)reserve=2047.f;
  cy=ui_stats_row(d,a,cy,ww,"Spare rounds (feed)",baseline,reserve,0,1,"rounds",1,!!(s->external&MLX_SPARE));
 }
 if(s->known_rate&&s->rpm>0.f){
  float rpm=provider?projection.rpm:s->base_rpm*(ballistic?rule->rate_mul:1.f);
  if(power.fire_rate!=1.f || rule->all_rate_mul!=1.f)
   rpm=s->base_rpm*(ballistic?rule->rate_mul:1.f)*power.fire_rate*rule->all_rate_mul;
  cy=ui_stats_row(d,a,cy,ww,"Rate of fire",s->base_rpm,rpm,1,1,"RPM",1,!!(s->external&MLX_RATE));
 }
 if(s->known_spinup&&s->spinup>0.f)cy=ui_stats_row(d,a,cy,ww,"Spin-up",s->spinup,s->spinup,2,-1,"s",1,!!(s->external&MLX_SPINUP));
 if(s->known_windup&&s->windup>0.f)cy=ui_stats_row(d,a,cy,ww,"Wind-up",s->windup,s->windup,2,-1,"s",1,!!(s->external&MLX_WINDUP));
 if(s->known_spread&&s->spread_h>0.f)cy=ui_stats_row(d,a,cy,ww,"Horizontal spread",s->base_spread_h,provider?projection.spread_h:s->base_spread_h*rule->spread_mul,2,-1,"mrad",1,!!(s->external&MLX_SPREAD_H));
 if(s->known_spread&&s->spread_v>0.f)cy=ui_stats_row(d,a,cy,ww,"Vertical spread",s->base_spread_v,provider?projection.spread_v:s->base_spread_v*rule->spread_mul,2,-1,"mrad",1,!!(s->external&MLX_SPREAD_V));
 if(s->known_damage){
  const float damage_scale=rule->weapon_damage_mul*(ml_heat_feed(s->feed)?power.energy_damage*rule->energy_damage_mul:1.f);
  if(s->damage)cy=ui_stats_row(d,a,cy,ww,s->beam?"Beam damage per hit":"Standard damage",(float)s->damage,(float)s->damage*damage_scale,0,1,"",1,!!(s->external&MLX_DAMAGE));
  if(s->durable_damage)cy=ui_stats_row(d,a,cy,ww,"Durable damage",(float)s->durable_damage,(float)s->durable_damage*damage_scale,0,1,"",1,!!(s->external&MLX_DURABLE));
  if(s->penetration)cy=ui_stats_row(d,a,cy,ww,"Armor penetration",(float)s->penetration,(float)s->penetration,0,1,"",1,!!(s->external&MLX_PEN));
  if(s->stagger)cy=ui_stats_row(d,a,cy,ww,"Stagger",(float)s->stagger,(float)s->stagger,0,1,"",1,!!(s->external&MLX_STAGGER));
  if(s->demolition)cy=ui_stats_row(d,a,cy,ww,"Demolition",(float)s->demolition,(float)s->demolition,0,1,"",1,!!(s->external&MLX_DEMO));
  if(s->status_type)cy=ui_stats_row(d,a,cy,ww,"Status effect ID",(float)s->status_type,(float)s->status_type,0,1,"",1,!!(s->external&MLX_STATUS));
  if(s->status_strength>0.f)cy=ui_stats_row(d,a,cy,ww,"Status buildup",s->status_strength,
   s->status_strength,2,1,"",1,0);
 }
 if(s->charge_damage_max>0.f)
  cy=ui_stats_row(d,a,cy,ww,"Max charge damage multiplier",s->charge_damage_max,s->charge_damage_max,2,1,"x",1,0);
 if(s->known_blast&&s->blast_radius>0.f)cy=ui_stats_row(d,a,cy,ww,"Blast radius",s->blast_radius,s->blast_radius,1,1,"m",1,!!(s->external&MLX_BLAST));
 if(s->projectile_speed>0.f)cy=ui_stats_row(d,a,cy,ww,"Projectile velocity",s->projectile_speed,s->projectile_speed,1,1,"m/s",1,!!(s->external&MLX_VELOCITY));
 return cy;
}
/* Projected settings for the F6 *draft*, not the currently deployed mech.
 * This view uses only values captured on HellForge's game thread. */
static int ui_guidance_uplink_selected(void){
 if(!g_frame_count||g_frame_index<0||g_frame_index>=g_frame_count)return 0;
 const MlFrame*f=&g_frames[g_frame_index];
 for(int k=0;k<f->slots;k++)if(ml_equal(f->slot[k].id,"utility.2"))
  return ml_equal(g_work.item_ids[k],ML_U_WATCHMAN)?2:
      ml_equal(g_work.item_ids[k],"somethinglurks.utility.super-destroyer-guidance-uplink");
 return 0;
}
static float ui_guidance_rows(const HfDraw*d,float a,float cy,float ww,const char*id){
 const MlGuidanceStat*s=ml_guidance_view(id);
 if(!s)return cy;
 cy=ui_stats_section(d,a,cy+10.f,ww,"GUIDANCE / TARGETING");
 if(!s->known)return ui_stats_message(d,a,cy,"Guidance tuning unavailable - refresh stats in the hangar");
 int uplink=ui_guidance_uplink_selected();
 MlGuidanceProjection preview=ml_guidance_project(s->range_m,s->acquire_s,
  (int)s->sensor_bypass,(int)s->global_bypass,uplink);
 cy=ui_stats_row(d,a,cy,ww,"Lock range",s->range_m,preview.range_m,1,1,"m",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Lock-on time",s->acquire_s,preview.acquire_s,2,-1,"s",1,0);
 cy=ui_stats_row(d,a,cy,ww,"Dead Zone warning",s->dead_zone_m,s->dead_zone_m,0,-1,"m",1,0);
 cy=ui_stats_message(d,a,cy,s->profile==1?"Target profile: HEAVY":s->profile==2?"Target profile: ELITE":s->profile==3?"Target profile: CHAFF":"Target profile: unknown");
 cy=ui_stats_message(d,a,cy,preview.bypass_los?"Terrain LOS: BYPASSED":"Terrain LOS: REQUIRED");
 cy=ui_stats_message(d,a,cy,"Loft angle: 30 deg   Relative climb: 18 m");
 if(uplink==2)cy=ui_stats_message(d,a,cy,"HUNTSMAN RADAR: +75% range / up to 1s faster lock");
 if(uplink==1)cy=ui_stats_message(d,a,cy,"SUPER DESTROYER UPLINK: +15% range / target telemetry");
 return cy;
}
static void ui_stats_weapon(const HfDraw*d,const HfInput*in,float x,float y,float w,float h){
 ui_rect(d,x,y,w,h,HF_RGBA(17,19,21,255),C_BORDER);
 if(!g_frame_count)return;
 const MlFrame*f=&g_frames[g_frame_index];
 MlPassiveRule rule=ui_preview_passive();
 const int draft=ui_stats_has_draft();
 ui_txt(d,x+18,y+64,draft?"WEAPON SYSTEMS / DRAFT PREVIEW":"WEAPON SYSTEMS / BOTH MOUNTS",18,C_ACCENT);
 float a=x+20.f,ww=w-53.f,extra=ui_component_impact(d,a,y,ww);
 float head=extra>0.f?98.f+extra:90.f;
 float first=y+head+24.f,cy=first-g_stats_scroll;
 if(d->clip_push)d->clip_push(x+13,y+head,x+w-17,y+h-14);
 int arm=0;
 for(int k=0;k<f->slots;k++){
  if(!ml_equal(f->slot[k].kind,"weapon"))continue;
  if(g_stats_focus_arm==arm && arm>0){
   g_stats_scroll=cy-(first-g_stats_scroll)-12.f; /* focus this arm next frame */
  }
  char heading[110];ml_copy(heading,sizeof heading,arm==0?"LEFT ARM / ":"RIGHT ARM / ");
  ml_cat(heading,sizeof heading,ui_slot_selected_name(k));
  cy=ui_stats_section(d,a,cy+10.f,ww,heading);
  const char*id=ui_selected_stats_id(k);
  const MlArmStat*stats=ml_stats_arm(id);
  const MlArsenalDef*def=ml_arsenal_find(id);
  int provider=ml_stats_is_external(id);
  MlPassiveRule tuned=rule;
  tune_rule(&tuned,tune_find(&tune_live,id),1);
  cy=ui_arm_stats_rows(d,a,cy,ww,stats,&tuned,ml_profile_reactor(&g_work),def?ml_native_ballistic(def):(provider&&stats&&stats->known_rate),provider,draft,ml_equal(f->id,"somethinglurks.frame.assault"));
  cy=ui_guidance_rows(d,a,cy,ww,id);
  arm++;
 }
 g_stats_focus_arm=-1;
 if(!arm)cy=ui_stats_message(d,a,cy,"This frame has no mounted weapon slots");
 if(d->clip_pop)d->clip_pop();
 ui_stats_scrollbar(d,in,x,y,w,h,cy-(first-g_stats_scroll)+20.f,head);
}
static int ui_button(const HfDraw*d,const HfInput*in,float x,float y,float w,float h,const char*label,int selected){
 int id=++g_button_index;
 int hot=ui_hot(in,x,y,w,h);
 if(hot)g_hover_this=id;
 ui_rect(d,x,y,w,h,selected?C_SELECT:(hot?HF_RGBA(55,49,30,255):C_PANEL),selected?C_GOLD:(hot?C_ACCENT:C_BORDER));
 if(selected)d->rect(x+2,y+3,x+5,y+h-3,C_ACCENT,0,0);
 ui_marquee(d,x+12,y+h*.50f,w-24.f,label,15,selected?C_GOLD:C_TEXT);
 if(ui_hit(in,x,y,w,h)){ml_sound_request(ML_SFX_SELECT);return 1;}
 return 0;
}
/* The unified deployment dispatcher requests only this small stable snapshot;
 * it never examines or mutates profile arrays from another module. */
ML_EXPORT uint32_t exolab_active_deployment_frame(void){
 return __atomic_load_n(&g_deployment_frame,__ATOMIC_ACQUIRE);
}
/* Immutable session-lifetime text snapshots. The active snapshot changes only
 * after a saved EXOLab profile is selected or saved. Strings returned to the
 * engine are NEVER modified in place: UI readers may retain their pointers. */
#define EXOLAB_TEXT_SNAPSHOTS 128
#define EXOLAB_TEXT_DESCRIPTION_MAX 1024
typedef struct ExolabTextSnapshot {
 char title[96], upper[96], picker_title[96], description[EXOLAB_TEXT_DESCRIPTION_MAX];
} ExolabTextSnapshot;
static ExolabTextSnapshot g_exolab_text_snapshots[EXOLAB_TEXT_SNAPSHOTS];
static uint32_t g_exolab_text_count,g_exolab_text_active;
static const char*ml_label_for_item(const char*id,const char*kind){
 if(!id || !id[0] || ml_equal(id,"none")){
  if(ml_equal(kind,"reactor"))return "MGR-45 Standard";
  if(ml_equal(kind,"weapon"))return "Stock / Unmodified";
  return "None";
 }
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,id))return g_equip[i].name;
 return "Unknown component";
}
static void ml_format_deployment_text(ExolabTextSnapshot *out,const MlProfile *p){
 const char*name=(p&&p->name[0])?p->name:"EXOLab Exosuit Deployment";
 ml_copy(out->title,sizeof out->title,name);
 ml_copy(out->upper,sizeof out->upper,name);
 for(int i=0;out->upper[i];i++)if(out->upper[i]>='a'&&out->upper[i]<='z')out->upper[i]-=32;
 out->description[0]=0;
 if(p){
  int frame_index=-1;
  for(int i=0;i<g_frame_count;i++)if(ml_equal(g_frames[i].id,p->frame_id)){frame_index=i;break;}
  if(frame_index>=0){
   MlFrame*f=&g_frames[frame_index];
   ml_cat(out->description,sizeof out->description,"Frame: ");
   if(f->designation[0]){ml_cat(out->description,sizeof out->description,f->designation);ml_cat(out->description,sizeof out->description," ");}
   ml_cat(out->description,sizeof out->description,f->name);
   /* One continuous line: the game's stratagem card has limited vertical space.
    * Grouped comma-delimited entries wrap naturally instead of creating 8 rows. */
   int passive=0;
   for(int i=0;i<f->slots;i++){
    const char*kind=f->slot[i].kind;
    ml_cat(out->description,sizeof out->description,", ");
    if(ml_equal(kind,"weapon")){
     ml_cat(out->description,sizeof out->description,
      ml_equal(f->slot[i].id,"weapon.left_arm")?"Left: ":"Right: ");
    }else if(ml_equal(kind,"passive")){
     ml_cat(out->description,sizeof out->description,++passive==1?"Passive 1: ":"Passive 2: ");
    }else if(ml_equal(kind,"reactor"))ml_cat(out->description,sizeof out->description,"Reactor: ");
    else if(ml_equal(f->slot[i].id,"utility.1"))ml_cat(out->description,sizeof out->description,"Support Utility: ");
    else if(ml_equal(f->slot[i].id,"utility.2"))ml_cat(out->description,sizeof out->description,"Auxiliary Utility: ");
    else ml_cat(out->description,sizeof out->description,"Utility: ");
    const char*item=p->item_ids[i];
    if(ml_equal(kind,"weapon") && (!item[0]||ml_equal(item,"none"))){
     ml_cat(out->description,sizeof out->description,ml_equal(f->slot[i].id,"weapon.left_arm")?"Patriot Rocket Launcher":"Patriot Gatling");
    }else ml_cat(out->description,sizeof out->description,ml_label_for_item(item,kind));
   }
  }
 }
 if(!out->description[0])ml_copy(out->description,sizeof out->description,"Select a saved configuration in EXOLab to choose your deployed exosuit.");
}
static void exolab_publish_profile_text(void){
 if(g_exolab_text_count>=EXOLAB_TEXT_SNAPSHOTS)return;
 ml_format_deployment_text(&g_exolab_text_snapshots[g_exolab_text_count],ml_saved_profile());
 __atomic_store_n(&g_exolab_text_active,++g_exolab_text_count,__ATOMIC_RELEASE);
}
static ExolabTextSnapshot exolab_frame_deck[EXOLAB_TEXT_SNAPSHOTS];
static uint32_t exolab_frame_deck_active[EXOLAB_SQUAD_SIZE],exolab_frame_deck_count;
static void exolab_frame_deck_tick(void){
 static uint32_t versions[EXOLAB_SQUAD_SIZE];
 static unsigned last_local;
 static int last_frames,last_equipment;
 const unsigned local=exolab_local_deploy_slot();
 const int changed=local!=last_local || last_frames!=g_frame_count || last_equipment!=g_equip_count;
 last_local=local;last_frames=g_frame_count;last_equipment=g_equip_count;
 for(unsigned player=0;player<EXOLAB_SQUAD_SIZE;player++){
   uint32_t *active=&exolab_frame_deck_active[player];
   const MlProfile *p=ml_coop_slot_profile(exolab_bound_slot_frame(player+1u),player+1u);
   if(!p){__atomic_store_n(active,0u,__ATOMIC_RELEASE);continue;}
   if(!changed && versions[player]==ml_coop_versions[player] && __atomic_load_n(active,__ATOMIC_ACQUIRE))continue;
   versions[player]=ml_coop_versions[player];
   ExolabTextSnapshot next={0};
   ml_format_deployment_text(&next,p);
   const char owner[]={'[','P',(char)('1'+player),']',' ',0};
   const char *prefix=player+1u==local?"[YOUR MECH] ":owner;
   ml_copy(next.picker_title,sizeof next.picker_title,prefix);
   ml_cat(next.picker_title,sizeof next.picker_title,next.title);
   uint32_t slot=__atomic_load_n(active,__ATOMIC_ACQUIRE);
   if(slot && ml_equal(next.picker_title,exolab_frame_deck[slot-1u].picker_title) &&
      ml_equal(next.description,exolab_frame_deck[slot-1u].description))continue;
   slot=0;
   for(unsigned j=0;j<exolab_frame_deck_count;j++)
    if(ml_equal(next.picker_title,exolab_frame_deck[j].picker_title) &&
       ml_equal(next.description,exolab_frame_deck[j].description)){slot=j+1u;break;}
   if(!slot && exolab_frame_deck_count<EXOLAB_TEXT_SNAPSHOTS){
    exolab_frame_deck[exolab_frame_deck_count]=next;
    slot=++exolab_frame_deck_count;
   }
   __atomic_store_n(active,slot,__ATOMIC_RELEASE);
 }
}
const char *exolab_slot_deployment_text(uint32_t player,uint32_t kind){
 if(!player || player>EXOLAB_SQUAD_SIZE)return NULL;
 const uint32_t slot=__atomic_load_n(&exolab_frame_deck_active[player-1u],__ATOMIC_ACQUIRE);
 if(!slot || slot>EXOLAB_TEXT_SNAPSHOTS)return NULL;
 const ExolabTextSnapshot *value=&exolab_frame_deck[slot-1u];
 return kind==3?value->picker_title:kind==2?value->description:kind==1?value->upper:value->title;
}
static void ml_deployment_choose_frame(const char*frame_id){
 const uint32_t next=exolab_deploy_frame_index(frame_id);
 __atomic_store_n(&g_deployment_frame,next,__ATOMIC_RELEASE);
}
static int ui_frame_lookup(const char*id){
 for(int i=0;i<g_frame_count;i++)if(ml_equal(g_frames[i].id,id))return i;
 return -1;
}
static void ui_frame_set(int index){
 if(index<0||index>=g_frame_count||index==g_frame_index)return;
 g_frame_index=index;g_slot_index=0;g_equipment_scroll=0;g_delete_confirm=0;
 g_stats_tab=1;g_stats_scroll=0.f;g_stats_focus_arm=-1;
 ml_copy(g_work.frame_id,sizeof g_work.frame_id,g_frames[index].id);
 for(int i=0;i<ML_SLOTS;i++)g_work.item_ids[i][0]=0;
 if(!g_work.name[0])ml_copy(g_work.name,sizeof g_work.name,"NEW MECH CONFIGURATION");
 ml_copy(g_feedback,sizeof g_feedback,"FRAME SELECTED. SAVE THE CONFIGURATION TO KEEP IT.");
}
static void ml_profile_unique_passives(MlProfile*profile){
 if(!profile)return;
 int fi=ui_frame_lookup(profile->frame_id);if(fi<0)return;
 MlFrame*f=&g_frames[fi];
 for(int i=0;i<f->slots;i++)if(ml_equal(f->slot[i].kind,"passive") &&
   profile->item_ids[i][0] && !ml_equal(profile->item_ids[i],"none"))
  for(int j=i+1;j<f->slots;j++)if(ml_equal(f->slot[j].kind,"passive") &&
     ml_equal(profile->item_ids[i],profile->item_ids[j]))profile->item_ids[j][0]=0;
}
static int ml_registration_dismissed;
static int ui_arm_check(const MlProfile *p){
 unsigned side=0;
 const char *why=ml_profile_arm_problem(p,&side);
 if(!why)return 1;
 ml_copy(g_feedback,sizeof g_feedback,side==ML_W_POSITION_LEFT?"LEFT ARM BLOCKED - ":
   side==ML_W_POSITION_RIGHT?"RIGHT ARM BLOCKED - ":"DEPLOYMENT BLOCKED - ");
 ml_cat(g_feedback,sizeof g_feedback,why);
 return 0;
}
static void ml_next_call_in_feedback(void){
 if(!ui_arm_check(&g_work))return;
 unsigned frame=ml_coop_frame(g_work.frame_id);
 ml_copy(g_feedback,sizeof g_feedback,"NEXT CALL-IN: ");
 if(frame)ml_cat(g_feedback,sizeof g_feedback,exolab_frame_label(frame));
 ml_cat(g_feedback,sizeof g_feedback," / ");
 ml_cat(g_feedback,sizeof g_feedback,g_work.name);
 ml_cat(g_feedback,sizeof g_feedback," / PICK YOUR EXO IN STRATAGEMS");
}
static int ui_profile_load(int index){
 if(index<0||index>=g_profile_count)return 0;
 if(ml_frame_paused(g_profiles[index].frame_id)){
  ml_copy(g_feedback,sizeof g_feedback,"SOLDIER IS TEMPORARILY DISABLED - PROFILE RETAINED");
  return 0;
 }
 ml_profile_unique_passives(&g_profiles[index]);
 g_work=g_profiles[index];g_active_profile=index;
 ml_deployment_choose_frame(g_work.frame_id);
 exolab_publish_profile_text();
 int f=ui_frame_lookup(g_work.frame_id);if(f>=0)g_frame_index=f;
 g_slot_index=0;g_equipment_scroll=0;g_delete_confirm=0;g_edit_name=0;
 g_stats_tab=1;g_stats_scroll=0.f;g_stats_focus_arm=-1;
 ml_next_call_in_feedback();
 return 1;
}
static int ui_save_active(void){
 g_delete_confirm=0;
 if(g_active_profile<0||g_active_profile>=g_profile_count){
  ml_copy(g_feedback,sizeof g_feedback,"SAVE AND CONFIRM A PROFILE IN MANAGE LOADOUTS FIRST");
  ml_sound_request(ML_SFX_DENY);
  return 0;
 }
 if(ui_frame_lookup(g_work.frame_id)<0){
  ml_copy(g_feedback,sizeof g_feedback,"INVALID FRAME");
  ml_sound_request(ML_SFX_DENY);
  return 0;
 }
 if(!ui_arm_check(&g_work)){
  ml_registration_dismissed=0;
  ml_sound_request(ML_SFX_DENY);
  return 0;
 }
 MlProfile previous=g_profiles[g_active_profile];
 MlProfile updated=g_work;
 ml_copy(updated.name,sizeof updated.name,previous.name);
 ml_profile_unique_passives(&updated);
 g_profiles[g_active_profile]=updated;
 if(!ml_profile_save()){
  g_profiles[g_active_profile]=previous;
  ml_copy(g_feedback,sizeof g_feedback,"SAVE FAILED - CHECK LOCALAPPDATA FOLDER");
  ml_sound_request(ML_SFX_DENY);
  return 0;
 }
 g_work=updated;
 ml_deployment_choose_frame(updated.frame_id);
 exolab_publish_profile_text();
 return 1;
}
/* The manager has its own highlighted profile and draft name. Merely browsing
 * never changes g_work, g_active_profile, the vehicle payload, or game text. */
static void ui_modal_pick(int i){
 if(i<0||i>=g_profile_count)return;
 g_modal_selected=i;
 ml_copy(g_modal_name,sizeof g_modal_name,g_profiles[i].name);
 g_edit_name=0;g_delete_confirm=0;
 ml_copy(g_feedback,sizeof g_feedback,"PROFILE HIGHLIGHTED - PRESS CONFIRM TO LOAD");
}
static void ui_modal_open(void){
 g_loadout_modal=1;g_edit_name=0;g_delete_confirm=0;
 g_modal_selected=g_active_profile>=0&&g_active_profile<g_profile_count?g_active_profile:-1;
 ml_copy(g_modal_name,sizeof g_modal_name,g_modal_selected>=0?g_profiles[g_modal_selected].name:g_work.name);
 if(!g_modal_name[0])ml_copy(g_modal_name,sizeof g_modal_name,"NEW CONFIGURATION");
 if(g_modal_selected>=0){
  if(g_modal_selected<g_profile_scroll)g_profile_scroll=g_modal_selected;
  if(g_modal_selected>=g_profile_scroll+6)g_profile_scroll=g_modal_selected-5;
 }
 ml_sound_request(ML_SFX_OPEN);
}
static void ui_modal_confirm(void){
 if(g_modal_selected<0||g_modal_selected>=g_profile_count){
  ml_copy(g_feedback,sizeof g_feedback,"CHOOSE A SAVED PROFILE TO CONFIRM");
  ml_sound_request(ML_SFX_DENY);return;
 }
 if(!ui_profile_load(g_modal_selected)){ml_sound_request(ML_SFX_DENY);return;}
 g_loadout_modal=0;g_edit_name=0;g_delete_confirm=0;
 ml_sound_request(ML_SFX_CONFIRM);
}
static int ui_modal_save_profiles(void){
 if(ml_profile_save())return 1;
 ml_copy(g_feedback,sizeof g_feedback,"PROFILE WRITE FAILED - CHECK LOCALAPPDATA");
 ml_sound_request(ML_SFX_DENY);return 0;
}
static void ui_modal_save_new(void){
 if(g_profile_count>=ML_PROFILES || !g_frame_count||!ml_safe_text(g_modal_name)||!g_modal_name[0]){
  ml_copy(g_feedback,sizeof g_feedback,"SAVE FAILED: INVALID NAME OR PROFILE LIMIT");ml_sound_request(ML_SFX_DENY);return;
 }
 MlProfile p=g_work;
 ml_copy(p.name,sizeof p.name,g_modal_name);
 ml_profile_unique_passives(&p);
 int new_index=g_profile_count;
 g_profiles[g_profile_count++]=p;
 if(ui_modal_save_profiles()){
  ui_modal_pick(new_index);
  ml_copy(g_feedback,sizeof g_feedback,"NEW PROFILE SAVED - CONFIRM TO ACTIVATE");
  ml_sound_request(ML_SFX_CONFIRM);
 }else g_profile_count--;
}
static void ui_modal_update(void){
 int i=g_modal_selected;
 if(i<0||i>=g_profile_count||!ml_safe_text(g_modal_name)||!g_modal_name[0]){
  ml_copy(g_feedback,sizeof g_feedback,"SELECT A PROFILE AND ENTER A VALID NAME");ml_sound_request(ML_SFX_DENY);return;
 }
 MlProfile before=g_profiles[i];
 ml_copy(g_profiles[i].name,sizeof g_profiles[i].name,g_modal_name);
 /* Update equipment only for the CURRENT active profile. Editing a different
  * profile's name must not silently replace its independent configuration. */
 if(i==g_active_profile){
  MlProfile staged=g_work;
  ml_copy(staged.name,sizeof staged.name,g_modal_name);
  ml_profile_unique_passives(&staged);
  g_profiles[i]=staged;
 }
 if(ui_modal_save_profiles()){
  if(i==g_active_profile){
   g_work=g_profiles[i];ml_deployment_choose_frame(g_work.frame_id);exolab_publish_profile_text();
  }
  ml_copy(g_feedback,sizeof g_feedback,"PROFILE UPDATED");
  ml_sound_request(ML_SFX_CONFIRM);
 }else g_profiles[i]=before;
}
static void ui_modal_duplicate(void){
 int i=g_modal_selected;
 if(i<0||i>=g_profile_count||g_profile_count>=ML_PROFILES){
  ml_copy(g_feedback,sizeof g_feedback,"SELECT A PROFILE TO DUPLICATE");ml_sound_request(ML_SFX_DENY);return;
 }
 MlProfile copy=g_profiles[i];
 if(ml_str_len(copy.name)>56)copy.name[56]=0;
 ml_cat(copy.name,sizeof copy.name," COPY");
 int new_index=g_profile_count;
 g_profiles[g_profile_count++]=copy;
 if(ui_modal_save_profiles()){
  ui_modal_pick(new_index);
  ml_copy(g_feedback,sizeof g_feedback,"DUPLICATE SAVED - CONFIRM TO ACTIVATE");
  ml_sound_request(ML_SFX_CONFIRM);
 }else g_profile_count--;
}
static void ui_modal_delete(void){
 int i=g_modal_selected;
 if(i<0||i>=g_profile_count){ml_copy(g_feedback,sizeof g_feedback,"SELECT A PROFILE TO DELETE");ml_sound_request(ML_SFX_DENY);return;}
 if(i==g_active_profile){
  ml_copy(g_feedback,sizeof g_feedback,"ACTIVE PROFILE CANNOT BE DELETED - CONFIRM ANOTHER FIRST");
  ml_sound_request(ML_SFX_DENY);return;
 }
 if(!g_delete_confirm){
  g_delete_confirm=1;g_delete_countdown=5.f;
  ml_copy(g_feedback,sizeof g_feedback,"PRESS DELETE AGAIN TO PERMANENTLY REMOVE PROFILE");
  ml_sound_request(ML_SFX_DENY);return;
 }
 MlProfile old= g_profiles[i];
 for(int j=i;j+1<g_profile_count;j++)g_profiles[j]=g_profiles[j+1];
 g_profile_count--;g_delete_confirm=0;
 if(i<g_active_profile)g_active_profile--;
 if(ui_modal_save_profiles()){
  int next=i>=g_profile_count?g_profile_count-1:i;
  if(next>=0)ui_modal_pick(next);
  else{g_modal_selected=-1;ml_copy(g_modal_name,sizeof g_modal_name,g_work.name);}
  ml_copy(g_feedback,sizeof g_feedback,"PROFILE DELETED; ACTIVE CONFIGURATION UNCHANGED");
  ml_sound_request(ML_SFX_CONFIRM);
 }else{
  for(int j=g_profile_count;j>i;j--)g_profiles[j]=g_profiles[j-1];
  g_profiles[i]=old;g_profile_count++;
  if(i<=g_active_profile)g_active_profile++;
 }
}
static void ui_name_keys(const HfInput*in){
 if(!g_edit_name||!in)return;
 int len=ml_str_len(g_modal_name);
 for(uint32_t i=0;i<in->key_count&&i<16;i++){
  uint32_t k=in->keys[i];if(k==0x08){if(len>0)g_modal_name[--len]=0;continue;}
  if(k==0x0D){g_edit_name=0;continue;}
  char ch=0;if(k>='A'&&k<='Z')ch=(char)k;
  if(k>='0'&&k<='9')ch=(char)k;
  if(k==0x20)ch=' ';if(k==0xBD)ch='-';
  if(ch&&len<(int)sizeof(g_modal_name)-2){g_modal_name[len++]=ch;g_modal_name[len]=0;}
 }
}
/* Empty saved weapon slots mean a frame's actual stock arm, never a generic
 * placeholder. These names reflect the Scout's vanilla physical mounts, but
 * the deployment adapter uses private Mech Lab copies of those mounts. */
static const char*ui_stock_slot_name(int slot){
 if(slot<0 || slot>=ML_SLOTS || g_frame_index<0 || g_frame_index>=g_frame_count)return "FRAME STOCK";
 const MlFrame*f=&g_frames[g_frame_index];
 if(slot>=f->slots)return "FRAME STOCK";
 const char*key=f->slot[slot].id;
 if(ml_is_builtin_frame(f->id)){
  if(ml_equal(key,"weapon.left_arm"))return "MLS-45 Rocket Launcher / Left (Stock)";
  if(ml_equal(key,"weapon.right_arm"))return "GAU-45 Rotary Machine Gun / Right (Stock)";
 }
 if(ml_equal(key,"reactor.1"))return "MGR-45 Standard";
 if(ml_equal(key,"weapon.left_arm"))return "FRAME STOCK LEFT WEAPON";
 if(ml_equal(key,"weapon.right_arm"))return "FRAME STOCK RIGHT WEAPON";
 return "EMPTY / UNINSTALLED";
}
static const char*ui_slot_selected_name(int slot){
 if(slot<0||slot>=ML_SLOTS)return "";
 const char*id=g_work.item_ids[slot];
 if(!id[0])return ui_stock_slot_name(slot);
 if(ml_equal(id,"none"))return "EMPTY / UNINSTALLED";
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,id))return g_equip[i].name;
 return "MISSING ADD-ON (ID PRESERVED)";
}
static const char*ui_slot_description(int slot){
 if(slot<0||slot>=ML_SLOTS)return "";
 const char*id=g_work.item_ids[slot];
 if(!id[0]){
  if(g_frame_index>=0&&g_frame_index<g_frame_count&&slot<g_frames[g_frame_index].slots){
   const MlFrame*f=&g_frames[g_frame_index];
   if(ml_equal(f->id,"somethinglurks.frame.scout")){
    if(ml_equal(f->slot[slot].id,"weapon.left_arm"))return "The EXO-45's standard anti-tank weapon system.";
    if(ml_equal(f->slot[slot].id,"weapon.right_arm"))return "The EXO-45 Patriot's standard anti-infantry weapon system.";
   }
   if(ml_equal(f->slot[slot].kind,"weapon"))return "Frame-standard mounted weapon; no optional equipment selection.";
  }
  return "No optional equipment installed in this slot.";
 }
 if(ml_equal(id,"none"))return "This slot is deliberately left empty.";
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,id))return g_equip[i].description;
 return "The referenced equipment add-on is not currently installed.";
}
/* Seven-point front schematic. Marker coordinates are taken directly from
 * Exo_Outline-slot-placement_example.png, in its original 256x256 space.
 * Viewer's left is the EXO's RIGHT arm; never swap equipment IDs. */
static void ui_marker(const HfDraw*d,const HfInput*in,int slot,float x,float y){
 int id=++g_button_index;
 int hot=ui_hot(in,x-18,y-18,36,36);
 if(hot)g_hover_this=id;
 int selected=slot==g_slot_index;
 d->circle(x,y,13.f,selected?C_SELECT:HF_RGBA(24,26,28,248),selected?C_GOLD:(hot?C_ACCENT:C_BORDER),2.0f);
 d->circle(x,y,5.5f,selected?C_GOLD:C_ACCENT,0,0);
 if(ui_hit(in,x-18,y-18,36,36)){
  g_slot_index=slot;g_equipment_scroll=0;ui_focus_slot(slot);ml_sound_request(ML_SFX_SELECT);
 }
}
static void ui_schematic_tag(const HfDraw*d,const HfInput*in,int slot,float x,float y,float w,const char*label){
 int chosen=slot==g_slot_index;
 ui_rect(d,x,y,w,49.f,chosen?HF_RGBA(58,49,25,255):HF_RGBA(26,29,32,247),chosen?C_GOLD:C_BORDER);
 ui_txt(d,x+8,y+17,label,11.f,chosen?C_GOLD:C_ACCENT);
 ui_marquee(d,x+8,y+37,w-16.f,ui_slot_selected_name(slot),12.f,C_TEXT);
 int key=++g_button_index;
 if(ui_hot(in,x,y,w,49.f)){
  g_hover_this=key;
  ui_hover_offer(key,ui_slot_selected_name(slot),ui_slot_description(slot),label,-1,0);
 }
 if(ui_hit(in,x,y,w,49.f)){
  g_slot_index=slot;g_equipment_scroll=0;ui_focus_slot(slot);ml_sound_request(ML_SFX_SELECT);
 }
}
static void ui_schematic(const HfDraw*d,const HfInput*in,float x,float y,float w,float h){
 ui_rect(d,x,y,w,h,HF_RGBA(17,19,21,255),C_BORDER);
 d->text(x+w*.5f,y+27,"EXO CONFIGURATION / SCHEMATIC",18,HF_FACE_TITLE,HF_ALIGN_CENTRE,C_ACCENT);
 ui_txt(d,x+16,y+57,"CLICK A MOUNT OR COMPONENT LABEL TO CONFIGURE",12,C_DIM);
 /* Subtle reference grid. Only the user's original white EXO outline is used. */
 for(int i=0;i<5;i++){
  float gx=x+22.f+(w-44.f)*(float)i/4.f;
  d->rect(gx,y+77,gx+1,y+h-42,HF_RGBA(65,69,73,40),0,0);
 }
 float img_size=w>=1050.f?354.f:(w>=580.f?306.f:(w>=460.f?278.f:247.f));
 float ix=x+(w-img_size)*.5f,iy=y+139.f;
 ui_outline_draw(d,ix,iy,img_size);
 if(g_frame_count && g_frame_index>=0&&g_frame_index<g_frame_count){
  MlFrame*f=&g_frames[g_frame_index];
  float tx[ML_SLOTS],ty[ML_SLOTS];
  float s=img_size/256.f;
  for(int i=0;i<f->slots;i++){
   const char*sid=f->slot[i].id;
   int sx=128,sy=148;
   if(ml_equal(sid,"weapon.right_arm")){sx=56;sy=107;}
   else if(ml_equal(sid,"weapon.left_arm")){sx=199;sy=107;}
   else if(ml_equal(sid,"passive.1")){sx=106;sy=115;}
   else if(ml_equal(sid,"passive.2")){sx=149;sy=115;}
   else if(ml_equal(sid,"reactor.1")){sx=128;sy=144;}
   else if(ml_equal(sid,"utility.1")){sx=94;sy=80;}
   else if(ml_equal(sid,"utility.2")){sx=161;sy=80;}
   else {sx=128+(i%2?38:-38);sy=161+(i/2)*13;}
   tx[i]=ix+(float)sx*s;ty[i]=iy+(float)sy*s;
  }
  float canvas_w=w>820.f?820.f:w;
  float canvas_x=x+(w-canvas_w)*.5f;
  float tagw=(canvas_w>=790.f?228.f:(canvas_w>=610.f?192.f:(canvas_w>=510.f?158.f:137.f)));
  float left=canvas_x+13.f,right=canvas_x+canvas_w-tagw-13.f;
  for(int i=0;i<f->slots;i++){
   const char*sid=f->slot[i].id;
   float tagx=x+(w-tagw)*.5f,tagy=y+432.f;
   const char*title=f->slot[i].position;
   if(ml_equal(sid,"utility.1")){tagx=left;tagy=y+151.f;title="SUPPORT UTILITY";}
   else if(ml_equal(sid,"utility.2")){tagx=right;tagy=y+151.f;title="AUXILIARY UTILITY";}
   else if(ml_equal(sid,"weapon.right_arm")){tagx=left;tagy=y+223.f;title="RIGHT WEAPON";}
   else if(ml_equal(sid,"weapon.left_arm")){tagx=right;tagy=y+223.f;title="LEFT WEAPON";}
   else if(ml_equal(sid,"passive.1")){tagx=left;tagy=y+343.f;title="PASSIVE 1";}
   else if(ml_equal(sid,"passive.2")){tagx=right;tagy=y+343.f;title="PASSIVE 2";}
   else if(ml_equal(sid,"reactor.1")){tagy=y+436.f;title="REACTOR";}
   /* Light leader lines connect callout cards to the precise icon point. */
   HfColour lead=HF_RGBA(130,135,143,100);
   float ex=(tx[i]<tagx)?tagx:(tx[i]>tagx+tagw?tagx+tagw:tagx+tagw*.5f);
   float ey=tagy+24.f;
   float lx0=tx[i]<ex?tx[i]:ex,lx1=tx[i]>ex?tx[i]:ex;
   float ly0=ty[i]<ey?ty[i]:ey,ly1=ty[i]>ey?ty[i]:ey;
   d->rect(lx0,ty[i],lx1+1.f,ty[i]+1.f,lead,0,0);
   d->rect(ex,ly0,ex+1.f,ly1+1.f,lead,0,0);
   ui_schematic_tag(d,in,i,tagx,tagy,tagw,title);
  }
  /* Markers are drawn on top of the image and callout connectors. */
  for(int i=0;i<f->slots;i++)ui_marker(d,in,i,tx[i],ty[i]);
 }
 d->text(x+w*.5f,y+h-17,"SCHEMATIC PREVIEW - NOT A LIVE 3D RENDER",12,HF_FACE_BODY,HF_ALIGN_CENTRE,C_DIM);
}
static int ui_item_compatible(int i,const char *kind){
 if(i<0||i>=g_equip_count||!ml_equal(g_equip[i].kind,kind))return 0;
 if(ml_equal(g_equip[i].id,ML_U_HIVE))return 0;
 const MlArsenalDef *arm=ml_arsenal_find(g_equip[i].id);
 if(!ML_ENABLE_TESLA && arm && arm->ammo_type==MLA_TESLA_FEED)return 0;
 if(ml_equal(kind,"utility") && g_frame_index>=0 && g_frame_index<g_frame_count){
  MlFrame*f=&g_frames[g_frame_index];
  if(g_slot_index>=0&&g_slot_index<f->slots &&
     !ml_utility_in_slot(&g_equip[i],&f->slot[g_slot_index]))return 0;
 }
 if(ml_equal(kind,"passive") && g_frame_index>=0 && g_frame_index<g_frame_count){
  MlFrame* f=&g_frames[g_frame_index];
  for(int k=0;k<f->slots;k++){
   if(k!=g_slot_index && ml_equal(f->slot[k].kind,"passive") &&
      ml_equal(g_work.item_ids[k],g_equip[i].id))return 0;
  }
 }
 if(!ml_equal(kind,"weapon")||!g_equip[i].mount_mask)return 1;
 if(g_frame_index<0||g_frame_index>=g_frame_count)return 0;
 MlFrame *f=&g_frames[g_frame_index];if(g_slot_index<0||g_slot_index>=f->slots)return 0;
 const char *id=f->slot[g_slot_index].id;
 if(ml_equal(id,"weapon.left_arm"))return (g_equip[i].mount_mask&1u)!=0;
 if(ml_equal(id,"weapon.right_arm"))return (g_equip[i].mount_mask&2u)!=0;
 return 0;
}
static void ui_choose_item(int item){
 if(g_frame_index<0||g_frame_index>=g_frame_count)return;
 MlFrame*f=&g_frames[g_frame_index];if(g_slot_index<0||g_slot_index>=f->slots)return;
 if(item==-1)g_work.item_ids[g_slot_index][0]=0;
 else if(item==-2)ml_copy(g_work.item_ids[g_slot_index],96,"none");
 else if(item>=0&&item<g_equip_count){
  if(ml_equal(g_equip[item].id,ML_SMOKE_UTILITY_ID)){
   for(int k=0;k<f->slots;k++)if(k!=g_slot_index && ml_equal(f->slot[k].kind,"utility") &&
      ml_equal(g_work.item_ids[k],ML_SMOKE_UTILITY_ID))g_work.item_ids[k][0]=0;
  }
  if(ml_equal(g_equip[item].kind,"passive")){
   for(int k=0;k<f->slots;k++)if(k!=g_slot_index &&
     ml_equal(f->slot[k].kind,"passive") &&
     ml_equal(g_work.item_ids[k],g_equip[item].id)){
      ml_copy(g_feedback,sizeof g_feedback,"PASSIVE ALREADY INSTALLED IN ANOTHER SLOT");
      ml_sound_request(ML_SFX_DENY);return;
   }
  }
  ml_copy(g_work.item_ids[g_slot_index],96,g_equip[item].id);
 }
 g_delete_confirm=0;
 ui_focus_slot(g_slot_index);
 ml_copy(g_feedback,sizeof g_feedback,"SELECTION CHANGED - SAVE TO KEEP THIS CONFIGURATION");
}
static int ui_passive_group(const MlEquipment *e){
 const char*c=e->category;
 if(ml_equal(c,"utility"))return 5;
 if(ml_equal(c,"combat-tuning"))return 6;
 const char*id=e->id;
 if(ml_equal(c,"reactor")||ml_equal(id,"somethinglurks.passive.internal-cooling-matrix")||ml_equal(id,"somethinglurks.passive.triple-heat-sink"))return 0;
 if(ml_equal(c,"fuel")||ml_equal(id,"somethinglurks.passive.expanded-fuel-tanks")||ml_equal(id,"somethinglurks.passive.atmospheric-fuel-condenser"))return 1;
 if(ml_equal(c,"combat")||ml_equal(id,"somethinglurks.passive.internal-magazine")||ml_equal(id,"somethinglurks.passive.bulk-internal-magazine")||ml_equal(id,"somethinglurks.passive.advanced-ballistic-feed")||ml_equal(id,"somethinglurks.passive.gyroscopic-stabilisers"))return 2;
 if(ml_equal(c,"mobility")||ml_equal(id,"somethinglurks.passive.overclocked-servos")||ml_equal(id,"somethinglurks.passive.enhanced-actuators"))return 3;
 if(ml_equal(c,"integrity")||ml_equal(id,"somethinglurks.passive.applique-armor"))return 4;
 return 7;
}
/* Route component selection to the relevant existing stat pane.
 * Reactor and fuel passives open the reactor subpage; combat passives open
 * effective arm statistics; mobility/integrity passives open chassis stats. */
static void ui_focus_slot(int slot){
 if(g_frame_index<0||g_frame_index>=g_frame_count)return;
 MlFrame*f=&g_frames[g_frame_index];
 if(slot<0||slot>=f->slots)return;
 const char*kind=f->slot[slot].kind;
 g_stats_focus_arm=-1;
 g_stats_scroll=0.f;
 if(ml_equal(kind,"weapon")){
  g_stats_tab=2;
  g_stats_focus_arm=ml_equal(f->slot[slot].id,"weapon.right_arm")?1:0;
  return;
 }
 if(ml_equal(kind,"reactor")){g_stats_tab=1;g_stats_scroll=265.f;return;}
 if(ml_equal(kind,"passive")){
  int group=5;
  for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,g_work.item_ids[slot])){
   group=ui_passive_group(&g_equip[i]);break;
  }
  if(group==2 || group==6){g_stats_tab=2;return;} /* show BOTH arms */
  g_stats_tab=1;
  if(group==0||group==1)g_stats_scroll=265.f;
  return;
 }
 g_stats_tab=1;
}
static const char* ui_passive_group_title(int group){
 static const char *titles[]={"REACTOR SYSTEMS","FUEL SYSTEMS","COMBAT SYSTEMS","MOBILITY SYSTEMS","INTEGRITY SYSTEMS","UTILITY SYSTEMS","COMBAT TUNING","MISCELLANEOUS SYSTEMS"};
 return (group>=0&&group<8)?titles[group]:titles[7];
}
#include "ml_equipment_picker.h"
/* Dedicated loadout-management overlay. It receives live input while the
 * underlying configuration screen receives a zero-click HfInput snapshot. */
static void ui_loadout_management(const HfDraw*d,const HfInput*in){
 float w=940.f,h=624.f;
 if(w>d->width-90.f)w=d->width-90.f;
 if(h>d->height-80.f)h=d->height-80.f;
 float x=(d->width-w)*.5f,y=(d->height-h)*.5f;
 ui_rect(d,0,0,d->width,d->height,HF_RGBA(0,0,0,231),0);
 ui_rect(d,x,y,w,h,HF_RGBA(22,24,27,255),C_ACCENT);
 d->rect(x+2,y+2,x+8,y+h-2,C_ACCENT,0,0);
 ui_txt(d,x+27,y+39,"LOADOUT MANAGEMENT",26,C_TEXT);
 ui_txt(d,x+27,y+65,"HIGHLIGHT A CONFIGURATION, THEN CONFIRM TO LOAD IT",13,C_DIM);
 if(ui_button(d,in,x+w-136,y+19,104,37,"CLOSE",0)){
  g_loadout_modal=0;g_edit_name=0;g_delete_confirm=0;
  ml_sound_request(ML_SFX_EXIT);return;
 }
 float lx=x+27.f,lw=w*.45f,rx=lx+lw+22.f,rw=w-(rx-x)-28.f;
 ui_rect(d,lx,y+86,lw,h-152,HF_RGBA(33,35,38,255),C_BORDER);
 ui_txt(d,lx+12,y+116,"SAVED PROFILES",17,C_GOLD);
 char count[32];ui_uint(count,sizeof count,(unsigned)g_profile_count);
 d->text(lx+lw-13,y+115,count,14,HF_FACE_BODY,HF_ALIGN_RIGHT,C_DIM);
 int visible=6;
 if(g_profile_scroll>g_profile_count-visible)g_profile_scroll=g_profile_count>visible?g_profile_count-visible:0;
 if(g_profile_scroll<0)g_profile_scroll=0;
 float list_top=y+132.f,list_bottom=y+h-171.f;
 if(ui_hot(in,lx,list_top,lw,list_bottom-list_top)&&in->wheel){
  int step=in->wheel<0?1:-1;
  int count_scroll=(int)(in->wheel<0?-in->wheel:in->wheel);
  if(count_scroll<1)count_scroll=1;if(count_scroll>5)count_scroll=5;
  g_profile_scroll+=step*count_scroll;
  int max_scroll=g_profile_count>visible?g_profile_count-visible:0;
  if(g_profile_scroll<0)g_profile_scroll=0;
  if(g_profile_scroll>max_scroll)g_profile_scroll=max_scroll;
 }
 for(int k=0;k<visible;k++){
  int i=k+g_profile_scroll;if(i>=g_profile_count)break;
  float by=list_top+k*52.f;
  if(ui_button(d,in,lx+12,by,lw-24,46,g_profiles[i].name,i==g_modal_selected))ui_modal_pick(i);
  if(i==g_active_profile)ui_txt(d,lx+lw-96,by+14,"ACTIVE",11,C_GOLD);
 }
 if(!g_profile_count)ui_txt(d,lx+16,y+169,"NO SAVED CONFIGURATIONS",14,C_DIM);
 if(g_profile_count>visible){
  float track_y=list_top,track_h=visible*52.f-6.f;
  float thumb=track_h*((float)visible/g_profile_count);
  if(thumb<24.f)thumb=24.f;
  float max_scroll=(float)(g_profile_count-visible);
  float pos=max_scroll>0.f?(track_h-thumb)*(float)g_profile_scroll/max_scroll:0.f;
  d->rect(lx+lw-8,track_y,lx+lw-5,track_y+track_h,C_BORDER,0,0);
  d->rect(lx+lw-10,track_y+pos,lx+lw-3,track_y+pos+thumb,C_ACCENT,0,0);
 }
 if(ui_button(d,in,lx+12,y+h-139,lw-24,50,"CONFIRM",0)){
  ui_modal_confirm();return;
 }
 ui_rect(d,rx,y+86,rw,h-152,HF_RGBA(33,35,38,255),C_BORDER);
 ui_txt(d,rx+14,y+116,"PROFILE NAME",17,C_GOLD);
 float ny=y+139;
 if(ui_hit(in,rx+14,ny,rw-28,51)){g_edit_name=!g_edit_name;ml_sound_request(ML_SFX_SELECT);}
 ui_rect(d,rx+14,ny,rw-28,51,g_edit_name?C_SELECT:C_BG,g_edit_name?C_ACCENT:C_BORDER);
 ui_marquee(d,rx+24,ny+31,rw-50,g_modal_name[0]?g_modal_name:"NEW CONFIGURATION",18,C_TEXT);
 char pad_hint[]="D-PAD [A]   A ADD   X ERASE   Y DONE";
 pad_hint[7]=pad_letters[pad_letter];
 ui_txt(d,rx+16,ny+73,g_edit_name?(pad_cursor?pad_hint:"TYPING NAME - ENTER TO FINISH"):"SELECT NAME TO RENAME",12,C_DIM);
 float bw=(rw-42)*.5f;
 if(ui_button(d,in,rx+14,y+253,bw,48,"SAVE NEW",0))ui_modal_save_new();
 if(ui_button(d,in,rx+28+bw,y+253,bw,48,"UPDATE",0))ui_modal_update();
 if(ui_button(d,in,rx+14,y+314,bw,48,"DUPLICATE",0))ui_modal_duplicate();
 if(ui_button(d,in,rx+28+bw,y+314,bw,48,g_delete_confirm?"CONFIRM DELETE":"DELETE",0))ui_modal_delete();
 ui_txt(d,rx+16,y+402,"HIGHLIGHTING DOES NOT CHANGE DEPLOYMENT",12,C_DIM);
 ui_txt(d,rx+16,y+429,"PRESS CONFIRM TO LOAD THE HIGHLIGHTED PROFILE",12,C_GOLD);
 ui_rect(d,x+27,y+h-52,w-54,34,C_BG,C_BORDER);
 ui_marquee(d,x+40,y+h-30,w-76,g_feedback,13,C_GOLD);
}

static int ml_registration_scroll,ml_registration_slots_open,ml_registration_slots_scroll;

static int ui_registration_warning(const HfDraw *d,const HfInput *in){
 const uint64_t arms=__atomic_load_n(&ml_arsenal_unavailable,__ATOMIC_ACQUIRE);
 const unsigned frame_states[]={exolab_scout_registration(),exolab_assault_registration()};
 const unsigned frame_sizes[]={EXOLAB_SCOUT_POOL,EXOLAB_ASSAULT_POOL};
 const unsigned bundled=__atomic_load_n(&ml_addon_arms_unavailable,__ATOMIC_ACQUIRE);
 const unsigned bolt=__atomic_load_n(&ml_bolt_warning,__ATOMIC_ACQUIRE);
 static uint64_t last_arms;
 static unsigned last_bundled,last_bolt;
 if(last_arms!=arms || last_bundled!=bundled || last_bolt!=bolt){
  ml_registration_dismissed=0;ml_registration_scroll=0;
  last_arms=arms;last_bundled=bundled;last_bolt=bolt;
 }
 if(ml_registration_dismissed)return 0;
 const unsigned bundled_count=sizeof ml_bundled_arm_ids/sizeof ml_bundled_arm_ids[0];
 const int table_full=__atomic_load_n(&ml_chassis_table.published,__ATOMIC_ACQUIRE);
 const unsigned confirmed=__atomic_load_n(&ml_chassis_table.confirmed,__ATOMIC_ACQUIRE);
 struct {const char *name,*reason,*hint;} rows[MLA_COUNT+2+EXOLAB_SCOUT_POOL+EXOLAB_ASSAULT_POOL+
     sizeof ml_bundled_arm_ids/sizeof ml_bundled_arm_ids[0]]={0};
 const char *frame_labels[][EXOLAB_SQUAD_SIZE]={
  {"Scout Frame, chassis 1","Scout Frame, chassis 2","Scout Frame, chassis 3","Scout Frame, chassis 4"},
  {"Assault Frame, chassis 1","Assault Frame, chassis 2"}
 };
 const char *(*const frame_issue[])(unsigned,uint64_t *)={
  exolab_scout_registration_issue,exolab_assault_registration_issue
 };
 int count=0,chassis_limit=0;
 for(unsigned f=0;f<2;f++){
  if(!(frame_states[f]&0x100u))continue;
  for(unsigned i=0;i<frame_sizes[f];i++){
   if(frame_states[f]&(1u<<i))continue;
   uint64_t expected=0;
   const char *reason=frame_issue[f](i,&expected);
   const unsigned variant=f?EXOLAB_SCOUT_POOL+i:i;
   if((confirmed&(1u<<variant)) ||
      (table_full && expected && !ml_chassis_table_has(ml_chassis_table.owners,expected))){
    reason="The game's shared chassis slots are full";
    chassis_limit=1;
   }
   rows[count].name=frame_labels[f][i];
   rows[count++].reason=reason?reason:"Chassis registration could not be verified";
  }
 }
 for(unsigned i=0;i<MLA_COUNT+bundled_count;i++){
  const char *id=i<MLA_COUNT?
   ((arms&(UINT64_C(1)<<i))?ml_arsenal[i].id:NULL):
   ((bundled&(1u<<(i-MLA_COUNT)))?ml_bundled_arm_ids[i-MLA_COUNT]:NULL);
  if(!id)continue;
  const char *name=id;
  for(int e=0;e<g_equip_count;e++)
   if(ml_equal(g_equip[e].id,id)){name=g_equip[e].name;break;}
  const char *reason=i<MLA_COUNT?__atomic_load_n(&ml_arsenal_issues[i],__ATOMIC_ACQUIRE):
   ml_provider_reason(i-MLA_COUNT);
  rows[count].name=name;
  rows[count].hint=id;
  rows[count++].reason=reason?reason:"Weapon registration could not be verified";
 }
 unsigned bad_side=0;
 const char *blocked=ml_profile_arm_problem(&g_work,&bad_side);
 if(blocked && bad_side && (arms>>63)){
  rows[count].name=bad_side==ML_W_POSITION_LEFT?"CURRENT PROFILE / LEFT ARM BLOCKED":"CURRENT PROFILE / RIGHT ARM BLOCKED";
  rows[count].hint="Select a working replacement for this slot, then press DEPLOY.";
  rows[count++].reason=blocked;
 }
 if(bolt){
  rows[count].name="GLADIUS / VISUALS ONLY";
  rows[count].hint="Check EXOLAB GLADIUS FX in the log. This warning does not block deployment.";
  rows[count++].reason=bolt==1?"LAS-16 package did not load. Check modloader.log for 6DB0C562C2BC10B3.":
   "Sickle bolt or particle references missing. Check projectile effects mods.";
 }
 if(!count)return 0;
 const int have_slots=chassis_limit && table_full;
 const int open=have_slots && ml_registration_slots_open;
 const float details_height=have_slots?45.f:0.f;
 int visible=(int)((d->height-218.f-details_height-(open?95.f:0.f))/56.f);
 if(visible<1)visible=1;
 if(visible>(open?4:7))visible=open?4:7;
 if(visible>count)visible=count;
 int slot_visible=0;
 if(open){
  slot_visible=(int)((d->height-218.f-details_height-visible*56.f)/29.f);
  if(slot_visible<1)slot_visible=1;
  if(slot_visible>ML_CHASSIS_TABLE_SLOTS)slot_visible=ML_CHASSIS_TABLE_SLOTS;
 }
 const float w=d->width<820.f?d->width-40.f:780.f;
 const float h=182.f+visible*56.f+details_height+slot_visible*29.f;
 const float x=(d->width-w)*.5f,y=(d->height-h)*.5f;
 const float disclosure_y=y+115.f+visible*56.f;
 const float slots_y=disclosure_y+43.f;
 const int over_slots=open && in->x>=x && in->x<x+w && in->y>=slots_y &&
                      in->y<slots_y+slot_visible*29.f;
 int *scroll=over_slots?&ml_registration_slots_scroll:&ml_registration_scroll;
 const int max_scroll=over_slots?ML_CHASSIS_TABLE_SLOTS-slot_visible:count-visible;
 if(in->wheel>0.f && *scroll<max_scroll)(*scroll)++;
 if(in->wheel<0.f && *scroll>0)(*scroll)--;
 if(ml_registration_scroll>count-visible)ml_registration_scroll=count-visible;
 if(open && ml_registration_slots_scroll>ML_CHASSIS_TABLE_SLOTS-slot_visible)
  ml_registration_slots_scroll=ML_CHASSIS_TABLE_SLOTS-slot_visible;

 ui_rect(d,0,0,d->width,d->height,HF_RGBA(0,0,0,215),0);
 ui_rect(d,x,y,w,h,C_PANEL,C_BORDER);
 ui_marquee(d,x+24,y+32,w-48.f,bolt && count==1?"GLADIUS BOLT EFFECTS WARNING":"SOME EXOLAB EQUIPMENT IS UNAVAILABLE",22,C_GOLD);
 if(chassis_limit){
  ui_marquee(d,x+24,y+57,w-48.f,"The game has 12 shared chassis slots. Other vehicle mods can use them too.",14,C_TEXT);
  ui_marquee(d,x+24,y+77,w-48.f,"To free space, disable another mod that adds vehicles and restart the game.",14,C_TEXT);
  if(!have_slots)ui_txt(d,x+24,y+98,"The game confirmed the limit. Slot names could not be read.",13,C_DIM);
 }else if(bolt && count==1){
  ui_marquee(d,x+24,y+57,w-48.f,"The Gladius can still fire. Its bolts may be invisible on this PC.",14,C_TEXT);
  ui_marquee(d,x+24,y+77,w-48.f,"If reporting this, include your EXOLab log and whether you were piloting or watching.",14,C_TEXT);
 }else{
  ui_marquee(d,x+24,y+57,w-48.f,"Replace blocked arms before deploying. Your saved profiles are preserved.",14,C_TEXT);
  ui_marquee(d,x+24,y+77,w-48.f,"Check the listed donor and local stat edits first. Search the EXOLab log by weapon ID.",14,C_TEXT);
 }
 if(count>visible)ui_txt(d,x+24,y+98,"SCROLL OVER WARNINGS FOR MORE",13,C_DIM);
 for(int i=0;i<visible;i++){
  const int index=i+ml_registration_scroll;
  const float row_y=y+128.f+i*56.f;
  ui_marquee(d,x+24,row_y,w-48.f,rows[index].name,16,C_TEXT);
  ui_marquee(d,x+24,row_y+17.f,w-48.f,rows[index].reason,14,C_TEXT);
  if(rows[index].hint)ui_marquee(d,x+24,row_y+33.f,w-48.f,rows[index].hint,12,C_DIM);
 }
 if(have_slots){
  unsigned order[ML_CHASSIS_TABLE_SLOTS],used=0,other=0;
  for(unsigned kind=ML_CHASSIS_OTHER;kind<=ML_CHASSIS_VANILLA;kind++)
   for(unsigned i=0;i<ML_CHASSIS_TABLE_SLOTS;i++)
    if(ml_chassis_table.kinds[i]==(enum MlChassisOwnerKind)kind){
     order[used++]=i;
     if(kind==ML_CHASSIS_OTHER)other++;
    }
  char toggle[120],number[12];
  ui_uint(number,sizeof number,other);
  ml_copy(toggle,sizeof toggle,open?"Hide chassis slots":"Show chassis slots");
  ml_cat(toggle,sizeof toggle,"  |  ");
  ml_cat(toggle,sizeof toggle,number);
  ml_cat(toggle,sizeof toggle,other==1?" slot used by another mod":" slots used by other mods");
  if(ui_button(d,in,x+24,disclosure_y,w-48.f,34.f,toggle,open)){
   ml_registration_slots_open=!open;
   ml_registration_slots_scroll=0;
  }
  static const char *const source[]={"OTHER MOD","EXOLAB","VANILLA"};
  for(int row=0;row<slot_visible;row++){
   const unsigned slot=order[ml_registration_slots_scroll+row];
   const enum MlChassisOwnerKind kind=ml_chassis_table.kinds[slot];
   const float row_y=slots_y+row*29.f;
   const HfColour color=kind==ML_CHASSIS_OTHER?C_GOLD:kind==ML_CHASSIS_VANILLA?C_DIM:C_TEXT;
   if(kind==ML_CHASSIS_OTHER)ui_rect(d,x+24,row_y,w-48.f,26.f,C_SELECT,0);
   char slot_label[28]="Slot ";
   ui_uint(number,sizeof number,slot+1u);
   ml_cat(slot_label,sizeof slot_label,number);
   ui_txt(d,x+33,row_y+18.f,slot_label,13,C_DIM);
   ui_marquee(d,x+96,row_y+18.f,w-244.f,ml_chassis_table.labels[slot],15,color);
   ui_txt(d,x+w-132.f,row_y+18.f,source[kind],12,color);
  }
  if(open && slot_visible<ML_CHASSIS_TABLE_SLOTS)
   ui_txt(d,x+24,y+h-26,"SCROLL OVER SLOTS FOR MORE",13,C_DIM);
 }
 if(ui_button(d,in,x+w-158,y+h-51,134,35,"DISMISS",0))ml_registration_dismissed=1;
 return 1;
}

static void ml_menu_pointer(const HfDraw *draw,const HfInput *input){
 if(draw->size<offsetof(HfDraw,hide_pointer)+sizeof draw->hide_pointer ||
    !draw->hide_pointer || !draw->lines || !draw->polygon)return;
 const float x=input->x,y=input->y;
 if(x<0.f || y<0.f || x>=draw->width || y>=draw->height)return;
 const HfPoint tip[]={{x,y},{x+4,y+19},{x+8,y+13},{x+18,y+11}};
 draw->hide_pointer();
 draw->polygon(tip,4,HF_RGBA(250,233,160,255));
 draw->lines(tip,4,HF_RGBA(26,27,25,255),1.25f,1);
}

static int ml_deploy_wait_release;

#include "ml_settings_menu.h"
#include "ml_pad_help.h"
static int ml_menu_draw(void*user,const HfDraw*d,const HfInput*in,float dt){
 (void)user;
 if(!d||!d->rect||!d->text||!in||in->closing||
    __atomic_load_n(&g_state,__ATOMIC_ACQUIRE)!=HF_STATE_SHIP)return 0;
 HfInput merged=*in;
 if(pad_menu_input(d,&merged,dt)){
  if(g_edit_name)g_edit_name=0;
  else if(pad_help)pad_help=0;
  else if(tune_open)tune_open=0;
  else if(ml_settings_open)ml_settings_open=0;
  else if(g_loadout_modal){g_loadout_modal=0;g_edit_name=g_delete_confirm=0;}
  else return 0;
  return 1;
 }
 in=&merged;
 ui_colors();
 g_ui_input=in;g_button_index=0;g_hover_this=0;
 if(ui_registration_warning(d,in)){ml_menu_pointer(d,in);return 1;}
 if(pad_help){pad_help_draw(d,in);ml_menu_pointer(d,in);return 1;}
 if(tune_open){tune_page(d,in);ml_menu_pointer(d,in);return 1;}
 if(ml_settings_open){ui_settings_page(d,in);ml_menu_pointer(d,in);return 1;}
 if(g_loadout_modal)ui_name_keys(in);
 HfInput blocked=*in;
 if(g_loadout_modal){blocked.down=0;blocked.pressed=0;blocked.released=0;blocked.wheel=0;blocked.key_count=0;}
 const HfInput*base_in=g_loadout_modal?&blocked:in;
 const HfInput*overlay_in=in;in=base_in;
 g_ui_input=base_in;g_frame_dt=dt>0.f&&dt<.2f?dt:.016f;g_ui_time+=g_frame_dt;if(g_ui_time>240.f)g_ui_time-=240.f;
 g_hover_candidate.valid=0;
 g_stat_lease=ml_stats_acquire();
 if(g_delete_confirm){g_delete_countdown-=dt;if(g_delete_countdown<=0.f)g_delete_confirm=0;}
 g_button_index=0;g_hover_this=0;
 if(d->backdrop)d->backdrop(.88f,.68f,3.f);
 ui_rect(d,0,0,d->width,d->height,C_BG,0);
 float left=24.f,leftw=242.f,rightw=310.f,right=d->width-rightw-24.f;
 float stats_w=628.f,stats_x=right-stats_w-13.f;
 float preview_x=left+leftw+13.f,preview_w=stats_x-preview_x-13.f;
 if(preview_w<420.f){stats_w=(d->width-leftw-rightw-100.f)*.50f;stats_x=right-stats_w-13.f;preview_w=stats_x-preview_x-13.f;}
 ui_logo_draw(d,20.f,5.f,282.f,96.f);
 if(ui_button(d,in,d->width-456,28,202,44,"CONTROLLER HELP",0))pad_help=1;
 d->text(d->width-30,50,"ESC / B  -  CLOSE",14,HF_FACE_BODY,HF_ALIGN_RIGHT,C_DIM);
 ui_rect(d,left,104,leftw,814,C_PANEL,C_BORDER);
 ui_txt(d,left+15,136,"FRAMES",23,C_TEXT);
 for(int i=0;i<g_frame_count&&i<9;i++){
  float yy=160+i*86.f;if(yy+76>894.f)break;
  int chosen=i==g_frame_index;
  if(ui_button(d,in,left+8,yy,leftw-16,74,g_frames[i].name,chosen))ui_frame_set(i);
  ui_marquee(d,left+20,yy+57,leftw-45,g_frames[i].designation,13,chosen?C_GOLD:C_DIM);
  if(ui_hot(in,left+8,yy,leftw-16,74))ui_hover_offer(g_button_index,g_frames[i].name,g_frames[i].description,"FRAME",-1,0);
 }
 if(!g_frame_count)ui_txt(d,left+10,192,"NO COMPATIBLE FRAMES",13,C_GOLD);
 /* Live component hot-spots remain on the illustrative interactive chassis. */
 ui_schematic(d,in,preview_x,104,preview_w,576);
 ui_rect(d,preview_x,692,preview_w,226,C_PANEL,C_BORDER);
 if(g_frame_count){
  MlFrame*f=&g_frames[g_frame_index];
  ui_txt(d,preview_x+17,722,f->designation,26,C_ACCENT);
  ui_txt(d,preview_x+17,750,f->name,18,C_TEXT);
  char line[170];ml_copy(line,sizeof line,"ARMOR: ");ml_cat(line,sizeof line,f->armor);
  ml_cat(line,sizeof line,"   HEALTH: ");ml_cat(line,sizeof line,f->health);
  ml_cat(line,sizeof line,"   SPEED: ");ml_cat(line,sizeof line,f->speed);
  ui_marquee(d,preview_x+17,775,preview_w-35.f,line,14,C_DIM);
  ui_txt(d,preview_x+17,800,"INNATE SYSTEMS",13,C_GOLD);
  ui_marquee(d,preview_x+17,821,preview_w-35.f,f->innates[0]?f->innates:"NOT LISTED",15,C_TEXT);
  d->rect(preview_x+16,838,preview_x+preview_w-16,839,C_BORDER,0,0);
  ui_txt(d,preview_x+17,860,"SELECTED COMPONENT",13,C_GOLD);
  ui_marquee(d,preview_x+17,883,preview_w-38,ui_slot_selected_name(g_slot_index),16,C_TEXT);
  ui_marquee(d,preview_x+17,904,preview_w-38,ui_slot_description(g_slot_index),13,C_DIM);
 }
 if(g_stats_tab==2)ui_stats_weapon(d,in,stats_x,104,stats_w,569);
 else ui_stats_frame(d,in,stats_x,104,stats_w,569);
 /* Manual tabs are still available; component clicks choose a sensible default. */
 if(ui_button(d,in,stats_x+16,110,158,36,"FRAME STATS",g_stats_tab==1)){
  if(g_stats_tab!=1){g_stats_tab=1;g_stats_scroll=0.f;g_stats_focus_arm=-1;}
 }
 if(ui_button(d,in,stats_x+184,110,166,36,"WEAPON STATS",g_stats_tab==2)){
  if(g_stats_tab!=2){g_stats_tab=2;g_stats_scroll=0.f;g_stats_focus_arm=-1;}
 }
 if(ui_button(d,in,stats_x+stats_w-166,110,151,36,"REFRESH STATS",0)){
  __atomic_store_n(&g_scan_requested,1u,__ATOMIC_RELEASE);
  __atomic_store_n(&g_native_refresh,1u,__ATOMIC_RELEASE);
  ml_copy(g_feedback,sizeof g_feedback,"STAT SCAN REQUESTED - READ ONLY");
 }
 ui_rect(d,stats_x,685,stats_w,233,C_PANEL,C_BORDER);
 ui_txt(d,stats_x+16,717,"COMPONENT DESCRIPTION",21,C_TEXT);
 if(g_frame_count){
  ui_txt(d,stats_x+18,753,g_frames[g_frame_index].slot[g_slot_index].position,15,C_GOLD);
  ui_marquee(d,stats_x+18,781,stats_w-38.f,ui_slot_selected_name(g_slot_index),18,C_TEXT);
  d->rect(stats_x+16,797,stats_x+stats_w-16,798,C_BORDER,0,0);
  ui_wrapped(d,stats_x+18,819,stats_w-38.f,ui_slot_description(g_slot_index),14,5,C_DIM);
 }
 ui_rect(d,right,104,rightw,814,C_PANEL,C_BORDER);
 if(g_frame_count && g_slot_index>=0 && g_slot_index<g_frames[g_frame_index].slots){
  const MlSlot *slot=&g_frames[g_frame_index].slot[g_slot_index];
  ui_txt(d,right+13,135,ml_equal(slot->kind,"weapon")?"AVAILABLE WEAPONS":"AVAILABLE COMPONENTS",21,C_TEXT);
  ui_txt(d,right+13,162,slot->position,14,C_GOLD);
  ui_draw_options(d,in,right+11,179,rightw-22,903.f,slot->kind);
 }
 ui_rect(d,28,929,d->width-56,119,C_PANEL,C_BORDER);
 float by=965;
 if(ui_button(d,in,44,by,264,52,"MANAGE LOADOUTS",0)){
  ui_modal_open();
 }
 const char* active_name=g_active_profile>=0&&g_active_profile<g_profile_count?
                         g_profiles[g_active_profile].name:"NO ACTIVE PROFILE";
 if(ui_button(d,in,320,by,160,52,"SETTINGS",0)){
  ml_draft=ml_prefs();ml_settings_error=0;ml_settings_open=1;
 }
 float active_width=d->width-788.f;
 ui_txt(d,511,953,"ACTIVE PROFILE",12,C_DIM);
 ui_marquee(d,513,992,active_width,active_name,19,C_TEXT);
 if(ml_deploy_wait_release){
  if(!(in->down&HF_MOUSE_LEFT) || (in->released&HF_MOUSE_LEFT)){
   ml_deploy_wait_release=0;
   __atomic_store_n(&g_menu_deploy_close,1u,__ATOMIC_RELEASE);
  }
 }else if(ui_button(d,base_in,d->width-263,by,218,52,"DEPLOY",0) && ui_save_active()){
  ml_next_call_in_feedback();
  __atomic_store_n(&g_menu_confirm_close,1u,__ATOMIC_RELEASE);
  ml_deploy_wait_release=1;
  ml_menu_pointer(d,in);
  ml_stats_release(g_stat_lease);g_stat_lease=-1;
  return 1;
 }
 const char *deploy_feedback=__atomic_load_n(&ml_coop_local_assault_denied,__ATOMIC_ACQUIRE)?
  "BOTH ASSAULTS ARE RESERVED. SELECT A SCOUT PROFILE OR WAIT FOR A RESERVATION.":g_feedback;
 ui_trunc(d,44,1034,deploy_feedback,13,C_GOLD,(int)((d->width-93)/7.5f));
 if(g_hover_this!=g_hover_previous && g_hover_this!=0 && !(in->pressed&HF_MOUSE_LEFT))
  ml_sound_request(ML_SFX_HIGHLIGHT);
 g_hover_previous=g_hover_this;
 if(!g_loadout_modal)ui_hover_draw(d,in);
 if(g_loadout_modal)ui_loadout_management(d,overlay_in);
 ml_menu_pointer(d,in);

 ml_stats_release(g_stat_lease);g_stat_lease=-1;
 return 1;
}
static int ml_menu_can_open(void*user){
 (void)user;
 return __atomic_load_n(&g_state,__ATOMIC_ACQUIRE)==HF_STATE_SHIP &&
        !__atomic_load_n(&g_native_menu_presenter,__ATOMIC_ACQUIRE);
}
static void ml_menu_opened(void*user,int open){
 (void)user;
 pad_menu_begin();
 pad_help=tune_open=ml_settings_open=0;
 ml_deploy_wait_release=0;
 __atomic_store_n(&g_menu_open,open?1u:0u,__ATOMIC_RELEASE);
 if(open){
  ml_registration_dismissed=ml_registration_scroll=0;
  ml_registration_slots_open=ml_registration_slots_scroll=0;
  __atomic_store_n(&g_scan_requested,1u,__ATOMIC_RELEASE);
 }
 else{
  g_loadout_modal=0;g_edit_name=0;g_delete_confirm=0;
  __atomic_store_n(&g_menu_input_handoff,1u,__ATOMIC_RELEASE);
 }
 if(open)ml_sound_request(ML_SFX_OPEN);
 else ml_sound_request(__atomic_exchange_n(&g_menu_confirm_close,0u,__ATOMIC_ACQ_REL)?ML_SFX_CONFIRM:ML_SFX_EXIT);
}

#endif
