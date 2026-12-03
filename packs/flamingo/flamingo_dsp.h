#pragma once

typedef unsigned int fl_u32;

enum { FL_FRAMES = 64, FL_PLACES = 96, FL_RING = 1024, FL_DRY = 128, FL_HP = 739, FL_TAPE_DRY = 110 };
enum { FL_MODE, FL_RATE, FL_DEPTH, FL_COLOR, FL_MANUAL, FL_MIX, FL_TONE, FL_WIDTH, FL_VALUES };
enum { FL_JET, FL_TAPE, FL_TUNE, FL_MODES, FL_RATES = 6, FL_FREE = 50, FL_NOTES = 37 };

static const int FL_START[FL_VALUES] = {0, 20, 70, 75, 40, 50, 60, 30};
static const int FL_HIGH[FL_VALUES] = {2, 100, 100, 100, 100, 100, 100, 100};
// Rate 0 to 49 is a free speed (its LFO step a sample, and the speed in hundredths of a hertz for the page); 50 to
// 100 locks to the bar in six steps from 4 bars to 1/8, each twice as fast as the last.
static const fl_u32 FL_FREE_STEP[FL_FREE] = {1948, 1948, 2922, 2922, 2922, 3896, 3896, 4870, 5843, 5843, 6817, 7791, 8765, 9739, 11687, 12661, 14609, 16557, 19478, 21426, 24348, 28244, 32139, 36035, 40904, 46748, 52591, 59409, 68174, 76939, 87652, 99339, 112974, 127583, 145113, 164592, 186992, 212314, 241531, 273670, 310679, 353531, 401253, 454819, 516175, 586297, 666158, 755758, 858020, 972942};
static const short FL_FREE_CENTI[FL_FREE] = {2, 2, 3, 3, 3, 4, 4, 5, 6, 6, 7, 8, 9, 10, 12, 13, 15, 17, 20, 22, 25, 29, 33, 37, 42, 48, 54, 61, 70, 79, 90, 102, 116, 131, 149, 169, 192, 218, 248, 281, 319, 363, 412, 467, 530, 602, 684, 776, 881, 999};
// The wet sound's one-pole lowpass by tone, Q15; each note's period from C2 to C5 in 256ths of a sample.
static const short FL_LP[101] = {6305, 6452, 6601, 6754, 6909, 7068, 7229, 7394, 7562, 7734, 7908, 8086, 8267, 8451, 8639, 8830, 9024, 9222, 9424, 9628, 9836, 10048, 10263, 10482, 10704, 10929, 11158, 11391, 11627, 11866, 12109, 12355, 12604, 12857, 13113, 13372, 13635, 13900, 14169, 14441, 14715, 14993, 15273, 15556, 15841, 16129, 16420, 16712, 17007, 17304, 17603, 17903, 18205, 18509, 18814, 19120, 19427, 19735, 20043, 20352, 20661, 20970, 21279, 21588, 21896, 22203, 22509, 22814, 23117, 23419, 23719, 24016, 24311, 24604, 24893, 25180, 25462, 25742, 26017, 26289, 26556, 26819, 27077, 27330, 27577, 27820, 28057, 28289, 28514, 28734, 28948, 29155, 29356, 29551, 29739, 29921, 30096, 30264, 30426, 30581, 30730};
static const int FL_NOTE[FL_NOTES] = {172607, 162919, 153775, 145145, 136998, 129309, 122052, 115201, 108736, 102633, 96872, 91435, 86303, 81460, 76888, 72572, 68499, 64655, 61026, 57601, 54368, 51316, 48436, 45718, 43152, 40730, 38444, 36286, 34250, 32327, 30513, 28800, 27184, 25658, 24218, 22859, 21576};

struct FlState {
    short ring[2][FL_RING];
    int dry[2][FL_DRY];
    fl_u32 at, dat, lfo, playing, started, bars, carry, period, step, rem;
    int low, low2, wl, wr, from_l, from_r;
};

static volatile int fl_extra[FL_PLACES][4];
// What the page reads for each place: the LFO's phase, and the block's loudest sample, top 16 bits.
static volatile fl_u32 fl_phase[FL_PLACES], fl_loud[FL_PLACES];
// Four bars (a whole four is 2^32) as the last block left them, for a place that starts while others run; fl_frames is
// counted by the page's frame function, so a clock no place has kept for a few frames is not taken.
static volatile fl_u32 fl_clock_bars, fl_clock_frame, fl_frames;
enum { FL_LIVE = 2 };

