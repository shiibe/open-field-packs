#pragma once

typedef unsigned int vh_u32;

enum { VH_FRAMES = 64, VH_PLACES = 96, VH_RING = 1024, VH_HP = 739, VH_FLUTTER = 662263, VH_DRIFT = 12661 };
// The shortest delay (Q16 samples), and the most it moves in a block, so a mode change glides instead of zipping.
enum { VH_SHORTEST = 2 << 16, VH_GLIDE = 16 << 16 };
enum { VH_MODE, VH_RATE, VH_DEPTH, VH_MIX, VH_TONE, VH_HISS, VH_TRACK, VH_WIDTH, VH_VALUES };
enum { VH_MODES = 5, VH_RATES = 6, VH_FREE = 50, VH_VHS = 0, VH_TAPE = 1, VH_I = 2 };

// Each mode: the delay at rest and its swing (samples, Q8), how the right side
// follows the left (Q15, -1 to 1), flutter (samples, Q8), the tone row, how wide the wet sound sits (Q15).
struct VhMode { int base, swing, follow, flutter, tone, width; };
static const VhMode VH_MODE_OF[VH_MODES] = {
    {90317, 40652, 19661, 1129, 3, 19661},
    {79027, 36126, 32767, 1355, 1, 8192},
    {39514, 20890, -32768, 0, 0, 32767},
    {50803, 29357, -32768, 0, 0, 32767},
    {37253, 3951, -32768, 0, 0, 32767},
};
// Rate 0 to 49 is a free speed (its LFO step a sample, and the speed in hundredths of a hertz for the page); 50 to
// 100 locks to the tempo in six steps from 4 bars to 1/8 (96ths of a beat).
static const vh_u32 VH_BEATS96[VH_RATES] = {1536, 768, 384, 192, 96, 48};
static const vh_u32 VH_FREE_STEP[VH_FREE] = {1948, 1948, 2922, 2922, 2922, 3896, 3896, 4870, 5843, 5843, 6817, 7791, 8765, 9739, 11687, 12661, 14609, 16557, 19478, 21426, 24348, 28244, 32139, 36035, 40904, 46748, 52591, 59409, 68174, 76939, 87652, 99339, 112974, 127583, 145113, 164592, 186992, 212314, 241531, 273670, 310679, 353531, 401253, 454819, 516175, 586297, 666158, 755758, 858020, 972942};
static const short VH_FREE_CENTI[VH_FREE] = {2, 2, 3, 3, 3, 4, 4, 5, 6, 6, 7, 8, 9, 10, 12, 13, 15, 17, 20, 22, 25, 29, 33, 37, 42, 48, 54, 61, 70, 79, 90, 102, 116, 131, 149, 169, 192, 218, 248, 281, 319, 363, 412, 467, 530, 602, 684, 776, 881, 999};
static inline int vh_synced(int rate) { if (rate < VH_FREE) return -1; int i = ((rate - VH_FREE) * 123) >> 10; return i > VH_RATES - 1 ? VH_RATES - 1 : i; }
static const int VH_START[VH_VALUES] = {0, 20, 70, 50, 50, 0, 50, 100};

