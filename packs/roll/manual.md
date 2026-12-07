# roll

A piano roll for your synth or drum: move a cursor around a grid, step notes in with shift and the keys, and choose notes or whole bars to change, move and transpose them. Up to eight bars, and it plays along whenever the tape runs. Record live with REC, while the tape runs or after a bar counted in without it. Loosen the quantize to keep how you played, add swing, and bring patterns in and out as .mid files. Each tape keeps its own patterns.

![The roll page on the unit](page.png)

## Where to find it

It's a sequencer: on a synth or drum, open the sequencer list and pick **roll**. Play and stop on its page play roll on its own, so you can try a pattern without the tape. To record roll to tape, run the tape from the tape screen: roll plays along there.

## Knobs

- `blue` **time**: moves the cursor left and right. Click: adds a note, or removes the one there.
- `ochre` **pitch**: moves the cursor up and down. Click: jumps to the next note.
- `grey` **length**: how long the next note is. Hold T1 for the chosen notes. Click: makes the view follow the playhead.
- `orange` **velocity**: how hard the next note plays. Hold T1 for the chosen notes. Click: gives the chosen notes the velocity of the one at the cursor.

## With shift

hold `shift`

- `blue` **scroll**: moves the view left and right. Click: jumps to the playhead.
- `ochre` **zoom**: shows 2, 4 or 8 bars. Click: jumps to the note before.
- `grey` **grid**: how far the cursor steps, from 1/32 to 1/4. Click: doubles the loop.
- `orange` **bars**: how long the loop is, 1 to 8 bars. Click: spreads the chosen notes' velocities a little.

## Keys

- `shift` + `keys`: steps the note in at the cursor. Keys played together make a chord.
- `play`: plays the loop on its own, from the top, when the tape is stopped. While the tape runs, it controls the tape as usual.
- `stop`: stops roll playing on its own. While the tape runs, it controls the tape as usual.
- `rec`: with the tape stopped, counts in a bar, then plays the loop and records the keys you play. While anything plays, turns recording on or off.
- `shift` + `rec`: turns the click on or off.
- `T1`: chooses the note at the cursor, or lets it go. With shift, the bar, then every note. Hold it to grab them: time and pitch move them, length and velocity change them.
- `T2`: undo. With shift, redo.
- `T3`: feel: the knobs set quantize, swing, and swing on 1/16 or 1/8, and a velocity click snaps every note to the grid. Again to leave.
- `T4`: the file screen: time picks load, save, delete or print, pitch picks the file, and a pitch click does it. Loading goes straight back to the roll. Save can write a new file or overwrite one. Overwrite and delete ask first. Again to leave.
- `lift`: lifts the chosen notes out, or the bar. With shift, the whole pattern.
- `drop`: drops them at the cursor. Lift and drop right back to copy.
- `split`: splits the note at the cursor. With shift, joins it to the next one.
- `shift` + `<`: moves the cursor a bar back.
- `shift` + `>`: moves the cursor a bar on.
- `help`: hold it for a list of the controls.

## Add and remove notes

1. Turn `blue` and `ochre` to move the cursor to a step and a pitch.
2. Click `blue` to add a note there. Click it on a note to remove it.
3. Or hold `shift` and play a key: the note goes in at the cursor and the cursor steps on. Keys played together make a chord.

> `grey` and `orange` set the length and velocity of the next note you add.

## Choose notes

1. Put the cursor on a note and press `T1`. The note is outlined and the top right says how many are chosen.
2. Move to another note and press `T1` again to add it.
3. Or press `shift` + `T1` to choose every note in the cursor's bar. Press it again to choose every note.

## Clear a selection

1. Press `T1` on a chosen note to let just that one go.
2. Press `T1` on an empty spot to let them all go.

## Move and change chosen notes

1. Hold `T1` down.
2. Turn `blue` to move them in time and `ochre` to move them in pitch. Hold `shift` too to move them an octave. The top right says grab.
3. Turn `grey` to change their length and `orange` their velocity.
4. Let go of `T1`. They stay chosen.

> The whole grab is one undo: press `T2` to put them back.

## Velocity

1. Choose notes with `T1`.
2. Click `orange` to give them all the velocity of the note at the cursor.
3. Or hold `shift` and click `orange` to spread their velocities a little.

## Copy and paste

1. Choose notes with `T1`, or choose none to take the cursor's whole bar.
2. Press `lift`. They're cut out and the top right says lifted.
3. Move the cursor and press `drop`. Chosen notes land with the first one on the cursor's step, at their own pitches. A bar replaces the bar the cursor is in.

> To copy, press `drop` right after `lift` to put them back, then move and `drop` again. `shift` + `lift` takes the whole pattern.

## Split and join

1. Put the cursor inside a note and press `split` to cut it in two there.
2. Press `shift` + `split` to join a note to the next one.

## Loop length

1. Hold `shift` and turn `orange` to set the loop from 1 to 8 bars.
2. Or hold `shift` and click `grey` to double the loop, notes and all.

## Play without the tape

1. With the tape stopped, press `play`. Roll plays the loop from the top on its own.
2. Press `stop` to stop it.

> While the tape runs, `play` and `stop` control the tape as usual, and roll plays along.

## Record

1. With the tape stopped, press `rec`. Roll counts in a bar, then loops and records what you play.
2. Play keys. Notes land at the playhead, onto the grid.
3. Press `rec` again to stop recording, or `stop` to stop playing too.

> While the tape runs, `rec` turns recording on or off. `shift` + `rec` turns the click on or off. Each take is one undo.

## Quantize and swing

1. Press `T3`. The knobs show quantize, swing and the swing's grid.
2. Turn `blue` for how close notes sit to the grid, `ochre` for swing, and `grey` for swing on 1/16 or 1/8.
3. Click `orange` to snap every note onto the grid for good.
4. Press `T3` again to go back to the roll.

## Save, load and delete files

1. Press `T4` to open the file screen.
2. Turn `blue` to pick a tab: load, save, delete or print.
3. Turn `ochre` to pick a file. The right side shows what's in it.
4. Click `ochre` to do it. Loading takes you back to the roll. Overwrite and delete ask first: turn `ochre` to yes and click it.
5. Press `T4` to leave.

> The files are in the roll folder in disk mode, so you can copy .mid files to and from a computer. A load is one undo.

## Record roll to tape

1. Go to the tape screen and record as usual. Roll plays along while the tape runs.
2. For exactly one pass: press `T4`, turn `blue` to print, turn `ochre` to on and click it. The next time the tape starts, roll plays the loop once, then goes quiet.

## Undo

1. Press `T2` to undo. Press `shift` + `T2` to redo.

## Good to know

- The loop always starts from its first step when the tape starts, wherever the tape is.
- A .mid file loads its first 8 bars and at most 160 notes. The rest is left out, and the file screen says so.
- Files over 8 KB don't load.
- Files can't be saved or deleted while disk mode is open.
