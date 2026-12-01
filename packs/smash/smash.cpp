#include "build_r6e_card.h"
#include "smash_dsp.h"
#include "smash_shape.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_smash OP1F_NAMED("op1f_card_smash");

enum { ASK = 0, KNOBS = 4, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, Q = 1024 };
enum { STEP = 2, TEXT = 48, CELLS = 3, QUIET_FRAMES = 6, WISPS = 3 };
// A band's gain to its pose: 9 poses for -9 dB to +9 dB (4 poses a 383, which is 9 dB in 256ths of a doubling, in Q18).
enum { POSE_MID = SM_POSES / 2, POSE_PER_GAIN = 2737 };

static_assert(sizeof(SmState) == 72, "the recipe's state_bytes");

static const char KEY[] = "smash_shift";

static volatile u32 blocks;

extern "C" void smash_process(const Op1fEffectBlock* now) OP1F_NAMED("smash_process");
extern "C" void smash_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || !now->state || now->frames < (u32)SM_FRAMES) return;
    u32 at = blocks + 1;
    blocks = at;
    sm_process(now->place, (SmState*)now->state, now->values, now->fresh, at, now->left, now->right);
}

static volatile u32 shown_where, shown_how, dirty[3];
static volatile int shift_ticks[KNOBS];
static struct {
    u32 stood, refusal_said, asked, off, up, read_all, heard, quiet;
    void* document;
    int pose[4], shown_q8[KNOBS], layer, drum[KNOBS][CELLS][2], rise[WISPS], wisp_on[WISPS];
} page;
static struct {
    void *patty, *cheese, *tomato, *lettuce, *bun, *cook, *off, *steam[WISPS];
    void *pose[4][SM_POSES], *ptr[KNOBS], *drum[KNOBS], *name[KNOBS][2], *digit[KNOBS][CELLS][10];
} part;

extern "C" void smash_shown(unsigned where, unsigned how) OP1F_NAMED("smash_shown");
extern "C" void smash_shown(unsigned where, unsigned how) {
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
    if (place >= (u32)OP1F_PLACE_HOSTED && place < (u32)SM_PLACES) { *which = place - (u32)OP1F_PLACE_HOSTED; return OP1F_KEEP_HOSTED; }
    return 0;
}

extern "C" void smash_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("smash_changed");
extern "C" void smash_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    int place = place_of(where, which);
    if (place >= 0) dirty[place >> 5] = dirty[place >> 5] | (1u << (place & 31));
}

static void read_kept(u32 place) {
    u32 which = 0;
    int where = keep_of(place, &which);
    if (!where) return;
    char text[TEXT];
    int got = op1f_value_get(&op1f_card_smash, (u32)where, which, KEY, text, TEXT);
    int found[KNOBS] = {0, 0, 0, 0}, k = 0, n = 0, in = 0, minus = 0;
    for (int i = 0; got > 0 && i < got && k < KNOBS; ++i) {
        char c = text[i];
        if (c >= '0' && c <= '9') { n = n * 10 + (c - '0'); in = 1; }
        else if (c == '-') minus = 1;
        else if (in) { found[k++] = minus ? 0 : n + 1; n = in = minus = 0; }
    }
    for (int j = 0; j < KNOBS; ++j) sm_extra[place][j] = k == KNOBS ? (found[j] > 101 ? 101 : found[j]) : 0;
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
        put_number(digits, sm_extra_of(place, k));
        for (u32 i = 0; digits[i]; ++i) text[at++] = digits[i];
        text[at++] = k + 1 < KNOBS ? ',' : ']';
    }
    text[at] = 0;
    op1f_value_set(&op1f_card_smash, (u32)where, which, KEY, text);
}

// What each moving part was last told, so a part that has not changed is not sent again (each change redraws the page).
enum { KEPT = 20 };
static struct Kept { void* p; int m[6]; } kept[KEPT];
static u32 kept_count;

static void move(void* p, int a, int b, int c, int d, int e, int f) {
    if (!p) return;
    Kept* k = 0;
    for (u32 i = 0; i < kept_count && !k; ++i)
        if (kept[i].p == p) k = &kept[i];
    if (!k && kept_count < (u32)KEPT) { k = &kept[kept_count++]; k->p = p; k->m[0] = 0x7fffffff; }
    if (k && k->m[0] == a && k->m[1] == b && k->m[2] == c && k->m[3] == d && k->m[4] == e && k->m[5] == f) return;
    if (k) { k->m[0] = a; k->m[1] = b; k->m[2] = c; k->m[3] = d; k->m[4] = e; k->m[5] = f; }
    int m[9] = {a, b, 0, c, d, 0, e, f, 1024};
    op1f_move(p, m);
}

