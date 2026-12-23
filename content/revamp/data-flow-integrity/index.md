---
title: "Data-Flow Integrity in Software and Hardware: DFI and HDFI"
slug: "data-flow-integrity"
date: "2026-12-23"
updated: "2026-12-23"
description: "Control-flow integrity checks where a program jumps; data-flow integrity checks who last wrote every value a program reads. This chapter works through Castro, Costa and Harris's DFI from reaching definitions to the runtime definitions table, then HDFI's one-bit memory tags on RISC-V and the wider-tag designs that followed, with their costs."
tags: [hardware-security, data-flow-integrity, dfi, hdfi, reaching-definitions, memory-tagging, non-control-data-attacks, risc-v]
series: "Hardware Security"
series_order: 67
teaches: [hws-dfi-reaching-definitions, hws-dfi-runtime-check, hws-hdfi-tagged-memory]
mentions: [hws-non-control-data-attacks, hws-data-oriented-programming-concept, hws-cfg-and-cfi, hws-shadow-stack-concept, hws-memory-tagging-model, hws-dma-attack]
prerequisites: [hardware-cfi-monitors]
merged_from: []
---

Control-flow integrity asks at every indirect jump whether the target is allowed. Many attacks give it nothing to object to: they overwrite a flag, a length or a user id, and the program's own legal branches do the damage. Data-flow integrity, or DFI, asks a different question at every read: was this value last written by an instruction that is allowed to write it?

This chapter computes the allowed writers of every read with the compiler analysis called reaching definitions, runs the check with a runtime table on a 10-line program, and then moves the idea into hardware with HDFI, which gives every 64-bit word a one-bit tag set by the store that last wrote it.

