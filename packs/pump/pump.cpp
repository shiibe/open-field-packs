#include "build_r6e_card.h"
#include "pump_dsp.h"
#include "pump_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_pump OP1F_NAMED("op1f_card_pump");

enum { ASK = 0, VALUES = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, Q = 1024, QUIET = 64, PULSES = 5, SPITS = 6, PATH = 64 };
enum { DEG = 11930465, INPUT_LEVEL_2 = 36, AGAIN = 2, RECTS = 64 };

extern "C" void pump_process(const Op1fEffectBlock* now) OP1F_NAMED("pump_process");
extern "C" void pump_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)PP_FRAMES) return;
    pp_process(now->place, (PpState*)now->state, now->values, now->period, now->playing, now->fresh, now->left, now->right);
}

enum { CELLS = 3 };
static const u32 FROM_RIGHT[VALUES] = {0, 1, 0, 1};

// Points along the discharge pipe's centreline, and the turn that lays a pulse along it, in 1024ths.
static const short PATH_X[PATH] = {240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 240, 241, 242, 245, 248, 251, 255, 259, 262, 266, 270, 273, 277, 281, 284, 288, 291, 295, 299, 302, 306, 310, 313, 317, 321, 324, 328, 331, 333, 335, 336, 336};
static const short PATH_Y[PATH] = {160, 156, 153, 149, 145, 142, 138, 134, 131, 127, 123, 120, 116, 112, 109, 105, 102, 98, 94, 91, 87, 83, 80, 76, 72, 69, 65, 61, 58, 54, 50, 47, 43, 39, 36, 33, 31, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 30, 31, 33, 36, 39, 43, 46};
static const short PATH_C[PATH] = {-1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1022, -970, -851, -675, -453, -200, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 200, 453, 675, 851, 970, 1022, 1024};
static const short PATH_S[PATH] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -67, -329, -569, -770, -918, -1004, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1024, -1004, -918, -770, -569, -329, -67, 0};

static volatile u32 shown_where, shown_how;
static volatile int knob_ticks[VALUES];
static u32 turned_ms[VALUES];
static struct {
    u32 stood, refusal_said, asked, up, whole, off, tick, wheel, led;
    int values[VALUES];
    void* document;
} page;
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[PP_PARTS];
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;
static int idx_water, idx_wheel, idx_pump, idx_float, idx_off, idx_pulse[PULSES], idx_spit[SPITS], idx_num[VALUES][CELLS][10], idx_rate[PP_RATES];
static void* led_node;

extern "C" void pump_shown(unsigned where, unsigned how) OP1F_NAMED("pump_shown");
extern "C" void pump_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static void dirty(int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 480) x1 = 480;
    if (y1 > 224) y1 = 224;
    if (x1 <= x0 || y1 <= y0) return;
    for (u32 i = 0; i < rect_count; ++i) {
        const Rect& k = rects[i];
        if (k.life == AGAIN && k.x0 <= x0 && k.y0 <= y0 && k.x1 >= x1 && k.y1 >= y1) return;
    }
    Rect* r;
    if (rect_count < (u32)RECTS) r = &rects[rect_count++];
    else {
        r = &rects[RECTS - 1];
        x0 = x0 < r->x0 ? x0 : r->x0; y0 = y0 < r->y0 ? y0 : r->y0; x1 = x1 > r->x1 ? x1 : r->x1; y1 = y1 > r->y1 ? y1 : r->y1;
    }
    r->x0 = (short)x0; r->y0 = (short)y0; r->x1 = (short)x1; r->y1 = (short)y1; r->life = AGAIN;
}

static void dirty_part(int i) { if (i >= 0) dirty(part[i].x0, part[i].y0, part[i].x1, part[i].y1); }

static void show(int i, int on) {
    if (i < 0 || !part[i].node || part[i].on == (on != 0)) return;
    part[i].on = on != 0;
    op1f_show(part[i].node, on);
    dirty_part(i);
}

