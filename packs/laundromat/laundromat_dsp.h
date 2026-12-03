#pragma once

typedef unsigned int la_u32;

enum { LA_FRAMES = 64, LA_PLACES = 40, LA_LINE = 65536, LA_HIST = 1024, LA_WIPE = 512, LA_MACHINES = 8 };
enum { LA_CYCLE, LA_SUDS, LA_SOAK, LA_RINSE, LA_TEMP, LA_WOBBLE, LA_LOAD, LA_TUMBLE, LA_SPIN, LA_VALUES };
enum { LA_EXTRAS = LA_VALUES - LA_TEMP };
enum { LA_FREE = 50, LA_RATES = 8, LA_AP = 4, LA_AP_RING = 512 };
// The shortest delay, 128 samples in 256ths: longer than a block, so a block reads only what earlier blocks wrote.
enum { LA_SHORTEST = 128 * 256 };
// The longest, in samples: room for the right tap (1/128 later) and the most wobble inside the line.
enum { LA_LONGEST = LA_LINE - 1024 };
// A fresh place clears the line, the allpasses and the meter's history (in a row in LaState), in words, a slice a block.
enum { LA_WIPE_ALL = (LA_LINE + LA_AP * LA_AP_RING + LA_HIST) / 2 };
// The most feedback while switched off, so the tail rings out.
enum { LA_FB_OFF = 26214, LA_QUIET = 15 };

static const int LA_START[LA_VALUES] = {66, 55, 50, 60, 55, 20, 0, 0, 0};
static const int LA_HIGH[LA_VALUES] = {100, 100, 100, 100, 100, 100, 2, 100, 1};
// Cycle 0 to 49 is a free time from 20 to 999 ms (in ms for the page, and in 256ths of a sample); 50 to 100 locks to
// the tempo in eight steps from 1/16 to 1/2 with two triplets (96ths of a beat).
static const short LA_FREE_MS[LA_FREE] = {20, 22, 23, 25, 28, 30, 32, 35, 38, 41, 44, 48, 52, 56, 61, 66, 72, 78, 84, 91, 99, 107, 116, 125, 136, 147, 159, 173, 187, 202, 219, 237, 257, 279, 302, 327, 354, 383, 415, 450, 487, 528, 571, 619, 670, 726, 786, 852, 922, 999};
static const int LA_FREE_D[LA_FREE] = {225792, 244553, 264872, 286880, 310717, 336534, 364496, 394781, 427583, 463110, 501590, 543266, 588405, 637295, 690247, 747598, 809715, 876993, 949862, 1028784, 1114265, 1206847, 1307123, 1415730, 1533361, 1660765, 1798756, 1948212, 2110087, 2285411, 2475302, 2680972, 2903730, 3144997, 3406310, 3689336, 3995878, 4327890, 4687488, 5076965, 5498803, 5955691, 6450541, 6986507, 7567006, 8195738, 8876711, 9614264, 10413100, 11278310};
static const la_u32 LA_BEATS96[LA_RATES] = {24, 32, 48, 64, 72, 96, 144, 192};
// The loop's one-pole lowpass by temp, Q15: 700 Hz cold to 11 kHz hot.
static const short LA_LP[101] = {3110, 3193, 3278, 3366, 3455, 3547, 3641, 3737, 3836, 3937, 4040, 4146, 4255, 4366, 4480, 4597, 4717, 4839, 4964, 5092, 5223, 5357, 5495, 5635, 5779, 5925, 6075, 6229, 6386, 6546, 6710, 6877, 7048, 7222, 7401, 7583, 7768, 7958, 8151, 8348, 8549, 8754, 8963, 9176, 9393, 9614, 9839, 10068, 10301, 10538, 10779, 11024, 11274, 11527, 11784, 12046, 12311, 12580, 12853, 13130, 13411, 13695, 13983, 14274, 14569, 14868, 15170, 15474, 15782, 16093, 16407, 16723, 17042, 17363, 17687, 18012, 18340, 18669, 18999, 19330, 19663, 19996, 20330, 20664, 20999, 21333, 21666, 21999, 22330, 22661, 22989, 23316, 23641, 23963, 24282, 24599, 24912, 25221, 25526, 25827, 26123};
// The suds: four allpasses, in pairs of samples (they run at half the rate).
static const short LA_AP_LEN[LA_AP] = {71, 53, 189, 139};
// How late the allpasses put the loop, in 256ths of a sample: the loop reads that much sooner, so every repeat lands on
// the delay, not only the first.
enum { LA_AP_LAG = 2 * (71 + 53 + 189 + 139) * 256 };
static const short LA_NORM[3] = {32767, 23170, 18919};

