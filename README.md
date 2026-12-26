# ForeHead Gloop Firmware

Looper firmware for the Gloop, the Eurorack module by Cutlasses, and a way to make your own.

**In development. It has not run on a real Gloop yet, so there is nothing to install.** Unofficial: not made or supported by Cutlasses.

## The way of working

1. **Browser.** Sketch it as one HTML page with the Gloop's knobs, buttons and screen. Changing it takes minutes, and nothing needs installing.
2. **Plugin.** When it feels right, the same thing goes into a DAW, to play on real sound with a real controller.
3. **Module.** The code the plugin runs goes onto the Gloop.

The looper, the controls and the screen are written once in C++, in `core`, and the plugin and the module both use them.

## What is here

| | |
|---|---|
| `sketch/index.html` | The looper to play with. Download it and open it in a browser |
| `core/` | The same looper in C++: no libraries, and it asks for no memory while it runs |
| `tests/match/` | Plays both the same way and compares every sample and every dot |
| `plugin/` | A DAW plugin round `core`: AU, VST3 and an app of its own. The module's panel, and its screen again, bigger |
| module | Next |

## The looper

One recording, four heads, everything on one screen. Each column of the panel is one head: a knob, a light and a volume.

- **Turn** a silver knob to change its own head. **Click** any of them to step all four through Position, Size, Pitch and Direction.
- **Record** starts and stops, by hand or when a sound is loud enough. **Hold Clear** for a second to empty it.
- **The small button** goes to Jacks (what each CV input does: move something, play the head at a volt an octave, or trigger it), Outputs (A, B or both for each head), Colour, Space, and back.
- **Colour, then Space,** the small button's third and fourth pages. Colour changes the sound of each head on its own: saturation, a crusher or one of three filters. Space comes after it and is shared: six reverbs, three delays and a pitch shifter. One of each at a time, with its own amount for each head.
- Turning slowly on a short piece zooms the waveform in on it. It opens out again by itself.

It plays the loop and nothing else: no live sound passes through.

## Build the plugin

On a Mac, with Xcode's command line tools and cmake:

```bash
scripts/build-mac.sh
```

It checks everything, installs the AU and VST3, and runs auval. **In Logic,** make a software instrument track, choose AU MIDI-controlled
Effects, Rumination Lab, ForeHead Gloop, and pick what to record in the plugin window's Side Chain menu. That way it hears a controller as well.

Elsewhere: `cmake -S plugin -B build && cmake --build build`. Not tried yet on Linux or Windows.

A DAW has no control voltages, so each jack has a test signal to stand in for one. To play it from a controller:

| | |
|---|---|
| Silver knobs | CC 21 to 24, relative: 1 is a step clockwise, 127 a step back |
| Pressing them | CC 111 to 114 |
| White pots | CC 51 to 54 |
| Record, and the Rec jack | CC 81 |
| Clear | CC 82, held for a second |
| Jacks, Outs, FX | CC 83 |

## Check the C++ against the sketch

Needs node and a C++ compiler:

```bash
tests/match/run.sh
```

## Changing the effects

`core/Effects.h` puts together the blocks in `core/library`, which come from [open-starter](https://github.com/thegdyne/open-starter), and Tape Echo, Heat and Crush, grown from [Noise Engine](https://github.com/thegdyne/noise-engine). The browser runs the same file, compiled: after a change, `sketch/build-effects.sh` puts it in the page (needs Zig).

## Licence

[AGPL-3.0](LICENSE). The screen's letters come from [libDaisy](https://github.com/electro-smith/libDaisy), copyright (c) 2019 Electrosmith, MIT.

Made by Rumination Lab.
