# For anyone, or any AI, changing code here

**What a firmware does is agreed in its `BEHAVIOUR.md`** ([ForeHead's](firmware/forehead/BEHAVIOUR.md)). Read it before touching a knob, a button, a page, a jack or the timing of anything.

1. **Don't change what is on that page unless you were asked to.** Moving, tidying or speeding up code must leave every line and number as it is.
2. **To change a behaviour:** get a yes from whoever owns the firmware, change the page, then the code, then `behaviour/check.cpp` beside it if it is something new. In that order.
3. **Something new isn't finished until it is on the page and checked.** The build stops if it is on one and not the other.
4. **Never loosen a check, or change a number on the page, to make a build pass.** If they disagree, the code is wrong until somebody says otherwise.
5. **Think in hands, not mice.** The module's knobs turn freely, about 24 counts a turn, and a hand lets go and takes hold again. What feels right with a mouse is no guide.
6. Run `scripts/check-behaviour.sh <firmware>` after every change. It takes seconds. `scripts/gloop.sh <firmware>` runs it first, and makes no `.bin` without it.

Say what was measured, and what still needs a hand on a real module.
