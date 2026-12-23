---
title: "Hardware CFI Monitors: Trace-Based Checking, Encrypted Code and CFI for Small Cores"
slug: "hardware-cfi-monitors"
date: "2026-12-23"
updated: "2026-12-23"
description: "Control-flow integrity can be enforced by hardware that sits beside a core instead of inside its instruction set. This chapter builds a trace verifier on a toy PIN check, runs HAFIX's return labels against a shadow stack, follows a monitor fed by program reports, and shows how encrypted code (SOFIA, SCRAMBLE-CFI) turns a bad edge into garbage instructions, with each design's attacker, guarantee and cost."
tags: [hardware-security, cfi, control-flow-integrity, trace-encoder, risc-v, fault-attacks, hafix, sofia, scramble-cfi, opentitan, microcontrollers]
series: "Hardware Security"
series_order: 66
teaches: [hws-trace-based-cfi, hws-encrypted-code-cfi, hws-cfi-monitor-architectures]
mentions: [hws-cfg-and-cfi, hws-label-based-cfi]
prerequisites: [memory-tagging-mte-and-adi]
merged_from: []
---

The previous chapters put control-flow integrity into the instruction set: [landing pads](/riscv-zicfilp-landing-pads) and [shadow stacks](/riscv-zicfiss-shadow-stacks) on RISC-V, and [CET, BTI and pointer authentication](/cet-bti-and-pointer-authentication) on x86 and Arm. Each needs a core designed for it and a program compiled for it. Many small cores have neither, and a glitch that makes a core skip one instruction is outside what those features were built for.

This chapter looks at monitors built around a core: a verifier on the trace port, label hardware for returns (HAFIX), a monitor that the program reports to, and code encrypted so that it decrypts correctly only along legal edges. For each one we ask where it sits, which attacker it was built for, whether it stops a bad edge or only reports it, and what it costs.

**Prerequisites:** [control-flow integrity](/control-flow-integrity-principles) for control-flow graphs, forward and backward edges, labels and shadow stacks. Glitches get their own [chapter on fault models](/fault-models) later in the series.

## Three places to put a monitor {#placements}

