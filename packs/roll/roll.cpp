#include "build_r6e_card.h"
#include "roll_core.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_roll OP1F_NAMED("op1f_card_roll");

enum { HOSTS = 2, ASK = 0, KNOBS = 4, KEYS = 24, ZOOMS = 3, CLICK_FIRST = 54, QUEUE = 32, SETTLE_MS = 1000, KEY_LIFT = 10, KEY_DROP = 11, KEY_SPLIT = 12, KEY_LEFT = 36, KEY_RIGHT = 37, KEY_REC = 33, KEY_PLAY = 34, KEY_STOP = 35, KEY_HELP = 0, KEY_CHOOSE = 6, KEY_UNDO = 7, KEY_T3 = 8, KEY_T4 = 9 };
// The knobs' layers: the notes, the feel (T3) and the files (T4).
enum { LAYER_NOTES, LAYER_FEEL, LAYER_FILE };   // the scissors are key 12 (seen on a unit)
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, TICK_LEVEL_5 = 32, KEY_LEVEL_5 = 32 };
// The page: piano keys down the left, a ruler on top, 24 rows of 7 px (two octaves from a C), 64 32nds of 7 px (two
// bars), the knobs below and a strip of all eight bars at the bottom.
enum { KEYS_W = 22, TOP = 11, ROW_H = 7, ROWS = 24, UNIT_PX = 7, UNITS_SHOWN = 64, GRID_B = TOP + ROWS * ROW_H, PAGE_W = 480, PAGE_H = 224 };
enum { MAP_X = 8, MAP_Y = 214, MAP_H = 6, MAP_BAR = 58, SAY_MS = 1500, CHORD_MS = 60 };
enum { PITCH_LOW = 0, PITCH_HIGH = 127 };
// What changes a pattern, for the history: kinds from RO_JOINS up join a run of the same kind.
enum { DID_CLICK = 1, DID_GRAB = 2, DID_KEY = 3, DID_DROP = 4, DID_LIFT = 5, DID_SPLIT = 6, DID_DOUBLE = 7, DID_RECORD = 8, DID_EVEN = 9, DID_VARY = 10, DID_SNAP = 11, DID_IMPORT = 12, DID_LENGTH = RO_JOINS, DID_VELOCITY, DID_BARS, DID_FEEL };
// A key on the page: one to step in at the cursor, or the down and up of one recorded at the playhead.
enum { KEY_STEP, KEY_REC_DOWN, KEY_REC_UP };
// Recording with the tape stopped: a bar counted in, then the loop plays on the unit's own clock (96 pulses a beat).
// Roll's own clock, with the tape stopped: a bar counted in (REC), or straight from the top (PLAY), then the loop.
enum { OWN_OFF, OWN_COUNT, OWN_PLAY, OWN_GO, COUNT_IN = 384, CLOCK_GONE_MS = 150, BEAT = 96, GAP_MS = 100, LATE_MOST = 24 };
// The click: a decaying square, the bar's first beat higher and louder (Q1.31 levels, half periods in samples).
enum { BLOCK_LEVEL_6 = 36, FRAMES = 64, CLICK_LOUD = 1 << 28, CLICK_SOFT = 1 << 27, CLICK_END = 1 << 21, CLICK_HIGH = 11, CLICK_LOW = 15 };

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
static const unsigned ROW_ON = C(0x2a, 0x22, 0x19);
static const unsigned CURSOR = C(0xa9, 0xcf, 0xf2), PLAY = C(0xf7, 0xbe, 0x9e), FLASH = C(0xff, 0xf8, 0xee), WHITE_KEY = C(0xc8, 0xc9, 0xcb), BLACK_KEY = C(0x26, 0x29, 0x2d);
static const unsigned KNOB[KNOBS] = {C(0x3c, 0x60, 0x87), C(0x8a, 0x65, 0x3c), C(0xa2, 0xa4, 0xa6), C(0xe5, 0x28, 0x17)};
#undef C

static RoPattern pattern[HOSTS];
static RoPlayer player[HOSTS];
static volatile u32 running[HOSTS], ticking;              // the instrument's pattern plays; the tape (or MIDI clock) runs
static volatile u32 shown_where, shown_how, reload;
static volatile int turned[2][KNOBS], clicked[2][KNOBS];  // the knobs' steps and clicks, by layer, since the frame took them
// Lift lifts the cursor's bar out (shift: the whole pattern), Drop drops it back over the cursor's bar, the scissors split
// the note under the cursor (shift: join it with the next).
static volatile int lifts, lift_alls, drops, splits, joins, undos, redos, arms;
// T1 chooses the note under the cursor when it comes up untouched, shift + T1 the bar, and held, blue and ochre move
// the chosen notes; T2 undoes (shift: redoes); T3 and T4 turn the feel and file layers on and off; shift + the arrows
// move the cursor a bar; help held shows the controls.
static volatile int moves[3], reshapes[2], t1_taps, t1_bars, t1_drops, layer_taps[2], bar_moves, rec_flips;
static volatile u32 t1_down, t1_turned, help_held, rec_on, plays, stops, play_ours, stop_ours;
static volatile u32 print_arm, printing, us_seen;         // one take printed: armed, then 1 while it plays and 2 after
static volatile int print_left;
static volatile u32 own[HOSTS], own_pulses[HOSTS], ticks;   // ticks: a count the frame watches, to see the clock stop
static volatile u32 click_on = 1, click_due, beat_pulse, beat_n, click_flips;
static int click_amp, click_phase, click_half;           // the click as it sounds, on the audio thread

// Counts the beats from a start; a beat's first pulse asks the sound stage for a click (2: the bar's first, accented).
static void count_beat(u32 h, int start) {
    if (start) beat_pulse = beat_n = 0;
    if (!beat_pulse && click_on && (own[h] == (u32)OWN_COUNT || (own[h] && rec_on))) click_due = beat_n ? 1u : 2u;   // counting in and recording; with the tape running, the unit's own metronome clicks
    beat_pulse = beat_pulse + 1;
    if (beat_pulse == (u32)BEAT) { beat_pulse = 0; beat_n = (beat_n + 1) & 3u; }
}

static int add_held(int a, int b) {                       // a sum held at full scale
    int s = (int)((u32)a + (u32)b);
    if ((~(a ^ b) & (a ^ s)) < 0) s = a < 0 ? (int)0x80000000 : 0x7fffffff;
    return s;
}

extern "C" void roll_process(const Op1fBlock* now) OP1F_NAMED("roll_process");
extern "C" void roll_process(const Op1fBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_6) return;
    u32 due = click_due;
    if (due) {
        click_due = 0;
        click_amp = due == 2u ? CLICK_LOUD : CLICK_SOFT;
        click_half = due == 2u ? CLICK_HIGH : CLICK_LOW;
        click_phase = 0;
    }
    if (!click_amp) return;
    int* left = now->left;
    int* right = now->right;
    u32 frames = now->frames > (u32)FRAMES ? (u32)FRAMES : now->frames;
    for (u32 i = 0; i < frames; ++i) {
        int c = click_phase < click_half ? click_amp : -click_amp;
        if (++click_phase >= click_half << 1) click_phase = 0;
        left[i] = add_held(left[i], c);
        right[i] = add_held(right[i], c);
        click_amp -= click_amp >> 8;
    }
    if (click_amp < CLICK_END) click_amp = 0;
}
static RoHistory history[HOSTS];
static volatile unsigned char once[HOSTS][RO_NOTES];     // a note just recorded ahead of the playhead, passed over once
static u32 last_pulse, last_count, last_ms;              // the tick's own
static volatile u32 queue_a[QUEUE], queue_b[QUEUE], q_head, q_tail;   // keys played on the page: what | host << 2 | key << 3 | note << 8 | velocity << 16, and the playhead's pulse
static volatile u32 taken[HOSTS][KEYS];                  // the note a key taken to record plays, plus one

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
    for (int i = 0; i < RO_NOTES; ++i) once[h][i] = 0;
    running[h] = 0;
}

