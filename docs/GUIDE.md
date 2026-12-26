# Runr and ForeHead: how to play them, and how they work

**Runr** is a Gloop, the Eurorack looper by Cutlasses, as a plugin or an app. **ForeHead** is the firmware it opens with: it records you once, then four heads play different pieces of it at the same time.

![Runr with ForeHead in it](images/panel.jpg)

Everything the firmware does is on the left, laid out as it is on the module. The big screen is the small one again. Below it are things a computer needs and a module doesn’t.

- **The silver knobs** turn for ever. Drag up or right for more. Click one to press it.
- **The white pots** are volumes. Straight up is normal, and fully up is four times that.
- **Go slowly for fine movement.** A slow drag moves in milliseconds, a fast one covers the whole recording.

## Get a sound

1. **Put headphones on.** Through speakers, the microphone picks the loop up again.
2. Give it your voice. In the app, the microphone starts muted: go to **Options**, then **Audio/MIDI Settings**, and untick **Mute audio input**. In Logic, pick the input in the window’s **Side Chain** menu. In most other DAWs, put Runr on the track you speak into.
3. Press **Record**, say a few sentences, and press it again. The loop starts by itself, with head 1 playing all of it.

You won’t hear yourself live. ForeHead only plays what it has recorded.

## Pick out a piece

1. Click any silver knob once. The top line says **SIZE**.
2. Turn knob 1 to the left. The lit part of the waveform is what head 1 plays now, and it shrinks from the right.
3. Click three more times to come round to **POSITION**, and turn knob 1. The piece slides along the recording. What’s playing carries on until you stop turning, then the piece starts from its new place, once.

Position can’t do anything while a head plays the whole loop, because there is nowhere to slide to. Make it smaller first.

On a short piece, a slow turn zooms the picture in on it. It opens out again by itself about a second after you stop.

## Bring in the others

Turn up pot 2. Head 2 is already sitting on a piece of its own: when a recording ends, heads 2 to 4 each land on the start of a different sound in it, up to a second and a half long, or a quarter of a short recording. Turn up 3 and 4 the same way.

Each column is one head, and that never changes: its knob, its light, its pot, its jack. So there is no “selected” head. You turn the knob of the one you mean.

Clicking **any** knob moves all four to the next step:

| Step | What turning does |
| --- | --- |
| **Position** | Where the piece starts |
| **Size** | How long it is |
| **Pitch** | Semitones, 24 either way. Lower is slower, as on tape |
| **Direction** | Left plays it backwards, right forwards |

**Try it:** leave head 1 whole. Set head 2 to one word. Put head 3 on the same word at **-12**, and head 4 on a breath, backwards.

Size has a second half. At the whole loop it stops. Wait a moment and keep turning right, and it trims from the front instead, so the piece closes in on the end.

## The small button

**Setup** steps through four more pages and back to playing. The loop carries on, and Record and the pots always work.

1. **Jacks:** what each jack does to its own head.
2. **Outputs:** which output each head comes out of. Click for both, A only or B only, or turn for in between.
3. **Colour:** an effect on each head by itself.
4. **Space:** a reverb or delay they all share.

**Hold Clear** for a second on any of these and that page goes back to how it started. The recording is safe. Hold it while playing and the recording is wiped.

### Colour and Space

Both pages work the same way. Turn a knob for how much **that head** gets. Click, and turning any knob picks which effect. Click again, and it sets that effect’s one setting.

| Colour | Its setting |
| --- | --- |
| **Heat** | Drive: tape, then valves, then crunch |
| **Crush** | Rate, from 500 Hz to 44.1 kHz, always at 4 bits |
| **Low, High and Band Pass** | Resonance |

The filters have no mix. Turning one up closes it, and the page shows the frequency it has got to. So each head can sit at its own.

| Space | Its setting |
| --- | --- |
| **Room, Chamber, Hall, Plate, Shimmer, Deep Space** | Length |
| **Delay, Ping Pong, Tape Echo** | Time, 60 to 1,200 ms |
| **Slip** | Time, 20 to 400 ms. It adds a fifth above, which climbs as it repeats |

Up to 50%, Space is added on top. Past that the dry voice fades, and at 100% only the effect is left.

A head with Colour on it gets teeth along the top of its bar on the main screen. Space gives it teeth along the bottom.

## How it’s built

There is one recording and four places reading it. Nothing is copied: a “piece” is only a start and a length.

<img src="images/guide-signal-flow.svg" width="400" alt="Signal flow: input, recording, four heads each with its own place, colour, volume and output, then one shared space, then outputs A and B">

A jack can also move its head’s volume, and the setting of either effect. Those aren’t drawn.

### The recording

It’s mono and lasts up to five minutes. In the last 30 seconds the screen counts down. At the end it says **FULL, NOW LOOPING** and starts playing.

