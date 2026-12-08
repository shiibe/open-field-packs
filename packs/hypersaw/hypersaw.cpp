#include "build_r6e_card.h"
#include "hypersaw_dsp.h"
#include "hypersaw_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_hypersaw OP1F_NAMED("op1f_card_hypersaw");

enum { VALUES = 8, ASK = 0, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, BLOCK_LEVEL_9 = 52 };

extern "C" void hypersaw_render(const Op1fVoiceBlock* now) OP1F_NAMED("hypersaw_render");
extern "C" void hypersaw_render(const Op1fVoiceBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_9) {
        for (u32 k = 0; k < 2u * (u32)HS_FRAMES; ++k) now->out[k] = 0;
        return;
    }
    hs_render(now->voice, now->values, now->step, now->events, now->out);
}

static const int STARTS[VALUES] = {45, 55, 60, 7, 20, 0, 100, 0};
static const char NAMES[VALUES][8] = {"detune", "mix", "spread", "saws", "sub", "noise", "cutoff", "stack"};
enum { PHASES = 6, SIZES = 3, CHIPS = 16, PERIOD8 = 6144, Q = 1024, AGAIN = 2, RECTS = 128 };
// The saw stays in the log, its bar's middle halfway to the log's heart (1/65536 of a turn): the lowest saw clears the
// ground at any spread.
enum { CUT = -900, PIVOT_X = 115 * Q, PIVOT_Y = 112 * Q, LOG_X = 262, LOG_Y = 120, LOG_R = 40, REACH = 147 };
// The saws drawn: the white one and the outer two on each side (the two beside the white one hardly show).
enum { DRAWN = 0x6b };
// shoulder and grip in px (the first grip in half px, so its direction is doubled), and 2^21 / |grip - shoulder|^2 in those units
static const int ARM[2][7] = {{68, 101, 115200, 80384, 89, -45, 211}, {70, 118, 93184, 118784, 42, -4, 1178}};

static volatile u32 shown_where, shown_how;
static struct {
    u32 stood, refusal_said, asked, up, whole, last_ms, gone, real, live, energy, heard, quiet, run_ms, blink_ms, spin, shake, hop;
    u32 bars, piled, shifted, off, blink, clock, next_star, star_ms, stars_seen;
    int chain, values[4], drift[HS_SAWS], teeth[HS_SAWS], pom;
    void* document;
} page;
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[HS_PARTS];
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;
static int idx_jack, idx_log, idx_pile, idx_handle, idx_body, idx_starter, idx_plate_mid, idx_plate_top, idx_plate_bot, idx_comet, idx_off;
static int idx_blade[HS_SAWS], idx_arm[2], idx_hand[2], idx_chip[CHIPS];
static void *pom_node, *eyes_open_node, *eyes_shut_node, *teeth_node[HS_SAWS][PHASES][SIZES];

extern "C" void hypersaw_shown(unsigned where, unsigned how) OP1F_NAMED("hypersaw_shown");
extern "C" void hypersaw_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static volatile int knob_ticks[VALUES];
static u32 turned_ms[4];

// Every knob moves by its speed (../knob.h) but saws, one a detent; with shift, the four knobs turn values 5 to 8.
extern "C" int hypersaw_input(const Op1fInput* e) OP1F_NAMED("hypersaw_input");
extern "C" int hypersaw_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= 4u) return 0;
    u32 i = e->key + (e->shift ? 4u : 0u);
    knob_ticks[i] = knob_ticks[i] + (i == (u32)HS_COUNT ? e->turn >> 10 : knob_steps(e->turn, &turned_ms[e->key]));
    return 1;
}