static void one_pulse(u32 h, u32 clock, u32 jumped) {
    if (clock == (u32)OP1F_CLOCK_OWN) {                   // the tape stopped: the patterns rest, but for a recording of roll's own
        ticking = 0;
        if (!own[h]) { rest(h); return; }
        if (own[h] == (u32)OWN_GO) own_pulses[h] = COUNT_IN - 1;   // PLAY: no count-in
        if (own[h] == (u32)OWN_COUNT || own[h] == (u32)OWN_GO) {
            own_pulses[h] = own_pulses[h] + 1;
            count_beat(h, own_pulses[h] == 1u || own[h] == (u32)OWN_GO);
            if (own_pulses[h] < (u32)COUNT_IN) return;
            rest(h);
            player[h].pos = 0;
            running[h] = 1;
            own[h] = OWN_PLAY;
        }
        else count_beat(h, 0);
        ro_pulse(&player[h], &pattern[h], emit, 0, once[h]);
        return;
    }
    own[0] = own[1] = OWN_OFF;                            // the tape leads
    int start = jumped || !ticking;
    if (start) {                                          // the tape starts, or set its count back: both from the top
        rest(h);
        player[0].pos = player[1].pos = (int)last_pulse;
        ticking = 1;
        printing = print_arm ? 1u : 0u;                  // a print plays the loop once from here, then rests
        print_arm = 0;
        print_left = ro_loop(&pattern[h]) - player[h].pos;
    }
    count_beat(h, start);
    if (!running[h]) { rest(h); running[h] = 1; }         // back on this instrument, in its place
    if (printing == 1u && --print_left < 0) { printing = 2; ro_hush(&player[h], emit, 0); }
    if (printing == 2u) ro_skip(&player[h], &pattern[h]);
    else ro_pulse(&player[h], &pattern[h], emit, 0, once[h]);
    ro_skip(&player[h ^ 1u], &pattern[h ^ 1u]);
}

// Pulses the clock skipped are played late, up to a quarter of a beat of them. A tick more than 100 ms and more than an
// eighth after the last (the unit was busy) ends what sounds first, so nothing hangs over the gap.
extern "C" void roll_tick(const Op1fTick* now) OP1F_NAMED("roll_tick");
extern "C" void roll_tick(const Op1fTick* now) {
    if (now->bytes < (u32)TICK_LEVEL_5 || now->host >= (u32)HOSTS) return;
    u32 h = now->host, ms = op1f_ms(), pulse = now->pulse > 47u ? 47u : now->pulse, gone = 1;
    if (ticks && !now->jumped) {
        u32 d = pulse != last_pulse ? (pulse > last_pulse ? pulse - last_pulse : pulse + 48u - last_pulse) : now->count - last_count;
        if (d >= 1u && d <= (u32)LATE_MOST) gone = d;
        u32 gap = ms - last_ms, us = now->us > 20000000u ? 20000000u : now->us;
        if (gap > 1000000u) gap = 1000000u;
        if (ticking && now->clock != (u32)OP1F_CLOCK_OWN && gap > (u32)GAP_MS && gap * 1000u > 48u * us && running[h]) ro_hush(&player[h], emit, 0);
    }
    ticks = ticks + 1;
    last_pulse = pulse;
    last_count = now->count;
    last_ms = ms;
    if (now->us) us_seen = now->us;
    for (u32 i = 0; i < gone; ++i) one_pulse(h, now->clock, i == 0 && now->jumped);
}

// The base ends what the pack left sounding once `run` is back, so a stop only says so: the tick forgets the notes.
extern "C" void roll_run(unsigned host, unsigned how) OP1F_NAMED("roll_run");
extern "C" void roll_run(unsigned host, unsigned how) {
    if (host < (u32)HOSTS && how == (u32)OP1F_RUN_STOP) running[host] = own[host] = rec_on = 0;
}

extern "C" int roll_playing(unsigned host) OP1F_NAMED("roll_playing");
extern "C" int roll_playing(unsigned host) { return host < (u32)HOSTS && running[host]; }

static void queue_key(u32 a, u32 b) {
    u32 t = q_tail;
    if (t - q_head >= (u32)QUEUE) return;
    queue_a[t & (QUEUE - 1)] = a;
    queue_b[t & (QUEUE - 1)] = b;
    q_tail = t + 1;
}

