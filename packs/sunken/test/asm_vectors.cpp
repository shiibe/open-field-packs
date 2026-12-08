// Cases for asm_check.py from the C pn_pairs: the cosine table, then one line a case, the job and what C leaves.
#include "host.h"

static pn_u32 rnd() {
    static pn_u32 x = 0x2545f491u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return x;
}

int main() {
    for (int i = 0; i < 1024; ++i) printf("%d%c", PN_COS[i], i == 1023 ? '\n' : ' ');
    for (int t = 0; t < 120; ++t) {
        pn_u32 pairs = t < 4 ? (pn_u32)t : t % 3 == 0 ? (pn_u32)(PN_PARTS / 2) : rnd() % (PN_PARTS / 2 + 1);
        pn_u32 ph[PN_PARTS], st[PN_PARTS], amps[PN_PARTS / 2];
        int acc[PN_SLOW];
        for (pn_u32 p = 0; p < 2 * pairs; ++p) {
            ph[p] = t % 5 == 0 ? 0 : rnd();
            st[p] = t % 5 == 0 ? 0 : rnd() % PN_STEP_CUT;
        }
        for (pn_u32 q = 0; q < pairs; ++q) amps[q] = t % 5 == 0 ? (t % 10 ? 0x7fff7fffu : 0x80018001u) : rnd();
        for (int j = 0; j < PN_SLOW; ++j) acc[j] = t % 4 == 0 ? (int)rnd() : (int)(rnd() >> 4) - (1 << 27);
        printf("%u |", pairs);
        for (pn_u32 p = 0; p < 2 * pairs; ++p) printf(" %u %u", ph[p], st[p]);
        printf(" |");
        for (pn_u32 q = 0; q < pairs; ++q) printf(" %u", amps[q]);
        printf(" |");
        for (int j = 0; j < PN_SLOW; ++j) printf(" %d", acc[j]);
        PnJob job = {ph, st, amps, PN_COS, pairs};
        pn_pairs(acc, &job);
        printf(" |");
        for (int j = 0; j < PN_SLOW; ++j) printf(" %d", acc[j]);
        for (pn_u32 p = 0; p < 2 * pairs; ++p) printf(" %u", ph[p]);
        printf("\n");
    }
    return 0;
}
