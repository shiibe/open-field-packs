#include "build_r6e_card.h"
#include "sf2go_dsp.h"
#include "../knob.h"

typedef unsigned int u32;
static_assert(sizeof(void*) > 4 || sizeof(SgVoice) <= 112, "the recipe asks 112 bytes a voice");
static_assert((int)SG_BEGINS == (int)OP1F_VOICE_BEGINS && (int)SG_ENDS == (int)OP1F_VOICE_ENDS && (int)SG_FRESH == (int)OP1F_VOICE_FRESH, "the base's voice events");

extern "C" const Op1fCard op1f_card_sf2go OP1F_NAMED("op1f_card_sf2go");
extern "C" const unsigned op1f_memory_2 OP1F_NAMED("op1f_memory_2");

enum { ASK = 0, POOL = 1, TABLE = 2, VALUES = 8, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36, BLOCK_LEVEL_9 = 52 };
enum { POOL_BYTES = 16 << 20, TABLE_BYTES = 1 << 20, DISKS = 64, NAME = 40 };

static volatile u32 sounding;
static volatile u32 slot_preset[8] = {SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE, SG_NONE};

extern "C" void sf2go_render(const Op1fVoiceBlock* now) OP1F_NAMED("sf2go_render");
extern "C" void sf2go_render(const Op1fVoiceBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_9 || !now->state) {
        for (u32 k = 0; k < 2u * (u32)SG_FRAMES; ++k) now->out[k] = 0;
        return;
    }
    u32 was = sg_held, bit = 1u << (now->voice & 7u);
    sg_render((SgVoice*)now->state, now->values, slot_preset[now->slot & 7u], now->step, now->events, now->velocity, now->out);
    sounding = sg_held != was ? sounding | bit : sounding & ~bit;
}

static volatile u32 shown_where, shown_how, slot_now;

extern "C" void sf2go_shown(unsigned where, unsigned how) OP1F_NAMED("sf2go_shown");
extern "C" void sf2go_shown(unsigned where, unsigned how) {
    shown_where = where;
    shown_how = how;
    if (how) slot_now = where;
}

static volatile u32 kept_slots;

extern "C" void sf2go_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("sf2go_changed");
extern "C" void sf2go_changed(unsigned where, unsigned which, unsigned how) {
    if (where == (unsigned)OP1F_KEEP_SYNTH && which < 8u && how != (unsigned)OP1F_KEPT_SAVED) kept_slots = kept_slots | (1u << which);
}

static volatile int knob_ticks[VALUES];
static u32 turned_ms[4];

extern "C" int sf2go_input(const Op1fInput* e) OP1F_NAMED("sf2go_input");
extern "C" int sf2go_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine || e->what != (u32)OP1F_TURN || e->key >= 4u) return 0;
    u32 i = e->key + (e->shift ? 4u : 0u);
    knob_ticks[i] = knob_ticks[i] + (e->key < 2u ? e->turn >> 10 : knob_steps(e->turn, &turned_ms[e->key]));
    return 1;
}

// ---------------------------------------------------------------- the fonts in the folder
static SgFont font;
static struct {
    char names[2560];
    char disk[DISKS][NAME];
    u32 disks, listed, pick, loaded, want, phase, failed, was_disk, was_shift, bytes;
    char loaded_name[NAME], want_name[NAME];
    unsigned char *pool, *table;
} io;

// Which preset each slot plays, from its values as set: the audio thread reads it at each note's start.
static void pick_presets() {
    for (u32 s = 0; s < 8u; ++s) {
        int w[VALUES] = {0};
        u32 p = (u32)SG_NONE;
        if (io.loaded && op1f_param_get(&op1f_card_sf2go, ASK, s, SG_SOUND, &w[SG_SOUND]) == 0 &&
            op1f_param_get(&op1f_card_sf2go, ASK, s, SG_FOLDER, &w[SG_FOLDER]) == 0 && op1f_param_get(&op1f_card_sf2go, ASK, s, SG_BANK, &w[SG_BANK]) == 0)
            p = sg_pick(&font, w);
        slot_preset[s] = p;
    }
}

