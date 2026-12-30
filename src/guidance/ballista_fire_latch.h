#ifndef BALLISTA_FIRE_LATCH_H
#define BALLISTA_FIRE_LATCH_H
/* Only a completed hold can request a shot. Cancellation discards the hold. */
typedef struct SlFireLatch { int down; } SlFireLatch;
static void sl_fire_latch_reset(SlFireLatch *l){l->down=0;}
static int sl_fire_latch_poll(SlFireLatch *l,int pressed,int locked){
 const int release=l->down && !pressed && locked;
 l->down=!!pressed;
 return release;
}
#endif
