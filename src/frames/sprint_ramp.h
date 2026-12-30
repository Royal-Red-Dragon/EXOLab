#ifndef EXOLAB_SPRINT_RAMP_H
#define EXOLAB_SPRINT_RAMP_H

#define ML_MIN_GAIT_MPS 2.f
#define ML_GAIT_NUMERATOR 20.f

static inline float exolab_gait_speed(float speed){
 return speed>=ML_MIN_GAIT_MPS?speed:ML_MIN_GAIT_MPS;
}

static inline float exolab_gait_clamp_divisor(float divisor){
 const float maximum=ML_GAIT_NUMERATOR/ML_MIN_GAIT_MPS;
 return divisor>maximum?maximum:divisor;
}

static inline float exolab_sprint_progress(float progress,float dt,float seconds){
 float next=progress+dt/seconds;
 if(next<=0.f)return 0.f;
 return next<1.f?next:1.f;
}

/* The animation variable divides gait speed. Ease the speed itself. */
static inline float exolab_sprint_divisor(float walk,float sprint,float progress){
 if(progress<=0.f)return walk;
 if(progress>=1.f)return sprint;
 float blend=progress*progress*(3.f-2.f*progress);
 return 1.f/((1.f-blend)/walk+blend/sprint);
}

#endif
