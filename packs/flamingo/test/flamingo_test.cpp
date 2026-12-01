#include "../flamingo_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static fl_u32 period_of(double bpm) { return (fl_u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0); }
static const fl_u32 PLACE = 3;

static void extras(int manual, int mix, int tone, int width) {
    fl_extra[PLACE][0] = manual + 1; fl_extra[PLACE][1] = mix + 1; fl_extra[PLACE][2] = tone + 1; fl_extra[PLACE][3] = width + 1;
}

struct Run {
    FlState s;
    int value[4];
    fl_u32 blocks = 0;
    Run(int mode, int rate, int depth, int color) { memset(&s, 0, sizeof s); value[0] = mode; value[1] = rate; value[2] = depth; value[3] = color; }
    void block(int* l, int* r) { fl_process(PLACE, &s, value, period_of(120), 1, blocks++ == 0, l, r); }
};

// The sample at which an impulse comes back loudest, after the first few.
static int echo_at(Run& run, int from) {
    int at = -1;
    double peak = 0;
    for (int b = 0; b < 14; ++b) {
        int l[FL_FRAMES], r[FL_FRAMES];
        for (int k = 0; k < FL_FRAMES; ++k) l[k] = r[k] = (b == 0 && k == 0) ? 1 << 30 : 0;
        run.block(l, r);
        for (int k = 0; k < FL_FRAMES; ++k)
            if (b * FL_FRAMES + k > from && fabs((double)l[k]) > peak) { peak = fabs((double)l[k]); at = b * FL_FRAMES + k; }
    }
    return at;
}

static int lfo_wraps(int rate, int blocks) {
    Run run(FL_JET, rate, 100, 50);
    int wraps = 0;
    fl_u32 last = 0;
    for (int b = 0; b < blocks; ++b) {
        int l[FL_FRAMES] = {0}, r[FL_FRAMES] = {0};
        run.block(l, r);
        if (run.s.lfo < last) ++wraps;
        last = run.s.lfo;
    }
    return wraps;
}

int main() {
    extras(40, 0, 60, 30);
    for (int mode : {FL_JET, FL_TUNE}) {
        Run run(mode, 20, 100, 100);
        for (int b = 0; b < 200; ++b) {
            int l[FL_FRAMES], r[FL_FRAMES], l0[FL_FRAMES], r0[FL_FRAMES];
            for (int k = 0; k < FL_FRAMES; ++k) { l0[k] = l[k] = (b * 977777 + k * 3141) ^ 0x5a5a5a5a; r0[k] = r[k] = -l[k]; }
            run.block(l, r);
            for (int k = 0; k < FL_FRAMES; ++k) assert(l[k] == l0[k] && r[k] == r0[k] && "mix 0 leaves the sound bit for bit");
        }
    }
    puts("jet and tune at mix 0: the sound passes bit for bit");

    extras(40, 100, 100, 0);
    {
        Run run(FL_JET, 20, 0, 50);
        int at = echo_at(run, 4), want = (6774 + 497 * 40) / 256;
        printf("jet, manual 40, depth 0: the copy arrives %d samples late (%d expected)\n", at, want);
        assert(abs(at - want) <= 2 && "jet's delay sits where manual says");
    }
    {
        extras(30, 100, 100, 0);
        Run run(FL_TUNE, 20, 0, 50);
        int note = fl_note(30), at = echo_at(run, 4), want = FL_NOTE[note] / 256;
        printf("tune, manual 30 (note %d): the copy arrives %d samples late, one period of the note is %d\n", note, at, want);
        assert(abs(at - want) <= 2 && "tune's delay is one period of the note");
    }
    {
        extras(40, 50, 100, 0);
        Run run(FL_TAPE, 20, 0, 50);
        int at = echo_at(run, 4);
        printf("tape: the dry sound comes back %d samples late (%d expected)\n", at, (int)FL_TAPE_DRY);
        assert(abs(at - FL_TAPE_DRY) <= 1 && "tape holds the dry sound back so the sweep can pass through it");
    }

    static const int RATES[] = {0, 20, 49, 50, 60, 84, 100};
    for (int mode = 0; mode < FL_MODES; ++mode)
        for (int rate : RATES)
            for (int color : {0, 100})
                for (int manual : {0, 100}) {
                    extras(manual, 100, 100, 100);
                    Run run(mode, rate, 100, color);
                    double big = 0;
                    for (int b = 0; b < 1400; ++b) {
                        int l[FL_FRAMES], r[FL_FRAMES];
                        for (int k = 0; k < FL_FRAMES; ++k) l[k] = r[k] = (int)(sin(2 * M_PI * 440 * (b * FL_FRAMES + k) / 44100.0) * 2.1e9);
                        run.block(l, r);
                        for (int k = 0; k < FL_FRAMES; ++k) big = fmax(big, fabs((double)l[k]));
                    }
                    assert(big > 1e8 && "something comes out");
                }
    puts("every mode, rate, color and manual at full depth and mix: no overflow (sanitizers)");

    extras(40, 100, 100, 0);
    {
        Run run(FL_TUNE, 20, 50, 100);
        double sum = 0;
        long n = 0;
        unsigned seed = 1;
        for (int b = 0; b < 3500; ++b) {
            int l[FL_FRAMES], r[FL_FRAMES];
            for (int k = 0; k < FL_FRAMES; ++k) { seed = seed * 1664525u + 1013904223u; l[k] = r[k] = (int)seed >> 3; }
            run.block(l, r);
            if (b > 3000) for (int k = 0; k < FL_FRAMES; ++k, ++n) sum += (double)l[k] * l[k];
        }
        double rms = sqrt(sum / n) / 2147483648.0;
        printf("tune at full color on noise for 5 s: settles at %.2f of full scale\n", rms);
        assert(rms < 0.9 && "the most feedback stays stable");
    }

    int beat = lfo_wraps(84, 2756), slow = lfo_wraps(20, 6891);
    printf("1/4 at 120 bpm: %d sweeps in 4 s; free rate 20 (0.25 Hz): %d sweeps in 10 s\n", beat, slow);
    assert(beat >= 7 && beat <= 8 && slow >= 2 && slow <= 3);
    puts("flamingo: all checks passed");
}
