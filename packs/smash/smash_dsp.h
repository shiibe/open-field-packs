#pragma once

typedef unsigned int sm_u32;

enum { SM_FRAMES = 64, SM_PLACES = 96, SM_BANDS = 3 };
enum { SM_DOWN, SM_UP, SM_ATTACK, SM_RELEASE, SM_LOW, SM_MID, SM_HIGH, SM_MIX, SM_VALUES };

static const int SM_START[SM_VALUES] = {70, 70, 20, 30, 50, 50, 50, 80};

// Levels and gains are in 256ths of a doubling (about 6 dB). Above -14 dB a band is pushed down, below -30 dB it is
// lifted (at most 18 dB), each by its knob's share, but not below -60 dB, so hiss and silence stay where they are; the
// three band knobs add up to 12 dB either way.
enum { SM_OVER = -595, SM_UNDER = -1276, SM_GATE = -2551, SM_LIFT_MOST = 765, SM_TRIM = 510, SM_FLOOR = -23 * 256 };
// The crossovers, at 120 Hz and 2.5 kHz: each a state-variable filter at Q 0.5, its lowpass one side and its inverted
// highpass the other (a second-order Linkwitz-Riley pair, which adds back flat). Coefficients 2 sin(pi f / rate), Q15;
// the upper one runs twice a sample (at 88.2 kHz), which keeps its highpass true up to the top of the range.
// Each step is one multiply: the signal shifted down first by as much as the coefficient leaves room for (signals up
// to 2^24, products under 2^31). A band's level falls back by 1/2048 a sample (about 46 ms) once it is past its peak.
enum { SM_F_LOW = 560, SM_F_HIGH = 5829, SM_FALL = 11 };

// A block's step of a gain toward its target (Q15): attack from 1 to 100 ms, release from 10 to 500 ms.
static const short SM_ATT[101] = {25091, 16965, 12633, 10033, 8312, 7092, 6183, 5480, 4920, 4464, 4085, 3765, 3492, 3255, 3049, 2867, 2706, 2561, 2432, 2315, 2208, 2111, 2022, 1941, 1865, 1796, 1731, 1671, 1615, 1562, 1513, 1467, 1423, 1382, 1344, 1307, 1273, 1240, 1208, 1179, 1151, 1124, 1098, 1073, 1050, 1028, 1006, 985, 966, 947, 928, 911, 894, 877, 862, 846, 832, 818, 804, 791, 778, 766, 754, 742, 731, 720, 709, 699, 689, 679, 670, 660, 651, 643, 634, 626, 618, 610, 602, 595, 588, 581, 574, 567, 560, 554, 547, 541, 535, 529, 524, 518, 512, 507, 502, 497, 491, 486, 482, 477, 472};
static const short SM_REL[101] = {4426, 3041, 2316, 1870, 1568, 1350, 1185, 1056, 952, 867, 796, 736, 684, 639, 599, 565, 534, 506, 481, 458, 437, 419, 401, 385, 371, 357, 344, 332, 321, 311, 301, 292, 284, 276, 268, 261, 254, 248, 241, 236, 230, 225, 220, 215, 210, 206, 201, 197, 193, 190, 186, 182, 179, 176, 173, 170, 167, 164, 161, 159, 156, 154, 151, 149, 147, 144, 142, 140, 138, 136, 134, 133, 131, 129, 127, 126, 124, 123, 121, 120, 118, 117, 115, 114, 113, 111, 110, 109, 108, 106, 105, 104, 103, 102, 101, 100, 99, 98, 97, 96, 95};
// 2^(i/16) in Q14; log2(1 + i/16) in 256ths.
static const short SM_EXP[16] = {16384, 17109, 17867, 18658, 19484, 20347, 21247, 22188, 23170, 24196, 25268, 26386, 27554, 28774, 30048, 31379};
static const short SM_LOG[16] = {0, 22, 44, 63, 82, 100, 118, 134, 150, 165, 179, 193, 207, 220, 232, 244};

