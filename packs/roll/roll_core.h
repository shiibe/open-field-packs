#pragma once

typedef unsigned int ro_u32;

// A note in one word, so the clock thread reads it whole while the page edits: bit 31 says the slot is used, then the
// start (8 bits, in 32nds), the length less one (8 bits, in 32nds), the pitch (7) and the velocity less one (7).
enum { RO_NOTES = 160, RO_UNIT = 12, RO_BAR = 32, RO_BARS_MOST = 8, RO_STEPS = RO_BAR * RO_BARS_MOST, RO_SOUNDING = 24 };
enum { RO_TEXT = 1100 };

static inline ro_u32 ro_pack(int start, int len, int pitch, int vel) {
    return 0x80000000u | ((ro_u32)start & 255u) << 22 | ((ro_u32)(len - 1) & 255u) << 14 | ((ro_u32)pitch & 127u) << 7 | ((ro_u32)(vel - 1) & 127u);
}
static inline int ro_start(ro_u32 w) { return (int)((w >> 22) & 255u); }
static inline int ro_len(ro_u32 w) { return (int)((w >> 14) & 255u) + 1; }
static inline int ro_pitch(ro_u32 w) { return (int)((w >> 7) & 127u); }
static inline int ro_vel(ro_u32 w) { return (int)(w & 127u) + 1; }

// Each note's played timing: pulses from its step, -32 to 31. How the pattern plays it: `loose` 0 (on the grid) to 8
// (as played), in eighths; `swing` 0 to 12, the pulses each second 1/16 waits (twice that for 1/8); `swing_grid` 0 1/16,
// 1 1/8.
enum { RO_OFF_LOW = -32, RO_OFF_HIGH = 31, RO_LOOSE_MOST = 8, RO_SWING_MOST = 12 };
struct RoPattern {
    volatile ro_u32 note[RO_NOTES];
    volatile int bars;
    volatile signed char off[RO_NOTES];
    volatile int loose, swing, swing_grid;
};

static inline int ro_pick(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

// The note covering (step, pitch), or -1.
static inline int ro_at(const RoPattern* p, int step, int pitch) {
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && ro_pitch(w) == pitch && step >= ro_start(w) && step < ro_start(w) + ro_len(w)) return i;
    }
    return -1;
}

// Puts a note in a free slot (one already starting there on that pitch is replaced); -1 when the pattern is full.
static inline int ro_put(RoPattern* p, int start, int len, int pitch, int vel, int off = 0) {
    int free = -1;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && ro_start(w) == start && ro_pitch(w) == pitch) { free = i; break; }
        if (!w && free < 0) free = i;
    }
    if (free >= 0) p->off[free] = (signed char)ro_pick(off, RO_OFF_LOW, RO_OFF_HIGH);
    if (free >= 0) p->note[free] = ro_pack(ro_pick(start, 0, RO_STEPS - 1), ro_pick(len, 1, RO_STEPS), ro_pick(pitch, 0, 127), ro_pick(vel, 1, 127));
    return free;
}

static inline int ro_count(const RoPattern* p) {
    int n = 0;
    for (int i = 0; i < RO_NOTES; ++i) n += p->note[i] != 0;
    return n;
}

