#include "../soda_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

static sd_u32 step_of(double hz) { return (sd_u32)(hz / 88200.0 * 4294967296.0); }

static double peak_of(const int* b) {
    double p = 0;
    for (int k = 0; k < 2 * SD_FRAMES; ++k) p = fmax(p, fabs(b[k] / 2147483648.0));
    return p;
}

static void write_wav(const char* path, const std::vector<int16_t>& s) {
    FILE* f = fopen(path, "wb");
    uint32_t data = (uint32_t)s.size() * 2, rate = 88200, bytes = rate * 4, size = 36 + data;
    uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    uint32_t fmt = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&size, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f);
    fwrite(&bytes, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f); fwrite(s.data(), 2, s.size(), f);
    fclose(f);
}

// A chord held for `seconds`, its values turned by `turn` each block if given, written as a WAV.
static void render(const char* path, int* values, const double* hz, int notes, double seconds, void (*turn)(int*, int) = 0) {
    std::vector<int16_t> wav;
    int blocks = (int)(seconds * 88200 / SD_FRAMES), out[2 * SD_FRAMES];
    for (int b = 0; b < blocks; ++b) {
        if (turn) turn(values, b);
        double mix[2 * SD_FRAMES] = {};
        for (int n = 0; n < notes; ++n) {
            sd_render(n, values, step_of(hz[n]), b == 0 ? (SD_FRESH | SD_BEGINS) : 0, out);
            for (int k = 0; k < 2 * SD_FRAMES; ++k) mix[k] += out[k] / 2147483648.0 / 2;
        }
        for (int k = 0; k < 2 * SD_FRAMES; ++k) wav.push_back((int16_t)lrint(fmax(-1, fmin(1, mix[k])) * 32767));
    }
    write_wav(path, wav);
}

// RMS of the difference between neighbouring samples over RMS level, from `from` to `to` blocks: a rough brightness.
static double brightness(const int* values, double hz, int from = 100, int to = 400) {
    int out[2 * SD_FRAMES];
    sd_render(4, values, step_of(hz), SD_FRESH | SD_BEGINS, out);
    double sum = 0, level = 0;
    for (int b = 1; b < to; ++b) {
        sd_render(4, values, step_of(hz), 0, out);
        if (b < from) continue;
        for (int k = 2; k < 2 * SD_FRAMES; k += 2) {
            double d = (out[k] - (double)out[k - 2]) / 2147483648.0, x = out[k] / 2147483648.0;
            sum += d * d;
            level += x * x;
        }
    }
    return sqrt(sum / level);
}

static double level_at(const int* values, double hz, int at) {
    int out[2 * SD_FRAMES];
    double l = 0;
    sd_render(5, values, step_of(hz), SD_FRESH | SD_BEGINS, out);
    for (int b = 1; b <= at + 20; ++b) {
        sd_render(5, values, step_of(hz), 0, out);
        if (b >= at) for (int k = 0; k < 2 * SD_FRAMES; ++k) l = fmax(l, fabs(out[k] / 2147483648.0));
    }
    return l;
}

static void sweep_flavour(int* v, int b) { v[SD_FLAVOUR] = b < 100 ? 0 : b > 1300 ? 100 : (b - 100) / 12; }

