#include "../hypersaw.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_hypersaw = {0};
extern "C" const unsigned op1f_parts_1 = 1;

typedef std::array<int, 9> Mat;
static std::string svg;
static std::map<std::string, int> ids, text_ids;
static std::map<std::string, bool> is_text;
static std::map<void*, std::string> names;
static std::map<std::string, std::string> texts;
static std::map<std::string, int> shown;
static std::map<std::string, Mat> mats;
static std::vector<std::string> changed;
static std::vector<std::array<int, 4>> redrawn;
static int log_most, missing, sparks_on, chain_switches, comets, parts_named, whole_frames;
static int knobs[8] = {45, 55, 60, 7, 20, 40, 0, 80};

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "hypersaw.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
// A part inside a top-level one is drawn with it.
static std::string top_of(const std::string& n) {
    if (n.rfind("teeth_", 0) == 0) return "blade_" + n.substr(6, 1);
    if (n == "pom" || n == "eyes_open" || n == "eyes_shut") return "jack";
    return n;
}
extern "C" void op1f_move(void* p, const int* m) {
    assert(p);
    Mat& kept = mats[names[p]];
    memcpy(kept.data(), m, sizeof(int) * 9);
    if (names[p] == "log" && -m[7] > log_most) log_most = -m[7];
    changed.push_back(names[p]);
}
extern "C" void op1f_show(void* p, int on) {
    assert(p);
    const std::string& n = names[p];
    if (n.rfind("chip_", 0) == 0 && on) ++sparks_on;
    if (n == "comet" && on && !shown[n]) ++comets;
    if (n.rfind("teeth_", 0) == 0 && on && !shown[n]) ++chain_switches;
    shown[n] = on;
    changed.push_back(n);
}
extern "C" void* op1f_text_node(void*, const char* part) {
    if (!is_text[part]) return nullptr;
    void* t = &text_ids[part];
    names[t] = part;
    return t;
}
extern "C" int op1f_text_set(void*, const char* part, const char* text, int, unsigned) {
    assert(ids.count(part) && "text placeholder exists");
    is_text[part] = true;
    texts[part] = text;
    changed.push_back(part);
    return 1;
}
static unsigned ms_now = 0, ms_each = 1000;
extern "C" unsigned op1f_ms() { return ms_now += ms_each; }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" int op1f_page_parts(const Op1fCard*) { return 1; }
extern "C" int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count) {
    assert(count && names[parts[0]] == "bg" && "each rectangle starts from the black ground");
    for (unsigned i = 0; i < count; ++i)
        assert(!(is_text[names[parts[i]]] && parts[i] == &ids[names[parts[i]]]) && "a text is named by its text node, not its placeholder");
    assert(x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224);
    redrawn.push_back({x, y, x + w, y + h});
    parts_named += (int)count;
    return 1;
}
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}

static int index_of(const std::string& n) {
    for (int i = 0; i < HS_PARTS; ++i)
        if (n == HS_PART[i].name) return i;
    return -1;
}
// Where a top-level part's box lands under the matrix the page last sent it.
static std::array<int, 4> box_of(const std::string& n) {
    const HsPart& r = HS_PART[index_of(n)];
    Mat m = mats.count(n) ? mats[n] : Mat{1024, 0, 0, 0, 1024, 0, 0, 0, 1024};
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
    for (auto& r : redrawn)
        if (r[0] <= x0 && r[1] <= y0 && r[2] >= x1 && r[3] >= y1) return true;
    // or a few rectangles together: every pixel row and column of the box in one of them
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            bool in = false;
            for (auto& r : redrawn) in = in || (r[0] <= x && x < r[2] && r[1] <= y && y < r[3]);
            if (!in) return false;
        }
    return true;
}

