#pragma once

typedef unsigned int sd_u32;

enum { SD_FRAMES = 128, SD_HALF = 64, SD_VOICES = 6, SD_JOBS = 6 };
enum { SD_BEGINS = 1, SD_ENDS = 2, SD_FRESH = 4 };
enum { SD_FLAVOUR, SD_BLOOP, SD_SWEET, SD_POP, SD_DETUNE, SD_VIBRATO, SD_SUB, SD_FIZZ };

// 2^(k/128) in Q13: a fraction of an octave as a ratio of pitch
static const int SD_RATIO[129] = {
    8192, 8236, 8281, 8326, 8371, 8417, 8463, 8508, 8555, 8601, 8648, 8695, 8742, 8789, 8837, 8885,
    8933, 8982, 9031, 9080, 9129, 9179, 9228, 9279, 9329, 9380, 9431, 9482, 9533, 9585, 9637, 9689,
    9742, 9795, 9848, 9902, 9955, 10009, 10064, 10118, 10173, 10229, 10284, 10340, 10396, 10453, 10509, 10566,
    10624, 10681, 10739, 10798, 10856, 10915, 10975, 11034, 11094, 11154, 11215, 11276, 11337, 11399, 11460, 11523,
    11585, 11648, 11711, 11775, 11839, 11903, 11968, 12033, 12098, 12164, 12230, 12296, 12363, 12430, 12498, 12566,
    12634, 12702, 12771, 12841, 12910, 12981, 13051, 13122, 13193, 13265, 13337, 13409, 13482, 13555, 13629, 13703,
    13777, 13852, 13927, 14003, 14079, 14155, 14232, 14310, 14387, 14465, 14544, 14623, 14702, 14782, 14862, 14943,
    15024, 15106, 15188, 15270, 15353, 15437, 15520, 15605, 15689, 15775, 15860, 15946, 16033, 16120, 16208, 16296,
    16384};

// the lowpass's damping, 1/Q in Q14, for sweet 0..100 (Q from 2 to 6)
static const int SD_DAMP[101] = {
    8192, 8031, 7877, 7728, 7585, 7447, 7314, 7186, 7062, 6942, 6827, 6715, 6606, 6502, 6400, 6302,
    6206, 6113, 6024, 5936, 5851, 5769, 5689, 5611, 5535, 5461, 5389, 5319, 5251, 5185, 5120, 5057,
    4995, 4935, 4876, 4819, 4763, 4708, 4655, 4602, 4551, 4501, 4452, 4404, 4357, 4312, 4267, 4223,
    4180, 4137, 4096, 4055, 4016, 3977, 3938, 3901, 3864, 3828, 3793, 3758, 3724, 3690, 3657, 3625,
    3593, 3562, 3531, 3501, 3471, 3442, 3413, 3385, 3357, 3330, 3303, 3277, 3251, 3225, 3200, 3175,
    3151, 3127, 3103, 3080, 3057, 3034, 3012, 2990, 2968, 2947, 2926, 2905, 2885, 2864, 2844, 2825,
    2805, 2786, 2768, 2749, 2731};

// for pop 0..100: a block's step toward the filter's and the level's settled values (Q16), the attack in blocks and
// the level's rise per block of it (Q15)
static const int SD_KF[101] = {
    1952, 1725, 1546, 1400, 1280, 1178, 1092, 1017, 952, 894, 844, 798, 758, 721, 688, 657,
    629, 604, 580, 558, 538, 519, 502, 485, 470, 456, 442, 429, 417, 406, 395, 385,
    375, 366, 357, 349, 341, 333, 326, 319, 312, 306, 300, 294, 288, 282, 277, 272,
    267, 262, 258, 254, 249, 245, 241, 237, 234, 230, 226, 223, 220, 217, 213, 210,
    208, 205, 202, 199, 197, 194, 191, 189, 187, 184, 182, 180, 178, 176, 174, 172,
    170, 168, 166, 164, 162, 160, 159, 157, 155, 154, 152, 151, 149, 148, 146, 145,
    143, 142, 141, 139, 138};
