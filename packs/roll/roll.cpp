#include "build_r6e_card.h"
#include "roll_core.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_roll OP1F_NAMED("op1f_card_roll");

enum { HOSTS = 2, ASK = 0, KNOBS = 4, CLICK_FIRST = 54, QUEUE = 16, SETTLE_MS = 1000, KEY_LIFT = 10, KEY_DROP = 11, KEY_SPLIT = 12, KEY_LEFT = 36, KEY_RIGHT = 37 };   // the scissors are key 12 (seen on a unit)
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32 };
// The page: piano keys down the left, a ruler on top, 24 rows of 7 px (two octaves from a C), 64 32nds of 7 px (two
// bars), the knobs below and a strip of all eight bars at the bottom.
enum { KEYS_W = 22, TOP = 11, ROW_H = 7, ROWS = 24, UNIT_PX = 7, UNITS_SHOWN = 64, GRID_B = TOP + ROWS * ROW_H, PAGE_W = 480, PAGE_H = 224 };
enum { MAP_X = 8, MAP_Y = 214, MAP_H = 6, MAP_BAR = 58, SAY_MS = 1500, CHORD_MS = 60 };
enum { PITCH_LOW = 0, PITCH_HIGH = 127, LOW_MOST = 108 };   // the view starts on a C, C8 at the highest
// What changes a pattern, for the history: kinds from RO_JOINS up join a run of the same kind.
enum { DID_CLICK = 1, DID_GRAB = 2, DID_KEY = 3, DID_DROP = 4, DID_LIFT = 5, DID_SPLIT = 6, DID_DOUBLE = 7, DID_LENGTH = RO_JOINS, DID_VELOCITY, DID_BARS };
// What the red knob's click holds to move: a note, the cursor's bar, the whole pattern.
enum { GRAB_NONE, GRAB_NOTE, GRAB_BAR, GRAB_ALL };