static int same(const char* a, const char* b) {
    while (*a && *a == *b) ++a, ++b;
    return *a == *b;
}

static void copy(char* to, const char* from, u32 room) {
    u32 n = 0;
    while (from[n] && n + 1 < room) { to[n] = from[n]; ++n; }
    to[n] = 0;
}

static int is_sf2(const char* s) {
    u32 n = 0;
    while (s[n]) ++n;
    if (n < 5 || n >= (u32)NAME) return 0;
    const char* e = s + n - 4;
    return e[0] == '.' && (e[1] | 32) == 's' && (e[2] | 32) == 'f' && e[3] == '2';
}

static void list_disks() {
    int n = op1f_list(&op1f_card_sf2go, 0, io.names, sizeof io.names);
    if (n < 0) return;
    io.disks = 0;
    u32 o = 0;
    for (int i = 0; i < n && io.disks < (u32)DISKS; ++i) {
        const char* name = io.names + o;
        while (o < sizeof io.names && io.names[o]) ++o;
        ++o;
        if (is_sf2(name)) copy(io.disk[io.disks++], name, NAME);
    }
    io.listed = 1;
}

static int disk_index(const char* name) {
    for (u32 i = 0; i < io.disks; ++i)
        if (same(io.disk[i], name)) return (int)i;
    return -1;
}

static int kept_name(u32 slot, char* out) {
    char json[NAME + 4];
    int n = op1f_value_get(&op1f_card_sf2go, OP1F_KEEP_SYNTH, slot, "sf2go_disk", json, sizeof json);
    if (n < 3 || n >= (int)sizeof json || json[0] != '"' || json[n - 1] != '"') return 0;
    for (int i = 1; i < n - 1; ++i) out[i - 1] = json[i];
    out[n - 2] = 0;
    return is_sf2(out);
}

static void keep_name(u32 slot, const char* name) {
    char json[NAME + 4] = {'"'};
    u32 n = 1;
    while (*name && n < sizeof json - 2) json[n++] = *name++;
    json[n++] = '"';
    json[n] = 0;
    op1f_value_set(&op1f_card_sf2go, OP1F_KEEP_SYNTH, slot, "sf2go_disk", json);
}

static void ask_load(const char* name) {
    if (io.phase == 0 && io.loaded && same(name, io.loaded_name)) return;
    copy(io.want_name, name, NAME);
    io.want = 1;
}

// A load takes three frames: the voices are told to stop, the next frame shows the reading dialog, and the one after
// reads the file whole into the pool and parses it (the display waits for that frame).
static void step_load() {
    if (io.phase == 0) {
        if (!io.want) return;
        io.want = 0;
        sg_font = 0;
        for (u32 s = 0; s < 8u; ++s) slot_preset[s] = (u32)SG_NONE;
        io.phase = 1;
        return;
    }
    if (io.phase == 1) { io.phase = 2; return; }
    int got = op1f_read(&op1f_card_sf2go, 0, io.want_name, io.pool, (u32)POOL_BYTES);
    if (got == OP1F_NOT_NOW) return;
    io.phase = 0;
    io.loaded = 0;
    copy(io.loaded_name, io.want_name, NAME);
    if (got > 0 && sg_parse(&font, io.pool, (u32)got, io.table, (u32)TABLE_BYTES)) {
        io.loaded = 1;
        io.bytes = (u32)got;
        io.failed = 0;
        sg_number = sg_number + 1u;
        pick_presets();
        sg_font = &font;
        int at = disk_index(io.loaded_name);
        if (at >= 0) io.pick = (u32)at;
    } else {
        io.failed = got == OP1F_TOO_LARGE ? 2u : 1u;
        op1f_log(2, "../src/main/sf2go.cpp", 1, "sf2go: %s could not be loaded (%d)", io.loaded_name, got);
    }
}

static const char* default_disk() {
    int at = disk_index("PocketSongsGM.sf2");
    return io.disks ? io.disk[at >= 0 ? at : 0] : 0;
}

