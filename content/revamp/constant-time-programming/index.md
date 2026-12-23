---
title: "Constant-Time Programming: Rules, Compiler Pitfalls and Hardware Guarantees"
slug: "constant-time-programming"
date: "2026-12-23"
updated: "2026-12-23"
description: "How to write code whose timing reveals nothing about its secrets: the three rules, masks, branchless selection, constant-time comparison and table lookup, real RISC-V builds in which gcc and clang put secret branches and divisions back, what Zkt, DIT and DOIT promise, and the tools that check the result."
tags: [hardware-security, constant-time, timing-side-channel, compilers, risc-v, valgrind, ct-verif, zkt]
series: "hardware-security"
series_order: 73
teaches: [hws-constant-time-rules, hws-branchless-select, hws-ct-table-lookup, hws-compiler-breaks-ct, hws-ct-verification-tools]
mentions: [hws-early-exit-comparison-leak, hws-dit-doit, hws-zkt-data-independent-timing, optimization-levels]
prerequisites: [timing-attacks-on-software]
merged_from: []
---

A PIN check that returns at the first wrong digit runs a little longer for every correct leading digit, and [the timing-attacks chapter](/timing-attacks-on-software) showed how an attacker who can time the check recovers the PIN one digit at a time. The same kind of leak recovered RSA exponents from the time of a modular exponentiation. The defence that cryptographic libraries rely on first is **constant-time programming**: code written so that the time it takes, and everything else a timing attacker can observe, is the same for every value of the secret.

This chapter states the rules, builds the standard tools (masks, branchless selection, comparison and table lookup), and then compiles them for RISC-V with gcc and clang to show where the compiler puts secret branches and divisions back. It ends with what the hardware promises and with the tools that check a binary.

