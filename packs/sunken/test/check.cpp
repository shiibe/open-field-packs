#include <cassert>
#include <cstring>
#include "host.h"

static void play(const unsigned char* d, int voi) {
    int val[PN_VALUES] = {6, 16, 2, 0, 16, 16, 18, 14, voi};
    static PnVoice v;
    for (int note : {0, 21, 60, 108, 127})
        for (int b = 0; b < 200; ++b) {
            int out[PN_FRAMES];
            pn_render(v, d, step_of(note), 127 << 24, b == 0, b == 150, val, out);
            pn_voice_after(v, out);
        }
}

int main(int argc, char** argv) {
    std::vector<unsigned char> d = load(argc > 1 ? argv[1] : "../sunken.bin");
    assert(pn_check(d.data(), (pn_u32)d.size()));
    for (int voi = 0; voi < 4; ++voi) play(d.data(), voi);
    srand(3);
    int passed = 0, refused = 0;
    for (int t = 0; t < 400; ++t) {
        std::vector<unsigned char> bad = d;
        size_t from = (size_t)rand() % (t % 2 ? 1024 : bad.size()), n = 1 + rand() % 16;
        for (size_t k = 0; k < n && from + k < bad.size(); ++k) bad[from + k] = (unsigned char)rand();
        if (t % 7 == 0) bad.resize((bad.size() - (size_t)rand() % 4096) & ~(size_t)3);
        std::vector<unsigned char> exact(bad);
        if (!pn_check(exact.data(), (pn_u32)exact.size())) { ++refused; continue; }
        ++passed;
        play(exact.data(), t & 3);
    }
    assert(!pn_check(d.data(), 64) && refused > 0);
    printf("sunken.bin checked and played; of 400 damaged copies %d were refused and %d played\n", refused, passed);
    return 0;
}
