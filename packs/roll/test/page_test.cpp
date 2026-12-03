#include "../roll.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern "C" const Op1fCard op1f_card_roll = {0};
static unsigned char fb[PAGE_H][PAGE_W][3];
static std::vector<std::string> said;
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned c) {
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i)
            if (i >= 0 && i < PAGE_W && j >= 0 && j < PAGE_H) { fb[j][i][0] = (c >> 8) & 0xf8; fb[j][i][1] = (c >> 3) & 0xfc; fb[j][i][2] = (c << 3) & 0xf8; }
}
extern "C" int op1f_paint_text(void*, int x, int y, const char* s, unsigned c, int scale) {
    if (x > -50) said.push_back(s);
    (void)y; (void)c;
    return ((int)strlen(s) * 6 - 1) * scale;
}
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned) { return 0; }
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*) { return 0; }
extern "C" void op1f_note_on(const Op1fCard*, unsigned, unsigned, unsigned) {}
extern "C" void op1f_note_off(const Op1fCard*, unsigned, unsigned) {}

static unsigned ms = 1000;
static void frame(unsigned step = 16) {
    said.clear();
    Op1fFrame f = {40, 0, ms += step, 0, 0, 0, 0, &op1f_card_roll, 0, (void*)1};
    roll_frame(&f);
}
static bool shows(const char* s) { for (auto& t : said) if (t == s) return true; return false; }
static void turn(int k, int n, int shift = 0) {
    Op1fInput e = {36, OP1F_TURN, (unsigned)k, n < 0 ? -1 : 1, 0, 0, (unsigned)shift, 1, nullptr, 0};
    for (int i = 0; i < (n < 0 ? -n : n); ++i) roll_input(&e);
    frame();
}
static void click(int k, int shift = 0) {
    Op1fInput e = {36, shift ? (unsigned)OP1F_DOWN_SHIFT : (unsigned)OP1F_DOWN, (unsigned)(CLICK_FIRST + k), 0, 0, 0, (unsigned)shift, 1, nullptr, 0};
    roll_input(&e);
    frame();
}
static void press(unsigned key, int shift = 0) {
    Op1fInput e = {36, shift ? (unsigned)OP1F_DOWN_SHIFT : (unsigned)OP1F_DOWN, key, 0, 0, 0, (unsigned)shift, 1, nullptr, 0};
    roll_input(&e);
    frame();
}
static void key(unsigned note) { Op1fKey e = {32, 0, OP1F_DOWN, note, 90, OP1F_FROM_KEYS}; roll_key(&e); }
static std::string length_of(int units) { char t[16]; length_text(t, units); return t; }
static void picture(const char* name) {
    FILE* o = fopen(name, "wb");
    fprintf(o, "P6 %d %d 255\n", PAGE_W, PAGE_H);
    fwrite(fb, 1, sizeof fb, o);
    fclose(o);
}

int main(int argc, char** argv) {
    roll_shown(0, OP1F_SHOWN_UP);
    frame();
    assert(shows("synth") && shows("1/16") && "the page says which instrument and the length");

    assert(length_of(1) == "1/32" && length_of(2) == "1/16" && length_of(4) == "1/8" && length_of(6) == "3/16");
    assert(length_of(32) == "1 bar" && length_of(40) == "1+1/4" && length_of(64) == "2 bars" && length_of(63) == "1+31/32");
    puts("lengths read 1/32, 1/16, 1/8, 3/16, 1 bar, 1+1/4, 2 bars, 1+31/32");

    key(60); key(64); key(67);
    frame(16);
    assert(ro_at(&pattern[0], 0, 60) >= 0 && ro_at(&pattern[0], 0, 64) >= 0 && ro_at(&pattern[0], 0, 67) >= 0 && st.step == 2 && "keys together make a chord");
    key(62); frame(200);
    key(64); frame(200);
    assert(ro_at(&pattern[0], 2, 62) >= 0 && ro_at(&pattern[0], 4, 64) >= 0 && st.step == 6 && "keys one by one step along");
    puts("keys: a chord on one step, then one note a step");

    turn(1, -10);
    assert(st.low == 48 && "the view starts on C3");
    turn(1, 30);
    assert(st.pitch == 84 && pclass(st.low) == 0 && st.pitch < st.low + ROWS && "past the top, the view moves an octave and starts on a C");
    turn(1, -32);
    assert(pclass(st.low) == 0 && st.pitch >= st.low && "past the bottom too");
    printf("the cursor at pitch %d shows from %d\n", st.pitch, st.low);

    turn(1, 60 - st.pitch);
    turn(0, 6 - st.step / 2);
    click(3);
    assert(shows("no note here") && !st.grab && "a grab on nothing says so");
    for (int i = 0; i < 100; ++i) frame(16);
    assert(!shows("no note here") && "and the word goes after a moment");
    for (int i = 0; i < RO_HISTORY + 1 && !shows("nothing to undo"); ++i) press(KEY_LEFT, 1);
    assert(shows("nothing to undo"));
    press(KEY_SPLIT);
    assert(shows("no note here"));
    press(KEY_DROP);
    assert(shows("nothing lifted"));
    puts("a grab, an undo, a split and a drop that do nothing each say so");

    key(60); frame(200);
    turn(0, -1);
    press(KEY_LIFT);
    assert(shows("lifted") && ro_count(&pattern[0]) == 0 && "a lift says it holds the bar");
    frame(); frame();
    assert(shows("lifted") && "until it is dropped");
    press(KEY_DROP);
    assert(!shows("lifted") && ro_count(&pattern[0]) == 1);
    puts("lifted shows until the drop");

    turn(0, 72);
    int far = st.step;
    click(2);
    Op1fTick t = {32, 0, OP1F_CLOCK_TAPE, 0, 0};
    for (int i = 0; i < 96 * 2; ++i) { t.pulse = i; roll_tick(&t); }
    frame();
    assert(st.follow && st.view == 0 && st.step >= st.view && st.step < st.view + UNITS_SHOWN && "follow takes the cursor along");
    printf("follow: the cursor went from step %d to %d, in view\n", far, st.step);
    roll_run(0, OP1F_RUN_STOP);
    t.clock = OP1F_CLOCK_OWN; roll_tick(&t);
    click(2);

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = ro_pack(i, 1, 30, 100);
    turn(1, 72 - st.pitch);
    click(0);
    assert(shows("full: 160 notes"));
    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    puts("a full pattern says so");

    roll_shown(1, OP1F_SHOWN_UP);
    frame();
    assert(shows("drum"));
    roll_shown(0, OP1F_SHOWN_UP);

    if (argc > 1) {
        ro_put(&pattern[0], 0, 8, 60, 100); ro_put(&pattern[0], 8, 4, 64, 60); ro_put(&pattern[0], 12, 2, 67, 30); ro_put(&pattern[0], 16, 16, 72, 127);
        ro_put(&pattern[0], 40, 6, 62, 90); ro_put(&pattern[0], 70, 4, 65, 80);
        turn(0, 1 - st.step / 2); turn(1, 60 - st.pitch);
        st.view = 0;
        frame();
        picture(argv[1]);
    }
    puts("ok: roll's page checks passed");
}
