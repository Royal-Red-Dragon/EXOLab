#ifndef SPEARHEAD_PROFILES_H
#define SPEARHEAD_PROFILES_H
#include <stdint.h>
/* SDK-independent profile selection; test exact implementations on host.
 * HEAVY preserves the v0.5.9 native-filter predicate. Medium and light
 * boundaries are provisional gameplay approximations based on type stats. */
#define SL_PROFILE_HEAVY 1u
#define SL_PROFILE_ELITE 2u
#define SL_PROFILE_CHAFF 3u
static inline uint32_t sl_profile_classify(uint32_t armor,int32_t hp){
 if(armor>16||hp<=0||hp>=1000000)return 0;
 if(armor>=4||hp>=900||(armor>=3&&hp>=550))return SL_PROFILE_HEAVY;
 if(armor>=2||hp>=300)return SL_PROFILE_ELITE; /* medium */
 return SL_PROFILE_CHAFF; /* light */
}
static inline int sl_profile_permits(uint32_t selected,uint32_t tier){
 if(tier<SL_PROFILE_HEAVY||tier>SL_PROFILE_CHAFF)return 0;
 if(selected==SL_PROFILE_HEAVY)return tier==SL_PROFILE_HEAVY;
 if(selected==SL_PROFILE_ELITE)return tier==SL_PROFILE_HEAVY||tier==SL_PROFILE_ELITE;
 if(selected==SL_PROFILE_CHAFF)return tier==SL_PROFILE_ELITE||tier==SL_PROFILE_CHAFF;
 return 0;
}
#endif
