#include "../hypersaw_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

static hs_u32 step_of(double hz) { return (hs_u32)(hz / 88200.0 * 4294967296.0); }

static double peak_of(const int* b) {
    double p = 0;
    for (int k = 0; k < 2 * HS_FRAMES; ++k) p = fmax(p, fabs(b[k] / 2147483648.0));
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

static void render_chord(const char* path, const int* values, const double* hz, int notes, double seconds) {
    std::vector<int16_t> wav;
    int blocks = (int)(seconds * 88200 / HS_FRAMES);
    int out[2 * HS_FRAMES];
    for (int b = 0; b < blocks; ++b) {
        double mix[2 * HS_FRAMES] = {};
        for (int n = 0; n < notes; ++n) {
            hs_render(n, values, step_of(hz[n]), b == 0 ? (HS_FRESH | HS_BEGINS) : 0, out);
            for (int k = 0; k < 2 * HS_FRAMES; ++k) mix[k] += out[k] / 2147483648.0 / notes;
        }
        for (int k = 0; k < 2 * HS_FRAMES; ++k) wav.push_back((int16_t)lrint(fmax(-1, fmin(1, mix[k])) * 32767));
    }
    write_wav(path, wav);
}

// Mean absolute difference between neighbouring samples over half a second: a rough measure of brightness.
static double brightness(const int* values, double hz) {
    int out[2 * HS_FRAMES];
    hs_render(4, values, step_of(hz), HS_FRESH | HS_BEGINS, out);
    double sum = 0, level = 0;
    for (int b = 0; b < 345; ++b) {
        hs_render(4, values, step_of(hz), 0, out);
        for (int k = 2; k < 2 * HS_FRAMES; k += 2) {
            sum += fabs((out[k] - (double)out[k - 2]) / 2147483648.0);
            level += fabs(out[k] / 2147483648.0);
        }
    }
    return sum / level;
}

int main() {
    int values[8] = {45, 55, 60, 7, 20, 0, 100, 0};
    int out[2 * HS_FRAMES];

    hs_render(0, values, step_of(440), HS_FRESH, out);
    assert(peak_of(out) == 0 && "silent before BEGINS");

    hs_render(0, values, step_of(440), HS_BEGINS, out);
    double p = 0;
    for (int b = 0; b < 50; ++b) { hs_render(0, values, step_of(440), 0, out); p = fmax(p, peak_of(out)); }
    assert(p > 0.1 && p < 1.0 && "audible and not pinned at full scale");

    int extremes[4][8] = {{0, 0, 0, 1, 0, 0, 0, 0}, {100, 100, 100, 7, 100, 100, 100, 100},
                          {100, 0, 100, 7, 0, 0, 50, 100}, {100, 100, 100, 7, 100, 100, 0, 100}};
    double notes[5] = {8.18, 55, 440, 8372, 12543};
    for (auto& e : extremes)
        for (double hz : notes) {
            hs_render(1, e, step_of(hz), HS_FRESH | HS_BEGINS, out);
            for (int b = 0; b < 200; ++b) hs_render(1, e, step_of(hz), 0, out);
        }

    int open[8] = {45, 55, 60, 7, 0, 0, 100, 0}, dark[8] = {45, 55, 60, 7, 0, 0, 30, 0};
    double bo = brightness(open, 220), bd = brightness(dark, 220);
    printf("brightness: open %.4f, cutoff 30 %.4f\n", bo, bd);
    assert(bd < bo * 0.5 && "a low cutoff darkens the sound");

    int stacked[8] = {45, 55, 60, 7, 0, 0, 100, 100};
    double bs = brightness(stacked, 220);
    printf("brightness: stack 100 %.4f\n", bs);
    assert(bs > bo && "stack adds the octave above");

    double chord[3] = {261.63, 311.13, 392.0};
    render_chord("anthem_chord.wav", values, chord, 3, 3.0);
    int filtered[8] = {65, 60, 70, 7, 25, 5, 55, 60};
    render_chord("filtered_stack_chord.wav", filtered, chord, 3, 3.0);
    int one[8] = {0, 0, 0, 1, 0, 0, 100, 0};
    double a2[1] = {110};
    render_chord("one_saw.wav", one, a2, 1, 1.0);

    puts("ok: hypersaw dsp self-check passed, wrote anthem_chord.wav filtered_stack_chord.wav one_saw.wav");
    return 0;
}