struct LaState {
    short line[LA_LINE];
    short ap[LA_AP][LA_AP_RING];
    unsigned short hist[LA_HIST];
    int fx[LA_FRAMES], xin[LA_FRAMES];
    la_u32 at, wipe, quiet, started, cleared, hat, hcount, hpeak, lfo, lfo2, beat, since;
    la_u32 ai;
    int time, drift, lp, bl, bb, env, hold, half, gl, gr;
};

static volatile int la_extra[LA_PLACES][LA_EXTRAS];
// What the page reads for each place: how loud each washer's repeat is now, 0 to 255.
static volatile unsigned char la_act[LA_PLACES][LA_MACHINES];
// And how many repeats have gone by, 0 to 11, for the clock.
static volatile unsigned char la_beat[LA_PLACES];

static inline int la_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

static inline int la_add(int a, int b) {
    int s = (int)((la_u32)a + (la_u32)b);
    if ((a ^ b) >= 0 && (s ^ a) < 0) s = a < 0 ? (int)0x80000000u : 0x7fffffff;
    return s;
}

static inline int la_tri(la_u32 phase) {
    int t = (int)(phase >> 15);
    return t < 65536 ? t - 32768 : 98303 - t;
}

static inline int la_synced(int cycle) { if (cycle < LA_FREE) return -1; int i = ((cycle - LA_FREE) * 161) >> 10; return i > LA_RATES - 1 ? LA_RATES - 1 : i; }
static inline int la_heads(int load) { return la_pick(load, 0, 2) + 1; }

static inline int la_extra_of(la_u32 place, int k) {
    int raw = place < (la_u32)LA_PLACES ? la_extra[place][k] : 0;
    return raw ? la_pick(raw - 1, 0, 100) : LA_START[LA_TEMP + k];
}

// The delay in 256ths of a sample for a cycle and the tempo (period: a 96th of a beat in frames, times 2^18).
static inline int la_delay(int cycle, la_u32 period) {
    int sync = la_synced(cycle), d;
    if (sync < 0) d = LA_FREE_D[la_pick(cycle, 0, LA_FREE - 1)];
    else {
        la_u32 frames = ((period >> 8) * LA_BEATS96[sync]) >> 10;
        while (frames > (la_u32)LA_LONGEST) frames >>= 1;
        d = (int)frames * 256;
    }
    return d < LA_SHORTEST ? LA_SHORTEST : d;
}

static inline int la_fb(int soak) { return soak < 85 ? soak * 295 : 25068 + (soak - 85) * 393; }

static inline int la_tap(const short* line, la_u32 at, int d) {
    la_u32 pos = (at << 8) - (la_u32)d;
    la_u32 i = (pos >> 8) & (LA_LINE - 1), f = pos & 255u;
    int a = line[i], b = line[(i + 1) & (LA_LINE - 1)];
    return a + (((b - a) * (int)f) >> 8);
}

static inline int la_soft(int v) {
    if (v > 24576) v = 24576 + ((v - 24576) >> 2);
    else if (v < -24576) v = -24576 + ((v + 24576) >> 2);
    return la_pick(v, -32767, 32767);
}

