#include "build_r6e_card.h"
#include "laundromat_dsp.h"
#include "laundromat_shape.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_laundromat OP1F_NAMED("op1f_card_laundromat");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024 };
enum { CELLS = 3, STEP = 2, UNHEARD = -1000, TEXT = 48, EVERY = 3, EYES = 4 };
// The groups nudged after a part inside them is hidden: the unit repaints only where a part is shown, so a group is moved
// by a 1024th of a pixel, back and forth, to have its whole area painted again.
enum { N_FACE = 0, N_WATER = 8, N_BUBS = 16, N_HANDS = 24, N_SLOT, N_DIGITS = N_SLOT + 4, N_WORDS, N_NAMES, NUDGES };
// How many frames a changed region is drawn again: the screen is double-buffered, so twice.
enum { AGAIN = 2, FRONTS_APART = 6 };

static const char KEY[] = "laundromat_shift";

extern "C" void laundromat_process(const Op1fEffectBlock* now) OP1F_NAMED("laundromat_process");
extern "C" void laundromat_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)LA_FRAMES) return;
    la_process(now->place, (LaState*)now->state, now->values, now->period, now->on, now->fresh, now->left, now->right);
}

extern "C" void laundromat_reset(unsigned place, void* state) OP1F_NAMED("laundromat_reset");
extern "C" void laundromat_reset(unsigned place, void* state) {
    (void)place;
    if (state) la_clear((LaState*)state);
}

static volatile u32 shown_where, shown_how, dirty[3];
static volatile int shift_ticks[KNOBS];
static struct {
    u32 stood, refusal_said, asked, off, tick, read_all, up, layer, rock, spin_angle, hand, nudged[NUDGES], whole, front[LA_MACHINES], clock, dials;
    int key[KNOBS], ptr[KNOBS], segs[KNOBS], eye[LA_MACHINES], mouth[LA_MACHINES], level[LA_MACHINES], bubs[LA_MACHINES], angle[LA_MACHINES];
    void* document;
} page;
static struct {
    void *off, *hand[12], *nudge[NUDGES], *bg, *clock, *dials, *baskets, *washer[LA_MACHINES], *dial[KNOBS], *sw[KNOBS], *ptr[KNOBS], *seg[KNOBS][LA_SEGMENTS], *lit[KNOBS][3];
    void *name[KNOBS][2], *num[KNOBS][CELLS][10], *unit_ms, *unit_deg, *rate[LA_RATES], *load[3], *spin[2];
    void *eye[LA_MACHINES][EYES], *mouth[LA_MACHINES][2], *water[LA_MACHINES][LA_LEVELS + 1], *bubs[LA_MACHINES], *bub[LA_MACHINES][LA_BUBBLES_MOST], *drum[LA_MACHINES];
} part;

extern "C" void laundromat_shown(unsigned where, unsigned how) OP1F_NAMED("laundromat_shown");
extern "C" void laundromat_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static int place_of(u32 where, u32 which) {
    if (where == (u32)OP1F_KEEP_SYNTH && which < 8u) return (int)which;
    if (where == (u32)OP1F_KEEP_DRUM && which < 8u) return (int)which + OP1F_PLACE_DRUM;
    if (where == (u32)OP1F_KEEP_MASTER) return OP1F_PLACE_MASTER;
    if (where == (u32)OP1F_KEEP_HOSTED && which < 64u) return (int)which + OP1F_PLACE_HOSTED;
    return -1;
}

static int keep_of(u32 place, u32* which) {
    if (place < 8u) { *which = place; return OP1F_KEEP_SYNTH; }
    if (place < 16u) { *which = place - 8u; return OP1F_KEEP_DRUM; }
    if (place == (u32)OP1F_PLACE_MASTER) { *which = 0; return OP1F_KEEP_MASTER; }
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)LA_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void laundromat_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("laundromat_changed");
extern "C" void laundromat_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) dirty[place >> 5] = dirty[place >> 5] | (1u << (place & 31));
}

