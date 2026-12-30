#ifndef EXOLAB_ML_FLAK_RELOAD_RULES_H
#define EXOLAB_ML_FLAK_RELOAD_RULES_H

/* SG-55 WeaponRounds live row, verified on both arm entities in build 25480438. */
enum {ML_FLAK_RESERVE=0, ML_FLAK_LOADED=2, ML_FLAK_FEED_WORDS=5};
static inline uint32_t ml_flak_transfer(uint32_t feed[ML_FLAK_FEED_WORDS],uint32_t capacity){
 uint32_t loaded=feed[ML_FLAK_LOADED],reserve=feed[ML_FLAK_RESERVE];
 if(!capacity || capacity>2047 || loaded>=capacity || !reserve || reserve>=1000000u)return 0;
 uint32_t amount=capacity-loaded;
 if(amount>reserve)amount=reserve;
 feed[ML_FLAK_RESERVE]-=amount;
 feed[ML_FLAK_LOADED]+=amount;
 return amount;
}
static inline uint32_t ml_flak_transfer_shell(uint32_t feed[ML_FLAK_FEED_WORDS],uint32_t capacity){
 uint32_t loaded=feed[ML_FLAK_LOADED];
 return loaded<capacity && capacity<=2047u?ml_flak_transfer(feed,loaded+1u):0;
}
#endif
