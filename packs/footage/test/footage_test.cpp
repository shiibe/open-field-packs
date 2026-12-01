#include "../footage_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

static vh_u32 period_of(double bpm) { return (vh_u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0); }
static const vh_u32 PLACE = 3;

static void extras(int tone, int hiss, int track, int width) {
    vh_extra[PLACE][0] = tone + 1; vh_extra[PLACE][1] = hiss + 1; vh_extra[PLACE][2] = track + 1; vh_extra[PLACE][3] = width + 1;
}

struct Run {
    VhState s;
    int value[4];
    vh_u32 blocks = 0;
    Run(int mode, int rate, int depth, int mix) { memset(&s, 0, sizeof s); value[0] = mode; value[1] = rate; value[2] = depth; value[3] = mix; }
    void block(int* l, int* r) { vh_process(PLACE, &s, value, period_of(120), 1, blocks++ == 0, l, r); }
};

static double sine_rms(int mode, double hz, int mix, double* lr_diff) {
    Run run(mode, 0, 70, mix);
    double sum = 0, diff = 0;
    long n = 0;
    for (int b = 0; b < 1400; ++b) {
        int l[VH_FRAMES], r[VH_FRAMES];
        for (int k = 0; k < VH_FRAMES; ++k) l[k] = r[k] = (int)(sin(2 * M_PI * hz * (b * VH_FRAMES + k) / 44100.0) * 1e9);
        run.block(l, r);
        if (b > 700) for (int k = 0; k < VH_FRAMES; ++k, ++n) { sum += (double)l[k] * l[k]; diff += fabs((double)l[k] - r[k]); }
    }
    if (lr_diff) *lr_diff = diff / n;
    return sqrt(sum / n) / 1e9;
}

int main() {
    extras(50, 30, 50, 100);
    for (int mode = 0; mode < VH_MODES; ++mode) {
        Run run(mode, 0, 100, 0);
        for (int b = 0; b < 200; ++b) {
            int l[VH_FRAMES], r[VH_FRAMES], l0[VH_FRAMES], r0[VH_FRAMES];
            for (int k = 0; k < VH_FRAMES; ++k) { l0[k] = l[k] = (b * 977777 + k * 3141) ^ 0x5a5a5a5a; r0[k] = r[k] = -l[k]; }
            run.block(l, r);
            for (int k = 0; k < VH_FRAMES; ++k) assert(l[k] == l0[k] && r[k] == r0[k] && "mix 0 leaves the sound bit for bit");
        }
    }

    extras(50, 0, 0, 100);
    {
        Run run(VH_I, 0, 0, 100);
        int peak_at = -1;
        double peak = 0;
        for (int b = 0; b < 8; ++b) {
            int l[VH_FRAMES], r[VH_FRAMES];
            for (int k = 0; k < VH_FRAMES; ++k) l[k] = r[k] = (b == 0 && k == 0) ? 1 << 30 : 0;
            run.block(l, r);
            for (int k = 0; k < VH_FRAMES; ++k)
                if (b * VH_FRAMES + k > 4 && fabs((double)l[k]) > peak) { peak = fabs((double)l[k]); peak_at = b * VH_FRAMES + k; }
        }
        printf("mode I at rest: the copy arrives %d samples late (3.5 ms is 154)\n", peak_at);
        assert(peak_at >= 152 && peak_at <= 157 && "mode I's delay rests at 3.5 ms");
    }

    extras(100, 100, 100, 100);
    static const int RATES_TRIED[] = {0, 20, 49, 50, 60, 75, 84, 100};
    for (int mode = 0; mode < VH_MODES; ++mode)
        for (int rate : RATES_TRIED) {
            Run run(mode, rate, 100, 100);
            vh_u32 lo = 0xffff, hi = 0;
            for (int b = 0; b < 700; ++b) {
                int l[VH_FRAMES], r[VH_FRAMES];
                for (int k = 0; k < VH_FRAMES; ++k) l[k] = r[k] = (int)(sin(2 * M_PI * 440 * (b * VH_FRAMES + k) / 44100.0) * 2.1e9);
                run.block(l, r);
                vh_u32 seen = vh_seen[PLACE] >> 16;
                int ol = (int)(short)seen;
                lo = ol < (int)lo ? ol : lo; hi = ol > (int)hi ? ol : hi;
            }
        }
    puts("every mode and rate at full depth, mix, hiss, track and width: no overflow (sanitizers)");

    extras(50, 0, 0, 100);
    double d;
    double high = sine_rms(VH_TAPE, 1000, 100, 0), low = sine_rms(VH_TAPE, 40, 100, 0);
    printf("tape at mix 100: 1 kHz comes out at %.2f, 40 Hz at %.2f of a 0.71 input\n", high, low);
    assert(high > 0.5 && low < 0.3 && "the wet sound leaves out the low end, and tape at mix 100 is all wet");
    extras(50, 0, 0, 0);
    sine_rms(VH_I, 1000, 100, &d);
    printf("mode I at width 0: left and right differ by %.0f on average\n", d);
    assert(d < 4096 && "width 0 puts both copies in the middle");
    extras(50, 0, 0, 100);
    sine_rms(VH_I, 1000, 100, &d);
    assert(d > 1e7 && "width 100 spreads them");

    {
        extras(50, 0, 0, 100);
        Run run(VH_I, 84, 100, 100);
        int wraps = 0;
        vh_u32 last = 0;
        for (int b = 0; b < 2756; ++b) {
            int l[VH_FRAMES] = {0}, r[VH_FRAMES] = {0};
            run.block(l, r);
            if (run.s.lfo < last) ++wraps;
            last = run.s.lfo;
        }
        printf("1/4 at 120 bpm: %d LFO cycles in 4 s\n", wraps);
        assert(wraps >= 7 && wraps <= 8 && "a quarter note at 120 bpm is half a second");
    }
    {
        Run run(VH_I, 20, 100, 100);
        int wraps = 0;
        vh_u32 last = 0;
        for (int b = 0; b < 6891; ++b) {
            int l[VH_FRAMES] = {0}, r[VH_FRAMES] = {0};
            run.block(l, r);
            if (run.s.lfo < last) ++wraps;
            last = run.s.lfo;
        }
        printf("free rate 20 (0.25 Hz): %d LFO cycles in 10 s\n", wraps);
        assert(wraps >= 2 && wraps <= 3 && "rate 20 is a quarter hertz");
    }
    puts("footage: all checks passed");
}
