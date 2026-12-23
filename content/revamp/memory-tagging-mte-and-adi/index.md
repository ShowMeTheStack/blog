---
title: "Memory Tagging: Arm MTE, SPARC ADI and Probabilistic Memory Safety"
slug: "memory-tagging-mte-and-adi"
date: "2026-12-23"
updated: "2026-12-23"
description: "Memory tagging gives every 16 bytes of memory a small colour and every pointer a copy of it, and the hardware compares the two on each access. This chapter works through Arm MTE and SPARC ADI, the probability that a bad access is caught, the three check modes and their measured cost, speculative tag leaks, and how tagging compares with CHERI."
tags: [hardware-security, memory-safety, memory-tagging, mte, sparc-adi, use-after-free, buffer-overflow, tiktag]
series: "Hardware Security"
series_order: 65
teaches: [hws-memory-tagging-model, hws-mte-granules-and-tags, hws-tag-check-modes, hws-tagging-detection-probability]
mentions: [hws-pointer-masking, use-after-free, hws-cheri-temporal-safety]
prerequisites: [cet-bti-and-pointer-authentication]
merged_from: []
---

Landing pads, shadow stacks and pointer authentication protect control flow. They act after memory has already been corrupted, by refusing to let the corrupted program jump where the attacker wants. Memory tagging goes after the corruption itself. Every small block of memory gets a colour, every pointer carries the colour of the block it was made for, and the hardware compares the two on each load and store. An overflow that runs into the next object, or a dangling pointer that reaches memory now owned by another object, usually meets the wrong colour and faults.

The word "usually" matters. Arm's Memory Tagging Extension (MTE) and Oracle's SPARC Application Data Integrity (ADI) both use 4-bit tags, so there are only 16 colours, and a bad access is caught with a probability that depends on how the allocator picks them. The sections below build the model, then go through MTE's instructions and storage, the detection probabilities, the three check modes and what they cost, ADI, the ways tagging fails, and a comparison with CHERI.