static const char LOG_FILE[] = "op1f/roll.cpp";
static const char* const KEY[HOSTS] = {"roll_synth", "roll_drum"};
static const int GRIDS[4] = {1, 2, 4, 8};
static const char* const GRID_NAME[4] = {"1/32", "1/16", "1/8", "1/4"};
static const char NOTE_NAMES[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

#define C OP1F_COLOUR
static const unsigned PASTEL[12] = {C(0xf4, 0xa3, 0xa3), C(0xf7, 0xbe, 0x9e), C(0xf3, 0xdc, 0x97), C(0xdd, 0xeb, 0xa2), C(0xae, 0xe5, 0xbe), C(0xa3, 0xde, 0xd2),
                                    C(0xa9, 0xcf, 0xf2), C(0xad, 0xbd, 0xea), C(0xc3, 0xb7, 0xf0), C(0xdc, 0xc9, 0xf4), C(0xf2, 0xb8, 0xda), C(0xf4, 0xc5, 0xce)};
static const unsigned DIM[12] = {C(0x5a, 0x3c, 0x3c), C(0x5b, 0x45, 0x3a), C(0x59, 0x51, 0x37), C(0x51, 0x56, 0x3b), C(0x40, 0x54, 0x46), C(0x3c, 0x51, 0x4d),
                                 C(0x3e, 0x4c, 0x59), C(0x40, 0x45, 0x56), C(0x48, 0x43, 0x58), C(0x51, 0x4a, 0x59), C(0x59, 0x44, 0x50), C(0x59, 0x48, 0x4c)};
static const unsigned BLACK = C(0, 0, 0), INK = C(0x1c, 0x1d, 0x1f), LINE = C(0xe6, 0xe7, 0xe8), MID = C(0x55, 0x57, 0x59), FAINT = C(0x26, 0x29, 0x2d), FAINTER = C(0x14, 0x16, 0x1a);
static const unsigned LANE_A = C(0x0f, 0x12, 0x18), LANE_B = C(0x12, 0x0f, 0x15), LANE_DARK = C(0x07, 0x08, 0x0b), HILITE = C(0x1b, 0x22, 0x2c);
static const unsigned CURSOR = C(0xa9, 0xcf, 0xf2), PLAY = C(0xf7, 0xbe, 0x9e), FLASH = C(0xff, 0xf8, 0xee), WHITE_KEY = C(0xc8, 0xc9, 0xcb), BLACK_KEY = C(0x26, 0x29, 0x2d);
static const unsigned KNOB[KNOBS] = {C(0x3c, 0x60, 0x87), C(0x8a, 0x65, 0x3c), C(0xa2, 0xa4, 0xa6), C(0xe5, 0x28, 0x17)};
#undef C

static RoPattern pattern[HOSTS];
static RoPlayer player[HOSTS];
static volatile u32 running[HOSTS], ticking;              // the instrument's pattern plays; the tape (or MIDI clock) runs
static volatile u32 shown_where, shown_how, reload;
static volatile int turned[2][KNOBS], clicked[2][KNOBS];  // the knobs' steps and clicks, by layer, since the frame took them
// Lift lifts the cursor's bar out (shift: the whole pattern), Drop drops it back over the cursor's bar, the scissors split
// the note under the cursor (shift: join it with the next), shift + the arrows undo and redo.
static volatile int lifts, lift_alls, drops, splits, joins, undos, redos;
static RoHistory history[HOSTS];
static volatile u32 queue[QUEUE], q_head, q_tail;         // keys played on the page: host << 8 | note, velocity << 16

// ---------------------------------------------------------------- the clock and the keys
static void emit(void* ctx, int on, int pitch, int vel) {
    (void)ctx;
    if (on) op1f_note_on(&op1f_card_roll, (unsigned)pitch, (unsigned)vel, 0);
    else op1f_note_off(&op1f_card_roll, (unsigned)pitch, 0);
}

// Ends what the instrument's pattern left sounding, or, after a stop (the base ended them), forgets them.
static void rest(u32 h) {
    if (running[h]) ro_stop(&player[h], emit, 0);
    else
        for (int k = 0; k < RO_SOUNDING; ++k) player[h].left[k] = 0;
    running[h] = 0;
}

extern "C" void roll_tick(const Op1fTick* now) OP1F_NAMED("roll_tick");
extern "C" void roll_tick(const Op1fTick* now) {
    if (now->bytes < (u32)TICK_LEVEL_5 || now->host >= (u32)HOSTS) return;
    u32 h = now->host;
    if (now->clock == (u32)OP1F_CLOCK_OWN) {              // the tape stopped: the patterns rest
        rest(h);
        ticking = 0;
        return;
    }
    if (now->jumped || !ticking) {                        // the tape starts, or set its count back: both from the top
        rest(h);
        player[0].pos = player[1].pos = (int)now->pulse;
        ticking = 1;
    }
    if (!running[h]) { rest(h); running[h] = 1; }         // back on this instrument, in its place
    ro_pulse(&player[h], &pattern[h], emit, 0);
    ro_skip(&player[h ^ 1u], &pattern[h ^ 1u]);
}

// The base ends what the pack left sounding once `run` is back, so a stop only says so: the tick forgets the notes.
extern "C" void roll_run(unsigned host, unsigned how) OP1F_NAMED("roll_run");
extern "C" void roll_run(unsigned host, unsigned how) {
    if (host < (u32)HOSTS && how == (u32)OP1F_RUN_STOP) running[host] = 0;
}

extern "C" int roll_playing(unsigned host) OP1F_NAMED("roll_playing");
extern "C" int roll_playing(unsigned host) { return host < (u32)HOSTS && running[host]; }

// On its page a key also drops a note at the cursor; it still sounds as the instrument plays it.
extern "C" int roll_key(const Op1fKey* e) OP1F_NAMED("roll_key");
extern "C" int roll_key(const Op1fKey* e) {
    if (e->bytes < (u32)KEY_LEVEL_5 || e->host >= (u32)HOSTS || e->what != (u32)OP1F_DOWN || e->note > 127u) return 0;
    if (!(shown_how & (u32)OP1F_SHOWN_UP) || shown_where != e->host || e->from != (u32)OP1F_FROM_KEYS) return 0;
    u32 t = q_tail;
    if (t - q_head < (u32)QUEUE) {
        queue[t & (QUEUE - 1)] = e->host << 8 | e->note | (e->velocity & 127u) << 16;
        q_tail = t + 1;
    }
    return 0;
}

extern "C" void roll_shown(unsigned where, unsigned how) OP1F_NAMED("roll_shown");
extern "C" void roll_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

extern "C" void roll_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("roll_changed");
extern "C" void roll_changed(unsigned where, unsigned which, unsigned how) {
    (void)which;
    if (where == (u32)OP1F_KEEP_TAPE && (how == (u32)OP1F_KEPT_LOADED || how == (u32)OP1F_KEPT_MADE || how == (u32)OP1F_KEPT_START)) reload = 1;
}

extern "C" int roll_input(const Op1fInput* e) OP1F_NAMED("roll_input");
extern "C" int roll_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < (u32)KNOBS) {
        int tick = e->turn > 0 ? 1 : e->turn < 0 ? -1 : 0;
        turned[e->shift ? 1 : 0][e->key] = turned[e->shift ? 1 : 0][e->key] + tick;
        return 1;
    }
    u32 down = e->what == (u32)OP1F_DOWN, shifted = e->what == (u32)OP1F_DOWN_SHIFT;
    if (e->key == (u32)KEY_LIFT || e->key == (u32)KEY_DROP || e->key == (u32)KEY_SPLIT) {
        if (e->key == (u32)KEY_LIFT && down) lifts = lifts + 1;
        if (e->key == (u32)KEY_LIFT && shifted) lift_alls = lift_alls + 1;
        if (e->key == (u32)KEY_DROP && down) drops = drops + 1;
        if (e->key == (u32)KEY_SPLIT && down) splits = splits + 1;
        if (e->key == (u32)KEY_SPLIT && shifted) joins = joins + 1;
        return 1;
    }
    if (shifted && (e->key == (u32)KEY_LEFT || e->key == (u32)KEY_RIGHT)) {
        if (e->key == (u32)KEY_LEFT) undos = undos + 1;
        else redos = redos + 1;
        return 1;
    }
    if ((down || shifted) && e->key >= (u32)CLICK_FIRST && e->key < (u32)(CLICK_FIRST + KNOBS)) {
        clicked[shifted][e->key - CLICK_FIRST] = clicked[shifted][e->key - CLICK_FIRST] + 1;
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the page's state and edits (display thread)
static struct {
    u32 started, shift, stood, refusal_said, dirty[HOSTS], dirty_at[HOSTS], too_large_said, follow, grab_h, ms, said_at, key_at;
    int step, pitch, view, low, grid, len, vel, grab, lifted, key_step;
    const char* said;
    RoClip clip;
    RoSnap before, grabbed_from;
    RoGrab held;
    char text[RO_TEXT];
} st;

static void load(u32 h) {
    int got = op1f_value_get(&op1f_card_roll, (u32)OP1F_KEEP_TAPE, 0, KEY[h], st.text, RO_TEXT);
    if (got > 0) ro_read(&pattern[h], st.text, got);
    else {
        for (int i = 0; i < RO_NOTES; ++i) pattern[h].note[i] = 0;
        pattern[h].bars = 2;
    }
    st.dirty[h] = 0;
}

static void save(u32 h, u32 ms, u32 disk) {
    if (!st.dirty[h] || disk || ms - st.dirty_at[h] < (u32)SETTLE_MS) return;
    ro_write(&pattern[h], st.text, RO_TEXT);
    int answer = op1f_value_set(&op1f_card_roll, (u32)OP1F_KEEP_TAPE, 0, KEY[h], st.text);
    if (answer == 0) st.dirty[h] = 0;
    else st.dirty_at[h] = ms;                             // tried again a second on
    if (answer == OP1F_TOO_LARGE && !st.too_large_said) {
        st.too_large_said = 1;
        op1f_log(2, LOG_FILE, 1, "roll: the tape has no room left for its pattern");
    }
}

static void touched(u32 h, u32 ms) {
    st.dirty[h] = 1;
    st.dirty_at[h] = ms;
}

static int pclass(int p) { int n = p; while (n >= 12) n -= 12; return n; }
static int black(int p) { int n = pclass(p); return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

static void say(const char* s) {
    st.said = s;
    st.said_at = st.ms;
}

// Keeps the cursor in view: the view moves a bar at a time, and an octave at a time so it always starts on a C.
static void follow() {
    if (st.step < st.view) st.view = st.step & ~31;
    if (st.step >= st.view + UNITS_SHOWN) st.view = (st.step & ~31) - (UNITS_SHOWN - RO_BAR);
    if (st.pitch < st.low) st.low = st.pitch - pclass(st.pitch);
    if (st.pitch >= st.low + ROWS) {
        int from = st.pitch - ROWS + 1, n = pclass(from);
        st.low = from + (n ? 12 - n : 0);
    }
}

// A note added past the loop's end stretches the loop, a bar at a time, to take it in.
static void reach(RoPattern* p, int step) {
    int bars = (step >> 5) + 1;
    if (bars > p->bars) p->bars = ro_pick(bars, 1, RO_BARS_MOST);
}

// The step the playhead is in (pos / 12, without a division).
static int play_unit(u32 h) { return (player[h].pos * 5462) >> 16; }

static void before(u32 h) { ro_snap(&st.before, &pattern[h]); }

static void did(u32 h, int kind, u32 ms) {
    if (ro_remember(&history[h], &st.before, &pattern[h], kind, ms)) touched(h, ms);
}

static void pick_up(u32 h, int what) {
    for (int k = 0; k < (RO_NOTES + 31) >> 5; ++k) st.held.held[k] = 0;
    st.held.count = 0;
    int i = what == GRAB_NOTE ? ro_at(&pattern[h], st.step, st.pitch) : -1;
    if (i >= 0) ro_hold(&st.held, i);
    if (what == GRAB_BAR) ro_grab_bar(&pattern[h], &st.held, st.step >> 5);
    if (!st.held.count) { say(what == GRAB_NOTE ? "no note here" : "nothing in this bar"); return; }
    ro_snap(&st.grabbed_from, &pattern[h]);
    st.grab = what;
    st.grab_h = h;
}

// The grab ends where the notes lie, as one step of the history.
static void put_down(u32 ms) {
    if (!st.grab) return;
    u32 h = st.grab_h;
    reach(&pattern[h], ro_settle(&pattern[h], &st.held));
    if (ro_remember(&history[h], &st.grabbed_from, &pattern[h], DID_GRAB, ms)) touched(h, ms);
    st.grab = GRAB_NONE;
}

static void edit(u32 h, u32 ms) {
    RoPattern* p = &pattern[h];
    if (st.grab && st.grab_h != h) put_down(ms);
    for (int layer = 0; layer < 2; ++layer)
        for (int k = 0; k < KNOBS; ++k) {
            int d = turned[layer][k];
            if (!d) continue;
            turned[layer][k] = turned[layer][k] - d;
            int unit = GRIDS[st.grid], i = ro_at(p, st.step, st.pitch);
            ro_u32 w = i >= 0 ? p->note[i] : 0;
            if (st.grab && !layer && k >= 2) {                 // held: grey sets its lengths, red its velocities
                if (ro_reshape(p, &st.held, k == 2 ? d * unit : 0, k == 3 ? d * 4 : 0)) {
                    if (w && ro_held(&st.held, i)) { st.len = ro_len(p->note[i]); st.vel = ro_vel(p->note[i]); }
                    touched(h, ms);
                }
                continue;
            }
            if (st.grab && !(layer && (k == 0 || k == 2))) {   // held: blue moves it in time, ochre in pitch (shift: octaves)
                int steps = !layer && k == 0 ? d * unit : 0, pitches = k == 1 ? (layer ? d * 12 : d) : 0;
                if (ro_shift(p, &st.held, &steps, &pitches)) {
                    st.step = ro_pick(st.step + steps, 0, RO_STEPS - unit);
                    st.pitch = ro_pick(st.pitch + pitches, PITCH_LOW, PITCH_HIGH);
                    if (steps) st.follow = 0;
                    follow();
                    touched(h, ms);
                }
                continue;
            }
            before(h);
            if (!layer && k == 0) { st.step = ro_pick(st.step + d * unit, 0, RO_STEPS - unit); st.follow = 0; }
            if (!layer && k == 1) st.pitch = ro_pick(st.pitch + d, PITCH_LOW, PITCH_HIGH);
            if (!layer && k == 2) {
                st.len = ro_pick((w ? ro_len(w) : st.len) + d * unit, 1, RO_STEPS);
                if (w) { p->note[i] = ro_pack(ro_start(w), st.len, ro_pitch(w), ro_vel(w)); did(h, DID_LENGTH, ms); }
            }
            if (!layer && k == 3) {
                st.vel = ro_pick((w ? ro_vel(w) : st.vel) + d * 4, 1, 127);
                if (w) { p->note[i] = ro_pack(ro_start(w), ro_len(w), ro_pitch(w), st.vel); did(h, DID_VELOCITY, ms); }
            }
            if (layer && k == 0) { st.view = ro_pick(st.view + d * 8, 0, RO_STEPS - UNITS_SHOWN); st.follow = 0; }
            if (layer && k == 1) { st.low = ro_pick(st.low + d * 12, PITCH_LOW, LOW_MOST); st.pitch = ro_pick(st.pitch, st.low, ro_pick(st.low + ROWS - 1, 0, PITCH_HIGH)); }
            if (layer && k == 2) { st.grid = ro_pick(st.grid + d, 0, 3); st.step &= ~(GRIDS[st.grid] - 1); }
            if (layer && k == 3) { p->bars = ro_pick(p->bars + d, 1, RO_BARS_MOST); did(h, DID_BARS, ms); }
            if (!layer && k < 2) follow();
        }
    int c[2][KNOBS];
    for (int layer = 0; layer < 2; ++layer)
        for (int k = 0; k < KNOBS; ++k) { c[layer][k] = clicked[layer][k]; clicked[layer][k] = clicked[layer][k] - c[layer][k]; }
    if (st.grab) {                                        // held, any click puts it down; shift red takes in the whole pattern
        int any = 0;
        for (int layer = 0; layer < 2; ++layer)
            for (int k = 0; k < KNOBS; ++k) { any |= c[layer][k]; if (k != 3 || !layer) c[layer][k] = 0; }
        if (c[1][3] && st.grab == GRAB_BAR) { ro_grab_bar(p, &st.held, -1); st.grab = GRAB_ALL; }
        else if (any) put_down(ms);
        c[1][3] = 0;
    }
    if (c[0][0]) {                                        // blue: a note at the cursor, or none
        before(h);
        int i = ro_at(p, st.step, st.pitch);
        if (i >= 0) p->note[i] = 0;
        else if (ro_put(p, st.step, st.len, st.pitch, st.vel) >= 0) reach(p, st.step);
        else say("full: 160 notes");
        did(h, DID_CLICK, ms);
    }
    if (c[1][0]) {                                        // shift blue: the cursor to the playhead, or to the top
        st.step = running[h] ? play_unit(h) & ~(GRIDS[st.grid] - 1) : 0;
        follow();
    }
    if (c[0][1] || c[1][1]) {                             // ochre: the cursor to the next note (shift: the one before)
        int i = ro_next(p, st.step, st.pitch, c[0][1] ? 1 : -1);
        if (i >= 0) { st.step = ro_start(p->note[i]); st.pitch = ro_pitch(p->note[i]); st.follow = 0; follow(); }
        else say("no notes");
    }
    if (c[0][2]) st.follow = !st.follow;                  // grey: the view follows the playhead
    if (c[1][2]) {                                        // shift grey: the loop twice as long
        before(h);
        if (!ro_double(p)) say("8 bars at most");
        did(h, DID_DOUBLE, ms);
    }
    if (c[0][3]) pick_up(h, GRAB_NOTE);                   // red: the note under the cursor held to move
    if (c[1][3]) pick_up(h, GRAB_BAR);                    // shift red: the cursor's bar
    int li = lifts, la = lift_alls, dr = drops, sp = splits, jo = joins, u = undos, r = redos;
    if (li || la || dr || sp || jo || u || r || q_head != q_tail) put_down(ms);
    if (li || la) {                                       // an empty bar lifts nothing, and what was lifted before stays
        lifts = lifts - li;
        lift_alls = lift_alls - la;
        int bar = la ? -1 : st.step >> 5, any = 0;
        for (int i = 0; i < RO_NOTES; ++i) any |= p->note[i] && (bar < 0 || (ro_start(p->note[i]) >> 5) == bar);
        if (!any) say(la ? "nothing to lift" : "nothing in this bar");
        else {
            before(h);
            if (la) ro_copy_all(p, &st.clip);
            else ro_copy_bar(p, bar, &st.clip);
            ro_clear(p, bar);
            st.lifted = la ? 2 : 1;
            did(h, DID_LIFT, ms);
        }
    }
    if (dr) {
        drops = drops - dr;
        if (st.clip.count < 0) say("nothing lifted");
        else {
            before(h);
            if (ro_paste_bar(p, st.step >> 5, &st.clip) < st.clip.count) say("full: 160 notes");
            if (!st.clip.whole) reach(p, st.step);
            st.lifted = 0;
            did(h, DID_DROP, ms);
        }
    }
    if (sp || jo) {
        splits = splits - sp;
        joins = joins - jo;
        before(h);
        if (sp && !ro_split(p, st.step, st.pitch)) say(ro_at(p, st.step, st.pitch) < 0 ? "no note here" : "at the note's start");
        if (!sp && !ro_join(p, st.step, st.pitch)) say(ro_at(p, st.step, st.pitch) < 0 ? "no note here" : "no next note");
        did(h, DID_SPLIT, ms);
    }
    if (u) { undos = undos - u; while (u-- > 0) if (ro_undo(&history[h], p)) touched(h, ms); else { say("nothing to undo"); break; } }
    if (r) { redos = redos - r; while (r-- > 0) if (ro_redo(&history[h], p)) touched(h, ms); else { say("nothing to redo"); break; } }
    while (q_head != q_tail) {                            // keys step along by the note's length; keys together make a chord
        u32 q = queue[q_head & (QUEUE - 1)];
        q_head = q_head + 1;
        if ((q >> 8 & 1u) != h) continue;
        int chord = st.key_at && ms - st.key_at < (u32)CHORD_MS, at = chord ? st.key_step : st.step;
        st.pitch = (int)(q & 127u);
        before(h);
        if (ro_put(p, at, st.len, st.pitch, (int)(q >> 16 & 127u) ? (int)(q >> 16 & 127u) : st.vel) >= 0) reach(p, at);
        else say("full: 160 notes");
        did(h, DID_KEY, ms);
        st.key_step = at;
        st.key_at = ms ? ms : 1;
        st.step = ro_pick(at + st.len, 0, RO_STEPS - GRIDS[st.grid]);
        st.follow = 0;
        follow();
    }
    if (st.follow && running[h]) {                        // a page at a time, as the playhead leaves the view; the cursor goes along
        int at = play_unit(h);
        if (at < st.view || at >= st.view + UNITS_SHOWN) {
            int was = st.view;
            st.view = ro_pick(at & ~31, 0, RO_STEPS - UNITS_SHOWN);
            st.step = ro_pick(st.step + st.view - was, st.view, st.view + UNITS_SHOWN - GRIDS[st.grid]);
        }
    }
}


// ---------------------------------------------------------------- the painting
static int put(char* out, int at, const char* s) { while (*s) out[at++] = *s++; out[at] = 0; return at; }

static int put_num(char* out, int at, int n) {
    char d[6];
    int k = 0;
    if (n < 0) { out[at++] = '-'; n = -n; }
    do { int tens = 0; while (n >= 10) { n -= 10; ++tens; } d[k++] = (char)('0' + n); n = tens; } while (n && k < 6);
    while (k) out[at++] = d[--k];
    out[at] = 0;
    return at;
}

static int note_name(char* out, int pitch) {
    int o = 0, n = pitch;
    while (n >= 12) { n -= 12; ++o; }
    return put_num(out, put(out, 0, NOTE_NAMES[n]), o - 1);
}

static int place(char* out, int unit) {
    int bar = 0, beat = 0;
    while (unit >= RO_BAR) { unit -= RO_BAR; ++bar; }
    while (unit >= 8) { unit -= 8; ++beat; }
    int at = put_num(out, 0, bar + 1);
    out[at++] = '.';
    at = put_num(out, at, beat + 1);
    out[at++] = '.';
    return put_num(out, at, (unit >> 1) + 1);
}

// A length as the simplest fraction of a bar (1/8, 3/16), or bars and the rest (1+1/4).
static int length_text(char* out, int units) {
    int bars = units >> 5, rest = units & 31, den = 32, at = 0;
    while (rest && !(rest & 1)) { rest >>= 1; den >>= 1; }
    if (bars) at = put_num(out, 0, bars);
    if (!rest) return put(out, at, bars > 1 ? " bars" : " bar");
    if (bars) out[at++] = '+';
    at = put_num(out, at, rest);
    out[at++] = '/';
    return put_num(out, at, den);
}

static void frame_box(void* c, int x, int y, int w, int h, unsigned col) {
    op1f_paint_box(c, x, y, w, 1, col);
    op1f_paint_box(c, x, y + h - 1, w, 1, col);
    op1f_paint_box(c, x, y, 1, h, col);
    op1f_paint_box(c, x + w - 1, y, 1, h, col);
}

// A word in the ruler's right end, left of the last; answers where it begins.
static int tag(void* c, int right, const char* s, unsigned col) {
    int tw = op1f_paint_text(c, -100, -100, s, col, 1);
    op1f_paint_box(c, right - tw - 6, 0, tw + 6, TOP - 1, BLACK);
    op1f_paint_text(c, right - tw - 3, 2, s, col, 1);
    return right - tw - 6;
}

static int sounding(u32 h, int pitch) {
    if (!running[h]) return 0;
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (player[h].left[k] > 0 && player[h].pitch[k] == pitch) return 1;
    return 0;
}

static void paint(void* c, u32 h) {
    RoPattern* p = &pattern[h];
    int bars = ro_pick(p->bars, 1, RO_BARS_MOST), loop = bars * RO_BAR, playing = running[h], pos_units = play_unit(h);
    int in_view = st.step >= st.view && st.step < st.view + UNITS_SHOWN;
    char t[16];
    op1f_paint_box(c, 0, 0, PAGE_W, PAGE_H, BLACK);
    for (int r = 0; r < ROWS; ++r) {
        int pitch = st.low + ROWS - 1 - r, y = TOP + r * ROW_H, oct = 0, n = pitch;
        if (pitch > PITCH_HIGH) continue;
        while (n >= 12) { n -= 12; ++oct; }
        op1f_paint_box(c, KEYS_W, y, PAGE_W - KEYS_W, ROW_H, pitch == st.pitch ? HILITE : black(pitch) ? LANE_DARK : (oct & 1) ? LANE_A : LANE_B);
        if (loop < st.view + UNITS_SHOWN) {
            int lx = KEYS_W + (loop > st.view ? loop - st.view : 0) * UNIT_PX;
            op1f_paint_box(c, lx, y, PAGE_W - lx, ROW_H, pitch == st.pitch ? LANE_DARK : BLACK);
        }
        op1f_paint_box(c, 1, y + 1, black(pitch) ? KEYS_W - 8 : KEYS_W - 3, ROW_H - 1, sounding(h, pitch) ? PASTEL[pclass(pitch)] : black(pitch) ? BLACK_KEY : WHITE_KEY);
        if (pitch == st.pitch) op1f_paint_box(c, KEYS_W - 2, y + 1, 1, ROW_H - 1, CURSOR);
    }
    if (in_view) op1f_paint_box(c, KEYS_W + (st.step - st.view) * UNIT_PX, TOP, GRIDS[st.grid] * UNIT_PX, ROWS * ROW_H, HILITE);
    for (int u = 0; u <= UNITS_SHOWN; u += GRIDS[st.grid]) {
        int s = st.view + u;
        op1f_paint_box(c, KEYS_W + u * UNIT_PX, TOP, 1, ROWS * ROW_H, s % RO_BAR == 0 ? MID : s % 8 == 0 ? FAINT : FAINTER);
    }
    for (int u = 0; u <= UNITS_SHOWN; u += 8) {
        int s = st.view + u, x = KEYS_W + u * UNIT_PX;
        if (s % RO_BAR == 0) { put_num(t, 0, s / RO_BAR + 1); op1f_paint_box(c, x, 0, 1, TOP - 1, CURSOR); op1f_paint_text(c, x + 2, 2, t, CURSOR, 1); }
        else op1f_paint_box(c, x, TOP - 4, 1, 3, MID);
    }
    for (int r = 0; r < ROWS; ++r) {
        int pitch = st.low + ROWS - 1 - r;
        if (pitch <= PITCH_HIGH && pclass(pitch) == 0) { note_name(t, pitch); op1f_paint_text(c, 2, TOP + r * ROW_H, t, MID, 1); }
    }
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w) continue;
        int pitch = ro_pitch(w), s = ro_start(w), len = ro_len(w), r = st.low + ROWS - 1 - pitch;
        if (r < 0 || r >= ROWS || s + len <= st.view || s >= st.view + UNITS_SHOWN) continue;
        int x0 = KEYS_W + (s - st.view) * UNIT_PX + 1, x1 = KEYS_W + (s + len - st.view) * UNIT_PX - 1;
        if (x0 < KEYS_W) x0 = KEYS_W;
        if (x1 > PAGE_W - 1) x1 = PAGE_W - 1;
        int y = TOP + r * ROW_H + 1, h8 = ROW_H - 2, wide = x1 - x0;
        if (wide < 2) wide = 2;
        unsigned col = s >= loop ? MID : playing && pos_units >= s && pos_units < s + len ? FLASH : PASTEL[pclass(pitch)];
        op1f_paint_box(c, x0, y, wide, h8, s >= loop ? FAINT : DIM[pclass(pitch)]);
        int fill = (h8 * ro_vel(w) + 63) >> 7;
        if (fill < 1) fill = 1;
        op1f_paint_box(c, x0, y + h8 - fill, wide, fill, col);
        frame_box(c, x0, y, wide, h8, col);
        if (st.grab && st.grab_h == h && ro_held(&st.held, i)) frame_box(c, x0 - 1, y - 1, wide + 2, h8 + 2, CURSOR);
        if (wide > 22) {                                  // the name on a tag the row's full height, so the letters fit
            note_name(t, pitch);
            int tw = op1f_paint_text(c, -100, -100, t, col, 1);
            op1f_paint_box(c, x0, y - 1, tw + 3, ROW_H, col);
            op1f_paint_text(c, x0 + 2, y - 1, t, INK, 1);
        }
    }
    int under = ro_at(p, st.step, st.pitch);
    ro_u32 w = under >= 0 ? p->note[under] : 0;
    if (in_view) {                                        // the note under the cursor from end to end, or the one a click adds
        int from = w ? ro_start(w) : st.step, to = from + (w ? ro_len(w) : st.len);
        if (from < st.view) from = st.view;
        int cx = KEYS_W + (from - st.view) * UNIT_PX, cw = (to - from) * UNIT_PX;
        if (cx + cw > PAGE_W) cw = PAGE_W - cx;
        frame_box(c, cx, TOP + (st.low + ROWS - 1 - st.pitch) * ROW_H, cw, ROW_H, CURSOR);
    }
    if (playing) {
        int x = KEYS_W + ((player[h].pos * UNIT_PX * 5462) >> 16) - st.view * UNIT_PX;   // pos x 7 / 12, without a division
        if (x >= KEYS_W && x < PAGE_W) op1f_paint_box(c, x, TOP, 1, ROWS * ROW_H, PLAY);
    }
    if (loop > st.view && loop < st.view + UNITS_SHOWN) op1f_paint_box(c, KEYS_W + (loop - st.view) * UNIT_PX, TOP, 1, ROWS * ROW_H, KNOB[3]);
    int right = tag(c, PAGE_W, h ? "drum" : "synth", MID);
    if (st.follow) right = tag(c, right, "follow", PLAY);
    if (st.grab) right = tag(c, right, st.grab == GRAB_NOTE ? "grab" : st.grab == GRAB_BAR ? "grab bar" : "grab all", CURSOR);
    if (st.lifted) right = tag(c, right, st.lifted > 1 ? "lifted all" : "lifted", CURSOR);
    if (st.said && st.ms - st.said_at < (u32)SAY_MS) tag(c, right, st.said, FLASH);
    op1f_paint_box(c, 0, GRID_B, PAGE_W, 1, FAINT);
    static const char* const NAMES[2][KNOBS] = {{"time", "pitch", "length", "velocity"}, {"scroll", "octave", "grid", "bars"}};
    for (int k = 0; k < KNOBS; ++k) {
        int x = 8 + k * 118;
        char v[16];
        v[0] = 0;
        op1f_paint_box(c, x, GRID_B + 6, 7, 7, KNOB[k]);
        op1f_paint_text(c, x + 12, GRID_B + 6, NAMES[st.shift][k], MID, 1);
        if (!st.shift) {
            if (k == 0) place(v, st.step);
            if (k == 1) note_name(v, st.pitch);
            if (k == 2) length_text(v, w ? ro_len(w) : st.len);
            if (k == 3) put_num(v, 0, w ? ro_vel(w) : st.vel);
        } else {
            if (k == 0) place(v, st.view);
            if (k == 1) { int at = note_name(v, st.low); v[at++] = '-'; note_name(v + at, ro_pick(st.low + ROWS - 1, 0, PITCH_HIGH)); }
            if (k == 2) put(v, 0, GRID_NAME[st.grid]);
            if (k == 3) put(v, put_num(v, 0, bars), bars > 1 ? " bars" : " bar");
        }
        op1f_paint_text(c, x + 12, GRID_B + 16, v, !st.shift && k >= 2 && !w ? MID : LINE, 2);   // dim: the next note's, not one here
    }
    for (int b = 0; b < RO_BARS_MOST; ++b) op1f_paint_box(c, MAP_X + b * MAP_BAR + 1, MAP_Y, MAP_BAR - 2, MAP_H, b < bars ? FAINT : FAINTER);
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i]) op1f_paint_box(c, MAP_X + ((ro_start(p->note[i]) * 29) >> 4), MAP_Y + 1, 2, MAP_H - 2, PASTEL[pclass(ro_pitch(p->note[i]))]);
    frame_box(c, MAP_X + ((st.view * 29) >> 4), MAP_Y - 2, (UNITS_SHOWN * 29) >> 4, MAP_H + 4, CURSOR);   // 8 bars in 464 px: 29/16 a 32nd
    if (playing) op1f_paint_box(c, MAP_X + ((pos_units * 29) >> 4), MAP_Y - 2, 1, MAP_H + 4, PLAY);
}