struct SmState {
    int lp1[2], bp1[2], lp2[2], bp2[2];
    int env[SM_BANDS], gain[SM_BANDS], lin[SM_BANDS];
    sm_u32 started;
};

static volatile int sm_extra[SM_PLACES][4];
// What the page reads for each place: each band's gain (256ths of a doubling), and when the place was last processed.
static volatile int sm_shown_gain[SM_PLACES][SM_BANDS];
static volatile sm_u32 sm_heard[SM_PLACES];

static inline int sm_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
static inline int sm_mag(int v) { return v < 0 ? -v : v; }
static inline int sm_f_low(int v) { return ((v >> 5) * SM_F_LOW) >> 10; }
static inline int sm_f_high(int v) { return ((v >> 7) * SM_F_HIGH) >> 8; }
// v times a Q12 gain (up to 16), keeping v's low bits (v up to 2^25).
static inline int sm_gain(int v, int g) { return (v >> 12) * g + (((v & 0xfff) * g) >> 12); }

// log2 of a positive Q23 level, in 256ths (0 is full scale).
static inline int sm_log(int v) {
    if (v < 1) return SM_FLOOR;
    int top = 30;
    while (top > 0 && !(v >> top)) --top;
    int frac = top >= 4 ? (v >> (top - 4)) & 15 : (v << (4 - top)) & 15;
    return (top - 23) * 256 + SM_LOG[frac];
}

// 2^(x/256) in Q12, x kept between -8 and +3.9 doublings.
static inline int sm_exp(int x) {
    x = sm_pick(x, -8 * 256, 4 * 256 - 1);
    int whole = x >> 8, g = SM_EXP[(x >> 4) & 15];
    return whole >= 2 ? g << (whole - 2) : g >> (2 - whole);
}

static inline int sm_extra_of(sm_u32 place, int k) {
    int raw = place < (sm_u32)SM_PLACES ? sm_extra[place][k] : 0;
    return raw ? sm_pick(raw - 1, 0, 100) : SM_START[SM_LOW + k];
}

// Where a band's gain is heading, from its level: pushed down above SM_OVER, lifted below SM_UNDER, then its own trim.
static inline int sm_target(int level, int down, int up, int trim) {
    int g = 0, over = level - SM_OVER, under = SM_UNDER - level;
    if (over > 0) g -= (over * down * 9) >> 10;
    // the lift fades out over the 6 dB above the gate, so a fading tail never drops off a step
    if (under > 0 && level > SM_GATE) g += sm_pick((under * up * 11) >> 10, 0, sm_pick((level - SM_GATE) * 3, 0, SM_LIFT_MOST));
    return g + (((trim - 50) * SM_TRIM * 41) >> 11);
}

