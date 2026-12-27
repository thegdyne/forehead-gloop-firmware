# Runr and ForeHead: how to play them, and how they work

**Runr** is a Gloop as a plugin or an app. The Gloop is a looper by Cutlasses, made as a module: one unit of a Eurorack modular synth. **ForeHead** is the firmware (the software inside it) that Runr opens with. It records you once, then four heads, each a separate playback point, play different pieces of that recording at the same time.

![Runr with ForeHead in it](images/panel.jpg)

Everything the firmware does is on the left, laid out as it is on the module. The big screen is the small one again. Below it are things a computer needs and a module doesn’t.

- **The silver knobs** turn for ever. Drag up or right for more, down or left for less. Click one to press it.
- **The white pots** are volumes. Fully down is silent, straight up is normal, and fully up is four times that. A drag catches for a moment at straight up.
- **Speed matters** when you move or resize a piece. A slow drag moves in milliseconds, a fast one covers ground quickly.

## Get a sound

1. Give it your voice. In the app, the microphone starts muted: go to **Options**, then **Audio/MIDI Settings**, and untick **Mute audio input**. A DAW is a music recording program. In Logic, load Runr from **AU MIDI-controlled Effects** in a software instrument’s slot, and pick the input in the window’s **Side Chain** menu. In most other DAWs, put Runr on the track you speak into, with input monitoring on.
2. Press **Record**, say a few sentences, and press it again. The loop starts by itself, with head 1 playing all of it.

You won’t hear yourself live. ForeHead only plays what it has recorded. Once there is a loop, **Record** turns looping off and on. To record something else, first hold **Hold to Clear** for a second.

## Pick out a piece

1. The top line says **SIZE 1**. If it doesn’t, click knob 1 until it does.
2. Turn knob 1 to the left. Part of the waveform (the picture of the sound) lights up. That is what head 1 plays now, and it shrinks from the right.
3. Click once for **POSITION**, and turn knob 1. The piece slides along the recording. The head finishes what it is playing while you turn. When you stop, it starts from the new place.

Position can’t do anything while a head plays the whole loop, because there is nowhere to slide to. The top line says **H1 IS THE WHOLE LOOP**. Make it smaller first.

On a short piece, turning zooms the picture in on it, unless you spin **Position** fast. It opens out again by itself about a second after you stop.

## Bring in the others

Turn up pot 2. Head 2 is already on a piece of its own. When a recording ends, heads 2 to 4 each get a piece a second and a half long, or a quarter of the recording if that is shorter. Each starts where a sound starts, if ForeHead can find enough of them. Turn up 3 and 4 the same way. Head 2 comes out of the left side only and head 3 the right only; **Outputs**, below, changes that.

Each column is one head, and that never changes: its knob, its light, its pot, its jack. So there is no “selected” head. You turn the knob of the one you mean.

Clicking **any** knob moves all four to the next step:

| Step | What turning does |
| --- | --- |
| **Size** | How long the piece is |
| **Position** | Where it starts |
| **Pitch** | Up to 24 semitones (piano keys) either way |
| **Direction** | Left plays it backwards, right forwards |

Pitch changes how fast a head reads, so lower is also slower.

**Try it:** make head 1 whole again (**Position** fully left, then **Size** fully right). Set head 2 to one word. Put head 3 on the same word with **Pitch** at **-12**, an octave down, and head 4 on a breath, backwards.

**Size** to the right is always longer. If the piece reaches the end of the recording, keep turning and it grows from its front instead, until it is the whole loop. That moves its start, so turning back left shortens it from there.

## The Setup button

**Setup** steps through four more pages and back to playing. The loop carries on, and **Record** and the pots always work. On the module it is the Menu button.

1. **Jacks:** what each jack (a socket for a cable) does, and to which head.
2. **Outputs:** which output each head comes out of. A and B are the two outputs, left and right here. Click for both, A only or B only, or turn for in between.
3. **Colour:** an effect on each head by itself.
4. **Space:** a reverb or delay they all share.

Hold **Hold to Clear** for a second on any of these and that page goes back to how it started. The recording is safe. Hold it while playing and the recording is wiped.

### Colour and Space

Both pages work the same way. Turn a knob for how much **that head** gets. Click, and turning any knob picks which effect. Click again, and turning sets that effect’s one setting. A third click goes back to the amounts. The effect and its setting are the same for all four heads.

