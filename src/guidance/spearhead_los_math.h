#ifndef SPEARHEAD_LOS_MATH_H
#define SPEARHEAD_LOS_MATH_H
/* Portable world-space 3D line-segment vs axis-aligned box intersection.
 * PURE arithmetic. It does not look up mission terrain/physics geometry.
 * The AABB is an opt-in integration test, never auto-enabled in a mission.
 * Return 1 when any part of segment [from,to] crosses solid box [min,max]. */
static int sl_segment_hits_box(const float from[3],const float to[3],
                               const float minimum[3],const float maximum[3]){
 float enter=0.f,exit=1.f;
 for(unsigned axis=0;axis<3;axis++){
  const float delta=to[axis]-from[axis];
  if(delta>-0.0000001f && delta<0.0000001f){
   if(from[axis]<minimum[axis]||from[axis]>maximum[axis])return 0;
   continue;
  }
  float a=(minimum[axis]-from[axis])/delta;
  float b=(maximum[axis]-from[axis])/delta;
  if(a>b){float swap=a;a=b;b=swap;}
  if(a>enter)enter=a;
  if(b<exit)exit=b;
  if(enter>exit)return 0;
 }
 return enter<=1.f && exit>=0.f;
}
#endif
