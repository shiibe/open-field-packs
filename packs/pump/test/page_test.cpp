#include "../pump.cpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>
#include <string>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_pump = {0};
extern "C" const unsigned op1f_parts_1 = 1;

static std::string svg;
static std::map<std::string, int> ids;
static std::map<void*, std::string> names;
static std::map<std::string, std::string> texts;
static std::map<std::string, int> shown_now;
static std::map<std::string, std::array<int, 9>> mats;
static std::map<std::string, unsigned> aligns;
static int missing, knobs[4] = {70, 2, 55, 0}, calls, whole_frames;
static std::vector<std::array<int, 4>> redrawn;
static std::vector<std::string> changed;

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "pump.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
extern "C" void op1f_move(void* p, const int* m) { memcpy(mats[names[p]].data(), m, sizeof(int) * 9); ++calls; changed.push_back(names[p]); }
extern "C" void op1f_show(void* p, int on) { shown_now[names[p]] = on; ++calls; changed.push_back(names[p]); }
extern "C" int op1f_text_set(void*, const char* part, const char* text, int, unsigned align) {
    assert(ids.count(part) && "text placeholder exists");
    texts[part] = text;
    aligns[part] = align;
    return 1;
}
extern "C" void* op1f_text_node(void*, const char* part) { return op1f_node(nullptr, part); }
static unsigned ms_now = 0, ms_each = 1000;
extern "C" unsigned op1f_ms() { return ms_now += ms_each; }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_parts(const Op1fCard*) { return 1; }
extern "C" int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count) {
    assert(count && names[parts[0]] == "bg" && "each rectangle starts from the black ground");
    assert(count <= OP1F_REDRAW_PARTS_MOST && x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224);
    for (unsigned i = 1; i < count; ++i) assert(names[parts[i]] != "bg");
    redrawn.push_back({x, y, x + w, y + h});
    return 1;
}

static int index_of(const std::string& n) {
    for (int i = 0; i < PP_PARTS; ++i)
        if (n == PP_PART[i].name) return i;
    return -1;
}
// Where a top-level part's box lands under the matrix the page last sent it.
static std::array<int, 4> box_of(const std::string& n) {
    const PpPart& r = PP_PART[index_of(n)];
    std::array<int, 9> m = mats.count(n) ? mats[n] : std::array<int, 9>{1024, 0, 0, 0, 1024, 0, 0, 0, 1024};
    double lx = 1e9, ly = 1e9, hx = -1e9, hy = -1e9;
    for (int k = 0; k < 4; ++k) {
        double x = k & 1 ? r.x1 : r.x0, y = k & 2 ? r.y1 : r.y0;
        double tx = (m[0] * x + m[3] * y + m[6]) / 1024.0, ty = (m[1] * x + m[4] * y + m[7]) / 1024.0;
        lx = fmin(lx, tx); hx = fmax(hx, tx); ly = fmin(ly, ty); hy = fmax(hy, ty);
    }
    return {(int)floor(lx), (int)floor(ly), (int)ceil(hx), (int)ceil(hy)};
}
static bool covered(const std::array<int, 4>& b) {
    int x0 = std::max(b[0], 0), y0 = std::max(b[1], 0), x1 = std::min(b[2], 480), y1 = std::min(b[3], 224);
    if (x1 <= x0 || y1 <= y0) return true;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            bool in = false;
            for (auto& r : redrawn) in = in || (r[0] <= x && x < r[2] && r[1] <= y && y < r[3]);
            if (!in) return false;
        }
    return true;
}
static std::string top_of(const std::string& n) { return n == "led_on" ? "pump" : n; }
static bool on_of(const std::string& t) { return !shown_now.count(t) ? !PP_PART[index_of(t)].hidden : shown_now[t]; }