static const int SD_KA[101] = {
    2335, 2065, 1851, 1677, 1532, 1411, 1308, 1218, 1140, 1072, 1011, 957, 908, 864, 824, 788,
    754, 724, 696, 669, 645, 623, 602, 582, 564, 546, 530, 515, 500, 487, 474, 462,
    450, 439, 428, 418, 409, 400, 391, 382, 374, 367, 359, 352, 345, 339, 332, 326,
    321, 315, 309, 304, 299, 294, 289, 285, 280, 276, 272, 268, 264, 260, 256, 252,
    249, 246, 242, 239, 236, 233, 230, 227, 224, 221, 218, 216, 213, 211, 208, 206,
    203, 201, 199, 197, 195, 193, 190, 188, 186, 185, 183, 181, 179, 177, 175, 174,
    172, 170, 169, 167, 166};
static const int SD_ATK[101] = {
    2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 5, 5, 5, 6,
    6, 7, 8, 8, 9, 10, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
    20, 21, 22, 23, 24, 26, 27, 28, 30, 31, 32, 34, 35, 37, 39, 40,
    42, 43, 45, 47, 49, 50, 52, 54, 56, 58, 60, 62, 64, 66, 68, 70,
    73, 75, 77, 79, 82, 84, 86, 89, 91, 94, 96, 99, 102, 104, 107, 110,
    112, 115, 118, 121, 124, 127, 129, 132, 135, 139, 142, 145, 148, 151, 154, 158,
    161, 164, 168, 171, 174};
static const int SD_AINC[101] = {
    16384, 16384, 16384, 16384, 16384, 16384, 10923, 10923, 10923, 10923, 8192, 8192, 6554, 6554, 6554, 5461,
    5461, 4681, 4096, 4096, 3641, 3277, 3277, 2979, 2731, 2521, 2341, 2185, 2048, 1928, 1820, 1725,
    1638, 1560, 1489, 1425, 1365, 1260, 1214, 1170, 1092, 1057, 1024, 964, 936, 886, 840, 819,
    780, 762, 728, 697, 669, 655, 630, 607, 585, 565, 546, 529, 512, 496, 482, 468,
    449, 437, 426, 415, 400, 390, 381, 368, 360, 349, 341, 331, 321, 315, 306, 298,
    293, 285, 278, 271, 264, 258, 254, 248, 243, 236, 231, 226, 221, 217, 213, 207,
    204, 200, 195, 192, 188};

// for bloop 0..100: how much of the note's opening pitch drop is left after each block (Q16), falling to a cent in 60 ms
static const int SD_BLOOPK[101] = {
    0, 61713, 60687, 60095, 59678, 59357, 59096, 58876, 58686, 58519, 58370, 58236, 58113, 58001, 57897, 57800,
    57710, 57626, 57546, 57471, 57400, 57332, 57267, 57206, 57147, 57091, 57036, 56984, 56934, 56886, 56839, 56794,
    56751, 56709, 56668, 56628, 56589, 56552, 56515, 56480, 56445, 56412, 56379, 56347, 56315, 56285, 56255, 56226,
    56197, 56169, 56141, 56115, 56088, 56062, 56037, 56012, 55988, 55964, 55940, 55917, 55894, 55872, 55850, 55828,
    55807, 55786, 55766, 55745, 55725, 55706, 55686, 55667, 55648, 55630, 55612, 55594, 55576, 55558, 55541, 55524,
    55507, 55490, 55474, 55457, 55441, 55425, 55410, 55394, 55379, 55364, 55349, 55334, 55320, 55305, 55291, 55277,
    55263, 55249, 55235, 55221, 55208};

