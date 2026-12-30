#ifndef EXOLAB_ML_PLASMA_RECHARGE_RULES_H
#define EXOLAB_ML_PLASMA_RECHARGE_RULES_H

#define ML_PLASMA_DELAY 3.f
#define ML_PLASMA_PER_TICK 10
#define ML_PLASMA_FUEL_PER_ROUND .15f

static int ml_plasma_recharge_dose(float *remaining,int rounds,int capacity,float dt){
 if(rounds>=capacity){*remaining=ML_PLASMA_DELAY;return 0;}
 *remaining-=dt;
 if(*remaining>.0001f)return 0;
 *remaining+=1.f;
 const int deficit=capacity-rounds;
 return deficit<ML_PLASMA_PER_TICK?deficit:ML_PLASMA_PER_TICK;
}
static float ml_plasma_base_fuel(int rounds){
 return ML_PLASMA_FUEL_PER_ROUND*(float)rounds;
}

static float ml_plasma_fuel_charge(int rounds,float fuel,float multiplier){
 const float cost=ml_plasma_base_fuel(rounds)*multiplier;
 return cost<fuel?cost:fuel;
}
#endif
