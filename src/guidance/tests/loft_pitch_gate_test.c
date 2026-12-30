#include <assert.h>
#define MIN_INITIAL (-0.75f)
#define MIN_ACTIVE (-0.85f)
static int initial(float dot,float horiz,float fz){return dot>=.98f&&horiz>=.15f&&fz>=MIN_INITIAL&&fz<=.65f;}
static int active(float dot,float horiz,float fz){return dot>=.98f&&horiz>=.15f&&fz>=MIN_ACTIVE&&fz<=.72f;}
int main(void){
 assert(initial(.99986f,.83562f,-.54931f)); /* high-ledge skip from user's log */
 assert(initial(.99989f,.86546f,-.50097f));
 assert(initial(.99971f,.83444f,-.55110f));
 assert(!initial(.99f,.5f,-.80f));
 assert(active(.999f,.60f,-.78f));
 assert(!active(.99f,.40f,-.90f));
 assert(!initial(.96f,.85f,-.50f));
 assert(!initial(.999f,.10f,-.50f));
 return 0;
}