extern "C" void roll_frame(const Op1fFrame* now) OP1F_NAMED("roll_frame");
extern "C" void roll_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!st.started) {
        st.started = 1;
        st.pitch = 60;
        st.low = 48;
        st.grid = 1;
        st.len = 2;
        st.vel = 100;
        st.clip.count = -1;
        reload = 1;
    }
    if (reload) {
        reload = 0;
        for (u32 h = 0; h < (u32)HOSTS; ++h) { load(h); history[h].nu = history[h].nr = 0; }
        st.grab = GRAB_NONE;
    }
    if (!st.stood) {
        if (op1f_page_stand_in(&op1f_card_roll, ASK, 0)) st.stood = 1;
        else if (!st.refusal_said) {
            st.refusal_said = 1;
            op1f_log(2, LOG_FILE, 2, "roll: the base did not take its page; the sequencer's screen shows the base's blank page");
        }
    }
    u32 h = shown_where & 1u, up = now->page == &op1f_card_roll && (shown_how & (u32)OP1F_SHOWN_UP);
    st.shift = now->shift ? 1u : 0u;
    st.ms = now->ms;
    if (up) edit(h, now->ms);
    else {
        put_down(now->ms);
        for (int k = 0; k < KNOBS; ++k) turned[0][k] = turned[1][k] = clicked[0][k] = clicked[1][k] = 0;
        lifts = lift_alls = drops = splits = joins = undos = redos = 0;
        q_head = q_tail;
    }
    for (u32 k = 0; k < (u32)HOSTS; ++k) save(k, now->ms, now->disk);
    if (up && now->canvas) paint(now->canvas, h);
}
