"""Runs hs_svf_run and hs_saw_run of hypersaw_dsp.s on a model of the few Blackfin instructions they use and compares
them with hs_svf_c and hs_saw_c. usage: ./asm_vectors > asm_vectors.txt && python3 -I asm_check.py ../hypersaw_dsp.s asm_vectors.txt"""
import re
import sys

M32 = 0xFFFFFFFF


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
        elif on and line.startswith(".size"):
            break
        elif on and line.endswith(":"):
            body.append(("label", line[:-1]))
        elif on and line and not line.startswith("."):
            body.append(("op", line.rstrip(";").strip()))
    if not on:
        raise SystemExit("no " + name)
    return body


def regs_in(text):
    return set(re.findall(r"\b([RPI]\d)\b", text))


def step(r, mem, op, state):
    m = None
    if op == "[--SP] = (R7:4)":
        state["saved"] = [r["R%d" % k] for k in range(4, 8)]
    elif op == "(R7:4) = [SP++]":
        for i, k in enumerate(range(4, 8)):
            r["R%d" % k] = state["saved"][i]
    elif op == "RTS":
        return "RTS"
    elif (m := re.fullmatch(r"LSETUP \((\S+), (\S+)\) LC0 = (P\d)", op)):
        state["loop"] = [m[1], m[2], r[m[3]]]
    elif (m := re.fullmatch(r"(IF (!?)CC )?JUMP(?:\.S)? (\S+)", op)):
        if not m[1] or state["cc"] != (m[2] == "!"):
            return m[3]
    elif (m := re.fullmatch(r"CC = (R\d) (<|<=) (R\d) \(IU\)", op)):
        a, b = r[m[1]] & M32, r[m[3]] & M32
        state["cc"] = a < b if m[2] == "<" else a <= b
    elif (m := re.fullmatch(r"([RP]\d) = (-?\d+) \(X\)", op)):
        r[m[1]] = s32(int(m[2]))
    elif (m := re.fullmatch(r"(R\d) = (\d+) \(Z\)", op)):
        r[m[1]] = int(m[2]) & 0xFFFF
    elif (m := re.fullmatch(r"(R\d)\.H = (\d+)", op)):
        r[m[1]] = s32((int(m[2]) << 16) | (r[m[1]] & 0xFFFF))
    elif (m := re.fullmatch(r"([RPI]\d) = ([RPI]\d)", op)):
        r[m[1]] = r[m[2]]
    elif (m := re.fullmatch(r"([RP]\d) = \[(P\d)(?:\+(\d+))?\]", op)):
        r[m[1]] = mem[s32(r[m[2]] + int(m[3] or 0))]
    elif (m := re.fullmatch(r"\[(P\d)(?:\+(\d+))?\] = (R\d)", op)):
        mem[s32(r[m[1]] + int(m[2] or 0))] = s32(r[m[3]])
    elif (m := re.fullmatch(r"\[(P\d)\+\+(P\d)?\] = (R\d)", op)):
        mem[s32(r[m[1]])] = s32(r[m[3]])
        r[m[1]] = s32(r[m[1]] + (r[m[2]] if m[2] else 4))
    elif (m := re.fullmatch(r"(R\d) \+= (-?\d+)", op)):
        r[m[1]] = s32(r[m[1]] + int(m[2]))
    elif (m := re.fullmatch(r"(R\d) >>>= (\d+)", op)):
        r[m[1]] = s32(r[m[1]]) >> int(m[2])
    elif (m := re.fullmatch(r"(R\d) >>= (\d+)", op)):
        r[m[1]] = s32((r[m[1]] & M32) >> int(m[2]))
    elif (m := re.fullmatch(r"(R\d) = (R\d) >> (\d+)", op)):
        r[m[1]] = s32((r[m[2]] & M32) >> int(m[3]))
    elif (m := re.fullmatch(r"(R\d) = (R\d) << (\d+) \(S\)", op)):
        r[m[1]] = max(-(1 << 31), min((1 << 31) - 1, s32(r[m[2]]) << int(m[3])))
    elif (m := re.fullmatch(r"(R\d) = (R\d) << (\d+)", op)):
        r[m[1]] = s32(r[m[2]] << int(m[3]))
    elif (m := re.fullmatch(r"BITTGL \((R\d), (\d+)\)", op)):
        r[m[1]] = s32(r[m[1]] ^ (1 << int(m[2])))
    elif (m := re.fullmatch(r"(R\d) = PACK \((R\d)\.L, (R\d)\.L\)", op)):
        r[m[1]] = s32(((r[m[2]] & 0xFFFF) << 16) | (r[m[3]] & 0xFFFF))
    elif (m := re.fullmatch(r"(R\d) = (R\d)\.([LH]) \* (R\d)\.([LH]) \(IS\)", op)):
        half = lambda v, h: s16(v >> 16 if h == "H" else v)
        r[m[1]] = half(r[m[2]], m[3]) * half(r[m[4]], m[5])
    elif (m := re.fullmatch(r"(R\d) \*= (R\d)", op)):
        r[m[1]] = s32(s32(r[m[1]]) * s32(r[m[2]]))
    elif (m := re.fullmatch(r"(R\d) = (R\d) ([+-]) (R\d)(?: \(NS\))?", op)):
        a, b = s32(r[m[2]]), s32(r[m[4]])
        r[m[1]] = s32(a + b if m[3] == "+" else a - b)
    else:
        raise SystemExit("the model does not know: " + op)
    return None


