---
title: "Smepmp: Making Machine Mode Obey the Rules (MML, MMWP and RLB)"
slug: "smepmp-machine-mode-lockdown"
date: "2026-12-23"
updated: "2026-12-23"
description: "Plain PMP cannot stop machine-mode firmware from running or reading memory that a kernel or user task controls. This chapter teaches the Smepmp extension: the mseccfg bits MML, MMWP and RLB, the full table of what each PMP entry means under lockdown, the shared regions, the boot order that turns it on, and a QEMU run that checks all 16 encodings."
tags: [hardware-security, risc-v, pmp, smepmp, mseccfg, machine-mode, firmware-security, memory-isolation]
series: "Hardware Security"
series_order: 30
teaches: [hws-mseccfg, hws-mml-rules, hws-mmwp-default-deny, hws-rlb-rule-locking-bypass, hws-shared-region-encodings, hws-smep-smap-analogy]
mentions: [smepmp-note, pmp-lock-bit, sum-and-mxr]
prerequisites: [pmp-as-a-security-boundary]
merged_from: []
---

Machine mode (M-mode) is the most privileged software on a RISC-V hart. It holds the firmware, the SBI implementation or a secure monitor, and on small microcontrollers it often holds the whole operating system. Physical memory protection (PMP) was designed to keep S-mode and U-mode out of memory that M-mode owns. It was not designed to keep M-mode out of memory that S-mode and U-mode own, and that gap is what attackers use when they turn a firmware bug into control of the machine.

The Smepmp extension closes the gap with one new register, `mseccfg`, and three bits in it. This chapter explains the threat, the x86 and Arm features Smepmp copies, what each bit does, the complete table of what a PMP entry means once machine mode is locked down, the order in which boot code must turn the bits on, and a bare-metal program on QEMU that checks every case.

