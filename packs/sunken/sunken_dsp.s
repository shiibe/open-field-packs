.text
.balign 4
.global pn_pairs;
.type pn_pairs, STT_FUNC;
pn_pairs:
	[--SP] = (R7:4, P5:3);
	P4 = R0; P5 = R1;
	P3 = [P5]; R0 = [P5+4]; I0 = R0; R0 = [P5+8]; I1 = R0; P2 = [P5+12]; P0 = [P5+16];
	CC = P0 == 0;
	IF CC JUMP .Ldone;
	LSETUP (.Lpair, .Lpair_end) LC1 = P0;
.Lpair: R1 = [P3]; R6 = [P3+4];
	R4 = R1 >> 22; P1 = R4; R4 = R6 >> 22; P5 = R4;
	R2 = [I0++]; R7 = [I0++]; R3 = [I1++];
	I2 = P4; R0 = P4; R0 += -4; I3 = R0; P0 = 32 (X);
	LSETUP (.Lf, .Lf_end) LC0 = P0;
.Lf:	P1 = P2 + (P1 << 1);
	P5 = P2 + (P5 << 1);
	R1 = R1 + R2 (NS) || R0.L = W[P1] || R5 = [I2++];
	R6 = R6 + R7 (NS) || R0.H = W[P5] || [I3++] = R4;
	R4 = R1 >> 22;
	P1 = R4;
	R4 = R6 >> 22;
	P5 = R4;
	A1 = R0.H * R3.H, A0 = R0.L * R3.L (IS);
	R4 = (A0 += A1);
.Lf_end: R4 = R4 + R5;
	[I3++] = R4;
	[P3++] = R1;
.Lpair_end: [P3++] = R6;
.Ldone:
	(R7:4, P5:3) = [SP++];
	RTS;
.size pn_pairs, .-pn_pairs
