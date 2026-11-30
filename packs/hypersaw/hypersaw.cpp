#include "build_r6e_card.h"
#include "hypersaw_dsp.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_hypersaw OP1F_NAMED("op1f_card_hypersaw");

enum { VALUES = 8, ASK = 0, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_9 = 52 };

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
enum { PHASES = 6, CHIPS = 16, PERIOD8 = 6144, Q = 1024 };
enum { CUT_TOP = -2545, CUT_DEEP = 778, PIVOT_X = 115 * Q, PIVOT_Y = 112 * Q };
// shoulder and grip in px (the first grip in half px, so its direction is doubled), and 2^21 / |grip - shoulder|^2 in those units
static const int ARM[2][7] = {{68, 101, 115200, 80384, 89, -45, 211}, {70, 118, 93184, 118784, 42, -4, 1178}};

static volatile u32 shown_where, shown_how;
static struct {
    u32 stood, refusal_said, asked, last_ms, gone, real, live, energy, heard, quiet, run_ms, blink_ms, spin, shake, hop, phase, bars, piled, shifted, off;
    int chain, cut, values[4];
    void* document;
} page;
static struct {
    void *jack, *saw, *starter, *pom, *eyes_open, *eyes_shut, *log, *pile, *plate_mid, *plate_top, *plate_bot;
    void *blade[HS_SAWS], *teeth[PHASES], *arm[2], *hand[2], *chip[CHIPS];
} part;

extern "C" void hypersaw_shown(unsigned where, unsigned how) OP1F_NAMED("hypersaw_shown");
extern "C" void hypersaw_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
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

static void* node(const char* stem, int index) {
    char name[24];
    u32 n = 0;
    while (stem[n] && n < 18u) { name[n] = stem[n]; ++n; }
    if (index >= 10) name[n++] = '1', index -= 10;
    if (index >= 0) name[n++] = (char)('0' + index);
    name[n] = 0;
    return op1f_node(page.document, name);
}

// What each part was last told, so a part that has not changed is not sent again (each change redraws the page).
enum { KEPT = 112 };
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

static void turned(void* p, u32 angle, int sx, int sy, int cx, int cy, int dx = 0, int dy = 0) {
    int c = hs_sine(angle + 0x40000000u), s = hs_sine(angle);
    int a = (c * sx + (1 << 19)) >> 20, b = (s * sx + (1 << 19)) >> 20, cc = -((s * sy + (1 << 19)) >> 20), d = (c * sy + (1 << 19)) >> 20;
    move(p, a, b, cc, d, cx - ((a * cx + cc * cy) >> 10) + dx, cy - ((b * cx + d * cy) >> 10) + dy);
}

static void find_parts() {
    part.jack = node("jack", -1);
    part.saw = node("saw", -1);
    part.starter = node("starter", -1);
    part.pom = node("pom", -1);
    part.eyes_open = node("eyes_open", -1);
    part.eyes_shut = node("eyes_shut", -1);
    part.log = node("log", -1);
    part.pile = node("pile", -1);
    part.plate_mid = node("plate_mid", -1);
    part.plate_top = node("plate_top", -1);
    part.plate_bot = node("plate_bot", -1);
    for (int i = 0; i < HS_SAWS; ++i) part.blade[i] = node("blade_", i);
    for (int p = 0; p < PHASES; ++p) {
        part.teeth[p] = node("teeth_", p);
        show(part.teeth[p], p == 0);
    }
    for (int k = 0; k < 2; ++k) {
        part.arm[k] = node("arm_", k + 1);
        part.hand[k] = node("hand_", k + 1);
    }
    for (int k = 0; k < CHIPS; ++k) part.chip[k] = node("chip_", k);
    show(part.pile, 0);
    page.bars = 0x7fu;
    page.shifted = 2u;
    page.off = 2u;
    page.cut = CUT_TOP;
    for (int i = 0; i < 4; ++i) page.values[i] = -1;
}

static void text(const char* name, int index, const char* words) {
    char at[24];
    u32 n = 0;
    while (name[n]) { at[n] = name[n]; ++n; }
    at[n++] = (char)('0' + index);
    at[n] = 0;
    op1f_text_set(page.document, at, words, 0, OP1F_CENTRE);
}

