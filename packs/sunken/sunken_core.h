#pragma once
#include "sunken_tables.h"

typedef unsigned int pn_u32;
typedef unsigned short pn_u16;
typedef unsigned char pn_u8;

enum { PN_NOTES = 30, PN_LAYERS = 16, PN_PARTS = 50, PN_KNOTS = 10, PN_RES = 6624, PN_FRAMES = 128, PN_SLOW = 32,
       PN_RING = 64, PN_ATT_MOST = 255 << 16, PN_STEP_CUT = 0x78000000u, PN_CUT = 0xffff, PN_STALE = 0xfffe };

struct PnNote { pn_u32 nom, sh, recip, parts, steps, layer[PN_LAYERS]; };
struct PnHead { pn_u32 magic, notes, layers, knots; PnNote note[PN_NOTES]; };

struct PnVoice {
    pn_u32 ph[PN_PARTS], st[PN_PARTS];
    int att[PN_PARTS], datt[PN_PARTS], de[PN_PARTS];
    pn_u32 amps[PN_PARTS / 2];
    pn_u16 idx[PN_PARTS];
    const pn_u8* kn;
    const pn_u8* res;
    const pn_u32* base;
    const PnNote* note;
    pn_u32 parts, bq, seg, rpos, made, rbyte, rbytes, on, lastr, held, sost, latched;
    int p1, p2, last, decay, tilt, rust, damp, dg, voi, stretch, lp, swell;
    pn_u32 blocks, seed;
    short ring[PN_RING];
};

struct PnJob { pn_u32* ph; const pn_u32* st; const pn_u32* amps; const short* tab; pn_u32 pairs; };
extern "C" void pn_pairs(int* acc, const PnJob* job) asm("pn_pairs");

static const pn_u32 PN_KNOT_AT[PN_KNOTS] = {0, 16, 48, 112, 240, 496, 1008, 2032, 4080, 8176};
static const pn_u8 PN_VEL_TOP[PN_LAYERS] = {26, 34, 36, 43, 46, 50, 56, 64, 72, 80, 88, 96, 104, 112, 120, 127};
static const int PN_TAPS[4][2] = {{0, 0}, {60, 0}, {122, -60}, {115, -52}};
enum { PN_TILT_DOWN = 16000, PN_TILT_UP = 7000, PN_WATER_TILT = 12000, PN_IDX_MOST = 1023, PN_DAMP = 300, PN_RUST = 3,
       PN_BEAT = 64, PN_BEAT_MOST = 1100, PN_WOW = 33, PN_STRETCH_TOP = 16384 };
enum { PN_GRAND, PN_FELT, PN_BRIGHT_V, PN_GLASS };
static const int PN_VOICE_STRETCH[4] = {0, 0, 0, 160}, PN_VOICE_TILT[4] = {0, 40000, 0, 150000};

static inline int pn_tri(pn_u32 x) { x &= 0xffffu; return x < 32768u ? (int)x - 16384 : 49151 - (int)x; }

static inline pn_u32 pn_scale(pn_u32 b, pn_u32 r) { return (((b >> 16) * r) << 1) + (((b & 0xffffu) * r) >> 15); }

static inline void pn_segment(PnVoice& v) {
    pn_u32 s = v.seg;
    if (s + 1u >= (pn_u32)PN_KNOTS) return;
    for (pn_u32 p = 0; p < v.parts; ++p)
        v.datt[p] = (((int)v.kn[p * 11u + s + 1u] << 16) - v.att[p]) >> (4 + (int)s);
}

static inline void pn_rate(PnVoice& v) {
    int d = v.decay;
    for (pn_u32 p = 0; p < v.parts; ++p) v.de[p] = d == 8 ? v.datt[p] : (v.datt[p] * d) >> 3;
}

