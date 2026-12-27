# ForeHead: a looper firmware for Gloop

Beta. Unofficial: not made or supported by Cutlasses. No module to hand? It plays the same in [Runr](../../README.md#install), on a computer.

One recording, four heads, and everything you need while playing on one screen. **Each column is one head:** its silver knob, its light, its white volume knob and its jack.

## Putting it on

1. Download `forehead-gloop.bin` from the newest of the [releases](https://github.com/thegdyne/forehead-gloop-firmware/releases).
2. Flash it over USB, the same way as the Cutlasses firmware. [Their page](https://github.com/cutlasses/GloopResources) has the instructions, and the original files. The original goes back on the same way.

Your settings and calibration are left alone. ForeHead only writes to the last 4 KB of the storage chip, and the original, versions 1.3.0 and 1.4.0, was only seen to use the first 8 KB.

It is a beta that anyone may try, and nobody can promise it does no harm. Keep a copy of the original firmware, so you can go back.

## The one thing to know first

**Record doesn't overdub.** Once there is a loop, Record switches looping off and on. To record something new, hold **Clear** for a second first.

## First loop

1. Turn up white knob 1.
2. Press **Record**, make a sound, press **Record** again. It loops straight away. The longest is 5 minutes.
3. Head 1 plays the whole loop. Heads 2 to 4 are each waiting on a different piece of it, so turn up their white knobs to hear them.
4. The loop is turned up for you if it was quiet, by how loud it mostly is, so one bang doesn't spoil it.

**To start on a sound instead:** while it's empty, click any silver knob to go from MANUAL to a level in dB, and turn to set it. Record then waits for a sound that loud. Click again to go back.

## Playing

Turn a silver knob to change its own head. Click any of them to change what all four do:

| Click | Turn |
|---|---|
| **Size** | How long the piece is |
| **Position** | Where it starts. When you stop turning, it plays from there |
| **Pitch** | Two octaves either way, in semitones |
| **Direction** | Left for backwards, right for forwards |

Turn slowly for small steps and quickly for big ones. The waveform zooms in on short pieces by itself.

## The Menu button

Each press goes to the next page, then back to playing. The loop carries on, and Record and the volumes always work.

1. **Jacks.** Knob 1 picks the jack, knob 2 what it does, knob 3 which head or ALL, knob 4 how much.
2. **Outputs.** Each head to A, B or anywhere between. Click for both, A only, B only. It starts with 1 and 4 in both, 2 in A and 3 in B.
3. **Colour.** The first effect.
4. **Space.** The second effect.

**Hold Clear for a second** on any of these pages to reset that page only. The loop is safe.

## The effects

There are fifteen. You can have one Colour and one Space on at a time, and Colour always goes into Space.

- **Turn** a silver knob: how much its own head gets.
- **Click** once, then turn: choose the effect.
- **Click** again, then turn: its one setting. A third click takes you back to the amounts.

**Colour** works on each head separately, before its volume.

| Colour | What it is | Its setting |
|---|---|---|
| **Heat** | Saturation, from warm to crunchy | Drive |
| **Crush** | A 4-bit early sampler | Rate, 500 Hz to 44.1 kHz |
| **Low Pass** | Takes off the top | Resonance |
| **High Pass** | Takes off the bottom | Resonance |
| **Band Pass** | Closes in from both ends | Resonance |

With a filter on, a head's amount is how far its filter closes, so each head can sit at its own frequency.

**Space** is shared by all four heads, and each one has its own amount.

| Space | What it is | Its setting |
|---|---|---|
| **Room, Chamber, Hall** | Reverbs, from small to large | Length |
| **Plate** | A reverb after a studio metal plate | Length |
| **Shimmer** | A reverb with an octave in its tail | Length |
| **Deep Space** | The biggest, and the heaviest on the processor | Length |
| **Delay, Ping Pong** | Repeats, straight or side to side | Time, 60 ms to 1.2 s |
| **Tape Echo** | Repeats that wear away | Time, 60 ms to 1.2 s |
| **Slip** | Repeats, with a copy a fifth higher | Time, 20 to 400 ms |

Up to 50% the effect is added to the sound. From there the dry sound fades, and at 100% it is only the effect.

## What a jack can do

| On the screen | It moves |
|---|---|
| POS, SIZE, PITCH, VOL, PAN | That head's own controls |
| V/OCT | Pitch, a volt to the octave |
| DIR | The other direction while the jack is high |
| TRIG | Plays the head from its start |
| C.AMT, S.AMT | How much Colour or Space that head gets |
| C.SET, S.SET | The effect's setting, for all heads |

Whatever a jack is moving, you see moving on its page.

**To play heads from triggers:** set a jack to TRIG, then press Record so the screen says LOOP OFF. Each trigger plays its head once.

**The Rec jack** starts and stops the first recording. After that, a trigger plays every head from its start.

## What it remembers

The Jacks and Outputs pages, with the power off. Not the recording, and effects always start off.

## Known limits

- **V/OCT isn't calibrated yet,** so don't trust the tuning.
- **No overdub.**
- **The processor is nearly full** with Heat and Deep Space on all four heads: 86 to 90% on a real Gloop. It can go over for a moment as you turn everything up. To see the load, hold Menu while switching on. Over 100 is a gap in the sound.
- It has only been played on one real Gloop so far.

## The code

This folder is the looper, [`gloop`](../../gloop) is the part that knows the module, and `scripts/gloop.sh forehead` makes the `.bin` and checks it. [Make your own firmware](../../docs/MAKE-YOUR-OWN.md) goes through how.