// The one-pole lowpass on the wet sound, by tone (0 to 100), for a mode's tone row: Q15.
static const short VH_LP[4][101] = {
    {16696, 17015, 17336, 17659, 17984, 18312, 18640, 18971, 19302, 19634, 19968, 20302, 20636, 20970, 21304, 21638, 21970, 22302, 22633, 22962, 23289, 23613, 23936, 24255, 24572, 24885, 25195, 25500, 25801, 26098, 26390, 26677, 26958, 27234, 27504, 27768, 28025, 28276, 28520, 28757, 28987, 29210, 29425, 29633, 29833, 30026, 30210, 30387, 30557, 30718, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872},
    {8987, 9200, 9418, 9639, 9865, 10094, 10328, 10565, 10807, 11053, 11302, 11556, 11814, 12076, 12341, 12611, 12884, 13162, 13443, 13727, 14016, 14308, 14603, 14902, 15204, 15509, 15818, 16129, 16443, 16760, 17079, 17400, 17724, 18050, 18377, 18706, 19037, 19368, 19701, 20034, 20368, 20703, 21037, 21371, 21704, 22037, 22368, 22698, 23027, 23354, 23678, 24000, 24319, 24635, 24947, 25256, 25561, 25861, 26157, 26448, 26734, 27014, 27289, 27557, 27820, 28076, 28325, 28568, 28804, 29032, 29254, 29467, 29674, 29872, 30063, 30246, 30422, 30589, 30749, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872, 30872},
    {6305, 6464, 6626, 6791, 6960, 7133, 7309, 7489, 7673, 7861, 8052, 8247, 8446, 8649, 8856, 9067, 9282, 9501, 9724, 9950, 10181, 10416, 10656, 10899, 11146, 11397, 11652, 11912, 12175, 12442, 12713, 12988, 13267, 13549, 13835, 14125, 14418, 14715, 15015, 15319, 15625, 15934, 16247, 16562, 16879, 17199, 17522, 17846, 18173, 18501, 18830, 19161, 19493, 19826, 20160, 20494, 20828, 21162, 21496, 21829, 22162, 22493, 22822, 23150, 23476, 23799, 24120, 24438, 24753, 25064, 25371, 25674, 25973, 26267, 26556, 26840, 27118, 27390, 27657, 27917, 28171, 28417, 28658, 28891, 29116, 29335, 29546, 29749, 29945, 30133, 30313, 30486, 30650, 30807, 30872, 30872, 30872, 30872, 30872, 30872, 30872},
    {3841, 3942, 4046, 4152, 4261, 4372, 4486, 4603, 4723, 4845, 4970, 5099, 5230, 5364, 5501, 5642, 5786, 5933, 6083, 6237, 6394, 6554, 6718, 6885, 7057, 7231, 7410, 7592, 7778, 7967, 8161, 8358, 8559, 8764, 8974, 9187, 9404, 9625, 9850, 10079, 10313, 10550, 10791, 11037, 11286, 11540, 11797, 12059, 12324, 12593, 12867, 13144, 13425, 13709, 13997, 14289, 14584, 14883, 15185, 15490, 15798, 16109, 16423, 16739, 17058, 17380, 17703, 18029, 18356, 18685, 19015, 19347, 19680, 20013, 20347, 20681, 21015, 21349, 21683, 22015, 22347, 22677, 23006, 23333, 23657, 23979, 24299, 24615, 24927, 25236, 25541, 25842, 26138, 26429, 26715, 26996, 27271, 27540, 27803, 28060, 28310},
};

struct VhState {
    short ring[VH_RING];
    vh_u32 at, lfo, flutter, drift, seed, playing, started, filled;
    int low, low2, wl, wr, from_l, from_r;
};

// The values beyond the knobs, for each place, as the page keeps them: the value plus one, 0 while none is known.
static volatile int vh_extra[VH_PLACES][4];
// What the page reads for each place: each side's delay away from its rest, in 16ths of a sample, left high and
// right low; and the block's loudest sample, top 16 bits.
static volatile vh_u32 vh_seen[VH_PLACES], vh_loud[VH_PLACES];

static inline int vh_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline vh_u32 vh_udiv(vh_u32 n, vh_u32 d) {
    vh_u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((n >> i) & 1u);
        vh_u32 take = r >= d;
        r -= d & (0u - take);
        q |= take << i;
    }
    return q;
}

static inline int vh_scaled(int x, vh_u32 g) {
    vh_u32 sign = 0u - ((vh_u32)x >> 31);
    vh_u32 m = ((vh_u32)x ^ sign) - sign;
    vh_u32 p = (m >> 16) * g + (((m & 0xffffu) * g) >> 16);
    return (int)((p ^ sign) - sign);
}