// On its page shift + a key (or a note from a MIDI keyboard) drops the note at the cursor, and it sounds as usual. While
// roll records, it takes the key and plays it itself, to hear how long it is held, and it lands at the playhead.
extern "C" int roll_key(const Op1fKey* e) OP1F_NAMED("roll_key");
extern "C" int roll_key(const Op1fKey* e) {
    if (e->bytes < (u32)KEY_LEVEL_5 || e->host >= (u32)HOSTS) return 0;
    u32 h = e->host;
    if (e->what == (u32)OP1F_UP) {
        if (e->key < 0 || e->key >= KEYS || !taken[h][e->key]) return 0;
        op1f_note_off(&op1f_card_roll, taken[h][e->key] - 1, 0);
        taken[h][e->key] = 0;
        queue_key((u32)KEY_REC_UP | h << 2 | (u32)e->key << 3, (u32)player[h].pos);
        return 0;
    }
    if (e->what != (u32)OP1F_DOWN || e->note > 127u) return 0;
    if (!(shown_how & (u32)OP1F_SHOWN_UP) || shown_where != h) return 0;
    u32 vel = e->velocity & 127u, a = h << 2 | e->note << 8 | vel << 16;
    if (own[h] == (u32)OWN_COUNT) return 0;               // counting in: keys only sound
    if (!running[h] || !rec_on || e->key < 0 || e->key >= KEYS) {
        if (e->shift) queue_key((u32)KEY_STEP | a, 0);    // shift + a key steps it in; a key alone only plays
        return 0;
    }
    if (!op1f_note_on(&op1f_card_roll, e->note, vel ? vel : 100u, 0)) {   // the pattern plays it already: begun again
        op1f_note_off(&op1f_card_roll, e->note, 0);
        op1f_note_on(&op1f_card_roll, e->note, vel ? vel : 100u, 0);
    }
    taken[h][e->key] = e->note + 1;
    queue_key((u32)KEY_REC_DOWN | a | (u32)e->key << 3, (u32)player[h].pos);
    return 1;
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
        if (t1_down) {                                    // T1 held: blue and ochre (shift: octaves) move the chosen notes, grey and red reshape them
            u32 m = e->key == 1u && e->shift ? 2u : e->key;
            if (e->key >= 2u) reshapes[e->key - 2u] = reshapes[e->key - 2u] + tick;
            else moves[m] = moves[m] + tick;
            t1_turned = 1;
            return 1;
        }
        turned[e->shift ? 1 : 0][e->key] = turned[e->shift ? 1 : 0][e->key] + tick;
        return 1;
    }
    u32 down = e->what == (u32)OP1F_DOWN, shifted = e->what == (u32)OP1F_DOWN_SHIFT, up = e->what == (u32)OP1F_UP;
    if (e->key == (u32)KEY_HELP) {                        // seen, and left to the base
        if (down || shifted) help_held = 1;
        if (up) help_held = 0;
        return 0;
    }
    if (e->key == (u32)KEY_UNDO) {
        if (down) undos = undos + 1;
        if (shifted) redos = redos + 1;
        return 1;
    }
    if (e->key == (u32)KEY_CHOOSE) {
        if (down) { t1_turned = 0; t1_down = 1; }
        if (shifted) t1_bars = t1_bars + 1;
        if (up && t1_down) {
            t1_down = 0;
            if (t1_turned) t1_drops = t1_drops + 1;
            else t1_taps = t1_taps + 1;
        }
        return 1;
    }
    if (e->key == (u32)KEY_T3 || e->key == (u32)KEY_T4) {
        if (down || shifted) layer_taps[e->key - KEY_T3] = layer_taps[e->key - KEY_T3] + 1;
        return 1;
    }
    if (e->key == (u32)KEY_LIFT || e->key == (u32)KEY_DROP || e->key == (u32)KEY_SPLIT) {
        if (e->key == (u32)KEY_LIFT && down) lifts = lifts + 1;
        if (e->key == (u32)KEY_LIFT && shifted) lift_alls = lift_alls + 1;
        if (e->key == (u32)KEY_DROP && down) drops = drops + 1;
        if (e->key == (u32)KEY_SPLIT && down) splits = splits + 1;
        if (e->key == (u32)KEY_SPLIT && shifted) joins = joins + 1;
        return 1;
    }
    if (e->key == (u32)KEY_PLAY || e->key == (u32)KEY_STOP) {   // with the tape stopped, roll's own; else the tape's
        u32 mine = own[shown_where & 1u] != (u32)OWN_OFF;
        if (e->key == (u32)KEY_PLAY && (down || shifted)) play_ours = !ticking;
        if (e->key == (u32)KEY_STOP && (down || shifted)) stop_ours = mine;
        u32 ours = e->key == (u32)KEY_PLAY ? play_ours : stop_ours;
        if (ours && (down || shifted)) {
            if (e->key == (u32)KEY_PLAY) plays = plays + 1;
            else stops = stops + 1;
        }
        return (int)ours;
    }
    if (e->key == (u32)KEY_REC) {                         // a stopped tape: a take of roll's own; while anything plays, recording on or off
        if (down && (ticking || own[shown_where & 1u] == (u32)OWN_PLAY)) rec_flips = rec_flips + 1;
        else if (down) arms = arms + 1;
        if (shifted) click_flips = click_flips + 1;
        return 1;
    }
    if (shifted && (e->key == (u32)KEY_LEFT || e->key == (u32)KEY_RIGHT)) {
        bar_moves = bar_moves + (e->key == (u32)KEY_LEFT ? -1 : 1);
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
    u32 started, shift, stood, refusal_said, layer, disk, seed, dirty[HOSTS], dirty_at[HOSTS], too_large_said, follow, grab, sel_h, take, take_h, ticks_seen, ticked_at, ms, said_at, key_at;
    int step, pitch, view, low, grid, len, vel, zoom, lifted, key_step, files, file, tab, ask, ask_yes, looks, look_dirty, cut;
    char names[640], said_text[24], file_name[16];
    const char* name_at[24];
    int rec_at[KEYS], rec_note[KEYS], rec_vel[KEYS];
    const char* said;
    RoClip clip;
    RoSnap before, grabbed_from, take_from;
    RoGrab sel;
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

static int shown() { return UNITS_SHOWN << st.zoom; }

// Keeps the cursor in view: the view moves a bar at a time, and an octave at a time so it always starts on a C.
static void follow() {
    if (st.step < st.view) st.view = st.step & ~31;
    if (st.step >= st.view + shown()) st.view = (st.step & ~31) - (shown() - RO_BAR);
    st.view = ro_pick(st.view, 0, RO_STEPS - shown());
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

// Pulses to the nearest step of the grid `g` (pulses / 6 in half steps, without a division).
static int on_grid(int pulses, int g) { return ((((pulses * 10924) >> 16) + g) >> 1) & ~(g - 1); }

// A take, from the first note recorded to the tape's stop or another edit, is one step of the history.
static void end_take(u32 ms) {
    if (!st.take) return;
    st.take = 0;
    ro_remember(&history[st.take_h], &st.take_from, &pattern[st.take_h], DID_RECORD, ms);
}

static void before(u32 h) {
    end_take(st.ms);
    ro_snap(&st.before, &pattern[h]);
}

static void did(u32 h, int kind, u32 ms) {
    if (ro_remember(&history[h], &st.before, &pattern[h], kind, ms)) touched(h, ms);
}

static void pick_up(u32 h) {
    end_take(st.ms);
    ro_snap(&st.grabbed_from, &pattern[h]);
    st.grab = 1;
}

// The selection is put down where it lies, as one step of the history, and stays chosen.
static void put_down(u32 ms) {
    if (!st.grab) return;
    u32 h = st.sel_h;
    reach(&pattern[h], ro_settle(&pattern[h], &st.sel));
    ro_let_gone_go(&pattern[h], &st.sel);
    if (ro_remember(&history[h], &st.grabbed_from, &pattern[h], DID_GRAB, ms)) touched(h, ms);
    st.grab = 0;
}

static void record(u32 h, int k, int up, u32 ms) {
    RoPattern* p = &pattern[h];
    int g = GRIDS[st.grid], held = up - st.rec_at[k];
    if (held < 0) held += ro_loop(p);
    int s = on_grid(st.rec_at[k], g), len = on_grid(held, g), loop = ro_pick(p->bars, 1, RO_BARS_MOST) * RO_BAR;
    if (s >= loop) s -= loop;
    if (len < g) len = g;
    put_down(ms);
    if (st.take && st.take_h != h) end_take(ms);
    if (!st.take) { ro_snap(&st.take_from, p); st.take = 1; st.take_h = h; }
    int lp = ro_loop(p), off = st.rec_at[k] - s * RO_UNIT;   // how far from its step it was played
    if (off > lp >> 1) off -= lp;
    if (off < -(lp >> 1)) off += lp;
    int i = ro_put(p, s, len, st.rec_note[k] - 1, st.rec_vel[k] ? st.rec_vel[k] : st.vel, off);
    if (i >= 0) {
        int ahead = ro_when(p, p->note[i], p->off[i]) - st.rec_at[k], passed = player[h].pos - st.rec_at[k];   // plays after the key's down, and not reached yet
        while (ahead < 0) ahead += lp;
        while (ahead >= lp) ahead -= lp;
        if (passed < 0) passed += lp;
        if (ahead > 0 && ahead <= g * (RO_UNIT >> 1) && passed < ahead) once[h][i] = 1;
        touched(h, ms);
    }
    else say("full: 160 notes");
    st.rec_note[k] = 0;
}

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

// ---------------------------------------------------------------- .mid files in roll's folder
enum { MID_ROOM = 8192, EVENTS = RO_NOTES * 2, FOLDER = 0 };
static unsigned char mid[MID_ROOM];
static u32 ev_at[EVENTS], ev_what[EVENTS];

static u32 udiv(u32 n, u32 d) {                           // n / d without a division
    u32 q = 0, r = 0;
    for (int b = 31; b >= 0; --b) {
        r = r << 1 | (n >> b & 1u);
        if (r >= d) { r -= d; q |= 1u << b; }
    }
    return q;
}

static int is_mid(const char* n) {
    int k = 0;
    while (n[k]) ++k;
    return k > 4 && n[k - 4] == '.' && (n[k - 3] | 32) == 'm' && (n[k - 2] | 32) == 'i' && (n[k - 1] | 32) == 'd';
}

// The file screen's tabs. Save's list starts with a new file, print's is off and on.
enum { TAB_LOAD, TAB_SAVE, TAB_DELETE, TAB_PRINT, TABS };
static int file_rows() { return st.tab == TAB_PRINT ? 2 : st.files + (st.tab == TAB_SAVE); }
static int last_row() { int n = file_rows(); return n ? n - 1 : 0; }
static int row_file() { int f = st.file - (st.tab == TAB_SAVE); return st.tab != TAB_PRINT && f >= 0 && f < st.files ? f : -1; }

static void list_files() {
    st.files = 0;
    int got = op1f_list(&op1f_card_roll, FOLDER, st.names, sizeof st.names);
    for (int i = 0, at = 0; i < got && st.files < 24; ++i) {
        const char* n = st.names + at;
        while (st.names[at]) ++at;
        ++at;
        if (is_mid(n)) st.name_at[st.files++] = n;
    }
    st.file = ro_pick(st.file, 0, last_row());
    st.look_dirty = 1;
}

static int put_var(unsigned char* o, int at, u32 v) {     // a MIDI variable-length number
    unsigned char b[5];
    int k = 0;
    do { b[k++] = (unsigned char)(v & 127u); v >>= 7; } while (v && k < 5);
    while (k > 1) o[at++] = (unsigned char)(b[--k] | 128u);
    o[at++] = b[0];
    return at;
}

static int put_word(unsigned char* o, int at, u32 v, int bytes) {
    while (bytes--) o[at++] = (unsigned char)(v >> (bytes * 8));
    return at;
}

// The loop as it plays, feel and swing in, as a type 0 file of 96 pulses a beat, channel 1, at the tape's tempo.
static void export_file(u32 h, const char* over) {
    if (st.disk) { say("disk mode is open"); return; }
    RoPattern* p = &pattern[h];
    int loop = ro_loop(p), steps = ro_pick(p->bars, 1, RO_BARS_MOST) * RO_BAR, n = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || ro_start(w) >= steps) continue;
        int at = ro_when(p, w, p->off[i]);
        if (at < 0) at = 0;
        if (at >= loop) at = loop - 1;
        int end = at + ro_len(w) * RO_UNIT;
        ev_at[n] = (u32)end; ev_what[n++] = (u32)ro_pitch(w);                     // an end sorts before a start at one time
        ev_at[n] = (u32)at; ev_what[n++] = 0x100u | (u32)ro_pitch(w) << 0 | (u32)ro_vel(w) << 9;
    }
    for (int i = 1; i < n; ++i)
        for (int k = i; k > 0 && (ev_at[k - 1] > ev_at[k] || (ev_at[k - 1] == ev_at[k] && ev_what[k - 1] > ev_what[k])); --k) {
            u32 t = ev_at[k]; ev_at[k] = ev_at[k - 1]; ev_at[k - 1] = t;
            t = ev_what[k]; ev_what[k] = ev_what[k - 1]; ev_what[k - 1] = t;
        }
    static const unsigned char head[] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 0};
    int at = 0;
    for (u32 i = 0; i < sizeof head; ++i) mid[at++] = head[i];
    u32 tempo = (us_seen ? us_seen : 5208u) * 96u, last = 0;
    mid[at++] = 0; mid[at++] = 0xff; mid[at++] = 0x51; mid[at++] = 3;
    at = put_word(mid, at, tempo, 3);
    for (int i = 0; i < n; ++i) {
        at = put_var(mid, at, ev_at[i] - last);
        last = ev_at[i];
        u32 w = ev_what[i];
        mid[at++] = w & 0x100u ? 0x90 : 0x80;
        mid[at++] = (unsigned char)(w & 127u);
        mid[at++] = w & 0x100u ? (unsigned char)(w >> 9 & 127u) : 64;
    }
    at = put_var(mid, at, (u32)loop > last ? (u32)loop - last : 0u);
    mid[at++] = 0xff; mid[at++] = 0x2f; mid[at++] = 0;
    put_word(mid, 18, (u32)(at - 22), 4);
    if (over) {
        say(op1f_write(&op1f_card_roll, FOLDER, over, mid, (unsigned)at) == at ? "overwritten" : "not saved");
        list_files();
        return;
    }
    list_files();
    for (int k = 1; k < 100; ++k) {                       // the first free name: synth 01.mid
        int t = put(st.file_name, 0, h ? "drum " : "synth ");
        st.file_name[t++] = (char)('0' + udiv((u32)k, 10u));
        st.file_name[t++] = (char)('0' + (u32)k - 10u * udiv((u32)k, 10u));
        put(st.file_name, t, ".mid");
        int taken = 0;
        for (int f = 0; f < st.files && !taken; ++f) {
            const char* a = st.name_at[f];
            const char* b = st.file_name;
            while (*a && *a == *b) { ++a; ++b; }
            taken = *a == *b;
        }
        if (taken) continue;
        int answer = op1f_write(&op1f_card_roll, FOLDER, st.file_name, mid, (unsigned)at);
        say(answer == at ? "saved" : "not saved");
        list_files();
        for (int f = 0; f < st.files; ++f) {
            const char* a = st.name_at[f];
            const char* b = st.file_name;
            while (*a && *a == *b) { ++a; ++b; }
            if (*a == *b) st.file = f + (st.tab == TAB_SAVE);
        }
        st.look_dirty = 1;
        return;
    }
    say("100 files: make room");
}

