---
title: "Transient Execution Attacks and Defences in Interview Questions"
slug: "transient-execution-interview-questions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Thirty interview questions on transient execution: the attack model and taxonomy, Spectre v1, v2, return and store-bypass attacks, Meltdown and its variants, data sampling, load value injection, data-dependent prefetchers, fuzzing RISC-V cores and hardware defences, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, transient-execution, spectre, meltdown, mds, lvi, retpoline, kpti, speculation-barriers, hardware-defences]
series: "hardware-security"
series_order: 98
teaches: [hws-question-bank-transient-execution]
mentions: [hws-transient-execution-attack, hws-speculation-barriers, hws-rsb-speculation, hws-meltdown-us, hws-load-value-injection, hws-transient-fuzzing]
prerequisites: [hardware-defences-against-speculation]
merged_from: []
---

Processor security interviews have asked about Spectre and Meltdown ever since the two papers appeared on the same day in January 2018. The questions have grown with the field. An interviewer today expects you to place an attack in the classification tree, explain on a whiteboard why a mispredicted branch leaks, estimate how long a transient window lasts, and, most of all, name the defence that stops each attack together with what it costs and what it leaves open. This chapter collects thirty such questions on Part X of this course, from the five-step model to hardware designs that make speculation safe. Each question comes first and its full answer sits in a box underneath, so you can work it out on paper before you compare. Every answer links to the chapter that teaches the idea in depth.

All numbers are derived step by step. Three short Python programs compute the ones that take more than a line of arithmetic. Attack numbers come either from the chapters' simulated cores, with their assumptions stated, or from the papers that reported them, credited by name; nothing here was measured on a real processor. The questions grow harder within each group.

**Prerequisites:** Part X of this series, from [the transient execution model](/transient-execution-attacks-model) to [hardware defences against speculation](/hardware-defences-against-speculation).

## The model and the taxonomy {#model}

The first four questions come from [the transient execution model](/transient-execution-attacks-model). Interviewers use them to check that you have one picture that covers every attack before you talk about any of them.

### Question 1. What makes an attack transient? {#definition}

Define a transient execution attack. How does it differ from the T-table cache attack on AES, and why do researchers say its channel is a covert channel even though the victim cooperates with nobody?