static inline void la_clear(LaState* s) {
    la_u32* w = (la_u32*)s;
    for (la_u32 i = 0; i < (la_u32)(sizeof(LaState) >> 2); ++i) w[i] = 0;
    s->wipe = LA_WIPE_ALL;
    s->quiet = LA_LINE;
    s->started = 1;
    s->cleared = 1;
}

static void la_process(la_u32 place, LaState* s, const int* value, la_u32 period, la_u32 on, la_u32 fresh, int* left, int* right) {
    if (fresh || !s->started) {
        s->ai = 0;
        s->at = s->hat = s->hcount = s->hpeak = 0;
        s->wipe = s->cleared ? LA_WIPE_ALL : 0;
        s->cleared = 0;
        s->quiet = LA_LINE;
        s->time = s->drift = s->lp = s->bl = s->bb = s->env = s->half = s->gl = s->gr = 0;
        s->started = 1;
    }
    if (s->wipe < (la_u32)LA_WIPE_ALL) {
        la_u32* w = (la_u32*)s->line;
        for (la_u32 i = s->wipe; i < s->wipe + (la_u32)LA_WIPE; ++i) w[i] = 0;
        s->wipe += LA_WIPE;
    }
    if (!on && s->quiet >= (la_u32)LA_LINE) {
        if (place < (la_u32)LA_PLACES)
            for (int n = 0; n < LA_MACHINES; ++n) la_act[place][n] = 0;
        return;
    }
    int cycle = la_pick(value[LA_CYCLE], 0, 100), suds = la_pick(value[LA_SUDS], 0, 100);
    int soak = la_pick(value[LA_SOAK], 0, 100), rinse = la_pick(value[LA_RINSE], 0, 100);
    int temp = la_extra_of(place, 0), wob = la_extra_of(place, 1), heads = la_heads(la_extra_of(place, 2));
    int tumble = la_extra_of(place, 3), spin = on && la_extra_of(place, 4) != 0;
    int ready = s->wipe >= (la_u32)LA_WIPE_ALL;

    int target = la_delay(cycle, period);
    if (!s->time) s->time = target;
    s->lfo += 53568u * LA_FRAMES;
    s->lfo2 += 12662u * LA_FRAMES;
    int amt = (wob * wob * 433) >> 6, swing = (la_tri(s->lfo) * 22938 + la_tri(s->lfo2) * 9830) >> 15;
    int drift = ((amt >> 4) * swing) >> 11;

    // Spin freezes the tail: over 16 blocks (a step a sample) the new sound fades out, the feedback rises to 1, the tone
    // opens and the loop crossfades from the suds to the plain tap, so nothing jumps and a frozen tail keeps its highs. Switched
    // off, spin and the ring let go and the feedback is held under LA_FB_OFF, so the tail rings out.
    int mix = s->hold;
    s->hold = la_pick(s->hold + (spin ? 2048 : -2048), 0, 32767);
    int hold = s->hold, frozen = hold >= 32767, base = la_fb(soak);
    if (!on && base > LA_FB_OFF) base = LA_FB_OFF;
    int g = suds * 118, fb = frozen ? 32767 : base + (((32767 - base) * hold) >> 15);
    int coef = LA_LP[temp] + (((32767 - LA_LP[temp]) * hold) >> 15);
    int ring = on && soak > 70 ? (((soak - 70) * 197) * (32767 - hold)) >> 15 : 0;
    int in_gain = on && !frozen ? 32767 - hold : 0;
    // Rinse 100 puts the first echo at the dry sound's level. Tumble sends each repeat to one side, by turns: the repeat
    // clock flips sides every delay, so the repeats of any sound alternate. The gains glide over the block.
    int rg = (rinse * (200 - rinse) * 420) >> 10, norm = LA_NORM[heads - 1] >> 3;
    int duck = (32767 - (s->env >> 1)) >> 3, gain = (((norm * duck) >> 12) * rg) >> 12;
    int away = (gain * (32767 - tumble * 327)) >> 15, to_right = (int)(s->beat & 1u);
    int gl = s->gl, gr = s->gr, dgl = ((to_right ? away : gain) - gl) >> 6, dgr = ((to_right ? gain : away) - gr) >> 6;
    la_u32 at = s->at, written = 0, peak = s->hpeak;
    int time = s->time, env = s->env, glide = (((target - time) >> 5) + drift - s->drift) >> 6;
    int d = time + s->drift;
    d = d < LA_SHORTEST ? LA_SHORTEST : d;
    int dl = d - LA_AP_LAG - 128;
    dl = dl < LA_SHORTEST ? LA_SHORTEST : dl;
    int d2 = ((d >> 4) * 683) >> 6, d3 = ((d >> 4) * 341) >> 6, glide2 = (glide * 683) >> 10, glide3 = (glide * 341) >> 10;
    la_u32 bpeak = 0;
    short* line = s->line;
    int *f = s->fx, *xin = s->xin;
    enum { HALF = LA_FRAMES / 2 };
    short h[HALF], raw[LA_FRAMES];
    int ig = on ? 32767 - mix : 0, dig = (in_gain - ig) >> 6;
    time += (target - time) >> 5;
    // The echo: one line, heard at the delay on the left and a hair later on the right; the heads in between.
    for (int k = 0; k < LA_FRAMES; ++k) {
        int l = left[k], r = right[k];
        ig += dig;
        int x = (((l >> 17) + (r >> 17)) * ig) >> 15;
        la_u32 ax = (la_u32)(x < 0 ? -x : x);
        bpeak = ax > bpeak ? ax : bpeak;
        d += glide;
        d2 += glide2;
        d3 += glide3;
        gl += dgl;
        gr += dgr;
        la_u32 now = (at + (la_u32)k) & (LA_LINE - 1);
        int tl = 0, wl = 0, wr = 0;
        if (ready) {
            tl = la_tap(line, now, d);
            wl = tl;
            wr = la_tap(line, now, d + (d >> 7));
            if (heads > 1) {
                wl += (la_tap(line, now, d2) * 22938) >> 15;
                wr += (la_tap(line, now, d2 + (d2 >> 7)) * 22938) >> 15;
            }
            if (heads > 2) {
                wl += (la_tap(line, now, d3) * 18022) >> 15;
                wr += (la_tap(line, now, d3 + (d3 >> 7)) * 18022) >> 15;
            }
        }
        f[k] = tl;
        raw[k] = (short)tl;
        xin[k] = x;
        left[k] = la_add(l, la_soft((wl * gl) >> 12) * 65536);
        right[k] = la_add(r, la_soft((wr * gr) >> 12) * 65536);
    }
    s->gl = gl;
    s->gr = gr;
    peak = bpeak > peak ? bpeak : peak;
    env = (int)bpeak > env ? (int)bpeak : env - (env >> 5);
    s->drift = drift;
    // The suds, at half the rate and half the level (room for the allpasses to swing): the loop's own tap, read every
    // other sample LA_AP_LAG sooner, through four allpasses (each a ring of 512 read LA_AP_LEN behind where it is written, all at one index, in 16
    // bits), then back to the full rate in a straight line. Not before the line is cleared: the rings may hold old sound.
    if (ready) {
    dl += glide;
    for (int k = 0; k < HALF; ++k, dl += 2 * glide) h[k] = (short)(la_tap(line, (at + 2 * (la_u32)k) & (LA_LINE - 1), dl) >> 1);
    short gs = (short)g;
    for (int j = 0; j < LA_AP; ++j) {
        short* b = s->ap[j];
        la_u32 i = s->ai, back = (la_u32)LA_AP_LEN[j];
        for (int k = 0; k < HALF; ++k) {
            short v = h[k];
            int y = la_pick(b[(i - back) & (LA_AP_RING - 1)] - ((gs * v) >> 14), -32767, 32767);
            b[i] = (short)la_pick(v + ((gs * (short)y) >> 14), -32767, 32767);
            h[k] = (short)y;
            i = (i + 1) & (LA_AP_RING - 1);
        }
    }
    s->ai = (s->ai + HALF) & (LA_AP_RING - 1);
    // The loop's tone (its state in 16ths, so it settles to nothing) and its ring, at the half rate too (their
    // coefficients set for it), then back to the full rate.
    int lp = s->lp, bl = s->bl, bb = s->bb, coef2 = coef + ((coef * (32767 - coef)) >> 15), c11 = coef2 >> 4;
    for (int k = 0; k < HALF; ++k) {
        lp += ((h[k] * 16 - lp) * c11) >> 11;
        int a = (lp + 8) >> 4;
        if (ring) {
            bl += (8382 * bb) >> 15;
            bb += (8382 * (a - bl - (bb >> 2))) >> 15;
            a += (bb * ring) >> 15;
        }
        h[k] = (short)la_pick(a, -32767, 32767);
    }
    s->lp = lp;
    s->bl = bl;
    s->bb = bb;
    int was = s->half;
    for (int k = 0; k < HALF; ++k) {
        f[2 * k] = was + h[k];
        f[2 * k + 1] = h[k] * 2;
        was = h[k];
    }
    s->half = was;
    }
    int dmix = (hold - mix) >> 6;
    for (int k = 0; k < LA_FRAMES; ++k) {
        int p = la_pick(f[k], -32767, 32767);
        mix += dmix;
        int full = mix >= 32767;
        p = full ? raw[k] : p + (((raw[k] - p) * mix) >> 15);
        int fk = full ? 32767 : base + (((32767 - base) * mix) >> 15);
        int v = la_soft(xin[k] + ((p * fk) >> 15));
        line[at] = (short)v;
        written |= (la_u32)(v < 0 ? -v : v);
        at = (at + 1) & (LA_LINE - 1);
    }
    s->since += LA_FRAMES << 8;
    for (int k = 0; k < 16 && s->since >= (la_u32)time; ++k) {
        s->since -= (la_u32)time;
        s->beat = s->beat >= 11u ? 0u : s->beat + 1u;
    }
    if (s->since >= (la_u32)time) s->since = 0;
    if (place < (la_u32)LA_PLACES) la_beat[place] = (unsigned char)s->beat;
    s->at = at;
    s->time = time;
    s->env = env;
    la_u32 quiet = s->quiet + LA_FRAMES;
    s->quiet = (written & ~(la_u32)LA_QUIET) ? 0u : quiet > (la_u32)LA_LINE ? (la_u32)LA_LINE : quiet;

    if (ready && ++s->hcount >= 16u) {
        s->hcount = 0;
        s->hat = (s->hat + 1) & (LA_HIST - 1);
        s->hist[s->hat] = (unsigned short)(peak > 65535u ? 65535u : peak);
        peak = 0;
        if (place < (la_u32)LA_PLACES) {
            int pow = 32767;
            for (int n = 0; n < LA_MACHINES; ++n) {
                int back = ((time >> 8) * (n + 1)) >> 10;
                int h = back < LA_HIST ? s->hist[(s->hat - (la_u32)back) & (LA_HIST - 1)] : 0;
                int x = (h * pow) >> 15, e = 0;
                while (e < 15 && (x >> (e + 1))) ++e;
                int lg = e * 16 + ((e >= 4 ? x >> (e - 4) : x << (4 - e)) & 15);
                // shift: a 42 dB window, -48 dBFS wakes a washer and -6 dBFS fills it
                int a = x ? ((lg - 112) * 583) >> 8 : 0;
                la_act[place][n] = (unsigned char)(a < 0 ? 0 : a > 255 ? 255 : a);
                pow = (pow * fb) >> 15;
            }
        }
    }
    s->hpeak = peak;
}
