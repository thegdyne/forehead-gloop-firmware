# Make your own Gloop firmware

ForeHead was made in three steps, and the same three work for anything else: draw it in a browser, play it on a computer, then put it on the module. Each step finds different faults, and each is quicker than the one after it.

This is how we did it, shared in case it helps. It isn't a supported product, and you can use as much or as little of it as you like. The Gloop is built on Electrosmith's Daisy Seed, so [Daisy's own guides and tools](https://docs.daisy.audio/tutorials/cpp-dev-env/) work for it too.

You need a Mac or Linux with git and a C++ compiler. On a Mac, `xcode-select --install` gets both. Then:

```bash
git clone https://github.com/thegdyne/forehead-gloop-firmware
cd forehead-gloop-firmware
```

## 1. Draw it in a browser

This is where you decide what it does. Make one web page with the four silver knobs, the four white ones, the buttons and a 128 x 64 screen, and play it. A change takes minutes, so it costs nothing to be wrong.

[ForeHead's sketch](../firmware/forehead/sketch/index.html) is one to look at: download it and open it in a browser. It is a single file. We wrote ours with Claude, by describing it, playing it and saying what was wrong with it.

You can skip this step. Nothing after it needs a sketch.

## 2. Play it on a computer

Copy the example, which is four tones in one short file, and make it:

```bash
cp -r firmware/example firmware/mine
scripts/make-firmware.sh mine
```

That takes seconds. Drop `build/firmware/mine.runr` on the window of [Runr](../README.md#install), and it is running, in your DAW or in the app. Change `firmware/mine/TheFirmware.h`, make it again, drop it again. Runr itself never has to be built.

[`runr/Firmware.h`](../runr/Firmware.h) lists everything a firmware has to do: sound in and out, what each knob and button does, the screen and the lights. Nothing else needs touching.

A `.runr` file is code that runs on your computer, like a plugin, and only on the kind of computer it was made on. Only open ones from people you trust.

## 3. Put it on the module

```bash
scripts/gloop.sh mine
```

The same folder becomes a `.bin` for the Gloop. The first time, it fetches the compiler and [libDaisy](https://github.com/electro-smith/libDaisy), so that takes longer. Then it does four things:

1. **Plays it as a hand would,** and stops if it doesn't do what its `BEHAVIOUR.md` says. More on that below.
2. **Compares it with its sketch,** if it has one and a `match` folder like ForeHead's.
3. **Makes the `.bin`,** and stops if it doesn't fit.
4. **Plays it on an imitation of the board,** and works out how much of the processor each sound needs.

If all of that passes, `mine-gloop.bin` is in your Downloads folder, with a `.txt` of what was found. If anything fails there is no file to flash, and it says why.

You can drop that `.bin` on Runr as well, to hear the very file before it goes anywhere near the module. Then flash it over USB, the same way as the Cutlasses firmware: [their page](https://github.com/cutlasses/GloopResources) has the instructions. The tool for it is Daisy's, the [web programmer](https://flash.daisy.audio).

## Say what it does, and have it held to that

A firmware grows, and something that worked quietly stops working. Ours did: a knob that was fine with a mouse went wrong on the real module, and every test passed, because no test knew what the knob was meant to do.

So each firmware has a page, `BEHAVIOUR.md`, in plain words: how far half a turn of each knob goes, what happens at the ends, what each button does. Beside it, `behaviour/check.cpp` plays the firmware and measures it. The build stops if they disagree, if a line on the page isn't checked, or if something is checked that isn't on the page. It measures from outside, so it doesn't matter how the code is written.

- **Start with the page.** Write what yours should do before you write the code.
- **The example has one of each,** short enough to read in a minute: [the page](../firmware/example/BEHAVIOUR.md) and [the check](../firmware/example/behaviour/check.cpp). ForeHead's is [the full thing](../firmware/forehead/BEHAVIOUR.md).
- **Run it as often as you like:** `scripts/check-behaviour.sh mine`. It takes seconds.
- **Coding with an AI?** [`CLAUDE.md`](../CLAUDE.md) tells it to work this way.

You can delete both files and carry on without them. The build only says that nobody has checked it.

## What the module is stricter about

- **Room.** 128 KB for the whole program, and the part that runs the module takes some of that.
- **Memory.** Ask for it once, in `floatsNeeded`. No `new`, no `std::vector` and no locks after that.
- **Time.** Over 100% of the processor and the sound breaks up. The check stops at 85%, because it is an estimate and usually reads low: a real Gloop has shown up to 25 more than it said for one sound. To see the real figure, hold Menu while switching the module on.
- **Your own test sounds.** Without a `Load.h`, the check only records and loops. If yours has effects or heavy settings, copy [ForeHead's](../firmware/forehead/Load.h) and list them, or the check won't have tried them.
- **The storage chip.** What `save` gives goes in the last 4 KB. Leave the first 8 KB alone: that is where the original keeps its own settings.

Listen on the real module before you give it to anyone. The check can't hear.

## If you share it

The code here is [AGPL-3.0](../LICENSE), so a firmware made from it needs its own source shared on the same terms. Send [`gloop/NOTICES.txt`](../gloop/NOTICES.txt) with the `.bin`, and say it is unofficial: Cutlasses don't make or support any of this.
