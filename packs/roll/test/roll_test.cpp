#include "../roll_core.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

struct Event { int pulse, on, pitch, vel; };
static std::vector<Event> events;
static int now;
static void record(void*, int on, int pitch, int vel) { events.push_back({now, on, pitch, vel}); }

int main() {
    for (int s : {0, 17, 255})
        for (int l : {1, 32, 256})
            for (int p : {0, 60, 127})
                for (int v : {1, 100, 127}) {
                    ro_u32 w = ro_pack(s, l, p, v);
                    assert(w && ro_start(w) == s && ro_len(w) == l && ro_pitch(w) == p && ro_vel(w) == v);
                }
    puts("a note packs into one word and back");

    static RoPattern a, b;
    memset((void*)&a, 0, sizeof a);
    a.bars = 3;
    for (int i = 0; i < RO_NOTES; ++i) assert(ro_put(&a, (i * 7) & 255, 1 + (i & 31), 30 + (i % 70), 1 + (i % 127)) >= 0);
    assert(ro_put(&a, 255, 1, 1, 1) < 0 && "a full pattern refuses another note");
    char text[RO_TEXT];
    int len = ro_write(&a, text, sizeof text);
    printf("a full pattern (%d notes) is %d characters of tape text\n", ro_count(&a), len);
    assert(len < RO_TEXT - 1 && len < 1024 && "two patterns, with played timing, fit the tape's 4 KiB with room for other packs");
    assert(ro_read(&b, text, len) == RO_NOTES && b.bars == 3);
    for (int i = 0; i < RO_NOTES; ++i) assert(a.note[i] == b.note[i]);
    assert(ro_read(&b, "{\"other\":1}", 11) == 0 && b.bars == 2 && "unknown text is an empty two-bar pattern");
    puts("a pattern writes to text and reads back the same");

    static RoPattern p;
    memset((void*)&p, 0, sizeof p);
    p.bars = 1;
    ro_put(&p, 0, 8, 60, 100);
    ro_put(&p, 8, 2, 64, 90);
    ro_put(&p, 30, 4, 67, 80);
    assert(ro_at(&p, 5, 60) == 0 && ro_at(&p, 8, 60) < 0 && ro_at(&p, 9, 64) >= 0);
    RoPlayer r = {};
    for (now = 0; now < 2 * 384; ++now) ro_pulse(&r, &p, record, 0);
    std::vector<Event> on, off;
    for (auto& e : events) (e.on ? on : off).push_back(e);
    printf("one bar, three notes, two times round: %zu starts, %zu ends\n", on.size(), off.size());
    assert(on.size() == 6);
    assert(on[0].pulse == 0 && on[0].pitch == 60 && on[0].vel == 100);
    assert(on[1].pulse == 96 && on[1].pitch == 64);
    assert(on[2].pulse == 360 && on[2].pitch == 67);
    assert(on[3].pulse == 384 && on[3].pitch == 60);
    for (auto& e : off)
        if (e.pitch == 60 && e.pulse < 384) assert(e.pulse == 8 * 12 - 3 && "a note ends a little before its length so a retrigger is clean");
    bool wrapped = false;
    for (auto& e : off) if (e.pitch == 67 && e.pulse > 384) wrapped = true;
    assert(wrapped && "a note held over the loop's end still ends");
    puts("notes start on time, end before their length, and loop");

    events.clear();
    memset((void*)&p, 0, sizeof p);
    p.bars = 1;
    ro_put(&p, 0, 32, 60, 100);
    ro_put(&p, 4, 1, 60, 100);
    RoPlayer q = {};
    for (now = 0; now < 60; ++now) ro_pulse(&q, &p, record, 0);
    assert(events.size() >= 3 && events[0].on && !events[1].on && events[1].pulse == 48 && events[2].on && events[2].pulse == 48);
    puts("a note that starts on a sounding pitch ends it first");

    events.clear();
    ro_stop(&q, record, 0);
    assert(q.pos == 0);
    int still = 0;
    for (int k = 0; k < RO_SOUNDING; ++k) still += q.left[k] > 0;
    assert(still == 0);
    {
        static RoPattern q;
        static RoHistory hist;
        memset((void*)&q, 0, sizeof q);
        memset((void*)&hist, 0, sizeof hist);
        q.bars = 2;
        static RoSnap was;
        auto change = [&](int kind, unsigned ms, auto f) { ro_snap(&was, &q); f(); return ro_remember(&hist, &was, &q, kind, ms); };
        change(1, 0, [&] { ro_put(&q, 0, 2, 60, 100); });
        change(1, 100, [&] { ro_put(&q, 4, 2, 62, 100); });
        int i = ro_at(&q, 4, 62);
        for (int k = 0; k < 5; ++k) change(RO_JOINS, 200 + k * 100, [&] { q.note[i] = ro_pack(4, 3 + k, 62, 100); });
        assert(ro_len(q.note[i]) == 7);
        assert(ro_undo(&hist, &q) && ro_count(&q) == 2 && ro_len(q.note[ro_at(&q, 4, 62)]) == 2 && "a knob turned on undoes in one go");
        assert(ro_undo(&hist, &q) && ro_count(&q) == 1);
        assert(ro_undo(&hist, &q) && ro_count(&q) == 0);
        assert(!ro_undo(&hist, &q) && "nothing more to undo");
        assert(ro_redo(&hist, &q) && ro_count(&q) == 1);
        assert(!change(1, 4000, [&] { ro_split(&q, 0, 70); }) && hist.nr == 2 && "a change that changed nothing is not kept, and redo stays");
        assert(ro_redo(&hist, &q) && ro_count(&q) == 2);
        change(1, 5000, [&] { ro_put(&q, 8, 2, 64, 100); });
        assert(!ro_redo(&hist, &q) && "a new change forgets what could be redone");
        for (int k = 0; k < 30; ++k) change(1, 6000 + k, [&] { ro_put(&q, 10 + k, 1, 40, 100); });
        int undone = 0;
        while (ro_undo(&hist, &q)) ++undone;
        assert(undone == RO_HISTORY && "the history keeps the last twelve");
        puts("undo and redo step through changes, a knob turn as one");
    }
    {
        static RoPattern q;
        static RoClip clip;
        memset((void*)&q, 0, sizeof q);
        q.bars = 4;
        ro_put(&q, 3, 2, 60, 90); ro_put(&q, 20, 4, 64, 70); ro_put(&q, 33, 1, 67, 100);
        ro_copy_bar(&q, 0, &clip);
        assert(clip.count == 2);
        ro_put(&q, 70, 2, 50, 100);
        assert(ro_paste_bar(&q, 2, &clip) == 2);
        assert(ro_at(&q, 67, 60) >= 0 && ro_at(&q, 84, 64) >= 0 && ro_at(&q, 70, 50) < 0 && "the bar pasted over loses its own notes");
        assert(ro_at(&q, 33, 67) >= 0 && ro_count(&q) == 5);
        puts("a bar copies and pastes over another");
    }
    {
        static RoPattern q;
        memset((void*)&q, 0, sizeof q);
        q.bars = 3;
        ro_put(&q, 2, 2, 60, 90); ro_put(&q, 40, 2, 62, 90); ro_put(&q, 45, 2, 64, 90); ro_put(&q, 70, 2, 65, 90);
        assert(ro_clear(&q, 1) == 2 && ro_count(&q) == 2 && ro_at(&q, 2, 60) >= 0 && ro_at(&q, 70, 65) >= 0);
        assert(ro_clear(&q, -1) == 2 && ro_count(&q) == 0);
        puts("a bar, or the whole pattern, clears");
    }
    {
        static RoPattern q;
        static RoClip clip;
        memset((void*)&q, 0, sizeof q);
        q.bars = 2;
        ro_put(&q, 4, 8, 60, 90);
        assert(!ro_split(&q, 4, 60) && "a note is not split at its own start");
        assert(ro_split(&q, 7, 60) && ro_len(q.note[ro_at(&q, 4, 60)]) == 3 && ro_len(q.note[ro_at(&q, 7, 60)]) == 5 && ro_vel(q.note[ro_at(&q, 7, 60)]) == 90);
        assert(ro_join(&q, 4, 60) && ro_count(&q) == 1 && ro_len(q.note[ro_at(&q, 4, 60)]) == 8);
        ro_put(&q, 20, 2, 60, 90);
        assert(ro_join(&q, 5, 60) && ro_count(&q) == 1 && ro_len(q.note[ro_at(&q, 4, 60)]) == 18 && "a join reaches across a gap to the next note");
        assert(!ro_join(&q, 4, 60) && "nothing after it to join");
        ro_put(&q, 40, 2, 64, 90);
        ro_copy_all(&q, &clip);
        ro_clear(&q, -1);
        assert(ro_count(&q) == 0 && ro_paste_bar(&q, 7, &clip) == 2 && ro_at(&q, 40, 64) >= 0 && ro_at(&q, 4, 60) >= 0 && "lift all drops back where it was");
        puts("notes split and join; the whole pattern lifts and drops back");
    }
    {
        static RoPattern q;
        memset((void*)&q, 0, sizeof q);
        q.bars = 4;
        RoPlayer r = {}, quiet = {};
        for (int k = 0; k < 3 * 384 + 100; ++k) { ro_skip(&quiet, &q); ro_pulse(&r, &q, record, 0); }
        assert(quiet.pos == r.pos && "the instrument the unit is not on keeps the same place");
        q.bars = 2;
        ro_pulse(&r, &q, record, 0);
        assert(r.pos == 384 + 101 && "a shorter loop keeps the place within the bar");
        puts("the place holds across instruments and a shorter loop");
    }
    {
        static RoPattern q;
        memset((void*)&q, 0, sizeof q);
        q.bars = 2;
        assert(ro_next(&q, 0, 60, 1) < 0);
        ro_put(&q, 8, 2, 60, 90); ro_put(&q, 8, 2, 64, 90); ro_put(&q, 20, 2, 55, 90);
        assert(ro_start(q.note[ro_next(&q, 0, 0, 1)]) == 8 && ro_pitch(q.note[ro_next(&q, 0, 0, 1)]) == 60);
        assert(ro_pitch(q.note[ro_next(&q, 8, 60, 1)]) == 64 && "a chord steps note by note");
        assert(ro_start(q.note[ro_next(&q, 8, 64, 1)]) == 20);
        assert(ro_start(q.note[ro_next(&q, 20, 55, 1)]) == 8 && ro_pitch(q.note[ro_next(&q, 20, 55, 1)]) == 60 && "round to the first");
        assert(ro_pitch(q.note[ro_next(&q, 8, 64, -1)]) == 60);
        assert(ro_start(q.note[ro_next(&q, 8, 60, -1)]) == 20 && "round to the last");
        puts("the cursor steps from note to note");
    }
    {
        static RoPattern q;
        static RoGrab g;
        memset((void*)&q, 0, sizeof q);
        memset((void*)&g, 0, sizeof g);
        q.bars = 2;
        int a = ro_put(&q, 0, 4, 60, 90), b = ro_put(&q, 8, 2, 64, 80);
        ro_put(&q, 40, 2, 67, 70);
        assert(ro_grab_bar(&q, &g, 0) == 2 && ro_held(&g, a) && ro_held(&g, b));
        int steps = 4, pitches = 12;
        assert(ro_shift(&q, &g, &steps, &pitches) && steps == 4 && pitches == 12);
        assert(ro_at(&q, 4, 72) == a && ro_len(q.note[a]) == 4 && ro_vel(q.note[a]) == 90 && ro_at(&q, 12, 76) == b);
        assert(ro_at(&q, 40, 67) >= 0 && "a note not held stays");
        steps = -100; pitches = 100;
        assert(ro_shift(&q, &g, &steps, &pitches) && steps == -4 && pitches == 127 - 76 && "the edges stop them all together");
        steps = -1; pitches = 1;
        assert(!ro_shift(&q, &g, &steps, &pitches) && "nothing moves past the edge");
        int c = RO_NOTES - 1;
        q.note[c] = ro_pack(8, 1, 127, 50);
        memset((void*)&g, 0, sizeof g);
        ro_hold(&g, b);
        assert(ro_settle(&q, &g) == 8 && !q.note[c] && q.note[b] && "a note put down over another takes its place");
        memset((void*)&g, 0, sizeof g);
        assert(ro_grab_bar(&q, &g, -1) == ro_count(&q));
        puts("held notes move together, stop at the edges and settle");
        static RoClip clip;
        ro_let_all_go(&g);
        for (int i = 0; i < RO_NOTES; ++i) q.note[i] = 0;
        int x = ro_put(&q, 10, 2, 60, 90), y = ro_put(&q, 14, 4, 67, 70);
        ro_put(&q, 12, 2, 64, 80);
        ro_hold(&g, x); ro_hold(&g, y);
        assert(ro_lift_held(&q, &g, &clip) == 2 && ro_count(&q) == 1 && g.count == 0 && clip.loose);
        int last = 0;
        assert(ro_paste_at(&q, 100, &clip, &last) == 2 && last == 104 && ro_at(&q, 100, 60) >= 0 && ro_at(&q, 104, 67) >= 0 && ro_count(&q) == 3);
        assert(ro_paste_at(&q, RO_STEPS - 2, &clip, &last) == 1 && "notes past bar 8 are left out");
        q.note[x] = 0;
        ro_hold(&g, x);
        ro_let_gone_go(&q, &g);
        assert(g.count == 0 && "an emptied slot is let go");
        puts("chosen notes lift into a loose clip and drop at the cursor");
        assert(ro_snap_len(3, 1, 2) == 4 && ro_snap_len(3, -1, 2) == 2 && ro_snap_len(4, 1, 2) == 6 && ro_snap_len(2, -1, 2) == 2 && ro_snap_len(1, -1, 1) == 1);
        assert(ro_snap_len(5, 1, 4) == 8 && ro_snap_len(5, -1, 4) == 4 && ro_snap_len(RO_STEPS, 1, 8) == RO_STEPS);
        puts("lengths step onto the grid");
    }
    {
        static RoPattern q;
        static RoGrab g;
        memset((void*)&q, 0, sizeof q);
        memset((void*)&g, 0, sizeof g);
        q.bars = 1;
        int a = ro_put(&q, 0, 4, 60, 90), b = ro_put(&q, 8, 2, 64, 120), c = ro_put(&q, 16, 2, 67, 70);
        ro_hold(&g, a);
        ro_hold(&g, b);
        assert(ro_reshape(&q, &g, 4, 0) && ro_len(q.note[a]) == 8 && ro_len(q.note[b]) == 6 && ro_len(q.note[c]) == 2);
        assert(ro_start(q.note[a]) == 0 && ro_pitch(q.note[b]) == 64 && ro_vel(q.note[a]) == 90 && "only the length changes");
        assert(ro_reshape(&q, &g, -100, 0) && ro_len(q.note[a]) == 1 && ro_len(q.note[b]) == 1 && "no shorter than a step");
        assert(ro_reshape(&q, &g, 0, 12) && ro_vel(q.note[a]) == 102 && ro_vel(q.note[b]) == 127 && ro_vel(q.note[c]) == 70);
        assert(!ro_reshape(&q, &g, -5, 0) && "nothing changes at the edge");
        puts("held notes take a new length and velocity together");
    }
    {
        static RoPattern q;
        memset((void*)&q, 0, sizeof q);
        q.bars = 3;
        ro_put(&q, 0, 2, 60, 90); ro_put(&q, 70, 2, 62, 90); ro_put(&q, 100, 2, 50, 90);
        assert(ro_double(&q) && q.bars == 6 && ro_at(&q, 96, 60) >= 0 && ro_at(&q, 166, 62) >= 0);
        assert(ro_at(&q, 100, 50) < 0 && "what lay past the loop is copied over");
        assert(ro_double(&q) && q.bars == 8 && ro_at(&q, 192, 60) >= 0 && ro_count(&q) == 5);
        assert(!ro_double(&q) && "eight bars is the most");
        puts("the loop doubles, up to eight bars");
    }
    {
        static RoPattern f, g;
        memset((void*)&f, 0, sizeof f);
        f.bars = 1;
        int a = ro_put(&f, 4, 2, 60, 100, -5), b = ro_put(&f, 2, 2, 62, 100, 7);
        assert(ro_when(&f, f.note[a], f.off[a]) == 48 && "loose 0: on the grid");
        f.loose = 8;
        assert(ro_when(&f, f.note[a], f.off[a]) == 43 && ro_when(&f, f.note[b], f.off[b]) == 31 && "loose 8: as played");
        f.loose = 4;
        assert(ro_when(&f, f.note[b], f.off[b]) == 27 && "half way");
        f.loose = 0; f.swing = 12;
        assert(ro_when(&f, f.note[b], f.off[b]) == 36 && ro_when(&f, f.note[a], f.off[a]) == 48 && "1/16 swing waits the off-beat sixteenth only");
        f.swing_grid = 1;
        assert(ro_when(&f, f.note[a], f.off[a]) == 72 && ro_when(&f, f.note[b], f.off[b]) == 24 && "1/8 swing, twice as far, on the off-beat eighth");
        f.loose = 6;
        char t[RO_TEXT];
        int n = ro_write(&f, t, sizeof t);
        assert(ro_read(&g, t, n) == 2 && g.loose == 6 && g.swing == 12 && g.swing_grid == 1);
        for (int i = 0; i < 2; ++i) assert(g.off[i] == f.off[ro_at(&f, ro_start(g.note[i]), ro_pitch(g.note[i]))]);
        const char* v1 = "{\"v\":1,\"bars\":2,\"n\":\"AAAAA\"}";
        assert(ro_read(&g, v1, (int)strlen(v1)) == 1 && g.off[0] == 0 && g.loose == 0 && g.swing == 0 && "version 1 still reads, on the grid");
        RoHistory hist = {};
        RoSnap was;
        ro_snap(&was, &f);
        assert(ro_snap_feel(&f) && f.off[a] == 0);
        ro_remember(&hist, &was, &f, 1, 0);
        ro_undo(&hist, &f);
        assert(f.off[a] == -5 && f.off[b] == 7 && "undo brings the played timing back");
        f.loose = 8;
        RoPlayer r = {};
        events.clear();
        for (now = 0; now < 384; ++now) ro_pulse(&r, &f, record, 0);
        int on60 = -1;
        for (auto& e : events) if (e.on && e.pitch == 60) on60 = e.pulse;
        assert(on60 == 72 + 0 - 5 + 0 && "the player plays a note as played, swung");
        puts("played timing: loose to tight, swing, kept in the text, undone, played");
    }
    puts("roll: all checks passed");
}
