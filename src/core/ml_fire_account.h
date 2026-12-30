#ifndef ML_FIRE_ACCOUNT_H
#define ML_FIRE_ACCOUNT_H
typedef struct MlFireMeter {float age,gap;unsigned confirmed;} MlFireMeter;
static float ml_fire_elapsed(float dt){return dt>0.f?(dt>.3f?.3f:dt):0.f;}
/* Native events always win. Between pulses a held trigger sustains the
   burst. Without mouse input bill only intervals bounded by real pulses. */
static float ml_fire_seconds(MlFireMeter *m,int pulse,int held,float dt,float windup){
 if(held && !pulse && m->gap>0.f)*m=(MlFireMeter){0};
 if(held)m->age+=dt;
 else m->age=0.f;
 if(pulse){
  float seconds=dt;
  if(m->confirmed && m->gap>0.f && m->gap+dt<=.20f)seconds+=m->gap;
  m->gap=0.f;m->confirmed=1;
  return seconds;
 }
 if(held && (m->confirmed || (windup>0.f && m->age>=windup+.20f))){
  m->gap=0.f;
  return dt;
 }
 if(!held){
  m->gap+=dt;
  if(m->gap>=.20f)*m=(MlFireMeter){0};
 }
 return 0.f;
}
#endif