static int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_laundromat, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) la_extra[place][j] = k == KNOBS ? clamp(found[j], 0, LA_HIGH[LA_TEMP + j] + 1) : 0;
}

static void put_number(char* out, int n) {
    u32 at = 0, hundreds = 0, tens = 0, u = (u32)(n < 0 ? 0 : n);
    while (u >= 100u) { u -= 100u; ++hundreds; }
    while (u >= 10u) { u -= 10u; ++tens; }
    if (hundreds) out[at++] = (char)('0' + hundreds);
    if (hundreds || tens) out[at++] = (char)('0' + tens);
    out[at++] = (char)('0' + u);
    out[at] = 0;
}

static void write_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    u32 at = 0;
    text[at++] = '[';
    for (int k = 0; k < KNOBS; ++k) {
        char digits[4];
        put_number(digits, la_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_laundromat, (u32)where, which, KEY, text);
}

static void move(void* p, int a, int b, int c, int d, int e, int f) {
    if (!p) return;
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(p, m);
}

static void moved(void* p, int dx, int dy) { move(p, Q, 0, 0, Q, dx, dy); }
static void show(void* p, int on) { if (p) op1f_show(p, on); }
static void* node(const char* name) { return op1f_node(page.document, name); }

static void nudge(int k, int dy) {
    page.nudged[k] ^= 1u;
    moved(part.nudge[k], (int)page.nudged[k], dy);
}

static void* node_of(const char* stem, int a, int b, int c) {
    char s[20];
    u32 at = 0;
    while (stem[at] && at < 10u) { s[at] = stem[at]; ++at; }
    int v[3] = {a, b, c};
    for (int k = 0; k < 3; ++k) {
        if (v[k] < 0) break;
        if (k) s[at++] = '_';
        if (v[k] >= 10) { s[at++] = '1'; v[k] -= 10; }
        s[at++] = (char)('0' + v[k]);
    }
    s[at] = 0;
    return node(s);
}

static void find_parts() {
    part.off = node("status_off");
    for (int m = 0; m < LA_MACHINES; ++m) {
        part.nudge[N_FACE + m] = node_of("face_", m, -1, -1);
        part.nudge[N_WATER + m] = node_of("waters_", m, -1, -1);
        part.nudge[N_BUBS + m] = node_of("bubs_", m, -1, -1);
    }
    part.nudge[N_HANDS] = node("hands");
    for (int i = 0; i < KNOBS; ++i) part.nudge[N_SLOT + i] = node_of("slot_", i, -1, -1);
    part.nudge[N_DIGITS] = node("digits");
    part.nudge[N_WORDS] = node("words");
    part.nudge[N_NAMES] = node("names");
    part.bg = node("bg");
    part.clock = node("clock");
    part.dials = node("dials");
    part.baskets = node("baskets");
    for (int m = 0; m < LA_MACHINES; ++m) part.washer[m] = node_of("washer_", m, -1, -1);
    part.unit_ms = node("unit_ms");
    part.unit_deg = node("unit_deg");
    for (int k = 0; k < 3; ++k) part.load[k] = node_of("load_", k, -1, -1);
    for (int k = 0; k < 2; ++k) part.spin[k] = node_of("spin_", k, -1, -1);
    for (int k = 0; k < 12; ++k) part.hand[k] = node_of("hand_", k, -1, -1);
    for (int k = 0; k < LA_RATES; ++k) part.rate[k] = node_of("rate_", k, -1, -1);
    for (int i = 0; i < KNOBS; ++i) {
        part.dial[i] = node_of("dial_", i, -1, -1);
        part.sw[i] = i >= 2 ? node_of("switch_", i, -1, -1) : 0;
        part.ptr[i] = node_of("ptr_", i, -1, -1);
        for (int s = 0; s < LA_SEGMENTS; ++s) part.seg[i][s] = node_of("seg_", i, s, -1);
        for (int j = 0; j < 3; ++j) part.lit[i][j] = i >= 2 ? node_of("lit_", i, j, -1) : 0;
        for (int l = 0; l < 2; ++l) part.name[i][l] = node_of("name_", i, l, -1);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) part.num[i][c][d] = i && c == 2 && d ? 0 : node_of("num_", i, c, d);
        page.key[i] = page.ptr[i] = page.segs[i] = 0x7fffffff;
    }
    for (int m = 0; m < LA_MACHINES; ++m) {
        for (int k = 0; k < EYES; ++k) part.eye[m][k] = node_of("eye_", m, k, -1);
        for (int k = 0; k < 2; ++k) part.mouth[m][k] = node_of("mouth_", m, k, -1);
        for (int k = 0; k <= LA_LEVELS; ++k) part.water[m][k] = node_of("water_", m, k, -1);
        part.bubs[m] = node_of("bubs_", m, -1, -1);
        for (int b = 0; b < LA_BUBBLES[m]; ++b) part.bub[m][b] = node_of("bub_", m, b, -1);
        part.drum[m] = node_of("drum_", m, -1, -1);
        page.eye[m] = 0;
        page.mouth[m] = 0;
        page.level[m] = 2;
        page.bubs[m] = 0;
        page.angle[m] = 0x7fffffff;
    }
    for (int m = 0; m < LA_MACHINES; ++m) moved(part.bubs[m], 0, LA_DOOR_Y - 2 * LA_LEVEL_STEP);
    page.layer = 2;
    page.whole = AGAIN;
    if (!op1f_parts_1) op1f_log(2, "../src/main/laundromat.cpp", 1, "laundromat: the base cannot redraw parts of a page");
    page.off = 2;
}

