#pragma once
#include "sf2go_font.h"

enum { SG_FRAMES = 128, SG_BEGINS = 1, SG_ENDS = 2, SG_FRESH = 4 };
enum { SG_SOUND = 0, SG_BANK = 1, SG_TONE = 2, SG_GAIN = 3, SG_DISK = 4, SG_RELEASE = 5, SG_BITS = 6, SG_COPY = 7 };
enum { E_DELAY, E_ATTACK, E_HOLD, E_DECAY, E_SUSTAIN, E_RELEASE, E_OFF };

// The font the voices play and its number: the frame thread sets sg_font to 0, waits a block, loads, then sets it
// again with a new number. A voice holding another number has nothing to play.
static const SgFont* volatile sg_font;
static volatile sg_u32 sg_number;
static volatile sg_u32 sg_struck, sg_held;

struct SgVoice {
    sg_u32 number, zones, stage, count, released, amp, cb, gain, bits_phase;
    const SgZone* zone[2];
    sg_u32 idx[2][2], frac[2][2], done[2][2];
    int low[2], held[2];
};

static inline sg_u32 sg_note_of(sg_u32 step) {
    sg_u32 lo = 0, hi = 127;
    while (lo < hi) {
        sg_u32 mid = (lo + hi + 1) >> 1;
        if (SG_EDGE[mid - 1] <= step) lo = mid; else hi = mid - 1;
    }
    return lo;
}

static inline sg_u32 sg_inc(const SgZone* z, sg_u32 step) {
    sg_u32 inc = z->fixed_inc;
    if (!inc) {
        int sh = z->pitch_sh - 32;
        inc = sh >= 32 ? 0 : sg_mulhi(step, z->pitch_m) >> sh;
    }
    return inc > (64u << 16) ? 64u << 16 : inc;
}

// The preset a slot's values name: the frame thread works it out from the values as set, so an LFO or MIDI moving
// the values never changes the instrument under a note.
static inline sg_u32 sg_pick(const SgFont* f, const int* values) {
    sg_u32 bank = (sg_u32)(values[SG_BANK] < 0 ? 0 : values[SG_BANK] > SG_KITS ? SG_KITS : values[SG_BANK]);
    return sg_preset_of(f, bank, (sg_u32)(values[SG_SOUND] < 0 ? 0 : values[SG_SOUND]));
}

static inline void sg_begin(SgVoice* v, const SgFont* f, sg_u32 p, sg_u32 step, sg_u32 velocity) {
    v->zones = 0;
    if (p >= f->presets) return;
    sg_u32 key = sg_note_of(step), vel = velocity >> 24;
    if (vel > 127u) vel = 127u;
    const SgPreset* pr = &f->preset[p];
    for (sg_u32 i = 0; i < pr->zones && v->zones < 2u; ++i) {
        const SgZone* z = &f->zone[pr->first + i];
        if (key < z->key_lo || key > z->key_hi || vel < z->vel_lo || vel > z->vel_hi) continue;
        sg_u32 n = v->zones++;
        v->zone[n] = z;
        for (int c = 0; c < 2; ++c) { v->idx[n][c] = z->start; v->frac[n][c] = 0; v->done[n][c] = 0; }
    }
    v->stage = E_DELAY; v->count = 0; v->released = 0; v->amp = 0; v->cb = 0; v->gain = 0;
    v->low[0] = v->low[1] = 0; v->held[0] = v->held[1] = 0; v->bits_phase = 0;
}

// The font's own volume envelope, a block at a time: the gain for the end of this block, 32767 for 1.
static inline sg_u32 sg_envelope(SgVoice* v, int release_knob) {
    const SgZone* z = v->zone[0];
    if (v->released && v->stage < E_RELEASE) v->stage = E_RELEASE;
    switch (v->stage) {
    case E_DELAY:
        if (++v->count > z->delay) { v->stage = E_ATTACK; v->count = 0; }
        break;
    case E_ATTACK:
        v->amp += z->attack;
        if (v->amp >= (1u << 24)) { v->amp = 1u << 24; v->stage = E_HOLD; }
        break;
    case E_HOLD:
        if (++v->count > z->hold) v->stage = E_DECAY;
        break;
    case E_DECAY:
        v->cb += z->decay;
        if (v->cb >= (sg_u32)z->sustain << 16) { v->cb = (sg_u32)z->sustain << 16; v->stage = E_SUSTAIN; }
        break;
    case E_SUSTAIN:
        break;
    case E_RELEASE: {
        SgValue r = sg_mul(sg_norm(z->release, 0), sg_cents((50 - release_knob) * 72));
        sg_u32 step = sg_int(r, 960u << 16);
        v->cb += step ? step : 1u;
        if (v->cb >= (960u << 16)) { v->cb = 960u << 16; v->stage = E_OFF; }
        break;
    }
    default:
        return 0;
    }
    if (v->stage == E_DELAY) return 0;
    sg_u32 cb = (v->cb >> 16) + z->atten;
    if (cb >= 960u) return 0;
    return (SG_AMP[cb] * (v->amp >> 9)) >> 15;
}

static inline void sg_silence(int* out) {
    for (int k = 0; k < 2 * SG_FRAMES; ++k) out[k] = 0;
}

