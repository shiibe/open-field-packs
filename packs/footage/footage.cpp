#include "build_r6e_card.h"
#include "footage_dsp.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_footage OP1F_NAMED("op1f_card_footage");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024, QUIET = 64 };
enum { CELLS = 3, SPECKS = 10, STEP = 2, UNHEARD = -1000, TEXT = 48 };

static const char KEY[] = "footage_shift";

static_assert(sizeof(VhState) == 2100, "recipe.json's state_bytes is the state's size");

extern "C" void footage_process(const Op1fEffectBlock* now) OP1F_NAMED("footage_process");
extern "C" void footage_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)VH_FRAMES) return;
    vh_process(now->place, (VhState*)now->state, now->values, now->period, now->playing, now->fresh, now->left, now->right);
}

// How far each mode's delay swings (16ths of a sample) as a fraction's inverse; the rate words' widths and the text's
// space and digit cell (Q10 px); bigfoot's hips and shoulders on the screen at home (Q10).
static const int SWING[VH_MODES] = {2541, 2258, 1306, 1835, 247}, SWING_INVERSE[VH_MODES] = {105642, 118878, 205605, 146287, 1086783};
static const int RATE_W[VH_RATES] = {39813, 39813, 39813, 21135, 21135, 21135};
enum { FREE_W = 51118, SPACE_W = 5652, CELL_W = 8110, GAP_W = 1966, HIP_X = 245760, HIP_Y = 144179, SHOULDER_X = 253624, SHOULDER_Y = 78643 };
enum { CLOCK = 5, WALK = 4294967, STRIDES = 22, EVERY = 3 };

static volatile u32 shown_where, shown_how, dirty[3];
static volatile int knob_ticks[2], shift_ticks[KNOBS];
static struct {
    u32 stood, refusal_said, asked, off, tick, walk, band, read_all, frames;
    int cell[KNOBS], clock[CLOCK], drawn[CLOCK];
    void* document;
} page;
static struct {
    void *bleed_b, *bleed_r, *speck[SPECKS], *band, *off, *dot, *eyes, *eye_side;
    void *fig, *leg_n, *leg_f, *arm_n, *arm_f;
    void *name[KNOBS][2], *num[KNOBS][CELLS][10], *mode[VH_MODES], *rate[VH_RATES], *tc[CLOCK][10], *rnum[3][10], *rate_hz;
} part;

extern "C" void footage_shown(unsigned where, unsigned how) OP1F_NAMED("footage_shown");
extern "C" void footage_shown(unsigned where, unsigned how) {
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
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)VH_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void footage_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("footage_changed");
extern "C" void footage_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) dirty[place >> 5] = dirty[place >> 5] | (1u << (place & 31));
}

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_footage, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) vh_extra[place][j] = k == KNOBS ? (found[j] > 101 ? 101 : found[j]) : 0;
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
        put_number(digits, vh_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_footage, (u32)where, which, KEY, text);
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

// sin of a phase (a whole turn is 2^32) in 1024ths
static int sine1024(u32 phase) { return vh_sin(phase) >> 5; }

static u32 hash12(u32 k, u32 c) { return ((k + 1u) * 2654435761u ^ (c + 7u) * 40503u) >> 20; }

static void* node(const char* name) { return op1f_node(page.document, name); }

static void* node_of(const char* stem, int a, int b) {
    char s[16];
    u32 at = 0;
    while (stem[at] && at < 10u) { s[at] = stem[at]; ++at; }
    if (a >= 0) s[at++] = (char)('0' + a);
    if (b >= 0) { s[at++] = '_'; s[at++] = (char)('0' + b); }
    s[at] = 0;
    return node(s);
}

// The third digit cell only ever holds the 0 of 100 (left-aligned) or its 1 (right-aligned).
static const char HUNDRED[KNOBS] = {'0', '1', '0', '1'};