static void step_knobs(u32 where) {
    for (int k = 0; k < VALUES; ++k) {
        int ticks = knob_ticks[k], now = 0;
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        if (op1f_param_get(&op1f_card_hypersaw, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_hypersaw, ASK, where, (u32)k, hs_pick(now + ticks, k == HS_COUNT ? 1 : 0, k == HS_COUNT ? HS_SAWS : 100));
    }
}

static int mod_small(int x, int m) {
    while (x >= m) x -= m;
    while (x < 0) x += m;
    return x;
}

static void put_number(char* out, int n) {
    u32 at = 0;
    if (n < 0) { out[at++] = '-'; n = -n; }
    char digits[12];
    u32 d = 0, u = (u32)n;
    do {
        u32 tens = 0;
        while (u >= 10u) { u -= 10u; ++tens; }
        digits[d++] = (char)('0' + u);
        u = tens;
    } while (u && d < 11u);
    while (d) out[at++] = digits[--d];
    out[at] = 0;
}

// A part's name: the stem, then each index that is not negative, joined by '_' after the first.
static void name_of(char* s, const char* stem, int a, int b, int c) {
    u32 n = 0;
    while (stem[n] && n < 16u) { s[n] = stem[n]; ++n; }
    int idx[3] = {a, b, c};
    for (int k = 0; k < 3; ++k) {
        if (idx[k] < 0) break;
        if (k) s[n++] = '_';
        int v = idx[k];
        if (v >= 10) { s[n++] = '1'; v -= 10; }
        s[n++] = (char)('0' + v);
    }
    s[n] = 0;
}

static int same(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static int find(const char* name) {
    for (int i = 0; i < HS_PARTS; ++i)
        if (same(HS_PART[i].name, name)) return i;
    return -1;
}

static int find_of(const char* stem, int a) {
    char s[24];
    name_of(s, stem, a, -1, -1);
    return find(s);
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
        // the list is full: the newest rectangle takes this one in as well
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

// A part inside a top-level one (a set of teeth, the eyes): its parent's box is drawn again.
static void show_in(void* p, int on, int parent) {
    if (!p) return;
    op1f_show(p, on);
    if (part[parent].on) dirty_part(parent);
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
    const HsPart& r = HS_PART[i];
    int xs[4] = {r.x0, r.x1, r.x0, r.x1}, ys[4] = {r.y0, r.y0, r.y1, r.y1}, lx = 0x7fffffff, ly = 0x7fffffff, hx = -0x7fffffff, hy = -0x7fffffff;
    for (int k = 0; k < 4; ++k) {
        int x = (a * xs[k] + c * ys[k] + e) >> 10, y = (b * xs[k] + d * ys[k] + f) >> 10;
        lx = x < lx ? x : lx; hx = x > hx ? x : hx; ly = y < ly ? y : ly; hy = y > hy ? y : hy;
    }
    p->x0 = (short)(lx - 1); p->y0 = (short)(ly - 1); p->x1 = (short)(hx + 2); p->y1 = (short)(hy + 2);
    if (p->on) dirty_part(i);
}

static void shifted(int i, int dx, int dy) { move(i, Q, 0, 0, Q, dx, dy); }

// A turn by `angle` about (cx, cy), q units, as a matrix; sx and sy are 32768 for no stretch.
static void turn_of(int* m, u32 angle, int cx, int cy) {
    int c = hs_sine(angle + 0x40000000u), s = hs_sine(angle);
    int a = (c * 32768 + (1 << 19)) >> 20, b = (s * 32768 + (1 << 19)) >> 20;
    m[0] = a; m[1] = b; m[2] = -b; m[3] = a;
    m[4] = cx - ((a * cx - b * cy) >> 10);
    m[5] = cy - ((b * cx + a * cy) >> 10);
}

static void turned(int i, u32 angle, int cx, int cy, int dx, int dy) {
    int m[6];
    turn_of(m, angle, cx, cy);
    move(i, m[0], m[1], m[2], m[3], m[4] + dx, m[5] + dy);
}

// The saw's parts each take the saw's turn after their own matrix.
static int saw[6];
static void on_saw(int i, int a, int b, int c, int d, int e, int f) {
    move(i, (saw[0] * a + saw[2] * b) >> 10, (saw[1] * a + saw[3] * b) >> 10, (saw[0] * c + saw[2] * d) >> 10, (saw[1] * c + saw[3] * d) >> 10,
         ((saw[0] * e + saw[2] * f) >> 10) + saw[4], ((saw[1] * e + saw[3] * f) >> 10) + saw[5]);
}

static void find_parts() {
    for (int i = 0; i < HS_PARTS; ++i) {
        part[i].node = op1f_node(page.document, HS_PART[i].name);
        part[i].x0 = HS_PART[i].x0; part[i].y0 = HS_PART[i].y0; part[i].x1 = HS_PART[i].x1; part[i].y1 = HS_PART[i].y1;
        part[i].on = !HS_PART[i].hidden;
        part[i].m[0] = Q; part[i].m[3] = Q;
    }
    idx_jack = find("jack");
    idx_log = find("log");
    idx_pile = find("pile");
    idx_handle = find("handle");
    idx_body = find("body");
    idx_starter = find("starter");
    idx_plate_mid = find("plate_mid");
    idx_plate_top = find("plate_top");
    idx_plate_bot = find("plate_bot");
    idx_comet = find("comet");
    idx_off = find("status");
    for (int i = 0; i < HS_SAWS; ++i) {
        idx_blade[i] = (DRAWN >> i) & 1 ? find_of("blade_", i) : -1;
        for (int p = 0; p < PHASES; ++p)
            for (int k = 0; k < SIZES; ++k) {
                char s[24];
                name_of(s, "teeth_", i, p, i == 3 ? -1 : k);
                teeth_node[i][p][k] = (DRAWN >> i) & 1 && (i != 3 || k == 0) ? op1f_node(page.document, s) : 0;
            }
    }
    for (int k = 0; k < 2; ++k) {
        idx_arm[k] = find_of("arm_", k + 1);
        idx_hand[k] = find_of("hand_", k + 1);
    }
    for (int k = 0; k < CHIPS; ++k) idx_chip[k] = find_of("chip_", k);
    pom_node = op1f_node(page.document, "pom");
    eyes_open_node = op1f_node(page.document, "eyes_open");
    eyes_shut_node = op1f_node(page.document, "eyes_shut");
    page.next_star = 6000;
    if (!op1f_parts_1) op1f_log(2, "../src/main/hypersaw.cpp", 1, "hypersaw: the base cannot redraw parts of a page");
}

// Each time the page comes up the unit has forgotten what was hidden, so every part is told again, and what the page
// last sent inside a part is forgotten, so the next paint shows just what belongs. The page is then drawn whole.
static void fresh_page() {
    for (int i = 0; i < HS_PARTS; ++i) {
        part[i].on = !HS_PART[i].hidden;
        if (part[i].node) op1f_show(part[i].node, part[i].on);
    }
    for (int i = 0; i < HS_SAWS; ++i) {
        for (int p = 0; p < PHASES; ++p)
            for (int k = 0; k < SIZES; ++k)
                if (teeth_node[i][p][k]) op1f_show(teeth_node[i][p][k], 0);
        page.teeth[i] = -1;
    }
    if (eyes_open_node) op1f_show(eyes_open_node, 1);
    if (eyes_shut_node) op1f_show(eyes_shut_node, 0);
    page.blink = 0;
    page.pom = -1;
    page.bars = 0x7fu;
    page.piled = 2u;
    page.shifted = 2u;
    page.off = 2u;
    for (int i = 0; i < 4; ++i) page.values[i] = -1;
    page.whole = AGAIN;
    rect_count = 0;
}

// A placeholder becomes a text node of its own the first time it is given text, and that node is the one a redraw names.
static void became(int i, const char* name) {
    if (i < 0) return;
    void* t = op1f_text_node(page.document, name);
    if (t) part[i].node = t;
    dirty_part(i);
}

static void text(const char* name, int index, const char* words) {
    char at[24];
    u32 n = 0;
    while (name[n]) { at[n] = name[n]; ++n; }
    at[n++] = (char)('0' + index);
    at[n] = 0;
    op1f_text_set(page.document, at, words, 0, OP1F_CENTRE);
    became(find(at), at);
}

// A saw's offset from the stack's middle (q: 1/1024 px).
static int dy_of(int i, int spread) { return (HS_OFF16[i] * spread * 2234) >> 16; }

static u32 isqrt(u32 v) {
    u32 r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}

static u32 hash(u32 k) { return (k * 2654435761u) >> 8; }

// Now and then, whatever plays, a shooting star crosses the sky above the ridge in about two thirds of a second.
static void shooting_star(u32 gone) {
    page.clock += gone;
    if (!page.star_ms) {
        if (page.clock < page.next_star) return;
        page.star_ms = 1;
        ++page.stars_seen;
    } else page.star_ms += gone;
    if (page.star_ms >= 650u) {
        u32 h = hash(page.stars_seen * 7u + page.clock);
        page.star_ms = 0;
        page.next_star = page.clock + 25000u + (h & 16383u) + ((h & 16383u) >> 2);
        show(idx_comet, 0);
        return;
    }
    u32 h = hash(page.stars_seen);
    int k = (int)((page.star_ms * 1613u) >> 10), fx = 300 + (int)(h & 127u) + (int)((h >> 7) & 31u), fy = 6 + (int)((h >> 12) & 15u);
    shifted(idx_comet, fx * Q - 120 * k, fy * Q + 40 * k);
    show(idx_comet, 1);
}

static void paint(u32 where, u32 how, u32 shift) {
    int v[VALUES], heard[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        heard[i] = op1f_param_heard(&op1f_card_hypersaw, ASK, where, i, &v[i]) == 0;
        if (!heard[i]) v[i] = STARTS[i];
    }
    int detune = hs_pick(v[HS_DETUNE], 0, 100), mix = hs_pick(v[HS_MIX], 0, 100), spread = hs_pick(v[HS_SPREAD], 0, 100);
    int saws = hs_pick(v[HS_COUNT], 1, 7), sub = hs_pick(v[HS_SUB], 0, 100), noise = hs_pick(v[HS_NOISE], 0, 100);
    int cutoff = hs_pick(v[HS_CUTOFF], 0, 100), stack = hs_pick(v[HS_STACK], 0, 100);
    int curve = HS_CURVE[detune], energy = (int)page.energy;

    int shake = hs_sine(page.shake), log_y = -((((shake < 0 ? -shake : shake) * (307 + sub * 61)) >> 15) * energy >> 10);
    int jack_y = ((hs_sine(page.shake >> 1) * 819) >> 15) * energy >> 10;
    shifted(idx_log, 0, log_y);
    shifted(idx_jack, 0, jack_y);

    u32 bars = 0;
    for (int i = 0; i < HS_SAWS; ++i) {
        int rank = 0;
        while (HS_ORDER[rank] != i) ++rank;
        if (rank < saws) bars |= 1u << i;
    }
    bars &= (u32)DRAWN;
    if (bars != page.bars) {
        for (int i = 0; i < HS_SAWS; ++i) show(idx_blade[i], (bars >> i) & 1u);
        page.bars = bars;
    }
    int reach = 0;
    for (int i = 0; i < HS_SAWS; ++i) {
        if (!((bars >> i) & 1u)) continue;
        int dy = dy_of(i, spread);
        if ((dy < 0 ? -dy : dy) > reach) reach = dy < 0 ? -dy : dy;
    }

    u32 angle = (u32)CUT << 16;
    int c = hs_sine(angle + 0x40000000u), s = hs_sine(angle);
    turn_of(saw, angle, PIVOT_X, PIVOT_Y);
    on_saw(idx_handle, Q, 0, 0, Q, 0, 0);
    on_saw(idx_body, Q, 0, 0, Q, 0, 0);
    for (int i = 0; i < HS_SAWS; ++i)
        if ((bars >> i) & 1u) on_saw(idx_blade[i], Q, 0, 0, Q, 0, dy_of(i, spread));
    int half = reach + 8 * Q, mid = ((half - 4 * Q) * 6554) >> 16;
    on_saw(idx_plate_mid, Q, 0, 0, mid, 0, 112 * (Q - mid));
    on_saw(idx_plate_top, Q, 0, 0, Q, 0, 14 * Q - half);
    on_saw(idx_plate_bot, Q, 0, 0, Q, 0, half - 14 * Q);
    int spun[6];
    turn_of(spun, page.spin, 113 * Q, 112 * Q);
    on_saw(idx_starter, spun[0], spun[1], spun[2], spun[3], spun[4], spun[5]);
    for (int a = 0; a < 2; ++a) {
        const int* m = ARM[a];
        int rx = m[2] - PIVOT_X, ry = m[3] - PIVOT_Y;
        int hx = PIVOT_X + ((rx * c - ry * s) >> 15), hy = PIVOT_Y + ((rx * s + ry * c) >> 15);
        int vx = (hx - m[0] * Q) >> 4, vy = (hy - m[1] * Q - jack_y) >> 4;
        int al = ((vx * m[4] + vy * m[5]) * m[6]) >> 16, be = ((vy * m[4] - vx * m[5]) * m[6]) >> 16;
        move(idx_arm[a], al, be, -be, al, m[0] * Q - (al * m[0] - be * m[1]), m[1] * Q + jack_y - (be * m[0] + al * m[1]));
        shifted(idx_hand[a], hx - m[2], hy - m[3]);
    }

    // Each saw's teeth: detune sets them out of step with the white saw's, and while it plays each chain runs a little
    // faster or slower by its own detune, so they drift as detuned saws beat; less detune pulls them back into step.
    // Mix, the outer saws' level, sets their teeth's size.
    int run = 0;
    if (page.live) {
        run = ((((200 + cutoff * 6) * 77) >> 5) * (int)page.gone * 936) >> 16;  // a pitch of 14 px in six steps
        page.chain = mod_small(page.chain + run, PERIOD8);
    }
    int ease = (int)(((page.real * 4u) * (u32)(65536 - curve)) >> 16);
    if (ease > 1024) ease = 1024;
    int size = mix < 15 ? 0 : mix < 40 ? 1 : 2;
    for (int i = 0; i < HS_SAWS; ++i) {
        if (!((DRAWN >> i) & 1)) continue;
        int d = page.drift[i] + (((((run * HS_OFF16[i]) >> 16) * curve) >> 16) * 3);
        d = mod_small(d + 3072, PERIOD8) - 3072;
        d -= (d * ease) >> 10;
        page.drift[i] = d;
        int at = mod_small(page.chain + d + ((((HS_OFF16[i] * curve) >> 16) * 24576) >> 16), PERIOD8);
        int kk = i == 3 ? 0 : size, want = ((at >> 10) << 2) + kk, was = page.teeth[i];
        if (want == was) continue;
        if (was >= 0) show_in(teeth_node[i][was >> 2][was & 3], 0, idx_blade[i]);
        show_in(teeth_node[i][at >> 10][kk], 1, idx_blade[i]);
        page.teeth[i] = want;
    }

    u32 piled = stack > 0;
    if (piled != page.piled) {
        show(idx_pile, (int)piled);
        page.piled = piled;
    }
    if (piled) {
        int tall = (stack * 10486) >> 10;
        move(idx_pile, Q, 0, 0, tall, 0, 160 * (Q - tall));
    }

    int hop = page.live ? hs_sine(page.hop) : 0;
    int pom = ((((hop < 0 ? -hop : hop) * (2 + ((stack * 82) >> 10))) >> 15) * energy) >> 10;
    if (pom != page.pom && pom_node) {
        int m[9] = {Q, 0, 0, 0, Q, 0, 0, -pom * 1126, Q};
        op1f_move(pom_node, m);
        page.pom = pom;
        dirty_part(idx_jack);
    }
    u32 blink = page.blink_ms < 100u;
    if (blink != page.blink) {
        show_in(eyes_open_node, !blink, idx_jack);
        show_in(eyes_shut_node, (int)blink, idx_jack);
        page.blink = blink;
    }

    // Sawdust flies from both sides of the cut, where the bar's middle line meets the log's rim: from the near side to
    // the left, from the far side to the right. While the bar is above the log, from either side of its top.
    int sides[2][2];
    {
        int qx = (LOG_X * Q - PIVOT_X) >> 6, qy = (LOG_Y * Q + log_y - PIVOT_Y) >> 6;
        int along = (qx * c + qy * s) >> 15, off2 = qx * qx + qy * qy - along * along, r2 = (LOG_R * 16) * (LOG_R * 16);
        if (off2 < r2) {
            int h = (int)isqrt((u32)(r2 - off2));
            for (int e = 0; e < 2; ++e) {
                int t = e ? along + h : along - h;
                sides[e][0] = PIVOT_X + ((t * c) >> 9);
                sides[e][1] = PIVOT_Y + ((t * s) >> 9);
            }
        } else {
            for (int e = 0; e < 2; ++e) {
                sides[e][0] = (LOG_X + (e ? 6 : -6)) * Q;
                sides[e][1] = (LOG_Y - LOG_R) * Q + log_y;
            }
        }
    }
    int chips = page.live ? ((3 * 1024 + noise * 133) * energy) >> 20 : 0;
    u32 steps = (page.run_ms * 1872u) >> 16;
    for (int i = 0; i < CHIPS; ++i) {
        int on = i < chips;
        show(idx_chip[i], on);
        if (!on) continue;
        u32 age = steps + (u32)i * 5u, cycle = (age * 6554u) >> 16, life = age - cycle * 10u;
        u32 h = ((u32)i * 2654435761u + cycle * 40503u) >> 22;
        int ox = sides[i & 1][0], oy = sides[i & 1][1];
        int p = (int)life * 114, vx = ((i & 1) ? 1 : -1) * (8 + (int)(h & 31u)) * 1126, vy = -50 - (int)((h >> 6) & 15u) * 3;
        int fx = (vx * p) >> 10, fy = vy * p + ((120 * p * p) >> 10);
        if (fy > 155 * Q - oy) fy = 155 * Q - oy;
        turned(idx_chip[i], (life * 47u + (u32)i * 30u) * 11930465u, 302 * Q, 112 * Q, ox - 302 * Q + fx, oy - 112 * Q + fy);
    }

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        op1f_text_set(page.document, "status", off ? "switched off" : "", 0, OP1F_CENTRE);
        page.off = off;
        became(idx_off, "status");
    }
    u32 first = shift ? 4u : 0u;
    if ((shift != 0) != page.shifted) {
        for (int i = 0; i < 4; ++i) text("name_", i, NAMES[first + i]);
        page.shifted = shift != 0;
        for (int i = 0; i < 4; ++i) page.values[i] = -1;
    }
    for (int i = 0; i < 4; ++i) {
        int shown = heard[first + i] ? v[first + i] : -1000;
        if (shown == page.values[i]) continue;
        char words[12];
        if (heard[first + i]) put_number(words, v[first + i]);
        else { words[0] = '-'; words[1] = 0; }
        text("value_", i, words);
        page.values[i] = shown;
    }
}

static void advance(u32 ms, int cutoff) {
    u32 gone = ms - page.last_ms;
    page.last_ms = ms;
    if (gone > 100u) gone = 100u;
    page.real = gone;
    u32 heard = hs_heard;
    if (heard != page.heard) {
        page.heard = heard;
        page.quiet = 0;
    } else if (page.quiet < 1000u) page.quiet += gone;
    if (page.quiet < 60u && hs_held) page.energy = page.energy + gone * 40u >= 1024u ? 1024u : page.energy + gone * 40u;
    else page.energy -= (page.energy * (gone * 3u > 1024u ? 1024u : gone * 3u)) >> 10;  // the same dB a millisecond, as a meter falls
    if (page.energy < 8u) page.energy = 0;
    page.live = page.energy != 0;
    page.blink_ms = page.blink_ms + gone >= 4000u ? page.blink_ms + gone - 4000u : page.blink_ms + gone;
    u32 moved = (gone * page.energy) >> 10;
    page.gone = moved;
    if (!page.live) return;
    page.run_ms = page.run_ms + moved >= 48000u ? page.run_ms + moved - 48000u : page.run_ms + moved;
    page.spin += (u32)(20 + cutoff) * 95444u * moved;
    page.shake += 31444003u * moved;
    page.hop += 8589935u * moved;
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
// When they name more parts than the base takes, the rectangles are joined into fewer until they fit: one rectangle
// names each part at most once, so that always fits. 0 when the base refuses one.
static Rect out[RECTS];
static int redraw() {
    void* names[HS_PARTS];
    int n = 0;
    for (int most = OP1F_REDRAWS_MOST; most >= 1; --most) {
        n = gather(out, most);
        int total = 0;
        for (int r = 0; r < n; ++r)
            for (int i = 0; i < HS_PARTS; ++i) {
                const Part& p = part[i];
                total += p.on && p.node && p.x1 > out[r].x0 && p.x0 < out[r].x1 && p.y1 > out[r].y0 && p.y0 < out[r].y1;
            }
        if (total <= OP1F_REDRAW_PARTS_MOST) break;
    }
    for (int r = 0; r < n; ++r) {
        u32 count = 0;
        for (int i = 0; i < HS_PARTS; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        if (!op1f_page_redraw(&op1f_card_hypersaw, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

extern "C" void hypersaw_frame(const Op1fFrame* now) OP1F_NAMED("hypersaw_frame");
extern "C" void hypersaw_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_hypersaw, "hypersaw.svg");
        if (page.document) {
            find_parts();
            op1f_text_set(page.document, "status", "", 0, OP1F_CENTRE);
            for (int i = 0; i < 4; ++i) {
                text("name_", i, NAMES[i]);
                text("value_", i, "-");
            }
        } else op1f_log(2, "../src/main/hypersaw.cpp", 1, "hypersaw: its picture was not made; T1 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_hypersaw, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/hypersaw.cpp", 1, "hypersaw: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_hypersaw || !(how & (u32)OP1F_SHOWN_UP)) {
        page.last_ms = now->ms;
        page.up = 0;
        rect_count = 0;
        for (int k = 0; k < VALUES; ++k) knob_ticks[k] = 0;
        return;
    }
    if (!page.up) fresh_page();
    page.up = 1;
    step_knobs(where);
    int cutoff = STARTS[HS_CUTOFF];
    op1f_param_heard(&op1f_card_hypersaw, ASK, where, HS_CUTOFF, &cutoff);
    advance(now->ms, hs_pick(cutoff, 0, 100));
    paint(where, how, now->shift);
    shooting_star(page.real);
    // A whole frame draws only one of the two pictures the screen swaps between, so its changes are kept for the next.
    if (page.whole) {
        --page.whole;
        age_rects();
        return;
    }
    if (!op1f_page_parts(&op1f_card_hypersaw)) { page.whole = AGAIN; age_rects(); return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
