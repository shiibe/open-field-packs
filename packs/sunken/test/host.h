#pragma once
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

static std::vector<unsigned char> load(const char* path) {
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) return d;
    fseek(f, 0, SEEK_END);
    d.resize(ftell(f));
    fseek(f, 0, SEEK_SET);
    fread(d.data(), 1, d.size(), f);
    fclose(f);
    return d;
}

static pn_u32 step_of(int note) { return (pn_u32)llround(440.0 * pow(2, (note - 69) / 12.0) / 88200.0 * 4294967296.0); }

static void write_wav(const char* path, const std::vector<short>& pcm) {
    FILE* o = fopen(path, "wb");
    unsigned dl = pcm.size() * 2, rl = 36 + dl, sr = 88200, br = sr * 2, l16 = 16;
    unsigned short fmt[] = {1, 1}, ba[] = {2, 16};
    fwrite("RIFF", 1, 4, o); fwrite(&rl, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o); fwrite(&l16, 4, 1, o);
    fwrite(fmt, 2, 2, o); fwrite(&sr, 4, 1, o); fwrite(&br, 4, 1, o); fwrite(ba, 2, 2, o); fwrite("data", 1, 4, o); fwrite(&dl, 4, 1, o);
    fwrite(pcm.data(), 2, pcm.size(), o);
    fclose(o);
}
