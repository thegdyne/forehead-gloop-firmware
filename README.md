# Gloop Firmware Runr, and ForeHead

A way to make your own firmware for the Gloop, the Eurorack looper by Cutlasses, and one made with it.

- **Runr** is a Gloop in your DAW: the knobs, lights, screen and sound, and nothing about what they do. Drop a firmware file on it and it runs, the original included.
- **ForeHead** is the firmware it comes with: one recording, four heads, everything on one screen.

**In development. Nothing here has run on a real Gloop yet, so there is nothing to install on one.** Unofficial: not made or supported by Cutlasses.

## Run the original

Click the firmware's name in Runr's window and choose **The original, from Cutlasses' GitHub**. It lists the versions they publish, fetches the one you
pick and runs it. Or drop a `.bin` you have already on the window. It takes a few seconds to start, as it does on the module.

Runr imitates the Gloop's processor and board (`runr/board`) and runs the very file you would flash. None of Cutlasses' files are in this repo. Their
hardware test, `GloopTest.bin`, runs too, and is what the pots, jacks and buttons were checked against. Not imitated: the expansion socket.

## Make a firmware

```bash
cp -r firmware/example firmware/mine
scripts/make-firmware.sh mine
```

Change `firmware/mine/TheFirmware.h`, make it again, and drop `build/firmware/mine.runr` on Runr. Making takes seconds and needs only a C++ compiler:
Runr itself never has to be built again. The example is four tones, in one short file.

[`runr/Firmware.h`](runr/Firmware.h) is the whole of what a firmware must do: sound in and out, what each knob and button does, the 128 x 64 screen, the lights.

A `.runr` file is code that runs on your computer, like a plugin. Only open ones from people you trust. It runs on the kind of computer it was made on.

ForeHead was sketched in the browser first, where a change takes minutes. That works well, and nothing here depends on it.

## What is here

| | |
|---|---|
| `runr/` | What a firmware is, letters and shapes for the screen, and the feel of a real knob |
| `runr/board/` | An imitation of the Gloop, to run a `.bin` |
| `firmware/example/` | The smallest one. Copy it |
| `firmware/forehead/` | ForeHead in C++. No libraries, and it asks for no memory while it runs |
| `firmware/forehead/sketch/index.html` | ForeHead to play with. Download it and open it in a browser |
| `firmware/forehead/match/` | Plays both the same way and compares every sample and every dot |
| `plugin/` | Runr: AU, VST3 and an app of its own |
| module | Next: the same folder made into a `.bin` for the Gloop |

## ForeHead

One recording, four heads, everything on one screen. Each column of the panel is one head: a knob, a light and a volume.

- **Turn** a silver knob to change its own head. **Click** any of them to step all four through Position, Size, Pitch and Direction.
- **Record** starts and stops, by hand or when a sound is loud enough. **Hold Clear** for a second to empty it.
- **The small button** goes to Jacks (what each CV input does: move something, play the head at a volt an octave, or trigger it), Outputs (A, B or both for each head), Colour, Space, and back.
- **Colour, then Space,** the small button's third and fourth pages. Colour changes the sound of each head on its own: saturation, a crusher or one of three filters. Space comes after it and is shared: six reverbs, three delays and a pitch shifter. One of each at a time, with its own amount for each head.
- Turning slowly on a short piece zooms the waveform in on it. It opens out again by itself.

It plays the loop and nothing else: no live sound passes through.

## Build Runr

On a Mac, with Xcode's command line tools and cmake:

```bash
scripts/build-mac.sh
```

It makes the firmware files, checks everything, installs the AU and VST3, and runs auval. **In Logic,** make a software instrument track, choose AU MIDI-controlled
Effects, Rumination Lab, Gloop Firmware RUNR, and pick what to record in the plugin window's Side Chain menu. That way it hears a controller as well.

Elsewhere: `cmake -S plugin -B build && cmake --build build`. Not tried yet on Linux or Windows.

A DAW has no control voltages, so each jack has a test signal to stand in for one. To play it from a controller:

| | |
|---|---|
| Encoders | CC 21 to 24, relative: 1 is a step clockwise, 127 a step back |
| Pressing them | CC 111 to 114 |
| Pots | CC 51 to 54 |
| Record, and the Rec jack | CC 81 |
| Clear | CC 82 |
| Setup, the small button | CC 83 |

## Check ForeHead against its sketch

Needs node and a C++ compiler:

```bash
firmware/forehead/match/run.sh
```

## Changing the effects

`firmware/forehead/Effects.h` puts together the blocks in `library`, which come from [open-starter](https://github.com/thegdyne/open-starter), and Tape Echo, Heat and Crush, grown from [Noise Engine](https://github.com/thegdyne/noise-engine). The browser runs the same file, compiled: after a change, `firmware/forehead/sketch/build-effects.sh` puts it in the page (needs Zig).

## Licence

[AGPL-3.0](LICENSE). The screen's letters come from [libDaisy](https://github.com/electro-smith/libDaisy), copyright (c) 2019 Electrosmith, MIT.

Made by Rumination Lab.