// the soft rolloff of the square and the saw (their harmonics fall away above about the 16th): a one-pole lowpass's
// coefficient (Q15) at 44.1 kHz for the note's step >> 17
static const short SD_SOFT[257] = {
    0, 200, 400, 598, 794, 990, 1184, 1378, 1570, 1760, 1950, 2139, 2326, 2512, 2697, 2881,
    3064, 3246, 3426, 3606, 3784, 3962, 4138, 4313, 4487, 4660, 4832, 5003, 5173, 5341, 5509, 5676,
    5842, 6006, 6170, 6333, 6495, 6655, 6815, 6974, 7132, 7288, 7444, 7599, 7753, 7906, 8058, 8209,
    8360, 8509, 8657, 8805, 8951, 9097, 9242, 9386, 9529, 9671, 9812, 9953, 10092, 10231, 10369, 10506,
    10642, 10777, 10912, 11046, 11178, 11311, 11442, 11572, 11702, 11831, 11959, 12086, 12213, 12338, 12463, 12588,
    12711, 12834, 12956, 13077, 13197, 13317, 13436, 13554, 13672, 13789, 13905, 14020, 14135, 14249, 14362, 14475,
    14587, 14698, 14808, 14918, 15027, 15136, 15244, 15351, 15457, 15563, 15669, 15773, 15877, 15980, 16083, 16185,
    16287, 16387, 16488, 16587, 16686, 16785, 16882, 16980, 17076, 17172, 17268, 17362, 17457, 17550, 17643, 17736,
    17828, 17919, 18010, 18100, 18190, 18279, 18368, 18456, 18543, 18630, 18717, 18803, 18888, 18973, 19058, 19142,
    19225, 19308, 19390, 19472, 19553, 19634, 19714, 19794, 19874, 19952, 20031, 20109, 20186, 20263, 20340, 20416,
    20491, 20566, 20641, 20715, 20789, 20862, 20935, 21007, 21079, 21151, 21222, 21293, 21363, 21433, 21502, 21571,
    21639, 21707, 21775, 21842, 21909, 21976, 22042, 22107, 22172, 22237, 22302, 22366, 22429, 22492, 22555, 22618,
    22680, 22742, 22803, 22864, 22924, 22985, 23045, 23104, 23163, 23222, 23280, 23338, 23396, 23453, 23510, 23567,
    23623, 23679, 23735, 23790, 23845, 23900, 23954, 24008, 24061, 24115, 24167, 24220, 24272, 24324, 24376, 24427,
    24478, 24529, 24579, 24630, 24679, 24729, 24778, 24827, 24875, 24924, 24972, 25019, 25067, 25114, 25161, 25207,
    25254, 25299, 25345, 25391, 25436, 25481, 25525, 25569, 25613, 25657, 25701, 25744, 25787, 25830, 25872, 25914,
    25956};

// vibrato's turn per block (5.6 Hz), and when it starts and is full (in blocks); the bell's brightness kept per block;
// the fizz kept per block; the fizz's highpass at 6 kHz; the bell's modulation at the strike and settled (2^32 a turn);
// 2^32 / 176400, for the lowpass's coefficient
enum { SD_VIBINC = 34905131, SD_VIB0 = 172, SD_VIB1 = 551, SD_BELLK = 32609, SD_FIZZK = 28246, SD_HP6K = 18830, SD_FCQ = 24348 };
static const sd_u32 SD_IMAX = 585913093u, SD_IMIN = 78121746u;

struct SdVoice {
    sd_u32 sq[4], saw[2], car, mod, sub, vib, seed, sounding, age;
    int w[3], cut, amp, bell, bloop, fizz, noise_lp;
    int soft[4], svf[4], last[2];
};

struct SdJob {
    sd_u32 t, d, r;
    int gl, gr;
    sd_u32* keep;
};

static SdVoice sd_voices[SD_VOICES];
static volatile sd_u32 sd_heard, sd_held, sd_struck, sd_period;

