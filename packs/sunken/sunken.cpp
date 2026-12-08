#include "build_r6e_card.h"
#include "sunken_core.h"
#include "sunken_shape.h"
#include "../knob.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_sunken OP1F_NAMED("op1f_card_sunken");

enum { BLOCK_LEVEL_9 = 52, ASK_DATA = 0, ASK = 1, DATA_MOST = 3 << 20, RETRY_FRAMES = 120, VOICE_BYTES = 1536 };
enum { FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, VALUES = 8, VOICES = 6, Q = 1024, AGAIN = 2, RECTS = 128 };
enum { BRIGHT = 40, RINGS = 80, LISTS = 4, STEP_MS = 45, FLOOR_X = 185 };
static_assert(sizeof(PnVoice) <= VOICE_BYTES, "a voice fits its working memory");

static const pn_u8* volatile g_data;
static pn_u32 g_wait;

// What each voice plays, for the page: written by render, read by the frame.
static volatile u32 pv_step[VOICES], pv_level[VOICES], pv_flags[VOICES], pv_born[VOICES], pv_tick[VOICES], pv_slot[VOICES];
enum { PV_ON = 1, PV_HELD = 2 };

extern "C" void sunken_render(const Op1fVoiceBlock* now) OP1F_NAMED("sunken_render");
// The page's 0-100 amounts in the engine's own steps, and each voicing as offsets on them; grit after the engine.
static void engine_values(const int* in, int* val) {
    static const signed char LEAN[LISTS][6] = {{0, 0, 0, 0, 0, 0}, {-2, 0, 1, -3, 0, 0}, {3, 0, 7, 6, 0, 2}, {-2, 0, -5, 0, 0, 0}};
    int voi = in[0] < 0 ? 0 : in[0] >= LISTS ? LISTS - 1 : in[0], dec = in[2], felt = in[4];
    const signed char* l = LEAN[voi];
    int decay = (dec <= 50 ? 16 - ((dec * 41) >> 8) : 8 - (((dec - 50) * 31) >> 8)) + l[2];
    int hammer = (felt <= 50 ? 16 : 16 - (((felt - 50) * 41) >> 8)) + l[1];
    val[PN_TONE] = ((((50 - felt) * 82) + 512) >> 10) + l[0];
    val[PN_HAMMER] = hammer < 0 ? 0 : hammer;
    val[PN_DECAY] = decay < 2 ? 2 : decay > 20 ? 20 : decay;
    val[PN_SUSTAIN] = (in[6] * 41) >> 8;
    val[PN_WATER] = ((in[3] * 41) >> 8) + l[4];
    val[PN_DRIFT] = (in[1] * 41) >> 8;
    val[PN_RUST_V] = ((in[5] * 41) >> 8) + l[5];
    val[PN_BRIGHT] = ((((50 - felt) * 164) + 512) >> 10) + l[3];
    val[PN_VOICE] = voi;
}

static void grit(int* out, pn_u32 frames, int g) {
    int bits = (g * 10) >> 7, hold = g >> 5;
    if (bits <= 0 && hold <= 0) return;
    int mask = ~((1 << (16 + bits)) - 1), step = 1 << hold, cur = 0;
    for (pn_u32 k = 0; k < frames; ++k) {
        if (!(k & (pn_u32)(step - 1))) cur = out[k] & mask;
        out[k] = cur;
    }
}