static void find_parts() {
    part.bleed_b = node("bleed_b");
    part.bleed_r = node("bleed_r");
    part.band = node("band");
    part.off = node("status_off");
    part.dot = node("dot");
    part.eyes = node("eyes");
    part.eye_side = node("eye_side");
    part.fig = node("fig_w");
    part.leg_n = node("leg_n_w");
    part.leg_f = node("leg_f_w");
    part.arm_n = node("arm_n_w");
    part.arm_f = node("arm_f_w");
    for (int k = 0; k < SPECKS; ++k) part.speck[k] = node_of("speck_", k, -1);
    for (int i = 0; i < KNOBS; ++i) {
        for (int layer = 0; layer < 2; ++layer) part.name[i][layer] = node_of("name_", i, layer);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) {
                char s[10] = {'n', 'u', 'm', '_', (char)('0' + i), '_', (char)('0' + c), '_', (char)('0' + d), 0};
                part.num[i][c][d] = c == 2 && '0' + d != HUNDRED[i] ? 0 : node(s);
            }
        page.cell[i] = 0x7fffffff;
    }
    for (int c = 0; c < CLOCK; ++c)
        for (int d = 0; d < 10; ++d) {
            static const int TOP[CLOCK] = {9, 5, 9, 5, 9};
            char s[7] = {'t', 'c', '_', (char)('0' + c), '_', (char)('0' + d), 0};
            part.tc[c][d] = d > TOP[c] || (c == 0 && d == 0) ? 0 : node(s);
        }
    for (int k = 0; k < VH_MODES; ++k) part.mode[k] = node_of("mode_", k, -1);
    for (int k = 0; k < VH_RATES; ++k) part.rate[k] = node_of("rate_", k, -1);
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d) part.rnum[c][d] = node_of("rnum_", c, d);
    part.rate_hz = node("rate_hz");
    static const int START[CLOCK] = {3, 0, 4, 0, 0};
    for (int c = 0; c < CLOCK; ++c) { page.clock[c] = START[c]; page.drawn[c] = -1; }
    page.off = 2;
}

// One knob's text: its name for the layer, and the value as digits or as the mode's or the rate's word. The right-hand
// values end at the screen's edge, so their names move left by the value's width.
static void put_cell(int i, int layer, int got) {
    int key = (layer << 12) | (got & 0xfff);
    if (page.cell[i] == key) return;
    page.cell[i] = key;
    int which = i + layer * KNOBS, heard = got != UNHEARD, right = i & 1, wide = 0;
    int sync = which == 1 && heard ? vh_synced(vh_pick(got, 0, 100)) : -1, free = which == 1 && heard && sync < 0;
    int word = heard && (which == 0 || (which == 1 && sync >= 0));
    for (int k = 0; k < VH_MODES; ++k)
        if (part.mode[k] && i == 0) op1f_show(part.mode[k], word && which == 0 && k == vh_pick(got, 0, VH_MODES - 1));
    for (int k = 0; k < VH_RATES; ++k)
        if (part.rate[k] && i == 1) op1f_show(part.rate[k], word && which == 1 && k == sync);
    if (word && which == 1) wide = RATE_W[sync];
    if (i == 1) {
        int centi = free ? VH_FREE_CENTI[vh_pick(got, 0, VH_FREE - 1)] : -1, want[3] = {-1, -1, -1};
        if (free) {
            want[0] = want[1] = want[2] = 0;
            while (centi >= 100) { centi -= 100; ++want[0]; }
            while (centi >= 10) { centi -= 10; ++want[1]; }
            want[2] = centi;
            wide = FREE_W;
        }
        if (part.rate_hz) op1f_show(part.rate_hz, free);
        for (int c = 0; c < 3; ++c)
            for (int d = 0; d < 10; ++d)
                if (part.rnum[c][d]) op1f_show(part.rnum[c][d], d == want[c]);
    }
    char digits[4] = {0};
    u32 n = 0;
    if (!word && !free && heard) {
        put_number(digits, vh_pick(got, 0, 100));
        while (digits[n]) ++n;
        wide = (int)n * CELL_W - GAP_W;
    }
    for (u32 c = 0; c < (u32)CELLS; ++c) {
        int want = c >= n ? -1 : right ? digits[n - 1 - c] - '0' : digits[c] - '0';
        for (int d = 0; d < 10; ++d)
            if (part.num[i][c][d]) op1f_show(part.num[i][c][d], d == want);
    }
    for (int l = 0; l < 2; ++l) {
        if (!part.name[i][l]) continue;
        op1f_show(part.name[i][l], l == layer);
        if (right) moved(part.name[i][l], wide ? -(wide + SPACE_W) : 0, 0);
    }
}

