#include "../smash.cpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

extern "C" const Op1fCard op1f_card_smash = {0};

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, int> shown_now, moves;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, std::string> kept_text;
static int missing, knobs[4] = {70, 70, 20, 30};

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "smash.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
extern "C" void op1f_move(void* p, const int* m) { memcpy(mats[names[p]].data(), m, sizeof(int) * 9); ++moves[names[p]]; }
extern "C" void op1f_show(void* p, int on) { shown_now[names[p]] = on; }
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

// Some blocks of sound at a level (dB below full scale; silence below -200), then one frame of the page.
static void play(int blocks, double db) {
    static SmState state;
    static unsigned n;
    double amp = db < -200 ? 0 : pow(10, db / 20) * 2147483647.0;
    for (int b = 0; b < blocks; ++b) {
        int l[SM_FRAMES], r[SM_FRAMES];
        for (int k = 0; k < SM_FRAMES; ++k, ++n) l[k] = r[k] = (int)(amp * (sin(n * 0.0085) + 0.6 * sin(n * 0.31) + 0.6 * sin(n * 1.7)) / 2.2);
        Op1fEffectBlock block = {44, PLACE, SM_FRAMES, l, r, knobs, 1, 0, 0, 1, &state};
        smash_process(&block);
    }
    Op1fFrame now = {40, 0, 0, 0, 0, shift_held, 0, &op1f_card_smash, 0, nullptr};
    smash_frame(&now);
}

// What a dial's drum shows once it has settled: the digit each column has up, left to right.
static std::string drum(int i) {
    std::string out;
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d)
            if (shown_now["dg_" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d)]) out += std::to_string(d);
    return out;
}
static std::string drums() { return drum(0) + " " + drum(1) + " " + drum(2) + " " + drum(3); }
static int pose(const char* layer) { int on = -1, count = 0; for (int k = 0; k < SM_POSES; ++k) if (shown_now[std::string(layer) + std::to_string(k)]) { on = k; ++count; } assert(count <= 1 && "one pose a part"); return on; }
static int names_shown(int layer) { int n = 0; for (int i = 0; i < 4; ++i) n += shown_now["name_" + std::to_string(i) + "_" + std::to_string(layer)]; return n; }