// ---------------------------------------------------------------- knobs
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static u32 bank_of(const int* v) { return v[SG_FOLDER] == SG_KIT_FOLDER ? (u32)SG_KITS : (u32)clamp(v[SG_BANK], 0, 16383); }

static int has(u32 bank, int program) { return io.loaded && program >= 0 && program < 128 && sg_preset_of(&font, bank, (u32)program) != SG_NONE; }

static int in_folder(int folder, int program) { return folder == SG_KIT_FOLDER || (program >> 3) == folder; }

static int folder_has(const int* v, int folder) {
    u32 bank = folder == SG_KIT_FOLDER ? (u32)SG_KITS : (u32)clamp(v[SG_BANK], 0, 16383);
    for (int p = 0; p < 128; ++p)
        if (in_folder(folder, p) && has(bank, p)) return 1;
    return 0;
}

static void set(u32 slot, int i, int value) { op1f_param_set(&op1f_card_sf2go, ASK, slot, (u32)i, value); }

enum { W_SOUNDS, W_FOLDERS, W_DISKS, W_MIXER };
static int active_win = W_SOUNDS;

static void step_knobs(u32 slot, int* v) {
    for (int k = 0; k < VALUES; ++k) {
        int ticks = knob_ticks[k];
        // the lists move one row every two detents
        if (k == SG_SOUND || k == SG_FOLDER || k == SG_DISK || k == SG_BANK) ticks = ticks >= 0 ? (ticks >> 1) << 1 : -(((-ticks) >> 1) << 1);
        if (!ticks) continue;
        knob_ticks[k] = knob_ticks[k] - ticks;
        active_win = k == SG_SOUND ? W_SOUNDS : k == SG_DISK ? W_DISKS : k == SG_FOLDER || k == SG_BANK ? W_FOLDERS : W_MIXER;
        if (k == SG_SOUND || k == SG_FOLDER || k == SG_DISK || k == SG_BANK) ticks >>= 1;
        int dir = ticks > 0 ? 1 : -1, n = ticks > 0 ? ticks : -ticks;
        if (k == SG_SOUND) {
            int p = v[SG_SOUND];
            for (int t = 0; t < n; ++t)
                for (int q = p + dir; q >= 0 && q < 128; q += dir)
                    if (has(bank_of(v), q)) { p = q; break; }
            if (p != v[SG_SOUND]) set(slot, SG_SOUND, v[SG_SOUND] = p);
            if (v[SG_FOLDER] != SG_KIT_FOLDER && (p >> 3) != v[SG_FOLDER]) set(slot, SG_FOLDER, v[SG_FOLDER] = p >> 3);
        } else if (k == SG_FOLDER) {
            int f = v[SG_FOLDER];
            for (int t = 0; t < n; ++t)
                for (int q = f + dir; q >= 0 && q < SG_FOLDERS; q += dir)
                    if (folder_has(v, q)) { f = q; break; }
            if (f != v[SG_FOLDER]) {
                set(slot, SG_FOLDER, v[SG_FOLDER] = f);
                for (int q = 0; q < 128; ++q)
                    if (in_folder(f, q) && has(bank_of(v), q)) { set(slot, SG_SOUND, v[SG_SOUND] = q); break; }
            }
        } else if (k == SG_DISK) {
            int p = clamp((int)io.pick + ticks, 0, io.disks ? (int)io.disks - 1 : 0);
            io.pick = (u32)p;
            set(slot, SG_DISK, p);
        } else if (k == SG_BANK) {
            if (!io.loaded) continue;
            int at = -1;
            for (u32 b = 0; b < font.banks; ++b)
                if ((int)font.bank[b] == v[SG_BANK]) at = (int)b;
            for (int t = 0; t < n; ++t)
                for (int b = at + dir; b >= 0 && b < (int)font.banks; b += dir)
                    if (font.bank[b] < (sg_u16)SG_KITS) { at = b; break; }
            if (at >= 0 && (int)font.bank[at] != v[SG_BANK]) set(slot, SG_BANK, v[SG_BANK] = font.bank[at]);
        } else {
            set(slot, k, v[k] = clamp(v[k] + ticks, 0, 100));
        }
    }
}