// The pattern as text kept in the tape: {"v":2,"bars":B,"feel":"LSG","n":"...","o":"..."}: five characters a note (30
// bits, URL-safe base64), then one a note for its played timing (+32), in the same order; feel is loose, swing and the
// swing's grid, a character each. Version 1 had no feel and no timing. A roll before version 4 reads bars and notes.
static const char RO_ABC[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static inline int ro_digit(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

static inline int ro_write(const RoPattern* p, char* out, int room) {
    static const char head[] = "{\"v\":2,\"bars\":";
    int at = 0;
    for (int i = 0; head[i] && at < room - 1; ++i) out[at++] = head[i];
    int bars = ro_pick(p->bars, 1, RO_BARS_MOST);
    if (at < room - 1) out[at++] = (char)('0' + bars);
    static const char feel[] = ",\"feel\":\"";
    for (int i = 0; feel[i] && at < room - 1; ++i) out[at++] = feel[i];
    if (at + 4 < room) {
        out[at++] = RO_ABC[ro_pick(p->loose, 0, RO_LOOSE_MOST)];
        out[at++] = RO_ABC[ro_pick(p->swing, 0, RO_SWING_MOST)];
        out[at++] = RO_ABC[p->swing_grid ? 1 : 0];
        out[at++] = '"';
    }
    static const char mid[] = ",\"n\":\"";
    for (int i = 0; mid[i] && at < room - 1; ++i) out[at++] = mid[i];
    int kept = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || at + 5 + kept + 1 + 9 > room) continue;   // its five, every kept note's timing, the ends
        for (int k = 4; k >= 0; --k) out[at++] = RO_ABC[(w >> (6 * k)) & 63u];
        ++kept;
    }
    static const char offs[] = "\",\"o\":\"";
    for (int i = 0; offs[i] && at < room - 1; ++i) out[at++] = offs[i];
    for (int i = 0, n = 0; i < RO_NOTES && n < kept; ++i)
        if (p->note[i]) { out[at++] = RO_ABC[ro_pick(p->off[i] - RO_OFF_LOW, 0, 63)]; ++n; }
    if (at < room - 2) { out[at++] = '"'; out[at++] = '}'; }
    out[at < room ? at : room - 1] = 0;
    return at;
}

// Reads what ro_write wrote; anything else leaves an empty two-bar pattern. Answers the notes read.
static inline int ro_find(const char* text, int len, const char* key) {   // just past "key":
    for (int at = 0; at < len; ++at) {
        int k = 0;
        while (key[k] && at + k < len && text[at + k] == key[k]) ++k;
        if (!key[k]) return at + k;
    }
    return -1;
}

static inline int ro_read(RoPattern* p, const char* text, int len) {
    for (int i = 0; i < RO_NOTES; ++i) { p->note[i] = 0; p->off[i] = 0; }
    p->bars = 2;
    p->loose = p->swing = p->swing_grid = 0;
    int f = ro_find(text, len, "\"feel\":\"");
    if (f >= 0 && f + 3 <= len) {
        int l = ro_digit(text[f]), w = ro_digit(text[f + 1]), g = ro_digit(text[f + 2]);
        if (l >= 0 && l <= RO_LOOSE_MOST) p->loose = l;
        if (w >= 0 && w <= RO_SWING_MOST) p->swing = w;
        p->swing_grid = g == 1;
    }
    int at = 0, got = 0;
    for (; at + 7 < len; ++at)
        if (text[at] == '"' && text[at + 1] == 'b' && text[at + 2] == 'a' && text[at + 3] == 'r' && text[at + 4] == 's' && text[at + 5] == '"' && text[at + 6] == ':') {
            int b = text[at + 7] - '0';
            if (b >= 1 && b <= RO_BARS_MOST) p->bars = b;
            break;
        }
    for (at = 0; at + 4 < len; ++at)
        if (text[at] == '"' && text[at + 1] == 'n' && text[at + 2] == '"' && text[at + 3] == ':' && text[at + 4] == '"') { at += 5; break; }
    while (at + 5 <= len && got < RO_NOTES) {
        ro_u32 w = 0;
        int ok = 1;
        for (int k = 0; k < 5; ++k) {
            int d = ro_digit(text[at + k]);
            if (d < 0) { ok = 0; break; }
            w = (w << 6) | (ro_u32)d;
        }
        if (!ok) break;
        p->note[got++] = 0x80000000u | w;
        at += 5;
    }
    int o = ro_find(text, len, "\"o\":\"");
    for (int i = 0; o >= 0 && i < got && o + i < len; ++i) {
        int d = ro_digit(text[o + i]);
        if (d < 0) break;
        p->off[i] = (signed char)(d + RO_OFF_LOW);
    }
    return got;
}

// The player for one instrument: where it is in the loop (in pulses, 96 a beat) and the notes sounding.
struct RoPlayer {
    int pos;
    int pitch[RO_SOUNDING], left[RO_SOUNDING];
};

typedef void (*ro_note_fn)(void* ctx, int on, int pitch, int vel);

// Ends what sounds, keeping the place.
static inline void ro_hush(RoPlayer* r, ro_note_fn emit, void* ctx) {
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (r->left[k] > 0) { emit(ctx, 0, r->pitch[k], 0); r->left[k] = 0; }
}