// Runs blocks of loud or silent sound through the effect at the master, then a page frame.
static void play(int blocks, int level) {
    static PpState state;
    for (int b = 0; b < blocks; ++b) {
        int l[PP_FRAMES], r[PP_FRAMES];
        for (int k = 0; k < PP_FRAMES; ++k) l[k] = r[k] = (k & 1 ? level : -level);
        Op1fEffectBlock block = {44, OP1F_PLACE_MASTER, PP_FRAMES, l, r, knobs, 1, 0, (unsigned)(44100.0 * 60 / 120 / 96 * 262144), 1, &state};
        pump_process(&block);
    }
    std::map<std::string, std::array<int, 4>> before;
    std::map<std::string, bool> was;
    for (int i = 0; i < PP_PARTS; ++i) before[PP_PART[i].name] = box_of(PP_PART[i].name), was[PP_PART[i].name] = on_of(PP_PART[i].name);
    changed.clear();
    redrawn.clear();
    unsigned whole = page.whole;
    Op1fFrame now = {40, 0, 0, 0, 0, 0, 0, &op1f_card_pump, 0, nullptr};
    pump_frame(&now);
    // the screen swaps between two pictures: what changed on a whole frame is in only one of them, so the next frame has
    // to draw it again
    static std::vector<std::pair<std::string, std::array<int, 4>>> carried;
    static std::map<std::string, bool> carried_was;
    if (whole || page.whole) {
        ++whole_frames;
        carried.clear();
        for (const std::string& n : changed) carried.push_back({top_of(n), before[top_of(n)]}), carried_was[top_of(n)] = was[top_of(n)];
        return;
    }
    for (auto& [t, box] : carried)
        if ((carried_was[t] && !covered(box)) || (on_of(t) && !covered(box_of(t)))) {
            printf("%s changed on the last whole frame and was not drawn again\n", t.c_str());
            assert(false);
        }
    carried.clear();
    for (const std::string& n : changed) {
        std::string t = top_of(n);
        if ((was[t] && !covered(before[t])) || (on_of(t) && !covered(box_of(t)))) {
            printf("%s changed outside the redrawn rectangles\n", n.c_str());
            assert(false);
        }
    }
}

static double angle_of(const char* part) { const std::array<int, 9>& m = mats[part]; return atan2(m[1], m[0]) * 180 / M_PI; }
// What a value's glyphs spell, as the picture shows them: its shown digit in each cell, or the shown rate's words.
static std::string shown_value(int i) {
    static const char* RATE[8] = {"1 bar", "1/2", "1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t"};
    std::string out;
    if (i == 1) {
        for (int k = 0; k < 8; ++k) if (shown_now["rate_" + std::to_string(k)]) out += RATE[k];
        return out;
    }
    bool right = i == 3;
    for (int c = 0; c < 3; ++c)
        for (int d = 0; d < 10; ++d) {
            std::string name = "num" + std::to_string(i) + "_" + std::to_string(c) + "_" + std::to_string(d);
            if (!ids.count(name) || !shown_now[name]) continue;
            out = right ? std::to_string(d) + out : out + std::to_string(d);
        }
    return out;
}
static int shown_count(const char* stem) {
    int n = 0;
    for (auto& kv : shown_now) if (kv.first.rfind(stem, 0) == 0) n += kv.second;
    return n;
}

