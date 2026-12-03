#include "../pump_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

// A 96th of a beat in frames, times 2^18, at bpm beats a minute and 44,100 frames a second.
static pp_u32 period_of(double bpm) { return (pp_u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0); }
static double beat_of(double bpm) { return 44100.0 * 60.0 / bpm; }
// A new scene: no place has kept the clock lately, so nothing is taken from the last one.
static void apart() { pp_frames += PP_LIVE + 1; }

struct Run {
    PpState s = {};
    int value[4] = {100, 2, 55, 0};
    pp_u32 period = period_of(120), playing = 1, fresh = 1;
    // One block of full-scale-ish DC through the pump; the gains it applied, in 32768ths.
    void block(int* gain) {
        int l[PP_FRAMES], r[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) l[k] = r[k] = 1 << 30;
        pp_process(16, &s, value, period, playing, fresh, l, r);
        fresh = 0;
        if (gain)
            for (int k = 0; k < PP_FRAMES; ++k) gain[k] = (int)(((long long)l[k] * 32768) >> 30);
    }
    // Blocks until a new dip starts; the frames that took.
    long long to_next_dip() {
        pp_u32 n = PP_PER_BAR[value[PP_RATE]];
        long long frames = 0;
        for (;;) {
            pp_u32 before = s.bar * n;
            block(nullptr);
            frames += PP_FRAMES;
            if (s.bar * n < before) return frames;
        }
    }
};

