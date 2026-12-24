---
title: "Stopping Spectre v1: Fences, Index Masking, Speculative Load Hardening and Their Costs"
slug: "spectre-v1-mitigations"
date: "2026-12-24"
updated: "2026-12-24"
description: "Three software defences stop the bounds check bypass: a barrier that halts speculation, a branchless mask that clamps the index, and speculative load hardening that poisons values on a mispredicted path. This chapter works each one through on a simulated core, shows what compilers emit for x86, Arm and RISC-V, and compares what they cost."
tags: [hardware-security, spectre, transient-execution, mitigations, lfence, speculative-load-hardening, riscv]
series: "hardware-security"
series_order: 88
teaches: [hws-speculation-barriers, hws-index-masking, hws-speculative-load-hardening, hws-spectre-v1-mitigation-cost]
mentions: [hws-spectre-v1, hws-branchless-select]
prerequisites: [spectre-bounds-check-bypass]
merged_from: []
---

[Spectre v1](/spectre-bounds-check-bypass) needs three things from the victim: a bounds check that the branch predictor gets wrong, an access load that uses the unchecked index, and a transmit load whose address depends on the byte just read. The previous chapter ran that gadget on a small simulated core and read the secret "Ossifrage" out of the cache. This chapter takes the same gadget and the same core and breaks the chain in three different ways. A **speculation barrier** stops the processor from running ahead of the check. **Index masking** computes a safe index without a branch, so there is nothing to mispredict. **Speculative load hardening** lets the processor run ahead but poisons every value it loads on a mispredicted path. The three differ in what they cost, and choosing between them is a common practical question.

**Prerequisites:** [the bounds-check gadget and the simulated core](/spectre-bounds-check-bypass), and the [five-step model](/transient-execution-attacks-model) of transient execution attacks.

## The three loads a defence can cut {#where}

Here is the victim again. `array1` holds 16 bytes, the bound `array1_size` is slow to load because the attacker has evicted it, and the attacker passes $x = 100$, which reaches the secret 100 bytes past the start of `array1`.

$$
\begin{aligned}
&\texttt{if (x < array1\_size)}\\
&\quad\texttt{y = array2[array1[x] * 256];}
\end{aligned}
$$

While the bound is on its way from memory, the predictor guesses "in bounds" and the core runs the body. The access load reads the secret byte 79, the letter O, and the transmit load caches slot 79 of `array2`. When the bound arrives the branch resolves, the core squashes the body, and the cache keeps slot 79.

A defence has to make sure that no value read with an unchecked index reaches the address of a later load. There are three places to act.

- **Before the access.** A barrier right after the branch keeps every load that uses `x` waiting until the check is decided, so the secret is never read.
- **At the index.** Index masking makes the index safe whatever the branch predicts, so the access may run early but reads only in-bounds data.
- **Between access and transmit.** Speculative load hardening lets the access read the secret but replaces the value by a constant before anything depends on it.

![The gadget as three lines of code, with three candidate positions marked. Position A sits before the bounds check: a barrier there does nothing, because the branch after it is still predicted. Position B sits after the check and before the access load array1[x]: a barrier there stops both loads, and on Arm the CSEL and CSDB pair goes here. Position C sits between the access load and the transmit load array2[v * 256]: a barrier there stops the transmit, but the secret has already been read into a register.](figures/fence-placement.svg)

*Figure 1. Where a barrier can go in the gadget. Only position B keeps the secret out of registers as well as out of the cache.*

For a barrier the position matters. Before the check (position A in Figure 1) it achieves nothing, because the branch after it is predicted as usual. Between the access and the transmit (position C) it stops this gadget's cache footprint, but the secret is already in a register, where a secret-dependent branch or port contention may still expose it. The vendors recommend position B: on the guarded path, after the branch and before the first load whose address uses the untrusted index.

## Speculation barriers: LFENCE, CSDB and SB {#barriers}

A **speculation barrier** is an instruction that keeps younger instructions from executing, even speculatively, until older instructions have reached a defined point. Each architecture defines that point differently.

**x86: LFENCE.** Intel's guidance from January 2018, the white paper "Analysis of Speculative Execution Side Channels", recommends `lfence` for the bounds check bypass. Serializing instructions and `lfence`, the paper explains, both stop younger instructions from executing, even speculatively, before older ones [retire](/out-of-order-execution-for-attackers#engine), and `lfence` is the cheaper. Placed after the bounds check, it keeps the access load from executing until the branch has retired. On a mispredicted path the `lfence` is itself wrong-path work, so it is squashed with everything after it when the branch resolves, and the access never runs.

AMD processors did not originally guarantee that property. AMD's 2018 white paper on managing speculation describes a model-specific register bit that makes `lfence` "dispatch serializing", which means that instruction dispatch stops until the `lfence` is the oldest instruction in the machine. Operating systems set the bit, and the Linux kernel uses `lfence` as its barrier only on processors where it has this meaning.

**Arm: CSEL with CSDB.** Arm's white paper "Cache Speculation Side-channels" defines a barrier called CSDB, consumption of speculative data barrier. CSDB still allows control-flow speculation. What it forbids is narrower: no instruction after it, other than a branch, may execute speculatively using a predicted data value or predicted condition flags from an instruction before it that has not been resolved. CSDB is therefore used together with a conditional select that forces the index to zero when the comparison fails:

```text
    LDR  X1, [X2]          ; X1 = arr1->length
    CMP  X0, X1            ; X0 = the untrusted offset
    BGE  out_of_range
    CSEL X0, XZR, X0, GE   ; X0 = 0 if the offset is out of range
    CSDB                   ; the CSEL result may not be predicted
    LDRB W4, [X5, X0]      ; the access load
```

