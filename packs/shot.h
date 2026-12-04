#pragma once
// For site/make_shots.py: writes what a page test's page has shown, moved and written, to be applied to its picture.
#include <cstdio>
#include <map>
#include <cstdlib>
#include <string>

// Sets the test's knobs to the values after the file name: the pack's own starting values.
static void shot_knobs(char** values, int* knobs, int count) {
    for (int i = 0; i < count && values[i]; ++i) knobs[i] = atoi(values[i]);
}

template <class Shown, class Moved>
static void shot(const char* path, const Shown& shown, const Moved& moved, const std::map<std::string, std::string>& texts = {}) {
    FILE* o = fopen(path, "w");
    for (auto& s : shown) fprintf(o, "show %s %d\n", s.first.c_str(), (int)s.second);
    for (auto& m : moved) {
        fprintf(o, "move %s", m.first.c_str());
        for (int i = 0; i < 9; ++i) fprintf(o, " %d", (int)m.second[i]);
        fprintf(o, "\n");
    }
    for (auto& t : texts) fprintf(o, "text %s %s\n", t.first.c_str(), t.second.c_str());
    fclose(o);
}
