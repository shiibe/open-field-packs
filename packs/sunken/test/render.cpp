#include "host.h"

int main(int argc, char** argv) {
    if (argc < 6) { fprintf(stderr, "render DATA OUT.wav MIDI_NOTE VELOCITY SECONDS [HELD_SECONDS [eight values]]\n"); return 2; }
    std::vector<unsigned char> d = load(argv[1]);
    if (!pn_check(d.data(), (pn_u32)d.size())) { fprintf(stderr, "bad data\n"); return 1; }
    int note = atoi(argv[3]), vel = atoi(argv[4]); double secs = atof(argv[5]);
    double held = argc > 6 ? atof(argv[6]) : secs;
    int val[PN_VALUES] = {0, 16, 8, 4, 0, 0, 0, 0, 0};
    for (int i = 0; i < 8 && 7 + i < argc; ++i) val[i] = atoi(argv[7 + i]);
    pn_u32 step = step_of(note);
    static PnVoice v;
    int blocks = (int)(secs * 88200 / 128);
    std::vector<short> pcm;
    for (int b = 0; b < blocks; ++b) {
        int out[PN_FRAMES];
        pn_render(v, d.data(), step, vel << 24, b == 0, b == (int)(held * 88200 / 128), val, out);
        for (int k = 0; k < PN_FRAMES; ++k) pcm.push_back((short)(out[k] >> 16));
    }
    write_wav(argv[2], pcm);
    return 0;
}