Suppose the core predicts the `BGE` not taken for an offset of 100 and a length of 16. The `CSEL` needs the real flags of the comparison, which depend on the length load. Without CSDB, a processor that predicts flag values could guess them and let the load run with offset 100. With CSDB, the load has to wait for the true flags, and the true flags select zero. Arm states that this pair is sufficient on all its implementations, current and future. Where code generation makes the pair impractical, the white paper falls back on `DSB SYS` followed by `ISB`, which stops speculation but costs much more. Later the architecture added a direct barrier, SB, optional from Armv8.0 and mandatory from Armv8.5. It stops instructions after it from executing speculatively until the instructions before it have completed.

**What a barrier costs.** A barrier's cost has two parts. The first is the instruction itself: measured back to back, one `lfence` completes about every 4 cycles on Intel Skylake, every 12 on the performance cores of Alder Lake and every 10 on AMD Zen 3, according to the uops.info measurements. The second part is larger. Everything younger than the barrier waits for everything older, so the barrier turns the latency of the slowest older instruction, such as a bound load that misses for 200 cycles, into a stall that speculation would have hidden. Barriers are therefore cheap only where they are rare.

**Where barriers are used.** The Linux kernel uses one at a few chosen places, through its `barrier_nospec()` macro, which is `lfence` on x86. The best known was the copy from user space, where a barrier after `access_ok()` kept the copy from running ahead of the check; since late 2024, x86-64 Linux instead forces a bad user pointer to all ones with `cmp` and `sbb`, a mask of the kind described in the next section, because the barrier was too slow. Compilers can also insert barriers. Microsoft's `/Qspectre` option adds `lfence` where its static analysis recognises a gadget, and GCC offers a builtin, `__builtin_speculation_safe_value`, that returns its argument once speculation has resolved.

<Quiz id="q1" />

<Quiz id="q2" />

## Index masking {#masking}

A barrier stops all speculation after the branch, including useful work. **Index masking** removes the dependence on the branch's prediction instead. The idea is to compute, with ordinary arithmetic and no branch, a mask that is all ones when the index is in bounds and zero when it is not, and to AND the index with it, a [branchless select](/constant-time-programming#select) of the kind constant-time code uses. Arithmetic is not predicted (on processors without value prediction), so the masked index is correct even on a mispredicted path. An out-of-bounds index becomes 0, and the access reads element 0, which the program reads anyway.

The Linux kernel provides this as `array_index_nospec(index, size)`, documented as returning an index bounded to the range from 0 to `size` minus 1 even under speculation. Its portable C version computes the mask from the sign bit of one expression:

$$
\mathit{mask} = \lnot\,(x \mathbin{|} (n - 1 - x)) \gg 63
$$

where $n$ is the array size, the arithmetic is on unsigned 64-bit values, and the shift is an arithmetic shift of the value read as a signed number, which copies the top bit into all 64 positions.

**Why it works, with 8-bit numbers.** The same formula works at any width, so take 8 bits, a size of 16 and the shift by 7. For $x = 3$, the value $n - 1 - x = 12$ is `00001100`, and $x$ is `00000011`. Their OR is `00001111`, whose top bit is 0. Inverted, the top bit is 1, and the arithmetic shift spreads it into `11111111`. The masked index is 3. For $x = 100$, the subtraction wraps: $15 - 100 = -85$, which modulo 256 is 171, or `10101011`. Its top bit is already 1, so the OR with $x$ = `01100100` keeps it, the inversion clears it, and the mask is `00000000`. The masked index is 0.

In general, if $x < n$ then both $x$ and $n - 1 - x$ lie between 0 and $n - 1$, so neither has its top bit set as long as $n$ is at most $2^{63}$. If $x \ge n$, either $x$ itself is at least $2^{63}$, or the subtraction wraps around to a value with the top bit set. Either way the OR has its top bit set and the mask is zero.

![Index masking computed step by step in 8 bits for a 16-element array, in two columns. Left, x = 3: n − 1 − x = 12 is 00001100, x is 00000011, their OR is 00001111 with top bit 0, the mask after inversion and arithmetic shift is 11111111, and x AND mask is 3. Right, x = 100: n − 1 − x wraps to 171, which is 10101011, x is 01100100, their OR is 11101111 with top bit 1, the mask is 00000000, and x AND mask is 0. A note says that no branch is predicted, because the mask is data that flows into the load address.](figures/masking.svg)

*Figure 2. The mask is computed by arithmetic, so a mispredicted branch cannot change it. An out-of-bounds index becomes 0.*

The program below uses the same formula in 64 bits on the chapter's array, including the huge "negative" index $2^{64} - 100$.

```c title="nospec.c"
#include <stdint.h>
#include <stdio.h>

uint8_t array1[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
uint64_t array1_size = 16;

/* All ones when index < size and zero otherwise, computed without a branch. */
uint64_t index_mask(uint64_t index, uint64_t size) {
    __asm__("" : "+r"(index));      /* the compiler must not assume index < size */
    return (uint64_t)(~(int64_t)(index | (size - 1 - index)) >> 63);
}

int main(void) {
    uint64_t tries[] = {3, 15, 16, 100, UINT64_MAX - 99};
    for (int i = 0; i < 5; i++) {
        uint64_t x = tries[i], m = index_mask(x, array1_size);
        printf("x = %llu: mask %s, x & mask = %llu, array1[x & mask] = %d\n",
               (unsigned long long)x, m ? "all ones" : "zero",
               (unsigned long long)(x & m), array1[x & m]);
    }
    return 0;
}
```