int main() {
    int values[8] = {20, 45, 55, 30, 25, 35, 30, 25};
    int out[2 * SD_FRAMES];

    sd_render(0, values, step_of(440), SD_FRESH, out);
    assert(peak_of(out) == 0 && "silent before BEGINS");

    sd_render(0, values, step_of(440), SD_BEGINS, out);
    double p = 0;
    for (int b = 0; b < 300; ++b) { sd_render(0, values, step_of(440), 0, out); p = fmax(p, peak_of(out)); }
    printf("one note, default values: peak %.3f\n", p);
    assert(p > 0.1 && p < 1.0 && "audible and not pinned at full scale");

    int extremes[4][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {100, 100, 100, 100, 100, 100, 100, 100},
                          {0, 100, 100, 0, 100, 0, 100, 100}, {50, 100, 0, 100, 0, 100, 0, 0}};
    double notes[5] = {8.18, 55, 440, 8372, 12543};
    for (auto& e : extremes)
        for (double hz : notes) {
            sd_render(1, e, step_of(hz), SD_FRESH | SD_BEGINS, out);
            for (int b = 0; b < 700; ++b) sd_render(1, e, step_of(hz), 0, out);
        }
    puts("extremes at 8 Hz to 12.5 kHz: no fault under the sanitizers");

    int square[8] = {0, 0, 80, 100, 0, 0, 0, 0}, saw[8] = {50, 0, 80, 100, 0, 0, 0, 0}, bell[8] = {100, 0, 80, 100, 0, 0, 0, 0};
    double bs = brightness(square, 220), bw = brightness(saw, 220), bb = brightness(bell, 220);
    printf("brightness at 220 Hz: square %.4f, saw %.4f, bell %.4f\n", bs, bw, bb);
    assert(fabs(bs - bw) > 0.002 && fabs(bw - bb) > 0.002 && "flavour changes the tone");

    int dark[8] = {0, 0, 10, 100, 0, 0, 0, 0}, open[8] = {0, 0, 100, 100, 0, 0, 0, 0};
    double bd = brightness(dark, 220), bo = brightness(open, 220);
    printf("sweet 10 vs 100: %.4f vs %.4f\n", bd, bo);
    assert(bo > bd * 1.2 && "sweet opens the filter");

    int pluck[8] = {0, 0, 60, 0, 0, 0, 0, 0}, pad[8] = {0, 0, 60, 100, 0, 0, 0, 0};
    double lp1 = level_at(pluck, 220, 700), lp2 = level_at(pad, 220, 700);
    printf("level after 1 s: pop 0 %.4f, pop 100 %.4f\n", lp1, lp2);
    assert(lp1 > 0.05 && lp2 > 0.05 && "the unit's envelope shapes the level, not pop");
    auto cut_at = [&](int* v, int blocks) {
        sd_render(5, v, step_of(220), SD_FRESH | SD_BEGINS, out);
        for (int b = 0; b < blocks; ++b) sd_render(5, v, step_of(220), 0, out);
        return sd_voices[5].cut >> 5;
    };
    int p0 = cut_at(pluck, 0), p1 = cut_at(pluck, 350), s0 = cut_at(pad, 0), s1 = cut_at(pad, 1400);
    printf("cutoff: pop 0 from %d Hz to %d at 0.5 s; pop 100 from %d Hz to %d at 2 s\n", p0, p1, s0, s1);
    assert(p1 < p0 / 4 && "pop 0 opens bright and closes");
    assert(s1 > s0 * 2 && "pop 100 opens slowly");
    {
        int hit[8] = {0, 100, 60, 0, 0, 0, 0, 100};
        sd_render(1, hit, step_of(220), SD_FRESH | SD_BEGINS, out, 10 << 24);
        int soft_cut = sd_voices[1].cut >> 5, soft_bloop = sd_voices[1].bloop, soft_fizz = sd_voices[1].fizz;
        sd_render(1, hit, step_of(220), SD_FRESH | SD_BEGINS, out, 127 << 24);
        printf("velocity 10 vs 127: cutoff %d vs %d Hz, drop %d vs %d cents, fizz %d vs %d\n", soft_cut, sd_voices[1].cut >> 5,
               soft_bloop >> 8, sd_voices[1].bloop >> 8, soft_fizz, sd_voices[1].fizz);
        assert((sd_voices[1].cut >> 5) > soft_cut && sd_voices[1].bloop > soft_bloop && sd_voices[1].fizz > soft_fizz && "a harder note is brighter");
    }

    for (int x = -70000; x <= 70000; x += 7) {
        int y = sd_soft15(x), z = sd_soft15(x + 7);
        assert(y >= -32767 && y <= 32767 && z >= y && "the soft limit stays in range and never turns back");
        if (x > -24576 && x < 24576) assert(y == x && "below 3/4 of full scale nothing changes");
    }
    puts("the soft limit is straight below 3/4 of full scale and reaches it smoothly");

    {
        sd_u32 st = step_of(440);
        double up = sd_bend(st, 1200) / (double)st, same = sd_bend(st, 0) / (double)st, down = sd_bend(st, -1200) / (double)st, cent = sd_bend(st, 1) / (double)st;
        printf("bend: +1200 x%.4f, 0 x%.4f, -1200 x%.4f, +1 cent x%.5f\n", up, same, down, cent);
        assert(fabs(up - 2) < 0.002 && fabs(same - 1) < 0.002 && fabs(down - 0.5) < 0.002 && cent > 1.0003 && cent < 1.0009);
        int drop[8] = {0, 100, 0, 100, 0, 0, 0, 0};
        sd_render(3, drop, st, SD_FRESH | SD_BEGINS, out);
        int at[3];
        for (int b = 0; b < 42; ++b) {
            if (b == 0) at[0] = sd_voices[3].bloop >> 8;
            if (b == 14) at[1] = sd_voices[3].bloop >> 8;
            sd_render(3, drop, st, 0, out);
        }
        at[2] = sd_voices[3].bloop >> 8;
        printf("bloop 100: %d cents at the start, %d at 20 ms, %d at 60 ms\n", at[0], at[1], at[2]);
        assert(at[0] > 1000 && at[1] > 60 && at[1] < 200 && at[2] <= 1 && "the opening drop falls to a cent in 60 ms");
    }

    // flavour turned while a note is held: the voice follows it, without a jump
    {
        int v[8] = {0, 0, 70, 100, 0, 0, 0, 0}, prev = 0;
        double worst = 0, before = 0, after = 0, lb = 0, la = 0;
        sd_render(2, v, step_of(220), SD_FRESH | SD_BEGINS, out);
        prev = out[2 * SD_FRAMES - 2];
        for (int b = 1; b < 1500; ++b) {
            sweep_flavour(v, b);
            sd_render(2, v, step_of(220), 0, out);
            double e = 0;
            for (int k = 0; k < 2 * SD_FRAMES; k += 2) {
                worst = fmax(worst, fabs((out[k] - (double)prev) / 2147483648.0));
                prev = out[k];
                if (k) e += pow((out[k] - (double)out[k - 2]) / 2147483648.0, 2);
            }
            double lv = 0;
            for (int k = 0; k < 2 * SD_FRAMES; k += 2) lv += pow(out[k] / 2147483648.0, 2);
            if (b > 50 && b < 90) { before += e; lb += lv; }
            if (b > 1400 && b < 1440) { after += e; la += lv; }
        }
        before = sqrt(before / lb);
        after = sqrt(after / la);
        printf("flavour 0 -> 100 on a held note: largest step %.4f, brightness at 0 %.4f, at 100 %.4f\n", worst, before, after);
        assert(worst < 0.2 && "no click as it turns");
        assert(after < before * 0.6 && "a held note follows flavour from square to bell");
    }

    // a voice struck again while it rings goes on from where it was
    for (int flavour = 0; flavour <= 100; flavour += 50) {
        int v[8] = {flavour, 45, 55, 30, 25, 35, 30, 0};
        sd_render(4, v, step_of(220), SD_FRESH | SD_BEGINS, out);
        for (int b = 0; b < 300; ++b) sd_render(4, v, step_of(220), 0, out);
        int last = out[2 * SD_FRAMES - 2];
        sd_render(4, v, step_of(220), SD_BEGINS, out);
        double jump = fabs((out[0] - (double)last) / 2147483648.0);
        printf("flavour %d struck again while it rings: a step of %.3f\n", flavour, jump);
        assert(jump < 0.08 && "no click when a ringing voice is struck again");
    }

    double chord[4] = {261.63, 329.63, 392.0, 493.88};
    render("ramune_pluck.wav", (int[8]){15, 55, 60, 18, 20, 10, 25, 35}, chord, 4, 2.0);
    render("future_bass_chord.wav", (int[8]){45, 20, 50, 55, 60, 25, 35, 15}, chord, 4, 2.5);
    render("bell_lead.wav", (int[8]){90, 30, 70, 40, 10, 45, 10, 20}, chord + 3, 1, 2.0);
    render("flavour_sweep.wav", (int[8]){0, 20, 60, 100, 30, 0, 20, 0}, chord, 1, 4.0, sweep_flavour);
    puts("wrote ramune_pluck.wav, future_bass_chord.wav, bell_lead.wav, flavour_sweep.wav");
    puts("soda: all checks passed");
}