int main() {
    FILE* f = fopen("../smash.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    smash_shown(PLACE, OP1F_SHOWN_UP);
    play(1, -300);
    assert(missing == 0 && "every part the page uses is in the picture");
    assert(shown_now.count("status_off") && !shown_now["status_off"] && "the off card is hidden from the first frame");
    // The unit may draw a part the picture marks hidden, so the page must have told each one itself.
    int told = 0, on = 0;
    for (auto& [id, v] : ids)
        if (id.rfind("dg_", 0) == 0 || id.rfind("name_", 0) == 0 || id.rfind("patty_", 0) == 0 || id.rfind("cheese_", 0) == 0 || id.rfind("tomato_", 0) == 0 || id.rfind("bun_", 0) == 0) {
            assert(shown_now.count(id) && "every part that can hide is set by the page");
            ++told;
            on += shown_now[id];
        }
    printf("the first frame sets %d hideable parts, %d of them showing\n", told, on);
    assert(on == 4 + 4 + 9 && "one pose each of four parts, four names, and the nine digits of 70 70 21 157");
    for (int i = 0; i < 20; ++i) play(1, -300);
    printf("drums: %s\n", drums().c_str());
    assert(drums() == "70 70 21 157" && names_shown(0) == 4 && names_shown(1) == 0 && "downward, upward, attack in ms and release in ms");
    printf("the downward pointer turns to %.0f degrees\n", atan2(mats["ptr_0"][1], mats["ptr_0"][0]) * 180 / M_PI);
    assert(mats["ptr_0"][6] == SM_DIAL_X[0] && mats["ptr_0"][7] == SM_DIAL_Y && "each pointer turns on its dial's middle");

    for (int i = 0; i < 20; ++i) play(4, -300);
    assert(pose("patty_") == 4 && pose("cheese_") == 4 && pose("bun_") == 4 && "in silence the burger rests");

    int cook_rest = mats["cook"][7];
    for (int i = 0; i < 60; ++i) play(4, -1);
    printf("loud: patty %d, cheese %d, bun %d; the spatula %.1f px lower\n", pose("patty_"), pose("cheese_"), pose("bun_"), (mats["cook"][7] - cook_rest) / 1024.0);
    assert(pose("patty_") < 4 && pose("cheese_") < 4 && "downward squashes the loud bands");
    assert(mats["cook"][7] > cook_rest && "the spatula comes down as the bands are pushed");
    for (int i = 0; i < 60; ++i) play(4, -44);
    printf("quiet: patty %d, cheese %d, bun %d\n", pose("patty_"), pose("cheese_"), pose("bun_"));
    assert(pose("patty_") > 4 && pose("bun_") > 4 && "upward puffs the quiet bands");
    assert(mats["bun"][7] < 0 && "the bun rides up on what is under it");

    knobs[2] = 100;
    play(1, -44);
    assert(drum(2) != "100" && "the drum rolls rather than jumps");
    for (int i = 0; i < 30; ++i) play(1, -44);
    printf("attack at 100: %s\n", drum(2).c_str());
    assert(drum(2) == "100");
    knobs[2] = 20;
    for (int i = 0; i < 30; ++i) play(1, -44);

    shift_held = 1;
    for (int i = 0; i < 30; ++i) play(1, -44);
    printf("with shift: %s\n", drums().c_str());
    assert(drums() == "50 50 50 80" && names_shown(1) == 4 && names_shown(0) == 0 && "shift shows low, mid, high and mix");
    Op1fInput turn = {40, OP1F_TURN, 3, -1024, 0, 0, 1, 1, nullptr, 0};
    assert(smash_input(&turn) == 1);
    for (int i = 0; i < 30; ++i) play(1, -44);
    printf("mix one tick down: %s, kept %s\n", drum(3).c_str(), kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "smash_shift")].c_str());
    assert(drum(3) == "78" && kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "smash_shift")] == "[50,50,50,78]");
    turn.shift = 0;
    assert(smash_input(&turn) == 0 && "without shift the knobs go on to the firmware");

    kept_text[slot(OP1F_KEEP_SYNTH, PLACE, "smash_shift")] = "[0,100,50,100]";
    smash_changed(OP1F_KEEP_SYNTH, PLACE, 1);
    for (int i = 0; i < 30; ++i) play(1, -44);
    assert(drums() == "0 100 50 100" && "a loaded sound's values");

    {
        knobs[2] = 0; knobs[3] = 100;
        int fast = 0, at = mats["steam_0"][7];
        for (int i = 0; i < 10; ++i) { play(1, -44); fast += at - mats["steam_0"][7] > 0 ? at - mats["steam_0"][7] : 0; at = mats["steam_0"][7]; }
        knobs[2] = 100;
        int slow = 0;
        at = mats["steam_0"][7];
        for (int i = 0; i < 10; ++i) { play(1, -44); slow += at - mats["steam_0"][7] > 0 ? at - mats["steam_0"][7] : 0; at = mats["steam_0"][7]; }
        printf("steam: %.1f px in 10 frames at attack 0, %.1f at attack 100\n", fast / 1024.0, slow / 1024.0);
        assert(fast > 2 * slow && "a quick attack sends the steam up faster");
        knobs[2] = 20; knobs[3] = 30;
        at = mats["steam_0"][7];
        play(4, -300);
        assert(mats["steam_0"][7] != at && "the steam keeps rising in silence too");
    }
    int before = 0;
    for (auto& [k, v] : moves) before += v;
    shift_held = 0;
    for (int i = 0; i < 30; ++i) play(1, -300);
    for (int i = 0; i < 10; ++i) play(4, -300);
    int settled = 0;
    for (auto& [k, v] : moves) if (k.rfind("steam_", 0) != 0) settled += v;
    for (int i = 0; i < 10; ++i) play(4, -300);
    int after = 0;
    for (auto& [k, v] : moves) if (k.rfind("steam_", 0) != 0) after += v;
    printf("a still page in silence sends %d moves in 10 frames, beyond the steam's\n", after - settled);
    assert(after == settled && "nothing that has not changed is sent again");
    (void)before;

    smash_shown(PLACE, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    play(1, -300);
    assert(shown_now["status_off"] && "switched off says so");
    puts("ok: smash's page checks passed");
}