```text output-of="nospec.c"
x = 3: mask all ones, x & mask = 3, array1[x & mask] = 4
x = 15: mask all ones, x & mask = 15, array1[x & mask] = 16
x = 16: mask zero, x & mask = 0, array1[x & mask] = 1
x = 100: mask zero, x & mask = 0, array1[x & mask] = 1
x = 18446744073709551516: mask zero, x & mask = 0, array1[x & mask] = 1
```

The program has no bounds check at all, yet every read stays inside the array. In the kernel the mask is applied inside the ordinary check, to the index the check has just accepted, so the architectural behaviour is unchanged and only the transient behaviour is fixed.

Three details make the helper correct in practice.

- **The compiler must not see through it.** Inside the `if`, the compiler knows that $x < n$ and could prove that the mask is all ones and delete it. The kernel hides the index from the optimiser, as the empty `__asm__` statement does in the program, so the mask is always computed.
- **The shift is implementation-defined.** Converting a large unsigned value to a signed type, and shifting a negative value right, are both implementation-defined in the C standard. GCC and Clang define them as two's-complement conversion and arithmetic shift, which the formula needs. Architectures override the C version with two instructions that compute the same mask from the comparison's borrow: `cmp` and `sbb` on x86, and on 64-bit Arm `cmp` and `sbc` followed by `csdb`, for the reason given in the previous section.
- **Element 0 must be harmless.** A masked out-of-bounds index reads element 0 transiently. That is fine for an array of data the caller could read anyway, but not if element 0 is itself sensitive.

**A cheaper variant for managed languages.** In January 2018 Filip Pizlo described the index masking used in WebKit's JavaScript engine. The mask there is fixed per array: the array's length rounded up to the next power of two, minus one, so the access is `array[x & mask]` with no comparison. For a 40-element array the mask is 63, so a transient read can reach indices up to 63, which is 24 elements beyond the 40 that exist. WebKit reported no measurable slowdown on the Speedometer and ARES-6 benchmarks and less than 2.5% on JetStream.

