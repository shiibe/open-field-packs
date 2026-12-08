#include "../sf2go_dsp.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static std::vector<unsigned char> load(const char* path) {
    std::vector<unsigned char> b;
    FILE* f = fopen(path, "rb");
    if (!f) return b;
    fseek(f, 0, SEEK_END);
    b.resize(ftell(f));
    fseek(f, 0, SEEK_SET);
    fread(b.data(), 1, b.size(), f);
    fclose(f);
    return b;
}

static sg_u32 step_of(int note) { return (sg_u32)(440.0 * pow(2.0, (note - 69) / 12.0) / 88200.0 * 4294967296.0); }

static void write_wav(const char* path, const std::vector<int16_t>& s) {
    FILE* f = fopen(path, "wb");
    uint32_t data = (uint32_t)s.size() * 2, rate = 88200, bytes = rate * 4, size = 36 + data, fmt = 16;
    uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&size, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f);
    fwrite(&bytes, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f); fwrite(s.data(), 2, s.size(), f);
    fclose(f);
}

static std::vector<unsigned char> table(1 << 20);

typedef std::vector<unsigned char> Bytes;
static void le(Bytes& b, unsigned v, int n) { for (int i = 0; i < n; ++i) b.push_back(i < 4 ? (unsigned char)(v >> (8 * i)) : 0); }
static void name(Bytes& b, const char* s) { for (int i = 0; i < 20; ++i) b.push_back(i < (int)strlen(s) ? (unsigned char)s[i] : 0); }
static Bytes chunk(const char* id, const Bytes& body) {
    Bytes b(id, id + 4);
    le(b, (unsigned)body.size(), 4);
    b.insert(b.end(), body.begin(), body.end());
    if (body.size() & 1) b.push_back(0);
    return b;
}
static Bytes list(const char* type, const Bytes& body) { Bytes b(type, type + 4); b.insert(b.end(), body.begin(), body.end()); return chunk("LIST", b); }
static Bytes join(std::initializer_list<Bytes> parts) { Bytes b; for (const Bytes& p : parts) b.insert(b.end(), p.begin(), p.end()); return b; }

// One preset, one instrument, one looped sample at middle C.
static Bytes tiny(std::vector<short> smp, unsigned rate = 44100, unsigned bank = 0, bool empty_bag = false) {
    Bytes smpl, phdr, pbag, pgen, inst, ibag, igen, shdr, none(10, 0);
    for (short x : smp) le(smpl, (unsigned short)x, 2);
    smpl.resize(smpl.size() + 92, 0);
    name(phdr, "p"); le(phdr, 0, 2); le(phdr, bank, 2); le(phdr, 0, 2); le(phdr, 0, 12);
    name(phdr, "EOP"); le(phdr, 0, 4); le(phdr, empty_bag ? 65535 : 1, 2); le(phdr, 0, 12);
    if (!empty_bag) { le(pbag, 0, 4); le(pbag, 1, 4); }
    le(pgen, 41, 2); le(pgen, 0, 2); le(pgen, 0, 4);
    name(inst, "i"); le(inst, 0, 2); name(inst, "EOI"); le(inst, 1, 2);
    le(ibag, 0, 4); le(ibag, 3, 4);
    le(igen, 54, 2); le(igen, 1, 2); le(igen, 58, 2); le(igen, 60, 2); le(igen, 53, 2); le(igen, 0, 2); le(igen, 0, 4);
    unsigned n = (unsigned)smp.size();
    name(shdr, "s"); le(shdr, 0, 4); le(shdr, n, 4); le(shdr, 1, 4); le(shdr, n - 1, 4); le(shdr, rate, 4); le(shdr, 60, 1); le(shdr, 0, 1); le(shdr, 0, 2); le(shdr, 1, 2);
    name(shdr, "EOS"); le(shdr, 0, 26);
    Bytes body = join({Bytes{'s', 'f', 'b', 'k'}, list("sdta", chunk("smpl", smpl)),
        list("pdta", join({chunk("phdr", phdr), chunk("pbag", pbag), chunk("pmod", none), chunk("pgen", pgen), chunk("inst", inst),
            chunk("ibag", ibag), chunk("imod", none), chunk("igen", igen), chunk("shdr", shdr)}))});
    return chunk("RIFF", body);
}

