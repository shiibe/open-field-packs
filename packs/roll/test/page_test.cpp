#include "../roll.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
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
static std::vector<int> ons, offs;
extern "C" int op1f_note_on(const Op1fCard*, unsigned n, unsigned, unsigned) { ons.push_back((int)n); return 1; }
extern "C" void op1f_note_off(const Op1fCard*, unsigned n, unsigned) { offs.push_back((int)n); }
static unsigned ms = 1000;
extern "C" unsigned op1f_ms() { return ms; }
static std::map<std::string, std::string> disk;
extern "C" int op1f_list(const Op1fCard*, unsigned, char* names, unsigned room) {
    unsigned at = 0; int n = 0;
    for (auto& f : disk) { if (at + f.first.size() + 1 > room) break; memcpy(names + at, f.first.c_str(), f.first.size() + 1); at += f.first.size() + 1; ++n; }
    return n;
}
extern "C" int op1f_read(const Op1fCard*, unsigned, const char* name, void* out, unsigned room) {
    auto f = disk.find(name);
    if (f == disk.end()) return -1;
    if (f->second.size() > room) return OP1F_TOO_LARGE;
    memcpy(out, f->second.data(), f->second.size());
    return (int)f->second.size();
}
extern "C" int op1f_write(const Op1fCard*, unsigned, const char* name, const void* data, unsigned bytes) { disk[name] = std::string((const char*)data, bytes); return (int)bytes; }
extern "C" int op1f_remove(const Op1fCard*, unsigned, const char* name) { return disk.erase(name) ? 0 : -1; }

