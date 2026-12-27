# What ForeHead does

This is what was agreed, and what everything in this folder has to do. It isn't a description of the code: every build plays ForeHead as a hand plays the module, measures it, and stops if anything differs from this page. A line here that nothing checks stops it too, and so does a check that isn't written here.

To change how something behaves, change it here first, then in the code. The build shows what changed on this page last.

## How far half a turn goes

On the module's own knobs, from a rest, on a loop of 10 seconds. Slow is half a turn in 3 seconds, ordinary in 1 and fast in half a second.

| Half a turn | Slow | Ordinary | Fast |
| --- | --- | --- | --- |
| Position | 0.1 s | 0.9 s | 3.5 s |
| Size | 0.08 s | 0.7 s | 2.9 s |
| Pitch | 3 semitones | 10 | 14 |
| Direction | 1 way | 1 | 1 |
| Output, side to side | 9% | 25% | 36% |
| Colour amount | 16% | 40% | 56% |
| Colour setting | 9% | 25% | 36% |
| Which Colour | 1 along | 4 | 6 |
| Space amount | 16% | 40% | 56% |
| Space setting | 9% | 25% | 36% |
| Which Space | 1 along | 4 | 6 |
| Which jack | 1 along | 3 | 3 |
| Jack job | 1 along | 4 | 6 |
| Jack head | 1 along | 4 | 6 |
| Jack amount | 14 | 37 | 53 |
| Record level | 5 dB | 15 dB | 22 dB |

Position and Size go by the length of the loop, so on a longer one they go further. Size is from a piece of 1.25 seconds, and goes further on a bigger piece.

## Every knob, on every page

- Turning one way never goes back on itself.
- Every setting gets to both ends within five turns, and stays there.
- Letting go changes nothing, and nor does taking hold again.
- A knob changes its own setting and nothing else.
- A whole slow turn always does something, unless it is at the end.
- A press never changes a value, even one that nudges the knob. On the Outputs page it is meant to.
- An uneven hand still moves Position and Size evenly.

Two settings bring another with them. Size moves where a piece starts, once it is up against the end of the loop. A jack's new job brings the amount that job starts at.

## The four steps

- Pressing any silver knob steps all four: Size, Position, Pitch, Direction, and round.
- A new loop starts on Size.
- Size to the right is always longer. At the end of the loop the piece grows from its front instead, up to the whole loop.
- Turning Size never makes the sound jump, unless the piece is cut shorter than where it is playing. Then it goes round.
- While Position turns, however slowly, the sound carries on.
- About half a second after Position stops, it plays from the new place, once.
- If what was playing comes to its end first, it goes round to the new place.
- Position does nothing to a head that is the whole loop.
- Turning Pitch never makes the sound jump.
- Direction to the left is backwards, and to the right is forwards.
- Turning Direction turns the head round where it is.

## Recording

- Recording is manual to begin with.
- In manual, Record starts straight away.
- With nothing recorded, pressing any silver knob changes between manual and threshold.
- In threshold, Record waits for a sound that loud, and the sound starts it.
- Record again, before a sound comes, stops it waiting.
- Record again ends the recording, and it loops.
- A recording stops by itself at 5 minutes, and loops.
- A quiet recording is turned up, at most 8 times.
- Head 1 starts as the whole loop, and heads 2 to 4 as a piece each.
- A new recording starts forwards, at pitch 0.
- A new recording leaves the outputs as they were.
- With a loop, Record turns looping off and the sound stops.
- Record again turns looping back on.
- Holding Clear for a second empties it. Half a second does nothing.
- Holding Clear while recording throws it away, and doesn't start another.
- Clear never starts a recording.
- No live sound passes through, ever.
- A white knob right down is silent.

## The pages

- The small button goes to Jacks, Outputs, Colour, Space, and back to playing.
- Record works on every page, and stays on it.
- Holding Clear on a page resets that page, and nothing else.
- Heads 1 and 4 start in both outputs, 2 in A only and 3 in B only.
- A press on Outputs goes round A only, B only, both.
- A head in A only gives exactly nothing in B.
- It starts with no effects.
- A press on Colour or Space goes round the amounts, which effect, and its setting.
- An amount starts at 3%, and below that is off.
- Outputs and jacks are kept when the power is off. Effects aren't.

## The jacks

- Each jack starts on its own head's Position, at 15.
- There is nothing to press on the Jacks page.
- One jack can work any head, or all four.
- A new job starts at its own amount: POS 15, SIZE and the settings 25, and the rest 50.
- A jack never changes what a knob was set to.
- With looping on, a trigger plays its head from the start, and it goes on looping.
- With looping off, a trigger plays its own head once.
- With a loop, a trigger into Rec plays every head from its start, and never records over it.
- With no loop, a trigger into Rec does what Record does.
- DIR turns a head round only while its jack is high.
- On V/OCT, one volt is one octave.

## What this can't tell

How it feels and sounds, the zoom and the rest of the picture on the screen, and what a real cable does. V/OCT is exact in the firmware, but nobody has tuned a real module's jacks to it. Those need a hand on the module.