// A number under dial i: its digits from the left, each moved to where the ones before it end, the whole centred on
// the dial, with an optional unit after it (1 ms, 2 degrees).
static void put_digits(int i, int n, int unit) {
    char digits[4] = {0};
    int len = 0, wide = 0;
    if (n >= 0) {
        put_number(digits, n);
        while (digits[len]) wide += LA_ADV[digits[len++] - '0'];
    }
    int unit_w = unit == 1 ? LA_ADV_MS + LA_UNIT_GAP : unit == 2 ? LA_ADV_DEG + LA_UNIT_GAP : 0;
    int x = LA_DIAL_X[i] - ((wide + unit_w) >> 1);
    for (int c = 0; c < CELLS; ++c) {
        int want = c < len ? digits[c] - '0' : -1;
        for (int d = 0; d < 10; ++d) {
            void* p = part.num[i][c][d];
            if (!p) continue;
            if (d == want) moved(p, x, 0);
            show(p, d == want);
        }
        if (want >= 0) x += LA_ADV[want];
    }
    if (i == 0) {
        if (unit == 1) moved(part.unit_ms, x + LA_UNIT_GAP, 0);
        if (unit == 2) moved(part.unit_deg, x + LA_UNIT_GAP, 0);
        show(part.unit_ms, unit == 1);
        show(part.unit_deg, unit == 2);
    }
}

// Dial i's pointer and lit arc for a value 0 to 100.
static void put_dial(int i, int v) {
    v = clamp(v, 0, 100);
    if (page.ptr[i] != v) {
        page.ptr[i] = v;
        move(part.ptr[i], LA_PTR_COS[v], LA_PTR_SIN[v], -LA_PTR_SIN[v], LA_PTR_COS[v], LA_DIAL_X[i], LA_DIAL_Y);
    }
    int segs = (v * 205 + 512) >> 10;
    if (page.segs[i] != segs) {
        page.segs[i] = segs;
        for (int s = 0; s < LA_SEGMENTS; ++s) show(part.seg[i][s], s < segs);
    }
}

