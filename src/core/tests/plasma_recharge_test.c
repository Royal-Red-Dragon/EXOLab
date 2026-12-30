#include "../ml_plasma_recharge_rules.h"
#include <assert.h>
#include <stdio.h>

int main(void){
 float remaining=ML_PLASMA_DELAY;
 for(unsigned i=0;i<11;++i)assert(!ml_plasma_recharge_dose(&remaining,81,100,.25f));
 assert(ml_plasma_recharge_dose(&remaining,81,100,.25f)==10);
 for(unsigned i=0;i<3;++i)assert(!ml_plasma_recharge_dose(&remaining,91,100,.25f));
 assert(ml_plasma_recharge_dose(&remaining,91,100,.25f)==9);
 assert(!ml_plasma_recharge_dose(&remaining,100,100,.25f));
 assert(remaining==3.f);
 assert(ml_plasma_base_fuel(100)>14.99f && ml_plasma_base_fuel(100)<15.01f);
 assert(ml_plasma_fuel_charge(10,1.5f,1.f)==1.5f);
 assert(ml_plasma_fuel_charge(10,.74f,1.f)==.74f);
 assert(ml_plasma_fuel_charge(10,0.f,1.f)==0.f);
 assert(ml_plasma_fuel_charge(10,50.f,2.f)==3.f);
 remaining=0.f;
 assert(ml_plasma_recharge_dose(&remaining,60,100,.25f)==10);
 assert(ml_plasma_fuel_charge(10,0.f,1.f)==0.f);
 puts("Plasma recharge: cadence, partial fuel, zero-fuel continuation and fuel modifiers passed.");
 return 0;
}
