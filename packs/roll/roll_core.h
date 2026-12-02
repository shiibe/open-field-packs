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

struct RoPattern {
    volatile ro_u32 note[RO_NOTES];
    volatile int bars;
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
static inline int ro_put(RoPattern* p, int start, int len, int pitch, int vel) {
    int free = -1;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && ro_start(w) == start && ro_pitch(w) == pitch) { free = i; break; }
        if (!w && free < 0) free = i;
    }
    if (free >= 0) p->note[free] = ro_pack(ro_pick(start, 0, RO_STEPS - 1), ro_pick(len, 1, RO_STEPS), ro_pick(pitch, 0, 127), ro_pick(vel, 1, 127));
    return free;
}

static inline int ro_count(const RoPattern* p) {
    int n = 0;
    for (int i = 0; i < RO_NOTES; ++i) n += p->note[i] != 0;
    return n;
}

// The pattern as text kept in the tape: {"v":1,"bars":B,"n":"..."} with five characters a note (30 bits, URL-safe base64).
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
    static const char head[] = "{\"v\":1,\"bars\":";
    int at = 0;
    for (int i = 0; head[i] && at < room - 1; ++i) out[at++] = head[i];
    int bars = ro_pick(p->bars, 1, RO_BARS_MOST);
    if (at < room - 1) out[at++] = (char)('0' + bars);
    static const char mid[] = ",\"n\":\"";
    for (int i = 0; mid[i] && at < room - 1; ++i) out[at++] = mid[i];
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (!w || at + 7 > room) continue;
        for (int k = 4; k >= 0; --k) out[at++] = RO_ABC[(w >> (6 * k)) & 63u];
    }
    if (at < room - 2) { out[at++] = '"'; out[at++] = '}'; }
    out[at < room ? at : room - 1] = 0;
    return at;
}

// Reads what ro_write wrote; anything else leaves an empty two-bar pattern. Answers the notes read.
static inline int ro_read(RoPattern* p, const char* text, int len) {
    for (int i = 0; i < RO_NOTES; ++i) p->note[i] = 0;
    p->bars = 2;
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
    return got;
}

// The player for one instrument: where it is in the loop (in pulses, 96 a beat) and the notes sounding.
struct RoPlayer {
    int pos;
    int pitch[RO_SOUNDING], left[RO_SOUNDING];
};

typedef void (*ro_note_fn)(void* ctx, int on, int pitch, int vel);

static inline void ro_stop(RoPlayer* r, ro_note_fn emit, void* ctx) {
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (r->left[k] > 0) { emit(ctx, 0, r->pitch[k], 0); r->left[k] = 0; }
    r->pos = 0;
}

// One clock pulse: ends what is due, starts what begins at this pulse, then moves on, round the loop.
static inline void ro_pulse(RoPlayer* r, const RoPattern* p, ro_note_fn emit, void* ctx) {
    int loop = ro_pick(p->bars, 1, RO_BARS_MOST) * RO_BAR * RO_UNIT;
    if (r->pos >= loop) r->pos = 0;
    for (int k = 0; k < RO_SOUNDING; ++k)
        if (r->left[k] > 0 && --r->left[k] == 0) emit(ctx, 0, r->pitch[k], 0);
    int units = 0, rest = r->pos;
    while (rest >= RO_UNIT) { rest -= RO_UNIT; ++units; }
    if (!rest)
        for (int i = 0; i < RO_NOTES; ++i) {
            ro_u32 w = p->note[i];
            if (!w || ro_start(w) != units) continue;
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
// the last (a knob turned on) joins it, so a turn undoes in one go.
enum { RO_HISTORY = 12, RO_JOIN_MS = 1000, RO_JOINS = 10 };
struct RoSnap { ro_u32 note[RO_NOTES]; int bars; };
struct RoHistory {
    RoSnap undo[RO_HISTORY], redo[RO_HISTORY];
    int nu, nr, kind;
    ro_u32 at;
};

static inline void ro_snap(RoSnap* s, const RoPattern* p) {
    for (int i = 0; i < RO_NOTES; ++i) s->note[i] = p->note[i];
    s->bars = p->bars;
}

static inline void ro_restore(RoPattern* p, const RoSnap* s) {
    for (int i = 0; i < RO_NOTES; ++i) p->note[i] = s->note[i];
    p->bars = s->bars;
}

static inline void ro_push(RoSnap* stack, int* n, const RoPattern* p) {
    if (*n == RO_HISTORY) {
        for (int k = 1; k < RO_HISTORY; ++k) {
            for (int i = 0; i < RO_NOTES; ++i) stack[k - 1].note[i] = stack[k].note[i];
            stack[k - 1].bars = stack[k].bars;
        }
        --*n;
    }
    ro_snap(&stack[(*n)++], p);
}

// Called before a change of `kind` (kinds from RO_JOINS up join a run of the same kind).
static inline void ro_remember(RoHistory* h, const RoPattern* p, int kind, ro_u32 ms) {
    if (kind >= RO_JOINS && kind == h->kind && ms - h->at < (ro_u32)RO_JOIN_MS) { h->at = ms; return; }
    ro_push(h->undo, &h->nu, p);
    h->nr = 0;
    h->kind = kind;
    h->at = ms;
}

static inline int ro_undo(RoHistory* h, RoPattern* p) {
    if (!h->nu) return 0;
    ro_push(h->redo, &h->nr, p);
    ro_restore(p, &h->undo[--h->nu]);
    h->kind = 0;
    return 1;
}

static inline int ro_redo(RoHistory* h, RoPattern* p) {
    if (!h->nr) return 0;
    ro_push(h->undo, &h->nu, p);
    ro_restore(p, &h->redo[--h->nr]);
    h->kind = 0;
    return 1;
}

// Copy and paste a bar: the notes that start in it, their starts kept within the bar.
struct RoClip { ro_u32 note[RO_NOTES]; int count, whole; };

static inline void ro_copy_bar(const RoPattern* p, int bar, RoClip* clip) {
    clip->count = 0;
    clip->whole = 0;
    for (int i = 0; i < RO_NOTES; ++i) {
        ro_u32 w = p->note[i];
        if (w && (ro_start(w) >> 5) == bar) clip->note[clip->count++] = ro_pack(ro_start(w) & 31, ro_len(w), ro_pitch(w), ro_vel(w));
    }
}

// The bar's own notes go, the clip's take their place (as many as there is room for). Answers the notes pasted.
static inline int ro_paste_bar(RoPattern* p, int bar, const RoClip* clip) {
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i] && (clip->whole || (ro_start(p->note[i]) >> 5) == bar)) p->note[i] = 0;
    int put = 0, at = clip->whole ? 0 : bar * RO_BAR;
    for (int k = 0; k < clip->count; ++k) {
        ro_u32 w = clip->note[k];
        if (ro_put(p, at + ro_start(w), ro_len(w), ro_pitch(w), ro_vel(w)) >= 0) ++put;
    }
    return put;
}

// The whole pattern held as it lies, to drop back where it was.
static inline void ro_copy_all(const RoPattern* p, RoClip* clip) {
    clip->count = 0;
    clip->whole = 1;
    for (int i = 0; i < RO_NOTES; ++i)
        if (p->note[i]) clip->note[clip->count++] = p->note[i];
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
