#pragma once
/* Explicit catalog aliases. Third-party IDs stay independent. */
static const char *const tune_pairs[][2]={
 {"somethinglurks.weapon.breakthrough-flak-left","somethinglurks.weapon.breakthrough-flak-right"},
 {"somethinglurks.weapon.breakthrough-shield-left","somethinglurks.weapon.breakthrough-shield-right"},
 {"somethinglurks.weapon.chemical-left","somethinglurks.weapon.chemical-right"},
 {"somethinglurks.weapon.compatriot-gatling-left","somethinglurks.weapon.compatriot-gatling-right"},
 {"somethinglurks.weapon.duam108-left","somethinglurks.weapon.duam108-right"},
 {"somethinglurks.weapon.eagle-roar-left","somethinglurks.weapon.eagle-roar-right"},
 {"somethinglurks.weapon.emancipator-autocannon-left","somethinglurks.weapon.emancipator-autocannon-right"},
 {"somethinglurks.weapon.gladius-left","somethinglurks.weapon.gladius-right"},
 {"somethinglurks.weapon.guillotine-left","somethinglurks.weapon.guillotine-right"},
 {"somethinglurks.weapon.heavy-machine-gun-left","somethinglurks.weapon.heavy-machine-gun-right"},
 {"somethinglurks.weapon.howitzer-left","somethinglurks.weapon.howitzer-right"},
 {"somethinglurks.weapon.hsg121-left","somethinglurks.weapon.hsg121-right"},
 {"somethinglurks.weapon.libertas-left","somethinglurks.weapon.libertas-right"},
 {"somethinglurks.weapon.lumberer-cannon-left","somethinglurks.weapon.lumberer-cannon-right"},
 {"somethinglurks.weapon.lumberer-flamethrower-left","somethinglurks.weapon.lumberer-flamethrower-right"},
 {"somethinglurks.weapon.mgl33-left","somethinglurks.weapon.mgl33-right"},
 {"somethinglurks.weapon.micro-rockets-left","somethinglurks.weapon.micro-rockets-right"},
 {"somethinglurks.weapon.patriot-gatling-left","somethinglurks.weapon.patriot-gatling-right"},
 {"somethinglurks.weapon.patriot-rocket-left","somethinglurks.weapon.patriot-rocket-right"},
 {"somethinglurks.weapon.phased-plasma-repeater-left","somethinglurks.weapon.phased-plasma-repeater-right"},
 {"somethinglurks.weapon.piledriver-left","somethinglurks.weapon.piledriver-right"},
 {"somethinglurks.weapon.suffrage-left","somethinglurks.weapon.suffrage-right"},
 {"somethinglurks.weapon.swarm57-left","somethinglurks.weapon.swarm57-right"},
 {"somethinglurks.weapon.tesla-left","somethinglurks.weapon.tesla-right"},
 {"somethinglurks.weapon.spearhead-loft-left","somethinglurks.weapon.ballista-right"},
};
static const char *tune_key(const char *id){
 if(id)for(unsigned i=0;i<sizeof tune_pairs/sizeof *tune_pairs;i++)
  if(ml_equal(id,tune_pairs[i][1]))return tune_pairs[i][0];
 return id;
}