extern "C" void sunken_render(const Op1fVoiceBlock* now) {
    PnVoice* v = (PnVoice*)now->state;
    if (!v || now->bytes < (pn_u32)BLOCK_LEVEL_9) { for (pn_u32 k = 0; k < now->frames; ++k) now->out[k] = 0; return; }
    if (now->events & (pn_u32)OP1F_VOICE_FRESH) v->on = 0;
    pn_u32 begins = now->events & (pn_u32)OP1F_VOICE_BEGINS;
    int val[PN_VALUES];
    engine_values(now->values, val);
    pn_render(*v, g_data, now->step, now->velocity, begins, now->events & (pn_u32)OP1F_VOICE_ENDS, val, now->out);
    if (v->on) pn_voice_after(*v, now->out);
    grit(now->out, now->frames, now->values[7]);
    u32 i = now->voice;
    if (i >= (u32)VOICES) return;
    int a = v->att[0] < v->att[1] ? v->att[0] : v->att[1];
    pv_step[i] = now->step;
    pv_level[i] = (u32)((a + v->damp) >> 16);
    pv_flags[i] = (v->on && v->parts ? PV_ON : 0) | (v->held ? PV_HELD : 0);
    pv_slot[i] = now->slot;
    if (begins) pv_born[i] = pv_born[i] + 1u;
    pv_tick[i] = pv_tick[i] + 1u;
}

static const int LOW[VALUES] = {0, 0, 0, 0, 0, 0, 0, 0};
static const int HIGH[VALUES] = {LISTS - 1, 100, 100, 100, 100, 100, 100, 100};
static const int STARTS[VALUES] = {0, 25, 50, 25, 50, 20, 25, 20};
enum { V_VOICING, V_WARBLE, V_DECAY, V_WATER, V_FELT, V_RUST, V_RELEASE, V_GRIT };

static volatile u32 shown_where, shown_how;
static struct {
    u32 stood, refusal_said, asked, up, whole, last_ms, shifted, seed, next_bub, moved_ms, puff;
    u32 tick[VOICES], born[VOICES], quiet[VOICES], hop[3];
    int values[4], fish[3], silt[PP_SILT];
    void* document;
} page;
static struct Bubble { int x, y, r, w; u32 born; } bub[PP_BUBBLES];
// The value row's glyphs, children of value_i and name_i: a dash, a hundreds 1, tens and ones; the voicings in slot 0.
static struct { void *neg, *hun, *ten[10], *one[10], *name[2]; } cell[4];
static void* word[LISTS];
static void *crust[2], *flames;
static int crust_on[2], flames_on;
static struct Part { void* node; short x0, y0, x1, y1; unsigned char on; int m[6]; } part[PP_PARTS];
static struct Rect { short x0, y0, x1, y1, life; } rects[RECTS];
static u32 rect_count;

extern "C" void sunken_shown(unsigned where, unsigned how) OP1F_NAMED("sunken_shown");
extern "C" void sunken_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
}

static volatile int knob_ticks[VALUES];
static u32 turned_ms[4];

// Amounts move by the knob's speed (../knob.h), the voicing one a detent; with shift, the four knobs turn values 5 to 8.
extern "C" int sunken_input(const Op1fInput* e) OP1F_NAMED("sunken_input");
extern "C" int sunken_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= 4u) return 0;
    u32 i = e->key + (e->shift ? 4u : 0u);
    int steps = knob_steps(e->turn, &turned_ms[e->key]);
    knob_ticks[i] = knob_ticks[i] + (i == (u32)V_VOICING ? e->turn >> 10 : steps);
    return 1;
}

