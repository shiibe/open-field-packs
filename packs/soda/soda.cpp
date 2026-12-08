#include "build_r6e_card.h"
#include "soda_dsp.h"
#include "soda_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_soda OP1F_NAMED("op1f_card_soda");

enum { VALUES = 8, ASK = 0, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, BLOCK_LEVEL_9 = 52, AGAIN = 2, RECTS = 96, Q = 1024 };
// One can in the air at a time, a new throw taking its place, and at most one throw every THROW_MS: fast playing stays light to draw.
enum { TOSSES = 1, THROW_MS = 300 };
static_assert((int)TOSSES <= (int)SD_TOSSES && !(TOSSES & (TOSSES - 1)), "the picture draws enough cans, and their count is a power of two");

extern "C" void soda_render(const Op1fVoiceBlock* now) OP1F_NAMED("soda_render");
extern "C" void soda_render(const Op1fVoiceBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_9) {
        for (u32 k = 0; k < 2u * (u32)SD_FRAMES; ++k) now->out[k] = 0;
        return;
    }
    sd_period = now->period;
    sd_render(now->voice, now->values, now->step, now->events, now->out, now->velocity);
}

static volatile u32 shown_where, shown_how;

extern "C" void soda_shown(unsigned where, unsigned how) OP1F_NAMED("soda_shown");
extern "C" void soda_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static volatile int knob_ticks[VALUES];
static u32 turned_ms[4];

// Every knob moves by its speed (../knob.h); with shift, the four knobs turn values 5 to 8.
extern "C" int soda_input(const Op1fInput* e) OP1F_NAMED("soda_input");
extern "C" int soda_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= 4u) return 0;
    u32 i = e->key + (e->shift ? 4u : 0u);
    knob_ticks[i] = knob_ticks[i] + knob_steps(e->turn, &turned_ms[e->key]);
    return 1;
}

static void step_knobs(u32 where) {
    for (int k = 0; k < VALUES; ++k) {
        int ticks = knob_ticks[k], now = 0;
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        if (op1f_param_get(&op1f_card_soda, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_soda, ASK, where, (u32)k, sd_pick(now + ticks, 0, 100));
    }
}

static const int STARTS[VALUES] = {20, 45, 55, 30, 25, 35, 30, 25};

// Every part of the page: where it is now (whole px), whether it shows, and the matrix it was last given.
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[SD_PARTS];

// A rectangle to draw again and for how many more frames: the picture is held in two, so a change is drawn in both.
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;

struct Toss { u32 live, down, bounces, born; int p[3], v[3], ang, spin, aim, frame, colour; };

static struct {
    u32 asked, stood, refusal_said, ready, whole, sync, tick, last_ms, struck, hit_ms, thrown_ms, hits, notes, colour, frame, flick_ms, flick, heard, heard_ms, fan;
    int value[VALUES], neon, pool, tint, panel, lit, flap, shifted, newest, wave, blades, shape;
    u32 beat;
    Toss toss[TOSSES];
    void* document;
} page;

static int idx_neon, idx_glow, idx_pool, idx_shine, idx_price, idx_panel, idx_lit, idx_flap, idx_toss, idx_bub, idx_paw, idx_fan, idx_shape;
static int idx_seg[4], idx_tab[4], idx_num[4], idx_hundred[4], idx_name[4];

static int same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static int find(const char* name) {
    for (int i = 0; i < SD_PARTS; ++i)
        if (same(SD_PART[i].name, name)) return i;
    return -1;
}

// `stem` with up to three numbers behind it, each after an underscore: "seg_2_13".
static int find_of(const char* stem, int a, int b = -1, int c = -1) {
    char name[28];
    u32 n = 0;
    while (stem[n] && n < 12u) { name[n] = stem[n]; ++n; }
    int nums[3] = {a, b, c};
    for (int k = 0; k < 3; ++k) {
        if (nums[k] < 0) break;
        name[n++] = '_';
        int v = nums[k], h = 0, t = 0;
        while (v >= 100) { v -= 100; ++h; }
        while (v >= 10) { v -= 10; ++t; }
        if (h) name[n++] = (char)('0' + h);
        if (h || t) name[n++] = (char)('0' + t);
        name[n++] = (char)('0' + v);
    }
    name[n] = 0;
    return find(name);
}

static void dirty(int x0, int y0, int x1, int y1) {
    if (x1 <= x0 || y1 <= y0) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 480) x1 = 480;
    if (y1 > 224) y1 = 224;
    if (x1 <= x0 || y1 <= y0) return;
    if (rect_count >= (u32)RECTS) { page.whole = AGAIN; return; }
    Rect* r = &rects[rect_count++];
    r->x0 = (short)x0; r->y0 = (short)y0; r->x1 = (short)x1; r->y1 = (short)y1; r->life = AGAIN;
}

