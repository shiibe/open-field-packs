# roll

A piano roll sequencer pack for the OP-1 field (Open Field, level 7, OS 1.7.3). It shows up in the sequencer list of the synth and the drum. It plays its pattern while the tape (or a MIDI clock) runs, and keeps each instrument's pattern in the tape.

On its page, a grid two bars wide (zoom out to 4 or 8) and two octaves tall (from a C), with a cursor:

| Knob | Name | Turn | Click | Click with shift |
| --- | --- | --- | --- | --- |
| blue | time | moves the cursor in time, a grid step at a time | adds a note at the cursor, or removes the one there | the cursor to the playhead (stopped: to the top) |
| ochre | pitch | moves the cursor up and down | the cursor to the next note | the cursor to the note before |
| grey | length | the next note added, a grid step at a time and onto the grid (hold T1: the chosen notes) | follow: the view pages along with the playhead | doubles the loop: its bars copied after it, up to 8 |
| red | velocity | the next note added (hold T1: the chosen notes) | the chosen notes all take the velocity of the one under the cursor (or the first chosen) | the chosen notes' velocities nudged a little apart, up to 8 either way |

Follow shows in the top right corner, and the cursor pages along with the view; moving the cursor in time, scrolling, jumping to a note or playing a key turns it off.

T1 chooses the note under the cursor, or lets it go; on empty space it lets them all go. Shift + T1 chooses the cursor's bar, and again every note. Chosen notes are outlined, and the top right says how many. The cursor still moves freely, so you can choose notes one by one. Grey and red change the length and velocity of every chosen note; with nothing chosen, they set the next note's and leave the note under the cursor alone. Under the grid, the readouts show a chosen note's length and velocity, or the next note's.

Hold T1 and turn blue to move the chosen notes in time, ochre in pitch, and ochre with shift an octave at a time, grey to change their length and red their velocity (outlined brighter, and "grab" in the top right); they stop at the edges. Without T1 held, grey and red set the next note added and leave the chosen notes alone. Let go of T1 to put them down, over any note starting on the same step and pitch; they stay chosen. A move, from the first turn to letting go, is one undo step. T1 let go without a turn chooses instead.

A key alone only plays. Shift + a key drops that note at the cursor, at the key's velocity, and moves the cursor on by the note's length; keys played together (within 60 ms) make a chord on one step. It still sounds as usual. Notes from a MIDI keyboard do the same.

While the tape runs, REC on roll's page turns recording on and off ("rec" in the top right; stop ends it). While it records, keys played on the page land at the playhead, snapped to the grid, as long as the key was held (rounded to the grid, at least one step), over the notes already there. A note held past the loop's end runs on from its start, and one played just before the loop's end lands on its first step. Roll plays these keys itself, so it can hear how long they're held, and a note rounded on to a step the playhead hasn't reached yet isn't played twice. A take, from the first note to the tape's stop (or another edit), is one undo step. With REC on roll's page, record to the tape from the tape screen: roll plays along there too.

With the tape stopped, PLAY on roll's page plays the loop from its top on the unit's own clock, at its tempo, without the tape ("play" in the top right), and STOP stops it. While the tape runs, PLAY and STOP are the tape's, as usual; to record roll to the tape, run the tape from the tape screen, where roll plays along.

To record without running the tape, press REC with the tape stopped: a bar is counted in (4, 3, 2, 1 on the page, keys only sound meanwhile), then the loop plays and keys record as above, round and round. REC turns recording off and on while it plays; STOP stops.

While it counts in and records on its own clock, roll clicks each beat, the bar's first higher and louder. Shift + REC turns the click on or off. The unit's own metronome clicks while the tape runs but not on roll's own clock, and packs can't play or read it, so this is roll's own click, mixed into the unit's output at a set level, and only on roll's own clock.

Each note keeps how far from its step it was played (a 96th of a beat at a time, up to a third of a beat). T3 turns the feel layer on (again: off): blue sets the quantize, from 100% (every note on its step, as before) to 0% (as played); ochre the swing, 50% to 75%; grey whether it swings 1/16 or 1/8; a red click snaps every note onto its step for good. Each instrument's pattern keeps its own feel, and each change is an undo step.

