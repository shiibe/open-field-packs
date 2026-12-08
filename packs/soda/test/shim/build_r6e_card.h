#pragma once
// Host-only stand-in for open-field's card header: only what soda.cpp uses.

#define OP1F_NAMED(x)
enum { OP1F_SHOWN_UP = 1 };
enum { OP1F_VOICE_BEGINS = 1, OP1F_VOICE_ENDS = 2, OP1F_VOICE_FRESH = 4 };
enum { OP1F_REDRAWS_MOST = 8, OP1F_REDRAW_PARTS_MOST = 160 };
struct Op1fCard { int unused; };
struct Op1fFrame { unsigned bytes, frame, ms, mode, screen, shift, popup; const Op1fCard* page; unsigned disk; void* canvas; };
struct Op1fVoiceBlock { unsigned bytes, slot, voice, frames, rate; int* out; const int* values;
                        unsigned step; int velocity; unsigned events, period, playing; void* state; };
enum { OP1F_TURN = 4 };
struct Op1fInput { unsigned bytes, what, key; int turn; unsigned mode, screen, shift, mine; const unsigned* record; unsigned thread; };
extern "C" unsigned op1f_ms();
extern "C" int op1f_param_get(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_param_set(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int value);
extern "C" int op1f_param_heard(const Op1fCard* card, unsigned ask, unsigned place, unsigned index, int* out);
extern "C" int op1f_page_stand_in(const Op1fCard* card, unsigned ask, void* document);
extern "C" void op1f_log(int level, const char* file, int line, const char* format, ...);
extern "C" void* op1f_picture(const Op1fCard* card, const char* name);
extern "C" void* op1f_node(void* document, const char* name);
extern "C" void op1f_move(void* part, const int* matrix);
extern "C" void op1f_show(void* part, int on);
extern "C" int op1f_page_parts(const Op1fCard* card);
extern "C" int op1f_page_redraw(const Op1fCard* card, int x, int y, int w, int h, void* const* parts, unsigned count);
extern "C" const unsigned op1f_parts_1;
