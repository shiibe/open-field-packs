#include "build_r6e_card.h"
#include "flamingo_dsp.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_flamingo OP1F_NAMED("op1f_card_flamingo");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024, QUIET = 64 };
enum { CELLS = 3, STEP = 2, UNHEARD = -1000, TEXT = 48 };

static const char KEY[] = "flamingo_shift";

extern "C" void flamingo_process(const Op1fEffectBlock* now) OP1F_NAMED("flamingo_process");
extern "C" void flamingo_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)FL_FRAMES) return;
    fl_process(now->place, (FlState*)now->state, now->values, now->period, now->playing, now->fresh, now->left, now->right);
}

// The pond's middle, where the rings spread from (px); the text's digit cell and gap (Q10 px).
enum { POND_X = 246, POND_Y = 158, CELL_W = 8786, GAP_W = 2130, EVERY = 3, RINGS = 4, POSES = 15, SIZES = 3 };

static volatile u32 shown_where, shown_how, dirty[3];
static volatile int knob_ticks[2], shift_ticks[KNOBS];
static struct {
    u32 stood, refusal_said, asked, off, tick, ripple, read_all, up, nudge, song;
    void* neck;
    int cell[KNOBS];
    void* document;
} page;
static struct {
    void *bird, *pads_l, *pads_r, *flock[2], *sun, *moon, *dunk, *sing[2], *necks, *still, *neck[SIZES][POSES], *ring[RINGS], *off, *rate_hz, *sign_minus, *sign_plus;
    void *name[KNOBS][2], *digits[KNOBS], *num[KNOBS][CELLS][10], *mode[FL_MODES], *rate[FL_RATES], *rnum[3][10], *note[12], *oct[4];
} part;

extern "C" void flamingo_shown(unsigned where, unsigned how) OP1F_NAMED("flamingo_shown");
extern "C" void flamingo_shown(unsigned where, unsigned how) {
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
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)FL_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void flamingo_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("flamingo_changed");
extern "C" void flamingo_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) dirty[place >> 5] = dirty[place >> 5] | (1u << (place & 31));
}

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_flamingo, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) fl_extra[place][j] = k == KNOBS ? (found[j] > 101 ? 101 : found[j]) : 0;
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
        put_number(digits, fl_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_flamingo, (u32)where, which, KEY, text);
}

// What each moving part was last told, so a part that has not changed is not sent again (each change redraws the page).
enum { KEPT = 48 };
static struct Kept { void* p; int m[6], on; } kept[KEPT];
static u32 kept_count;

static Kept* kept_of(void* p) {
    for (u32 i = 0; i < kept_count; ++i)
        if (kept[i].p == p) return &kept[i];
    if (kept_count >= (u32)KEPT) return 0;
    Kept* k = &kept[kept_count++];
    k->p = p;
    k->m[0] = 0x7fffffff;
    k->on = -1;
    return k;
}

static void move(void* p, int a, int b, int c, int d, int e, int f) {
    if (!p) return;
    Kept* k = kept_of(p);
    if (k && k->m[0] == a && k->m[1] == b && k->m[2] == c && k->m[3] == d && k->m[4] == e && k->m[5] == f) return;
    if (k) { k->m[0] = a; k->m[1] = b; k->m[2] = c; k->m[3] = d; k->m[4] = e; k->m[5] = f; }
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(p, m);
}

static void show(void* p, int on) {
    if (!p) return;
    Kept* k = kept_of(p);
    if (k && k->on == (on != 0)) return;
    if (k) k->on = on != 0;
    op1f_show(p, on);
}

static void moved(void* p, int dx, int dy) { move(p, Q, 0, 0, Q, dx, dy); }

static void* node(const char* name) { return op1f_node(page.document, name); }

static void* node_of(const char* stem, int a, int b) {
    char s[16];
    u32 at = 0;
    while (stem[at] && at < 10u) { s[at] = stem[at]; ++at; }
    if (a >= 10) { s[at++] = '1'; a -= 10; }
    if (a >= 0) s[at++] = (char)('0' + a);
    if (b >= 0) { s[at++] = '_'; if (b >= 10) { s[at++] = '1'; b -= 10; } s[at++] = (char)('0' + b); }
    s[at] = 0;
    return node(s);
}