static void moved(void* p, int dy) { move(p, Q, 0, 0, Q, 0, dy); }

static void show(void* p, int on) { if (p) op1f_show(p, on); }

static void* node(const char* name) { return op1f_node(page.document, name); }

// A part's name: the stem, then up to three numbers joined by '_' (each below 20).
static void* node_of(const char* stem, int a, int b, int c) {
    char s[24];
    u32 at = 0;
    while (stem[at] && at < 12u) { s[at] = stem[at]; ++at; }
    const int nums[3] = {a, b, c};
    for (int i = 0; i < 3 && nums[i] >= 0; ++i) {
        int v = nums[i];
        if (i) s[at++] = '_';
        if (v >= 10) { s[at++] = '1'; v -= 10; }
        s[at++] = (char)('0' + v);
    }
    s[at] = 0;
    return node(s);
}

static const char* const LAYERS[4] = {"patty_", "cheese_", "tomato_", "bun_"};

static void find_parts() {
    part.patty = node("patty");
    part.cheese = node("cheese");
    part.tomato = node("tomato");
    part.lettuce = node("lettuce");
    part.bun = node("bun");
    part.cook = node("cook");
    part.off = node("status_off");
    for (int k = 0; k < WISPS; ++k) {
        part.steam[k] = node_of("steam_", k, -1, -1);
        page.rise[k] = k * 21845;
    }
    for (int l = 0; l < 4; ++l)
        for (int k = 0; k < SM_POSES; ++k) part.pose[l][k] = node_of(LAYERS[l], k, -1, -1);
    for (int i = 0; i < KNOBS; ++i) {
        part.ptr[i] = node_of("ptr_", i, -1, -1);
        part.drum[i] = node_of("drum_", i, -1, -1);
        for (int layer = 0; layer < 2; ++layer) part.name[i][layer] = node_of("name_", i, layer, -1);
        for (int c = 0; c < CELLS; ++c)
            for (int d = 0; d < 10; ++d) part.digit[i][c][d] = node_of("dg_", i, c, d);
    }
}

// Each time the page comes up, every part that can be hidden is hidden here (the unit does not always honour the
// picture's own hidden flags), and what the page last sent is forgotten, so the next paint shows just what belongs.
static void fresh_page() {
    for (int l = 0; l < 4; ++l) {
        for (int k = 0; k < SM_POSES; ++k) show(part.pose[l][k], 0);
        page.pose[l] = -1;
    }
    for (int i = 0; i < KNOBS; ++i) {
        for (int c = 0; c < CELLS; ++c) {
            for (int d = 0; d < 10; ++d) show(part.digit[i][c][d], 0);
            page.drum[i][c][0] = page.drum[i][c][1] = -1;
        }
        show(part.name[i][0], 0);
        show(part.name[i][1], 0);
        page.shown_q8[i] = -1;
    }
    for (int k = 0; k < WISPS; ++k) page.wisp_on[k] = -1;
    page.layer = -1;
    page.off = 2;
    kept_count = 0;
}

static int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static int pose_of(int gain) { return clamp(POSE_MID + ((gain * POSE_PER_GAIN + (1 << 17)) >> 18), 0, SM_POSES - 1); }

static void set_pose(int layer, int k) {
    if (page.pose[layer] == k) return;
    if (page.pose[layer] >= 0) show(part.pose[layer][page.pose[layer]], 0);
    show(part.pose[layer][k], 1);
    page.pose[layer] = k;
}

