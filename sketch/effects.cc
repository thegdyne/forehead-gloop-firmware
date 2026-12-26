// core/Effects.h for the browser. build-effects.sh compiles it and puts it in index.html.
#include "../core/Effects.h"
#define EXPORT(name) __attribute__ ((export_name (name)))
namespace { float block[4][128]; }
extern "C"
{
EXPORT ("make") forehead::Effects* make (double rate) { auto* e = new forehead::Effects; e->prepare (rate); return e; }
EXPORT ("buffer") float* buffer (int k) { return block[k]; }
EXPORT ("set") void set (forehead::Effects* e, int type, double length) { e->set (type, length); }
EXPORT ("run") void run (forehead::Effects* e, int n) { e->process (block[0], block[1], block[2], block[3], n); }
}
