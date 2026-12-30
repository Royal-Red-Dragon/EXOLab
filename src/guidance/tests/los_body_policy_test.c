#include "../ballista_los_physics.h"
#include "../ballista_los_body_samples.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 BallistaPhysicsHit h={0};h.distance=8.f;h.unit=22;
 assert(ballista_los_body_hit_policy(0,&h,50.f,22,0)==0); /* empty sky MUST NOT count */
 assert(ballista_los_body_hit_policy(1,&h,50.f,22,0)==1); /* target collider */
 assert(ballista_los_body_hit_policy(1,&h,50.f,23,0)==0); /* rock/other enemy */
 assert(ballista_los_body_hit_policy(1,&h,50.f,23,1)==2); /* own mech: continue */
 h.unit=0;assert(ballista_los_body_hit_policy(1,&h,50.f,23,0)==0); /* terrain */
 h.distance=51.f;assert(ballista_los_body_hit_policy(1,&h,50.f,22,0)==-1);
 float root[3]={10,20,2},muzzle[3]={0,20,4},points[BALLISTA_BODY_SAMPLES][3];
 ballista_body_make_samples(root,muzzle,points);
 assert(points[0][2]==8.f&&points[1][2]==11.f&&points[3][2]==14.f);
 assert(points[4][2]==18.f); /* +16m, i.e. actual root+18m */
 assert(points[5][1]<20.f&&points[6][1]>20.f); /* opposite flanks */
 assert(points[9][0]>10.f); /* body-depth sweep */
 float farroot[3]={360,20,2},farmuzzle[3]={0,20,4};
 ballista_body_make_samples(farroot,farmuzzle,points);
 assert(points[5][1]>15.90f&&points[5][1]<16.10f); /* still ~4m lateral at range */
 printf("PASS: body-hit and offset checks\n");return 0;
}