// ---------------------------------------------------------------- the page: a little 90s desktop in Catppuccin Mocha
#define C(rgb) OP1F_COLOUR(((rgb) >> 16) & 255, ((rgb) >> 8) & 255, (rgb) & 255)
enum : u32 {
    CRUST = 0x11111B, MANTLE = 0x181825, BASE = 0x1E1E2E, SURF0 = 0x313244, SURF1 = 0x45475A, SURF2 = 0x585B70,
    OVER0 = 0x6C7086, OVER2 = 0x9399B2, SUB0 = 0xA6ADC8, TEXT = 0xCDD6F4, MAUVE = 0xCBA6F7, BLUE = 0x89B4FA,
    PEACH = 0xFAB387, RED = 0xF38BA8, YELLOW = 0xF9E2AF, ROSE = 0xF5E0DC, DEEP = 0x9C7FD0, DOT = 0x2A2B3C, SHADE = 0x0B0B12,
    LAV = 0xBAC2DE
};

static u32 mix(u32 a, u32 b, int t) {
    int r = (int)(a >> 16 & 255), g = (int)(a >> 8 & 255), l = (int)(a & 255);
    r += (((int)(b >> 16 & 255) - r) * t) >> 8; g += (((int)(b >> 8 & 255) - g) * t) >> 8; l += (((int)(b & 255) - l) * t) >> 8;
    return (u32)(r << 16 | g << 8 | l);
}