// A saw's offset from the stack's middle (q: 1/1024 px) and its length's stretch (1/1024), as the picture's blades go.
static void blade_of(int i, int spread, int curve, int* dy, int* depth) {
    *dy = (HS_OFF16[i] * spread * 2234) >> 16;
    *depth = 1024 + (((HS_OFF16[i] * curve) >> 16) * 1229 >> 16);
}

// The deepest the saw may swing (in 1/65536 of a turn) before the lowest shown saw would reach the ground.
static int deepest(u32 bars, int spread, int curve) {
    int lo = CUT_TOP, hi = CUT_DEEP;
    for (int step = 0; step < 12; ++step) {
        int at = step == 0 ? hi : (lo + hi) >> 1, s = hs_sine((u32)at << 16), fits = 1;
        for (int i = 0; i < HS_SAWS && fits; ++i) {
            if (!((bars >> i) & 1u)) continue;
            int dy, depth;
            blade_of(i, spread, curve, &dy, &depth);
            int len = 25 + ((215 * depth) >> 10);
            fits = ((len * s) >> 5) <= 35 * Q - dy;
        }
        if (step == 0 && fits) return hi;
        if (fits) lo = at;
        else hi = at;
    }
    return lo;
}

static void paint(u32 where, u32 how, u32 shift) {
    int v[VALUES], heard[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        heard[i] = op1f_param_heard(&op1f_card_hypersaw, ASK, where, i, &v[i]) == 0;
        if (!heard[i]) v[i] = STARTS[i];
    }
    int detune = hs_pick(v[HS_DETUNE], 0, 100), spread = hs_pick(v[HS_SPREAD], 0, 100);
    int saws = hs_pick(v[HS_COUNT], 1, 7), sub = hs_pick(v[HS_SUB], 0, 100), noise = hs_pick(v[HS_NOISE], 0, 100);
    int cutoff = hs_pick(v[HS_CUTOFF], 0, 100), stack = hs_pick(v[HS_STACK], 0, 100);
    int curve = HS_CURVE[detune], energy = (int)page.energy;

    int shake = hs_sine(page.shake), log_y = -((((shake < 0 ? -shake : shake) * (614 + sub * 51)) >> 15) * energy >> 10);
    int jack_y = ((hs_sine(page.shake >> 1) * 819) >> 15) * energy >> 10;
    move(part.log, 1024, 0, 0, 1024, 0, log_y);
    move(part.jack, 1024, 0, 0, 1024, 0, jack_y);

    u32 bars = 0;
    for (int i = 0; i < HS_SAWS; ++i) {
        int rank = 0;
        while (HS_ORDER[rank] != i) ++rank;
        if (rank < saws) bars |= 1u << i;
    }
    if (bars != page.bars) {
        for (int i = 0; i < HS_SAWS; ++i)
            if (((bars ^ page.bars) >> i) & 1u) show(part.blade[i], (bars >> i) & 1u);
        page.bars = bars;
    }
    int reach = 0;
    for (int i = 0; i < HS_SAWS; ++i) {
        if (!((bars >> i) & 1u)) continue;
        int dy, depth;
        blade_of(i, spread, curve, &dy, &depth);
        move(part.blade[i], depth, 0, 0, 1024, 140 * (1024 - depth), dy);
        if ((dy < 0 ? -dy : dy) > reach) reach = dy < 0 ? -dy : dy;
    }
    int half = reach + 8 * Q, mid = ((half - 4 * Q) * 6554) >> 16;
    move(part.plate_mid, 1024, 0, 0, mid, 0, 112 * (1024 - mid));
    move(part.plate_top, 1024, 0, 0, 1024, 0, 14 * Q - half);
    move(part.plate_bot, 1024, 0, 0, 1024, 0, half - 14 * Q);

    int target = CUT_TOP + (((deepest(bars, spread, curve) - CUT_TOP) * sub * 655) >> 16);
    int k = (int)(page.real * 10u > 1024u ? 1024u : page.real * 10u);
    page.cut += ((target - page.cut) * k) >> 10;
    u32 angle = (u32)page.cut << 16;
    int c = hs_sine(angle + 0x40000000u), s = hs_sine(angle);
    turned(part.saw, angle, 32768, 32768, PIVOT_X, PIVOT_Y);
    turned(part.starter, page.spin, 32768, 32768, 113 * Q, 112 * Q);
    for (int a = 0; a < 2; ++a) {
        const int* m = ARM[a];
        int rx = m[2] - PIVOT_X, ry = m[3] - PIVOT_Y;
        int hx = PIVOT_X + ((rx * c - ry * s) >> 15), hy = PIVOT_Y + ((rx * s + ry * c) >> 15);
        int vx = (hx - m[0] * Q) >> 4, vy = (hy - m[1] * Q - jack_y) >> 4;
        int al = ((vx * m[4] + vy * m[5]) * m[6]) >> 16, be = ((vy * m[4] - vx * m[5]) * m[6]) >> 16;
        move(part.arm[a], al, be, -be, al, m[0] * Q - (al * m[0] - be * m[1]), m[1] * Q + jack_y - (be * m[0] + al * m[1]));
        move(part.hand[a], 1024, 0, 0, 1024, hx - m[2], hy - m[3]);
    }

    int speed8 = 200 + cutoff * 6;
    if (page.live) page.chain = mod_small(page.chain + ((((speed8 * 77) >> 5) * (int)page.gone * 1311) >> 16), PERIOD8);
    u32 phase = (u32)page.chain >> 10;
    if (phase != page.phase) {
        show(part.teeth[page.phase], 0);
        show(part.teeth[phase], 1);
        page.phase = phase;
    }

    u32 piled = stack > 0;
    if (piled != page.piled) {
        show(part.pile, (int)piled);
        page.piled = piled;
    }
    if (piled) {
        int tall = (stack * 10486) >> 10;
        move(part.pile, 1024, 0, 0, tall, 0, 160 * (1024 - tall));
    }

    int hop = page.live ? hs_sine(page.hop) : 0;
    int pom = ((((hop < 0 ? -hop : hop) * (2 + ((stack * 82) >> 10))) >> 15) * energy) >> 10;
    move(part.pom, 1024, 0, 0, 1024, 0, -pom * 1126);
    int blink = page.blink_ms < 100u;
    show(part.eyes_open, !blink);
    show(part.eyes_shut, blink);

    int ox = PIVOT_X + ((189 * c) >> 5), oy = PIVOT_Y + ((189 * s) >> 5);
    for (int t = 150; t < 260; t += 2) {
        int x = PIVOT_X + ((t * c) >> 5), y = PIVOT_Y + ((t * s) >> 5), dx = (x - 356 * Q) >> 6, dy = (y - 104 * Q) >> 6;
        if (dx * dx + dy * dy <= 832 * 832) { ox = x; oy = y; break; }
    }
    oy += log_y;
    int chips = page.live ? ((3 * 1024 + noise * 133) * energy) >> 20 : 0;
    u32 steps = (page.run_ms * 1872u) >> 16;
    for (int i = 0; i < CHIPS; ++i) {
        int on = i < chips;
        show(part.chip[i], on);
        if (!on) continue;
        u32 age = steps + (u32)i * 5u, cycle = (age * 6554u) >> 16, life = age - cycle * 10u;
        u32 h = ((u32)i * 2654435761u + cycle * 40503u) >> 22;
        int p = (int)life * 114, vx = ((int)(h & 63u) - 24) * 1126, vy = -50 - (int)((h >> 6) & 15u) * 3;
        int fx = (vx * p) >> 10, fy = vy * p + ((120 * p * p) >> 10);
        if (fy > 155 * Q - oy) fy = 155 * Q - oy;
        turned(part.chip[i], (life * 47u + (u32)i * 30u) * 11930465u, 32768, 32768, 302 * Q, 112 * Q, ox - 302 * Q + fx, oy - 112 * Q + fy);
    }

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        op1f_text_set(page.document, "status", off ? "switched off" : "", 0, OP1F_CENTRE);
        page.off = off;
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
            page.shifted = 0;
            page.off = 0;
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
        return;
    }
    int cutoff = STARTS[HS_CUTOFF];
    op1f_param_heard(&op1f_card_hypersaw, ASK, where, HS_CUTOFF, &cutoff);
    advance(now->ms, hs_pick(cutoff, 0, 100));
    paint(where, how, now->shift);
}