static inline void pn_levels(PnVoice& v) {
    int off = 0, rust = v.rust;
    pn_u32 t = v.blocks, seed = v.seed;
    for (pn_u32 p = 0; p < v.parts; ++p, off += v.tilt) {
        int a = v.att[p] + off;
        if (rust) {
            pn_u32 inc = (p + 1u) * (pn_u32)PN_BEAT;
            inc = inc > (pn_u32)PN_BEAT_MOST ? (pn_u32)PN_BEAT_MOST : inc;
            a += (pn_tri(t * inc + (seed >> (p & 15u))) + 16384) * rust * PN_RUST;
        }
        a = a < 0 ? 0 : a >> 14;
        pn_u32 i = a > PN_IDX_MOST ? (pn_u32)PN_IDX_MOST : (pn_u32)a;
        pn_u32 old = v.idx[p];
        if (i == old || old == (pn_u32)PN_CUT) continue;
        v.idx[p] = (pn_u16)i;
        pn_u32 g = PN_EXP[i];
        pn_u32 h = p >> 1;
        v.amps[h] = (p & 1u) ? ((v.amps[h] & 0xffffu) | (g << 16)) : ((v.amps[h] & 0xffff0000u) | g);
    }
}

static inline void pn_pitch(PnVoice& v, pn_u32 r) {
    v.lastr = r;
    pn_u32 k = (pn_u32)v.stretch, t0 = k ? pn_scale(v.note->nom << 2, r) >> 16 : 0;
    for (pn_u32 p = 0; p < v.parts; ++p) {
        pn_u32 s = pn_scale(v.base[p], r);
        if (k) {
            pn_u32 t = s >> 16;
            if (t > (pn_u32)PN_STRETCH_TOP) s = PN_STEP_CUT;
            else if (t > t0) s += (((t - t0) * t) >> 8) * k;
        }
        v.st[p] = s;
        bool cut = s >= PN_STEP_CUT || v.base[p] == 0;
        if (cut) {
            v.idx[p] = (pn_u16)PN_CUT;
            v.amps[p >> 1] &= (p & 1u) ? 0xffffu : 0xffff0000u;
        } else if (v.idx[p] == (pn_u16)PN_CUT) {
            v.idx[p] = (pn_u16)PN_STALE;
        }
    }
}

static inline bool pn_check(const pn_u8* d, pn_u32 bytes) {
    if (bytes < sizeof(PnHead) || (bytes & 3u)) return false;
    const PnHead* h = (const PnHead*)d;
    if (h->magic != 0x314f4e50u || h->notes != (pn_u32)PN_NOTES || h->layers != (pn_u32)PN_LAYERS || h->knots != (pn_u32)PN_KNOTS) return false;
    for (pn_u32 n = 0; n < (pn_u32)PN_NOTES; ++n) {
        const PnNote& o = h->note[n];
        if (o.parts == 0 || o.parts > (pn_u32)PN_PARTS || (o.parts & 1u) || o.sh > 16u || o.recip > 65535u) return false;
        if ((o.steps & 3u) || o.steps > bytes || o.parts * 4u > bytes - o.steps) return false;
        pn_u32 kb = (o.parts * 11u + 3u) & ~3u;
        for (pn_u32 l = 0; l < (pn_u32)PN_LAYERS; ++l) {
            pn_u32 at = o.layer[l];
            if ((at & 3u) || at > bytes || bytes - at < 4u + kb) return false;
            pn_u32 rb = *(const pn_u32*)(d + at);
            if (rb > bytes - at - 4u - kb) return false;
        }
    }
    return true;
}

static inline void pn_shape(PnVoice& v, int bright, int water, int rust) {
    v.tilt = (bright < 0 ? -bright * PN_TILT_DOWN : -bright * PN_TILT_UP) + water * PN_WATER_TILT + PN_VOICE_TILT[v.voi];
    v.rust = rust;
}

static inline void pn_begin(PnVoice& v, const pn_u8* d, pn_u32 step, int velocity, int tone, int decay, int voi) {
    const PnHead* h = (const PnHead*)d;
    pn_u32 n = 0;
    for (pn_u32 i = 1; i < (pn_u32)PN_NOTES; ++i)
        if (step >= (h->note[i].nom >> 8) * 235u) n = i;
    const PnNote& o = h->note[n];
    pn_u32 vel = (pn_u32)velocity >> 24;
    int l = 0;
    while (l < PN_LAYERS - 1 && vel > PN_VEL_TOP[l]) ++l;
    l += tone;
    l = l < 0 ? 0 : l > PN_LAYERS - 1 ? PN_LAYERS - 1 : l;
    const pn_u8* lp = d + o.layer[l];
    v.note = &o;
    v.parts = o.parts;
    v.base = (const pn_u32*)(d + o.steps);
    v.rbytes = *(const pn_u32*)lp;
    v.kn = lp + 4;
    v.res = v.kn + ((o.parts * 11u + 3u) & ~3u);
    for (pn_u32 p = 0; p < v.parts; ++p) {
        v.ph[p] = (pn_u32)v.kn[p * 11u + 10u] << 24;
        v.att[p] = (int)v.kn[p * 11u] << 16;
        v.idx[p] = (pn_u16)PN_STALE;
    }
    v.bq = 0; v.seg = 0; v.rpos = 0; v.made = 0; v.rbyte = 0; v.p1 = 0; v.p2 = 0; v.last = 0; v.on = 1; v.lastr = 0; v.held = 1; v.latched = 0; v.damp = 0; v.dg = 32767;
    v.blocks = 0; v.seed = step * 2654435761u;
    v.decay = decay;
    v.voi = voi; v.stretch = PN_VOICE_STRETCH[voi]; v.lp = 0; v.swell = 0;
    if (voi == PN_GLASS) v.rpos = (pn_u32)PN_RES << 16;
    pn_segment(v);
    pn_rate(v);
}

