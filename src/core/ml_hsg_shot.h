#pragma once
typedef struct {
 unsigned mode,barrel,seen,calls,backblasts;
 uint32_t weapon,unit;
 float origin[3],basis[16],forward[3];
 int have_origin;
} HsgShot;
static _Thread_local HsgShot *hsg_current;

/* Set only around the verified HSG ProjectileFire call on this thread.
   An unrelated weapon firing concurrently must keep its normal backblast. */
int exolab_hsg_block_backblast(uint32_t source){
 HsgShot *shot=hsg_current;
 if(!shot || !source || source!=shot->weapon)return 0;
 shot->backblasts++;
 return 1;
}
