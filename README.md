# open-field-packs

Engine and effect packs for the OP-1 field, built on [Open Field](https://github.com/LaP0573/open-field) (OS 1.7.3).

| Pack | What it is |
| --- | --- |
| [hypersaw](packs/hypersaw/README.md) | A seven-saw supersaw engine with cutoff and an octave stack, and a lumberjack on T1 |
| [pump](packs/pump/README.md) | A tempo-synced volume pump effect (depth, rate, curve, swing), and a sump pump on T3 |
| [flamingo](packs/flamingo/README.md) | A flanger (strut, a classic sweep; dunk, through zero; sing, a comb tuned to a note), and a flamingo whose neck waves with the sweep on T3 |
| [footage](packs/footage/README.md) | A chorus that sounds like a worn VHS tape (five modes, tempo sync, tone, hiss, track, width), and bigfoot on a camcorder tape on T3 |

## Layout

- `packs/<name>/`: one pack each: its recipe, sources, presets and host tests.
- `open-field/`: a local clone of Open Field with its Blackfin toolchain (not committed). The build uses its tools and headers.
- `build.sh`: builds packs into `out/`.
- `docs/`: the download page for GitHub Pages (Settings, Pages, deploy from the `docs` folder). `build.sh` copies each built pack into `docs/packs/`; add a new pack's entry to `docs/index.html` by hand.

Generated files (`*_card.s`, `*_pictures.s`, `*.svg.make`) are not committed; `build.sh` writes them on every build.

## Setup

Clone Open Field into this folder and fetch the toolchain (see `open-field/docs/build.md`):

```bash
git clone https://github.com/LaP0573/open-field open-field
```

```bash
git clone https://github.com/etcetc000/open-xy open-field/open-xy && git -C open-field/open-xy checkout f10f6bd
```

```bash
python3 open-field/open-xy/sdk.py toolchain fetch
```

## Build

```bash
./build.sh
```

```bash
./build.sh hypersaw
```

Packs land in `out/`. Send one to the unit from the Open Field install page: boot normally, connect USB, click **connect**, then **+** and pick the `.pack`, send, and press **T1** on the unit to confirm. On Windows or Linux you can instead copy it into `packs/` in disk mode and reboot; on macOS Finder doesn't mount the drive.

## Testing

A passing build is not a test on the unit. For each change, say what was built, what ran on host checks, and what was tried on an OP-1 field. Unit logs are in `logs/` in disk mode (base 34 and later) or via the install page's **save logs**; keep them outside this repository.

If a pack stops the unit from starting, hold **help** while powering on and remove the pack in disk mode (on macOS that needs an MTP app or another computer).

## Listing a pack on the Open Field install page

The install page lists packs from Open Field's catalog and installs them over USB with a confirmation on T1 (`open-field/docs/catalog.md`). For each release:

1. Test the build on a unit, then `./build.sh <name>`, and commit and push `docs/packs/<name>.pack` and `thumbs/<name>.png` (a transparent 5:4 PNG under 100 KB).
2. Add the pack's categories and catalog description to `FACTS` in `catalog/make_entry.py`, then write the entry from the pushed commit:

```bash
python3 -I catalog/make_entry.py <name>
```

3. Check it with Open Field's own tool (copy it in, check, take it out again):

```bash
cp catalog/<name>.json open-field/catalog/packs/ && (cd open-field && python3 -I tools/catalog_check.py --files ../docs/packs); rm open-field/catalog/packs/<name>.json
```

4. Open a pull request to LaP0573/open-field that adds only `catalog/packs/<name>.json`, saying what it does, what was tested on a unit and where the source is. A new version is a pull request that updates `commit`, `sha256`, `bytes` and `version`.

