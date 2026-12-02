.text
.balign 4
/* sd_saw_run(int* out, SdJob* job): sd_saw_c of soda_dsp.h (hypersaw's hs_saw_run, renamed) for one saw, bit for bit. One unsigned test against
 * edge (2d - 1, or all ones when 2d overflows or d is 0) skips both corrections on most samples; only the low half
 * of s reaches the multiplies, as in the C's (short).
 * R0 t, R1 d, R2 s, R3 edge, R4 gains (H right, L left), R5 to R7 scratch, I0 r, P0 out, P2 the phase's address. */
.balign 4
.global sd_saw_run;
.type sd_saw_run, STT_FUNC;
sd_saw_run:
	[--SP] = (R7:4);
	P0 = R0;
	P1 = R1;
	R0 = [P1];
	R1 = [P1+4];
	R2 = [P1+8];
	I0 = R2;
	R5 = [P1+12];
	R6 = [P1+16];
	R4 = PACK (R6.L, R5.L);
	P2 = [P1+20];
	R3 = -1 (X);
	R5 = R1;
	R5 += -1;
	R6 = -1 (X);
	R6.H = 32767;
	CC = R5 < R6 (IU);
	IF !CC JUMP .Lsaw_edge_set;
	R3 = R1 << 1;
	R3 += -1;
.Lsaw_edge_set:
	P1 = 64 (X);
	LSETUP (.Lsaw_start, .Lsaw_end) LC0 = P1;
.Lsaw_start:
	R0 = R0 + R1;
	R6 = R0 + R1;
	CC = R6 <= R3 (IU);
	IF CC JUMP .Lsaw_rare;
	R2 = R0 >> 16;
	BITTGL (R2, 15);
.Lsaw_mix:
	R6 = R2.L * R4.L (IS) || R5 = [P0] || NOP;
	R7 = R2.L * R4.H (IS);
	R6 = R6 + R5 (NS) || R2 = [P0+4] || NOP;
	[P0++] = R6;
	R7 = R7 + R2;
.Lsaw_end:
	[P0++] = R7;
	[P2] = R0;
	(R7:4) = [SP++];
	RTS;
.Lsaw_rare:
	R2 = R0 >> 16;
	BITTGL (R2, 15);
	CC = R0 < R1 (IU);
	IF !CC JUMP .Lsaw_wrap;
	R5 = R0 >> 8;
	R6 = I0;
	R5 *= R6;
	R5 >>= 15;
	R6 = 32768 (Z);
	R5 = R6 - R5;
	R5 *= R5;
	R5 >>>= 15;
	R2 = R2 + R5;
	JUMP .Lsaw_mix;
.Lsaw_wrap:
	R5 = R0 + R1;
	CC = R5 < R1 (IU);
	IF !CC JUMP .Lsaw_mix;
	R5 >>= 8;
	R6 = I0;
	R5 *= R6;
	R5 >>= 15;
	R5 *= R5;
	R5 >>>= 15;
	R2 = R2 - R5;
	JUMP .Lsaw_mix;
.size sd_saw_run, .-sd_saw_run

/* sd_svf_run(int* io, int f, int* state): sd_svf_c of soda_dsp.h for one channel, bit for bit: hypersaw's sd_svf_run
 * with its damping read from state[2] (sweet's) instead of a constant.
 * R0 low, R1 band (always within 16 bits), R2 x, R3 f, R4 the damping, R5 R6 scratch, R7 the state's address. */
.balign 4
.global sd_svf_run;
.type sd_svf_run, STT_FUNC;
sd_svf_run:
	[--SP] = (R7:4);
	P0 = R0;
	R7 = R2;
	P2 = R2;
	R3 = R1;
	R4 = [P2+8];
	R0 = [P2];
	R1 = [P2+4];
	P2 = 8 (X);
	P1 = 64 (X);
	LSETUP (.Lsvf_start, .Lsvf_end) LC0 = P1;
.Lsvf_start:
	R2 = [P0];
	R2 >>>= 1;
	R2 = R2 << 16 (S);
	R2 >>>= 16;

	R5 = R1.L * R3.L (IS);
	R6 = R1.L * R4.L (IS);
	R5 >>>= 14;
	R0 = R0 + R5;
	R6 >>>= 14;
	R5 = R2 - R0;
	R5 = R5 - R6;
	R5 *= R3;
	R5 >>>= 14;
	R1 = R1 + R5;
	R1 = R1 << 16 (S);
	R1 >>>= 16;

	R5 = R1.L * R3.L (IS);
	R6 = R1.L * R4.L (IS);
	R5 >>>= 14;
	R0 = R0 + R5;
	R6 >>>= 14;
	R5 = R2 - R0;
	R5 = R5 - R6;
	R5 *= R3;
	R5 >>>= 14;
	R1 = R1 + R5;
	R1 = R1 << 16 (S);
	R1 >>>= 16;

	R5 = R0 << 1;
.Lsvf_end:
	[P0++P2] = R5;
	P2 = R7;
	[P2] = R0;
	[P2+4] = R1;
	(R7:4) = [SP++];
	RTS;
.size sd_svf_run, .-sd_svf_run
