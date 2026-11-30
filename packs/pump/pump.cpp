#include "build_r6e_card.h"
#include "pump_dsp.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_pump OP1F_NAMED("op1f_card_pump");

enum { ASK = 0, VALUES = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, Q = 1024, QUIET = 64, PULSES = 5, SPITS = 6, PATH = 64 };
enum { DEG = 11930465, INPUT_LEVEL_2 = 36, RATE_KNOB = 1 };

extern "C" void pump_process(const Op1fEffectBlock* now) OP1F_NAMED("pump_process");
extern "C" void pump_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)PP_FRAMES) return;
    pp_process(now->place, (PpState*)now->state, now->values, now->period, now->playing, now->fresh, now->left, now->right);
}

enum { CELLS = 3, RATES = 5 };
static const u32 FROM_RIGHT[VALUES] = {0, 1, 0, 1};

// Points along the discharge pipe's centreline, and the turn that lays a pulse along it, in 1024ths.
static const short PATH_X[PATH] = {240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 241, 242, 245, 248, 251, 255, 259, 262, 266, 270, 273, 277, 281, 284, 288, 291, 295, 299, 302, 306, 310, 313, 317, 321, 324, 328, 331, 333, 335, 336, 336};
static const short PATH_Y[PATH] = {160, 156, 153, 149, 145, 142, 138, 134, 131, 127, 123, 120, 116, 112, 109, 105, 102, 98, 94, 91, 87, 83, 80, 76, 72, 69, 65, 61, 58, 54, 50, 47, 43, 39, 36, 33, 31, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 31, 33, 36, 39, 43, 46};
static const short PATH_C[PATH] = {-1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1022, -970, -851, -675, -453, -200, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 200, 453, 675, 851, 970, 1022, 1024};
static const short PATH_S[PATH] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -67, -329, -569, -770, -918, -1004, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1004, -918, -770, -569, -329, -67, 0};

static volatile u32 shown_where, shown_how;
static volatile int rate_ticks;
static struct {
    u32 stood, refusal_said, asked, off, tick, wheel;
    int values[VALUES];
    void* document;
} page;
static struct {
    void *water, *wheel, *pump, *led_on, *flt, *pulse[PULSES], *spit[SPITS], *num[VALUES][CELLS][10], *rate[RATES], *off;
} part;

extern "C" void pump_shown(unsigned where, unsigned how) OP1F_NAMED("pump_shown");
extern "C" void pump_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

// What each part was last told, so a part that has not changed is not sent again (each change redraws the page).
enum { KEPT = 24 };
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

// sin of a phase (a whole turn is 2^32) in 1024ths, a parabola tightened toward the true curve
static int sine1024(u32 phase) {
    int x = (int)phase >> 16, a = x < 0 ? -x : x, y = (x * (32768 - a)) >> 13;
    y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
    int ya = y < 0 ? -y : y;
    return (y + ((7373 * (((y * ya) >> 15) - y)) >> 15)) >> 5;
}

static void turned(void* p, u32 angle, int cx, int cy) {
    int c = sine1024(angle + 0x40000000u), s = sine1024(angle);
    move(p, c, s, -s, c, cx * Q - ((c * cx - s * cy)), cy * Q - ((s * cx + c * cy)));
}

