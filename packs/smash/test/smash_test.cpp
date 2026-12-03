#include "../smash_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

static const sm_u32 PLACE = 3;

static void extras(int low, int mid, int high, int mix) {
    sm_extra[PLACE][0] = low + 1; sm_extra[PLACE][1] = mid + 1; sm_extra[PLACE][2] = high + 1; sm_extra[PLACE][3] = mix + 1;
}

struct Run {
    SmState s;
    int value[4];
    sm_u32 blocks = 0;
    Run(int down, int up, int attack, int release) { memset(&s, 0, sizeof s); value[0] = down; value[1] = up; value[2] = attack; value[3] = release; }
    void block(int* l, int* r) { sm_process(PLACE, &s, value, blocks == 0, blocks, l, r); ++blocks; }
};

// The level of a sine (dB below full scale) after it has run through for a second.
static double tone_out(Run& run, double hz, double db) {
    double amp = pow(10, db / 20) * 2147483647.0, in = 0, out = 0;
    for (int b = 0; b < 700; ++b) {
        int l[SM_FRAMES], r[SM_FRAMES];
        for (int k = 0; k < SM_FRAMES; ++k) l[k] = r[k] = (int)(amp * sin(2 * M_PI * hz * (b * SM_FRAMES + k) / 44100.0));
        double sum_in = 0;
        for (int k = 0; k < SM_FRAMES; ++k) sum_in += (double)l[k] * l[k];
        run.block(l, r);
        if (b >= 600) { in += sum_in; for (int k = 0; k < SM_FRAMES; ++k) out += (double)l[k] * l[k]; }
    }
    return 10 * log10(out / in);
}

int main() {
    extras(50, 50, 50, 0);
    {
        Run run(100, 100, 0, 0);
        for (int b = 0; b < 200; ++b) {
            int l[SM_FRAMES], r[SM_FRAMES], l0[SM_FRAMES], r0[SM_FRAMES];
            for (int k = 0; k < SM_FRAMES; ++k) { l0[k] = l[k] = (b * 977777 + k * 3141) ^ 0x5a5a5a5a; r0[k] = r[k] = -l[k]; }
            run.block(l, r);
            for (int k = 0; k < SM_FRAMES; ++k) assert(l[k] == l0[k] && r[k] == r0[k] && "mix 0 leaves the sound bit for bit");
        }
    }

    for (int mix : {50, 80, 100}) {
        extras(50, 50, 50, mix);
        double worst = 0;
        for (double hz : {40.0, 120.0, 250.0, 1000.0, 2500.0, 9000.0, 15000.0}) {
            Run run(0, 0, 20, 30);
            double change = tone_out(run, hz, -12);
            worst = fabs(change) > fabs(worst) ? change : worst;
        }
        printf("flat: at mix %d, nothing pushed or lifted, 40 Hz to 15 kHz at most %+.2f dB\n", mix, worst);
        assert(fabs(worst) < 0.3 && "with nothing pushed or lifted, the bands add back flat at any mix");
    }
    extras(50, 50, 50, 100);

    {
        Run run(100, 0, 20, 30);
        double change = tone_out(run, 1000, -2);
        printf("downward 100: a 1 kHz tone at -2 dB comes out %.1f dB\n", change);
        assert(change < -6 && "downward pushes a loud tone down");
    }
    {
        Run run(0, 100, 20, 30);
        double change = tone_out(run, 1000, -50);
        printf("upward 100: a 1 kHz tone at -50 dB comes out %+.1f dB\n", change);
        assert(change > 10 && "upward lifts a quiet tone");
    }
    {
        Run run(0, 100, 20, 30);
        double change = tone_out(run, 60, -50);
        printf("upward 100: a 60 Hz tone at -50 dB comes out %+.1f dB\n", change);
        assert(change > 10 && "the low band lifts too");
    }
    {
        extras(0, 50, 50, 100);
        Run run(0, 0, 20, 30);
        double low = tone_out(run, 50, -12);
        extras(50, 50, 50, 100);
        printf("low 0: a 50 Hz tone comes out %.1f dB\n", low);
        assert(low < -8 && "the low knob turns the low band down");
    }
    {
        Run run(0, 100, 20, 30);
        double change = tone_out(run, 1000, -70);
        printf("upward 100: a 1 kHz tone at -70 dB (below the gate) comes out %+.1f dB\n", change);
        assert(fabs(change) < 1 && "below -60 dB nothing is lifted");
    }
    {
        Run run(0, 100, 0, 100);
        for (int b = 0; b < 100; ++b) {
            int l[SM_FRAMES] = {0}, r[SM_FRAMES] = {0};
            run.block(l, r);
            for (int k = 0; k < SM_FRAMES; ++k) assert(l[k] == 0 && r[k] == 0 && "silence stays silent");
        }
    }
    {
        extras(100, 100, 100, 100);
        Run run(0, 100, 0, 100);
        for (int b = 0; b < 400; ++b) {
            int l[SM_FRAMES], r[SM_FRAMES];
            for (int k = 0; k < SM_FRAMES; ++k) { l[k] = (b * 977777 + k * 3141) ^ 0x5a5a5a5a; r[k] = k & 1 ? 0x7fffffff : (int)0x80000000; }
            run.block(l, r);
            for (int k = 1; k < SM_FRAMES; ++k) assert((l[k] & 0xff) == 0 && (r[k] > 0) != (r[k - 1] > 0) && "full scale stays inside the range, never wrapping");
        }
    }
    {
        Run run(70, 70, 20, 30);
        double amp = pow(10, -40 / 20.0) * 2147483647.0, worst = 0;
        int last = 0;
        long n = 0;
        for (int b = 0; b < 1400; ++b) {
            int l[SM_FRAMES], r[SM_FRAMES];
            for (int k = 0; k < SM_FRAMES; ++k, ++n) l[k] = r[k] = (int)(amp * pow(10, -30.0 * n / 44100 / 20) * sin(2 * M_PI * 1000 * n / 44100.0));
            run.block(l, r);
            if (b % 34 == 0) {
                if (b) worst = fmin(worst, (run.s.gain[1] - last) * 6.02 / 256);
                last = run.s.gain[1];
            }
        }
        printf("a tone fading 30 dB a second through the gate: the lift falls at most %.1f dB in 50 ms\n", -worst);
        assert(worst > -6 && "the lift fades out near the gate instead of dropping off a step");
    }
    assert(sm_log(1 << 23) == 0 && sm_log(3 << 22) > 0 && sm_log(1 << 25) == 512 && "a level past full scale reads louder, not wrapped");
    {
        extras(50, 50, 50, 80);
        Run run(70, 70, 20, 30);
        tone_out(run, 80, -6);
        int quiet = 0;
        for (int b = 0; b < 700; ++b) {
            int l[SM_FRAMES] = {0}, r[SM_FRAMES] = {0};
            run.block(l, r);
            int any = 0;
            for (int k = 0; k < SM_FRAMES; ++k) any |= l[k] | r[k];
            quiet = any ? 0 : quiet + 1;
        }
        printf("after a loud tone stops: %d silent blocks in a row at the end of a second\n", quiet);
        assert(quiet > 300 && "once the sound stops, nothing is left behind");
    }
    printf("smash: all checks pass\n");
    return 0;
}
