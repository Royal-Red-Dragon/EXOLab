#ifndef ML_WEAPON_PREVIEW_H
#define ML_WEAPON_PREVIEW_H
/* Draft-only estimates for external weapon statistics. No SDK calls, no
 * component access, no writes. The scanner provides verified capability flags;
 * the actual after-save numbers always come from the engine/owned-edit ledger.
 * Calculations start from ORIGINAL values to avoid compounding an active edit. */
typedef struct MlWeaponPreview {
 float ammo,rpm,spread_h,spread_v;
 uint32_t projected; /* field flags that were projected rather than read live */
} MlWeaponPreview;
static MlWeaponPreview ml_weapon_preview(const MlArmStat*s,const MlPassiveRule*rule,int draft){
 MlWeaponPreview result={0};
 if(!s||!s->known)return result;
 result.ammo=(float)s->ammo;result.rpm=s->rpm;
 result.spread_h=s->spread_h;result.spread_v=s->spread_v;
 if(!draft||!rule)return result;
 if((s->preview_mask&MLPV_AMMO) && s->base_ammo>0.f){
  float n=s->base_ammo*rule->ammo_mul;
  if(n>2047.f)n=2047.f;
  result.ammo=(float)(uint32_t)(n+0.5f);
  result.projected|=MLPV_AMMO;
 }
 if((s->preview_mask&MLPV_RATE) && s->base_rpm>0.f){
  float n=s->base_rpm*rule->rate_mul;
  if(n>20000.f)n=20000.f;
  result.rpm=n;result.projected|=MLPV_RATE;
 }
 if((s->preview_mask&MLPV_SPREAD_H) && s->base_spread_h>0.f){
  float n=s->base_spread_h*rule->spread_mul;
  if(n>10000.f)n=10000.f;
  result.spread_h=n;result.projected|=MLPV_SPREAD_H;
 }
 if((s->preview_mask&MLPV_SPREAD_V) && s->base_spread_v>0.f){
  float n=s->base_spread_v*rule->spread_mul;
  if(n>10000.f)n=10000.f;
  result.spread_v=n;result.projected|=MLPV_SPREAD_V;
 }
 return result;
}
#endif