> [!SOLUTION] Show solution
>
> 1. A **transient instruction** is one that an out-of-order core executes and later squashes, after a misprediction or because an older instruction faults. The squash restores registers and memory exactly, but it leaves cache fills, TLB entries and predictor updates in place ([what makes an attack transient](/transient-execution-attacks-model#definition)).
> 2. A **transient execution attack** makes the core run transient instructions that read data the program may not reach, encodes that data in microarchitectural state the squash does not restore, and recovers it afterwards with ordinary committed code, usually by timing memory accesses.
> 3. The [T-table attack](/cache-attack-classes#leak) leaks through an access the victim really makes: its committed code indexes a table with key bits, and constant-time code removes the leak. In a transient attack the leaking access exists only on a path the core ran by mistake, so correct, constant-time victim code can still leak. The target is also different: a transient attack usually reads across an isolation boundary (another process, the kernel, an enclave), where a classic timing attack learns something about one computation.
> 4. The code that encodes the secret is chosen by the attacker. In Meltdown the attacker writes it; in Spectre the attacker picks a gadget in the victim's code and steers the core into it. A sender chosen to cooperate with the receiver makes the channel a [covert channel](/side-channel-fundamentals#covert), which is the argument Xiong and Szefer give in their survey.

### Question 2. Which step does each defence break? {#steps}

Name the five steps of a transient execution attack. For each of these defences, say which step it breaks and which attacks it leaves untouched: an `lfence` after a bounds check, kernel page-table isolation, an indirect branch prediction barrier at a process switch, a coarse browser timer, and InvisiSpec.

> [!SOLUTION] Show solution
>
> 1. The steps are **set up** (bring caches and predictors into a known state, make the window long), **trigger** (a misprediction or a faulting load), **access** (a transient load reads the secret), **transmit** (a transient instruction changes state as a function of the secret) and **receive** (committed code measures that state). Steps 2 to 4 run transiently and must fit before the squash ([the five steps](/transient-execution-attacks-model#five-steps)).
> 2. **A fence after the bounds check** breaks the access: no load that uses the index issues until the branch resolves. It stops Spectre-PHT and does nothing against Meltdown, whose code the attacker writes without fences.
> 3. **Page-table isolation** also breaks the access, by removing the kernel's translation while user code runs, so a Meltdown load has nothing to read. It does nothing against Spectre-type attacks, where the victim reads its own data, or against Meltdown variants inside one privilege level.
> 4. **An indirect branch prediction barrier** breaks the set-up step for training that happened before the switch, such as cross-process branch target injection. Training inside the victim's own address space after the switch is untouched.
> 5. **A coarse timer** weakens the receive step. It slows the receiver down without blinding it, because repeating rounds recovers the signal ([defences on the five steps](/transient-execution-attacks-model#defences)); browsers paired it with site isolation, which acts on the access step.
> 6. **InvisiSpec** breaks the transmit step for the cache: a transient load leaves no line behind. In its Futuristic configuration, which treats every load that may be squashed as unsafe, it stops every attack in the tree that transmits through the data cache. Its cheaper Spectre configuration covers only loads behind unresolved branches. Both leave other channels, such as [port contention](/beyond-the-cache-core-timing-channels#portsmash), open.
>
> ![Five rows, one per step of a transient execution attack: set up, trigger, access, transmit, receive. Rows two to four are shaded as transient. Beside each step, the defences that break it: set up, predictor barrier at a switch; trigger, no speculation at all; access, fence after the check and page-table isolation; transmit, InvisiSpec, STT and NDA; receive, coarse timers.](figures/defence-steps.svg)
>
> *Figure 1. The defences of Question 2 placed on the step each one breaks.*

### Question 3. How much work fits in the window? {#window}

Take the simulated core of the five-step model. The access load issues at cycle 1 plus the number of independent one-cycle instructions placed before it, its byte arrives after the load latency, and the transmit load issues one cycle later. The branch resolves one cycle after the bound arrives, and the transmit leaks only if it issues before that cycle. A cached line takes 4 cycles, a line in L2 takes 14 and a line in the last-level cache takes 40. With the bound in the last-level cache, how many padding instructions still allow a leak if the secret is in L1, and if it is in L2? What happens with the bound in L1, and what limits the window on a real core?

> [!SOLUTION] Show solution
>
> 1. With $p$ padding instructions and a secret latency $s$, the transmit issues at cycle $1 + p + s + 1$. A bound of latency $b$ resolves the branch at cycle $b + 1$, so the condition for a leak is
>
>    $$
>    p + s + 2 < b + 1 .
>    $$
>
> 2. Bound in the last-level cache, $b = 40$, secret in L1, $s = 4$: $p + 6 < 41$, so $p \le 34$. With the secret in L2, $s = 14$: $p + 16 < 41$, so $p \le 24$.
> 3. Bound in L1, $b = 4$: the branch resolves at cycle 5, while even with no padding the transmit would issue at cycle 6. No padding works, which is why step 1 evicts the bound ([what makes the window long enough](/spectre-bounds-check-bypass#window)).
>
> ![A cycle axis from 0 to 41. Top lane: the bound load from the last-level cache, issued at cycle 0, arrives at cycle 40, and the branch resolves at cycle 41. Bottom lane: 34 padding instructions fill cycles 1 to 34, the access load issues at cycle 35 and its byte arrives at cycle 39, and the transmit load issues at cycle 40, one cycle before the squash.](figures/window-race.svg)
>
> *Figure 2. The largest padding that still leaks with the bound in the last-level cache and the secret in L1.*
>
> 4. The program in [Question 6](#eviction) checks every padding for the three bound latencies.
> 5. On a real core a second limit applies: everything between the branch and the transmit must fit in the [reorder buffer](/out-of-order-execution-for-attackers#window) while the branch waits. Kiriansky and Waldspurger put Skylake's at 224 micro-operations, about 200 instructions of typical code, half of that per thread under SMT. Kocher and colleagues report that their demonstration still worked with up to 188 simple instructions inserted between the check and the array accesses on a Haswell laptop processor.

### Question 4. Sort the attacks into the tree {#taxonomy}

Place each of these in the classification tree of Canella and colleagues and say what the placement means for the defence: Spectre v1, Spectre v2, SpectreRSB, speculative store bypass, the original Meltdown, Foreshadow, LazyFP, "Spectre Variant 1.2", the `bound` instruction attack, Branch History Injection and Retbleed. Then give Spectre and Meltdown in one minute.

> [!SOLUTION] Show solution
>
> 1. The first split asks what caused the transient execution: a **misprediction** (Spectre-type) or a **fault** (Meltdown-type). The channel plays no part in the classification ([Spectre-type and Meltdown-type](/transient-execution-attacks-model#two-types)).
> 2. **Spectre half**, by the predictor that guessed wrong: Spectre v1 is Spectre-PHT (conditional branches); Spectre v2 and Branch History Injection are Spectre-BTB (indirect branch targets); SpectreRSB is Spectre-RSB (returns); speculative store bypass is Spectre-STL (the store-to-load dependence predictor). Retbleed also lands in Spectre-BTB, because it makes returns fall back to the branch target buffer ([the tree](/transient-execution-attacks-model#taxonomy)).
> 3. **Meltdown half**, by the exception and, for page faults, the page-table bit ignored: the original Meltdown is Meltdown-US (user/supervisor bit); Foreshadow is Meltdown-P (present bit); LazyFP is Meltdown-NM (device not available); "Spectre Variant 1.2" is Meltdown-RW (a store to a read-only page faults); the `bound` attack is Meltdown-BR (bound range exceeded).
> 4. The placement chooses the defence. "Variant 1.2" sounds like Spectre but needs the Meltdown fix, which is to stop forwarding data past the failed check. Meltdown-BR bypasses a bounds check like Spectre v1 but involves no predictor, so predictor defences do nothing and a fence after the bound check is needed. Among the predictor attacks, a flush at a process switch stops cross-address-space training and not same-address-space training.
> 5. **In one minute:** both run instructions that are later squashed and send a secret out, usually through the cache. Spectre gets its transient instructions from a misprediction and tricks the victim into reading data it may legally read, past a software check; it needs changes in software, predictors or speculation itself. Meltdown gets them from a faulting load and lets the attacker's own code read data the hardware should have refused; it is fixed by not forwarding data from a faulting load, or by unmapping the data so that nothing can be forwarded.
>
> ![The classification tree drawn as two halves. Left, Spectre-type with four leaves: PHT holding Spectre v1, BTB holding Spectre v2, BHI and Retbleed, RSB holding SpectreRSB, and STL holding speculative store bypass. Right, Meltdown-type with five leaves: US holding the original Meltdown, P holding Foreshadow, NM holding LazyFP, RW holding Variant 1.2, and BR holding the bound attack.](figures/taxonomy-sort.svg)
>
> *Figure 3. The attacks of Question 4 in the tree. The cause of the transient execution decides the half; the predictor or the exception decides the leaf.*

<Quiz id="q1" />

## Spectre v1 and its mitigations {#spectre-v1}

The next six questions come from [Spectre v1](/spectre-bounds-check-bypass) and [its mitigations](/spectre-v1-mitigations). They are the most common whiteboard questions in the field, and the mitigation questions are where interviewers probe whether you know the costs.

### Question 5. Spectre v1 on a whiteboard {#whiteboard-v1}

Write the bounds-check gadget and explain one attack round. Which load must be slow, which must be fast, and why? How does the attacker keep the predictor trained, why does the probe array use a stride of at least a cache line, and what does the receiver measure?

> [!SOLUTION] Show solution
>
> 1. The gadget has three parts: a **check**, `if (x < array1_size)`; an **access**, `array1[x]`, at an address the attacker controls; and a **transmit**, `array2[v * 256]`, whose cache line depends on the byte $v$ just read ([the gadget](/spectre-bounds-check-bypass#gadget)).
> 2. **Training.** The attacker calls the victim with valid `x` so that the branch's 2-bit counter saturates at "in bounds". One malicious call then moves it only one step, and it still predicts "in bounds" for a second one. Kocher and colleagues' demonstration kept a wide margin for real predictors, which also use history: one malicious call after every five training calls, 30 calls per try ([mistraining](/spectre-bounds-check-bypass#mistraining)).
> 3. **One round.** The attacker evicts `array1_size` and all of `array2`, then calls with an `x` that points from `array1` to the secret. The predictor guesses "in bounds", the access reads the secret from the cache, the transmit loads slot $v$, and only then does the bound arrive. The branch resolves, the core squashes the body, and the line of slot $v$ stays cached.
> 4. **Slow and fast.** The bound must be slow, because its latency is the window. The secret must be fast, or the transmit issues after the squash; the first failed attempt brings an uncached secret into the cache, so a repeat succeeds ([the window](/spectre-bounds-check-bypass#window)).
> 5. **The stride.** Each slot must sit in its own cache line, so the stride is at least 64 bytes; larger strides keep a prefetcher from warming the neighbours of the touched slot. Kocher and colleagues used 256 in the paper's text, 512 in their C demonstration and 4096 in JavaScript.
> 6. **The receiver** times a load of every slot, in a scrambled order so that a stride prefetcher cannot run ahead, and the one fast slot is $v$. Real timings are noisy, so it repeats rounds and scores slots ([the receiver](/spectre-bounds-check-bypass#receiver)).

### Question 6. Evicting a bound without a flush instruction {#eviction}

A core has no instruction that flushes one cache line, as the base RISC-V instruction set has none. Its L1 data cache is 8-way set-associative with random replacement. The attacker evicts the bound by reading addresses that map to the bound's set, each of which misses and replaces a way chosen uniformly at random. What is the chance that the bound survives 16 such reads, and 32? How many reads give at least 99.9% eviction?

> [!SOLUTION] Show solution
>
> 1. Each read replaces the bound's way with probability $1/8$, so the bound survives one read with probability $7/8$, and $n$ independent reads with probability $(7/8)^n$.
> 2. For 16 reads, $(7/8)^{16} = 0.118$, an eviction rate of only 88%. For 32 reads, $(7/8)^{32} = 0.014$, about 99%. That is the rate the BOOM replication of Gonzalez and colleagues reports for its 32 conflicting reads ([replication on BOOM](/spectre-bounds-check-bypass#boom)).
> 3. For 99.9% eviction the survival must be at most 0.001:
>
>    $$
>    n \ge \frac{\ln 0.001}{\ln (7/8)} = 51.7 ,
>    $$
>
>    so 52 reads, with survival 0.00096. The program below prints all three numbers, together with the padding budgets of [Question 3](#window):
>
>    ```python title="window.py" id="window-core"
>    # Transient-window budget (Question 3) and eviction odds (Question 6). No randomness.
>    from math import ceil, log
>
>    HIT, L2, LLC, DRAM = 4, 14, 40, 200      # load latencies in cycles
>
>
>    def leaks(bound, secret, pad):
>        squash = bound + 1                   # the branch resolves one cycle after the bound arrives
>        transmit = 1 + pad + secret + 1      # access at cycle 1 + pad, transmit one cycle after its data
>        return transmit < squash
>
>
>    for bound in (HIT, LLC, DRAM):
>        for secret in (HIT, L2):
>            pads = [p for p in range(400) if leaks(bound, secret, p)]
>            best = max(pads) if pads else "none"
>            print(f"Q3: bound {bound:3}, secret {secret:2}: largest padding {best}")
>
>    for n in (16, 32):
>        print(f"Q6: {n} reads into an 8-way random set: target survives with p = {(7 / 8) ** n:.4f}")
>    need = ceil(log(0.001) / log(7 / 8))
>    print(f"Q6: reads for 99.9% eviction: {need} (survival {(7 / 8) ** need:.5f})")
>    ```
>
>    ```text id="window-out"
>    Q3: bound   4, secret  4: largest padding none
>    Q3: bound   4, secret 14: largest padding none
>    Q3: bound  40, secret  4: largest padding 34
>    Q3: bound  40, secret 14: largest padding 24
>    Q3: bound 200, secret  4: largest padding 194
>    Q3: bound 200, secret 14: largest padding 184
>    Q6: 16 reads into an 8-way random set: target survives with p = 0.1181
>    Q6: 32 reads into an 8-way random set: target survives with p = 0.0139
>    Q6: reads for 99.9% eviction: 52 (survival 0.00096)
>    ```
>
> 4. Random replacement turns eviction into a probability, and every extra read costs the attacker time per round. With LRU replacement 8 reads would evict for certain. Cores with a flush instruction make this step trivial; RISC-V's Zicbom extension later added `cbo.flush`, which the operating system may or may not let user code execute.

### Question 7. Index masking by hand {#masking}

The Linux kernel's portable `array_index_nospec(x, n)` computes the mask $\lnot(x \mathbin{|} (n - 1 - x)) \gg 63$ with an arithmetic shift on 64-bit values. Work the same formula in 8 bits (shift by 7) for $n = 16$ with $x = 9$ and $x = 20$. Why does the result stay correct when the bounds-check branch is mispredicted? What does a WebKit-style mask, the length rounded up to a power of two minus one, allow for a 100-element array? Explain the defence and its cost.

> [!SOLUTION] Show solution
>
> 1. **$x = 9$.** $n - 1 - x = 6$, which is `00000110`, and $x$ is `00001001`. The OR is `00001111`, whose top bit is 0. The inversion makes the top bit 1, the arithmetic shift copies it everywhere, and the mask is `11111111`, so the index stays 9 ([index masking](/spectre-v1-mitigations#masking)).
> 2. **$x = 20$.** The subtraction wraps: $15 - 20 = -5$, which modulo 256 is 251, `11111011`. Its top bit is already 1, the OR with `00010100` keeps it, the inversion clears it, and the mask is `00000000`. The index becomes 0.
>
> ![Two columns of 8-bit rows for an array of 16 elements. Left, x equals 9: n minus 1 minus x is 00000110, x is 00001001, their OR is 00001111 with top bit 0, the mask is 11111111 and the index is 9. Right, x equals 20: n minus 1 minus x wraps to 11111011, x is 00010100, their OR is 11111111 with top bit 1, the mask is 00000000 and the index is 0.](figures/index-mask.svg)
>
> *Figure 4. The mask is decided by the top bit of one OR. An index out of bounds makes that bit 1 and the mask 0.*
>
> 3. The mask is computed by arithmetic on the real values. Arithmetic is not predicted on a core without value prediction, so the masked index is correct even on a path the branch predictor chose wrongly, and an out-of-bounds index reads element 0, which the program reads anyway.
> 4. The program applies the formula at 8 and 64 bits, including the huge index $2^{64} - 20$, and computes the power-of-two mask:
>
>    ```python title="mask.py" id="mask-core"
>    # Index masking for Question 7: the Linux formula at 8 and 64 bits, and a power-of-two mask.
>    def mask(x, n, bits):
>        full = (1 << bits) - 1
>        v = ~(x | ((n - 1 - x) & full)) & full   # NOT (x OR (n - 1 - x)), modulo 2^bits
>        return full if v >> (bits - 1) else 0    # the arithmetic shift copies the top bit everywhere
>
>
>    for x in (9, 20):
>        m = mask(x, 16, 8)
>        print(f"8-bit, n = 16, x = {x:2}: n-1-x = {(15 - x) % 256:08b}, "
>              f"x = {x:08b}, mask = {m:08b}, index {x & m}")
>
>    for x in (9, 20, 2**64 - 20):
>        print(f"64-bit, n = 16, x = {x}: index {x & mask(x, 16, 64)}")
>
>    n = 100
>    pmask = (1 << (n - 1).bit_length()) - 1      # length rounded up to a power of two, minus one
>    print(f"power-of-two mask for {n} elements: {pmask}, reaches {pmask - (n - 1)} past the end")
>    ```
>
>    ```text id="mask-out"
>    8-bit, n = 16, x =  9: n-1-x = 00000110, x = 00001001, mask = 11111111, index 9
>    8-bit, n = 16, x = 20: n-1-x = 11111011, x = 00010100, mask = 00000000, index 0
>    64-bit, n = 16, x = 9: index 9
>    64-bit, n = 16, x = 20: index 0
>    64-bit, n = 16, x = 18446744073709551596: index 0
>    power-of-two mask for 100 elements: 127, reaches 28 past the end
>    ```
>
> 5. **The power-of-two mask.** A 100-element array gets the mask 127, so a transient read can reach index 127, which is 28 elements past the last valid one. It needs no comparison at all and bounds the read to a small region the engine controls; it does not keep it inside the array.
> 6. **Cost and conditions.** On x86 the mask is two instructions, `cmp` and `sbb`, and it delays only the access load until the bound arrives, while independent work continues. Three conditions come with it: the compiler must not optimise the mask away inside the `if` (the kernel hides the index from it), element 0 must be harmless, and someone must find every site that needs it. WebKit reported less than 2.5% on JetStream for its masks.

### Question 8. Fences, masks or SLH: the defences and their costs {#v1-costs}

Compare a fence after every conditional branch, speculative load hardening (SLH) on every load, and masking or fences at chosen sites. On Google's microbenchmark suite, Carruth reports that the `lfence`-everywhere build lost 74.8% of its performance and the SLH build 36.4%; on a large server application measured in queries per second, 62% and 29%. How many times faster does SLH-protected code run than fence-protected code on each workload? When would you still choose targeted masking?

> [!SOLUTION] Show solution
>
> 1. **What each does.** A fence after the branch stops every younger instruction until the branch resolves, including independent work ([barriers](/spectre-v1-mitigations#barriers)). SLH lets speculation run, keeps a predicate state that a conditional move sets to all ones on a mispredicted path, and ORs it into every loaded value, so a transient load returns all ones before it can choose a cache line ([SLH](/spectre-v1-mitigations#slh)). A mask clamps one index with arithmetic.
> 2. **Relative speed.** A loss of 74.8% leaves $1 - 0.748 = 0.252$ of the baseline, and a loss of 36.4% leaves 0.636, so on the microbenchmarks SLH code runs
>
>    $$
>    \frac{0.636}{0.252} = 2.52
>    $$
>
>    times as fast as fenced code, the 2.5 times that Carruth's table prints. On the server workload, $1 - 0.62 = 0.38$ against $1 - 0.29 = 0.71$ gives $0.71/0.38 = 1.87$, almost twice as fast ([what the defences cost](/spectre-v1-mitigations#cost)).
> 3. **Why SLH is cheaper.** A fence delays everything younger; SLH delays only the instructions that depend on a loaded value until the predicate state is known. Carruth estimates SLH's overhead for typical programs at between 10% and 50%.
> 4. **What SLH leaves.** Secrets already in registers are not protected, loads at fixed addresses are not hardened, and indirect branches are left to retpolines.
> 5. **Targeted masking** costs almost nothing per site, so it is the right choice where the trust boundary is clear and the sites can be listed, as in a kernel's system-call handlers. Its weakness is the search: Kocher found that Microsoft's `/Qspectre` inserted a fence in only 2 of 15 variations of the gadget. Code that handles secrets beside untrusted code, with no reliable list of sites, is where SLH's tens of percent are worth paying.

### Question 9. Spectre 1.1 and the fence that does not help {#spectre-1-1}

The code `if (y < lenc) c[y] = z;` takes `y` and `z` from the attacker. Explain how a transient store can hijack control flow without ever reaching memory, and why a fence placed between the check and the loads of a separate v1 gadget elsewhere in the program does not stop it.

> [!SOLUTION] Show solution
>
> 1. With the branch mispredicted, the store runs transiently. A transient store waits in the store buffer and is deleted by the squash, but while it waits, younger loads to the same address receive its value by store-to-load forwarding ([Spectre 1.1](/spectre-bounds-check-bypass#spectre-1-1)).
> 2. The attacker picks `y` so that `c + y` is the slot of the function's saved return address, and `z` as the address of code it wants run. When the function returns, the return instruction loads its target, receives `z` by forwarding, and the core fetches from `z` transiently.
> 3. The code at `z` can be the access and transmit of any gadget, which leaves a cache footprint before the bound arrives and the store, the return and everything after it are squashed. The stack in memory never changed.
> 4. A fence after another gadget's bounds check protects only the path through that check. Here the attacker jumps directly into the gadget's body, past the fence, so the fence is never executed. The store's own check needs protection: mask `y` or fence after `lenc`. Kiriansky and Waldspurger, who named the attack, noted that no compiler analysis at the time found vulnerable stores automatically.

### Question 10. A speculation barrier on RISC-V {#riscv-barrier}

True or false, with an explanation: on RISC-V, `fence.i` after a bounds check is a portable speculation barrier. What can RISC-V software do against Spectre v1 today?

> [!SOLUTION] Show solution
>
> 1. **False.** The unprivileged specification defines `fence` to order memory accesses as other harts and devices see them, and `fence.i` to make a hart's own stores visible to its instruction fetch. Neither says what a core may execute speculatively ([RISC-V has no barrier yet](/spectre-v1-mitigations#riscv)).
> 2. A core may implement `fence.i` by draining its pipeline, which stops speculation, or by flushing only its fetch stage, which does not. A Linux kernel discussion about the BPF compiler reported that `fence.i` prevented Spectre-PHT on three cores that drain, and was answered that the specification makes it only a retirement barrier.
> 3. RISC-V International's security committee approved work on standard speculation barriers in 2025; until they are ratified and implemented, software has branchless index masking (the kernel's RISC-V port uses the portable C formula), a barrier the core's vendor documents, or nothing on in-order cores that do not speculate far past a branch. Compilers reflect this: GCC warns that RISC-V has no speculation barrier for `__builtin_speculation_safe_value`, and LLVM has no SLH for RISC-V.

<Quiz id="q2" />

## Branch targets and returns {#targets}

Five questions come from [Spectre v2 and Branch History Injection](/spectre-branch-target-injection-and-bhi) and [return speculation](/spectre-returns-rsb-retbleed-inception). Here the attacker controls where the core jumps, and the defences are a mixture of compiler constructions, microcode controls and their measured costs.

### Question 11. What a retpoline costs {#retpoline}

Explain how a retpoline stops branch target injection. A program runs on a 2.5 GHz core and executes 10 million indirect branches per second. Without retpolines the predictor gets 98% of them right and a misprediction costs 25 cycles; with retpolines every indirect branch costs one misprediction. What fraction of the core's cycles do the retpolines add, and why do newer kernels avoid them?

> [!SOLUTION] Show solution
>
> 1. A retpoline replaces `jmp *%r11` with a `call` to a short sequence that overwrites its own return address on the stack with the real target and returns. The return is predicted from the return stack buffer entry that the sequence's own `call` wrote, which points at a loop of `pause` and `lfence`. Speculation spins there until the real target arrives from the stack, so the indirect predictor never supplies a target and no attacker can steer it ([retpoline](/spectre-branch-target-injection-and-bhi#retpoline)).
> 2. **Without retpolines**, 2% of the branches mispredict, which costs, in cycles per second,
>
>    $$
>    10^{7} \times 0.02 \times 25 = 5 \times 10^{6} .
>    $$
>
> 3. **With retpolines** every branch pays, so the cost in cycles per second is
>
>    $$
>    10^{7} \times 25 = 2.5 \times 10^{8} .
>    $$
>
> 4. The difference as a share of $2.5 \times 10^{9}$ cycles per second:
>
>    $$
>    \frac{2.5 \times 10^{8} - 5 \times 10^{6}}{2.5 \times 10^{9}} = 9.8\% .
>    $$
>
> 5. Interpreters and code dominated by virtual calls pay this kind of price. Where the hardware offers enhanced IBRS, set once at boot, kernels drop retpolines and regain prediction. Retpolines also rest on returns being predicted only by the return stack, which fails on cores that fall back to the branch target buffer when the stack is empty.

### Question 12. IBRS, eIBRS, STIBP and IBPB: the defences and their costs {#controls}

For each of the x86 controls IBPB, legacy IBRS, enhanced IBRS and STIBP, and for Arm's CSV2, say which training path it closes, how it is applied, and what it costs. Which pair of domains does none of the x86 controls separate?

> [!SOLUTION] Show solution
>
> 1. **IBPB** is a command: indirect branches before it cannot steer those after it. The operating system issues it when switching between processes or virtual machines that must not influence each other. The cost is the flush and the relearning afterwards; Li, Yavarzadeh and Tullsen cite overheads of up to 50% when it is used often, so Linux issues it by default only for tasks that ask through `prctl` ([hardware controls](/spectre-branch-target-injection-and-bhi#controls)).
> 2. **Legacy IBRS** keeps less privileged modes from steering more privileged ones, but it had to be written on every kernel entry, and on Skylake setting it simply turns indirect prediction off: expensive system calls.
> 3. **Enhanced IBRS** is set once at boot and the hardware keeps the predictor modes apart, at low cost. AMD's counterparts are always-on IBRS and Automatic IBRS.
> 4. **STIBP** stops one hardware thread from steering its SMT sibling. Intel's eIBRS enables it as well; on AMD it must be set separately, and Linux sets it per task on request. It costs some prediction accuracy with SMT on.
> 5. **CSV2** on Arm is a promise built into the core that branch targets trained in one context (exception level, security state, address-space and virtual-machine identifiers) cannot steer another, so it also separates processes.
> 6. **The gap.** None of the x86 controls separates code running in the same mode: two processes of one user on one core are separated only by IBPB at the switch, and two parts of the kernel by nothing. RISC-V defines no such controls at all, so a RISC-V core that predicts indirect targets must tag or flush its predictors and document how.

### Question 13. Why did BHI bypass eIBRS? {#bhi}

Explain why Branch History Injection worked on Intel processors with enhanced IBRS. In a toy predictor where the history buffer has 8 bits and exactly one user history makes the kernel's dispatch jump select the attacker's entry, how many system calls does a search that tries the histories in random order without repetition need on average, and at worst? What fixed BHI, and at what cost?

> [!SOLUTION] Show solution
>
> 1. **What eIBRS isolates.** It tags target entries with the predictor mode, so an entry written in user mode is never used in kernel mode. The [branch history buffer](/branch-predictors-for-attackers#indirect) that selects which entry a kernel indirect branch reads is one register for all modes, and user code fills it just before a system call ([BHI](/spectre-branch-target-injection-and-bhi#bhi)).
> 2. **The attack** of Barberis and colleagues (USENIX Security 2022) let the kernel train its own entry by running the attacker's unprivileged eBPF program through an indirect call, then searched for a user history that made the system-call dispatch jump select that entry. The kernel then speculatively ran the eBPF program with a kernel address the user chose. On a Core i7-10700K it leaked kernel memory at 160 bytes per second.
> 3. **The search.** With one colliding history among $2^8 = 256$, tried in random order without repetition, the colliding one is equally likely to be at each position, so the expected number of tries is
>
>    $$
>    \frac{256 + 1}{2} = 128.5 ,
>    $$
>
>    and the worst case is 256. The paper's search needed a few thousand trials, 13 seconds on average, because the real index hashes more bits.
> 4. **Fixes.** Unprivileged eBPF was turned off by default. On older processors, Linux runs a loop of taken branches on every system-call entry and VM exit that pushes the user's history out; Alder Lake and newer processors have the BHI_DIS_S control, which keeps kernel indirect branches from using history written in user mode. Arm uses a loop of $k$ taken branches with $k$ from 8 to 32 depending on the core, or a ClearBHB instruction. Retpolines also stop it, since a branch that is never predicted cannot be predicted to the gadget ([stopping BHI](/spectre-branch-target-injection-and-bhi#bhi-fixes)).
> 5. **Costs.** The loop runs on every system call, so its cost scales with the system-call rate; BHI_DIS_S costs nothing per call but may reduce prediction accuracy in the kernel. Neither stops the kernel-to-kernel variant, in which the eBPF program shapes the kernel's history itself; turning off unprivileged eBPF closes that path. The eBPF switch was also the only default fix until 2024, when InSpectre Gadget showed a native BHI exploit using ordinary kernel code, which leaked 3.5 kB per second. Linux then turned on the clearing loop or BHI_DIS_S by default.

### Question 14. Why are returns attack surface? {#returns}

Retpoline turns indirect jumps into returns. Explain why returns are themselves attack surface, covering return stack mismatch, underflow, Retbleed and Inception, and say which defence answers each.

> [!SOLUTION] Show solution
>
> 1. A return is an indirect jump whose target lives in memory, so the core predicts it from the return stack buffer (RSB), a small hardware stack that calls push and returns pop ([when the stacks disagree](/spectre-returns-rsb-retbleed-inception#mismatch)).
> 2. **Mismatch.** The RSB and the real stack disagree when software removes a return address, when a call chain overflows the RSB, when a squashed call leaves an entry, or when another context left entries behind. SpectreRSB and ret2spec used these. **RSB stuffing** at context switches and VM exits, which overwrites every entry with the address of a harmless trap, stops the cross-context cases ([stuffing](/spectre-returns-rsb-retbleed-inception#stuffing)).
> 3. **Underflow.** When the RSB is empty, Skylake-generation Intel cores predict the return from the branch target buffer, which an attacker can train ([underflow](/spectre-returns-rsb-retbleed-inception#underflow)).
> 4. **Retbleed** turned that into a kernel attack: deep call chains on Intel, and on AMD Zen 1 and Zen 2 any return whose address collides with an attacker's jump in the BTB. Retpoline left every ordinary return exposed ([Retbleed](/spectre-returns-rsb-retbleed-inception#retbleed)). The answers were IBRS or call depth tracking on Intel (Retbleed measured 20.25% UnixBench overhead for IBRS on Coffee Lake) and the untrained return thunk on AMD (13.56% on Zen 2).
> 5. **Inception** broke the assumption that cleaning at entry is enough. A phantom call, predicted at an instruction that is no branch, pushes the RSB from inside the kernel after every entry-time defence has run, and a squash on AMD cores does not restore the overwritten slots. IBPB on every entry works on the first Zen cores at a UnixBench overhead between 93.1% and 239.2%; AMD's fix is Safe RET with an extended IBPB, which costs one mispredicted return on every return ([Inception](/spectre-returns-rsb-retbleed-inception#inception)).

### Question 15. Call depth tracking by the numbers {#call-depth}

On Skylake-generation cores Linux can keep a 64-bit counter per CPU that starts with only the top bit set, shifts right arithmetically by 5 on every call and left by 5 on every return, and refills the RSB with 16 entries when a return finds the counter at zero, after which every bit is set. After how many calls does the counter saturate? From a full counter, which return finds zero, and how many entries of a 16-entry RSB are left at that point? What does this defence cost?

> [!SOLUTION] Show solution
>
> 1. After $n$ calls the top $1 + 5n$ bits are set. The counter is full when $1 + 5n \ge 64$:
>
>    $$
>    n = \left\lceil \frac{64 - 1}{5} \right\rceil = 13 .
>    $$
>
> 2. Each return shifts left by 5, so from all 64 bits set the counter reaches zero after
>
>    $$
>    \left\lceil \frac{64}{5} \right\rceil = 13
>    $$
>
>    returns. The 13th return refills the RSB, at a point where 12 returns have consumed 12 of 16 entries and 4 are left, so the stack never runs dry ([call depth tracking](/spectre-returns-rsb-retbleed-inception#stuffing)).
> 3. The program follows the counter bit by bit:
>
>    ```python title="calldepth.py" id="calldepth-core"
>    # Call depth tracking for Question 15: a 64-bit counter shifted by 5 on every call and return.
>    BITS, SHIFT = 64, 5
>    FULL = (1 << BITS) - 1
>    TOP = 1 << (BITS - 1)
>
>
>    def call(c):        # arithmetic shift right: the top bit is copied into the vacated bits
>        return (c >> SHIFT) | (FULL ^ (FULL >> SHIFT)) if c & TOP else c >> SHIFT
>
>
>    def ret(c):         # shift left; reaching zero means the return stack may be empty
>        return (c << SHIFT) & FULL
>
>
>    c, calls = TOP, 0   # call depth zero: only the top bit is set
>    while c != FULL:
>        c, calls = call(c), calls + 1
>    print(f"the counter saturates after {calls} calls")
>
>    returns = 0
>    while c:
>        c, returns = ret(c), returns + 1
>    print(f"from a full counter, return {returns} finds zero and refills the stack")
>    print(f"entries left in a 16-entry stack when that return comes: {16 - (returns - 1)}")
>    ```
>
>    ```text id="calldepth-out"
>    the counter saturates after 13 calls
>    from a full counter, return 13 finds zero and refills the stack
>    entries left in a 16-entry stack when that return comes: 4
>    ```
>
> 4. **Cost.** A shift on every call and return, and a refill of 16 entries whenever the kernel unwinds past 12 levels; the returns that then consume trap entries mispredict harmlessly. The kernel's own comment admits that the CPU can speculate around the counter, so the defence makes exploitation very hard without proving it impossible. Cores with enhanced IBRS use the cheaper hardware control instead.

<Quiz id="q3" />

## Speculative store bypass {#ssb}

Two questions come from [speculative store bypass](/speculative-store-bypass), the Spectre variant whose predictor guesses about memory addresses instead of branches.

### Question 16. What does the bypassing load read? {#stale}

A routine overwrites a pointer slot with a pointer to public data and then reads the slot back and follows the pointer. The store reaches the slot through a pointer that has been evicted from the cache; the load names the slot directly. What value does the load see transiently, and why do language sandboxes care most? How does predictive store forwarding on AMD Zen 3 differ?

> [!SOLUTION] Show solution
>
> 1. The store's address arrives late, so the core cannot tell whether the two overlap, and its memory dependence predictor guesses that they do not. The load skips every older store whose address is unknown and returns what it would have returned without them: forwarded data from a known older store if one covers its bytes, otherwise the cache ([what the bypassing load reads](/speculative-store-bypass#stale)).
> 2. Here that is the old contents of the slot, the pointer to the secret. The dependent load follows it, reads the secret and transmits it before the store's address arrives and the core squashes. The general rule is that a bypassing load sees the most recent value of its bytes before the stores it skipped: a pointer before it was sanitised, an index before it was clamped, a key before it was zeroed.
> 3. Only an unknown **address** opens the bypass. A store with a known address and late data is matched at once, and the load waits for the data.
> 4. **Sandboxes.** A JavaScript engine, the kernel's eBPF and WebAssembly runtimes run untrusted code in the same address space as secrets and rely on rewriting pointers and clamping indices, exactly the stores this attack runs past. There the attacker writes the store and the load and can delay the address at will ([who can run the gadget](/speculative-store-bypass#sandboxes)).
> 5. **Predictive store forwarding** guesses which older store supplies a load and forwards its data before either address is known. When the guess is wrong, the load sees a **new value of a different cell**, while a bypassing load sees an **old value of its own cell**. Setting SSBD also turns PSF off ([PSF](/speculative-store-bypass#psf)).

### Question 17. SSBD: the defence and its cost {#ssbd}

In the simulated core of the store-bypass chapter, a load that caused a memory-ordering violation sets a bit in a wait table and waits from then on, and the whole table is cleared every 16384 cycles. After one leaked byte the receiver times 256 probe slots, 255 of them cold at 200 cycles and one warm at 4 cycles. How many times is the table cleared during the probe, and what does that mean for the attacker? Then explain SSBD, what it costs and why operating systems apply it per process.

> [!SOLUTION] Show solution
>
> 1. The probe takes
>
>    $$
>    255 \times 200 + 4 = 51004\ \text{cycles},
>    $$
>
>    which passes the multiples 16384, 32768 and 49152 of the clearing period: $\lfloor 51004 / 16384 \rfloor = 3$ clears. The load's wait bit is gone by the next attack call, so the load runs ahead again and the attacker loses nothing by having trained the predictor ([the simulated attack](/speculative-store-bypass#simulated)). Every real design must let loads speculate again at some point, or one conflict would slow a load forever.
> 2. **SSBD** keeps loads from executing ahead of older stores whose addresses are unknown. Intel and newer AMD cores implement it as bit 2 of `SPEC_CTRL`, older AMD cores in a family-specific register, and Arm as the processor state bit SSBS with the opposite sense, plus the SSBB barrier for targeted use ([SSBD](/speculative-store-bypass#ssbd)).
> 3. **Cost.** A load behind a store with a late address usually does not depend on it, and under SSBD it waits anyway. Intel reported a slowdown of about 2 to 8 percent on benchmark scores at disclosure and shipped the control off by default ([what SSBD costs](/speculative-store-bypass#cost)).
> 4. **Policy.** The benefit exists only for untrusted code inside a shared address space, so Linux applies SSBD to processes that ask for it through `prctl`. Until version 5.16 the default also enabled it for every seccomp process; since then it is opt-in per process, because many seccomp users ran trusted code and paid for nothing. A targeted alternative is to keep a clamped value in a register, or to put a barrier between the store and the load.

<Quiz id="q4" />

## Meltdown and its relatives {#meltdown}

Four questions come from [Meltdown and the fault-based attacks](/meltdown-and-fault-based-transients). The classic interview question, why AMD was not affected, opens the group.

### Question 18. Why KPTI stops Meltdown-US, and why AMD was not affected {#meltdown-us}

Explain the race in Meltdown-US. Why does kernel page-table isolation stop it, why were AMD processors not affected, and what does the hardware fix on newer Intel processors change?

> [!SOLUTION] Show solution
>
> 1. **The race.** A user-mode load of a kernel address translates successfully, because the kernel is mapped in every address space, and the data comes from the cache while the permission check fails. The fault is recorded and taken only when the load retires. Until then, dependent instructions receive the byte and use it to load one line of a probe array, which survives the squash ([the race](/meltdown-and-fault-based-transients#race)).
> 2. **KPTI** gives each process a user set of page tables that maps only the few kernel pages needed to enter the kernel, and switches to the full set on every entry. While user code runs, a kernel address has no translation, so there is no physical address to read and nothing to forward ([KPTI](/meltdown-and-fault-based-transients#kpti)).
> 3. **AMD.** Executing past a fault is necessary but not sufficient. AMD's load unit does not pass data from an access that would fault for privilege to dependent instructions, as its engineers wrote when Linux introduced page-table isolation, so the transient code receives no secret ([why only some processors](/meltdown-and-fault-based-transients#which-cores)).
> 4. **The hardware fix.** Intel processors from Whiskey Lake onwards stop the data at the permission check and report it in the RDCL_NO bit; kernels that see it leave KPTI off. A RISC-V core is in the same position as x86: its specification says when a page fault is raised and nothing about what transient dependents see, so it is safe only if a load that fails the U-bit check returns no data.

### Question 19. What KPTI costs {#kpti-cost}

A server core at 2.5 GHz makes 200,000 system calls per second. Each call writes the page-table root twice, at entry and at exit, and each write costs about 100 cycles. What share of the core do the writes take? Why are measured overheads higher, and what does PCID change?

> [!SOLUTION] Show solution
>
> 1. Cycles spent on the writes per second:
>
>    $$
>    \begin{aligned}
>    200{,}000 \times 2 \times 100 &= 4 \times 10^{7},\\
>    \frac{4 \times 10^{7}}{2.5 \times 10^{9}} &= 1.6\% .
>    \end{aligned}
>    $$
>
> 2. Measured overheads are higher because the entry and exit code does more than write the root, and without PCID every write also flushes the whole TLB, so each system call is followed by page walks. Gregg reported about 2% at 50,000 system calls per second on a test that touched almost no memory, where the writes alone explain only part of it ([what KPTI costs](/meltdown-and-fault-based-transients#kpti-cost)).
> 3. **PCID** tags TLB entries with an address-space number, so both sets of translations survive the switch. In Gregg's test with a 100 MB working set at 5,000 calls per second, the overhead fell from about 2.1% without PCID to about 0.5% with it.
> 4. The cost grows with the rate of kernel entries, which is why I/O-heavy servers felt KPTI and compute-bound programs did not; KAISER's authors measured 0.28% on average on benchmarks that make few system calls.

### Question 20. Foreshadow and the L1 {#l1tf}

Why could plain Meltdown not read SGX enclave memory, and how did Foreshadow get around that? Why does an L1 terminal fault leak only from the L1 data cache? Name the defence for the operating-system case and the hypervisor case. Finally, a side question from the Meltdown paper: kernel address randomisation places the direct-physical map within a range of $2^{40}$ bytes; how many probes find the map on a machine with 16 GiB of memory?

> [!SOLUTION] Show solution
>
> 1. A read of enclave memory from outside does not fault: SGX's abort-page semantics return all ones. With no fault there is no race. Foreshadow cleared the present bit of the enclave page's entry with `mprotect`, so the ordinary page-table check fails first and the access faults ([Foreshadow](/meltdown-and-fault-based-transients#foreshadow)).
> 2. At a not-present entry the walk stops, but the L1 data cache is indexed in parallel with translation and the entry's frame-number field still reaches the tag comparison. If L1 holds a line with that physical tag, its data is forwarded; a line only in L2 is never reached. The paper's attempts with the secret in L2 all failed, although L2 is only 6 cycles slower.
> 3. **Operating system:** Linux inverts the address bits of every not-present entry, so the frame field points above installed memory, at no cost ([stopping L1TF](/meltdown-and-fault-based-transients#l1tf-fixes)). **Hypervisor:** a guest writes any frame number into its own entries, so the hypervisor flushes L1 before entering the guest, and keeps guests off cores whose sibling thread could refill L1, by core scheduling or by turning SMT off. Linux reports slowdowns between 1% and 50% for the flush, depending on how often the guest exits.
> 4. **The probes.** With 16 GiB, which is $2^{34}$ bytes, any step of $2^{34}$ inside the randomised range lands somewhere in the linear map, so at most
>
>    $$
>    \frac{2^{40}}{2^{34}} = 2^{6} = 64
>    $$
>
>    probes are needed. The paper's example, at least 8 GiB, gives 128 ([finding the direct map](/meltdown-and-fault-based-transients#practical)).

### Question 21. Which Meltdown variants survived the patches? {#variants}

Canella and colleagues re-ran their proofs of concept on fully patched systems in 2019. Which Meltdown-type variants still worked, and why did the deployed fixes miss them? How is Meltdown-NM fixed?

> [!SOLUTION] Show solution
>
> 1. Meltdown-RW, Meltdown-PK and Meltdown-BR, in both its `bound` and its MPX form, still worked on Intel. Meltdown-BR with `bound` also worked on an AMD Ryzen Threadripper, so AMD's immunity to Meltdown-US does not extend to every Meltdown-type variant ([the Meltdown family](/meltdown-and-fault-based-transients#variants)).
> 2. The deployed fixes targeted attacks that cross from one protection domain into another: KPTI unmaps the kernel, and the RDCL_NO hardware stops forwarding across the user-supervisor check. These three variants stay inside one privilege level. Meltdown-RW writes transiently to read-only data in the same process; Meltdown-PK reads memory that the process itself locked with a protection key; Meltdown-BR reads past an array bound checked by the `bound` instruction or MPX.
> 3. Their fixes are specific: no forwarding before the write-permission check for RW, a separate address space for key-protected secrets (or silicon that stops the forwarding) for PK, and a fence after each bound check for BR.
> 4. **Meltdown-NM** (LazyFP) exploits lazy switching of floating-point registers: the first use by the next process raises a device-not-available fault, and before it is taken transient instructions read the previous owner's registers. The fix is eager switching, saving and restoring the registers on every switch, which removes the fault and with it the window.

<Quiz id="q5" />

## Data sampling and load value injection {#sampling}

Four questions come from [microarchitectural data sampling](/microarchitectural-data-sampling) and [load value injection](/load-value-injection). In both, the transient value comes from a buffer inside the core, and the defences erase or fence that path.

### Question 22. Which buffer, which thread? {#buffers}

Which internal buffer does each of RIDL, Fallout and ZombieLoad sample, and which of them can read data from the other hardware thread of an SMT core? Why does the store-buffer attack cross threads only in one special case?

> [!SOLUTION] Show solution
>
> 1. **RIDL** samples the line fill buffers and the load ports; **ZombieLoad** the line fill buffers, through faulting or assisted loads; **Fallout** the store buffer, through Write Transient Forwarding, where a failed load matches an older store on its low 12 address bits ([the buffers](/microarchitectural-data-sampling#family)).
> 2. The fill buffers (12 entries measured on Skylake and later) and the load ports are shared by both hyperthreads, so RIDL and ZombieLoad read the sibling's data while it runs ([RIDL](/microarchitectural-data-sampling#ridl), [ZombieLoad](/microarchitectural-data-sampling#zombieload)).
> 3. The store buffer, 56 entries on Skylake, is split statically between the two threads, so a thread sees only its own half. The exception is a thread going idle: the busy thread then receives the whole buffer, including the idle thread's old entries. Clearing before idle closes that path ([Fallout](/microarchitectural-data-sampling#fallout)).
>
> ![The core with two hardware threads at the top and the L1 data cache below. Between them, the store buffer is drawn split into a half for thread 0 and a half for thread 1, labelled Fallout and partitioned. The line fill buffers and the load ports are drawn as single shared blocks, labelled RIDL and ZombieLoad for the fill buffers and RIDL for the load ports, and marked shared.](figures/mds-buffers.svg)
>
> *Figure 5. The buffers that data sampling reads, and which of them the two threads share.*

### Question 23. VERW clearing: when, what it costs, and why SMT defeats it {#verw}

Where does an operating system execute `VERW` against MDS? A core at 2.5 GHz returns to user space 250,000 times per second; assume that one clearing costs 500 cycles including the refills it causes. What share of the core goes to clearing? Why does clearing not protect a victim on the sibling thread, and what does that cost?

> [!SOLUTION] Show solution
>
> 1. With the `MD_CLEAR` microcode, the memory-operand form of `VERW` overwrites the store buffer, the fill buffers and the load ports. Linux executes it on every return to user space, as late as possible; hypervisors before every VM entry; the kernel before a hyperthread goes idle on processors affected only by the store-buffer variant; and the hardware itself on enclave entry and exit ([clearing with VERW](/microarchitectural-data-sampling#verw)).
> 2. Cycles spent clearing per second, and their share of the core:
>
>    $$
>    \begin{aligned}
>    250{,}000 \times 500 &= 1.25 \times 10^{8},\\
>    \frac{1.25 \times 10^{8}}{2.5 \times 10^{9}} &= 5\% .
>    \end{aligned}
>    $$
>
>    The cost scales with the transition rate, so I/O-heavy and VM-exit-heavy workloads pay most.
> 3. Clearing is an event in one thread's instruction stream, while the fill buffers and load ports belong to the core. A victim on the sibling thread refills them immediately after the attacker's thread clears ([why a sibling defeats the clearing](/microarchitectural-data-sampling#smt)).
> 4. The complete defence turns SMT off or schedules only mutually trusting tasks on one core, bringing the sibling into the kernel with it. Apple stated that its full mitigation, which disables hyperthreading, may reduce performance by up to 40 percent on multithreaded tasks.
> 5. Clearing also assumes the secret is in the buffers at the switch. CacheOut evicted the victim's modified line from L1 after the clear, so it passed through a fill buffer again, and reached 2.85 KiB/s against the 0.1 B/s residue ZombieLoad had measured with clearing on; that needed microcode that removes the eviction path ([CacheOut](/microarchitectural-data-sampling#cacheout)).

### Question 24. RIDL's filter {#ridl-filter}

A RIDL attacker has already recovered the two low bytes of an 8-byte value, so it knows that its low 16 bits are `0x4c45`, and wants the next byte. Inside the transient window it masks the sampled register to its low three bytes, subtracts `0x4c45` and rotates right by 16 bits, then uses the result as the probe index. Work it for a sample whose low three bytes are `0x2e4c45` and for one whose low three bytes are `0x614c46`. Why is this filter useful?

> [!SOLUTION] Show solution
>
> 1. **Matching sample.** After the mask the value is `0x2e4c45`. Subtracting `0x4c45` gives `0x2e0000`, and rotating right by 16 bits gives `0x2e`, a valid index into the 256-page probe array, so the byte `0x2e` leaks ([RIDL](/microarchitectural-data-sampling#ridl)).
> 2. **Other sample.** After the mask the value is `0x614c46`. Subtracting `0x4c45` gives `0x610001`. The rotation moves the low 16 bits, `0x0001`, to the top 16 bits of the 64-bit register, so the index is $2^{48}$ plus `0x61`, at least $2^{48}$, far outside the probe array, and no probe line is touched.
> 3. Any sample whose low two bytes differ from the known ones leaves nonzero bits that the rotation lifts to the top, so it is discarded inside the window. Only samples consistent with what the attacker already knows reach the cache, which removes the noise of the many unrelated lines passing through the fill buffer.
> 4. The filter is how RIDL targeted a specific secret in a firehose of unrelated data. Even so the rates were low: leaking a 4096-byte kernel page took about 712 seconds, $4096/712 \approx 5.8$ bytes per second.

### Question 25. LVI: Meltdown turned around {#lvi}

How does load value injection differ from Meltdown, why were SGX enclaves its main target, and why is its compiler mitigation so expensive?

> [!SOLUTION] Show solution
>
> 1. **Direction.** In Meltdown and data sampling the attacker's faulting load receives the victim's data. In load value injection (Van Bulck and colleagues, IEEE S&P 2020) the attacker plants a value in a buffer, and the **victim's** faulting or assisted load picks it up transiently, so the victim computes on attacker data for the length of the window ([load value injection](/load-value-injection)).
> 2. **Effect.** The injected value can be a pointer or a branch target, so the victim's own transient code dereferences or jumps where the attacker chose, and a gadget in the victim transmits the victim's secrets. It is a Spectre-like hijack driven by a Meltdown-type forwarding bug.
> 3. **Enclaves.** The attacker needs to make the victim's load fault or assist. Against an SGX enclave the attacker is the operating system: it controls the page tables, can clear present or accessed bits of enclave pages, and can interrupt the enclave at will. Ordinary processes rarely give an attacker that control over a victim's loads.
> 4. **The mitigation.** Almost any load in the enclave may be the one that receives an injected value, so compilers insert an `lfence` after potentially every load and replace returns, which load their target, with a pop, a fence and a jump. Every load then waits for retirement before its value is used. The authors report overheads of a factor of 2 to 19 for prototype implementations of the full mitigation.
> 5. Zeroing a faulting load's data does not suffice either, since zero can itself be an attacker's pointer; the robust hardware rule is that dependents of a faulting or assisted load wait. Processors that do not forward stale data to such loads are immune.

<Quiz id="q6" />

## Data-dependent optimisations and fuzzing open cores {#optimisations}

Three questions come from [data-dependent prefetchers and value prediction](/data-dependent-prefetchers-and-value-prediction) and [transient execution on RISC-V cores](/transient-execution-on-riscv-cores).

### Question 26. Why does a DMP break constant-time code? {#dmp}

Explain how a data memory-dependent prefetcher breaks the constant-time contract. Apple's M1 DMP treats a 64-bit word as a pointer only if bits 55 to 32 of the word equal those of the address where the word is stored. What is the chance that a uniformly random word passes, and how many false pointers does 1 MiB of random key material contain on average? What switches the DMP off?

> [!SOLUTION] Show solution
>
> 1. **The contract.** Constant-time code promises that no secret decides a branch, forms an address or feeds a variable-time instruction; a secret may be stored and loaded back. A DMP scans lines as they fill into L1 and prefetches whatever looks like a pointer, so a stored value that depends on a secret can become an address the hardware fetches, and the cache state depends on the secret ([why constant time is not enough](/data-dependent-prefetchers-and-value-prediction#ct-broken)).
> 2. **The chance.** 24 bits must match, so a random word passes with probability $2^{-24}$, about $5.96 \times 10^{-8}$. One MiB holds $2^{20}/8 = 2^{17} = 131072$ words, so the expected number of false pointers is
>
>    $$
>    \frac{2^{17}}{2^{24}} = 2^{-7} \approx 0.0078 .
>    $$
>
>    Key material almost never looks like a pointer by accident ([the activation test](/data-dependent-prefetchers-and-value-prediction#activation)).
> 3. **Why it is still exploitable.** The attacker chooses inputs so that a pointer-like value appears in memory only when a guess about the key is right. GoFetch did this for Go's RSA: whether a planted pointer survives the reduction $c \bmod p$ answers "is $c < p$?", and a series of such questions finds $p$ from the top. The attack took 49 minutes on average ([one bit into a key](/data-dependent-prefetchers-and-value-prediction#chosen-input)).
> 4. **The switch.** On the M3, setting Arm's [DIT bit](/crypto-instructions-and-accelerators#dit-doit), which any program can do, also disables the DMP while it is set; on the M1 and M2 it does not, and only a kernel-only register bit does. Running secret code on the efficiency cores, which lack the DMP on the M1, and blinding the values an attacker can steer are the other options ([defences](/data-dependent-prefetchers-and-value-prediction#defences)).

### Question 27. SLAP, FLOP and which switch covers which {#lap-lvp}

A toy load address predictor locks onto a constant stride per load instruction after a few reads (Apple's needs hundreds) and, like Apple's, only for strides of at most 255 bytes. A loop's load reads 12 times from address 2048 with a stride of 128. Which address does the predictor guess next, and why is that a problem? How do load address prediction (SLAP) and load value prediction (FLOP) differ from Spectre and from LVI, and does DIT stop them on the M3?

> [!SOLUTION] Show solution
>
> 1. The twelfth read is at $2048 + 11 \times 128 = 3456$, so the predictor guesses $3456 + 128 = 3584$, the first address after the loop's data. If the real address is late, the core loads from 3584 and forwards the value to dependent instructions, which can transmit it before the squash. Whatever lies there, such as another site's string in a shared browser heap, leaks as data at rest ([SLAP](/data-dependent-prefetchers-and-value-prediction#lap)).
> 2. **Spectre** mispredicts control flow; **SLAP** and **FLOP** mispredict a load's address or value while control flow stays correct. They would sit in the Spectre half of the tree as two more predictors. **LVI** also feeds a wrong value to a transient load, but from a buffer the attacker filled, while FLOP's value predictor replays a value from the load's own history ([data speculation next to Spectre and LVI](/data-dependent-prefetchers-and-value-prediction#compare)).
> 3. **FLOP** used type checks in JavaScript: the predictor learned "string" and the engine ran the string path on an array, treating an attacker-written slot as a data pointer ([FLOP](/data-dependent-prefetchers-and-value-prediction#lvp)).
> 4. **DIT on the M3** turns off the load value predictor, at 4.5% on the Speedometer 3.0 benchmark in a patched Safari, and does not turn off the load address predictor. Clearing the speculative-store-bypass-safe bit stops the address predictor, and site isolation keeps other sites' data out of reach.

### Question 28. What does a transient fuzzer compare? {#fuzzing}

Name the three oracles a processor fuzzer can use and say which of them can see a transient leak. IntroSpectre reported an average of 241.81 seconds per fuzzing round on BOOM in Verilator, of which RTL simulation took 206.53 seconds. What share is simulation, and how many rounds fit in a day? Why does access to the RTL matter?

> [!SOLUTION] Show solution
>
> 1. **Value search** plants recognisable secrets, logs every structure in one run and searches the log for secrets where they should not be; it sees secrets that reach a structure but over-reports, because presence is not transmission. **Two runs with two secrets** compare the final microarchitectural state or timing; any difference means the secret influenced surviving state. **Two implementations** compare architectural results across processors and cannot see transient leaks at all, since transient work never changes architectural state ([three oracles](/transient-execution-on-riscv-cores#oracles)).
> 2. **The numbers.** Simulation takes $206.53 / 241.81 = 85.4\%$ of each round, and a day of $86400$ seconds holds $86400 / 241.81 = 357$ rounds. The budget is why fuzzers solve the attack's conditions in phases instead of hoping a random program contains all five steps ([why RTL access changes the search](/transient-execution-on-riscv-cores#why-rtl)).
> 3. **Why RTL.** On silicon a researcher sees only timing, so a leak into a structure no known channel reads stays invisible. In RTL simulation every flip-flop is visible and every test repeats exactly, and a leak found before tape-out is fixed by editing the design. SpecDoctor found Boombard this way, a race in which a squashed branch trained BOOM's predictor, and DejaVuzz found five new transient bugs on BOOM and XiangShan ([what the fuzzers found](/transient-execution-on-riscv-cores#findings)).
> 4. A clean campaign is evidence that falls short of a proof, because a fuzzer sees only the state it compares and the conditions its generator reaches. Proofs need a formal property over the whole design or a contract the hardware is verified against.

<Quiz id="q7" />

## Hardware defences {#hardware}

The last two questions come from [hardware defences against speculation](/hardware-defences-against-speculation) and draw on the whole part.

### Question 29. Hide, delay or undo {#classes}

Name the three classes of hardware defence with one design each, say which channels each covers, and explain why hardware defences are preferable to fences. An undo-based design removes each line a squashed load installed and takes 20 cycles per line. How does an attacker learn the secret byte from the rollback time, how many timed calls does a binary search over 256 values need, and what does a constant-time cleanup cost on every squash if at most two lines can be removed?

> [!SOLUTION] Show solution
>
> 1. **Hide** (InvisiSpec): unsafe loads bring data to the core without changing the cache until they are safe, and a squash drops the buffered line. **Delay** (STT, NDA): STT taints values read by unsafe loads and holds back only the transmitters that would use them; NDA holds back the result itself. **Undo** (CleanupSpec): speculative loads change the cache, and a squash removes what they installed ([three ways to break the chain](/hardware-defences-against-speculation#classes)).
> 2. **Coverage.** Hide and undo protect only the state they hide or roll back, in practice the data caches, so port contention and speculative interference remain. Delay covers every channel at once, because the transmitter never runs with the secret.
> 3. **Versus fences.** A fence holds back all younger work and must be placed at every gadget; hardware defences act on all code, old binaries included, and restrict only what can leak. In the InvisiSpec paper's simulations of SPEC CPU2006, a fence after every branch cost 88% and InvisiSpec 7.6% (18.2% in the Futuristic configuration, against 246% for fences); STT's published cost is 8.5% in the Spectre threat model.
> 4. **The rollback channel.** The attacker caches some slots of the probe array and lets the victim make one mispredicted call. If the secret's slot was already cached, the transmit installs nothing and the cleanup is fast; if not, the cleanup removes a line and takes 20 cycles longer. That answers "is the secret in this set of slots?", so a binary search over 256 values needs $\log_2 256 = 8$ timed calls ([CleanupSpec and unXpec](/hardware-defences-against-speculation#cleanupspec)).
> 5. **Constant-time cleanup** stalls every squash for the worst case, $2 \times 20 = 40$ cycles, whether or not anything was installed. The channel closes and every misprediction pays the worst case.

### Question 30. Whiteboard: speculation rules for a new RISC-V core {#design}

A final design question. Your team is building an out-of-order RISC-V core for multi-tenant servers, with SMT and a return-address stack. Write down the speculation rules you would put in its specification, the attacks each rule answers, and how you would test the design before tape-out.

> [!SOLUTION] Show solution
>
> 1. **Faulting and assisted loads return nothing.** A load that fails a permission check (the U bit, PMP, a not-present entry) or needs a slow path returns zero, and its dependents wait until it is resolved. That answers Meltdown-US, L1TF and the other Meltdown variants, and with the waiting rule also LVI ([why only some cores](/meltdown-and-fault-based-transients#which-cores)).
> 2. **Buffers match on full physical addresses.** Fill-buffer and store-buffer entries forward data only after a full address match, and are cleared on a privilege change. That answers the data-sampling family ([MDS on RISC-V](/microarchitectural-data-sampling#cacheout)).
> 3. **Predictors are separated and trained only by committed work.** Tag branch-target and history entries with privilege level, address-space identifier and hart, provide a documented way to flush them, and never let a squashed branch update a predictor. That answers branch target injection, history injection and the Boombard class ([open RISC-V findings](/transient-execution-on-riscv-cores#fixes)).
> 4. **The whole return stack is restored after a misprediction**, including the entries below the top, and software can refill it; returns never fall back to the target buffer. That answers [Phantom-RSB](/transient-execution-on-riscv-cores#teesec-dejavuzz) and the Retbleed and Inception patterns.
> 5. **A speculation rule for data.** Implement a delay-class rule such as STT for loads after unresolved branches and for loads that bypass unknown store addresses, giving ARCH-SEQ under the hardware-software contracts. It covers Spectre-PHT and Spectre-STL over every channel, at a cost the STT paper puts near 8.5%; constant-time code still needs care for secrets loaded on the correct path ([contracts](/hardware-defences-against-speculation#contracts)).
> 6. **Software interface.** Document a speculation barrier and the data-independent latency of the instructions that [Zkt lists](/crypto-instructions-and-accelerators#dit-doit), so compilers have something to target.
> 7. **Testing.** Run a two-run differential fuzzer on the RTL that compares caches, predictors and buffers, with a phased generator; add value-search runs for buffers; check each rule against a contract with relational testing; and re-run the campaign after every fix. Report overhead on standard benchmarks with the rules on and off.

<Quiz id="q8" />

## From transient windows to interrupts {#next}

These thirty questions cover leaks from work the processor discards. Part XI turns to a different source: the moment at which a processor takes an interrupt depends on the instruction it is executing, and that alone can leak secrets from enclaves and microcontrollers. It begins with [interrupt latency as a side channel](/interrupt-latency-side-channels).