static inline void pn_decode(PnVoice& v) {
    pn_u32 at = v.rbyte;
    pn_u32 hdr = at < v.rbytes ? v.res[at] : 0u;
    bool wide = (hdr & 0x80u) != 0;
    pn_u32 need = wide ? 17u : 9u;
    short* ring = v.ring;
    pn_u32 m = v.made;
    if (at + need > v.rbytes) {
        v.rbyte = v.rbytes;
        for (pn_u32 j = 0; j < 16u; ++j) ring[(m + j) & (PN_RING - 1)] = 0;
        v.made = m + 16u;
        return;
    }
    int a1 = PN_TAPS[(hdr >> 4) & 3u][0], a2 = PN_TAPS[(hdr >> 4) & 3u][1], sh = (int)(hdr & 15u);
    const pn_u8* b = v.res + at + 1u;
    int p1 = v.p1, p2 = v.p2;
    for (pn_u32 j = 0; j < 16u; ++j) {
        int q;
        if (wide) q = (signed char)b[j];
        else { q = (b[j >> 1] >> ((j & 1u) << 2)) & 15; if (q > 7) q -= 16; }
        int y = ((p1 * a1 + p2 * a2) >> 6) + (q << sh);
        y = y < -32768 ? -32768 : y > 32767 ? 32767 : y;
        ring[(m + j) & (PN_RING - 1)] = (short)y;
        p2 = p1; p1 = y;
    }
    v.p1 = p1; v.p2 = p2; v.rbyte = at + need; v.made = m + 16u;
}

enum { PN_TONE, PN_HAMMER, PN_DECAY, PN_SUSTAIN, PN_WATER, PN_DRIFT, PN_RUST_V, PN_BRIGHT, PN_VOICE, PN_VALUES };

