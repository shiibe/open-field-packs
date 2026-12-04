# roll

A piano roll for your synth or drum: move a cursor around a grid, drop notes in, and choose notes or whole bars to change, move and transpose them. Up to eight bars, and it plays along whenever the tape runs. Play keys on its page to step notes in, or a chord when you play them together, or record them live: while the tape runs, or after a bar counted in with the metronome key, without moving the tape. Lift, drop and the scissors work like they do on the tape, and shift with the arrows undoes and redoes. Each tape keeps its own patterns.

![The roll page on the unit](page.png)

## Where to find it

It's a sequencer: on a synth or drum, open the sequencer list and pick **roll**. Play and stop run the tape, and roll plays along, as the unit's own sequencers do, so you can record from its page.

## Knobs

- `blue` **time**: moves the cursor left and right. Click: adds a note, or removes the one there.
- `ochre` **pitch**: moves the cursor up and down. Click: jumps to the next note.
- `grey` **length**: how long the chosen notes are, or the next note. Click: makes the view follow the playhead.
- `orange` **velocity**: how hard the chosen notes play, or the next note. Click: chooses the note. Click a chosen note to pick them up: time and pitch move them, and any click puts them down. Click empty space to let go.

## With shift

hold `shift`

- `blue` **scroll**: moves the view left and right. Click: jumps to the playhead.
- `ochre` **zoom**: shows 2, 4 or 8 bars. Click: jumps to the note before.
- `grey` **grid**: how far the cursor steps, from 1/32 to 1/4. Click: doubles the loop.
- `orange` **bars**: how long the loop is, 1 to 8 bars. Click: chooses the bar, twice for the whole pattern.

## Keys

- `lift`: lifts the chosen notes out, or the bar. With shift, the whole pattern.
- `drop`: drops them at the cursor. Lift and drop right back to copy.
- `split`: splits the note at the cursor. With shift, joins it to the next one.
- `shift` + `<`: undo.
- `shift` + `>`: redo.
- `metronome`: counts in a bar, then records the keys you play, round the loop, without the tape. Again, or stop, to stop.
- `shift` + `metronome`: turns the click on or off.