**Prerequisites:** [timing attacks on software](/timing-attacks-on-software) for the early-exit leak and Kocher's attack, and [time as a signal](/timing-as-a-signal-and-cycle-counters#root) for what makes a computation's time depend on data, including its [measured early-exit PIN check](/timing-as-a-signal-and-cycle-counters#pin).

## What constant time means {#definition}

The name is slightly misleading. A constant-time function may take longer for a longer message; what it may not do is take longer, or behave differently in any way an attacker can observe, because of a **secret**. So the first step is to split every input into public data (lengths, a ciphertext on the wire, the number of rounds) and secret data (keys, PINs, plaintexts, intermediate values derived from them).

A timing attacker observes more than the total time. Through the cache it sees which memory lines a program touched, through the branch predictor which way branches went, and with single-stepping or interrupts it sees the time of individual instructions. All of these follow from three things the processor does: which instructions it executes, which addresses it loads and stores, and the operands it hands to instructions whose latency depends on their data. Collect those three for one run into a **leakage trace**.

> [!DEFINITION] Constant time
> Let $L(p, s)$ be the leakage trace of a run with public input $p$ and secret input $s$: the sequence of executed instruction addresses, the addresses of all loads and stores, and the operands of variable-latency instructions. The program is constant time if, for every public input $p$ and any two secrets $s_1$ and $s_2$,
>
> $$
> L(p, s_1) = L(p, s_2).
> $$

The definition compares two runs, which is why it is called a two-run (or 2-safety) property. A single trace, looked at on its own, cannot break the definition; a violation is always a pair of runs with different secrets. (The taint tools of the [last section](#tools) find leaks in one run by tracking which steps depend on the secret, which is a stronger, over-approximating check.) Equal traces imply equal timing on any processor whose instruction latencies depend only on what the trace records, and they also close the cache and branch-predictor channels, since those observe parts of the same trace.

Take the PIN 1973 and the guesses 1900 and 1973. The early-exit check compares 3 digits for the first guess and 4 for the second, so its traces differ in length. A check that compares all 4 digits for every guess, with no branch on the digits, has the same trace for both guesses and for every other PIN.

![Two panels, one above the other. Top, the early-exit check of the secret PIN 1973: guess 1900 compares 1 with 1, 9 with 9, 0 with 7 and returns after 3 comparisons; guess 1973 makes 4 comparisons; the two traces differ in length. Bottom, the constant-time check: both guesses run the same 4 steps, d OR= g XOR p, then one final test of d, so the two traces are identical.](figures/ct-traces.svg)

*Figure 1. The leakage traces of two guesses. The early-exit check's trace depends on the PIN; the constant-time check's trace does not.*

## The three rules {#rules}

Thomas Pornin, who wrote the BearSSL library, lists the operations to check in constant-time code: conditional jumps, memory accesses, divisions, shifts and multiplications. They fold into three rules, one per part of the leakage trace.

**Rule 1: no branch on a secret.** No `if`, loop condition, early `return`, `break`, `?:`, `&&` or `||` whose outcome depends on secret data. A loop whose trip count depends on a secret breaks this rule too, as the early-exit check does. A branch on public data, such as a loop over a public length, is fine.

**Rule 2: no memory address that depends on a secret.** No array index, table lookup or pointer computed from secret data. The cache keeps lines that were used and evicts others, so which line an access touched can be measured later by another process. This is how AES T-table implementations leak the key ([AES inside out](/aes-inside-out#ttables)). The rule covers stores as well as loads, and every level of the memory system: Pornin notes that even some flash controllers take longer for a read at the start of a block.

**Rule 3: no secret operand to a variable-latency instruction.** Division and remainder take fewer cycles for small operands on many processors, or call a library routine that does. Some multipliers stop early: on the Arm Cortex-M3, the 32 by 32 to 64-bit multiply `umull` takes 3 to 5 cycles depending on the operands. The Pentium 4 had no barrel shifter, so a shift took longer for a larger shift count. Floating-point operations on subnormal numbers are far slower than on normal ones on many processors, as Andrysco and colleagues showed in 2015. Which instructions are variable-latency is a property of the processor ([one core's table](/timing-as-a-signal-and-cycle-counters#variable-latency) shows the divider and multiplier of Ibex), which is why the hardware promises in [a later section](#hardware) matter.

| Rule | Violation | Constant-time replacement |
|---|---|---|
| no secret branch | `if (bit) x = a;` | `x = select(bit, a, x)` with a mask |
| no secret address | `y = T[k];` | scan every entry of `T` |
| no variable-latency operand | `q = x / d;` with secret `x` | multiply by a precomputed reciprocal |

**Balancing is weaker than constant time.** An older defence keeps the secret branch and pads the shorter side with `nop` instructions until both sides take the same number of cycles. The total time is then equal, but the leakage trace is not: the two sides execute different instruction addresses, which the branch predictor and the instruction cache record, and an attacker who can interrupt the program sees different instructions at different moments. In 2018, Van Bulck, Piessens and Strackx showed with [Nemesis](/interrupt-latency-side-channels) (ACM CCS) that the interrupt latency of a small microcontroller reveals which instruction was executing when the interrupt arrived. On a password check balanced in this way, an interrupt arriving just after the branch waited for a two-cycle instruction on one side and a one-cycle `nop` on the other. Constant-time code removes the secret branch instead of balancing it.

The rules say nothing about values that flow only through constant-time instructions. `k ^ p`, `k + p` and `k * p` (on a processor whose multiplier has a fixed latency) are fine, however secret `k` is. The leakage trace also leaves out power and electromagnetic emanation, which depend on the values themselves, and speculative execution, which can run code the architectural trace never contains. Those need [masking](/masking-in-software) and the [Spectre defences](/spectre-v1-mitigations).

<Quiz id="q1" />

## Masks and branchless selection {#select}

Most constant-time code is built from one idea: turn a secret bit into a **mask** that is all zeros or all ones, and use AND, OR and XOR where a branch would have chosen.

For a 32-bit unsigned bit $b \in \{0, 1\}$, the mask is $m = -b$ computed modulo $2^{32}$. If $b = 1$, then $m = 2^{32} - 1$, which is `0xffffffff`, all ones; if $b = 0$, then $m = 0$. The selection of `a` when the bit is 1 and `b` when it is 0 is then

$$
r = (a \wedge m) \vee (b \wedge \lnot m),
$$

where $\wedge$, $\vee$ and $\lnot$ act on all 32 bits at once. With all ones, the first term is `a` and the second is zero; with zero, the first term is zero and the second is `b`. The same instructions run in both cases. An equivalent form uses one AND fewer: $r = b \oplus (m \wedge (a \oplus b))$.

![An 8-bit illustration. The bit 1 becomes the mask 11111111 and the bit 0 the mask 00000000. With a = 10110010 and b = 01101100: a AND mask gives 10110010 when the bit is 1 and 00000000 when it is 0; b AND NOT mask gives 00000000 and 01101100; the OR of the two rows gives a = 10110010 in the first case and b = 01101100 in the second.](figures/mask-select.svg)

*Figure 2. Selecting with a mask. The same AND, AND and OR run for both values of the bit; only the data differs.*

The bit itself usually comes from a comparison, and the comparison has to be branch-free too. Three helpers cover most needs:

- **Nonzero.** For $x \ne 0$, either $x$ or $-x$ has its top bit set (both do for $x = 2^{31}$), and for $x = 0$ neither does. So `(x | -x) >> 31` is 1 exactly when `x` is nonzero.
- **Equality.** $x = y$ exactly when $x \oplus y = 0$, so `1 ^ nonzero(x ^ y)` is the equality bit.
- **Less than.** Subtract in 64 bits: if $x < y$, the difference $x - y$ wraps around to $2^{64} - (y - x)$, whose top bit is set, because $y - x < 2^{32}$. If $x \ge y$, the difference is less than $2^{32}$ and bit 63 is clear.

The program below puts these together with the comparison of the next section.

```c title="ct.c"
#include <stdint.h>
#include <stdio.h>

static uint32_t ct_mask(uint32_t bit) { return -bit; }   /* 1 -> 0xffffffff, 0 -> 0 */
static uint32_t ct_nonzero(uint32_t x) { return (x | -x) >> 31; }
static uint32_t ct_eq(uint32_t x, uint32_t y) { return 1 ^ ct_nonzero(x ^ y); }
static uint32_t ct_lt(uint32_t x, uint32_t y) { return (uint32_t)(((uint64_t)x - y) >> 63); }
static uint32_t ct_select(uint32_t bit, uint32_t a, uint32_t b) {
    uint32_t m = ct_mask(bit);
    return (a & m) | (b & ~m);
}
static uint32_t ct_memeq(const uint8_t *a, const uint8_t *b, size_t n) {
    uint32_t d = 0;
    for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i];   /* always n rounds */
    return 1 ^ ct_nonzero(d);
}
int main(void) {
    const uint8_t pin[4] = {1, 9, 7, 3}, g1[4] = {1, 9, 0, 0}, g2[4] = {1, 9, 7, 3};
    printf("mask(1) = %08x  mask(0) = %08x\n", ct_mask(1), ct_mask(0));
    printf("eq(5,5) = %u  eq(5,6) = %u\n", ct_eq(5, 5), ct_eq(5, 6));
    printf("lt(3,7) = %u  lt(7,3) = %u\n", ct_lt(3, 7), ct_lt(7, 3));
    printf("select(1,a,b) = %x  select(0,a,b) = %x\n", ct_select(1, 0xa, 0xb), ct_select(0, 0xa, 0xb));
    printf("memeq(1900) = %u  memeq(1973) = %u\n", ct_memeq(g1, pin, 4), ct_memeq(g2, pin, 4));
    return 0;
}
```

It prints the same lines natively and as a RISC-V program under QEMU:

```text id="ct-out"
mask(1) = ffffffff  mask(0) = 00000000
eq(5,5) = 1  eq(5,6) = 0
lt(3,7) = 1  lt(7,3) = 0
select(1,a,b) = a  select(0,a,b) = b
memeq(1900) = 0  memeq(1973) = 1
```

Every helper uses unsigned types, because unsigned arithmetic in C wraps modulo $2^{32}$, and signed overflow or a right shift of a negative number would bring in undefined or implementation-defined behaviour. Pornin gives a second reason to keep bits in plain integers instead of `bool`: when a function receives a `uint32_t`, the compiler cannot assume the value is 0 or 1 unless it sees the caller, so it has less reason to turn the AND and OR back into a branch. The [compiler section](#compilers) shows what happens when it can see.

<Quiz id="q2" />

## Comparing secrets {#compare}

A password hash, a message authentication tag or a PIN must be compared with what the user sent. `ct_memeq` reads all $n$ bytes, ORs their differences into `d` and turns `d` into one bit at the end. Its loop runs $n$ times for every input, its addresses are `a[i]` and `b[i]` for $i = 0, \dots, n - 1$, and no branch looks at the bytes, so its trace depends only on $n$.

Two details matter. The length $n$ must be public: comparing strings of secret length would leak the length through the trip count. And the final result is meant to be public, since the caller branches on accept or reject and the attacker learns that outcome anyway. A constant-time function may declassify its result; it must not leak anything else on the way.

**Is `memcmp` constant time?** This is a common interview question, and the answer is no. The C standard defines only the result of `memcmp`: zero for equal buffers, and otherwise a sign that orders them. Nothing is said about time, and optimised library versions compare several bytes at a time and return at the first difference. The sign of the result leaks too, since it tells the attacker whether the guess was too small or too large. Libraries provide dedicated functions instead: `CRYPTO_memcmp` in OpenSSL, `timingsafe_bcmp` and `timingsafe_memcmp` in OpenBSD, `sodium_memcmp` in libsodium. Each reads every byte and, like `ct_memeq`, returns only whether the buffers are equal (`timingsafe_memcmp` also returns an order, computed without an early exit).

<Quiz id="q3" />

## Table lookups by scanning {#lookup}

Rule 2 forbids `t[idx]` with a secret `idx`. The constant-time replacement reads every entry and keeps only the wanted one with a mask:

```c id="ct-lookup"
uint32_t ct_lookup(const uint8_t t[256], uint32_t idx) {
    uint32_t r = 0;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t m = -(uint32_t)(i == idx);   /* all ones only when i == idx */
        r |= t[i] & m;
    }
    return r;
}
```

The loop runs 256 times for every `idx`, it loads `t[0]`, `t[1]`, ..., `t[255]` in the same order every time, and the comparison only feeds a mask. The full program checks every index against a direct lookup and prints `256 of 256 indices agree`.

<details><summary>Full program</summary>

```c title="lookup.c"
#include <stdint.h>
#include <stdio.h>

/* Read t[idx] by touching every entry: the loads and the loop do not depend on idx. */
uint32_t ct_lookup(const uint8_t t[256], uint32_t idx) {
    uint32_t r = 0;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t m = -(uint32_t)(i == idx);   /* all ones only when i == idx */
        r |= t[i] & m;
    }
    return r;
}

int main(void) {
    uint8_t t[256];
    for (int i = 0; i < 256; i++) t[i] = (uint8_t)(167 * i + 13);   /* a byte permutation */
    int agree = 0;
    for (uint32_t idx = 0; idx < 256; idx++) agree += ct_lookup(t, idx) == t[idx];
    printf("t[6] = %u, ct_lookup(t, 6) = %u\n", t[6], ct_lookup(t, 6));
    printf("%d of 256 indices agree; loads per lookup: 256 instead of 1\n", agree);
    return 0;
}
```

</details>

![A row of 16 table cells, t[0] to t[15], for a small table with secret index 6. Every cell has an arrow labelled load. Under each cell its mask: 0 everywhere except all ones under t[6]. The ORed result is t[6]. A note says the loads are the same 16 addresses for every index.](figures/scan-lookup.svg)

*Figure 3. A scanning lookup in a 16-entry table. Every entry is loaded; the mask keeps one of them.*

**The cost.** A scan of an $N$-entry table makes $N$ loads instead of 1, plus a comparison, an AND and an OR per entry. AES-128 has 10 rounds, each applying the S-box to the 16 bytes of the state, so an S-box implementation makes $16 \times 10 = 160$ lookups per block for the rounds alone; the key schedule adds its own. Scanning a 256-entry S-box turns them into

$$
160 \times 256 = 40\,960
$$

loads per block, 256 times as many. For a large table this is too slow, which is why fast constant-time AES computes the S-box as a circuit of logic operations ([bitslicing](/aes-inside-out#bitsliced)) or uses the AES instructions of the processor ([crypto instructions](/crypto-instructions-and-accelerators)). Scanning is the right tool for small tables, such as the 16-entry S-box of a lightweight cipher or a window of precomputed points in elliptic-curve code.

> [!DEEPER] Going deeper: touching every cache line is not enough
> A cheaper idea is to read only one entry from each 64-byte cache line, so that every line is touched whatever the index. OpenSSL's RSA used this layout, called scatter-gather: the precomputed values were cut into small fragments and interleaved, so that every group of cache lines held one fragment of each value and every exponentiation step read the same lines (in OpenSSL 1.0.2f, 8-byte fragments of 32 values in each group of four 64-byte lines). In 2016, Yarom, Genkin and Heninger showed with CacheBleed (CHES) that this still leaks on Intel Sandy Bridge processors: the L1 cache is split into banks by the offset inside a line, and two accesses to the same bank at the same time conflict and take longer. Their attack on OpenSSL 1.0.2f recovered a 4096-bit RSA key after observing 16,000 decryptions. The offset inside a line is part of the address, so Rule 2 covers it, and only reading every entry closes the channel.

<Quiz id="q4" />

## How compilers break constant-time code {#compilers}

The C standard describes what a program computes and which effects it has (output, accesses to `volatile` objects), and lets the compiler produce any machine code with the same effects. Time is not an effect in this sense. A compiler may therefore replace a branch-free sequence with a branch or an AND with a conditional load, and it may keep a division that another optimisation level would have replaced, whenever it believes the result is faster or smaller. The [optimisation levels](/profiling-for-performance-tuning-in-c#optimization-levels) differ precisely in which such rewrites they allow.

In 2018, Simon, Chisnall and Anderson studied this systematically ("What you get is what you C", IEEE EuroS&P). They compiled four carefully branch-free versions of a constant-time select with three releases of Clang (3.0, 3.3 and 3.9) for 32-bit x86 and found jumps in the output at `-O1` and above for several versions. Newer compiler versions broke more of them, because a better optimiser recognises more idioms. They also observed that OpenSSL declared 37 different helper functions for constant-time selection and comparison to stay ahead of the compiler.

The same thing happens today. The file below starts with three selects and the rounding step of the post-quantum scheme ML-KEM (Kyber), which rounds a coefficient $x$ modulo $q = 3329$ to one message bit:

```c title="cc_cases.c"
#include <stdint.h>

uint32_t pick_ternary(uint32_t s, uint32_t a, uint32_t b) { return (s & 1) ? a : b; }

uint32_t pick_mask(uint32_t s, uint32_t a, uint32_t b) {
    uint32_t m = -(s & 1);
    return (a & m) | (b & ~m);
}

uint32_t pick_barrier(uint32_t s, uint32_t a, uint32_t b) {
    uint32_t m = -(s & 1);
    __asm__("" : "+r"(m));          /* the compiler can no longer see that m is 0 or ~0 */
    return (a & m) | (b & ~m);
}

uint32_t round_bit(uint32_t x) {    /* 1 if x is nearer q/2 than 0 or q, with q = 3329 */
    return (((x << 1) + 1664) / 3329) & 1;
}
```

Compiled for RV64GC with gcc and clang at several levels, together with `ct_lookup`, the binaries contain these numbers of conditional branches (and, in the last column, division instructions in `round_bit`):

```text id="matrix-out"
build              lookup ternary mask barrier div
gcc -O0                 1       1    0       0   0
gcc -O2                 2       1    0       0   0
gcc -Os                 2       1    0       0   1
clang -O2               1       1    1       0   0
clang -Os               1       1    1       0   0
gcc -O2 +Zicond         2       0    0       0   0
clang -O2 +Zicond       1       0    0       0   0
```

The lookup's loop has one branch of its own, on the public counter, so 1 is the expected count in that column. `pick_ternary` keeps the `?:` its source wrote, so its 1 is a leak the programmer wrote, and `pick_mask`, `pick_barrier` and the division column should show 0. Every number above these is a secret branch the compiler added or a division it failed to remove. The `+Zicond` rows enable the conditional-zero instructions described below.

**gcc turns the scanning lookup back into a secret-dependent load.** At `-O2` and `-Os`, gcc noticed that `t[i] & m` is zero whenever `i != idx` and skipped the load in that case:

```text id="lookup-asm"
0000000000000000 <ct_lookup>:
   0:	mv	a7,a0
   2:	li	a5,0
   4:	li	a0,0
   6:	li	a6,256
000000000000000a <.L4>:
   a:	sext.w	a3,a5
   e:	add	a2,a7,a5
  12:	li	a4,0
  14:	addi	a5,a5,1
  16:	bne	a3,a1,1e <.L3>
  1a:	lbu	a4,0(a2)
000000000000001e <.L3>:
  1e:	or	a0,a0,a4
  20:	sext.w	a0,a0
  22:	bne	a5,a6,a <.L4>
  26:	ret
```

The `bne a3,a1` compares the counter with the secret index and jumps over the `lbu`, so the binary breaks Rule 1 (a branch on `i == idx`) and Rule 2 (one load, at `t + idx`). It is exactly the direct lookup the scan was written to avoid, in a loop that takes the same number of iterations. The same source at `-O0`, and with clang at every level, loads all 256 entries.

![Top, the C loop: for i from 0 to 255, m = -(i == idx), r |= t[i] AND m; every iteration loads t[i]. Bottom, the gcc -O2 loop for RV64GC: compare i with idx; if they differ, jump over the load and OR in zero; only when i equals idx does lbu load t[idx]. Under each part, the memory accesses for idx = 6: 256 loads in the source, one load at t + 6 in the binary.](figures/compiler-lookup.svg)

*Figure 4. The same loop before and after gcc's optimisation. The source reads every entry; the binary reads only `t[idx]`.*

**clang turns a mask back into a branch.** In `pick_mask`, clang can see that `s & 1` is 0 or 1, so the mask is 0 or all ones and the whole expression is a select. RV64GC has no conditional-move instruction, so clang lowers the select to a branch:

```text id="select-asm"
000000000000000a <pick_mask>:
   a:	andi	a0,a0,1
   c:	beqz	a0,10 <pick_mask+0x6>
   e:	mv	a2,a1
  10:	mv	a0,a2
  12:	ret

0000000000000014 <pick_barrier>:
  14:	slli	a0,a0,0x3f
  16:	srai	a0,a0,0x3f
  18:	xor	a1,a1,a2
  1a:	and	a0,a0,a1
  1c:	xor	a0,a0,a2
  1e:	sext.w	a0,a0
  20:	ret
```

This is the mechanism of a real vulnerability. In 2024, Antoon Purnal showed (clangover, CVE-2024-37880) that four successive major releases of Clang (15 to 18) compiled the branch-free `poly_frommsg` function of the ML-KEM reference code into a secret-dependent branch on x86 at `-Os`, `-O1` and at `-O2` and `-O3` without vectorisation, and recovered an ML-KEM-512 secret key from decapsulation timings in about 5 to 10 minutes. With the Zicond extension, which adds the conditional-zero instructions `czero.eqz` and `czero.nez`, both compilers compile all three selects without a branch, even `pick_ternary`. Whether the source contains an `if` tells you little about whether the binary branches, in either direction.

**A division by a constant survives at `-Os`.** A division by the constant 3329 can be computed with a multiplication by a precomputed reciprocal and a shift, and at `-O2` gcc does so, which removes the division the source wrote. At `-Os`, which optimises for size, it keeps `divuw`, whose latency on many cores depends on the operands. This is KyberSlash: in 2025, Bernstein and nine colleagues (IACR TCHES) showed that this division of a secret numerator in Kyber implementations, including the reference code, leaked through the variable time of the divider. They recovered secret keys on a Raspberry Pi 2 (Arm Cortex-A7) and an Arm Cortex-M4, in minutes for one variant and a few hours for the other. The reference code was changed to compute the rounding with multiplications and shifts, so that no compiler setting can produce a division.

<details><summary>The two divisions in RISC-V</summary>

```text id="div-asm"
gcc -O2
  34:	slli	a0,a0,0x1
  36:	addiw	a0,a0,1664
  3a:	slli	a5,a0,0x20
  3e:	lui	a4,0x3afb7
  42:	addi	a4,a4,1665
  46:	srli	a5,a5,0x20
  48:	mul	a5,a5,a4
  4c:	srli	a5,a5,0x20
  4e:	subw	a0,a0,a5
  50:	srliw	a0,a0,0x1
  54:	add	a0,a0,a5
  56:	slli	a5,a0,0x34
  5a:	srli	a0,a5,0x3f
  5e:	ret
gcc -Os
  30:	slli	a0,a0,0x1
  32:	lui	a5,0x1
  34:	addiw	a5,a5,-767
  38:	addiw	a0,a0,1664
  3c:	divuw	a0,a0,a5
  40:	andi	a0,a0,1
  42:	ret
```

</details>

<Quiz id="q5" />

## Keeping the compiler honest {#barriers}

Every one of these rewrites needs the compiler to know something about a value: that `m` is 0 or all ones, or that `t[i] & m` is zero. The standard countermeasures take that knowledge away or take the code out of the compiler's hands.

- **A value barrier.** The empty assembly statement `__asm__("" : "+r"(m))` emits no instruction, but it tells the compiler that `m` was read and possibly changed by code it cannot see. After it, the compiler knows nothing about `m`, so it cannot recognise a select. In the output above, `pick_barrier` stays branch-free with clang. BoringSSL and the Linux kernel use barriers of this kind for their constant-time helpers.
- **`volatile`.** Reading the mask through a `volatile` variable forces a load whose value the compiler cannot predict. It costs a memory access each time, and the standard only promises that the access happens; it promises nothing about the code around it.
- **Assembly.** Writing the critical routine in assembly, as OpenSSL does for its fastest code, leaves nothing for the compiler to rewrite.
- **Compiler support.** Simon, Chisnall and Anderson added a builtin, `__builtin_ct_choose`, to Clang that the optimiser must keep branch-free; on x86-64 it compiles to the conditional move `cmov`. It cost less than 1% on OpenSSL's X25519 and was about 4% faster than a hand-written select in a Montgomery ladder.

None of these is a proof. A barrier protects one value in one expression, and the next compiler version may find a new rewrite elsewhere. The only reliable check is the binary itself, at every optimisation level and for every target the code ships on, which is what the tools in the [last section](#tools) do. The same paper treats a second effect that compilers remove: a `memset` that clears a key just before the buffer is freed is a dead store and may be deleted, which is why libraries use `explicit_bzero` or `memset_s` ([keeping secrets in C](/secure-coding-in-c#secrets)).

## What the hardware promises {#hardware}

Rule 1 and Rule 2 concern the program; Rule 3 depends on the processor. `ct_select` is constant time only if `negw`, `and`, `or` and `xor` take the same number of cycles for every operand, and nothing in an instruction set's definition says so by default. Three architectures now state it for a list of instructions:

- **RISC-V Zkt** is a property a core either has or lacks. It promises data-independent latency for the base integer arithmetic, logic, shift and set-less-than instructions, the multiplications, the scalar cryptography instructions and the bit-manipulation subset that cryptography uses. Loads, stores, branches, division and remainder are excluded ([the Zkt promise](/riscv-security-extensions-map#zkt)).
- **Arm DIT** is a bit in the processor state that software sets around sensitive code; while it is set, a listed set of instructions runs in data-independent time.
- **Intel DOIT** is a mode the operating system switches on, with its own list of covered instructions ([Zkt, DIT and DOIT compared](/crypto-instructions-and-accelerators#dit-doit)).

Each promise covers the listed instructions and nothing else. On a Zkt core, `xor` and `mul` on secrets are safe, `divuw` is not, and a load from a secret address still selects a cache line. A core-specific switch such as Ibex's data-independent-timing mode goes further for one core: taken and not-taken branches then take the same time, and multiplication and division no longer finish early ([the open RISC-V cores](/open-riscv-cores-for-security-research)). Even this does not rescue the early-exit PIN check, because the number of loop iterations still depends on the PIN.

![Four stacked layers. Top, the source: the three rules, written by the programmer. Second, the compiler: may add branches, conditional loads and divisions; checked by inspecting the binary. Third, the instruction-set promise: Zkt, DIT and DOIT, covering listed instructions only, excluding division, and covering neither addresses nor branches. Bottom, below every promise: speculative execution, data-dependent prefetchers, frequency scaling, and power and electromagnetic leakage.](figures/guarantee-layers.svg)

*Figure 5. What each layer guarantees. Constant-time code needs the rules, a compiler that preserved them and a hardware promise for every instruction that touches a secret.*

Below the listed instructions lie effects that no current promise covers. Speculative execution can run a secret-dependent load on a path the program never takes architecturally ([Spectre](/spectre-bounds-check-bypass)). A data memory-dependent prefetcher can treat a secret value as an address, and frequency scaling can turn power differences into timing differences; [the crypto-instructions chapter](/crypto-instructions-and-accelerators#dit-doit) describes both.

<Quiz id="q6" />

## Tools that check constant time {#tools}

Reading disassembly works for a function of twenty instructions but not for a library. Three kinds of tools check constant time automatically, each with a different idea of what to look at.

**Dynamic taint with Valgrind.** In 2010, Adam Langley noticed that Valgrind's Memcheck already tracks exactly what Rule 1 and Rule 2 need. Memcheck follows every bit that is uninitialised through the program and reports a conditional jump, or an address, that depends on one. If the program marks its secret as uninitialised, every report is a secret branch or a secret address. Langley's tool, ctgrind, was a small patch to Valgrind; today the client requests `VALGRIND_MAKE_MEM_UNDEFINED` and `VALGRIND_MAKE_MEM_DEFINED` in stock Valgrind do the same. The test runs the real binary, so it sees what the compiler produced.

> [!REALRUN] On a real machine
> The program below marks the PIN 1973 as secret and then calls `ct_eq`, the early-exit compare, a direct table lookup `T[pin[2]]`, a division `1000u / (pin[3] + 1u)` and `ct_lookup`. Compiled by gcc at `-O2` for x86-64 and run under Memcheck, it gives two reports (process ids and code addresses change from run to run):
>
> ```text id="vg-out"
> ==PID== Conditional jump or move depends on uninitialised value(s)
> ==PID==    at 0xADDR: early_eq (vg.c:9)
> ==PID==    by 0xADDR: main (vg.c:28)
> ==PID== 
> ==PID== Use of uninitialised value of size 8
> ==PID==    at 0xADDR: main (vg.c:29)
> ==PID== 
> 0 0 158 250 158
> ```
>
> Line 9 is the `if` of the early-exit compare (Rule 1), and line 29 is the direct lookup, whose address depends on the PIN (Rule 2). `ct_eq` and `ct_lookup` are silent, as they should be. The division on line 30 is also silent although it breaks Rule 3: Memcheck does not treat division operands as something to report. On x86-64, gcc compiled the scan in this program without a branch on the index, so the RISC-V problem of the compiler section does not appear in this binary; a dynamic test checks only the build it runs.
>
> <details><summary>Full program</summary>
>
> ```c title="vg.c"
> #include <stdint.h>
> #include <stdio.h>
> #include <valgrind/memcheck.h>
>
> static uint8_t T[256];
>
> static int early_eq(const uint8_t *a, const uint8_t *b, int n) {
>     for (int i = 0; i < n; i++)
>         if (a[i] != b[i]) return 0;
>     return 1;
> }
> static int ct_eq(const uint8_t *a, const uint8_t *b, int n) {
>     uint32_t d = 0;
>     for (int i = 0; i < n; i++) d |= a[i] ^ b[i];
>     return (int)(1 ^ ((d | -d) >> 31));
> }
> static uint32_t ct_lookup(const uint8_t *t, uint32_t idx) {
>     uint32_t r = 0;
>     for (uint32_t i = 0; i < 256; i++) r |= t[i] & -(uint32_t)(i == idx);
>     return r;
> }
> int main(void) {
>     uint8_t pin[4] = {1, 9, 7, 3}, guess[4] = {1, 9, 0, 0};
>     for (int i = 0; i < 256; i++) T[i] = (uint8_t)(167 * i + 13);
>     VALGRIND_MAKE_MEM_UNDEFINED(pin, sizeof pin);   /* the PIN is secret */
>     uint32_t r[5];
>     r[0] = (uint32_t)ct_eq(guess, pin, 4);          /* no report expected */
>     r[1] = (uint32_t)early_eq(guess, pin, 4);       /* secret branch */
>     r[2] = T[pin[2]];                               /* secret address */
>     r[3] = 1000u / (pin[3] + 1u);                   /* secret division */
>     r[4] = ct_lookup(T, pin[2]);                    /* no report expected */
>     VALGRIND_MAKE_MEM_DEFINED(r, sizeof r);          /* the results are public */
>     printf("%u %u %u %u %u\n", r[0], r[1], r[2], r[3], r[4]);
>     return 0;
> }
> ```
>
> </details>

The silence on the division is the gap KyberSlash fell into, and its authors closed it: they patched Valgrind to report variable-time instructions with secret operands and ran it on more than 1000 implementations of cryptographic primitives in the SUPERCOP benchmarking suite, with several findings. The other limit of a dynamic tool is coverage. It checks only the paths the test inputs exercise and only the binary it runs, so a different compiler, flag or target needs another run.

**Static verification with ct-verif.** In 2016, Almeida, Barbosa, Barthe, Dupressoir and Emmi built ct-verif (USENIX Security), which proves the definition of the [first section](#definition) for all inputs. It builds a **product program** that runs two copies of the function side by side, with equal public inputs and independent secrets. Before every branch it asserts that both copies branch the same way, and before every memory access that both use the same address. A program verifier then proves that no assertion can fail. For `early_eq` the assertion before the `if` compares $a_1[i] \ne b_1[i]$ with $a_2[i] \ne b_2[i]$, which differ when the two secrets differ, so verification fails. For `ct_memeq` the only branch is $i < n$, the same in both copies, so it succeeds. ct-verif works on optimised LLVM code and verified code from NaCl, OpenSSL and FourQ. Its blind spot is the step after LLVM: Simon and colleagues found a select that was branch-free in LLVM's intermediate code and became a jump in the 32-bit x86 back end, as clang's `beqz` above did in the RISC-V back end.

**Statistical testing with dudect.** Reparaz, Balasch and Verbauwhede's dudect (DATE 2017) treats the binary as a black box: it times many runs with a fixed secret and many with random secrets and asks whether the two timing distributions differ. It catches any cause, including a slow divider, but a pass only means that no difference was found with that many measurements ([what a pass means](/testing-for-timing-leaks-welch-and-dudect#pass)). [The next chapter](/testing-for-timing-leaks-welch-and-dudect) works through its statistics and [the dudect method](/testing-for-timing-leaks-welch-and-dudect#dudect) step by step.

![Three stacked boxes. Static verification (ct-verif): reads LLVM intermediate code, covers all inputs, misses what the back end adds. Dynamic taint (Valgrind, ctgrind): runs the real binary, covers executed paths only, misses division in stock Valgrind. Statistical testing (dudect): measures real time, sees any cause, cannot prove absence. A line at the bottom: use more than one.](figures/ct-tools.svg)

*Figure 6. Three ways to check constant time, and what each one misses.*

<Quiz id="q7" />

## Exercise: a constant-time conditional swap {#exercise}

Elliptic-curve scalar multiplication with the Montgomery ladder processes the secret scalar one bit at a time and, at each step, swaps two points if the bit is 1. Write a branch-free swap of two 32-bit words `x` and `y` controlled by a secret bit $b$, and check it on $x = 6$, $y = 9$.

> [!SOLUTION] Show solution
>
> 1. Build the mask $m = -b$, all ones for $b = 1$ and zero for $b = 0$.
> 2. Compute the difference $t = m \wedge (x \oplus y)$. It is $x \oplus y$ when $b = 1$ and 0 when $b = 0$.
> 3. Set $x \leftarrow x \oplus t$ and $y \leftarrow y \oplus t$. For $b = 0$ nothing changes. For $b = 1$, $x \oplus (x \oplus y) = y$ and $y \oplus (x \oplus y) = x$, so the words are swapped.
> 4. With $x = 6$ and $y = 9$, $x \oplus y = 15$. For $b = 1$ the new values are
>
>    $$
>    6 \oplus 15 = 9, \qquad 9 \oplus 15 = 6,
>    $$
>
>    and for $b = 0$, $t = 0$ and both words keep their values.
> 5. The same five operations run for both bits, with no branch and no secret address. In real code, put a value barrier on $m$, because a compiler that sees $b \in \{0, 1\}$ may turn the swap into a branch, as it did with `pick_mask`.

## Sources {#sources}

- Pornin, "Why Constant-Time Crypto?" and "Constant-Time Mul", BearSSL documentation.
- Almeida, Barbosa, Barthe, Dupressoir and Emmi, "Verifying Constant-Time Implementations", USENIX Security 2016.
- Langley, "ctgrind", ImperialViolet, 2010.
- Simon, Chisnall and Anderson, "What You Get is What You C: Controlling Side Effects in Mainstream C Compilers", IEEE EuroS&P 2018.
- Reparaz, Balasch and Verbauwhede, "Dude, is my code constant time?", DATE 2017.
- Bernstein, Bhargavan, Bhasin, Chattopadhyay, Chia, Kannwischer, Kiefer, Paiva, Ravi and Tamvada, "KyberSlash: Exploiting secret-dependent division timings in Kyber implementations", IACR TCHES 2025.
- Purnal, "clangover", 2024, and CVE-2024-37880.
- Yarom, Genkin and Heninger, "CacheBleed: A Timing Attack on OpenSSL Constant Time RSA", CHES 2016.
- Van Bulck, Piessens and Strackx, "Nemesis: Studying Microarchitectural Timing Leaks in Rudimentary CPU Interrupt Logic", ACM CCS 2018.
- Andrysco, Kohlbrenner, Mowery, Jhala, Lerner and Shacham, "On Subnormal Floating Point and Abnormal Timing", IEEE S&P 2015.
- RISC-V International, *RISC-V Cryptography Extensions Volume I*, the Zkt section; Arm, PSTATE.DIT; Intel, *Data Operand Independent Timing ISA Guidance*.
- lowRISC, Ibex documentation, security features.