static int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

// A turn of `turn` (a whole turn is 2^32) about (px, py), for a part drawn 0.8 as wide as it is tall: S R S^-1.
static void turn_about(void* p, u32 turn, int dx, int dy, int px, int py) {
    int c = sine1024(turn + 0x40000000u), s = sine1024(turn);
    int b = (s * 1280) >> 10, cc = -((s * 819) >> 10);
    move(p, c, b, cc, c, dx + px - ((c * (px >> 10)) + cc * (py >> 10)), dy + py - ((b * (px >> 10)) + c * (py >> 10)));
}

static void tick_clock() {
    static const int TOP[CLOCK] = {9, 5, 9, 5, 9};
    for (int c = CLOCK - 1; c >= 0; --c) {
        if (page.clock[c] < TOP[c]) { ++page.clock[c]; return; }
        page.clock[c] = c ? 0 : 1;
    }
}

static void paint(u32 where, u32 how, u32 layer) {
    int v[VH_VALUES];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        if (op1f_param_heard(&op1f_card_footage, ASK, where, (u32)i, &got) != 0) got = UNHEARD;
        v[i] = got;
        v[i + KNOBS] = vh_extra_of(where, i);
    }
    for (int i = 0; i < KNOBS; ++i) put_cell(i, (int)layer, v[i + (int)layer * KNOBS]);
    ++page.tick;

    int mode = v[VH_MODE] == UNHEARD ? VH_VHS : vh_pick(v[VH_MODE], 0, VH_MODES - 1);
    int depth = v[VH_DEPTH] == UNHEARD ? 0 : clamp(v[VH_DEPTH], 0, 100), mix = v[VH_MIX] == UNHEARD ? 0 : clamp(v[VH_MIX], 0, 100);
    int tone = v[VH_TONE], hiss = v[VH_HISS], track = v[VH_TRACK], width = v[VH_WIDTH], warb = mode < VH_I;
    int loud = where < (u32)VH_PLACES && vh_loud[where] > (u32)QUIET;
    u32 seen = where < (u32)VH_PLACES ? vh_seen[where] : 0;
    int ol = loud ? (short)(seen >> 16) : 0, orr = loud ? (short)(seen & 0xffffu) : 0;
    ol = (clamp(ol, -2 * SWING[mode], 2 * SWING[mode]) * SWING_INVERSE[mode]) >> 16;
    orr = (clamp(orr, -2 * SWING[mode], 2 * SWING[mode]) * SWING_INVERSE[mode]) >> 16;

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        if (part.off) op1f_show(part.off, (int)off);
        page.off = off;
    }
    if (++page.frames >= 60u) { page.frames = 0; tick_clock(); }
    if (page.tick & (u32)EVERY) return;

    int shake_x = (ol * depth * 13) >> 10, shake_y = (orr * depth * 6) >> 10;
    if (loud && warb) {
        shake_x += (sine1024(page.tick * 0x0fa00000u) * depth * 14) >> 10;
        shake_y += (sine1024(page.tick * 0x0b800000u) * depth * 10) >> 10;
    }
    int spread = ((((150 + 7 * depth) * 1000) * (160 - tone)) * 13) >> 17;
    u32 angle = (u32)(100 - width) * 10737418u;
    int cs = sine1024(angle + 0x40000000u), sn = sine1024(angle);
    show(part.bleed_r, depth > 3);
    show(part.bleed_b, depth > 3);

    page.walk += (u32)(WALK + (warb ? (ol * (WALK >> 12)) >> 2 : 0));
    u32 off_middle = page.walk >= 0x80000000u ? page.walk - 0x80000000u : 0x80000000u - page.walk;
    int look = off_middle < (u32)(mix * mix) * 214748u;
    int stride = sine1024(page.walk * (u32)STRIDES), half = look ? 1 : 0;
    int bob = ((stride < 0 ? -stride : stride) * 2621) >> 10;
    int x = (int)(((page.walk >> 12) * 592u) >> 10) - 304 * Q, y = -bob;
    u32 leg = (u32)((stride * 186413) >> half), arm = (u32)((stride * 209715) >> half);
    int kr = (spread * (2458 + ((ol * 1638) >> 12))) >> 12, kb = -((spread * (2458 + ((orr * 1638) >> 12))) >> 12);
    moved(part.bleed_r, x + ((kr * cs) >> 10) + shake_x, y + ((kr * sn) >> 10) + shake_y);
    moved(part.bleed_b, x + ((kb * cs) >> 10) + shake_x, y + ((kb * sn) >> 10) + shake_y);
    moved(part.fig, x, y);
    turn_about(part.leg_n, leg, 0, 0, HIP_X, HIP_Y);
    turn_about(part.leg_f, 0u - leg, 0, 0, HIP_X, HIP_Y);
    turn_about(part.arm_n, 0u - arm, 0, 0, SHOULDER_X, SHOULDER_Y);
    turn_about(part.arm_f, arm, 0, 0, SHOULDER_X, SHOULDER_Y);
    show(part.eyes, look);
    show(part.eye_side, !look);
    show(part.dot, !((page.tick >> 5) & 1u));
    for (int c = 0; c < CLOCK; ++c) {
        if (page.drawn[c] == page.clock[c]) continue;
        for (int d = 0; d < 10; ++d)
            if (part.tc[c][d] && (page.drawn[c] < 0 || d == page.drawn[c])) op1f_show(part.tc[c][d], 0);
        if (part.tc[c][page.clock[c]]) op1f_show(part.tc[c][page.clock[c]], 1);
        page.drawn[c] = page.clock[c];
    }

    int lit = loud ? (hiss * SPECKS * 655) >> 16 : 0;
    for (int k = 0; k < SPECKS; ++k) {
        show(part.speck[k], k < lit);
        if (k < lit)
            moved(part.speck[k], (int)((hash12((u32)k, page.tick) * 480u) >> 12) * Q, (int)((hash12((u32)k + 99u, page.tick) * 224u) >> 12) * Q);
    }

    if (loud) page.band += 0x01400000u + (u32)track * 0x00060000u;
    int band_y = (int)(((page.band >> 16) * 291u) >> 16);
    show(part.band, loud && track > 5 && band_y < 224);
    moved(part.band, 0, band_y * Q);

}