static inline int sg_read(const short* s, const SgZone* z, sg_u32* idx, sg_u32* frac, sg_u32* done, sg_u32 inc, sg_u32 released) {
    sg_u32 i = *idx, f = *frac;
    int a = s[i], b = i + 1 < z->end ? s[i + 1] : a;
    int out = a + (((b - a) * (int)(f >> 1)) >> 15);
    f += inc & 0xffffu;
    i += (inc >> 16) + (f >> 16);
    f &= 0xffffu;
    if (z->mode == 1 || (z->mode == 3 && !released)) {
        sg_u32 len = z->loop_end - z->loop_start;
        while (i >= z->loop_end) i -= len;
    } else if (i >= z->end - 1) {
        *done = 1;
        i = z->end - 1;
    }
    *idx = i; *frac = f;
    return out;
}

// One voice's block: up to two zones (a stereo pair or a layer), each read once, or twice with copy (a second
// reading a little sharper), then the font's envelope, the tone lowpass, bits, and out as stereo Q1.31.
static inline void sg_render(SgVoice* v, const int* values, sg_u32 preset, sg_u32 step, sg_u32 events, sg_u32 velocity, int* out) {
    const SgFont* f = sg_font;
    sg_u32 number = sg_number;
    if (events & (sg_u32)SG_FRESH) { v->zones = 0; v->number = 0; }
    if (!f) { v->zones = 0; sg_silence(out); return; }
    if (events & (sg_u32)SG_BEGINS) {
        v->number = number;
        sg_begin(v, f, preset, step, velocity);
        sg_struck = sg_struck + 1u;
    }
    if (events & (sg_u32)SG_ENDS) v->released = 1;
    if (!v->zones || v->number != number || v->stage == E_OFF) { sg_silence(out); return; }
    sg_held = sg_held + 1u;

    int tone = values[SG_TONE] < 0 ? 0 : values[SG_TONE] > 100 ? 100 : values[SG_TONE];
    int bits = values[SG_BITS] < 0 ? 0 : values[SG_BITS] > 100 ? 100 : values[SG_BITS];
    int copy = values[SG_COPY] < 0 ? 0 : values[SG_COPY] > 100 ? 100 : values[SG_COPY];
    int trim = values[SG_GAIN] < 0 ? 0 : values[SG_GAIN] > 100 ? 100 : values[SG_GAIN];
    SgValue tv = sg_cents((trim - 50) * 48);
    int level = (int)sg_int(SgValue{tv.m, tv.e + 12}, 16384u);
    sg_u32 from = v->gain, to = sg_envelope(v, values[SG_RELEASE]);
    v->gain = to;
    int ramp = ((int)to - (int)from) >> 7, g = (int)from;
    SgValue cut = sg_cents(-(100 - tone) * 67);
    int a = tone >= 100 ? 32767 : (int)sg_int(SgValue{cut.m, cut.e + 15}, 32767u);
    sg_u32 hold_inc = 0;
    if (bits) {
        SgValue h = sg_cents(-bits * 48);
        int e = h.e + 32;
        hold_inc = e >= 1 ? 0xffffffffu : h.m >> -e;
    }
    int drop = (bits * 7864) >> 16;
    int copy_gain = (copy * 655) >> 6;

    sg_u32 inc[2], inc2[2];
    for (sg_u32 n = 0; n < v->zones; ++n) {
        inc[n] = sg_inc(v->zone[n], step);
        inc2[n] = inc[n] + (((inc[n] >> 12) * (sg_u32)copy * 15u) >> 6);
    }
    const short* s = f->smpl;
    for (int k = 0; k < SG_FRAMES; ++k) {
        int l = 0, r = 0;
        for (sg_u32 n = 0; n < v->zones; ++n) {
            const SgZone* z = v->zone[n];
            int x = v->done[n][0] ? 0 : sg_read(s, z, &v->idx[n][0], &v->frac[n][0], &v->done[n][0], inc[n], v->released);
            if (copy && !v->done[n][1]) x += (sg_read(s, z, &v->idx[n][1], &v->frac[n][1], &v->done[n][1], inc2[n], v->released) * copy_gain) >> 10;
            l += (x * (int)z->gl) >> 15;
            r += (x * (int)z->gr) >> 15;
        }
        g += ramp;
        l = ((((l >> 1) * g) >> 14) * level) >> 12;
        r = ((((r >> 1) * g) >> 14) * level) >> 12;
        v->low[0] += ((l - v->low[0]) * a) >> 15;
        v->low[1] += ((r - v->low[1]) * a) >> 15;
        l = v->low[0]; r = v->low[1];
        if (bits) {
            sg_u32 p = v->bits_phase + hold_inc;
            if (p < v->bits_phase) { v->held[0] = l & -(1 << drop); v->held[1] = r & -(1 << drop); }
            v->bits_phase = p;
            l = v->held[0]; r = v->held[1];
        }
        l = l > 32767 ? 32767 : l < -32768 ? -32768 : l;
        r = r > 32767 ? 32767 : r < -32768 ? -32768 : r;
        out[2 * k] = (int)((sg_u32)l << 16);
        out[2 * k + 1] = (int)((sg_u32)r << 16);
    }
    if (v->zones && v->done[0][0] && (v->zones < 2u || v->done[1][0])) v->stage = E_OFF;
}
