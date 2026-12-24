---
title: "Rowhammer II: Why Bit Flips Break Isolation (the Published Results, in Concept)"
slug: "rowhammer-consequences"
date: "2026-12-24"
updated: "2026-12-24"
description: "A Rowhammer flip changes memory that its owner never wrote. This chapter explains why one flipped page-table bit hands an attacker all of memory, computes how often a random flip is useful, and follows the published results that made flips deterministic and then turned them into a way to read secrets, with the defence each result prompted."
tags: [hardware-security, rowhammer, dram, page-tables, memory-massaging, rambleed, flip-feng-shui, drammer, fault-injection]
series: "hardware-security"
series_order: 127
teaches: [hws-rowhammer-isolation-break, hws-memory-massaging-concept, hws-rambleed]
mentions: [hws-rowhammer-disturbance, sv39-pte-format]
prerequisites: [rowhammer-mechanism]
merged_from: []
---

[Rowhammer I](/rowhammer-mechanism) showed that activating a DRAM row many times before its neighbours are refreshed makes cells in those neighbours leak charge and flip. A flip lands in a cell the attacker cannot choose freely, usually in data nobody cares about. This chapter explains why such a flip still breaks memory isolation, and how published research turned a reliability bug into a precise tool.

Four results carry the story. Seaborn and Dullien took over a Linux machine with one flipped page-table entry; Flip Feng Shui and Drammer made flips land exactly where the attacker wanted, across virtual machines and on phones; RAMBleed used flips to read data the attacker never touches. Each is told in concept, with its threat model, the authors' reported numbers and the defence that answered it. The experiments here are small Python models of no real memory module.