// One knob's place on the wall: a dial with its number or word, or (load and spin, with shift) a switch.
static void put_value(int i, int layer, int got) {
    int key = (layer << 12) | (got & 0xfff);
    if (page.key[i] == key) return;
    page.key[i] = key;
    int heard = got != UNHEARD, v = heard ? got : 0, which = i + layer * KNOBS;
    int is_switch = which == LA_LOAD || which == LA_SPIN;
    show(part.dial[i], !is_switch);
    show(part.sw[i], is_switch);
    for (int l = 0; l < 2; ++l) show(part.name[i][l], l == layer);
    int sync = which == LA_CYCLE && heard ? la_synced(clamp(v, 0, 100)) : -1;
    if (i == 0)
        for (int k = 0; k < LA_RATES; ++k) show(part.rate[k], k == sync);
    if (i == 2)
        for (int k = 0; k < 3; ++k) { show(part.lit[2][k], which == LA_LOAD && k == clamp(v, 0, 2)); show(part.load[k], which == LA_LOAD && k == clamp(v, 0, 2)); }
    if (i == 3)
        for (int k = 0; k < 2; ++k) { show(part.lit[3][k], which == LA_SPIN && k == (v != 0)); show(part.spin[k], which == LA_SPIN && k == (v != 0)); }
    if (is_switch) put_digits(i, -1, 0);
    else {
        page.ptr[i] = page.segs[i] = 0x7fffffff;
        put_dial(i, v);
        if (!heard || sync >= 0) put_digits(i, -1, 0);
        else if (which == LA_CYCLE) put_digits(i, LA_FREE_MS[clamp(v, 0, LA_FREE - 1)], 1);
        else if (which == LA_TEMP) put_digits(i, 20 + ((v * 717) >> 10), 2);
        else put_digits(i, v, 0);
    }
    nudge(N_SLOT + i, 0);
    page.dials = AGAIN;
    nudge(N_DIGITS, 0);
    nudge(N_WORDS, 0);
    nudge(N_NAMES, 0);
}

static void put_washers(u32 where, int soak, int suds, int spin) {
    page.rock += 3u;
    page.spin_angle += spin ? 6u : 0u;
    for (int m = 0; m < LA_MACHINES; ++m) {
        int act = where < (u32)LA_PLACES ? la_act[where][m] : 0;
        int eye = spin ? 3 : act < 15 ? 0 : act > 153 ? 2 : 1, mouth = spin || act >= 77;
        int face = 0;
        if (eye != page.eye[m]) { if (page.eye[m] >= 0) show(part.eye[m][page.eye[m]], 0); show(part.eye[m][eye], 1); page.eye[m] = eye; face = 1; }
        if (mouth != page.mouth[m]) { if (page.mouth[m] >= 0) show(part.mouth[m][page.mouth[m]], 0); show(part.mouth[m][mouth], 1); page.mouth[m] = mouth; face = 1; }
        if (face) { nudge(N_FACE + m, 0); page.front[m] = AGAIN; }
        int level = spin ? LA_LEVELS : ((soak + 10) * 205) >> 12;
        if (level != page.level[m]) {
            if (page.level[m] >= 0) show(part.water[m][page.level[m]], 0);
            show(part.water[m][level], 1);
            page.level[m] = level;
            nudge(N_WATER + m, 0);
            page.front[m] = AGAIN;
            if (level < LA_LEVELS) nudge(N_BUBS + m, LA_DOOR_Y - level * LA_LEVEL_STEP);
        }
        int bubs = spin ? 0 : (suds * LA_BUBBLES[m] * 41 + 2048) >> 12;
        if (bubs != page.bubs[m]) {
            for (int b = 0; b < LA_BUBBLES[m]; ++b) show(part.bub[m][b], b < bubs);
            page.bubs[m] = bubs;
            page.front[m] = AGAIN;
            nudge(N_BUBS + m, LA_DOOR_Y - (level < LA_LEVELS ? level : 0) * LA_LEVEL_STEP);
        }
        int amp = act < 15 ? 0 : 2 + ((act * 11) >> 8);
        int angle = spin ? (int)page.spin_angle + m * 9 : (amp * LA_SIN[(page.rock + (u32)m * 8u) & (LA_ROCK - 1)]) >> 10;
        angle &= LA_ROCK - 1;
        if (angle != page.angle[m]) {
            page.angle[m] = angle;
            move(part.drum[m], LA_COS[angle], LA_SIN[angle], -LA_SIN[angle], LA_COS[angle], LA_DOOR_X[m], LA_DOOR_Y);
            page.front[m] = AGAIN;
        }
    }
}

