"""Runs pn_pairs of sunken_dsp.s on a model of the few Blackfin instructions it uses and compares it with the C
pn_pairs in host.h. usage: ./asm_vectors > asm_vectors.txt && python3 -I asm_check.py ../sunken_dsp.s asm_vectors.txt"""
import re
import sys

M32 = 0xFFFFFFFF
ACC, JOB, PH, ST, AMPS, TAB = 0x1004, 0x3000, 0x4000, 0x5000, 0x6000, 0x10000


def s32(v):
    v &= M32
    return v - (1 << 32) if v & 0x80000000 else v


def s16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def parse(path, name):
    text = re.sub(r"/\*.*?\*/", "", open(path).read(), flags=re.S)
    body, on = [], False
    for raw in text.splitlines():
        line = raw.strip()
        if line == name + ":":
            on = True
            continue
        if not on:
            continue
        if line.startswith(".size"):
            break
        m = re.match(r"(\.?\w+):\s*(.*)", line)
        if m:
            body.append(("label", m[1]))
            line = m[2]
        for op in line.split(";"):
            if op.strip():
                body.append(("op", op.strip()))
    if not on:
        raise SystemExit("no " + name)
    return body


def regs_in(text):
    return set(re.findall(r"\b([RPI]\d)\b", text))


SAVED = ["R4", "R5", "R6", "R7", "P3", "P4", "P5"]


def step(r, mem, half, op, st):
    m = None
    if op == "[--SP] = (R7:4, P5:3)":
        st["saved"] = [r[k] for k in SAVED]
    elif op == "(R7:4, P5:3) = [SP++]":
        for k, v in zip(SAVED, st["saved"]):
            r[k] = v
    elif op == "RTS":
        return "RTS"
    elif (m := re.fullmatch(r"LSETUP \((\S+), (\S+)\) (LC[01]) = (P\d)", op)):
        st[m[3]] = [m[1], m[2], r[m[4]] & M32]
    elif op == "CC = P0 == 0":
        st["cc"] = r["P0"] == 0
    elif (m := re.fullmatch(r"IF CC JUMP (\S+)", op)):
        if st["cc"]:
            return m[1]
    elif (m := re.fullmatch(r"(P\d) = (-?\d+) \(X\)", op)):
        r[m[1]] = s32(int(m[2]))
    elif (m := re.fullmatch(r"([RPI]\d) = ([RPI]\d)", op)):
        r[m[1]] = r[m[2]]
    elif (m := re.fullmatch(r"([RP]\d) = \[(P\d)(?:\+(\d+))?\]", op)):
        r[m[1]] = mem[s32(r[m[2]] + int(m[3] or 0))]
    elif (m := re.fullmatch(r"(R\d) = \[(I\d)\+\+\]", op)):
        r[m[1]] = mem[r[m[2]]]
        r[m[2]] = s32(r[m[2]] + 4)
    elif (m := re.fullmatch(r"\[([IP]\d)\+\+\] = (R\d)", op)):
        mem[r[m[1]]] = s32(r[m[2]])
        r[m[1]] = s32(r[m[1]] + 4)
    elif (m := re.fullmatch(r"(R\d) \+= (-?\d+)", op)):
        r[m[1]] = s32(r[m[1]] + int(m[2]))
    elif (m := re.fullmatch(r"(R\d) = (R\d) >> (\d+)", op)):
        r[m[1]] = s32((r[m[2]] & M32) >> int(m[3]))
    elif (m := re.fullmatch(r"(P\d) = (P\d) \+ \((P\d) << 1\)", op)):
        r[m[1]] = s32(r[m[2]] + (r[m[3]] << 1))
    elif (m := re.fullmatch(r"(R\d) = (R\d) \+ (R\d)(?: \(NS\))?", op)):
        r[m[1]] = s32(r[m[2]] + r[m[3]])
    elif (m := re.fullmatch(r"(R\d)\.([LH]) = W\[(P\d)\]", op)):
        v = half[r[m[3]]] & 0xFFFF
        r[m[1]] = s32((r[m[1]] & 0xFFFF) | (v << 16)) if m[2] == "H" else s32((r[m[1]] & ~0xFFFF) | v)
    elif (m := re.fullmatch(r"A1 = (R\d)\.H \* (R\d)\.H, A0 = (R\d)\.L \* (R\d)\.L \(IS\)", op)):
        r["A1"] = s16(r[m[1]] >> 16) * s16(r[m[2]] >> 16)
        r["A0"] = s16(r[m[3]]) * s16(r[m[4]])
    elif (m := re.fullmatch(r"(R\d) = \(A0 \+= A1\)", op)):
        r["A0"] += r["A1"]
        r[m[1]] = max(-(1 << 31), min((1 << 31) - 1, r["A0"]))
    else:
        raise SystemExit("the model does not know: " + op)
    return None


