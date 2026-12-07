#include "../roll.cpp"
#include <cstdio>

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
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned) { return 0; }
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*) { return 0; }
extern "C" int op1f_note_on(const Op1fCard*, unsigned, unsigned, unsigned) { return 1; }
extern "C" void op1f_note_off(const Op1fCard*, unsigned, unsigned) {}
static unsigned ms = 1000;
extern "C" unsigned op1f_ms() { return ms; }
extern "C" int op1f_list(const Op1fCard*, unsigned, char*, unsigned) { return 0; }
extern "C" int op1f_read(const Op1fCard*, unsigned, const char*, void*, unsigned) { return -1; }
extern "C" int op1f_write(const Op1fCard*, unsigned, const char*, const void*, unsigned) { return -1; }
extern "C" int op1f_remove(const Op1fCard*, unsigned, const char*) { return -1; }

static void frame() {
    Op1fFrame f = {40, 0, ms += 16, 0, 0, 0, 0, &op1f_card_roll, 0, (void*)1};
    roll_frame(&f);
}

int main(int argc, char** argv) {
    roll_shown(0, OP1F_SHOWN_UP);
    frame();
    static const int song[][4] = {
        {0, 6, 60, 100}, {8, 8, 67, 90}, {16, 4, 72, 110}, {20, 4, 71, 80}, {24, 8, 69, 95}, {32, 16, 64, 100},
        {48, 4, 67, 85}, {52, 4, 69, 90}, {56, 8, 62, 105}, {0, 16, 48, 70}, {16, 16, 53, 70}, {32, 16, 55, 70}, {48, 16, 50, 70},
        {36, 4, 76, 80}, {44, 4, 74, 80}, {12, 4, 64, 60}, {60, 4, 65, 60},
    };
    for (auto& n : song) ro_put(&pattern[0], n[0], n[1], n[2], n[3]);
    st.low = 48;
    st.pitch = 67;
    st.step = 8;
    st.len = 8;
    for (int i = 0; i < 4; ++i) frame();
    FILE* o = fopen(argc > 1 ? argv[1] : "page.ppm", "wb");
    fprintf(o, "P6 %d %d 255\n", PAGE_W, PAGE_H);
    fwrite(fb, 1, sizeof fb, o);
    fclose(o);
}
