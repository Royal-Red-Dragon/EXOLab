/* Stateless draw-thread prediction tests: no HellForge mutation is possible. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../ml_api.h"
#include "../ml_passive_rules.h"
/* The prediction helper depends only on immutable stat values + rule struct. */
#define MLPV_AMMO (1u<<0)
#define MLPV_RATE (1u<<1)
#define MLPV_SPREAD_H (1u<<2)
#define MLPV_SPREAD_V (1u<<3)
typedef struct MlArmStat {
 unsigned known, ammo, preview_mask;
 float base_ammo,base_rpm,base_spread_h,base_spread_v;
 float rpm,spread_h,spread_v;
} MlArmStat;
#include "../ml_weapon_preview.h"
static int eq(float a,float b){return fabsf(a-b)<.02f;}
int main(void){
 MlArmStat s={0};
 assert(ml_weapon_preview(NULL,NULL,1).projected==0);
 assert(eq(ml_weapon_preview(&s,NULL,1).ammo,0));
 s.known=1;s.ammo=1875;s.rpm=1080;s.spread_h=7;s.spread_v=5.6f;
 s.base_ammo=1500;s.base_rpm=900;s.base_spread_h=10;s.base_spread_v=8;
 s.preview_mask=MLPV_AMMO|MLPV_RATE|MLPV_SPREAD_H|MLPV_SPREAD_V;
 MlPassiveRule feed=ml_passive_rule("somethinglurks.passive.advanced-ballistic-feed");
 MlWeaponPreview live=ml_weapon_preview(&s,&feed,0);
 assert(eq(live.ammo,1875)&&eq(live.rpm,1080)&&!live.projected);
 MlWeaponPreview draft=ml_weapon_preview(&s,&feed,1);
 assert(eq(draft.ammo,1500)&&eq(draft.rpm,1080));
 assert(eq(draft.spread_h,10)&&eq(draft.spread_v,8));
 MlPassiveRule bulk=ml_passive_rule("somethinglurks.passive.bulk-internal-magazine");
 draft=ml_weapon_preview(&s,&bulk,1);
 assert(eq(draft.ammo,2047));
 s.preview_mask=MLPV_AMMO;
 draft=ml_weapon_preview(&s,&bulk,1);
 assert(eq(draft.ammo,2047)&&eq(draft.rpm,1080)&&eq(draft.spread_h,7));
 s.preview_mask=0;
 draft=ml_weapon_preview(&s,&bulk,1);
 assert(eq(draft.ammo,1875)&&!draft.projected);
 puts("External draft: original baseline, save-only live state, magazine cap, private capability guard passed.");
}
