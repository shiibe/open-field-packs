#include "../laundromat_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

static la_u32 period_of(double bpm) { return (la_u32)(44100.0 * 60.0 / bpm / 96.0 * 262144.0); }
static const la_u32 PLACE = 3;

static void extras(int temp, int wobble, int load, int spin, int tumble = 0) {
    la_extra[PLACE][0] = temp + 1; la_extra[PLACE][1] = wobble + 1; la_extra[PLACE][2] = load + 1; la_extra[PLACE][3] = tumble + 1; la_extra[PLACE][4] = spin + 1;
}

struct Run {
    LaState* s;
    int value[4];
    la_u32 blocks = 0, on = 1;
    double bpm = 120;
    Run(int cycle, int suds, int soak, int rinse) {
        s = (LaState*)malloc(sizeof(LaState));
        la_clear(s);
        value[0] = cycle; value[1] = suds; value[2] = soak; value[3] = rinse;
    }
    ~Run() { free(s); }
    void block(int* l, int* r) { la_process(PLACE, s, value, period_of(bpm), on, blocks++ == 0, l, r); }
};

int main() {
    extras(55, 20, 0, 0);
    {
        Run run(62, 55, 80, 0);
        for (int b = 0; b < 3000; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES], l0[LA_FRAMES], r0[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) { l0[k] = l[k] = (int)(((unsigned)b * 977777u + (unsigned)k * 3141u) ^ 0x5a5a5a5au); r0[k] = r[k] = -l[k]; }
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) assert(l[k] == l0[k] && r[k] == r0[k] && "rinse 0 leaves the sound bit for bit");
        }
    }
    puts("rinse 0: the sound passes bit for bit");

    extras(100, 0, 0, 0);
    {
        Run run(20, 0, 30, 100);
        int want = (LA_FREE_D[20] + 128) >> 8, at = -1;
        double peak = 0;
        for (int b = 0; b < 200; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = (b == 0 && k == 0) ? 1 << 30 : 0;
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k)
                if (b * LA_FRAMES + k > 8 && b * LA_FRAMES + k < want * 3 / 2 && fabs((double)l[k]) > peak) { peak = fabs((double)l[k]); at = b * LA_FRAMES + k; }
        }
        printf("cycle 20 (%d ms): the first echo arrives %d samples late (%d expected)\n", LA_FREE_MS[20], at, want);
        assert(abs(at - want) <= 2 && "the first echo sits where cycle says");
    }

    extras(100, 0, 0, 0);
    {
        Run run(30, 100, 85, 100);
        int d = (LA_FREE_D[30] + 128) >> 8;
        static double out[44100 * 2];
        int total = 0;
        for (int b = 0; total + LA_FRAMES <= 44100 * 2; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = (b == 0 && k == 0) ? 1 << 30 : 0;
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) out[total++] = l[k] / 2147483648.0;
        }
        double crest[5];
        for (int n = 1; n <= 4; ++n) {
            double pk = 0, e = 0;
            for (int i = n * d - d / 4; i < n * d + d * 3 / 4; ++i) { pk = fmax(pk, fabs(out[i])); e += out[i] * out[i]; }
            crest[n] = pk / sqrt(e / d);
        }
        printf("suds 100: how spiky each repeat is (peak over rms): 1st %.1f, 2nd %.1f, 3rd %.1f, 4th %.1f\n", crest[1], crest[2], crest[3], crest[4]);
        assert(crest[1] > crest[2] && crest[2] > crest[4] && "each repeat is more scattered than the one before");
    }

    for (int cycle : {0, 30, 49, 50, 75, 100})
        for (int suds : {0, 100})
            for (int soak : {0, 70, 100})
                for (int temp : {0, 100})
                    for (int load : {0, 1, 2}) {
                        extras(temp, 100, load, 0);
                        Run run(cycle, suds, soak, 100);
                        double big = 0;
                        for (int b = 0; b < 1400; ++b) {
                            int l[LA_FRAMES], r[LA_FRAMES];
                            for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = (int)(sin(2 * M_PI * 440 * (b * LA_FRAMES + k) / 44100.0) * 2.1e9);
                            run.block(l, r);
                            for (int k = 0; k < LA_FRAMES; ++k) big = fmax(big, fabs((double)l[k]));
                        }
                        assert(big > 1e8 && "something comes out");
                    }
    puts("every cycle, suds, soak, temp and load at full wobble and rinse: no overflow (sanitizers)");

    extras(55, 20, 0, 0);
    {
        Run run(60, 70, 100, 100);
        double sum = 0;
        long n = 0;
        unsigned seed = 1;
        for (int b = 0; b < 7000; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) { seed = seed * 1664525u + 1013904223u; l[k] = r[k] = (int)seed >> 2; }
            run.block(l, r);
            if (b > 6000) for (int k = 0; k < LA_FRAMES; ++k, ++n) sum += (double)l[k] * l[k];
        }
        double rms = sqrt(sum / n) / 2147483648.0;
        printf("soak 100 on loud noise for 10 s: settles at %.2f of full scale\n", rms);
        assert(rms < 0.95 && "the most feedback stays put");
    }

    {
        extras(55, 0, 0, 0);
        Run run(62, 55, 50, 100);
        unsigned seed = 7;
        auto energy = [&](int blocks, bool noise) {
            double e = 0;
            for (int b = 0; b < blocks; ++b) {
                int l[LA_FRAMES], r[LA_FRAMES];
                for (int k = 0; k < LA_FRAMES; ++k) { seed = seed * 1664525u + 1013904223u; l[k] = r[k] = noise ? (int)seed >> 3 : 0; }
                run.block(l, r);
                if (!noise) for (int k = 0; k < LA_FRAMES; ++k) e += (double)l[k] * l[k];
            }
            return e;
        };
        energy(1400, true);
        extras(55, 0, 0, 1);
        double first = energy(690, false);
        energy(5500, false);
        double later = energy(690, false);
        printf("spin on: the frozen tail after 1 s and after 9 s: %.2f of where it was\n", later / first);
        assert(later / first > 0.4 && later / first < 1.6 && "the frozen tail holds");
    }


    {
        extras(55, 0, 0, 0);
        Run run(62, 55, 50, 100);
        unsigned seed = 9;
        for (int b = 0; b < 700; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) { seed = seed * 1664525u + 1013904223u; l[k] = r[k] = (int)seed >> 3; }
            run.block(l, r);
        }
        run.on = 0;
        int heard = 0, stopped = -1;
        for (int b = 0; b < 30000 && stopped < 0; ++b) {
            int l[LA_FRAMES] = {0}, r[LA_FRAMES] = {0};
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) heard |= l[k] != 0;
            if (run.s->quiet >= (la_u32)LA_LINE) stopped = b;
        }
        printf("switched off: the echoes ring on (%s) and the work stops after %.1f s\n", heard ? "heard" : "silent", stopped * 64 / 44100.0);
        assert(heard && stopped > 0 && "the tail rings out, then the effect rests");
    }

    {
        extras(55, 0, 0, 0);
        Run run(62, 55, 60, 100);
        int d = la_delay(62, period_of(120)) >> 8, firsts[LA_MACHINES];
        for (int n = 0; n < LA_MACHINES; ++n) firsts[n] = -1;
        for (int b = 0; b < 3000; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = b < 4 ? (int)(sin(k * 0.3) * 1.5e9) : 0;
            run.block(l, r);
            for (int n = 0; n < LA_MACHINES; ++n)
                if (firsts[n] < 0 && la_act[PLACE][n] > 20) firsts[n] = b * LA_FRAMES;
        }
        printf("a hit wakes the washers in turn, %d samples apart:", d);
        for (int n = 0; n < LA_MACHINES; ++n) printf(" %d", firsts[n]);
        puts("");
        for (int n = 0; n < 4; ++n) assert(firsts[n] > 0 && abs(firsts[n] - (n + 1) * d) < 2048 && "each washer wakes one repeat after the last");
    }
    {
        extras(100, 0, 0, 0);
        Run run(75, 0, 80, 100);
        int d = la_delay(75, period_of(120)) >> 8, at[9] = {0};
        double best[9] = {0};
        for (int b = 0; b < 9 * d / LA_FRAMES + 40; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = (b == 0 && k == 0) ? 1 << 30 : 0;
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) {
                int n = b * LA_FRAMES + k, e = (n + d / 2) / d;
                if (e >= 1 && e <= 8 && fabs((double)l[k]) > best[e]) { best[e] = fabs((double)l[k]); at[e] = n; }
            }
        }
        printf("1/8 at 120 bpm: the repeats land, in samples off the beat:");
        for (int e = 1; e <= 8; ++e) printf(" %d", at[e] - e * d);
        puts("");
        for (int e = 1; e <= 8; ++e) assert(abs(at[e] - e * d) < 24 && "every repeat lands on the delay, not only the first");
    }

    for (double bpm : {120.0, 80.0, 60.0, 40.0}) {
        extras(55, 0, 0, 0);
        Run run(100, 0, 0, 100);
        run.bpm = bpm;
        int fl = -1, fr = -1;
        double pl = 0, pr = 0;
        for (int b = 0; b < 1400; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) l[k] = r[k] = (b == 0 && k == 0) ? 1 << 29 : 0;
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) {
                int n = b * LA_FRAMES + k;
                if (n > 8 && fabs((double)l[k]) > pl) { pl = fabs((double)l[k]); fl = n; }
                if (n > 8 && fabs((double)r[k]) > pr) { pr = fabs((double)r[k]); fr = n; }
            }
        }
        double want = 2 * 44100 * 60 / bpm;
        while (want > LA_LONGEST) want /= 2;
        printf("1/2 at %.0f bpm: left echo at %d, right at %d (%.0f expected)\n", bpm, fl, fr, want);
        assert(fabs(fl - want) < 4 && fabs(fr - want * 1.0078) < want * 0.002 + 4 && "slow tempos halve the time, and both sides stay together");
    }

    for (int rinse : {60, 100}) {
        extras(55, 0, 0, 0);
        Run run(20, 0, 0, rinse);
        int want = (LA_FREE_D[20] + 128) >> 8;
        double pk = 0;
        for (int b = 0; b < 200; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) { int n = b * LA_FRAMES + k; l[k] = r[k] = n < 200 ? (int)(sin(n * 0.2) * 0.5 * 2147483000.0) : 0; }
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) { int n = b * LA_FRAMES + k; if (n > want - 50 && n < want + 400) pk = fmax(pk, fabs((double)l[k])); }
        }
        double db = 20 * log10(pk / 2147483648.0);
        printf("rinse %d: a -6 dBFS hit comes back at %.1f dBFS\n", rinse, db);
        assert(db < -5.5 && "the echo is never louder than what went in");
    }

    for (int soak : {80, 88, 100})
        for (int temp : {0, 55, 100})
            for (int spin : {0, 1}) {
                extras(temp, 20, 0, spin);
                Run run(62, 100, soak, 100);
                unsigned seed = 3;
                for (int b = 0; b < 2000; ++b) {
                    int l[LA_FRAMES], r[LA_FRAMES];
                    for (int k = 0; k < LA_FRAMES; ++k) { seed = seed * 1664525u + 1013904223u; l[k] = r[k] = b < 300 ? (int)seed >> 3 : 0; }
                    run.block(l, r);
                }
                run.on = 0;
                int b = 0;
                for (; b < 20 * 44100 / LA_FRAMES && run.s->quiet < (la_u32)LA_LINE; ++b) {
                    int l[LA_FRAMES] = {0}, r[LA_FRAMES] = {0};
                    run.block(l, r);
                }
                printf("soak %d, temp %d, spin %d: switched off, rests after %.1f s\n", soak, temp, spin, b * LA_FRAMES / 44100.0);
                assert(run.s->quiet >= (la_u32)LA_LINE && "switched off, any tail rings out within 20 s");
            }

    {
        extras(55, 0, 0, 0, 100);
        Run run(20, 0, 60, 100);
        int d = (LA_FREE_D[20] + 128) >> 8;
        double side[4][2] = {};
        for (int b = 0; b < 400; ++b) {
            int l[LA_FRAMES], r[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k) { int n = b * LA_FRAMES + k; l[k] = r[k] = (n >= 3000 && n < 3100) ? (int)(sin(n * 0.3) * 1e9) : 0; }
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k) {
                int n = b * LA_FRAMES + k - 3000, e = (n + d / 2) / d - 1;
                if (n > d / 2 && e >= 0 && e < 4) { side[e][0] += (double)l[k] * l[k]; side[e][1] += (double)r[k] * r[k]; }
            }
        }
        printf("tumble 100: repeats left/right energy:");
        for (int e = 0; e < 4; ++e) printf(" %.2f", side[e][0] / (side[e][1] + 1));
        puts("");
        for (int e = 0; e < 3; ++e) assert(((side[e][0] > side[e][1] * 20) != (side[e + 1][0] > side[e + 1][1] * 20)) && "the repeats take turns");
        for (int e = 0; e < 4; ++e) assert((side[e][0] > side[e][1] * 20 || side[e][1] > side[e][0] * 20) && "each repeat sits on one side");
    }

    {
        Run run(66, 55, 50, 60);
        double ph = 0, p1 = 0, p2 = 0, rough[3] = {0, 0, 0};
        for (int b = 0, n = 0; n < 44100 * 7; ++b) {
            double t = (double)n / 44100;
            extras(55, 20, 0, t >= 3 && t < 6);
            int l[LA_FRAMES], r[LA_FRAMES], dry[LA_FRAMES];
            for (int k = 0; k < LA_FRAMES; ++k, ph += 2 * M_PI * 220 / 44100) dry[k] = l[k] = r[k] = (int)(sin(ph) * 1e9 * fmin(1, fmax(0, (44100 * 5 / 2 - n - k) / 882.0)));
            run.block(l, r);
            for (int k = 0; k < LA_FRAMES; ++k, ++n) {
                double w = (l[k] - (double)dry[k]) / 2147483648.0, j = fabs(w - 2 * p1 + p2);
                int when = n < 44100 * 5 / 2 ? 0 : n < 44100 * 6 ? 1 : 2;
                if (n > 44100 && j > rough[when]) rough[when] = j;
                p2 = p1; p1 = w;
            }
        }
        printf("spin: the sharpest step while playing %.4f, while frozen %.4f, letting go %.4f\n", rough[0], rough[1], rough[2]);
        assert(rough[1] < rough[0] * 2 && rough[2] < rough[0] * 5 && "spin freezes and lets go without clicks");
    }
    puts("laundromat: all checks passed");
}