**Prerequisites:** [use after free](/memory-leaks-can-leave-you-broke#use-after-free) as a bug class, [pointer authentication](/cet-bti-and-pointer-authentication#pac-bits) for the unused upper bits of an Arm pointer, and [CHERI revocation](/cheri-sealing-and-temporal-safety#revocation) for the comparison at the end.

## Locks and keys {#lock-and-key}

Software tools already find these bugs. AddressSanitizer surrounds every object with poisoned bytes and checks a shadow map before each access, and Serebryany and colleagues at Google put its usual cost at 1.5 to 3 times the run time. That is fine for testing and far too slow for a phone in someone's pocket. Memory tagging moves the check into the load and store path of the processor, so the program pays for setting tags when it allocates and almost nothing per access.

> [!DEFINITION] The memory tagging model
>
> Memory is divided into **granules** of TG bytes, aligned to TG. Each granule has an **allocation tag** of TS bits, kept by the hardware beside the data. Each pointer carries an **address tag** of TS bits in upper bits that are not used for addressing. On every load and store the hardware compares the address tag of the pointer with the allocation tag of the granule it reaches; if they differ, the access raises a **tag check fault**.

The tag in memory is the lock and the tag in the pointer is the key. The allocator does the locking. Serebryany and colleagues spelled out its duties in a 2018 paper that argued for hardware tagging: `malloc` aligns every chunk to TG, picks a tag, sets that tag on every granule of the chunk and returns a pointer carrying the same tag; `free` optionally retags the chunk with a different tag, so pointers that survive the free stop matching.

![A 64-bit pointer drawn as three fields: bits 63 to 60 unused, bits 59 to 56 holding tag 3, and bits 55 to 0 holding the address 0x1000; an arrow goes from the tag field to a comparator marked with an equals sign. Below, four 16-byte granules of memory at 0x1000, 0x1010, 0x1020 and 0x1030 with tags 3, 3, 9 and 0. The first two form chunk p, the third chunk q, and the fourth is free. An arrow from the granule the access reaches goes to the same comparator; equal tags let the access proceed and different tags raise a tag check fault.](figures/lock-and-key.svg)

*Figure 1. The key in the pointer and the lock on each granule. The comparison happens on every load and store.*

The first program models this with MTE's numbers: TG is 16 bytes, TS is 4 bits, and the tag sits in bits 59 to 56 of the pointer. A 24-byte object at address `0x1000` is rounded up to two granules and gets tag 3; the next chunk, at `0x1020`, gets tag 9. The program then makes four accesses through the pointer `p`.

```python title="tagptr.py"
GRANULE, SHIFT = 16, 56                # tag in pointer bits 59:56, one tag per 16-byte granule
mem_tags = {}                          # granule address -> 4-bit allocation tag


def tagged(addr, tag):                 # put a 4-bit tag into the pointer's top byte
    return (tag << SHIFT) | addr


def split(ptr):                        # (pointer tag, address); the top byte is not part of the address
    return (ptr >> SHIFT) & 0xF, ptr & ((1 << SHIFT) - 1)


def set_tags(ptr, size):               # what malloc and free do: tag every granule of the chunk
    tag, addr = split(ptr)
    for g in range(addr, addr + size, GRANULE):
        mem_tags[g] = tag


def access(ptr, offset):               # what the hardware does on every load and store
    tag, addr = split(ptr)
    g = (addr + offset) // GRANULE * GRANULE
    verdict = "ok" if mem_tags[g] == tag else "tag check fault"
    print(f"p[{offset}]: granule {g:#x} has tag {mem_tags[g]}, pointer tag {tag} -> {verdict}")


p = tagged(0x1000, 3); set_tags(p, 32)   # malloc(24), rounded up to two granules, tag 3
q = tagged(0x1020, 9); set_tags(q, 16)   # the next chunk, tag 9
print(f"p: top byte {p >> SHIFT:#04x}, address {split(p)[1]:#x}")
for off in (0, 28, 32):
    access(p, off)
set_tags(tagged(0x1000, 5), 32)          # free(p) retags the chunk with tag 5
access(p, 0)
```

```text output-of="tagptr"
p: top byte 0x03, address 0x1000
p[0]: granule 0x1000 has tag 3, pointer tag 3 -> ok
p[28]: granule 0x1010 has tag 3, pointer tag 3 -> ok
p[32]: granule 0x1020 has tag 9, pointer tag 3 -> tag check fault
p[0]: granule 0x1000 has tag 5, pointer tag 3 -> tag check fault
```

Each line teaches one property of the scheme.

- `p[0]` is a correct access, and the tags match.
- `p[28]` is a bug: the program asked for 24 bytes. The byte lies in the second granule of the chunk, which carries the chunk's tag, so nothing is detected. Overflows into the slack at the end of the last granule are invisible to tagging.
- `p[32]` crosses into the next chunk, whose tag is 9. The overflow is caught at its first byte.
- After `free` retags the chunk with tag 5, the stale pointer still carries tag 3, so the use after free is caught.

Two more limits follow from the model. An overflow from one field of a structure into the next stays inside one allocation, which has one tag, so it is never caught. And a pointer whose tag happens to equal the tag of the memory it reaches passes the check, which is where probability comes in.

<Quiz id="q1" />

## Arm MTE: tags in the top byte and beside memory {#mte}

Arm added MTE in the Armv8.5-A version of its 64-bit architecture and described it in a 2019 white paper. It fixes the parameters of the model at TG = 16 bytes and TS = 4 bits. The pointer's tag, which Arm calls the logical tag, lives in bits 59 to 56 of the virtual address. This works because of [**Top Byte Ignore**](/cet-bti-and-pointer-authentication#pac-bits) (TBI): when TBI is on, address translation for data accesses ignores bits 63 to 56, so software can keep metadata there. MTE takes 4 of those 8 bits and leaves bits 63 to 60 free.

The allocation tags are not ordinary memory. Software cannot reach them with normal loads and stores; it uses dedicated instructions, and the hardware keeps them in storage that the architecture leaves to the implementation. Arm's reference design reserves a slice of physical DRAM for them. AmpereOne, a server processor, keeps them instead in bits that would otherwise hold error-correcting codes.

The instructions an allocator uses:

| Instruction | What it does |
|---|---|
| `IRG` | copy a pointer and insert a random tag, skipping tags that an exclude mask rules out |
| `GMI` | add a pointer's tag to an exclude mask held in an ordinary register, which `IRG` can take as an operand |
| `ADDG`, `SUBG` | move a pointer by a multiple of 16 bytes and add a small constant to its tag |
| `STG`, `ST2G` | set the allocation tag of one or two granules to the pointer's tag |
| `STZG`, `STZ2G` | the same, and zero the data of the granules |
| `STGP` | store two registers of data and set the granule's tag in one instruction |
| `LDG` | read the allocation tag of a granule into a pointer's tag bits |

A tagging `malloc` therefore runs `IRG` to pick a tag, then `STG` or `STZG` over each granule of the chunk, and returns the tagged pointer. A tagging `free` uses `GMI` to exclude the old tag, `IRG` to pick a new one and `STG` again. `IRG` skips every tag set in that register mask and every tag set in a second 16-bit mask, the Exclude field of the system register `GCR_EL1`, one bit per tag value. User code cannot write `GCR_EL1`; the kernel sets it for the process, as the paragraph on Linux below describes.

The architecture comes in levels. FEAT_MTE gives only the instructions, with no tag storage and no checks. FEAT_MTE2 adds the storage and the checks, which is what people mean by MTE. FEAT_MTE3 adds the asymmetric check mode described [below](#check-modes). Arm's user guide for Android names the Google Pixel 8 as the first device released with MTE enabled.

**Using it on Linux.** A process asks for tagged memory by mapping it with the `PROT_MTE` protection flag, and picks a check mode and the set of tags `IRG` may produce with the `prctl` call `PR_SET_TAGGED_ADDR_CTRL`. The defaults are chosen so that nothing breaks: freshly mapped tagged pages carry allocation tag 0, and until the process says otherwise every tag except 0 is excluded, so `IRG` returns tag 0. Untagged pointers, which have 0 in bits 59 to 56, then match untagged memory.

**What the tags cost in memory.** Every 16 bytes of data need 4 more bits:

$$
\frac{4 \text{ bits}}{16 \times 8 \text{ bits}} = \frac{4}{128} = \frac{1}{32} = 3.125\%.
$$

A phone with 8 GiB of memory sets aside $8192 / 32 = 256$ MiB for tags, whether or not the software uses them.

<Quiz id="q2" />

> [!DEEPER] Going deeper: pointer authentication shares the top byte
>
> Pointer authentication stores its code in the unused upper bits of a pointer, and with TBI on it must leave the top byte alone. MTE needs TBI, so a program that uses both keeps its authentication code below bit 56, which leaves fewer bits for the code and makes a guessed code more likely to pass. The [pointer authentication chapter](/cet-bti-and-pointer-authentication#pac-bits) counts those bits for each configuration.

## How likely is a bug to be caught? {#probability}

Suppose the allocator draws every tag uniformly from all 16 values. A bad access reaches some granule of another object, whose tag was drawn independently of the pointer's, so it matches with probability $1/16$. The access is caught with probability

$$
1 - \frac{1}{2^{\text{TS}}} = 1 - \frac{1}{16} = \frac{15}{16} = 93.75\%.
$$

Serebryany and colleagues give the same formula and round it to about 94 percent. If the allocator never uses tag 0, keeping it for untagged memory, both tags are drawn from 15 values and the probability becomes $14/15$, about 93.3 percent.

Two cheap rules in the allocator make some of these cases certain. The 2018 paper suggests making sure that no two adjacent chunks share a tag, which catches every linear overflow into a neighbour. One way to do that is an **odd-even** policy: chunks at even positions get even tags and chunks at odd positions get odd tags. A neighbour then always has a different tag. The price is that a chunk two positions away has the same parity, so its tag is drawn from only 8 values and matches with probability $1/8$. A second rule handles reuse: when a chunk is freed and its memory is handed out again, the allocator excludes the old tag, which `GMI` makes cheap. A stale pointer then always mismatches the first reuse.

![Two rows of six chunks with their tags. Top row, random tags 5, 11, 2, 11, 6 and 14: a pointer into the chunk with tag 2 overflows into its neighbour and into the chunk two away, and each is caught with probability 15/16. Bottom row, odd-even tags 4, 9, 12, 3, 6 and 13, with even tags on even positions and odd tags on odd positions: the overflow into the neighbour is always caught, and the overflow into the chunk two away, which has the same parity, is caught with probability 7/8.](figures/tag-policies.svg)

*Figure 2. A deterministic rule for neighbours costs some protection two chunks away.*

The second program measures all of this. It places three one-granule chunks side by side, takes a pointer to the first, and makes three bad accesses through it: an overflow into the neighbour, an overflow into the chunk two away, and a use after the first chunk has been freed and reused. The policy decides each tag:

```python id="detect-core"
def pick(policy, slot, old, rng):
    """The tag a policy gives the chunk in `slot`; `old` is the tag the granule had before, if any."""
    if policy == "random":
        choices = list(range(TAGS))
    else:                                       # odd-even: tag parity = slot parity
        choices = list(range(slot % 2, TAGS, 2))
    if policy == "odd-even, new on reuse" and old is not None:
        choices.remove(old)                     # never hand the old tag back
    return rng.choice(choices)


def trial(policy, rng):
    tags = [pick(policy, slot, None, rng) for slot in range(3)]
    ptr_tag = tags[0]                           # the pointer to chunk 0
    tags[0] = pick(policy, 0, ptr_tag, rng)     # chunk 0 freed and its granule reused
    return tags[1] != ptr_tag, tags[2] != ptr_tag, tags[0] != ptr_tag
```

With a fixed seed and 100,000 trials per policy it prints the fraction of bad accesses caught:

```text output-of="detect"
seed 2026, 100000 trials per policy, fraction of bad accesses caught
policy                   neighbour  two away  reused
random                      0.9384    0.9374  0.9374
odd-even                    1.0000    0.8740  0.8758
odd-even, new on reuse      1.0000    0.8735  1.0000
```

<details><summary>Full program</summary>

```python title="detect.py"
"""How often does a tag check catch a bad access? A toy model of three tag-choosing policies.

Three one-granule chunks sit side by side in slots 0, 1 and 2, each with a 4-bit allocation tag. A pointer to
chunk 0 carries chunk 0's tag. Three bad accesses use that pointer: an overflow into the neighbour (slot 1), an
overflow that skips one chunk (slot 2), and a use after free, after chunk 0 has been freed and its granule handed
to a new object (slot 0 retagged). The access is caught when the tag it meets differs from the pointer's tag.
Each policy runs the same number of independent trials from one seeded generator, so every run prints the same.
"""
import random

TAGS = 16                  # 4-bit tags
TRIALS = 100_000
SEED = 2026
POLICIES = ("random", "odd-even", "odd-even, new on reuse")


def pick(policy, slot, old, rng):
    """The tag a policy gives the chunk in `slot`; `old` is the tag the granule had before, if any."""
    if policy == "random":
        choices = list(range(TAGS))
    else:                                       # odd-even: tag parity = slot parity
        choices = list(range(slot % 2, TAGS, 2))
    if policy == "odd-even, new on reuse" and old is not None:
        choices.remove(old)                     # never hand the old tag back
    return rng.choice(choices)


def trial(policy, rng):
    tags = [pick(policy, slot, None, rng) for slot in range(3)]
    ptr_tag = tags[0]                           # the pointer to chunk 0
    tags[0] = pick(policy, 0, ptr_tag, rng)     # chunk 0 freed and its granule reused
    return tags[1] != ptr_tag, tags[2] != ptr_tag, tags[0] != ptr_tag


if __name__ == "__main__":
    rng = random.Random(SEED)
    print(f"seed {SEED}, {TRIALS} trials per policy, fraction of bad accesses caught")
    print(f"{'policy':<24}{'neighbour':>10}{'two away':>10}{'reused':>8}")
    for policy in POLICIES:
        caught = [0, 0, 0]
        for _ in range(TRIALS):
            for i, hit in enumerate(trial(policy, rng)):
                caught[i] += hit
        print(f"{policy:<24}" + "".join(f"{c / TRIALS:>{w}.4f}" for c, w in zip(caught, (10, 10, 8))))
```

</details>

The measured rates sit next to the formulas: $15/16 = 0.9375$ in every column of the random policy, a certain catch for the odd-even neighbour, $7/8 = 0.875$ two away and on plain reuse, and a certain catch on reuse once the old tag is excluded. With 100,000 trials the standard error of a rate near 0.9375 is $\sqrt{0.9375 \times 0.0625 / 100000} \approx 0.0008$, and every measured value lies within 0.002 of its formula.

**The attacker's view.** A detection probability is a statement about one attempt. If a failed attempt merely crashes a process that is restarted with fresh tags, as a browser's renderer is, an attacker who needs one matching tag succeeds within $n$ attempts with probability $1 - (15/16)^n$, the same reasoning as for [guessing a PAC](/cet-bti-and-pointer-authentication#guessing). That passes one half at $n = 11$, where it is about 50.8 percent. An exploit that needs two independent matches succeeds only with probability $1/256$ per attempt, and the 2018 paper makes this point: across a chain of bugs, the probabilities multiply. A deterministic rule removes the guess entirely for the case it covers, so an attacker facing odd-even tags uses an overflow that skips a chunk.

<Quiz id="q3" />

<Quiz id="q4" />

## Check modes: sync, async and asymmetric {#check-modes}

What happens at a mismatch is a choice, made per exception level by a tag check fault field in the system control register (`TCF0` for user code, `TCF` for the kernel). There are four settings: no checks, and three ways of reporting.

- **Synchronous (sync).** The faulting load or store raises an exception at once and is not performed. Linux delivers `SIGSEGV` with the code `SEGV_MTESERR` and the faulting address. The report is exact and the corrupting store never lands.
- **Asynchronous (async).** The access is performed. The hardware only sets a sticky bit in a fault status register, and the kernel looks at that bit on its next entry, at a system call or an interrupt, and then delivers `SIGSEGV` with the code `SEGV_MTEAERR` and no address, because none was recorded.
- **Asymmetric (asymm).** Loads are checked as in sync mode and stores as in async mode. This mode needs FEAT_MTE3. Android has no separate setting for it: on devices that support it, the async setting becomes asymm.

![Three timelines of the same five instructions, a load, a bad store, an add, a load and a system call. Sync: the bad store raises a fault at once and is not performed. Async: the bad store is performed, a sticky bit is set, the next two instructions run, and the signal arrives at the system call. Asymm: a bad load would fault at once as in sync mode, while the bad store behaves as in async mode and is reported at the system call.](figures/check-modes.svg)

*Figure 3. The three ways of reporting a mismatch. In async mode the corrupting store has already happened when the signal arrives.*

**What each mode guarantees.** Only sync mode prevents the corrupting write. In async mode, the store that an exploit depends on completes, and the program keeps running until it enters the kernel. Whatever the attacker can do in that window, such as overwriting a function pointer and calling it, happens before the report. Asymm mode closes the window for reads, which stops tag-mismatched information leaks immediately, but leaves it open for writes. Async mode still has real value: an exploit that has to survive many accesses will almost certainly be reported, and the report reaches the vendor with a crash.

**What each mode costs.** Arm's guide for Android advises sync mode for development and continuous testing, where precise reports matter more than speed, and async mode for production, whose overhead across the workloads Arm tested is in the region of 1 to 2 percent. Noh and colleagues (USENIX Security 2026) measured the modes on each of the three kinds of core in a Pixel 8, running SPEC CPU2006. The table gives the geometric-mean run time as a multiple of the run time without tag checks.

| Pixel 8 core | async | asymm | sync |
|---|---|---|---|
| performance | 1.08 | 1.10 | 1.56 |
| big | 1.18 | 1.17 | 1.23 |
| little, in-order | 1.08 | 1.08 | 1.14 |

The worst case was the `hmmer` benchmark in sync mode on the performance core, 6.64 times slower, which they traced to that core refusing to execute stores speculatively in sync mode, so that every store behaves like a memory barrier. On an AmpereOne core sync mode cost a factor of 1.10. The same architectural mode can therefore be cheap on one core and expensive on another, depending on how the core handles stores.

Apple drew a different conclusion. Its Memory Integrity Enforcement, announced in September 2025 for the iPhone 17 and its A19 chips, runs an enhanced MTE in sync mode, always on, because in async mode memory corruption "doesn't immediately raise an exception, leaving a race window open for attackers".

<Quiz id="q5" />

## SPARC ADI, the first shipped design {#adi}

Memory tagging shipped first on Oracle's SPARC M7 processor, under the name Application Data Integrity, and continued in the M8. ADI calls the tag a version. Its parameters, as the Linux documentation gives them:

- The version lives in bits 63 to 60 of the virtual address, 4 bits as in MTE.
- One version covers an **ADI block** of 64 bytes, the size of a cache line, so TG = 64.
- Versions 0 and 15 are reserved: they match any tag and never raise a mismatch. Serebryany and colleagues report that the M7 reserves three values and the M8 two, so fewer than 16 colours are usable.
- A mismatch on a load always traps precisely. A mismatch on a store is by default a disrupting trap, reported later like MTE's async mode, and becomes precise when the precise-exception setting is on. ADI's default is thus the same split as MTE's asymm mode.

A process maps tagged memory with `PROT_ADI`, and Linux reports mismatches with the signal codes `SEGV_ADIPERR` (precise) and `SEGV_ADIDERR` (disrupting).

**Measured cost.** The 2018 paper measured ADI on a SPARC S7-2 server, with SPECint 2006 linked against a small ADI-enabled `malloc` that tags only the heap. Of the SPECint programs, only the `gcc` benchmark, which makes many large allocations, slowed noticeably. The authors also timed the clang compiler running on tagged memory: it slowed by about 4 percent in the default imprecise mode and by 26 percent with precise store traps. Zeroing memory while tagging it cost nothing extra, which means an allocator that tags can also clear every new object and remove reads of uninitialised heap memory for free.

**Why Arm chose 16 bytes.** A 64-byte granule needs only $4 / 512 \approx 0.78$ percent of memory for tags, a quarter of MTE's. But every object must then be aligned to 64 bytes, and small objects waste most of their granule. The same paper measured how much the heap grows when allocations are aligned to larger boundaries: for Chrome on Linux, nothing at 16 bytes, 7 percent at 32 and 28 percent at 64; for a Google server application, 2, 5.5 and 17 percent. The authors concluded that 16 is the best granule, and MTE uses it.

![A bar chart with three groups, for granules of 16, 32 and 64 bytes. In each group one bar shows tag storage with 4-bit tags, 3.1, 1.6 and 0.8 percent of memory, and a second bar shows how much the Chrome heap grows from the alignment, 0, 7 and 28 percent. The total is smallest at 16 bytes.](figures/granule-tradeoff.svg)

*Figure 4. Tag storage falls as the granule grows, but alignment waste grows much faster.*

The software ancestor of MTE is HWASan, a compiler tool for 64-bit Arm from the same Google group. It uses TG = 16 and TS = 8, keeping a full byte of tag in the pointer's top byte through TBI and the allocation tags in a shadow region of one byte per 16 bytes, which is $1/16 = 6.25$ percent of memory. Because the compiler inserts the check before every load and store, its run time is roughly doubled, which is why hardware checking matters.

<Quiz id="q6" />

> [!DEEPER] Going deeper: tagging the stack
>
> Heap tagging needs only a new allocator, so existing binaries benefit. Stack objects need the compiler: the function prologue aligns each address-taken local variable to the granule, gives it a random tag, keeps the tagged pointer in a register and tags the variable's memory; the epilogue retags it before return, which catches a use after return. HWASan's first stack instrumentation grew code by 40 to 50 percent, because each variable needed five instructions; the 2018 paper expected a hardware design to need two or three, which is the role of MTE's `IRG`, `ADDG` and `STG`. A compiler can skip any variable it proves is never used out of bounds or out of scope.

## Where tagging fails {#limits}

Memory tagging is a strong mitigation, and it is not memory safety in the full sense. The gaps are worth listing precisely, because an interviewer will ask for them.

- **It is probabilistic.** A random tag match lets one bad access in sixteen through, and an attacker who can retry or who can read tagged pointers can search for a match.
- **It is coarse.** Overflows inside the last granule of a chunk and overflows between fields of one object are invisible.
- **The key is ordinary bits.** Anyone who can write a pointer can write its tag. An attacker with a primitive that writes a pointer to a chosen object only has to know that object's tag.
- **Tag and data are not updated together.** A use after free that races with the free and retag may slip through.
- **Untagged memory.** Memory mapped without tagging is not checked at all, so a tagged pointer that is moved there meets no lock. Apple's enhanced MTE changes this: an access to untagged memory through a pointer derived from a tagged region requires knowing that region's tag.
- **The tags can leak.** The rest of this section is about that.

**TikTag.** In 2024 Juhee Kim, Jinbum Park, Sihyeon Roh, Jaeyoung Chung, Youngjoo Lee, Taesoo Kim and Byoungyoung Lee showed that the result of a tag check can be observed through speculative execution on real cores. The threat model is an attacker who already has a memory-corruption bug in a process protected by MTE, the Chrome renderer or the Linux kernel, and who could exploit it if only the corrupting access carried the right tag. Guessing blindly would crash the process at the first wrong guess, which tells the defender. TikTag lets the attacker test guesses without any crash.

The mechanism follows the pattern of [Spectre's bounds-check bypass](/spectre-bounds-check-bypass#mistraining), taught later in this series, and of the [PACMAN oracle](/cet-bti-and-pointer-authentication#pacman) against pointer authentication. The attacker trains a branch so that the processor speculatively runs code it will later discard. In that speculative window the code loads through a pointer carrying the guessed tag, and the hardware performs the tag check. On the cores studied, the outcome of the check changes what the processor does next. In the first variant, a mismatch makes the core cut speculation short, through the behaviour of its branch predictor and data prefetchers, so a later load from a probe address never issues. In the second, the core forwards a store's data to a following load only when the tags match, so a load that depends on the forwarded value reaches the probe address only after a correct guess. When the branch resolves, all of this is squashed and no fault is ever raised, but the probe line stays cached or uncached. Timing one access to the probe line tells the attacker whether the guess was right. Trying the 16 values in order takes 8.5 guesses on average for a uniformly random tag.

![A flow from top to bottom. The attacker builds a pointer with a guessed tag. A mispredicted branch lets the core load through it speculatively, and the tag check runs. On a match, the dependent probe load issues and the probe line is cached. On a mismatch, speculation is cut short or store forwarding is refused, and the probe line stays uncached. The branch then resolves, the speculative work is discarded and no fault is raised. Finally the attacker times one access to the probe line: fast means the guess was right.](figures/tiktag.svg)

*Figure 5. A tag check inside a speculative window leaks its result through the cache without ever faulting.*

The authors report a success rate above 95 percent in under 4 seconds for leaking a tag on a Pixel 8, the first variant on its Cortex-X3 core and the second on its Cortex-A715 cores. Arm acknowledged and disclosed the issue in December 2023. Google's Android team treated it as a hardware flaw of the Pixel 8 and planned a fix in Android's MTE-based defences, while the Chrome team declined to change Chrome, since V8's in-process isolation layer never promised to keep tags confidential.

The defences come in two kinds. In software, a speculation barrier after the branch that guards a sensitive access stops the speculative tag check from running at all; reordering or padding instructions prevents the gadget's shape; and an isolation layer that also confines speculative accesses keeps attacker-controlled code from reaching the tags it wants to test. In hardware, the fix is to make speculation independent of the check result, for example by allowing or refusing store forwarding regardless of the tags. Apple says it designed its chips so that tag values cannot influence speculative execution. The general lesson, which Serebryany and colleagues anticipated in 2018, is that the security of a probabilistic scheme rests on the tags staying secret, and a side channel that reveals them lets the attacker choose a matching tag every time, so the 15/16 detection rate no longer holds.

<Quiz id="q7" />

## Memory tagging beside CHERI, and on RISC-V {#vs-cheri}

"How does MTE compare with CHERI?" is the standard interview follow-up, and the two answer it in different ways. The [CHERI temporal-safety chapter](/cheri-sealing-and-temporal-safety#vs-mte) began this comparison from the CHERI side. [CHERI](/cheri-capabilities) replaces the pointer with a 128-bit capability that carries exact bounds and permissions and a hidden validity tag that software cannot forge; its [revocation sweep](/cheri-sealing-and-temporal-safety#revocation) removes every capability to freed memory before reuse.

| Property | Arm MTE | CHERI |
|---|---|---|
| Pointer | 64 bits, 4-bit tag in the top byte | 128-bit capability with bounds, permissions and a hidden tag |
| Overflow into another object | caught with probability 15/16, or always for neighbours with odd-even tags | always caught |
| Overflow within the last granule or within an object | missed | caught to the byte where bounds are exact; sub-object bounds need compiler support |
| Use after free | caught with probability 15/16 per reuse, or always on the first reuse if the old tag is excluded | always caught after the revocation sweep |
| Forging a key | possible: the tag is ordinary pointer bits | impossible: capabilities come only from other capabilities |
| Software changes | a new allocator for the heap; the compiler for the stack | recompile everything for pure-capability code |
| Extra memory | 4 bits per 16 bytes, 3.125% | 1 tag bit per 16 bytes, about 0.78%, plus pointers twice as large |

The short answer for an interview: MTE is a cheap probabilistic detector that runs existing binaries with a new allocator and ships in phones; CHERI is a deterministic enforcement mechanism that needs recompilation and new hardware, and closes the gaps that probability leaves open.

<Quiz id="q8" />

**RISC-V.** No RISC-V extension checks memory tags yet; a memory tagging task group was still preparing its specification at the end of 2025. What RISC-V has ratified is the hook. [Pointer masking](/riscv-security-extensions-map#pointer-masking) makes the hardware ignore the upper PMLEN bits of every data address, with PMLEN = 7 or 16 on RV64, in the way TBI ignores Arm's top byte. With it, a software tool in the style of HWASan can keep its tags in pointers without stripping them before each access, and a future tag-checking extension can place its key in the same bits.

**Problem.** An allocator draws tags uniformly from all 16 values. An exploit needs two tag-dependent steps, a use after free and an overflow into another chunk, and each failed attempt crashes the process, which restarts with fresh tags. What is the probability that the exploit works within 100 attempts? How does the answer change if the allocator uses the odd-even policy and the overflow is into the neighbour?

> [!SOLUTION] Show solution
>
> 1. Each step passes only if a stale or overflowing pointer meets a granule with its own tag, probability $1/16$, and the two steps are independent, so one attempt succeeds with probability
>
>    $$
>    \frac{1}{16} \times \frac{1}{16} = \frac{1}{256}.
>    $$
>
> 2. The attempts are independent because tags are fresh after each restart. The probability that all 100 fail is $(255/256)^{100}$, so the probability of at least one success is
>
>    $$
>    1 - \left(\frac{255}{256}\right)^{100} \approx 0.324.
>    $$
>
> 3. Under the odd-even policy the neighbour always has the other parity, so the overflow step never passes and the exploit fails on every attempt. The attacker has to find a different overflow, one that skips a chunk.

The [next chapter](/hardware-cfi-monitors) turns from checking data accesses to checking control flow from outside the core, with hardware monitors that watch a program's trace.

## Sources {#sources}

- K. Serebryany, E. Stepanov, A. Shlyapnikov, V. Tsyrklevich and D. Vyukov, "Memory Tagging and how it improves C/C++ memory safety", arXiv preprint, 2018.
- Arm, "Armv8.5-A Memory Tagging Extension" white paper, 2019, and the Arm Architecture Reference Manual for A-profile architecture: the MTE instructions, Top Byte Ignore and the tag check fault modes.
- Arm, "MTE User Guide for Android OS", 2024.
- The Linux kernel documentation, "Memory Tagging Extension (MTE) in AArch64 Linux" and "Application Data Integrity (ADI)".
- T. Noh, Y. Wang, T. Garfinkel, M. Madhav, D. Moghimi, M. Erez and S. Narayan, "ARM MTE Performance in Practice", USENIX Security 2026.
- J. Kim, J. Park, S. Roh, J. Chung, Y. Lee, T. Kim and B. Lee, "TikTag: Breaking ARM's Memory Tagging Extension with Speculative Execution", arXiv preprint, 2024.
- Apple Security Engineering and Architecture, "Memory Integrity Enforcement", September 2025.
- RISC-V International, "Pointer Masking Extensions", version 1.0, in The RISC-V Instruction Set Manual.