static int over(int a, int b) {
    u32 q = 0, r = 0, n = (u32)a, d = (u32)b;
    for (int i = 31; i >= 0; --i) {
        r = r << 1 | (n >> i & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    return (int)q;
}

static void* cv;
static void box(int x, int y, int w, int h, u32 rgb) { op1f_paint_box(cv, x, y, w, h, C(rgb)); }
static int text(int x, int y, const char* s, u32 rgb, int k = 1) { return op1f_paint_text(cv, x, y, s, C(rgb), k); }
static int width(const char* s, int k = 1) { return op1f_paint_text(0, 0, 0, s, 0, k); }

static void bevel(int x, int y, int w, int h, u32 face, int up = 1) {
    box(x, y, w, h, face);
    u32 a = up ? SURF1 : CRUST, b = up ? CRUST : SURF1;
    box(x, y, w, 1, a); box(x, y, 1, h, a); box(x, y + h - 1, w, 1, b); box(x + w - 1, y, 1, h, b);
}

static void win(int x, int y, int w, int h, const char* title, int active) {
    box(x + 4, y + 4, w, h, SHADE);
    box(x, y, w, h, CRUST);
    bevel(x + 1, y + 1, w - 2, h - 2, SURF0);
    u32 from = active ? MAUVE : SURF1, to = active ? BLUE : SURF2;
    int span = w - 8;
    for (int i = 0, t = 0, step = over(256 << 8, span); i < span; i += 8, t += step << 3) box(x + 4 + i, y + 4, span - i < 8 ? span - i : 8, 12, mix(from, to, t >> 8));
    text(x + 8, y + 7, title, active ? CRUST : TEXT);
    bevel(x + w - 17, y + 6, 10, 9, SURF0);
    box(x + w - 14, y + 9, 4, 3, CRUST);
}

static void three(char* out, int v) {
    int h = 0, t = 0;
    while (v >= 100) { v -= 100; ++h; }
    while (v >= 10) { v -= 10; ++t; }
    out[0] = (char)('0' + h); out[1] = (char)('0' + t); out[2] = (char)('0' + v); out[3] = 0;
}

static void number(char* out, int v) {
    char d[4];
    three(d, v);
    const char* s = d;
    while (s[0] == '0' && s[1]) ++s;
    copy(out, s, 4);
}

static void clip(char* out, const char* s, u32 most) {
    u32 n = 0;
    while (s[n] && n < most) { out[n] = s[n]; ++n; }
    while (n && out[n - 1] == ' ') --n;
    out[n] = 0;
}

static const char* const SHORT[SG_FOLDERS] = {"piano", "chrom", "organ", "guitar", "bass", "strings", "ensemble", "brass",
    "reed", "pipe", "lead", "pad", "synth fx", "ethnic", "perc", "sfx", "kits"};
static const char* const TITLE[SG_FOLDERS] = {"Piano", "Chromatic", "Organ", "Guitar", "Bass", "Strings", "Ensemble",
    "Brass", "Reed", "Pipe", "Lead", "Pad", "Synth fx", "Ethnic", "Percussive", "Sound fx", "Kits"};

static const char* const GORILLA[16] = {"....kkkkkkkk....", "...kppppppppk...", "..kppppppppppk..", ".kkpffffffffpkk.",
    "kdkfwwffffwwfkdk", "kdkfwkffffwkfkdk", ".kkpffffffffpkk.", "..kpffkkkkffpk..", "..kppffffffppk..", "..kppppppppppk..",
    "..kpddddddddpk..", "..kpddddddddpk..", "..kppppppppppk..", "..kpppkkkkpppk..", "..kfffk..kfffk..", "..kkkkk..kkkkk.."};
static const char* const BANANA[8] = {"........k.", ".......kyk", "......kyyk", ".....kyyyk", "k...kyyyk.", "kkkyyyyk..",
    ".kyyyyk...", "..kkkk...."};

enum { KEY = 0x0821 };
static unsigned short gorilla_px[2][32 * 32], banana_px[10 * 8], dots_px[2][480];

static unsigned short px(char ch) {
    switch (ch) {
    case 'k': return (unsigned short)C(CRUST);
    case 'p': return (unsigned short)C(MAUVE);
    case 'd': return (unsigned short)C(DEEP);
    case 'f': return (unsigned short)C(ROSE);
    case 'w': return (unsigned short)C(TEXT);
    case 'y': return (unsigned short)C(YELLOW);
    default: return (unsigned short)KEY;
    }
}

static void make_sprites() {
    for (int b = 0; b < 2; ++b)
        for (int r = 0; r < 16; ++r)
            for (int c = 0; c < 16; ++c) {
                char ch = GORILLA[r][c];
                if (b && (r == 4 || r == 5) && (ch == 'w' || (r == 5 && ch == 'k' && (c == 5 || c == 11)))) ch = r == 4 ? 'f' : 'k';
                unsigned short p = px(ch);
                gorilla_px[b][(2 * r) * 32 + 2 * c] = gorilla_px[b][(2 * r) * 32 + 2 * c + 1] = p;
                gorilla_px[b][(2 * r + 1) * 32 + 2 * c] = gorilla_px[b][(2 * r + 1) * 32 + 2 * c + 1] = p;
            }
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 10; ++c) banana_px[r * 10 + c] = px(BANANA[r][c]);
    for (int v = 0; v < 2; ++v)
        for (int x = 0, c = v * 3; x < 480; ++x, c = c == 5 ? 0 : c + 1) dots_px[v][x] = c == 0 ? (unsigned short)C(DOT) : (unsigned short)KEY;
}

static void gorilla(int gx, int gy, int on, u32 ms) {
    int wave = on ? (int)((ms >> 8) & 1u) : -1;
    gy -= on && wave ? 2 : 0;
    for (int side = 0; side < 2; ++side) {
        int x = gx + (side ? 28 : 0), up = side ? wave == 1 : wave == 0;
        if (up) { box(x, gy + 6, 4, 14, MAUVE); box(x, gy + 2, 4, 4, ROSE); }
        else { box(x, gy + 18, 4, 10, MAUVE); box(x, gy + 26, 4, 4, ROSE); }
    }
    int blink = !on && (ms & 4095u) < 150u;
    op1f_paint_block(cv, gx, gy, 32, 32, gorilla_px[blink], 32, KEY);
}

static void slider(int x, int y, const char* name, int v, u32 colour, int dim) {
    enum { W = 156, LW = 46 };
    u32 ink = dim ? OVER0 : TEXT;
    text(x, y, name, ink);
    bevel(x + LW, y + 1, W - LW - 26, 5, SURF1, 0);
    box(x + LW + 1, y + 2, ((W - LW - 28) * v * 655) >> 16, 3, dim ? SURF2 : colour);
    int at = x + LW - 2 + (((W - LW - 32) * v * 655) >> 16);
    if (dim) box(at + 1, y - 1, 6, 8, SURF2); else bevel(at, y - 3, 8, 12, SURF0);
    char n[4];
    number(n, v);
    text(x + W - width(n), y, n, ink);
}

static void paint(const Op1fFrame* now, const int* v) {
    cv = now->canvas;
    int shift = now->shift != 0;
    u32 ms = now->ms;
    for (int y = 0; y < 224; y += 8) box(0, y, 480, 8, mix(MANTLE, CRUST, (y * 293) >> 8));
    for (int y = 20, r = 0; y < 224; y += 6, ++r) op1f_paint_block(cv, 0, y, 480, 1, dots_px[r & 1], 480, KEY);

    bevel(0, 0, 480, 15, SURF0);
    op1f_paint_block(cv, 5, 3, 10, 8, banana_px, 10, KEY);
    char line[24];
    if (io.loaded) {
        clip(line, io.loaded_name, 23);
        for (u32 c = 0; line[c]; ++c) if (line[c] == '.' && (line[c + 1] | 32) == 's') { line[c] = 0; break; }
    } else copy(line, "sf2go", sizeof line);
    text(19, 4, line, TEXT);
    int right = 474;
    if (io.loaded) {
        u32 kb = io.bytes >> 10;
        number(line, (int)(kb < 1024u ? kb : kb >> 10));
        u32 n = 0;
        while (line[n]) ++n;
        if (kb < 1024u) copy(line + n, " KB", 4);
        else { line[n] = '.'; line[n + 1] = (char)('0' + (((kb & 1023u) * 10u) >> 10)); copy(line + n + 2, " MB", 4); }
        right -= width(line);
        text(right, 4, line, SUB0);
        right -= 12;
    }
    u32 on = sounding;
    for (int i = 5; i >= 0; --i) { right -= 6; box(right, 5, 4, 5, (on >> i) & 1u ? MAUVE : SURF1); }
    right -= 10;
    copy(line, "Bank ", 8);
    number(line + 5, clamp(bank_of(v) == (u32)SG_KITS ? 128 : v[SG_BANK], 0, 999));
    text(right - width(line), 4, line, SUB0);

    int fsel = clamp(v[SG_FOLDER], 0, SG_FOLDERS - 1);
    auto folders = [&]() {
    win(10, 22, 118, 170, "Folders", active_win == W_FOLDERS);
    bevel(15, 41, 108, 146, BASE, 0);
    int shown[SG_FOLDERS], count = 0, at = 0;
    for (int f = 0; f < SG_FOLDERS; ++f)
        if (!io.loaded || folder_has(v, f)) { if (f == fsel) at = count; shown[count++] = f; }
    int top = clamp(at - 5, 0, count > 11 ? count - 11 : 0);
    for (int j = 0; j < 11 && top + j < count; ++j) {
        int f = shown[top + j], y = 44 + j * 13, sel = f == fsel;
        if (sel) box(16, y - 2, 106, 13, PEACH);
        box(19, y, 5, 2, mix(YELLOW, CRUST, 64)); box(19, y + 2, 11, 7, YELLOW); box(19, y + 2, 11, 1, mix(YELLOW, TEXT, 128));
        text(34, y + 2, SHORT[f], sel ? CRUST : TEXT);
    }
    for (int k = 0; k < 3; ++k) {
        if (top > 0) box(116 - k, 43 + k, 2 * k + 1, 1, SUB0);
        if (top + 11 < count) box(116 - k, 184 - k, 2 * k + 1, 1, SUB0);
    }
    };
    auto disks = [&]() {
            win(346, 24, 126, 112, "Disks", active_win == W_DISKS);
            bevel(351, 43, 116, 88, BASE, 0);
            int dtop = clamp((int)io.pick - 3, 0, io.disks > 6 ? (int)io.disks - 6 : 0);
            for (int j = 0; j < 6 && dtop + j < (int)io.disks; ++j) {
                int i = dtop + j, y = 46 + j * 14, sel = i == (int)io.pick;
                if (sel) box(352, y - 1, io.disks > 6 ? 104 : 114, 13, BLUE);
                box(372, y + 1, 9, 9, CRUST); box(373, y + 2, 7, 7, sel ? CRUST : BLUE); box(374, y + 6, 5, 3, TEXT);
                char n[12];
                clip(n, io.disk[i], 11);
                for (u32 c = 0; n[c]; ++c) if (n[c] == '.' && (n[c + 1] | 32) == 's') { n[c] = 0; break; }
                text(385, y + 2, n, sel ? CRUST : TEXT);
                if (i == (int)io.pick && io.loaded && same(io.disk[i], io.loaded_name)) box(355, y + 4, 3, 3, sel ? CRUST : YELLOW);
            }
            if (io.disks > 6) {
                box(457, 44, 9, 86, SURF1);
                int span = (int)io.disks - 6, th = clamp(over(86 * 6, (int)io.disks), 10, 86), ty = 44 + over((86 - th) * dtop, span);
                box(457, ty, 9, th, OVER2); box(458, ty + 1, 7, th - 2, LAV);
            }
    };
    auto sounds = [&]() {
            char title[24];
            copy(title, TITLE[fsel], sizeof title);
            win(116, 36, 250, 156, title, active_win == W_SOUNDS);
            bevel(121, 55, 240, 132, BASE, 0);
            u32 bank = bank_of(v);
            u32 p = io.loaded ? sg_preset_of(&font, bank, (u32)clamp(v[SG_SOUND], 0, 127)) : (u32)SG_NONE;
            char num[4], name[20];
            if (p != (u32)SG_NONE) {
                three(num, v[SG_SOUND] + 1);
                text(127, 60, num, MAUVE, 2);
                clip(name, font.preset[p].name, 15);
                text(171, 60, name, TEXT, 2);
            } else if (io.phase) {
                text(127, 62, "Reading...", SUB0);
            } else if (io.failed) {
                text(127, 62, io.failed == 2 ? "Too big for 16 MiB:" : "Can't read this file:", RED);
                clip(name, io.loaded_name, 19);
                text(127, 72, name, SUB0);
            } else if (!io.disks && io.listed) {
                text(127, 62, "No .sf2 in the sf2go folder", SUB0);
            } else if (io.loaded) {
                text(127, 62, "Nothing here", SUB0);
            }
            box(123, 77, 236, 1, SURF0);
            int list[128], n = 0, cur = 0;
            if (io.loaded)
                for (int q = 0; q < 128; ++q)
                    if (in_folder(fsel, q) && has(bank, q)) { if (q == v[SG_SOUND]) cur = n; list[n++] = q; }
            int ltop = clamp(cur - 4, 0, n > 8 ? n - 8 : 0);
            for (int r = 0; r < 8 && ltop + r < n; ++r) {
                int q = list[ltop + r], y = 80 + r * 13, sel = q == v[SG_SOUND];
                if (sel) box(123, y, 236, 13, BLUE);
                three(num, q + 1);
                text(127, y + 3, num, sel ? CRUST : SUB0);
                clip(name, font.preset[sg_preset_of(&font, bank, (u32)q)].name, 19);
                text(151, y + 3, name, sel ? CRUST : TEXT);
            }
    };
    auto mixer = [&]() {
    win(300, 138, 170, 76, "Mixer", active_win == W_MIXER);
    slider(308, 158, "Tone", v[SG_TONE], OVER2, shift);
    slider(308, 172, "Release", v[SG_RELEASE], RED, shift);
    slider(308, 186, "Bits", v[SG_BITS], OVER2, !shift);
    slider(308, 200, "Copy", v[SG_COPY], RED, !shift);
    };
    if (active_win != W_FOLDERS) folders();
    if (active_win != W_DISKS) disks();
    if (active_win != W_SOUNDS) sounds();
    if (active_win != W_MIXER) mixer();
    if (active_win == W_FOLDERS) folders();
    else if (active_win == W_DISKS) disks();
    else if (active_win == W_SOUNDS) sounds();
    else mixer();

    static u32 seen, held_ms;
    u32 heard = sg_held;
    if (heard != seen) { seen = heard; held_ms = ms; }
    gorilla(30, 190, ms - held_ms < 100u, ms);
    for (int i = 0; i < 3; ++i) box(150 + i * 60, 204 + (i & 1) * 6, 2, 2, SURF1);

    if (io.phase) {
        win(130, 80, 220, 64, "Reading disk", 1);
        char n[40];
        copy(n, "Reading ", 9);
        clip(n + 8, io.want_name, 22);
        text(144, 104, n, TEXT);
        bevel(144, 118, 192, 12, BASE, 0);
    }
    if (shown_how & (u32)OP1F_SHOWN_OFF) {
        win(150, 90, 180, 40, "sf2go", 1);
        text(164, 112, "switched off", RED);
    }
}

// ---------------------------------------------------------------- the frame
static struct { u32 stood, refused, ready, made; } page;

extern "C" void sf2go_frame(const Op1fFrame* now) OP1F_NAMED("sf2go_frame");
extern "C" void sf2go_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!page.made) { make_sprites(); page.made = 1; op1f_log(3, "../src/main/sf2go.cpp", 1, "sf2go: base memory mark %u", op1f_memory_2); }
    if (!page.stood) {
        if (op1f_page_stand_in(&op1f_card_sf2go, ASK, 0)) page.stood = 1;
        else if (!page.refused) { page.refused = 1; op1f_log(2, "../src/main/sf2go.cpp", 1, "sf2go: the base did not take its page"); }
    }
    if (!io.pool) io.pool = (unsigned char*)op1f_memory(&op1f_card_sf2go, POOL);
    if (!io.table) io.table = (unsigned char*)op1f_memory(&op1f_card_sf2go, TABLE);

    if (now->disk) { io.was_disk = 1; return; }
    if (io.was_disk) { io.was_disk = 0; io.listed = 0; }
    if (io.pool && io.table) {
        if (!io.listed) {
            list_disks();
            if (!io.loaded && !io.want && !io.phase) {
                char kept[NAME];
                const char* first = kept_name(slot_now, kept) && disk_index(kept) >= 0 ? kept : default_disk();
                if (first) ask_load(first);
            }
        }
        u32 slots = kept_slots;
        if (slots) {
            kept_slots = kept_slots & ~slots;
            char kept[NAME];
            if ((slots >> slot_now) & 1u && kept_name(slot_now, kept) && disk_index(kept) >= 0) ask_load(kept);
        }
        step_load();
    }

    if (sg_font) pick_presets();

    u32 slot = slot_now;
    int v[VALUES];
    for (u32 i = 0; i < (u32)VALUES; ++i)
        if (op1f_param_get(&op1f_card_sf2go, ASK, slot, i, &v[i]) != 0) v[i] = 0;
    int shift = now->shift != 0;
    if (io.was_shift && !shift && io.disks && io.pick < io.disks && !(io.loaded && same(io.disk[io.pick], io.loaded_name))) {
        ask_load(io.disk[io.pick]);
        keep_name(slot, io.disk[io.pick]);
    }
    if (shift && !io.was_shift) active_win = W_DISKS;
    if (!shift && io.was_shift && active_win == W_DISKS) active_win = W_SOUNDS;
    io.was_shift = (u32)shift;

    u32 how = shown_how;
    if (now->page != &op1f_card_sf2go || !(how & (u32)OP1F_SHOWN_UP)) {
        for (int k = 0; k < VALUES; ++k) knob_ticks[k] = 0;
        return;
    }
    step_knobs(slot, v);
    if (now->canvas) paint(now, v);
}
