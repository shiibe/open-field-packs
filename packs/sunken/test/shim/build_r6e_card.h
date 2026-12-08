#pragma once
#define OP1F_NAMED(x)
struct Op1fCard { int x; };
struct Op1fVoiceBlock { unsigned bytes, events, step; int velocity; const int* values; int* out; unsigned frames, voice, slot; void* state; };
struct Op1fInput { unsigned bytes, mine, what, key, shift; int turn; };
struct Op1fFrame { unsigned bytes, ms, shift, disk; const void* page; };
enum { OP1F_VOICE_FRESH = 1, OP1F_VOICE_BEGINS = 2, OP1F_VOICE_ENDS = 4, OP1F_TURN = 1, OP1F_SHOWN_OFF = 2, OP1F_SHOWN_UP = 1 };
enum { OP1F_REDRAWS_MOST = 8, OP1F_REDRAW_PARTS_MOST = 160 };
extern const unsigned op1f_parts_1;
unsigned op1f_ms();
void op1f_show(void* part, int on);
void op1f_move(void* part, const int* m);
void* op1f_node(void* doc, const char* name);
void op1f_log(int, const char*, int, const char*, ...);
void* op1f_picture(const Op1fCard*, const char*);
int op1f_page_stand_in(const Op1fCard*, unsigned, void*);
int op1f_page_parts(const Op1fCard*);
int op1f_page_redraw(const Op1fCard*, int x, int y, int w, int h, void* const* parts, unsigned count);
void* op1f_memory(const Op1fCard*, unsigned);
int op1f_read(const Op1fCard*, unsigned, const char*, void*, int);
int op1f_param_get(const Op1fCard*, unsigned, unsigned, unsigned, int*);
int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned, int);
int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned, int*);