static inline int fl_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

// 2^41 / d and its remainder: four bars' step a frame when d is three 96ths of a beat (2^41 / (1536 * period / 2^18 * 3)).
static inline fl_u32 fl_div41(fl_u32 d, fl_u32* rem) {
    fl_u32 q = 0, r = 0;
    for (int i = 41; i >= 0; --i) {
        fl_u32 over = r >> 31;
        r = (r << 1) | (i == 41);
        if (over || r >= d) {
            r -= d;
            if (i < 32) q |= 1u << i;
        }
    }
    *rem = r;
    return q;
}

static inline int fl_scaled(int x, fl_u32 g) {
    fl_u32 sign = 0u - ((fl_u32)x >> 31);
    fl_u32 m = ((fl_u32)x ^ sign) - sign;
    fl_u32 p = (m >> 16) * g + (((m & 0xffffu) * g) >> 16);
    return (int)((p ^ sign) - sign);
}

static inline int fl_add(int a, int b) {
    int s = (int)((fl_u32)a + (fl_u32)b);
    if ((a ^ b) >= 0 && (s ^ a) < 0) s = a < 0 ? (int)0x80000000u : 0x7fffffff;
    return s;
}

static inline int fl_tri(fl_u32 phase) {
    int t = (int)(phase >> 15);
    return t < 65536 ? t - 32768 : 98303 - t;
}

static inline int fl_synced(int rate) { if (rate < FL_FREE) return -1; int i = ((rate - FL_FREE) * 123) >> 10; return i > FL_RATES - 1 ? FL_RATES - 1 : i; }

static inline int fl_tap(const short* ring, fl_u32 at, int delay) {
    fl_u32 pos = (at << 16) - (fl_u32)delay;
    fl_u32 i = (pos >> 16) & (FL_RING - 1), f = (pos >> 1) & 0x7fffu;
    int a = ring[i], b = ring[(i + 1) & (FL_RING - 1)];
    return a + (((b - a) * (int)f) >> 15);
}

static inline int fl_extra_of(fl_u32 place, int k) {
    int raw = place < (fl_u32)FL_PLACES ? fl_extra[place][k] : 0;
    return raw ? fl_pick(raw - 1, 0, 100) : FL_START[FL_MANUAL + k];
}

static inline int fl_note(int manual) { return (manual * 369) >> 10; }

// Where the sweep sits for an LFO value (Q15), in 256ths of a sample.
static inline int fl_delay(int mode, int depth, int manual, int tri) {
    int dq = (depth * 10486) >> 10, c, amt;
    if (mode == FL_TUNE) { c = FL_NOTE[fl_note(manual)]; amt = (20 * dq) >> 10; }
    else if (mode == FL_TAPE) { c = 28224; amt = dq; }
    else { c = 6774 + 497 * manual; amt = (942 * dq) >> 10; }
    int lo = c - ((c * amt) >> 10), hi = c + ((c * amt) >> 10);
    lo = lo < 512 ? 512 : lo;
    return lo + (((hi - lo) * ((tri + 32768) >> 5)) >> 11);
}

