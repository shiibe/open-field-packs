# Notes for coding assistants

Packs here build against `open-field/` (a local, uncommitted clone). Its `AGENTS.md` and `docs/` are the reference; `open-field/module/build_r6e_card.h` is authoritative for the API.

- Code style: no comments unless absolutely needed.
- Audio thread (`render`): no floats, no division except by powers of two, no 64-bit multiply, no allocation, no logging, no base helpers, stack under 1 KiB, write every sample. Check the built assembly (`open-field/build/<name>.cpp.s`) for calls in the render function.
- Declare `cycles` from the measured peak plus about 11%, at most 40,000. The base switches an engine off when renders keep passing twice the declared cost.
- Pictures: only `g`, `path` (M L H V C S z), `line`, `circle` and `rect`, no `transform` attributes, no `<text>`, at most 4 decimals, no `_x` in ids. `op1f_move` replaces an element's transform.
- Never put firmware, stock artwork, device logs or local paths into the repository.
- Report what was built, what ran on host checks, and what was tested on a unit; a build is not a hardware test.
