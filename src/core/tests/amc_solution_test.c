#include "ml_amc_solution.h"
#include <assert.h>
#include <math.h>
int main(void){
 for(int sign=-1;sign<=1;sign+=2){
  float p[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,1.2f,1};
  float target[]={sign*3.f,100,0},range;
  assert(amc_converge(p,target,&range));
  for(int i=0;i<3;i++)assert(fabsf(p[12+i]+range*p[4+i]-target[i])<.0001f);
  assert(fabsf(amc_dot3(p,p+4))<.00001f);
  assert(fabsf(amc_dot3(p+4,p+8))<.00001f);
  assert(fabsf(amc_dot3(p+4,p+4)-1)<.00001f);
  target[0]=sign*12.f;
  assert(!amc_converge(p,target,&range));
  target[1]=-100;
  assert(!amc_converge(p,target,&range));
 }
 assert(amc_path_status(1,1,3,150)==AMC_BLOCKED);
 assert(amc_path_status(1,1,30,150)==AMC_BLOCKED);
 assert(amc_path_status(1,1,8,8)==AMC_NEAR);
 assert(amc_path_status(1,1,150,150)==AMC_ALIGNED);
 assert(amc_path_status(0,0,12,150)==AMC_TRACKING);
 assert(amc_path_status(0,1,3,150)==AMC_BLOCKED);
 assert(amc_path_status(1,-1,0,150)==AMC_UNKNOWN);
 return 0;
}