**Prerequisites:** [PMP as a security boundary](/pmp-as-a-security-boundary) for the priority rule, partial matches and locking, and [the RISC-V PMP chapter](/riscv-pmp) for `pmpcfg`, `pmpaddr` and NAPOT encoding. The [`mstatus.MPRV`](/riscv-trap-entry-and-return#mprv-tsr) bit appears once.

## The threat: firmware that runs or reads the wrong memory {#threat}

Firmware in M-mode serves requests from less trusted code. A kernel asks it to set a timer or print a string; a user task on a microcontroller asks the M-mode kernel to copy a buffer. Each request carries pointers and lengths chosen by the caller. If the firmware has one memory-safety bug, such as a function pointer it overwrites or a pointer it forgets to check, the caller can make M-mode do one of two things:

- **execute** code that the caller wrote, now running with M-mode's rights;
- **read or write** data at an address the caller chose, which turns M-mode into a *confused deputy*: a privileged component tricked into using its rights on the attacker's behalf.

Recall the plain PMP rule for M-mode. An entry with the [lock bit](/riscv-pmp#lock) L clear is ignored by M-mode: M-mode may read, write and execute everything it covers. An entry with L set binds every mode, M-mode included, with the same R, W and X, and it cannot be changed until reset. Memory that no entry matches is denied to S-mode and U-mode and fully open to M-mode.

Take a friendly layout. Firmware code sits at 0x80000000 and a U-mode task's buffer at 0x80200000, covered by an entry with L clear and R and W set. The task writes a few instructions into its buffer. A bug in the firmware's request handler jumps to 0x80200000, the start of the buffer. Under plain PMP the fetch succeeds, because M-mode ignores the L-clear entry, and the task's instructions now run in M-mode.

Plain PMP offers only two ways to stop this, and both fail in practice. Setting L on the buffer's entry would bind M-mode, but it would also freeze the entry until reset, while a kernel reassigns memory to tasks all the time. Removing the entry leaves the buffer covered by no entry, which is the case where M-mode is allowed everything. With plain PMP, a rule that S-mode and U-mode obey but that denies M-mode simply cannot be written.

![Two columns. Left: M-mode firmware at 0x80000000 with a request handler that has a bug. Right: physical memory with the firmware region and a U-mode task buffer at 0x80200000 that the task has filled with instructions. A red arrow from the handler to the buffer is labelled "bug: jump into the task's buffer". Below, two outcomes: with plain PMP the L = 0 entry is ignored by M-mode and the task's code runs in M-mode; with Smepmp's MML set the same entry belongs to S and U mode only, and the fetch raises an instruction access fault, cause 1.](figures/threat.svg)

*Figure 1. The confused-deputy threat. Plain PMP lets M-mode run anything an entry with L clear covers; under machine-mode lockdown the same fetch faults.*

## Borrowed from x86 and Arm: SMEP and SMAP {#smep-smap}

Operating-system kernels met the same problem earlier. In a **return-to-user** attack (ret2usr), a kernel bug overwrites a code pointer so that the kernel jumps to code in a user page, or reads a data structure that the user controls. Kemerlis, Polychronakis and Keromytis describe the attack and its defences in "ret2dir: Rethinking Kernel Isolation" (USENIX Security 2014).

The hardware answer was a pair of checks that use the user/supervisor bit the page tables already have:

- **SMEP** (supervisor mode execution prevention), bit 20 of `CR4` on x86, makes a supervisor-mode instruction fetch from a user page fault.
- **SMAP** (supervisor mode access prevention), bit 21 of `CR4`, makes supervisor-mode loads and stores to user pages fault. The kernel opens a short window with `stac` and closes it with `clac` around the few routines that copy from and to user memory on purpose.
- Arm has the same pair as **PXN** (privileged execute never, a page-table bit) and **PAN** (privileged access never, added in Armv8.1-A).

RISC-V S-mode already has both. S-mode may never execute from a page whose U bit is set, and it may load from or store to such a page only while [`sstatus.SUM`](/riscv-satp-tlb-and-page-faults#sum-mxr) is 1, which plays the role of `stac` and `clac`. M-mode has no page tables, so it had neither protection. Smepmp gives it both by reusing the one per-region mark M-mode does have, the L bit of each PMP entry, as an owner bit: after lockdown, L set means "this region belongs to M-mode" and L clear means "this region belongs to S-mode and U-mode". The deliberate path for M-mode to touch S or U memory is `mstatus.MPRV`, which makes M-mode's loads and stores be checked as if they ran in the mode held in `mstatus.MPP`.

| Feature | Who is restricted | Owner mark | Deliberate way through |
|---|---|---|---|
| SMEP | supervisor fetches | user bit of the page | none |
| PXN | privileged fetches | PXN bit of the page, set by the OS on user mappings | none |
| SMAP, PAN | supervisor loads and stores | user bit of the page (AP[1] on Arm) | `stac`/`clac`, writing PAN |
| U bit and SUM | S-mode | U bit of the page | `sstatus.SUM` |
| Smepmp MML | M-mode | L bit of the PMP entry | `mstatus.MPRV` |

> [!DEEPER] Going deeper
> The ret2dir paper is also a warning for Smepmp. SMEP, SMAP and PXN mark user pages by their user-space mapping, but Linux maps all physical memory a second time in the kernel's own address range, so a user page can also be reached through a kernel address that carries no user bit. The authors redirected kernel control flow to user data through that second mapping and bypassed all three features. The lesson carries over directly: an owner mark protects an address, and if the memory system lets a second address reach the same bytes, the second address needs its own rule. PMP judges physical addresses, so the analogous risk is two physical addresses that decode to the same DRAM cell, which [the chapter on aliasing attacks](/memory-aliasing-attacks-on-pmp) studies.

## mseccfg: three bits and their stickiness {#mseccfg}

Smepmp adds one machine-mode CSR, `mseccfg` (machine security configuration), at CSR number `0x747`. It is 64 bits wide; on RV32 the upper half is a second CSR, `mseccfgh` at `0x757`. Smepmp defines its three lowest bits, and other extensions use some higher ones.

- **MML**, bit 0, *machine mode lockdown*: changes what the L bit means (next section).
- **MMWP**, bit 1, *machine mode allowlist policy*: an M-mode access that matches no entry is denied instead of allowed.
- **RLB**, bit 2, *rule locking bypass*: locked entries may be edited.

Each bit has a one-way rule that firmware cannot undo, because each one protects against a later stage of software that might be compromised:

- MML and MMWP are **sticky**: once written with 1, they stay 1 until a PMP reset, and writes of 0 are ignored.
- RLB is sticky the other way: if RLB is 0 and any entry has L set, RLB stays 0 until reset and writes of 1 are ignored. "Any entry" includes entries whose address mode is OFF.

The specification leaves the reset value of `mseccfg` to the implementation and asks for 0 where backward compatibility matters. The Ibex core resets it to 0, and its PMP then behaves exactly like plain PMP until software writes `mseccfg`.

**Discovery.** Software cannot probe for Smepmp by setting a bit and reading it back, because the experiment cannot be undone: MML and MMWP would stay set and a cleared RLB might stay cleared. The specification therefore expects the boot ROM, which knows its hardware, to set MMWP or MML early. Later firmware reads `mseccfg` and learns from those bits that Smepmp is present and active. Reading `mseccfg` on a hart that has no such CSR raises an illegal-instruction exception, but the CSR's existence alone proves little, since the entropy-source extension Zkr also defines bits in it.

![Top: the low bits of mseccfg as boxes: bit 2 RLB, bit 1 MMWP, bit 0 MML, higher bits used by other extensions. Below, three small state diagrams. MML and MMWP: from 0 a write of 1 leads to 1, and from 1 only a PMP reset leads back to 0. RLB: 0 and 1 switch freely while no entry is locked; once RLB is 0 and some entry has L set, RLB is stuck at 0 until reset. From RLB = 1, a write of 0 while some entry is locked leads straight to that stuck state.](figures/mseccfg.svg)

*Figure 2. The three Smepmp bits of `mseccfg` and the only transitions each one allows.*

<Quiz id="q1" />

## MML: what the L bit means after lockdown {#mml}

With MML set, every PMP entry belongs to one side, and a small set of encodings is shared:

1. **L set: an M-mode-only rule.** R, W and X apply to M-mode, and S-mode and U-mode get nothing. The entry stays locked as before.
2. **L clear: an S/U-mode-only rule.** R, W and X apply to S-mode and U-mode, and M-mode gets nothing. Its L bit is clear, so M-mode can still reprogram it.
3. **Shared regions.** The encoding R = 0, W = 1, which plain PMP reserves, and the encoding with L, R, W and X all set now mean a region that both sides may use, with fixed rights given below.

Two more rules complete MML:

- **M-mode executes only from its own code.** An M-mode fetch succeeds only from an M-mode-only rule with X set or from a locked shared code region. A fetch from an S/U-only region, or from memory that no entry matches, fails with an instruction access fault, even when MMWP is 0.
- **No new executable M-mode memory.** A `pmpcfg` write that would create an executable M-mode-only rule or a locked shared code region is ignored, unless RLB is set. Only four encodings are refused this way: `1001`, `1010`, `1011` and `1101`, written as L, R, W, X.

Applied to the threat example, the buffer's entry has L clear, so after MML it is an S/U-only rule. The firmware's jump to 0x80200000 now raises an instruction access fault (cause 1), and its loads from the buffer raise load access faults (cause 5). The task's own use of the buffer is unchanged.

The rules are short enough to write as code, and the code produces the whole table, which is a better way to learn it than memorising sixteen rows. The function below takes the four bits of the matching entry, the MML bit and the mode, and returns the allowed accesses:

```python id="rights"
def rights(L, R, W, X, mml, mode):
    """Allowed accesses as a string over 'rwx'; None for a reserved value."""
    own = ('r' if R else '') + ('w' if W else '') + ('x' if X else '')
    if not mml:
        if W and not R:
            return None                    # R = 0, W = 1 is reserved
        return 'rwx' if mode == 'M' and not L else own
    shared = (W and not R) or (L and R and W and X)
    if not shared:                         # L = 1: M only; L = 0: S/U only
        return own if (mode == 'M') == bool(L) else ''
    if L and R:                            # 1111: read-only for both
        return 'r'
    if not L:                              # shared data, never executable
        return 'rw' if mode == 'M' or X else 'r'
    return ('rx' if X else 'x') if mode == 'M' else 'x'   # shared code
```

The full program loops over the 16 values of L, R, W and X, prints one line per value for MML = 0 and for MML = 1, and draws Figure 3 from the same results.

<details><summary>Full program</summary>

```python title="mml_table.py"
# The rules of the Smepmp specification, written as code, turned into the
# table of what M mode and U mode may do for each L R W X value of a PMP
# entry that matches the access. It also draws the MML = 1 table as a grid.

def rights(L, R, W, X, mml, mode):
    """Allowed accesses as a string over 'rwx'; None for a reserved value."""
    own = ('r' if R else '') + ('w' if W else '') + ('x' if X else '')
    if not mml:
        if W and not R:
            return None                    # R = 0, W = 1 is reserved
        return 'rwx' if mode == 'M' and not L else own
    shared = (W and not R) or (L and R and W and X)
    if not shared:                         # L = 1: M only; L = 0: S/U only
        return own if (mode == 'M') == bool(L) else ''
    if L and R:                            # 1111: read-only for both
        return 'r'
    if not L:                              # shared data, never executable
        return 'rw' if mode == 'M' or X else 'r'
    return ('rx' if X else 'x') if mode == 'M' else 'x'   # shared code


def cell(s):
    return ''.join(c if c in s else '-' for c in 'rwx')


TABLE = {}
for mml in (0, 1):
    for n in range(16):
        L, R, W, X = (n >> 3) & 1, (n >> 2) & 1, (n >> 1) & 1, n & 1
        m, u = (rights(L, R, W, X, mml, who) for who in 'MU')
        TABLE[mml, n] = (m, u)
        if m is None:
            print(f'MML={mml}  {n:04b}  reserved')
        else:
            print(f'MML={mml}  {n:04b}  M {cell(m)}  U {cell(u)}')


# ---- the MML = 1 table as an SVG grid (figures/mml-grid.svg)
def who(n, m, u):
    if m and u:
        return 'shared, read-only' if n == 15 else (
            'shared code' if n >> 3 else 'shared data')
    return 'M only' if m else 'S/U only' if u else 'nobody'


W_, ROW, TOP = 520, 25, 74
H = TOP + 16 * ROW + 16
out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W_} {H}" '
       'font-family="Helvetica, Arial, sans-serif" font-size="16">',
       '<title>What M mode and S/U mode may do under MML</title>',
       '<desc>A grid with one row per value of the bits L, R, W and X of the '
       'matching PMP entry, from 0000 to 1111. Six columns show whether M mode '
       'and S or U mode may read, write and execute; allowed cells are green '
       'and show the letter, denied cells are grey and show a dash. The last '
       'column says who may use the region: S/U only, M only, shared data, '
       'shared code, shared read-only or nobody.</desc>',
       f'<rect x="0" y="0" width="{W_}" height="{H}" fill="#ffffff"/>']
COLS = [(78, 'M', 'r'), (114, 'M', 'w'), (150, 'M', 'x'),
        (198, 'U', 'r'), (234, 'U', 'w'), (270, 'U', 'x')]
shapes, texts = [], []
for n in range(16):
    y = TOP + n * ROW
    m, u = TABLE[1, n]
    if n % 2 == 0:
        shapes.append(f'<rect x="8" y="{y}" width="{W_ - 16}" height="{ROW}" fill="#f4f6f8"/>')
    texts.append(f'<text x="16" y="{y + 18}">{n:04b}</text>')
    for x, mode, c in COLS:
        ok = c in (m if mode == 'M' else u)
        shapes.append(f'<rect x="{x}" y="{y + 2}" width="32" height="{ROW - 4}" rx="3" '
                      f'fill="{"#bfe3c6" if ok else "#e3e5e8"}"/>')
        texts.append(f'<text x="{x + 16}" y="{y + 18}" text-anchor="middle">{c if ok else "–"}</text>')
    texts.append(f'<text x="318" y="{y + 18}">{who(n, m, u)}</text>')
texts += ['<text x="16" y="28" font-weight="bold">LRWX</text>',
          '<text x="132" y="28" text-anchor="middle" font-weight="bold">M mode</text>',
          '<text x="252" y="28" text-anchor="middle" font-weight="bold">S/U mode</text>',
          '<text x="318" y="28" font-weight="bold">who may use it</text>']
for x, mode, c in COLS:
    texts.append(f'<text x="{x + 16}" y="56" text-anchor="middle">{c}</text>')
shapes.append(f'<line x1="8" y1="{TOP + 8 * ROW}" x2="{W_ - 8}" y2="{TOP + 8 * ROW}" '
              'stroke="#556070" stroke-width="2"/>')
out += shapes + texts + ['</svg>']
with open('mml-grid.svg', 'w') as f:
    f.write('\n'.join(out) + '\n')
```

</details>

![A grid of 16 rows, one per value of L, R, W and X from 0000 to 1111, and six columns: M mode read, write, execute and S/U mode read, write, execute. Rows 0000 to 0111 have L clear: S/U mode gets exactly the R, W and X bits and M mode gets nothing, except 0010 and 0011, where M mode may read and write and S/U mode may read (0010) or read and write (0011). Rows 1000 to 1111 have L set: M mode gets the R, W and X bits and S/U mode gets nothing, except 1010 (both may execute), 1011 (M may read and execute, S/U may execute) and 1111 (both may only read). 0000 and 1000 allow nobody anything.](figures/mml-grid.svg)

*Figure 3. Who may do what under MML, for each value of the matching entry's L, R, W and X. The line separates L clear from L set.*

Reading the grid gives a few facts worth remembering. Seven encodings give M-mode nothing, six give S/U-mode nothing, and two, `0000` and `1000`, give nobody anything. M-mode may execute under exactly four encodings, the same four that the second rule refuses to create without RLB, and all four are locked. No encoding lets M-mode execute memory that any mode may write: the encodings that give M-mode X give nobody W. Once RLB is clear, M-mode cannot add addresses to the memory it may execute before reset. At any moment, the entry that decides an address M-mode can execute gives nobody write access, so the hart enforces a write-xor-execute rule on each access. Over time it does not: M-mode may still place an L-clear entry with a lower index over its own code, write through it, then switch that entry off and run what it wrote. Code that must never change therefore belongs in ROM, or in RAM that no lower-numbered entry can be made to cover.

<Quiz id="q2" />

<Quiz id="q3" />

### Shared regions {#shared}

Firmware and the kernel often need to share memory: a buffer that passes SBI call arguments, a log that firmware writes and the kernel reads, a routine both may call. Under MML every such region needs one of five shared encodings, and the meaning of the X bit changes inside them, which is the subtle part.

- `0010`, **shared data**: M-mode may read and write, S/U-mode may only read. A log or status block that firmware fills.
- `0011`, **shared data**: both may read and write. A mailbox for request arguments. Here X does not mean execute; it means "S/U-mode may also write". Neither side may execute shared data.
- `1010`, **locked shared code**: both may execute and neither may read or write. Code that both sides call, such as a common library in ROM.
- `1011`, **locked shared code**: both may execute, and M-mode may also read. Here X means "M-mode may also read".
- `1111`, **locked shared read-only data**: both may read, nobody may write or execute. Constants both sides need, such as a device description.

The two data encodings have L clear, so M-mode can still change or remove them later. The three code and constant encodings have L set and are locked, which keeps shared code from changing under either side.

![Five rows, one per shared encoding, with M-mode's rights on the left, the region's bits and name in the middle and S/U-mode's rights on the right. 0010 shared data: M reads and writes, S/U reads. 0011 shared data: both read and write. 1010 locked shared code: both execute. 1011 locked shared code: M reads and executes, S/U executes. 1111 locked read-only data: both read. A note says that X in 0011 lets S/U-mode also write, and X in 1011 lets M-mode also read.](figures/shared.svg)

*Figure 4. The five shared-region encodings. Inside them, the X bit changes meaning.*

<Quiz id="q4" />

## MMWP: an allow list for M-mode {#mmwp}

PMP's default for an access that matches no entry treats the modes differently. For S-mode and U-mode the access fails whenever the hart implements any entry, so their view of memory is an allow list. For M-mode the access succeeds, so firmware sees all memory that is not covered explicitly. MML already removes one part of that default, since M-mode may not fetch from unmatched memory. MMWP removes the rest: with MMWP set, every M-mode access that matches no entry fails, whether a fetch, a load or a store.

MMWP is useful without MML. A boot ROM that sets only MMWP keeps the plain meaning of L, in which locked entries bind M-mode, but anything it did not list becomes unreachable to it. A stray pointer into an unlisted range, such as RAM the ROM has no reason to use, then faults instead of reading or overwriting whatever is there.

The cost is that the boot code must list everything it needs before it sets the bit: its code, stack and data, the MMIO pages of the UART and timer, and the device that resets or powers off the board. If one is missing, the next access to it faults, and if the trap handler's own code or stack is missing, the handler faults too and the hart traps forever.

<Quiz id="q5" />

## RLB: a bypass for boot time {#rlb}

Locked entries are meant to stay fixed until reset, yet boot code sometimes needs to change them, for example when a first stage hands memory to the next stage. RLB makes that possible. While RLB is 1:

- locked entries, and the `pmpaddr` registers they protect, can be rewritten;
- under MML, executable M-mode-only rules and locked shared code regions can be added.

The setting rule from the [`mseccfg` section](#mseccfg) decides when RLB is available: it can be set to 1 only while no entry has L set. A boot ROM that wants it must set it first, before it locks anything. RLB can be cleared at any time, and once it is cleared with any entry locked, it cannot come back.

The specification describes RLB as a debugging aid or a temporary boot-time workaround and asks for it to be cleared soon after boot; an implementation may also hard-wire it to 0. While RLB is set, a lock means nothing: any M-mode code, including a buggy handler steered by an attacker, can rewrite every locked rule, add executable M-mode memory and remove the protection that MML and MMWP were set to give.

<Quiz id="q6" />

## Turning it on: the boot order {#boot-order}

The hart starts with every PMP entry OFF and, on Ibex and on QEMU (as the run below shows), `mseccfg` at 0. Boot code that wants lockdown has to follow an order, because each bit, once set, constrains the next step.

1. **Set RLB, if a later stage will need it.** It has to happen before any entry is locked.
2. **Write the entries**, each `pmpaddr` before its `pmpcfg` byte, since a locked entry's address can no longer change. M-mode's code region must be an L-set entry with X set, and with MML still clear that write is accepted.
3. **Set MMWP**, after the entries cover everything M-mode touches.
4. **Set MML.** From the next instruction on, M-mode can execute only from its locked executable entries, so the code region and the trap handler must already be covered.
5. **Clear RLB**, if it was set, before running anything less trusted.
6. **Enter the next stage** with `mret`.

Reversing steps 2 and 4 is the classic mistake. If MML is set first, the very next fetch matches no M-mode executable rule and faults, the trap handler's first fetch faults in the same way, and the hart loops on instruction access faults. Even code that survived would find the executable rule refused unless RLB were set.

![Seven rows from reset to the next stage, each with the step and the value of mseccfg after it: reset, every entry OFF, 0; set RLB before any lock, 4; write the entries with an L and X entry for M-mode code, 4; set MMWP, 6; set MML, 7; clear RLB, 3; mret to the next stage, 3. The rows from setting RLB to setting MML are shaded, because in that window locked entries may still change.](figures/boot-order.svg)

*Figure 5. The boot order and the value of `mseccfg` after each step, with MML as bit 0, MMWP as bit 1 and RLB as bit 2.*

## Watching Smepmp decide on QEMU {#qemu-run}

QEMU's RISC-V CPUs implement Smepmp when the property `smepmp=true` is given, so the rules can be checked on its virt machine. The program below runs in M-mode with no firmware. It uses three entries: entry 0 covers a 4 KiB test page T, which holds one `ecall` instruction and a data doubleword; entry 1 covers a 4 KiB page of U-mode code, with X only; entry 2 covers the 64 KiB program image as a locked, readable and executable entry, so M-mode can still run its own code after MML.

For each of the 16 values of L, R, W and X written into entry 0, the program makes six attempts: M-mode and U-mode each read the doubleword in T, write it, and jump to T's `ecall`. Each attempt enters its mode with `mret`; a successful attempt ends with an `ecall` and a failed one with an access fault, and both bring the hart back to the M-mode trap handler, which records which happened. The heart of the program sets RLB, writes the entries and sets MML, which is the boot order without MMWP, with one table printed before MML and one after. MMWP comes last so that the tables show MML on its own.

```asm id="boot"
        .equ FIXED, 0x9d1c00            # entry 2: L NAPOT X R; entry 1: NAPOT X
        li   t0, RLB                    # RLB first: no entry is locked yet
        csrs MSECCFG, t0
        la   t0, tpage                  # entries: T, the U page, the image
        srli t0, t0, 2
        ori  t0, t0, 0x1ff              # NAPOT, 4 KiB
        csrw pmpaddr0, t0
        la   t0, upage
        srli t0, t0, 2
        ori  t0, t0, 0x1ff
        csrw pmpaddr1, t0
        li   t0, (IMAGE >> 2) | 0x1fff  # NAPOT, 64 KiB
        csrw pmpaddr2, t0
        li   t0, FIXED                  # entry 0 OFF for now
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        report m_jump, 3, upage, 0
        li   s0, 0
        call table                      # the 16 encodings with MML = 0
        li   t0, MML                    # MML: M mode loses L = 0 entries
        csrs MSECCFG, t0
        report m_jump, 3, upage, 0
        li   s0, 1
        call table                      # the 16 encodings with MML = 1
```

RLB stays set during both tables so that entry 0 can be rewritten with every encoding, the locked and executable ones included. The `report` lines make M-mode jump to the first instruction of the U page, which is an `ecall`. The first lines of the output:

```text id="out-boot"
at reset:           mseccfg = 0
after setting RLB:  mseccfg = 4
M jumps into the U page:     ok
after setting MML:  mseccfg = 5
M jumps into the U page:     mcause 1
```

This is the threat of Figure 1 in two lines. Before MML, M-mode ran the U page's code because the page's entry has L clear. After MML, the same jump raises an instruction access fault, cause 1. The table printed after MML, one line per encoding with `r`, `w` and `x` for each allowed attempt:

```text id="out-mml1"
MML=1  0000  M ---  U ---
MML=1  0001  M ---  U --x
MML=1  0010  M rw-  U r--
MML=1  0011  M rw-  U rw-
MML=1  0100  M ---  U r--
MML=1  0101  M ---  U r-x
MML=1  0110  M ---  U rw-
MML=1  0111  M ---  U rwx
MML=1  1000  M ---  U ---
MML=1  1001  M --x  U ---
MML=1  1010  M --x  U --x
MML=1  1011  M r-x  U --x
MML=1  1100  M r--  U ---
MML=1  1101  M r-x  U ---
MML=1  1110  M rw-  U ---
MML=1  1111  M r--  U r--
```

Every line equals the line the rules function prints for MML = 1, so QEMU agrees with the specification on all 96 attempts. The table before MML agrees with plain PMP on the twelve encodings that plain PMP defines. For the four reserved ones, with R = 0 and W = 1, QEMU keeps the written value and applies the bits literally, so U-mode may write a page it cannot read. Another hart may do something else; software must avoid reserved encodings.

The program then gives entry 0 the S/U-only encoding `0100`, clears RLB, tries to undo the sticky bits, tries to add each of the 16 encodings to a free entry, tries to rewrite the locked image entry, and finally covers the UART and the power-off device with M-only read-write entries before it sets MMWP. The core of that part:

```asm id="lockdown"
        li   t0, RLB                    # clear RLB: locked means locked
        csrc MSECCFG, t0
        li   t0, RLB                    # try to set it again
        csrs MSECCFG, t0
        li   t0, MML                    # try to clear MML
        csrc MSECCFG, t0
        li   t0, MMWP                   # MMWP: no match means no access
        csrs MSECCFG, t0
```

Its output:

```text id="out-lockdown"
M load, S/U-only page:       mcause 5
same load, MPRV=1 and MPP=U: ok
after clearing RLB: mseccfg = 1
setting RLB again:  mseccfg = 1
clearing MML:       mseccfg = 1
new entries refused: 1001 1010 1011 1101
locked entry 2 after rewriting: pmpcfg byte 0x9d, pmpaddr2 unchanged
M load, no entry matches:    ok
M jump, no entry matches:    mcause 1
after setting MMWP: mseccfg = 3
M load, no entry matches:    mcause 5
```

Line by line:

- **M load, S/U-only page**: a plain M-mode load from a region with L clear fails with a load access fault, cause 5. This is SMAP for M-mode.
- **MPRV=1 and MPP=U**: the same load, made with U-mode's rights through `mstatus.MPRV`, succeeds. This is the deliberate path, the counterpart of `stac`.
- **clearing RLB, setting it again, clearing MML**: RLB clears; entry 2 is locked, so RLB cannot be set again; MML cannot be cleared. `mseccfg` stays 1.
- **new entries refused**: of the 16 encodings written to a free entry, exactly the four that create executable M-mode memory are ignored.
- **locked entry 2**: the attempts to change its configuration byte and its address leave both as they were.
- **no entry matches**: with MML alone, an M-mode load from unlisted RAM still works and a jump there faults. After MMWP, the load faults too.

<details><summary>Full program</summary>

```asm title="smepmp.S"
# Smepmp on QEMU's virt machine, run in M mode with no firmware.
# Entry 0 covers the test page T, entry 1 the U-mode code page, entry 2
# the whole 64 KiB program image, locked R+X so that M mode can still run
# its own code once MML is set. For each L R W X value of entry 0, M mode
# and U mode each try to read, write and execute T, and a line shows
# what was allowed. Later steps clear RLB, test which pmpcfg writes are
# still accepted, and turn on MMWP.
        .equ UART, 0x10000000
        .equ FINISHER, 0x100000         # QEMU's power-off device
        .equ IMAGE, 0x80000000          # the program: 64 KiB from here
        .equ SPARE, 0x80100000          # RAM that no entry covers
        .equ MSECCFG, 0x747
        .equ MML, 1                     # mseccfg bit 0
        .equ MMWP, 2                    # mseccfg bit 1
        .equ RLB, 4                     # mseccfg bit 2
        .equ MPRV, 1 << 17              # mstatus.MPRV
        .equ FIXED, 0x9d1c00            # entry 2: L NAPOT X R; entry 1: NAPOT X

        .macro probe mode, code, ch     # print ch if the access works, else -
        la   a0, tdata
        li   a1, \mode                  # 3 = M, 0 = U
        la   a2, \code
        call try
        li   a1, '-'
        beqz a0, 9f
        li   a1, \ch
9:      call putc
        .endm

        .macro report label, mode, code, addr
        la   a3, \label
        li   a0, \addr
        li   a1, \mode
        la   a2, \code
        call show
        .endm

        .option norvc
        .section .text.init
        .globl _start
_start:                                 # M mode, mseccfg and PMP at reset
        la   t0, back
        csrw mtvec, t0
        la   a0, m_reset
        call status
        li   t0, RLB                    # RLB first: no entry is locked yet
        csrs MSECCFG, t0
        la   a0, m_rlb
        call status
        la   t0, tpage                  # entries: T, the U page, the image
        srli t0, t0, 2
        ori  t0, t0, 0x1ff              # NAPOT, 4 KiB
        csrw pmpaddr0, t0
        la   t0, upage
        srli t0, t0, 2
        ori  t0, t0, 0x1ff
        csrw pmpaddr1, t0
        li   t0, (IMAGE >> 2) | 0x1fff  # NAPOT, 64 KiB
        csrw pmpaddr2, t0
        li   t0, FIXED                  # entry 0 OFF for now
        csrw pmpcfg0, t0
        sfence.vma zero, zero
        report m_jump, 3, upage, 0
        li   s0, 0
        call table                      # the 16 encodings with MML = 0
        li   t0, MML                    # MML: M mode loses L = 0 entries
        csrs MSECCFG, t0
        la   a0, m_mml
        call status
        report m_jump, 3, upage, 0
        li   s0, 1
        call table                      # the 16 encodings with MML = 1

        li   a1, 0                      # entry 0: L = 0, R: an S/U-only page
        li   a2, 0x19
        call setcfg
        la   a3, m_mload
        la   a0, tdata
        li   a1, 3
        la   a2, m_read
        call show
        la   a3, m_mprv
        la   a0, tdata
        li   a1, 3
        la   a2, m_mprv_read
        call show

        li   t0, RLB                    # clear RLB: locked means locked
        csrc MSECCFG, t0
        la   a0, m_clrrlb
        call status
        li   t0, RLB                    # try to set it again
        csrs MSECCFG, t0
        la   a0, m_setrlb
        call status
        li   t0, MML                    # try to clear MML
        csrc MSECCFG, t0
        la   a0, m_clrmml
        call status

        la   a0, m_ign                  # which new entries does the hart refuse?
        call puts
        li   s5, 0                      # LRWX
        li   s4, 3                      # first free entry
1:      mv   a0, s5
        call cfgbyte
        mv   s7, a0
        mv   a1, s4
        mv   a2, s7
        call setcfg
        beq  a0, s7, 2f
        li   a1, ' '                    # refused: print its L R W X
        call putc
        mv   a0, s5
        call putbits
        j    3f
2:      srli t0, s5, 3                  # accepted: a locked entry stays,
        beqz t0, 4f                     # so the next test uses a new one
        addi s4, s4, 1
        j    3f
4:      mv   a1, s4
        li   a2, 0
        call setcfg
3:      addi s5, s5, 1
        li   t0, 16
        blt  s5, t0, 1b
        call newline

        li   a1, 2                      # rewrite the locked image entry
        li   a2, 0x9f
        call setcfg
        mv   s6, a0
        csrw pmpaddr2, zero
        la   a0, m_lock2
        call puts
        mv   a1, s6
        call puthex
        csrr t0, pmpaddr2
        li   t1, (IMAGE >> 2) | 0x1fff
        la   a0, m_same
        beq  t0, t1, 5f
        la   a0, m_moved
5:      call puts
        call newline

        li   t0, (UART >> 2) | 0x1ff    # M-only R+W entries for the UART
        csrw pmpaddr12, t0              # and the power-off device
        li   t0, (FINISHER >> 2) | 0x1ff
        csrw pmpaddr13, t0
        li   a1, 12
        li   a2, 0x9b
        call setcfg
        li   a1, 13
        li   a2, 0x9b
        call setcfg
        report m_free_ld, 3, m_read, SPARE
        report m_free_x, 3, spare_jump, SPARE
        li   t0, MMWP                   # MMWP: no match means no access
        csrs MSECCFG, t0
        la   a0, m_mmwp
        call status
        report m_free_ld, 3, m_read, SPARE
        j    pass

table:                                  # one line per LRWX = 0000 .. 1111
        mv   s11, ra
        li   s5, 0
row:    li   a1, 0                      # entry 0 OFF, then the row's byte
        li   a2, 0
        call setcfg
        mv   a0, s5
        call cfgbyte
        mv   s7, a0
        li   a1, 0
        mv   a2, s7
        call setcfg
        mv   s6, a0
        la   a0, m_row
        call puts
        addi a1, s0, '0'
        call putc
        li   a1, ' '
        call putc
        call putc
        mv   a0, s5
        call putbits
        beq  s6, s7, 2f
        la   a0, m_kept                 # the hart kept the old value
        call puts
        j    3f
2:      la   a0, m_m
        call puts
        probe 3, m_read, 'r'
        probe 3, m_write, 'w'
        probe 3, tpage, 'x'
        la   a0, m_u
        call puts
        probe 0, u_read, 'r'
        probe 0, u_write, 'w'
        probe 0, tpage, 'x'
3:      call newline
        addi s5, s5, 1
        li   t0, 16
        blt  s5, t0, row
        mv   ra, s11
        ret

cfgbyte:                                # a0 = LRWX as 4 bits -> pmpcfg byte
        srli t0, a0, 3                  # L to bit 7
        slli t1, t0, 7
        ori  t1, t1, 0x18               # A = NAPOT
        srli t0, a0, 2
        andi t0, t0, 1                  # R to bit 0
        or   t1, t1, t0
        srli t0, a0, 1
        andi t0, t0, 1
        slli t0, t0, 1                  # W to bit 1
        or   t1, t1, t0
        andi t0, a0, 1
        slli t0, t0, 2                  # X to bit 2
        or   a0, t1, t0
        ret

setcfg:                                 # entry a1 (0..15) := byte a2; a0 = byte read back
        slli t2, a1, 3
        andi t2, t2, 63                 # 8 * (entry mod 8)
        li   t3, 0xff
        sll  t3, t3, t2
        not  t3, t3
        sll  t4, a2, t2
        li   t5, 8
        bge  a1, t5, 1f
        csrr t0, pmpcfg0
        and  t0, t0, t3
        or   t0, t0, t4
        csrw pmpcfg0, t0
        csrr t0, pmpcfg0
        j    2f
1:      csrr t0, pmpcfg2
        and  t0, t0, t3
        or   t0, t0, t4
        csrw pmpcfg2, t0
        csrr t0, pmpcfg2
2:      srl  a0, t0, t2
        andi a0, a0, 0xff
        sfence.vma zero, zero
        ret

try:                                    # a0 address, a1 mode, a2 start; a0 = 1 if allowed
        mv   s1, ra
        li   t0, 3 << 11
        csrc mstatus, t0
        slli t0, a1, 11
        csrs mstatus, t0                # MPP = the mode to try
        csrw mepc, a2
        mret
        .balign 4
back:   li   t0, MPRV                   # trap handler, M mode
        csrc mstatus, t0
        csrr s3, mcause
        li   a0, 1
        li   t0, 8                      # ecall from U: the access worked
        beq  s3, t0, 1f
        li   t0, 11                     # ecall from M: the access worked
        beq  s3, t0, 1f
        li   a0, 0                      # anything else: an access fault
1:      mv   ra, s1
        ret

show:                                   # a3 label; then try and print ok or the cause
        mv   s10, ra
        mv   s9, a0
        mv   a0, a3
        call puts
        mv   a0, s9
        call try
        bnez a0, 1f
        la   a0, m_fault
        call puts
        mv   a1, s3
        call puthex
        j    2f
1:      la   a0, m_ok
        call puts
2:      call newline
        mv   ra, s10
        ret

status:                                 # print the label at a0 and mseccfg
        mv   s10, ra
        call puts
        csrr a1, MSECCFG
        call puthex
        call newline
        mv   ra, s10
        ret

m_read:                                 # M-mode routines (in the image)
        ld   t0, 0(a0)
        ecall
m_write:
        sd   zero, 0(a0)
        ecall
m_mprv_read:                            # a load made with U-mode rights
        li   t0, 3 << 11
        csrc mstatus, t0                # MPP = U
        li   t0, MPRV
        csrs mstatus, t0
        ld   t0, 0(a0)
        li   t1, MPRV
        csrc mstatus, t1
        ecall
spare_jump:
        jr   a0

putc:                                   # print the character in a1
        li   t0, UART
        sb   a1, 0(t0)
        ret

putbits:                                # print the low 4 bits of a0
        li   t0, UART
        li   t2, 3
1:      srl  t1, a0, t2
        andi t1, t1, 1
        addi t1, t1, '0'
        sb   t1, 0(t0)
        addi t2, t2, -1
        bgez t2, 1b
        ret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

puthex:                                 # print a1 in hex, no leading zeros
        li   t0, UART
        li   t2, 60
        li   t3, 0
3:      srl  t1, a1, t2
        andi t1, t1, 15
        bnez t1, 4f
        bnez t3, 4f
        bnez t2, 6f
4:      li   t3, 1
        li   t4, 10
        blt  t1, t4, 5f
        addi t1, t1, 'a' - '0' - 10
5:      addi t1, t1, '0'
        sb   t1, 0(t0)
6:      addi t2, t2, -4
        bgez t2, 3b
        ret

newline:
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        ret

        .balign 4096
tpage:  ecall                           # T: executing it runs one ecall
        .word 0
tdata:  .dword 0                        # T + 8: the doubleword reads and writes use
        .balign 4096
upage:  ecall                           # the U-mode code page
u_read: ld   t0, 0(a0)
        ecall
u_write:
        sd   zero, 0(a0)
        ecall
        .balign 4096

        .include "exit.S"

        .section .rodata
m_reset:  .asciz "at reset:           mseccfg = "
m_rlb:    .asciz "after setting RLB:  mseccfg = "
m_mml:    .asciz "after setting MML:  mseccfg = "
m_clrrlb: .asciz "after clearing RLB: mseccfg = "
m_setrlb: .asciz "setting RLB again:  mseccfg = "
m_clrmml: .asciz "clearing MML:       mseccfg = "
m_mmwp:   .asciz "after setting MMWP: mseccfg = "
m_jump:   .asciz "M jumps into the U page:     "
m_mload:  .asciz "M load, S/U-only page:       "
m_mprv:   .asciz "same load, MPRV=1 and MPP=U: "
m_free_ld: .asciz "M load, no entry matches:    "
m_free_x: .asciz "M jump, no entry matches:    "
m_ign:    .asciz "new entries refused:"
m_lock2:  .asciz "locked entry 2 after rewriting: pmpcfg byte 0x"
m_same:   .asciz ", pmpaddr2 unchanged"
m_moved:  .asciz ", pmpaddr2 changed"
m_row:    .asciz "MML="
m_m:      .asciz "  M "
m_u:      .asciz "  U "
m_kept:   .asciz "  write ignored, entry stays OFF"
m_ok:     .asciz "ok"
m_fault:  .asciz "mcause "
```

The included `exit.S` powers the virt machine off through its test device, so QEMU exits when the program ends. The table printed before MML:

```text id="out-mml0"
MML=0  0000  M rwx  U ---
MML=0  0001  M rwx  U --x
MML=0  0010  M rwx  U -w-
MML=0  0011  M rwx  U -wx
MML=0  0100  M rwx  U r--
MML=0  0101  M rwx  U r-x
MML=0  0110  M rwx  U rw-
MML=0  0111  M rwx  U rwx
MML=0  1000  M ---  U ---
MML=0  1001  M --x  U --x
MML=0  1010  M -w-  U -w-
MML=0  1011  M -wx  U -wx
MML=0  1100  M r--  U r--
MML=0  1101  M r-x  U r-x
MML=0  1110  M rw-  U rw-
MML=0  1111  M rwx  U rwx
```

</details>

## A boot ROM configuration in the style of OpenTitan {#opentitan}

OpenTitan, an open-source silicon root of trust, documents the PMP configuration its boot ROM installs before any C code runs. It uses Smepmp's MMWP and RLB and leaves MML off. Its entries, in priority order:

| Entry | Region | Mode | L R W X |
|---|---|---|---|
| 1 | ROM code (bottom from entry 0) | TOR | `1101` |
| 2 | rest of the ROM | TOR | `1100` |
| 5 | embedded flash | NAPOT | `1100` |
| 11 | MMIO, including retention RAM | TOR | `1110` |
| 14 | stack guard, 4 bytes | NA4 | `1000` |
| 15 | RAM | NAPOT | `1110` |

Every entry the ROM writes has L set, because with MML clear only locked entries bind M-mode. MMWP makes everything else unreachable. The flash entry covers the next stage, ROM_EXT, and is readable but not executable, so the ROM can hash ROM_EXT and check its signature but cannot run it. Only after the signature check succeeds does the ROM add entry 4, which makes ROM_EXT's code region executable. The stack guard is a locked entry with no rights over 4 bytes at the end of the stack. Entry 14 comes before the RAM entry 15, so it decides those bytes, and a stack overflow that reaches them faults instead of silently corrupting the memory beyond. RLB stays set because the ROM must not lock the layout permanently: when ROM_EXT hands over to the next stage, it takes the ROM's entries back, and with MMWP still on, the ROM becomes unreachable.

**Problem.** Suppose this ROM also set MML before it jumped to ROM_EXT, keeping the six entries. Which rights change for M-mode and for U-mode, and what has to be true of entry 4?

> [!SOLUTION] Show solution
>
> 1. The ROM's encodings are `1101`, `1100`, `1110` and `1000`. All four have L set and are not shared encodings, so under MML they are M-mode-only rules whose R, W and X apply to M-mode. M-mode keeps exactly the rights it had: read and execute on ROM code, read on the rest of the ROM and on flash, read and write on MMIO and RAM, nothing on the stack guard.
> 2. Under MML = 0 a locked entry binds every mode with the same bits, so U-mode code, if any ran, could read the ROM and write RAM and MMIO through these entries. Under MML, U-mode gets nothing from them, since they are M-mode-only.
> 3. Entry 4, ROM_EXT's code, is an executable M-mode-only rule (`1101`). Under MML such a rule can be added only while RLB is 1. The ROM keeps RLB, so the step still works; if RLB had been cleared, the write would be ignored and ROM_EXT could never run.
> 4. Any code M-mode runs must lie in entry 1 or entry 4, the two M-executable rules. A jump anywhere else, into RAM for example, faults with cause 1, because RAM's entry `1110` has no X.

## What Smepmp does not stop, and what it costs {#limits}

Smepmp stops a specific class of attacks: M-mode code that is tricked into executing memory S-mode or U-mode controls, or into reading and writing it by accident. With MMWP, it also stops M-mode accesses to anything the boot code did not list. With RLB cleared, it fixes the locked rules and the set of M-executable memory until reset. It is a defence against confused deputies, and its evaluation is the kind the QEMU run performs: every encoding and every access type checked against the specification's rules, plus a review of the boot order.

It does not stop:

- **A fully compromised M-mode.** Code running in M-mode can reprogram every entry whose L bit is clear. It cannot add new addresses to the memory it may execute, but if its code lives in RAM it can change that code through a temporary higher-priority L-clear entry, and it can give itself read and write access to S/U memory with a new M-mode-only rule, or simply use MPRV.
- **Bugs on the deliberate path.** Firmware that copies a kernel buffer with MPRV set can still be steered by a bad length or pointer, exactly as `copy_from_user` bugs survive SMAP.
- **Code reuse inside M-mode's own code** and data-only attacks on M-mode's own data, which [the memory-safety part of this course](/code-reuse-attacks-and-their-defences) treats.
- **Other bus masters.** PMP checks the hart's own accesses; a DMA engine is checked by an IOPMP or an IOMMU, if at all ([DMA attacks and IOMMUs](/dma-attacks-and-iommus)).
- **Aliases and faults.** Two physical addresses for one DRAM cell defeat any address-based rule, and a glitch that flips a configuration bit or skips the `csrs` that sets MML changes the policy without any software write ([faults against PMP](/faults-against-pmp-and-isolation)).

The cost at run time is small. Smepmp reads the same entry bits and changes only the decision logic, so it needs no extra entries or instructions in normal execution, and Ibex includes it whenever it includes PMP. The real costs lie elsewhere. MMWP needs an entry for every region M-mode touches, including MMIO, and shared regions need entries of their own, so a system with 16 entries can run short; the [next chapter](/pmp-in-practice-reconfiguration-and-limits) counts entry budgets. Firmware that accesses kernel memory must do it through MPRV, which costs a few CSR instructions per copy, and the boot code must follow the order of Figure 5 exactly.

## Exercise: one more line for the QEMU run {#exercise}

Add a probe after the lockdown part of the program: with MMWP and MML set and RLB clear, M-mode writes 0 to the doubleword in T, whose entry still holds `0100`. Predict the result before you read the solution, then predict what changes if the program first rewrites entry 0 as `0011`.

> [!SOLUTION] Show solution
>
> 1. Entry 0 matches T and has L clear, so under MML it is an S/U-only rule. M-mode gets no rights from it, and the store raises a store access fault, cause 7. MMWP plays no part, because an entry matches.
> 2. Entry 0 has L clear, so M-mode may rewrite it even with RLB clear, and `0011` is not one of the four refused encodings. The write is accepted.
> 3. `0011` is shared data with read and write for both sides, so the same store now succeeds. M-mode still cannot execute T: a jump there would fault with cause 1.

<Quiz id="q7" />

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, the Smepmp chapter ("PMP Enhancements for memory access and execution prevention in Machine mode", version 1.0) and the `mseccfg` and PMP sections.
- V. P. Kemerlis, M. Polychronakis and A. D. Keromytis, "ret2dir: Rethinking Kernel Isolation", USENIX Security Symposium, 2014.
- Intel Software Developer's Manual, the system programming volume: control register `CR4` (SMEP, SMAP), and the instruction reference for `stac` and `clac`.
- Arm Architecture Reference Manual for A-profile architecture: PXN and PAN.
- lowRISC, Ibex documentation, "Physical Memory Protection (PMP)".
- OpenTitan documentation, "ROM ePMP Configuration" (memory protection in the ROM).