static int pick(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void step_knobs(u32 where) {
    for (int k = 0; k < VALUES; ++k) {
        int ticks = knob_ticks[k], now = 0;
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        if (op1f_param_get(&op1f_card_sunken, ASK, where, (u32)k, &now) == 0)
            op1f_param_set(&op1f_card_sunken, ASK, where, (u32)k, pick(now + ticks, LOW[k], HIGH[k]));
    }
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

static void dirty_part(int i) { dirty(part[i].x0, part[i].y0, part[i].x1, part[i].y1); }

static void show(int i, int on) {
    if (!part[i].node || part[i].on == (on != 0)) return;
    part[i].on = on != 0;
    op1f_show(part[i].node, on);
    dirty_part(i);
}

// Moves part i by a Q10 matrix, like SVG's matrix(a b c d e f): x' = (a x + c y + e) / 1024, y' = (b x + d y + f) / 1024.
static void move(int i, int a, int b, int c, int d, int e, int f) {
    Part* p = &part[i];
    int* m = p->m;
    if (!p->node || (m[0] == a && m[1] == b && m[2] == c && m[3] == d && m[4] == e && m[5] == f)) return;
    if (p->on) dirty_part(i);
    m[0] = a; m[1] = b; m[2] = c; m[3] = d; m[4] = e; m[5] = f;
    int nine[9] = {a, b, 0, c, d, 0, e, f, Q};
    op1f_move(p->node, nine);
    const PpPart& r = PP_PART[i];
    int xs[2] = {r.x0, r.x1}, ys[2] = {r.y0, r.y1}, x0 = 0x7fffffff, y0 = 0x7fffffff, x1 = -0x7fffffff, y1 = -0x7fffffff;
    for (int j = 0; j < 4; ++j) {
        int x = xs[j & 1], y = ys[j >> 1], X = a * x + c * y + e, Y = b * x + d * y + f;
        x0 = X < x0 ? X : x0; x1 = X > x1 ? X : x1; y0 = Y < y0 ? Y : y0; y1 = Y > y1 ? Y : y1;
    }
    p->x0 = (short)((x0 >> 10) - 1); p->x1 = (short)((x1 >> 10) + 2);
    p->y0 = (short)((y0 >> 10) - 1); p->y1 = (short)((y1 >> 10) + 2);
    if (p->on) dirty_part(i);
}

static void put(int i, int e, int f) { move(i, Q, 0, 0, Q, e & ~1023, f & ~1023); }

static int sn(int i) { return PP_SIN[i & 1023]; }
static int cs(int i) { return PP_SIN[(i + 256) & 1023]; }

static void find_parts() {
    for (int i = 0; i < PP_PARTS; ++i) {
        part[i].node = op1f_node(page.document, PP_PART[i].name);
        part[i].x0 = PP_PART[i].x0; part[i].y0 = PP_PART[i].y0; part[i].x1 = PP_PART[i].x1; part[i].y1 = PP_PART[i].y1;
        part[i].on = !PP_PART[i].hidden;
        part[i].m[0] = Q; part[i].m[3] = Q;
    }
    if (!op1f_parts_1) op1f_log(2, "sunken", 1, "sunken: the base cannot redraw parts of a page");
}

// Each time the page comes up the unit has forgotten what was hidden, so every part is told again; the page is then
// drawn whole.
static void fresh_page() {
    for (int i = 0; i < PP_PARTS; ++i) {
        part[i].on = !PP_PART[i].hidden;
        if (part[i].node) op1f_show(part[i].node, part[i].on);
    }
    for (int k = 0; k < 2; ++k) { crust_on[k] = 0; if (crust[k]) op1f_show(crust[k], 0); }
    flames_on = 0;
    if (flames) op1f_show(flames, 0);
    page.shifted = 2u;
    for (int i = 0; i < 4; ++i) page.values[i] = -1000;
    page.whole = AGAIN;
    rect_count = 0;
}

static void* node_of(const char* stem, int a, int b) {
    char at[16];
    u32 n = 0;
    while (stem[n]) { at[n] = stem[n]; ++n; }
    at[n++] = (char)('0' + a);
    if (b >= 0) { at[n++] = '_'; at[n++] = (char)('0' + b); }
    at[n] = 0;
    return op1f_node(page.document, at);
}

static void find_cells() {
    for (int i = 0; i < 4; ++i) {
        cell[i].neg = node_of("neg_", i, -1);
        cell[i].hun = node_of("hun_", i, -1);
        for (int d = 0; d < 10; ++d) { cell[i].ten[d] = node_of("ten_", i, d); cell[i].one[d] = node_of("one_", i, d); }
        for (int k = 0; k < 2; ++k) cell[i].name[k] = node_of("name_", i, k);
    }
    for (int k = 0; k < LISTS; ++k) word[k] = node_of("word_", k, -1);
    for (int k = 0; k < 2; ++k) crust[k] = node_of("crust_", k, -1);
    flames = op1f_node(page.document, "flames");
    for (int i = 0; i < PP_SILT; ++i) page.silt[i] = (FLOOR_X + i * 31) << 16;
    for (int i = 0; i < 3; ++i) page.fish[i] = (i * 388000) & 0xfffff;
    page.seed = 0x9e3779b9u;
}

// A glyph inside slot `parent`: shown or hidden, and moved right by dx (q); the slot is drawn again.
static void cell_at(void* p, int on, int dx, int parent) {
    if (!p) return;
    if (on) {
        int m[9] = {Q, 0, 0, 0, Q, 0, dx, 0, Q};
        op1f_move(p, m);
    }
    op1f_show(p, on);
    if (part[parent].on) dirty_part(parent);
}

// A child of the chandelier: shown or hidden, the chandelier drawn again.
static void child(void* p, int* was, int on) {
    if (!p || *was == on) return;
    *was = on;
    op1f_show(p, on);
    if (part[PP_CHAND].on) dirty_part(PP_CHAND);
}

// Slot i's value: '-' alone when it is not heard yet, the voicing's name in slot 0 without shift, else the number centred.
static void put_value(int i, int k, int heard, int v) {
    const auto& c = cell[i];
    int slot = PP_VALUE_0 + 2 * i, named = heard && k == V_VOICING, number = heard && !named;
    int hun = number && v >= 100, tens = -1, ones = -1;
    if (number) {
        int t = 0, r = hun ? v - 100 : v;
        while (r >= 10) { r -= 10; ++t; }
        tens = hun || t ? t : -1;
        ones = r;
    }
    int wide = (!heard ? PP_ADV[10] : 0) + (hun ? PP_ADV[1] : 0) + (tens >= 0 ? PP_ADV[tens] : 0) + (ones >= 0 ? PP_ADV[ones] : 0);
    int x = (60 + 120 * i) * Q - (wide >> 1);
    cell_at(c.neg, !heard, x, slot);
    cell_at(c.hun, hun, x, slot);
    if (hun) x += PP_ADV[1];
    for (int d = 0; d < 10; ++d) cell_at(c.ten[d], d == tens, x, slot);
    if (tens >= 0) x += PP_ADV[tens];
    for (int d = 0; d < 10; ++d) cell_at(c.one[d], d == ones, x, slot);
    if (i == 0)
        for (int w = 0; w < LISTS; ++w) cell_at(word[w], named && w == v, 0, slot);
}

// The key a step plays: -1 below A0, 88 above C8.
static int key_of(u32 step) {
    if (step < PP_KEY_STEP[0]) return -1;
    int lo = 0, hi = 88;
    while (hi - lo > 1) {
        int mid = (lo + hi) >> 1;
        if (step >= PP_KEY_STEP[mid]) lo = mid;
        else hi = mid;
    }
    return step >= PP_KEY_STEP[88] ? 88 : lo;
}

static u32 rnd() {
    u32 x = page.seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    page.seed = x;
    return x;
}

// A fish that hops on a note lets out two bubbles from its mouth (x, y in q).
static void add_bubbles(int x, int y, u32 ms) {
    for (int j = 0; j < 2; ++j) {
        Bubble& b = bub[page.next_bub];
        u32 r = rnd();
        b.x = x + (j ? 1024 : 0);
        b.y = y - j * 4 * Q;
        b.r = 1229 + (int)(r & 2047);
        b.w = (int)((r >> 12) & 1023);
        b.born = ms | 1u;
        page.next_bub = page.next_bub + 1u >= (u32)PP_BUBBLES ? 0u : page.next_bub + 1u;
    }
}

enum { LIT_KEYS = 12 };
static const unsigned char COUPLE_OF[LIT_KEYS] = {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2};
static const unsigned char STRING_OF[LIT_KEYS] = {0, 1, 2, 3, 4, 5, 6, 0, 1, 3, 4, 5};
static const unsigned char SLOT_OF[3] = {0, 4, 2};
static const int TURN[3] = {2163, 2523, 2884};

// The three couples circle the floor and hop on notes; the farther of a couple is drawn first, couple 1 always in front.
static void dance(u32 ms, int warble) {
    int lean = (warble * 87) >> 8;
    for (int c = 0; c < 3; ++c) {
        int at = (int)(((ms * (u32)TURN[c]) >> 16) + (u32)(c * 82)) & (PP_ORBIT_STEPS - 1);
        u32 dt = page.hop[c] ? ms - page.hop[c] : 1000u;
        int up = PP_HOP[dt >> 4 > 16u ? 16 : dt >> 4];
        int r = (sn((int)((ms * 21361u) >> 16) + c * 163) * lean) >> 14, cr = cs(r), sr = sn(r);
        int far = at > 0 && at < PP_ORBIT_STEPS / 2;
        for (int k = 0; k < 2; ++k) {
            int j = (at + k * (PP_ORBIT_STEPS / 2)) & (PP_ORBIT_STEPS - 1), behind = (k == 0) == (far != 0);
            const int* o = PP_ORBIT[c][j];
            int sc = o[2], sx = (j > 0 && j < PP_ORBIT_STEPS / 2) ? -sc : sc, slot = SLOT_OF[c] + (behind ? 0 : 1);
            move(PP_SHADOW_0 + slot, sc, 0, 0, sc, o[0] & ~1023, o[1] & ~1023);
            move(PP_DANCER_0 + slot, (sx * cr) >> 14, (sc * sr) >> 14, -((sx * sr) >> 14), (sc * cr) >> 14, o[0] & ~1023, (o[1] - ((up * sc) >> 10)) & ~1023);
            if (!behind && (page.puff >> c) & 1u) {
                page.puff &= ~(1u << c);
                add_bubbles(o[0] + ((sx * 13) >> 1), o[1] - ((up * sc) >> 10) - 3 * Q, ms);
            }
        }
    }
}

static void swing(u32 ms, int warble) {
    int amp = 78 + ((warble * 735) >> 7);
    int sw = (((sn((int)((ms * 8546u) >> 16)) * amp) >> 14) - 130) >> 4, c = cs(sw) >> 4, s = sn(sw) >> 4;
    move(PP_CHAND, c, -s, s, c, PP_HOOK[0], PP_HOOK[1]);
    for (int i = 0; i < 3; ++i) {
        int amp_k = ((200 + 9 * warble) * PP_KELP[i][2]) >> 16;
        int r = (sn((int)((ms * 9612u) >> 16) + 212 * i) * amp_k) >> 14, kc = cs(r) >> 4, ks = sn(r) >> 4;
        move(PP_KELP_0 + i, kc, ks, -ks, kc, PP_KELP[i][0], PP_KELP[i][1]);
    }
}

static void swim(u32 ms, u32 gone, int water, int grit, int decay, int warble) {
    int fish = 3 - ((water * 123) >> 12);
    for (int i = 0; i < 3; ++i) {
        int f = page.fish[i] + (int)gone * (52 + 16 * i);
        if (f >= 1468006) f -= 1468006;
        page.fish[i] = f;
        f -= 734003;
        int on = i < fish && f > -335544 && f < 335544;
        if (on) put(PP_WF_0 + i, PP_FISH[i][0] + (((f >> 8) * PP_FISH[i][2]) >> 12), PP_FISH[i][1] + (((f >> 8) * PP_FISH[i][3]) >> 12));
        show(PP_WF_0 + i, on);
    }
    int drift = 262 + 14 * warble;
    for (int i = 0; i < PP_SILT; ++i) {
        int x = page.silt[i] + (int)gone * drift;
        if (x >= 490 << 16) x -= (490 - FLOOR_X) << 16;
        page.silt[i] = x;
        int on = i * 100 < grit * PP_SILT;
        if (on) put(PP_SILT_0 + i, x >> 6, (PP_SILT_Y[i] << 10) + ((sn((int)((ms * 6409u) >> 16) + i * 163) * 5) >> 4));
        show(PP_SILT_0 + i, on);
    }
    int rise = 3932 - 25 * decay, sway = 2048 + 41 * warble;
    for (int i = 0; i < PP_BUBBLES; ++i) {
        Bubble& b = bub[i];
        u32 age = ms - b.born;
        int y = b.y - (int)((age * (u32)rise) >> 6);
        if (b.born && (age > 20000u || y < 10 * Q)) b.born = 0;
        if (b.born) {
            int k = (b.r + (int)((age * 131u) >> 8)) >> 1;
            move(PP_BUB_0 + i, k, 0, 0, k, (b.x + ((sn((int)((age * 44506u) >> 16) + b.w) * sway) >> 14)) & ~1023, y & ~1023);
        }
        show(PP_BUB_0 + i, b.born != 0);
    }
}

static void paint(u32 where, u32 how, u32 shift, u32 ms, u32 gone) {
    int v[VALUES], heard[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i) {
        heard[i] = op1f_param_heard(&op1f_card_sunken, ASK, where, i, &v[i]) == 0;
        v[i] = pick(heard[i] ? v[i] : STARTS[i], LOW[i], HIGH[i]);
    }

    u32 level[PP_KEYS], keys = 0, held = 0;
    for (int k = 0; k < PP_KEYS; ++k) level[k] = 255u;
    for (int i = 0; i < VOICES; ++i) {
        u32 tick = pv_tick[i], flags = pv_flags[i];
        if (tick != page.tick[i]) { page.tick[i] = tick; page.quiet[i] = 0; }
        else if (page.quiet[i] < 1000u) page.quiet[i] += gone;
        if (pv_slot[i] != where || page.quiet[i] > 40u || !(flags & PV_ON)) continue;
        int k88 = key_of(pv_step[i]);
        int k = PP_KEY12[k88 < 0 ? 0 : k88 > 87 ? 87 : k88], s = STRING_OF[k];
        if (pv_born[i] != page.born[i]) {
            page.born[i] = pv_born[i];
            page.hop[COUPLE_OF[k]] = ms | 1u;
            page.puff |= 1u << COUPLE_OF[k];
        }
        if (pv_level[i] < level[s]) level[s] = pv_level[i];
        if (flags & PV_HELD) { keys |= 1u << k; held = 1; }
    }

    int felt = (v[V_FELT] * 123) >> 12;
    felt = felt > 2 ? 2 : felt;
    for (int k = 0; k < PP_KEYS; ++k) {
        int lit = level[k] < (u32)BRIGHT ? felt : level[k] < (u32)RINGS ? felt + 1 : -1;
        for (int c = 0; c < 4; ++c) show(PP_STR_0 + 5 * k + 1 + c, c == lit);
        show(PP_KEY_0 + k, (keys >> k) & 1u);
    }
    for (int k = 0; k < LIT_KEYS - PP_KEYS; ++k) show(PP_KB_0 + k, (keys >> (PP_KEYS + k)) & 1u);

    int shade = (v[V_WATER] * 41) >> 10;
    for (int i = 0; i < 3; ++i)
        for (int s = 0; s < 3; ++s) show(PP_GLASS_0_0 + 3 * i + s, s == shade);
    int rust = v[V_RUST], stains = ((rust * 4 + 50) * 41) >> 12;
    for (int i = 0; i < 4; ++i) show(PP_RUST_0 + i, i < stains);
    child(crust[0], &crust_on[0], rust > 40);
    child(crust[1], &crust_on[1], rust > 80);
    child(flames, &flames_on, held || v[V_RELEASE] > 40);

    // The scene moves about 20 times a second, so most frames redraw only what notes and knobs changed.
    u32 since = ms - page.moved_ms;
    if (since >= (u32)STEP_MS) {
        page.moved_ms = ms;
        since = since > 200u ? 200u : since;
        swing(ms, v[V_WARBLE]);
        dance(ms, v[V_WARBLE]);
        swim(ms, since, v[V_WATER], v[V_GRIT], v[V_DECAY], v[V_WARBLE]);
    }

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    show(PP_STATUS, (int)off);
    u32 first = shift ? 4u : 0u;
    if ((shift != 0) != page.shifted) {
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 2; ++k) cell_at(cell[i].name[k], k == (shift != 0), 0, PP_VALUE_0 + 2 * i + 1);
        page.shifted = shift != 0;
        for (int i = 0; i < 4; ++i) page.values[i] = -1000;
    }
    for (int i = 0; i < 4; ++i) {
        u32 k = first + (u32)i;
        int shown = heard[k] ? v[k] : -999;
        if (shown == page.values[i]) continue;
        put_value(i, (int)k, heard[k], v[k]);
        page.values[i] = shown;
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
        for (int i = 0; i < PP_PARTS && count < (u32)OP1F_REDRAW_PARTS_MOST; ++i) {
            const Part& p = part[i];
            if (!p.on || !p.node || p.x1 <= out[r].x0 || p.x0 >= out[r].x1 || p.y1 <= out[r].y0 || p.y0 >= out[r].y1) continue;
            names[count++] = p.node;
        }
        if (!op1f_page_redraw(&op1f_card_sunken, out[r].x0, out[r].y0, out[r].x1 - out[r].x0, out[r].y1 - out[r].y0, names, count)) return 0;
    }
    return 1;
}

static void age_rects() {
    u32 kept = 0;
    for (u32 i = 0; i < rect_count; ++i)
        if (--rects[i].life > 0) rects[kept++] = rects[i];
    rect_count = kept;
}

static void load_data(const Op1fFrame* now) {
    if (g_data || now->disk) return;
    if (g_wait) { --g_wait; return; }
    void* mem = op1f_memory(&op1f_card_sunken, ASK_DATA);
    if (!mem) return;
    int got = op1f_read(&op1f_card_sunken, 0, "sunken.bin", mem, DATA_MOST);
    if (got > 0 && pn_check((const pn_u8*)mem, (pn_u32)got)) { g_data = (const pn_u8*)mem; return; }
    op1f_log(2, "sunken", 1, got > 0 ? "sunken: sunken.bin is not a sunken data file" : "sunken: sunken.bin could not be read (%d)", got);
    g_wait = RETRY_FRAMES;
}

extern "C" void sunken_frame(const Op1fFrame* now) OP1F_NAMED("sunken_frame");
extern "C" void sunken_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    load_data(now);
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_sunken, "sunken.svg");
        if (page.document) {
            find_parts();
            find_cells();
        } else op1f_log(2, "sunken", 1, "sunken: its picture was not made; T1 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_sunken, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "sunken", 1, "sunken: the base did not take its page; T1 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where, gone = now->ms - page.last_ms;
    page.last_ms = now->ms;
    if (!page.document || now->page != &op1f_card_sunken || !(how & (u32)OP1F_SHOWN_UP)) {
        page.up = 0;
        rect_count = 0;
        for (int k = 0; k < VALUES; ++k) knob_ticks[k] = 0;
        return;
    }
    if (!page.up) fresh_page();
    page.up = 1;
    step_knobs(where);
    paint(where, how, now->shift, now->ms, gone > 100u ? 100u : gone);
    if (page.whole) {
        --page.whole;
        age_rects();
        return;
    }
    if (!op1f_page_parts(&op1f_card_sunken)) { page.whole = AGAIN; age_rects(); return; }
    if (rect_count && !redraw()) page.whole = AGAIN;
    age_rects();
}
