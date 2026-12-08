#include "../soda.cpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstdlib>
#include <algorithm>
#include "../../shot.h"

extern "C" const Op1fCard op1f_card_soda = {0};
extern "C" const unsigned op1f_parts_1 = 1;

static std::string svg;
static std::map<std::string, int> ids, order;
static std::map<void*, std::string> names;
static std::map<std::string, int> on;
static int knobs[8] = {20, 45, 55, 30, 25, 35, 30, 25};
static int missing, asked, rects_this, parts_this, worst_rects, worst_parts, frames_whole, frames_held;
static std::set<std::string> named_this;
static std::map<std::string, long> weight;
static long cost_now, cost_full;
static std::map<std::string, long> by_part;

extern "C" void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "soda.svg") == 0 ? (void*)&svg : nullptr; }
extern "C" void* op1f_node(void*, const char* name) {
    auto it = ids.find(name);
    if (it == ids.end()) { printf("missing part: %s\n", name); ++missing; return nullptr; }
    names[&it->second] = name;
    return &it->second;
}
static std::map<std::string, std::vector<int>> mats;
extern "C" void op1f_move(void* p, const int* m) { assert(p); mats[names[p]] = std::vector<int>(m, m + 9); }
extern "C" void op1f_show(void* p, int v) { assert(p); on[names[p]] = v; }
static unsigned ms_now = 0, ms_each = 1000;
extern "C" unsigned op1f_ms() { return ms_now += ms_each; }
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* out) { *out = knobs[i]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { knobs[i] = v; return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void* document) { assert(document); return 1; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" int op1f_page_parts(const Op1fCard*) { ++asked; return 1; }
extern "C" int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count) {
    assert(w > 0 && h > 0 && x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224);
    assert(count > 0 && "a rectangle names something");
    {
        const std::string& first = names[parts[0]];
        int k = -1;
        for (int i = 0; i < SD_PARTS; ++i) if (first == SD_PART[i].name) k = i;
        const SdPart& o = SD_PART[k];
        assert(o.ox1 > o.ox0 && o.ox0 <= x && o.oy0 <= y && o.ox1 >= x + w && o.oy1 >= y + h && "each rectangle starts from a part that covers it whole");
    }
    for (unsigned i = 1; i < count; ++i) assert(order[names[parts[i - 1]]] < order[names[parts[i]]] && "parts in the document's order");
    for (unsigned i = 0; i < count; ++i) { cost_now += weight[names[parts[i]]]; by_part[names[parts[i]]] += weight[names[parts[i]]]; }
    for (int i = 0; i < SD_PARTS; ++i)
        if (part[i].on && part[i].x1 > x && part[i].x0 < x + w && part[i].y1 > y && part[i].y0 < y + h) cost_full += weight[SD_PART[i].name];
    ++rects_this;
    parts_this += (int)count;
    for (unsigned i = 0; i < count; ++i) named_this.insert(names[parts[i]]);
    return 1;
}

static int visible(const std::string& n) {
    auto it = on.find(n);
    if (it != on.end()) return it->second;
    for (int i = 0; i < SD_PARTS; ++i) if (n == SD_PART[i].name) return !SD_PART[i].hidden;
    return 0;
}

// The picture with every part as the page left it, for looking at: what the unit would show.
static void snapshot(const char* path) {
    FILE* in = fopen("../prototype/picture.preview.svg", "rb");
    static char b[1 << 20];
    std::string s(b, fread(b, 1, sizeof b, in));
    fclose(in);
    std::string out;
    size_t at = 0;
    for (size_t g = s.find("<g id=\"", at); g != std::string::npos; g = s.find("<g id=\"", at)) {
        size_t end = s.find('"', g + 7), close = s.find('>', g);
        std::string id = s.substr(g + 7, end - g - 7), extra;
        if (!visible(id)) extra += " visibility=\"hidden\"";
        else extra += " visibility=\"visible\"";
        if (mats.count(id)) {
            const std::vector<int>& m = mats[id];
            char t[160];
            snprintf(t, sizeof t, " transform=\"matrix(%g %g %g %g %g %g)\"", m[0] / 1024.0, m[1] / 1024.0, m[3] / 1024.0, m[4] / 1024.0, m[6] / 1024.0, m[7] / 1024.0);
            extra += t;
        }
        out += s.substr(at, end + 1 - at);
        std::string rest = s.substr(end + 1, close - end - 1);
        size_t vis = rest.find(" visibility=\"hidden\"");
        if (vis != std::string::npos) rest.erase(vis, 20);
        out += rest + extra + ">";
        at = close + 1;
    }
    out += s.substr(at);
    FILE* f = fopen(path, "wb");
    fwrite(out.data(), 1, out.size(), f);
    fclose(f);
}

static void frame(unsigned ms, unsigned shift = 0) {
    rects_this = parts_this = 0;
    named_this.clear();
    int before = asked;
    Op1fFrame now = {40, 0, ms, 0, 0, shift, 0, &op1f_card_soda, 0, nullptr};
    soda_frame(&now);
    if (asked == before) ++frames_whole;
    else ++frames_held;
    worst_rects = rects_this > worst_rects ? rects_this : worst_rects;
    worst_parts = parts_this > worst_parts ? parts_this : worst_parts;
    assert(rects_this <= OP1F_REDRAWS_MOST && parts_this <= OP1F_REDRAW_PARTS_MOST);
}

int main(int argc, char** argv) {
    if (argc > 2) shot_knobs(argv + 2, knobs, sizeof knobs / sizeof *knobs);
    FILE* f = fopen("../soda.svg.make", "rb");
    static char buf[1 << 20];
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    svg.assign(buf, got);
    int k = 0;
    for (size_t at = svg.find(" id=\""); at != std::string::npos; at = svg.find(" id=\"", at + 5)) {
        size_t end = svg.find('"', at + 5);
        std::string id = svg.substr(at + 5, end - at - 5);
        ids[id] = 0;
        size_t close = svg.find("</g>", end);
        weight[id] = (long)(close - end);
        order[id] = k++;
    }
    soda_shown(0, OP1F_SHOWN_UP);
    unsigned ms = 0;
    for (; ms < 500; ms += 16) frame(ms);
    assert(missing == 0 && "every part the page names is in the picture");
    if (argc > 1) return shot(argv[1], on, mats), 0;
    printf("start: %d frames drawn whole, %d held\n", frames_whole, frames_held);

    int quiet = 0;
    for (; ms < 1500; ms += 16) { frame(ms); quiet += rects_this; }
    printf("idle: %d rectangles redrawn in a second\n", quiet);
    assert(quiet == 0 && "nothing is redrawn while nothing changes");

    assert(visible("num_0_1_0") && visible("num_0_0_2") && !visible("num_0_100") && "flavour 20 shows 2 and 0");
    assert(visible("name_0_0") && !visible("name_0_1"));
    assert(visible("seg_0_3") && !visible("seg_0_4") && "20 of 100 lights 4 of 20 segments");

    frames_whole = 0;
    cost_now = cost_full = 0;
    by_part.clear();
    sd_struck = sd_struck + 1u;
    sd_held = 1;
    unsigned start = ms;
    int tumbled = 0, seen_can = 0, rolled_out = 0, max_y = 0, lit_button = 0, flap_open = 0;
    for (; ms < 12000; ms += 16) {
        sd_heard = sd_heard + 1u;
        frame(ms);
        for (int f = 0; f < SD_TUMBLE; ++f) {
            std::string n = "toss_0_" + std::to_string(f);
            if (visible(n)) { seen_can = 1; max_y = page.toss[0].p[1] > max_y ? page.toss[0].p[1] : max_y; tumbled |= f != 0; }
        }
        for (int c = 0; c < 4; ++c) lit_button |= visible("lit_" + std::to_string(c));
        flap_open |= visible("flap_3") || visible("flap_2");
        unsigned t = ms - start;
        if (getenv("SNAP") && (t == 16 * 15 || t == 16 * 40 || t == 16 * 70)) {
            char p[512];
            snprintf(p, sizeof p, "%s/snap_%u.svg", getenv("SNAP"), t);
            snapshot(p);
        }
        if (seen_can && !page.toss[0].live) { rolled_out = 1; break; }
    }
    int x, y;
    project(page.toss[0].p, &x, &y);
    printf("a note: the can rose to %d cm, left at (%d, %d) px after %u ms; button lit %d, flap opened %d\n",
           max_y / 16, x / 1024, y / 1024, ms - 1500, lit_button, flap_open);
    assert(seen_can && tumbled && rolled_out && lit_button && flap_open && "a note throws a can that tumbles and rolls away");
    unsigned fan_from = page.fan;
    for (unsigned end = ms + 1000; ms < end; ms += 16) { sd_heard = sd_heard + 1u; frame(ms); assert(page.wave == 1024 || ms < end - 700); }
    assert(page.wave == 1024 && "the cat waves while a held note sounds, and its swing holds");
    assert(page.fan - fan_from > 4096u && "the fan turns while the sound plays");
    for (unsigned end = ms + 1000; ms < end; ms += 16) frame(ms);
    assert(page.wave == 0 && "a held mark left by a sound no longer rendered does not keep the cat waving");
    fan_from = page.fan;
    for (unsigned end = ms + 500; ms < end; ms += 16) frame(ms);
    assert(page.fan == fan_from && "the fan rests once the sound stops");
    sd_held = 0;
    puts("the cat waves while held notes sound, and stops when they are no longer rendered");
    assert(y > 200 * 1024 && x < 470 * 1024 && "it leaves by the bottom, not under the lids");
    printf("worst frame: %d rectangles, %d parts; %d frames drawn whole\n", worst_rects, worst_parts, frames_whole);
    if (getenv("TOP")) {
        std::vector<std::pair<long, std::string>> v;
        for (auto& kv : by_part) v.push_back({kv.second, kv.first});
        std::sort(v.rbegin(), v.rend());
        for (int i = 0; i < 12 && i < (int)v.size(); ++i) printf("  %-12s %ld KB\n", v[i].second.c_str(), v[i].first / 1024);
    }
    printf("drawn during the throw: %ld KB of the picture's markup, against %ld KB naming every part from the ground up\n", cost_now / 1024, cost_full / 1024);
    assert(frames_whole == 0 && "the page stays held while it plays");

    {
        cost_now = 0;
        by_part.clear();
        unsigned t0 = ms;
        unsigned hits0 = page.hits, notes0 = page.notes;
        std::set<int> colours;
        for (; ms < t0 + 3000; ms += 16) {
            if ((ms - t0) % 144 == 0) sd_struck = sd_struck + 1u;
            frame(ms);
            int shown = 0;
            for (int k = 0; k < SD_TOSSES; ++k)
                for (int f = 0; f < SD_TUMBLE; ++f) {
                    int on_ = visible("toss_" + std::to_string(k) + "_" + std::to_string(f));
                    shown += on_;
                    if (on_) colours.insert(k);
                }
            assert(shown <= 1 && "one can at most, one drawing");
        }
        printf("fast playing: %u notes threw %u cans\n", page.notes - notes0, page.hits - hits0);
        assert(colours.size() == SD_TOSSES && "each throw takes the next colour");
        assert(page.hits - hits0 <= (3000 + THROW_MS - 1) / THROW_MS && page.notes - notes0 >= 20 && "fast notes throw a can only every THROW_MS");
        printf("fast playing (a note every 144 ms for 3 s): %ld KB of markup drawn a second\n", cost_now / 3 / 1024);
        if (getenv("TOP")) {
            std::vector<std::pair<long, std::string>> v;
            for (auto& kv : by_part) v.push_back({kv.second, kv.first});
            std::sort(v.rbegin(), v.rend());
            for (int i = 0; i < 8 && i < (int)v.size(); ++i) printf("  %-12s %ld KB\n", v[i].second.c_str(), v[i].first / 3 / 1024);
        }
        for (; ms < t0 + 12000; ms += 16) frame(ms);
    }
    knobs[0] = 100;
    frame(ms += 16); frame(ms += 16);
    assert(visible("num_0_100") && !visible("num_0_1_0") && visible("seg_0_19") && "100 shows as 100 with every segment");
    assert(visible("neon_8") && !visible("neon_2") && visible("pool_17") && !visible("pool_11") && visible("price_8") && "flavour moves the neon to its last colour");
    assert(visible("name_wave_2") && !visible("name_wave_0") && "flavour 100 shows the bell");
    knobs[0] = 50;
    frame(ms += 16); frame(ms += 16);
    assert(visible("name_wave_1") && !visible("name_wave_2") && "flavour 50 shows the saw");
    knobs[0] = 7;
    frame(ms += 16); frame(ms += 16);
    assert(visible("num_0_1_7") && !visible("num_0_0_0") && !visible("num_0_100") && "7 shows one digit");
    frame(ms += 16, 1); frame(ms += 16, 1);
    assert(visible("name_0_1") && !visible("name_0_0") && visible("num_0_0_2") && visible("num_0_1_5") && "shift shows detune at 25");
    assert(!visible("name_wave_0") && !visible("name_wave_1") && !visible("name_wave_2") && "flavour's shape leaves with its name");
    frame(ms += 16, 0); frame(ms += 16, 0);

    int fizz = knobs[SD_FIZZ], flavour = knobs[SD_FLAVOUR];
    Op1fInput turn = {40, OP1F_TURN, 3, -1024, 0, 0, 1, 1, nullptr, 0};
    assert(soda_input(&turn) == 1 && "the pack turns its knobs");
    turn.key = 0, turn.shift = 0, turn.turn = 1024;
    soda_input(&turn);
    ms_each = 10;
    soda_input(&turn), soda_input(&turn);
    ms_each = 1000;
    frame(ms += 16);
    printf("knobs turned: fizz %d, flavour %d\n", knobs[SD_FIZZ] - fizz, knobs[SD_FLAVOUR] - flavour);
    assert(knobs[SD_FIZZ] == fizz - 1 && "with shift the knobs turn values 5 to 8, one a detent turned slowly");
    assert(knobs[SD_FLAVOUR] == flavour + 1 + 8 && "four a detent cranked");
    puts("soda page: all checks passed");
}