def run(body, mem, half, args):
    r = {"R%d" % k: 0xDEAD0000 + k for k in range(8)}
    r.update({"P%d" % k: 0xBEEF0000 + k for k in range(6)})
    r.update({"I%d" % k: 0xFEED0000 + k for k in range(4)})
    r["A0"] = r["A1"] = 0
    for k, v in enumerate(args):
        r["R%d" % k] = v
    before = {k: r[k] for k in SAVED}
    labels = {name: i for i, (kind, name) in enumerate(body) if kind == "label"}
    st = {"cc": False, "LC0": None, "LC1": None}
    pc, steps = 0, 0
    while True:
        if pc >= len(body):
            raise SystemExit("fell off the end")
        kind, op = body[pc]
        here = pc
        pc += 1
        if kind == "label":
            continue
        steps += 1
        if steps > 1000000:
            raise SystemExit("runaway")
        slots = [s.strip() for s in op.split("||")]
        if len(slots) > 1:
            writes = [set(re.findall(r"^\s*\[?([RPI]\d)", s)) for s in slots]
            for i, s in enumerate(slots):
                lhs, rhs = s.split("=", 1)
                reads = regs_in(rhs) | (regs_in(lhs) if s.startswith("[") else set())
                for j, w in enumerate(writes):
                    if i != j and w & reads:
                        raise SystemExit("slots of one instruction share a register: " + op)
        target = None
        for s in slots:
            target = step(r, mem, half, s, st) or target
        if target == "RTS":
            if any(r[k] != before[k] for k in SAVED):
                raise SystemExit("R4-R7 or P3-P5 not restored")
            return
        if target:
            pc = labels[target]
            continue
        for lc in ("LC0", "LC1"):
            loop = st[lc]
            if loop and here == labels[loop[1]] + 1:
                loop[2] -= 1
                if loop[2] > 0:
                    pc = labels[loop[0]]
                else:
                    st[lc] = None
                break


def main():
    body = parse(sys.argv[1], "pn_pairs")
    lines = open(sys.argv[2]).read().splitlines()
    tab = [int(x) for x in lines[0].split()]
    cases = bad = 0
    for line in lines[1:]:
        pairs, phst, amps, acc, want = [[int(x) for x in part.split()] for part in line.split("|")]
        pairs = pairs[0]
        mem = {JOB: PH, JOB + 4: ST, JOB + 8: AMPS, JOB + 12: TAB, JOB + 16: pairs, ACC - 4: 0}
        half = {TAB + 2 * i: v for i, v in enumerate(tab)}
        for p in range(2 * pairs):
            mem[PH + 4 * p], mem[ST + 4 * p] = phst[2 * p], phst[2 * p + 1]
        for q, g in enumerate(amps):
            mem[AMPS + 4 * q] = g
        for j, a in enumerate(acc):
            mem[ACC + 4 * j] = a
        run(body, mem, half, [ACC, JOB])
        got = [s32(mem[ACC + 4 * j]) for j in range(len(acc))] + [mem[PH + 4 * p] & M32 for p in range(2 * pairs)]
        cases += 1
        if got != want:
            bad += 1
            if bad <= 3:
                k = next(i for i in range(len(want)) if got[i] != want[i])
                print("case %d (%d pairs): first difference at %d: asm %d, C %d" % (cases, pairs, k, got[k], want[k]))
    print("%d pn_pairs cases, %d differ" % (cases, bad))
    sys.exit(1 if bad else 0)


main()
