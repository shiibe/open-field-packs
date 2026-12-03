#pragma once

typedef unsigned int pp_u32;

enum { PP_FRAMES = 64, PP_PLACES = 96, PP_ATTACK = 128, PP_RATES = 8, PP_LIVE = 2 };
enum { PP_DEPTH, PP_RATE, PP_CURVE, PP_SWING };
enum { PP_PLAYING = 1, PP_ODD_BAR = 2 };

// Dips in a bar for each rate: 1 bar, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T.
static const pp_u32 PP_PER_BAR[PP_RATES] = {1, 2, 4, 6, 8, 12, 16, 24};

// How far each depth dips at the bottom, in 32768ths: evenly in dB down to -40 dB at 99, all the way at 100.
static const unsigned short PP_DUCK[101] = {
    0, 1475, 2883, 4228, 5513, 6739, 7911, 9030, 10098, 11118, 12093, 13023, 13912, 14761, 15571, 16345, 17084, 17790,
    18464, 19108, 19723, 20310, 20871, 21406, 21917, 22406, 22872, 23318, 23743, 24149, 24537, 24908, 25261, 25599, 25922,
    26230, 26524, 26805, 27074, 27330, 27575, 27808, 28032, 28245, 28448, 28643, 28828, 29006, 29175, 29337, 29491, 29639,
    29780, 29914, 30042, 30165, 30282, 30394, 30501, 30603, 30700, 30794, 30882, 30967, 31048, 31126, 31200, 31270, 31338,
    31402, 31463, 31522, 31578, 31632, 31683, 31732, 31778, 31823, 31865, 31906, 31945, 31982, 32017, 32051, 32083, 32114,
    32144, 32172, 32199, 32224, 32249, 32272, 32294, 32316, 32336, 32355, 32374, 32392, 32409, 32425, 32768};

// bar: where the bar is (a whole bar is 2^32); carry: the step's remainder, kept so the bar never drifts; the step and
// stretch are kept for the period and swing they were worked out for.
struct PpState {
    pp_u32 bar, carry, since, flags, period, step, rem, swung;
};

// What the page reads, words for each place: the gain (0 to 32768) in the high half and the dip's phase's top 16 bits
// low; and the block's loudest sample, top 16 bits, so the page rests when nothing sounds.
static volatile pp_u32 pp_seen[PP_PLACES], pp_loud[PP_PLACES];
// The bar as the last block left it, for a place that starts while others run; pp_frames is counted by the page's
// frame function, so a clock no place has kept for a few frames is not taken.
static volatile pp_u32 pp_clock_bar, pp_clock_flags, pp_clock_frame, pp_frames;

static inline int pp_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline pp_u32 pp_udiv(pp_u32 n, pp_u32 d) {
    pp_u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((n >> i) & 1u);
        pp_u32 take = r >= d;
        r -= d & (0u - take);
        q |= take << i;
    }
    return q;
}

// 2^43 / d and its remainder, for d of 2^12 and up.
static inline pp_u32 pp_div43(pp_u32 d, pp_u32* rem) {
    pp_u32 q = 0, r = 0;
    for (int i = 43; i >= 0; --i) {
        pp_u32 over = r >> 31;
        r = (r << 1) | (i == 43);
        if (over || r >= d) {
            r -= d;
            if (i < 32) q |= 1u << i;
        }
    }
    *rem = r;
    return q;
}

// x times g / 65536 for g from 0 to 65536, toward 0: never louder than x.
static inline int pp_scaled(int x, pp_u32 g) {
    pp_u32 sign = 0u - ((pp_u32)x >> 31);
    pp_u32 m = ((pp_u32)x ^ sign) - sign;
    pp_u32 p = (m >> 16) * g + (((m & 0xffffu) * g) >> 16);
    return (int)((p ^ sign) - sign);
}

// The whole part of bar * n / 2^32, odd or even: which dip of the bar this is.
static inline pp_u32 pp_dip_of(pp_u32 bar, pp_u32 n) { return (((bar >> 16) * n + (((bar & 0xffffu) * n) >> 16)) >> 16) & 1u; }

// The duck's shape at local phase lp (0 to 65535): (1 - lp)^p in 32768ths, p blended between 1, 2, 4 and 8.
static inline int pp_shape(pp_u32 lp, int seg, int w) {
    int y1 = (int)((65535u - lp) >> 1), y2 = (y1 * y1) >> 15, y4 = (y2 * y2) >> 15, y8 = (y4 * y4) >> 15;
    int lo = seg == 0 ? y1 : seg == 1 ? y2 : y4, hi = seg == 0 ? y2 : seg == 1 ? y4 : y8;
    return lo + (((hi - lo) * w) >> 8);
}

