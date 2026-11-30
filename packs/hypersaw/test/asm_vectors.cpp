// cases for asm_check.py, from the C the assembly replaces:
// svf f low band in[128] | low band out[128]
// saw t d r gl gr out[128] | phase out[128]
#include "../hypersaw_dsp.h"
#include <cstdio>

static unsigned seed = 777;
static unsigned rnd() { return seed = seed * 1664525u + 1013904223u; }

static void svf_case(int c) {
    int f = c < 100 ? HS_CUT[c] : HS_CUT[rnd() % 100];
    int scale = 1 << (rnd() % 21);
    int io[2 * HS_HALF];
    for (int k = 0; k < 2 * HS_HALF; ++k) {
        int r = (int)(rnd() >> 8) - (1 << 23);
        io[k] = (int)(((long long)r * scale) >> 12);
        if (rnd() % 50 == 0) io[k] = (rnd() & 1) ? 0x7fffffff : (int)0x80000000;
    }
    int state[2] = {(int)(rnd() >> 14) - (1 << 17), (int)(rnd() >> 16) - 32768};
    if (c % 7 == 0) state[0] = state[1] = 0;
    printf("svf %d %d %d", f, state[0], state[1]);
    for (int k = 0; k < 2 * HS_HALF; ++k) printf(" %d", io[k]);
    hs_svf_c(io, f, state);
    printf(" | %d %d", state[0], state[1]);
    for (int k = 0; k < 2 * HS_HALF; ++k) printf(" %d", io[k]);
    printf("\n");
}

static void saw_case(int c) {
    static const hs_u32 EDGES[] = {0, 1, 2, 255, 256, 257, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xfffffffeu, 0xffffffffu};
    hs_u32 d = c < 11 ? EDGES[c] : rnd() >> (rnd() % 32);
    hs_u32 phase = rnd(), d8 = d >> 8;
    HsJob job;
    job.t = (c & 3) == 1 ? 0u - d * 3u : phase;
    job.d = d;
    job.r = c % 9 == 0 ? rnd() : hs_recip30(d8 ? d8 : 1u);
    job.gl = c % 13 == 0 ? (int)rnd() : (int)(rnd() % 8192) - 4096;
    job.gr = c % 17 == 0 ? (int)rnd() : (int)(rnd() % 8192) - 4096;
    job.keep = &phase;
    int out[2 * HS_HALF];
    for (int k = 0; k < 2 * HS_HALF; ++k) out[k] = c % 5 == 0 ? (int)rnd() : (int)(rnd() % 200000000u) - 100000000;
    printf("saw %u %u %u %d %d", job.t, job.d, job.r, job.gl, job.gr);
    for (int k = 0; k < 2 * HS_HALF; ++k) printf(" %d", out[k]);
    hs_saw_c(out, &job);
    printf(" | %u", phase);
    for (int k = 0; k < 2 * HS_HALF; ++k) printf(" %d", out[k]);
    printf("\n");
}

int main() {
    for (int c = 0; c < 4000; ++c) svf_case(c);
    for (int c = 0; c < 4000; ++c) saw_case(c);
}