// Mode moves one step a tick; rate turns smoothly, its left half a free speed, its right half locked to the tempo; with shift, the four knobs turn tone, hiss, track and width, which the pack keeps.
extern "C" int footage_input(const Op1fInput* e) OP1F_NAMED("footage_input");
extern "C" int footage_input(const Op1fInput* e) {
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
        if (op1f_param_get(&op1f_card_footage, ASK, where, (u32)i, &now) == 0)
            op1f_param_set(&op1f_card_footage, ASK, where, (u32)i, clamp(now + ticks, 0, VH_HIGH[i]));
    }
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)VH_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        vh_extra[where][k] = clamp(vh_extra_of(where, k) + ticks * STEP, 0, 100) + 1;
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

extern "C" void footage_frame(const Op1fFrame* now) OP1F_NAMED("footage_frame");
extern "C" void footage_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_footage, "footage.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/footage.cpp", 1, "footage: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_footage, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/footage.cpp", 1, "footage: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_footage || !(how & (u32)OP1F_SHOWN_UP)) {
        knob_ticks[0] = knob_ticks[1] = 0;
        for (int k = 0; k < KNOBS; ++k) shift_ticks[k] = 0;
        return;
    }
    step_knobs(where);
    paint(where, how, now->shift ? 1u : 0u);
}
