# sf2go engine plan

A level 9 synth engine that plays .sf2 files from the pack's own folder, with the painted page from `prototype/sf2go-ui` (layout M).

## What the base gives us, and what it rules out

- **Voices.** The unit keeps 6 voices, stealing, glide, its own envelope, velocity, pan and mix. `render` fills one voice's block: 128 frames at 88,200 Hz, Q1.31, stereo if we ask. Up to 40,000 cycles a voice a block.
- **Pitch.** `render` gets `step` (phase per frame, glide and bend applied), not a note number. The note for zone lookup comes from `step` through a 128-entry table, at the note's first block.
- **Memory.** One `memory` ask of 16 MiB (decided), sized in the recipe, taken at boot and never given back, up to 32 MiB. It costs that much whether or not sf2go is played. A font bigger than the pool can't load.
- **Files.** `op1f_read` reads a whole file into a buffer, from the frame function only. No partial reads, so the whole .sf2 sits in the pool. `op1f_write` tops out at 1 MiB.
- **Sounds.** A saved sound keeps the eight knob values only, not which font it used.

## How it works

1. **Load** (frame function). List `*.sf2` in the folder. On a pick: set a `loading` word, wait a block so every voice writes silence, then `op1f_read` the file straight into the pool.
2. **Parse** (frame function, after the read). Walk the RIFF chunks in place: `smpl` stays where it is (16-bit little-endian PCM, which is what the Blackfin reads). From `pdta`, build a compact zone table in a second, small memory ask: per preset its zones, each with key and velocity range, sample start, end and loop points, loop mode, root key and tuning, sample rate, attenuation, pan, the volume envelope and a precomputed pitch factor. Preset generators add to instrument generators, as SF2 says. Modulators are left out at first.
3. **Render** (audio thread, no division, no floats).
   - First block of a note: note from `step`, velocity from the top byte, pick up to two zones (a stereo pair or a layer).
   - Each frame: playback position in 16.16 fixed point, advanced by `step` times the zone's factor (multiplied in 16-bit halves, no 64-bit multiply), linear interpolation, loop or stop by the zone's loop mode, the font's own volume envelope, a one-pole low-pass for tone.
   - While `loading`, write silence.
4. **Page.** The painted OS from the prototype, static chrome painted once into a block and only what changes repainted each frame.

## Knobs

Eight controls, four and four with shift, like soda and hypersaw. The unit already does the envelope, velocity, pan and mix, so none of them repeat it.

| Knob | Turn | With shift |
| --- | --- | --- |
| blue | sound: the presets in the open folder | disk: the .sf2 file |
| brown | folder: the GM family (a non-GM font's banks) | bank: variations, where the font has them |
| grey | tone: a lowpass, dull to as bright as the font | bits: clean down to SNES-style 32 kHz, then 8-bit and lower |
| red | release: shortens or lengthens the font's own release | copy: a second, slightly detuned copy of the sample |

Each window's selection is coloured like the knob that moves it. Six values are kept with the sound (sound, bank, tone, release, bits, copy) and the disk name with `op1f_value_set`; folder comes from the sound. The pack takes the knobs over so blue steps only through presets the font has. Copy doubles the render cost.

## Steps

1. Host: SF2 parser and zone builder in plain C++, tested on host against free fonts and the Roland dump (the dump stays local, never committed).
2. Host: render through the usual shim, notes compared against a reference player by ear and level.
3. Unit: engine with the page, load and parse times measured, `cycles` set from the measured peak.
4. Unit: memory and loading edge cases (font too big, broken file, empty folder, disk mode while loaded).

## Open questions

- **The default font.** Ships through the catalog entry's `files`: the install page puts it in sf2go's folder with the pack (up to 8 files, 32 MiB each, base newer than 0.33; files stay when the pack is removed). PocketSongsGM, see below.
- **Saved sounds.** A sound saved with sf2go doesn't remember its font. Options: keep the last font per synth slot in the pack's settings, or accept it.
- **Envelope.** The unit's envelope sits on top of the font's. The bundled sounds should open the unit's envelope fully so the font's own shapes come through.
- **Read time.** How long a 16 MiB read holds the display isn't known until it's measured on a unit.

## Default font: PocketSongsGM (chosen 2026-12-08)

PocketSongsGM by Vini: 652 KB, CC0 1.0 (in the file's copyright field; the author says every sample is original). All 128 GM programs and one standard kit, 111 samples at 16,726 Hz, median 0.09 s. Sounds like an SNES or a cheap keyboard, which suits the page. Credit Vini in the README anyway.

Kit notes with a sound: 35 to 50, 56, 57, 60 to 68, 76, 77; the rest are silent.

GeneralUser GS was tried first and dropped: at 30 MB it needs a bigger pool, and every trim that fit 16 MiB (fewer layers, 22 kHz, fewer key splits) sounded clearly worse. Other small fonts had unclear or personal-use licences.
