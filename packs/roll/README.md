# roll

A piano roll sequencer pack for the OP-1 field (Open Field, level 7, OS 1.7.3). It shows up in the sequencer list of the synth and the drum. It plays its pattern while the tape (or a MIDI clock) runs, and keeps each instrument's pattern in the tape.

On its page, a grid two bars wide (zoom out to 4 or 8) and two octaves tall (from a C), with a cursor:

| Knob | Name | Turn | Click | Click with shift |
| --- | --- | --- | --- | --- |
| blue | time | moves the cursor in time, a grid step at a time | adds a note at the cursor, or removes the one there | the cursor to the playhead (stopped: to the top) |
| ochre | pitch | moves the cursor up and down | the cursor to the next note | the cursor to the note before |
| grey | length | the chosen notes, or the next note added, a grid step at a time and onto the grid | follow: the view pages along with the playhead | doubles the loop: its bars copied after it, up to 8 |
| red | velocity | the chosen notes, or the next note added | chooses the note under the cursor; on a chosen note, picks the chosen notes up; on empty space, lets them go | chooses the cursor's bar (again: every note) |

Follow shows in the top right corner, and the cursor pages along with the view; moving the cursor in time, scrolling, jumping to a note or playing a key turns it off.

Chosen notes are outlined, and the top right says how many. The cursor still moves freely, so you can choose notes one by one. Grey and red change the length and velocity of every chosen note; with nothing chosen, they set the next note's and leave the note under the cursor alone. Under the grid, the readouts show a chosen note's length and velocity, or the next note's.

Picked up (outlined brighter, and "grab" in the top right), blue moves the chosen notes in time, ochre in pitch, and ochre with shift an octave at a time; they stop at the edges. Any click puts them down, over any note starting on the same step and pitch, and they stay chosen. A grab, from picking up to putting down, is one undo step.

With the tape stopped, a key played on the page drops that note at the cursor, at the key's velocity, and moves the cursor on by the note's length; keys played together (within 60 ms) make a chord on one step. It still sounds as usual.

While the tape runs, keys played on the page record: each note lands at the playhead, snapped to the grid, as long as the key was held (rounded to the grid, at least one step), over the notes already there. A note held past the loop's end runs on from its start. Roll plays these keys itself, so it can hear how long they're held. A take, from the first note to the tape's stop (or another edit), is one undo step.

To record without running the tape, press the metronome key on roll's page: a bar is counted in (4, 3, 2, 1 on the page, keys only sound meanwhile), then the loop plays from its top on the unit's own clock, at its tempo, and keys record as above, round and round, until you press it again or press stop. "rec" shows in the top right while keys record.

While it counts in and records, roll clicks each beat, the bar's first higher and louder. Shift and the metronome key turn the click on or off. The unit's own metronome clicks while the tape runs but not on roll's own clock, and packs can't play or read it, so this is roll's own click, mixed into the unit's output at a set level, and only on roll's own clock. While the tape runs, the metronome key says so and does nothing.

The unit's edit keys work as they do on the tape:

| Key | Press | With shift |
| --- | --- | --- |
| Lift | lifts the chosen notes out, or with none chosen the cursor's bar (clears them and holds them) | lifts the whole pattern |
| Drop | drops chosen notes with the first at the cursor, or a bar over the cursor's bar (again and again: Lift then Drop copies) | |
| Scissors | splits the note under the cursor at the cursor | joins it with the next note on its pitch |
| Left, right | the keyboard's octave, as usual | undo, redo (twelve steps for each instrument; a knob turned on undoes in one go) |

Lifting the whole pattern drops it back where it was. An edit that changes nothing (a split with no note under the cursor) is not an undo step.

With shift held:

| Knob | Name | Range |
| --- | --- | --- |
| blue | scroll | the view left and right |
| ochre | zoom | 2, 4 or 8 bars across the page |
| grey | grid | 1/32, 1/16, 1/8 or 1/4: how far the cursor steps |
| red | bars | the loop, 1 to 8 bars |

The view moves an octave at a time, as the cursor needs, and always starts on a C. Zoomed out, grid lines closer than 4 px are left out. The cursor reaches every pitch, and the cursor and the view all 8 bars; past the loop's end the grid is shaded, and a note added there stretches the loop to take it in. Up to 160 notes an instrument. Notes are coloured by their name; how full a bar is shows its velocity.

The top right names the instrument (synth or drum) and shows follow, the chosen notes or a grab, and a lift waiting to be dropped. An edit that finds nothing to work on says so there for a moment ("no note here", "nothing to undo", "full: 160 notes"). Under the grid, the knobs' values: lengths count in the grid's steps (2/16, 3/16, 4/16), and read as 1 bar or 1+4/16 past a bar. The grid's lines follow the grid setting. A strip along the bottom shows all 8 bars: the loop, the notes, the bars in view and the playhead.

Play and stop run the tape, and roll plays along, as the unit's own sequencers do, so recording works from its page. The pattern starts from its top when the tape starts, wherever the tape is: the unit doesn't tell a sequencer the tape's place. While the tape runs, the synth's and the drum's patterns keep their places when you change instrument, as long as roll is the sequencer on both (one that isn't roll's isn't ticked, so roll can't count for it). A shorter loop keeps the place within the bar.

## Files

- `roll_core.h`: the portable part: a note packed in one word, the pattern's text for the tape, and the player.
- `roll.cpp`: the sequencer's glue (clock, keys, stop), the click (a sound stage on the unit's output), the kept patterns, the undo history, and the page, painted each frame.
- `recipe.json`. `roll_card.s` is generated by `build.sh`.
- `test/roll_test.cpp`: host checks of the core under sanitizers. `test/page_test.cpp` runs the page against a stand-in header in `test/shim`: lengths, step entry and chords, the octave view, the messages, the lift tag, follow keeping the cursor in view, choosing, moving and lifting notes, length and velocity leaving unchosen notes alone, zoom, recording while the tape runs, the count-in and recording on roll's own clock, stop ending it, the click and its toggle, lengths on the grid, the instrument tag.
- `prototype/`: the throwaway browser prototype the editing and look were chosen in (not committed).

## Host checks (any 64-bit machine)

```bash
cd test && clang++ -std=c++17 -O1 -fsanitize=undefined,address roll_test.cpp -o roll_test && ./roll_test
clang++ -std=c++17 -O1 -fsanitize=undefined,address -Ishim page_test.cpp -o page_test && ./page_test
```

## Build the pack

From the repository root (see its README for setup):

```bash
./build.sh roll
```
