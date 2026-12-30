#include "../ballista_los_physics.h"
#include <assert.h>
#include <stdio.h>

int main(void){
 BallistaPhysicsHit hit={0};
 assert(sizeof(hit)==44);
 hit.unit=77;hit.distance=4.0f;
 assert(ballista_los_hit_policy(0,&hit,50.0f,77,0)==1); /* nothing hit */
 assert(ballista_los_hit_policy(1,&hit,50.0f,77,0)==1); /* target hit */
 assert(ballista_los_hit_policy(1,&hit,50.0f,12,0)==0); /* other object */
 assert(ballista_los_hit_policy(1,&hit,50.0f,12,1)==2); /* own mech */
 hit.unit=0;
 assert(ballista_los_hit_policy(1,&hit,50.0f,12,0)==0); /* world terrain */
 hit.distance=50.3f;
 assert(ballista_los_hit_policy(1,&hit,50.0f,12,0)==-1); /* impossible ray result */
 hit.distance=-1.0f;
 assert(ballista_los_hit_policy(1,&hit,50.0f,12,0)==-1);
 hit.distance=0.0f/0.0f;
 assert(ballista_los_hit_policy(1,&hit,50.0f,12,0)==-1); /* NaN */
 assert(ballista_los_hit_policy(2,&hit,50.0f,12,0)==-1); /* excess hits */
 assert(ballista_los_hit_policy(1,NULL,50.0f,12,0)==-1);
 puts("PASS: native Havok hit policy (10 cases; object, target, own geometry, terrain, invalid) ");
 return 0;
}
