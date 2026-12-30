#include <assert.h>
#include <stdio.h>
#include "../ml_provenance.h"
int main(void){
 /* Vanilla 1200 -> 1600 in an editor: yellow marker, 1600 neutral baseline. */
 assert(mlp_external(1600,1600,1200,0,0));
 /* New baseline and effective are equal; neither red nor green is implied. */
 assert(mlp_approx(1600,1600));
 /* An unrelated mod can change the base itself; provenance identifies it. */
 assert(mlp_external(1600,1600,1600,1,0));
 /* A different edited donor does not modify a private unchanged clone. */
 assert(!mlp_external(1200,1600,1200,0,0));
 /* Mech Lab's own Compatriot magazine override must not be yellow. */
 assert(!mlp_external(2000,2000,1350,0,1));
 assert(!mlp_external(1200,1200,1200,0,0));
 assert(mlp_external(1600.0005,1600,1200,0,0));
 puts("Provenance classification passed: external edits, inherited values and known internal overrides.");
 return 0;
}