static void sm_process(sm_u32 place, SmState* s, const int* value, sm_u32 fresh, sm_u32 now, int* left, int* right) {
    if (fresh || !s->started) {
        for (int c = 0; c < 2; ++c) s->lp1[c] = s->bp1[c] = s->lp2[c] = s->bp2[c] = 0;
        for (int b = 0; b < SM_BANDS; ++b) { s->env[b] = 0; s->gain[b] = 0; s->lin[b] = 4096; }
        s->started = 1;
    }
    int down = sm_pick(value[SM_DOWN], 0, 100), up = sm_pick(value[SM_UP], 0, 100);
    int att = SM_ATT[sm_pick(value[SM_ATTACK], 0, 100)], rel = SM_REL[sm_pick(value[SM_RELEASE], 0, 100)];
    int mix = (sm_extra_of(place, 3) * 1311) >> 10;                  // 0 to 128

    // Each band's gain moves toward its target at the attack's pace when it is pushing down harder, the release's when
    // it is letting go; across the block the linear gain slides from where it was to where it lands. Mix blends each
    // band's gain with no gain at all, so the dry side is the bands added back untouched and keeps in phase at any mix.
    int to[SM_BANDS], step[SM_BANDS];
    for (int b = 0; b < SM_BANDS; ++b) {
        int target = sm_target(sm_log(s->env[b]), down, up, sm_extra_of(place, b));
        int k = target < s->gain[b] ? att : rel;
        s->gain[b] += ((target - s->gain[b]) * k) >> 15;
        to[b] = 4096 + (((sm_exp(s->gain[b]) - 4096) * mix) >> 7);
        step[b] = (to[b] - s->lin[b]) >> 6;
    }

    int lpl = s->lp1[0], bpl = s->bp1[0], mpl = s->lp2[0], mbl = s->bp2[0];
    int lpr = s->lp1[1], bpr = s->bp1[1], mpr = s->lp2[1], mbr = s->bp2[1];
    int e0 = s->env[0], e1 = s->env[1], e2 = s->env[2];
    int g0 = s->lin[0], g1 = s->lin[1], g2 = s->lin[2], heard = 0;
    for (int k = 0; k < SM_FRAMES; ++k) {
        heard |= left[k] | right[k];
        int xl = left[k] >> 8, xr = right[k] >> 8;
        int hl = xl - lpl - 2 * bpl, hr = xr - lpr - 2 * bpr;
        bpl += sm_f_low(hl); lpl += sm_f_low(bpl);
        bpr += sm_f_low(hr); lpr += sm_f_low(bpr);
        int ml = -hl - mpl - 2 * mbl, mr = -hr - mpr - 2 * mbr;
        mbl += sm_f_high(ml); mpl += sm_f_high(mbl);
        mbr += sm_f_high(mr); mpr += sm_f_high(mbr);
        ml = -hl - mpl - 2 * mbl; mr = -hr - mpr - 2 * mbr;
        mbl += sm_f_high(ml); mpl += sm_f_high(mbl);
        mbr += sm_f_high(mr); mpr += sm_f_high(mbr);
        // low: lpl; mid: mpl; high: what the mid leaves of the rest, so the three add back flat (and the same on the right).
        ml = hl + mpl;
        mr = hr + mpr;
        int p0 = sm_mag(lpl) | sm_mag(lpr), p1 = sm_mag(mpl) | sm_mag(mpr), p2 = sm_mag(ml) | sm_mag(mr);
        e0 = p0 > e0 ? p0 : e0 - (e0 >> SM_FALL);
        e1 = p1 > e1 ? p1 : e1 - (e1 >> SM_FALL);
        e2 = p2 > e2 ? p2 : e2 - (e2 >> SM_FALL);
        g0 += step[0]; g1 += step[1]; g2 += step[2];
        int wl = sm_gain(lpl, g0) + sm_gain(mpl, g1) - sm_gain(ml, g2);
        int wr = sm_gain(lpr, g0) + sm_gain(mpr, g1) - sm_gain(mr, g2);
        if (mix) { left[k] = sm_pick(wl, -(1 << 23), (1 << 23) - 1) * 256; right[k] = sm_pick(wr, -(1 << 23), (1 << 23) - 1) * 256; }
    }
    s->lp1[0] = lpl; s->bp1[0] = bpl; s->lp2[0] = mpl; s->bp2[0] = mbl;
    s->lp1[1] = lpr; s->bp1[1] = bpr; s->lp2[1] = mpr; s->bp2[1] = mbr;
    s->env[0] = e0; s->env[1] = e1; s->env[2] = e2;
    // after a silent block, what the filters' rounding leaves stuck in them (under -78 dB) is let go, so silence is silent
    if (!heard)
        for (int c = 0; c < 2; ++c) {
            if (sm_mag(s->lp1[c]) < 1024) s->lp1[c] = 0;
            if (sm_mag(s->bp1[c]) < 1024) s->bp1[c] = 0;
            if (sm_mag(s->lp2[c]) < 1024) s->lp2[c] = 0;
            if (sm_mag(s->bp2[c]) < 1024) s->bp2[c] = 0;
        }
    for (int b = 0; b < SM_BANDS; ++b) s->lin[b] = to[b];
    if (place < (sm_u32)SM_PLACES) {
        for (int b = 0; b < SM_BANDS; ++b) sm_shown_gain[place][b] = s->gain[b];
        sm_heard[place] = now;
    }
}