// What changed this frame and the one before, drawn again on its own; the rest of the picture stays as it was. A
// washer's front lies inside its black body, so the washer alone covers it; the clock and the dials need the black
// ground under them. With most washers changing, the whole row goes as one rectangle.
static void redraw() {
    if (page.whole) {
        --page.whole;
        return;
    }
    // While the FX OFF card lies over the page, it goes last in every rectangle so it stays on top.
    u32 off = page.off == 1u && part.off;
    void* list[LA_MACHINES + 1];
    int fronts = 0;
    for (int m = 0; m < LA_MACHINES; ++m) fronts += page.front[m] != 0;
    if (fronts > FRONTS_APART) {
        for (int m = 0; m < LA_MACHINES; ++m) list[m] = part.washer[m];
        list[LA_MACHINES] = part.off;
        op1f_page_redraw(&op1f_card_laundromat, LA_ROW_X, LA_FRONT_Y, LA_ROW_W * LA_MACHINES, LA_FRONT_H, list, LA_MACHINES + off);
    } else {
        for (int m = 0; m < LA_MACHINES; ++m)
            if (page.front[m]) {
                list[0] = part.washer[m];
                list[1] = part.off;
                op1f_page_redraw(&op1f_card_laundromat, LA_ROW_X + m * LA_ROW_W + 1, LA_FRONT_Y, LA_ROW_W - 2, LA_FRONT_H, list, 1 + off);
            }
    }
    for (int m = 0; m < LA_MACHINES; ++m) page.front[m] = page.front[m] ? page.front[m] - 1 : 0;
    list[0] = part.bg;
    list[2] = part.off;
    if (page.clock) {
        list[1] = part.clock;
        op1f_page_redraw(&op1f_card_laundromat, LA_CLOCK_X, LA_CLOCK_Y, LA_CLOCK_S, LA_CLOCK_S, list, 2 + off);
        --page.clock;
    }
    if (page.dials) {
        list[1] = part.dials;
        list[2] = part.baskets;
        list[3] = part.off;
        op1f_page_redraw(&op1f_card_laundromat, LA_DIALS_X, LA_DIALS_Y, LA_DIALS_W, LA_DIALS_H, list, 3 + off);
        --page.dials;
    }
    op1f_page_parts(&op1f_card_laundromat);
}

// The unit does not keep the picture's hidden marks when the page comes up, so every part that changes is hidden here
// and the page then shows the ones it wants, as if from nothing.
static void hide_all() {
    for (int m = 0; m < LA_MACHINES; ++m) {
        for (int k = 0; k < EYES; ++k) show(part.eye[m][k], 0);
        for (int k = 0; k < 2; ++k) show(part.mouth[m][k], 0);
        for (int k = 0; k <= LA_LEVELS; ++k) show(part.water[m][k], 0);
        for (int b = 0; b < LA_BUBBLES[m]; ++b) show(part.bub[m][b], 0);
        page.eye[m] = page.mouth[m] = page.level[m] = page.bubs[m] = -1;
        page.angle[m] = 0x7fffffff;
    }
    for (int k = 0; k < 12; ++k) show(part.hand[k], 0);
    page.hand = 12u;
    for (int i = 0; i < KNOBS; ++i) {
        for (int s = 0; s < LA_SEGMENTS; ++s) show(part.seg[i][s], 0);
        for (int j = 0; j < 3; ++j) show(part.lit[i][j], 0);
        for (int l = 0; l < 2; ++l) show(part.name[i][l], 0);
        for (int cl = 0; cl < CELLS; ++cl)
            for (int d = 0; d < 10; ++d) show(part.num[i][cl][d], 0);
        show(part.sw[i], 0);
        page.key[i] = page.ptr[i] = page.segs[i] = 0x7fffffff;
    }
    for (int k = 0; k < LA_RATES; ++k) show(part.rate[k], 0);
    for (int k = 0; k < 3; ++k) show(part.load[k], 0);
    for (int k = 0; k < 2; ++k) show(part.spin[k], 0);
    show(part.unit_ms, 0);
    show(part.unit_deg, 0);
    page.off = 2;
    page.tick = 0u - 1u;
}