**Prerequisites:** [Rowhammer I](/rowhammer-mechanism) for activations, thresholds and [double-sided hammering](/rowhammer-mechanism#sided); [Sv39 page-table entries](/riscv-sv39-page-tables#pte) for the entry format used below.

## Three things a useful flip needs {#ingredients}

Every attack in this chapter assumes the same attacker: unprivileged code on the victim's machine, such as a normal process, a confined browser plug-in, an app on a phone or a virtual machine on a shared host. It can read and write its own memory and nothing else, and page tables and hypervisors are supposed to keep it that way.

Rowhammer gives this attacker one extra ability: it can change bits in rows next to rows it can activate. To turn that into an attack, three things have to come together.

1. **A flippable cell.** The attacker must know where a cell that flips is and in which direction it flips. Flips depend on the individual chip, but a cell that flipped once tends to flip again the same way.
2. **The right data in that cell,** such as a page-table entry, a key or a check in a program. Arranging this is called **memory massaging**.
3. **A bit whose change matters.** Most bits can change without any security effect; the attack needs one whose flip changes who may access what.

The first published attacks left steps 1 and 2 to chance and retried until they got lucky; later attacks made both deterministic. Step 3 comes first, because it explains why page tables are the favourite target.

## Why one page-table bit is enough {#pte}

Each 64-bit page-table entry (PTE) maps one 4 KiB virtual page to one physical page and carries the permissions for that mapping. In the RISC-V Sv39 format, bits 53 to 10 hold the 44-bit **physical page number** (PPN), and the low bits hold the flags: V (valid), R, W and X (read, write, execute) and U (user mode may use the page), with two bits for software and bits 63 to 54 for extensions or reserved. The physical address of a byte is the PPN times 4096 plus the offset within the page. The kernel never maps page tables into a user process, so a process cannot edit its own mappings. Every other isolation rule depends on that.

Now follow one flip (Figure 1). The attacker's virtual page V is an ordinary data page, user-accessible and writable, so its PTE has U, W, R and V set. Its PPN is 1000. In binary, 1000 is 1111101000, so bit 3 of the PPN, worth 8, is a 1. Suppose the cell holding that bit, bit 13 of the PTE, is a [true cell](/rowhammer-mechanism#cells) that loses its charge under hammering. The PPN becomes $1000 - 8 = 992$. The entry is still valid and its flags are unchanged, so V now maps physical page 992.

![An Sv39 page-table entry is drawn as a strip: bits 63 to 54, the physical page number in bits 53 to 10, the RSW bits 9 to 8 and the flags, of which U, W, R and V are set. The page number changes from 1000 to 992 because bit 3 of the page number, bit 13 of the entry, flips from 1 to 0, and 1000 minus 8 is 992. Below, the attacker's virtual page V pointed to physical page 1000, a data page, before the flip, shown as a dashed grey arrow, and points to physical page 992, one of the attacker's own page tables, after the flip, shown as a red arrow. V keeps its U, W and R bits, so the page table is now writable.](figures/pte-flip.svg)

*Figure 1. A flip in the page-number field redirects a writable user mapping. If the new target is a page table, the attacker can write page-table entries.*

If page 992 holds one of the attacker's own page tables, V is now a user-writable window onto that table. The attacker writes an entry in it that points to any physical page it likes, with U, R and W set, and reads or writes that page through the corresponding virtual address. Kernel memory, other processes and every page table are now within reach, and every hardware check still passes, because the page tables say the access is allowed.

The other fields are less useful. Clearing V or setting a reserved bit makes the next walk fault. Setting W on a read-only mapping of a shared file lets the attacker write that file's page, which helps only if the right page happens to be mapped. The page number is where a flip has a general effect.

**Seaborn and Dullien's exploit.** In March 2015, Mark Seaborn and Thomas Dullien of Google Project Zero published two Rowhammer exploits. They tested 29 laptops and found flips on 15 of them.

The first escaped Google's Native Client (NaCl), which runs untrusted machine code in the browser only after a validator has checked it. NaCl code may jump through a register only after masking it to a 32-byte boundary inside its own region, with the sequence `andl $~31, %eax`, `addq %r15, %rax`, `jmp *%rax`. The exploit filled memory with copies of this sequence and hammered. A flip in a register number, for example bit 0 of the register in `jmp *%rax`, turns it into `jmp *%rcx`, a jump through a register that was never masked. From there the code could jump into the middle of an instruction and reach hidden instructions the validator never saw. The exploit could use 13% of the possible flips in the sequence.

The second exploit gained kernel privileges on Linux with the page-table flip of Figure 1. It **sprayed** physical memory with page tables by mapping the same small file again and again at addresses 2 MiB apart. On x86-64 a page-table page holds 512 entries and maps $512 \times 4$ KiB $= 2$ MiB, so each new mapping forces the kernel to create one more page-table page, while the file's data page is shared by all of them. Filling 2 GiB with page tables in this way takes 524,288 page-table pages, which cover 1 TiB of virtual address space; each holds only one valid entry, and all 524,288 of those entries point to the same file page; the authors reported spraying about 3 GB of page tables in about 3 seconds. After hammering, the exploit scanned its mappings for a data page whose contents had changed, checked that the new page looked like a page table, and wrote to it. Because flips tend to repeat, it first searched for flippable cells and discarded those in unhelpful positions.

> [!DEEPER] Going deeper
>
> On x86-64, bits 12 up to the processor's physical-address width (at most bit 51) hold the physical page number, and any higher bits up to 51 are reserved. Seaborn and Dullien noted that a flip in a high bit such as bit 51 is useless (on real processors that bit is reserved, so the next walk faults), while a flip in bit 12 still points to a valid page. The same reasoning holds for Sv39 with the field moved down to bit 10: only the low page-number bits keep the target inside memory. Their exploit also used `/proc/self/pagemap`, a Linux file that then told any process the physical address behind each of its pages, to find rows in the same bank. Linux stopped giving those addresses to unprivileged processes in version 4.0, and Android's kernel followed in November 2015.

<Quiz id="q1" />

## How likely is a random flip to be useful? {#probability}

Seaborn and Dullien chose the flippable cell in advance, but not which page table would land on it or where the flipped entry would then point; the exploit checked afterwards whether it had been lucky. A small model shows how lucky it needs to be, and why spraying matters.

Take a machine with 4 GiB of memory, which is $2^{20}$ = 1,048,576 pages of 4 KiB, and suppose the spray fills a fraction $f$ of all pages with the attacker's page tables. The model assumes that a flip lands in a random bit of a random page, that the memory occupies physical pages 0 to $2^{20} - 1$, and that each sprayed entry points to some data page, with every entry of every sprayed table in use (the real exploit filled only the one entry whose position matched its known flippable bit). A flip is useful only if three independent things happen.

1. It lands in a page table: probability $f$.
2. It lands in one of the low 20 bits of the page number, the only ones whose flip keeps the target inside the 4 GiB: probability $20/64$.
3. The new target is one of the attacker's page tables: probability about $f$ again.

Multiplying gives

$$
P_{\text{useful}} = f \times \frac{20}{64} \times f = \frac{20}{64} f^2 ,
$$

which for $f = 0.5$ is $0.3125 \times 0.25 = 0.078$, so about one flip in 12.8 is useful. The spray enters twice, once to catch the flip and once to be the target, so the probability grows with the square of the sprayed fraction. For a memory of $2^m$ pages, the 20 becomes $m$.

The program below checks the formula by simulation. It marks a random fraction $f$ of the pages as page tables, draws 200,000 random flips, and sorts each into one of five outcomes.

```python id="flip-core"
def land(f):
    """Return the outcome counts of FLIPS random flips when page tables fill a fraction f of memory."""
    is_pt = np.zeros(PAGES, dtype=bool)
    is_pt[rng.choice(PAGES, round(f * PAGES), replace=False)] = True
    data = np.flatnonzero(~is_pt)
    page = rng.integers(0, PAGES, FLIPS)          # page that holds the flipped cell
    bit = rng.integers(0, 64, FLIPS)              # bit of the 64-bit word that flips
    k = bit - 10                                  # Sv39: PTE bits 10..53 hold PPN bits 0..43
    pte = is_pt[page]
    ppn = pte & (k >= 0) & (k <= 43)
    inside = ppn & (k < RAM_BITS)
    mapped = rng.choice(data, FLIPS)              # the data page the PTE pointed to
    target = mapped ^ (1 << np.clip(k, 0, RAM_BITS - 1))
    useful = inside & is_pt[target]
```

<details><summary>Full program</summary>

```python title="flipmodel.py"
"""The flip-landing model: where one random flip lands in memory sprayed with page tables."""
import numpy as np

PAGES = 1 << 20                  # 4 GiB of memory: physical pages 0 .. 2^20 - 1
RAM_BITS = 20                    # log2(PAGES): PPN bits whose flip stays inside memory
FLIPS = 200_000
rng = np.random.default_rng(2026)


def land(f):
    """Return the outcome counts of FLIPS random flips when page tables fill a fraction f of memory."""
    is_pt = np.zeros(PAGES, dtype=bool)
    is_pt[rng.choice(PAGES, round(f * PAGES), replace=False)] = True
    data = np.flatnonzero(~is_pt)
    page = rng.integers(0, PAGES, FLIPS)          # page that holds the flipped cell
    bit = rng.integers(0, 64, FLIPS)              # bit of the 64-bit word that flips
    k = bit - 10                                  # Sv39: PTE bits 10..53 hold PPN bits 0..43
    pte = is_pt[page]
    ppn = pte & (k >= 0) & (k <= 43)
    inside = ppn & (k < RAM_BITS)
    mapped = rng.choice(data, FLIPS)              # the data page the PTE pointed to
    target = mapped ^ (1 << np.clip(k, 0, RAM_BITS - 1))
    useful = inside & is_pt[target]
    return {"data page": int((~pte).sum()),
            "PTE flag or reserved bit": int((pte & ~ppn).sum()),
            "PPN bit, target outside memory": int((ppn & ~inside).sum()),
            "PPN bit, target a data page": int((inside & ~useful).sum()),
            "PPN bit, target a page table": int(useful.sum())}


def model(f):
    return [1 - f, f * 20 / 64, f * (44 - RAM_BITS) / 64, f * RAM_BITS / 64 * (1 - f), f * RAM_BITS / 64 * f]
```

```python title="pte_flip.py"
"""Where does one random Rowhammer flip land? Memory sprayed with page tables, seed 2026."""
from flipmodel import FLIPS, PAGES, land, model

print(f"memory {PAGES:,} pages, {FLIPS:,} random flips, seed 2026")
for f in (0.25, 0.5, 0.75):
    counts = land(f)
    print(f"page tables fill f = {f:.2f}")
    for (name, n), m in zip(counts.items(), model(f)):
        print(f"  {name:31s} {n:7,d}  {n / FLIPS:.4f}  (model {m:.4f})")
    p = model(f)[-1]
    print(f"  one useful flip in every {1 / p:.1f} flips")
```

</details>

The part of the output for $f = 0.5$:

```text id="flip-out"
page tables fill f = 0.50
  data page                       100,064  0.5003  (model 0.5000)
  PTE flag or reserved bit         31,259  0.1563  (model 0.1562)
  PPN bit, target outside memory   37,325  0.1866  (model 0.1875)
  PPN bit, target a data page      15,730  0.0786  (model 0.0781)
  PPN bit, target a page table     15,622  0.0781  (model 0.0781)
  one useful flip in every 12.8 flips
```

The simulated fractions agree with the formula to within the sampling noise of 200,000 draws. Figure 2 shows all three sprayed fractions. With a quarter of memory sprayed only 1.9% of flips are useful; with three quarters, 17.5% are, about one in 5.7.

![Three stacked bars, one for each fraction f of memory filled with page tables, 0.25, 0.5 and 0.75. Each bar splits 200,000 simulated random flips into five outcomes: the flip lands in a data page, in a flag or reserved bit of a page-table entry, in a page-number bit that sends the entry outside memory, in one that sends it to a data page, or in one that sends it to a page table. The share of useful flips, printed at the right of each bar, grows from 1.9% to 7.8% to 17.5%.](figures/outcomes.svg)

*Figure 2. The useful share grows with the square of the sprayed fraction. Simulated, seed 2026.*

The useless outcomes are not harmless: a flip in another process's data or a kernel structure may crash the machine before the attacker succeeds. Later work therefore tried to control exactly which data sits in the flippable cell.

**Problem.** A machine has 16 GiB of memory and the attacker sprays page tables over 60% of it. What fraction of random flips is useful, and what fraction sends an entry outside memory?

> [!SOLUTION] Show solution
>
> 1. 16 GiB is $2^{34}$ bytes, or $2^{34} / 2^{12} = 2^{22}$ pages, so the low 22 page-number bits keep a target inside memory.
> 2. A flip is useful with probability
>
>    $$
>    P = \frac{22}{64} \times 0.6^2 = 0.124,
>    $$
>
>    about one flip in 8.1.
> 3. The page-number field has 44 bits, so $44 - 22 = 22$ of them send the entry outside memory, and that happens with probability $0.6 \times 22/64 = 0.206$. More memory makes a flip slightly more likely to stay inside, because more of the page-number bits are in use.

<Quiz id="q2" />

## Templating and massaging {#massaging}

Spraying makes success likely enough to retry, but every failed try risks corrupting someone else's data. Attackers after 2015 split the job into separate steps (Figure 3).

**Templating** happens entirely in the attacker's own memory. It fills its pages with known patterns, hammers row after row, and records every flip as a **template**: the physical frame, the bit offset within the frame and the direction, 1 to 0 or 0 to 1. Because most flips are reproducible, a template predicts that the same cell will flip again under the same hammering. It harms nobody else and can run for hours in advance.

**Massaging** then moves the victim's data onto a templated frame F. The published attacks found three ways to do it.

- **Spraying** fills so much memory with the target data that F probably holds some. This is Seaborn and Dullien's method, and its success is a probability like the one computed above.
- **Merging duplicates.** A system that deduplicates memory keeps one physical copy of pages with equal contents. If the attacker writes a copy of the victim's page on F and the system keeps F's copy, the victim's page now lives on F.
- **Allocator reuse.** Operating-system allocators are predictable: a frame freed now is often the next one handed out. If the attacker frees F just before the victim allocates, the victim's page lands on F.

Finally the attacker hammers the rows beside F and reproduces the templated flip, now in the victim's data.

![Three steps. Step 1, templating: the attacker hammers its own memory, a row of grey frames, and finds frame F, which holds a cell that flips the same way each time. Step 2, massaging, shown three ways: spraying fills most frames with page tables so that F probably holds one; merging duplicates lets a deduplication system back the victim's page and the attacker's identical copy with frame F; allocator reuse frees F just before the victim allocates, so the victim's page lands on F. Step 3: the attacker hammers the rows beside F and the flip lands in the victim's data on F.](figures/massaging.svg)

*Figure 3. Templating finds a flippable cell in the attacker's memory; massaging moves the victim's data onto it.*

## Flip Feng Shui: a bit in another VM's key {#ffs}

In 2016, Kaveh Razavi, Ben Gras, Erik Bosman, Bart Preneel, Cristiano Giuffrida and Herbert Bos showed deterministic flips across virtual machines and named the technique Flip Feng Shui (USENIX Security 2016).

**Threat model.** The attacker controls one virtual machine on a cloud host shared with a victim machine. The host runs Linux with KVM and kernel same-page merging (KSM), which backs pages with equal contents by one physical page, shared copy-on-write. The attacker wants to log into the victim over SSH.

**Mechanism.** The victim's `authorized_keys` file lists the public keys allowed to log in, and a public key is public, so the attacker knows the exact contents of the page cache page that holds it. The attack runs the three steps.

1. **Template.** The attacker hammers its own memory. On their test machine this took on average 10.58 seconds per row, and they found templates for 29,524 of the 32,768 bit offsets in a 4 KiB page.
2. **Massage.** The attacker writes an exact copy of the victim's page into a templated frame F. When KSM merges two equal pages it keeps one of the two physical pages, and its choice is predictable: the page already in its stable tree, or the one it scanned first. The attacker arranges for its own frame to be kept. The victim's virtual page now maps F, read-only and copy-on-write.
3. **Hammer.** The attacker hammers the rows beside F. A write to a shared page would trigger copy-on-write and give the writer a private copy, but Rowhammer changes the cell without any write, so the victim's page changes in place.

**Why one flipped bit breaks RSA.** An RSA public key is a pair $(n, e)$ with $n = pq$, a product of two large primes known only to the owner. Flip one bit of $n$ and the result $n'$ is a random-looking number that almost never is a product of two large primes. It usually has small factors, and once $n'$ is factored the attacker computes a private exponent $d'$ with $e d' \equiv 1 \pmod{\lambda(n')}$, where $\lambda$ is the Carmichael function. The server now trusts $(n', e)$, whose private key the attacker holds. The toy program below does this for every possible flip of the [textbook key](/public-key-operations-in-hardware#rsa-toy) $n = 61 \times 53 = 3233$, $e = 17$.

```python id="rsa-core"
broken = 0
for bit in range(N.bit_length()):
    n2 = N ^ (1 << bit)
    fs = factor(n2)
    lam = carmichael(fs)
    ok = gcd(E, lam) == 1 and gcd(MSG, n2) == 1
    if ok:
        d2 = pow(E, -1, lam)       # private exponent for the flipped key (n2, E)
        sig = pow(MSG, d2, n2)     # forge a signature on MSG
        ok = pow(sig, E, n2) == MSG
        broken += ok
    shown = " x ".join(f"{p}^{k}" if k > 1 else str(p) for p, k in fs.items())
    print(f"bit {bit:2d}: n' = {n2:4d} = {shown:12s} {'forged' if ok else 'gcd(e, lambda) > 1'}")
print(f"{broken} of {N.bit_length()} flipped moduli give a working private key")
```

<details><summary>Full program</summary>

```python title="rsa_flip.py"
"""Flip each bit of a toy RSA modulus and check whether the flipped key can be broken."""
from math import gcd, lcm

N, E, MSG = 3233, 17, 1009        # n = 61 * 53, the textbook toy key; MSG is prime


def factor(n):
    fs, p = {}, 2
    while p * p <= n:
        while n % p == 0:
            fs[p], n = fs.get(p, 0) + 1, n // p
        p += 1
    if n > 1:
        fs[n] = fs.get(n, 0) + 1
    return fs


def carmichael(fs):                # lambda(n) from the factorisation
    parts = [2 ** max(k - 2, 0) if p == 2 and k > 2 else p ** (k - 1) * (p - 1) for p, k in fs.items()]
    return lcm(*parts)


broken = 0
for bit in range(N.bit_length()):
    n2 = N ^ (1 << bit)
    fs = factor(n2)
    lam = carmichael(fs)
    ok = gcd(E, lam) == 1 and gcd(MSG, n2) == 1
    if ok:
        d2 = pow(E, -1, lam)       # private exponent for the flipped key (n2, E)
        sig = pow(MSG, d2, n2)     # forge a signature on MSG
        ok = pow(sig, E, n2) == MSG
        broken += ok
    shown = " x ".join(f"{p}^{k}" if k > 1 else str(p) for p, k in fs.items())
    print(f"bit {bit:2d}: n' = {n2:4d} = {shown:12s} {'forged' if ok else 'gcd(e, lambda) > 1'}")
print(f"{broken} of {N.bit_length()} flipped moduli give a working private key")
```

</details>

```text output-of="rsa_flip"
bit  0: n' = 3232 = 2^5 x 101    forged
bit  1: n' = 3235 = 5 x 647      gcd(e, lambda) > 1
bit  2: n' = 3237 = 3 x 13 x 83  forged
bit  3: n' = 3241 = 7 x 463      forged
bit  4: n' = 3249 = 3^2 x 19^2   forged
bit  5: n' = 3201 = 3 x 11 x 97  forged
bit  6: n' = 3297 = 3 x 7 x 157  forged
bit  7: n' = 3105 = 3^3 x 5 x 23 forged
bit  8: n' = 3489 = 3 x 1163     forged
bit  9: n' = 3745 = 5 x 7 x 107  forged
bit 10: n' = 2209 = 47^2         forged
bit 11: n' = 1185 = 3 x 5 x 79   forged
11 of 12 flipped moduli give a working private key
```

Only the flip of bit 1 fails here, because $\lambda(3235) = \operatorname{lcm}(4, 646) = 1292 = 17 \times 76$ shares the factor 17 with $e$, so $e$ has no inverse. A 12-bit modulus is trivial to factor whatever happens, so the toy shows the algebra and nothing about difficulty. For real keys of 1024 to 2048 bits, Razavi et al. estimated that 12% to 22% of single-bit flips give a modulus that factors efficiently with the elliptic-curve method, and with a few dozen templates to choose from, some template almost always works.

**Results.** In 2016 the default key from `ssh-keygen` was RSA with a 2048-bit modulus. The authors ran the SSH attack 300 times, recreating keys and machines each time. In 252 of them it succeeded on the first try; in 29 the hammering did not change the modulus and in 19 it changed it in an unplanned way, both of which can be retried. Every run finished within 12.6 minutes, with a median of 5.3 minutes. A second attack hit Ubuntu's updates: a flip in the page cache copy of `sources.list` turned `ubuntu.com` into `ubunvu.com`, a domain the authors owned, in 212 seconds, and a flip in a repository signing key in `trusted.gpg` took 352 seconds, 566 seconds in all. The victim then installed a package the attacker had signed.

**Defence and cost.** The direct fix is to turn off memory deduplication between mutually distrusting tenants, which the authors recommended for security-sensitive settings. It costs memory: in their study of 1,011 Azure virtual-machine images, deduplicating only zero pages saved 46% of memory where full deduplication would have saved 79%. They also proposed two software habits: check security-sensitive data for integrity just before use, and keep signatures with data on disk, because the page cache copy can change. The second habit alone, the authors note, would have stopped both attacks.

<Quiz id="q3" />

## Drammer: deterministic flips on phones {#drammer}

Phones looked safer: the 32-bit ARMv7 processors in most phones did not let user programs flush cache lines (ARMv8 has such instructions, but the kernel may disable them), stock Android did not turn on memory deduplication, and Linux no longer revealed physical addresses. In 2016, Victor van der Veen and colleagues from Vrije Universiteit Amsterdam, UC Santa Barbara and TU Graz showed that none of this helped, with Drammer (ACM CCS 2016), the first Rowhammer root exploit for Android.

**Threat model.** An ordinary Android app with no special permissions, on an up-to-date phone with no software vulnerability. The goal is root.

**Getting to DRAM.** Hammering needs accesses that miss the caches. Android's ION memory manager let any app allocate uncached, physically contiguous buffers meant for [direct memory access](/dma-attacks-and-iommus#core-side) by devices. Reads from them go straight to DRAM, and contiguity tells the app which of its pages share a row. Timing [row-buffer conflicts](/tlbs-prefetchers-and-dram-as-shared-state#row-buffer) revealed the row size, 16 pages or 64 KiB on the LG Nexus 5. On that phone the authors saw flips within seconds, up to 150 per minute.

**Phys Feng Shui.** Drammer's massaging steers the Linux buddy allocator, which hands out blocks of $2^i$ pages and splits the smallest free block that fits. It uses large chunks L (the largest block the allocator gives, for example 4 MiB), medium chunks M of one row, and single pages.

1. Allocate every L chunk the system has and template them.
2. Allocate every M chunk, so no free block of size M or larger is left.
3. Free the L chunk L\* that holds the chosen template, and immediately allocate M chunks again. The only place they can come from is L\*, so the app learns which M chunk, M\*, covers the template.
4. Free M\*, then make the kernel allocate page-table pages (by mapping memory at new 2 MiB boundaries) until the smaller free blocks run out. The next page table must land in M\*, on the vulnerable page.
5. Choose the mapping so that the victim PTE in that page table points to a page exactly $2^n$ pages from the page table itself, where $n$ is the templated bit of the page number. The flip then makes the entry point to its own page table.

Alignment makes step 5 possible. A 4 MiB chunk holds $2^{22}/2^{12} = 2^{10} = 1{,}024$ frames and starts at a multiple of $2^{22}$ bytes, so the app knows the low 10 bits of the page number of every frame in it. After the flip the app writes its own page table, finds its `struct cred`, the kernel record of its user IDs, in physical memory and sets them to root. In the worst case that search maps $2^{20}$ physical pages and compares 32 positions in each, 33,554,432 comparisons with one TLB flush every 512 pages; at about 900 µs per flush and 600 ns per comparison that is $2{,}048 \times 900\ \mu\text{s} + 33{,}554{,}432 \times 600\ \text{ns} \approx 22$ seconds.

**Results.** Of the phones tested, 17 of 21 with 32-bit ARMv7 processors and 1 of 6 with 64-bit ARMv8 processors flipped bits. Only about 6% of the flips could serve the exploit, but every vulnerable phone produced enough of them. On the most vulnerable phone the whole attack took under 30 seconds, and in the worst case a little over 15 minutes, most of it templating.

**Defence and cost.** Existing defences missed Drammer. Detectors such as [ANVIL](/rowhammer-defences#software) watch for bursts of cache misses, and uncached accesses make none. The authors proposed restricting which apps may allocate from ION and keeping memory that apps can reach by DMA away from page tables and other kernel data. The same group later built that isolation as [GuardION](/rowhammer-defences#software) (DIMVA 2018), which puts guard rows around DMA buffers. The lesson reaches beyond Android: any interface that gives unprivileged code uncached or physically contiguous memory, or a predictable allocator, is a massaging primitive.

<Quiz id="q4" />

## RAMBleed: reading bits through flips {#rambleed}

Every attack so far changes data, breaking integrity, and flips in the attacker's own memory were thought harmless, since the attacker can write that memory anyway. In 2020, Andrew Kwong, Daniel Genkin, Daniel Gruss and Yuval Yarom showed that such flips leak the data around them, with RAMBleed (IEEE S&P 2020).

**Data-dependent flips.** Whether a cell flips depends on the cells directly above and below it in the same column, in the neighbouring rows. A true cell storing 1 flips to 0 readily when both neighbours store 0, a 0-1-0 **stripe**, and rarely when both store 1, a 1-1-1 **uniform** column. Anti cells behave the same way with the values swapped. [Kim et al.](/rowhammer-mechanism#disturbance) had already seen that striped data patterns produce far more flips. RAMBleed turns that observation around: the attacker's cell becomes a sensor for its neighbours' values.

**The layout.** Each 8 KiB DRAM row holds two 4 KiB pages (Figure 4). The attacker arranges three rows of one bank as follows: the row above holds the attacker's page A0 and a copy of the victim's secret page S; the middle row holds an unused page and the attacker's sampling page A1, directly under S; the row below holds the attacker's page A2 and a second copy of S. Reading A0 and A2 opens their whole rows, so the victim's pages are activated as aggressors without the attacker ever reading them.

![Top: three rows of one DRAM bank, each holding two 4 KiB pages. The row above holds the attacker's activation page A0 and a copy of the victim's secret page S; the middle row holds an unused page R0 and the attacker's sampling page A1, directly under S; the row below holds the attacker's activation page A2 and a second copy of S. Reading A0 and A2 opens both whole rows. Bottom: one column of S, A1 and S. When the secret bit is 0, the sampling bit 1 sits in a 0-1-0 stripe and flips to 0 after hammering. When the secret bit is 1, the column is 1-1-1 and the sampling bit stays 1. The attacker reads the result in its own page A1.](figures/rambleed.svg)

*Figure 4. RAMBleed reads the victim's bit from whether the attacker's own cell flips.*

To read bit $i$ of S, the attacker uses a templated true cell at offset $i$ of A1:

1. Write 1 into A1\[$i$\].
2. Hammer by reading A0 and A2.
3. Read A1\[$i$\]. If it flipped to 0, the column was 0-1-0 and S\[$i$\] is 0; if it stayed 1, S\[$i$\] is probably 1.

The attacker reads and writes only its own pages, and the victim's data is never accessed or modified. That is why integrity protections do nothing here: a message authentication code on S would stay valid, because S never changes.

The read is noisy. The program below models it with a stripe that flips with probability 0.85 and a uniform column that flips with probability 0.05, and assumes that repeated reads of the same bit are independent and that the attacker takes a majority vote. A fourth line encrypts the victim's stored data with a random keystream and, generously to the attacker, leaves its own sampling cells readable as plain bits.

```python title="rambleed_model.py"
"""RAMBleed as a read channel: a sampling cell flips with a probability set by the victim's bits (seed 2026)."""
import numpy as np

P_STRIPE = 0.85      # 0-1-0: the victim bits above and below are 0, the sampling bit (1) flips
P_UNIFORM = 0.05     # 1-1-1: the victim bits are 1, the sampling bit rarely flips
BITS = 100_000
rng = np.random.default_rng(2026)

secret = rng.integers(0, 2, BITS)                  # victim bits, copied above and below
p = np.where(secret == 0, P_STRIPE, P_UNIFORM)     # flip probability of each sampling cell
for reads in (1, 3, 5):
    flips = rng.binomial(reads, p)                 # hammer and check `reads` times
    guess = (flips <= reads // 2).astype(int)      # mostly flipped -> the secret bit is 0
    print(f"{reads} read(s) per bit: {np.mean(guess == secret):.4f} of {BITS:,} bits correct")

stored = secret ^ rng.integers(0, 2, BITS)         # memory encryption: DRAM holds ciphertext bits
flips = rng.binomial(5, np.where(stored == 0, P_STRIPE, P_UNIFORM))
guess = (flips <= 2).astype(int)
print(f"encrypted, 5 reads: {np.mean(guess == stored):.4f} of ciphertext bits, "
      f"{np.mean(guess == secret):.4f} of secret bits correct")
```

```text output-of="rambleed_model"
1 read(s) per bit: 0.9016 of 100,000 bits correct
3 read(s) per bit: 0.9661 of 100,000 bits correct
5 read(s) per bit: 0.9856 of 100,000 bits correct
encrypted, 5 reads: 0.9857 of ciphertext bits, 0.5006 of secret bits correct
```

With one read, a 0 bit is read correctly with probability 0.85 and a 1 bit with probability 0.95, so the expected accuracy for balanced bits is $(0.85 + 0.95)/2 = 0.90$. A majority of three reads is correct for a 1 bit when at most one of the three flips, $0.95^3 + 3 \times 0.05 \times 0.95^2 = 0.993$, and for a 0 bit when at least two flip, $0.85^3 + 3 \times 0.85^2 \times 0.15 = 0.939$; the average, 0.966, matches the simulation. Real cells are less obliging: a stripe that refuses to flip once tends to refuse again, so repeated reads gain less than independence predicts. The last line shows the defence. Even if the channel still read the stored ciphertext bits perfectly, they would say nothing about the secret (in practice encryption also hides the attacker's own physical bits, so the channel is worse still), and the guesses are right half the time.

**Results.** On a desktop with DDR3 memory, the authors read a planted secret at 3 to 4 bits per second with 90% accuracy when S sat on both sides of the sampling row and 74% when it sat on one side only.

The end-to-end attack targeted the 2048-bit RSA host key of OpenSSH 7.9. Its massaging, Frame Feng Shui, used the kernel's cache of free page frames, which returns the most recently freed frame first. The attacker freed the frame above A1, then as many decoy frames as the SSH daemon allocates before it copies the key, and opened an SSH connection; a second connection placed a copy below A1. Each placement succeeded with probability 0.83, so both copies were in place with probability $0.83^2 = 0.689$, exactly one with probability $2 \times 0.83 \times 0.17 = 0.282$, and neither with probability $0.17^2 = 0.029$.

Overall they read 68% of the private key material, about 4,200 bits, with 82% accuracy at 0.31 bits per second, which is $4{,}200 / 0.31 = 13{,}548$ seconds, about 3.8 hours of reading. A private key is redundant enough that a variant of the Heninger-Shacham algorithm rebuilt it from these noisy bits in about 3 minutes. Templating came first and took 34 hours: the memory yielded 41 flips per minute, and $41 \times 60 \times 34 = 83{,}640$, close to the 84,000 flips the attack needed.

**ECC does not stop it.** On a server with [error-correcting memory](/rowhammer-defences#ecc), the flip in A1 is corrected before the attacker reads it. A corrected read, however, is much slower than a normal one, so the attacker times its reads of A1 and learns whether a flip happened. The authors read bits this way with 73% accuracy at 0.64 bits per second.

**Defence and cost.** The authors list what helps. [Memory encryption](/memory-encryption-engines-confidentiality#placement) works, as the model shows, at the cost of an encryption engine in the memory path and [some latency](/memory-encryption-engines-confidentiality#latency). Erasing keys right after use helps, because a bit must stay in memory for at least one 64 ms [refresh interval](/rowhammer-mechanism#refresh-window) to be read, but it cannot protect long-lived secrets such as a host key. Randomising which free frame the allocator returns removes Frame Feng Shui, though spraying many copies of a secret may still work. [Refresh-based schemes](/rowhammer-defences#levers) and ECC slow RAMBleed without stopping it.

<Quiz id="q5" />

<Quiz id="q6" />

## What each result changed {#defences}

Each published result removed an assumption that a defence had relied on, and each prompted a response (Figure 5). The responses fall into three groups: hide what the attacker needs to know, take away a massaging primitive, or keep sensitive data out of reach of attacker-controlled rows.

![A vertical timeline of published Rowhammer results, each with the defence that followed. 2014: Kim et al. describe disturbance errors; vendors raise the refresh rate in firmware and the paper proposes PARA. 2015: Seaborn and Dullien's page-table exploit; Native Client bans the CLFLUSH instruction and Linux hides physical addresses in pagemap. 2016: Flip Feng Shui flips bits through memory deduplication; turn deduplication off. 2016: Drammer uses Android's DMA buffers; restrict those buffers, and GuardION in 2018 isolates them. 2020: RAMBleed reads data through flips; memory encryption and erasing keys after use.](figures/timeline.svg)

*Figure 5. Rowhammer results and the defences that followed them.*

| Result | What it relied on | Response | Limit of the response |
|---|---|---|---|
| Seaborn and Dullien | [`clflush`](/rowhammer-mechanism#disturbance), physical addresses, page-table spraying | NaCl rejects `clflush`; Linux hides pagemap addresses | eviction by ordinary loads and timing replace both |
| Flip Feng Shui | memory deduplication across tenants | deduplication off, or zero pages only | memory: 46% saved instead of 79% |
| Drammer | uncached DMA buffers, predictable buddy allocator | restrict ION; guard rows around DMA memory (GuardION) | other allocators and interfaces remain |
| RAMBleed | data-dependent flips, page-frame reuse | memory encryption, erasing keys, random allocation | long-lived secrets; spraying |

Two patterns stand out. Defences that hide one primitive, an instruction or an interface, were bypassed by another route to the same capability. And isolation in physical memory works only as far as the domains are drawn: CATT (Brasser et al., 2017) put guard rows between kernel and user memory, on the assumption that a flip must cross from user rows into kernel rows; Gruss and colleagues answered in 2018 with opcode flipping, which flips instructions of a privileged program that sits in user memory. ZebRAM (2018) took isolation to its limit with a guard row between every two rows of data, at the cost of 50% of memory. [Rowhammer III](/rowhammer-defences#software) treats these software defences in full, together with the hardware ones, which aim at the flip itself.

<Quiz id="q7" />

<Quiz id="q8" />

**A last exercise.** A RAMBleed-style attack places each copy of a secret page with probability 0.9, independently. Reads with both copies in place are 90% accurate, reads with one copy 74%, and reads with no copy are guesses, 50%. What is the overall accuracy? Which single change in the attack would raise it the most?

> [!SOLUTION] Show solution
>
> 1. Both copies are placed with probability $0.9^2 = 0.81$, exactly one with probability $2 \times 0.9 \times 0.1 = 0.18$ and neither with probability $0.1^2 = 0.01$.
> 2. The overall accuracy is
>
>    $$
>    \begin{aligned}
>    &0.81 \times 0.90 + 0.18 \times 0.74\\
>    &\quad + 0.01 \times 0.50\\
>    &= 0.867.
>    \end{aligned}
>    $$
>
> 3. Placement already succeeds most of the time, so the largest gain comes from the read itself. Perfect placement would give only 0.90, while the double-sided read error of 10% applies to 81% of all reads. Repeating each read and voting attacks that term, within the limit that a stubborn cell stays stubborn.

## Sources {#sources}

- Seaborn and Dullien, "Exploiting the DRAM rowhammer bug to gain kernel privileges", Google Project Zero, 2015.
- Razavi, Gras, Bosman, Preneel, Giuffrida and Bos, "Flip Feng Shui: Hammering a Needle in the Software Stack", USENIX Security 2016.
- van der Veen, Fratantonio, Lindorfer, Gruss, Maurice, Vigna, Bos, Razavi and Giuffrida, "Drammer: Deterministic Rowhammer Attacks on Mobile Platforms", ACM CCS 2016.
- Kwong, Genkin, Gruss and Yarom, "RAMBleed: Reading Bits in Memory Without Accessing Them", IEEE S&P 2020.
- Kim et al., "Flipping Bits in Memory Without Accessing Them", ISCA 2014.
- Brasser et al., "Can't Touch This: Software-only Mitigation against Rowhammer Attacks targeting Kernel Memory", USENIX Security 2017.
- Gruss et al., "Another Flip in the Wall of Rowhammer Defenses", IEEE S&P 2018.
- van der Veen et al., "GuardION: Practical Mitigation of DMA-Based Rowhammer Attacks on ARM", DIMVA 2018.
- Konoth et al., "ZebRAM: Comprehensive and Compatible Software Protection Against Rowhammer Attacks", OSDI 2018.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture (Sv39 page-table entries).