// Moves part i by a Q10 matrix (x' = (a x + c y + e) / 1024, y' = (b x + d y + f) / 1024, x and y in px).
static void move(int i, int a, int b, int c, int d, int e, int f) {
    if (i < 0 || !part[i].node) return;
    Part* p = &part[i];
    if (p->m[0] == a && p->m[1] == b && p->m[2] == c && p->m[3] == d && p->m[4] == e && p->m[5] == f) return;
    if (p->on) dirty_part(i);
    p->m[0] = a; p->m[1] = b; p->m[2] = c; p->m[3] = d; p->m[4] = e; p->m[5] = f;
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(p->node, m);
    const PpPart& r = PP_PART[i];
    int xs[4] = {r.x0, r.x1, r.x0, r.x1}, ys[4] = {r.y0, r.y0, r.y1, r.y1}, lx = 0x7fffffff, ly = 0x7fffffff, hx = -0x7fffffff, hy = -0x7fffffff;
    for (int k = 0; k < 4; ++k) {
        int x = (a * xs[k] + c * ys[k] + e) >> 10, y = (b * xs[k] + d * ys[k] + f) >> 10;
        lx = x < lx ? x : lx; hx = x > hx ? x : hx; ly = y < ly ? y : ly; hy = y > hy ? y : hy;
    }
    p->x0 = (short)(lx - 1); p->y0 = (short)(ly - 1); p->x1 = (short)(hx + 2); p->y1 = (short)(hy + 2);
    if (p->on) dirty_part(i);
}

static void moved(int i, int dx, int dy) { move(i, Q, 0, 0, Q, dx, dy); }

// sin of a phase (a whole turn is 2^32) in 1024ths, a parabola tightened toward the true curve
static int sine1024(u32 phase) {
    int x = (int)phase >> 16, a = x < 0 ? -x : x, y = (x * (32768 - a)) >> 13;
    y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
    int ya = y < 0 ? -y : y;
    return (y + ((7373 * (((y * ya) >> 15) - y)) >> 15)) >> 5;
}

static void turned(int i, u32 angle, int cx, int cy) {
    int c = sine1024(angle + 0x40000000u), s = sine1024(angle);
    move(i, c, s, -s, c, cx * Q - (c * cx - s * cy), cy * Q - (s * cx + c * cy));
}

static int find(const char* name) {
    for (int i = 0; i < PP_PARTS; ++i) {
        const char *a = PP_PART[i].name, *b = name;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return i;
    }
    return -1;
}

static int find_of(const char* stem, int index) {
    char name[24];
    u32 n = 0;
    while (stem[n] && n < 20u) { name[n] = stem[n]; ++n; }
    name[n++] = (char)('0' + index);
    name[n] = 0;
    return find(name);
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
static void find_parts() {
    for (int i = 0; i < PP_PARTS; ++i) {
        part[i].node = op1f_node(page.document, PP_PART[i].name);
        part[i].x0 = PP_PART[i].x0; part[i].y0 = PP_PART[i].y0; part[i].x1 = PP_PART[i].x1; part[i].y1 = PP_PART[i].y1;
        part[i].m[0] = Q; part[i].m[3] = Q;
    }
    idx_water = find("water");
    idx_wheel = find("wheel");
    idx_pump = find("pump");
    idx_float = find("float");
    idx_off = find("status_off");
    for (int k = 0; k < PULSES; ++k) idx_pulse[k] = find_of("pulse_", k);
    for (int k = 0; k < SPITS; ++k) idx_spit[k] = find_of("spit_", k);
    for (int k = 0; k < PP_RATES; ++k) idx_rate[k] = find_of("rate_", k);
    for (int i = 0; i < VALUES; ++i)
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) {
                char name[12] = {'n', 'u', 'm', (char)('0' + i), '_', (char)('0' + c), '_', (char)('0' + d), 0};
                idx_num[i][c][d] = find(name);
            }
    led_node = op1f_node(page.document, "led_on");
    if (!op1f_parts_1) op1f_log(2, "../src/main/pump.cpp", 1, "pump: the base cannot redraw parts of a page");
}

// Each time the page comes up every part is told again whether it shows, and the page is drawn whole.
static void fresh_page() {
    for (int i = 0; i < PP_PARTS; ++i) {
        part[i].on = !PP_PART[i].hidden;
        if (part[i].node) op1f_show(part[i].node, part[i].on);
    }
    if (led_node) op1f_show(led_node, 0);
    page.led = 0;
    for (int i = 0; i < VALUES; ++i) page.values[i] = -1000 - 1;
    page.whole = AGAIN;
    rect_count = 0;
}

