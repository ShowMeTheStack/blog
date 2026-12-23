---
title: "Dynamic Information-Flow Tracking: Tags That Follow Data, from DIFT to Gate-Level IFT"
slug: "dynamic-information-flow-tracking"
date: "2026-12-23"
updated: "2026-12-23"
description: "Dynamic information-flow tracking attaches a tag to every value that came from untrusted input, carries the tag through every instruction, and refuses to jump to a tagged address. This chapter works the propagation rules on six RISC-V instructions, compares tracking policies and their costs, and then follows the same idea down to logic gates and cells, where it becomes a tool for finding leaks in hardware designs."
tags: [hardware-security, dift, taint-tracking, information-flow, glift, cellift, risc-v, hardware-verification]
series: "Hardware Security"
series_order: 68
teaches: [hws-dift-taint-propagation, hws-dift-policies, hws-glift, hws-cellift-for-verification]
mentions: [hws-dfi-reaching-definitions]
prerequisites: [data-flow-integrity]
merged_from: []
---

[Data-flow integrity](/data-flow-integrity) checks, at every read, that the value was written by an instruction the [reaching-definitions analysis](/data-flow-integrity#reaching-definitions) allows. It therefore needs the program's source or a careful analysis of the binary. Dynamic information-flow tracking (DIFT) asks a different and simpler question: did the information in this value come from outside the program? The processor attaches a tag to each value that arrives from an untrusted input, keeps the tag on every value computed from it, and refuses to use a tagged value as a jump target. No analysis of the program is needed, only a decision about which inputs to distrust.

The first half treats DIFT as a run-time defence: propagation rules on six RISC-V instructions, policies and the cost of the tags. The second half takes the tags down to logic gates (GLIFT) and to the cells of a synthesised design (CellIFT), where they help find leaks in hardware before it is built.

**Prerequisites:** [data-flow integrity](/data-flow-integrity) for tagged memory and the login-flag example, and the [stack buffer overflow](/secure-coding-in-c#buffer-overflow) for how a long input reaches a saved return address.

## Three steps: tag, propagate, check {#three-steps}

In 2004, Suh, Lee, Zhang and Devadas proposed DIFT as a processor mechanism (ASPLOS 2004). Their threat model is generous to the attacker. A bug in the program lets the attacker write any value to any memory location, so no memory-protection scheme stands in the way. The only restriction is that the attacker's first input must arrive through a channel the operating system can name: a network socket, a file, a command-line argument. The program and its compiler are buggy but not malicious.

An attacker who wants control must eventually make the program execute injected bytes or jump to an address the attacker chose. There are countless ways to corrupt memory but only a few ways to change where the processor fetches from, so a processor that knows which values carry the attacker's input can refuse them at those few places.

Palmiero, Di Guglielmo, Lavagno and Carloni describe the mechanism as three steps (HPEC 2018) that every DIFT design has:

1. **Tag initialisation.** Data arriving from a potentially malicious channel is marked *spurious*, with tag 1. Everything else, including the program as loaded, is *authentic*, with tag 0. The informal word for a spurious tag is *taint*.
2. **Tag propagation.** Each instruction computes the tag of its result from the tags of its operands, by a rule that depends on the kind of instruction.
3. **Tag check.** Some uses of tagged data raise a security exception: in Suh's design, executing a tagged instruction or jumping to a tagged address, and in the published version also storing through a tagged address.

The places where tags are created are called *sources* and the places where they are checked are called *sinks*. A **policy** fills in the details: which channels are sources, which dependencies propagate, and which uses are sinks.

The tag polarity is a convention. In Suh's design and in D-RI5CY, 1 means spurious. In the [HDFI design](/data-flow-integrity#hdfi) of the previous chapter, a tag of 1 marks a value written by a trusted store. The two designs answer different questions, so the tags differ.

![An input channel delivers 16 bytes, each tagged 1, and a copy loop writes them over the 8-byte buffer at 0x2000 and 0x2004, the other data at 0x2008 and the saved return address at 0x200c, so all four rows have byte tags 1111. The load lw ra, 12(sp) combines the 4 byte tags of the saved return address with OR, so ra gets tag 1; jalr gives the PC tag 1, and the execute check raises an exception. A note: with 8 input bytes, the rows at 0x2008 and 0x200c keep tags 0000, ra loads with tag 0 and the function returns.](figures/taint-flow.svg)

*Figure 1. Taint flowing from an input channel to a jump. The check fires at the one instruction that would hand control to the input.*

<Quiz id="q1" />

## Propagation rules for six instructions {#propagation}

Suh's paper sorts the ways a spurious value can affect another value into four **dependencies**:

- **Copy.** A value moved to a new place keeps its tag. A load or store copies the tag along with the data, and `addi rd, rs, 0` is a copy too.
- **Computation.** The result of an arithmetic or logic instruction is spurious if any operand is spurious, so the tag is the OR of the operand tags.
- **Load address.** A value loaded through a spurious address is spurious, because an attacker who controls the address controls which value comes back.
- **Store address.** A value stored through a spurious address becomes spurious, because the program no longer knows what it will find at that location.

A fifth kind of flow, through control, is left out on purpose; the [policies section](#policies) explains what that costs.

Figure 2 applies the four dependencies to six RV32 instructions. They are enough to write a copy loop, a jump table and a function return, which are the three programs this chapter traces.

![A table with two columns: the instruction, and its dependency with the tag rule. addi rd, rs1, imm: a copy when imm is 0, otherwise a computation; the tag of rd is the tag of rs1. andi rd, rs1, imm: a computation; the tag of rd is the tag of rs1. lw rd, imm(rs1): a copy plus a load-address dependency; the tag of rd is the OR of the four byte tags, ORed with the tag of rs1 if load addresses are tracked. sw rs2, imm(rs1): a copy plus a store-address dependency; all four byte tags become the tag of rs2, ORed with the tag of rs1 if store addresses are tracked. beq rs1, rs2, label: moves no data; no tag changes. jalr rd, imm(rs1): the PC tag becomes the tag of rs1 and is checked; rd gets tag 0, because the return address is computed by the processor.](figures/propagation-table.svg)

*Figure 2. Tag rules for the six instructions. Memory has one tag per byte, so a word access combines or writes four tags.*

A word load combines four byte tags with OR, because one spurious byte is enough to make the word unpredictable.

The interpreter below implements the table. Registers and the PC carry one tag bit, memory has one tag per byte, and a `pol` dictionary switches the optional dependencies on and off. Until the next section it runs with the D-RI5CY policy, which propagates copies and computations and checks jump targets and memory addresses.

```python id="dift-step"
def step(m, ins, pol):
    op, a, b, c = ins
    v1, t1 = m.get(b)                                 # b is rs1 for every instruction
    if op == 'addi':                                  # copy if imm is 0, else computation
        m.set(a, v1 + c, t1 if (c == 0 or pol['comp']) else 0)
    elif op == 'andi':                                # Suh's policy 2: AND with a constant
        keep = pol['comp'] and not pol['bound_and']   # counts as a bounds check
        m.set(a, v1 & c, t1 if keep else 0)
    elif op in ('lw', 'sw'):
        if pol['chk_addr'] and t1:                    # D-RI5CY: a tagged address raises
            raise Alarm(f'{op} address tag 1')
        if op == 'lw':                                # copy, plus load-address dependency
            value, tag = m.load(v1 + c)
            m.set(a, value, tag | (t1 if pol['lda'] else 0))
        else:                                         # copy, plus store-address dependency
            value, tag = m.get(a)
            m.store(v1 + c, value, tag | (t1 if pol['sta'] else 0))
    elif op == 'beq':                                 # moves no data, so no propagation
        return m.labels[c] if v1 == m.get(a)[0] else m.pc + 4
    elif op == 'jalr':                                # the new PC inherits the target's tag
        if t1:
            raise Alarm('jalr: target tag 1')
        m.set(a, m.pc + 4, 0)
        return v1 + c
```

The first program is the overflow of Figure 1. The stack pointer is 0x2000, an 8-byte buffer occupies 0x2000 to 0x2007, and the word at 0x200c holds the caller's return address 0x180 in the frame. The input routine writes the received bytes to 0x1000 and tags each one. A word-copy loop (`lw`, `sw`, three `addi` and two `beq`) copies as many bytes as were received into the buffer, and the function then returns with `lw ra, 12(sp)` and `jalr x0, 0(ra)`. The input is the letter A, byte 0x41, repeated.

```text id="out-stack"
stack, 8 bytes: tags 0x2000-0x200f = 11111111 00000000
stack, 8 bytes: lw ra = 0x180, tag 0; jump to 0x180
stack, 16 bytes: tags 0x2000-0x200f = 11111111 11111111
stack, 16 bytes: lw ra = 0x41414141, tag 1; ALARM jalr: target tag 1
```

<details><summary>Full program</summary>

```python title="dift.py"
"""A taint-tracking interpreter for six RV32 instructions: addi, andi, lw, sw, beq, jalr.

Every register and the PC carry a 1-bit tag (1 = spurious, 0 = authentic) and memory has one tag
per byte, as in D-RI5CY. A policy says which dependencies propagate (the copy, computation,
load-address and store-address dependencies of Suh et al.) and which uses are checked. The
programs and addresses are the chapter's toy examples; nothing here runs on real hardware.
"""

POLICIES = {        # comp: computation; lda/sta: load/store address; bound_and: AND with a constant
    'suh1':   dict(comp=False, lda=True, sta=True, bound_and=False, chk_addr=False),
    'naive':  dict(comp=True, lda=True, sta=True, bound_and=False, chk_addr=False),
    'suh2':   dict(comp=True, lda=True, sta=True, bound_and=True, chk_addr=False),
    'dri5cy': dict(comp=True, lda=False, sta=False, bound_and=False, chk_addr=True),
}


class Alarm(Exception):
    pass


class Machine:
    def __init__(self, code, labels, base=0x100):
        self.code, self.labels, self.base = code, labels, base
        self.r, self.t = {}, {}             # register values and tags (x0 is always 0, tag 0)
        self.mem, self.mt = {}, {}          # byte values and byte tags
        self.pc = base

    def get(self, reg):
        return (0, 0) if reg == 'x0' else (self.r.get(reg, 0), self.t.get(reg, 0))

    def set(self, reg, value, tag):
        if reg != 'x0':
            self.r[reg], self.t[reg] = value & 0xFFFFFFFF, tag

    def load(self, addr):                   # little-endian word, tag = OR of the four byte tags
        value = sum(self.mem.get(addr + i, 0) << (8 * i) for i in range(4))
        return value, max(self.mt.get(addr + i, 0) for i in range(4))

    def store(self, addr, value, tag):      # a word store writes its tag to all four bytes
        for i in range(4):
            self.mem[addr + i], self.mt[addr + i] = (value >> (8 * i)) & 0xFF, tag

    def write_input(self, addr, data):      # the input routine tags every byte it receives
        for i, byte in enumerate(data):
            self.mem[addr + i], self.mt[addr + i] = byte, 1


def step(m, ins, pol):
    op, a, b, c = ins
    v1, t1 = m.get(b)                                 # b is rs1 for every instruction
    if op == 'addi':                                  # copy if imm is 0, else computation
        m.set(a, v1 + c, t1 if (c == 0 or pol['comp']) else 0)
    elif op == 'andi':                                # Suh's policy 2: AND with a constant
        keep = pol['comp'] and not pol['bound_and']   # counts as a bounds check
        m.set(a, v1 & c, t1 if keep else 0)
    elif op in ('lw', 'sw'):
        if pol['chk_addr'] and t1:                    # D-RI5CY: a tagged address raises
            raise Alarm(f'{op} address tag 1')
        if op == 'lw':                                # copy, plus load-address dependency
            value, tag = m.load(v1 + c)
            m.set(a, value, tag | (t1 if pol['lda'] else 0))
        else:                                         # copy, plus store-address dependency
            value, tag = m.get(a)
            m.store(v1 + c, value, tag | (t1 if pol['sta'] else 0))
    elif op == 'beq':                                 # moves no data, so no propagation
        return m.labels[c] if v1 == m.get(a)[0] else m.pc + 4
    elif op == 'jalr':                                # the new PC inherits the target's tag
        if t1:
            raise Alarm('jalr: target tag 1')
        m.set(a, m.pc + 4, 0)
        return v1 + c
    return m.pc + 4


def run(m, pol, limit=200):
    for _ in range(limit):
        k = (m.pc - m.base) // 4
        if not 0 <= k < len(m.code):
            return f'jump to 0x{m.pc:x}'
        m.pc = step(m, m.code[k], POLICIES[pol])
    return 'step limit'


def assemble(lines):
    code, labels = [], {}
    for line in lines:
        if isinstance(line, str):
            labels[line[:-1]] = 0x100 + 4 * len(code)
        else:
            code.append(line)
    return code, labels


# --- 1. the stack overflow: copy n input bytes into an 8-byte buffer, then return
COPY = assemble([
    'copy:',
    ('lw', 't1', 'a1', 0),      # t1 = word of input
    ('sw', 't1', 'a0', 0),      # buf word = t1
    ('addi', 'a0', 'a0', 4),
    ('addi', 'a1', 'a1', 4),
    ('addi', 'a2', 'a2', -4),   # bytes left
    ('beq', 'a2', 'x0', 'done'),
    ('beq', 'x0', 'x0', 'copy'),
    'done:',
    ('lw', 'ra', 'sp', 12),     # saved return address at sp + 12
    ('jalr', 'x0', 'ra', 0),
])


def stack_case(n):
    m = Machine(*COPY)
    m.r.update(sp=0x2000, a0=0x2000, a1=0x1000, a2=n)
    m.store(0x200C, 0x180, 0)                  # the caller's return address, authentic
    m.write_input(0x1000, b'A' * n)
    try:
        end = run(m, 'dri5cy')
    except Alarm as e:
        end = f'ALARM {e}'
    tags = ''.join(str(m.mt.get(0x2000 + i, 0)) for i in range(16))
    print(f'stack, {n} bytes: tags 0x2000-0x200f = {tags[:8]} {tags[8:]}')
    print(f'stack, {n} bytes: lw ra = 0x{m.r["ra"]:x}, tag {m.t["ra"]}; {end}')


# --- 2. a jump table indexed by an input byte, masked to a word offset 0, 4, 8 or 12
TABLE = assemble([
    ('lw', 'a0', 'a1', 0),      # a0 = input word (tagged)
    ('andi', 't0', 'a0', 12),   # offset into the table
    ('lw', 't1', 't0', 1024),   # handler address from the table at 0x400
    ('jalr', 'ra', 't1', 0),
])


def table_case(pol):
    m = Machine(*TABLE)
    m.r.update(a1=0x1000)
    for i, handler in enumerate((0x200, 0x240, 0x280, 0x2C0)):
        m.store(0x400 + 4 * i, handler, 0)
    m.write_input(0x1000, bytes([6, 0, 0, 0]))
    try:
        end = run(m, pol)
    except Alarm as e:
        end = f'ALARM {e}'
    regs = f't0 = {m.r.get("t0", 0)} tag {m.t.get("t0", 0)}'
    if 't1' in m.r:
        regs += f', t1 = 0x{m.r["t1"]:x} tag {m.t["t1"]}'
    print(f'table, {pol:6}: {regs}; {end}')


# --- 3. an implicit flow: t0 = 1 if the secret is nonzero, written under a branch
IMPLICIT = assemble([
    ('addi', 't0', 'x0', 0),
    ('beq', 'a0', 'x0', 'skip'),
    ('addi', 't0', 'x0', 1),
    'skip:',
])


def implicit_case(secret):
    m = Machine(*IMPLICIT)
    m.set('a0', secret, 1)
    run(m, 'naive')
    print(f'implicit, secret {secret} (tag 1): t0 = {m.r["t0"]}, tag {m.t["t0"]}')


if __name__ == '__main__':
    for n in (8, 16):
        stack_case(n)
    for pol in POLICIES:
        table_case(pol)
    for secret in (1, 0):
        implicit_case(secret)
```

</details>

With 8 bytes, the copy stays inside the buffer. The four bytes of the saved return address keep tag 0, the load ORs four zeros, and the return goes to 0x180 as intended. With 16 bytes, the copy runs on over the words at 0x2008 and 0x200c as well. The return address now holds 0x41414141 with tag 1, the load passes the tag to `ra`, and `jalr` stops before the PC takes the attacker's value.

The check did not need to know where the buffer ends: one check at the sink covers every bug that delivers input to the PC, whatever path the value took.

<Quiz id="q2" />

## Policies: what to track and what to check {#policies}

A policy that tracks too little misses attacks, which is called **under-tainting**. A policy that tracks too much raises exceptions on correct programs, which is called **over-tainting**, and a defence that stops correct programs gets switched off.

**Suh's two policies.** In the technical memo that preceded the ASPLOS paper (Suh, Lee and Devadas, MIT CSAIL CSG Memo 467, 2003), the authors evaluated two policies. Policy 1 tracks copy, load-address and store-address dependencies but not computation. Policy 2 adds computation. Both treat every input channel as spurious and forbid spurious instructions and jump targets. Policy 1 caught all the attacks they tested: stack and heap overflows and format-string attacks, which move input into a pointer without arithmetic on it. Policy 2 exists for programs that compute on input before it reaches a pointer, such as a filter loop that averages neighbouring bytes of an overflowing buffer.

Tracking computation creates a problem that the second program in the interpreter shows. A switch statement compiled into a jump table reads an input value, limits it to the table's range and uses it to pick an entry. Here the input word is 6, `andi t0, a0, 12` turns it into a word offset (6 AND 12 is 4), `lw t1, 1024(t0)` reads the handler address from a table at 0x400, and `jalr` calls it. The program is correct: whatever the input, the offset is 0, 4, 8 or 12. The four policies in the interpreter disagree about it.

```text id="out-table"
table, suh1  : t0 = 4 tag 0, t1 = 0x240 tag 0; jump to 0x240
table, naive : t0 = 4 tag 1, t1 = 0x240 tag 1; ALARM jalr: target tag 1
table, suh2  : t0 = 4 tag 0, t1 = 0x240 tag 0; jump to 0x240
table, dri5cy: t0 = 4 tag 1; ALARM lw address tag 1
```

Policy 1 (`suh1`) does not track the `andi`, so the offset is authentic and the jump goes through. The `naive` policy tracks computation and load addresses with plain OR: the offset is tainted, the loaded handler address inherits the taint through the load-address dependency, and the jump raises a false alarm. Suh's Policy 2 avoids it with a special rule for operations whose result is bounded. An AND with a constant can only produce a few values and a comparison only two, so for AND, OR and compare the result is spurious only if *both* operands are spurious, and a constant operand counts as authentic. With that rule (`suh2`) the offset is authentic again.

Bounds checks written as a compare and a branch are harder, because the branch moves no data. Suh's Policy 2 handles them with a small binary annotation: before the program runs, a pass walks backwards from each conditional branch along the registers that feed it, and marks the loads that produced them with a *safety bit*. A spurious value read by a marked load is tagged authentic, because the program checks its bound before using it.

The published ASPLOS version settled on a single policy that tracks all four dependencies but treats pointer additions leniently (an add is spurious only if both operands are), and traps on spurious instructions, store addresses and jump targets.

**The D-RI5CY policy.** D-RI5CY is a DIFT version of RI5CY, a 4-stage in-order RV32 core of the PULPino microcontroller platform. It makes the policy programmable through two machine-mode CSRs. The *tag propagation register* (17 bits) holds a 2-bit mode for each of seven instruction classes (load/store, logical, comparison, shift, jump, branch, integer arithmetic) plus a 3-bit enable field for load/store. The modes are 00 to keep the old tag, 01 to set the tag if both inputs are tagged, 10 to set it if at least one is tagged, and 11 to clear it. The *tag check register* (22 bits) has a check field per class and an execute check for the PC. The policy the paper evaluates is:

| Class | Propagation | Check |
|---|---|---|
| Load/store | 10, source tag only | source and destination address |
| Logical, shift, integer arithmetic | 10 (OR) | none |
| Comparison | 00 (none) | both source operands |
| Jump | 10 (PC takes the target's tag) | none |
| Branch | 00 (none) | none |
| Execute | | PC tag |

It forbids spurious data as a load address, a store address or a PC. It catches the overflow of the previous section at the `jalr`, through the execute check on the PC. It also stops the jump-table program, one instruction earlier, at the load through the tainted offset: a correct program that indexes a table with input is refused. Palmiero et al. report no false alarms on the eight benchmark programs they tested with tagged inputs, so none of those programs used input as an address; a deployed policy must still handle programs that do.

**Implicit flows.** Branches do not propagate tags in Suh's design or in D-RI5CY, and D-RI5CY does not propagate comparisons either, because the literature found that propagating them causes many false alarms. The price is the third program in the interpreter:

```text id="out-implicit"
implicit, secret 1 (tag 1): t0 = 1, tag 0
implicit, secret 0 (tag 1): t0 = 0, tag 0
```

The code sets `t0` to 0 and, if the tagged register `a0` is not zero, sets it to 1. Afterwards `t0` equals the secret bit, but its tag is 0, because no instruction copied or computed it from `a0`; the information travelled through the choice of path. This is an **implicit flow**, and every policy in the interpreter misses it. For integrity it means an attacker can launder input through a branch. For confidentiality, where the tag marks a secret, it means a secret can leak through a branch without any tagged value leaving.

The same gap explains why DIFT that checks only control transfers misses the [login-flag overwrite](/data-flow-integrity#flag-overwrite) of the previous chapter. The overflow copies input into `authenticated`, so the flag is tagged, but the flag is only ever used as a branch condition, and a branch is not a sink. The program takes the "authenticated" path with no tagged value reaching the PC. Under the D-RI5CY policy, a compiler that tested the flag with `slt` instead of `bnez` would trip the comparison check; with `bnez`, nothing is checked.

<Quiz id="q3" />

<Quiz id="q4" />

## Where the tags live and what they cost {#cost}

A DIFT core needs tag bits for every register, the PC and memory, and a little logic per pipeline stage to compute and check them. The logic is small and runs in parallel with the data path, so the main cost is the memory for tags.

**D-RI5CY.** Besides the one-bit register and PC tags, data memory gets one tag bit per byte, the smallest unit RISC-V can address, so a 32-bit word carries 4 tag bits and the data bus grows from 32 to 36 bits. Four tag bits per 32 data bits is $4/32 = 12.5\%$ of extra storage: the 32 KiB data RAM needs a 4 KiB tag RAM, 36 KiB in all. The instruction RAM is not tagged, because the program is loaded from flash and then only read. Four new instructions set tags: `p.set` for a register and `p.spsb`, `p.spsh`, `p.spsw` for a memory byte, half-word or word. On a ZedBoard FPGA the extra logic raised LUT use by at most 0.82%, and there was no cycle penalty, because the tags move through the pipeline beside the instruction.

D-RI5CY was tested against the Wilander and Kamkar suite of 20 buffer-overflow attacks. Ten were detected. Three target the base pointer, which RISC-V does not use to find the return address, so they cannot work there; D-RI5CY raised no false alarm on them. Seven use `longjmp` buffers and could not be ported to the toolchain. Two format-string attacks were also stopped.

**Suh's multi-granularity tags.** On a general-purpose machine 12.5% of all memory is too much, and most memory never holds spurious data. Suh et al. keep two bits per page in the page table that say how that page is tagged:

| Bits | Meaning | Tags for a 4 KiB page |
|---|---|---|
| 00 | whole page authentic | none |
| 01 | one tag per 8-byte quadword | 512 bits (64 bytes) |
| 10 | one tag per byte | 4096 bits (512 bytes) |
| 11 | whole page spurious | none |

A fresh page starts as 00. The first store of a spurious value into it traps, and the operating system allocates tags at quadword or byte granularity, depending on the size of that store. Tags live in separate tag caches with their own TLB, so the data caches keep their latency. With Policy 1, which creates little spurious data, the memo's simulations of 17 SPEC CPU2000 programs found 95.78% of pages needing no tag storage, an average memory overhead of 0.26% and an average slowdown of 0.02%, with no false alarms. Policy 2 taints much more data, and the averages rose to 4.5% memory and 0.8% slowdown. The single policy of the ASPLOS paper, simulated on 20 SPEC CPU2000 programs, needed 1.44% tag space and slowed them by 1.1% on average.

The two designs show the [general rule for tag memory](/data-flow-integrity#wider-tags): the overhead is the number of tag bits divided by the number of data bits each tag covers. One bit per byte costs 12.5%, one bit per 8-byte word costs $1/64 = 1.5625\%$, which is the 1.6% Suh et al. quote for quadword tags, and wider tags cost proportionally more.

> [!DEEPER] Going deeper
>
> The tag logic is itself a target. Pensec, Lapôtre and Gogniat simulated fault injection into the D-RI5CY DIFT logic (SensorsS&P 2023): 74 of 3318 simulated faults, or 2.23%, defeated the protection, mostly bit flips at various places and times. A follow-up by Pensec, Regazzoni, Lapôtre and Gogniat (ISVLSI 2024) protects the DIFT-related registers with parity or a Hamming code, and reports 100% detection and correction with the Hamming code for 10.6% extra area. A single flipped tag bit can let spurious data through unchecked, so the tag logic needs protection of its own; the [fault-injection part](/fault-models) of the series returns to this.

<Quiz id="q5" />

## Tracking at the gate level: GLIFT {#glift}

DIFT in a processor tracks flows that the designer thought of: the rules in Figure 2 are written per instruction. A processor has other ways for information to move, such as the PC itself, the timing of a cache, or a register that is written only on some paths. Tiwari, Wassel, Mazloom, Mysore, Chong and Sherwood asked what it would take to track every flow (ASPLOS 2009). Their answer was to go down to logic gates, where every flow, explicit or implicit, is a signal on a wire. This is **gate level information flow tracking**, GLIFT.

Every bit of state gets a shadow bit, and every logic gate gets a small *shadow* circuit that computes the taint of its output. The question for a 2-input AND gate with inputs $a$, $b$ and taints $a_t$, $b_t$ is when the output is tainted. The rule used so far, OR the input taints, is safe but too coarse. If $a$ is authentic and equal to 0, the output is 0 whatever $b$ is, so a tainted $b$ has no influence on it. GLIFT uses the precise rule:

> [!DEFINITION] Precise taint
> An output is tainted if and only if changing the values of the tainted inputs alone, with the authentic inputs fixed, can change the output.

The rule can be applied by brute force: for each row of the truth table, try every value of the tainted inputs and see whether the output moves.

```python id="glift-precise"
def precise(f, x, xt):
    """1 if some setting of the tainted inputs changes f's output."""
    free = [i for i, t in enumerate(xt) if t]
    for alt in product((0, 1), repeat=len(free)):
        y = list(x)
        for i, bit in zip(free, alt):
            y[i] = bit
        if f(*y) != f(*x):
            return 1
    return 0
```

The shadow table of the AND gate has 16 rows, one for each value of $a$, $b$, $a_t$ and $b_t$:

```text id="out-glift"
 a b at bt | o | OR rule  GLIFT
 0 0  0  0 | 0 |    0       0
 0 0  0  1 | 0 |    1       0
 0 0  1  0 | 0 |    1       0
 0 0  1  1 | 0 |    1       1
 0 1  0  0 | 0 |    0       0
 0 1  0  1 | 0 |    1       0
 0 1  1  0 | 0 |    1       1
 0 1  1  1 | 0 |    1       1
 1 0  0  0 | 0 |    0       0
 1 0  0  1 | 0 |    1       1
 1 0  1  0 | 0 |    1       0
 1 0  1  1 | 0 |    1       1
 1 1  0  0 | 1 |    0       0
 1 1  0  1 | 1 |    1       1
 1 1  1  0 | 1 |    1       1
 1 1  1  1 | 1 |    1       1
AND: tainted rows, OR rule 12 of 16, GLIFT 8 of 16
AND: minimised formula matches in all 16 rows: True
OR: tainted rows, OR rule 12 of 16, GLIFT 8 of 16
OR: minimised formula matches in all 16 rows: True
XOR: tainted rows, OR rule 12 of 16, GLIFT 12 of 16
MUX: tainted rows, OR rule 56 of 64, composed 46, precise 44
MUX: composed but not precise when (a, b, s, at, bt, st) = (1, 1, 0, 0, 0, 1) (1, 1, 1, 0, 0, 1)
```


<details><summary>Full program</summary>

```python title="glift.py"
"""Gate-level information flow tracking (GLIFT) shadow tables, computed exhaustively.

An output is tainted when changing the values of the tainted inputs alone can change it
(the precise rule of Tiwari et al.). The program compares that rule with the conservative
rule (taint the output if any input is tainted) for AND, OR and XOR, checks the minimised
shadow formulas, and composes a 2-input multiplexer from shadow AND and OR cells.
"""
from itertools import product


def precise(f, x, xt):
    """1 if some setting of the tainted inputs changes f's output."""
    free = [i for i, t in enumerate(xt) if t]
    for alt in product((0, 1), repeat=len(free)):
        y = list(x)
        for i, bit in zip(free, alt):
            y[i] = bit
        if f(*y) != f(*x):
            return 1
    return 0


AND = lambda a, b: a & b
OR = lambda a, b: a | b
XOR = lambda a, b: a ^ b
ROWS = list(product((0, 1), repeat=4))       # (a, b, at, bt), 16 rows

print(' a b at bt | o | OR rule  GLIFT')
for a, b, at, bt in ROWS:
    o, conservative = AND(a, b), at | bt
    print(f' {a} {b}  {at}  {bt} | {o} |    {conservative}       {precise(AND, (a, b), (at, bt))}')

FORMULA = {'AND': lambda a, b, at, bt: (a & bt) | (b & at) | (at & bt),
           'OR': lambda a, b, at, bt: ((1 - a) & bt) | ((1 - b) & at) | (at & bt)}
for name, f in (('AND', AND), ('OR', OR), ('XOR', XOR)):
    g = [precise(f, (a, b), (at, bt)) for a, b, at, bt in ROWS]
    cons = sum(at | bt for _, _, at, bt in ROWS)
    print(f'{name}: tainted rows, OR rule {cons} of 16, GLIFT {sum(g)} of 16')
    if name in FORMULA:
        ok = all(FORMULA[name](*r) == gi for r, gi in zip(ROWS, g))
        print(f'{name}: minimised formula matches in all 16 rows: {ok}')


# A 2-input multiplexer o = s ? b : a, built as (a AND NOT s) OR (b AND s)
def mux(a, b, s):
    return (a & (1 - s)) | (b & s)


def composed(a, b, s, at, bt, st):
    # shadow NOT passes the taint; shadow AND and OR use the minimised formulas
    u, ut = a & (1 - s), FORMULA['AND'](a, 1 - s, at, st)
    v, vt = b & s, FORMULA['AND'](b, s, bt, st)
    return FORMULA['OR'](u, v, ut, vt)


MROWS = list(product((0, 1), repeat=6))     # (a, b, s, at, bt, st), 64 rows
cons = sum(at | bt | st for *_, at, bt, st in MROWS)
comp = sum(composed(*r) for r in MROWS)
prec = sum(precise(mux, r[:3], r[3:]) for r in MROWS)
over = [r for r in MROWS if composed(*r) and not precise(mux, r[:3], r[3:])]
print(f'MUX: tainted rows, OR rule {cons} of 64, composed {comp}, precise {prec}')
print('MUX: composed but not precise when (a, b, s, at, bt, st) =', *over)
```

</details>

The OR rule taints 12 rows and the precise rule 8. The four rows where they differ are the ones where one input is tainted and the other is an authentic 0, which forces the output. Minimised, the shadow logic of the AND gate is

$$
o_t = (a \wedge b_t) \vee (b \wedge a_t) \vee (a_t \wedge b_t),
$$

which reads: the output is tainted if a tainted $b$ meets $a = 1$, if a tainted $a$ meets $b = 1$, or if both are tainted. The OR gate is the mirror image, with $\bar a$ and $\bar b$ in place of $a$ and $b$, because an authentic 1 forces the output of an OR. For XOR the two rules agree on all 16 rows: flipping any input of an XOR always flips its output, so any tainted input taints it.

![Top: the conservative shadow of an AND gate, a single OR gate whose inputs are the taints at and bt, giving ot. Bottom: the precise GLIFT shadow logic, three AND gates computing a and bt, b and at, at and bt, feeding a three-input OR gate that gives ot. An example below: with a = 0 authentic and b tainted, the conservative rule gives ot = 1 and the GLIFT rule gives ot = 0, because the output is always 0.](figures/glift-and.svg)

*Figure 3. Shadow logic for one AND gate. The precise version uses the values of the inputs as well as their taints.*

The precision has a practical consequence. Tiwari et al. give the example of a 1-bit counter with a reset. Under the OR rule, once the counter is tainted its feedback loop keeps it tainted forever, because its next value always depends on its current one. Under the precise rule, an authentic reset forces the counter to an authentic 0, and the taint is gone. Without that, every register in a processor would eventually be tainted and the tracking would say nothing.

**Composition.** A whole processor cannot be handled as one truth table: their prototype has 769 state bits, so the table would have about $2^{769}$ rows. GLIFT builds the shadow of a large circuit by wiring together the shadows of its logic gates as the logic gates are wired. The last two lines of the output test this on a 2-input multiplexer built as $(a \wedge \bar s) \vee (b \wedge s)$. Composition taints 46 of the 64 rows and the precise rule 44. The two extra rows are those with $a = b = 1$ and a tainted select: the output is 1 whichever input is selected, but the shadow OR sees two tainted inputs and cannot know that one of them is always 1, which forces its output. Composition is sound, since it never misses a flow, but it can be slightly conservative.

**Implicit flows become explicit.** At the gate level a branch is a multiplexer that picks the next PC, and a tainted condition taints the PC through its select input. From then on every instruction is fetched under a tainted PC, so everything it writes is tainted. The flow the processor-level DIFT missed is now tracked, but too much is tracked with it. Tiwari et al. therefore designed an instruction set around the problem: conditional execution through predication (an untrusted predicate taints only the registers that the predicated instruction might write), loops with a fixed count, and loads and stores that use only immediate or loop-relative addresses. Their FPGA prototype tracked every bit of state; the tracking logic raised its area by about 70%, to about 1700 ALUTs, and lowered its clock from 131 MHz to 129 MHz.

<Quiz id="q6" />

## From logic gates to cells: CellIFT {#cellift}

GLIFT works on a gate netlist. That makes it complete, since there are only a few kinds of logic gates, but expensive. Synthesis breaks every adder and comparator into many gates, each gets its own shadow, and a simulator must then evaluate the design gate by gate. The other extreme, adding taint logic directly to the hardware description language, is fast but must handle every language construct, which makes completeness hard.

Solt, Gras and Razavi chose the level in between (USENIX Security 2022). Synthesis tools such as Yosys represent a design as **cells**: adders, shifters, comparators, multiplexers, logic operations and flip-flops, each parameterised by width. There are few cell types, and each one keeps its meaning, so a precise shadow can be designed once per type. CellIFT is a Yosys pass that replaces each cell with the cell plus its shadow, using the same precise rule as GLIFT.

For an adder, the precise rule has a short form. Compute the sum twice, once with every tainted input bit set to 0 and once with every tainted input bit set to 1, and compare. An output bit that differs between the two sums can be moved by the tainted bits; so can any output bit whose own input bits are tainted. The rule works because a carry can only grow when input bits change from 0 to 1, so the two extreme settings show every carry the tainted bits can change.

```python id="cell-add"
def cell_add_taint(a, b, at, bt):
    low = ((a & ~at) + (b & ~bt)) & MASK          # tainted bits all 0
    high = ((a | at) + (b | bt)) & MASK           # tainted bits all 1
    return (low ^ high) | at | bt
```

The program compares this rule with the brute-force definition for every pair of 4-bit operands and every pair of taint masks, and then applies it to two examples in which only bit 0 of A is tainted:

```text id="out-cellift"
4-bit adder: CellIFT rule equals the precise rule in 65536 of 65536 cases
tainted output bits over all cases: precise 228480, word rule 261120
0101 + 0010 = 0111, bit 0 of A tainted: output taint 0001
0111 + 0001 = 1000, bit 0 of A tainted: output taint 1111
```


<details><summary>Full program</summary>

```python title="cellift.py"
"""Cell-level IFT for a 4-bit adder: the CellIFT rule against the precise definition.

CellIFT's rule for an adder cell: add with every tainted bit set to 0, add again with every
tainted bit set to 1, XOR the two sums, and OR in the operand taints. The program checks that
this equals the precise rule (an output bit is tainted if changing tainted input bits alone can
change it) for every 4-bit input and taint pattern, and prints two worked examples.
"""
from itertools import product

W, MASK = 4, 0xF


def cell_add_taint(a, b, at, bt):
    low = ((a & ~at) + (b & ~bt)) & MASK          # tainted bits all 0
    high = ((a | at) + (b | bt)) & MASK           # tainted bits all 1
    return (low ^ high) | at | bt


def precise_add_taint(a, b, at, bt):
    taint, base = 0, (a + b) & MASK
    for x, y in product(range(16), repeat=2):
        if (x ^ a) & ~at & MASK or (y ^ b) & ~bt & MASK:
            continue                              # x, y may differ only in tainted bits
        taint |= ((x + y) & MASK) ^ base
    return taint


def word_taint(a, b, at, bt):                     # conservative: any taint taints every bit
    return MASK if at | bt else 0


cases = list(product(range(16), repeat=4))
same = sum(cell_add_taint(*c) == precise_add_taint(*c) for c in cases)
print(f'4-bit adder: CellIFT rule equals the precise rule in {same} of {len(cases)} cases')
bits = lambda f: sum(bin(f(*c)).count('1') for c in cases)
print(f'tainted output bits over all cases: precise {bits(precise_add_taint)}, '
      f'word rule {bits(word_taint)}')
for a, b in ((5, 2), (7, 1)):
    t = cell_add_taint(a, b, 0b0001, 0)
    print(f'{a:04b} + {b:04b} = {(a + b) & MASK:04b}, bit 0 of A tainted: '
          f'output taint {t:04b}')
```

</details>

The two examples have the same taint on the inputs and different taints on the outputs. In $5 + 2$, bit 0 of B is 0, so no carry can leave bit 0 and only bit 0 of the sum is tainted. In $7 + 1$, a carry out of bit 0 would ripple through bits 1 to 3, so all four output bits are tainted. A word-level rule taints all four bits in both cases. Precision of this kind is what keeps the taint from spreading through a whole processor within a few cycles.

The CellIFT pass supports 181 Yosys cell types, many of them variants of flip-flops, and every one of the 22 combinational cell types that appeared in the authors' designs; most have precise shadows, while multipliers, left shifts and shifts by a signed amount use cheaper rules that may over-taint. The authors instrumented five RISC-V designs: the Ibex, Ariane, Rocket and BOOM cores and the PULPissimo system-on-chip. Their re-implementation of GLIFT failed to instrument and simulate two of the five, and on Ibex, instrumenting at the gate level needed 72 times as many elements as the original design. Simulated with Verilator, the CellIFT designs ran 21 to 61 times faster than the earlier approaches, without losing precision.

<Quiz id="q7" />

## IFT as a verification tool {#verification}

Run-time DIFT protects a program on a finished chip. Information-flow tracking in RTL simulation answers a different question for a chip that does not yet exist: can information from here ever reach there? The designer chooses the sources and sinks, runs test programs on the instrumented design, and looks at which signals end up tainted.

![A flow from top to bottom. Yosys synthesises the RTL design into cells, and the CellIFT pass adds a shadow cell beside every cell. Verilator simulates the instrumented design, driven by a test program on one side and a taint policy on the other, which names sources (a secret, a privileged page) and sinks (the PC, the cache, output ports). The simulation gives the tainted signals cycle by cycle, and a taint that reaches a sink is a flow for an engineer to investigate.](figures/ift-verification-flow.svg)

*Figure 4. Information-flow tracking as a verification flow. The same shadow logic that would be a defence in silicon is here a measuring instrument in simulation.*

Policies come in two kinds. A **confidentiality** policy taints a secret and asks whether it reaches something an untrusted party can observe. An **integrity** policy taints what an untrusted party controls and asks whether it reaches something sensitive. Solt et al. used both on their designs:

- **Leakage sources.** Tainting the data of one load shows, cycle by cycle, which buffers, register files and units come to hold it. Every component that ever holds a tainted bit is a possible place for a side channel to read it.
- **[Meltdown](/meltdown-and-fault-based-transients)-type flows.** They tainted a supervisor page and had unprivileged code load from it. On Ariane no signal became tainted, so the faulting load never delivered the data. On BOOM the data reached the cache's load buffer or the physical register file, depending on whether it was already cached. A second load that used the secret as its address spread no taint into the cache, which shows that in this case the leak left no change that a cache covert channel could observe.
- **Spectre-type flows.** In a [bounds-check-bypass](/spectre-bounds-check-bypass) experiment on BOOM, the tainted secret reached microarchitectural state only when the mispredicted branch was made slow to resolve, which widens the speculation window. No cache attack had to be written to see the leak.
- **Design flaws.** On the PULPissimo design from the Hack@DAC 2018 contest, simple policies exposed several of the inserted bugs. Storing tainted data just below and just above each address-map boundary showed which peripherals answered outside their range, and tainting all state before a reset showed which registers the reset failed to clear.

The method has limits that a verification engineer must state. It is dynamic, so it sees only the flows that the test programs exercise; a flow that needs an input nobody simulated is not found. It reports flows, and a person must still decide whether an attacker can observe a tainted signal. Some bugs, such as a hard-coded wrong parameter, involve no flow at all. The [chapter on verifying hardware security](/hardware-security-verification#methods) sets IFT beside assertions, formal properties and fuzzing.

DIFT as a defence and IFT as a verification tool share the tag-and-propagate mechanism and differ in everything around it:

| | DIFT defence | IFT in verification |
|---|---|---|
| When | run time, on the chip | before tape-out |
| Tracks | registers and bytes | every signal |
| Must avoid | false alarms | tainting everything |
| At a sink | an exception | a report |
| Cost | area, tag memory | simulation time |

Asked "why not ship GLIFT logic in every chip?", the answer is in the last row: tracking every bit at the gate level added about 70% to the GLIFT prototype's logic, while a verification run pays its cost once, in simulation, and ships nothing.

<Quiz id="q8" />

## A last exercise {#exercise}

The overflow in Figure 1 copied 16 bytes. Suppose the attacker sends 13 bytes instead and the copy loop moves one byte at a time (`lb` and `sb` instead of `lw` and `sw`), carrying each byte's tag, so that only byte 0x200c of the saved return address is overwritten. Does D-RI5CY still raise the exception, and at which instruction?

> [!SOLUTION] Show solution
>
> 1. The bytes at 0x2000 to 0x200c are written by the copy and tagged 1; the bytes at 0x200d to 0x200f keep their old values and tag 0.
> 2. `lw ra, 12(sp)` reads 0x200c to 0x200f and combines the four byte tags with OR:
>
>    $$
>    1 \vee 0 \vee 0 \vee 0 = 1.
>    $$
>
> 3. So `ra` has tag 1, and `jalr` gives the PC tag 1. The execute check raises the exception at `jalr`, before the PC takes the corrupted value. One spurious byte is enough, which is exactly why a word load combines its byte tags with OR.

The [next chapter](/control-flow-attestation) turns from stopping a hijack inside the device to [proving to someone outside it](/control-flow-attestation#protocol) which path the code took.

## Sources {#sources}

- G. E. Suh, J. W. Lee, D. Zhang and S. Devadas, "Secure program execution via dynamic information flow tracking", ASPLOS 2004.
- G. E. Suh, J. W. Lee and S. Devadas, "Secure program execution via dynamic information flow tracking", MIT CSAIL CSG Memo 467, 2003, the earlier technical memo with Policy 1 and Policy 2.
- C. Palmiero, G. Di Guglielmo, L. Lavagno and L. P. Carloni, "Design and implementation of a dynamic information flow tracking architecture to secure a RISC-V core for IoT applications", IEEE HPEC 2018.
- M. Tiwari, H. M. G. Wassel, B. Mazloom, S. Mysore, F. T. Chong and T. Sherwood, "Complete information flow tracking from the gates up", ASPLOS 2009, the paper that introduced tracking at the gate level.
- F. Solt, B. Gras and K. Razavi, "CellIFT", USENIX Security 2022, the paper that introduced cell-level tracking in RTL.
- W. Pensec, V. Lapôtre and G. Gogniat, "Another break in the wall: harnessing fault injection attacks to penetrate software fortresses", SensorsS&P workshop 2023; W. Pensec, F. Regazzoni, V. Lapôtre and G. Gogniat, "Defending the citadel: fault injection attacks against dynamic information flow tracking and related countermeasures", ISVLSI 2024.
