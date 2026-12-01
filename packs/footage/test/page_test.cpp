#include "../footage.cpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>

extern "C" const Op1fCard op1f_card_footage = {0};

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, int> shown_now;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, std::string> kept_text;
static int missing, knobs[4] = {0, 20, 70, 50};

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "footage.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
extern "C" void op1f_move(void* p, const int* m) { memcpy(mats[names[p]].data(), m, sizeof(int) * 9); }
extern "C" void op1f_show(void* p, int on) { shown_now[names[p]] = on; }
extern "C" int op1f_text_set(void*, const char*, const char*, int, unsigned) { assert(!"the page draws its own letters"); return 0; }
extern "C" void* op1f_text_node(void*, const char* part) { return op1f_node(nullptr, part); }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
static std::string slot(unsigned where, unsigned which, const char* key) { return std::to_string(where) + "/" + std::to_string(which) + "/" + key; }
extern "C" int op1f_value_get(const Op1fCard*, unsigned where, unsigned which, const char* key, char* out, unsigned room) {
    auto it = kept_text.find(slot(where, which, key));
    if (it == kept_text.end()) return -1;
    assert(it->second.size() + 1 <= room);
    strcpy(out, it->second.c_str());
    return (int)it->second.size();
}
extern "C" int op1f_value_set(const Op1fCard*, unsigned where, unsigned which, const char* key, const char* text) {
    kept_text[slot(where, which, key)] = text;
    return 0;
}

static const unsigned PLACE = 2;
static unsigned shift_held;

static void play(int blocks, int level) {
    static VhState state;
    for (int b = 0; b < blocks; ++b) {
        int l[VH_FRAMES], r[VH_FRAMES];
        for (int k = 0; k < VH_FRAMES; ++k) l[k] = r[k] = (k & 1 ? level : -level);
        Op1fEffectBlock block = {44, PLACE, VH_FRAMES, l, r, knobs, 1, 0, (unsigned)(44100.0 * 60 / 120 / 96 * 262144), 1, &state};
        footage_process(&block);
    }
    Op1fFrame now = {40, 0, 0, 0, 0, shift_held, 0, &op1f_card_footage, 0, nullptr};
    footage_frame(&now);
}

static std::string cell(int i) {
    static const char* MODE[5] = {"VHS", "TAPE", "I", "II", "I+II"};
    static const char* RATE[6] = {"4 BAR", "2 BAR", "1 BAR", "1/2", "1/4", "1/8"};
    std::string out;
    if (i == 0) for (int k = 0; k < 5; ++k) if (shown_now["mode_" + std::to_string(k)]) out += MODE[k];
    if (i == 1) for (int k = 0; k < 6; ++k) if (shown_now["rate_" + std::to_string(k)]) out += RATE[k];
    if (i == 1 && shown_now["rate_hz"]) {
        std::string hz;
        for (int c = 0; c < 3; ++c) for (int d = 0; d < 10; ++d) if (shown_now["rnum_" + std::to_string(c) + "_" + std::to_string(d)]) hz += std::to_string(d);
        out += hz.substr(0, 1) + "." + hz.substr(1) + " HZ";
    }
    std::string digits;
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d)
            if (shown_now["num_" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d)]) digits += std::to_string(d);
    if (i & 1) digits = std::string(digits.rbegin(), digits.rend());
    return out + digits;
}
static std::string spine() { return cell(0) + " " + cell(1) + " " + cell(2) + " " + cell(3); }
static int names_shown(int layer) { int n = 0; for (int i = 0; i < 4; ++i) n += shown_now["name_" + std::to_string(i) + "_" + std::to_string(layer)]; return n; }
static double angle_of(const char* part) { const std::array<int, 9>& m = mats[part]; return atan2(m[1], m[0]); }
static std::string counter() { std::string out; for (int c = 0; c < 5; ++c) for (int d = 0; d < 10; ++d) if (shown_now["tc_" + std::to_string(c) + "_" + std::to_string(d)]) out += std::to_string(d); return out; }

