#include "../flamingo_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static fl_u32 period_of(double bpm) { return (fl_u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0); }
static const fl_u32 PLACE = 3;
// A new scene: no place has kept the clock lately, so nothing is taken from the last one.
static void apart() { fl_frames += FL_LIVE + 1; }

static void extras(int manual, int mix, int tone, int width) {
    fl_extra[PLACE][0] = manual + 1; fl_extra[PLACE][1] = mix + 1; fl_extra[PLACE][2] = tone + 1; fl_extra[PLACE][3] = width + 1;
}

struct Run {
    FlState s;
    int value[4];
    fl_u32 blocks = 0;
    // One block of a sine at hz and amp of full scale (0 for silence); the block's mean and loudest sample out.
    void tone(double hz, double amp, double* mean = nullptr, double* most = nullptr) {
        int l[FL_FRAMES], r[FL_FRAMES];
        double sum = 0, big = 0;
        for (int k = 0; k < FL_FRAMES; ++k) l[k] = r[k] = (int)(amp * 2147483647.0 * sin(2 * M_PI * hz * (blocks * FL_FRAMES + k) / 44100.0));
        block(l, r);
        for (int k = 0; k < FL_FRAMES; ++k) { sum += l[k] / 2147483648.0; big = fmax(big, fabs(l[k] / 2147483648.0)); }
        if (mean) *mean = sum / FL_FRAMES;
        if (most) *most = big;
    }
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
    apart();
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

    for (int mix : {50, 100}) {
        extras(40, mix, 60, 30);
        Run run(FL_JET, 20, 70, 75);
        double sq = 0, most = 0;
        for (int b = 0; b < 700; ++b) {
            int l[FL_FRAMES], r[FL_FRAMES];
            for (int k = 0; k < FL_FRAMES; ++k) l[k] = r[k] = (int)(0.5 * 2147483647.0 * sin(2 * M_PI * 50 * (b * FL_FRAMES + k) / 44100.0));
            run.block(l, r);
            if (b > 100) for (int k = 0; k < FL_FRAMES; ++k) sq += (l[k] / 2147483648.0) * (l[k] / 2147483648.0), ++most;
        }
        double db = 20 * log10(sqrt(sq / most) / (0.5 / sqrt(2)));
        printf("50 Hz at mix %d: %.1f dB\n", mix, db);
        assert(fabs(db) < 1 && "the low end stays at full level at any mix");
    }

    extras(30, 100, 100, 30);
    {
        Run run(FL_TUNE, 20, 70, 100);
        double mean = 0;
        for (int b = 0; b < 700; ++b) run.tone(1000, 0.9);
        for (int b = 0; b < 2000; ++b) run.tone(0, 0, &mean);
        printf("sing at full color: a loud note, then silence with %.5f DC\n", mean);
        assert(fabs(mean) < 0.001 && "no DC is left behind (under -60 dBFS)");
    }

    extras(40, 100, 60, 30);
    {
        Run run(FL_TAPE, 20, 70, 50);
        double most = 0;
        for (int b = 0; b < 200; ++b) run.tone(440, 0.9);
        run.value[0] = FL_JET;
        for (int b = 0; b < 500; ++b) run.tone(0, 0);
        run.value[0] = FL_TAPE;
        for (int b = 0; b < 3; ++b) { double m = 0; run.tone(0, 0, nullptr, &m); most = fmax(most, m); }
        printf("back to dunk on silence: %.6f comes out\n", most);
        assert(most < 0.0001 && "dunk never plays back an old take");
    }

    {
        apart();
        Run run(FL_JET, 67, 70, 50);
        double beat = 44100.0 * 60.0 / 120.0;
        long long at = 0;
        while (at < (long long)(beat * 1.5)) { int l[FL_FRAMES] = {0}, r[FL_FRAMES] = {0}; run.block(l, r); at += FL_FRAMES; }
        run.value[1] = 84;
        int l[FL_FRAMES] = {0}, r[FL_FRAMES] = {0};
        run.block(l, r);
        at += FL_FRAMES;
        double want = fmod(at / beat, 1.0), got = run.s.lfo / 4294967296.0;
        printf("1 bar to 1/4 at beat 1.5: the sweep %.3f through its beat, %.3f expected\n", got, want);
        assert(fabs(got - want) < 2.0 * FL_FRAMES / beat && "a new rate keeps to the bar");

        Run late(FL_JET, 84, 70, 50);
        late.block(l, r);
        fl_u32 gap = late.s.bars - run.s.bars;
        gap = gap > 0x80000000u ? 0u - gap : gap;
        assert(gap < 2u * run.s.step * FL_FRAMES && "a place picked mid-song joins the sweep already running");
    }

    {
        double worst = 0;
        for (double bpm : {60.0, 93.0, 120.0, 174.0, 300.0}) {
            apart();
            Run run(FL_JET, 84, 0, 50);
            long long frames = 0;
            for (; frames < 44100LL * 360; frames += FL_FRAMES) { int l[FL_FRAMES] = {0}, r[FL_FRAMES] = {0}; fl_process(PLACE, &run.s, run.value, period_of(bpm), 1, frames == 0, l, r); }
            double four = 1536.0 * period_of(bpm) / 262144.0, want = fmod(frames / four, 1.0), got = run.s.bars / 4294967296.0;
            double off = fabs(got - want) * four / 44.1;
            worst = off > worst ? off : worst;
        }
        printf("six minutes at 60 to 300 bpm: the sweep at most %.3f ms off the tempo\n", worst);
        assert(worst < 1.0 && "the clock keeps the step's remainder, so it never drifts");
    }
    puts("flamingo: all checks passed");
}