// The burger: each part in its band's pose, stacked on the part below; the spatula comes down as any band is pushed.
static void stack(const int* gain) {
    int low = pose_of(gain[0]), mid = pose_of(gain[1]), high = pose_of(gain[2]);
    set_pose(0, low);
    set_pose(1, mid);
    set_pose(2, mid);
    set_pose(3, high);
    int cheese = SM_REST_PATTY - SM_PATTY_H[low], tomato = cheese - SM_CHEESE_H[mid];
    int lettuce = tomato - SM_TOMATO_H[mid] + SM_LETTUCE_UP, bun = lettuce - SM_LETTUCE_H, top = bun - SM_BUN_H[high];
    moved(part.cheese, cheese - SM_REST_CHEESE);
    moved(part.tomato, tomato - SM_REST_TOMATO);
    moved(part.lettuce, lettuce - SM_REST_LETTUCE);
    moved(part.bun, bun - SM_REST_BUN);
    int least = low < mid ? low : mid;
    least = least < high ? least : high;
    int press = clamp(POSE_MID - least, 0, POSE_MID) * (Q / POSE_MID);
    moved(part.cook, top - SM_COOK_GAP + ((press * SM_COOK_PRESS) >> 10) - SM_REST_COOK);
}

// A dial: its pointer turned to the knob's place (0 to 100), and its drum rolled toward the number it shows. The drum's
// columns turn like an odometer's: the ones roll freely, the tens and hundreds turn over as the column to their right
// passes 9. A column above the number's own digits stays blank, and the drum slides so the number sits in its window's
// middle.
static void dial(int i, int knob, int number) {
    move(part.ptr[i], SM_COS[knob], SM_SIN[knob], -SM_SIN[knob], SM_COS[knob], SM_DIAL_X[i], SM_DIAL_Y);
    int len = number >= 100 ? 3 : number >= 10 ? 2 : 1;
    move(part.drum[i], Q, 0, 0, Q, -((CELLS - len) * SM_CELL) / 2, 0);
    int want = number * 256, s = page.shown_q8[i];
    s = s < 0 ? want : s + ((want - s) >> 2);
    if (s - want < 24 && want - s < 24) s = want;
    if (s == page.shown_q8[i]) return;
    page.shown_q8[i] = s;
    static const int UNIT[CELLS] = {100 * 256, 10 * 256, 256};
    for (int c = 0; c < CELLS; ++c) {
        int unit = UNIT[c], whole = 0, rest = s;
        while (rest >= unit) { rest -= unit; ++whole; }
        int roll = c == CELLS - 1 ? rest : clamp(rest - (unit - 256), 0, 256);
        int pos = whole * 256 + roll, d0 = pos >> 8, frac = pos & 255;
        while (d0 >= 10) d0 -= 10;
        int a = c < CELLS - 1 && whole == 0 ? -1 : d0, b = !frac ? -1 : (d0 == 9 ? 0 : d0 + 1);
        int* was = page.drum[i][c];
        if (was[0] >= 0 && was[0] != a && was[0] != b) show(part.digit[i][c][was[0]], 0);
        if (was[1] >= 0 && was[1] != a && was[1] != b) show(part.digit[i][c][was[1]], 0);
        if (a >= 0) {
            show(part.digit[i][c][a], 1);
            if (part.digit[i][c][a]) { int m[9] = {Q, 0, 0, 0, Q, 0, 0, -((frac * SM_DRUM_H) >> 8), 1024}; op1f_move(part.digit[i][c][a], m); }
        }
        if (b >= 0) {
            show(part.digit[i][c][b], 1);
            if (part.digit[i][c][b]) { int m[9] = {Q, 0, 0, 0, Q, 0, 0, (((256 - frac) * SM_DRUM_H) >> 8), 1024}; op1f_move(part.digit[i][c][b], m); }
        }
        was[0] = a;
        was[1] = b;
    }
}

// Steam rises over the burger all the time, like steam: each wisp leaves the bun quickly and slows as it climbs, sways
// side to side, and is gone for the last part of its climb before it starts again. A quick attack cycles it faster
// (about 44 frames a climb at 0, 110 at 100), a long release lets it climb higher (24 to 84 px). Each wisp keeps its
// own pace, so they never move together. Phases are 16-bit turns.
static const short SINE[32] = {0, 200, 392, 569, 724, 851, 946, 1004, 1024, 1004, 946, 851, 724, 569, 392, 200, 0, -200, -392, -569, -724, -851, -946, -1004, -1024, -1004, -946, -851, -724, -569, -392, -200};
static const short WISP_PACE[WISPS] = {1024, 1178, 922};

