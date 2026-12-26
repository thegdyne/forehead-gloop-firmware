# Spike: a Gloop's own .bin, on an imitation of its board

Not part of Runr yet. `spike.cc` runs a Gloop firmware file on an imitated Daisy Seed: chip (by Unicorn), clocks, screen, buttons, pots, sound in and out.
Cutlasses' 1.4.0 starts, draws its screen, records and loops. Bring your own file: none of theirs is in here.

    ./spike Gloop_1_4_0.bin <seconds> <main loop steps per millisecond, 100000> <events file>

An events file has lines of: time, what, which, value. `btn` 0 record, 1 clear, 2 menu. `mux` a pot or jack. `tone` the test voice.

To do: do double sums in the chip and not outside it (72 million trips outside in 19 seconds, most likely the biggest cost), then measure against real time.