static u32 get_word(const unsigned char* b, int at, int bytes) {
    u32 v = 0;
    while (bytes--) v = v << 8 | b[at++];
    return v;
}

// A file's notes, every track and channel: each onto its 32nd with how far off it was played; the loop as many bars as
// reach its last note. Answers the notes, or less than 0 (MID_WRONG says why); st.cut says what was left out.
static RoPattern look;
static const char* const MID_WRONG[] = {"the file is too large", "not a .mid file", "timing not in beats"};
static int read_mid(const char* name, RoPattern* p) {
    int got = op1f_read(&op1f_card_roll, FOLDER, name, mid, MID_ROOM);
    if (got == OP1F_TOO_LARGE) return -1;
    if (got < 14 || mid[0] != 'M' || mid[1] != 'T' || mid[2] != 'h' || mid[3] != 'd') return -2;
    u32 div = get_word(mid, 12, 2);
    if (!div || div & 0x8000u) return -3;
    ro_clear(p, -1);
    st.cut = 0;
    int at = 8 + (int)get_word(mid, 4, 4), notes = 0, last = 0;
    static u32 began[128];
    while (at + 8 <= got) {
        u32 size = get_word(mid, at + 4, 4);
        int end = at + 8 + (int)size, track = mid[at] == 'M' && mid[at + 1] == 'T' && mid[at + 2] == 'r' && mid[at + 3] == 'k';
        if (end > got) end = got;
        at += 8;
        u32 t = 0, status = 0;
        for (int k = 0; k < 128; ++k) began[k] = 0xffffffffu;
        while (track && at < end) {
            u32 d = 0;
            for (int k = 0; k < 4 && at < end; ++k) { u32 b = mid[at++]; d = d << 7 | (b & 127u); if (!(b & 128u)) break; }
            t += d;
            if (t > 0x1000000u) t = 0x1000000u;
            u32 b = at < end ? mid[at] : 0;
            if (b & 0x80u) { status = b; ++at; }
            if (status == 0xffu || status == 0xf0u || status == 0xf7u) {   // a meta event or sysex: passed over
                if (status == 0xffu) ++at;
                u32 len = 0;
                for (int k = 0; k < 4 && at < end; ++k) { u32 c = mid[at++]; len = len << 7 | (c & 127u); if (!(c & 128u)) break; }
                at += (int)len;
                status = 0;
                continue;
            }
            u32 kind = status & 0xf0u, a = at < end ? mid[at] & 127u : 0, v = at + 1 < end ? mid[at + 1] & 127u : 0;
            at += kind == 0xc0u || kind == 0xd0u ? 1 : 2;
            if (!kind) break;
            u32 pulse = udiv(t * 96u, div);
            if (pulse > 0x1ffffffu) pulse = 0x1ffffffu;
            if (kind == 0x90u && v) {
                if (began[a] == 0xffffffffu) began[a] = pulse | v << 25;
            } else if ((kind == 0x80u || kind == 0x90u) && began[a] != 0xffffffffu) {
                u32 from = began[a] & 0x1ffffffu, vel = began[a] >> 25;
                began[a] = 0xffffffffu;
                u32 s = udiv(from + 6u, 12u), len = udiv(pulse - from + 6u, 12u);
                if (s >= (u32)RO_STEPS) { st.cut |= 1; continue; }
                if (ro_put(p, (int)s, len ? (int)len : 1, (int)a, (int)vel, (int)from - (int)s * RO_UNIT) >= 0) {
                    ++notes;
                    if ((int)s > last) last = (int)s;
                } else st.cut |= 2;
            }
        }
        at = end;
    }
    p->bars = ro_pick((last >> 5) + 1, 1, RO_BARS_MOST);
    return notes;
}

// A file in place of the pattern, undone as one step.
static int import_file(u32 h, u32 ms, const char* name) {
    if (st.disk) { say("disk mode is open"); return 0; }
    int notes = read_mid(name, &look);
    st.looks = notes;
    if (notes < 0) { say(MID_WRONG[-notes - 1]); return 0; }
    RoPattern* p = &pattern[h];
    before(h);
    for (int i = 0; i < RO_NOTES; ++i) { p->note[i] = look.note[i]; p->off[i] = look.off[i]; }
    p->bars = look.bars;
    ro_let_all_go(&st.sel);
    did(h, DID_IMPORT, ms);
    put(st.said_text, put_num(st.said_text, 0, notes), notes == 1 ? " note" : " notes");
    say(!notes ? "no notes in the file" : st.cut & 1 ? "first 8 bars" : st.cut ? "full: 160 notes" : st.said_text);
    return 1;
}

