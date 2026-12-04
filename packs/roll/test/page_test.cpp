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
extern "C" int op1f_note_on(const Op1fCard*, unsigned, unsigned, unsigned) { return 1; }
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
static int key(unsigned note, unsigned what = OP1F_DOWN, int k = 0) { Op1fKey e = {32, what, 0, k, note, what == OP1F_DOWN ? 90u : 0u, 0, OP1F_FROM_KEYS}; return roll_key(&e); }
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

    assert(length_of(1) == "1/32" && length_of(2) == "1/16" && length_of(4) == "2/16" && length_of(6) == "3/16" && length_of(8) == "4/16");
    assert(length_of(32) == "1 bar" && length_of(40) == "1+4/16" && length_of(64) == "2 bars" && length_of(63) == "1+31/32");
    puts("lengths count in the grid's steps: 1/32, 1/16, 2/16, 3/16, 4/16, 1 bar, 1+4/16, 2 bars, 1+31/32");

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

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    st.grid = 1; st.len = 2; st.vel = 100; st.zoom = 0;
    turn(0, -st.step / 2); turn(1, 60 - st.pitch);
    click(0);
    int a = ro_at(&pattern[0], 0, 60);
    turn(2, 3); turn(3, -5);
    assert(ro_len(pattern[0].note[a]) == 2 && ro_vel(pattern[0].note[a]) == 100 && st.len == 8 && st.vel == 80 && "length and velocity leave an unchosen note alone");
    pattern[0].note[a] = ro_pack(0, 3, 60, 100);
    click(3); turn(2, 1); assert(ro_len(pattern[0].note[a]) == 4 && "an odd length goes onto the grid");
    turn(2, -1); assert(ro_len(pattern[0].note[a]) == 2);
    turn(2, -1); assert(ro_len(pattern[0].note[a]) == 2 && "no shorter than a grid step");
    pattern[0].note[a] = ro_pack(0, 2, 60, 100);
    ro_let_all_go(&st.sel);
    puts("length and velocity set the next note, not the one under the cursor");

    turn(0, 4); turn(1, 4); click(0);
    int b = ro_at(&pattern[0], 8, 64);
    turn(0, -4); turn(1, -4);
    click(3);
    turn(0, 4); turn(1, 4);
    click(3);
    assert(st.sel.count == 2 && !st.grab && shows("2 chosen") && "red chooses notes one by one");
    turn(2, 1);
    assert(ro_len(pattern[0].note[a]) == 4 && ro_len(pattern[0].note[b]) == 10 && "length changes every chosen note");
    click(3);
    assert(st.grab && shows("grab") && "red on a chosen note picks them all up");
    turn(0, 2); turn(1, 1);
    click(1);
    assert(!st.grab && st.sel.count == 2 && ro_at(&pattern[0], 4, 61) >= 0 && ro_at(&pattern[0], 12, 65) >= 0 && "they move together, and stay chosen once put down");
    turn(0, 8);
    click(3);
    assert(st.sel.count == 0 && "red on empty space lets them go");
    puts("choose two, change both, pick up, move, put down, let go");

    turn(0, -st.step / 2);
    click(3, 1);
    assert(st.sel.count == 2 && "shift red chooses the bar");
    turn(0, 16); click(0); turn(0, -16);
    click(3, 1);
    assert(st.sel.count == 3 && "again, every note");
    click(3);
    turn(0, 2); turn(1, 61 - st.pitch);
    click(3);
    assert(st.sel.count == 1);
    press(KEY_LIFT);
    assert(ro_count(&pattern[0]) == 2 && st.sel.count == 0 && shows("lifted") && "lift takes just the chosen notes");
    turn(0, 20 - st.step / 2);
    press(KEY_DROP);
    assert(ro_count(&pattern[0]) == 3 && ro_at(&pattern[0], 40, 61) >= 0 && "and drop puts them at the cursor");
    puts("shift red: the bar, then all; lift and drop the chosen notes");

    turn(1, 1, 1);
    { said.clear(); Op1fFrame f = {40, 0, ms += 16, 0, 0, 1, 0, &op1f_card_roll, 0, (void*)1}; roll_frame(&f); }
    assert(st.zoom == 1 && shows("zoom") && shows("4 bars") && "shift ochre zooms out");
    turn(1, 5, 1);
    assert(st.zoom == 2 && st.view == 0);
    turn(1, -2, 1);
    assert(st.zoom == 0);
    puts("zoom: 2, 4 and 8 bars");

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    history[0].nu = history[0].nr = 0;
    st.grid = 1;
    Op1fTick r = {32, 0, OP1F_CLOCK_TAPE, 0, 0};
    for (int i = 0; i < 50; ++i) { r.pulse = i; roll_tick(&r); }
    assert(key(62, OP1F_DOWN, 3) == 1 && "while the tape runs, roll takes the key");
    for (int i = 50; i < 50 + 40; ++i) { r.pulse = i; roll_tick(&r); }
    key(62, OP1F_UP, 3);
    frame();
    assert(ro_at(&pattern[0], 4, 62) >= 0 && ro_len(pattern[0].note[ro_at(&pattern[0], 4, 62)]) == 4 && "pulse 50 lands on step 4, held 40 pulses is 1/8");
    for (int i = 90; i < 100; ++i) { r.pulse = i; roll_tick(&r); }
    key(65, OP1F_DOWN, 5); key(65, OP1F_UP, 5);
    frame();
    assert(ro_at(&pattern[0], 8, 65) >= 0 && ro_len(pattern[0].note[ro_at(&pattern[0], 8, 65)]) == 2 && "a tap is a grid step long");
    roll_run(0, OP1F_RUN_STOP);
    r.clock = OP1F_CLOCK_OWN; roll_tick(&r);
    frame();
    assert(!st.take && ro_count(&pattern[0]) == 2);
    press(KEY_LEFT, 1);
    assert(ro_count(&pattern[0]) == 0 && "the take undoes in one go");
    assert(key(60) == 0 && "with the tape stopped, keys step in and still sound as usual");
    frame();
    puts("recording: notes at the playhead, snapped to the grid, held lengths, one undo a take");

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    history[0].nu = history[0].nr = 0;
    press(KEY_ARM);
    assert(own[0] == OWN_COUNT && shows("count-in") && shows("4") && "arming counts in a bar");
    Op1fTick o = {32, 0, OP1F_CLOCK_OWN, 0, 0};
    for (int i = 0; i < COUNT_IN - 1; ++i) roll_tick(&o);
    frame();
    assert(!running[0] && shows("1") && key(60) == 0 && "the last beat of the count-in, and keys only sound");
    while (q_head != q_tail) q_head = q_head + 1;
    roll_tick(&o);
    assert(running[0] && own[0] == OWN_PLAY);
    for (int i = 0; i < 24; ++i) roll_tick(&o);
    assert(key(67, OP1F_DOWN, 7) == 1);
    for (int i = 0; i < 24; ++i) roll_tick(&o);
    key(67, OP1F_UP, 7);
    frame();
    assert(shows("rec") && ro_at(&pattern[0], 2, 67) >= 0 && "on roll's own clock, with the tape stopped, keys record");
    press(KEY_ARM);
    roll_tick(&o);
    frame();
    assert(!running[0] && own[0] == OWN_OFF && !st.take);
    press(KEY_LEFT, 1);
    assert(ro_count(&pattern[0]) == 0 && "and the take undoes in one go");
    puts("arm: a bar counted in, recording on roll's own clock, arm again to stop");
    press(KEY_ARM);
    for (int i = 0; i < COUNT_IN + 10; ++i) roll_tick(&o);
    frame();
    assert(running[0] && own[0] == OWN_PLAY);
    for (int i = 0; i < 12; ++i) frame(16);
    assert(!running[0] && own[0] == OWN_OFF && !shows("rec") && "when stop halts the clock, roll stops too");
    puts("stop: the clock halting stops roll's own recording");

    click_due = 0;
    press(KEY_ARM);
    roll_tick(&o);
    assert(click_due == 2 && "the count-in's first beat clicks, accented");
    static int lb[64], rb[64];
    Op1fBlock blk = {36, 3, 2, 64, lb, rb, 0, 0, 0};
    roll_process(&blk);
    assert(click_due == 0 && lb[0] == CLICK_LOUD && rb[0] == CLICK_LOUD && lb[CLICK_HIGH] < 0 && "a square, high, on both sides");
    for (int i = 0; i < 40; ++i) { for (int k = 0; k < 64; ++k) lb[k] = rb[k] = 0; roll_process(&blk); }
    assert(click_amp == 0 && "and it dies away");
    for (int i = 1; i < BEAT; ++i) roll_tick(&o);
    assert(click_due == 0);
    roll_tick(&o);
    assert(click_due == 1 && "the next beat clicks, not accented");
    for (int k = 0; k < 64; ++k) lb[k] = 0x7ff00000;
    roll_process(&blk);
    assert(lb[0] == 0x7fffffff && "held at full scale");
    press(KEY_ARM, 1);
    assert(!click_on && shows("click off"));
    click_due = 0;
    for (int i = 0; i < BEAT * 4; ++i) roll_tick(&o);
    assert(click_due == 0 && "click off: no clicks");
    press(KEY_ARM, 1);
    assert(click_on);
    press(KEY_ARM);
    roll_tick(&o);
    assert(own[0] == OWN_OFF && !running[0]);
    click_due = 0;
    Op1fTick tp = {32, 0, OP1F_CLOCK_TAPE, 0, 0};
    for (int i = 0; i < BEAT * 2; ++i) roll_tick(&tp);
    assert(click_due == 0 && "with the tape running, roll leaves the clicking to the unit's own metronome");
    roll_run(0, OP1F_RUN_STOP);
    tp.clock = OP1F_CLOCK_OWN; roll_tick(&tp);
    puts("the click: on the beats of the count-in and the take, accented, toggled with shift + metronome");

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
        if (argc > 2) {   // zoom_pics
            st.sel_h = 0; ro_hold(&st.sel, ro_at(&pattern[0], 8, 64)); ro_hold(&st.sel, ro_at(&pattern[0], 12, 67));
            ro_put(&pattern[0], 100, 40, 69, 100); pattern[0].bars = 5;
            turn(1, 1, 1); picture(argv[2]);
            turn(1, 1, 1); picture(argv[3]);
        }
    }
    puts("ok: roll's page checks passed");
}