// A value's digits shown in its cells, every other digit hidden; -1000 (not heard) hides them all.
static void put_value(int i, int got) {
    if (i == PP_RATE) {
        for (int k = 0; k < PP_RATES; ++k) show(idx_rate[k], got != -1000 && k == pp_pick(got, 0, PP_RATES - 1));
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
        for (int d = 0; d < 10; ++d) show(idx_num[i][c][d], d == want);
    }
}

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

    u32 aim = (u32)(v[PP_RATE] < 0 ? 0 : pp_pick(v[PP_RATE], 0, PP_RATES - 1) * 45) * (u32)DEG;
    int turn = (int)(aim - page.wheel);
    page.wheel = turn > 4 * DEG || turn < -4 * DEG ? page.wheel + (u32)(turn >> 2) : aim;
    turned(idx_wheel, page.wheel, 240, 114);

    u32 seen = where < (u32)PP_PLACES ? pp_seen[where] : 0x80000000u, loud = where < (u32)PP_PLACES ? pp_loud[where] : 0;
    u32 gain = seen >> 16, phase = seen & 0xffffu;
    int push = loud > (u32)QUIET ? 32768 - (int)gain : 0, depth = v[PP_DEPTH] < 0 ? 0 : v[PP_DEPTH];
    if (push == 0) gain = 32768;

    int level = 190 * Q - 6390 - (int)((73482u * gain) >> 15);
    moved(idx_water, (sine1024(page.tick * 0x0c000000u) * push * 3) >> 16, level - 196 * Q);
    moved(idx_float, 0, pp_pick(level - 4 * Q, 111 * Q, 153 * Q) - 153 * Q);

    u32 running = push > 2621;
    int shake = (push * 1434) >> 15;
    moved(idx_pump, running ? ((page.tick & 1u) ? shake : -shake) : 0, 0);
    if (running != page.led) {
        if (led_node) op1f_show(led_node, (int)running);
        page.led = running;
        dirty_part(idx_pump);
    }

    // Hidden drops stay where they are: a part moved while hidden would only be drawn again for nothing.
    int pulsing = push > 3932 && depth > 5;
    for (int k = 0; k < PULSES; ++k) {
        if (pulsing) {
            u32 at = (((phase * 3u + (u32)k * 13107u) & 0xffffu) * (u32)PATH) >> 16;
            int c = PATH_C[at], s = PATH_S[at];
            move(idx_pulse[k], c, s, -s, c, PATH_X[at] * Q - (c * 240 - s * 160), PATH_Y[at] * Q - (s * 240 + c * 160));
        }
        show(idx_pulse[k], pulsing);
    }

    int spitting = push > 6554;
    for (int k = 0; k < SPITS; ++k) {
        if (spitting) {
            u32 age = (phase * 4u + (u32)k * 10923u) & 0xffffu, fall = age * 4u > 65536u ? 65536u : age * 4u;
            u32 run = age * 4u > 65536u ? ((age * 4u - 65536u) * 21845u) >> 24 : 0;
            int x = 336 * Q + ((int)((k * 5) & 7) - 3) * 410 + (int)((run * run * 50u) >> 6);
            int slope = x < 372 * Q ? 59 * Q + (((x - 324 * Q) * 117) >> 10) : 66048;
            int y = fall < 65536u ? 55 * Q + (int)(((int)fall * (slope - 57958)) >> 16) : slope - 1638;
            moved(idx_spit[k], x - 336 * Q, y - 55 * Q);
        }
        show(idx_spit[k], spitting);
    }

    show(idx_off, (how & (u32)OP1F_SHOWN_OFF) != 0);
}

// Depth, curve and swing move by their speed (../knob.h); rate moves one rate a detent.
extern "C" int pump_input(const Op1fInput* e) OP1F_NAMED("pump_input");
extern "C" int pump_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= (u32)VALUES) return 0;
    int steps = e->key == (u32)PP_RATE ? e->turn >> 10 : knob_steps(e->turn, &turned_ms[e->key]);
    knob_ticks[e->key] = knob_ticks[e->key] + steps;
    return 1;
}

