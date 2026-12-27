# Gloop Firmware Runr, and ForeHead

A Gloop, the Eurorack looper by Cutlasses, on your computer: in a DAW or as an app of its own. It comes with a looper firmware of ours,
runs the original's, and runs any you make.

![Runr with ForeHead in it](docs/images/panel.jpg)

- **Runr** is the panel, the screen and the sound. What they do is up to the firmware in it.
- **ForeHead** is the firmware it opens with: one recording, four heads, everything on one screen. It runs on a real Gloop too.

For macOS (AU, VST3 and an app) and Linux (VST3 and an app). Free and open source. **This is a beta.** Unofficial: not made or supported by Cutlasses.

| I want to | Go to |
|---|---|
| Play it on a computer | [Install](#install), then the [guide](docs/GUIDE.md) |
| Put ForeHead on my Gloop | [ForeHead's page](firmware/forehead/README.md) |
| Make a firmware of my own | [Make your own](docs/MAKE-YOUR-OWN.md) |

## Install

### macOS 11 or newer, Apple Silicon or Intel

Paste this into Terminal, then quit and reopen your DAW:

```bash
curl -fsSL https://raw.githubusercontent.com/thegdyne/forehead-gloop-firmware/main/scripts/install-mac.sh | bash
```

It installs the AU, the VST3 and the app, **Gloop Firmware RUNR** in Applications. They aren't signed by Apple. If you download the zip with a
browser instead, macOS will block them until you clear that.

### Linux (x86_64, glibc 2.38 or newer: Ubuntu 24.04, Mint 22, Fedora 40)

From the newest of the [releases](https://github.com/thegdyne/forehead-gloop-firmware/releases):

- **Ubuntu and Mint:** install the `.deb`, which has the app and the VST3: `sudo apt install ./gloop-firmware-runr_0.1.0_amd64.deb`.
- **Other systems, for Bitwig and the like:** unpack the VST3 into `~/.vst3`:
  `mkdir -p ~/.vst3 && tar -xzf gloop-firmware-runr-0.1.0-vst3-linux.tar.gz -C ~/.vst3`

### Windows

Not yet.

## Set it up

**Use headphones with a microphone and the original firmware,** which passes the live sound through. ForeHead only plays what it has recorded.

- **The app:** the microphone starts muted. Options, Audio/MIDI Settings, untick Mute audio input. Tick your controller there too.
- **Logic:** make a software instrument track. In its Instrument slot choose AU MIDI-controlled Effects, Rumination Lab, Gloop Firmware RUNR. Pick
  what to record in Side Chain, at the top right of its window. That way it hears a controller as well.
- **Bitwig, Ableton and most others:** put the VST3 on the audio track you want to record, as an effect.

Press Record, make a sound, press Record again.

## Run the original

Click the firmware's name in Runr's window and choose **The original, from Cutlasses' GitHub**. It lists the versions they publish, fetches the one you
pick and runs it. Or drop a `.bin` you have already on the window. It takes a few seconds to start, as it does on the module.

Runr imitates the Gloop's processor and board (`runr/board`) and runs the very file you would flash. None of Cutlasses' files are in this repo. Their
hardware test, `GloopTest.bin`, runs too, and is what the pots, jacks and buttons were checked against. Not imitated: the expansion socket.

## Make a firmware

```bash
cp -r firmware/example firmware/mine
scripts/make-firmware.sh mine
scripts/gloop.sh mine
```

The second line makes a file to drop on Runr. The third makes a `.bin` for a real Gloop, and checks it first. [Make your own](docs/MAKE-YOUR-OWN.md) goes through it.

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
| `gloop/` | Joins a firmware to the real module, and the check that the chip can keep up |

## ForeHead

One recording, four heads, everything on one screen. Each column of the panel is one head: a knob, a light and a volume.

- **Turn** a silver knob to change its own head. **Click** any of them to step all four through Size, Position, Pitch and Direction.
- **Record** starts and stops the recording, by hand or when a sound is loud enough. After that it turns looping off and on. **Hold Clear** for a second to empty it.
- **The small button** goes to Jacks, Outputs, Colour, Space, and back.
- **Fifteen effects.** Colour is saturation, a crusher or one of three filters. Space is one of six reverbs, three delays and a pitch shifter. One of each at a time, with its own amount for each head.
- **Any jack can move any head,** or all of them: twelve jobs, among them a volt an octave and triggers.

It plays the loop and nothing else: no live sound passes through. [ForeHead's page](firmware/forehead/README.md) has all of it, and how to put it on a Gloop.

## Build Runr

- **Mac,** with Xcode's command line tools and cmake: `scripts/build-mac.sh`. It makes the firmware files, checks everything, installs the AU and VST3, and runs auval.
- **Linux,** with podman or docker: `scripts/package-linux.sh`. The `.deb` and the VST3 go in `build/release`.

A DAW has no control voltages, so each jack has a test signal to stand in for one. To play it from a controller:

| | |
|---|---|
| Encoders | CC 21 to 24, relative: 1 is a step clockwise, 127 a step back |
| Pressing them | CC 111 to 114 |
| Pots | CC 51 to 54 |
| Record, and the Rec jack | CC 81 |
| Clear | CC 82 |
| Setup, the small button | CC 83 |

## Check a firmware

```bash
scripts/check-behaviour.sh forehead
scripts/check-sketch.sh forehead
```

The first plays it as a hand would, and holds it to what [`BEHAVIOUR.md`](firmware/forehead/BEHAVIOUR.md) says. The second compares it with its sketch, sample by sample. Every build runs both. They need a C++ compiler, and fetch the rest. Changing something? [`CLAUDE.md`](CLAUDE.md) is the way of working, for people too.

## Changing the effects

`firmware/forehead/Effects.h` puts together the blocks in `library`, which come from [open-starter](https://github.com/thegdyne/open-starter), and Tape Echo, Heat and Crush, grown from [Noise Engine](https://github.com/thegdyne/noise-engine). The browser runs the same file, compiled: after a change, `firmware/forehead/sketch/build-effects.sh` puts it in the page (needs Zig).

## Release

Set `VERSION`, the same version in `scripts/install-mac.sh`, and `CHANGELOG.md`, commit and push. On the Mac, `LINUX=<user>@<workstation> scripts/release.sh`
builds and checks everything and makes a draft on GitHub, with the `.bin` left in Downloads to try. `scripts/release.sh --publish` puts that draft out, as a beta.

## Licence and credits

[AGPL-3.0](LICENSE). Made by Rumination Lab.

- [libDaisy](https://github.com/electro-smith/libDaisy), copyright (c) 2019 Electrosmith, MIT: the screen's letters, and what a `.bin` uses to work the module.
- STMicroelectronics' drivers, Arm's CMSIS and the newlib C library are in a `.bin` too. [`gloop/NOTICES.txt`](gloop/NOTICES.txt) has their terms.
- [JUCE](https://juce.com), AGPL-3.0: the plugin and the app.
- [Barlow](https://github.com/jpt/barlow), SIL Open Font License: the panel's lettering.

The Gloop is made by [Cutlasses](https://www.cutlasses.co.uk). Nothing of theirs is in this repo.