static void frame(unsigned step = 16) {
    said.clear();
    Op1fFrame f = {40, 0, ms += step, 0, 0, 0, 0, &op1f_card_roll, 0, (void*)1};
    roll_frame(&f);
}
static unsigned counted;
static void tick(unsigned clock, int start = 0, unsigned skip = 0) {
    if (start) counted = 0;
    counted += skip;
    Op1fTick t = {32, 0, counted % 48, counted, 12000, 5208, clock, (unsigned)start};
    roll_tick(&t);
    ++counted;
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
static int key(unsigned note, unsigned what = OP1F_DOWN, int k = 0, unsigned shift = 1) { Op1fKey e = {32, what, 0, k, note, what == OP1F_DOWN ? 90u : 0u, shift, OP1F_FROM_KEYS}; return roll_key(&e); }
static void tap(unsigned k, int shift = 0) {             // a key down and up, as the unit sends them
    Op1fInput e = {36, shift ? (unsigned)OP1F_DOWN_SHIFT : (unsigned)OP1F_DOWN, k, 0, 0, 0, (unsigned)shift, 1, nullptr, 0};
    roll_input(&e);
    e.what = OP1F_UP;
    roll_input(&e);
    frame();
}
static void t1_hold(int down) { Op1fInput e = {36, down ? (unsigned)OP1F_DOWN : (unsigned)OP1F_UP, KEY_CHOOSE, 0, 0, 0, 0, 1, nullptr, 0}; roll_input(&e); frame(); }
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
    tap(KEY_CHOOSE);
    assert(shows("no note here") && !st.grab && "choosing nothing says so");
    for (int i = 0; i < 100; ++i) frame(16);
    assert(!shows("no note here") && "and the word goes after a moment");
    for (int i = 0; i < RO_HISTORY + 1 && !shows("nothing to undo"); ++i) press(KEY_UNDO);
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
    for (int i = 0; i < 96 * 2; ++i) tick(OP1F_CLOCK_TAPE, i == 0);
    frame();
    assert(st.follow && st.view == 0 && st.step >= st.view && st.step < st.view + UNITS_SHOWN && "follow takes the cursor along");
    printf("follow: the cursor went from step %d to %d, in view\n", far, st.step);
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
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
    tap(KEY_CHOOSE); turn(2, 1); assert(ro_len(pattern[0].note[a]) == 3 && st.len == 10 && "chosen, but not grabbed: grey sets the next note");
    turn(2, -1);
    t1_hold(1); turn(2, 1); assert(ro_len(pattern[0].note[a]) == 4 && "grabbed: an odd length goes onto the grid");
    turn(2, -1); assert(ro_len(pattern[0].note[a]) == 2);
    turn(2, -1); assert(ro_len(pattern[0].note[a]) == 2 && "no shorter than a grid step");
    t1_hold(0);
    pattern[0].note[a] = ro_pack(0, 2, 60, 100);
    ro_let_all_go(&st.sel);
    puts("length and velocity set the next note, not the one under the cursor");

    turn(0, 4); turn(1, 4); click(0);
    int b = ro_at(&pattern[0], 8, 64);
    turn(0, -4); turn(1, -4);
    tap(KEY_CHOOSE);
    turn(0, 4); turn(1, 4);
    tap(KEY_CHOOSE);
    assert(st.sel.count == 2 && !st.grab && shows("2 chosen") && "T1 chooses notes one by one");
    turn(3, 1);
    assert(ro_vel(pattern[0].note[a]) == 100 && "velocity alone leaves them be");
    turn(3, -1);
    t1_hold(1); turn(2, 1); turn(3, -2); t1_hold(0);
    assert(ro_len(pattern[0].note[a]) == 4 && ro_len(pattern[0].note[b]) == 10 && ro_vel(pattern[0].note[a]) == 92 && "T1 held: length and velocity change every chosen note");
    t1_hold(1);
    turn(0, 2); turn(1, 1);
    assert(st.grab && shows("grab") && "T1 held, blue and ochre pick them all up and move them");
    t1_hold(0);
    assert(!st.grab && st.sel.count == 2 && ro_at(&pattern[0], 4, 61) >= 0 && ro_at(&pattern[0], 12, 65) >= 0 && "they move together, and stay chosen once T1 is let go");
    press(KEY_UNDO);
    assert(ro_at(&pattern[0], 0, 60) >= 0 && ro_at(&pattern[0], 8, 64) >= 0 && "the move undoes in one go");
    press(KEY_UNDO, 1);
    assert(ro_at(&pattern[0], 4, 61) >= 0 && "and redoes");
    tap(KEY_CHOOSE); tap(KEY_CHOOSE);
    turn(0, 8);
    tap(KEY_CHOOSE);
    assert(st.sel.count == 0 && "T1 on empty space lets them go");
    puts("choose two, change both, move them holding T1, undo and redo with T2, let go");

    turn(0, -st.step / 2);
    tap(KEY_CHOOSE, 1);
    assert(st.sel.count == 2 && "shift + T1 chooses the bar");
    turn(0, 16); click(0); turn(0, -16);
    tap(KEY_CHOOSE, 1);
    assert(st.sel.count == 3 && "again, every note");
    ro_let_all_go(&st.sel);
    turn(0, 2 - st.step / 2); turn(1, 61 - st.pitch);
    tap(KEY_CHOOSE);
    assert(st.sel.count == 1);
    press(KEY_LIFT);
    assert(ro_count(&pattern[0]) == 2 && st.sel.count == 0 && shows("lifted") && "lift takes just the chosen notes");
    turn(0, 20 - st.step / 2);
    press(KEY_DROP);
    assert(ro_count(&pattern[0]) == 3 && ro_at(&pattern[0], 40, 61) >= 0 && "and drop puts them at the cursor");
    puts("shift + T1: the bar, then all; lift and drop the chosen notes");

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
    for (int i = 0; i < 49; ++i) tick(OP1F_CLOCK_TAPE, i == 0);
    assert(key(62, OP1F_DOWN, 3, 0) == 0 && "the tape running, a key only plays");
    press(KEY_REC);
    tick(OP1F_CLOCK_TAPE);
    assert(shows("rec") && key(62, OP1F_DOWN, 3) == 1 && "REC: roll takes the key to record");
    for (int i = 50; i < 50 + 40; ++i) tick(OP1F_CLOCK_TAPE);
    key(62, OP1F_UP, 3);
    frame();
    assert(ro_at(&pattern[0], 4, 62) >= 0 && ro_len(pattern[0].note[ro_at(&pattern[0], 4, 62)]) == 4 && "pulse 50 lands on step 4, held 40 pulses is 1/8");
    for (int i = 90; i < 100; ++i) tick(OP1F_CLOCK_TAPE);
    key(65, OP1F_DOWN, 5); key(65, OP1F_UP, 5);
    frame();
    assert(ro_at(&pattern[0], 8, 65) >= 0 && ro_len(pattern[0].note[ro_at(&pattern[0], 8, 65)]) == 2 && "a tap is a grid step long");
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    assert(!st.take && ro_count(&pattern[0]) == 2);
    press(KEY_UNDO);
    assert(ro_count(&pattern[0]) == 0 && "the take undoes in one go");
    assert(key(60, OP1F_DOWN, 0, 0) == 0 && q_head == q_tail && "a key alone only plays");
    assert(key(60) == 0 && "shift + key steps in and still sounds as usual");
    frame();
    puts("recording: notes at the playhead, snapped to the grid, held lengths, one undo a take");

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    history[0].nu = history[0].nr = 0;
    press(KEY_REC);
    assert(own[0] == OWN_COUNT && shows("count-in") && shows("4") && "arming counts in a bar");
    for (int i = 0; i < COUNT_IN - 1; ++i) tick(OP1F_CLOCK_OWN);
    frame();
    assert(!running[0] && shows("1") && key(60) == 0 && "the last beat of the count-in, and keys only sound");
    while (q_head != q_tail) q_head = q_head + 1;
    tick(OP1F_CLOCK_OWN);
    assert(running[0] && own[0] == OWN_PLAY);
    for (int i = 0; i < 24; ++i) tick(OP1F_CLOCK_OWN);
    assert(key(67, OP1F_DOWN, 7) == 1);
    for (int i = 0; i < 24; ++i) tick(OP1F_CLOCK_OWN);
    key(67, OP1F_UP, 7);
    frame();
    assert(shows("rec") && ro_at(&pattern[0], 2, 67) >= 0 && "on roll's own clock, with the tape stopped, keys record");
    press(KEY_REC);
    assert(running[0] && own[0] == OWN_PLAY && !rec_on && !st.take && !shows("rec") && shows("play") && "REC again: recording off, the loop plays on");
    assert(key(64, OP1F_DOWN, 4, 0) == 0 && "and keys only play");
    { Op1fInput e = {36, OP1F_DOWN, KEY_STOP, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 1 && "STOP is roll's while it plays"); frame(); e.what = OP1F_UP; assert(roll_input(&e) == 1); }
    tick(OP1F_CLOCK_OWN);
    frame();
    assert(!running[0] && own[0] == OWN_OFF && !st.take);
    press(KEY_UNDO);
    assert(ro_count(&pattern[0]) == 0 && "and the take undoes in one go");
    { Op1fInput m = {36, OP1F_DOWN, 1, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&m) == 0 && "the metronome key is the unit's again"); }
    tick(OP1F_CLOCK_TAPE, 1);
    { Op1fInput r = {36, OP1F_DOWN, KEY_REC, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&r) == 1); frame(); assert(rec_on && "with the tape running, REC turns recording on"); r.what = OP1F_UP; assert(roll_input(&r) == 1); }
    press(KEY_REC);
    assert(!rec_on && "and off");
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    { Op1fInput e = {36, OP1F_DOWN, KEY_STOP, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 0 && "STOP with roll stopped is the unit's"); }
    puts("REC: a bar counted in, recording on roll's own clock; REC again: recording off; STOP: stop");

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    pattern[0].bars = 1;
    ro_put(&pattern[0], 0, 2, 48, 100);
    ons.clear(); click_due = 0;
    { Op1fInput e = {36, OP1F_DOWN, KEY_PLAY, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 1 && "PLAY with the tape stopped is roll's"); frame(); e.what = OP1F_UP; assert(roll_input(&e) == 1); }
    tick(OP1F_CLOCK_OWN);
    assert(running[0] && own[0] == OWN_PLAY && ons.size() == 1 && ons[0] == 48 && "straight from the top, no count-in");
    for (int i = 0; i < 384; ++i) tick(OP1F_CLOCK_OWN);
    frame();
    assert(ons.size() == 2 && click_due == 0 && shows("play") && !rec_on && "round the loop, no click, nothing recorded");
    press(KEY_REC);
    assert(rec_on && shows("rec") && "REC while it plays: recording on");
    for (int i = 0; i < 10; ++i) tick(OP1F_CLOCK_OWN);
    assert(key(52, OP1F_DOWN, 2, 0) == 1);
    tick(OP1F_CLOCK_OWN);
    key(52, OP1F_UP, 2, 0);
    press(KEY_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    assert(!running[0] && own[0] == OWN_OFF && !rec_on && ro_at(&pattern[0], 0, 52) >= 0 && "a note recorded, then STOP stops it all");
    tick(OP1F_CLOCK_TAPE, 1);
    { Op1fInput e = {36, OP1F_DOWN, KEY_PLAY, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 0 && "with the tape running, PLAY is the tape's");
      e.key = KEY_STOP; assert(roll_input(&e) == 0 && "and STOP"); }
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    puts("PLAY: roll on its own clock from the top; REC records while it plays; the tape's keys when it runs");
    press(KEY_REC);
    for (int i = 0; i < COUNT_IN + 10; ++i) tick(OP1F_CLOCK_OWN);
    frame();
    assert(running[0] && own[0] == OWN_PLAY);
    for (int i = 0; i < 12; ++i) frame(16);
    assert(!running[0] && own[0] == OWN_OFF && !shows("rec") && "when stop halts the clock, roll stops too");
    puts("stop: the clock halting stops roll's own recording");

    click_due = 0;
    press(KEY_REC);
    tick(OP1F_CLOCK_OWN);
    assert(click_due == 2 && "the count-in's first beat clicks, accented");
    static int lb[64], rb[64];
    Op1fBlock blk = {36, 3, 2, 64, lb, rb, 0, 0, 0};
    roll_process(&blk);
    assert(click_due == 0 && lb[0] == CLICK_LOUD && rb[0] == CLICK_LOUD && lb[CLICK_HIGH] < 0 && "a square, high, on both sides");
    for (int i = 0; i < 40; ++i) { for (int k = 0; k < 64; ++k) lb[k] = rb[k] = 0; roll_process(&blk); }
    assert(click_amp == 0 && "and it dies away");
    for (int i = 1; i < BEAT; ++i) tick(OP1F_CLOCK_OWN);
    assert(click_due == 0);
    tick(OP1F_CLOCK_OWN);
    assert(click_due == 1 && "the next beat clicks, not accented");
    for (int k = 0; k < 64; ++k) lb[k] = 0x7ff00000;
    roll_process(&blk);
    assert(lb[0] == 0x7fffffff && "held at full scale");
    press(KEY_REC, 1);
    assert(!click_on && shows("click off"));
    click_due = 0;
    for (int i = 0; i < BEAT * 4; ++i) tick(OP1F_CLOCK_OWN);
    assert(click_due == 0 && "click off: no clicks");
    press(KEY_REC, 1);
    assert(click_on);
    press(KEY_STOP);
    tick(OP1F_CLOCK_OWN);
    assert(own[0] == OWN_OFF && !running[0]);
    click_due = 0;
    for (int i = 0; i < BEAT * 2; ++i) tick(OP1F_CLOCK_TAPE, i == 0);
    assert(click_due == 0 && "with the tape running, roll leaves the clicking to the unit's own metronome");
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    puts("the click: on the beats of the count-in and the take, accented, toggled with shift + record");

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    pattern[0].bars = 1;
    ro_put(&pattern[0], 0, 2, 48, 100); ro_put(&pattern[0], 8, 2, 50, 100);
    ons.clear(); offs.clear();
    tick(OP1F_CLOCK_TAPE, 1);
    for (int i = 1; i < 90; ++i) tick(OP1F_CLOCK_TAPE);
    tick(OP1F_CLOCK_TAPE, 0, 10);
    assert(ons.size() == 2 && ons[1] == 50 && player[0].pos == 101 && "skipped pulses are played late, in their place");
    ons.clear();
    ms += 500;
    tick(OP1F_CLOCK_TAPE);
    assert(offs.back() == 50 && player[0].pos == 102 && "a gap in the ticks ends what sounds, and the place is kept");
    puts("the clock: skipped pulses caught up, a gap ends notes");

    while (player[0].pos != 384) tick(OP1F_CLOCK_TAPE);
    for (int i = 0; i < 20; ++i) tick(OP1F_CLOCK_TAPE);
    press(KEY_REC);
    Op1fKey m = {32, OP1F_DOWN, 0, 7, 67, 90, 0, OP1F_FROM_MIDI};
    assert(roll_key(&m) == 1 && "a MIDI keyboard records too");
    tick(OP1F_CLOCK_TAPE);
    m.what = OP1F_UP; roll_key(&m);
    frame();
    ons.clear();
    for (int i = 0; i < 360; ++i) tick(OP1F_CLOCK_TAPE);
    int i67 = 0;
    for (int n : ons) i67 += n == 67;
    assert(ro_at(&pattern[0], 2, 67) >= 0 && i67 == 0 && "pulse 20 rounds on to step 2, already heard: not played again this time round");
    ons.clear();
    for (int i = 0; i < 384; ++i) tick(OP1F_CLOCK_TAPE);
    i67 = 0;
    for (int n : ons) i67 += n == 67;
    assert(i67 == 1 && "and played the next time round");
    while (player[0].pos != 380) tick(OP1F_CLOCK_TAPE);
    Op1fKey e = {32, OP1F_DOWN, 0, 5, 65, 90, 0, OP1F_FROM_KEYS};
    roll_key(&e);
    tick(OP1F_CLOCK_TAPE);
    e.what = OP1F_UP; roll_key(&e);
    frame();
    ons.clear();
    for (int i = 0; i < 10; ++i) tick(OP1F_CLOCK_TAPE);
    int i65 = 0;
    for (int n : ons) i65 += n == 65;
    assert(ro_at(&pattern[0], 0, 65) >= 0 && i65 == 0 && "a note played just before the loop's end lands on its first step, not twice");
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    frame();
    puts("recording: MIDI keys, and a note rounded on is not heard twice");

    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    pattern[0].bars = 1;
    history[0].nu = history[0].nr = 0;
    ro_let_all_go(&st.sel);
    int n1 = ro_put(&pattern[0], 0, 2, 60, 100, 5), n2 = ro_put(&pattern[0], 4, 2, 62, 40, -3);
    tap(KEY_T3);
    assert(st.layer == LAYER_FEEL && shows("feel") && shows("quantize") && shows("100%") && "T3: the feel layer");
    turn(0, -4); turn(1, 6); turn(2, 1);
    assert(pattern[0].loose == 4 && pattern[0].swing == 6 && pattern[0].swing_grid == 1 && shows("50%") && shows("63%") && shows("1/8"));
    press(KEY_UNDO);
    assert(pattern[0].loose == 0 && pattern[0].swing == 0 && pattern[0].swing_grid == 0 && "a run of feel turns undoes in one go");
    click(3);
    assert(pattern[0].off[n1] == 0 && pattern[0].off[n2] == 0 && "orange click snaps the notes onto the grid");
    press(KEY_UNDO);
    assert(pattern[0].off[n1] == 5 && "and undoes");
    tap(KEY_T3);
    assert(st.layer == LAYER_NOTES && !shows("feel") && "T3 again: back to the notes");
    puts("feel: quantize, swing, its grid, snap, all undone");

    turn(0, -st.step / 2); turn(1, 60 - st.pitch);
    click(3);
    assert(shows("choose notes with T1") && "even out needs chosen notes");
    tap(KEY_CHOOSE, 1);
    click(3);
    assert(ro_vel(pattern[0].note[n2]) == 100 && "orange click: the chosen notes take the velocity of the one under the cursor");
    click(3, 1);
    assert(ro_vel(pattern[0].note[n1]) != 100 || ro_vel(pattern[0].note[n2]) != 100);
    assert(ro_vel(pattern[0].note[n1]) >= 92 && ro_vel(pattern[0].note[n1]) <= 107 && "shift: each a little apart");
    ro_let_all_go(&st.sel);
    puts("velocity: even out, vary");

    press(KEY_RIGHT, 1);
    assert(st.step == 32 && "shift + right: a bar on");
    press(KEY_LEFT, 1); press(KEY_LEFT, 1);
    assert(st.step == 0 && "shift + left: back, not past the top");
    { Op1fInput e = {36, OP1F_DOWN, KEY_HELP, 0, 0, 0, 0, 1, nullptr, 0}; assert(roll_input(&e) == 0 && "help is left to the base"); frame();
      assert(shows("T2            undo     shift + T2  redo") && "help held: the controls"); e.what = OP1F_UP; roll_input(&e); frame(); assert(!shows("T2            undo     shift + T2  redo")); }
    puts("shift + arrows move a bar; help held shows the controls");

    pattern[0].bars = 2; pattern[0].loose = 8;
    ro_put(&pattern[0], 40, 8, 67, 90, 0);
    tap(KEY_T4);
    assert(st.layer == LAYER_FILE && st.tab == TAB_LOAD && shows("no .mid files") && shows("exit") && "T4: the file screen, on load");
    turn(0, 1);
    assert(st.tab == TAB_SAVE && shows("+ new file") && shows("save new") && shows("your roll") && "blue: the save tab");
    click(0); click(2); click(3);
    assert(disk.empty() && "only ochre clicks act");
    RoSnap kept;
    ro_snap(&kept, &pattern[0]);
    click(1);
    assert(disk.count("synth 01.mid") && shows("saved") && st.file == 1 && shows("overwrite") && "ochre click saves a new file");
    const std::string& f = disk["synth 01.mid"];
    assert(f.compare(0, 4, "MThd") == 0 && (unsigned char)f[13] == 96 && f.compare(14, 4, "MTrk") == 0);
    turn(1, -1);
    click(1);
    assert(disk.count("synth 02.mid") && st.file == 2 && "again: a new name");
    ro_put(&pattern[0], 50, 4, 72, 80, 0);
    std::string was = disk["synth 02.mid"];
    click(1);
    assert(st.ask && shows("overwrite synth 02.mid?") && disk["synth 02.mid"] == was && "overwrite asks");
    click(1);
    assert(!st.ask && disk["synth 02.mid"] == was && "no keeps the file");
    click(1); turn(1, 1); click(1);
    assert(shows("overwritten") && disk.size() == 2 && disk["synth 02.mid"] != was && "ochre on a file overwrites it");
    for (int i = 0; i < RO_NOTES; ++i) pattern[0].note[i] = 0;
    turn(0, -1);
    assert(st.tab == TAB_LOAD && st.file == 0 && shows("3 notes, 2 bars") && "load shows the chosen file");
    click(1);
    assert(ro_count(&pattern[0]) == 3 && pattern[0].bars == 2 && shows("3 notes") && st.layer == LAYER_NOTES && st.step == 0 && "ochre click loads, back on the roll");
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = kept.note[i];
        if (!w) continue;
        int k = ro_at(&pattern[0], ro_start(w), ro_pitch(w));
        assert(k >= 0 && ro_len(pattern[0].note[k]) == ro_len(w) && ro_vel(pattern[0].note[k]) == ro_vel(w) && pattern[0].off[k] == kept.off[i] && "each note back as it was played");
    }
    press(KEY_UNDO);
    assert(ro_count(&pattern[0]) == 0 && "the load undoes");
    tap(KEY_T4);
    turn(1, 1);
    assert(shows("4 notes, 2 bars"));
    turn(0, 1);
    { Op1fInput e = {36, OP1F_DOWN, (unsigned)(CLICK_FIRST + 1), 0, 0, 0, 0, 1, nullptr, 0}; roll_input(&e);
      said.clear(); Op1fFrame f2 = {40, 0, ms += 16, 0, 0, 0, 0, &op1f_card_roll, 1, (void*)1}; roll_frame(&f2); }
    assert(shows("disk mode is open") && disk.size() == 2 && "nothing written while the disk mode is open");
    frame();
    turn(0, 1);
    assert(st.tab == TAB_DELETE && st.file == 0);
    click(1);
    assert(st.ask && shows("delete synth 01.mid?") && shows("no") && shows("yes") && "delete asks");
    click(1);
    assert(!st.ask && disk.count("synth 01.mid") && "no keeps it");
    click(1); turn(1, 1); click(3);
    assert(st.ask && "only ochre answers");
    click(1);
    assert(!disk.count("synth 01.mid") && shows("deleted") && st.files == 1 && "yes deletes it");
    click(1); turn(0, -1);
    assert(!st.ask && "blue away: no question");
    turn(0, 1);
    disk["notes.txt"] = "x";
    disk["Take.MID"] = disk["synth 02.mid"];
    { static const unsigned char LONG[] = {'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,0,21,
        0,0x90,60,100, 0x60,0x80,60,64, 0x9a,0x20,0x90,62,100, 0x60,0x80,62,64, 0,0xff,0x2f,0};
      disk["long.mid"] = std::string((const char*)LONG, sizeof LONG); }
    tap(KEY_T4); tap(KEY_T4);
    assert(st.files == 3 && "only .mid files are listed");
    turn(0, -2); turn(1, -9); turn(1, 1);
    assert(shows("the first 8 bars") && "a file past bar 8 says so");
    click(1);
    assert(ro_count(&pattern[0]) == 1 && shows("first 8 bars"));
    tap(KEY_T4);
    puts(".mid screen: tabs on blue, list and action on ochre: save new, overwrite, load as played, undo, delete asks, not in disk mode");

    ro_restore(&pattern[0], &kept);
    pattern[0].bars = 1;
    turn(0, 3);
    assert(st.tab == TAB_PRINT && shows("print off"));
    turn(1, 1);
    click(1);
    assert(print_arm && shows("print") && "the print tab arms one take");
    ons.clear();
    tick(OP1F_CLOCK_TAPE, 1);
    assert(!print_arm && printing == 1);
    for (int i = 1; i < 384 * 2; ++i) tick(OP1F_CLOCK_TAPE);
    int heard = 0;
    for (int n : ons) heard += n == 60;
    assert(printing == 2 && heard == 1 && "the loop plays once, then rests");
    frame();
    assert(shows("printed"));
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    tick(OP1F_CLOCK_TAPE, 1);
    assert(printing == 0 && "the next start plays as usual");
    roll_run(0, OP1F_RUN_STOP);
    tick(OP1F_CLOCK_OWN);
    tap(KEY_T4);
    frame();
    puts("print: one take, then quiet till the tape starts again");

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
