#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "build_r6e_card.h"
#include "../../shot.h"

struct Node { std::string name; int m[9]; int on; bool moved; };
static std::vector<Node> nodes;
static unsigned g_ms;
static int vals[8] = {0, 25, 50, 25, 50, 20, 25, 20};
static int drawn, named, worst_rects, worst_named;
const unsigned op1f_parts_1 = 1;
unsigned op1f_ms() { return g_ms; }
void op1f_show(void* p, int on) { nodes[(long)p - 1].on = on; }
void op1f_move(void* p, const int* m) { Node& n = nodes[(long)p - 1]; memcpy(n.m, m, sizeof n.m); n.moved = true; }
void* op1f_node(void*, const char* name) { nodes.push_back({name, {}, -1, false}); return (void*)(long)nodes.size(); }
void op1f_log(int, const char*, int, const char*, ...) {}
void* op1f_picture(const Op1fCard*, const char* name) { return strcmp(name, "sunken.svg") == 0 ? (void*)1 : nullptr; }
int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 1; }
int op1f_page_parts(const Op1fCard*) { return 1; }
int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const*, unsigned count) {
    assert(w > 0 && h > 0 && x >= 0 && y >= 0 && x + w <= 480 && y + h <= 224 && count > 0);
    ++drawn; named += (int)count; return 1;
}
void* op1f_memory(const Op1fCard*, unsigned) { return 0; }
int op1f_read(const Op1fCard*, unsigned, const char*, void*, int) { return -1; }
int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned i, int* o) { *o = vals[i]; return 0; }
int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned i, int v) { vals[i] = v; return 0; }
int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned i, int* o) { *o = vals[i]; return 0; }
#include "../sunken.cpp"
extern "C" void pn_pairs(int*, const PnJob*) {}
const Op1fCard op1f_card_sunken = {0};

static void loop(const char* path) {
    static const int TUNE[] = {39, 43, 46, 51, 50, 46, 43, 46};
    FILE* o = fopen(path, "w");
    Op1fFrame fr = {40, 0, 0, 0, &op1f_card_sunken};
    for (int k = 0; k < 300; ++k) {
        g_ms = fr.ms = 1000 + k * 45;
        int t = k % 100, n = t / 12, on = t % 12 < 9 && n < 8;
        for (int v = 0; v < 2; ++v) {
            int key = TUNE[(n + v * 2) & 7] - v * 12;
            pv_slot[v] = 0; ++pv_tick[v]; pv_flags[v] = on ? PV_ON | PV_HELD : PV_ON;
            pv_step[v] = PP_KEY_STEP[key] + 1000; pv_level[v] = on ? 40 : 160;
            if (t % 12 == 0 && n < 8) ++pv_born[v];
        }
        sunken_frame(&fr);
        if (k < 200) continue;
        fprintf(o, "frame %d\n", k - 200);
        for (auto& n : nodes) {
            fprintf(o, "%s %d", n.name.c_str(), n.on);
            if (n.moved) for (int i = 0; i < 9; ++i) fprintf(o, " %d", n.m[i]);
            fprintf(o, "\n");
        }
    }
    fclose(o);
}

int main(int argc, char** argv) {
    if (argc > 2 && strcmp(argv[1], "--loop") == 0) { shown_how = OP1F_SHOWN_UP; shown_where = 0; return loop(argv[2]), 0; }
    if (argc > 2) shot_knobs(argv + 2, vals, 8);
    shown_how = OP1F_SHOWN_UP; shown_where = 0;
    Op1fFrame fr = {40, 0, 0, 0, &op1f_card_sunken};
    static const int CHORD[] = {39, 43, 46};
    for (int k = 0; k < 140; ++k) {
        g_ms = fr.ms = 1000 + k * 16;
        for (int v = 0; v < 3; ++v) {
            pv_slot[v] = 0; ++pv_tick[v]; pv_flags[v] = k >= 60 ? PV_ON | PV_HELD : 0;
            pv_step[v] = PP_KEY_STEP[CHORD[v]] + 1000; pv_level[v] = 60;
            if (k == 60) ++pv_born[v];
        }
        drawn = named = 0;
        sunken_frame(&fr);
        assert(drawn <= OP1F_REDRAWS_MOST && named <= OP1F_REDRAW_PARTS_MOST);
        worst_rects = drawn > worst_rects ? drawn : worst_rects;
        worst_named = named > worst_named ? named : worst_named;
    }
    if (argc > 1) {
        std::map<std::string, int> on;
        std::map<std::string, std::vector<int>> mats;
        for (auto& n : nodes) {
            if (n.on >= 0) on[n.name] = n.on;
            if (n.moved) mats[n.name] = std::vector<int>(n.m, n.m + 9);
        }
        shot(argv[1], on, mats);
    }
    printf("page: %d rectangles and %d named a frame at most\n", worst_rects, worst_named);
    return 0;
}
