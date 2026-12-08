#include "../roll.cpp"
#include <cstdio>
#include <cstdlib>
#include <string>

typedef unsigned char u8;
enum { GLYPH_WIDE = 5, GLYPH_TALL = 7, ADVANCE = 6, FIRST_GLYPH = 0x20, LAST_GLYPH = 0x7e, GLYPHS = LAST_GLYPH - FIRST_GLYPH + 1 };
#include "font.h"

extern "C" const Op1fCard op1f_card_roll = {0};
static unsigned char fb[PAGE_H][PAGE_W][3];
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned c) {
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
            if (i >= 0 && i < PAGE_W && j >= 0 && j < PAGE_H) { fb[j][i][0] = (c >> 8) & 0xf8; fb[j][i][1] = (c >> 3) & 0xfc; fb[j][i][2] = (c << 3) & 0xf8; }
}
extern "C" int op1f_paint_text(void* canvas, int x, int y, const char* s, unsigned c, int scale) {
    int n = 0;
    for (; s[n]; ++n) {
        unsigned g = (unsigned char)s[n];
        if (g < FIRST_GLYPH || g > LAST_GLYPH) g = '?';
        for (int r = 0; r < GLYPH_TALL; ++r)
            for (int b = 0; b < GLYPH_WIDE; ++b)
                if (FONT[g - FIRST_GLYPH][r] & (0x10u >> b)) op1f_paint_box(canvas, x + (n * ADVANCE + b) * scale, y + r * scale, scale, scale, c);
    }
    return (n * ADVANCE - 1) * scale;
}
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" int op1f_page_hold(const Op1fCard*, unsigned) { return 1; }
extern "C" const unsigned op1f_hold_1 = 1;
extern "C" int op1f_paint_copy(void*, int, int, int, int, unsigned short*, int) { return 0; }
extern "C" void op1f_paint_block(void*, int, int, int, int, const unsigned short*, int, int) {}
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned) { return 0; }
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*) { return 0; }
extern "C" int op1f_note_on(const Op1fCard*, unsigned, unsigned, unsigned) { return 1; }
extern "C" void op1f_note_off(const Op1fCard*, unsigned, unsigned) {}
static unsigned ms = 1000;
extern "C" unsigned op1f_ms() { return ms; }
static const char LISTED[] = "drum 01.mid\0synth 01.mid\0synth 02.mid\0take.mid";
extern "C" int op1f_list(const Op1fCard*, unsigned, char* out, unsigned) { for (unsigned i = 0; i < sizeof LISTED; ++i) out[i] = LISTED[i]; return 4; }
extern "C" int op1f_read(const Op1fCard*, unsigned, const char*, void* out, unsigned) {   // every file holds the synth's pattern
    Memory* m = (Memory*)op1f_memory(0, 0);
    return ro_mid_write(&m->pat[0], (unsigned char*)out, 500000u, m->keys, m->room);
}
extern "C" int op1f_write(const Op1fCard*, unsigned, const char*, const void*, unsigned) { return -1; }
extern "C" int op1f_remove(const Op1fCard*, unsigned, const char*) { return -1; }
extern "C" void* op1f_memory(const Op1fCard*, unsigned) { static void* m = calloc(1, sizeof(Memory)); return m; }

static void frame() {
    Op1fFrame f = {40, 0, ms += 16, 0, 0, 0, 0, &op1f_card_roll, 0, (void*)1};
    roll_frame(&f);
}

static void picture(const char* name) {
    FILE* o = fopen(name, "wb");
    fprintf(o, "P6 %d %d 255\n", PAGE_W, PAGE_H);
    fwrite(fb, 1, sizeof fb, o);
    fclose(o);
}

int main(int argc, char** argv) {
    roll_shown(0, OP1F_SHOWN_UP);
    frame();
    static const int song[][5] = {
        {0, 12, 60, 100, 12}, {16, 16, 67, 90, 8}, {32, 8, 72, 110, 6}, {40, 8, 71, 80, 6}, {48, 16, 69, 95, 12}, {64, 32, 64, 100, 12},
        {96, 8, 67, 85, 4}, {104, 8, 69, 90, 6}, {112, 16, 62, 105, 10}, {0, 32, 48, 70, 12}, {32, 32, 53, 70, 9}, {64, 32, 55, 70, 12},
        {96, 32, 50, 70, 7}, {72, 8, 76, 80, 12}, {88, 8, 74, 80, 12}, {24, 8, 64, 60, 3}, {120, 8, 65, 60, 6},
    };
    RoPattern* p = &mem->pat[0];
    for (auto& n : song) ro_put(p, n[0], n[1], n[2], n[3], 0, n[4]);
    for (int k = 0; k < 32; ++k) ro_set_point(p, RO_LANE_GATE, k, 5 + (k >> 2));
    st.publish[0] = 1;
    st.low = 48;
    st.pitch = 67;
    st.step = 16;
    st.len = 16;
    st.gate = 8;
    put(st.name[0], 0, "synth 01.mid");
    for (int i = 0; i < 4; ++i) frame();
    picture(argc > 1 ? argv[1] : "page.ppm");
    if (argc > 2) {                                       // each page too, for a look
        for (int k = 0; k < PAGES; ++k) {
            st.page = k;
            ro_let_all_go(&st.sel);
            if (k == PAGE_SHAPE)                          // the shape page works on chosen notes: the first bar's
                for (int i = 0; i < RO_NOTES; ++i)
                    if (p->note[i].len && p->note[i].start < 64) ro_hold(&st.sel, i);
            if (k == PAGE_FILES) { list_files(); st.file = 1; st.look_dirty = 1; }
            for (int i = 0; i < 2; ++i) frame();
            picture((std::string(argv[2]) + PAGE_NAME[k] + ".ppm").c_str());
        }
        st.page = PAGE_ROLL;
        help_held = 1;
        for (int i = 0; i < 2; ++i) frame();
        picture((std::string(argv[2]) + "help.ppm").c_str());
        help_held = 0;
    }
}