// The ochre click on the file screen: the tab's action on the chosen row; overwrite and delete ask first.
static void file_act(u32 h, u32 ms) {
    int f = row_file();
    if (st.ask) {
        st.ask = 0;
        if (!st.ask_yes || f < 0) return;
        if (st.tab == TAB_SAVE) { export_file(h, st.name_at[f]); return; }
        if (st.disk) { say("disk mode is open"); return; }
        say(op1f_remove(&op1f_card_roll, FOLDER, st.name_at[f]) == 0 ? "deleted" : "not deleted");
        list_files();
        return;
    }
    if (st.tab == TAB_PRINT) { print_arm = st.file ? 1u : 0u; say(print_arm ? "the next take prints" : "no print"); return; }
    if (st.tab == TAB_SAVE && f < 0) { export_file(h, 0); return; }
    if (f < 0) { say("no .mid files"); return; }
    if (st.tab == TAB_LOAD) {                             // loaded: straight back to the roll, at its top
        if (!import_file(h, ms, st.name_at[f])) return;
        st.layer = LAYER_NOTES;
        st.step = st.view = 0;
        st.follow = 0;
        follow();
    }
    else { st.ask = 1; st.ask_yes = 0; }
}


static void edit(u32 h, u32 ms) {
    RoPattern* p = &pattern[h];
    if (st.sel_h != h) { put_down(ms); ro_let_all_go(&st.sel); st.sel_h = h; }
    for (int layer = 0; layer < 2; ++layer)
        for (int k = 0; k < KNOBS; ++k) {
            int d = turned[layer][k];
            if (!d) continue;
            turned[layer][k] = turned[layer][k] - d;
            int unit = GRIDS[st.grid];
            if (st.layer == (u32)LAYER_FEEL) {                // feel: quantize, swing, the swing's grid
                before(h);
                if (k == 0) p->loose = ro_pick(p->loose - d, 0, RO_LOOSE_MOST);
                if (k == 1) p->swing = ro_pick(p->swing + d, 0, RO_SWING_MOST);
                if (k == 2) p->swing_grid = d > 0;
                did(h, DID_FEEL, ms);
                continue;
            }
            if (st.layer == (u32)LAYER_FILE) {                // files: blue the tab, ochre the row (or no and yes)
                if (k == 0) { st.tab = ro_pick(st.tab + d, 0, TABS - 1); st.ask = 0; st.file = st.tab == TAB_PRINT ? (int)print_arm : 0; }
                if (k == 1 && st.ask) st.ask_yes = d > 0;
                else if (k == 1) st.file = ro_pick(st.file + d, 0, last_row());
                st.look_dirty = 1;
                continue;
            }
            if (!layer && k >= 2) {                            // grey and red: the next note's length and velocity
                if (k == 2) st.len = ro_snap_len(st.len, d, unit);
                else st.vel = ro_pick(st.vel + d * 4, 1, 127);
                continue;
            }
            if (!layer && k == 0) { st.step = ro_pick(st.step + d * unit, 0, RO_STEPS - unit); st.follow = 0; follow(); }
            if (!layer && k == 1) { st.pitch = ro_pick(st.pitch + d, PITCH_LOW, PITCH_HIGH); follow(); }
            if (layer && k == 0) { st.view = ro_pick(st.view + d * (8 << st.zoom), 0, RO_STEPS - shown()); st.follow = 0; }
            if (layer && k == 1) { st.zoom = ro_pick(st.zoom + d, 0, ZOOMS - 1); st.view = ro_pick(st.view & ~31, 0, RO_STEPS - shown()); follow(); }
            if (layer && k == 2) { st.grid = ro_pick(st.grid + d, 0, 3); st.step &= ~(GRIDS[st.grid] - 1); }
            if (layer && k == 3) { before(h); p->bars = ro_pick(p->bars + d, 1, RO_BARS_MOST); did(h, DID_BARS, ms); }
        }
    {                                                     // T1 held: blue and ochre move the chosen notes, or the cursor
        int mt = moves[0], mp = moves[1], mo = moves[2], unit = GRIDS[st.grid];
        moves[0] = moves[0] - mt; moves[1] = moves[1] - mp; moves[2] = moves[2] - mo;
        int steps = mt * unit, pitches = mp + mo * 12;
        if ((steps || pitches) && st.sel.count) {
            if (!st.grab) pick_up(h);
            if (ro_shift(p, &st.sel, &steps, &pitches)) touched(h, ms);
        }
        int dl = reshapes[0], dv = reshapes[1];
        reshapes[0] = reshapes[0] - dl; reshapes[1] = reshapes[1] - dv;
        if ((dl || dv) && st.sel.count) {                 // and grey and red their lengths and velocities
            if (!st.grab) pick_up(h);
            int changed = dl && ro_relength(p, &st.sel, dl, unit);
            if (dv && ro_reshape(p, &st.sel, 0, dv * 4)) changed = 1;
            if (changed) touched(h, ms);
        }
        if (steps || pitches) {
            st.step = ro_pick(st.step + steps, 0, RO_STEPS - unit);
            st.pitch = ro_pick(st.pitch + pitches, PITCH_LOW, PITCH_HIGH);
            if (steps) st.follow = 0;
            follow();
        }
    }
    if (t1_drops) { t1_drops = 0; put_down(ms); }
    if (t1_taps) {                                        // T1: the note under the cursor chosen, or let go; on nothing, all let go
        t1_taps = 0;
        int i = ro_at(p, st.step, st.pitch);
        if (i >= 0 && ro_held(&st.sel, i)) ro_let_go(&st.sel, i);
        else if (i >= 0) ro_hold(&st.sel, i);
        else if (st.sel.count) ro_let_all_go(&st.sel);
        else say("no note here");
    }
    if (t1_bars) {                                        // shift + T1: the cursor's bar, and once it is all chosen, every note
        t1_bars = 0;
        int had = st.sel.count;
        if (ro_grab_bar(p, &st.sel, st.step >> 5) == had) ro_grab_bar(p, &st.sel, -1);
        if (st.sel.count == had) say(st.sel.count ? "all chosen" : "no notes");
    }
    if (bar_moves) {                                      // shift + the arrows: a bar back or on
        int b = bar_moves;
        bar_moves = bar_moves - b;
        st.step = ro_pick(st.step + b * RO_BAR, 0, RO_STEPS - GRIDS[st.grid]);
        st.follow = 0;
        follow();
    }
    int c[2][KNOBS];
    for (int layer = 0; layer < 2; ++layer)
        for (int k = 0; k < KNOBS; ++k) { c[layer][k] = clicked[layer][k]; clicked[layer][k] = clicked[layer][k] - c[layer][k]; }
    if (st.layer) {                                       // a layer's clicks: orange snaps the feel; files: import, print, export
        int any[KNOBS];
        for (int k = 0; k < KNOBS; ++k) { any[k] = c[0][k] | c[1][k]; c[0][k] = c[1][k] = 0; }
        if (st.layer == (u32)LAYER_FEEL && any[3]) {
            before(h);
            if (!ro_snap_feel(p)) say("on the grid already");
            did(h, DID_SNAP, ms);
        }
        if (st.layer == (u32)LAYER_FILE && any[1]) file_act(h, ms);
    }
    if (st.grab) {                                        // held, any click puts it down
        int any = 0;
        for (int layer = 0; layer < 2; ++layer)
            for (int k = 0; k < KNOBS; ++k) { any |= c[layer][k]; c[layer][k] = 0; }
        if (any) put_down(ms);
    }
    if (c[0][0]) {                                        // blue: a note at the cursor, or none
        before(h);
        int i = ro_at(p, st.step, st.pitch);
        if (i >= 0) { p->note[i] = 0; ro_let_go(&st.sel, i); }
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
        ro_let_gone_go(p, &st.sel);
        did(h, DID_DOUBLE, ms);
    }
    if (c[0][3] || c[1][3]) {                             // orange: the chosen notes take one velocity (shift: each a little apart)
        if (!st.sel.count) say("choose notes with T1");
        else {
            before(h);
            int under = ro_at(p, st.step, st.pitch), v = -1;
            if (under >= 0 && ro_held(&st.sel, under)) v = ro_vel(p->note[under]);
            for (int i = 0; i < RO_NOTES; ++i) {
                ro_u32 w = p->note[i];
                if (!w || !ro_held(&st.sel, i)) continue;
                if (v < 0) v = ro_vel(w);
                st.seed = st.seed * 1664525u + 1013904223u;
                int to = c[0][3] ? v : ro_vel(w) + (int)(st.seed >> 28) - 8;
                p->note[i] = ro_pack(ro_start(w), ro_len(w), ro_pitch(w), ro_pick(to, 1, 127));
            }
            did(h, c[0][3] ? DID_EVEN : DID_VARY, ms);
        }
    }
    if (own[h] && ticks != st.ticks_seen) { st.ticks_seen = ticks; st.ticked_at = ms; }
    else if (own[h] && ms - st.ticked_at > (u32)CLOCK_GONE_MS) { own[h] = OWN_OFF; running[h] = 0; rec_on = 0; }   // stop halts the clock: so does roll
    for (int t = 0; t < 2; ++t)
        if (layer_taps[t]) {                              // T3 the feel, T4 the files: on, and again off
            layer_taps[t] = 0;
            u32 to = t ? (u32)LAYER_FILE : (u32)LAYER_FEEL;
            st.layer = st.layer == to ? (u32)LAYER_NOTES : to;
            if (st.layer == (u32)LAYER_FILE) { st.ask = 0; if (st.tab == TAB_PRINT) st.file = (int)print_arm; list_files(); }
        }
    if (st.layer == (u32)LAYER_FILE) {                    // the file screen hides the roll: its edit keys wait, and the chosen file shows
        lifts = lift_alls = drops = splits = joins = bar_moves = 0;
        if (st.look_dirty) {
            st.look_dirty = 0;
            int f = row_file();
            st.looks = f >= 0 && !st.disk ? read_mid(st.name_at[f], &look) : -4;
        }
    }
    if (t1_down) st.layer = LAYER_NOTES;
    if (rec_flips) {
        rec_flips = 0;
        rec_on = !rec_on;
        if (!rec_on) end_take(ms);
    }
    if (click_flips) {                                    // shift + record: the click on or off
        click_flips = 0;
        click_on = !click_on;
        say(click_on ? "click on" : "click off");
    }
    if (arms) {                                           // REC on a stopped tape: a bar counted in, then recording on roll's own clock; in the count-in: off
        arms = 0;
        if (own[h]) { own[h] = OWN_OFF; rec_on = 0; }
        else {
            put_down(ms);
            own_pulses[h] = 0;
            st.ticked_at = ms;
            rec_on = 1;
            own[h] = OWN_COUNT;
        }
    }
    if (plays) {                                          // PLAY on a stopped tape: the loop on roll's own clock, from the top
        plays = 0;
        if (!own[h] && !ticking) {
            st.ticked_at = ms;
            own[h] = OWN_GO;
        }
    }
    if (stops) {                                          // STOP: roll's own clock stops, and a take with it
        stops = 0;
        own[h] = OWN_OFF;
        rec_on = 0;
        end_take(ms);
    }
    int li = lifts, la = lift_alls, dr = drops, sp = splits, jo = joins, u = undos, r = redos;
    if (li || la || dr || sp || jo || u || r || q_head != q_tail) put_down(ms);
    if (li || la || dr || u || r) end_take(ms);
    if (li || la) {                                       // an empty bar lifts nothing, and what was lifted before stays
        lifts = lifts - li;
        lift_alls = lift_alls - la;
        int bar = la ? -1 : st.step >> 5, any = 0;
        for (int i = 0; i < RO_NOTES; ++i) any |= p->note[i] && (bar < 0 || (ro_start(p->note[i]) >> 5) == bar);
        if (!la && st.sel.count) {                        // the chosen notes, where there are some
            before(h);
            ro_lift_held(p, &st.sel, &st.clip);
            st.lifted = 3;
            did(h, DID_LIFT, ms);
        } else if (!any) say(la ? "nothing to lift" : "nothing in this bar");
        else {
            before(h);
            if (la) ro_copy_all(p, &st.clip);
            else ro_copy_bar(p, bar, &st.clip);
            ro_clear(p, bar);
            ro_let_all_go(&st.sel);
            st.lifted = la ? 2 : 1;
            did(h, DID_LIFT, ms);
        }
    }
    if (dr) {
        drops = drops - dr;
        if (st.clip.count < 0) say("nothing lifted");
        else {
            before(h);
            ro_let_all_go(&st.sel);
            int last = st.step;
            if (st.clip.loose && ro_paste_at(p, st.step, &st.clip, &last) < st.clip.count) say(ro_count(p) == RO_NOTES ? "full: 160 notes" : "past bar 8");
            if (!st.clip.loose && ro_paste_bar(p, st.step >> 5, &st.clip) < st.clip.count) say("full: 160 notes");
            if (!st.clip.whole) reach(p, last);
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
        ro_let_gone_go(p, &st.sel);
        did(h, DID_SPLIT, ms);
    }
    if (u || r) ro_let_all_go(&st.sel);
    if (u) { undos = undos - u; while (u-- > 0) if (ro_undo(&history[h], p)) touched(h, ms); else { say("nothing to undo"); break; } }
    if (r) { redos = redos - r; while (r-- > 0) if (ro_redo(&history[h], p)) touched(h, ms); else { say("nothing to redo"); break; } }
    while (q_head != q_tail) {                            // keys step along by the note's length; keys together make a chord
        u32 a = queue_a[q_head & (QUEUE - 1)], b = queue_b[q_head & (QUEUE - 1)];
        q_head = q_head + 1;
        if ((a >> 2 & 1u) != h) continue;
        int what = (int)(a & 3u), k = (int)(a >> 3 & 31u), note = (int)(a >> 8 & 127u), vel = (int)(a >> 16 & 127u);
        if (what == KEY_REC_DOWN) { st.rec_at[k] = (int)b; st.rec_note[k] = note + 1; st.rec_vel[k] = vel; continue; }
        if (what == KEY_REC_UP) { if (st.rec_note[k]) record(h, k, (int)b, ms); continue; }
        int chord = st.key_at && ms - st.key_at < (u32)CHORD_MS, at = chord ? st.key_step : st.step;
        st.pitch = note;
        before(h);
        if (ro_put(p, at, st.len, st.pitch, vel ? vel : st.vel) >= 0) reach(p, at);
        else say("full: 160 notes");
        did(h, DID_KEY, ms);
        st.key_step = at;
        st.key_at = ms ? ms : 1;
        st.step = ro_pick(at + st.len, 0, RO_STEPS - GRIDS[st.grid]);
        st.follow = 0;
        follow();
    }
    if (st.take && !running[st.take_h]) end_take(ms);
    if (st.follow && running[h]) {                        // a page at a time, as the playhead leaves the view; the cursor goes along
        int at = play_unit(h);
        if (at < st.view || at >= st.view + shown()) {
            int was = st.view;
            st.view = ro_pick(at & ~31, 0, RO_STEPS - shown());
            st.step = ro_pick(st.step + st.view - was, st.view, st.view + shown() - GRIDS[st.grid]);
        }
    }
}


// ---------------------------------------------------------------- the painting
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
    while (rest && !(rest & 1) && den > (32 >> st.grid)) { rest >>= 1; den >>= 1; }   // counted in the grid's steps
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

static void paint_help(void* c) {                         // help held: the controls, over the page
    static const char* const HELP[] = {
        "shift + key   step a note in at the cursor",
        "PLAY, STOP    roll on its own (tape stopped)",
        "REC           record (stopped: count in a bar)",
        "shift + REC   click on or off",
        "T1            choose the note    shift + T1  the bar, all",
        "hold T1       blue, ochre move the chosen notes",
        "T2            undo     shift + T2  redo",
        "T3            feel: quantize, swing, snap",
        "T4            files: load, save, delete, print",
        "orange click  even out velocity   shift: vary",
        "shift + < >   a bar back or on",
        "lift, drop    cut and paste   shift + lift: all",
        "scissors      split   shift + scissors: join",
    };
    op1f_paint_box(c, KEYS_W + 8, TOP + 6, PAGE_W - KEYS_W - 16, ROWS * ROW_H - 12, BLACK);
    frame_box(c, KEYS_W + 8, TOP + 6, PAGE_W - KEYS_W - 16, ROWS * ROW_H - 12, MID);
    for (int i = 0; i < (int)(sizeof HELP / sizeof *HELP); ++i) op1f_paint_text(c, KEYS_W + 18, TOP + 14 + i * 12, HELP[i], i & 1 ? LINE : WHITE_KEY, 1);
}


// A pattern drawn small: its bars across the box, its notes between the lowest and highest pitch.
static void paint_look(void* c, const RoPattern* p, int x, int y, int w, int hi) {
    op1f_paint_box(c, x, y, w, hi, FAINTER);
    int bars = ro_pick(p->bars, 1, RO_BARS_MOST), span = bars * RO_BAR, low = 127, high = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 n = p->note[i];
        if (!n || ro_start(n) >= span) continue;
        if (ro_pitch(n) < low) low = ro_pitch(n);
        if (ro_pitch(n) > high) high = ro_pitch(n);
    }
    if (high < low) { op1f_paint_text(c, x + 8, y + 8, "empty", MID, 1); return; }
    for (int b = 1; b < bars; ++b) op1f_paint_box(c, x + (int)udiv((u32)(b * RO_BAR * w), (u32)span), y, 1, hi, FAINT);
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 n = p->note[i];
        if (!n || ro_start(n) >= span) continue;
        int nx = x + (int)udiv((u32)(ro_start(n) * w), (u32)span), nw = (int)udiv((u32)(ro_len(n) * w), (u32)span);
        if (nx + nw > x + w) nw = x + w - nx;
        int ny = y + hi - 5 - (int)udiv((u32)((ro_pitch(n) - low) * (hi - 8)), (u32)(high - low + 1));
        op1f_paint_box(c, nx, ny, nw > 2 ? nw - 1 : 1, 3, PASTEL[pclass(ro_pitch(n))]);
    }
}

