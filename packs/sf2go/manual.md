# sf2go

A synth that plays SF2 files, the sound banks behind 90s games and sound cards. Drop any .sf2 into its folder and pick it from the Disks window. It comes with PocketSongsGM by Vini, a free General MIDI set with 128 instruments and a drum kit that sounds like a SNES or a cheap keyboard. Bits crunches it down like an old sampler, and copy doubles each note a little out of tune.

![The sf2go page on the unit](page.png)

## Where to find it

`T1`

It's a synth engine: pick a synth, press **T1** and choose **sf2go**. Your own .sf2 files go in its **sf2go** folder in disk mode.

## Knobs

- `blue` **sound**: the instrument. Runs through every sound in the bank.
- `ochre` **folder**: jumps a family at a time, like piano, organ or bass, then the kits.
- `grey` **tone**: dull at the bottom, as bright as the file at the top.
- `orange` **release**: shortens or stretches the file's own release.

## With shift

hold `shift`

- `blue` **disk**: picks an SF2 file from the folder. It loads when you let go of shift.
- `ochre` **bank**: variations of the sound, where the file has them.
- `grey` **bits**: crunches it down, from an old 32 kHz sampler to 8-bit and lower.
- `orange` **copy**: adds a second copy a little out of tune, for a wider sound.

## Good to know

- A file has to fit in 16 MB.
- It comes with two sounds, default and kits.
- Turn portamento down on drum kits: with glide, a note can play the drum of the key before it.
- PocketSongsGM is by Vini and free to use (CC0).