def run(body, mem, args):
    r = {"R%d" % k: 0xDEAD0000 + k for k in range(8)}
    r.update({"P%d" % k: 0xBEEF0000 + k for k in range(6)})
    r["I0"] = 0xFEED0000
    for k, v in enumerate(args):
        r["R%d" % k] = v
    labels = {name: i for i, (kind, name) in enumerate(body) if kind == "label"}
    state = {"cc": False, "loop": None}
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
        if steps > 100000:
            raise SystemExit("runaway")
        slots = [s.strip() for s in op.split("||") if s.strip() != "NOP"]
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
            target = step(r, mem, s, state) or target
        if target == "RTS":
            return r
        if target:
            pc = labels[target]
            continue
        loop = state["loop"]
        if loop and here == labels[loop[1]] + 1:
            loop[2] -= 1
            if loop[2] > 0:
                pc = labels[loop[0]]
            else:
                state["loop"] = None


def main():
    bodies = {"svf": parse(sys.argv[1], "hs_svf_run"), "saw": parse(sys.argv[1], "hs_saw_run")}
    counts, bad = {}, 0
    for line in open(sys.argv[2]):
        kind, rest = line.split(" ", 1)
        left, right = rest.split("|")
        a, want = [int(x) for x in left.split()], [int(x) for x in right.split()]
        mem = {}
        if kind == "svf":
            f, low, band, io = a[0], a[1], a[2], a[3:]
            mem.update({0x1000 + 4 * k: v for k, v in enumerate(io)})
            mem[0x2000], mem[0x2004] = low, band
            r = run(bodies[kind], mem, [0x1000, f, 0x2000])
            got = [mem[0x2000], mem[0x2004]] + [mem[0x1000 + 4 * k] for k in range(len(io))]
        else:
            out = a[5:]
            mem.update({0x1000 + 4 * k: v for k, v in enumerate(out)})
            for k, v in enumerate(a[:5] + [0x4000]):
                mem[0x3000 + 4 * k] = s32(v)
            mem[0x4000] = 0
            r = run(bodies[kind], mem, [0x1000, 0x3000])
            got = [mem[0x4000] & M32] + [mem[0x1000 + 4 * k] for k in range(len(out))]
        counts[kind] = counts.get(kind, 0) + 1
        if got != want:
            bad += 1
            if bad <= 3:
                k = next(i for i in range(len(want)) if got[i] != want[i])
                print("%s case %d: first difference at %d: asm %d, C %d" % (kind, counts[kind], k, got[k], want[k]))
        if any(r["R%d" % k] != 0xDEAD0000 + k for k in range(4, 8)):
            raise SystemExit("R4-R7 not restored")
    print(", ".join("%d %s cases" % (n, k) for k, n in sorted(counts.items())) + ", %d differ" % bad)
    sys.exit(1 if bad else 0)


main()