T4 opens the file screen (again: back to the roll). Roll's folder, `roll`, shows in the disk mode. Blue turns the tabs: load, save, delete and print. Ochre turns the list under them, and only an ochre click does anything; the action shows at the bottom with an ochre square. Load puts the chosen `.mid` file in place of the pattern (every track and channel, each note onto its 32nd with its played timing kept; an undo step), and the file shows on the right before you load it; once loaded, the screen closes on the roll, at its top. Save writes the loop as it plays, feel and swing in, as a new `synth 01.mid` (or `drum`, the next free number) or over the chosen file. Overwrite and delete ask no or yes on ochre. Print arms one take: the next time the tape starts, roll plays the loop once and then rests until the tape starts again, so a recording gets exactly one pass. A file loads its first 8 bars and 160 notes at most, and files over 8 KB don't load. Files aren't written or deleted while the disk mode is open.

Holding help shows these controls over the page.

The unit's edit keys work as they do on the tape:

| Key | Press | With shift |
| --- | --- | --- |
| Lift | lifts the chosen notes out, or with none chosen the cursor's bar (clears them and holds them) | lifts the whole pattern |
| Drop | drops chosen notes with the first at the cursor, or a bar over the cursor's bar (again and again: Lift then Drop copies) | |
| Scissors | splits the note under the cursor at the cursor | joins it with the next note on its pitch |
| Left, right | the keyboard's octave, as usual | the cursor a bar back or on |
| T2 | undo (twelve steps for each instrument; a knob turned on undoes in one go) | redo |

Lifting the whole pattern drops it back where it was. An edit that changes nothing (a split with no note under the cursor) is not an undo step.

With shift held:

| Knob | Name | Range |
| --- | --- | --- |
| blue | scroll | the view left and right |
| ochre | zoom | 2, 4 or 8 bars across the page |
| grey | grid | 1/32, 1/16, 1/8 or 1/4: how far the cursor steps |
| red | bars | the loop, 1 to 8 bars |

Under the grid, the knobs' names and values follow the layer: the feel's quantize, swing and its grid, or the file picked and whether a print is armed.

The view moves an octave at a time, as the cursor needs, and always starts on a C. Zoomed out, grid lines closer than 4 px are left out. The cursor reaches every pitch, and the cursor and the view all 8 bars; past the loop's end the grid is shaded, and a note added there stretches the loop to take it in. Up to 160 notes an instrument. Notes are coloured by their name; how full a bar is shows its velocity.

The top right names the instrument (synth or drum) and shows recording, a print, the layer, follow, the chosen notes or a grab, and a lift waiting to be dropped. An edit that finds nothing to work on says so there for a moment ("no note here", "nothing to undo", "full: 160 notes"). Under the grid, the knobs' values: lengths count in the grid's steps (2/16, 3/16, 4/16), and read as 1 bar or 1+4/16 past a bar. The grid's lines follow the grid setting. A strip along the bottom shows all 8 bars: the loop, the notes, the bars in view and the playhead.

The tape plays roll along with it, as the unit's own sequencers do. The pattern starts from its top when the tape starts, wherever the tape is: the unit doesn't tell a sequencer the tape's place. When the unit is busy and skips clock pulses, roll plays them a little late (up to a quarter of a beat) and keeps its place; a gap of more than 100 ms and more than an eighth ends what sounds. While the tape runs, the synth's and the drum's patterns keep their places when you change instrument, as long as roll is the sequencer on both (one that isn't roll's isn't ticked, so roll can't count for it). A shorter loop keeps the place within the bar.

## Files

- `roll_core.h`: the portable part: a note packed in one word with its played timing beside it, the pattern's text for the tape (version 2 adds the feel; version 1 still reads), and the player.
- `roll.cpp`: the sequencer's glue (clock, keys, stop), the click (a sound stage on the unit's output), the kept patterns, the undo history, and the page, painted each frame.
- `recipe.json`. `roll_card.s` is generated by `build.sh`.
- `test/roll_test.cpp`: host checks of the core under sanitizers. `test/page_test.cpp` runs the page against a stand-in header in `test/shim`: lengths, step entry and chords, the octave view, the messages, the lift tag, follow keeping the cursor in view, choosing, moving and lifting notes, length and velocity leaving unchosen notes alone, zoom, recording while the tape runs, the count-in and recording on roll's own clock, stop ending it, the click and its toggle, lengths on the grid, the instrument tag, skipped pulses and gaps, MIDI keys, a note not heard twice, the feel layer, velocity even out and vary, bar moves, help, the file screen (save new, overwrite, load, delete asking first, a file past 8 bars), the disk mode, and a print.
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
