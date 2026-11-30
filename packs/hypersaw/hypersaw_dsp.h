#pragma once

typedef unsigned int hs_u32;

enum { HS_FRAMES = 128, HS_HALF = 64, HS_VOICES = 6, HS_SAWS = 7, HS_STACKED = 3, HS_JOBS = HS_SAWS + HS_STACKED };
enum { HS_BEGINS = 1, HS_ENDS = 2, HS_FRESH = 4 };
enum { HS_DETUNE, HS_MIX, HS_SPREAD, HS_COUNT, HS_SUB, HS_NOISE, HS_CUTOFF, HS_STACK };

static const int HS_OFF16[HS_SAWS] = {-7210, -4121, -1279, 0, 1305, 4074, 7042};
static const int HS_PAN15[HS_SAWS] = {-32768, -18732, -5816, 0, 5931, 18518, 32008};
static const unsigned char HS_ORDER[HS_SAWS] = {3, 4, 2, 5, 1, 6, 0};

static const int HS_CURVE[101] = {
    0, 103, 244, 412, 604, 816, 1047, 1296, 1561, 1842, 2137, 2447, 2770, 3106, 3456, 3817, 4191, 4577, 4974, 5383,
    5802, 6232, 6673, 7124, 7585, 8057, 8538, 9029, 9529, 10039, 10559, 11087, 11624, 12171, 12726, 13290, 13862,
    14443, 15033, 15630, 16236, 16851, 17473, 18103, 18742, 19388, 20042, 20703, 21372, 22049, 22734, 23426, 24125,
    24832, 25546, 26267, 26995, 27731, 28473, 29223, 29980, 30743, 31514, 32291, 33075, 33866, 34664, 35468, 36279,
    37097, 37921, 38752, 39589, 40432, 41283, 42139, 43002, 43871, 44746, 45628, 46516, 47410, 48310, 49217, 50129,
    51048, 51972, 52903, 53839, 54782, 55730, 56685, 57645, 58611, 59583, 60561, 61545, 62534, 63529, 64530, 65536};

// 2 sin(pi f / 88200) in Q14 for f = 40 Hz * 2^(8k/99), held at 0.7 for stability; 100 is no filter
static const int HS_CUT[100] = {
    47, 49, 52, 55, 58, 62, 65, 69, 73, 77, 82, 86, 91, 97, 102, 108, 114, 121, 128, 135, 143, 151, 160, 169, 179,
    189, 200, 212, 224, 237, 251, 265, 280, 296, 314, 332, 351, 371, 392, 415, 439, 464, 491, 519, 549, 581, 614, 649,
    687, 726, 768, 812, 859, 909, 961, 1016, 1075, 1137, 1202, 1271, 1345, 1422, 1504, 1591, 1682, 1779, 1881, 1989,
    2104, 2225, 2353, 2488, 2631, 2783, 2942, 3111, 3290, 3479, 3679, 3889, 4112, 4348, 4597, 4860, 5137, 5431, 5741,
    6067, 6413, 6777, 7161, 7566, 7994, 8444, 8918, 9418, 9944, 10497, 11078, 11469};

enum { HS_DAMP = 19661, HS_GAIN = 6553 };

struct HsVoice {
    hs_u32 phase[HS_SAWS], up[HS_STACKED], sub, seed, sounding;
    int lp_left, lp_right, low_left, band_left, low_right, band_right, last_left, last_right;
};

struct HsJob {
    hs_u32 t, d, r;
    int gl, gr;
    hs_u32* keep;
};

static HsVoice hs_voices[HS_VOICES];
static volatile hs_u32 hs_heard, hs_held;