static void pp_process(pp_u32 place, PpState* s, const int* value, pp_u32 period, pp_u32 playing, pp_u32 fresh, int* left, int* right) {
    if (fresh) {
        s->bar = s->carry = s->since = s->flags = s->period = s->step = s->rem = s->swung = 0;
        if (pp_frames - pp_clock_frame <= (pp_u32)PP_LIVE) {
            s->bar = pp_clock_bar;
            s->flags = pp_clock_flags & (pp_u32)PP_ODD_BAR;
        }
        s->flags |= playing ? (pp_u32)PP_PLAYING : 0u;
    }
    if (playing && !(s->flags & (pp_u32)PP_PLAYING)) s->bar = s->carry = s->since = s->flags = 0;
    s->flags = (s->flags & ~(pp_u32)PP_PLAYING) | (playing ? (pp_u32)PP_PLAYING : 0u);
    // a 96th of a beat under 2^10 or over 2^32 / 3 is a tempo far outside the unit's
    if (period < (1u << 10) || period > 0x55555555u) return;
    pp_u32 d = period + (period << 1);
    if (period != s->period) {
        s->step = pp_div43(d, &s->rem);
        s->period = period;
        s->carry = 0;
    }
    int depth = pp_pick(value[PP_DEPTH], 0, 100), rate = pp_pick(value[PP_RATE], 0, PP_RATES - 1);
    int curve = pp_pick(value[PP_CURVE], 0, 100), swing = pp_pick(value[PP_SWING], 0, 100);
    pp_u32 hold = (pp_u32)swing * 216u;
    if ((s->swung >> 16) != (pp_u32)swing + 1u) s->swung = (((pp_u32)swing + 1u) << 16) | (swing ? pp_udiv(1u << 30, 65536u - hold) : 16384u);
    pp_u32 n = PP_PER_BAR[rate], skip = hold << 16, stretch = s->swung & 0xffffu, step = s->step, rem = s->rem;
    int duck = PP_DUCK[depth], third = (int)(((pp_u32)curve * 1966u) >> 16);
    int seg = third > 2 ? 2 : third, w = (int)(((pp_u32)curve * 503317u) >> 16) - seg * 256;
    w = w > 255 ? 255 : w;
    pp_u32 bar = s->bar, carry = s->carry, since = s->since, flags = s->flags, gain = 32768, loud = 0, lp = bar * n;
    for (int k = 0; k < PP_FRAMES; ++k) {
        pp_u32 was = bar, last = lp;
        bar += step;
        carry += rem;
        if (carry >= d || carry < rem) {
            carry -= d;
            ++bar;
        }
        if (bar < was) flags ^= (pp_u32)PP_ODD_BAR;
        lp = bar * n;
        if (lp < last) since = 0;
        pp_u32 odd = swing ? (n == 1u ? (flags >> 1) & 1u : pp_dip_of(bar, n)) : 0u;
        int env = 0;
        if (!odd || lp >= skip) {
            pp_u32 at = odd ? (((lp - skip) >> 16) * stretch) >> 14 : lp >> 16;
            env = pp_shape(at > 65535u ? 65535u : at, seg, w);
            if (since < (pp_u32)PP_ATTACK) env = (env * (int)since) >> 7;
            ++since;
        } else since = 0;
        gain = (pp_u32)(32768 - ((duck * env) >> 15));
        pp_u32 a = (pp_u32)(left[k] < 0 ? -(left[k] + 1) : left[k]) | (pp_u32)(right[k] < 0 ? -(right[k] + 1) : right[k]);
        loud = a > loud ? a : loud;
        left[k] = pp_scaled(left[k], gain << 1);
        right[k] = pp_scaled(right[k], gain << 1);
    }
    s->bar = bar;
    s->carry = carry;
    s->since = since;
    s->flags = flags;
    pp_clock_bar = bar;
    pp_clock_flags = flags;
    pp_clock_frame = pp_frames;
    if (place < (pp_u32)PP_PLACES) {
        pp_seen[place] = (gain << 16) | (lp >> 16);
        pp_loud[place] = loud >> 16;
    }
}