static int idx_shelf = -100;

// A part's box to draw again; a shelf can's is cut to the window's backing, since the frame hides the rest of it.
static void dirty_part(int i) {
    if (i >= idx_shelf && i < idx_shelf + 8) {
        int x0 = part[i].x0 > SD_WIN_X0 ? part[i].x0 : SD_WIN_X0, y0 = part[i].y0 > SD_WIN_Y0 ? part[i].y0 : SD_WIN_Y0;
        int x1 = part[i].x1 < SD_WIN_X1 ? part[i].x1 : SD_WIN_X1, y1 = part[i].y1 < SD_WIN_Y1 ? part[i].y1 : SD_WIN_Y1;
        dirty(x0, y0, x1, y1);
        return;
    }
    dirty(part[i].x0, part[i].y0, part[i].x1, part[i].y1);
}

static void show(int i, int on) {
    if (i < 0 || !part[i].node || part[i].on == (on != 0)) return;
    part[i].on = on != 0;
    op1f_show(part[i].node, on);
    dirty_part(i);
}

// Moves part i by a Q10 matrix (x' = (a x + c y) / 1024 + e / 1024, y' = (b x + d y) / 1024 + f / 1024, x and y in Q10).
static void move(int i, int a, int b, int c, int d, int e, int f) {
    if (i < 0 || !part[i].node) return;
    Part* p = &part[i];
    if (p->m[0] == a && p->m[1] == b && p->m[2] == c && p->m[3] == d && p->m[4] == e && p->m[5] == f) return;
    if (p->on) dirty_part(i);
    p->m[0] = a; p->m[1] = b; p->m[2] = c; p->m[3] = d; p->m[4] = e; p->m[5] = f;
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(p->node, m);
    const SdPart& r = SD_PART[i];
    int xs[4] = {r.x0, r.x1, r.x0, r.x1}, ys[4] = {r.y0, r.y0, r.y1, r.y1}, lx = 0x7fffffff, ly = 0x7fffffff, hx = -0x7fffffff, hy = -0x7fffffff;
    for (int k = 0; k < 4; ++k) {
        int x = ((a * xs[k] + c * ys[k]) + e) >> 10, y = ((b * xs[k] + d * ys[k]) + f) >> 10;
        lx = x < lx ? x : lx; hx = x > hx ? x : hx; ly = y < ly ? y : ly; hy = y > hy ? y : hy;
    }
    p->x0 = (short)(lx - 1); p->y0 = (short)(ly - 1); p->x1 = (short)(hx + 2); p->y1 = (short)(hy + 2);
    if (p->on) dirty_part(i);
}

static void shift_to(int i, int dx, int dy) { move(i, Q, 0, 0, Q, dx, dy); }

// A turn of `cos`, `sin` (Q10) about (px, py) (Q10), and scaled by s (Q10) about it with its middle put at (tx, ty).
static void turn(int i, int cs, int sn, int s, int px, int py, int tx, int ty) {
    int a = (cs * s) >> 10, b = (sn * s) >> 10, c = -b, d = a;
    move(i, a, b, c, d, tx - ((a * (px >> 4) + c * (py >> 4)) >> 6), ty - ((b * (px >> 4) + d * (py >> 4)) >> 6));
}