int main() {
    {
        apart();
        Run run;
        run.value[PP_DEPTH] = 0;
        int l[PP_FRAMES], r[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) { l[k] = (k * 977777) ^ 0x5a5a5a5a; r[k] = -l[k]; }
        int l0[PP_FRAMES], r0[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) { l0[k] = l[k]; r0[k] = r[k]; }
        for (int b = 0; b < 50; ++b) pp_process(16, &run.s, run.value, run.period, 1, b == 0, l, r);
        for (int k = 0; k < PP_FRAMES; ++k) assert(l[k] == l0[k] && r[k] == r0[k] && "depth 0 leaves the sound bit for bit");
    }

    apart();
    Run run;
    int g[PP_FRAMES], least = 32768, most = 0, steepest = 0, last = 32768, wraps = 0;
    long long frames = 0;
    for (int b = 0; b < 2756; ++b) {  // 4 seconds at 44,100
        pp_u32 before = run.s.bar * 4u;
        run.block(g);
        wraps += run.s.bar * 4u < before;
        for (int k = 0; k < PP_FRAMES; ++k, ++frames) {
            if (frames > 1000) { least = g[k] < least ? g[k] : least; most = g[k] > most ? g[k] : most; }
            int step = abs(g[k] - last);
            steepest = step > steepest ? step : steepest;
            last = g[k];
        }
    }
    printf("120 bpm, 1/4, depth 100: %d dips in 4 s, gain %.3f to %.3f, steepest step %.4f a frame\n", wraps, least / 32768.0,
           most / 32768.0, steepest / 32768.0);
    assert(wraps >= 7 && wraps <= 8 && "a quarter note at 120 bpm is half a second");
    assert(least < 983 && "depth 100 ducks to under 3% (about -34 dB), the attack ramp included");
    assert(most > 32000 && "and comes back to near full by the end of the cycle");
    assert(steepest < 32768 / 100 && "no click: the 3 ms attack and the recovery change the gain by under 1% a frame");

    {
        apart();
        Run sw;
        sw.value[PP_SWING] = 100;
        int held = 0, b = 0;
        while (!((sw.s.bar >> 30) & 1u)) sw.block(g), ++b;
        for (int k = 0; k < 100; ++k) {
            sw.block(g);
            for (int f = 0; f < PP_FRAMES; ++f) held += g[f] > 32700;
        }
        printf("swing 100: %d of the second quarter's first 6400 frames left untouched\n", held);
        assert(held > 6000 && "swing holds off every odd dip for its first third");
        sw.value[PP_RATE] = 0;
        while (sw.s.flags & PP_ODD_BAR) sw.block(g);
        while (!(sw.s.flags & PP_ODD_BAR)) sw.block(g);
        held = 0;
        for (int k = 0; k < 400; ++k) {
            sw.block(g);
            for (int f = 0; f < PP_FRAMES; ++f) held += g[f] > 32700;
        }
        assert(held > 25000 && "at 1 bar it holds off every other bar");
    }

    {
        apart();
        Run st;
        st.playing = 0;
        for (int b = 0; b < 300; ++b) st.block(g);
        assert(st.s.bar != 0);
        st.playing = 1;
        st.block(g);
        assert(st.s.bar < 3200000u && "starting the tape starts the bar");
        assert(pp_loud[16] > 0 && (pp_seen[16] >> 16) <= 32768u && "the page gets the gain and the level");
    }

    {
        apart();
        Run sw;
        sw.value[PP_RATE] = 1;
        double beat = beat_of(120);
        long long at = 0;
        while (at < (long long)(beat * 1.5)) sw.block(nullptr), at += PP_FRAMES;
        sw.value[PP_RATE] = 2;
        at += sw.to_next_dip();
        printf("1/2 to 1/4 at beat 1.5: the next dip at beat %.3f\n", at / beat);
        assert(fabs(at / beat - 2.0) < 2.0 * PP_FRAMES / beat && "a new rate keeps to the bar");
        sw.value[PP_RATE] = 5;
        long long t = sw.to_next_dip();
        t = sw.to_next_dip();
        assert(fabs(t - beat / 3) <= PP_FRAMES && "1/8t dips three times a beat");
    }

    {
        double worst = 0;
        const double tempos[] = {60, 93, 120, 140, 174, 300};
        for (double bpm : tempos)
            for (int rate = 0; rate < PP_RATES; ++rate) {
                apart();
                Run d;
                d.period = period_of(bpm);
                d.value[PP_RATE] = rate;
                double cycle = beat_of(bpm) * 4 / PP_PER_BAR[rate];
                long long frames = d.to_next_dip();
                long long dips = 1, want = (long long)(360 * 44100 / cycle);
                while (dips < want) frames += d.to_next_dip(), ++dips;
                // the period itself is rounded down by the unit: dips run that little bit early
                double exact = dips * cycle * period_of(bpm) / (44100.0 * 60.0 / bpm / 96.0 * 262144.0);
                double off = fabs(frames - exact) / 44.1;
                worst = off > worst ? off : worst;
            }
        printf("six minutes at 60 to 300 bpm, every rate: the dips at most %.2f ms off the tempo\n", worst);
        assert(worst < 2.0 && "the bar keeps the step's remainder, so it never drifts");
    }

    {
        apart();
        Run a, b;
        for (int k = 0; k < 1000; ++k) a.block(nullptr);
        b.block(nullptr);
        pp_u32 gap = a.s.bar - b.s.bar;
        gap = gap > 0x80000000u ? 0u - gap : gap;
        printf("a place picked mid-song: %u of 2^32 a bar from the one running\n", gap);
        assert(gap < 4u * a.s.step * PP_FRAMES / 2u && "it takes the bar from the place already running");
        apart();
        Run c;
        c.block(nullptr);
        assert(c.s.bar < 4u * c.s.step * PP_FRAMES && "and starts from the top when no place keeps the clock");
    }

    {
        int at[5];
        const int depths[5] = {25, 50, 75, 99, 100};
        for (int i = 0; i < 5; ++i) {
            apart();
            Run t;
            t.value[PP_DEPTH] = depths[i];
            t.value[PP_RATE] = 0;
            t.value[PP_CURVE] = 0;
            int low = 32768;
            for (int k = 0; k < 400; ++k) {
                t.block(g);
                for (int f = 0; f < PP_FRAMES; ++f) low = g[f] < low ? g[f] : low;
            }
            at[i] = low;
        }
        printf("deepest dip: depth 25 %.1f dB, 50 %.1f dB, 75 %.1f dB, 99 %.1f dB, 100 %.1f dB\n", 20 * log10(at[0] / 32768.0),
               20 * log10(at[1] / 32768.0), 20 * log10(at[2] / 32768.0), 20 * log10(at[3] / 32768.0), 20 * log10(at[4] / 32768.0));
        assert(fabs(20 * log10(at[1] / 32768.0) + 20) < 2 && "depth 50 is about -20 dB, half way in dB");
        assert(at[0] > at[1] && at[1] > at[2] && at[2] > at[3] && at[3] >= at[4]);
    }
    puts("ok: pump dsp self-check passed");
}