A CFI monitor compares the edge the program took with the edges its control-flow graph (CFG) allows, as in [the principles chapter](/control-flow-integrity-principles#cfg). The graph comes from a compiler or a binary analysis. The edge has to come from the processor, and where the monitor gets it decides most of the design (Figure 1).

**Inside the pipeline.** The check is part of executing an instruction, as in [Zicfilp's landing-pad check](/riscv-zicfilp-landing-pads#elp) or [Zicfiss's `sspopchk`](/riscv-zicfiss-shadow-stacks#push-pop), which compares the return address with the shadow stack just before `ret`. The monitor sees every edge as it is taken and can raise an exception before the first instruction at a bad target changes anything. The price is a change to the core, and usually to the instruction set and the compiler.

**Beside the trace port.** Most processors can stream a compressed record of the instructions they retire, for debuggers. A monitor on that stream needs no change to the core or the program, but it sees an edge only after the instructions have retired and a packet has been sent.

**On the bus, as a co-processor.** Instrumentation inserted by a compiler or a binary rewriter writes the source of a branch, the expected return site or the destination into the monitor's registers, and the monitor checks them against its copy of the graph. The core may stay unchanged, but the program grows, and the monitor sees only what it is told.

![A core drawn as four pipeline stages, fetch, decode, execute and retire. An in-pipeline check sits under decode and execute and is marked as preventing. A trace encoder after the retire stage feeds a trace verifier marked as detecting late. Below the core runs the memory bus, where a monitor receives report writes from the program and is marked as detecting and halting.](figures/monitor-placement.svg)

*Figure 1. Three places for a CFI monitor: inside the pipeline, beside the trace port, and on the bus, fed by reports from the program.*

### Detection and prevention {#detection-vs-prevention}

A monitor **prevents** a bad edge if no instruction at the bad target can change state the outside world observes, such as a store to memory or to a peripheral, before the check fails. It **detects** a bad edge if the check fails some time after the edge, possibly after such a change. The difference is a window. If a glitch sends a PIN check down the granting path and the monitor flags it three instructions later, what matters is whether one of those instructions was the store that opens the device. A detecting monitor needs a response that comes fast enough, such as the [OpenTitan alert handler](/case-study-opentitan#alert-handler), which can escalate to wiping secrets and resetting the chip.

### Two attackers {#two-attackers}

The CFI of the [earlier chapters](/control-flow-integrity-principles#transfers) assumes a **software attacker**: a memory-corruption bug lets the attacker write data memory, including saved return addresses and function pointers, while code stays read-only and registers stay out of reach. A direct jump or a conditional branch is then safe, because its target is an offset inside the instruction, so CFI checks only indirect jumps and returns.

A **fault attacker** has the chip in hand and injects clock or voltage glitches, electromagnetic pulses or laser pulses. A fault can skip an instruction, flip bits of an instruction word, change a register or disturb the program counter, so every edge becomes a target. Nasahl and Mangard name three levels of control-flow manipulation (CFM), used in this chapter:

- **CFM1**: control reaches a function that cannot be reached from the current context, leaving the call graph;
- **CFM2**: a conditional branch goes the other way;
- **CFM3**: control jumps to any basic block inside the same function.

A monitor built for one attacker can be useless against the other, so the attacker comes first when reading a CFI design.

<Quiz id="q1" />

## What the trace encoder already reports {#trace-encoder}

RISC-V standardises an instruction trace in the Efficient Trace for RISC-V (E-Trace) specification, ratified as version 2.0 in 2022. The stream is small because the decoder at the other end has the program image. An ordinary instruction or a direct jump needs nothing, since the next address follows from the code. A conditional branch needs one bit, taken or not taken. Only an **uninferable discontinuity** needs an address: a jump whose target is not written in the code, which on RISC-V means a `jalr` (returns, indirect calls and indirect jumps), plus traps and interrupts.

The encoder collects branch outcomes in a **branch map**, one bit per branch (0 for taken, 1 for not taken) and at most 31 branches, and sends a packet when it must:

- format 3 synchronises: a full address, sent when tracing starts, after traps and periodically;
- format 2 carries an address and no branch information;
- format 1 carries a branch count and the branch map, with an address when one is needed (a full map of 31 branches goes without one);
- format 0 is for optional extensions, such as a count of correctly predicted branches.

A loop that runs a thousand times produces branch-map bits and almost no addresses. The encoder thus already compresses the path into what a CFI monitor must compare against a graph, and it sits on the chip next to the core.

<Quiz id="q2" />

## A trace verifier on a six-edge graph {#trace-verifier}

In 2022, Zgheib, Potin, Rigaud and Dutertre turned the trace encoder into a CFI monitor (Euromicro DSD 2022). Their **trace verifier** receives the encoder's packets, walks a stored description of the program and raises an error flag when the two disagree. The core, the compiler and the program stay unchanged. Their attacker is a fault attacker who skips instructions in a PIN check.

The description comes from static analysis of the binary: one 96-bit record per **discontinuity instruction** (a branch, jump, call, return or trap). A record holds the instruction's 32-bit address, its 32-bit encoding and two 16-bit indexes of records to visit next, `i0` and `i1` (FFFF means none): taken and not taken for a branch, one index and FFFF for an unconditional jump. Returns get their target from a small LIFO in the verifier that acts as a shadow stack, pushed at calls and popped at returns. In the model, a call's second index says where to resume after the return.

Take a toy PIN check. `main` puts the result's address in `s0`, calls `verify`, stores the answer and ends with `ecall`. `verify` loads the entered PIN through the pointer in `a0` (0x8000 in the model) and the stored PIN through `a1`, four bytes each, and branches to the deny path if they differ. Figure 2 draws its CFG: six basic blocks joined by six edges (the call, the two edges of the branch, the jump, the fall-through into `ret`, and the return). Five of its 11 instructions are discontinuities, so the metadata has five records.

![The CFG of the toy PIN check. Block 0x100 (li s0, jal verify) has a call edge to block 0x200 (lw, lw, bne). From 0x200 a not-taken edge goes to block 0x20c (li a0, 1; j) and a taken edge to block 0x214 (li a0, 0). Block 0x20c jumps to block 0x218 (ret) and block 0x214 falls through into it. The ret block has a return edge to block 0x108 (sw, ecall).](figures/toy-cfg.svg)

*Figure 2. The toy PIN check: six basic blocks and six edges. The discontinuity instructions are the jal, the bne, the j, the ret and the ecall.*

The verifier for the standard encoder starts at the synchronisation address. For each later packet it walks the records: at a branch it takes the next bit of the map, at a call it pushes onto the LIFO, at a jump it follows the index, and at the `ret` or `ecall` that sent the packet it compares the reported address with the predicted one. In the code, `next_disc(addr)` gives the index of the first discontinuity reached by falling through from `addr`.

```python id="trace-verify"
def verify_standard(recs, pkts):
    idx, lifo = next_disc(pkts[0]['addr']), []
    for p in pkts[1:]:
        bits = list(p['map'])
        while True:
            r = recs[idx]
            if r['kind'] == 'branch':
                if not bits:
                    return p, 'expected a branch at 0x%x, packet reports 0x%x' % (r['addr'], p['addr'])
                idx = r['i0'] if bits.pop(0) == 0 else r['i1']
            elif r['kind'] == 'call':
                lifo.append((r['addr'] + 4, r['i1']))
                idx = r['i0']
            elif r['kind'] == 'jump':
                idx = r['i0']
            else:
                want = lifo.pop()[0] if r['kind'] == 'ret' else r['addr']
                if bits or want != p['addr']:
                    return p, 'expected 0x%x, packet reports 0x%x' % (want, p['addr'])
                if r['kind'] == 'ret':
                    idx = next_disc(want)
                break
    return None, 'ok'
```

The full model first prints the metadata and the packets of a fault-free run with the wrong PIN. Each record line shows its index, address, instruction word, the instruction, and then `i0` and `i1`. The `ecall` is a trap, so the encoder reports it with a format 3 packet. A real one carries the trap cause and an address; in the model it carries the address of the `ecall` itself, so the verifier can check where the run ended.

```text id="out-records"
records (96 bits each):
  0  0x104  0fc000ef  jal ra, verify        2    1
  1  0x10c  00000073  ecall              FFFF FFFF
  2  0x208  00731663  bne t1, t2, 0x214     4    3
  3  0x210  0080006f  j 0x218               4 FFFF
  4  0x218  00008067  ret                FFFF FFFF
instructions 11 (44 bytes), metadata 60 bytes, CFG: 6 blocks, 6 edges
packets of the fault-free run with the wrong PIN (standard encoder):
  format 3, address 0x100
  format 1, branches 1, map 0, address 0x108
  format 3, address 0x10c
```

The branch is taken, so the packet at `ret` carries one branch, map bit 0 and the return address, 0x108, in a single packet. Then the model runs the program on a small core model, without faults and under four faults, and checks each run twice: with the standard encoder, and with the extended encoder of the next section.

```text id="out-faults"
correct PIN: stores a0 = 1, granted
  standard 3 packets, no violation
  every    6 packets, no violation
wrong PIN: stores a0 = 0, denied
  standard 3 packets, no violation
  every    5 packets, no violation
wrong PIN, skip bne: stores a0 = 1, granted
  standard VIOLATION: expected a branch at 0x208, packet reports 0x108; 3 instructions after the fault
  every    VIOLATION: expected a packet from 0x208, got one from 0x210; 2 instructions after the fault
wrong PIN, bne -> beq: stores a0 = 1, granted
  standard 3 packets, no violation
  every    VIOLATION: instruction word at 0x208 is 00730663, metadata says 00731663; 0 instructions after the fault
wrong PIN, ra -> 0x118: returns to 0x118
  standard VIOLATION: expected 0x108, packet reports 0x118; 0 instructions after the fault
  every    VIOLATION: edge 0x218 -> 0x118 is not in the CFG; 0 instructions after the fault
wrong PIN, skip call: stores a0 = 0x8000, granted
  standard VIOLATION: expected a branch at 0x208, packet reports 0x10c; 2 instructions after the fault
  every    VIOLATION: expected a packet from 0x104, got one from 0x10c; 2 instructions after the fault
```

**Skipping the branch.** With the wrong PIN, a glitch that skips `bne` sends execution into the grant path, and the packet at `ret` reports no branches. The walk reaches the `bne` record, finds no bit to consume and stops at 0x208, while the packet says 0x108: violation. The paper shows the same case on the VerifyPin benchmark, where a fault-free run reports 18 branches and the faulted run 17. The flag comes at `ret`, three instructions after the skip, when `li a0, 1` has already run.

**Corrupting the return address.** A fault that flips bit 4 of `ra` sends the return to 0x118 where the LIFO says 0x108, and since the packet carries the target, the verifier flags the return itself.

**Skipping the call.** Then `a0` still holds the pointer 0x8000 it held on entry, and the store writes it as a grant. No discontinuity happens until the `ecall`, so the verifier notices only there, after the store. A trace verifier can check only what the encoder reports.

**Flipping the branch condition.** Changing bits 14 to 12 of the `bne` from 001 to 000 turns it into `beq`, which falls through into the grant path with the wrong PIN. "Not taken" is a legal edge of the CFG, so the walk ends at the right address and the standard verifier sees nothing. The path is legal; the instruction that chose it was corrupted.

<Quiz id="q3" />

## Packets after every discontinuity {#every-discontinuity}

To close that gap the authors extend the encoder, compatibly with the standard, to send a packet after every discontinuity instruction, carrying the executed instruction word. Their **TV for CFI** checks at each packet that it comes from the record the walk expects, that the instruction word equals the stored one, and that the next address is one of the record's successors. In the model this catches the flipped branch at the branch itself, from its word, and the skipped branch two instructions later, when a packet from the `j` arrives where one from the `bne` was due (Figure 3). The skipped call is still seen only at the `ecall`, because no discontinuity happens before it.

![A timeline of the run in which bne is skipped. Rows list the retired instructions from 0x100 to 0x10c, with the skipped bne at 0x208 marked in red. In the standard column, packets appear at 0x100 (sync), at ret (0x218, flag raised, 3 instructions after the fault) and at ecall. In the every-discontinuity column, packets appear at 0x100, at the jal, and at the j at 0x210, where the flag is raised 2 instructions after the fault. The li a0, 1 at 0x20c lies inside both windows.](figures/trace-timeline.svg)

*Figure 3. The skipped bne in time. The standard verifier flags it at ret, three instructions late; packets after every discontinuity flag it at the j, two instructions late. The granting li a0, 1 runs in both windows.*

The paper compares three variants. The standard verifier detects skipped calls and corrupted returns, detects a skipped branch only when no other branch takes its place in the count, and misses corrupted discontinuity instructions. "TV with PC" also reads the core's program counter, walks the records while the program runs and catches skipped branches. TV for CFI catches all four.

### Cost, latency and trust {#trace-costs}

The authors built the variants on an Artix-7 FPGA beside Ibex, a two-stage RV32 core of 640 slices. The encoder took 184 slices (186 with the extension) and the verifier core 95 slices (107 with PC, 100 for CFI), plus FIFOs and a LIFO sized by the program: about 17% of Ibex plus encoder, or 10% of the four-stage CV32E40P (1171 slices) plus encoder. The metadata was 10% to 26% of the code size of their benchmarks. In the toy it is 60 bytes for 44 bytes of code, 136%, since almost every instruction sits next to a discontinuity. The program itself is unchanged, so there is no software overhead.

Latency matters most. The verifier starts when a packet arrives: at least 3 cycles to take and check it, plus a walk that grows with the number of discontinuities between packets; with the program counter, or with a packet per discontinuity, about 4 cycles per packet. A trace verifier detects and never prevents. Its metadata memory and its own logic are trusted and unprotected in the paper, and a record's two successor slots cannot describe an indirect call with several possible targets, which the paper's programs do not contain.

> [!DEEPER] Going deeper
> Any core with a trace port can host this kind of monitor. Arm's CoreSight trace has been used the same way: Wahab and colleagues (ReConFig 2018) fed an information-flow tracking co-processor from it. The E-Trace encoder also has a filter that restricts tracing to an address range, and the authors suggest using it to verify only a sensitive function, which shrinks the metadata and the FIFOs.

<Quiz id="q4" />

## HAFIX: return labels inside the pipeline {#hafix}

A [shadow stack](/control-flow-integrity-principles#shadow-stacks) costs storage that grows with call depth. In 2015, Davi, Hanreich, Paul, Sadeghi, Koeberl, Sullivan, Arias and Jin proposed a cheaper policy for returns, built into the pipeline: the Hardware-Assisted Flow Integrity eXtension, HAFIX (Design Automation Conference 2015). Their attacker is the software attacker of [code-reuse attacks](/code-reuse-attacks-and-their-defences), and the target is return-oriented programming.

The compiler gives every function a unique label and inserts three new instructions:

- `CFIBR label` at each function's entry adds the label to the **active set**, a label memory kept inside the core;
- `CFIRET label` right after each call, at the return site, checks that the label of the function containing that site is active;
- `CFIDEL label` before each return removes the returning function's label.

A hardware state machine requires each call to be followed by a `CFIBR` and each return by a `CFIRET`, so a return can land only on a call site of a function that is still running. Two more instructions handle recursion. The check runs at the return site before the code after it, so HAFIX prevents the edges it rejects. The authors built it into Intel's Siskiyou Peak, an x86 research core, and the SPARC LEON3, with a reported average performance overhead of 2%.

The active set is coarser than a shadow stack: a return may go to any call site of any active function. The model runs a call chain from Theodorides and Wagner, who studied the policy (IEEE HOST 2017): `main`'s call site 1 is followed by an `exec` of a path, and `foo`'s call site 0 by the check that validates that path.

```python title="hafix.py"
"""hafix.py: HAFIX's active-set return check beside a shadow stack, on the call chain main -> foo -> vuln."""
active, shadow = set(), []                      # HAFIX label state; shadow stack of return sites


def call(caller, site, callee):                 # call instruction, then CFIBR <callee> at the callee's entry
    shadow.append((caller, site))
    active.add(callee)


def ret(callee, to):                            # CFIDEL <callee>, return, then CFIRET <caller> at the return site
    active.discard(callee)
    hafix = 'pass' if to[0] in active else 'FAIL'
    stack = 'pass' if shadow[-1] == to else 'FAIL'
    print('  return to %-7s call site %d: HAFIX %s, shadow stack %s' % (to[0], to[1], hafix, stack))


active.add('main')                              # CFIBR main
call('main', 1, 'foo')                          # main's call site 1 is followed by exec(path)
call('foo', 0, 'vuln')                          # foo's call site 0 is followed by validate(path)
print('active labels while vuln runs:', ' '.join(sorted(active)))
for target in [('foo', 0), ('main', 1), ('main', 0), ('log', 0), ('vuln', 0)]:
    ret('vuln', target)
    active.add('vuln')                          # undo, so that every row starts from the same state
```

```text output-of="hafix"
active labels while vuln runs: foo main vuln
  return to foo     call site 0: HAFIX pass, shadow stack pass
  return to main    call site 1: HAFIX pass, shadow stack FAIL
  return to main    call site 0: HAFIX pass, shadow stack FAIL
  return to log     call site 0: HAFIX FAIL, shadow stack FAIL
  return to vuln    call site 0: HAFIX FAIL, shadow stack FAIL
```

A corrupted return from `vuln` to `main`'s call site 1 skips the validation in `foo` and runs the `exec`, and HAFIX allows it because `main` is active (a return-to-active-function attack, in Theodorides and Wagner's terms). A return to `main`'s earlier call site 0 re-runs finished code (their back-call-site attack). A function off the stack, such as `log`, and the returning function itself are refused (Figure 4). Their case studies of Nginx, Exim and PHP showed these gaps are usable in real programs, and they concluded that a shadow stack is the minimum for returns.

![Left: the call stack with frames main (call sites 0 and 1), foo (call site 0) and vuln, which is returning. Middle: the active set holding main and foo after vuln's CFIDEL. Right: five return targets. foo site 0 passes both checks. main sites 1 and 0 pass HAFIX but fail the shadow stack. log site 0 and vuln site 0 fail both.](figures/hafix-active-set.svg)

*Figure 4. Where a return from vuln may go. The shadow stack allows one site; the active set allows every call site of main and foo.*

> [!DEEPER] Going deeper
> Theodorides and Wagner note that their attacks apply to HAFIX's x86 implementation, which used the active set, and not to the SPARC one, which kept a full shadow stack for returns. Another of their attacks, returning from a forked child into frames that belong to the parent's code, needs processes, which the bare-metal x86 HAFIX did not have; it applies to any system that combines the active-set policy with `fork`.

<Quiz id="q5" />

## A monitor fed by the program: PIP, PEP and PDP {#instrumented-monitor}

Roascio, Maunero and Costa built a fine-grained CFI monitor for microcontrollers with interrupts, in two forms (Computers & Security, 2026). Their attacker can overwrite any value in memory but no register. Only **tainted** branches then need checks: indirect branches whose target depends on a value loaded from memory, and returns that take their address from memory. Interrupts, which can start between any two instructions and so break any static CFG, get a policy of their own.

The instrumentation borrows the vocabulary of access-control architectures. A **policy information point** (PIP) is an inserted instruction that reports a fact, such as the source label of an upcoming branch or the return site of a call. A **policy enforcement point** (PEP) marks where a check is due, such as the branch's destination or a return. The **policy decision point** (PDP) is the monitor: it holds the allowed pairs of source and destination labels, a shadow call stack and shadow registers for interrupt handlers, and it halts the program when a check fails.

**External monitor.** On a Cortex-M4 microcontroller (an STM32F429), every PIP and PEP is a store to registers of a small FPGA (a Lattice MachXO2) on the external memory bus, and information flows only from the program to the monitor. Over the 22 Embench-IoT benchmarks, a geometric mean of 10.74% of branches needed instrumentation, code grew by 17.88% and run time by 1.10%; the monitor used 128 of the FPGA's 6864 look-up tables. It stopped all 105 attacks of the Em-RIPE memory-corruption suite, where execute-never memory and stack canaries together stopped 85. The monitor never pauses the program, so it detects, after a bus write and the FPGA's check.

**Internal monitor.** On AFTAB, a small non-pipelined RV32IM core, the PDP became three modules inside the core. A label check built as a programmable logic array receives 20-bit [source and destination labels](/control-flow-integrity-principles#labels) from two new instructions, `CFES` and `CFED`, and a timer signals a violation unless a `CFED` follows the protected branch at once, so at most one instruction runs at a bad target. A 16-entry return-address stack, filled by the core on calls, checks returns without added instructions, and a 16-entry register stack guards interrupt handlers. Code grew by 0.63% and run time by 0.58%.

> [!DEEPER] Going deeper
> The internal monitor's resource table lists look-up tables growing from 2884 to 3149 and registers from 2601 to 3505, with an "increase" of 0.42% and 0.71%. Those percentages are the added cells as a share of the whole Artix-7 XC7A100T FPGA, which has 63,400 look-up tables and 126,800 flip-flops. Relative to AFTAB itself, the added logic is 9.2% more look-up tables and 34.8% more registers. When a paper reports an overhead, check what it is divided by.

## Encrypted code that decrypts only along legal edges {#encrypted-code}

Encryption can compare a path with a graph implicitly. If each instruction is encrypted under a value that depends on how control should reach it, then reaching it another way decrypts it wrongly, and the core receives garbage in place of the instruction. The CFG is built into the ciphertext.

**SOFIA**, by de Clercq and colleagues (DATE 2016), does this for every instruction. Each 32-bit instruction is XORed with a block cipher's output under the device key $k_1$, in counter mode, where the counter is the edge that leads to the instruction:

$$
c_i = \mathrm{inst}_i \oplus E_{k_1}(\omega \,\|\, \mathrm{prevPC} \,\|\, \mathrm{PC})
$$

PC is the instruction's address, prevPC the address executed just before it, and $\omega$ a nonce per program version. In the paper's example, instructions 1, 2 and 5 run in that order, with a jump from 2 to 5, so instruction 5 is encrypted under $(\omega, 2, 5)$. If control goes from 1 straight to 5, the core decrypts it under $(\omega, 1, 5)$ and gets random bits (Figure 5, top).

![Top: SOFIA. Instructions 1, 2 and 5; the legal edges 1 to 2 and 2 to 5 carry the counters (omega, 1, 2) and (omega, 2, 5); a red edge from 1 to 5 decrypts instruction 5 under (omega, 1, 5) and gives random bits, which the block MAC rejects. Bottom: SCRAMBLE-CFI. Functions A, B and C in flash, with tweaks 0x05, 0x13 and 0x1a. The tweak CSR holds 0x13, B's tweak. A call from A into B decrypts correctly; a faulted jump from A into C decrypts under 0x13 and gives garbage, and the decoder raises an illegal-instruction exception.](figures/encrypted-chaining.svg)

*Figure 5. Two ways to bind code to control flow. SOFIA encrypts each instruction for the edge that reaches it; SCRAMBLE-CFI encrypts each function under its own tweak and switches the tweak at calls.*

Random bits are often a legal instruction, so SOFIA adds a MAC. Code is grouped into execution blocks, each opening with a 64-bit CBC-MAC (two 32-bit words) over its plaintext instructions, and the core checks the MAC before any instruction of the block reaches the memory stage of the seven-stage LEON3 pipeline, resetting the processor on a mismatch. With a single-cycle MAC unit four instructions fit before that stage, or six if the first two are not stores. A store reached along a bad edge never executes, so SOFIA prevents. An instruction with two predecessors gets a **multiplexor block** with two entry points, each encrypted for one predecessor, and trees of these serve functions with more callers; control flow that cannot be analysed precisely, such as polymorphic calls, is outside the scheme.

The cost is high. The authors report the LEON3 growing from 5889 to 7551 slices (28.2%) and the clock falling from 92.3 MHz to 50.1 MHz, because the RECTANGLE-80 cipher was unrolled into the critical path. The ADPCM benchmark's code grew from 6976 to 16816 bytes (141%) and its run from 114,188,673 to 130,840,013 cycles, which is 14.6% more cycles and, with the slower clock, 2.11 times the run time. In exchange SOFIA checks every edge against a software attacker or a fault attacker who changes the sequence of fetched addresses, and keeps the code secret. A branch that goes the wrong way because its comparison was faulted still follows a legal edge.

> [!DEEPER] Going deeper
> The paper's text states a cycle overhead of 13.7% and an execution-time overhead of 110%. Its own cycle counts give 14.6% and a factor of 2.11, so this chapter quotes the raw counts and computes the ratios from them. Its security argument for the MAC: an attacker forging a 64-bit MAC online needs about $2^{63}$ attempts on average, which at 16 cycles per attempt on a 50 MHz core the paper puts at 93,590 years.

<Quiz id="q6" />

## SCRAMBLE-CFI: one tweak per function on OpenTitan {#scramble-cfi}

SOFIA's cost comes from encrypting each instruction for its edge with a cipher in the fetch path. In 2023 Nasahl and Mangard asked how much CFI a secure element could get from hardware it already has (SCRAMBLE-CFI, GLSVLSI 2023). [OpenTitan](/case-study-opentitan#ibex) stores flash contents scrambled with a reduced-round PRINCE, a 64-bit block cipher, under a key from one-time-programmable memory. Their attacker is a fault attacker, and the goal is to stop CFM1: a fault that sends execution out of the call graph through a corrupted return address, function pointer, program counter or instruction.

1. A modified LLVM back end builds the call graph and gives each function a unique random tweak: 5 bits for programs of at most 32 functions, 20 bits otherwise.
2. A flash utility encrypts every 64-bit word of a function with the flash key and the function's tweak, XORed into the key. That is cheaper than a [tweakable block cipher](/cipher-modes-for-memory-and-storage#tweakable) and enough, since this use needs no cryptographic strength.
3. A new CSR holds the active tweak. The caller writes the callee's tweak before each call (one `csrrwi` with a 5-bit immediate, or `lui` and `csrrw` for 20 bits) and its own after the return. The switch is padded with `nop` instructions to a 64-bit block boundary, because the next instruction is already fetched under the new tweak, and writing the CSR flushes the instruction cache.
4. A function that an indirect call can reach gets an extra entry point under a tweak shared by all targets of that call, which then switches to the function's own tweak; direct calls skip it.
5. The tweak CSR and two CSRs bounding the encrypted address range are built from OpenTitan's shadow registers, which store each value twice and compare the copies.

A fault that lands in a function encrypted under another tweak fetches garbage, which with high probability the decoder rejects with an illegal-instruction exception. The model shows this with a stand-in cipher, a keyed hash in place of PRINCE, on functions A, B and C with tweaks 0x05, 0x13 and 0x1a (Figure 5, bottom).

```python id="scramble-core"
def pad(addr, tweak):
    h = hashlib.blake2b(addr.to_bytes(4, 'little') + tweak.to_bytes(4, 'little'), key=KEY, digest_size=8)
    p = int.from_bytes(h.digest(), 'little')
    return p & 0xFFFFFFFF, p >> 32                          # pads for the low word and the high word


def crypt(addr, words, tweak):                             # XOR is its own inverse: encrypt = decrypt
    p0, p1 = pad(addr, tweak)
    return words[0] ^ p0, words[1] ^ p1
```

```text id="out-scramble"
plain words legal: 12 of 12
call A -> B, tweak B   fetch 0x500: 00c12083 True, 01010113 True
fault A -> C, tweak B  fetch 0x600: d7898616 False, 2fef3f86 False
fault A -> C, tweak A  fetch 0x600: 19735884 False, 936a0e5e False
200000 garbage blocks: first word legal 0.0447, both words legal 0.0019
```

The correct call fetches `lw ra, 12(sp)` and `addi sp, sp, 16` from B. The faulted jump into C, under B's tweak or A's, yields words that are not RV32I instructions, and the core traps.

How likely is that trap? Take a core that implements exactly the base RV32I set, whose 40 instructions are its only legal words. Three of them (`lui`, `auipc`, `jal`) fix only the 7-bit opcode and leave 25 bits free; 22 also fix a 3-bit function field and leave 22 bits free (`jalr`, `fence`, six branches, five loads, three stores, six immediate operations); 13 fix a 7-bit function field as well and leave 15 bits free (three immediate shifts, ten register operations); `ecall` and `ebreak` are single words:

$$
\begin{aligned}
N &= 3 \cdot 2^{25} + 22 \cdot 2^{22} \\
  &\quad + 13 \cdot 2^{15} + 2, \\
p &= N / 2^{32} \approx 0.0450 .
\end{aligned}
$$

The simulated rate agrees (0.0447), and both words of a block are legal with probability $p^2 \approx 0.0020$ (simulated 0.0019). An attack also needs the garbage to do something useful, which the authors argue is unlikely. Two cautions apply. A core with compressed instructions, such as OpenTitan's Ibex, reads any 16-bit pattern whose low two bits are not 11 as a compressed instruction, so more garbage decodes; and a legal garbage instruction executes, since no MAC stands in its way.

SCRAMBLE-CFI binds the identity of the function, while SOFIA binds the edge. All instructions of a function share a tweak, so a flipped conditional branch (CFM2) or a jump to another basic block of the same function (CFM3) decrypts correctly and passes. For those the authors point to finer tweaks inside critical functions or to OpenTitan's [dual-core lockstep](/case-study-opentitan#ibex), which more than doubles the core's area.

The reported costs are small: the Ibex core grew from 26.48 to 27.53 kGE in a 45 nm cell library (3.97%); code grew by 0.74% to 8.88% (geometric mean 1.69%); run time on Embench-IoT, in a cycle-accurate Verilator model, grew by 0.22% to 143.35% (geometric mean 7.02%), most for programs that call many small functions, such as crc32. The paper reports no fault-injection campaign, so the protection is argued rather than measured.

> [!DEEPER] Going deeper
> Three smaller limits. Without the extra entry point of step 4, the shared tweak would cover the function bodies, and a fault could move a direct call into any function of the group. A program with more than $2^{20}$ functions would have to reuse tweaks. And XORing a known tweak into the key ties the two together, which the authors accept because the binary, tweaks included, is stored in encrypted flash. The area figure leaves out the XOR in the flash controller and covers the added CSRs and address-range comparison.

<Quiz id="q7" />

## The designs side by side {#comparison}

| Design | Where it sits | Attacker | Edges it checks | Guarantee | Reported cost |
|---|---|---|---|---|---|
| Trace verifier (Zgheib et al.) | trace port | fault | calls, returns, branch counts; TV for CFI also instruction words | detects at the next packet | about 17% of Ibex plus encoder |
| HAFIX (Davi et al.) | pipeline | software | returns, against the active set | prevents | 2% run time |
| PIP, PEP, PDP (Roascio et al.) | bus, or core | software | tainted branches, returns, interrupt returns | external detects; internal flags within one instruction | external 1.10% time, internal 0.58% time |
| SOFIA (de Clercq et al.) | fetch path | software and fault | every edge | prevents | 28.2% area, 2.11 times run time |
| SCRAMBLE-CFI (Nasahl, Mangard) | flash decryption | fault | leaving the call graph (CFM1) | prevents with high probability | 3.97% core area, 7.02% run time |

The designs that leave the core and the program untouched, the trace verifier and the external monitor, detect; the designs in the fetch or execute path prevent. The designs built against fault attackers check what software CFI never needs to: branch counts, instruction words, code that decrypts only in its own context. None of them catches a branch that goes the wrong way because its operands or comparison were faulted, since that edge is legal; such faults need the redundancy of [hardware fault countermeasures](/fault-countermeasures-in-hardware). Attacks that keep control flow legal and change only data are the subject of the [next chapter](/data-flow-integrity).

<Quiz id="q8" />

## A last exercise: the window in cycles {#last-exercise}

In the run where `bne` is skipped, packets after every discontinuity flag the fault at the `j` (address 0x210). Assume the core retires one instruction per cycle, the packet for the `j` reaches the verifier one cycle after the `j` retires, and the verifier needs 4 cycles from receiving a packet to raising its flag. After the `j` the core retires `ret` and then the `sw` at 0x108, which writes the grant. Does the flag come before the store? What could a designer change?

> [!SOLUTION] Show solution
> 1. Let the `j` retire in cycle 0. Then `ret` retires in cycle 1 and the `sw` in cycle 2.
> 2. The packet reaches the verifier in cycle $0 + 1 = 1$, and the flag is raised in cycle $1 + 4 = 5$.
> 3. The store retires in cycle 2, which is $5 - 2 = 3$ cycles before the flag. The verifier detects the fault, but only after the grant is written.
> 4. Possible changes: hold stores to the result and to security-critical peripherals until the verifier has acknowledged every packet sent so far, which turns detection into prevention for those stores at the cost of stalls; check this edge in the pipeline; or protect the decision itself with redundancy, for instance by comparing the PIN twice and storing the grant only if both comparisons agree.

## Sources {#sources}

- A. Zgheib, O. Potin, J.-B. Rigaud and J.-M. Dutertre, "A CFI Verification System based on the RISC-V Instruction Trace Encoder", Euromicro Conference on Digital System Design (DSD), 2022.
- RISC-V International, "Efficient Trace for RISC-V", version 2.0.
- L. Davi, M. Hanreich, D. Paul, A.-R. Sadeghi, P. Koeberl, D. Sullivan, O. Arias and Y. Jin, "HAFIX: Hardware-Assisted Flow Integrity Extension", Design Automation Conference, 2015.
- M. Theodorides and D. Wagner, "Breaking Active-Set Backward-Edge CFI", IEEE International Symposium on Hardware Oriented Security and Trust (HOST), 2017.
- G. Roascio, N. Maunero and G. Costa, "Control-Flow Integrity for Resource-Constrained Devices", Computers & Security, 2026.
- R. de Clercq, R. De Keulenaer, B. Coppens, B. Yang, P. Maene, K. de Bosschere, B. Preneel, B. de Sutter and I. Verbauwhede, "SOFIA: Software and Control Flow Integrity Architecture", Design, Automation and Test in Europe (DATE), 2016.
- P. Nasahl and S. Mangard, "SCRAMBLE-CFI: Mitigating Fault-Induced Control-Flow Attacks on OpenTitan", Great Lakes Symposium on VLSI (GLSVLSI), 2023.
- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, for the RV32I encodings and the compressed-instruction rule.

<details><summary>Full program</summary>

```python title="tracecheck.py"
"""tracecheck.py: a toy RISC-V trace encoder and a trace verifier for a six-edge CFG.

The program is a PIN check (main calls verify, verify compares two words). A small core model retires its
instructions, optionally under one fault; an encoder turns the retired stream into packets; the verifier walks
the static metadata (one record per discontinuity instruction) and raises a flag when the packets disagree with
it. Everything is deterministic; there is no randomness to seed.
"""

FFFF = 0xFFFF


def enc_i(imm, rs1, f3, rd, op):
    return ((imm & 0xFFF) << 20) | (rs1 << 15) | (f3 << 12) | (rd << 7) | op


def enc_b(off, rs2, rs1, f3):
    o = off & 0x1FFF
    return (((o >> 12) & 1) << 31 | ((o >> 5) & 0x3F) << 25 | rs2 << 20 | rs1 << 15 | f3 << 12
            | ((o >> 1) & 0xF) << 8 | ((o >> 11) & 1) << 7 | 0x63)


def enc_j(off, rd):
    o = off & 0x1FFFFF
    return (((o >> 20) & 1) << 31 | ((o >> 1) & 0x3FF) << 21 | ((o >> 11) & 1) << 20
            | ((o >> 12) & 0xFF) << 12 | rd << 7 | 0x6F)


RA, SP, S0, T1, T2, A0, A1 = 1, 2, 8, 6, 7, 10, 11
# address: (text, kind, target, word)
PROG = {
    0x100: ('li s0, 0x300', 'seq', None, enc_i(0x300, 0, 0, S0, 0x13)),
    0x104: ('jal ra, verify', 'call', 0x200, enc_j(0x200 - 0x104, RA)),
    0x108: ('sw a0, 0(s0)', 'seq', None, (A0 << 20) | (S0 << 15) | (2 << 12) | 0x23),
    0x10c: ('ecall', 'trap', None, 0x00000073),
    0x200: ('lw t1, 0(a0)', 'seq', None, enc_i(0, A0, 2, T1, 0x03)),
    0x204: ('lw t2, 0(a1)', 'seq', None, enc_i(0, A1, 2, T2, 0x03)),
    0x208: ('bne t1, t2, 0x214', 'branch', 0x214, enc_b(12, T2, T1, 1)),
    0x20c: ('li a0, 1', 'seq', None, enc_i(1, 0, 0, A0, 0x13)),
    0x210: ('j 0x218', 'jump', 0x218, enc_j(8, 0)),
    0x214: ('li a0, 0', 'seq', None, enc_i(0, 0, 0, A0, 0x13)),
    0x218: ('ret', 'ret', None, enc_i(0, RA, 0, 0, 0x67)),
}
DISC = [a for a in sorted(PROG) if PROG[a][1] != 'seq']        # discontinuity instructions
IDX = {a: i for i, a in enumerate(DISC)}


def next_disc(addr):
    """first discontinuity instruction reached by falling through from addr"""
    while PROG[addr][1] == 'seq':
        addr += 4
    return IDX[addr]


def build_records():
    """static analysis: one 96-bit record (address, word, two 16-bit indexes) per discontinuity"""
    recs = []
    for a in DISC:
        text, kind, tgt, word = PROG[a]
        if kind == 'branch':
            i0, i1 = next_disc(tgt), next_disc(a + 4)          # taken, not taken
        elif kind == 'jump':
            i0, i1 = next_disc(tgt), FFFF
        elif kind == 'call':
            i0, i1 = next_disc(tgt), next_disc(a + 4)          # callee; where to resume after the return
        else:
            i0, i1 = FFFF, FFFF                                # ret: target from the LIFO; trap: end
        recs.append(dict(addr=a, word=word, kind=kind, i0=i0, i1=i1, text=text))
    return recs


BEQ_WORD = PROG[0x208][3] & ~(0x7 << 12)                       # funct3 001 -> 000: bne becomes beq


def run_core(pin_ok, fault=None):
    """retire instructions; fault = ('skip', addr) | ('flip', addr) | ('ra', value)"""
    out, pc, ra, a0, at = [], 0x100, None, 0x8000, None         # a0 holds a pointer (non-zero) on entry
    while True:
        text, kind, tgt, word = PROG[pc]
        if fault == ('skip', pc):                              # the instruction does not execute
            pc, at = pc + 4, len(out) - 1
            continue
        if fault == ('flip', pc) or (fault and fault[0] == 'ra' and kind == 'ret'):
            at = len(out)
        if fault == ('flip', pc):
            word = BEQ_WORD
        r = dict(addr=pc, word=word, kind=kind)
        if kind == 'call':
            ra, nxt = pc + 4, tgt
        elif kind == 'branch':
            equal_test = (word == BEQ_WORD)                    # beq branches when equal, bne when not
            taken = pin_ok if equal_test else not pin_ok
            r['taken'] = taken
            nxt = tgt if taken else pc + 4
        elif kind == 'jump':
            nxt = tgt
        elif kind == 'ret':
            nxt = fault[1] if fault and fault[0] == 'ra' else ra
        else:
            nxt = pc + 4
            if text.startswith('li a0'):
                a0 = int(text.split()[-1])
        r['next'] = nxt
        out.append(r)
        if kind == 'trap' or nxt not in PROG:
            return out, a0, at
        pc = nxt


def encode(retired, every):
    """standard mode: a packet at uninferable discontinuities (ret) and traps; every: after each discontinuity"""
    pkts, bmap = [dict(fmt=3, addr=retired[0]['addr'], at=0)], []
    for n, r in enumerate(retired):
        if r['kind'] == 'branch':
            bmap.append(0 if r['taken'] else 1)                # E-Trace: 0 = taken, 1 = not taken
        if every and r['kind'] != 'seq':
            pkts.append(dict(fmt=1, addr=r['addr'], word=r['word'], nxt=r['next'], at=n))
        elif not every and r['kind'] in ('ret', 'trap'):
            addr = r['next'] if r['kind'] == 'ret' else r['addr']
            fmt = 3 if r['kind'] == 'trap' else 1 if bmap else 2   # a trap gets a format 3 packet
            pkts.append(dict(fmt=fmt, branches=len(bmap), map=bmap, addr=addr, at=n))
            bmap = []
    return pkts


def verify_standard(recs, pkts):
    idx, lifo = next_disc(pkts[0]['addr']), []
    for p in pkts[1:]:
        bits = list(p['map'])
        while True:
            r = recs[idx]
            if r['kind'] == 'branch':
                if not bits:
                    return p, 'expected a branch at 0x%x, packet reports 0x%x' % (r['addr'], p['addr'])
                idx = r['i0'] if bits.pop(0) == 0 else r['i1']
            elif r['kind'] == 'call':
                lifo.append((r['addr'] + 4, r['i1']))
                idx = r['i0']
            elif r['kind'] == 'jump':
                idx = r['i0']
            else:
                want = lifo.pop()[0] if r['kind'] == 'ret' else r['addr']
                if bits or want != p['addr']:
                    return p, 'expected 0x%x, packet reports 0x%x' % (want, p['addr'])
                if r['kind'] == 'ret':
                    idx = next_disc(want)
                break
    return None, 'ok'


def verify_every(recs, pkts):
    idx, lifo = next_disc(pkts[0]['addr']), []
    for p in pkts[1:]:
        r = recs[idx]
        if p['addr'] != r['addr']:
            return p, 'expected a packet from 0x%x, got one from 0x%x' % (r['addr'], p['addr'])
        if p['word'] != r['word']:
            return p, 'instruction word at 0x%x is %08x, metadata says %08x' % (r['addr'], p['word'], r['word'])
        if r['kind'] == 'call':
            lifo.append((r['addr'] + 4, r['i1']))
            allowed = {PROG[r['addr']][2]: r['i0']}
        elif r['kind'] == 'branch':
            allowed = {PROG[r['addr']][2]: r['i0'], r['addr'] + 4: r['i1']}
        elif r['kind'] == 'jump':
            allowed = {PROG[r['addr']][2]: r['i0']}
        elif r['kind'] == 'ret':
            ret_addr, ret_idx = lifo.pop()
            allowed = {ret_addr: next_disc(ret_addr)}
        else:
            break
        if p['nxt'] not in allowed:
            return p, 'edge 0x%x -> 0x%x is not in the CFG' % (r['addr'], p['nxt'])
        idx = allowed[p['nxt']]
    return None, 'ok'



def cfg_edges():
    """basic-block edges: (block start, successor block start); a return goes back after the call"""
    leaders = {0x100, 0x200}
    for a, (text, kind, tgt, word) in PROG.items():
        if kind in ('branch', 'jump', 'call'):
            leaders.add(tgt)
        if kind != 'seq':
            leaders.add(a + 4)
    leaders = sorted(x for x in leaders if x in PROG)
    start = {a: max(x for x in leaders if x <= a) for a in PROG}
    calls = [a for a in PROG if PROG[a][1] == 'call']
    edges = []
    for a, (text, kind, tgt, word) in sorted(PROG.items()):
        nxt = a + 4 in leaders and a + 4 in PROG
        if kind in ('branch', 'jump', 'call'):
            edges.append((start[a], tgt))
        if kind == 'branch' or (kind == 'seq' and nxt):
            edges.append((start[a], a + 4))
        if kind == 'ret':
            edges += [(start[a], c + 4) for c in calls]
    return edges


def main():
    recs = build_records()
    print('records (96 bits each):')
    for i, r in enumerate(recs):
        print('  %d  0x%03x  %08x  %-18s %4X %4X' % (i, r['addr'], r['word'], r['text'], r['i0'], r['i1']))
    edges = cfg_edges()
    print('instructions %d (%d bytes), metadata %d bytes, CFG: %d blocks, %d edges'
          % (len(PROG), 4 * len(PROG), 12 * len(recs), len({e[0] for e in edges} | {e[1] for e in edges}), len(edges)))
    print('packets of the fault-free run with the wrong PIN (standard encoder):')
    retired, _, _ = run_core(False)
    for p in encode(retired, False):
        extra = ', branches %d, map %s' % (p['branches'], ''.join(map(str, p['map']))) if p['fmt'] == 1 else ''
        print('  format %d%s, address 0x%x' % (p['fmt'], extra, p['addr']))
    cases = [('correct PIN', True, None), ('wrong PIN', False, None),
             ('wrong PIN, skip bne', False, ('skip', 0x208)),
             ('wrong PIN, bne -> beq', False, ('flip', 0x208)),
             ('wrong PIN, ra -> 0x118', False, ('ra', 0x118)),
             ('wrong PIN, skip call', False, ('skip', 0x104))]
    for name, ok, fault in cases:
        retired, a0, at = run_core(ok, fault)
        val = str(a0) if a0 < 16 else hex(a0)
        res = ('stores a0 = %s, %s' % (val, 'granted' if a0 else 'denied') if retired[-1]['kind'] == 'trap'
               else 'returns to 0x%x' % retired[-1]['next'])
        print('%s: %s' % (name, res))
        for mode, enc, ver in (('standard', False, verify_standard), ('every', True, verify_every)):
            pkts = encode(retired, enc)
            bad, why = ver(build_records(), pkts)
            if bad is None:
                print('  %-8s %d packets, no violation' % (mode, len(pkts)))
            else:
                print('  %-8s VIOLATION: %s; %d instructions after the fault'
                      % (mode, why, bad['at'] - at))


main()
```

</details>

<details><summary>Full program</summary>

```python title="scramble.py"
"""scramble.py: per-function tweaks for encrypted code, and how often garbage decodes as a legal RV32I word.

The cipher is a stand-in: a keyed BLAKE2b of (address, tweak) gives a 64-bit pad per 64-bit block, XORed with
the two instruction words of the block. Real designs use a hardware block cipher (PRINCE in OpenTitan's flash
scrambling); the stand-in only has to make a wrong tweak give unrelated bits. Seeds: random.Random(2026).
"""
import hashlib
import random

KEY = b'toy device key'


def pad(addr, tweak):
    h = hashlib.blake2b(addr.to_bytes(4, 'little') + tweak.to_bytes(4, 'little'), key=KEY, digest_size=8)
    p = int.from_bytes(h.digest(), 'little')
    return p & 0xFFFFFFFF, p >> 32                          # pads for the low word and the high word


def crypt(addr, words, tweak):                             # XOR is its own inverse: encrypt = decrypt
    p0, p1 = pad(addr, tweak)
    return words[0] ^ p0, words[1] ^ p1


def legal_rv32i(w):
    """True if w is an instruction of the base RV32I set (no extensions, no compressed forms)"""
    op, f3, f7 = w & 0x7F, (w >> 12) & 7, w >> 25
    if op in (0x37, 0x17, 0x6F):                           # lui, auipc, jal
        return True
    if op in (0x67, 0x0F):                                 # jalr, fence
        return f3 == 0
    if op == 0x63:                                         # branches
        return f3 not in (2, 3)
    if op == 0x03:                                         # loads
        return f3 in (0, 1, 2, 4, 5)
    if op == 0x23:                                         # stores
        return f3 in (0, 1, 2)
    if op == 0x13:                                         # register-immediate
        return f3 not in (1, 5) or (f3 == 1 and f7 == 0) or (f3 == 5 and f7 in (0, 0x20))
    if op == 0x33:                                         # register-register
        return f7 == 0 or (f7 == 0x20 and f3 in (0, 5))
    return w in (0x00000073, 0x00100073)                   # ecall, ebreak


# three functions of two 64-bit blocks each (plain RV32I words), and the tweak the compiler gave each one
CODE = {'A': (0x400, [0xFF01_0113, 0x0011_2623, 0x0010_0513, 0x00B5_0533]),
        'B': (0x500, [0x00C1_2083, 0x0101_0113, 0x0000_8067, 0x00000013]),
        'C': (0x600, [0x00A0_0593, 0x00B5_0533, 0x0000_8067, 0x00000013])}
TWEAK = {'A': 0x05, 'B': 0x13, 'C': 0x1A}
FLASH = {}
for f, (base, words) in CODE.items():
    for i in range(0, len(words), 2):
        FLASH[base + 4 * i] = crypt(base + 4 * i, words[i:i + 2], TWEAK[f])


def fetch(addr, tweak_csr):
    return crypt(addr, FLASH[addr], tweak_csr)


print('plain words legal:', sum(legal_rv32i(w) for _, ws in CODE.values() for w in ws), 'of 12')
for name, addr, csr in [('call A -> B, tweak B', 0x500, 0x13), ('fault A -> C, tweak B', 0x600, 0x13),
                        ('fault A -> C, tweak A', 0x600, 0x05)]:
    w0, w1 = fetch(addr, csr)
    print('%-22s fetch 0x%x: %08x %s, %08x %s' % (name, addr, w0, legal_rv32i(w0), w1, legal_rv32i(w1)))

rng, n, one, both = random.Random(2026), 200_000, 0, 0
for _ in range(n):                                         # garbage = decrypting under a wrong tweak
    addr = rng.randrange(0x400, 0x10000, 8)
    t_right, t_wrong = rng.sample(range(1 << 20), 2)
    w0, w1 = crypt(addr, crypt(addr, (0x00000013, 0x00000013), t_right), t_wrong)
    one += legal_rv32i(w0)
    both += legal_rv32i(w0) and legal_rv32i(w1)
print('%d garbage blocks: first word legal %.4f, both words legal %.4f' % (n, one / n, both / n))
```

</details>
