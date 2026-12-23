---
title: "Branch Predictors for Attackers: PHT, BTB, RSB, Indirect Predictors and Branch History"
slug: "branch-predictors-for-attackers"
date: "2026-12-23"
updated: "2026-12-23"
description: "A branch predictor is a set of tables that every program on a core reads and writes. This chapter shows, for the PHT, the BTB, the return stack buffer and the history-based indirect predictor, which bits select an entry, who else can reach it, and what an attacker must execute to set or read it."
tags: [hardware-security, branch-prediction, gshare, tage, branch-target-buffer, return-stack-buffer, branch-history-buffer, side-channels]
series: "hardware-security"
series_order: 11
teaches: [hws-pht-indexing-and-aliasing, hws-btb-indexing-and-tags, hws-return-stack-buffer, hws-indirect-predictor-and-bhb, hws-predictor-sharing-domains, hws-predictor-training]
mentions: [two-bit-saturating-counter, branch-history-table, branch-target-buffer, misprediction-cpi]
prerequisites: [out-of-order-execution-for-attackers, branch-prediction]
merged_from: []
---

A branch predictor decides what the core fetches next long before the branch is resolved. An [out-of-order core](/out-of-order-execution-for-attackers) runs ahead on that guess for [hundreds of instructions](/out-of-order-execution-for-attackers#window) and squashes the wrong path later, so whoever influences the guess influences what the core executes transiently. Its tables also remember what earlier branches did, and the core does not clear them when one program stops and another starts. Reading those tables can tell an attacker which way another program's branches went, and writing them can decide where another program's speculation goes.

This chapter asks three questions of each predictor structure. Which bits of the branch address and of the recent history select an entry? How does the predictor check that the entry belongs to this branch, and which other branches, processes or privilege levels land on the same entry? What must an attacker execute to put a chosen value there, and how can it read the value back? Each answer is worked out on a small Python model; the attacks come in later chapters.

**Prerequisites:** [2-bit counters and the branch target buffer](/branch-prediction), and [what a squash leaves behind](/out-of-order-execution-for-attackers).

## Four guesses at fetch time {#four-guesses}

The fetch unit chooses a new fetch address every cycle, before the instructions it has just fetched are decoded. A branch may need two guesses, whether it is taken and where it goes, and modern cores split the work across four structures.

- The **pattern history table (PHT)** holds [2-bit saturating counters](/branch-prediction#saturating-counter) and predicts only the direction of a conditional branch.
- The **branch target buffer (BTB)** is a [small cache](/branch-prediction#btb) keyed by the branch's address. A hit says that the instruction at this address is a branch and gives the target it went to last time.
- The **return stack buffer (RSB)**, also called the return address stack, predicts where a return goes from the addresses that earlier calls pushed.
- The **indirect predictor** predicts the target of an indirect jump or call that has several targets, from the branch's address combined with the history of the branches that led to it.

Keep the first two apart: sending a conditional branch the wrong way means working on the PHT, which stores no address, and sending a jump somewhere else means working on the BTB or the indirect predictor. A wrong target for a direct branch is corrected at decode, where the target is read from the instruction; an indirect branch's target sits in a register that may not be ready for many cycles, and until then the prediction is all the core has.

The fetch unit must also know which instructions are calls and returns. On x86 the opcodes say so; RISC-V has no separate call and return instructions, and its specification encodes the hint in the register numbers. A `jal` or `jalr` that writes `x1` (`ra`) or `x5` is a call and pushes the return address. A `jalr` that jumps through `x1` or `x5` without writing a link register is a return and pops one. A `jalr` that neither writes nor reads `x1` or `x5`, such as `jr a5`, is a plain indirect jump, predicted by the BTB and the indirect predictor.

> [!REALRUN] On a real machine
> The two functions below call through a table of function pointers. RISC-V GCC compiles them at `-O2` as follows.
>
> ```c title="dispatch.c"
> #include <stdio.h>
>
> int add1(int x) { return x + 1; }
> int twice(int x) { return 2 * x; }
> int (*ops[2])(int) = { add1, twice };
>
> __attribute__((noinline)) int apply(int i, int x)
> {
>     return ops[i & 1](x) + 1;          /* indirect call, then more work */
> }
>
> __attribute__((noinline)) int forward(int i, int x)
> {
>     return ops[i & 1](x);              /* indirect call in tail position */
> }
>
> int main(void)
> {
>     printf("%d %d\n", apply(1, 20), forward(0, 20));
>     return 0;
> }
> ```
>
> ```text output-of="dispatch_rv"
> apply:
>         lla     a5,.LANCHOR0
>         andi    a4,a0,1
>         sh3add  a0,a4,a5
>         ld      a5,0(a0)
>         addi    sp,sp,-16
>         sd      ra,8(sp)
>         mv      a0,a1
>         jalr    a5
>         ld      ra,8(sp)
>         addiw   a0,a0,1
>         addi    sp,sp,16
>         jr      ra
> forward:
>         lla     a5,.LANCHOR0
>         andi    a4,a0,1
>         sh3add  a0,a4,a5
>         ld      a5,0(a0)
>         mv      a0,a1
>         jr      a5
> ```
>
> Both functions load the pointer from the table (`sh3add` scales the index by 8 and adds the table's address) and jump through `a5`. In `apply`, `jalr a5` is short for `jalr ra, 0(a5)`: it writes `ra`, so it is an indirect call whose target comes from the indirect predictor and whose return address is pushed. `jr ra` jumps through `ra` without writing a link register, so it is the return that pops it. In `forward` the compiler turned the call into a tail jump, `jr a5`, which writes no link register and reads none: it is predicted like any indirect jump and leaves the return stack alone.

<Quiz id="q1" />

## Global history and gshare {#gshare}

A counter per branch learns a branch's bias, but many branches are decided by what happened just before them. In `if (x > 0) ... if (x > 5) ...` the second condition can hold only if the first did. A **global history register** (GHR) captures this: a shift register holding the outcomes of the last $h$ conditional branches, 1 for taken and 0 for not taken, newest on the right.

In 1993 McFarling described **gshare**, which indexes a single table of $2^n$ counters with the exclusive OR of address bits and history:

$$
\text{index} = \left(\frac{\text{PC}}{4} \oplus \text{GHR}\right) \bmod 2^n .
$$

The division by 4 drops the two address bits that are always zero for 4-byte instructions. The XOR lets both the address and the history use all $n$ index bits, where concatenating them, as the gselect scheme does, gives each only part of the index.

Take a toy table of 16 counters ($n = 4$) with 4 bits of history. A victim branch at address 0x48 is reached along a path whose last four branches went taken, not taken, taken, taken, so its history is 1011. The address gives $\text{0x48} / 4 = \text{0x12}$, whose low four bits are 0010, and the index is

$$
0010 \oplus 1011 = 1001 = 9 .
$$

An attacker's branch at 0x1C4, reached with history 1000, gives $\text{0x1C4} / 4 = \text{0x71}$ with low bits 0001, and $0001 \oplus 1000 = 1001$, index 9 again. The two branches are unrelated, yet they share counter 9.

![Two rows show the gshare computation. Top: the victim branch at 0x48, divided by 4 gives 0x12, low four bits 0010, XOR history 1011 gives 1001. Bottom: the attacker branch at 0x1C4, divided by 4 gives 0x71, low four bits 0001, XOR history 1000 gives 1001. Both arrows point into a column of 16 counters numbered 0 to 15, at counter 9, which is highlighted and labelled shared.](figures/gshare.svg)

*Figure 1. Gshare indexing in a 16-entry table. A victim branch and an unrelated attacker branch, each with its own history, select the same counter.*

Such collisions are unavoidable. With $n$ bits of address and $n$ bits of history there are $2^{2n}$ (address, history) pairs and only $2^n$ counters, so each counter serves $2^n$ pairs: 256 pairs on 16 counters in the toy, 16 per counter. For performance this aliasing costs some accuracy; for security it means that an attacker's branch, run along a path the attacker controls, reads and writes the victim's counter.

### Reading a victim's branch through a shared counter {#pht-channel}

The program below uses that shared counter as a channel. It primes counter 9 with three not-taken runs of the attacker's branch, lets the victim's branch run once, and probes with two taken runs, recording a hit (H) or a miss (M) for each. The full model of all four structures follows the program.

```python title="pht.py"
from predsim import Gshare

g = Gshare(index_bits=4)                  # 16 two-bit counters, 4 bits of global history
V_PC, V_HIST = 0x48, 0b1011               # the victim's branch and the path that leads to it
A_PC, A_HIST = 0x1C4, 0b1000              # the attacker's branch and its own path
print('victim index  ', g.index(V_PC, V_HIST))
print('attacker index', g.index(A_PC, A_HIST))

def spy(victim_taken):
    for _ in range(3):                    # prime: three not-taken runs leave the counter at 0
        g.run(A_PC, A_HIST, False)
    g.run(V_PC, V_HIST, victim_taken)     # the victim's secret-dependent branch runs once
    probes = [g.run(A_PC, A_HIST, True) for _ in range(2)]   # probe: two taken runs
    return ''.join('H' if hit else 'M' for hit in probes)

for secret in (True, False):
    print(f'victim branch taken={secret!s:5} -> probe pattern', spy(secret))
```

```text output-of="pht"
victim index   9
attacker index 9
victim branch taken=True  -> probe pattern MH
victim branch taken=False -> probe pattern MM
```

<details><summary>Full program</summary>

```python id="predsim-full"
"""Toy branch predictors for the chapter on branch predictors. A simulation; it models no real processor.

Four structures, each as small as the lesson allows:
  Gshare            direction: 2-bit counters indexed by (PC / 4) XOR history
  BTB               target: 2-way set-associative, indexed by PC bits, checked against a partial tag
  RSB               returns: a circular stack of return addresses
  IndirectPredictor indirect targets: indexed and tagged by PC and a branch history buffer (BHB)
Every structure is deterministic: there is no randomness anywhere in this file.
"""


class Gshare:
    """A pattern history table of 2-bit counters (0 and 1 predict not taken, 2 and 3 taken)."""
    def __init__(self, index_bits=4):
        self.mask = (1 << index_bits) - 1
        self.pht = [1] * (1 << index_bits)          # every counter starts weakly not taken

    def index(self, pc, hist):
        return ((pc >> 2) ^ hist) & self.mask       # gshare: PC bits XOR global history

    def run(self, pc, hist, taken):
        """Predict, then update with the real outcome; returns True when the prediction was right."""
        i = self.index(pc, hist)
        hit = (self.pht[i] >= 2) == taken
        self.pht[i] = min(self.pht[i] + 1, 3) if taken else max(self.pht[i] - 1, 0)
        return hit


class BTB:
    """Set-associative branch target buffer; a full set evicts the entry updated longest ago. Index = PC bits [index_bits+1 : 2],
    tag = the next tag_bits bits; address bits above the tag are ignored. With mode_tag the privilege mode
    is part of the tag. A branch whose index and tag match an entry overwrites that entry's target."""
    def __init__(self, index_bits=12, tag_bits=8, ways=2, mode_tag=False):
        self.ib, self.tb, self.ways, self.mode_tag = index_bits, tag_bits, ways, mode_tag
        self.sets = {}

    def index(self, pc):
        return (pc >> 2) & ((1 << self.ib) - 1)

    def tag(self, pc, mode=0):
        t = (pc >> (2 + self.ib)) & ((1 << self.tb) - 1)
        return (t, mode) if self.mode_tag else t

    def update(self, pc, target, mode=0):
        s = self.sets.setdefault(self.index(pc), [])          # most recently used entry last
        t = self.tag(pc, mode)
        keep = [e for e in s if e[0] != t]                      # a matching entry is replaced
        s[:] = keep[len(keep) - self.ways + 1:] if self.ways > 1 else []
        s.append((t, target))

    def predict(self, pc, mode=0):
        t = self.tag(pc, mode)
        for e in self.sets.get(self.index(pc), []):
            if e[0] == t:
                return e[1]
        return None

    def clear(self):                                # what an IBPB-like barrier does in this model
        self.sets = {}


class RSB:
    """A circular return stack. On underflow, 'wrap' keeps popping stale slots; 'empty' returns None
    (the core then asks the BTB, as Intel describes for Skylake-generation cores)."""
    def __init__(self, size=16, underflow='wrap'):
        self.size, self.underflow = size, underflow
        self.slots, self.top, self.count = [None] * size, 0, 0

    def push(self, addr):
        self.top = (self.top + 1) % self.size
        self.slots[self.top] = addr                 # a full stack overwrites its oldest entry
        self.count = min(self.count + 1, self.size)

    def pop(self):
        if self.count == 0 and self.underflow == 'empty':
            return None
        addr = self.slots[self.top]
        self.top = (self.top - 1) % self.size
        self.count = max(self.count - 1, 0)
        return addr


class IndirectPredictor:
    """16 entries indexed by (PC / 4) XOR BHB, tagged by higher PC bits XOR the BHB's upper half and by mode.
    The BHB is 8 bits: every taken branch shifts it left by 2 and XORs in bits [3:2] of its address,
    so only the last 4 taken branches decide its value."""
    def __init__(self):
        self.entries, self.bhb = {}, 0

    def taken(self, src):
        self.bhb = ((self.bhb << 2) ^ ((src >> 2) & 3)) & 0xFF

    def clear_history(self):                        # what a BHB-clearing sequence does in this model
        self.bhb = 0

    def slot(self, pc):
        return ((pc >> 2) ^ self.bhb) & 0xF, ((pc >> 6) ^ (self.bhb >> 4)) & 0xF

    def update(self, pc, target, mode):
        i, t = self.slot(pc)
        self.entries[i] = (t, mode, target)

    def predict(self, pc, mode):
        i, t = self.slot(pc)
        e = self.entries.get(i)
        return e[2] if e and e[0] == t and e[1] == mode else None
```

</details>

Follow the counter. Priming leaves it at 0, strongly not taken. If the victim's branch is taken, the counter rises to 1; the first probe misses and raises it to 2, so the second probe hits. If the victim's branch is not taken, the counter stays at 0, the first probe misses and leaves it at 1, and the second probe misses as well. The pattern MH means taken and MM means not taken.

In 2018 Evtyushkin, Riley, Abu-Ghazaleh and Ponomarev published this channel as **BranchScope** (ASPLOS). Their attacker is an unprivileged process on the victim's physical core that knows the address of the victim's secret-dependent branch and can make the victim run it. The Intel predictors they studied are hybrids of a PC-indexed 1-level predictor and a gshare-like 2-level predictor, and the history half makes collisions hard to arrange. Their key step forced both branches onto the 1-level predictor by first executing a block of randomly placed branches; about 100,000 branch instructions scrambled most PHT entries. The counters then behaved like textbook 2-bit counters, and prime and probe read the victim's direction from mispredictions, seen in performance counters or by timing. They reported error rates below 1% on Skylake and Haswell. The full attack, including SGX enclaves, is in [the chapter on core timing channels](/beyond-the-cache-core-timing-channels).

The authors proposed defences. In software, the victim removes secret-dependent branches, by changing the algorithm or by if-conversion, which replaces a branch with a conditional move. In hardware, the core could leave branches that software marks as sensitive unpredicted and unrecorded; the PHT index could mix in a value private to each process, changed periodically so that an attacker cannot search for the new collision; or the predictor could be partitioned between domains. Only the software change works on existing processors.

<Quiz id="q2" />

### TAGE in one picture {#tage}

Gshare uses one history length for every branch, but short histories learn quickly while long ones capture correlations between distant branches. Seznec and Michaud's **TAGE** predictor (Journal of Instruction-Level Parallelism, 2006) keeps several tables at once. A base table of counters is indexed by the PC alone. Each tagged table $T_i$ is indexed by a hash of the PC and the last $L(i)$ outcomes, where the lengths grow as a geometric series:

$$
L(i) = \left\lfloor \alpha^{\,i-1} L(1) + 0.5 \right\rfloor .
$$

With $L(1) = 4$ and $\alpha = 2$, four tagged tables use 4, 8, 16 and 32 outcomes. A tagged entry holds a prediction counter, a partial tag computed from the same PC and history, and a small "useful" counter. All tables are read at once. Among the tagged tables whose tag matches, the one with the longest history provides the prediction; if none matches, the base table does. After a misprediction, TAGE allocates an entry in a table with a longer history than the one that predicted, choosing an entry whose useful counter is zero.

![A TAGE predictor drawn as five tables side by side. On the left the base table T0 of counters, indexed by the PC only. To its right four tagged tables T1 to T4, each indexed by a hash of the PC and 4, 8, 16 or 32 history bits, each entry holding a counter, a partial tag and a useful counter. Below each tagged table a tag comparator. A chain of selectors at the bottom passes the base prediction from left to right, and each tagged table whose tag matches replaces it, so the longest matching history wins. In the example T2 and T4 match and T4 provides the prediction.](figures/tage.svg)

*Figure 2. TAGE with a base table and four tagged tables whose history lengths form a geometric series. The longest matching table provides the prediction.*

For an attacker the partial tags matter most. A foreign branch reaches a victim's tagged entry only if its PC and its path hash to the same index and the same tag, so such collisions are rare and must be searched for. The untagged base table plays the role of BranchScope's 1-level predictor: if an attacker evicts the victim branch's tagged entries, by executing many branches that allocate new entries (which the useful counters make slower), no tagged table matches and the victim's branch is predicted by the PC-indexed base table that the attacker can reach directly.

## The BTB: index bits, partial tags and aliasing {#btb}

A BTB entry stores a tag and a target. With 48-bit virtual addresses a full tag is expensive. Evtyushkin and colleagues work out that a BTB with 8K sets would need 35 tag bits and 48 target bits, 83 bits per entry. Designers therefore keep a partial tag and ignore the top address bits. Two branches whose addresses agree on every bit the BTB uses share an entry, whatever their other bits are and whichever process or privilege level runs them.

The toy BTB of this chapter has 4096 sets of 2 ways. Its index is PC bits 13 to 2 (12 bits), its tag is the next 8 bits, 21 to 14, and bits 22 and above are ignored. Two 4-byte-aligned addresses therefore collide exactly when they are equal modulo $2^{22}$, which is 4 MiB. A kernel branch at 0xFFFFFFFF81205A3C has 0x68F as its index and 0x81 as its tag. A user branch at 0x205A3C has the same bits 21 to 2, so it has the same index and the same tag. When the user process runs its jump to 0x401000, the entry records "the branch here goes to 0x401000", and the next time the kernel fetches its branch, the BTB predicts the user's target.

![Two address bars, one for the kernel branch at 0xFFFFFFFF81205A3C and one for the user branch at 0x205A3C, each split into fields: bits 63 to 22, not used by the BTB; bits 21 to 14, the tag, 0x81 in both; bits 13 to 2, the index, 0x68F in both; bits 1 to 0, always 00. Below, a two-way BTB with sets 0x68E, 0x68F and 0x690 drawn as rows. An arrow from the user's index field enters way 0 of set 0x68F, which holds tag 0x81 and target 0x401000; a dashed arrow from the kernel bar reaches the same entry. The caption below the table says that the user jump wrote the entry and the kernel lookup hits it and gets 0x401000 as its prediction.](figures/btb-alias.svg)

*Figure 3. The toy BTB ignores address bits 22 and up, so a kernel branch and a user branch with equal low bits share one entry.*

The program builds that collision, then repeats it with the privilege mode added to the tag. Its second half plays a toy version of the attack described next: the kernel's code sits in one of 512 slots of 2 MiB, and the attacker tries every guess.

```python title="btb.py"
from predsim import BTB

KERNEL_BR, KERNEL_T = 0xFFFFFFFF81205A3C, 0xFFFFFFFF81300000
USER_BR, USER_T = 0x205A3C, 0x401000
btb = BTB(index_bits=12, tag_bits=8)          # index = PC bits 13..2, tag = PC bits 21..14
for name, pc in (('kernel', KERNEL_BR), ('user', USER_BR)):
    print(f'{name:6} branch: index {btb.index(pc):#05x}  tag {btb.tag(pc):#04x}')
btb.update(USER_BR, USER_T)                   # the user process runs its own jump
print('kernel branch predicted to', hex(btb.predict(KERNEL_BR)))
safe = BTB(index_bits=12, tag_bits=8, mode_tag=True)
safe.update(USER_BR, USER_T, mode=0)
print('with the mode in the tag:', safe.predict(KERNEL_BR, mode=1))

SLOT, OFF = 9, 0x5A3C                         # secret: the kernel sits in 2 MiB slot 9 of 512
def colliding_guesses(tag_bits):
    found = []
    for guess in range(512):
        b = BTB(12, tag_bits)
        b.update((guess << 21) + OFF, USER_T)                           # attacker's jump
        b.update(0xFFFFFFFF80000000 + (SLOT << 21) + OFF, KERNEL_T)     # a system call runs the kernel branch
        if b.predict((guess << 21) + OFF) == KERNEL_T:                  # wrong target: a slow jump
            found.append(guess)
    return found
for bits in (8, 17):
    f = colliding_guesses(bits)
    print(f'tag bits {bits:2}: {len(f):3} of 512 guesses collide, first {f[:3]}')
```

```text output-of="btb"
kernel branch: index 0x68f  tag 0x81
user   branch: index 0x68f  tag 0x81
kernel branch predicted to 0x401000
with the mode in the tag: None
tag bits  8: 256 of 512 guesses collide, first [1, 3, 5]
tag bits 17:   1 of 512 guesses collide, first [9]
```

With the mode in the tag, the kernel's lookup misses. In the guessing game the attacker places its jump where each guess puts the kernel branch's low bits, lets a system call run the kernel branch, and reruns its jump; if the kernel's branch landed on the attacker's entry, it overwrote the target and the jump mispredicts. The slot number occupies address bits 21 to 29. The 8-bit tag covers only bit 21 of them, so every odd guess collides and the attacker learns one bit: 256 of the 512 candidates remain. A 17-bit tag covers bits 14 to 30, all of the slot's bits, and exactly one guess, slot 9, collides.

### Jump over ASLR {#jump-over-aslr}

In 2016 Evtyushkin, Ponomarev and Abu-Ghazaleh used this collision to defeat address space layout randomisation (MICRO). The attacker is an unprivileged process on the same core that knows the kernel binary and wants the random offset at which it was loaded. On a Haswell processor they flipped address bits of colliding jumps one at a time and found that the BTB uses bits 0 to 30 of the virtual address and ignores bits 31 to 47. A same-process experiment showed the size of the signal: a jump whose entry had been overwritten with another target took about 9 cycles longer, close to the 8-cycle front-end bubble that Intel documents for a wrong BTB target.

The 64-bit Linux kernel of the time placed its code at a 2 MiB boundary and randomised only 9 address bits, 21 to 29, giving 512 possible positions, all inside the bits the BTB uses. For each candidate the attacker mapped a jump at the user address with the same low 31 bits as a known branch inside the `open` system call, called `open` with an over-long file name so that the kernel took that branch and returned at once, and timed its own jump. With 50 measurements per candidate, the one slow candidate gave the offset in about 60 milliseconds. Collisions between two user processes work the same way. Linux randomised bits 12 to 40 of user code; the 19 of them up to bit 30 can be recovered, which leaves 10 bits to guess (the paper's own count, 18 and 11, leaves out bit 30, although its measurement found that the BTB uses it).

The paper proposes defences. The operating system can randomise bits above the BTB's reach: with 2 MiB pages up to 26 bits of a kernel address can vary, bits 21 to 46, and the 16 above bit 30 give 65,536 positions that the BTB cannot tell apart (the paper, again leaving out bit 30, counts 17 bits, about 131,000). The hardware can tag entries with the full address, at a cost of 17 more bits per entry, or mix a secret value into the index hash, one per boot for the kernel and one per process (an address space identifier) for user code. Later processors took a related step for privilege levels: Intel's enhanced IBRS (indirect branch restricted speculation, described with the other controls in [the section on sharing](#sharing)) and Arm's CSV2 keep the BTB entries of different privilege modes apart, which is the mode tag of the program above.

<Quiz id="q3" />

## The return stack buffer {#rsb}

A function returns to wherever it was called from, and a BTB entry remembers only the last of those places. The RSB is a small stack inside the predictor: each call pushes the address after itself, and each return pops the top entry as its prediction. The real return address arrives later, from memory or from the return-address register, and confirms or squashes the guess.

The stack is small and circular. Intel's retpoline guidance relies on a minimum depth of 16 entries. AMD documents 32 entries for its Zen 2 cores (Family 17h Models 30h and later), of which one is unusable and each of two hardware threads gets 15, and 32 entries per thread for Zen 3. Koruyeh and colleagues note that low-end designs may have as few as 4. A call chain deeper than the RSB pushes over the oldest entries (overflow), and the returns beyond the depth find nothing valid (underflow). What the core does then differs:

- A core that simply keeps a circular pointer pops whatever stale address sits in the next slot.
- On Skylake-generation Intel cores, Intel states that a return with an empty RSB may be predicted by the indirect branch predictor instead. Koruyeh et al. report the same fallback on the Intel parts they checked and write that AMD appears not to use it.

In the toy model the fallback asks the BTB entry of the return, which stands in for Intel's indirect branch predictor; both are target tables that an attacker can train. The program runs a chain in which f1 calls f2 and so on down to f20 on a 16-entry RSB, twice under each policy (the fallback depends on what the BTB learned the first time), and then lets an attacker train a branch that aliases the BTB entry of f1's return.

```python title="rsb.py"
from predsim import RSB, BTB

DEPTH = 20                                         # f1 calls f2, which calls f3, ... down to f20
RET_AT = {k: 0x1000 + 0x40 * k for k in range(1, DEPTH + 1)}   # address of the ret in f(k)
BACK_TO = {k: 0x2000 + 0x40 * k for k in range(1, DEPTH + 1)}  # where f(k) really returns

def run(rsb, btb):
    for k in range(1, DEPTH + 1):
        rsb.push(BACK_TO[k])                       # every call pushes its return address
    wrong = {}
    for k in range(DEPTH, 0, -1):                  # f20 returns first, f1 last
        guess = rsb.pop()
        if guess is None:                          # empty stack: ask the BTB instead
            guess = btb.predict(RET_AT[k])
        if guess != BACK_TO[k]:
            wrong[f'f{k}'] = hex(guess) if guess else None
        btb.update(RET_AT[k], BACK_TO[k])          # the BTB learns where each ret went
    return wrong

for policy in ('wrap', 'empty'):
    btb = BTB(12, 8)
    print(f'{policy:5} first run:', run(RSB(16, policy), btb))
    print(f'{policy:5} again:    ', run(RSB(16, policy), btb))
btb.update(RET_AT[1] + 0x400000, 0x7000)          # attacker trains an alias of f1's ret
print('empty after alias:', run(RSB(16, 'empty'), btb))
```

```text output-of="rsb"
wrap  first run: {'f4': '0x2500', 'f3': '0x24c0', 'f2': '0x2480', 'f1': '0x2440'}
wrap  again:     {'f4': '0x2500', 'f3': '0x24c0', 'f2': '0x2480', 'f1': '0x2440'}
empty first run: {'f4': None, 'f3': None, 'f2': None, 'f1': None}
empty again:     {}
empty after alias: {'f1': '0x7000'}
```

The pushes of f17 to f20 overwrite the slots of f1 to f4, and the first 16 returns, from f20 back to f5, are predicted correctly. With the wrapping pointer, the returns of f4 down to f1 pop the slots that f20 down to f17 wrote and go to a wrong but plausible address inside the chain, on every run. With the fallback, the first run has no prediction for those four returns, and the second run predicts them all, because each `ret` always goes back to the same caller and the BTB has learned it. The fallback helps performance, but once an attacker has trained an alias of f1's `ret`, that return speculatively goes to 0x7000 instead of to f1's caller. A return that underflows is therefore exactly as exposed as an indirect jump, which is why the [Spectre v2](/spectre-branch-target-injection-and-bhi) defences on Skylake-generation cores had to be paired with refilling the RSB.

![Sixteen RSB slots in two rows of eight, numbered 1 to 16. Slots 1 to 4 hold the return addresses pushed by f17, f18, f19 and f20, which overwrote those of f1 to f4, and are shaded; slots 5 to 16 hold those of f5 to f16. A label says the top of stack is f20, in slot 4. Below, the returns in order: f20, f19 and so on down to f5, 16 returns, are predicted correctly; f4, f3, f2 and f1 underflow. Two arrows lead from the underflow box: with a wrapping pointer the returns pop the stale entries of f20, f19, f18 and f17; with the Skylake fallback each return asks the BTB entry of its own ret.](figures/rsb.svg)

*Figure 4. A 20-deep call chain on a 16-entry RSB. The last four returns underflow and are predicted from stale slots or from the BTB.*

The RSB also disagrees with the real stack without any overflow. Koruyeh et al. list the cases: software that removes or rewrites a return address (`longjmp`, exception unwinding, thread switches, or an attacker's own code), calls on a wrong path that push entries before being [squashed](/out-of-order-execution-for-attackers#squash), and entries left by another context that ran on the core before. Each makes a return speculate to an address someone else chose; the attacks and the defences, such as refilling the RSB with harmless entries at every switch, are in [the chapter on return speculation](/spectre-returns-rsb-retbleed-inception).

<Quiz id="q4" />

## Indirect branches and the branch history buffer {#indirect}

Jump tables, virtual method calls, function pointers and interpreter loops execute indirect branches whose target changes, and a BTB entry remembers only one target. An indirect predictor adds context. AMD's Zen 3 cores, part of Family 19h, have a 1536-entry indirect target array that chooses among a branch's targets using global history. Intel cores keep a **branch history buffer (BHB)**, a hash of the addresses of recent taken branches. Barberis et al. describe the BHB of older Intel cores as a shift register that, on every taken branch, shifts and XORs in folded bits of the branch's source and destination addresses. The indirect branch's address and the BHB together select and tag the entry that supplies the target.

The toy version has an 8-bit BHB. Every taken branch shifts it left by 2 bits and XORs in bits 3 and 2 of its own address, so after four taken branches all earlier history has been shifted out. The table has 16 entries, indexed by $(\text{PC}/4 \oplus \text{BHB}) \bmod 16$ and tagged by higher PC bits XOR the upper half of the BHB, and by the privilege mode, as enhanced IBRS does. A kernel dispatch jump at 0x3000 goes to 0x5000 when it is reached along path A and to 0x6000 along path B; the two paths differ only in their last taken branch.

```python title="bhb.py"
from predsim import IndirectPredictor

ip = IndirectPredictor()
DISPATCH = 0x3000                                  # one kernel indirect jump, two handlers
PATHS = {'A': ([0x104, 0x148, 0x18C, 0x1C4], 0x5000),     # taken branches before it, and its target
         'B': ([0x104, 0x148, 0x18C, 0x1C8], 0x6000)}

def walk(srcs):
    ip.clear_history()
    for src in srcs:
        ip.taken(src)
    return ip.bhb

for name, (srcs, target) in PATHS.items():         # the kernel trains its own entries (mode 1)
    walk(srcs)
    ip.update(DISPATCH, target, mode=1)
    print(f'path {name}: BHB {ip.bhb:08b}, entry {ip.slot(DISPATCH)}')
for name, (srcs, _) in PATHS.items():
    walk(srcs)
    print(f'kernel on path {name} predicts', hex(ip.predict(DISPATCH, mode=1)))
walk([0x9104, 0x9148, 0x918C, 0x91C8])             # user code: four taken jumps it placed
print('user BHB', f'{ip.bhb:08b}', '-> kernel dispatch predicts', hex(ip.predict(DISPATCH, mode=1)))
ip.clear_history()                                 # BHB cleared on entry to the kernel
print('cleared  -> kernel dispatch predicts', ip.predict(DISPATCH, mode=1))
```

```text output-of="bhb"
path A: BHB 01101101, entry (13, 6)
path B: BHB 01101110, entry (14, 6)
kernel on path A predicts 0x5000
kernel on path B predicts 0x6000
user BHB 01101110 -> kernel dispatch predicts 0x6000
cleared  -> kernel dispatch predicts None
```

The two paths leave BHB values 01101101 and 01101110, which select entries 13 and 14, so the one dispatch jump predicts both handlers correctly. Then user code executes four taken jumps at addresses it chose so that their bits 3 and 2 match path B's, and makes a system call. The kernel's dispatch jump is looked up with the user's history and predicts 0x6000, path B's handler, whatever path the kernel really took. The mode tag did its job: every entry the kernel uses was written by the kernel. The user chose which of them the kernel reads, because the history crossed the privilege boundary. Clearing the BHB on entry to the kernel removes that choice.

![On the left, the four taken branches of path B, at 0x104, 0x148, 0x18C and 0x1C8, each contribute 2 bits, 01, 10, 11 and 10, to the BHB, which reads 01101110 after shifting left by 2 and XORing in bits 3 and 2 of each address. The dispatch jump's address 0x3000 and the BHB enter a box labelled XOR, mod 16 and a box labelled tag hash. An arrow from the XOR box selects entry 14 of a 16-entry table with columns tag, mode and target. Entries 13 and 14 hold tag 6, mode K and the targets 0x5000 and 0x6000; K means kernel mode. A note says that user branches before a system call fill the same BHB.](figures/bhb.svg)

*Figure 5. The toy BHB holds the last four taken branches. With the dispatch jump's address it selects and tags an entry of the indirect predictor.*

The real structures are larger. Barberis et al. found that the last 29 taken branches determine the BHB on an Intel Core i7-10700K and the last 66 on 11th-generation Core processors, and that controlling only the oldest 9 or 8 of them, the user's branches just before the system call, was enough to produce a colliding BTB tag. In 2022 they used this, under the name **Branch History Injection**, to make the kernel's own indirect branches speculatively jump to a gadget in kernel code despite enhanced IBRS, leaking kernel memory at 160 bytes per second (USENIX Security). Intel's guidance states that on many current Intel processors the BHB itself is not isolated between modes, and its fixes are a BHB-clearing instruction sequence on kernel entry and a control bit, BHI_DIS_S, that stops kernel indirect branches from using predictions selected by user history. The attack and its mitigations belong to [the Spectre v2 chapter](/spectre-branch-target-injection-and-bhi).

<Quiz id="q5" />

## Training a predictor {#training}

Training means executing branches so that, when the victim's branch is looked up, the entry holds what the attacker wants. Canella et al. classify mistraining by two choices. The attacker trains either in the victim's address space or in its own process, and either in place, by running the victim's branch itself as [Spectre v1](/spectre-bounds-check-bypass#mistraining) does (or, from another process, a branch at the same virtual address), or out of place, by running a different branch at a congruent address, one that agrees with the victim's on every bit the predictor uses.

The steps depend on the structure:

| Structure | One training step | Steps needed in the toy models |
|---|---|---|
| PHT counter | run a congruent branch, with a congruent history, in the wanted direction | at most 2 to turn a counter from one strong state to a prediction the other way |
| BTB entry | run a branch with the same index and tag to the wanted target | 1 |
| RSB | execute a call, or let the victim's returns underflow | 1 per entry; 16 to fill the stack |
| BHB | execute a taken branch with chosen address bits | 4 to set the whole history |

The PHT row is the 2-bit counter's hysteresis at work: from 3, strongly taken, one not-taken outcome gives 2, still predicting taken, and a second gives 1, predicting not taken. BranchScope's three priming runs are one more than needed, so that the counter is at 0 whatever state it started in.

Reading predictor state back is the other half. The attacker runs its own branch and learns whether it was predicted correctly, from a performance counter for mispredictions or by timing it with a [cycle counter](/timing-as-a-signal-and-cycle-counters#reading-time). The signal is the misprediction penalty: about 9 cycles for a wrong BTB target in the Jump over ASLR measurements, and 11 to 18 cycles for a full misprediction on AMD Zen 3 cores, 13 in the common case. Against a real system's noise, a few cycles take [many repetitions](/timing-as-a-signal-and-cycle-counters#noise) to see.

<Quiz id="q6" />

## Who shares which predictor {#sharing}

Everything that runs on a physical core uses its predictor unless the hardware separates the users: threads of one process, processes that take turns on the core, two hardware threads running at once ([simultaneous multithreading](/smt-and-shared-microarchitectural-state#smt-recap), SMT), user code and the kernel it calls, a virtual machine and its hypervisor, and an enclave and the code around it. The question for each structure is whether its entries carry anything that tells these domains apart. The sizes for BOOM, the Berkeley Out-of-Order Machine, come from an open-source RISC-V core whose predictor is published as RTL.

| Structure | Toy model | Published sizes | Selected by | Checked by | Separation available |
|---|---|---|---|---|---|
| PHT | 16 counters | BOOM: 4096 counters, 23 history bits | PC bits XOR history | nothing (gshare), partial tag (TAGE) | none of the controls below; constant-time code |
| BTB | 4096 sets, 2 ways | AMD Zen 3: 1024 and 6656 entries in two levels; BOOM: 512 sets, 4 ways, 2 banks | PC bits | partial tag (Haswell: address bits 0 to 30 used) | mode tag (enhanced IBRS, CSV2); flush (IBPB); SMT split (STIBP) |
| RSB | 16 entries | Intel at least 16; AMD Zen 2: 32, 15 per thread with SMT; AMD Zen 3: 32 per thread | stack top | nothing | per-thread stacks; refilling by software |
| Indirect predictor and BHB | 16 entries, last 4 branches | AMD Zen 3: 1536 entries; Intel BHB: last 29 or 66 taken branches | PC and history | partial tag; mode with enhanced IBRS | BHB clearing; BHI_DIS_S |

Four x86 controls change rows of this table, and Arm has equivalents. After an **indirect branch prediction barrier (IBPB)**, indirect branches executed before it cannot influence later predictions; operating systems issue it when switching between processes or virtual machines that must not influence each other. **Single thread indirect branch predictors (STIBP)** stops one hardware thread's indirect branches from steering the other thread's predictions. **Indirect branch restricted speculation (IBRS)** stops software in a less privileged predictor mode (x86-64 has four: user and supervisor, each for host and guest) from controlling the indirect predictions of a more privileged one. The original IBRS had to be set on every entry to the kernel; enhanced IBRS is set once at boot, and Arm's CSV2 gives the same guarantee. All of them protect targets: none separates PHT counters, and the BHB needed the separate fixes above. Their use and cost are in [the Spectre v2 chapter](/spectre-branch-target-injection-and-bhi).

Separation by flushing has a price: after a flush, every branch whose prediction depended on the lost state is mispredicted, or for a direct branch resteered at decode, until it is relearned.

**Problem.** A server process has a working set of 2000 branches. The kernel flushes all predictor state on every switch to this process, which happens 1000 times per second on a core running at 3 GHz. Assume each of the 2000 branches is mispredicted exactly once after each flush, at the common-case penalty of 13 cycles. What fraction of the core's cycles does the flushing cost?

> [!SOLUTION] Show solution
>
> 1. Cycles lost per switch: each branch costs one misprediction,
>
>    $$
>    2000 \times 13 = 26\,000 \text{ cycles}.
>    $$
>
> 2. Cycles lost per second, at 1000 switches per second:
>
>    $$
>    26\,000 \times 1000 = 2.6 \times 10^{7} \text{ cycles}.
>    $$
>
> 3. Fraction of a 3 GHz core:
>
>    $$
>    \frac{2.6 \times 10^{7}}{3 \times 10^{9}} \approx 0.87\%.
>    $$
>
> The cost grows with both the working set and the switch rate. The figure is an estimate. A branch whose default prediction happens to be right costs nothing, and a direct branch costs only a shorter decode resteer. A branch whose history-indexed entries are lost may be mispredicted more than once.

<Quiz id="q7" />

<Quiz id="q8" />

## Where the toy models stop {#limits}

The models of this chapter index with a few address bits and a plain XOR. Real predictors hash more bits through functions that vendors do not publish, so what is known about commercial cores comes from reverse engineering and holds only for the processors measured. Real front ends also predict per fetch block: AMD's Zen 3 BTB is looked up with the previous fetch block's address, and one entry can hold two branches. For open RISC-V cores such as BOOM, the index and tag functions can be read from the RTL instead of measured, and isolation can be tested in simulation.

The next chapter turns to the back end of the core: [the store buffer, store-to-load forwarding and the fill buffers](/memory-pipeline-for-attackers#lsq).

## Sources {#sources}

- S. McFarling, "Combining Branch Predictors", WRL Technical Note TN-36, Digital Equipment Corporation, 1993.
- A. Seznec and P. Michaud, "A case for (partially) TAgged GEometric history length branch prediction", Journal of Instruction-Level Parallelism, 2006.
- D. Evtyushkin, D. Ponomarev and N. Abu-Ghazaleh, "Jump over ASLR: Attacking Branch Predictors to Bypass ASLR", IEEE/ACM MICRO 2016.
- D. Evtyushkin, R. Riley, N. Abu-Ghazaleh and D. Ponomarev, "BranchScope: A New Side-Channel Attack on Directional Branch Predictor", ASPLOS 2018.
- E. M. Koruyeh, K. Khasawneh, C. Song and N. Abu-Ghazaleh, "Spectre Returns! Speculation Attacks using the Return Stack Buffer", USENIX WOOT 2018.
- C. Canella et al., "A Systematic Evaluation of Transient Execution Attacks and Defenses", USENIX Security 2019.
- A. Gonzalez, B. Korpan, J. Zhao, E. Younis and K. Asanović, "Replicating and Mitigating Spectre Attacks on a Open Source RISC-V Microarchitecture", CARRV 2019.
- E. Barberis, P. Frigo, M. Muench, H. Bos and C. Giuffrida, "Branch History Injection: On the Effectiveness of Hardware Mitigations Against Cross-Privilege Spectre-v2 Attacks", USENIX Security 2022.
- Intel, "Retpoline: A Branch Target Injection Mitigation" and "Branch History Injection and Intra-mode Branch Target Injection", software security guidance.
- AMD, Software Optimization Guides for Family 17h Models 30h and Greater and for Family 19h processors (Zen 2 and Zen 3).
- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture.