static double dy_of(const char* part) { return mats[part][7] / 1024.0; }

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
    FILE* f = fopen("../pump.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    for (size_t at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) {
        size_t end = svg.find('"', at + 4);
        ids[svg.substr(at + 4, end - at - 4)] = 0;
    }
    pump_shown(OP1F_PLACE_MASTER, OP1F_SHOWN_UP);
    play(1, 1 << 28);
    assert(missing == 0 && "every part the page uses is in the picture");
    printf("values drawn: %s %s %s %s\n", shown_value(0).c_str(), shown_value(1).c_str(), shown_value(2).c_str(), shown_value(3).c_str());
    assert(shown_value(0) == "70" && shown_value(1) == "1/4" && shown_value(2) == "55" && shown_value(3) == "0");
    assert(shown_count("num0_") == 2 && shown_count("rate_") == 1 && shown_count("num3_") == 1 && "only the digits of each value show");
    assert(!shown_now["status_off"] && texts.empty() && "no text is set: the page draws its own letters");
    if (argc > 1) return shot(argv[1], shown_now, mats), 0;
    knobs[0] = 100, knobs[3] = 100, knobs[2] = 5;
    play(1, 1 << 28);
    printf("then: %s %s %s\n", shown_value(0).c_str(), shown_value(2).c_str(), shown_value(3).c_str());
    assert(shown_value(0) == "100" && shown_value(2) == "5" && shown_value(3) == "100" && shown_count("num2_") == 1 && "a value changes its digits and hides the rest");
    knobs[0] = 70, knobs[3] = 0, knobs[2] = 55;
    play(1, 1 << 28);

    double top = 1e9, bottom = -1e9, float_top = 1e9, float_bottom = -1e9;
    int led = 0, pulsing = 0, spitting = 0;
    for (int i = 0; i < 450; ++i) {
        play(1, 1 << 28);
        top = fmin(top, dy_of("water")), bottom = fmax(bottom, dy_of("water"));
        float_top = fmin(float_top, dy_of("float")), float_bottom = fmax(float_bottom, dy_of("float"));
        led += shown_now["led_on"];
        pulsing += shown_now["pulse_0"];
        spitting += shown_now["spit_0"];
    }
    printf("loud: the water line between %.1f and %.1f (from 196), the float %.1f to %.1f (from 153); led %d, pulses %d, spits %d of 450\n",
           196 + top, 196 + bottom, 153 + float_top, 153 + float_bottom, led, pulsing, spitting);
    assert(196 + top < 116 && 196 + bottom > 150 && "the pit fills between ducks and drains on them");
    assert(153 + float_top >= 111 && 153 + float_bottom <= 153 && float_bottom - float_top > 20 && "the float rides the water between its stops");
    assert(led > 0 && led < 450 && pulsing > 0 && pulsing < 450 && spitting > 0 && spitting < 450 && "the pump runs only on the ducks");
    double wheel = angle_of("wheel");
    printf("valve wheel at 1/4: %.1f deg (90)\n", wheel);
    assert(fabs(wheel - 90) < 2 && "the wheel turns 45 degrees a rate");
    printf("frames drawn whole: %d of 456\n", whole_frames);
    assert(whole_frames <= 2 && "only the first frames after the page comes up are drawn whole");

    Op1fInput tick = {40, OP1F_TURN, 1, 1024, 0, 0, 0, 1, nullptr, 0};
    assert(pump_input(&tick) == 1);
    play(1, 0);
    assert(knobs[1] == 3 && shown_value(1) == "1/4t" && "one tick of the rate knob is one rate");
    tick.turn = -3072;
    pump_input(&tick);
    play(1, 0);
    assert(knobs[1] == 0 && "a turn of three steps in one event moves three rates");
    pump_input(&tick), pump_input(&tick), pump_input(&tick), pump_input(&tick), pump_input(&tick);
    play(1, 0);
    assert(knobs[1] == 0 && shown_value(1) == "1 bar" && "it stops at 1 bar");
    tick.key = 0;
    tick.turn = 1024;
    assert(pump_input(&tick) == 1 && "the pack turns depth too");
    tick.turn = -1024;
    pump_input(&tick);
    printf("rate knob: one rate a tick, held at the ends\n");
    knobs[1] = 2;

    for (int i = 0; i < 40; ++i) play(4, 0);
    calls = 0;
    for (int i = 0; i < 30; ++i) play(4, 0);
    printf("quiet for 30 frames: %d changes sent to the picture%s\n", calls, changed.empty() ? "" : (" (last: " + changed.back() + ")").c_str());
    assert(calls == 0 && "silence leaves the picture alone, the hidden drops included");
    printf("quiet: the water at %.1f, led %s, pulse %s\n", 196 + dy_of("water"), shown_now["led_on"] ? "lit" : "dark", shown_now["pulse_0"] ? "shown" : "hidden");
    assert(196 + dy_of("water") < 113 && !shown_now["led_on"] && !shown_now["pulse_0"] && !shown_now["spit_0"] && "silence leaves the pit full and the pump still");

    pump_shown(OP1F_PLACE_MASTER, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
    play(1, 0);
    assert(shown_now["status_off"] && "switched off says so");
    puts("ok: pump's page checks passed");
}