static inline int sd_clamp15(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static inline int sd_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline int sd_sine(sd_u32 phase) {
    int x = (int)phase >> 16;
    int a = x < 0 ? -x : x;
    int y = (x * (32768 - a)) >> 13;
    y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
    int ya = y < 0 ? -y : y;
    return y + ((7373 * (((y * ya) >> 15) - y)) >> 15);
}

static inline sd_u32 sd_rand(sd_u32* seed) { return *seed = *seed * 1664525u + 1013904223u; }

// __builtin_clz is a libgcc call on Blackfin, so normalize by hand
static inline __attribute__((always_inline)) sd_u32 sd_recip30(sd_u32 x) {
    int i = 0;
    if (x <= (1u << 14)) { x <<= 16; i += 16; }
    if (x <= (1u << 22)) { x <<= 8; i += 8; }
    if (x <= (1u << 26)) { x <<= 4; i += 4; }
    if (x <= (1u << 28)) { x <<= 2; i += 2; }
    if (x <= (1u << 29)) { x <<= 1; i += 1; }
    sd_u32 q = 0, r = 1u << 30;
    for (; i >= 0; --i, x >>= 1) {
        sd_u32 take = r >= x;
        r -= x & (0u - take);
        q |= take << i;
    }
    return q;
}

// A saw with its step smoothed (a polynomial step at each wrap), as hypersaw's.
static inline __attribute__((always_inline)) int sd_saw(sd_u32 t, sd_u32 d, sd_u32 r) {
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

static inline void sd_job(SdJob* j, sd_u32* keep, sd_u32 d, int gain, int pan) {
    sd_u32 d8 = d >> 8;
    j->t = *keep;
    j->d = d;
    j->r = sd_recip30(d8 ? d8 : 1u);
    j->gl = ((gain >> 4) * (32768 - pan)) >> 15;
    j->gr = ((gain >> 4) * (32768 + pan)) >> 15;
    j->keep = keep;
}

static inline void sd_saw_c(int* out, SdJob* a) {
    sd_u32 ta = a->t, da = a->d, ra = a->r;
    short al = (short)a->gl, ar = (short)a->gr;
    for (int k = 0; k < SD_HALF; ++k, out += 2) {
        ta += da;
        int sa = sd_saw(ta, da, ra);
        out[0] += (short)sa * al;
        out[1] += (short)sa * ar;
    }
    *a->keep = ta;
}

#if defined(__bfin__)
extern "C" void sd_saw_run(int* out, SdJob* job) asm("sd_saw_run");
#else
#define sd_saw_run sd_saw_c
#endif

// The step at `cents` (-1200 to 2400) above the note's: a step times 2^(cents/1200), without a 64-bit multiply.
static inline sd_u32 sd_bend(sd_u32 step, int cents) {
    int q = ((cents + 1200) * 27962) >> 10;
    int oct = q >> 15, at = (q >> 8) & 127, frac = q & 255;
    sd_u32 r = (sd_u32)(SD_RATIO[at] + (((SD_RATIO[at + 1] - SD_RATIO[at]) * frac) >> 8));
    sd_u32 hi = (step >> 16) * r, lo = ((step & 0xffffu) * r) >> 13;
    sd_u32 s = (hi << 3) + lo;
    if (oct < 1) return s >> 1;
    return s >= (0x40000000u >> (oct - 1)) ? 0x3fffffffu : s << (oct - 1);
}

// The lowpass: a state-variable filter run twice a sample, as hypersaw's, its damping (state[2]) set by sweet.
static inline void sd_svf_c(int* io, int f, int* state) {
    int low = state[0], band = state[1], damp = state[2];
    for (int k = 0; k < SD_HALF; ++k, io += 2) {
        int x = sd_clamp15(*io >> 1);
        for (int twice = 0; twice < 2; ++twice) {
            low += (f * band) >> 14;
            int hi = x - low - ((damp * band) >> 14);
            band = sd_clamp15(band + ((f * hi) >> 14));
        }
        *io = low * 2;
    }
    state[0] = low;
    state[1] = band;
}

#if defined(__bfin__)
extern "C" void sd_svf_run(int* io, int f, int* state) asm("sd_svf_run");
#else
#define sd_svf_run sd_svf_c
#endif

// Where flavour puts the square, the saw and the bell (Q15): the square fades into the saw by 50, the saw into the
// bell by 100.
static inline void sd_weights(int flavour, int* w) {
    int f = flavour * 655;
    int d = flavour < 50 ? (50 - flavour) * 655 : (flavour - 50) * 655;
    w[0] = 32768 - f > 0 ? 32768 - f : 0;
    w[1] = 32768 - d > 0 ? 32768 - d : 0;
    w[2] = f - 32768 > 0 ? f - 32768 : 0;
}

static inline int sd_base_cut(int sweet) { return 300 + ((sweet * sweet * 58982) >> 16); }

static void sd_render(sd_u32 voice, const int* value, sd_u32 step, sd_u32 events, int* out) {
    if (voice >= (sd_u32)SD_VOICES) voice = 0;
    SdVoice* v = &sd_voices[voice];
    int flavour = sd_pick(value[SD_FLAVOUR], 0, 100), bloop = sd_pick(value[SD_BLOOP], 0, 100);
    int sweet = sd_pick(value[SD_SWEET], 0, 100), pop = sd_pick(value[SD_POP], 0, 100);
    int detune = sd_pick(value[SD_DETUNE], 0, 100), vibrato = sd_pick(value[SD_VIBRATO], 0, 100);
    int sub = sd_pick(value[SD_SUB], 0, 100), fizz = sd_pick(value[SD_FIZZ], 0, 100);
    int target[3];
    sd_weights(flavour, target);
    int base = sd_base_cut(sweet);

    if (events & (sd_u32)SD_FRESH) {
        v->sounding = 0;
        sd_held = sd_held & ~(1u << voice);
    }
    if (events & (sd_u32)SD_BEGINS) {
        v->sounding = 1;
        v->age = 0;
        sd_held = sd_held | (1u << voice);
        sd_struck = sd_struck + 1u;
        v->seed += 0x9e3779b9u * (voice + 1u) + step;
        for (int j = 0; j < 2; ++j) {
            v->sq[2 * j] = sd_rand(&v->seed);
            v->sq[2 * j + 1] = v->sq[2 * j] + 0x80000000u;
            v->saw[j] = sd_rand(&v->seed);
        }
        v->car = v->mod = v->sub = v->vib = 0;
        for (int j = 0; j < 3; ++j) v->w[j] = target[j];
        int top = (base * (2560 - pop * 10)) >> 10;
        v->cut = top < 16000 ? top : 16000;
        v->amp = 0;
        v->bell = 32768;
        v->bloop = bloop * 12 * 256;
        v->fizz = fizz * 115;
        v->noise_lp = 0;
        for (int j = 0; j < 4; ++j) v->soft[j] = v->svf[j] = 0;
        v->last[0] = v->last[1] = 0;
    }
    if (events & (sd_u32)SD_ENDS) sd_held = sd_held & ~(1u << voice);
    if (!v->sounding) {
        for (int k = 0; k < 2 * SD_FRAMES; ++k) out[k] = 0;
        return;
    }
    sd_heard = sd_heard + 1u;

    for (int j = 0; j < 3; ++j) {
        int d = target[j] - v->w[j];
        v->w[j] = d > -64 && d < 64 ? target[j] : v->w[j] + (d < 0 ? d >> 2 : d >> 4);
    }

    int full = (vibrato * 29491) >> 16, depth = 0;
    if (v->age >= (sd_u32)SD_VIB1) depth = full;
    else if (v->age > (sd_u32)SD_VIB0) depth = (full * (int)(v->age - SD_VIB0) * 173) >> 16;
    int cents = (v->bloop >> 8) + ((sd_sine(v->vib) * depth) >> 15);
    v->vib += (sd_u32)SD_VIBINC;
    v->bloop = (int)(((sd_u32)v->bloop >> 8) * (sd_u32)SD_BLOOPK[bloop] >> 8);
    sd_u32 pitched = sd_bend(step, cents);

    int det = (detune * 17039) >> 16, pan = detune * 164;
    sd_u32 spread = (pitched >> 11) * (sd_u32)det;
    sd_u32 d[2] = {pitched - spread, pitched + spread};

    SdJob jobs[SD_JOBS];
    int n = 0;
    if (v->w[0] > 256)
        for (int s = 0; s < 2; ++s) {
            int g = v->w[0] >> 1, p = s ? pan : -pan;
            sd_job(&jobs[n++], &v->sq[2 * s], d[s] << 1, g, p);
            sd_job(&jobs[n++], &v->sq[2 * s + 1], d[s] << 1, -g, p);
        }
    else
        for (int s = 0; s < 2; ++s) {
            v->sq[2 * s] += d[s] << 7;
            v->sq[2 * s + 1] = v->sq[2 * s] + 0x80000000u;
        }
    if (v->w[1] > 256)
        for (int s = 0; s < 2; ++s) sd_job(&jobs[n++], &v->saw[s], d[s] << 1, v->w[1] >> 1, s ? pan : -pan);
    else
        for (int s = 0; s < 2; ++s) v->saw[s] += d[s] << 7;

    for (int k = 0; k < 2 * SD_HALF; ++k) out[k] = 0;
    for (int j = 0; j < n; ++j) sd_saw_run(out, &jobs[j]);

    int a = SD_SOFT[(pitched >> 17) < 256u ? pitched >> 17 : 256u];
    int s0 = v->soft[0], s1 = v->soft[1], s2 = v->soft[2], s3 = v->soft[3];
    int bell_g = (v->w[2] * 22938) >> 15;
    sd_u32 car = v->car, mod = v->mod, car_d = pitched << 1, mod_d = pitched * 7u;
    int index = (int)((SD_IMIN + (((SD_IMAX - SD_IMIN) >> 15) * (sd_u32)v->bell)) >> 15);
    for (int k = 0; k < SD_HALF; ++k) {
        int l = out[2 * k] >> 13, r = out[2 * k + 1] >> 13;
        s0 += ((l - s0) * a) >> 15;
        s1 += ((s0 - s1) * a) >> 15;
        s2 += ((r - s2) * a) >> 15;
        s3 += ((s2 - s3) * a) >> 15;
        l = s1;
        r = s3;
        if (bell_g > 180) {
            int m = sd_sine(mod);
            int b = (sd_sine(car + (sd_u32)(m * index)) >> 2) * bell_g >> 15;
            l += b;
            r += b;
        }
        car += car_d;
        mod += mod_d;
        out[2 * k] = l;
        out[2 * k + 1] = r;
    }
    v->soft[0] = s0; v->soft[1] = s1; v->soft[2] = s2; v->soft[3] = s3;
    v->car = car;
    v->mod = mod;
    v->bell = (v->bell * SD_BELLK) >> 15;

    int settled = (base * (358 + pop * 6)) >> 10;
    if (v->age >= (sd_u32)SD_ATK[pop]) v->cut += ((settled - v->cut) * SD_KF[pop]) >> 16;
    int cut = v->cut < 14000 ? (v->cut > 30 ? v->cut : 30) : 14000;
    int f = sd_sine((sd_u32)cut * (sd_u32)SD_FCQ);
    int left[3] = {v->svf[0], v->svf[1], SD_DAMP[sweet]}, right[3] = {v->svf[2], v->svf[3], SD_DAMP[sweet]};
    sd_svf_run(out, f, left);
    sd_svf_run(out + 1, f, right);
    v->svf[0] = left[0]; v->svf[1] = left[1]; v->svf[2] = right[0]; v->svf[3] = right[1];

    int amp0 = v->amp, amp1;
    if (v->age < (sd_u32)SD_ATK[pop]) amp1 = amp0 + SD_AINC[pop] < 32768 ? amp0 + SD_AINC[pop] : 32768;
    else amp1 = amp0 + (((pop * 246 - amp0) * SD_KA[pop]) >> 16);
    v->amp = amp1;

    int sub_g = sub * 197;
    sd_u32 below = v->sub, below_d = pitched;
    int fz = v->fizz, lp = v->noise_lp;
    sd_u32 seed = v->seed;
    int last_l = v->last[0], last_r = v->last[1];
    for (int k = 0; k < SD_HALF; ++k) {
        int g = amp0 + (((amp1 - amp0) * k) >> 6);
        int l = out[2 * k], r = out[2 * k + 1];
        if (sub_g) {
            int s = (sd_sine(below) >> 2) * sub_g >> 15;
            l += s;
            r += s;
        }
        below += below_d;
        l = (l * (g >> 1)) >> 14;
        r = (r * (g >> 1)) >> 14;
        if (fz > 4) {
            int x = (int)sd_rand(&seed) >> 16;
            lp += ((x - lp) * SD_HP6K) >> 15;
            int h = ((x - lp) >> 2) * fz >> 15;
            l += h;
            r += h;
        }
        out[2 * k] = (int)((sd_u32)sd_clamp15((l * 5) >> 2) << 16);
        out[2 * k + 1] = (int)((sd_u32)sd_clamp15((r * 5) >> 2) << 16);
    }
    v->sub = below;
    v->fizz = fz > 4 ? (fz * SD_FIZZK) >> 15 : 0;
    v->noise_lp = lp;
    v->seed = seed;

    for (int k = SD_HALF - 1; k >= 0; --k) {
        int l = out[2 * k], r = out[2 * k + 1];
        int pl = k ? out[2 * k - 2] : last_l, pr = k ? out[2 * k - 1] : last_r;
        out[4 * k + 2] = l;
        out[4 * k + 3] = r;
        out[4 * k] = (pl >> 1) + (l >> 1);
        out[4 * k + 1] = (pr >> 1) + (r >> 1);
        if (k == SD_HALF - 1) {
            v->last[0] = l;
            v->last[1] = r;
        }
    }
    v->age = v->age < 100000u ? v->age + 1u : v->age;
}