static inline int vh_add(int a, int b) {
    int s = (int)((vh_u32)a + (vh_u32)b);
    if ((a ^ b) >= 0 && (s ^ a) < 0) s = a < 0 ? (int)0x80000000u : 0x7fffffff;
    return s;
}

// sin of a phase (a whole turn is 2^32), Q15
static inline int vh_sin(vh_u32 phase) {
    int x = (int)phase >> 16, a = x < 0 ? -x : x, y = (x * (32768 - a)) >> 13;
    y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
    int ya = y < 0 ? -y : y;
    return y + ((7373 * (((y * ya) >> 15) - y)) >> 15);
}

static inline int vh_tri(vh_u32 phase) {
    int t = (int)(phase >> 15);
    return t < 65536 ? t - 32768 : 98303 - t;
}

static inline int vh_tap(const short* ring, vh_u32 at, int delay, vh_u32 filled) {
    vh_u32 pos = (at << 16) - (vh_u32)delay;
    vh_u32 i = (pos >> 16) & (VH_RING - 1), f = (pos >> 1) & 0x7fffu, j = (i + 1) & (VH_RING - 1);
    int a = ((at - i) & (VH_RING - 1)) < filled ? ring[i] : 0, b = ((at - j) & (VH_RING - 1)) < filled ? ring[j] : 0;
    return a + (((b - a) * (int)f) >> 15);
}

static inline int vh_extra_of(vh_u32 place, int k) {
    int raw = place < (vh_u32)VH_PLACES ? vh_extra[place][k] : 0;
    return raw ? vh_pick(raw - 1, 0, 100) : VH_START[VH_TONE + k];
}

