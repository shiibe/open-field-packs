#pragma once
// How far a turn moves a value that runs 0 to 100, by how fast the knob turns: one a detent turned slowly, up to four
// cranked. `turned_ms` is the knob's own, the time of its last turn. From the input function: no division.
static inline int knob_steps(int turn, unsigned* turned_ms) {
    int steps = turn >> 10;
    unsigned n = (unsigned)(steps < 0 ? -steps : steps), now = op1f_ms(), gap = now - *turned_ms;
    *turned_ms = now;
    return steps * (gap >= 80u * n ? 1 : gap >= 40u * n ? 2 : gap >= 20u * n ? 3 : 4);
}