**Prerequisites:** [hardware CFI monitors](/hardware-cfi-monitors#comparison) and the [CFG view of control-flow integrity](/control-flow-integrity-principles#cfg), and [non-control-data attacks](/data-oriented-attacks-and-information-leaks), which this chapter recaps in one paragraph. Buffer overflows in C are assumed from [secure coding in C](/secure-coding-in-c).

## A flag that no CFG can protect {#flag-overwrite}

The running example is the login loop that Castro, Costa and Harris used to introduce DFI, inspired by an old SSH vulnerability, with a limit of three tries added. The numbers at the right are line numbers.

```c id="login-lines"
    int authenticated = 0;                    // 1
    int tries = 0;                            // 2
    char packet[16] = {0};                    // 3
    while (!authenticated && tries < 3) {     // 4
        read_packet(packet);                  // 5
        tries = tries + 1;                    // 6
        if (check(packet))                    // 7
            authenticated = 1;                // 8
    }                                         // 9
    if (authenticated) process(packet);       // 10
```

The bug is in `read_packet`: it copies a whole packet from the network into the 16-byte buffer without checking the length. Suppose the compiler places `packet` at address 0x1000, `authenticated` right after it at 0x1010 and `tries` at 0x1014; a 17-byte packet whose last byte is 1 fills the buffer and writes 1 into the lowest byte of `authenticated`. The loop test at line 4 then reads a non-zero flag, the loop ends, and line 10 processes a packet that never passed `check`.

Every jump the attack took is one a normal login also takes, so a CFI policy with a perfect control-flow graph accepts all of them, the [limit of CFI](/control-flow-integrity-principles#limits) seen earlier. This is a non-control-data attack; the [data-oriented attacks chapter](/data-oriented-attacks-and-information-leaks) shows how far such attacks go. What changed is where a value came from. In a correct run, the value of `authenticated` that line 4 reads was written by line 1 or by line 8. In the attack it was written by the copy inside line 5. DFI turns this observation into a check.

<Quiz id="q1" />

## Reaching definitions: who may write what a read sees {#reaching-definitions}

DFI borrows its vocabulary from compilers. An instruction that writes a location **defines** it, and one that reads it **uses** it. A definition **reaches** a use if some path through the control-flow graph leads from the definition to the use without another definition overwriting the location. The definitions that can reach a use are the instructions allowed to have written the value it reads.

> [!DEFINITION] Data-flow integrity
> Every use has a set of allowed definitions computed before the program runs. A run has data-flow integrity if, whenever a value is read, the instruction that last wrote it belongs to the allowed set of that read.

Compilers compute reaching definitions iteratively. For each statement $n$, $\mathrm{gen}(n)$ holds the definitions made at $n$ and $\mathrm{kill}(n)$ every other definition of a variable that $n$ overwrites completely. Then:

$$
\begin{aligned}
\mathrm{IN}(n) &= \bigcup_{p \in \mathrm{pred}(n)} \mathrm{OUT}(p)\\
\mathrm{OUT}(n) &= \mathrm{gen}(n) \cup \bigl(\mathrm{IN}(n) \setminus \mathrm{kill}(n)\bigr)
\end{aligned}
$$

Start with every set empty and apply the equations to every statement, round after round, until a round changes nothing. The sets only grow and are bounded, so the iteration stops at the smallest solution.

![The login loop as a control-flow graph. Ten boxes, one per line, with a back edge from line 9 to the loop test at line 4 and an exit edge from line 4 to line 10. Definitions are marked on lines 1, 2, 3, 5, 6 and 8. Beside each use, its reaching set: line 4 reads authenticated with allowed writers 1 and 8 and tries with allowed writers 2 and 6; line 6 reads tries with 2 and 6; line 7 reads packet with 3 and 5; line 10 reads authenticated with 1 and 8 and packet with 3 and 5.](figures/reaching-defs.svg)

*Figure 1. The login loop's control-flow graph with the reaching set of every use. The back edge from line 9 carries the definitions made inside the loop back to the loop test.*

In the login loop, line 8 kills line 1's definition of `authenticated`, yet both reach line 4: line 1's along the entry edge, line 8's along the back edge. Both also reach line 10, because the loop can end with the flag still 0 after three wrong packets. Arrays need one more rule. The analysis treats an array as one variable, and a write to it may change only some elements, so an array write kills nothing; the definitions at lines 3 and 5 both reach lines 7 and 10. The first program enters each line as the variables it defines and uses and its successors, and iterates the two equations:

```python id="rd-core"
def gen(n):
    return {(n, v) for v in PROGRAM[n][0]}


def kill(n):
    strong = PROGRAM[n][0] - ARRAYS
    return {(m, v) for (m, v) in DEFS if v in strong and m != n}


def reaching():
    """IN = union of predecessors' OUT; OUT = gen | (IN - kill); repeat until stable"""
    IN = {n: set() for n in PROGRAM}
    OUT = {n: set() for n in PROGRAM}
    rounds, changed = 0, True
    while changed:
        rounds, changed = rounds + 1, False
        for n in PROGRAM:
            IN[n] = set().union(*(OUT[p] for p in PREDS[n]))
            new = gen(n) | (IN[n] - kill(n))
            if new != OUT[n]:
                OUT[n], changed = new, True
    return IN, rounds
```

It prints the allowed writers of every use, then groups definitions that reach the same uses (used in the [optimizations section](#optimizations)):

```text id="rd-out"
fixed point after 3 rounds
line  4 reads auth  : allowed writers {1, 8}
line  4 reads tries : allowed writers {2, 6}
line  6 reads tries : allowed writers {2, 6}
line  7 reads packet: allowed writers {3, 5}
line 10 reads auth  : allowed writers {1, 8}
line 10 reads packet: allowed writers {3, 5}
identifier 1: definitions at lines 1, 8 (auth)
identifier 2: definitions at lines 2, 6 (tries)
identifier 3: definitions at lines 3, 5 (packet)
```

The loop costs extra rounds: the first carries the definitions of lines 6 and 8 to line 9, the second carries them over the back edge, and the third changes nothing.

<details><summary>Full program</summary>

```python title="rd.py"
"""Reaching definitions for the chapter's 10-line login loop, by the iterative data-flow algorithm."""

# line: (variables defined, variables used, successor lines); line 9 is the loop's closing brace
PROGRAM = {
    1: ({"auth"}, set(), [2]),                # int authenticated = 0;
    2: ({"tries"}, set(), [3]),               # int tries = 0;
    3: ({"packet"}, set(), [4]),              # char packet[16] = {0};
    4: (set(), {"auth", "tries"}, [5, 10]),   # while (!authenticated && tries < 3) {
    5: ({"packet"}, set(), [6]),              #   read_packet(packet);
    6: ({"tries"}, {"tries"}, [7]),           #   tries = tries + 1;
    7: (set(), {"packet"}, [8, 9]),           #   if (check(packet))
    8: ({"auth"}, set(), [9]),                #     authenticated = 1;
    9: (set(), set(), [4]),                   # }
    10: (set(), {"auth", "packet"}, []),      # if (authenticated) process(packet);
}
ARRAYS = {"packet"}   # a write to an array may touch only some elements, so it kills nothing

DEFS = [(n, v) for n, (d, _, _) in PROGRAM.items() for v in sorted(d)]
PREDS = {n: [p for p, (_, _, s) in PROGRAM.items() if n in s] for n in PROGRAM}


def gen(n):
    return {(n, v) for v in PROGRAM[n][0]}


def kill(n):
    strong = PROGRAM[n][0] - ARRAYS
    return {(m, v) for (m, v) in DEFS if v in strong and m != n}


def reaching():
    """IN = union of predecessors' OUT; OUT = gen | (IN - kill); repeat until stable"""
    IN = {n: set() for n in PROGRAM}
    OUT = {n: set() for n in PROGRAM}
    rounds, changed = 0, True
    while changed:
        rounds, changed = rounds + 1, False
        for n in PROGRAM:
            IN[n] = set().union(*(OUT[p] for p in PREDS[n]))
            new = gen(n) | (IN[n] - kill(n))
            if new != OUT[n]:
                OUT[n], changed = new, True
    return IN, rounds


def allowed_sets():
    """(line, variable) of every use -> the lines whose definitions may reach it"""
    IN, _ = reaching()
    return {(n, v): sorted(m for (m, w) in IN[n] if w == v)
            for n, (_, uses, _) in PROGRAM.items() for v in sorted(uses)}


def classes():
    """definitions with exactly the same uses share one identifier (Castro's renaming)"""
    reach = {d: frozenset(u for u, s in allowed_sets().items() if d[0] in s and u[1] == d[1]) for d in DEFS}
    groups = {}
    for d in DEFS:
        groups.setdefault(reach[d], []).append(d)
    return list(groups.values())


if __name__ == "__main__":
    _, rounds = reaching()
    print(f"fixed point after {rounds} rounds")
    for (n, v), s in allowed_sets().items():
        print(f"line {n:2} reads {v:6}: allowed writers {{{', '.join(map(str, s))}}}")
    for i, group in enumerate(classes(), start=1):
        print(f"identifier {i}: definitions at lines {', '.join(str(n) for n, _ in group)} ({group[0][1]})")
```

</details>

**Conservative, so no false alarms.** The analysis assumes every edge can be taken, so a set may contain a definition no real run delivers. Castro's original loop had no `tries` and could only end with the flag set, so only line 8 really reaches the final test, yet the analysis reports lines 1 and 8. What DFI needs is the other direction: every definition that can reach a use in a correct run must be in its set. An extra member can only hide an attack (a false negative); a missing one would raise an alarm on a correct run (a false positive), and nobody deploys a defence that breaks working programs.

**The assumption attacks violate.** Like every optimizing compiler, the analysis assumes that a write through `packet` stays inside `packet`. An overflow breaks exactly that assumption, and DFI turns it into a check.

> [!DEEPER] Going deeper
> A real program reads and writes through pointers, so the analysis must know what each pointer may point to. Castro's implementation combined two analyses on the compiler's intermediate code. Inside a function, for local variables whose address never escapes, it used a flow-sensitive analysis on static single-assignment form, which is precise. For everything else it ran Andersen's points-to analysis over the whole program: every assignment `p = q` adds the constraint that the targets of `p` include the targets of `q`, and the constraints are solved to a fixed point. The reaching set of a use of a variable is then the identifiers of all writes to that variable plus all writes through pointers that may point to it. This interprocedural analysis is flow-insensitive, context-insensitive and field-insensitive (it does not tell the fields of a structure apart), so it scales to large programs at the price of larger sets. Temporaries that the compiler keeps in registers need no instrumentation at all, because an attacker who cannot redirect control flow cannot overwrite a register.

<Quiz id="q2" />

## The runtime definitions table {#runtime-check}

At run time the program must know which instruction last wrote each location. DFI keeps this in the **runtime definitions table** (RDT), one entry per memory word holding the identifier of its last writer, and the compiler inserts two operations:

- **SETDEF** before every write: store the writing instruction's identifier into the RDT entries of the words it writes.
- **CHECKDEF** before every read: fetch the RDT entry of the word being read and check that the identifier is in the read's allowed set. If it is not, raise an exception.

In the login loop, line 8 becomes "set the RDT entry of `authenticated` to 8, then store 1", and lines 4 and 10 each begin with "check that the RDT entry of `authenticated` is 1 or 8".

![Memory on the left: four words of packet at 0x1000 to 0x100C, authenticated at 0x1010 and tries at 0x1014, and the RDT on the right holds one identifier per word. At the start the packet words hold 3, authenticated holds 1 and tries holds 2. After the 17-byte packet, the copy at line 5 has written the packet words and the first byte of authenticated, so all five of those entries read 5, and the increment at line 6 has set the entry of tries to 6. The check at line 4 finds 5 for authenticated, which is not in the allowed set 1 and 8, and raises an exception.](figures/rdt.svg)

*Figure 2. The RDT records the last writer of each word. The overflow at line 5 writes its own identifier into the entry of `authenticated`, and the next read of the flag finds a writer outside its allowed set.*

The second program models this, with the RDT as a dictionary from word address to the line that last wrote it:

```python id="dfi-core"
    def store(self, addr, data, line):  # SETDEF: record the writer
        for i, b in enumerate(data):
            self.mem[addr - BASE + i] = b
            self.rdt[(addr + i) & ~3] = line

    def load(self, var, line):          # CHECKDEF: check the writer
        a = ADDR[var]
        for w in range(a, a + SIZE[var], 4):
            writer = self.rdt.get(w)
            if self.dfi and writer not in ALLOWED[(line, var)]:
                ok = ", ".join(map(str, ALLOWED[(line, var)]))
                raise DFIViolation(f"line {line} reads {var}: "
                                   f"last writer {writer}, allowed {{{ok}}}")
        return bytes(self.mem[a - BASE:a - BASE + SIZE[var]])
```

It runs the loop three ways, with the check off and on: a wrong guess then the right password, three wrong packets, and one 17-byte packet.

```text id="dfi-out"
correct password DFI off: processed b'letmein'
correct password DFI on : processed b'letmein'
three wrong      DFI off: rejected
three wrong      DFI on : rejected
overflow         DFI off: processed b'AAAAAAAAAAAAAAAA'
overflow         DFI on : DFI exception: line 4 reads auth: last writer 5, allowed {1, 8}
```

The correct runs behave identically with the check on: every read finds an allowed writer. In the attack, the copy at line 5 wrote its identifier into the entry of `authenticated` along with the byte, so the loop test finds 5, which is not in $\{1, 8\}$, and the program stops before `process`. DFI detects the corruption at the next read of the value; the bad write has already happened.

<details><summary>Full program</summary>

```python title="dfi.py"
"""Runtime DFI for the 10-line login loop: a runtime definitions table (RDT) checked at every read."""
from rd import allowed_sets

BASE = 0x1000                                   # packet[16] at 0x1000, authenticated at 0x1010, tries at 0x1014
ADDR = {"packet": BASE, "auth": BASE + 16, "tries": BASE + 20}
SIZE = {"packet": 16, "auth": 4, "tries": 4}
ALLOWED = allowed_sets()


class DFIViolation(Exception):
    pass


class Machine:
    def __init__(self, dfi):
        self.mem, self.rdt, self.dfi = bytearray(24), {}, dfi

    def store(self, addr, data, line):  # SETDEF: record the writer
        for i, b in enumerate(data):
            self.mem[addr - BASE + i] = b
            self.rdt[(addr + i) & ~3] = line

    def load(self, var, line):          # CHECKDEF: check the writer
        a = ADDR[var]
        for w in range(a, a + SIZE[var], 4):
            writer = self.rdt.get(w)
            if self.dfi and writer not in ALLOWED[(line, var)]:
                ok = ", ".join(map(str, ALLOWED[(line, var)]))
                raise DFIViolation(f"line {line} reads {var}: "
                                   f"last writer {writer}, allowed {{{ok}}}")
        return bytes(self.mem[a - BASE:a - BASE + SIZE[var]])


def run(packets, dfi):
    m, inbox = Machine(dfi), list(packets)
    num = lambda var, line: int.from_bytes(m.load(var, line), "little")
    m.store(ADDR["auth"], (0).to_bytes(4, "little"), 1)
    m.store(ADDR["tries"], (0).to_bytes(4, "little"), 2)
    m.store(ADDR["packet"], bytes(16), 3)
    try:
        while not num("auth", 4) and num("tries", 4) < 3:
            m.store(ADDR["packet"], inbox.pop(0), 5)                    # no length check: the bug
            m.store(ADDR["tries"], (num("tries", 6) + 1).to_bytes(4, "little"), 6)
            if m.load("packet", 7).startswith(b"letmein"):
                m.store(ADDR["auth"], (1).to_bytes(4, "little"), 8)
        if num("auth", 10):
            return f"processed {m.load('packet', 10).rstrip(bytes(1))!r}"
        return "rejected"
    except DFIViolation as e:
        return f"DFI exception: {e}"


if __name__ == "__main__":
    login = [b"guess", b"letmein"]
    attack = [b"A" * 16 + b"\x01"]              # 17 bytes into a 16-byte buffer
    for name, packets in (("correct password", login), ("three wrong", [b"x"] * 3), ("overflow", attack)):
        for dfi in (False, True):
            print(f"{name:16} DFI {'on ' if dfi else 'off'}: {run(packets, dfi)}")
```

</details>

**Where the table lives.** Castro's x86 implementation gave the program the lowest 1 GiB of the address space. Above it sit a 4 KiB guard page and then the RDT, which holds a 2-byte identifier for each 4-byte word, so the entry of a word at address $a$ lies

$$
2\,\lfloor a / 4 \rfloor \text{ bytes into the table.}
$$

For `authenticated` at 0x1010 that is $2 \times \mathtt{0x404} = \mathtt{0x808}$ bytes in: one shift, one doubling folded into the addressing mode and one add. The table needs $2/4 = 50\%$ of the memory it describes, 512 MiB for the 1 GiB below it, which is the space overhead Castro et al. measured. An entry per byte would cost $2/1 = 200\%$; words suffice because the compiler aligns every variable to 4 bytes, so no two variables share a word.

**Protecting the table and the checks.** DFI assumes an attacker who can write anywhere in the program's memory, so three things are protected. The RDT: every write that is not provably safe first checks that the top two bits of its 32-bit target address are zero, which holds only below 1 GiB, and the guard page lets the test ignore the write's length. The code: its pages are read-only. The control flow: a jump past a CHECKDEF would make the check useless, so return addresses get the reserved identifier 0 on function entry and the epilogue checks that it is still 0. No instruction ever writes identifier 0, so any return-address overwrite is caught. Libraries the analysis cannot see are instrumented at the binary level to record an invalid identifier for every word they write, and reads of memory reachable through pointers passed to or from them are left unchecked to avoid false alarms.

<Quiz id="q3" />

## Making it affordable {#optimizations}

A naive DFI adds a table write to every store and a table read plus comparisons to every load. Castro et al. made it practical with a few optimizations.

**Renaming equivalent definitions.** Definitions that reach exactly the same uses can share one identifier, since every check that accepts one accepts the other. In the login loop, lines 1 and 8 get identifier 1, and the program found three classes in all, so every CHECKDEF becomes one comparison. This mattered most: without renaming some benchmarks ran more than ten times slower, and renaming shrank the median and 90th-percentile set sizes by factors between 3 and 264.

**Ranges instead of lists.** To test $x \in \{4, 5, 6\}$, compute $x - 4$ as an unsigned number and compare it with 2: values below 4 wrap around to huge numbers and fail. That is one subtraction and one comparison, where $\{1, 3, 5\}$ needs three comparisons, so the compiler numbers identifiers so that the most-checked sets become ranges.

**Removing checks that cannot fail.** A write whose target address is the stack pointer, the frame pointer or a global's address plus a small constant cannot reach the RDT if offset plus size stays under the 4 KiB guard page, so its bounds test goes. A CHECKDEF right after a SETDEF of an allowed identifier cannot fail and is dropped.

**The measured cost.** On nine SPEC CPU 2000 programs on a 3 GHz Pentium 4, full interprocedural DFI averaged 104% runtime overhead, about doubling the run time, and a cheaper variant that instruments only control data and local variables averaged 43% (the paper's introduction gives 44% and 103%). Memory grew by about 50%. Most of the time went into RDT accesses and the cache pollution they cause: a SETDEF cost 3.6 times as much as a CHECKDEF, but programs ran 4 to 25 times more CHECKDEFs, averaging 1.5 comparisons each. On a web server, response time at low load grew by 0.1% and peak throughput fell by at most 23%.

**The measured protection.** DFI stopped all 18 control-data attacks of a standard synthetic benchmark, on which the best earlier tools had missed half, and real exploits: a heap overflow in the NullHttpd web server that rewrote its CGI directory string (a non-control-data attack), an integer overflow in SSH and a format-string attack in Stunnel.

## What software DFI guarantees, and what it misses {#dfi-limits}

DFI stops a corrupting write only if the instruction that made it is outside the allowed set of the next read of the location. Several attacks fall on the wrong side of that line.

- **Imprecise sets.** Field-insensitivity puts every write to a structure into the allowed set of every field. An overflow of a buffer inside a structure into a neighbouring field of the same structure is a write by an allowed instruction, and DFI misses it.
- **Writes the analysis says may alias.** If points-to analysis concludes that an array store may write a function pointer, an overflow through that store is accepted; Castro et al. propose detecting such cases and adding CFI for them.
- **Correct writer, wrong value.** DFI checks which instruction wrote a value and ignores the value itself, so a legitimate instruction storing an attacker-chosen value is a legal data flow.
- **Unchecked uses.** Memory shared with uninstrumented libraries is not checked.

Cost is the other limit: an average near 100% is too much for most deployments, which motivates hardware support.

> [!NOTE]
> DFI and memory safety are different properties. A bounds checker stops the overflowing write itself; DFI lets it happen and stops the program at the next read of the damaged value. Data that is corrupted and never read again does no harm and is never reported.

<Quiz id="q4" />

## HDFI: one tag bit per word {#hdfi}

In 2016 Song and colleagues proposed hardware-assisted data-flow isolation, HDFI (IEEE Symposium on Security and Privacy). They kept DFI's idea that a word is labelled by its last writer and cut the label to one bit, which says only whether the writer was trusted. The attacker may have arbitrary reads and writes in user programs, the kernel or a hypervisor; the hardware is trusted (Rowhammer-style faults are out of scope), and the software must be changed to use three new RISC-V instructions:

- `sdset1 rs, imm(rb)` stores a word and sets its tag to 1.
- `ldchk0 rd, imm(rb)` loads a word and raises a memory exception unless its tag is 0.
- `ldchk1 rd, imm(rb)` loads a word and raises a memory exception unless its tag is 1.

There is no instruction that sets a tag to 0: every ordinary store does that, and ordinary loads ignore the tag, so unmodified programs run as before. Only the instructions the compiler chose to trust can make a tag 1, and any other write, including every write an overflow makes, turns it back to 0.

**Protecting a return address.** HDFI's first example saves `ra` with `sdset1` at offset 24 in the frame, copies an argument into a 16-byte buffer at offset 0 with `strcpy`, and reloads `ra` with `ldchk1`. The third program models 8-byte words with one tag each; a byte store clears its word's tag:

```python id="hdfi-core"
    def sb(self, addr, byte):           # byte store: a regular store
        i, shift = self._index(addr), 8 * ((addr - self.base) % WORD)
        self.data[i] = self.data[i] & ~(0xFF << shift) | byte << shift
        self.tag[i] = 0

    def ldchk(self, addr, expect):      # ldchk0 / ldchk1
        i = self._index(addr)
        if self.tag[i] != expect:
            msg = f"ldchk{expect} at {addr:#x}: tag is {self.tag[i]}"
            raise MemoryException(msg)
        return self.data[i]


def call_main(arg, sp=0x1000, ra=0x400):
    """HDFI's Example 1: sdset1 ra, strcpy into the buffer, ldchk1 ra"""
    mem = TaggedMemory(sp, 4)
    mem.sdset1(sp + 24, ra)
    for i, b in enumerate(arg + b"\0"):  # strcpy: no length check
        mem.sb(sp + i, b)
    try:
        return f"return to {mem.ldchk(sp + 24, 1):#x}"
    except MemoryException as e:
        return f"memory exception, {e}"
```

It calls this with a 5-character and a 24-character argument, then runs a second scenario described below:

```text id="hdfi-out"
strcpy  5 bytes: return to 0x400
strcpy 24 bytes: memory exception, ldchk1 at 0x1018: tag is 0
reply   24 bytes: sent 3 words
reply   32 bytes: refused, ldchk0 at 0x2018: tag is 1
```

With 24 characters, `strcpy` writes 25 bytes, the last being the terminating zero at offset 24, the lowest byte of the saved `ra`. That byte was already 0, so `ra` is unchanged, yet the tag is cleared and `ldchk1` traps, because HDFI looks only at which kind of store last wrote the word.

![A 32-byte stack frame drawn as four 8-byte words at 0x1000, 0x1008, 0x1010 and 0x1018, each with a tag box. Step 1: sdset1 stores ra at 0x1018 and sets its tag to 1; the other tags are 0. Step 2: strcpy writes 25 bytes with ordinary byte stores, covering the buffer, the word at 0x1010 and one byte of the saved ra; the tag of 0x1018 becomes 0. Step 3: ldchk1 at 0x1018 finds tag 0 and raises a memory exception before the return.](figures/hdfi-tags.svg)

*Figure 3. HDFI's return-address protection. Only `sdset1` can make a tag 1, and any ordinary store, even one that writes the same byte value, makes it 0.*

<details><summary>Full program</summary>

```python title="hdfi.py"
"""HDFI's one-bit tags on a toy machine: 8-byte words, each with a tag that the last store decides."""

WORD = 8


class MemoryException(Exception):
    pass


class TaggedMemory:
    def __init__(self, base, words):
        self.base, self.data, self.tag = base, [0] * words, [0] * words

    def _index(self, addr):
        return (addr - self.base) // WORD

    def sd(self, addr, value):                  # regular store: the tag becomes 0
        self.data[self._index(addr)], self.tag[self._index(addr)] = value, 0

    def sdset1(self, addr, value):              # trusted store: the tag becomes 1
        self.data[self._index(addr)], self.tag[self._index(addr)] = value, 1

    def sb(self, addr, byte):           # byte store: a regular store
        i, shift = self._index(addr), 8 * ((addr - self.base) % WORD)
        self.data[i] = self.data[i] & ~(0xFF << shift) | byte << shift
        self.tag[i] = 0

    def ld(self, addr):                         # regular load: no check
        return self.data[self._index(addr)]

    def ldchk(self, addr, expect):      # ldchk0 / ldchk1
        i = self._index(addr)
        if self.tag[i] != expect:
            msg = f"ldchk{expect} at {addr:#x}: tag is {self.tag[i]}"
            raise MemoryException(msg)
        return self.data[i]


def call_main(arg, sp=0x1000, ra=0x400):
    """HDFI's Example 1: sdset1 ra, strcpy into the buffer, ldchk1 ra"""
    mem = TaggedMemory(sp, 4)
    mem.sdset1(sp + 24, ra)
    for i, b in enumerate(arg + b"\0"):  # strcpy: no length check
        mem.sb(sp + i, b)
    try:
        return f"return to {mem.ldchk(sp + 24, 1):#x}"
    except MemoryException as e:
        return f"memory exception, {e}"


def respond(length, words=4, key_word=3, base=0x2000):
    """A reply copies `length` bytes from a buffer; the word after the buffer holds a key stored with sdset1."""
    mem = TaggedMemory(base, words)
    for w in range(key_word):
        mem.sd(base + WORD * w, 0x2E2E2E2E2E2E2E2E)
    mem.sdset1(base + WORD * key_word, 0x5EC12E7)
    try:
        out = [mem.ldchk(base + WORD * w, 0) for w in range(-(-length // WORD))]
        return f"sent {len(out)} words"
    except MemoryException as e:
        return f"refused, {e}"


if __name__ == "__main__":
    print("strcpy  5 bytes:", call_main(b"hello"))
    print("strcpy 24 bytes:", call_main(b"A" * 24))
    print("reply   24 bytes:", respond(24))
    print("reply   32 bytes:", respond(32))
```

</details>

**Integrity and confidentiality.** For integrity (the Biba model), the bit is an integrity level: writes that static analysis allows to touch sensitive data become `sdset1`, and loads of sensitive data become `ldchk1`. For confidentiality (Bell and LaPadula), the bit means secret: a key is stored with `sdset1`, and code that copies data to an untrusted output reads with `ldchk0`. In the second scenario a reply copies a requested number of bytes from a 24-byte buffer whose next word holds a key; 24 bytes are sent, but a request for 32 reaches the key and is refused. HDFI's authors stopped a Heartbleed-style over-read this way.

**Isolation rather than full DFI.** One bit cannot tell two trusted writers apart: any `sdset1` produces a tag any `ldchk1` accepts. HDFI separates two groups of writers and data; Castro's fine-grained sets are gone.

<Quiz id="q5" />

## Inside the memory system {#hdfi-hardware}

HDFI's prototype on the Rocket core moves tags through the hierarchy without changing DRAM or the register file.

![The HDFI memory system. A RISC-V core sends loads and stores with a tag bit to its L1 caches, which hold one tag bit per 64-bit word. Below the caches sits the DFITagger, between the cache hierarchy and the memory interconnect, with a tag cache. Physical memory holds program data and, in a reserved region, the tag table, a bit vector with one bit per word, and the small meta tag table. The DFITagger turns each line fill into a data access and, when needed, a tag-table access, and drops every other access to the tag region.](figures/hdfi-memory.svg)

*Figure 4. HDFI keeps tags beside data in the caches and in a reserved tag table in ordinary memory. The DFITagger joins the two on the way in and splits them on the way out.*

**Caches.** The core-to-cache interface gains a tag bit, and the L1 caches keep one tag bit per 64-bit word. A store writes data and tag together, a load returns both, and `ldchk` compares the tag at the end of the memory stage. Data and tag always move together under the normal coherence protocol, so no other core can change one between the check and the use.

**The tag table.** DRAM has no spare bits, so HDFI reserves a region at boot as a bit vector with one bit per 64-bit word, a memory overhead of

$$
1/64 = 1.5625\% \approx 1.56\% .
$$

The prototype's core could use 512 MiB, and the kernel reserved 8 MiB for tags, exactly $512/64$. The DFITagger, between the caches and memory, splits every line fill into a data access and a tag-table access, and drops ordinary accesses to the tag region, which protects the table from software.

**Making it cheap.** Unoptimized, every cache miss costs two memory accesses. Three mechanisms remove most of them.

1. A **tag cache** in the DFITagger. A 64-byte read of the tag table brings $64 \times 8 = 512$ tag bits, covering $512 \times 8 = 4096$ bytes, so one fetch serves a 4 KiB block.
2. **Tag valid bits.** Most loads ignore tags, so a line is filled without them and refilled only if an `ldchk` needs them.
3. **The meta tag table.** Almost all tags are 0. A small table records which tag-table entries contain a 1, so all-zero entries are neither fetched nor written back.

**Measured cost.** On the paper's 50 MHz FPGA prototype running seven SPEC CINT 2000 programs with no security application, the plain tagger cost between 12.19% and 36.89%. With tag valid bits and the meta tag table this fell to between −0.11% (a fluctuation) and 1.87%, about 0.95% on average by our arithmetic on the paper's times. An L1 miss took 760 ns unmodified, 870 ns with the plain tagger (14.47% more) and 800 ns with tag valid bits (5.26% more). A GCC-based shadow stack cost between 1.12% and 3.34% on four benchmarks.

> [!DEEPER] Going deeper
> The meta tag table is a two-level summary of a sparse bit vector, the same trick a page table uses for a sparse address space. A DFITagger miss first consults the summary register, then the meta tag table, and fetches a tag-table entry only if both say it holds a 1. HDFI also adds `mvwtag`, which copies a word together with its tag, so that an operating system can copy pages for copy-on-write without either losing tags (with `sd`) or forging them (with `sdset1`). The prototype has a single special register for this copy, so consecutive `mvwtag` instructions wait for each other, a structural hazard in the pipeline.

<Quiz id="q6" />

## What HDFI protects and what it misses {#hdfi-uses}

The paper ported six protections to HDFI, each a small change, and each stopped its test attack.

- **Shadow stack.** Return addresses saved with `sdset1` and reloaded with `ldchk1`: 6 changed lines in GCC, 4 in LLVM. The copy stays in the frame, so recursion, kernel stacks and `setjmp` need no special handling; compare the [shadow stack](/control-flow-integrity-principles#shadow-stacks) and [Zicfiss](/riscv-zicfiss-shadow-stacks#two-copies) chapters.
- **Standard library.** Heap free-list pointers, `setjmp` buffers, the global offset table and exit handlers.
- **Virtual function tables.** Constructors set the table pointer with `sdset1`; virtual calls load it with `ldchk1`.
- **Code pointer separation.** In a worst-case micro benchmark of indirect calls, tagging cost 1.6% against 971.8% for the software version's hash-table lookup.
- **Kernel data.** A process's user id, which stopped a privilege escalation; kernel stack protection added up to 12.06% on system-call micro benchmarks.
- **Key isolation.** The confidentiality use above.

**HDFI among tagged memories.** A one-bit tag that ordinary stores clear is also how [CHERI](/cheri-capabilities#tag) marks valid capabilities, but there only capability instructions can set it, and it protects pointers rather than arbitrary data. [Memory tagging](/memory-tagging-mte-and-adi#lock-and-key) such as Arm MTE and SPARC ADI works the other way round: a tag chosen at allocation must match a copy carried in the pointer, so it catches a pointer straying into the wrong object whoever makes the access. HDFI's tag records which kind of instruction wrote the word. It needs no allocator support and no tracking of object lifetimes, and it says nothing about which object a pointer was meant to reach.

**What HDFI does not stop.** The tag says nothing about the value or address of a trusted write, so an attacker who controls either can use the trusted instruction as a deputy, for example by running a constructor on an attacker-chosen object. Code that copies a tagged value without checking the source tag launders untagged data. The authors therefore recommend protecting all control data and every pointer on the path to sensitive data. Where static analysis cannot decide whether a write may touch sensitive data, the write must be allowed to set the tag, a false negative traded for no false positive as in software DFI. Finally, a DMA-capable device writes memory below the caches, so it neither updates tags nor respects the tag region; HDFI does not defend against [DMA attacks](/dma-attacks-and-iommus#core-side).

## Wider tags: TMDFI, RVDFI and shadow copies {#wider-tags}

Recovering Castro's fine-grained sets in hardware needs tags wide enough to name a writer. The table gives each design's published numbers as collected in Wang et al.'s 2026 survey of RISC-V runtime security; HDFI's one-bit tag says only trusted or not, while the wider tags hold a writer identifier.

| Design | Tag | Memory | Runtime |
|---|---|---|---|
| HDFI | 1 bit | 1.56% | below 2% |
| TMDFI | 8 bits | 12.5% | 39% |
| RVDFI | 16 bits | 25% | 17.8% |

**TMDFI** (Liu et al., 2018) builds on lowRISC's tagged memory: each store copies its 8-bit identifier into the memory tag, and on a load a co-processor checks it against the data-flow graph. An 8-bit tag names at most $2^8 = 256$ writers or classes, which the survey notes limits TMDFI to small embedded programs. **RVDFI** (Feng et al., 2022) assigns 16-bit identifiers offline, precomputes the reaching-definition sets, and has a co-processor check them on request; its identifiers distinguish $2^{16}/2^{8} = 256$ times as many writers. **TrustFlow** (Bresch et al., 2019) instead keeps a copy of each protected value in trusted memory, compares protected loads with it, and can repair a corrupted value.

The memory column is tag bits over covered bits. For a 64-bit word, $1/64 = 1.56\%$, $8/64 = 12.5\%$ and $16/64 = 25\%$ match all three figures; the survey does not state every design's granularity, so treat the RVDFI match as a consistency check. Granularity matters as much as width: one bit per byte costs $1/8 = 12.5\%$, eight times HDFI's per-word bit.

> [!WARNING]
> The runtime column cannot be read as a ranking. Castro's 104% is software DFI on SPEC CPU 2000 on a Pentium 4, HDFI's is SPEC CINT 2000 on a 50 MHz FPGA, TMDFI's comes from an RTL simulator and RVDFI's from SPEC CPU on an FPGA emulation platform, each protecting different data. Quote each overhead with its paper and benchmarks.

<Quiz id="q7" />

## DFI next to CFI {#dfi-vs-cfi}


![A grid with three defences as columns, CFI with a shadow stack, HDFI and full DFI, and five attacks as rows. Overwriting a return address: all three stop it. Overwriting a function pointer with another legal target: CFI misses it, HDFI stops it if function pointers are tagged, DFI stops it. Overwriting the authenticated flag: CFI misses it, HDFI stops it only if the flag is chosen as sensitive data, DFI stops it. Overflowing into a neighbouring field of the same structure: CFI misses it, HDFI stops it only if the field is tagged and the overflowing store is untrusted, DFI misses it because the analysis does not separate fields. A legal writer given an attacker-chosen value: all three miss it.](figures/dfi-vs-cfi.svg)

*Figure 5. What CFI with a shadow stack, HDFI and full DFI stop. CFI checks control transfers, DFI checks the writer of every checked read, and HDFI checks the writer group of the data chosen as sensitive.*

**Coverage.** A control-flow hijack starts with a corrupted code pointer, and DFI checks code pointers like any data, so it stops every hijack whose corrupting write comes from an instruction outside the allowed set of the code-pointer read, plus legal-but-wrong targets and non-control-data attacks. It does not subsume CFI: a write the points-to analysis wrongly allows, or a legal writer storing an attacker-chosen target outside the CFG, passes DFI, and CFI's target check would still catch the second. It still relies on control-flow integrity for its own checks, which is why DFI and HDFI protect control data first.

**Cost.** CFI checks indirect jumps, a small fraction of instructions; DFI checks reads, which are among the most frequent instructions, and updates a table on writes. That is why software DFI costs far more than software CFI, and why hardware support matters more for DFI.

**Precision.** Both are only as [precise](/control-flow-integrity-principles#policies) as their static analysis: coarse CFG target sets give many legal targets, coarse reaching sets many legal writers. Neither checks values.

A last exercise. Suppose the points-to analysis could not prove that `read_packet` stays inside `packet` and added line 5 to the allowed set of every read of `authenticated`. Rerun the overflow: the RDT entry becomes 5, the check at line 4 accepts it, and the attack succeeds under DFI. Now declare `authenticated` sensitive under HDFI, written with `sdset1` at lines 1 and 8 and read with `ldchk1`. The copy is an ordinary store, the tag becomes 0, and line 4 traps. The [next chapter](/dynamic-information-flow-tracking) asks a different question: instead of who wrote a value, where did the information in it come from?

<Quiz id="q8" />

## Sources {#sources}

- Castro, Costa and Harris, "Securing Software by Enforcing Data-flow Integrity", OSDI 2006.
- Song et al., "HDFI: Hardware-Assisted Data-Flow Isolation", IEEE S&P 2016.
- Liu et al., "TMDFI: Tagged Memory Assisted for Fine-Grained Data-Flow Integrity Towards Embedded Systems Against Software Exploitation", IEEE TrustCom 2018.
- Feng et al., "RVDFI: A RISC-V Architecture With Security Enforcement by High Performance Complete Data-Flow Integrity", IEEE Transactions on Computers, 2022.
- Wang et al., "Attacks, Defenses and Perspectives for the Runtime Security of RISC-V IoT Devices: A Review", Computers & Security, 2026.
- Chen et al., "Non-Control-Data Attacks Are Realistic Threats", USENIX Security 2005.