static int parse_exact(SgFont* f, const Bytes& file) {
    static Bytes exact;
    exact = file;
    return sg_parse(f, exact.data(), (sg_u32)exact.size(), table.data(), (sg_u32)table.size());
}

static void edge_cases() {
    SgFont f = {};
    assert(parse_exact(&f, tiny(std::vector<short>(100, 1000))));

    Bytes riff = tiny(std::vector<short>(100, 1000));
    riff[4] = riff[5] = riff[6] = riff[7] = 0;
    for (size_t i = 0; i + 4 <= riff.size(); ++i) if (!memcmp(&riff[i], "pdta", 4)) riff[i] = 'x';
    assert(!parse_exact(&f, riff));

    assert(!parse_exact(&f, tiny(std::vector<short>(100, 1000), 44100, 0, true)));

    assert(parse_exact(&f, tiny(std::vector<short>(100, 1000), 44100, 200)));
    assert(f.banks == 1 && f.bank[0] == SG_KITS && sg_preset_of(&f, SG_KITS, 0) == 0);

    std::vector<short> square;
    for (int i = 0; i < 100; ++i) square.push_back(i & 1 ? -32768 : 32767);
    assert(parse_exact(&f, tiny(square, 88200)));
    sg_font = &f;
    sg_number = 1;
    for (int tone : {100, 60}) {
        int vals[8] = {0, 0, tone, 100, 0, 50, 0, 100};
        SgVoice v = {};
        int out[2 * SG_FRAMES];
        for (int b = 0; b < 40; ++b) sg_render(&v, vals, sg_pick(&f, vals), 0x1458e8f6u, b ? 0 : (SG_FRESH | SG_BEGINS), 127u << 24, out);
    }
    sg_font = 0;
    printf("edge cases: short RIFF size, empty bag, bank 200, full-scale square at +12 dB\n");
}

static void play(std::vector<int16_t>& wav, int* values, int note, double seconds, double held) {
    SgVoice v = {};
    int out[2 * SG_FRAMES];
    int blocks = (int)(seconds * 88200 / SG_FRAMES), up = (int)(held * 88200 / SG_FRAMES);
    for (int b = 0; b < blocks; ++b) {
        sg_u32 ev = b == 0 ? (SG_FRESH | SG_BEGINS) : b == up ? SG_ENDS : 0;
        sg_render(&v, values, sg_pick(sg_font, values), step_of(note), ev, 100u << 24, out);
        for (int k = 0; k < 2 * SG_FRAMES; ++k) wav.push_back((int16_t)(out[k] >> 16));
    }
}

static double pitch_of(int* values, int note) {
    SgVoice v = {};
    int out[2 * SG_FRAMES];
    std::vector<double> x;
    for (int b = 0; b < 200; ++b) {
        sg_render(&v, values, sg_pick(sg_font, values), step_of(note), b == 0 ? (SG_FRESH | SG_BEGINS) : 0, 100u << 24, out);
        for (int k = 0; k < SG_FRAMES; ++k) x.push_back(out[2 * k] + (double)out[2 * k + 1]);
    }
    double expect = 88200 / (440.0 * pow(2.0, (note - 69) / 12.0)), best = -1e300;
    int lag = 0;
    for (int L = (int)(expect * 0.8); L <= (int)(expect * 1.25); ++L) {
        double c = 0;
        for (size_t i = 2000; i + L < x.size() && i < 12000; ++i) c += x[i] * x[i + L];
        if (c > best) { best = c; lag = L; }
    }
    return 1200 * log2(expect / lag);
}

