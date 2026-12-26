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
| plugin | Next |
| module | After that |

## The looper

One recording, four heads, everything on one screen. Each column of the panel is one head: a knob, a light and a volume.

- **Turn** a silver knob to change its own head. **Click** any of them to step all four through Position, Size and Pitch.
- **Record** starts and stops, by hand or when a sound is loud enough. **Hold Clear** for a second to empty it.
- **The small button** goes to Jacks (what each CV input moves), Outputs (A, B or both for each head), and back.
- Turning slowly on a short piece zooms the waveform in on it. It opens out again by itself.

It plays the loop and nothing else: no live sound passes through.

## Check the C++ against the sketch

Needs node and a C++ compiler:

```bash
tests/match/run.sh
```

## Licence

[AGPL-3.0](LICENSE). The screen's letters come from [libDaisy](https://github.com/electro-smith/libDaisy), copyright (c) 2019 Electrosmith, MIT.

Made by Rumination Lab.