static void step_knobs(u32 where) {
    for (int k = 0; k < VALUES; ++k) {
        int ticks = knob_ticks[k], now = 0;
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        if (op1f_param_get(&op1f_card_pump, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_pump, ASK, where, (u32)k, pp_pick(now + ticks, 0, k == PP_RATE ? PP_RATES - 1 : 100));
    }
}

// Joins overlapping rectangles, then the closest pairs until they fit the base's limit.
static int gather(Rect* out, int most) {
    int n = 0;
    for (u32 i = 0; i < rect_count; ++i) out[n++] = rects[i];
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = 0; i < n && !changed; ++i)
            for (int j = i + 1; j < n; ++j)
                if (out[i].x0 <= out[j].x1 && out[j].x0 <= out[i].x1 && out[i].y0 <= out[j].y1 && out[j].y0 <= out[i].y1) {
                    out[i].x0 = out[i].x0 < out[j].x0 ? out[i].x0 : out[j].x0; out[i].y0 = out[i].y0 < out[j].y0 ? out[i].y0 : out[j].y0;
                    out[i].x1 = out[i].x1 > out[j].x1 ? out[i].x1 : out[j].x1; out[i].y1 = out[i].y1 > out[j].y1 ? out[i].y1 : out[j].y1;
                    out[j] = out[--n];
                    changed = 1;
                    break;
                }
    }
    while (n > most) {
        int bi = 0, bj = 1, best = 0x7fffffff;
        for (int i = 0; i < n; ++i)
            for (int j = i + 1; j < n; ++j) {
                int w = (out[i].x1 > out[j].x1 ? out[i].x1 : out[j].x1) - (out[i].x0 < out[j].x0 ? out[i].x0 : out[j].x0);
                int h = (out[i].y1 > out[j].y1 ? out[i].y1 : out[j].y1) - (out[i].y0 < out[j].y0 ? out[i].y0 : out[j].y0);
                if (w * h < best) { best = w * h; bi = i; bj = j; }
            }
        Rect& a = out[bi];
        const Rect& b = out[bj];
        a.x0 = a.x0 < b.x0 ? a.x0 : b.x0; a.y0 = a.y0 < b.y0 ? a.y0 : b.y0; a.x1 = a.x1 > b.x1 ? a.x1 : b.x1; a.y1 = a.y1 > b.y1 ? a.y1 : b.y1;
        out[bj] = out[--n];
    }
    return n;
}

// Names each rectangle with every shown part that reaches into it, in the document's order, from the black ground.
// When they name more parts than the base takes, the rectangles are joined into fewer until they fit. 0 when the base
// refuses one.
static Rect out[RECTS];
static int redraw() {
    void* names[PP_PARTS];
    int n = 0;
    for (int most = OP1F_REDRAWS_MOST; most >= 1; --most) {
        n = gather(out, most);
        int total = 0;
        for (int r = 0; r < n; ++r)
            for (int i = 0; i < PP_PARTS; ++i) {
                const Part& p = part[i];
                total += p.on && p.node && p.x1 > out[r].x0 && p.x0 < out[r].x1 && p.y1 > out[r].y0 && p.y0 < out[r].y1;
            }
        if (total <= OP1F_REDRAW_PARTS_MOST) break;
    }
    for (int r = 0; r < n; ++r) {
        u32 count = 0;
        for (int i = 0; i < PP_PARTS; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        if (!op1f_page_redraw(&op1f_card_pump, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

extern "C" void pump_frame(const Op1fFrame* now) OP1F_NAMED("pump_frame");
extern "C" void pump_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    pp_frames = pp_frames + 1u;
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
        for (int k = 0; k < VALUES; ++k) knob_ticks[k] = 0;
        page.up = 0;
        rect_count = 0;
        return;
    }
    if (!page.up) fresh_page();
    page.up = 1;
    step_knobs(where);
    paint(where, how);
    // A whole frame draws only one of the two pictures the screen swaps between, so its changes are kept for the next.
    if (page.whole) {
        --page.whole;
        age_rects();
        return;
    }
    if (!op1f_page_parts(&op1f_card_pump)) { page.whole = AGAIN; age_rects(); return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