// The file screen: blue's tabs across the top, ochre's list under them, what the list's row holds on the right, and
// the ochre click's action at the bottom.
static void paint_files(void* c, u32 h) {
    static const char* const TAB_NAME[TABS] = {"load", "save", "delete", "print"};
    char t[48];
    op1f_paint_box(c, 0, 0, PAGE_W, PAGE_H, BLACK);
    for (int k = 0; k < TABS; ++k) {
        int x = 4 + k * 92, on = k == st.tab;
        op1f_paint_box(c, x, 2, 88, 18, on ? HILITE : FAINTER);
        if (on) op1f_paint_box(c, x, 18, 88, 2, KNOB[0]);
        op1f_paint_text(c, x + 6, 4, TAB_NAME[k], on ? FLASH : MID, 2);
    }
    int right = tag(c, PAGE_W, h ? "drum" : "synth", MID);
    if (print_arm || printing) tag(c, right, print_arm ? "print" : printing == 1u ? "printing" : "printed", KNOB[3]);
    int rows = file_rows(), first = ro_pick(st.file - 5, 0, rows > 7 ? rows - 7 : 0);
    if (!rows) op1f_paint_text(c, 14, 28, "no .mid files", MID, 2);
    for (int i = 0; i < 7 && first + i < rows; ++i) {
        int r = first + i, y = 28 + i * 18, f = r - (st.tab == TAB_SAVE);
        if (st.tab == TAB_PRINT) put(t, 0, r ? "on" : "off");
        else if (f < 0) put(t, 0, "+ new file");
        else {
            const char* n = st.name_at[f];
            int len = 0, k = 0;
            while (n[len]) ++len;
            len -= 4;
            while (k < len && k < 18) { t[k] = n[k]; ++k; }
            t[k] = 0;
        }
        if (r == st.file) { op1f_paint_box(c, 8, y - 2, 232, 18, ROW_ON); op1f_paint_box(c, 8, y - 2, 2, 18, KNOB[1]); }
        op1f_paint_text(c, 14, y, t, r == st.file ? FLASH : LINE, 2);
    }
    op1f_paint_box(c, 246, 26, 1, 146, FAINT);
    int f = row_file();
    const RoPattern* shown_p = st.tab == TAB_SAVE && f < 0 ? &pattern[h] : f >= 0 && st.looks >= 0 ? &look : 0;
    if (st.tab == TAB_PRINT) {
        op1f_paint_text(c, 256, 30, "plays the loop once from", LINE, 1);
        op1f_paint_text(c, 256, 42, "the next tape start, then", LINE, 1);
        op1f_paint_text(c, 256, 54, "roll goes quiet", LINE, 1);
    } else if (shown_p) {
        paint_look(c, shown_p, 256, 28, 216, 82);
        int n = ro_count(shown_p), bars = ro_pick(shown_p->bars, 1, RO_BARS_MOST);
        int at = put(t, put_num(t, 0, n), n == 1 ? " note, " : " notes, ");
        put(t, put_num(t, at, bars), bars == 1 ? " bar" : " bars");
        op1f_paint_text(c, 256, 118, t, LINE, 1);
        if (shown_p != &look) op1f_paint_text(c, 256, 130, "your roll", MID, 1);
        else if (st.cut & 1) op1f_paint_text(c, 256, 130, "the first 8 bars", MID, 1);
    } else if (f >= 0) op1f_paint_text(c, 256, 30, st.looks < -3 ? "" : MID_WRONG[-st.looks - 1], MID, 1);
    static const char* const ACT[TABS] = {"load", "overwrite", "delete", "print"};
    const char* act = st.tab == TAB_PRINT ? (st.file ? "print on" : "print off") : st.tab == TAB_SAVE && f < 0 ? "save new" : f >= 0 ? ACT[st.tab] : 0;
    if (act) {
        op1f_paint_box(c, 8, 196, 10, 10, KNOB[1]);
        op1f_paint_text(c, 24, 192, act, LINE, 2);
    }
    frame_box(c, 396, 191, 24, 16, MID);
    op1f_paint_text(c, 402, 196, "T4", MID, 1);
    op1f_paint_text(c, 426, 192, "exit", LINE, 2);
    if (st.said && st.ms - st.said_at < (u32)SAY_MS) op1f_paint_text(c, 8, 214, st.said, FLASH, 1);
    if (st.ask && f >= 0) {                               // overwrite or delete: no or yes on ochre
        op1f_paint_box(c, 120, 56, 240, 80, BLACK);
        frame_box(c, 120, 56, 240, 80, KNOB[3]);
        int at = put(t, 0, st.tab == TAB_SAVE ? "overwrite " : "delete "), k = 0;
        const char* n = st.name_at[f];
        while (n[k] && k < 28) t[at++] = n[k++];
        put(t, at, "?");
        op1f_paint_text(c, 132, 64, t, LINE, 1);
        for (int i = 0; i < 2; ++i) {
            int y = 82 + i * 20, on = i == st.ask_yes;
            if (on) { op1f_paint_box(c, 132, y - 2, 80, 18, ROW_ON); op1f_paint_box(c, 132, y - 2, 2, 18, KNOB[1]); }
            op1f_paint_text(c, 138, y, i ? "yes" : "no", on ? FLASH : LINE, 2);
        }
        op1f_paint_box(c, 220, 86 + st.ask_yes * 20, 10, 10, KNOB[1]);
    }
}