static void fl_process(fl_u32 place, FlState* s, const int* value, fl_u32 period, fl_u32 playing, fl_u32 fresh, int* left, int* right) {
    if (fresh || !s->started) {
        for (int c = 0; c < 2; ++c) {
            for (int i = 0; i < FL_RING; ++i) s->ring[c][i] = 0;
            for (int i = 0; i < FL_DRY; ++i) s->dry[c][i] = 0;
        }
        s->at = s->dat = s->lfo = s->playing = s->bars = s->carry = s->period = s->step = s->rem = 0;
        s->low = s->low2 = s->wl = s->wr = 0;
        s->started = 1;
        s->from_l = s->from_r = -1;
        if (fl_frames - fl_clock_frame <= (fl_u32)FL_LIVE) s->bars = fl_clock_bars;
        s->playing = playing != 0;
    }
    int mode = fl_pick(value[FL_MODE], 0, FL_MODES - 1), rate = fl_pick(value[FL_RATE], 0, 100), sync = fl_synced(rate);
    int depth = fl_pick(value[FL_DEPTH], 0, 100), color = fl_pick(value[FL_COLOR], 0, 100);
    int manual = fl_extra_of(place, 0), mix = fl_extra_of(place, 1), tone = fl_extra_of(place, 2), width = fl_extra_of(place, 3);

    if (playing && !s->playing) s->bars = s->carry = 0;
    s->playing = playing != 0;
    // a 96th of a beat under 2^10 or over 2^32 / 3 is a tempo far outside the unit's
    if (period >= (1u << 10) && period <= 0x55555555u) {
        fl_u32 d = period + (period << 1);
        if (period != s->period) {
            s->step = fl_div41(d, &s->rem);
            s->period = period;
            s->carry = 0;
        }
        for (int k = 0; k < FL_FRAMES; ++k) {
            s->bars += s->step;
            s->carry += s->rem;
            if (s->carry >= d || s->carry < s->rem) {
                s->carry -= d;
                ++s->bars;
            }
        }
        fl_clock_bars = s->bars;
        fl_clock_frame = fl_frames;
    }
    if (sync < 0) s->lfo += FL_FREE_STEP[rate] * FL_FRAMES;
    else s->lfo = s->bars << sync;
    fl_u32 skew = (fl_u32)width * 21474836u;
    int to_l = fl_delay(mode, depth, manual, fl_tri(s->lfo)) * 256, to_r = fl_delay(mode, depth, manual, fl_tri(s->lfo + skew)) * 256;
    int from_l = s->from_l < 0 ? to_l : s->from_l, from_r = s->from_r < 0 ? to_r : s->from_r;
    int step_l = (to_l - from_l) >> 6, step_r = (to_r - from_r) >> 6;
    s->from_l = to_l;
    s->from_r = to_r;

    int fb = (color - 50) * (mode == FL_TUNE ? 610 : 557), flip = mode == FL_TAPE;
    fl_u32 dry = (fl_u32)(65536 - mix * 328), wet = (fl_u32)(mix * 328), bass = 65536u - dry;
    int coef = FL_LP[tone];
    fl_u32 at = s->at, dat = s->dat, loud = 0;
    int low = s->low, low2 = s->low2, wl = s->wl, wr = s->wr, dl = from_l, dr = from_r;
    short *rl = s->ring[0], *rr = s->ring[1];
    int *xl = s->dry[0], *xr = s->dry[1];
    for (int k = 0; k < FL_FRAMES; ++k) {
        int l = left[k], r = right[k];
        fl_u32 a = (fl_u32)(l < 0 ? -(l + 1) : l) | (fl_u32)(r < 0 ? -(r + 1) : r);
        loud = a > loud ? a : loud;
        int x = ((l >> 16) + (r >> 16)) >> 1, sx = x * 256;
        low += (((sx - low) >> 6) * FL_HP) >> 9;
        int h1 = sx - low;
        low2 += (((h1 - low2) >> 6) * FL_HP) >> 9;
        int h2 = h1 - low2, in = h2 >> 8;
        dl += step_l;
        dr += step_r;
        int yl = fl_tap(rl, at, dl), yr = fl_tap(rr, at, dr);
        rl[at] = (short)fl_pick(in + ((yl * fb) >> 15), -32767, 32767);
        rr[at] = (short)fl_pick(in + ((yr * fb) >> 15), -32767, 32767);
        at = (at + 1) & (FL_RING - 1);
        xl[dat] = l;
        xr[dat] = r;
        fl_u32 back = (dat - FL_TAPE_DRY) & (FL_DRY - 1);
        dat = (dat + 1) & (FL_DRY - 1);
        if (flip) {
            l = xl[back];
            r = xr[back];
            yl = -yl;
            yr = -yr;
        }
        wl += ((yl - wl) * coef) >> 15;
        wr += ((yr - wr) * coef) >> 15;
        // what the mix takes from the dry sound's low end, which the flanger leaves out, is given back centred
        int low_back = fl_scaled(fl_pick(sx - h2, -0x7fffff, 0x7fffff) * 256, bass);
        left[k] = fl_add(fl_add(fl_scaled(l, dry), low_back), ((wl * (int)wet) >> 16) * 65536);
        right[k] = fl_add(fl_add(fl_scaled(r, dry), low_back), ((wr * (int)wet) >> 16) * 65536);
    }
    s->at = at;
    s->dat = dat;
    s->low = low;
    s->low2 = low2;
    s->wl = wl;
    s->wr = wr;
    if (place < (fl_u32)FL_PLACES) {
        fl_phase[place] = s->lfo;
        fl_loud[place] = loud >> 16;
    }
}