When you stop, it’s turned up to suit your voice, by up to eight times. It doesn’t go by the loudest moment, because one knock on the table would keep everything else quiet. It goes by the level you reach for a good half a second in all. Anything far above that is bent over gently.

### Starting by itself

While it’s empty, click any silver knob to switch between **Manual** and a **threshold**, then turn to set how loud. Now Record waits for a sound that loud, and keeps the hundredth of a second before it so the first letter isn’t lost.

### A head

Each head reads the recording from its start to its end and round again, with a short crossfade so the join doesn’t click. Pitch changes how fast it reads. Direction slows it to a stop and up again the other way, in 30 thousandths of a second.

Changing Size, Pitch, volume or an effect never restarts a head. Only Position does, once, after you stop turning.

## The jacks

On the module, each jack takes a control voltage: a signal used to turn a knob for you. A DAW has none, so Runr has **Test Signals** to stand in for the cables. Pick one, and the jack on the panel gets a plug in it.

On the **Jacks** page, turn a knob for how far that jack moves its head, either way. Click to choose what it moves:

| On screen | What the jack does |
| --- | --- |
| **POS, SIZE, PITCH, VOL** | Moves that |
| **V/OCT** | Plays the head like a keyboard: one volt up is one octave |
| **TRIG** | The head plays its piece once for each trigger, then waits |
| **C.AMT, S.AMT** | How much Colour or Space it has |
| **C.SET, S.SET** | The effect’s setting, for every head |

They all start on **POS** at **+15**. So as soon as you pick a test signal, that head starts to drift.

**Three to try.** Turn the head’s pot up first.

1. **Slow wave** on jack 2, left on POS. Head 2 wanders round its word.
2. **Triggers** on jack 3, set to **TRIG**. The word fires in time.
3. **Notes, a volt an octave** on jack 4, set to **V/OCT**, on a short piece of a vowel. It plays a tune.

## Play it from a controller

Runr listens for these, on any channel unless you pick one:

| Control | CC |
| --- | --- |
| Silver knobs | 21 to 24, relative |
| Pressing them | 111 to 114 |
| White pots | 51 to 54 |
| Record, Clear, Setup | 81, 82, 83 |

**Relative** means the knob sends which way it moved, not where it is: 1 is a step clockwise and 127 is a step back. Buttons should send 127 when pressed and 0 when let go. Clear needs the 0, or it can’t tell how long you held it.

## Put another firmware in

Click the firmware’s name, or drop a file on the window. A change of firmware loses the loop. Each project remembers which one it had.

**The original.** Choose **The original, from Cutlasses’ GitHub** and pick a version. Runr downloads it from them and runs it. You can also drop a `.bin` of your own on the window. It takes about five seconds to start, as it does on the module. Here **Setup** is its Menu button, and it does pass the live sound through, so keep the headphones on. It works harder than ForeHead does: the whole module is being imitated, down to its processor.

**Your own.** The repo has an example in one short file, and a script that turns it into something you can drop on the window. See [Make a firmware](../README.md#make-a-firmware).

## Reading the screen

| What you see | What it is |
| --- | --- |
| **Lit top line** | The step you’re on, the head you last touched, and its value |
| **Lit part of the waveform** | The piece that head is playing. The dotted line is where it has got to |
| **Four bars** | The four heads, along the whole recording |
| **A hollow bar** | That head’s pot is down |
| **Teeth on a bar** | On top, Colour. Underneath, Space |
| **A thin line above the bars** | You’re zoomed in, and this is the part you’re looking at |
| **WAIT 2, FOR TRIG** | Head 2 is on TRIG and nothing has triggered it |

## If you get lost

- **The screen is black, and it says it isn’t running:** nothing is asking for sound. In the app, choose an output in **Options**, **Audio/MIDI Settings**. In a DAW, select the track or press play.
- **It records silence:** in the app, untick **Mute audio input**. In Logic, check **Side Chain** isn’t None.
- **A head is silent:** check its pot, then its page in **Jacks**. On TRIG, it waits to be triggered.
- **Position does nothing:** the head is playing the whole loop. Make its Size smaller.
- **A head won’t stay put:** set its Test Signal to **Nothing**.
- **It’s a mess:** go to Colour and Space and hold **Clear** on each, then come back to playing and record again. A new recording puts every head back.

## Where it came from

The idea was a simple looper for the same module: everything you need while playing on one screen, so you can use it in front of people without looking for anything. It leaves out most of what the original can do.

The first sketches had a selected head and a knob to choose it, and it was never clear which one you were on. Giving each head a column settled that, and everything after had to fit: no pages needed while playing, and no button that does two things. Clear is the one hold, because it’s the one you’d regret.

Several things were tried and taken out: marking places while recording, a restart button, a fine mode, overdubbing. Position used to replay the front of the piece as you turned it. It was changed to wait, because the most useful thing a control can do is what you expected.

It was drawn and played in a browser first, then moved here. Next is the module itself.
