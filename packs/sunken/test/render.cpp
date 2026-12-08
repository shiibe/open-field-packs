#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../sunken_core.h"

extern "C" void pn_pairs(int* acc, const PnJob* job) {
    for (pn_u32 q = 0; q < job->pairs; ++q) {
        pn_u32 a = job->ph[2 * q], b = job->ph[2 * q + 1], sa = job->st[2 * q], sb = job->st[2 * q + 1], g = job->amps[q];
        int ga = (short)(g & 0xffffu), gb = (short)(g >> 16);
        for (int j = 0; j < PN_SLOW; ++j) {
            long long m = (long long)job->tab[a >> 22] * ga + (long long)job->tab[b >> 22] * gb;
            if (m > 0x7fffffffLL) m = 0x7fffffffLL;
            if (m < -0x80000000LL) m = -0x80000000LL;
            acc[j] += (int)m;
            a += sa; b += sb;
        }
        job->ph[2 * q] = a; job->ph[2 * q + 1] = b;
    }
}

int main(int argc, char** argv) {
    if (argc < 6) { fprintf(stderr, "render DATA OUT.wav MIDI_NOTE VELOCITY SECONDS [HELD_SECONDS [eight values]]\n"); return 2; }
    FILE* f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    std::vector<unsigned char> d(n); fread(d.data(), 1, n, f); fclose(f);
    if (!pn_check(d.data(), (pn_u32)n)) { fprintf(stderr, "bad data\n"); return 1; }
    int note = atoi(argv[3]), vel = atoi(argv[4]); double secs = atof(argv[5]);
    double held = argc > 6 ? atof(argv[6]) : secs;
    int val[PN_VALUES] = {0, 16, 8, 4, 0, 0, 0, 0, 0};
    for (int i = 0; i < 8 && 7 + i < argc; ++i) val[i] = atoi(argv[7 + i]);
    pn_u32 step = (pn_u32)llround(440.0 * pow(2, (note - 69) / 12.0) / 88200.0 * 4294967296.0);
    static PnVoice v;
    int blocks = (int)(secs * 88200 / 128);
    std::vector<short> pcm;
    for (int b = 0; b < blocks; ++b) {
        int out[PN_FRAMES];
        pn_render(v, d.data(), step, vel << 24, b == 0, b == (int)(held * 88200 / 128), val, out);
        for (int k = 0; k < PN_FRAMES; ++k) pcm.push_back((short)(out[k] >> 16));
    }
    FILE* o = fopen(argv[2], "wb");
    unsigned dl = pcm.size() * 2, rl = 36 + dl, sr = 88200, br = sr * 2; unsigned short fmt[] = {1, 1}, ba[] = {2, 16};
    fwrite("RIFF", 1, 4, o); fwrite(&rl, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); unsigned l16 = 16; fwrite(&l16, 4, 1, o);
    fwrite(fmt, 2, 2, o); fwrite(&sr, 4, 1, o); fwrite(&br, 4, 1, o); fwrite(ba, 2, 2, o); fwrite("data", 1, 4, o); fwrite(&dl, 4, 1, o);
    fwrite(pcm.data(), 2, pcm.size(), o); fclose(o);
    return 0;
}