int main() {
    FILE* f = fopen("../footage.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    footage_shown(PLACE, OP1F_SHOWN_UP);
    play(1, 1 << 28);
    assert(missing == 0 && "every part the page uses is in the picture");
    assert(shown_now.count("status_off") && !shown_now["status_off"] && "the off card is hidden from the first frame");
    printf("spine: %s\n", spine().c_str());
    assert(spine() == "VHS 0.25 HZ 70 50" && names_shown(0) == 4 && names_shown(1) == 0);

    shift_held = 1;
    play(1, 1 << 28);
    printf("with shift: %s\n", spine().c_str());
    assert(spine() == "50 0 50 100" && names_shown(1) == 4 && names_shown(0) == 0 && "shift shows tone, hiss, track and width");

    Op1fInput turn = {40, OP1F_TURN, 0, 1024, 0, 0, 1, 1, nullptr, 0};
    assert(footage_input(&turn) == 1 && footage_input(&turn) == 1);
    turn.key = 3;
    turn.turn = -1024;
    assert(footage_input(&turn) == 1);
    play(1, 1 << 28);
    printf("after two ticks of tone and one back of width: %s, kept %s\n", spine().c_str(), kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")].c_str());
    assert(spine() == "54 0 50 98" && kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] == "[54,0,50,98]" && "shift turns are kept with the sound");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = "[10,0,100,40]";
    footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    play(1, 1 << 28);
    printf("a loaded sound's values: %s\n", spine().c_str());
    assert(spine() == "10 0 100 40" && vh_extra_of(PLACE, 3) == 40 && "a load is read back and reaches the sound");

    shift_held = 0;
    turn.shift = 0;
    turn.key = 0;
    turn.turn = 1024;
    assert(footage_input(&turn) == 1);
    turn.key = 1;
    assert(footage_input(&turn) == 0 && "rate turns smoothly, through the firmware");
    turn.key = 2;
    assert(footage_input(&turn) == 0 && "depth and mix go on to the firmware");
    knobs[1] = 84;
    play(1, 1 << 28);
    printf("mode up one, rate at 84: %s\n", spine().c_str());
    assert(spine() == "TAPE 1/4 70 50");
    knobs[1] = 49;
    play(1, 1 << 28);
    printf("rate at 49: %s, its name %.2f px left\n", spine().c_str(), -mats["name_1_0"][6] / 1024.0);
    assert(spine() == "TAPE 9.99 HZ 70 50" && mats["name_1_0"][6] == -(51118 + 5652) && "the free half shows its speed");
    knobs[1] = 84;
    play(1, 1 << 28);
    printf("the rate's name moved %.2f px left for 1/4\n", -mats["name_1_0"][6] / 1024.0);
    assert(mats["name_1_0"][6] == -(21135 + 5652) && mats["name_3_0"][6] == -(2 * 8110 - 1966 + 5652) && "right-hand names sit a space left of their values");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "footage_shift")] = "[50,30,50,100]";
    footage_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    knobs[1] = 0;
    knobs[3] = 0;
    int x0 = mats["fig_w"][6], bleed_moves = 0, last_dx = mats["bleed_r"][6], legs_moved = 0;
    double l0 = angle_of("leg_n_w");
    for (int i = 0; i < 60; ++i) {
        play(12, 1 << 28);
        if (mats["bleed_r"][6] != last_dx) ++bleed_moves;
        last_dx = mats["bleed_r"][6];
        if (angle_of("leg_n_w") != l0) ++legs_moved;
        l0 = angle_of("leg_n_w");
        assert(!shown_now["eyes"] && shown_now["eye_side"] && "at mix 0 he never looks");
    }
    int x1 = mats["fig_w"][6];
    printf("loud: bigfoot walked %.1f px, his near leg moved on %d of 60 frames, the red copy moved %d times, the clock reads %s\n",
           (x1 - x0) / 1024.0, legs_moved, bleed_moves, counter().c_str());
    assert(x1 > x0 && legs_moved >= 14 && legs_moved <= 16 && abs(mats["bleed_r"][6] - x1) < 30 * 1024 && abs(mats["bleed_b"][6] - x1) < 30 * 1024 && "the colour copies walk with him");
    assert(counter() == "30401" && "the clock runs a second for every 60 frames");
    knobs[3] = 100;
    for (int i = 0; i < 4; ++i) play(12, 1 << 28);
    assert(shown_now["eyes"] && !shown_now["eye_side"] && "at mix 100 he stares the whole way");
    assert(bleed_moves > 5 && shown_now["bleed_r"] && mats["bleed_r"][6] > mats["bleed_b"][6]);
    for (int i = 0; i < 4; ++i) play(40, 0);
    int still_x = mats["fig_w"][6], still_r = mats["bleed_r"][6] - mats["fig_w"][6];
    for (int i = 0; i < 8; ++i) play(12, 0);
    assert(mats["fig_w"][6] != still_x && "he keeps walking in silence");
    assert(mats["bleed_r"][6] - mats["fig_w"][6] == still_r && !mats.count("scene") && !shown_now["band"] && !shown_now["speck_0"] && "silence stops the shake, the wobble and the noise");

    page.walk = 0xff000000u;
    for (int i = 0; i < 4; ++i) play(1, 0);
    int end_x = 240 + mats["fig_w"][6] / 1024;
    page.walk = 0;
    for (int i = 0; i < 4; ++i) play(1, 0);
    int start_x = 240 + mats["fig_w"][6] / 1024;
    printf("the loop: he leaves at x %d and comes back at x %d\n", end_x, start_x);
    assert(end_x - 23 > 480 && start_x + 43 < 0 && "he walks off one side and on at the other, out of sight");

    knobs[2] = 0;
    for (int i = 0; i < 4; ++i) play(1, 0);
    assert(!shown_now["bleed_r"] && !shown_now["bleed_b"] && "depth 0 lines the copies up out of sight");

    footage_shown(PLACE, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    play(1, 0);
    assert(shown_now["status_off"] && "switched off says so");
    puts("ok: footage's page checks passed");
}