// The third digit cell only ever holds the 0 of 100 (left-aligned) or its 1 (right-aligned).
static const char HUNDRED[KNOBS] = {'0', '0', '0', '1'};

static void find_parts() {
    part.bird = node("bird");
    part.pads_l = node("pads_l");
    part.pads_r = node("pads_r");
    part.sun = node("sun");
    part.moon = node("moon");
    part.dunk = node("neck_dunk");
    for (int k = 0; k < 2; ++k) {
        part.flock[k] = node_of("flock_", k, -1);
        part.sing[k] = node_of("sing_", k, -1);
    }
    part.necks = node("necks");
    part.still = node("neck_still");
    for (int z = 0; z < SIZES; ++z)
        for (int k = 0; k < POSES; ++k) part.neck[z][k] = node_of("neck_", z, k);
    for (int k = 0; k < RINGS; ++k) part.ring[k] = node_of("ring_", k, -1);
    page.neck = part.still;
    part.off = node("status_off");
    part.rate_hz = node("rate_hz");
    part.sign_minus = node("sign_minus");
    part.sign_plus = node("sign_plus");
    for (int i = 0; i < KNOBS; ++i) {
        for (int layer = 0; layer < 2; ++layer) part.name[i][layer] = node_of("name_", i, layer);
        part.digits[i] = node_of("digits_", i, -1);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) {
                char s[10] = {'n', 'u', 'm', '_', (char)('0' + i), '_', (char)('0' + c), '_', (char)('0' + d), 0};
                part.num[i][c][d] = c == 2 && '0' + d != HUNDRED[i] ? 0 : node(s);
            }
        page.cell[i] = 0x7fffffff;
    }
    for (int k = 0; k < FL_MODES; ++k) part.mode[k] = node_of("mode_", k, -1);
    for (int k = 0; k < FL_RATES; ++k) part.rate[k] = node_of("rate_", k, -1);
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d) part.rnum[c][d] = node_of("rnum_", c, d);
    for (int k = 0; k < 12; ++k) {
        char s[8] = {'n', 'o', 't', 'e', '_', (char)(k < 10 ? '0' + k : '1'), (char)(k < 10 ? 0 : '0' + k - 10), 0};
        part.note[k] = node(s);
    }
    for (int k = 0; k < 4; ++k) part.oct[k] = node_of("oct_", k + 2, -1);
    page.off = 2;
}

static void show_digits(void* (*cells)[10], int count, int n, int right) {
    char digits[4] = {0};
    u32 len = 0;
    if (n >= 0) {
        put_number(digits, n);
        while (digits[len]) ++len;
    }
    for (int c = 0; c < count; ++c) {
        int want = c >= (int)len ? -1 : right ? digits[len - 1 - c] - '0' : digits[c] - '0';
        for (int d = 0; d < 10; ++d)
            if (cells[c][d]) op1f_show(cells[c][d], d == want);
    }
}