static void* node(const char* stem, int index) {
    char name[24];
    u32 n = 0;
    while (stem[n] && n < 20u) { name[n] = stem[n]; ++n; }
    if (index >= 0) name[n++] = (char)('0' + index);
    name[n] = 0;
    return op1f_node(page.document, name);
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

// The picture's digits are parts named num<value>_<cell>_<digit>; a value set from the right counts its cells from there.
static void find_digits(int i) {
    for (int c = 0; c < CELLS; ++c)
        for (int d = 0; d < 10; ++d) {
            if (c == 2 && d != (FROM_RIGHT[i] ? 1 : 0)) continue;
            char name[12] = {'n', 'u', 'm', (char)('0' + i), '_', (char)('0' + c), '_', (char)('0' + d), 0};
            part.num[i][c][d] = op1f_node(page.document, name);
        }
}

static void find_parts() {
    part.water = node("water", -1);
    part.wheel = node("wheel", -1);
    part.pump = node("pump", -1);
    part.led_on = node("led_on", -1);
    part.flt = node("float", -1);
    for (int k = 0; k < PULSES; ++k) part.pulse[k] = node("pulse_", k);
    for (int k = 0; k < SPITS; ++k) part.spit[k] = node("spit_", k);
    for (int i = 0; i < VALUES; ++i) {
        if (i != PP_RATE) find_digits(i);
        page.values[i] = -1000 - 1;
    }
    for (int k = 0; k < RATES; ++k) part.rate[k] = node("rate_", k);
    part.off = node("status_off", -1);
    if (part.off) op1f_show(part.off, 0);
    page.off = 0;
}

// A value's digits shown in its cells, every other digit hidden; -1000 (not heard) hides them all.
static void put_value(int i, int got) {
    if (i == PP_RATE) {
        for (int k = 0; k < RATES; ++k)
            if (part.rate[k]) op1f_show(part.rate[k], got != -1000 && k == pp_pick(got, 0, 4));
        return;
    }
    char words[8] = {0};
    u32 n = 0;
    if (got != -1000) {
        put_number(words, pp_pick(got, 0, 100));
        while (words[n]) ++n;
    }
    for (u32 c = 0; c < (u32)CELLS; ++c) {
        int want = c < n ? words[FROM_RIGHT[i] ? n - 1 - c : c] - '0' : -1;
        for (int d = 0; d < 10; ++d)
            if (part.num[i][c][d]) op1f_show(part.num[i][c][d], d == want);
    }
}

static int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static void paint(u32 where, u32 how) {
    int v[VALUES];
    for (int i = 0; i < VALUES; ++i) {
        int got = 0;
        if (op1f_param_heard(&op1f_card_pump, ASK, where, (u32)i, &got) != 0) got = -1000;
        v[i] = got;
        if (got != page.values[i]) {
            put_value(i, got);
            page.values[i] = got;
        }
    }
    ++page.tick;

    u32 aim = (u32)(v[PP_RATE] < 0 ? 0 : pp_pick(v[PP_RATE], 0, 4) * 75) * (u32)DEG;
    int turn = (int)(aim - page.wheel);
    page.wheel = turn > 4 * DEG || turn < -4 * DEG ? page.wheel + (u32)(turn >> 2) : aim;
    turned(part.wheel, page.wheel, 240, 114);

    u32 seen = where < (u32)PP_PLACES ? pp_seen[where] : 0x80000000u, loud = where < (u32)PP_PLACES ? pp_loud[where] : 0;
    u32 gain = seen >> 16, phase = seen & 0xffffu;
    int push = loud > (u32)QUIET ? 32768 - (int)gain : 0, depth = v[PP_DEPTH] < 0 ? 0 : v[PP_DEPTH];
    if (push == 0) gain = 32768;

    int level = 190 * Q - 6390 - (int)((73482u * gain) >> 15);
    moved(part.water, (sine1024(page.tick * 0x0c000000u) * push * 3) >> 16, level - 196 * Q);
    moved(part.flt, 0, clamp(level - 4 * Q, 111 * Q, 153 * Q) - 153 * Q);

    int running = push > 2621, shake = (push * 1434) >> 15;
    moved(part.pump, running ? ((page.tick & 1u) ? shake : -shake) : 0, 0);
    show(part.led_on, running);

    for (int k = 0; k < PULSES; ++k) {
        u32 at = (((phase * 3u + (u32)k * 13107u) & 0xffffu) * (u32)PATH) >> 16;
        int c = PATH_C[at], s = PATH_S[at];
        show(part.pulse[k], push > 3932 && depth > 5);
        move(part.pulse[k], c, s, -s, c, PATH_X[at] * Q - (c * 240 - s * 160), PATH_Y[at] * Q - (s * 240 + c * 160));
    }

    for (int k = 0; k < SPITS; ++k) {
        u32 age = (phase * 4u + (u32)k * 10923u) & 0xffffu, fall = age * 4u > 65536u ? 65536u : age * 4u;
        u32 run = age * 4u > 65536u ? ((age * 4u - 65536u) * 21845u) >> 24 : 0;
        int x = 336 * Q + ((int)((k * 5) & 7) - 3) * 410 + (int)((run * run * 50u) >> 6);
        int slope = x < 372 * Q ? 59 * Q + (((x - 324 * Q) * 117) >> 10) : 66048;
        int y = fall < 65536u ? 55 * Q + (int)(((int)fall * (slope - 57958)) >> 16) : slope - 1638;
        show(part.spit[k], push > 6554);
        moved(part.spit[k], x - 336 * Q, y - 55 * Q);
    }

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        if (part.off) op1f_show(part.off, (int)off);
        page.off = off;
    }
}

// The rate knob moves one rate a tick, as a turn that fills its range would take many.
extern "C" int pump_input(const Op1fInput* e) OP1F_NAMED("pump_input");
extern "C" int pump_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key != (u32)RATE_KNOB) return 0;
    rate_ticks = rate_ticks + (e->turn > 0 ? 1 : e->turn < 0 ? -1 : 0);
    return 1;
}

static void step_rate(u32 where) {
    int ticks = rate_ticks, now = 0;
    if (!ticks) return;
    rate_ticks = rate_ticks - ticks;
    if (op1f_param_get(&op1f_card_pump, ASK, where, PP_RATE, &now) == 0)
        op1f_param_set(&op1f_card_pump, ASK, where, PP_RATE, clamp(now + ticks, 0, 4));
}

extern "C" void pump_frame(const Op1fFrame* now) OP1F_NAMED("pump_frame");
extern "C" void pump_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_pump, "pump.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/pump.cpp", 1, "pump: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_pump, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/pump.cpp", 1, "pump: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_pump || !(how & (u32)OP1F_SHOWN_UP)) {
        rate_ticks = 0;
        return;
    }
    step_rate(where);
    paint(where, how);
}
