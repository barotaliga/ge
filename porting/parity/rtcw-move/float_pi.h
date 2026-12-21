/* Included ahead of every file the oracle library compiles (build.sh, -include): the system's
 * math.h defines M_PI as a double, and the reference's shared header keeps that one instead of
 * its own float constant. The game modules as shipped saw the float constant (their math header
 * did not define M_PI), so the oracle takes math.h first and drops the double. */
#include <math.h>
#undef M_PI