static unsigned ms;
static void frame(unsigned shift = 0) {
    std::map<std::string, std::array<int, 4>> before;
    std::map<std::string, bool> was;
    for (int i = 0; i < HS_PARTS; ++i) {
        before[HS_PART[i].name] = box_of(HS_PART[i].name);
        was[HS_PART[i].name] = !shown.count(HS_PART[i].name) ? !HS_PART[i].hidden : shown[HS_PART[i].name];
    }
    changed.clear();
    redrawn.clear();
    unsigned whole = page.whole;
    Op1fFrame now = {40, 0, ms, 0, 0, shift, 0, &op1f_card_hypersaw, 0, nullptr};
    hypersaw_frame(&now);
    ms += 16;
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
        if ((carried_was[t] && !covered(box)) || ((!shown.count(t) ? !HS_PART[index_of(t)].hidden : shown[t]) && !covered(box_of(t)))) {
            printf("%s changed on the last whole frame and was not drawn again\n", t.c_str());
            assert(false);
        }
    carried.clear();
    for (const std::string& n : changed) {
        std::string t = top_of(n);
        bool now_on = !shown.count(t) ? !HS_PART[index_of(t)].hidden : shown[t];
        if ((was[t] && !covered(before[t])) || (now_on && !covered(box_of(t)))) {
            printf("at %u ms %s (as %s) changed outside the redrawn rectangles\n", ms, n.c_str(), t.c_str());
            assert(false);
        }
    }
}

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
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
    while (ms < 1000) frame();
    int idle_switches = chain_switches;
    sparks_on = 0;
    while (ms < 2000) frame();
    if (argc > 1) return shot(argv[1], shown, mats, texts), 0;
    printf("idle: %d chain steps, %d sparks shown\n", chain_switches - idle_switches, sparks_on);
    assert(chain_switches == idle_switches && sparks_on == 0 && "nothing runs while no note sounds");
    int before = chain_switches, frames = 0;
    parts_named = 0;
    hs_held = 1;
    while (ms < 4000) {
        hs_heard = hs_heard + 1u;
        frame(ms > 3000);
        ++frames;
    }
    printf("playing: %d chain steps, %d sparks shown, %d parts named a frame\n", chain_switches - before, sparks_on, parts_named / frames);
    assert(chain_switches > before + 10 && sparks_on > 0 && "the chain runs and sparks fly while notes sound");
    hs_held = 0;
    int released = chain_switches, early = 0;
    while (ms < 7000) {
        hs_heard = hs_heard + 1u;
        frame();
        if (ms < 4500) early = chain_switches;
    }
    printf("released: %d chain steps in the first half second, %d after\n", early - released, chain_switches - early);
    assert(early > released && chain_switches - early < early - released && "the motion eases out after the keys are let go");
    int tail = chain_switches;
    while (ms < 8000) frame();
    assert(chain_switches == tail && "and comes to rest");
    assert(missing == 0);

    auto at = [](const char* name, double x, double y) {
        const Mat& m = mats[name];
        return std::array<double, 2>{(m[0] * x + m[3] * y + m[6]) / 1024.0, (m[1] * x + m[4] * y + m[7]) / 1024.0};
    };
    auto settle = [&](int sub, int spread, int saws) {
        knobs[4] = sub; knobs[2] = spread; knobs[3] = saws;
        for (int f = 0; f < 200; ++f) { hs_heard = hs_heard + 1u; frame(); }
        return atan2(mats["blade_3"][1], mats["blade_3"][0]) * 180 / M_PI;
    };
    hs_held = 1;
    log_most = 0;
    double top = settle(0, 60, 7);
    int calm = log_most;
    log_most = 0;
    double deep = settle(100, 60, 7);
    int hard = log_most;
    std::array<double, 2> mid = at("blade_3", 262, 112);
    printf("saw at sub 0: %.2f deg, at sub 100: %.2f deg; the bar's middle at %.1f,%.1f; the log shakes %.2f px at sub 0, %.2f at sub 100\n",
           top, deep, mid[0], mid[1], calm / 1024.0, hard / 1024.0);
    assert(top == deep && fabs(top + 4.94) < 0.1 && "the saw stays in the log whatever sub is");
    assert(mid[1] > 90 && mid[1] < 110 && "its bar's middle partway into the log");
    assert(hard > calm * 5 && hard < 7 * 1024 && "sub shakes the log harder");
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
        for (int i : {6, 0, 5, 1, 3}) {
            std::array<double, 2> tip = at(("blade_" + std::to_string(i)).c_str(), 355, 123);
            low = tip[1] > low ? tip[1] : low;
        }
        printf("spread %d, sub 100: lowest saw at y %.1f\n", spread, low);
        assert(low < 159.75 && "no saw reaches the ground line");
    }
    settle(0, 60, 1);
    for (int i : {6, 0, 5, 1}) {
        std::string b = "blade_" + std::to_string(i);
        assert(!shown[b] && "one saw hides the outer ones");
    }
    int lit = 0;
    for (auto& s : shown) lit += s.first.rfind("teeth_3_", 0) == 0 && s.second;
    assert(lit == 1 && "the white saw shows one set of teeth");
    settle(0, 60, 7);
    for (int i : {6, 0, 5, 1, 3}) {
        int sets = 0;
        for (auto& s : shown) sets += s.first.rfind("teeth_" + std::to_string(i) + "_", 0) == 0 && s.second;
        assert(sets == 1 && "every drawn saw shows one set of teeth");
    }
    knobs[0] = 100;
    knobs[1] = 10;
    settle(0, 60, 7);
    for (auto& s : shown)
        if (s.second && s.first.rfind("teeth_", 0) == 0 && s.first[6] != '3') assert(s.first.back() == '0' && "little mix, small teeth");
    knobs[1] = 90;
    settle(0, 60, 7);
    for (auto& s : shown)
        if (s.second && s.first.rfind("teeth_", 0) == 0 && s.first[6] != '3') assert(s.first.back() == '2' && "full mix, full teeth");
    // sub swept back and forth while notes sound and sawdust flies, shift pressed now and then: drawn in parts throughout
    knobs[5] = 100;
    knobs[3] = 7;
    knobs[1] = 90;
    settle(0, 60, 7);
    int wholes = whole_frames, most = 0, turned = 0;
    for (int f = 0; f < 600; ++f) {
        hs_heard = hs_heard + 1u;
        knobs[4] = f % 200 < 100 ? f % 100 : 100 - f % 100;
        parts_named = 0;
        int was = mats["blade_3"][0];
        frame((f / 90) & 1);
        turned += mats["blade_3"][0] != was;
        most = parts_named > most ? parts_named : most;
    }
    printf("sub swept with shift: %d frames drawn whole, at most %d parts named in a frame\n", whole_frames - wholes, most);
    assert(turned == 0 && "turning sub never moves the saw");
    assert(whole_frames == wholes && "turning sub and pressing shift never draws the page whole");
    hs_held = 0;
    comets = 0;
    unsigned from = ms;
    while (ms < from + 120000) frame();
    printf("shooting stars in two minutes: %d\n", comets);
    assert(comets >= 2 && comets <= 6);
    printf("whole frames: %d\n", whole_frames);
    for (auto& t : texts) printf("text %s = '%s'\n", t.first.c_str(), t.second.c_str());
    int saws = knobs[HS_COUNT], noise = knobs[HS_NOISE], detune = knobs[HS_DETUNE];
    Op1fInput turn = {40, OP1F_TURN, 3, -1024, 0, 0, 0, 1, nullptr, 0};
    assert(hypersaw_input(&turn) == 1 && "the pack turns its knobs");
    turn.key = 1, turn.shift = 1;
    hypersaw_input(&turn);
    turn.key = 0, turn.shift = 0;
    hypersaw_input(&turn);
    ms_each = 10;
    hypersaw_input(&turn), hypersaw_input(&turn);
    turn.key = 3;
    hypersaw_input(&turn);
    ms_each = 1000;
    frame();
    printf("knobs turned: saws %d, noise %d, detune %d\n", knobs[HS_COUNT] - saws, knobs[HS_NOISE] - noise, knobs[HS_DETUNE] - detune);
    assert(knobs[HS_COUNT] == saws - 2 && "saws moves one a detent, cranked or not");
    assert(knobs[HS_NOISE] == noise - 1 && "with shift the knobs turn values 5 to 8, one a detent turned slowly");
    assert(knobs[HS_DETUNE] == detune - 1 - 8 && "four a detent cranked");
    puts("ok: every change is redrawn and every part the page uses is in the picture");
    return 0;
}