static void find_parts() {
    for (int i = 0; i < SD_PARTS; ++i) {
        part[i].node = op1f_node(page.document, SD_PART[i].name);
        part[i].x0 = SD_PART[i].x0; part[i].y0 = SD_PART[i].y0; part[i].x1 = SD_PART[i].x1; part[i].y1 = SD_PART[i].y1;
        part[i].on = !SD_PART[i].hidden;
        part[i].m[0] = Q; part[i].m[3] = Q;
        if (!part[i].node) op1f_log(2, "../src/main/soda.cpp", 1, "soda: the picture has no part %s", SD_PART[i].name);
    }
    idx_neon = find_of("neon", 0); idx_glow = find_of("glow", 0); idx_pool = find_of("pool", 0); idx_shine = find_of("shine", 0);
    idx_price = find_of("price", 0); idx_panel = find_of("panel", 0); idx_lit = find_of("lit", 0); idx_flap = find_of("flap", 0);
    idx_toss = find_of("toss", 0, 0); idx_bub = find_of("bub", 0); idx_shelf = find_of("shelf", 0); idx_paw = find("paw");
    idx_fan = find_of("fan", 0); idx_shape = find_of("name_wave", 0);
    for (int i = 0; i < 4; ++i) {
        idx_seg[i] = find_of("seg", i, 0); idx_tab[i] = find_of("tab", i); idx_num[i] = find_of("num", i, 0, 0);
        idx_hundred[i] = find_of("num", i, 100); idx_name[i] = find_of("name", i, 0);
    }
    if (!op1f_parts_1) op1f_log(2, "../src/main/soda.cpp", 1, "soda: the base cannot redraw parts of a page");
    for (int k = 0; k < TOSSES; ++k) page.toss[k].frame = -1;
    page.neon = 2; page.pool = 1; page.tint = SD_STEPS + 2; page.panel = 1; page.lit = -1; page.flap = 0; page.shifted = 0; page.blades = 0; page.shape = 0;
    for (int i = 0; i < VALUES; ++i) page.value[i] = -1;
}

// ---------------------------------------------------------------- the thrown cans
static u32 seed = 0x2545f491u;
static int rnd(int span) { seed = seed * 1664525u + 1013904223u; return (int)(((seed >> 16) * (u32)span) >> 16); }

// Division by shifting and subtracting: the unit has no divide instruction, and the compiler's helper is not linked.
static u32 udiv(u32 n, u32 d) {
    if (!d) return 0xffffffffu;
    u32 q = 0, r = 0;
    for (int b = 31; b >= 0; --b) {
        r = (r << 1) | ((n >> b) & 1u);
        if (r >= d) { r -= d; q |= 1u << b; }
    }
    return q;
}
static int sdiv(int n, int d) {
    u32 q = udiv(n < 0 ? (u32)-n : (u32)n, d < 0 ? (u32)-d : (u32)d);
    return (n < 0) != (d < 0) ? -(int)q : (int)q;
}