Masking protects one index at one site, and someone has to decide which sites need it. It does nothing for a pointer that is loaded transiently, and a speculative out-of-bounds store of [Spectre 1.1](/spectre-bounds-check-bypass#spectre-1-1) is bounded only if its index is masked too.

<Quiz id="q3" />

## Speculative load hardening {#slh}

Masking needs a person to find each vulnerable index. In 2018 Chandler Carruth at Google designed a compiler transformation for LLVM that needs no such list: **speculative load hardening** (SLH). It does not stop speculation. It keeps a register, the **predicate state**, that is zero on a correctly predicted path and all ones on a mispredicted one, and it ORs that state into every value loaded from memory before the value can be used.

> [!DEFINITION] Speculative load hardening
> A compiler transformation that tracks, in a register, whether the current path was reached through a mispredicted conditional branch, and uses that predicate state to replace the result (or the address) of every load with an invalid value on a mispredicted path, so that values read transiently cannot influence later loads or branches.

**Tracking the state.** The state starts at zero. At every conditional branch, the compiler adds to each successor block a conditional move (`cmov` on x86) that tests the opposite of the condition that leads into that block. Consider the bounds check, compiled as "jump to the reject path if $x \ge n$".

- At the top of the in-bounds block the compiler puts "if $x \ge n$, state = all ones". On a correct path the condition is false and the state stays 0. On a mispredicted path the processor is in the in-bounds block although the comparison says $x \ge n$, so the move fires.
- At the top of the reject block it puts the mirror image, "if $x < n$, state = all ones".

The conditional move is arithmetic on the real comparison result, which, like the mask of the previous section, does not depend on the branch's prediction. Each move only ever writes all ones, so once the state is all ones it stays so.

**Hardening the loads.** LLVM prefers to harden the **loaded value**: right after a load, OR the state into the result. On the correct path the value is unchanged; on a mispredicted path every bit becomes 1. When the value cannot be hardened, for example because the load feeds a comparison or an indirect jump directly, LLVM hardens the **address** instead, ORing the state into the pointer so that a mispredicted path computes an address just below the top of the address space, or, once a displacement is added, one that wraps to a small address near zero; neither region should be mapped with secrets.

**A worked example.** Take $x = 100$, $n = 16$ and the predictor trained to "in bounds".

1. The state is 0 when the function starts.
2. The core predicts the branch, enters the in-bounds block and executes `if (x >= n) state = all ones`. The comparison $100 \ge 16$ is true, so the state becomes all ones as soon as the bound arrives.
3. The access load reads 79. Hardening gives $79 \mathbin{|} 255 = 255$ in the byte.
4. The transmit load touches slot 255 of `array2`, whatever the secret was.
5. The branch resolves, and everything is squashed. The receiver finds slot 255 cached on every attempt, which tells it nothing about the secret.

For a valid $x = 3$, the comparison is false, the state stays 0, the access reads 4, and $4 \mathbin{|} 0 = 4$. The hardened code computes exactly what the original computed.

![The bounds check as a flow graph with the predicate state register drawn alongside. The bound load and the comparison feed a conditional branch. The in-bounds block begins with cmov: state = all ones if x ≥ n; then v = array1[x]; then v = v OR state; then the load of array2[v × 256]. The reject block begins with cmov: state = all ones if x < n. A worked column for x = 100 and n = 16 shows the state going from 0 to all ones, the access returning 79, the hardened value 79 OR 255 = 255, and the transmit touching slot 255. At the function's return the state is folded into the high bits of the stack pointer for the caller.](figures/slh.svg)

*Figure 3. Speculative load hardening on the gadget. A mispredicted path turns every loaded byte into 255 before it can choose a cache line.*

**Across calls.** A function cannot tell from its own branches whether its caller was already on a mispredicted path, so LLVM passes the state in the high bits of the stack pointer, which a correct stack pointer has clear. Before a call or return it ORs the state into `rsp`, and the callee recovers it with an arithmetic shift of `rsp` by 63.

**Measured cost.** Carruth's documentation reports the overhead of SLH against the earlier approach of putting an `lfence` on both successors of every conditional branch, measured on Haswell servers. On Google's microbenchmark suite, the `lfence` build lost 74.8% of its performance and the SLH build 36.4%; on a large server application measured in queries per second, `lfence` lost 62% and SLH 29%. The documentation estimates SLH's overhead for typical programs at between 10% and 50%.

**What SLH does not cover.** Secrets that are already in registers are not protected, because SLH hardens only loads. Loads with fixed addresses are not hardened, so the low 2 GiB of the address space and the regions near executable code should hold no secrets. Indirect calls and jumps are left to the retpolines of [Spectre v2](/spectre-branch-target-injection-and-bhi). Clang offers SLH through the option `-mspeculative-load-hardening` for x86-64 and 64-bit Arm.

> [!REALRUN] On a real machine
> Clang 21 compiles the victim of the previous chapter with `-mspeculative-load-hardening`. For x86-64 at `-O2` the function becomes:
>
> ```text output-of="slh"
> x86-64 with -mspeculative-load-hardening:
>     movq    %rsp, %rcx
>     movq    $-1, %rdx
>     sarq    $63, %rcx
>     movl    array1_size(%rip), %esi
>     movl    $-1, %eax
>     cmpq    %rsi, %rdi
>     jae     .LBB0_1
>     cmovaeq %rdx, %rcx
>     leaq    array1(%rip), %rax
>     movzbl  (%rdi,%rax), %eax
>     orl     %ecx, %eax
>     movl    %eax, %edx
>     shll    $8, %edx
>     leaq    array2(%rip), %rsi
>     movzbl  (%rdx,%rsi), %edx
>     orb     %cl, %dl
>     movb    %dl, y(%rip)
>     jmp     .LBB0_3
> .LBB0_1:
>     cmovbq  %rdx, %rcx
> .LBB0_3:
>     shlq    $47, %rcx
>     orq     %rcx, %rsp
>     retq
> RISC-V with -mspeculative-load-hardening: 16 instructions,
>     identical to the build without the option
> ```
>
> The first three lines recover the caller's state from the top bit of `rsp` into `rcx` and put all ones in `rdx`. After the comparison, `cmovaeq` on the in-bounds path and `cmovbq` on the reject path set the state when the branch went the wrong way. `orl %ecx, %eax` hardens the byte read from `array1`, so the address of the second load uses a poisoned value, and `orb %cl, %dl` hardens the byte read from `array2` before it is stored. The last two instructions fold the state back into the high bits of `rsp` for the caller. The RISC-V build shows that LLVM has no SLH implementation for RISC-V: the option is accepted and changes nothing.

<Quiz id="q4" />

## The defences on the simulated core {#simulated}

The three defences can now be run on the same toy core as [the previous chapter](/spectre-bounds-check-bypass#simulated). One assumption changes: a real core needs a few cycles after a branch resolves to throw away the wrong-path work, so the model squashes 10 cycles after the branch resolves instead of at once. Instructions issue as soon as their inputs are ready. The other assumptions are those of the previous chapter: a cache hit costs 4 cycles, a miss 200, a load fills its line when it issues, and a squash keeps the cache. Each defence becomes a few lines of the victim:

```python id="specsim-modes"
            start = 1 if guess else resolve
            if self.mode == 'fence':
                start = None if wrong else resolve       # nothing passes the fence before the branch retires
            if start is not None:
                t, idx = start, x
                if self.mode == 'mask':                  # mask ready at lat + 1, index & mask at lat + 2
                    t, idx = max(t, lat + 2), (x if inb else 0)
                if stop is None or t < stop:
                    a = (ARRAY1 + idx) % MEM_BYTES       # address arithmetic wraps, as with size_t
                    k, t2 = self.mem[a], t + self.cache.load(a) + 1
                    self.log.append((t, 'load array1[%d] issued' % idx))
                    if self.mode == 'slh':               # state ready at lat + 1, value | state at lat + 2
                        t2, k = max(t2, lat + 2), (k | 0xFF if wrong else k)
                    if stop is None or t2 < stop:
                        end = max(end, t2 + self.cache.load(ARRAY2 + k * STRIDE))
                        self.log.append((t2, 'load array2[%d * 256] issued' % k))
```

Here `lat` is the bound load's latency, the branch resolves at `resolve`, one cycle later, and wrong-path work must issue before `stop`, 10 cycles after that. A fence moves the access load to `resolve` on a correct path and removes it on a wrong path. The mask makes the access wait for the bound, two cycles of arithmetic after it arrives, and replaces an out-of-bounds index by 0. SLH lets the access run at once but makes the transmit wait for the state and ORs it into the byte.

<details><summary>Full program</summary>

```python id="specsim-full"
"""A toy speculative core for the Spectre v1 chapters, extended with three defences. It is a simulation and models
no real processor.

One conditional branch (the bounds check) guards two dependent loads. The core predicts the branch with 2-bit
counters, runs the predicted path while the bound is still being loaded, and squashes the wrong-path work SQUASH
cycles after the branch resolves. A squash restores the registers and leaves the cache as it is. Instructions issue
as soon as their inputs are ready. The victim can be hardened with a fence, an index mask or load hardening.
"""
import random

HIT, MISS = 4, 200          # load latency in cycles: line cached, line fetched from DRAM
LINE = 64                   # bytes per cache line
STRIDE = 256                # bytes between the probe slots of array2
ARRAY1, SECRET, SIZE_ADDR, ARRAY2 = 1000, 1100, 2000, 8192
MEM_BYTES = ARRAY2 + 256 * STRIDE
BRANCH_PC = 0x40            # address of the bounds-check branch; it picks the predictor counter
THRESHOLD = 100             # the receiver calls a reload of at most 100 cycles a hit
SQUASH = 10                 # cycles from the branch resolving to the wrong-path work being thrown away
MODES = ('none', 'fence', 'mask', 'slh')


class Cache:
    """The set of cached line numbers. A load fills its line; nothing is evicted except by flush."""
    def __init__(self):
        self.lines = set()

    def cached(self, addr):
        return addr // LINE in self.lines

    def load(self, addr):
        lat = HIT if self.cached(addr) else MISS
        self.lines.add(addr // LINE)
        return lat

    def flush(self, addr):
        self.lines.discard(addr // LINE)


class Predictor:
    """2-bit saturating counters indexed by branch-address bits; a counter of 2 or 3 predicts 'in bounds'."""
    def __init__(self, entries=16, start=1):
        self.ctr = [start] * entries

    def slot(self, pc):
        return (pc >> 2) % len(self.ctr)

    def predict(self, pc):
        return self.ctr[self.slot(pc)] >= 2

    def update(self, pc, inb):
        i = self.slot(pc)
        self.ctr[i] = min(3, self.ctr[i] + 1) if inb else max(0, self.ctr[i] - 1)


class Core:
    def __init__(self, secret=b'Ossifrage', mode='none', work=0, squash=SQUASH):
        assert mode in MODES
        self.mem = bytearray(MEM_BYTES)
        self.mem[ARRAY1:ARRAY1 + 16] = bytes(range(1, 17))
        self.mem[SECRET:SECRET + len(secret)] = secret
        self.mem[SIZE_ADDR] = 16
        self.cache, self.bp = Cache(), Predictor()
        self.mode, self.work, self.squash = mode, work, squash   # work: a chain of independent instructions
        self.log = []

    def victim(self, x):
        """if (x < array1_size) y = array2[array1[x] * 256], hardened by self.mode; returns the cycle it ends"""
        lat = self.cache.load(SIZE_ADDR)                 # the bound arrives at cycle lat
        resolve = lat + 1                                # compare and branch one cycle later
        guess, inb = self.bp.predict(BRANCH_PC), x < self.mem[SIZE_ADDR]
        wrong = guess and not inb                        # running the body although x is out of bounds
        stop = resolve + self.squash if wrong else None  # wrong-path work must issue before this cycle
        self.log = [(0, 'predict %s; bound takes %d cycles' % ('in bounds' if guess else 'out', lat))]
        end = resolve
        if guess or inb:
            start = 1 if guess else resolve
            if self.mode == 'fence':
                start = None if wrong else resolve       # nothing passes the fence before the branch retires
            if start is not None:
                t, idx = start, x
                if self.mode == 'mask':                  # mask ready at lat + 1, index & mask at lat + 2
                    t, idx = max(t, lat + 2), (x if inb else 0)
                if stop is None or t < stop:
                    a = (ARRAY1 + idx) % MEM_BYTES       # address arithmetic wraps, as with size_t
                    k, t2 = self.mem[a], t + self.cache.load(a) + 1
                    self.log.append((t, 'load array1[%d] issued' % idx))
                    if self.mode == 'slh':               # state ready at lat + 1, value | state at lat + 2
                        t2, k = max(t2, lat + 2), (k | 0xFF if wrong else k)
                    if stop is None or t2 < stop:
                        end = max(end, t2 + self.cache.load(ARRAY2 + k * STRIDE))
                        self.log.append((t2, 'load array2[%d * 256] issued' % k))
                if not wrong:
                    end = max(end, start + self.work)    # the rest of the function, independent of the loads
        if wrong:
            self.log.append((resolve, 'branch resolves: x out of bounds'))
            self.log.append((stop, 'squash'))
        self.bp.update(BRANCH_PC, inb)
        return end


def flush_array2(cache):
    for s in range(256):
        cache.flush(ARRAY2 + s * STRIDE)


def probe(cache, rng=None, sd=0.0):
    """The reload step of Flush+Reload: time every slot of array2 in a mixed order; return the fast ones."""
    fast = []
    for i in range(256):
        s = (i * 167 + 13) & 255                         # an odd multiplier visits every slot once
        t = cache.load(ARRAY2 + s * STRIDE) + (rng.gauss(0, sd) if rng else 0.0)
        if t <= THRESHOLD:
            fast.append(s)
    return sorted(fast)


def read_byte(core, x, rounds=10, train=5, rng=None, sd=0.0):
    """Train, flush, attack once, probe; repeat. Returns (best slot, its score, runner-up score)."""
    score = [0] * 256
    for r in range(rounds):
        for j in range(train):
            core.cache.flush(SIZE_ADDR)
            core.victim((r + j) % 16)                    # in-bounds calls train the predictor
        flush_array2(core.cache)
        core.cache.flush(SIZE_ADDR)
        core.victim(x)
        for s in probe(core.cache, rng, sd):
            score[s] += 1
    order = sorted(range(256), key=lambda s: (-score[s], s))
    return order[0], score[order[0]], score[order[1]]


def clear(best, runner_up):
    """Kocher et al.'s rule for a clear result: the best score is at least twice the runner-up plus 5."""
    return best >= 2 * runner_up + 5


def make_rng(seed):
    return random.Random(seed)
```

</details>

The attacker's program makes one attack call with $x = 100$ per defence, listing the loads that issued before the squash and the slots the receiver finds fast. Then it reads all nine secret bytes through Gaussian timing noise (standard deviation 40 cycles, 10 rounds per byte), using the clear-result rule of Kocher et al.: the best slot must score at least twice the runner-up plus 5.

```python title="mitigate.py"
from specsim import Core, MODES, SQUASH, flush_array2, probe, read_byte, clear, make_rng, ARRAY1, SECRET, SIZE_ADDR

def one_round(mode):                    # train, flush, then x = 100 with the bound slow and the secret cached
    core = Core(mode=mode)
    for x in range(5):
        core.victim(x)
    flush_array2(core.cache)
    core.cache.flush(SIZE_ADDR)
    core.cache.load(SECRET)
    core.victim(SECRET - ARRAY1)
    issued = ', '.join(f'{w[5:-7]} at {t}' for t, w in core.log if w.endswith('issued'))
    return issued or 'nothing', probe(core.cache)

print(f'squash {SQUASH} cycles after the branch resolves; seed 2026, noise sd 40 cycles')
for mode in MODES:
    issued, fast = one_round(mode)
    core, rng = Core(mode=mode), make_rng(2026)
    reads = [read_byte(core, SECRET - ARRAY1 + i, rng=rng, sd=40.0) for i in range(9)]
    print(f'{mode:5} issued {issued}; fast slots {fast}')
    print('      9 bytes read:', ' '.join(str(s) if clear(b, r) else '-' for s, b, r in reads))
```

```text output-of="mitigate"
squash 10 cycles after the branch resolves; seed 2026, noise sd 40 cycles
none  issued array1[100] at 1, array2[79 * 256] at 6; fast slots [79]
      9 bytes read: 79 115 115 105 102 114 97 103 101
fence issued nothing; fast slots []
      9 bytes read: - - - - - - - - -
mask  issued array1[0] at 202, array2[1 * 256] at 207; fast slots [1]
      9 bytes read: 1 1 1 1 1 1 1 1 1
slh   issued array1[100] at 1, array2[255 * 256] at 202; fast slots [255]
      9 bytes read: 255 255 255 255 255 255 255 255 255
```

Without a defence, the nine bytes read are the codes of "Ossifrage". The bound misses, so the branch resolves at cycle $200 + 1 = 201$ and the squash comes at $201 + 10 = 211$; the transmit load issued at cycle 6 is far ahead of both.

With the fence, nothing after the check issues on the wrong path, the receiver finds no fast slot, and no byte passes the clear-result rule.

With the mask, two loads still issue on the wrong path, at cycles 202 and 207, inside the 10 cycles before the squash. The access uses index 0, so it reads `array1[0]`, which is 1, and the transmit caches slot 1. The receiver reads 1 for every byte of the secret. Speculation happened, and what it revealed is a public value that is the same whatever the secret is.

With SLH, the access load issues at cycle 1, exactly as in the unprotected core, and reads the secret byte. The transmit has to wait for the predicate state, which is ready when the bound arrives, and it uses $79 \mathbin{|} 255 = 255$. Every byte reads as 255.

![Four timelines, one per configuration, on a common cycle axis with a break in the middle; the branch resolves at cycle 201 and the squash comes at cycle 211, drawn as two dashed vertical lines. No defence: the access load to array1[100] at cycle 1 and the transmit load to slot 79 at cycle 6. Fence: no load issues. Mask: the access load to array1[0] at cycle 202 and the transmit load to slot 1 at cycle 207. SLH: the access load to array1[100] at cycle 1 and the transmit load to slot 255 at cycle 202. Beside each lane, the slot the receiver finds: 79, none, 1 and 255.](figures/outcomes.svg)

*Figure 4. The same attack call under each defence. Only the undefended core lets the secret choose a cache line.*

If the model squashed the moment the branch resolved, the masked and hardened loads would not issue at all, because both wait for the bound. On a real core the gap between resolution and squash varies, so the defences must make the wrong-path values harmless rather than rely on winning a race.

<Quiz id="q5" />

## What the defences cost {#cost}

The other half of the comparison is what each defence does to valid calls, which are almost all the calls a program makes. The next program times one valid call, $x = 3$, after two training calls, with the bound cached or missed, and with the victim followed by 0 or 20 instructions of independent work, a stand-in for the rest of the function.

```python title="cost.py"
from specsim import Core, MODES, SIZE_ADDR

def call(mode, bound_cached, work):     # one valid call after training, then `work` independent instructions
    core = Core(mode=mode, work=work)
    for _ in range(2):
        core.victim(3)
    core.cache.flush(SIZE_ADDR)
    if bound_cached:
        core.cache.load(SIZE_ADDR)
    return core.victim(3)

print('cycles for one valid call     bound cached     bound missed')
print('independent instructions        0     20         0     20')
for mode in MODES:
    c = [call(mode, b, w) for b in (True, False) for w in (0, 20)]
    print(f'{mode:28}{c[0]:3}{c[1]:7}{c[2]:10}{c[3]:7}')
```

```text output-of="cost"
cycles for one valid call     bound cached     bound missed
independent instructions        0     20         0     20
none                         10     21       201    201
fence                        14     25       210    221
mask                         15     21       211    211
slh                          10     21       206    206
```

In the bound-missed columns, where speculation helps most, the unprotected call hides all its work inside the 200-cycle wait for the bound and ends when the branch resolves, at 201. The fence makes [every later instruction wait](/spectre-bounds-check-bypass#fence): the two loads take 9 cycles after the branch, and the 20 independent instructions, which have nothing to do with the bound, are also held back, so the call ends at $201 + 20 = 221$. The mask delays only the access load, until two cycles after the bound, and the 20 independent instructions finish during the wait, so the call ends at 211 in both columns. SLH delays only the transmit load and ends at 206.

With the bound cached, the differences are a few cycles. Without independent work the mask is slowest, at 15 cycles, because its two instructions of arithmetic sit in front of the access load. With 20 instructions of independent work, the usual case in real code, the mask and SLH cost nothing and the fence still adds 4 cycles. A fence stops everything younger; masking and SLH delay only the instructions that depend on the checked value.

**Costs measured on real programs.** In whole programs the number of protected sites matters as much as the cost per site.

- **A fence on every branch.** Kocher measured a partial version on a SHA-256 implementation in 2018: `lfence` around the conditional jumps of its main loop, with the compression function left unfenced, cut throughput by 59.4%. Carruth's `lfence` baseline lost 74.8% and 62% on the two Google workloads.
- **SLH on every load.** 36.4% and 29% on the same Google workloads, so code protected by SLH ran about 2.5 times as fast as code protected by fences on the microbenchmarks and almost twice as fast on the server application. In V8, Google's JavaScript engine, Ben Titzer and Jaroslav Sevcik reported in 2019 that speculation barriers on every critical conditional branch, together with retpolines for indirect branches, slowed the Octane benchmark two to three times, while a "poisoning" scheme similar to SLH cost less than 20%.
- **Masking or fences at chosen sites.** Intel reported that its analysis of the Linux kernel found only a handful of places that needed `lfence`, with minimal performance impact. WebKit's index masking cost less than 2.5% on JetStream.

![A horizontal bar chart of slowdowns reported for two Google workloads measured on Haswell servers. Google microbenchmark suite: lfence on every branch 74.8%, speculative load hardening 36.4%. Large server application, queries per second: lfence 62%, speculative load hardening 29%. A note under the chart says that targeted defences at chosen sites, such as the Linux kernel's handful of barriers, cost far less, but protect only the sites someone found.](figures/cost.svg)

*Figure 5. Reported slowdowns of whole-program defences. Hardening every load costs about half as much as fencing every branch.*

The trade-off is between coverage and cost. Barriers and masks at chosen sites are cheap but depend on finding every gadget; SLH and fence-everything compilation need no list and cost tens of percent. Projects with clear trust boundaries, such as kernels, choose the first; code that handles secrets inside a process that also runs untrusted code, such as a cryptographic library loaded beside untrusted plug-ins, may choose the second.

<Quiz id="q6" />

## RISC-V has no speculation barrier yet {#riscv}

The RISC-V unprivileged specification defines `fence` to order memory accesses as other harts and devices observe them, and `fence.i` to make a hart's own stores visible to its later instruction fetches. Neither says which instructions a core may execute speculatively, so neither is a speculation barrier. A core may implement `fence.i` by draining its pipeline, which happens to stop speculation, or by flushing only its fetch stage, which does not.

The RISC-V community has recognised the gap. In 2025 the Security Horizontal Committee of RISC-V International approved a task group on speculation barriers. Its proposal states that existing extensions do not provide instructions with explicit speculation barrier semantics, and plans an extension with barriers for control-flow, data-value and data-dependency prediction. Until it is ratified and implemented, software has three options:

- **Branchless masking**, which needs only arithmetic. The Linux kernel's RISC-V port defines no `barrier_nospec()` and no assembly version of the mask, so `array_index_nospec()` uses the portable C formula. Masking is safe on a core that does not predict data values.
- **A core-specific barrier**, where the vendor documents one. In a Linux kernel discussion in December 2025 and January 2026 about the BPF just-in-time compiler, Lukas Gerlach proposed emitting `fence.i` as a barrier and reported that on the XuanTie C910 and C920 and the SiFive P550 cores it prevented Spectre-PHT because those cores drain the pipeline. Stefan O'Rear replied that the specification requires `fence.i` to act only as a retirement barrier, so speculative instructions after it may still issue, and estimated the cost on one board at several thousand cycles. The patch had not been merged when the thread ended.
- **Nothing**, on in-order cores that do not speculate far enough past a branch to run the gadget. In the same discussion Gerlach named SiFive's U74 and T-Head's C906 as cores of this kind.

> [!REALRUN] On a real machine
> GCC 15 compiles one function that wraps the index in `__builtin_speculation_safe_value`, for three architectures at `-O2`:
>
> ```c title="lookup.c"
> #include <stddef.h>
> #include <stdint.h>
>
> uint8_t array1[16];
> unsigned array1_size = 16;
>
> int lookup(size_t x) {
>     if (x < array1_size)
>         return array1[__builtin_speculation_safe_value(x)];
>     return -1;
> }
> ```
>
> ```text output-of="barriers"
> x86-64:
>     movl    array1_size(%rip), %eax
>     cmpq    %rax, %rdi
>     jnb     .L3
>     lfence
>     leaq    array1(%rip), %rax
>     movzbl  (%rax,%rdi), %eax
>     ret
> .L3:
>     movl    $-1, %eax
>     ret
> AArch64:
>     adrp    x1, .LANCHOR0
>     ldr     w1, [x1, #:lo12:.LANCHOR0]
>     cmp     x1, x0
>     bls     .L3
>     isb
>     dsb     sy
>     adrp    x1, .LANCHOR1
>     add     x1, x1, :lo12:.LANCHOR1
>     ldrb    w0, [x1, x0]
>     ret
> .L3:
>     mov     w0, -1
>     ret
> RISC-V:
>   warning: this target does not define a speculation barrier;
>     your program will still execute correctly, but incorrect
>     speculation may not be restricted
>     lwu     a5,.LANCHOR0
>     bleu    a5,a0,.L3
>     lla     a5,.LANCHOR1
>     add     a5,a5,a0
>     lbu     a0,0(a5)
>     ret
> .L3:
>     li      a0,-1
>     ret
> ```
>
> On x86-64 the builtin becomes an `lfence` right after the branch, at position B of Figure 1. On 64-bit Arm GCC uses its general barrier, `isb` and `dsb sy`, because the cheaper CSEL and CSDB sequence needs its option for tracking speculation. For RISC-V it warns that the target has no speculation barrier and emits the unprotected load.

<Quiz id="q7" />

## Evaluating a defence {#evaluation}

A defence is evaluated on two questions: does it stop the leak, and what does it cost. Both need tools.

**Finding the gadgets.** Targeted defences are only as good as the search for sites. In February 2018 Kocher compiled 15 small variations of the bounds-check gadget with Microsoft's `/Qspectre` option and found that the compiler inserted `lfence` in only 2 of them; the other 13 compiled to unprotected code. Pattern matching misses gadgets whose shape differs slightly from the known patterns. SpecFuzz, by Oleksenko, Trach, Silberstein and Fetzer (USENIX Security 2020), simulates mispredicted paths in software, forcing the program down each wrong path for a while and checking every memory access on it with AddressSanitizer, so that a fuzzer can find out-of-bounds transient reads. Only the branches whose wrong paths misbehaved then need protection; with enough test coverage this removed up to 77% of the branches a conservative tool would have instrumented. Formal tools such as Spectector (Guarnieri, Köpf, Morales, Reineke and Sánchez, IEEE S&P 2020) define a property, speculative non-interference, and check that a program's speculative executions reveal nothing that its correct executions do not. Guarnieri and colleagues later framed the hardware side as [hardware-software contracts](/hardware-defences-against-speculation#contracts).

**Checking that the leak is gone.** The leak test is the attack itself, run against the defended code with the receiver's decision rule fixed in advance, as in the simulated run above. A defence passes if no byte meets the clear-result rule, or if every byte reads the same public value, as with masking and SLH. On real hardware the test is repeated many times, because one failed attempt proves little.

**Measuring the cost.** Overhead is reported as the slowdown of whole standard workloads (the SPEC CPU suites, Octane and JetStream for browsers, queries per second for servers) with the defence switched on and off on the same machine, as in Carruth's table. The cost of one barrier says little until it is multiplied by how often the barriers run.

> [!DEEPER] Going deeper
> Hardware fixes for Spectre v1 are rarer than for the other variants. Armv8.5 added two ID register fields, CSV2 and CSV3, with which a core declares that it has hardware fixes for variants 2 and 3; there is no such field for variant 1, and Arm's white paper leaves the bounds check bypass to software. Research designs such as the [speculation buffer on the BOOM core](/spectre-bounds-check-bypass#boom), met in the previous chapter, and [InvisiSpec](/hardware-defences-against-speculation#invisispec) hide the cache footprint of speculative loads altogether, but they change only the cache channel, and processors already in use keep their behaviour. A compiler's hardening pass can also be checked directly: compile a collection of gadgets, such as Kocher's 15, with the defence switched on and inspect the generated code for each one, as the two compiler listings in this chapter do for one gadget.

<Quiz id="q8" />

## Choosing a defence for three snippets {#exercise}

An interviewer shows you three pieces of code and asks which defence you would use for each, and why.

1. A system call handler reads `table[idx]` after `if (idx < TABLE_SIZE)`, where `idx` comes from user space and `table` holds pointers to kernel objects.
2. A cryptographic library processes keys in a process that also runs untrusted plug-ins, and nobody knows where all its bounds checks are.
3. A JavaScript engine compiles array accesses from untrusted scripts, millions of times per second.

> [!SOLUTION] Show solution
>
> 1. **Index masking at this site.** The check and the index are known, so masking `idx` with `array_index_nospec()` after the check costs two instructions and does not block other work. A transient read then fetches `table[0]`, which must be a harmless entry. A barrier after the check would also be correct, at a higher cost on every call.
> 2. **Speculative load hardening for the whole library.** Nobody can list the vulnerable sites, so a compiler transformation that hardens every load is the safe choice. The price is a slowdown in the tens of percent, which a library that handles keys can usually afford. SLH does not protect secrets already in registers, so the library should also keep secrets out of reach of the plug-ins, ideally in another process.
> 3. **Masking in the generated code, plus process isolation.** A JIT can emit a mask with every array access cheaply, as WebKit's power-of-two masks show. V8's experience is that software alone cannot close every path inside one address space, so the robust fix is to keep data from different sites in different processes, which is what browsers did.

[The next chapter](/spectre-branch-target-injection-and-bhi) turns from conditional branches to indirect ones. There the attacker steers the branch target predictor instead of a counter, and the defences, retpolines and predictor barriers, work quite differently from the ones in this chapter.

## Sources {#sources}

- Carruth, "Speculative Load Hardening", LLVM documentation, 2018.
- Intel, "Analysis of Speculative Execution Side Channels", white paper, 2018.
- AMD, "Software Techniques for Managing Speculation on AMD Processors", white paper, 2018.
- Arm, "Cache Speculation Side-channels", white paper, version 2.5, 2020.
- The Linux kernel documentation and source for `array_index_nospec()` and `barrier_nospec()`.
- Kocher, "Spectre Mitigations in Microsoft's C/C++ Compiler", 2018.
- Pizlo, "What Spectre and Meltdown Mean For WebKit", 2018.
- Titzer and Sevcik, "A year with Spectre: a V8 perspective", 2019.
- Oleksenko, Trach, Silberstein and Fetzer, "SpecFuzz: Bringing Spectre-type vulnerabilities to the surface", USENIX Security Symposium, 2020.
- Guarnieri, Köpf, Morales, Reineke and Sánchez, "Spectector: Principled Detection of Speculative Information Flows", IEEE Symposium on Security and Privacy, 2020.
- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, and the RISC-V International proposal for a speculation barriers task group, 2025.
- Abel and Reineke, uops.info instruction latency and throughput measurements.
