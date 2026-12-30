#ifndef ML_CLIMATE_RULES_H
#define ML_CLIMATE_RULES_H

typedef enum MlClimate {
 ML_CLIMATE_UNKNOWN,ML_CLIMATE_TEMPERATE,ML_CLIMATE_COLD,ML_CLIMATE_HOT
} MlClimate;
typedef struct MlClimateHeat {
 float capacity_mul,cooling_mul;
} MlClimateHeat;

static inline MlClimateHeat ml_climate_heat(MlClimate climate,int insulated){
 if(climate==ML_CLIMATE_COLD)
  return (MlClimateHeat){insulated?.875f:.75f,1.30f};
 if(climate==ML_CLIMATE_HOT)
  return (MlClimateHeat){1.30f,insulated?.85f:.70f};
 return (MlClimateHeat){1.f,1.f};
}
/* Extreme Cold reduces the existing delay to at most a tenth of a second. */
#define ML_CLIMATE_COLD_DELAY_MAX_SECONDS .10f

static inline float ml_climate_cooling_delay(MlClimate climate,float delay){
 return climate==ML_CLIMATE_COLD && delay>ML_CLIMATE_COLD_DELAY_MAX_SECONDS?
        ML_CLIMATE_COLD_DELAY_MAX_SECONDS:delay;
}
static inline int ml_climate_near(float a,float b){
 const float diff=a-b;
 return diff>=-.002f && diff<=.002f;
}
static inline MlClimate ml_climate_cooling_sample(float live,float hot,float cold){
 if(!(hot>.05f && hot<.998f && cold>1.002f && cold<5.f))return ML_CLIMATE_UNKNOWN;
 if(ml_climate_near(live,hot))return ML_CLIMATE_HOT;
 if(ml_climate_near(live,cold))return ML_CLIMATE_COLD;
 if(ml_climate_near(live,1.f))return ML_CLIMATE_TEMPERATE;
 return ML_CLIMATE_UNKNOWN;
}

void ml_runtime_set_climate(MlClimate climate);
#endif