static inline void ro_stop(RoPlayer* r, ro_note_fn emit, void* ctx) {
    ro_hush(r, emit, ctx);
    r->pos = 0;
}

// The pulse a note plays at: its step, its played timing as loose as the pattern says, and the swing.
static inline int ro_when(const RoPattern* p, ro_u32 w, int off) {
    int s = ro_start(w), half = p->swing_grid ? 4 : 2;
    int at = s * RO_UNIT + off * ro_pick(p->loose, 0, RO_LOOSE_MOST) / 8;
    if ((s & (half * 2 - 1)) == half) at += ro_pick(p->swing, 0, RO_SWING_MOST) << (p->swing_grid ? 1 : 0);
    return at;
}

// One clock pulse: ends what is due, starts what begins at this pulse, then moves on, round the loop.
static inline int ro_loop(const RoPattern* p) { return ro_pick(p->bars, 1, RO_BARS_MOST) * RO_BAR * RO_UNIT; }

// Round the loop, keeping the place within the bar when the loop gets shorter.
static inline void ro_wrap(RoPlayer* r, const RoPattern* p) {
    int loop = ro_loop(p);
    while (r->pos >= loop) r->pos -= loop;
}

// A pulse that plays nothing: the instrument the unit is not on keeps its place.
static inline void ro_skip(RoPlayer* r, const RoPattern* p) {
    ro_wrap(r, p);
    ++r->pos;
}

// A slot marked in `once` (if given) is passed over the next time it comes round, and the mark goes: a note just
// recorded ahead of the playhead, already heard as it was played.
static inline void ro_pulse(RoPlayer* r, const RoPattern* p, ro_note_fn emit, void* ctx, volatile unsigned char* once = 0) {
    ro_wrap(r, p);
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (r->left[k] > 0 && --r->left[k] == 0) emit(ctx, 0, r->pitch[k], 0);
    int loop = ro_loop(p), steps = ro_pick(p->bars, 1, RO_BARS_MOST) * RO_BAR;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || ro_start(w) >= steps) continue;
        int at = ro_when(p, w, p->off[i]);
        if (at < 0) at += loop;
        else if (at >= loop) at -= loop;
        if (at != r->pos) continue;
        if (once && once[i]) { once[i] = 0; continue; }
        int pitch = ro_pitch(w), free = -1;
        for (int k = 0; k < RO_SOUNDING; ++k) {
            if (r->left[k] > 0 && r->pitch[k] == pitch) { emit(ctx, 0, pitch, 0); r->left[k] = 0; }
            if (r->left[k] <= 0 && free < 0) free = k;
        }
        if (free < 0) continue;
        emit(ctx, 1, pitch, ro_vel(w));
        r->pitch[free] = pitch;
        r->left[free] = ro_len(w) * RO_UNIT - (RO_UNIT >> 2);
    }
    ++r->pos;
}

// Undo and redo: whole patterns kept before each change, a few deep. A change of the same kind made within a second of
// the last (a knob turned on) joins it, so a turn undoes in one go; a change that changed nothing is not kept.
enum { RO_HISTORY = 12, RO_JOIN_MS = 1000, RO_JOINS = 16 };
struct RoSnap { ro_u32 note[RO_NOTES]; int bars; signed char off[RO_NOTES]; int loose, swing, swing_grid; };
struct RoHistory {
    RoSnap undo[RO_HISTORY], redo[RO_HISTORY], now;
    int nu, nr, kind;
    ro_u32 at;
};

static inline void ro_snap(RoSnap* s, const RoPattern* p) {
    for (int i = 0; i < RO_NOTES; ++i) { s->note[i] = p->note[i]; s->off[i] = p->off[i]; }
    s->bars = p->bars;
    s->loose = p->loose; s->swing = p->swing; s->swing_grid = p->swing_grid;
}

static inline void ro_restore(RoPattern* p, const RoSnap* s) {
    for (int i = 0; i < RO_NOTES; ++i) { p->off[i] = s->off[i]; p->note[i] = s->note[i]; }
    p->bars = s->bars;
    p->loose = s->loose; p->swing = s->swing; p->swing_grid = s->swing_grid;
}

static inline int ro_same(const RoSnap* s, const RoPattern* p) {
    if (s->bars != p->bars || s->loose != p->loose || s->swing != p->swing || s->swing_grid != p->swing_grid) return 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (s->note[i] != p->note[i] || (s->note[i] && s->off[i] != p->off[i])) return 0;
    return 1;
}