static u32 isqrt(u32 x) {
    u32 r = 0, b = 1u << 30;
    while (b > x) b >>= 2;
    while (b) { if (x >= r + b) { x -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}

// The page position (Q10) and depth (Q4 cm) of a point in the world (Q4 cm).
static int project(const int* p, int* x, int* y) {
    int d[3] = {p[0] - SD_EYE[0], p[1] - SD_EYE[1], p[2] - SD_EYE[2]};
    int X = (d[0] * (SD_CAM[0] >> 2) + d[1] * (SD_CAM[1] >> 2) + d[2] * (SD_CAM[2] >> 2)) >> 12;
    int Y = (d[0] * (SD_CAM[3] >> 2) + d[1] * (SD_CAM[4] >> 2) + d[2] * (SD_CAM[5] >> 2)) >> 12;
    int Z = (d[0] * (SD_CAM[6] >> 2) + d[1] * (SD_CAM[7] >> 2) + d[2] * (SD_CAM[8] >> 2)) >> 12;
    if (Z < 16) Z = 16;
    *x = SD_CX * Q + sdiv(X * SD_FOCAL * 64, Z) * 16;
    *y = SD_CY * Q - sdiv(Y * SD_FOCAL * 64, Z) * 16;
    return Z;
}

// A can thrown out of the drawer, each in the next of the drawn colours, its sixteen drawings tumbling it end over end.
static void throw_can(int bloop) {
    u32 slot = page.hits & (u32)(TOSSES - 1);
    Toss* t = &page.toss[slot];
    if (t->frame >= 0) show(idx_toss + t->colour * SD_TUMBLE + t->frame, 0);
    t->frame = -1;
    t->colour = (int)page.colour;
    page.colour = page.colour + 1u < (u32)SD_TOSSES ? page.colour + 1u : 0u;
    t->live = 1;
    t->down = 0;
    t->bounces = 0;
    t->born = page.last_ms;
    t->p[0] = SD_OUT_X + (rnd(640) - 320); t->p[1] = SD_OUT_Y; t->p[2] = SD_OUT_Z;
    t->v[0] = (rnd(80 * 16) - 44 * 16); t->v[1] = (90 + ((bloop * 1229) >> 10)) * 16; t->v[2] = -(120 + rnd(100)) * 16;
    t->ang = 0;
    t->spin = (rnd(2) ? 1 : -1) * (40 + rnd(60));
    t->aim = rnd(512) - 256;
    page.newest = (int)slot;
    ++page.hits;
}

static void step_cans(u32 gone, int bloop) {
    int e = 1147 + bloop * 16;
    for (int k = 0; k < TOSSES; ++k) {
        Toss* t = &page.toss[k];
        int base = idx_toss + t->colour * SD_TUMBLE;
        if (!t->live) continue;
        if (!t->down) {
            t->v[1] -= (760 * 16 * (int)gone * 1049) >> 20;
            for (int j = 0; j < 3; ++j) t->p[j] += (t->v[j] * (int)gone * 1049) >> 20;
            t->ang = (t->ang + ((t->spin * (int)gone) >> 3)) & 0xfff;
            if (t->p[1] < SD_CAN_R && t->v[1] < 0) {
                t->p[1] = SD_CAN_R;
                ++t->bounces;
                int up = (-t->v[1] * e) >> 12;
                if (up > 60 * 16 && t->bounces < 4) {
                    t->v[1] = up;
                    t->v[0] = (t->v[0] * 819) >> 10;
                    t->v[2] = (t->v[2] * 819) >> 10;
                    t->spin = -((t->spin * 614) >> 10);
                } else {
                    t->down = 1;
                    t->v[1] = 0;
                    int dx = SD_EYE[0] - t->p[0], dz = SD_EYE[2] - t->p[2];
                    int len = (int)isqrt((u32)((dx >> 4) * (dx >> 4) + (dz >> 4) * (dz >> 4))) << 4;
                    if (len < 16) len = 16;
                    int ux = sdiv(dx * 1024, len), uz = sdiv(dz * 1024, len);
                    int ax = ux - ((uz * t->aim) >> 10), az = uz + ((ux * t->aim) >> 10);
                    int sp = (int)isqrt((u32)((t->v[0] >> 4) * (t->v[0] >> 4) + (t->v[2] >> 4) * (t->v[2] >> 4))) << 4;
                    if (sp < 70 * 16) sp = 70 * 16;
                    t->v[0] = (ax * sp) >> 10;
                    t->v[2] = (az * sp) >> 10;
                }
            }
        } else {
            for (int j = 0; j < 3; j += 2) {
                int v = t->v[j] - ((t->v[j] * (int)gone * 367) >> 20);
                t->v[j] = v;
                t->p[j] += (v * (int)gone * 1049) >> 20;
            }
        }
        int x, y, z = project(t->p, &x, &y);
        if (page.last_ms - t->born > 9000u || z < 60 * 16 || x < -60 * Q || x > 540 * Q || y > 280 * Q) {
            t->live = 0;
            if (t->frame >= 0) show(base + t->frame, 0);
            t->frame = -1;
            continue;
        }
        int s = sdiv(SD_TOSS_Z * Q, z), f = t->down ? 0 : (t->ang * SD_TUMBLE) >> 12;
        turn(base + f, Q, 0, s, SD_TOSS_X, SD_TOSS_Y, x, y);
        if (f != t->frame) {
            if (t->frame >= 0) show(base + t->frame, 0);
            show(base + f, 1);
            t->frame = f;
        }
    }
}

// ---------------------------------------------------------------- the page
static int cosq(int r) { int r2 = (r * r) >> 10; return 1024 - (r2 >> 1) + ((((r2 * r2) >> 10) * 43) >> 10); }
static int sinq(int r) { int r2 = (r * r) >> 10; return r - ((((r * r2) >> 10) * 171) >> 10); }

static const unsigned short EXP60[16] = {1024, 838, 686, 562, 460, 377, 308, 252, 207, 169, 139, 113, 93, 76, 62, 51};

// The unit does not keep the picture's hidden marks when the page comes up, so each part is told again whether it shows.
static void sync_all() {
    for (int i = 0; i < SD_PARTS; ++i)
        if (part[i].node) op1f_show(part[i].node, part[i].on);
}

static void paint(const Op1fFrame* now, u32 where) {
    if (page.sync) { page.sync = 0; sync_all(); }
    int v[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i)
        if (op1f_param_heard(&op1f_card_soda, ASK, where, i, &v[i]) != 0) v[i] = STARTS[i];
    for (int i = 0; i < VALUES; ++i) v[i] = v[i] < 0 ? 0 : v[i] > 100 ? 100 : v[i];
    u32 ms = now->ms, gone = ms - page.last_ms;
    if (gone > 100u) gone = 100u;
    page.last_ms = ms;
    ++page.frame;

    u32 struck = sd_struck;
    if (struck != page.struck) {
        page.struck = struck;
        if (page.hits == 0 || ms - page.thrown_ms >= (u32)THROW_MS) { throw_can(v[SD_BLOOP]); page.thrown_ms = ms; }
        page.hit_ms = ms;
        ++page.notes;
    }
    u32 since = ms - page.hit_ms;
    // Held notes count only while voices are still being rendered: a sound changed under held keys leaves their marks.
    if (sd_heard != page.heard) { page.heard = sd_heard; page.heard_ms = ms; }
    u32 held = ms - page.heard_ms < 100u ? sd_held : 0u;
    if (page.notes == 0) since = 100000u;

    int neon = ((v[SD_FLAVOUR] * (SD_STEPS - 1) + 50) * 655) >> 16;
    if (neon != page.neon) {
        show(idx_neon + page.neon, 0); show(idx_glow + page.neon, 0); show(idx_price + page.neon, 0);
        page.neon = neon;
        show(idx_neon + neon, 1); show(idx_price + neon, 1);
    }
    if (ms - page.flick_ms > 70u) {
        page.flick_ms = ms;
        page.flick = v[SD_VIBRATO] > 0 && held && rnd(1024) < 8 + v[SD_VIBRATO] * 3;
    }
    show(idx_glow + neon, !page.flick);

    int pool = v[SD_SWEET] < 34 ? 0 : v[SD_SWEET] < 67 ? 1 : 2;
    if (pool != page.pool) { show(idx_shine + page.pool, 0); show(idx_shine + pool, 1); page.pool = pool; }
    int tint = pool * SD_STEPS + neon;
    if (tint != page.tint) { show(idx_pool + page.tint, 0); show(idx_pool + tint, 1); page.tint = tint; }
    // The panel lights after each note as pop opens the filter: at once and briefly for a pluck, late and long for a swell.
    int lights = since >= (u32)v[SD_POP] * 2u && since < 120u + (u32)v[SD_POP] * 5u;
    int panel = pool + lights - (page.flick ? 1 : 0);
    panel = panel < 0 ? 0 : panel >= SD_PANELS ? SD_PANELS - 1 : panel;
    if (panel != page.panel) { show(idx_panel + page.panel, 0); show(idx_panel + panel, 1); page.panel = panel; }

    int lit = since < 300u ? (int)((page.notes + 3u) & 3u) : -1;
    if (lit != page.lit) { if (page.lit >= 0) show(idx_lit + page.lit, 0); if (lit >= 0) show(idx_lit + lit, 1); page.lit = lit; }
    int flap = since < 320u ? (3 * SD_SIN64[((since * 6554u) >> 16) & 63u] + 512) >> 10 : 0;
    flap = flap < 0 ? 0 : flap >= SD_FLAPS ? SD_FLAPS - 1 : flap;
    if (flap != page.flap) { show(idx_flap + page.flap, 0); show(idx_flap + flap, 1); page.flap = flap; }

    // Each note rattles the cans on the shelves as the machine clunks: a quick shake, each can on its own phase, that
    // dies away in about 0.3 s, harder with detune. Between notes they sit still and cost nothing to draw.
    for (int k = 0; k < 8; ++k) {
        int dx = 0;
        if (since < 300u) {
            int reach = 512 + v[SD_DETUNE] * 15, fade = EXP60[(since * 1093u) >> 16];
            dx = (((SD_SIN64[(((since * 655u) >> 10) + (u32)k * 21u) & 63u] * reach) >> 10) * fade) >> 10;
        }
        shift_to(idx_shelf + k, dx, 0);
    }
    step_cans(gone, v[SD_BLOOP]);
    Toss* top = &page.toss[page.newest];
    int bubbles = top->live && page.last_ms - top->born < 2200u && v[SD_FIZZ] ? 1 + (((v[SD_FIZZ] * 5 + 50) * 655) >> 16) : 0;
    for (int b = 0; b < SD_BUBBLES; ++b) {
        show(idx_bub + b, b < bubbles);
        if (b >= bubbles) continue;
        int x, y;
        project(top->p, &x, &y);
        static const signed char SIDE[SD_BUBBLES] = {-7, 3, -2, 6, -5, 1};
        u32 u = (ms + (u32)b * 263u + top->born * 7u) & 511u;
        shift_to(idx_bub + b, x - 240 * Q + SIDE[b] * Q, y - 112 * Q - 6 * Q - (int)((u * 22u * 1024u) >> 9));
    }

    // The cat beckons to the tempo while the sound plays: one swing a beat (a 96th of one is the period the engine is
    // handed), as wide as bloop makes it, easing in and out as the sound starts and stops.
    u32 period = sd_period ? sd_period : 60211200u;
    u32 beat_ms = (((((period >> 12) * 96u) >> 6) * 1486u) >> 16);
    if (beat_ms < 100u) beat_ms = 100u;
    page.beat = (page.beat + udiv(gone << 12, beat_ms)) & 0xfffu;
    int awake = held || since < 1500u ? 1024 : 0;
    page.wave += awake > page.wave ? (int)gone * 4 : awake < page.wave ? -(int)gone * 2 : 0;
    page.wave = page.wave < 0 ? 0 : page.wave > 1024 ? 1024 : page.wave;
    int deg = ((((SD_SIN64[(page.beat >> 6) & 63u] * page.wave) >> 10) * (10 + ((v[SD_BLOOP] * 358) >> 10))) >> 10);
    int r = (deg * 1144) >> 6;
    if (page.frame & 1u) turn(idx_paw, cosq(r), sinq(r), Q, SD_PAW_X, SD_PAW_Y, SD_PAW_X, SD_PAW_Y);

    // The air conditioner's fan turns while the sound plays, as fast as sub makes it.
    page.fan += ((u32)gone * (u32)v[SD_SUB] * (u32)page.wave) >> 12;
    int blades = (int)((page.fan >> 10) & (u32)(SD_FANS - 1));
    if (blades != page.blades) { show(idx_fan + page.blades, 0); show(idx_fan + blades, 1); page.blades = blades; }

    int layer = now->shift ? 1 : 0;
    if (layer != page.shifted) {
        for (int i = 0; i < 4; ++i) { show(idx_name[i] + page.shifted, 0); show(idx_name[i] + layer, 1); page.value[i] = -1; }
        page.shifted = layer;
    }
    int shape = layer ? -1 : v[SD_FLAVOUR] < 25 ? 0 : v[SD_FLAVOUR] <= 75 ? 1 : 2;
    if (shape != page.shape) {
        if (page.shape >= 0) show(idx_shape + page.shape, 0);
        if (shape >= 0) show(idx_shape + shape, 1);
        page.shape = shape;
    }
    for (int i = 0; i < 4; ++i) {
        int val = v[layer * 4 + i];
        if (val == page.value[i]) continue;
        page.value[i] = val;
        int segs = ((val * SD_SEGMENTS + 50) * 655) >> 16;
        for (int j = 0; j < SD_SEGMENTS; ++j) show(idx_seg[i] + j, j < segs);
        int cs = SD_TAB_COS[val], sn = SD_TAB_SIN[val];
        turn(idx_tab[i], cs, sn, Q, SD_DIAL_X[i], SD_DIAL_Y[i], SD_DIAL_X[i], SD_DIAL_Y[i]);
        for (int c = 0; c < 2; ++c) for (int d = 0; d < 10; ++d) show(idx_num[i] + c * 10 + d, 0);
        show(idx_hundred[i], val == 100);
        if (val < 100) {
            int tens = 0, ones = val;
            while (ones >= 10) { ones -= 10; ++tens; }
            int digits[2] = {tens, ones}, first = val < 10 ? 1 : 0, width = 0;
            for (int c = first; c < 2; ++c) width += SD_ADV[digits[c]];
            int x = SD_DIAL_X[i] - (width >> 1);
            for (int c = first; c < 2; ++c) {
                int at = idx_num[i] + c * 10 + digits[c];
                shift_to(at, x, 0);
                show(at, 1);
                x += SD_ADV[digits[c]];
            }
        }
    }

}

// Joins overlapping rectangles, then the closest pairs until they fit the base's limit.
static int gather(Rect* out) {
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
    while (n > OP1F_REDRAWS_MOST) {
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

// Names each rectangle with every shown part that reaches into it, in the document's order, from the last part that
// covers the whole rectangle (the black ground, the light on the ground, the machine, the lit panel, a lid): what lies
// under it cannot show. 0 when they do not fit.
static int redraw() {
    static Rect out[RECTS];
    static void* names[SD_PARTS];
    int n = gather(out), total = 0;
    for (int r = 0; r < n; ++r) {
        u32 count = 0;
        int from = 0;
        for (int i = SD_PARTS - 1; i > 0; --i) {
            const SdPart& o = SD_PART[i];
            if (part[i].on && part[i].node && o.ox1 > o.ox0 && part[i].m[0] == Q && part[i].m[4] == 0 && part[i].m[5] == 0 &&
                o.ox0 <= out[r].x0 && o.oy0 <= out[r].y0 && o.ox1 >= out[r].x1 && o.oy1 >= out[r].y1) { from = i; break; }
        }
        for (int i = from; i < SD_PARTS; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        total += (int)count;
        if (total > OP1F_REDRAW_PARTS_MOST) return 0;
        if (!op1f_page_redraw(&op1f_card_soda, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

extern "C" void soda_frame(const Op1fFrame* now) OP1F_NAMED("soda_frame");
extern "C" void soda_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_soda, "soda.svg");
        if (page.document) {
            find_parts();
            page.ready = 1;
            page.whole = AGAIN;
            page.sync = 1;
        } else op1f_log(2, "../src/main/soda.cpp", 1, "soda: its picture was not made; T1 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_soda, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/soda.cpp", 1, "soda: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.ready || now->page != &op1f_card_soda || !(how & (u32)OP1F_SHOWN_UP)) {
        page.last_ms = now->ms;
        page.whole = AGAIN;
        page.sync = 1;
        rect_count = 0;
        for (int k = 0; k < VALUES; ++k) knob_ticks[k] = 0;
        return;
    }
    step_knobs(where);
    if (!(++page.tick & 1u) || page.whole) paint(now, where);
    if (page.whole) {
        --page.whole;
        rect_count = 0;
        return;
    }
    if (!op1f_page_parts(&op1f_card_soda)) { page.whole = AGAIN; rect_count = 0; return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
