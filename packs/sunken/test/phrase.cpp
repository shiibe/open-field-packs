#include "host.h"

struct Ev { double at, len; int note, vel; };
static const Ev SONG[] = {
    {0.0, 1.8, 48, 90}, {0.0, 1.8, 55, 80}, {0.0, 0.5, 64, 95}, {0.5, 0.5, 67, 80}, {1.0, 0.5, 72, 85}, {1.5, 0.5, 71, 75},
    {2.0, 1.8, 45, 90}, {2.0, 1.8, 52, 80}, {2.0, 0.5, 64, 90}, {2.5, 0.5, 69, 80}, {3.0, 0.9, 72, 85},
    {4.0, 1.8, 41, 90}, {4.0, 1.8, 48, 80}, {4.0, 0.5, 65, 90}, {4.5, 0.5, 69, 80}, {5.0, 0.5, 72, 85}, {5.5, 0.5, 76, 90},
    {6.0, 3.5, 43, 95}, {6.0, 3.5, 50, 85}, {6.0, 3.5, 59, 85}, {6.0, 3.5, 62, 90}, {6.0, 3.5, 67, 100},
};

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "phrase DATA OUT.wav [eight values]\n"); return 2; }
    std::vector<unsigned char> d = load(argv[1]);
    if (!pn_check(d.data(), (pn_u32)d.size())) { fprintf(stderr, "bad data\n"); return 1; }
    int val[PN_VALUES] = {0, 16, 8, 4, 0, 0, 0, 0, 0};
    for (int i = 0; i < 8 && 3 + i < argc; ++i) val[i] = atoi(argv[3 + i]);
    const int EVS = sizeof(SONG) / sizeof(SONG[0]), BLOCKS = (int)(12.0 * 88200 / 128);
    static PnVoice v[EVS];
    std::vector<short> pcm;
    for (int b = 0; b < BLOCKS; ++b) {
        long long mix[PN_FRAMES] = {0};
        for (int e = 0; e < EVS; ++e) {
            int start = (int)(SONG[e].at * 88200 / 128), stop = (int)((SONG[e].at + SONG[e].len) * 88200 / 128);
            if (b < start) continue;
            pn_u32 step = step_of(SONG[e].note);
            int out[PN_FRAMES];
            pn_render(v[e], d.data(), step, SONG[e].vel << 24, b == start, b == stop, val, out);
            for (int k = 0; k < PN_FRAMES; ++k) mix[k] += out[k] >> 16;
        }
        for (int k = 0; k < PN_FRAMES; ++k) { long long x = mix[k] / 2; pcm.push_back((short)(x > 32767 ? 32767 : x < -32768 ? -32768 : x)); }
    }
    write_wav(argv[2], pcm);
    return 0;
}