// One knob's text: its name for the layer, and the value as digits, a word, a speed in hertz, a signed amount or (manual
// in tune mode) a note. The row is justified: the first column from the left edge, the middle two centred, the last
// to the right edge, so the middle numbers move left by half their width and the last one's sign sits just before it.
static void put_cell(int i, int layer, int got, int tune) {
    int key = (layer << 12) | (tune << 13) | (got & 0xfff);
    if (page.cell[i] == key) return;
    page.cell[i] = key;
    int which = i + layer * KNOBS, heard = got != UNHEARD, number = -1;
    int sync = which == 1 && heard ? fl_synced(fl_pick(got, 0, 100)) : -1, free = which == 1 && heard && sync < 0;
    int note = which == 4 && heard && tune ? fl_note(fl_pick(got, 0, 100)) : -1, sign = 0;
    if (i == 0)
        for (int k = 0; k < FL_MODES; ++k)
            if (part.mode[k]) op1f_show(part.mode[k], which == 0 && heard && k == fl_pick(got, 0, FL_MODES - 1));
    if (i == 0) {
        int name = note, oct = 0;
        while (name >= 12) { name -= 12; ++oct; }
        for (int k = 0; k < 12; ++k)
            if (part.note[k]) op1f_show(part.note[k], note >= 0 && k == name);
        for (int k = 0; k < 4; ++k)
            if (part.oct[k]) op1f_show(part.oct[k], note >= 0 && k == oct);
    }
    if (i == 1) {
        for (int k = 0; k < FL_RATES; ++k)
            if (part.rate[k]) op1f_show(part.rate[k], which == 1 && heard && k == sync);
        int centi = free ? FL_FREE_CENTI[fl_pick(got, 0, FL_FREE - 1)] : -1, want[3] = {-1, -1, -1};
        if (free) {
            want[0] = want[1] = want[2] = 0;
            while (centi >= 100) { centi -= 100; ++want[0]; }
            while (centi >= 10) { centi -= 10; ++want[1]; }
            want[2] = centi;
        }
        if (part.rate_hz) op1f_show(part.rate_hz, free);
        for (int c = 0; c < 3; ++c)
            for (int d = 0; d < 10; ++d)
                if (part.rnum[c][d]) op1f_show(part.rnum[c][d], d == want[c]);
    }
    if (heard && which != 0 && which != 1 && note < 0) {
        number = fl_pick(got, 0, 100);
        if (which == 3) {
            number = (number - 50) * 2;
            sign = number < 0 ? -1 : number > 0 ? 1 : 0;
            number = number < 0 ? -number : number;
        }
    }
    int wide = number < 0 ? 0 : (number >= 100 ? 3 : number >= 10 ? 2 : 1) * CELL_W - GAP_W;
    show_digits(part.num[i], CELLS, number, i == 3);
    if (i == 1 || i == 2) moved(part.digits[i], -(wide >> 1), 0);
    if (i == 3) {
        if (part.sign_minus) { op1f_show(part.sign_minus, sign < 0); moved(part.sign_minus, -(wide + GAP_W), 0); }
        if (part.sign_plus) { op1f_show(part.sign_plus, sign > 0); moved(part.sign_plus, -(wide + GAP_W), 0); }
    }
    for (int l = 0; l < 2; ++l)
        if (part.name[i][l]) op1f_show(part.name[i][l], l == layer);
}