static void paint(void* c, u32 h) {
    if (st.layer == (u32)LAYER_FILE) {
        paint_files(c, h);
        if (help_held) paint_help(c);
        return;
    }
    RoPattern* p = &pattern[h];
    int bars = ro_pick(p->bars, 1, RO_BARS_MOST), loop = bars * RO_BAR, playing = running[h], pos_units = play_unit(h);
    int span = shown(), z = st.zoom, in_view = st.step >= st.view && st.step < st.view + span;
    char t[16];
    op1f_paint_box(c, 0, 0, PAGE_W, PAGE_H, BLACK);
    for (int r = 0; r < ROWS; ++r) {
        int pitch = st.low + ROWS - 1 - r, y = TOP + r * ROW_H, oct = 0, n = pitch;
        if (pitch > PITCH_HIGH) continue;
        while (n >= 12) { n -= 12; ++oct; }
        op1f_paint_box(c, KEYS_W, y, PAGE_W - KEYS_W, ROW_H, pitch == st.pitch ? HILITE : black(pitch) ? LANE_DARK : (oct & 1) ? LANE_A : LANE_B);
        if (loop < st.view + span) {
            int lx = KEYS_W + (((loop > st.view ? loop - st.view : 0) * UNIT_PX) >> z);
            op1f_paint_box(c, lx, y, PAGE_W - lx, ROW_H, pitch == st.pitch ? LANE_DARK : BLACK);
        }
        op1f_paint_box(c, 1, y + 1, black(pitch) ? KEYS_W - 8 : KEYS_W - 3, ROW_H - 1, sounding(h, pitch) ? PASTEL[pclass(pitch)] : black(pitch) ? BLACK_KEY : WHITE_KEY);
        if (pitch == st.pitch) op1f_paint_box(c, KEYS_W - 2, y + 1, 1, ROW_H - 1, CURSOR);
    }
    if (in_view) op1f_paint_box(c, KEYS_W + (((st.step - st.view) * UNIT_PX) >> z), TOP, ro_pick((GRIDS[st.grid] * UNIT_PX) >> z, 1, 64), ROWS * ROW_H, HILITE);
    int line = GRIDS[st.grid];
    while (((line * UNIT_PX) >> z) < 4) line <<= 1;       // zoomed out, lines closer than 4 px are left out
    for (int u = 0; u <= span; u += line) {
        int s = st.view + u;
        op1f_paint_box(c, KEYS_W + ((u * UNIT_PX) >> z), TOP, 1, ROWS * ROW_H, (s & 31) == 0 ? MID : (s & 7) == 0 ? FAINT : FAINTER);
    }
    for (int u = 0; u <= span; u += 8) {
        int s = st.view + u, x = KEYS_W + ((u * UNIT_PX) >> z);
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
        if (r < 0 || r >= ROWS || s + len <= st.view || s >= st.view + span) continue;
        int x0 = KEYS_W + (((s - st.view) * UNIT_PX) >> z) + 1, x1 = KEYS_W + (((s + len - st.view) * UNIT_PX) >> z) - 1;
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
        if (st.sel_h == h && ro_held(&st.sel, i)) frame_box(c, x0 - 1, y - 1, wide + 2, h8 + 2, st.grab ? FLASH : CURSOR);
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
        int cx = KEYS_W + (((from - st.view) * UNIT_PX) >> z), cw = ro_pick(((to - from) * UNIT_PX) >> z, 2, PAGE_W);
        if (cx + cw > PAGE_W) cw = PAGE_W - cx;
        frame_box(c, cx, TOP + (st.low + ROWS - 1 - st.pitch) * ROW_H, cw, ROW_H, CURSOR);
    }
    if (playing) {
        int x = KEYS_W + ((((player[h].pos * UNIT_PX * 5462) >> 16) - st.view * UNIT_PX) >> z);   // pos x 7 / 12, without a division
        if (x >= KEYS_W && x < PAGE_W) op1f_paint_box(c, x, TOP, 1, ROWS * ROW_H, PLAY);
    }
    if (loop > st.view && loop < st.view + span) op1f_paint_box(c, KEYS_W + (((loop - st.view) * UNIT_PX) >> z), TOP, 1, ROWS * ROW_H, KNOB[3]);
    if (own[h] == (u32)OWN_COUNT) {                       // the count-in: 4, 3, 2, 1 (pulses / 96, without a division)
        char n[2] = {(char)('4' - ((own_pulses[h] * 683) >> 16)), 0};
        op1f_paint_text(c, (PAGE_W >> 1) - 15, TOP + 40, n, FLASH, 8);
    }
    int right = tag(c, PAGE_W, h ? "drum" : "synth", MID);
    if (own[h] == (u32)OWN_COUNT) right = tag(c, right, "count-in", KNOB[3]);
    else if (running[h] && rec_on) right = tag(c, right, "rec", KNOB[3]);
    else if (own[h]) right = tag(c, right, "play", PLAY);
    if (print_arm || printing) right = tag(c, right, print_arm ? "print" : printing == 1u ? "printing" : "printed", KNOB[3]);
    if (st.layer) right = tag(c, right, st.layer == (u32)LAYER_FEEL ? "feel" : "file", FLASH);
    if (st.follow) right = tag(c, right, "follow", PLAY);
    if (st.sel.count && st.sel_h == h) {
        if (st.grab) right = tag(c, right, "grab", FLASH);
        else { put(t, put_num(t, 0, st.sel.count), " chosen"); right = tag(c, right, t, CURSOR); }
    }
    if (st.lifted) right = tag(c, right, st.lifted == 2 ? "lifted all" : "lifted", CURSOR);
    if (st.said && st.ms - st.said_at < (u32)SAY_MS) tag(c, right, st.said, FLASH);
    op1f_paint_box(c, 0, GRID_B, PAGE_W, 1, FAINT);
    static const char* const NAMES[3][KNOBS] = {{"time", "pitch", "length", "velocity"}, {"scroll", "zoom", "grid", "bars"},
                                                {"quantize", "swing", "swing on", "snap"}};
    static const char* const QUANTIZE[RO_LOOSE_MOST + 1] = {"100%", "88%", "75%", "63%", "50%", "38%", "25%", "13%", "0%"};
    static const char* const SWING[RO_SWING_MOST + 1] = {"50%", "52%", "54%", "56%", "58%", "60%", "63%", "65%", "67%", "69%", "71%", "73%", "75%"};
    u32 names = st.layer == (u32)LAYER_FEEL ? 2u : st.shift;
    int one = -1;                                         // grabbing, the length and velocity of a chosen note: the cursor's, or the first
    if (st.sel.count && st.sel_h == h && (st.grab || t1_down)) {
        if (under >= 0 && ro_held(&st.sel, under)) one = under;
        for (int i = 0; i < RO_NOTES && one < 0; ++i)
            if (p->note[i] && ro_held(&st.sel, i)) one = i;
    }
    for (int k = 0; k < KNOBS; ++k) {
        int x = 8 + k * 118;
        char v[16];
        v[0] = 0;
        op1f_paint_box(c, x, GRID_B + 6, 7, 7, KNOB[k]);
        op1f_paint_text(c, x + 12, GRID_B + 6, NAMES[names][k], MID, 1);
        if (names == 2u) {
            if (k == 0) put(v, 0, QUANTIZE[ro_pick(p->loose, 0, RO_LOOSE_MOST)]);
            if (k == 1) put(v, 0, SWING[ro_pick(p->swing, 0, RO_SWING_MOST)]);
            if (k == 2) put(v, 0, p->swing_grid ? "1/8" : "1/16");
            if (k == 3) put(v, 0, "click");
        } else if (!st.shift) {
            if (k == 0) place(v, st.step);
            if (k == 1) note_name(v, st.pitch);
            if (k == 2) length_text(v, one >= 0 ? ro_len(p->note[one]) : st.len);
            if (k == 3) put_num(v, 0, one >= 0 ? ro_vel(p->note[one]) : st.vel);
        } else {
            if (k == 0) place(v, st.view);
            if (k == 1) put(v, put_num(v, 0, 2 << st.zoom), " bars");
            if (k == 2) put(v, 0, GRID_NAME[st.grid]);
            if (k == 3) put(v, put_num(v, 0, bars), bars > 1 ? " bars" : " bar");
        }
        op1f_paint_text(c, x + 12, GRID_B + 16, v, LINE, 2);
    }
    for (int b = 0; b < RO_BARS_MOST; ++b) op1f_paint_box(c, MAP_X + b * MAP_BAR + 1, MAP_Y, MAP_BAR - 2, MAP_H, b < bars ? FAINT : FAINTER);
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i]) op1f_paint_box(c, MAP_X + ((ro_start(p->note[i]) * 29) >> 4), MAP_Y + 1, 2, MAP_H - 2, PASTEL[pclass(ro_pitch(p->note[i]))]);
    frame_box(c, MAP_X + ((st.view * 29) >> 4), MAP_Y - 2, (span * 29) >> 4, MAP_H + 4, CURSOR);   // 8 bars in 464 px: 29/16 a 32nd
    if (playing) op1f_paint_box(c, MAP_X + ((pos_units * 29) >> 4), MAP_Y - 2, 1, MAP_H + 4, PLAY);
    if (help_held) paint_help(c);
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
        st.grab = st.take = 0;
        ro_let_all_go(&st.sel);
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
    if (st.disk && !now->disk && st.layer == (u32)LAYER_FILE) list_files();   // the computer may have brought files
    st.disk = now->disk;
    if (up) edit(h, now->ms);
    else {
        put_down(now->ms);
        end_take(now->ms);
        for (int k = 0; k < KNOBS; ++k) turned[0][k] = turned[1][k] = clicked[0][k] = clicked[1][k] = 0;
        lifts = lift_alls = drops = splits = joins = undos = redos = arms = click_flips = 0;
        own[0] = own[1] = OWN_OFF;
        rec_on = 0;
        plays = stops = 0;
        q_head = q_tail;
    }
    for (u32 k = 0; k < (u32)HOSTS; ++k) save(k, now->ms, now->disk);
    if (up && now->canvas) paint(now->canvas, h);
}