__attribute__((always_inline)) static inline void pn_render(PnVoice& v, const pn_u8* d, pn_u32 step, int velocity, pn_u32 begins, pn_u32 ends, const int* val, int* out) {
    int water = val[PN_WATER], decay = val[PN_DECAY], hammer = (val[PN_HAMMER] * (32 - water)) >> 5;
    if (begins && d) pn_begin(v, d, step, velocity, val[PN_TONE] - ((water * 3) >> 4), decay, val[PN_VOICE] & 3);
    if (v.voi == PN_FELT) hammer >>= 2;
    if (!v.on || !d) { for (pn_u32 k = 0; k < (pn_u32)PN_FRAMES; ++k) out[k] = 0; return; }
    if (ends) v.held = 0;
    ++v.blocks;
    const PnNote& o = *v.note;
    pn_u32 q = step >> o.sh;
    if (q > 65535u) q = 65535u;
    pn_u32 r = (q * o.recip) >> 15;
    if (r > 65535u) r = 65535u;
    int rust = val[PN_RUST_V], drift = val[PN_DRIFT];
    if (rust || drift) {
        int sour = (int)(v.seed >> 22) - 512;
        int wow = (pn_tri(v.blocks * (pn_u32)PN_WOW + 49152u) >> 6) * drift + ((sour * rust) >> 2);
        int dr = ((int)r * (wow >> 3)) >> 15;
        r = (pn_u32)((int)r + dr);
        if (r > 65535u) r = 65535u;
    }
    if (r != v.lastr) pn_pitch(v, r);
    pn_shape(v, val[PN_BRIGHT], water, rust);
    if (decay != v.decay) { v.decay = decay; pn_rate(v); }
    int acc[PN_FRAMES];
    if (!begins && v.rpos >> 16 < (pn_u32)PN_RES) {
        pn_u32 pos = v.rpos, rs = r >> 1;
        const short* ring = v.ring;
        for (pn_u32 k = 0; k < (pn_u32)PN_FRAMES; ++k) {
            pn_u32 i = pos >> 16;
            int s = 0;
            if (i + 1u < (pn_u32)PN_RES) {
                if (v.made < i + 2u) pn_decode(v);
                int a = ring[i & (PN_RING - 1)], b = ring[(i + 1u) & (PN_RING - 1)];
                s = a + (((b - a) * (int)((pos >> 1) & 0x7fffu)) >> 15);
            }
            acc[k] = (s * hammer) << 11;
            pos += rs;
        }
        v.rpos = pos;
    } else {
        for (pn_u32 k = 0; k < (pn_u32)PN_FRAMES; ++k) acc[k] = 0;
    }
    // pn_pairs stores one word before slow[0]; pad takes it.
    int pad[PN_SLOW + 1];
    int* slow = pad + 1;
    for (pn_u32 j = 0; j < (pn_u32)PN_SLOW; ++j) slow[j] = 0;
    if (!begins) {
        PnJob job = { v.ph, v.st, v.amps, PN_COS, v.parts >> 1 };
        pn_pairs(slow, &job);
    }
    v.bq += (pn_u32)decay;
    if (v.seg + 1u < (pn_u32)PN_KNOTS && (v.bq >> 3) >= PN_KNOT_AT[v.seg + 1u]) {
        ++v.seg;
        for (pn_u32 p = 0; p < v.parts; ++p) v.att[p] = (int)v.kn[p * 11u + v.seg] << 16;
        pn_segment(v);
        pn_rate(v);
    } else {
        for (pn_u32 p = 0; p < v.parts; ++p) {
            int a = v.att[p] + v.de[p];
            v.att[p] = a < 0 ? 0 : a > PN_ATT_MOST ? PN_ATT_MOST : a;
        }
    }
    if (!v.held && !v.latched) {
        int damp = 16 - val[PN_SUSTAIN];
        damp = v.damp + damp * damp * PN_DAMP;
        v.damp = damp > PN_ATT_MOST ? PN_ATT_MOST : damp;
    }
    pn_levels(v);
    int prev = v.last;
    for (pn_u32 j = 0; j < (pn_u32)PN_SLOW; ++j) {
        int cur = slow[j], dd = (cur - prev) >> 2;
        int* o4 = out + 4u * j;
        const int* a4 = acc + 4u * j;
        o4[0] = a4[0] + prev + dd; o4[1] = a4[1] + prev + 2 * dd; o4[2] = a4[2] + prev + 3 * dd; o4[3] = a4[3] + cur;
        prev = cur;
    }
    v.last = prev;
    int di = v.damp >> 14, g1 = PN_EXP[di > PN_IDX_MOST ? PN_IDX_MOST : di], g0 = v.dg;
    if (g0 == 32767 && g1 == 32767) return;
    v.dg = g1;
    for (pn_u32 k = 0; k < (pn_u32)PN_FRAMES; ++k) {
        int g = g0 + (((g1 - g0) * (int)(k + 1u)) >> 7), x = out[k];
        out[k] = (x >> 15) * g + (((x & 0x7fff) * g) >> 15);
    }
}

static inline void pn_voice_after(PnVoice& v, int* out) {
    if (v.voi == PN_FELT) {
        int y = v.lp;
        for (pn_u32 k = 0; k < (pn_u32)PN_FRAMES; ++k) {
            y += (((out[k] >> 8) - y) * 26) >> 8;
            out[k] = y << 8;
        }
        v.lp = y;
    } else if (v.voi == PN_GLASS && v.swell < 32767) {
        int g0 = v.swell, g1 = g0 + 1024 > 32767 ? 32767 : g0 + 1024;
        for (pn_u32 k = 0; k < (pn_u32)PN_FRAMES; ++k) {
            int g = g0 + (((g1 - g0) * (int)(k + 1u)) >> 7), x = out[k];
            out[k] = (x >> 15) * g + (((x & 0x7fff) * g) >> 15);
        }
        v.swell = g1;
    }
}