static void paint(u32 where, u32 how, u32 layer) {
    int v[LA_VALUES];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        if (op1f_param_heard(&op1f_card_laundromat, ASK, where, (u32)i, &got) != 0) got = UNHEARD;
        v[i] = got;
        v[i + KNOBS] = la_extra_of(where, i);
    }
    for (int i = 0; i < KNOBS; ++i) put_value(i, (int)layer, v[i + (int)layer * KNOBS]);
    ++page.tick;

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        show(part.off, (int)off);
        page.off = off;
        page.whole = AGAIN;
    }
    if (page.tick & (u32)EVERY) return;

    int soak = v[LA_SOAK] == UNHEARD ? 50 : clamp(v[LA_SOAK], 0, 100), suds = v[LA_SUDS] == UNHEARD ? 0 : clamp(v[LA_SUDS], 0, 100);
    int spin = v[LA_SPIN] != 0;
    put_washers(where, soak, suds, spin);

    u32 hand = where < (u32)LA_PLACES ? la_beat[where] : 0u;
    hand = hand > 11u ? 0u : hand;
    if (hand != page.hand) { if (page.hand < 12u) show(part.hand[page.hand], 0); show(part.hand[hand], 1); page.hand = hand; nudge(N_HANDS, 0); page.clock = AGAIN; }
}

// The knobs turn cycle, suds, soak and rinse through the firmware; with shift, temp and wobble (two a tick), load
// (one step a tick) and spin (on turning one way, off the other), which the pack keeps.
extern "C" int laundromat_input(const Op1fInput* e) OP1F_NAMED("laundromat_input");
extern "C" int laundromat_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= (u32)KNOBS || !e->shift) return 0;
    int tick = e->turn > 0 ? 1 : e->turn < 0 ? -1 : 0;
    shift_ticks[e->key] = shift_ticks[e->key] + tick;
    return 1;
}

static void step_knobs(u32 where) {
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)LA_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        int now = la_extra_of(where, k), high = LA_HIGH[LA_TEMP + k];
        int next = k == 3 ? (ticks > 0 ? 1 : 0) : clamp(now + ticks * (high == 100 ? STEP : 1), 0, high);
        la_extra[where][k] = next + 1;
        changed = 1;
    }
    if (changed) write_kept(where);
}

static void read_dirty() {
    if (!page.read_all) {
        page.read_all = 1;
        dirty[0] = dirty[0] | 0x1ffffu;
    }
    for (u32 w = 0; w < 3u; ++w) {
        u32 bits = dirty[w];
        if (!bits) continue;
        dirty[w] = dirty[w] & ~bits;
        for (u32 b = 0; b < 32u; ++b)
            if (bits & (1u << b)) read_kept(w * 32u + b);
    }
}

extern "C" void laundromat_frame(const Op1fFrame* now) OP1F_NAMED("laundromat_frame");
extern "C" void laundromat_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_laundromat, "laundromat.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/laundromat.cpp", 1, "laundromat: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_laundromat, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/laundromat.cpp", 1, "laundromat: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_laundromat || !(how & (u32)OP1F_SHOWN_UP)) {
        page.up = 0;
        for (int k = 0; k < KNOBS; ++k) { shift_ticks[k] = 0; page.key[k] = 0x7fffffff; }
        return;
    }
    if (!page.up) { hide_all(); page.whole = AGAIN; }
    page.up = 1;
    step_knobs(where);
    paint(where, how, now->shift ? 1u : 0u);
    redraw();
}
