---
title: "Fault Models: Location, Timing, Multiplicity and Effect, and How They Map to a Pipeline"
slug: "fault-models"
date: "2026-12-24"
updated: "2026-12-24"
description: "A fault model says what a physical fault does to the bits a processor holds. This chapter describes faults by location, timing, multiplicity and effect, shows how one wrong bit in a pipeline register becomes a skipped or changed RISC-V instruction, and explains why single-fault and multiple-fault models lead to different defences."
tags: [hardware-security, fault-injection, fault-models, instruction-skip, bit-flip, pipeline, risc-v]
series: "hardware-security"
series_order: 123
teaches: [hws-fault-model-parameters, hws-instruction-skip-model, hws-bit-flip-set-reset-stuck, hws-pipeline-fault-mapping, hws-multiple-faults]
mentions: [hws-fault-vocabulary]
prerequisites: [em-laser-and-other-injection-techniques]
merged_from: []
---

A clock glitch, a voltage dip, an electromagnetic pulse and a laser shot all end the same way: some flip-flops inside a chip capture a wrong value. [Why faults happen](/why-faults-happen-timing-violations#common-root) showed how a shortened clock period or a lowered supply voltage makes a register sample a signal before it has settled, and [the previous chapter](/em-laser-and-other-injection-techniques) compared the injection techniques by how precisely they hit. This chapter follows the wrong bit into the processor, where the program sees, for example, an instruction that seems to vanish or a branch that goes the other way.

A **fault model** describes that wrong value at the level an attacker or an evaluator works with, and it is an assumption. An attack on a cipher may assume that one byte of the state becomes random, and a defence tested against single instruction skips has not been tested against two. A model stated at the wrong level makes a countermeasure either too weak, because the hardware produces effects the model leaves out, or more costly than it needs to be.

The experiments run on toy code: RISC-V instructions encoded and decoded with the GNU assembler and objdump, and a Python model of a PIN check.

**Prerequisites:** [the injection techniques](/em-laser-and-other-injection-techniques), the terms transient, permanent and effective fault from [why faults happen](/why-faults-happen-timing-violations#vocabulary), [RISC-V instruction encoding](/riscv-registers-and-integer-instructions#encoding) and [the five-stage pipeline](/delving-deeper-into-the-mips-pipeline).

## Four parameters describe a fault {#parameters}

Yuce, Schaumont and Witteman (Journal of Hardware and Systems Security, 2018) proposed describing any fault that has appeared inside a processor by four parameters. This series writes them as the tuple (location, timing, multiplicity, effect).

- **Location** is the storage element that holds the wrong bits: the program counter, the instruction register between fetch and decode, an operand latch, the ALU result, the register file, a control and status register (CSR), a condition flag, or memory. The spatial precision of the technique decides how well the attacker controls it.
- **Timing** says when the fault appears, counted in clock cycles from a trigger, and how long it lasts. A transient fault lasts until the element is written again, so a register written once at boot, such as a protection setting, can keep it for as long as the system runs. A permanent fault survives later writes and resets ([why faults happen](/why-faults-happen-timing-violations#vocabulary) also names a semi-permanent class between the two).
- **Multiplicity** says how many bits are wrong (one bit, a byte, a word or an arbitrary set, tuned through the intensity of the stress) and how many separate fault events occur in one run.
- **Effect** says what the wrong value is: a bit flip, a bit set, a bit reset, a stuck-at fault or a random value. The [next section](#bit-effects) defines each one.

Yuce et al. call two of the parameters size and duration. This series uses multiplicity, which also counts fault events, and timing, which also says when the fault strikes. A complete model is written as one tuple, for example (bit 12 of the instruction register, the cycle in which the branch is decoded, one bit in one event, flip). Figure 1 shows the values each parameter can take.

![Four boxes, one per parameter of a fault. Location lists the program counter, the instruction register between fetch and decode, operands and control, the ALU result, the register file, CSRs and memory. Timing lists the cycle after a trigger and the duration, transient or permanent. Multiplicity lists one bit, a byte, a word, several registers and several events. Effect lists flip, set, reset, stuck-at and random. A box at the bottom gives one complete model: location instruction register bit 12, timing the decode cycle of the branch, multiplicity one bit and one event, effect flip.](figures/fault-axes.svg)

*Figure 1. The four parameters of a fault model and the values each one takes. A model picks one value on every axis.*

The location matters even when the other three parameters are fixed. Yuce et al. worked through a single-bit flip on a small instruction set. When the flip hits an operand of an XOR, the result has exactly one wrong bit. When it hits an operand used to compute the address of a load, the load fetches a different word, and the destination register can end up with any number of wrong bits. One wrong bit at the fault site can look like many where the program observes it, a point that returns with [multiple faults](#multiplicity).

A model can be stated at several levels of a system, and the papers in this chapter use all of them:

- **Circuit or RTL**: one flip-flop flips, is set, is reset or sticks; for example one bit of the instruction register flips.
- **Pipeline register**: what a corrupted register between two stages does; for example the decode register latches too early and the instruction is skipped.
- **Fetch word**: what happens to the bits fetched from memory; for example a 32-bit word is skipped and the previous one is fetched again.
- **Instruction**: what the program sees; for example an instruction is skipped or replaced, or a register is corrupted.
- **Algorithm**: what a cryptanalysis assumes; for example one byte of the AES state becomes random before the last MixColumns.

The lower levels describe causes and the higher levels consequences. A software defence is reasoned about at the instruction level, but whether its model is realistic is decided below.

<Quiz id="q1" />

## Bit-level effects: flip, set, reset and stuck-at {#bit-effects}

At the bottom of every model is one storage bit with a wrong value. Five effects cover almost everything reported.

- A **bit flip** inverts the bit.
- A **bit set** forces the bit to one, and a **bit reset** forces it to zero.
- A **stuck-at** fault holds the bit at one value across later writes. A register that was reset takes the next value written to it, while a stuck bit keeps its value.
- A **random** fault leaves the bit or word with an unpredictable value.

Yuce et al. note that every injection technique can produce bit flips, while laser and electromagnetic pulses can also produce set, reset and stuck-at faults. A set or a reset changes nothing when the bit already holds the forced value. The program below applies each effect to every bit of the byte 0x99 and then counts, over every byte value and bit position, how often each effect changes the value.

```python title="effects.py"
# Bit-level fault effects on one 8-bit register, and how often each one changes anything.
def flip(v, b):  return v ^ (1 << b)
def set_(v, b):  return v | (1 << b)
def reset(v, b): return v & ~(1 << b) & 0xFF

EFFECTS = {"flip": flip, "set": set_, "reset": reset}

v = 0x99
print("value", f"0x{v:02X}", "=", f"{v:08b}")
for name, f in EFFECTS.items():
    row = [f(v, b) for b in range(8)]
    changed = sum(r != v for r in row)
    print(f"{name:5s} bit 0..7:", " ".join(f"{r:02X}" for r in row), f" effective {changed}/8")

cases = 256 * 8                          # every value, every bit position
for name, f in EFFECTS.items():
    eff = sum(f(x, b) != x for x in range(256) for b in range(8))
    print(f"{name:5s} changes the value in {eff} of {cases} cases ({eff / cases:.0%})")

# a stuck-at-0 fault on bit 0 survives every later write
stuck = lambda w: w & ~1
print("writes 99 00 FF read back", " ".join(f"{stuck(w):02X}" for w in (0x99, 0x00, 0xFF)))
```

```text id="effects-out"
value 0x99 = 10011001
flip  bit 0..7: 98 9B 9D 91 89 B9 D9 19  effective 8/8
set   bit 0..7: 99 9B 9D 99 99 B9 D9 99  effective 4/8
reset bit 0..7: 98 99 99 91 89 99 99 19  effective 4/8
flip  changes the value in 2048 of 2048 cases (100%)
set   changes the value in 1024 of 2048 cases (50%)
reset changes the value in 1024 of 2048 cases (50%)
writes 99 00 FF read back 98 00 FE
```

The byte 0x99 has four ones and four zeros, so a set changes it at four positions and a reset at the other four. Over all values a single-bit set or reset is effective in exactly half of the cases, because each bit is zero in half of the values, while a flip always is. The last line shows the stuck-at fault surviving the writes 0x99, 0x00 and 0xFF in turn.

Whether a set or reset fault is effective therefore depends on the data. An attacker who only sees whether a computation went wrong learns the bit that was hit: under a set fault the computation fails if the bit was zero and succeeds if it was already one. Such safe-error attacks are treated in [fault attacks against public-key code](/fault-attacks-on-rsa-and-ecc).

**Effects seen in whole registers.** Quénéhervé, Tanguy, Dafali and Lapôtre (a 2026 conference paper) glitched the clock while firmware wrote the [RISC-V protection registers](/pmp-as-a-security-boundary) on three open-source cores, Ibex, VexRiscv and CVA6, and read the registers back after every glitch. They sorted the corrupted values into seven effects: a single, double or multiple (more than two) bit flip; a **reset** of the whole register to zero; a **set** to all ones; a **shift**, where the right pattern lands at the wrong position; and a **no-update**, where the register keeps its previous value although a write was issued. A no-update is what the timing model of [why faults happen](/why-faults-happen-timing-violations#violated-setup) gives when every bit of the write arrives late. Figure 2 shows all seven on one write.

![A register holds 0x76 before a write of 0x99, and eight rows show what can be read back: correct, 0x99; single flip of bit 2, 0x9D; double flip of bits 2 and 5, 0xBD; multiple flip of bits 0, 2 and 5, 0xBC; reset, 0x0; set, all ones, 0xFFFFFFFF; shift by 16 bits, 0x990000; no-update, 0x76, the old value. A note says that after one write a no-update reads the same as a stuck-at fault, and that the non-zero starting value is what separates a no-update from a reset.](figures/register-effects.svg)

*Figure 2. Register-level effects on a write of 0x99 to a register that held 0x76; the starting value is what lets a no-update be told apart from a reset.*

Before the configuration was written, every protection register was set to 0x76, so a register that reads back 0x76 kept its old value (no-update), and one that reads zero was cleared (reset); with a starting value of zero the two would look identical. One reading cannot separate a no-update from a stuck-at fault, since both leave the old value; that needs a second write.

Each core received 836,381 glitches. The protection registers ended up corrupted in 2,202 runs on Ibex, 1,627 on CVA6 and 43 on VexRiscv. On Ibex and VexRiscv the corruptions were bit flips and a few no-updates, while CVA6 also showed sets, resets and shifts. The same glitch generator and firmware gave a different mix on each core, so the effect belongs to the implementation as much as to the technique. What these corruptions do to a protected region is the subject of [faults against isolation](/faults-against-pmp-and-isolation).

<Quiz id="q2" />

## How an instruction gets skipped {#instruction-skip}

The most widely used fault model for software is the **instruction skip**: the instruction at one position has no architectural effect, and execution continues with the next one. Yuce et al. list it first among the control-flow models, with skipping several instructions, replacing an instruction, inverting a branch and tampering with a loop counter. It is popular because it is easy to apply: delete one line of a listing and run it again.

No flip-flop stores the fact that an instruction was skipped. A skip is what the program sees when some register at the front of the pipeline holds a wrong value, and several mechanisms produce it.

- The **program counter** is wrong. Flipping bit 2 of a program counter that holds 0x100 gives 0x104, which skips the instruction at 0x100; when bit 2 was already set, the flip moves back by 4 bytes and repeats the previous instruction.
- The **fetch** returns a stale word, so an instruction is lost or repeated ([next section](#fetch-words)).
- The **instruction register** between fetch and decode holds an encoding that changes nothing visible: a branch whose condition is now false, an instruction writing another register, or an encoding the core rejects. A rejected encoding raises an illegal-instruction exception, which looks like a skip only if the trap handler returns to the next instruction.
- A **control bit** that marks a pipeline slot as valid is cleared, or the destination's write-enable is lost, so the instruction passes as an empty slot or its result is never written.

The third mechanism can be checked directly on the heart of a PIN check: `a0` holds the entered PIN, `a1` the stored one, and `a2` ends as 1 when access is granted.

| Instruction | Meaning |
|---|---|
| `addi a2, zero, 0` | granted = 0 |
| `sub t0, a0, a1` | t0 = entered PIN minus stored PIN |
| `bne t0, zero, .+8` | wrong PIN: jump over the next instruction |
| `addi a2, zero, 1` | granted = 1 |

Both decoding programs in this chapter call `disassemble` from a small helper module, `rvtools`, which writes the lines to a file, runs the GNU assembler and objdump on it and returns each instruction as (word, mnemonic, operands); the golden encodings are assembled without the C extension so that each one stays 32 bits.

The program flips each of the 32 bits of each instruction and decodes every result with the GNU toolchain for an RV32IMAC core, the instruction set of the microcontroller in the next section. It sorts the results into four classes: the low two bits are no longer 11, so the word begins a 16-bit compressed instruction; no RV32IMAC instruction has the encoding; the same operation with other operands; or another operation.

```python title="flipdecode.py"
# Flip each bit of four RV32 instructions and decode every result with the GNU toolchain.
from rvtools import disassemble
PROGRAM = ["addi a2, zero, 0", "sub t0, a0, a1", "bne t0, zero, .+8", "addi a2, zero, 1"]
golden = [disassemble([".option norvc", ins], march="rv32ima_zicsr")[0] for ins in PROGRAM]

def classify(gold_mnem, word, mnem):
    if word & 0b11 != 0b11:
        return "16-bit"                  # low bits no longer 11: a compressed instruction
    if mnem == ".insn":
        return "illegal"                 # no instruction of RV32IMAC has this encoding
    return "same op" if mnem == gold_mnem else "other op"

KINDS = ["16-bit", "illegal", "same op", "other op"]
print(f"{'instruction':18s}" + "".join(f"{k:>9s}" for k in KINDS))
detail = []
for word, mnem, ops in golden:
    flips = [word ^ (1 << b) for b in range(32)]
    lines = [[f".insn 4, {f:#010x}"] if f & 3 == 3 else    # a 16-bit start: decode both parcels
             [f".insn 2, {f & 0xFFFF:#06x}", f".insn 2, {f >> 16:#06x}"] for f in flips]
    decoded = [disassemble(ls) for ls in lines]          # each at address 0
    kinds = [classify(mnem, f, d[0][1]) for f, d in zip(flips, decoded)]
    print(f"{mnem + ' ' + ops:18s}" + "".join(f"{kinds.count(k):9d}" for k in KINDS))
    for b, d in enumerate(decoded):
        detail.append(f"{mnem} bit {b:2d}: " + "; ".join("illegal" if m == ".insn" else f"{m} {o}" for _, m, o in d))
print("\n".join(detail))
```

<details><summary>The helper module rvtools, used by both decoding programs</summary>

```python title="rvtools.py"
"""Assemble and disassemble RV32 code with the GNU toolchain (as + objdump)."""
import re
import shutil
import subprocess

PREFIX = next(p for p in ("riscv64-unknown-elf-", "riscv64-elf-") if shutil.which(p + "as"))


def _run(*cmd):
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout


def disassemble(lines, march="rv32imac_zicsr", numeric=False):
    """Assemble the lines for an RV32 core with extensions `march` and disassemble the object with that ISA.
    Returns (word, mnemonic, operands) per instruction; unknown encodings come back as '.insn'."""
    with open("t.s", "w") as f:
        f.write("\n".join(lines) + "\n")
    _run(PREFIX + "as", "-march=" + march, "-o", "t.o", "t.s")
    opts = "no-aliases,numeric" if numeric else "no-aliases"
    out = _run(PREFIX + "objdump", "-d", "-z", "-M", opts, "t.o")
    rows = []
    for line in out.splitlines():
        if re.match(r"\s+[0-9a-f]+:\t", line):
            parts = line.split("\t")
            ops = parts[3].split(" ")[0] if len(parts) > 3 else ""
            rows.append((int(parts[1].strip(), 16), parts[2], ops))
    return rows
```

</details>

It prints the count table and then all 128 variants; the table and five of the variants are:

```text id="flipdecode-out"
instruction          16-bit  illegal  same op other op
addi a2,zero,0            2        2       22        6
sub t0,a0,a1              2       11       15        4
bne t0,zero,8             2        4       22        4
addi a2,zero,1            2        2       22        6
bne bit 10: bne t0,zero,0
bne bit 12: beq t0,zero,8
bne bit 14: bge t0,zero,8
addi bit 20: addi a2,zero,1
sub bit 30: add t0,a0,a1
```

Most single flips keep the operation and change an operand, because most of the 32 bits encode registers and immediates. Bits 0 and 1 turn every instruction into the start of a compressed one, so the fetch unit reads its 32 bits as 16-bit parcels, and in the branch those parcels contain no branch at all. Figure 3 shows what each flip does to the branch.

![The 32 bits of bne t0, zero, 8 split into fields, with what a flip in each field decodes to. Bits 0 and 1 of the opcode: two 16-bit parcels, and with bit 0 no branch is left. Bits 2 to 6 of the opcode: illegal three times, a CSR write once and a store once. Bits 7 to 11, immediate: the branch target moves, and bit 10 makes the target the branch itself. Bits 12 to 14, funct3: beq, illegal, bge. Bits 15 to 19, rs1: another register is tested. Bits 20 to 24, rs2: t0 is compared with another register. Bits 25 to 31, immediate: the target moves further. Red rows can let a wrong PIN reach the grant: bits 0 and 1 (bit 0 leaves no branch), funct3 (beq always, bge when the entered PIN is the smaller), and rs1 or rs2, depending on what the other register holds. The row for bits 2 to 6 is amber: those flips let a wrong PIN in only if the trap handler returns to the next instruction or the store completes.](figures/branch-flips.svg)

*Figure 3. The 32 single-bit flips of the branch in the PIN check, grouped by field. Red rows can let a wrong PIN through directly, the amber row only if a trap returns or a store completes.*

Read with the PIN check in mind, the variants fall into groups.

1. **Bit 12** turns `bne` into `beq`. With a wrong PIN, `t0` is not zero, the inverted branch is not taken, and the grant runs: a branch inversion from one flip in the funct3 field.
2. **Bit 14** gives `bge t0, zero`, which jumps over the grant only when the entered PIN is at least the stored one. Every wrong PIN smaller than the stored one now gets through, so the effect depends on the data.
3. **Bits 15 to 24** make the branch test a different register, and the outcome depends on what that register holds.
4. **Bit 10** makes the branch jump to itself. A wrong PIN then hangs the core, a denial of service that is visible at once.
5. **Bits 0 to 6** change the opcode, and most of these flips remove the branch. Bit 0 gives `c.add s0, s8` followed by a 16-bit hint that does nothing, so the grant runs for every wrong PIN. Bit 1 gives the same hint after a shift of `s0` by 56, an amount RV32 reserves for custom extensions, so the core either runs it and has no branch left or traps. Bit 6 gives a halfword store of zero to `t0` plus 8, and if the store completes the grant runs as well. Bits 2, 3 and 5 give illegal encodings, and bit 4 a write to CSR 0x000, which the privileged specification does not define, so it traps too. Every trapping flip lets the wrong PIN in whenever the trap handler returns to the next instruction.

The first instruction gives the most instructive case. Flipping **bit 20** of `addi a2, zero, 0` turns it into `addi a2, zero, 1`, so `a2` says "granted" from the start, and a wrong PIN that correctly takes the branch still gets in. The check itself ran correctly; the weakness is that "denied" and "granted" differ in one bit, which is why hardened code uses constants that differ in many bits ([software fault countermeasures](/fault-countermeasures-in-software#hardened-booleans)).

A flip in the destination field (bits 7 to 11 of `addi`) writes the constant to another register and leaves `a2` with its old value. Seen from `a2` that is an instruction skip, although the instruction executed: the instruction-level model can be right about the outcome and silent about the cause. The "illegal" column depends on the core, since a core with more extensions, such as bit manipulation, decodes some of those words as real instructions.

> [!DEEPER] Going deeper
> RISC-V defines two encodings as illegal on purpose. The specification makes a 16-bit parcel of all zeros an illegal instruction, so that a jump into zeroed memory traps at once, and an instruction of all ones illegal as well, to catch unprogrammed non-volatile memory, disconnected buses and broken memory devices. Both choices also help against faults: a reset or a set of the whole instruction register gives an encoding that traps instead of running. The trap helps only if the handler treats an unexpected illegal instruction as an attack and stops; a handler that returns to the next instruction turns the fault back into a clean instruction skip.

<Quiz id="q3" />

## Faults on fetch words {#fetch-words}

On a small microcontroller the instruction register is filled from flash, which returns a fixed number of bits per access. Alshaer, Al-Kaf, Egloff and Beroulle (IOLTS 2024) glitched the clock of a SiFive microcontroller with an E31 core, which implements RV32IMAC with a five-stage pipeline and fetches 32 bits per flash access. With the C extension, code is a stream of 16-bit parcels ([compressed instructions](/riscv-compressed-instructions#two-lengths)): a 32-bit instruction has 11 in its lowest two bits, may start at any 16-bit boundary, and is stored low half first. One flash word may therefore hold one instruction, two compressed ones, or the halves of two different instructions.

Because a glitch acts on the fetch, Alshaer et al. stated their models on 32-bit flash words:

- **Skip 32 bits**: word $i$ is not delivered and execution resumes with word $i+1$.
- **Skip and repeat 32 bits**: word $i+1$ is not delivered and word $i$ is delivered a second time in its place.
- **Replace 16 bits**: the upper or lower half of one word is replaced by the matching half of a neighbouring word.
- **Combination**: one glitch causes more than one of these effects.

On code where every instruction fills one aligned word, skipping a word skips an instruction. In their second test program a 16-bit `c.nop` placed before six 32-bit instructions makes each of them straddle two words. The program below rebuilds the instruction stream from the published words, as written and with word 5 skipped and word 4 repeated.

```python title="fetchwords.py"
# Encoding-level fault models on 32-bit fetch words (the misaligned program of Alshaer et al., IOLTS 2024).
from rvtools import disassemble

WORDS = [int(w, 16) for w in "0e130001 8e9303be 839300ae 03330273 031301fe 8f930063 000100df".split()]

def show(title, words):
    halves = [h for w in words for h in (w & 0xFFFF, w >> 16)]   # low half is fetched first
    stream = []                                  # rebuild instructions from 16-bit parcels
    i = 0
    while i < len(halves):
        if halves[i] & 3 == 3:
            stream.append(f".insn 4, {halves[i] | halves[i + 1] << 16:#010x}")
            i += 2
        else:
            stream.append(f".insn 2, {halves[i]:#06x}")
            i += 1
    print(title)
    for word, mnem, ops in disassemble(stream, numeric=True)[3:6]:
        print(f"  {word:08x}  {mnem} {ops}")

show("golden", WORDS)
show("skip word 5, repeat word 4", WORDS[:4] + [WORDS[3]] + WORDS[5:])
```

```text id="fetchwords-out"
golden
  02738393  addi x7,x7,39
  01fe0333  add x6,x28,x31
  00630313  addi x6,x6,6
skip word 5, repeat word 4
  02738393  addi x7,x7,39
  02730333  mul x6,x6,x7
  00630333  add x6,x6,x6
```

No instruction was skipped. Figure 4 follows the parcels: word 4 carries the end of the `addi` and the start of the `add`, and word 5 the end of the `add` and the start of the next `addi`. When word 4 arrives twice, the start of the `add` is joined to the end of the `addi`, giving `02730333`, which has the opcode of `add` but funct7 0000001 instead of 0000000 and so decodes as `mul x6, x6, x7`. The next pair of parcels forms `add x6, x6, x6`. This is the faulty execution Alshaer et al. observed on the chip, and they used the change from ADD to MUL to argue that these faults arise before the decode stage.

![Two rows of 16-bit parcels with their hexadecimal values. The golden row shows words 3 to 6, each split into a low and a high half, and brackets join the high half of one word to the low half of the next into addi x7, add x6 and addi x6. In the faulty row word 5 is lost and word 4 is fetched again in its place, and the same joining now gives addi x7, mul x6 and add x6.](figures/skip-repeat.svg)

*Figure 4. Skip and repeat on misaligned code. Repeating word 4 in place of word 5 joins parcels from different instructions into new ones.*

The authors classified every faulty run by the model that explains it, for clock glitches on the aligned and misaligned programs, and in a companion paper (Alshaer et al., DFT 2024) for voltage glitches on an aligned program on the same core. The percentages are shares of the faulty runs.

| Model | Clock, aligned | Clock, misaligned | Voltage, aligned |
|---|---|---|---|
| Skip 32 bits | 0.87 | 1.54 | 13.85 |
| Skip and repeat 32 bits | 82.60 | 53.08 | 36.23 |
| Replace 16 bits | 6.96 | 40.76 | not used |
| Combination | 0.87 | 3.08 | 47.03 |
| Other (unexplained) | 8.70 | 1.54 | 0.61 |

The voltage column omits two models from the [next section](#pipeline), partial update (0.3) and skip with forwarding (1.98). Faulty runs were rare: 0.575% of the aligned and 0.65% of the misaligned clock-glitched runs, and 3.285% of the voltage-glitched runs. Code layout is part of the fault model, since moving the same instructions by 2 bytes raised Replace 16 bits from 6.96% to 40.76%, and so is the technique, since the voltage glitch produced combinations in almost half of its faulty runs.

> [!DEEPER] Going deeper
> The same DFT 2024 study glitched an Arm Cortex-M4 microcontroller whose flash interface delivers 64 bits at a time. There the models appeared with 64-bit blocks (Skip 64 bits, Skip and repeat 64 bits), together with a non-sequential skip and repeat that the RISC-V chip did not show, while combinations appeared only on the five-stage RISC-V core; the authors suggest the deeper pipeline as the reason. The block size of a fetch-word model is the width of the fetch path, so on an application-class core with an instruction cache the natural unit becomes a cache line or a fetch block of the decoder. Thumb-2 on Arm mixes 16-bit and 32-bit instructions much as RISC-V with C does, and x86 instructions are 1 to 15 bytes long, so a corrupted fetch on any of them can realign the stream into instructions that were never written.

<Quiz id="q4" />

## Mapping faults onto the pipeline {#pipeline}

The pipeline registers are where a fault becomes an instruction-level effect. Figure 5 places the effects on a five-stage in-order pipeline like the E31's, with a register between each pair of stages.

![A five-stage pipeline drawn from top to bottom: the program counter, fetch, the IF/ID register, decode, ID/EX, execute, EX/MEM, memory, MEM/WB and write-back, with the CSRs below. A dashed forwarding path runs from EX/MEM and MEM/WB back to decode. Beside each register is the effect a fault there has: program counter, a jump elsewhere, giving a skip, a repeat or a far jump; IF/ID, another instruction, other operands or an illegal encoding; ID/EX, a wrong operand or destination, or a cancelled write; EX/MEM, a wrong result or a load or store at a wrong address; MEM/WB, the write lost while the forwarded value is used; CSRs, protection or mode wrong until the next write.](figures/pipeline-faults.svg)

*Figure 5. Where each instruction-level effect comes from in a five-stage pipeline. The dashed path is forwarding.*

- **Program counter.** Low bits move the fetch by a few instructions, a skip or a repeat; high bits send it far away.
- **IF/ID.** The fetched instruction: every result of the bit-flip program.
- **ID/EX.** Decoded control signals and operand values. A wrong operand gives one wrong bit for a logical operation and an arbitrary result for an address; a wrong destination index or a cleared write-enable leaves the intended register unchanged.
- **EX/MEM.** A wrong ALU result, or a load or store at the wrong address.
- **MEM/WB and forwarding.** The write to the register file can be lost after a dependent instruction already received the value through forwarding.
- **CSRs.** Written rarely, so a fault lasts until the next write, perhaps the next reset.

Two published studies make the mapping concrete. Malik, Mihir and Aysu presented CRAFT (HASP 2025), which simulates the synthesised netlist of the cv32e40x, a four-stage RISC-V microcontroller core, with clock glitches inserted; the netlist is the earliest design stage that carries the delays of the logic cells, so timing violations can happen in simulation. The register between fetch and decode sits behind a long combinational path through the decoder of compressed instructions, and a glitch makes it latch too early. With the glitch offset fixed at 0.833 ns, the glitch width alone selected the effect:

| Width (ns) | Effect | Illegal flag |
|---|---|---|
| up to 2.967 | skipped | raised |
| 3.067 to 3.567 | destination zeroed | raised |
| 3.667 to 4.289 | destination zeroed | not raised |
| 4.289 to 4.339 | upper destination bits corrupted | not raised |

In the first two cases the latched word is not a legal encoding and the core raises its illegal-instruction flag; in their setup, with no handler installed, execution continued with the next instruction. In the last two the decoder input was latched in time to look legal but its output was still late, so a valid-looking instruction ran on corrupted data and nothing was flagged. Rows two and three show the same zeroed destination, flagged at 3.567 ns and silent at 3.667 ns, so 0.1 ns of glitch width separates a detected fault from a silent one, and a defence that relies on the illegal-instruction trap covers only the first two rows.

Alshaer et al.'s voltage campaign on the E31 showed the forwarding case. In **skip with forwarding**, `addi x28, x28, 0x3b` was skipped, yet the following `or x6, x28, x7` computed its correct result while `x28` kept its initial value: the result passed through the forwarding network but was never written back. It reached instructions up to three positions later and no further, which fits forwarding from the fifth stage back to the second. They also observed a **partial update**, where some bits of an internal register keep the previous value or a precharge value: `addi x7, x29, 0x27` executed as `addi x29, x29, 0x27` because four bits of the destination field kept the values of the instruction before it. Neither effect fits "skip" or "corrupt" at the instruction level without losing what happened to the register file.

Laurent, Beroulle, Deleuze and Pebay-Peyroula reached the same conclusion from RTL simulation. At DATE 2019 they [injected faults into the RTL](/fault-simulation-emulation-and-formal-analysis#rtl-simulation) of the Rocket RISC-V core running a protected program from the FISSC collection of secure test programs. They pointed to the **hidden registers** of the pipeline, which hold data for a cycle or two and which software cannot name, and showed that faults in them can bypass countermeasures built for the instruction-skip and memory-corruption models and can leak secret data held there. In a longer paper the same year (Microprocessors and Microsystems) they argued for cross-layer models: derive the software fault model from the microarchitecture, then design the countermeasure against it.

<Quiz id="q5" />

## Single and multiple faults {#multiplicity}

Multiplicity has two meanings that are easy to mix up. A **single fault** is one fault event, one glitch or one pulse; it can corrupt one bit or a whole word and is still one fault. **Multiple faults** are several events in one execution, or one event that reaches several unrelated elements. The 2026 study above set its glitch generator to one glitched cycle per run, so every corruption came from a single glitch, while Quénéhervé et al.'s earlier study of CVA6 (DSD 2024) repeated each glitch over five consecutive cycles.

**One fault upstream can look like several downstream.** In the DSD 2024 study, 5,561 of 1,970,001 glitches left the protection registers corrupted, many with multi-bit, set or shift patterns. The authors then added [Hamming-code](/disk-management-swap-space-and-raid#ecc) modules to the decode stage of CVA6, as a filter that corrects single bit flips there and nothing else. The corrupted configurations fell to 1,783, a drop of 68%, at a cost of 5.6% more lookup tables and 1.9% more flip-flops on the FPGA. Even with a five-cycle burst, about two thirds of the corrupted configurations, including many multi-bit ones, came from errors that touched a single bit of a decoded instruction, the pattern of Yuce's load-address example. The Combination model on the E31 makes the same point at the fetch level.

**Multiplicity decides which defences work.** The toy below models the PIN check in three versions (`li` is the assembler's name for the `addi` that loads a constant) and enumerates every fault of four models: skip one or two instructions, and zero the result of one or two instructions, the effect CRAFT reported for its middle glitch widths. The duplicated version repeats the branch, a [classic countermeasure against skips](/fault-countermeasures-in-software#duplication); the recomputed version computes the difference twice and tests each copy.

```python id="skipsim-core"
def granted(prog, entered, skip=(), zero=()):
    r = {"zero": 0, "a0": entered, "a1": 4321, "a2": 7, "t0": 5, "t1": 5}   # stale values in a2, t0, t1
    for i, (op, *a) in enumerate(prog):
        if i in skip:
            continue                             # the instruction has no effect at all
        if op == "li":
            r[a[0]] = a[1]
        elif op == "sub":
            r[a[0]] = r[a[1]] - r[a[2]]
        elif op == "bne" and r[a[0]] != r[a[1]]:
            break                                # branch to the end: access denied
        if i in zero and op != "bne":
            r[a[0]] = 0                          # the result is written as zero
    return r["a2"] == 1
```

<details><summary>Full program</summary>

```python title="skipsim.py"
# A toy PIN check under four fault models: skip one or two instructions, zero one or two results.
from itertools import combinations

CHECK = [("li", "a2", 0), ("sub", "t0", "a0", "a1"), ("bne", "t0", "zero"), ("li", "a2", 1)]
VARIANTS = {
    "plain":      CHECK,
    "duplicated": CHECK[:3] + [CHECK[2]] + CHECK[3:],
    "recomputed": CHECK[:3] + [("sub", "t1", "a0", "a1"), ("bne", "t1", "zero")] + CHECK[3:],
}

def granted(prog, entered, skip=(), zero=()):
    r = {"zero": 0, "a0": entered, "a1": 4321, "a2": 7, "t0": 5, "t1": 5}   # stale values in a2, t0, t1
    for i, (op, *a) in enumerate(prog):
        if i in skip:
            continue                             # the instruction has no effect at all
        if op == "li":
            r[a[0]] = a[1]
        elif op == "sub":
            r[a[0]] = r[a[1]] - r[a[2]]
        elif op == "bne" and r[a[0]] != r[a[1]]:
            break                                # branch to the end: access denied
        if i in zero and op != "bne":
            r[a[0]] = 0                          # the result is written as zero
    return r["a2"] == 1

print("variant     right  wrong  skip 1  skip 2  zero 1  zero 2")
for name, p in VARIANTS.items():
    n, pairs = len(p), len(p) * (len(p) - 1) // 2
    ok = (granted(p, 4321), granted(p, 1234))
    s1 = sum(granted(p, 1234, skip={i}) for i in range(n))
    s2 = sum(granted(p, 1234, skip=set(c)) for c in combinations(range(n), 2))
    z1 = sum(granted(p, 1234, zero={i}) for i in range(n))
    z2 = sum(granted(p, 1234, zero=set(c)) for c in combinations(range(n), 2))
    cells = [f"{x}/{m}" for x, m in ((s1, n), (s2, pairs), (z1, n), (z2, pairs))]
    print(f"{name:11s} {ok[0]!s:>5s}  {ok[1]!s:>5s}" + "".join(f"{c:>8s}" for c in cells))
```

</details>

Each fraction counts the fault sites that let the wrong PIN 1234 in, over the sites the model allows; "right" and "wrong" show the fault-free decisions.

```text id="skipsim-out"
variant     right  wrong  skip 1  skip 2  zero 1  zero 2
plain        True  False     1/4     2/6     1/4     2/6
duplicated   True  False     0/5    1/10     1/5    3/10
recomputed   True  False     0/6    1/15     0/6    1/15
```

With a nonzero leftover in `t0`, duplicating the branch removes every single-skip bypass, as designed, but not the zeroing fault: both copies read the same `t0`, so one fault in the `sub` satisfies both. The model starts `t0` and `t1` with the leftover value 5. If `t0` already held 0, skipping the `sub` would act like zeroing its result, and the duplicated check would fall to one skip as well (1/5). The recomputed version survives every single fault of both models and falls to two faults of either kind. Each countermeasure is correct for its model and fails one step outside it.

**Counting the fault space.** The enumeration grows quickly with multiplicity. With $n$ single-fault sites, the number of unordered pairs is

$$
\binom{n}{2} = \frac{n(n-1)}{2}.
$$

For single bit flips in the instruction words of a 100-instruction routine there are $100 \times 32 = 3200$ single sites and $3200 \times 3199 / 2 = 5\,118\,400$ pairs, about 1600 times as many, before the timing of each fault is varied. This is the practical reason most evaluations assume a single fault, and why that assumption belongs in the threat model. Glitch generators can already repeat a glitch on consecutive cycles, as the DSD 2024 campaign did, so an attacker with more than one fault per run is realistic for high-value targets. How many injections a campaign over such a space needs is the subject of [fault campaign statistics](/fault-campaign-statistics#sample-size).

<Quiz id="q6" />

<Quiz id="q7" />

<Quiz id="q8" />

## Where the models break {#limits}

Every model in this chapter was inferred from one chip, one technique and one code layout. The same glitch produced different effect mixes on Ibex, VexRiscv and CVA6, and moving the same instructions by 2 bytes changed which encoding-level model dominated. Instruction-level models hide microarchitectural state such as forwarding, and Laurent et al. showed that countermeasures built on them can be bypassed through registers the model does not mention. A careful evaluation therefore states its model as a full tuple, justifies it from the lowest level available (RTL or the synthesised netlist before silicon, inferred models from campaigns after it), tests the countermeasure against the effects one level down, and says whether one fault or several were assumed.

[The next chapter](/differential-fault-analysis-on-aes) uses an algorithm-level model, one corrupted byte of the AES state before the last MixColumns, and shows how little such a fault needs to reveal the key.

**Problem.** In the PIN check, bit 30 of `sub t0, a0, a1` flips, which the decoder output shows turns it into `add t0, a0, a1`. The stored PIN is 4321. Which entered values does the plain check now accept, and does duplicating the branch help?

> [!SOLUTION] Show solution
>
> 1. The branch is taken, and access denied, whenever $t_0 \ne 0$. After the fault
>
>    $$
>    t_0 = a_0 + a_1 = a_0 + 4321.
>    $$
>
> 2. The grant runs only when $t_0 = 0$, that is when $a_0 = -4321$. With 32-bit registers that is the bit pattern of $2^{32} - 4321 = 4294962975$, which a PIN-entry routine that accepts only small numbers never produces. Every other entered value, including the correct PIN 4321, is refused, since $4321 + 4321 = 8642 \ne 0$.
> 3. The fault therefore turns the check into a denial of service: the right PIN no longer works, and no wrong PIN gets in. Duplicating the branch changes nothing, because both copies test the same wrong `t0`. In the recomputed version the faulted copy still refuses the right PIN, so the outcome is the same. A refusal is the safe way to fail, and countermeasures against faults aim to turn every fault into a refusal or an alarm.

## Sources {#sources}

- Yuce, Schaumont and Witteman, "Fault Attacks on Secure Embedded Software: Threats, Design, and Evaluation", Journal of Hardware and Systems Security, 2018.
- Alshaer, Al-Kaf, Egloff and Beroulle, "Modeling Clock Glitch Fault Injection Effects on a RISC-V Microcontroller", IEEE IOLTS 2024.
- Alshaer, Al-Kaf, Egloff and Beroulle, "Inferred Fault Models for RISC-V and Arm: A Comparative Study", IEEE DFT 2024.
- Quénéhervé, Pensec, Tanguy, Dafali and Lapôtre, "Exploring Fault Injection Attacks on CVA6 PMP Configuration Flow", Euromicro DSD 2024.
- Quénéhervé, Tanguy, Dafali and Lapôtre, "Investigating Fault-Induced Misconfiguration of RISC-V PMP and Its Consequences for Isolated Software Execution Environments", 2026 conference paper.
- Malik, Mihir and Aysu, "CRAFT: Characterizing and Root-Causing Fault Injection Threats at Pre-Silicon", HASP 2025.
- Laurent, Beroulle, Deleuze and Pebay-Peyroula, "Fault Injection on Hidden Registers in a RISC-V Rocket Processor and Software Countermeasures", DATE 2019.
- Laurent, Beroulle, Deleuze, Pebay-Peyroula and Papadimitriou, "Cross-layer analysis of software fault models and countermeasures against hardware fault attacks in a RISC-V processor", Microprocessors and Microsystems, 2019.
- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture.