static inline void ro_keep(RoSnap* to, const RoSnap* from) {
    for (int i = 0; i < RO_NOTES; ++i) { to->note[i] = from->note[i]; to->off[i] = from->off[i]; }
    to->bars = from->bars;
    to->loose = from->loose; to->swing = from->swing; to->swing_grid = from->swing_grid;
}

static inline void ro_push(RoSnap* stack, int* n, const RoSnap* s) {
    if (*n == RO_HISTORY) {
        for (int k = 1; k < RO_HISTORY; ++k) ro_keep(&stack[k - 1], &stack[k]);
        --*n;
    }
    ro_keep(&stack[(*n)++], s);
}

// Called after a change of `kind` with the pattern as it was before (kinds from RO_JOINS up join a run of the same
// kind). Answers 0 when the pattern did not change.
static inline int ro_remember(RoHistory* h, const RoSnap* before, const RoPattern* p, int kind, ro_u32 ms) {
    if (ro_same(before, p)) return 0;
    if (kind < RO_JOINS || kind != h->kind || ms - h->at >= (ro_u32)RO_JOIN_MS) {
        ro_push(h->undo, &h->nu, before);
        h->nr = 0;
        h->kind = kind;
    }
    h->at = ms;
    return 1;
}

static inline int ro_undo(RoHistory* h, RoPattern* p) {
    if (!h->nu) return 0;
    ro_snap(&h->now, p);
    ro_push(h->redo, &h->nr, &h->now);
    ro_restore(p, &h->undo[--h->nu]);
    h->kind = 0;
    return 1;
}

static inline int ro_redo(RoHistory* h, RoPattern* p) {
    if (!h->nr) return 0;
    ro_snap(&h->now, p);
    ro_push(h->undo, &h->nu, &h->now);
    ro_restore(p, &h->redo[--h->nr]);
    h->kind = 0;
    return 1;
}

// Copy and paste a bar: the notes that start in it, their starts kept within the bar. A loose clip holds chosen
// notes, their starts counted from the first one's.
struct RoClip { ro_u32 note[RO_NOTES]; signed char off[RO_NOTES]; int count, whole, loose; };

static inline void ro_copy_bar(const RoPattern* p, int bar, RoClip* clip) {
    clip->count = 0;
    clip->whole = clip->loose = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && (ro_start(w) >> 5) == bar) { clip->off[clip->count] = p->off[i]; clip->note[clip->count++] = ro_pack(ro_start(w) & 31, ro_len(w), ro_pitch(w), ro_vel(w)); }
    }
}

// The bar's own notes go, the clip's take their place (as many as there is room for). Answers the notes pasted.
static inline int ro_paste_bar(RoPattern* p, int bar, const RoClip* clip) {
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && (clip->whole || (ro_start(p->note[i]) >> 5) == bar)) p->note[i] = 0;
    int put = 0, at = clip->whole ? 0 : bar * RO_BAR;
    for (int k = 0; k < clip->count; ++k) {
        ro_u32 w = clip->note[k];
        if (ro_put(p, at + ro_start(w), ro_len(w), ro_pitch(w), ro_vel(w), clip->off[k]) >= 0) ++put;
    }
    return put;
}

// The whole pattern held as it lies, to drop back where it was.
static inline void ro_copy_all(const RoPattern* p, RoClip* clip) {
    clip->count = 0;
    clip->whole = 1;
    clip->loose = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i]) { clip->off[clip->count] = p->off[i]; clip->note[clip->count++] = p->note[i]; }
}

// Splits the note under (step, pitch) in two at `step`; answers 0 when no note runs across it.
static inline int ro_split(RoPattern* p, int step, int pitch) {
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || ro_pitch(w) != pitch || step <= ro_start(w) || step >= ro_start(w) + ro_len(w)) continue;
        int end = ro_start(w) + ro_len(w);
        p->note[i] = ro_pack(ro_start(w), step - ro_start(w), pitch, ro_vel(w));
        if (ro_put(p, step, end - step, pitch, ro_vel(w)) < 0) { p->note[i] = w; return 0; }
        return 1;
    }
    return 0;
}

