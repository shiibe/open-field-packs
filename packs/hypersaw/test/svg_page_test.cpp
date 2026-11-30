#include "../hypersaw.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <array>
#include <cmath>
#include <map>
#include <string>

extern "C" const Op1fCard op1f_card_hypersaw = {0};

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, std::string> texts;
static int moves, shows, missing, sparks_on, chain_switches;
static std::map<std::string, int> shown;
static int knobs[8] = {45, 55, 60, 7, 20, 40, 0, 80};
static int bar3[9], bar0[9];
static std::map<std::string, std::array<int, 9>> mats;

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "hypersaw.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
extern "C" void op1f_move(void* p, const int* m) {
    assert(p);
    ++moves;
    std::array<int, 9>& kept = mats[names[p]];
    memcpy(kept.data(), m, sizeof(int) * 9);
    if (names[p] == "blade_3") memcpy(bar3, m, sizeof bar3);
    if (names[p] == "blade_0") memcpy(bar0, m, sizeof bar0);
}
extern "C" void op1f_show(void* p, int on) {
    assert(p);
    ++shows;
    const std::string& n = names[p];
    if (n.rfind("chip_", 0) == 0 && on) ++sparks_on;
    if (n.rfind("teeth_", 0) == 0 && on && !shown[n]) ++chain_switches;
    shown[n] = on;
}
extern "C" int op1f_text_set(void*, const char* part, const char* text, int, unsigned) {
    assert(ids.count(part) && "text placeholder exists");
    texts[part] = text;
    return 1;
}
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}

int main() {
    FILE* f = fopen("../hypersaw.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    hypersaw_shown(0, OP1F_SHOWN_UP);
    unsigned ms = 0;
    for (; ms < 1000; ms += 16) {
        Op1fFrame now = {40, 0, ms, 0, 0, 0, 0, &op1f_card_hypersaw, 0, nullptr};
        hypersaw_frame(&now);
    }
    int idle_switches = chain_switches;
    sparks_on = 0;
    for (; ms < 2000; ms += 16) {
        Op1fFrame now = {40, 0, ms, 0, 0, 0, 0, &op1f_card_hypersaw, 0, nullptr};
        hypersaw_frame(&now);
    }
    printf("idle: %d chain steps, %d sparks shown\n", chain_switches - idle_switches, sparks_on);
    assert(chain_switches == idle_switches && sparks_on == 0 && "nothing runs while no note sounds");
    int before = chain_switches;
    hs_held = 1;
    for (; ms < 4000; ms += 16) {
        hs_heard = hs_heard + 1u;
        moves = shows = 0;
        Op1fFrame now = {40, 0, ms, 0, 0, ms > 3000, 0, &op1f_card_hypersaw, 0, nullptr};
        hypersaw_frame(&now);
    }
    printf("playing: %d chain steps, %d sparks shown\n", chain_switches - before, sparks_on);
    assert(chain_switches > before + 10 && sparks_on > 0 && "the chain runs and sparks fly while notes sound");
    hs_held = 0;
    int released = chain_switches, early = 0;
    for (; ms < 7000; ms += 16) {
        hs_heard = hs_heard + 1u;
        Op1fFrame now = {40, 0, ms, 0, 0, 0, 0, &op1f_card_hypersaw, 0, nullptr};
        hypersaw_frame(&now);
        if (ms < 4500) early = chain_switches;
    }
    printf("released: %d chain steps in the first half second, %d after\n", early - released, chain_switches - early);
    assert(early > released && chain_switches - early < early - released && "the motion eases out after the keys are let go");
    int tail = chain_switches;
    for (; ms < 8000; ms += 16) {
        hs_heard = hs_heard + 1u;
        Op1fFrame now = {40, 0, ms, 0, 0, 0, 0, &op1f_card_hypersaw, 0, nullptr};
        hypersaw_frame(&now);
    }
    assert(chain_switches == tail && "and comes to rest while the release still renders");
    assert(missing == 0);
    printf("per frame: %d moves, %d shows\n", moves, shows);
    printf("blade_3 matrix: %d %d %d %d e=%.2f f=%.2f\n", bar3[0], bar3[1], bar3[3], bar3[4], bar3[6] / 1024.0, bar3[7] / 1024.0);
    printf("blade_0 matrix: %d %d %d %d e=%.2f f=%.2f\n", bar0[0], bar0[1], bar0[3], bar0[4], bar0[6] / 1024.0, bar0[7] / 1024.0);
    for (auto& t : texts) printf("text %s = '%s'\n", t.first.c_str(), t.second.c_str());
    assert(bar3[0] == 1024 && bar3[1] == 0 && "the centre saw neither moves nor stretches");
    // the swing, the arms and the ground, through the transforms the page sends (x' = (a x + c y + e) / 1024)
    auto at = [](const char* name, double x, double y) {
        const std::array<int, 9>& m = mats[name];
        return std::array<double, 2>{(m[0] * x + m[3] * y + m[6]) / 1024.0, (m[1] * x + m[4] * y + m[7]) / 1024.0};
    };
    auto settle = [&](int sub, int spread, int saws) {
        knobs[4] = sub; knobs[2] = spread; knobs[3] = saws;
        for (int f = 0; f < 200; ++f, ms += 16) {
            hs_heard = hs_heard + 1u;
            Op1fFrame now = {40, 0, ms, 0, 0, 0, 0, &op1f_card_hypersaw, 0, nullptr};
            hypersaw_frame(&now);
        }
        return atan2(mats["saw"][1], mats["saw"][0]) * 180 / M_PI;
    };
    hs_held = 1;
    double top = settle(0, 60, 7), deep = settle(100, 60, 7);
    printf("saw at sub 0: %.1f deg, at sub 100: %.1f deg\n", top, deep);
    assert(fabs(top + 13.98) < 0.3 && "sub 0 rests the saw on the top of the log");
    assert(deep > top + 15 && deep < 4.4 && "sub 100 swings it down, three-quarters through at most");
    for (int k = 1; k <= 2; ++k) {
        std::string arm = "arm_" + std::to_string(k), hand = "hand_" + std::to_string(k);
        double gx = k == 1 ? 112.5 : 91, gy = k == 1 ? 78.5 : 116;
        std::array<double, 2> end = at(arm.c_str(), gx, gy), held = at(hand.c_str(), gx, gy);
        printf("%s ends at %.2f,%.2f, its hand at %.2f,%.2f\n", arm.c_str(), end[0], end[1], held[0], held[1]);
        assert(fabs(end[0] - held[0]) < 0.6 && fabs(end[1] - held[1]) < 0.6 && "each arm reaches its hand on the grip");
    }
    for (int spread : {0, 60, 100}) {
        settle(100, spread, 7);
        double low = 0;
        for (int i = 0; i < 7; ++i) {
            std::array<double, 2> tip = at(("blade_" + std::to_string(i)).c_str(), 355, 123);
            const std::array<int, 9>& saw = mats["saw"];
            double y = (saw[1] * tip[0] + saw[4] * tip[1] + saw[7]) / 1024.0;
            low = y > low ? y : low;
        }
        printf("spread %d, sub 100: lowest saw at y %.1f\n", spread, low);
        assert(low < 159.75 && "no saw reaches the ground line");
    }
    hs_held = 0;
    puts("ok: every part the page uses is in the picture");
    return 0;
}