int main(int argc, char** argv) {
    assert(sg_note_of(step_of(69)) == 69 && sg_note_of(step_of(0)) == 0 && sg_note_of(step_of(127)) == 127);
    for (int n = 0; n < 128; ++n) assert(sg_note_of(step_of(n)) == (sg_u32)n);
    edge_cases();

    for (int i = 1; i < argc; ++i) {
        std::vector<unsigned char> file = load(argv[i]);
        SgFont* f = new SgFont();
        int ok = sg_parse(f, file.data(), (sg_u32)file.size(), table.data(), (sg_u32)table.size());
        printf("%s: ok %d, %u presets, %u zones, %u banks, %u samples\n", argv[i], ok, f->presets, f->zones, f->banks, f->samples);
        if (!ok) continue;
        sg_font = f;
        sg_number = 1;
        int values[8] = {0, 0, 100, 50, 0, 50, 0, 0};
        int worst = 0;
        for (int prog : {0, 24, 40, 56, 73, 80}) {
            values[SG_SOUND] = prog;
            for (int note : {48, 60, 72}) {
                double c = pitch_of(values, note);
                if (getenv("SG_PITCH")) printf("    prog %d note %d: %+.1f cents\n", prog, note, c);
                if (fabs(c) > fabs((double)worst)) worst = (int)c;
            }
        }
        printf("  worst pitch error over 18 notes: %d cents\n", worst);

        std::vector<int16_t> wav;
        for (int prog : {0, 4, 16, 24, 29, 33, 40, 48, 56, 61, 65, 73, 80, 81, 88, 104}) {
            values[SG_SOUND] = prog;
            for (int note : {48, 55, 60, 64, 67, 72}) play(wav, values, note, 0.35, 0.3);
        }
        values[SG_SOUND] = 0; values[SG_BANK] = SG_KITS;
        for (int bar = 0; bar < 2; ++bar)
            for (int note : {36, 42, 38, 42, 36, 36, 38, 46}) play(wav, values, note, 0.25, 0.2);
        values[SG_SOUND] = 80; values[SG_BANK] = 0; values[SG_BITS] = 60; values[SG_COPY] = 80; values[SG_TONE] = 60;
        for (int note : {60, 64, 67, 72}) play(wav, values, note, 0.4, 0.35);
        int loud[3];
        for (int k = 0; k < 3; ++k) {
            std::vector<int16_t> one;
            values[SG_SOUND] = 0; values[SG_BITS] = 0; values[SG_COPY] = 0; values[SG_TONE] = 100; values[SG_GAIN] = k * 50;
            play(one, values, 60, 0.2, 0.2);
            loud[k] = 0;
            for (int16_t s : one) loud[k] = abs(s) > loud[k] ? abs(s) : loud[k];
        }
        values[SG_GAIN] = 50;
        printf("  gain 0/50/100 peaks: %d %d %d\n", loud[0], loud[1], loud[2]);
        if (!(loud[0] * 3 < loud[1] && loud[1] < loud[2])) { printf("  gain does not scale\n"); return 1; }
        char name[256];
        snprintf(name, sizeof name, "demo_%d.wav", i);
        write_wav(name, wav);
        int peak = 0;
        for (int16_t s : wav) peak = abs(s) > peak ? abs(s) : peak;
        printf("  wrote %s, peak %d\n", name, peak);

        srand(7);
        for (int t = 0; t < 300; ++t) {
            std::vector<unsigned char> bad = file;
            size_t from = 4 + (size_t)rand() % (bad.size() - 4), n = 1 + rand() % 64;
            if (t % 3 == 0) from = bad.size() - 1 - (size_t)rand() % (bad.size() < 4096 ? bad.size() - 13 : 4096);
            for (size_t k = 0; k < n && from + k < bad.size(); ++k) bad[from + k] = (unsigned char)rand();
            if (t % 5 == 0) bad.resize(12 + (size_t)rand() % (bad.size() - 12));
            SgFont g = {};
            if (sg_parse(&g, bad.data(), (sg_u32)bad.size(), table.data(), (sg_u32)table.size())) {
                for (sg_u32 z = 0; z < g.zones; ++z) assert(g.zone[z].start < g.zone[z].end && g.zone[z].end <= g.samples);
                sg_font = &g;
                SgVoice v = {};
                int out[2 * SG_FRAMES], vals[8] = {0, 0, 100, 50, 0, 0, 50, 50};
                for (int b = 0; b < 50; ++b) sg_render(&v, vals, sg_pick(sg_font, vals), step_of(60 + t % 30), b == 0 ? (SG_FRESH | SG_BEGINS) : 0, 100u << 24, out);
            }
        }
        sg_font = 0;
        printf("  300 damaged copies parsed and played\n");
        delete f;
    }
    return 0;
}