static int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static void paint(u32 where, u32 how, u32 layer) {
    int v[FL_VALUES];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        if (op1f_param_heard(&op1f_card_flamingo, ASK, where, (u32)i, &got) != 0) got = UNHEARD;
        v[i] = got;
        v[i + KNOBS] = fl_extra_of(where, i);
    }
    int mode = v[FL_MODE] == UNHEARD ? FL_JET : fl_pick(v[FL_MODE], 0, FL_MODES - 1), tune = mode == FL_TUNE;
    for (int i = 0; i < KNOBS; ++i) put_cell(i, (int)layer, v[i + (int)layer * KNOBS], tune);
    ++page.tick;

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        if (part.off) op1f_show(part.off, (int)off);
        page.off = off;
    }
    if (page.tick & (u32)EVERY) return;

    int depth = v[FL_DEPTH] == UNHEARD ? 0 : clamp(v[FL_DEPTH], 0, 100), color = v[FL_COLOR] == UNHEARD ? 50 : clamp(v[FL_COLOR], 0, 100);
    u32 phase = where < (u32)FL_PLACES ? fl_phase[where] : 0;
    int bottom = phase < 0x20000000u || phase >= 0xe0000000u;
    void* neck = mode == FL_TAPE && depth > 5 && bottom ? part.dunk : depth <= 5 ? part.still : part.neck[depth <= 40 ? 0 : depth <= 75 ? 1 : 2][((phase >> 16) * (u32)POSES) >> 16];
    if (tune) neck = part.neck[0][(page.tick >> 2) & 1u ? 0 : 7];
    if (!page.up) {
        page.up = 1;
        if (part.still) op1f_show(part.still, 0);
        if (part.dunk) op1f_show(part.dunk, 0);
        for (int z = 0; z < SIZES; ++z)
            for (int k = 0; k < POSES; ++k)
                if (part.neck[z][k]) op1f_show(part.neck[z][k], 0);
        page.neck = 0;
    }
    if (neck && neck != page.neck) {
        if (page.neck) op1f_show(page.neck, 0);
        op1f_show(neck, 1);
        page.neck = neck;
        page.nudge ^= 1u;
        moved(part.necks, (int)page.nudge, 0);
    }

    int manual = v[FL_MANUAL], mix = v[FL_MIX], tone = v[FL_TONE], width = v[FL_WIDTH];
    int wade = (manual - 50) * 819;
    moved(part.bird, wade, 0);
    moved(part.pads_l, -width * 256, 0);
    moved(part.pads_r, width * 256, 0);
    show(part.flock[0], mix > 33);
    show(part.flock[1], mix > 66);
    show(part.sun, tone >= 50);
    show(part.moon, tone < 50);
    moved(tone >= 50 ? part.sun : part.moon, 0, (70 - (tone >= 50 ? tone - 50 : 50 - tone)) * Q);
    page.song += 0x0a000000u;
    for (int k = 0; k < 2; ++k) {
        int ph = (int)((page.song + (u32)k * 0x80000000u) >> 16);
        show(part.sing[k], tune);
        if (tune) moved(part.sing[k], 296 * Q + wade + ((24 * ph) >> 6), (24 - ((22 * ph) >> 16)) * Q);
    }

    int strength = color < 50 ? 50 - color : color - 50, rings = (strength * 82) >> 10;
    page.ripple += 0x08000000u;
    for (int k = 0; k < RINGS; ++k) {
        int ph = (int)((page.ripple + (u32)k * 0x40000000u) >> 16);
        show(part.ring[k], k < rings);
        if (k < rings) move(part.ring[k], 410 + ((2458 * ph) >> 16), 0, 0, 307 + ((1024 * ph) >> 16), POND_X * Q + wade, POND_Y * Q);
    }
}

// Mode moves one step a tick; rate, depth and color turn through the firmware; with shift, the four knobs turn manual, mix, tone and width, which the pack keeps.
extern "C" int flamingo_input(const Op1fInput* e) OP1F_NAMED("flamingo_input");
extern "C" int flamingo_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= (u32)KNOBS) return 0;
    int tick = e->turn > 0 ? 1 : e->turn < 0 ? -1 : 0;
    if (e->shift) {
        shift_ticks[e->key] = shift_ticks[e->key] + tick;
        return 1;
    }
    if (e->key >= 1u) return 0;
    knob_ticks[e->key] = knob_ticks[e->key] + tick;
    return 1;
}

static void step_knobs(u32 where) {
    for (int i = 0; i < 1; ++i) {
        int ticks = knob_ticks[i], now = 0;
        if (!ticks) continue;
        knob_ticks[i] = knob_ticks[i] - ticks;
        if (op1f_param_get(&op1f_card_flamingo, ASK, where, (u32)i, &now) == 0)
            op1f_param_set(&op1f_card_flamingo, ASK, where, (u32)i, clamp(now + ticks, 0, FL_HIGH[i]));
    }
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)FL_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        fl_extra[where][k] = clamp(fl_extra_of(where, k) + ticks * STEP, 0, 100) + 1;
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

extern "C" void flamingo_frame(const Op1fFrame* now) OP1F_NAMED("flamingo_frame");
extern "C" void flamingo_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_flamingo, "flamingo.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/flamingo.cpp", 1, "flamingo: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_flamingo, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/flamingo.cpp", 1, "flamingo: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_flamingo || !(how & (u32)OP1F_SHOWN_UP)) {
        page.up = 0;
        knob_ticks[0] = knob_ticks[1] = 0;
        for (int k = 0; k < KNOBS; ++k) shift_ticks[k] = 0;
        return;
    }
    step_knobs(where);
    paint(where, how, now->shift ? 1u : 0u);
}