| Colour | Its setting |
| --- | --- |
| **Heat** | Drive (distortion), from warm to crunchy |
| **Crush** | Sample rate, 500 Hz to 44.1 kHz, at 4 bits |
| **Low, High and Band Pass** | Resonance (a boost at the edge) |

Crush takes few measurements of the sound each second and stores each one coarsely. A filter removes part of the range: low pass removes highs, high pass lows, band pass both. A head’s amount is how far its filter closes, and the page shows the frequency it has got to. So each head can sit at its own.

| Space | Its setting |
| --- | --- |
| **Room, Chamber, Hall, Plate, Shimmer, Deep Space** | Length |
| **Delay, Ping Pong, Tape Echo** | Time, 60 to 1,200 ms |
| **Slip** | Time, 20 to 400 ms |

The first six are reverbs, the ringing of a room. The delays are separate repeats. **Slip** repeats too, and adds a copy a fifth (seven semitones) higher.

Up to 50%, Space is added on top. Past that the dry voice (without the effect) fades, and at 100% only the effect is left.

A head with Colour on it gets teeth along the top of its bar on the main screen. Space gives it teeth along the bottom.

## How it’s built

There is one recording and four places reading it. Nothing is copied: a “piece” is only a start and a length.

<img src="images/guide-signal-flow.svg" width="400" alt="Signal flow: input, recording, four heads each with its own place, colour, volume and output, then one shared space, then outputs A and B">

A jack can also move a head’s volume, its place between the outputs, its Space amount, and the setting of either effect. Those aren’t drawn.

### The recording

It’s mono and lasts up to five minutes. In the last 30 seconds the screen counts down. At the end it says **FULL, NOW LOOPING** and starts playing.

When you stop, ForeHead sets the playing level from how loud you were, so a quiet voice comes out louder: at most four times what went in, with the pot straight up. It doesn’t go by the loudest moment, because one knock on the table would keep everything else quiet. It goes by the level you reach for about 0.6 seconds in all (less in a short recording). Peaks far above that are squashed smoothly.

### Starting by itself

While it’s empty, on the playing page, click any silver knob to switch between **MANUAL** and a threshold (a loudness, shown in dB). Turn to set it. Now **Record** waits for a sound that loud, and keeps the hundredth of a second before it so the first letter isn’t lost. Press **Record** again to stop waiting.

### Looping off

Press **Record** when there is a loop and the sound stops. The top line says **LOOP OFF** and **REC TO LOOP**. Now nothing plays until a trigger (a short pulse) arrives at a jack, and each one plays its piece once. Press **Record** again and they all loop.

### A head

Each head reads its piece from start to end and round again. At the join it fades one end out as the other fades in, so it doesn’t click. Changing **Direction** slows the head to a stop and up again the other way, in 60 thousandths of a second.

Changing pitch, volume or an effect doesn’t restart a head. Turning **Position** does, after you stop. If **Size** cuts away the spot being read, the head jumps back into the piece.

## The jacks

On the module, each jack takes a control voltage: an electrical signal that does the job of a hand on a knob. A DAW has none, so Runr has **Test Signals** to stand in for the cables. Pick one, and the jack on the panel gets a plug in it.

The **Jacks** page lists all four. Each knob has one job, and there is nothing to click:

- **Knob 1:** which jack you are setting.
- **Knob 2:** what it does.
- **Knob 3:** which head it does it to, or **ALL**.
- **Knob 4:** how far, either way.

| On screen | What the jack does |
| --- | --- |
| **POS, SIZE, PITCH, VOL, PAN** | Moves that. Pan is the place between outputs A and B |
| **V/OCT** | Plays the head like a keyboard: one volt up is one octave |
| **DIR** | Turns the head the other way for as long as the jack is high |
| **TRIG** | Plays the piece from its start, once per trigger |
| **C.AMT, S.AMT** | How much Colour or Space it has |
| **C.SET, S.SET** | The effect’s setting, for every head |

Each jack starts on its own head, on **POS** at **+15**. So as soon as you pick a test signal, that head’s piece starts to move, unless it is the whole loop. **Chaos** is a signal that wanders unpredictably.

Whatever a jack is moving, you see moving on the page it belongs to.