// Joins the note under (step, pitch) with the next one on its pitch: it runs on to that note's end, which goes.
static inline int ro_join(RoPattern* p, int step, int pitch) {
    int i = ro_at(p, step, pitch), next = -1;
    if (i < 0) return 0;
    ro_u32 w = p->note[i];
    for (int k = 0; k < RO_NOTES; ++k) {
        ro_u32 v = p->note[k];
        if (k == i || !v || ro_pitch(v) != pitch || ro_start(v) < ro_start(w) + ro_len(w)) continue;
        if (next < 0 || ro_start(v) < ro_start(p->note[next])) next = k;
    }
    if (next < 0) return 0;
    ro_u32 v = p->note[next];
    p->note[next] = 0;
    p->note[i] = ro_pack(ro_start(w), ro_start(v) + ro_len(v) - ro_start(w), pitch, ro_vel(w));
    return 1;
}

// Clears the notes that start in a bar, or (bar -1) the whole pattern. Answers how many went.
static inline int ro_clear(RoPattern* p, int bar) {
    int gone = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && (bar < 0 || (ro_start(p->note[i]) >> 5) == bar)) { p->note[i] = 0; ++gone; }
    return gone;
}

// The note after (dir 1) or before (dir -1) the place (step, pitch), in order of start then pitch, round the pattern;
// -1 when there is none.
static inline int ro_next(const RoPattern* p, int step, int pitch, int dir) {
    int here = step * 128 + pitch, best = -1, best_d = 0, round = -1, round_d = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w) continue;
        int d = (ro_start(w) * 128 + ro_pitch(w) - here) * dir;
        if (d > 0 && (best < 0 || d < best_d)) { best = i; best_d = d; }
        if (d <= 0 && (round < 0 || d < round_d)) { round = i; round_d = d; }
    }
    return best >= 0 ? best : round;
}

// Notes chosen to change or move together, by slot.
struct RoGrab { ro_u32 held[(RO_NOTES + 31) >> 5]; int count; };

static inline int ro_held(const RoGrab* g, int i) { return (int)(g->held[i >> 5] >> (i & 31) & 1u); }

static inline void ro_hold(RoGrab* g, int i) {
    if (ro_held(g, i)) return;
    g->held[i >> 5] |= 1u << (i & 31);
    ++g->count;
}

static inline void ro_let_go(RoGrab* g, int i) {
    if (!ro_held(g, i)) return;
    g->held[i >> 5] &= ~(1u << (i & 31));
    --g->count;
}

static inline void ro_let_all_go(RoGrab* g) {
    for (int k = 0; k < (RO_NOTES + 31) >> 5; ++k) g->held[k] = 0;
    g->count = 0;
}

// Lets go of the slots whose notes went, so a note put there later isn't held.
static inline void ro_let_gone_go(const RoPattern* p, RoGrab* g) {
    for (int i = 0; i < RO_NOTES; ++i)
        if (!p->note[i]) ro_let_go(g, i);
}

// The held notes into a loose clip and out of the pattern. Answers how many.
static inline int ro_lift_held(RoPattern* p, RoGrab* g, RoClip* clip) {
    int first = RO_STEPS;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && ro_held(g, i) && ro_start(p->note[i]) < first) first = ro_start(p->note[i]);
    clip->count = 0;
    clip->whole = 0;
    clip->loose = 1;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || !ro_held(g, i)) continue;
        clip->off[clip->count] = p->off[i];
        clip->note[clip->count++] = ro_pack(ro_start(w) - first, ro_len(w), ro_pitch(w), ro_vel(w));
        p->note[i] = 0;
    }
    ro_let_all_go(g);
    return clip->count;
}

// A loose clip dropped with its first note at `step`, over nothing; notes past the eighth bar are left out. Answers
// the notes put and, through `last`, the latest start.
static inline int ro_paste_at(RoPattern* p, int step, const RoClip* clip, int* last) {
    int put = 0;
    *last = step;
    for (int k = 0; k < clip->count; ++k) {
        ro_u32 w = clip->note[k];
        int s = step + ro_start(w);
        if (s >= RO_STEPS || ro_put(p, s, ro_len(w), ro_pitch(w), ro_vel(w), clip->off[k]) < 0) continue;
        ++put;
        if (s > *last) *last = s;
    }
    return put;
}

