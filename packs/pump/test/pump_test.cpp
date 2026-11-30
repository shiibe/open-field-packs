#include "../pump_dsp.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

// A 96th of a beat in frames, times 2^18, at bpm beats a minute and 44,100 frames a second.
static pp_u32 period_of(double bpm) { return (pp_u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0); }

struct Run {
    PpState s = {0, 0, 0, 0};
    int value[4] = {100, 2, 55, 0};
    pp_u32 period = period_of(120), playing = 1, fresh = 1;
    // One block of full-scale-ish DC through the pump; the gains it applied, in 32768ths.
    void block(int* gain) {
        int l[PP_FRAMES], r[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) l[k] = r[k] = 1 << 30;
        pp_process(16, &s, value, period, playing, fresh, l, r);
        fresh = 0;
        for (int k = 0; k < PP_FRAMES; ++k) gain[k] = (int)(((long long)l[k] * 32768) >> 30);
    }
};

int main() {
    {
        Run run;
        run.value[PP_DEPTH] = 0;
        int l[PP_FRAMES], r[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) { l[k] = (k * 977777) ^ 0x5a5a5a5a; r[k] = -l[k]; }
        int l0[PP_FRAMES], r0[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) { l0[k] = l[k]; r0[k] = r[k]; }
        for (int b = 0; b < 50; ++b) pp_process(16, &run.s, run.value, run.period, 1, b == 0, l, r);
        for (int k = 0; k < PP_FRAMES; ++k) assert(l[k] == l0[k] && r[k] == r0[k] && "depth 0 leaves the sound bit for bit");
    }

    Run run;
    int g[PP_FRAMES], least = 32768, most = 0, steepest = 0, last = 32768, wraps = 0;
    pp_u32 cycle = 0;
    long long frames = 0;
    for (int b = 0; b < 2756; ++b) {  // 4 seconds at 44,100
        run.block(g);
        for (int k = 0; k < PP_FRAMES; ++k, ++frames) {
            if (frames > 1000) { least = g[k] < least ? g[k] : least; most = g[k] > most ? g[k] : most; }
            int step = abs(g[k] - last);
            steepest = step > steepest ? step : steepest;
            last = g[k];
        }
        if (run.s.cycle != cycle) { wraps += (int)(run.s.cycle - cycle); cycle = run.s.cycle; }
    }
    printf("120 bpm, 1/4, depth 100: %d cycles in 4 s, gain %.3f to %.3f, steepest step %.4f a frame\n", wraps, least / 32768.0,
           most / 32768.0, steepest / 32768.0);
    assert(wraps >= 7 && wraps <= 8 && "a quarter note at 120 bpm is half a second");
    assert(least < 983 && "depth 100 ducks to under 3% (about -34 dB), the attack ramp included");
    assert(most > 32000 && "and comes back to near full by the end of the cycle");
    assert(steepest < 32768 / 100 && "no click: the 3 ms attack and the recovery change the gain by under 1% a frame");

    {
        Run sw;
        sw.value[PP_SWING] = 100;
        sw.value[PP_RATE] = 2;
        int held = 0, odd_start = -1;
        for (int b = 0; b < 1400; ++b) {
            sw.block(g);
            if ((sw.s.cycle & 1u) && odd_start < 0) odd_start = b;
            if (odd_start >= 0 && b < odd_start + 100) for (int k = 0; k < PP_FRAMES; ++k) held += g[k] > 32700;
        }
        printf("swing 100: %d of the odd cycle's first 6400 frames left untouched\n", held);
        assert(held > 6000 && "swing holds off every odd cycle's duck for its first third");
    }

    {
        Run st;
        st.playing = 0;
        for (int b = 0; b < 300; ++b) st.block(g);
        assert(st.s.phase != 0);
        st.playing = 1;
        st.block(g);
        assert(st.s.cycle == 0 && st.s.phase < 70000000u && "starting the tape starts the beat");
        assert(pp_loud[16] > 0 && (pp_seen[16] >> 16) <= 32768u && "the page gets the gain and the level");
    }
    puts("ok: pump dsp self-check passed");
}