The **REC** jack does what **Record** does until there is a loop. After that, a trigger there plays every head from its start.

**Three to try.** Turn the head’s pot up first.

1. **Slow wave** on jack 2, left on **POS**. Head 2’s piece drifts back and forth around where you put it.
2. **Triggers** on jack 3, set to **TRIG**. Then press **Record** for **LOOP OFF**. Head 3’s piece fires at a steady beat, by itself.
3. **Notes, a volt an octave** on jack 4, set to **V/OCT**, on a short piece of a vowel. It plays a tune.

## Play it from a controller

A controller is a box of real knobs that talks to the computer in MIDI messages. Each control has a number, its CC. Runr listens for these, on any channel unless you pick one:

| Control | CC |
| --- | --- |
| Silver knobs | 21 to 24, relative |
| Pressing them | 111 to 114 |
| White pots | 51 to 54 |
| **Record**, **Hold to Clear**, **Setup** | 81, 82, 83 |

**Relative** means the knob sends which way it moved, not where it is: 1 is a step clockwise and 127 is a step back. Buttons should send 127 when pressed and 0 when let go. **Hold to Clear** needs the 0, or it can’t tell when you let go.

## Put another firmware in

Click the firmware’s name, or drop a file on the window. A change of firmware loses the loop. To come back, click the name and choose **ForeHead, which comes with Runr**.

A saved DAW project keeps the firmware, pots, test signals, and the **Outputs** and **Jacks** pages. It doesn’t keep the recording, the pieces, **Colour** or **Space**.

**The original.** Choose **The original, from Cutlasses’ GitHub** and pick a version. Runr downloads it from them and runs it. You can also drop a `.bin` of your own on the window. It takes about five seconds to start, as it does on the module. Here **Setup** is its Menu button, and it does pass the live sound through, so wear headphones, or the microphone will feed back. It needs more of your computer than ForeHead does, because the whole module is imitated, down to its processor.

**Your own.** The repo has an example in one short file, and a script that turns it into something you can drop on the window. See [Make your own](MAKE-YOUR-OWN.md).

## Reading the screen

| What you see | What it is |
| --- | --- |
| **Lit top line** | The step you’re on, the head you last touched, and its value |
| **Lit part of the waveform** | The piece that head is playing. The dotted line is where it has got to |
| **Four bars** | Heads 1 to 4, top to bottom, along the whole recording |
| **A hollow bar** | That head’s pot is down |
| **Teeth on a bar** | On top, Colour. Underneath, Space |
| **A thin line above the bars** | You’re zoomed in, and this is the part you’re looking at |
| **LOOP OFF, REC TO LOOP** | Heads only play when triggered. **Record** starts them looping |

## If you get lost

- **The screen is black, and it says it isn’t running:** nothing is asking for sound. In the app, choose an output in **Options**, **Audio/MIDI Settings**. In a DAW, select the track or press play.
- **It records silence:** in the app, untick **Mute audio input**. In Logic, check **Side Chain** isn’t None.
- **A head is silent:** check its pot, then see if a jack is moving its volume on the **Jacks** page.
- **Everything is silent, and it says LOOP OFF:** press **Record**.
- **Position does nothing:** the head is playing the whole loop. Make its Size smaller.
- **A head won’t stay put:** set its Test Signal to **Nothing**.
- **Record won’t record:** there is already a loop. Hold **Hold to Clear** for a second on the playing page first.
- **It’s a mess:** hold **Hold to Clear** for a second on each **Setup** page, and again on the playing page. Then record. A new recording gives every head a fresh piece.

## Where it came from

The idea was a simple looper for the same module: everything you need while playing on one screen, so you can use it in front of people without looking for anything. It leaves out most of what the original can do.

The first sketches had a selected head and a knob to choose it, and it was never clear which one you were on. Giving each head a column settled that, and everything after had to fit: no pages needed while playing, and no hidden second jobs for buttons. Clearing needs a hold, because it’s the one you’d regret.

Several things were tried and taken out: marking places while recording, a restart button, a fine mode, and overdubbing (recording on top of the loop). Position used to replay the front of the piece as you turned it. It was changed to wait, because a control should do what you expect.

It was drawn and played in a browser first, then moved here, then onto the module itself. The same code runs in both. [ForeHead’s page](../firmware/forehead/README.md) says how to put it on a Gloop.