// Holds the notes that start in a bar, or (bar -1) every note. Answers how many are held.
static inline int ro_grab_bar(const RoPattern* p, RoGrab* g, int bar) {
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && (bar < 0 || (ro_start(p->note[i]) >> 5) == bar)) ro_hold(g, i);
    return g->count;
}

// Moves the held notes by steps and pitches, as far as the edges let them all go; answers through the two what moved.
static inline int ro_shift(RoPattern* p, const RoGrab* g, int* steps, int* pitches) {
    int first = RO_STEPS, last = -1, low = 128, high = -1;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || !ro_held(g, i)) continue;
        if (ro_start(w) < first) first = ro_start(w);
        if (ro_start(w) > last) last = ro_start(w);
        if (ro_pitch(w) < low) low = ro_pitch(w);
        if (ro_pitch(w) > high) high = ro_pitch(w);
    }
    *steps = last < 0 ? 0 : ro_pick(*steps, -first, RO_STEPS - 1 - last);
    *pitches = last < 0 ? 0 : ro_pick(*pitches, -low, 127 - high);
    if (!*steps && !*pitches) return 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && ro_held(g, i)) p->note[i] = ro_pack(ro_start(w) + *steps, ro_len(w), ro_pitch(w) + *pitches, ro_vel(w));
    }
    return 1;
}

// Changes the held notes' lengths by `lengths` steps and velocities by `velocities`, each kept in its range. Answers 0
// when none changed.
static inline int ro_reshape(RoPattern* p, const RoGrab* g, int lengths, int velocities) {
    int changed = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || !ro_held(g, i)) continue;
        ro_u32 v = ro_pack(ro_start(w), ro_pick(ro_len(w) + lengths, 1, RO_STEPS), ro_pitch(w), ro_pick(ro_vel(w) + velocities, 1, 127));
        changed |= v != w;
        p->note[i] = v;
    }
    return changed;
}

// A length moved `d` steps of the grid `unit` (a power of two), onto the grid: one off it goes to the grid's next step.
static inline int ro_snap_len(int len, int d, int unit) {
    int on = d > 0 ? len & ~(unit - 1) : (len + unit - 1) & ~(unit - 1);
    return ro_pick(on + d * unit, unit, RO_STEPS);
}

// The held notes' lengths moved `d` steps of the grid, each onto it. Answers 0 when none changed.
static inline int ro_relength(RoPattern* p, const RoGrab* g, int d, int unit) {
    int changed = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || !ro_held(g, i)) continue;
        ro_u32 v = ro_pack(ro_start(w), ro_snap_len(ro_len(w), d, unit), ro_pitch(w), ro_vel(w));
        changed |= v != w;
        p->note[i] = v;
    }
    return changed;
}

// Puts the held notes down: one that lands where another starts on its pitch takes its place. Answers the latest start.
static inline int ro_settle(RoPattern* p, const RoGrab* g) {
    int last = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || !ro_held(g, i)) continue;
        if (ro_start(w) > last) last = ro_start(w);
        for (int k = 0; k < RO_NOTES; ++k) {
            ro_u32 v = p->note[k];
            if (v && !ro_held(g, k) && ro_start(v) == ro_start(w) && ro_pitch(v) == ro_pitch(w)) p->note[k] = 0;
        }
    }
    return last;
}

// The loop played twice: its bars copied after it (as many as fit in eight), over what lay there. Answers 0 at eight.
static inline int ro_double(RoPattern* p) {
    int bars = ro_pick(p->bars, 1, RO_BARS_MOST), to = bars * 2 > RO_BARS_MOST ? RO_BARS_MOST : bars * 2;
    if (to == bars) return 0;
    int from = bars * RO_BAR, span = (to - bars) * RO_BAR;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && ro_start(p->note[i]) >= from && ro_start(p->note[i]) < from + span) p->note[i] = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && ro_start(w) < span) ro_put(p, ro_start(w) + from, ro_len(w), ro_pitch(w), ro_vel(w), p->off[i]);
    }
    p->bars = to;
    return 1;
}

// Every note onto its step for good: the played timing goes. Answers 0 when there was none.
static inline int ro_snap_feel(RoPattern* p) {
    int changed = 0;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && p->off[i]) { p->off[i] = 0; changed = 1; }
    return changed;
}