static void vh_process(vh_u32 place, VhState* s, const int* value, vh_u32 period, vh_u32 playing, vh_u32 fresh, int* left, int* right) {
    // Started anew, the ring is forgotten rather than cleared (a clear here cost a block ~20k cycles):
    // samples older than `filled` read as silence, as a cleared ring would.
    if (fresh || !s->started) {
        s->filled = 0;
        s->at = s->lfo = s->flutter = s->drift = s->playing = 0;
        s->seed = 22222u;
        s->low = s->low2 = s->wl = s->wr = 0;
        s->started = 1;
        s->from_l = s->from_r = -1;
    }
    int mode = vh_pick(value[VH_MODE], 0, VH_MODES - 1), rate = vh_pick(value[VH_RATE], 0, 100), sync = vh_synced(rate);
    int depth = vh_pick(value[VH_DEPTH], 0, 100), mix = vh_pick(value[VH_MIX], 0, 100);
    int tone = vh_extra_of(place, 0), hiss = vh_extra_of(place, 1), track = vh_extra_of(place, 2), width = vh_extra_of(place, 3);
    const VhMode* m = &VH_MODE_OF[mode];

    vh_u32 step = sync < 0 ? VH_FREE_STEP[rate] : VH_FREE_STEP[20];
    if (sync >= 0) {
        vh_u32 frames = ((period >> 8) * VH_BEATS96[sync]) >> 10;
        if (frames > 64u) step = vh_udiv(0xffffffffu, frames);
        if (playing && !s->playing) s->lfo = 0;
    }
    s->playing = playing != 0;
    s->lfo += step * VH_FRAMES;
    s->flutter += (vh_u32)VH_FLUTTER * VH_FRAMES;
    s->drift += (vh_u32)VH_DRIFT * VH_FRAMES;

    int d8 = (depth * 167772) >> 16;
    int swing = (((m->swing * vh_tri(s->lfo)) >> 7) >> 4) * d8 >> 4;
    int follow = ((swing >> 8) * m->follow) >> 7;
    int wander = ((((track * 316) * vh_sin(s->drift)) >> 7) >> 4) * d8 >> 4;
    int flut = ((((m->flutter) * vh_sin(s->flutter)) >> 7) >> 4) * d8 >> 4;
    int to_l = vh_pick(m->base * 256 + swing + wander + flut, VH_SHORTEST, 0x7fffffff);
    int to_r = vh_pick(m->base * 256 + follow + wander + flut, VH_SHORTEST, 0x7fffffff);
    int from_l = s->from_l < 0 ? to_l : s->from_l, from_r = s->from_r < 0 ? to_r : s->from_r;
    to_l = vh_pick(to_l, from_l - VH_GLIDE, from_l + VH_GLIDE);
    to_r = vh_pick(to_r, from_r - VH_GLIDE, from_r + VH_GLIDE);
    int step_l = (to_l - from_l) >> 6, step_r = (to_r - from_r) >> 6;
    s->from_l = to_l;
    s->from_r = to_r;

    vh_u32 dry = (vh_u32)(65536 - ((mode < VH_I ? mix * 655 : mix * 262))), wet = (vh_u32)(mode >= VH_I ? mix * 524 : mix * 655);
    int wq = ((width * 327) * (m->width >> 3)) >> 12;
    int near = (32768 + wq) >> 1, far = (32768 - wq) >> 1;
    int coef = VH_LP[m->tone][tone], noise = (hiss * 751) >> 6;
    vh_u32 seed = s->seed;
    // what the mix takes from the dry sound's low end, which the chorus leaves out, is given back centred
    vh_u32 bass = 65536u - dry;
    vh_u32 at = s->at, loud = 0, filled = s->filled;
    int low = s->low, low2 = s->low2, wl = s->wl, wr = s->wr, dl = from_l, dr = from_r;
    short* ring = s->ring;
    for (int k = 0; k < VH_FRAMES; ++k) {
        int l = left[k], r = right[k];
        vh_u32 a = (vh_u32)(l < 0 ? -(l + 1) : l) | (vh_u32)(r < 0 ? -(r + 1) : r);
        loud = a > loud ? a : loud;
        int x = ((l >> 16) + (r >> 16)) >> 1, sx = x * 256;
        low += ((sx - low) >> 15) * VH_HP;
        int h1 = sx - low;
        low2 += ((h1 - low2) >> 15) * VH_HP;
        int h2 = h1 - low2;
        ring[at] = (short)vh_pick(h2 >> 8, -32767, 32767);
        at = (at + 1) & (VH_RING - 1);
        filled += filled < (vh_u32)VH_RING;
        dl += step_l;
        dr += step_r;
        int tl = vh_tap(ring, at - 1, dl, filled), tr = vh_tap(ring, at - 1, dr, filled);
        seed = seed * 1664525u + 1013904223u;
        int nl = (((int)seed >> 16) * noise) >> 15;
        seed = seed * 1664525u + 1013904223u;
        int nr = (((int)seed >> 16) * noise) >> 15;
        int pl = vh_pick(((tl * near + tr * far) >> 15) + nl, -32767, 32767), pr = vh_pick(((tr * near + tl * far) >> 15) + nr, -32767, 32767);
        wl += ((pl - wl) * coef) >> 15;
        wr += ((pr - wr) * coef) >> 15;
        int low_back = vh_scaled(vh_pick(sx - h2, -0x7fffff, 0x7fffff) * 256, bass), gl = (wl * (int)wet) >> 16, gr = (wr * (int)wet) >> 16;
        left[k] = vh_add(vh_add(vh_scaled(l, dry), low_back), gl * 65536);
        right[k] = vh_add(vh_add(vh_scaled(r, dry), low_back), gr * 65536);
    }
    s->at = at;
    s->filled = filled;
    s->seed = seed;
    s->low = low;
    s->low2 = low2;
    s->wl = wl;
    s->wr = wr;
    if (place < (vh_u32)VH_PLACES) {
        int ol = (to_l - m->base * 256) >> 12, orr = (to_r - m->base * 256) >> 12;
        vh_seen[place] = ((vh_u32)(ol & 0xffff) << 16) | (vh_u32)(orr & 0xffff);
        vh_loud[place] = loud >> 16;
    }
}
