// Effects.h for the browser. build-effects.sh compiles it and puts it in index.html.
#define COMPARE_HEAT
#include "OldHeat.h"
#include "../Effects.h"
#define EXPORT(name) __attribute__ ((export_name (name)))
namespace
{
struct Both { forehead::Colour colour; forehead::Space space; };
float block[9][128]; // the four heads, then what goes into the space, left and right, and what comes out. Then how far each head is turned up
}
extern "C"
{
EXPORT ("make") Both* make (double rate)
{
    auto* e = new Both;
    e->colour.prepare (rate);
    e->space.prepare (rate);
    return e;
}
EXPORT ("old") void old (Both* e, int on) { e->colour.compare (on != 0); }
EXPORT ("buffer") float* buffer (int k) { return block[k]; }
EXPORT ("set") void set (Both* e, int which, int type, double amount) { which ? e->space.set (type, amount) : e->colour.set (type, amount); }
EXPORT ("colour") void colour (Both* e, int n)
{
    float* const heads[] = { block[0], block[1], block[2], block[3] };
    e->colour.process (heads, block[8], n);
}
EXPORT ("space") void space (Both* e, int n) { e->space.process (block[4], block[5], block[6], block[7], n); }
}