static void steam(int attack, int release) {
    int step = 600 + (100 - attack) * 9, height = 24 + ((release * 614) >> 10);
    for (int k = 0; k < WISPS; ++k) {
        int phase = (page.rise[k] + ((step * WISP_PACE[k]) >> 10)) & 0xffff;
        page.rise[k] = phase;
        int left = (65536 - phase) >> 1, eased = 65536 - ((left * left) >> 14);   // 1 - (1 - t)^2
        int on = phase < 0xd800;
        if (on != page.wisp_on[k]) { show(part.steam[k], on); page.wisp_on[k] = on; }
        if (!on) continue;
        int sway = SINE[((phase >> 11) + k * 11) & 31] * 3;
        move(part.steam[k], Q, 0, 0, Q, sway, -((eased >> 6) * height));
    }
}

static void paint(u32 where, u32 how, int layer) {
    int knob[KNOBS];
    for (int i = 0; i < KNOBS; ++i) {
        int got = 0;
        knob[i] = op1f_param_heard(&op1f_card_smash, ASK, where, (u32)i, &got) == 0 ? clamp(got, 0, 100) : SM_START[i];
    }
    if (layer != page.layer) {
        for (int i = 0; i < KNOBS; ++i) { show(part.name[i][0], layer == 0); show(part.name[i][1], layer == 1); }
        page.layer = layer;
    }
    for (int i = 0; i < KNOBS; ++i) {
        int v = layer ? sm_extra_of(where, i) : knob[i], number = v;
        if (!layer && i == SM_ATTACK) number = 1 + ((v * 1014 + 512) >> 10);
        if (!layer && i == SM_RELEASE) number = 10 + ((v * 5018 + 512) >> 10);
        dial(i, v, number);
    }

    u32 off = (how & (u32)OP1F_SHOWN_OFF) != 0;
    if (off != page.off) {
        show(part.off, (int)off);
        page.off = off;
    }

    // While its place makes no sound the burger rests; otherwise it follows each band's gain.
    int gain[SM_BANDS] = {0, 0, 0};
    u32 heard = where < (u32)SM_PLACES ? sm_heard[where] : 0;
    page.quiet = heard == page.heard ? page.quiet + 1 : 0;
    page.heard = heard;
    int live = page.quiet < (u32)QUIET_FRAMES && where < (u32)SM_PLACES;
    if (live)
        for (int b = 0; b < SM_BANDS; ++b) gain[b] = sm_shown_gain[where][b];
    stack(gain);
    steam(knob[SM_ATTACK], knob[SM_RELEASE]);
}

// With shift held on the page, the four knobs turn low, mid, high and mix, which the pack keeps with the sound; without
// it, they turn downward, upward, attack and release through the firmware.
extern "C" int smash_input(const Op1fInput* e) OP1F_NAMED("smash_input");
extern "C" int smash_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= (u32)KNOBS || !e->shift) return 0;
    shift_ticks[e->key] = shift_ticks[e->key] + (e->turn > 0 ? 1 : e->turn < 0 ? -1 : 0);
    return 1;
}

static void step_knobs(u32 where) {
    int changed = 0;
    for (int k = 0; k < KNOBS; ++k) {
        int ticks = shift_ticks[k];
        if (!ticks || where >= (u32)SM_PLACES) continue;
        shift_ticks[k] = shift_ticks[k] - ticks;
        sm_extra[where][k] = clamp(sm_extra_of(where, k) + ticks * STEP, 0, 100) + 1;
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

extern "C" void smash_frame(const Op1fFrame* now) OP1F_NAMED("smash_frame");
extern "C" void smash_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    read_dirty();
    if (!page.asked) {
        page.asked = 1;
        page.document = op1f_picture(&op1f_card_smash, "smash.svg");
        if (page.document) find_parts();
        else op1f_log(2, "../src/main/smash.cpp", 1, "smash: its picture was not made; T3 shows the base's blank page");
    }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_smash, ASK, page.document)) page.stood = 1;
        else if (!page.refusal_said) {
            page.refusal_said = 1;
            op1f_log(2, "../src/main/smash.cpp", 1, "smash: the base did not take its page; T3 shows the base's blank page with its name");
        }
    }
    u32 how = shown_how, where = shown_where;
    if (!page.document || now->page != &op1f_card_smash || !(how & (u32)OP1F_SHOWN_UP)) {
        page.up = 0;
        for (int k = 0; k < KNOBS; ++k) shift_ticks[k] = 0;
        return;
    }
    if (!page.up) fresh_page();
    page.up = 1;
    step_knobs(where);
    paint(where, how, now->shift ? 1 : 0);
}
