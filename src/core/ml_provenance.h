/* Pure comparison used by the read-only external-edit scanner.
 * The current effective value is never colorized merely for being external. */
#ifndef ML_PROVENANCE_H
#define ML_PROVENANCE_H
static int mlp_approx(double a,double b){
 double d=a-b;return d<.002&&d>-.002;
}
static int mlp_external(double actual,double current,double baseline,
                        int has_foreign_holder,int internal_override){
 if(internal_override||!mlp_approx(actual,current))return 0;
 return !mlp_approx(current,baseline)||has_foreign_holder;
}
#endif
