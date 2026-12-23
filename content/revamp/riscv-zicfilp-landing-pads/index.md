---
title: "RISC-V Landing Pads: the Zicfilp Extension"
slug: "riscv-zicfilp-landing-pads"
date: "2026-12-23"
updated: "2026-12-23"
description: "Zicfilp makes every indirect call and jump on RISC-V land on an lpad instruction, which can carry a label that must match the caller's. This chapter covers which jumps are checked, the encoding, the expected-landing-pad state, labels, the enable bits for each privilege mode, the software-check exception, traps, compiler output and hardware cost, and checks every rule on QEMU."
tags: [hardware-security, risc-v, control-flow-integrity, zicfilp, landing-pads, forward-edge, software-check-exception]
series: "Hardware Security"
series_order: 62
teaches: [hws-lpad-instruction, hws-elp-state, hws-landing-pad-labels, hws-lpe-enables, hws-software-check-exception]
mentions: [hws-label-based-cfi, jal-jalr-linking, mcause-scause-codes]
prerequisites: [control-flow-integrity-principles]
merged_from: []
---

A forward edge is a transfer through a code pointer: a call through a C function pointer, a call through a C++ virtual table, a jump through a table of `switch` targets. [Control-flow integrity](/control-flow-integrity-principles) limits each such edge to the targets the program meant, and [label-based CFI](/control-flow-integrity-principles#labels) does it by marking every valid target and checking the mark when the transfer arrives. Zicfilp is the standard RISC-V form of that check. The compiler places a landing-pad instruction, `lpad`, at the start of every function whose address is taken and at every other target of an indirect jump, and the hart refuses to continue an indirect call or jump at any other instruction.

Zicfilp was ratified in June 2024 together with Zicfiss, which protects the backward edge, the return, and is the subject of [the next chapter](/riscv-zicfiss-shadow-stacks). This chapter explains which jumps are checked, how `lpad` is encoded, the one bit of state the hart keeps, the labels, the switches that turn the check on in each privilege mode, the exception it raises, what happens when a trap arrives between a jump and its target, what the compiler emits and what the hardware costs. A bare-metal program on QEMU checks every rule.

**Prerequisites:** [Control-flow integrity principles](/control-flow-integrity-principles) for forward and backward edges and label-based CFI, [jal and jalr](/riscv-branches-jumps-and-calling-convention#jal-jalr) for how RISC-V calls and returns, and [the trap cause codes](/riscv-trap-causes#cause-codes).

## Which jumps need a landing pad {#which-jumps}

RISC-V has no dedicated call or return instruction. `jal` jumps to the pc plus an offset held in the instruction itself, and so do the conditional branches and the compressed `c.j` and `c.jal`. An attacker who can write data memory cannot change where these go, because the target is part of the code, which is mapped read-only. `jalr` is different. It jumps to the value of a register `rs1` plus a 12-bit offset, and so do its compressed forms `c.jr` and `c.jalr`. Whenever that register was loaded from writable memory, a memory-corruption bug can choose the destination.

The calling convention tells the uses of `jalr` apart by register. The specification takes `x1` (`ra`) and `x5` (`t0`) as the link registers and defines four kinds of transfer:

- a **call** writes a link register: `jal` or `jalr` with `rd` other than `x0`;
- an **indirect call** is a call made with `jalr` or `c.jalr`;
- a **return** is `jalr` with `rd` = `x0` and `rs1` = `x1` or `x5`;
- an **indirect jump** is `jalr` with `rd` = `x0` and any other `rs1`, or `c.jr` with such an `rs1`.

Zicfilp checks indirect calls and indirect jumps. Its rule is one expression over the instruction and its source register:

$$
\begin{aligned}
\text{pad expected} ={} & (\texttt{jalr} \lor \texttt{c.jr} \lor \texttt{c.jalr}) \\
& \land\ \texttt{rs1} \notin \{\texttt{x1}, \texttt{x5}, \texttt{x7}\}
\end{aligned}
$$

Three source registers are exempt, each for a reason.

- **`x1` and `x5`: returns and semantically direct calls.** A return goes back to an address that a call wrote into the link register. Zicfilp leaves returns to the [shadow stack of Zicfiss](/riscv-zicfiss-shadow-stacks#push-pop). The same exemption covers the far call `auipc ra, hi` followed by `jalr ra, lo(ra)`, which the assembler emits when the target is too far for `jal`. There the address is computed from the pc and is never loaded from memory, so the callee needs no pad.
- **`x7` (`t2`): software-guarded jumps.** A compiler may jump through `x7` when it controls the target itself. The specification names two cases: a far tail call written as `auipc x7, hi` followed by `jalr x0, lo(x7)`, and a `switch` compiled to a table of addresses in read-only memory with a bounds check on the index. The hardware trusts that promise, so a compiler must never jump through `x7` with a pointer it loaded from writable memory.

The exemption looks only at `rs1`. The instruction `jalr ra, 0(t0)` is therefore not checked although it is an indirect call. The specification allows a link register as `rs1` only when the address was computed from the pc or from the absolute address of a symbol, so a compiler that supports Zicfilp never calls through `t0` with a pointer loaded from memory. A call through `t1`, which is `x6`, is checked like any other register.

<Quiz id="q1" />

## The lpad instruction {#lpad}

A landing pad must cost nothing on a core that does not check it, so that one binary runs everywhere. Zicfilp achieves this by reusing an encoding that the base ISA already treats as a hint. `auipc rd, imm` adds `imm` shifted left by 12 bits to the pc and writes the sum to `rd`. With `rd` = `x0` the result is discarded and the instruction does nothing. Zicfilp names this instruction `lpad` and calls its 20-bit immediate the **landing-pad label** (LPL).

![A 32-bit word drawn as three fields: bits 31 to 12 hold the 20-bit label, here 0x00123; bits 11 to 7 hold rd, which is x0; bits 6 to 0 hold 0x17, the opcode of AUIPC. Below: lpad 0x123 is auipc x0, 0x123, the word is 0x00123017, its bytes in memory are 17 30 12 00, and the low half of every pad reads 0x?017.](figures/lpad-encoding.svg)

*Figure 1. The encoding of `lpad 0x123`, an `auipc` whose destination is `x0`.*

`auipc` has the U-type layout: the immediate in bits 31:12, `rd` in bits 11:7 and the opcode, 0x17, in bits 6:0. Encoding `lpad 0x123` takes three steps.

1. The label moves to bits 31:12: $\mathtt{0x123} \times 2^{12} = \mathtt{0x123000}$.
2. `rd` is `x0`, so bits 11:7 are zero.
3. The opcode fills bits 6:0: $\mathtt{0x123000} + \mathtt{0x17} = \mathtt{0x00123017}$.

Every landing pad therefore ends in the 12 bits `0x017`, whatever its label, and its low half, bits 15:0, reads `0x?017`, where `?` is the lowest hex digit of the label. A hart that does not implement Zicfilp, or has it switched off in the current mode, executes `lpad` as a no-op, so a program built with landing pads runs correctly on every RISC-V core, only without the check. An assembler that knows Zicfilp accepts `lpad 0x123`; one that does not accepts the same word written as `auipc x0, 0x123`.

<Quiz id="q2" />

## The expected-landing-pad state {#elp}

The hart remembers that a landing pad is due with one bit, the **expected landing pad** (ELP) state. It has two values, 0 or NO_LP_EXPECTED and 1 or LP_EXPECTED, and reset sets it to NO_LP_EXPECTED. ELP is not a register that software can read; it becomes visible only when a trap saves it, as a [later section](#traps) shows.

![Two states. NO_LP_EXPECTED, ELP = 0, is the reset value. An arrow to LP_EXPECTED, ELP = 1, is labelled jalr, c.jr or c.jalr with rs1 not x1, x5 or x7. An arrow back is labelled aligned lpad with label 0 or a label equal to x7 bits 31 to 12. A third arrow from LP_EXPECTED, labelled anything else, leads to a red box: software-check exception, cause 18, xtval 2, landing pad fault. A note says this applies only while landing pads are enabled in the current mode.](figures/elp-states.svg)

*Figure 2. The ELP state machine while landing pads are enabled.*

While Zicfilp is enabled in the current mode, the hart follows two rules.

1. An instruction for which the expression above is true sets ELP to LP_EXPECTED.
2. While ELP is LP_EXPECTED, the next instruction must be an `lpad` at a 4-byte-aligned address, and if its label is not zero, the label must equal bits 31:12 of `x7`. If all of this holds, the `lpad` sets ELP back to NO_LP_EXPECTED. Otherwise the hart raises a **software-check exception**, exception code 18, with the trap value register set to 2, "landing pad fault".

The check happens at the target, after the jump. The jump itself completes and writes its link register, and the exception is taken at the target instruction, so `mepc` (or `sepc`) holds the address where the call tried to land.

The rules fit in a few lines of Python, which serve as the model that the rest of the chapter checks against QEMU:

```python id="lp-rules"
def lpad_word(label):
    """lpad label = auipc x0, label: label in bits 31:12, rd = 0, opcode 0x17"""
    assert 0 <= label < 1 << 20
    return label << 12 | 0 << 7 | 0x17

def is_lpad(word):
    return word & 0xfff == 0x017          # opcode AUIPC and rd = x0

def lp_expected(kind, rs1):
    """does this jump set ELP = LP_EXPECTED? x1, x5 and x7 are exempt"""
    return kind in ('jalr', 'c.jr', 'c.jalr') and rs1 not in (1, 5, 7)

def landing_check(pc, word, x7):
    """the check at the target while ELP = LP_EXPECTED"""
    if not is_lpad(word) or pc % 4 != 0:
        return 'fault'                    # software check, code 2
    label = word >> 12
    if label != 0 and label != (x7 >> 12) & 0xfffff:
        return 'fault'
    return 'ok'                           # ELP back to NO_LP_EXPECTED
```

<details><summary>Full program</summary>

```python title="lpad_model.py"
# The Zicfilp rules as code: the lpad encoding, which indirect jumps
# expect a landing pad, the check at the target, and a scan of two
# instructions for a landing pad that nobody wrote.

def lpad_word(label):
    """lpad label = auipc x0, label: label in bits 31:12, rd = 0, opcode 0x17"""
    assert 0 <= label < 1 << 20
    return label << 12 | 0 << 7 | 0x17

def is_lpad(word):
    return word & 0xfff == 0x017          # opcode AUIPC and rd = x0

def lp_expected(kind, rs1):
    """does this jump set ELP = LP_EXPECTED? x1, x5 and x7 are exempt"""
    return kind in ('jalr', 'c.jr', 'c.jalr') and rs1 not in (1, 5, 7)

def landing_check(pc, word, x7):
    """the check at the target while ELP = LP_EXPECTED"""
    if not is_lpad(word) or pc % 4 != 0:
        return 'fault'                    # software check, code 2
    label = word >> 12
    if label != 0 and label != (x7 >> 12) & 0xfffff:
        return 'fault'
    return 'ok'                           # ELP back to NO_LP_EXPECTED


for label in (0x123, 0, 0xfffff):
    print(f'lpad {label:#x}'.ljust(14), f'= {lpad_word(label):#010x}')

JUMPS = [('jalr ra, 0(a5)', 'jalr', 15), ('jr a5', 'jalr', 15),
         ('c.jalr a5', 'c.jalr', 15), ('jalr ra, 0(t1)', 'jalr', 6),
         ('ret', 'jalr', 1), ('jalr ra, 0(t0)', 'jalr', 5),
         ('jr t2', 'jalr', 7), ('jal ra, f', 'jal', None)]
for text, kind, rs1 in JUMPS:
    print(text.ljust(16), 'sets ELP' if lp_expected(kind, rs1) else '-')

X7 = 0x123 << 12                          # lui t2, 0x123
ADDI = 0x00150513                         # addi a0, a0, 1
TARGETS = [(0x1038, lpad_word(0x123)), (0x103c, lpad_word(0)),
           (0x1040, lpad_word(0x456)), (0x1044, ADDI),
           (0x1042, lpad_word(0x123))]
print(f'x7 = {X7:#x}')
for pc, word in TARGETS:
    print(f'pc {pc:#x}  {word:#010x}  {landing_check(pc, word, X7)}')

# lui a0, 0x170 at address A, then a nop (addi x0, x0, 0) at A + 4
code = (0x00170537).to_bytes(4, 'little') + (0x00000013).to_bytes(4, 'little')
print('bytes', code.hex(' '))
for A in (0x2000, 0x2002):                # A aligned, then A after a 2-byte instruction
    for off in range(0, len(code) - 3, 2):
        word = int.from_bytes(code[off:off + 4], 'little')
        if is_lpad(word):
            print(f'A = {A:#x}: lpad {word >> 12:#x} at A+{off},',
                  'aligned' if (A + off) % 4 == 0 else 'not aligned')
```

</details>

The program prints three encodings and the verdict of the rule for eight jumps. Then it plays a call site that loads its label with `lui t2, 0x123`, so `x7` holds 0x123000 and its bits 31:12 hold 0x123, and checks five targets, each given by its address and the word stored there:

```text id="model-out"
lpad 0x123     = 0x00123017
lpad 0x0       = 0x00000017
lpad 0xfffff   = 0xfffff017
jalr ra, 0(a5)   sets ELP
jr a5            sets ELP
c.jalr a5        sets ELP
jalr ra, 0(t1)   sets ELP
ret              -
jalr ra, 0(t0)   -
jr t2            -
jal ra, f        -
x7 = 0x123000
pc 0x1038  0x00123017  ok
pc 0x103c  0x00000017  ok
pc 0x1040  0x00456017  fault
pc 0x1044  0x00150513  fault
pc 0x1042  0x00123017  fault
```

The first target is `lpad 0x123` at an aligned address, and its label matches. The second is `lpad 0`, which accepts any value of `x7`. The third is a pad with the wrong label, `lpad 0x456`. The fourth, 0x00150513, is `addi a0, a0, 1`, which is not a pad at all. The fifth holds the right pad, but at an address 2 more than a multiple of 4, which the alignment rule refuses.

<Quiz id="q3" />

## Labels {#labels}

A label narrows the set of pads a call site can reach. The call site loads the label it expects into bits 31:12 of `x7`, normally with `lui t2, label` right before the jump, and each pad states the label it accepts. A 20-bit label has $2^{20} = 1\,048\,576$ values. Label 0 is the wildcard, so $2^{20} - 1 = 1\,048\,575$ of them actually restrict a call.

Only bits 31:12 of `x7` take part in the comparison. On RV64, `lui t2, 0x80000` sign-extends and also sets bits 63:32, and a call site may leave anything in bits 11:0; neither changes the result.

The specification sketches three ways to choose labels.

1. **One label for the whole program.** Every pad carries the same label, normally 0, and call sites need not set `x7` at all. This is [coarse-grained CFI](/control-flow-integrity-principles#policies): any indirect call can reach any function whose address is taken. It still helps, because a hijacked call can no longer land in the middle of a function, where most useful gadgets are.
2. **A label per function type.** The label is derived from the function's prototype, for example a hash or MAC of its type signature, so a call through an `int (*)(int)` pointer reaches only functions of that type. This is the hardware form of type-based CFI.
3. **Labels from the control-flow graph.** A static analysis gives each set of call sites and targets its own label.

The third scheme needs one more trick, which the specification illustrates with two call sites. It is the label-merging problem of [label-based CFI](/control-flow-integrity-principles#labels), where `sub`, shared by C1 and C3, forced one label onto three functions. Site A may call functions X and Y; site B may call Y and Z. With one label, all three functions carry it, so A can also reach Z and B can also reach X: 6 site and function pairs pass the check where only 4 are intended. Y is the cause, because both sites need it. The fix gives Y two entry points, each an `lpad` with its own label followed by a direct jump to the body of Y. A now uses label 1 and reaches X and the first entry of Y, B uses label 2 and reaches Z and the second entry, and exactly the 4 intended pairs pass, as Figure 3 shows. The cost is one extra pad and one direct jump for every extra label of a shared function.

![Top panel, one label: sites A and B both load label 1; X, Y and Z all start with lpad 1; six lines connect the sites to the functions, and the two unintended ones, A to Z and B to X, are dashed and red. Bottom panel, two labels: A loads label 1 and B loads label 2; X has lpad 1, Z has lpad 2, and Y has two entry points, Y.1 with lpad 1 and Y.2 with lpad 2, each followed by a jump to Y; only A to X, A to Y.1, B to Y.2 and B to Z remain.](figures/labels.svg)

*Figure 3. Two call sites that share the function Y. One label lets each site reach a function it never calls; two labels and a second entry point for Y remove both extra pairs.*

Labels have a weak point. A pad with label 0 accepts every call site, so in a program that uses labels, a single unlabelled pad anywhere, for example in a library built without labels, is a target that every hijacked call can reach. The specification also allows a part of the label space to be reserved for pads that only indirect jumps, and never indirect calls, may reach.

<Quiz id="q4" />

## Alignment and pads nobody wrote {#alignment}

Why must a pad be 4-byte aligned? With the compressed extension, instructions may start at any even address, so a jump can land in the middle of a 32-bit instruction and read its upper half together with the lower half of the next instruction as one word. A pad's lower half is `0x?017`, so any instruction whose upper half happens to have that shape starts a pad that nobody wrote.

The last part of the model builds such a pad. The instruction `lui a0, 0x170` is the word 0x00170537, and stored lowest byte first it occupies the bytes `37 05 17 00`, so its upper half is 0x0017, the shape of a pad's lower half. When a `nop` (0x00000013) follows it at address A + 4, the four bytes from A + 2 read as the word 0x00130017, which is `lpad 0x130`:

```text id="model-fake"
bytes 37 05 17 00 13 00 00 00
A = 0x2000: lpad 0x130 at A+2, not aligned
A = 0x2002: lpad 0x130 at A+2, aligned
```

When A is 4-byte aligned, the fake pad at A + 2 is not, and the hart rejects it. When A starts 2 bytes past an aligned address, because a 16-bit instruction came before it, the fake pad is aligned, and a call with label 0x130 would be accepted in the middle of the `lui`. The alignment rule alone is therefore not enough. The specification asks the assembler or linker to detect these byte patterns and either move the first instruction to a 4-byte boundary, which makes the fake pad misaligned, or choose other registers so that the pattern does not occur.
<Quiz id="q5" />

## Turning landing pads on per mode {#enables}

The check is off until software turns it on, separately in each privilege mode. For S, VS and U the switch sits in a register of a more privileged mode, so code in those modes cannot turn off its own checking. M-mode has no mode above it and controls its own switch, MLPE in mseccfg.

| Mode | Enable bit | Bit number |
|---|---|---|
| M | `mseccfg.MLPE` | 10 |
| S or HS | `menvcfg.LPE` | 2 |
| VS | `henvcfg.LPE` | 2 |
| U or VU | `senvcfg.LPE` | 2 |

On a hart without S-mode, `menvcfg.LPE` enables landing pads in U-mode instead. When a mode's bit is 0, the hart never sets ELP in that mode, so it stays at NO_LP_EXPECTED, and `lpad` is a no-op. MLPE resets to 0. M-mode's switch has a different home because `menvcfg` configures the modes below M; `mseccfg`, the machine security configuration register that [Smepmp](/smepmp-machine-mode-lockdown#mseccfg) introduced, holds M-mode's own security switches.

![A ladder of modes from M down to U with the enable bit of each: M, mseccfg.MLPE, bit 10; S or HS, menvcfg.LPE, bit 2; VS, henvcfg.LPE, bit 2; U or VU, senvcfg.LPE, bit 2. A separate box: on a hart with only M and U, M uses mseccfg.MLPE and U uses menvcfg.LPE. A note: with the bit at 0, ELP stays 0 in that mode and lpad is a no-op.](figures/enables.svg)

*Figure 4. The bit that enables landing pads in each privilege mode.*

An operating system can enable landing pads for one process and not for another by setting or clearing `senvcfg.LPE` when it switches between them. The specification asks toolchains to record in each binary whether it was built with landing pads, and the dynamic loader to enable Zicfilp for a program only if the program and every library it loads were built that way. Otherwise the first indirect call into a library without pads would fault.

A microcontroller with only M-mode and U-mode can use landing pads in both modes, through MLPE and `menvcfg.LPE`. That matters for small cores, because [Zicfiss cannot be activated](/riscv-zicfiss-shadow-stacks#enables) in M-mode, nor in U-mode on a hart without S-mode, so on such cores landing pads are the only standard hardware CFI.

<Quiz id="q6" />

## The software-check exception {#software-check}

Zicfilp reports a failed check with an exception added for this purpose, the software-check exception, exception code 18 in `mcause` or `scause`. The privileged specification defines it as the exception raised when a check fails that an extension makes to protect the integrity of software, such as a control-flow check, so other extensions use it too. The trap value register, `mtval` or `stval`, tells the reasons apart:

- 0: no information;
- 2: landing pad fault, from Zicfilp;
- 3: shadow stack fault, from [Zicfiss](/riscv-zicfiss-shadow-stacks#push-pop).

Like any synchronous exception, code 18 goes to M-mode unless bit 18 of `medeleg` delegates it to S-mode. An operating system delegates it so that its kernel handles a landing-pad fault in a user program, normally by ending the process.

**Priority.** The landing-pad check concerns the instruction at the target, so it competes with the exceptions of fetching and decoding that instruction. The specification ranks it [below instruction access faults and above illegal-instruction exceptions](/riscv-trap-causes#priority). If the target cannot be fetched, because its page is not executable or not present, the fetch fault is reported first: the landing-pad check has not happened yet and has to survive the trap. If the target can be fetched but is an illegal instruction, the hart reports the landing-pad fault, since an illegal instruction is not a pad either.
<Quiz id="q7" />

## Every rule on QEMU {#qemu-run}

QEMU implements Zicfilp when its CPU property `zicfilp=true` is given. The program below runs on QEMU's virt machine without firmware. It also switches on Smepmp, because QEMU provides `mseccfg` only when an extension such as Smepmp is present; Smepmp's own bits stay 0, so memory protection behaves as plain PMP.

M-mode runs each test by entering the mode under test with `mret` at a call site. The call site loads label 0x123 into `t2` and calls the target through `a5`, or through `t2` or `t0` in the two exempt variants. If the call returns, the call site executes `ecall`, and M-mode prints ok. If a trap arrives instead, the M-mode handler prints `mcause`, `mtval` and the MPELP bit of `mstatus`, where the trap saved ELP. In the program, `lpad` is a macro that emits `auipc x0, label`.

```asm id="call-site"
call_site:                              # runs in the mode under test
        lui  t2, LABEL                  # expected label in x7[31:12]
        jalr ra, 0(a5)                  # indirect call: rs1 = a5
        ecall                           # back to M: the call returned
via_t2: mv   t2, a5
        jalr ra, 0(t2)                  # rs1 = x7: software-guarded
        ecall
via_t0: mv   t0, a5
        jalr ra, 0(t0)                  # rs1 = x5: a link register
        ecall
t_good: lpad LABEL                      # the targets
        ret
t_zero: lpad 0
        ret
t_other:
        lpad 0x456
        ret
t_none: addi a0, a0, 1                  # no landing pad
        ret
        .2byte 0x0001                   # c.nop: the next pad is at 4n + 2
t_odd:  lpad LABEL
        ret
```

<details><summary>Full program</summary>

```asm title="lpad.S"
# Zicfilp on QEMU's virt machine, run with no firmware. M mode makes
# indirect calls from a small call site in M, S and U mode to targets
# with and without landing pads, and its trap handler prints mcause,
# mtval and the MPELP bit that the trap saved. The last part takes an
# instruction access fault on the way to the target and returns with
# mret, to show that the expected-landing-pad state survives the trap.
        .equ UART, 0x10000000
        .equ MSECCFG, 0x747
        .equ MLPE, 1 << 10              # mseccfg.MLPE: pads in M mode
        .equ LPE, 1 << 2                # menvcfg.LPE and senvcfg.LPE
        .equ MPELP_BIT, 41              # mstatus.MPELP on RV64
        .equ LABEL, 0x123
        .equ PMP_RX, 0x1f1d             # entry 1 all RWX, entry 0 R X
        .equ PMP_R, 0x1f19              # entry 1 all RWX, entry 0 R

        .macro lpad label               # lpad = auipc with rd = x0
        auipc x0, \label
        .endm

        .macro row text, mode, site, target
        la   a0, \text
        call puts
        li   a0, \mode                  # 3 = M, 1 = S, 0 = U
        la   a1, \site
        la   a5, \target
        call try
        call result
        .endm

        .macro resume text, how, target # how: 1 keep MPELP, 2 clear it
        la   a0, \text
        call puts
        li   t0, PMP_R                  # the target page loses X
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        li   s6, \how
        li   s7, 0
        li   s8, 0
        li   a0, 1
        la   a1, call_site
        la   a5, \target
        call try
        la   a0, m_first
        call puts
        mv   a1, s7
        call putdec
        la   a0, m_pelp
        call puts
        mv   a1, s8
        call putdec
        call newline
        la   a0, m_after
        call puts
        call result
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start: la   t0, trap
        csrw mtvec, t0
        li   s6, 0                      # no resume test running
        la   t0, late                   # entry 0: the 4 KiB page "late"
        srli t0, t0, 2
        ori  t0, t0, 0x1ff
        csrw pmpaddr0, t0
        li   t0, -1                     # entry 1: all memory
        csrw pmpaddr1, t0
        li   t0, PMP_RX
        csrw pmpcfg0, t0
        sfence.vma zero, zero

        la   a0, h_m0
        call puts
        row  r_none, 3, call_site, t_none
        li   t0, MLPE                   # landing pads on in M mode
        csrs MSECCFG, t0
        la   a0, h_m1
        call puts
        row  r_good, 3, call_site, t_good
        row  r_zero, 3, call_site, t_zero
        row  r_other, 3, call_site, t_other
        row  r_none, 3, call_site, t_none
        row  r_odd, 3, call_site, t_odd
        row  r_t2, 3, via_t2, t_none
        row  r_t0, 3, via_t0, t_none
        li   t0, MLPE
        csrc MSECCFG, t0

        la   a0, h_s0
        call puts
        row  r_none, 1, call_site, t_none
        li   t0, LPE                    # landing pads on in S mode
        csrs menvcfg, t0
        la   a0, h_s1
        call puts
        row  r_none, 1, call_site, t_none
        la   a0, h_u0
        call puts
        row  r_none, 0, call_site, t_none
        li   t0, LPE                    # landing pads on in U mode
        csrs senvcfg, t0
        la   a0, h_u1
        call puts
        row  r_none, 0, call_site, t_none

        la   a0, h_late
        call puts
        resume r_lkeep, 1, late
        resume r_nkeep, 1, late_none
        resume r_nclear, 2, late_none
        j    pass

        .balign 4
call_site:                              # runs in the mode under test
        lui  t2, LABEL                  # expected label in x7[31:12]
        jalr ra, 0(a5)                  # indirect call: rs1 = a5
        ecall                           # back to M: the call returned
via_t2: mv   t2, a5
        jalr ra, 0(t2)                  # rs1 = x7: software-guarded
        ecall
via_t0: mv   t0, a5
        jalr ra, 0(t0)                  # rs1 = x5: a link register
        ecall

        .balign 4
t_good: lpad LABEL                      # the targets
        ret
t_zero: lpad 0
        ret
t_other:
        lpad 0x456
        ret
t_none: addi a0, a0, 1                  # no landing pad
        ret
        .balign 4
        .2byte 0x0001                   # c.nop: the next pad is at 4n + 2
t_odd:  lpad LABEL
        ret

try:                                    # a0 mode, a1 call site, a5 target
        mv   s1, ra
        li   t0, 3 << 11
        csrc mstatus, t0
        slli t0, a0, 11
        csrs mstatus, t0                # MPP = the mode under test
        li   t0, 1
        slli t0, t0, MPELP_BIT
        csrc mstatus, t0                # enter with no pad expected
        csrw mepc, a1
        mret

        .balign 4
trap:   csrr s3, mcause                 # M-mode trap handler
        csrr s4, mtval
        csrr s5, mstatus
        srli s5, s5, MPELP_BIT
        andi s5, s5, 1                  # the saved ELP
        beqz s6, 1f
        li   t0, 1                      # resume test: fetch fault first
        bne  s3, t0, 1f
        mv   s7, s3
        mv   s8, s5
        li   t0, PMP_RX                 # make the page executable
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        li   t0, 2
        bne  s6, t0, 2f
        li   t0, 1                      # a handler that drops MPELP
        slli t0, t0, MPELP_BIT
        csrc mstatus, t0
2:      li   s6, 0
        mret                            # back to the faulting target
1:      mv   ra, s1
        ret

result:                                 # print ok, or the trap details
        mv   s9, ra
        li   t0, 8                      # ecall from U, S or M: returned
        beq  s3, t0, 1f
        li   t0, 9
        beq  s3, t0, 1f
        li   t0, 11
        beq  s3, t0, 1f
        la   a0, m_cause
        call puts
        mv   a1, s3
        call putdec
        la   a0, m_tval
        call puts
        mv   a1, s4
        call putdec
        la   a0, m_pelp
        call puts
        mv   a1, s5
        call putdec
        j    2f
1:      la   a0, m_ok
        call puts
2:      call newline
        mv   ra, s9
        ret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec:                                 # print a1 (below 100) in decimal
        li   t0, UART
        li   t3, 10
        blt  a1, t3, 1f
        divu t4, a1, t3
        addi t4, t4, '0'
        sb   t4, 0(t0)
        remu a1, a1, t3
1:      addi a1, a1, '0'
        sb   a1, 0(t0)
        ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .balign 4096
late:   lpad LABEL                      # a page that is not executable
        ret                             # when the call reaches it
late_none:
        addi a0, a0, 1
        ret
        .balign 4096

        .include "exit.S"

        .section .rodata
h_m0:    .asciz "M mode, mseccfg.MLPE = 0\n"
h_m1:    .asciz "M mode, mseccfg.MLPE = 1\n"
h_s0:    .asciz "S mode, menvcfg.LPE = 0\n"
h_s1:    .asciz "S mode, menvcfg.LPE = 1\n"
h_u0:    .asciz "U mode, senvcfg.LPE = 0\n"
h_u1:    .asciz "U mode, senvcfg.LPE = 1\n"
h_late:  .asciz "S mode, LPE = 1, target page not executable\n"
r_good:  .asciz "  call -> lpad 0x123      "
r_zero:  .asciz "  call -> lpad 0          "
r_other: .asciz "  call -> lpad 0x456      "
r_none:  .asciz "  call -> addi            "
r_odd:   .asciz "  call -> lpad at 4n+2    "
r_t2:    .asciz "  jump via t2 -> addi     "
r_t0:    .asciz "  call via t0 -> addi     "
r_lkeep: .asciz "  -> lpad 0x123, keep MPELP  "
r_nkeep: .asciz "  -> addi, keep MPELP        "
r_nclear: .asciz "  -> addi, clear MPELP       "
m_first: .asciz "mcause "
m_after: .asciz "     after mret              "
m_cause: .asciz "mcause "
m_tval:  .asciz " mtval "
m_pelp:  .asciz " MPELP "
m_ok:    .asciz "ok"
```

</details>

The first part of the output:

```text id="out-modes"
M mode, mseccfg.MLPE = 0
  call -> addi            ok
M mode, mseccfg.MLPE = 1
  call -> lpad 0x123      ok
  call -> lpad 0          ok
  call -> lpad 0x456      mcause 18 mtval 2 MPELP 1
  call -> addi            mcause 18 mtval 2 MPELP 1
  call -> lpad at 4n+2    mcause 18 mtval 2 MPELP 1
  jump via t2 -> addi     ok
  call via t0 -> addi     ok
S mode, menvcfg.LPE = 0
  call -> addi            ok
S mode, menvcfg.LPE = 1
  call -> addi            mcause 18 mtval 2 MPELP 1
U mode, senvcfg.LPE = 0
  call -> addi            ok
U mode, senvcfg.LPE = 1
  call -> addi            mcause 18 mtval 2 MPELP 1
```

Every row agrees with the model. With MLPE clear, a call into the middle of nowhere succeeds, which is how every RISC-V program behaved before Zicfilp. With MLPE set, the matching pad and the wildcard pass, and the wrong label, the missing pad and the misaligned pad each raise exception 18 with `mtval` 2. The jump through `t2` and the call through `t0` land on the same `addi` without a check. Each fault also reports MPELP = 1: the trap found ELP at LP_EXPECTED and saved it.

The S-mode and U-mode rows show that each mode has its own switch. The U-mode row with `senvcfg.LPE` = 0 ran while `menvcfg.LPE` was still 1 from the S-mode test, and the call succeeded: on a hart with S-mode, `menvcfg.LPE` has no effect on U-mode.

## Traps between the jump and the pad {#traps}

An interrupt can arrive after an indirect `jalr` has completed but before the instruction at its target has run, and so can an exception that outranks the landing-pad check, such as a page fault on the target. ELP is LP_EXPECTED at that moment. If the trap kept it, the handler's first instruction would have to be a pad. If the trap dropped it, the handler's return would resume at the target with no check, and an attacker who could time an interrupt, or arrange for the target page to be paged out, would skip the check. Zicfilp does neither: the trap saves ELP and clears it, and the return restores it.

- On a trap into mode x, the hart copies ELP into a bit called xPELP and sets ELP to NO_LP_EXPECTED.
- On `mret` or `sret` to mode y, ELP becomes xPELP if landing pads are enabled in mode y, and NO_LP_EXPECTED otherwise. xPELP is then cleared.

MPELP is bit 41 of `mstatus` on RV64 and bit 9 of `mstatush` on RV32; SPELP is bit 23 of `mstatus`, also visible in `sstatus`. Entry into Debug Mode saves ELP in the `pelp` bit of `dcsr`, and a resumable non-maskable interrupt saves it in the MNPELP bit of `mnstatus`.

The handler has duties too. If landing pads are enabled in its own mode, it must save xPELP and `x7` before it makes an indirect call or jump of its own, and restore both before `mret` or `sret`. If it can take nested interrupts, it should save them before it enables interrupts again; otherwise a nested trap overwrites xPELP, as [the CFI principles chapter](/control-flow-integrity-principles#traps) shows step by step.

![Five steps. 1, S-mode: jalr ra, 0(a5), ELP becomes 1. 2, fetching the target faults and the hart traps to M: mcause = 1, MPELP = ELP = 1, then ELP = 0. 3, the M-mode handler makes the page executable and keeps MPELP. 4, mret to S-mode, where menvcfg.LPE = 1: ELP = MPELP = 1, then MPELP = 0. 5, the target is checked after all: lpad 0x123 passes and addi raises cause 18. Note: a handler that clears MPELP lets the addi run unchecked.](figures/trap-path.svg)

*Figure 5. A pending landing-pad check survives a fetch fault on the target.*

The last part of the QEMU program makes such a trap happen on purpose. A PMP entry gives S-mode no execute permission for the page that holds two more targets, so the call faults while fetching the target with an instruction access fault, cause 1. The M-mode handler grants execute permission and returns to the target with `mret`. In the third test it first clears MPELP, as a careless handler might. In the handler, `s6` says which of these tests is running (0 for none, 1 to keep MPELP, 2 to clear it), `s7` and `s8` keep the first trap's `mcause` and MPELP for printing, and the label `1`, which is not shown, is the ordinary path that hands the trap details back to the test driver.

```asm id="resume"
trap:   csrr s3, mcause                 # M-mode trap handler
        csrr s4, mtval
        csrr s5, mstatus
        srli s5, s5, MPELP_BIT
        andi s5, s5, 1                  # the saved ELP
        beqz s6, 1f
        li   t0, 1                      # resume test: fetch fault first
        bne  s3, t0, 1f
        mv   s7, s3
        mv   s8, s5
        li   t0, PMP_RX                 # make the page executable
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        li   t0, 2
        bne  s6, t0, 2f
        li   t0, 1                      # a handler that drops MPELP
        slli t0, t0, MPELP_BIT
        csrc mstatus, t0
2:      li   s6, 0
        mret                            # back to the faulting target
```

```text id="out-late"
S mode, LPE = 1, target page not executable
  -> lpad 0x123, keep MPELP  mcause 1 MPELP 1
     after mret              ok
  -> addi, keep MPELP        mcause 1 MPELP 1
     after mret              mcause 18 mtval 2 MPELP 1
  -> addi, clear MPELP       mcause 1 MPELP 1
     after mret              ok
```

The first trap is cause 1 in all three tests, with MPELP = 1, even when the target is a correct pad: the check had not been made yet. After `mret` with MPELP kept, the pad passes and the `addi` raises exception 18, exactly as if no trap had happened. After `mret` with MPELP cleared, the `addi` runs unchecked. A handler that loses xPELP reopens the hole that landing pads exist to close.

<Quiz id="q8" />

## What the compiler emits {#compiler}

GCC emits landing pads when it is given a `-march` string that contains `zicfilp` and the option `-fcf-protection=branch` (or `full`, which also adds shadow stacks). Here is a small program with one indirect call:

```c title="apply.c"
#include <stdio.h>

int inc(int x) { return x + 1; }
int twice(int x) { return 2 * x; }

int apply(int (*f)(int), int x)
{
    return f(x);                /* an indirect call */
}

int main(void)
{
    printf("%d %d\n", apply(inc, 4), apply(twice, 4));
    return 0;
}
```

> [!REALRUN] On a real machine
> GCC 15, the Linux cross compiler for RV64, whose version is the first line below, with the options `-O2`, `-march=rv64gc_zicfilp` and `-fcf-protection=branch`, compiles `inc` and `apply` to the instructions below; the last line comes from `readelf -n` on the object file.
>
> ```text id="gcc-out"
> gcc 15
> inc:
> 	lpad	0
> 	addiw	a0,a0,1
> 	ret
> apply:
> 	lpad	0
> 	mv	a5,a0
> 	mv	a0,a1
> 	lui	t2,0
> 	jr	a5
>       Properties: RISC-V AND feature: CFI_LP_UNLABELED
> ```
>
> Both functions start with `lpad 0`: they are not `static`, so code in another file may take their address. `apply` became a tail call, `jr a5`, which is an indirect jump with `rs1` = `a5`, so it sets ELP and `inc` or `twice` must start with a pad. Before the jump the compiler sets the expected label to 0 with `lui t2,0`, which no unlabelled pad checks. The object file records that it was built with unlabelled landing pads, the property a loader reads before it enables Zicfilp.

## What it costs in hardware {#cost}

Landing pads need little hardware: one bit of state, a comparator for 20 bits, and a check on the next instruction after an indirect jump. In 2026, Manoni, Parisi, Tedeschi, Rossi, Acquaviva and Bartolini published the first implementation of both CFI extensions in an application-class core, CVA6-CFI (IEEE ISCAS). CVA6 is an open 64-bit RISC-V core whose commit stage retires up to two instructions per cycle.

Their landing-pad unit sits between the scoreboard and the commit stage and watches only instructions that commit, so it never acts on a speculative path. There is one unit per commit port, chained, because an indirect jump and its pad can commit in the same cycle and the second unit must know what the first one saw. A shadow-stack unit in the execute stage handles Zicfiss ([the next chapter](/riscv-zicfiss-shadow-stacks#cost) describes it).

The reported numbers cover both extensions together. Synthesised for a 22 nm process (GF22FDX) at 800 MHz, the core pipeline without its caches grew from 96,382 to 97,358 µm², which is 1.0%, and the frequency did not change. The commit stage, which holds the two landing-pad units, roughly doubled from 182 to 372 µm², but it is a tiny part of the core. On the MiBench automotive programs, built with a CFI-aware version of GCC, the code grew by 22 to 23 kB, or 7.6% to 9.2%, and the run time grew by at most 15.6%. The authors attribute the slowdown mainly to the memory accesses of the shadow-stack instructions; an `lpad` is resolved in one cycle without a memory access. CFI instructions were less than 0.5% of the instructions executed. The cycle counts come from a model of the core that the authors calibrated against RTL simulation; no chip was measured.

> [!DEEPER] Going deeper
> The specification points out a side benefit for speculation. Because the hart knows that the target of an indirect jump must be an `lpad`, an implementation can refuse to speculate past a mispredicted indirect jump onto anything that is not a pad. This shrinks the set of gadgets that branch target injection (Spectre variant 2) can steer speculation into, without removing the attack; [the chapter on branch target injection](/spectre-branch-target-injection-and-bhi) covers it. CVA6-CFI checks at commit, after speculation has already happened, so it does not provide this benefit; a core that wants it has to apply the rule where it predicts and fetches.

## What landing pads stop and what they do not {#limits}

Landing pads stop an attacker who corrupts a function pointer, a virtual-table entry or a jump-table index from sending control into the middle of a function, which is where useful gadgets for [jump-oriented programming](/code-reuse-attacks-and-their-defences) are. With labels per type, they also stop calls to functions of the wrong type. Several attacks remain.

- **A valid target of the right label.** A pointer overwritten with the address of another function that carries the same label, or label 0, passes. With one label for the whole program, that is every address-taken function. [Control-flow bending](/control-flow-integrity-principles#limits) shows how far an attacker gets with legal targets alone.
- **Returns.** A return is exempt, so a corrupted return address is [Zicfiss's](/riscv-zicfiss-shadow-stacks#two-copies) business, and a program needs both extensions for full CFI.
- **Exempt jumps.** Jumps through `x7` and calls through `t0` are trusted to the compiler. A hand-written assembly routine or a JIT compiler that breaks the rules leaves an unchecked edge.
- **Code without pads.** The protection is only as wide as the code built with it. The loader turns it off for the whole program when one library lacks pads.
- **Data-only attacks and writable code.** Landing pads say nothing about data, and an attacker who can write executable memory can write a pad of its own. Zicfilp relies on code pages that cannot be written, as [every CFI scheme](/control-flow-integrity-principles#labels) does.

Arm's branch target identification (BTI) and the indirect branch tracking (IBT) of Intel's CET follow the same plan: a marker instruction at each valid target that older cores treat as a no-op, checked after each indirect branch. Neither carries a 20-bit label; Intel's `notrack` prefix plays the role of RISC-V's `x7` exemption for jump tables. [The chapter on CET, BTI and pointer authentication](/cet-bti-and-pointer-authentication#cet-ibt) compares them in detail.

**Exercise.** A program is built with one label per function type. Every function of type `int (int)` starts with `lpad 0x2a`, every function of type `int (const char *)` with `lpad 0x51`, and one library was built without labels and starts its functions with `lpad 0`. A call site for an `int (*)(int)` pointer executes `lui t2, 0x2a` and then `jalr ra, 0(a5)`. An attacker overwrites the pointer in `a5`. Which of these targets does the hart accept: (a) `dec`, an `int (int)` function; (b) `parse`, an `int (const char *)` function; (c) the second instruction of `dec`; (d) a function in the unlabelled library; (e) the same call made with the pointer in `t0`?

> [!SOLUTION] Show solution
>
> 1. The call uses `a5` as `rs1`, so ELP becomes LP_EXPECTED, and bits 31:12 of `x7` hold 0x2a, the label of the call site.
> 2. (a) `dec` starts with `lpad 0x2a`, aligned, label equal: accepted. Type-based labels cannot tell two functions of the same type apart.
> 3. (b) `parse` starts with `lpad 0x51`, which is not zero and differs from 0x2a: software-check exception, code 18, `mtval` 2.
> 4. (c) The second instruction of `dec` is not a pad: exception 18.
> 5. (d) `lpad 0` skips the label comparison: accepted. One unlabelled library gives every call site in the program a way in.
> 6. (e) With `rs1` = `t0` the jump is exempt, ELP stays NO_LP_EXPECTED, and any target is accepted. This is why the compiler never calls through `t0` with a loaded pointer.
>
> Three of the five attacks succeed: two through targets that the label check accepts by design, and one through a jump that is never checked.

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, chapter "Control-flow Integrity (CFI)", section on Zicfilp.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, chapter "Control-flow Integrity (CFI)", and the sections on `mstatus`, `menvcfg`, `senvcfg`, `mseccfg` and the exception codes.
- S. Manoni, E. Parisi, R. Tedeschi, D. Rossi, A. Acquaviva and A. Bartolini, "CVA6-CFI: A First Glance at RISC-V Control-Flow Integrity Extensions", IEEE ISCAS 2026.