static inline int hs_clamp15(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

static inline int hs_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline void hs_svf_c(int* io, int f, int* state) {
    int low = state[0], band = state[1];
    for (int k = 0; k < HS_HALF; ++k, io += 2) {
        int x = hs_clamp15(*io >> 1);
        for (int twice = 0; twice < 2; ++twice) {
            low += (f * band) >> 14;
            int hi = x - low - ((HS_DAMP * band) >> 14);
            band = hs_clamp15(band + ((f * hi) >> 14));
        }
        *io = low * 2;
    }
    state[0] = low;
    state[1] = band;
}

#if defined(__bfin__)
extern "C" void hs_svf_run(int* io, int f, int* state) asm("hs_svf_run");
#else
#define hs_svf_run hs_svf_c
#endif

// __builtin_clz is a libgcc call on Blackfin, so normalize by hand
static inline __attribute__((always_inline)) hs_u32 hs_recip30(hs_u32 x) {
    int i = 0;
    if (x <= (1u << 14)) { x <<= 16; i += 16; }
    if (x <= (1u << 22)) { x <<= 8; i += 8; }
    if (x <= (1u << 26)) { x <<= 4; i += 4; }
    if (x <= (1u << 28)) { x <<= 2; i += 2; }
    if (x <= (1u << 29)) { x <<= 1; i += 1; }
    hs_u32 q = 0, r = 1u << 30;
    for (; i >= 0; --i, x >>= 1) {
        hs_u32 take = r >= x;
        r -= x & (0u - take);
        q |= take << i;
    }
    return q;
}

static inline int hs_sine(hs_u32 phase) {
    int x = (int)phase >> 16;
    int a = x < 0 ? -x : x;
    int y = (x * (32768 - a)) >> 13;
    y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
    int ya = y < 0 ? -y : y;
    return y + ((7373 * (((y * ya) >> 15) - y)) >> 15);
}

static inline hs_u32 hs_rand(hs_u32* seed) { return *seed = *seed * 1664525u + 1013904223u; }

static inline __attribute__((always_inline)) int hs_saw(hs_u32 t, hs_u32 d, hs_u32 r) {
    int s = (int)(t ^ 0x80000000u) >> 16;
    if (t < d) {
        int e = 32768 - (int)(((t >> 8) * r) >> 15);
        s += (e * e) >> 15;
    } else if (t + d < d) {
        int x = (int)((((t + d) >> 8) * r) >> 15);
        s -= (x * x) >> 15;
    }
    return s;
}

static inline __attribute__((always_inline)) void hs_job(HsJob* j, hs_u32* keep, hs_u32 d, int gain, int pan) {
    hs_u32 d8 = d >> 8;
    j->t = *keep;
    j->d = d;
    j->r = hs_recip30(d8 ? d8 : 1u);
    j->gl = ((gain >> 4) * (32768 - pan)) >> 15;
    j->gr = ((gain >> 4) * (32768 + pan)) >> 15;
    j->keep = keep;
}

static inline void hs_saw_c(int* out, HsJob* a) {
    hs_u32 ta = a->t, da = a->d, ra = a->r;
    short al = (short)a->gl, ar = (short)a->gr;
    for (int k = 0; k < HS_HALF; ++k, out += 2) {
        ta += da;
        int sa = hs_saw(ta, da, ra);
        out[0] += (short)sa * al;
        out[1] += (short)sa * ar;
    }
    *a->keep = ta;
}

#if defined(__bfin__)
extern "C" void hs_saw_run(int* out, HsJob* job) asm("hs_saw_run");
#else
#define hs_saw_run hs_saw_c
#endif

static void hs_render(hs_u32 voice, const int* value, hs_u32 step, hs_u32 events, int* out) {
    if (voice >= (hs_u32)HS_VOICES) voice = 0;
    HsVoice* v = &hs_voices[voice];

    if (events & (hs_u32)HS_FRESH) {
        v->sounding = 0;
        v->lp_left = v->lp_right = 0;
        v->last_left = v->last_right = 0;
        hs_held = hs_held & ~(1u << voice);
    }
    if (events & (hs_u32)HS_BEGINS) {
        v->sounding = 1;
        hs_held = hs_held | (1u << voice);
        v->seed += 0x9e3779b9u * (voice + 1u) + step;
        for (int j = 0; j < HS_SAWS; ++j) v->phase[j] = hs_rand(&v->seed);
        for (int j = 0; j < HS_STACKED; ++j) v->up[j] = hs_rand(&v->seed);
        v->sub = 0;
        v->low_left = v->band_left = v->low_right = v->band_right = 0;
    }
    if (events & (hs_u32)HS_ENDS) hs_held = hs_held & ~(1u << voice);
    if (!v->sounding) {
        for (int k = 0; k < 2 * HS_FRAMES; ++k) out[k] = 0;
        return;
    }
    hs_heard = hs_heard + 1u;

    int detune = hs_pick(value[HS_DETUNE], 0, 100), mix = hs_pick(value[HS_MIX], 0, 100);
    int spread = hs_pick(value[HS_SPREAD], 0, 100), count = hs_pick(value[HS_COUNT], 1, 7);
    int sub_gain = hs_pick(value[HS_SUB], 0, 100) * 230, noise_gain = hs_pick(value[HS_NOISE], 0, 100) * 164;
    int cutoff = hs_pick(value[HS_CUTOFF], 0, 100), stack = hs_pick(value[HS_STACK], 0, 100) * 328;

    int curve = HS_CURVE[detune];
    int centre = 32697 - mix * 181;
    int side = 1454 + mix * 421 - ((mix * mix * 619) >> 8);
    hs_u32 base = step < 0x10000000u ? step : 0x0fffffffu;
    hs_u32 high = step < 0x3fffffffu ? step : 0x3fffffffu;

    HsJob jobs[HS_JOBS];
    int n = 0;
    for (int rank = 0; rank < count; ++rank) {
        int i = HS_ORDER[rank];
        int det = (HS_OFF16[i] * curve) >> 16;
        hs_u32 d = high + (hs_u32)(((int)(base >> 11) * det) >> 5);
        int g = i == 3 ? centre : side;
        int p = (HS_PAN15[i] * spread * 328) >> 15;
        hs_job(&jobs[n++], &v->phase[i], d << 1, g, p);
        if (stack && rank < HS_STACKED && d < 0x40000000u) hs_job(&jobs[n++], &v->up[rank], d << 2, (g * stack) >> 15, p);
    }

    for (int k = 0; k < 2 * HS_HALF; ++k) out[k] = 0;
    for (int j = 0; j < n; ++j) hs_saw_run(out, &jobs[j]);

    int k_hp = ((int)(base >> 13) * 25736) >> 16;
    if (k_hp > 8192) k_hp = 8192;
    int f = cutoff < 100 ? HS_CUT[cutoff] : 0;

    hs_u32 sub = v->sub, sub_step = step, seed = v->seed;
    int lp_left = v->lp_left, lp_right = v->lp_right;
    int low_left = v->low_left, band_left = v->band_left, low_right = v->low_right, band_right = v->band_right;
    for (int k = 0; k < HS_HALF; ++k) {
        int left = out[2 * k] >> 13, right = out[2 * k + 1] >> 13;
        lp_left += (((((left * 256) - lp_left) >> 8) * k_hp) >> 6);
        lp_right += (((((right * 256) - lp_right) >> 8) * k_hp) >> 6);
        left -= lp_left >> 8;
        right -= lp_right >> 8;

        if (sub_gain) {
            int below = (hs_sine(sub) * sub_gain) >> 15;
            left += below;
            right += below;
        }
        sub += sub_step;
        if (noise_gain) {
            left += ((int)hs_rand(&seed) >> 16) * noise_gain >> 15;
            right += ((int)hs_rand(&seed) >> 16) * noise_gain >> 15;
        }

        out[2 * k] = left;
        out[2 * k + 1] = right;
    }
    if (f) {
        int state[4] = {low_left, band_left, low_right, band_right};
        hs_svf_run(out, f, state);
        hs_svf_run(out + 1, f, state + 2);
        low_left = state[0];
        band_left = state[1];
        low_right = state[2];
        band_right = state[3];
    }
    for (int k = 0; k < 2 * HS_HALF; ++k) out[k] = (int)((hs_u32)hs_clamp15((out[k] * HS_GAIN) >> 13) << 16);

    int last_left = v->last_left, last_right = v->last_right;
    for (int k = HS_HALF - 1; k >= 0; --k) {
        int l = out[2 * k], r = out[2 * k + 1];
        int pl = k ? out[2 * k - 2] : last_left, pr = k ? out[2 * k - 1] : last_right;
        out[4 * k + 2] = l;
        out[4 * k + 3] = r;
        out[4 * k] = (pl >> 1) + (l >> 1);
        out[4 * k + 1] = (pr >> 1) + (r >> 1);
        if (k == HS_HALF - 1) {
            v->last_left = l;
            v->last_right = r;
        }
    }

    v->sub = sub;
    v->seed = seed;
    v->lp_left = lp_left;
    v->lp_right = lp_right;
    v->low_left = low_left;
    v->band_left = band_left;
    v->low_right = low_right;
    v->band_right = band_right;
}
