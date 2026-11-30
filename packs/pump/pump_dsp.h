#pragma once

typedef unsigned int pp_u32;

enum { PP_FRAMES = 64, PP_PLACES = 96, PP_ATTACK = 128 };
enum { PP_DEPTH, PP_RATE, PP_CURVE, PP_SWING };

// One cycle of each rate in 96ths of a beat: 1 bar, 1/2, 1/4, 1/8, 1/16.
static const pp_u32 PP_CYCLE96[5] = {384, 192, 96, 48, 24};

struct PpState {
    pp_u32 phase, cycle, since, playing;
};

// What the page reads, words for each place: the gain (0 to 32768) in the high half and the phase's top 16 bits
// low; and the block's loudest sample, top 16 bits, so the page rests when nothing sounds.
static volatile pp_u32 pp_seen[PP_PLACES], pp_loud[PP_PLACES];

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

// x times g / 65536 for g from 0 to 65536, toward 0: never louder than x.
static inline int pp_scaled(int x, pp_u32 g) {
    pp_u32 sign = 0u - ((pp_u32)x >> 31);
    pp_u32 m = ((pp_u32)x ^ sign) - sign;
    pp_u32 p = (m >> 16) * g + (((m & 0xffffu) * g) >> 16);
    return (int)((p ^ sign) - sign);
}

// The frames in one cycle: period is a 96th of a beat in frames, times 2^18.
static inline pp_u32 pp_cycle_frames(pp_u32 period, int rate) { return ((period >> 6) * PP_CYCLE96[rate]) >> 12; }

// The duck's shape at local phase lp (0 to 65535): (1 - lp)^p in 32768ths, p blended between 1, 2, 4 and 8.
static inline int pp_shape(pp_u32 lp, int seg, int w) {
    int y1 = (int)((65535u - lp) >> 1), y2 = (y1 * y1) >> 15, y4 = (y2 * y2) >> 15, y8 = (y4 * y4) >> 15;
    int lo = seg == 0 ? y1 : seg == 1 ? y2 : y4, hi = seg == 0 ? y2 : seg == 1 ? y4 : y8;
    return lo + (((hi - lo) * w) >> 8);
}

static void pp_process(pp_u32 place, PpState* s, const int* value, pp_u32 period, pp_u32 playing, pp_u32 fresh, int* left, int* right) {
    if (fresh) s->phase = s->cycle = s->since = s->playing = 0;
    if (playing && !s->playing) s->phase = s->cycle = s->since = 0;
    s->playing = playing != 0;
    int depth = pp_pick(value[PP_DEPTH], 0, 100), rate = pp_pick(value[PP_RATE], 0, 4);
    int curve = pp_pick(value[PP_CURVE], 0, 100), swing = pp_pick(value[PP_SWING], 0, 100);
    pp_u32 frames = pp_cycle_frames(period, rate);
    if (frames < 2u * PP_FRAMES) return;
    pp_u32 step = pp_udiv(0xffffffffu, frames);
    pp_u32 skip = (pp_u32)swing * 216u << 16, stretch = pp_udiv(1u << 30, 65536u - (pp_u32)swing * 216u);
    int d = depth * 328 > 32768 ? 32768 : depth * 328, third = (int)(((pp_u32)curve * 1966u) >> 16);
    int seg = third > 2 ? 2 : third, w = (int)(((pp_u32)curve * 503317u) >> 16) - seg * 256;
    w = w > 255 ? 255 : w;
    pp_u32 phase = s->phase, cycle = s->cycle, since = s->since, gain = 32768, loud = 0;
    for (int k = 0; k < PP_FRAMES; ++k) {
        pp_u32 next = phase + step;
        if (next < phase) { ++cycle; since = 0; }
        phase = next;
        int env = 0;
        if (!(cycle & 1u) || phase >= skip) {
            pp_u32 lp = (cycle & 1u) ? (((phase - skip) >> 16) * stretch) >> 14 : phase >> 16;
            env = pp_shape(lp > 65535u ? 65535u : lp, seg, w);
            if (since < (pp_u32)PP_ATTACK) env = (env * (int)since) >> 7;
            ++since;
        } else since = 0;
        gain = (pp_u32)(32768 - ((d * env) >> 15));
        pp_u32 a = (pp_u32)(left[k] < 0 ? -(left[k] + 1) : left[k]) | (pp_u32)(right[k] < 0 ? -(right[k] + 1) : right[k]);
        loud = a > loud ? a : loud;
        left[k] = pp_scaled(left[k], gain << 1);
        right[k] = pp_scaled(right[k], gain << 1);
    }
    s->phase = phase;
    s->cycle = cycle;
    s->since = since;
    if (place < (pp_u32)PP_PLACES) {
        pp_seen[place] = (gain << 16) | (phase >> 16);
        pp_loud[place] = loud >> 16;
    }
}
