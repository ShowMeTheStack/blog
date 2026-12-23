---
title: "Lab: A PMP Model in Python, Checked Against QEMU"
slug: "lab-pmp-model-and-qemu"
date: "2026-12-23"
updated: "2026-12-23"
description: "A lab that writes the RISC-V PMP matching rules as a small Python model, generates a configuration and eighteen probe accesses from it, runs the same configuration in a bare-metal RV32 program on QEMU, and compares the two line by line, including a second run with a 4 KiB grain and a planted model bug."
tags: [hardware-security, risc-v, pmp, golden-model, qemu, bare-metal, memory-isolation, lab]
series: "Hardware Security"
series_order: 32
teaches: [hws-lab-pmp-golden-model, hws-pmp-model-vs-qemu-crosscheck, hws-pmp-probe-harness]
mentions: [hws-pmp-partial-match-rule, hws-mml-rules, mcause-scause-codes, mepc-mtval]
prerequisites: [pmp-in-practice-reconfiguration-and-limits, riscv-bare-metal-labs-2]
merged_from: []
---

The PMP chapters so far stated the rules: the lowest-numbered matching entry decides, an access that only partly fits an entry fails, a locked entry binds machine mode, and a coarse grain changes what the address registers mean. Rules written in prose are easy to misread, and a misreading in the code that programs the PMP becomes a hole in the protection it was meant to give. This lab turns the rules into code twice. A Python model states them in about thirty lines and predicts the outcome of eighteen accesses. A bare-metal RV32 program loads the same configuration into a hart emulated by QEMU, performs the same eighteen accesses from user mode and machine mode, and prints what happened. The two answers are compared line by line, first on a hart with a 4-byte grain and then on one with a 4 KiB grain.

**Prerequisites:** the PMP encodings from [the RISC-V PMP chapter](/riscv-pmp), the security rules ([priority and partial matches](/pmp-as-a-security-boundary#rules), [locking](/pmp-as-a-security-boundary#lock), [grain](/pmp-as-a-security-boundary#grain)) from the previous chapters of this part, and the bare-metal harness, the `mret` switch into a lower mode and the trap handler from [Bare-Metal Labs II](/riscv-bare-metal-labs-2#lab-pmp). Trap causes and `mtval` are explained in [the trap causes chapter](/riscv-trap-causes#cause-codes).

## What the lab builds {#plan}

A **golden model** is a program, written independently of the hardware, that states what the hardware should do for every input. It is "golden" only in the sense that the test compares against it; when the two disagree, either side may be wrong, and finding out which is the point of the exercise. For PMP the model is small, because PMP is small: an input is an address, an access size, an access type (read, write or fetch) and a privilege mode, and the output is allow or deny.

The lab has four pieces, and one file is the source of truth for all of them.

1. The **model** holds the rules and the configuration: six PMP entries and eighteen probe accesses. It prints what each entry matches and what should happen to each probe, and it writes the entries and the probes as a C table.
2. The **firmware** compiles that table into a program that starts in M-mode, writes the entries into the CSRs, and then runs each probe in the requested mode. A trap handler records the cause of every fault. The program prints one line per probe over the serial port.
3. **QEMU** runs the firmware on its `virt` machine with no firmware of its own, so the program is the first code the hart executes and has M-mode to itself.
4. The **cross-check** reads QEMU's transcript and the model's prediction and prints agree or differ for every probe.

![Five boxes in a row joined by arrows. The Python model, holding the rules, the six entries and the eighteen probes, writes a C table. The table and the firmware sources, start.S and probe.c, are compiled into an ELF. QEMU's virt machine runs the ELF and prints a transcript over the UART. The cross-check reads the transcript and the model's predictions and prints agree or differ for each of the eighteen probes. A second arrow from QEMU, labelled 4 KiB grain, shows the same binary run again with a different CPU option.](figures/lab-flow.svg)

*Figure 1. The lab. One Python file holds the rules and the configuration; everything downstream is generated from it or compared against it.*

Because the configuration is generated, changing one line of the model changes the firmware and the prediction together. The last section plants a bug in the model on purpose to show the cross-check catching it.

## The rules as code {#model}

Each PMP entry is a configuration byte and an address register. The byte holds L (bit 7), the two-bit A field (bits 4 and 3) and X, W, R (bits 2, 1, 0); A selects OFF, TOR, NA4 or NAPOT. On RV32 the address register holds bits 33 to 2 of a 34-bit physical address, so a byte address is shifted right by 2 before it is written. These encodings are taught in [the RISC-V PMP chapter](/riscv-pmp#csrs); the model begins by turning an entry back into the byte range it matches.

```python id="decode"
def decode(cfg, addr, prev_addr):
    """the byte range [lo, hi) that one entry matches, or None for an entry that matches nothing"""
    a = (cfg >> 3) & 3
    if a == OFF:
        return None
    if a == TOR:
        lo, hi = prev_addr << 2, addr << 2
    elif a == NA4:
        lo, hi = addr << 2, (addr << 2) + 4
    else:                                    # NAPOT: the trailing ones give the size
        ones = (~addr & (addr + 1)).bit_length() - 1
        size = 8 << ones
        lo = (addr << 2) & ~(size - 1)
        hi = lo + size
    return (lo, hi) if lo < hi else None
```

The TOR case uses the previous entry's address register as the bottom of the range, whatever that entry's own mode is, and entry 0 uses 0. An empty or inverted TOR range matches nothing, which is what the last line returns. The NAPOT case counts the trailing ones of the register: `addr + 1` carries through them, so `~addr & (addr + 1)` leaves exactly one bit set, just above the ones, and its position is the count. A register ending in five ones describes $8 \cdot 2^5 = 256$ bytes, and clearing the low bits of the shifted register gives the base.

Entry 2 of the lab is a 256-byte read/write buffer at `0x80200000`. The base is a multiple of 256, so NAPOT can describe it. Shift the base right by 2, then set $256 / 8 - 1 = 31$ trailing ones, which is `0x1f`: the register is the shifted base with its low five bits set. The configuration byte is A = 3 in bits 4 and 3, plus W and R, which is $0x18 + 0x2 + 0x1 = 0x1b$. Decoding reverses it: five trailing ones give 256 bytes, and the base is the register shifted left by 2 with those bits cleared. The helper `napot(base, size)` in the full program does the encoding in one line.

The decision for one access is the second function.

```python id="check"
def check(cfgs, addrs, a, size, kind, priv):
    """(allowed, deciding entry or None) for an access of `size` bytes at byte address `a`"""
    for i, (c, ad) in enumerate(zip(cfgs, addrs)):
        rng = decode(c, ad, addrs[i - 1] if i else 0)
        if rng is None:
            continue
        lo, hi = rng
        n = sum(lo <= b < hi for b in range(a, a + size))
        if n == 0:
            continue                         # this entry has no say
        if n < size:
            return False, i                  # a partial match always fails
        if priv == 'M' and not c & L:
            return True, i                   # unlocked entries do not bind M-mode
        return bool(c & {'R': R, 'W': W, 'X': X}[kind]), i
    return priv == 'M', None                 # no match: only M-mode succeeds
```

Read it as the specification's rules in order. Entries are visited from 0 upwards, so the lowest-numbered entry that matches any byte of the access decides, and no later entry is consulted. If that entry matches some bytes but not all of them, the access fails whatever the permission bits say; this is [the partial-match rule](/pmp-as-a-security-boundary#rules), and a 4-byte load whose last two bytes fall into a lower-numbered entry is one of the probes below. If the deciding entry has L clear and the access comes from M-mode, it succeeds without looking at R, W or X. Otherwise the bit for the access type decides. When no entry matches at all, M-mode succeeds and S-mode or U-mode fails, provided the hart implements at least one PMP entry, which every hart in this lab does.

The model counts matching bytes one at a time. Hardware compares the first and last byte addresses against the range instead, and the two are equivalent because every range is contiguous. The slow form is deliberate: a golden model should be obviously right before it is fast.

<details><summary>Full program: the model</summary>

```python id="model-full"
"""A golden model of RISC-V PMP: the matching rules of the privileged specification as Python.

Running it prints the six entries with the byte range each one matches, the predicted outcome of
every probe on a hart with a 4-byte grain and on one with a 4 KiB grain, and writes pmp_cfg.c,
the table the bare-metal firmware programs into the CSRs. There is no randomness anywhere.
"""
OFF, TOR, NA4, NAPOT = 0, 1, 2, 3
R, W, X, L = 1, 2, 4, 0x80
CAUSE = {'R': 5, 'W': 7, 'X': 1}             # load, store/AMO and instruction access fault


def napot(base, size):
    """pmpaddr value for a naturally aligned power-of-two region of at least 8 bytes"""
    assert size >= 8 and size & (size - 1) == 0 and base % size == 0
    return (base >> 2) | ((size >> 3) - 1)


def decode(cfg, addr, prev_addr):
    """the byte range [lo, hi) that one entry matches, or None for an entry that matches nothing"""
    a = (cfg >> 3) & 3
    if a == OFF:
        return None
    if a == TOR:
        lo, hi = prev_addr << 2, addr << 2
    elif a == NA4:
        lo, hi = addr << 2, (addr << 2) + 4
    else:                                    # NAPOT: the trailing ones give the size
        ones = (~addr & (addr + 1)).bit_length() - 1
        size = 8 << ones
        lo = (addr << 2) & ~(size - 1)
        hi = lo + size
    return (lo, hi) if lo < hi else None


def check(cfgs, addrs, a, size, kind, priv):
    """(allowed, deciding entry or None) for an access of `size` bytes at byte address `a`"""
    for i, (c, ad) in enumerate(zip(cfgs, addrs)):
        rng = decode(c, ad, addrs[i - 1] if i else 0)
        if rng is None:
            continue
        lo, hi = rng
        n = sum(lo <= b < hi for b in range(a, a + size))
        if n == 0:
            continue                         # this entry has no say
        if n < size:
            return False, i                  # a partial match always fails
        if priv == 'M' and not c & L:
            return True, i                   # unlocked entries do not bind M-mode
        return bool(c & {'R': R, 'W': W, 'X': X}[kind]), i
    return priv == 'M', None                 # no match: only M-mode succeeds


def with_grain(cfgs, addrs, G):
    """the values the registers read back on a hart whose grain is 2^(G+2) bytes"""
    out_c, out_a = [], []
    for c, ad in zip(cfgs, addrs):
        a = (c >> 3) & 3
        if G >= 1 and a == NA4:
            c, a = 0, OFF                    # NA4 cannot be selected: this hart ignores the write, leaving the byte 0
        if a == NAPOT and G >= 2:
            ad |= (1 << (G - 1)) - 1         # bits G-2 .. 0 read as ones
        elif a in (OFF, TOR) and G >= 1:
            ad &= ~((1 << G) - 1)            # bits G-1 .. 0 read as zeros
        out_c.append(c)
        out_a.append(ad)
    return out_c, out_a


UPAGE, BUF, LCK, SPARE, UART = 0x80100000, 0x80200000, 0x80300000, 0x80400000, 0x10000000
CFG = [NA4 << 3 | R,                         # 0: a read-only word inside the buffer
       NAPOT << 3 | R | X,                   # 1: the 4 KiB page the U-mode probe runs from
       NAPOT << 3 | R | W,                   # 2: a 256-byte read/write buffer
       OFF,                                  # 3: only the bottom of entry 4's range
       TOR << 3 | R | X,                     # 4: 1 KiB of "code" from pmpaddr3 up to pmpaddr4
       L | NAPOT << 3 | R]                   # 5: a locked read-only page, binding M-mode too
ADDR = [(BUF + 0x10) >> 2, napot(UPAGE, 4096), napot(BUF, 256),
        (BUF + 0x400) >> 2, (BUF + 0x800) >> 2, napot(LCK, 4096)]
PROBES = [('U', 'R', BUF), ('U', 'W', BUF), ('U', 'X', BUF), ('U', 'R', BUF + 0x10),
          ('U', 'W', BUF + 0x10), ('U', 'W', BUF + 0xfc), ('U', 'W', BUF + 0x100),
          ('U', 'R', BUF + 0x400), ('U', 'X', BUF + 0x400), ('U', 'W', BUF + 0x7fc),
          ('U', 'R', BUF + 0x800), ('U', 'R', UART), ('U', 'R', BUF + 0xe),
          ('U', 'R', LCK), ('M', 'W', SPARE), ('M', 'R', LCK), ('M', 'W', LCK), ('M', 'X', BUF)]


def config_c():
    """the C table for the firmware: entries, address registers and probes"""
    out = ['/* written by the PMP model: the six entries and the %d probes */' % len(PROBES),
           'const unsigned char pcfg[%d] = {%s};' % (len(CFG), ', '.join('0x%02x' % c for c in CFG)),
           'const unsigned pmpa[%d] = {%s};' % (len(ADDR), ', '.join('0x%08x' % a for a in ADDR)),
           'struct probe { char priv, kind; unsigned addr; };',
           'const struct probe probes[%d] = {' % len(PROBES)]
    out += ['    {%r, %r, 0x%08x},' % p for p in PROBES]
    out += ['};', 'const unsigned nprobes = %d;' % len(PROBES), '']
    return '\n'.join(out)


def predict(G):
    """one line per probe: the model's verdict on a hart with grain 2^(G+2)"""
    cfgs, addrs = with_grain(CFG, ADDR, G)
    for n, (priv, kind, a) in enumerate(PROBES):
        ok, e = check(cfgs, addrs, a, 4, kind, priv)
        print('T%02d %s %s 0x%08x %-5s entry=%s cause=%d' % (n, priv, kind, a, 'ok' if ok else 'FAULT',
                                                            '-' if e is None else e, 0 if ok else CAUSE[kind]))


if __name__ == '__main__':
    print('pmpcfg0=0x%08x pmpcfg1=0x%08x' % (CFG[0] | CFG[1] << 8 | CFG[2] << 16 | CFG[3] << 24, CFG[4] | CFG[5] << 8))
    for i, (c, ad) in enumerate(zip(CFG, ADDR)):
        r = decode(c, ad, ADDR[i - 1] if i else 0)
        print('entry %d cfg=0x%02x pmpaddr=0x%08x %s' % (i, c, ad, '[0x%08x, 0x%08x)' % r if r else 'matches nothing'))
    print('grain 4 bytes (G = 0):')
    predict(0)
    print('grain 4 KiB (G = 10):')
    predict(10)
    with open('pmp_cfg.c', 'w') as f:
        f.write(config_c())
```

</details>

<Quiz id="q1" />

## Six entries and eighteen probes {#config}

The configuration is chosen so that every rule gets at least one probe. The lab uses the RAM of QEMU's `virt` machine, which starts at `0x80000000`, and keeps the program itself in the first megabyte, where no entry covers it. Figure 2 shows the map.

![A vertical strip of physical memory drawn with equal heights for unequal regions. From the bottom: the program's code, data and stack at 0x80000000, covered by no entry, so only M-mode may touch it. The U-mode probe page at 0x80100000, 4 KiB, entry 1, NAPOT, R and X. The buffer at 0x80200000, 256 bytes, entry 2, NAPOT, R and W, with a 4-byte read-only word at offset 0x10 under entry 0, NA4, R. Then a gap with no entry from offset 0x100 onwards. The 1 KiB code area from offset 0x400 to 0x800 under entry 4, TOR, R and X, whose bottom is pmpaddr3 of the OFF entry 3. A spare page at 0x80400000 with no entry. The locked page at 0x80300000, 4 KiB, entry 5, L, NAPOT, R. Far below, the UART at 0x10000000 with no entry.](figures/memory-map.svg)

*Figure 2. The lab's memory map, with equal heights for unequal regions, and the six entries. Entry 0 is a 4-byte island inside entry 2's buffer; entry 3 only supplies the bottom of entry 4's range.*

| Entry | Mode | Region | Rights | Purpose |
|---|---|---|---|---|
| 0 | NA4 | 4 bytes at buffer + `0x10` | R | wins over entry 2 by number alone |
| 1 | NAPOT | 4 KiB at `0x80100000` | R X | the page the U-mode probe runs from |
| 2 | NAPOT | 256 bytes at `0x80200000` | R W | the buffer; ends at offset `0x100` |
| 3 | OFF | none | | its address register is entry 4's bottom |
| 4 | TOR | buffer + `0x400` up to buffer + `0x800` | R X | a 1 KiB area with an exclusive top |
| 5 | NAPOT, L | 4 KiB at `0x80300000` | R | locked, so it binds M-mode too |

Entry 3 is a classic of PMP programming, and a row of [the pitfall catalogue](/pmp-as-a-security-boundary#pitfalls). A TOR entry takes its bottom from the previous entry's address register as it stands, whatever that entry's mode is. Suppose entry 3 were a NAPOT entry for the 256 bytes just below the TOR area, from buffer + `0x300` to buffer + `0x400`: its register would be the shifted base with five trailing ones, and entry 4's bottom would be that register times 4, in which the ones become `0x7c`, so the bottom lands at buffer + `0x37c`, 132 bytes below the boundary the programmer had in mind. An OFF entry whose register holds exactly the intended bottom avoids the trap.

The eighteen probes are listed in the model as mode, type and address. Fourteen run in U-mode and four in M-mode; the reasons behind them:

- T00 to T02 read, write and fetch at the buffer's base: entry 2 allows R and W and denies X.
- T03 and T04 read and write the word at offset `0x10`: entry 0 decides, and it allows only R.
- T05 writes the last word of the buffer, offset `0xfc`, and T06 writes one word past its end, offset `0x100`, where no entry matches.
- T07 to T10 exercise the TOR area: a read and a fetch at its bottom, a write to its last word at offset `0x7fc`, and a read at offset `0x800`, which is the exclusive top.
- T11 reads the UART, which no entry covers.
- T12 is a 4-byte read at offset `0xe`: its first two bytes lie only in entry 2, its last two also in entry 0.
- T13 reads the locked page from U-mode.
- T14 to T17 run in M-mode: a write to a spare page with no entry, a read and a write to the locked page, and a fetch from the buffer, whose entry grants no X but has L clear.

Running the model prints the range of each entry and its verdict on each probe for a 4-byte grain and a 4 KiB grain, and writes the C table for the firmware: five lines holding the six configuration bytes, the six address registers and the eighteen probes as mode, type and address. On RV32 four configuration bytes share one CSR, entry 0 in the low byte, so `pmpcfg0` receives the bytes `0x11`, `0x1d`, `0x1b` and `0x00` packed as `0x001b1d11`, and `pmpcfg1` receives `0x0d` and `0x99` as `0x0000990d`. The locked byte `0x99` is `0x19`, NAPOT with R, plus bit 7.

<Quiz id="q2" />

## The probe harness {#harness}

A **probe harness** is firmware whose only job is to ask the hardware one question at a time and record the answer. Here each question is "does this access, in this mode, go through?", and the answer is an `mcause` value: 0 for success, 1 for an instruction access fault, 5 for a load access fault and 7 for a store or AMO access fault. The harness has three parts: a routine that enters the requested mode, a probe page that performs the access, and a trap handler that records the result and gets back.

![A sequence diagram with three lanes, M-mode, U-mode and the trap handler. run_probe in M-mode saves sp, writes the mode into mstatus.MPP, points mepc at the probe and executes mret, which moves control into the probe in U-mode. The probe performs one load, store or jalr. Two outcomes: the access succeeds and the probe executes ecall, cause 8, which enters the handler, restores sp and jumps to resume in M-mode with cause 0; or the access faults with cause 1, 5 or 7, the handler records mcause and mtval, skips the instruction with mepc plus 4 or returns to ra after a fetch fault, and mret resumes the probe, which then reaches its ecall.](figures/probe-roundtrip.svg)

*Figure 3. One probe. M-mode enters the probe with `mret`; the probe ends with `ecall` whether or not its access faulted, and the handler recorded the fault on the way.*

The switch into the lower mode uses the ordinary `mret` mechanism: write the target mode into `mstatus.MPP`, bits 12 and 11, put the probe's address in `mepc`, and `mret` jumps there in that mode. The stack pointer is saved in a global first, because the handler, not a `ret`, brings control back.

```asm id="run-probe"
run_probe:
        addi sp, sp, -16
        sw   ra, 12(sp)
        la   t0, saved_sp
        sw   sp, 0(t0)                # the handler restores sp after the probe's ecall
        la   t0, g_cause
        sw   zero, 0(t0)
        csrr t0, mstatus              # MPP (bits 12:11) := a2
        li   t1, 0x1800
        not  t1, t1
        and  t0, t0, t1
        slli t2, a2, 11
        or   t0, t0, t2
        csrw mstatus, t0
        la   t0, probe
        csrw mepc, t0
        mret                          # enter the probe in privilege a2
resume:
        lw   ra, 12(sp)
        addi sp, sp, 16
        la   t0, g_cause
        lw   a0, 0(t0)
        ret
```

The probe itself lives in its own section, which the linker places at `0x80100000`, the page entry 1 makes readable and executable. This matters more than it looks: U-mode needs an entry with X for the page it runs from, or its very first fetch after `mret` faults. The probe does one load, one store, or one `jalr` to the target, and then executes `ecall`. For a write it stores the encoding of `ret`, which is `0x8067`, so that the buffer keeps holding valid instructions for the fetch probes; the firmware fills the buffer with that word before anything else.

The trap handler sees two kinds of trap. An `ecall` from U-mode is cause 8 and from M-mode cause 11; both mean the probe finished, so the handler restores the saved stack pointer and jumps to `resume`. Anything else is a fault: the handler stores `mcause` and `mtval`, then makes the probe continue.

```asm id="trap"
trap:                                 # uses only t3 .. t5; the probe uses a0, a1, t0, t1, ra
        csrr t3, mcause
        li   t4, 8
        beq  t3, t4, 5f               # ecall from U-mode: the probe finished
        li   t4, 11
        beq  t3, t4, 5f               # ecall from M-mode: same
        la   t4, g_cause              # an access fault: record mcause and mtval
        sw   t3, 0(t4)
        csrr t5, mtval
        la   t4, g_tval
        sw   t5, 0(t4)
        li   t4, 1
        bne  t3, t4, 4f
        csrw mepc, ra                 # fetch fault: the target never ran, return to the jalr's successor
        mret
4:      csrr t5, mepc                 # load or store fault: skip the 4-byte instruction
        addi t5, t5, 4
        csrw mepc, t5
        mret
5:      la   t4, saved_sp
        lw   sp, 0(t4)
        j    resume
```

For a load or store fault, `mepc` holds the address of the faulting instruction, and adding 4 skips it; the program is built without the compressed extension, so every instruction is 4 bytes and the arithmetic is safe. A fetch fault is different: `mepc` holds the target address, the instruction that could not be fetched, and resuming there would fault again forever. The `jalr` has already written the return address into `ra`, so the handler puts `ra` into `mepc` and the probe continues at the instruction after the jump. The handler leaves `mstatus.MPP` alone, so `mret` returns to the mode the probe was running in.

The C side programs the entries from the generated table and prints a line per probe. Before the entries, it performs the grain probe from the specification: write 0 to `pmpcfg0`, write all ones to `pmpaddr0`, read it back, and the index of the lowest set bit is G. After the entries it writes 0 to `pmpaddr5` and clears entry 5's byte; both writes must be ignored because entry 5 is locked, and the read-back lines show whether they were.

```c id="probe-main"
    for (int i = 0; i < 0x800 / 4; i++) _buf[i] = 0x00008067;      /* every word of the buffer is a 'ret' */
    csrw(pmpcfg0, 0); csrw(pmpaddr0, 0xffffffff);                   /* the grain probe: all ones, read back */
    puts_("grain probe: pmpaddr0 = "); hex(csrr(pmpaddr0)); puts_("\n");
    csrw(pmpaddr0, pmpa[0]); csrw(pmpaddr1, pmpa[1]); csrw(pmpaddr2, pmpa[2]);
    csrw(pmpaddr3, pmpa[3]); csrw(pmpaddr4, pmpa[4]); csrw(pmpaddr5, pmpa[5]);
    csrw(pmpcfg0, pcfg[0] | pcfg[1] << 8 | pcfg[2] << 16 | (unsigned)pcfg[3] << 24);
    csrw(pmpcfg1, pcfg[4] | pcfg[5] << 8);
    asm volatile("sfence.vma x0, x0");                              /* the hart has paging: flush cached PMP state */
    csrw(pmpaddr5, 0); csrw(pmpcfg1, pcfg[4]);                      /* entry 5 is locked: both writes must be ignored */
    for (unsigned n = 0; n < nprobes; n++) {
        const struct probe *p = &probes[n];
        unsigned kind = p->kind == 'R' ? 0 : p->kind == 'W' ? 1 : 2;
        unsigned cause = run_probe(p->addr, kind, p->priv == 'U' ? 0 : 3);
        puts_("T"); if (n < 10) puts_("0"); dec(n); puts_(" "); *UART = (unsigned char)p->priv; puts_(" ");
        *UART = (unsigned char)p->kind; puts_(" "); hex(p->addr); puts_(" cause="); dec(cause);
        if (cause) { puts_(" mtval="); hex(g_tval); }
        puts_("\n");
    }
```

The `sfence.vma` after the PMP writes is required on harts with page-based virtual memory, because they may cache PMP results together with address translations ([translation first, then PMP](/pmp-as-a-security-boundary#paging)); QEMU's RV32 hart implements Sv32, so the fence belongs there even though this program never turns translation on. The address registers are written before the configuration bytes so that [no entry is ever active with a half-written range](/pmp-in-practice-reconfiguration-and-limits#window).

<details><summary>Full program: start.S</summary>

```asm id="start-full"
# Reset code, the M-to-U switch, the U-mode probe page and the trap handler (RV32, no C extension)
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        la   t0, trap
        csrw mtvec, t0
        call main
        j    pass                     # power QEMU off

# run_probe(a0 = address, a1 = kind 0:R 1:W 2:X, a2 = privilege 0:U 3:M) -> mcause, or 0
        .globl run_probe
run_probe:
        addi sp, sp, -16
        sw   ra, 12(sp)
        la   t0, saved_sp
        sw   sp, 0(t0)                # the handler restores sp after the probe's ecall
        la   t0, g_cause
        sw   zero, 0(t0)
        csrr t0, mstatus              # MPP (bits 12:11) := a2
        li   t1, 0x1800
        not  t1, t1
        and  t0, t0, t1
        slli t2, a2, 11
        or   t0, t0, t2
        csrw mstatus, t0
        la   t0, probe
        csrw mepc, t0
        mret                          # enter the probe in privilege a2
resume:
        lw   ra, 12(sp)
        addi sp, sp, 16
        la   t0, g_cause
        lw   a0, 0(t0)
        ret

        .section .ucode, "ax"         # the one page U-mode may execute (entry 1)
probe:
        beqz a1, 1f
        li   t0, 1
        beq  a1, t0, 2f
        jalr ra, 0(a0)                # X: the target word holds a 'ret'
        j    3f
1:      lw   t1, 0(a0)                # R
        j    3f
2:      li   t1, 0x8067               # W: store a 'ret', so later X probes still work
        sw   t1, 0(a0)
3:      ecall                         # back to M-mode

        .text
        .align 4
trap:                                 # uses only t3 .. t5; the probe uses a0, a1, t0, t1, ra
        csrr t3, mcause
        li   t4, 8
        beq  t3, t4, 5f               # ecall from U-mode: the probe finished
        li   t4, 11
        beq  t3, t4, 5f               # ecall from M-mode: same
        la   t4, g_cause              # an access fault: record mcause and mtval
        sw   t3, 0(t4)
        csrr t5, mtval
        la   t4, g_tval
        sw   t5, 0(t4)
        li   t4, 1
        bne  t3, t4, 4f
        csrw mepc, ra                 # fetch fault: the target never ran, return to the jalr's successor
        mret
4:      csrr t5, mepc                 # load or store fault: skip the 4-byte instruction
        addi t5, t5, 4
        csrw mepc, t5
        mret
5:      la   t4, saved_sp
        lw   sp, 0(t4)
        j    resume
```

</details>

<details><summary>Full program: probe.c</summary>

```c id="probe-full"
/* Programs the PMP from the model's table, then runs every probe from U-mode or M-mode and prints the cause. */
#define UART ((volatile unsigned char *)0x10000000)
#define csrr(r) ({ unsigned v_; asm volatile("csrr %0, " #r : "=r"(v_)); v_; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned)(v)))

struct probe { char priv, kind; unsigned addr; };
extern const unsigned char pcfg[];
extern const unsigned pmpa[];
extern const struct probe probes[];
extern const unsigned nprobes;
extern unsigned run_probe(unsigned addr, unsigned kind, unsigned priv);
extern unsigned _buf[];
volatile unsigned g_cause, g_tval, saved_sp;

static void puts_(const char *s) { while (*s) *UART = (unsigned char)*s++; }
static void hex(unsigned v) { puts_("0x"); for (int i = 28; i >= 0; i -= 4) *UART = (unsigned char)"0123456789abcdef"[(v >> i) & 15]; }
static void dec(unsigned v) { char b[10]; int n = 0; do b[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *UART = (unsigned char)b[--n]; }

int main(void) {
    for (int i = 0; i < 0x800 / 4; i++) _buf[i] = 0x00008067;      /* every word of the buffer is a 'ret' */
    csrw(pmpcfg0, 0); csrw(pmpaddr0, 0xffffffff);                   /* the grain probe: all ones, read back */
    puts_("grain probe: pmpaddr0 = "); hex(csrr(pmpaddr0)); puts_("\n");
    csrw(pmpaddr0, pmpa[0]); csrw(pmpaddr1, pmpa[1]); csrw(pmpaddr2, pmpa[2]);
    csrw(pmpaddr3, pmpa[3]); csrw(pmpaddr4, pmpa[4]); csrw(pmpaddr5, pmpa[5]);
    csrw(pmpcfg0, pcfg[0] | pcfg[1] << 8 | pcfg[2] << 16 | (unsigned)pcfg[3] << 24);
    csrw(pmpcfg1, pcfg[4] | pcfg[5] << 8);
    asm volatile("sfence.vma x0, x0");                              /* the hart has paging: flush cached PMP state */
    csrw(pmpaddr5, 0); csrw(pmpcfg1, pcfg[4]);                      /* entry 5 is locked: both writes must be ignored */
    puts_("pmpcfg0 = "); hex(csrr(pmpcfg0)); puts_("  pmpcfg1 = "); hex(csrr(pmpcfg1)); puts_("\n");
    puts_("pmpaddr0..5 = "); hex(csrr(pmpaddr0)); puts_(" "); hex(csrr(pmpaddr1)); puts_(" "); hex(csrr(pmpaddr2));
    puts_(" "); hex(csrr(pmpaddr3)); puts_(" "); hex(csrr(pmpaddr4)); puts_(" "); hex(csrr(pmpaddr5)); puts_("\n");
    for (unsigned n = 0; n < nprobes; n++) {
        const struct probe *p = &probes[n];
        unsigned kind = p->kind == 'R' ? 0 : p->kind == 'W' ? 1 : 2;
        unsigned cause = run_probe(p->addr, kind, p->priv == 'U' ? 0 : 3);
        puts_("T"); if (n < 10) puts_("0"); dec(n); puts_(" "); *UART = (unsigned char)p->priv; puts_(" ");
        *UART = (unsigned char)p->kind; puts_(" "); hex(p->addr); puts_(" cause="); dec(cause);
        if (cause) { puts_(" mtval="); hex(g_tval); }
        puts_("\n");
    }
    return 0;
}
```

</details>

<Quiz id="q3" />

## QEMU's answer, line by line {#qemu-run}

The firmware is linked with a script that places the program at `0x80000000`, the probe section at `0x80100000` and the buffer symbol at `0x80200000`, and QEMU's `virt` machine runs it with no firmware of its own, so the hart starts the program in M-mode. The serial port is the NS16550 UART at `0x10000000`, which the firmware writes byte by byte.

> [!REALRUN] On a real machine
>
> QEMU's `virt` machine with its default RV32 CPU, which has a 4-byte PMP grain:
>
> ```text id="qemu-out"
> grain probe: pmpaddr0 = 0xffffffff
> pmpcfg0 = 0x001b1d11  pmpcfg1 = 0x0000990d
> pmpaddr0..5 = 0x20080004 0x200401ff 0x2008001f 0x20080100 0x20080200 0x200c01ff
> T00 U R 0x80200000 cause=0
> T01 U W 0x80200000 cause=0
> T02 U X 0x80200000 cause=1 mtval=0x80200000
> T03 U R 0x80200010 cause=0
> T04 U W 0x80200010 cause=7 mtval=0x80200010
> T05 U W 0x802000fc cause=0
> T06 U W 0x80200100 cause=7 mtval=0x80200100
> T07 U R 0x80200400 cause=0
> T08 U X 0x80200400 cause=0
> T09 U W 0x802007fc cause=7 mtval=0x802007fc
> T10 U R 0x80200800 cause=5 mtval=0x80200800
> T11 U R 0x10000000 cause=5 mtval=0x10000000
> T12 U R 0x8020000e cause=5 mtval=0x8020000e
> T13 U R 0x80300000 cause=0
> T14 M W 0x80400000 cause=0
> T15 M R 0x80300000 cause=0
> T16 M W 0x80300000 cause=7 mtval=0x80300000
> T17 M X 0x80200000 cause=0
> ```

The first three lines are the registers. The grain probe read back all ones, so bit 0 is set, G is 0 and the grain is 4 bytes. The configuration registers hold exactly the packed bytes the model printed, and `pmpaddr5` still holds the locked page's value: the two writes aimed at entry 5 were ignored, as the lock requires. Every fault reports the probe's own address in `mtval`.

The probe lines are the rules at work.

- T03 and T04: the word at offset `0x10` is readable and writable under entry 2, and read-only under entry 0. Entry 0 wins because it has the lower number, so the write faults with cause 7 although a higher-numbered entry would have allowed it. Priority comes from the entry index alone, and the size of a region plays no part in it.
- T05 and T06: the last word of the buffer is writable, and one word later U-mode has no entry at all. A U-mode access that matches nothing fails.
- T10: a TOR range ends just below its top register, so the read at offset `0x800` has no entry and faults with cause 5.
- T11: the UART is not covered either, so U-mode cannot print. In a real system that is the intended effect of a PMP configuration: devices belong to the modes that have entries for them.
- T12: the 4-byte load at offset `0xe` lies inside entry 2, which grants R, and its upper two bytes also lie inside entry 0, which grants R as well. It faults anyway, because entry 0 is the lowest-numbered entry that matches any byte, and it does not match all of them. Both entries would have allowed the access; the partial-match rule denies it. The load is misaligned, and QEMU performs it as one 4-byte access. A hart that splits a misaligned load into aligned pieces checks each piece on its own, as [worked example B](/pmp-as-a-security-boundary#example-b) showed for a load crossing a page boundary, and here every piece lies entirely inside an entry that grants R, so such a hart lets the load through; a hart that does not support misaligned loads raises a load address-misaligned exception, cause 4, before PMP is consulted. The specification permits all three, so this probe tests the partial-match rule only on a hart that issues the access whole.
- T13, T15 and T16: entry 5 is [locked](/pmp-as-a-security-boundary#lock), so it binds M-mode as well as U-mode. Both may read the page, and M-mode's store faults with cause 7, the same cause a U-mode store would get.
- T14 and T17: an M-mode access that matches no entry succeeds, and so does an M-mode fetch from the buffer, whose entry grants no X, because that entry has L clear. Plain PMP restricts M-mode only through locked entries; [Smepmp](/smepmp-machine-mode-lockdown) changes that.

The cross-check does the comparison for all eighteen lines. It reads the transcript, picks the `cause=` field of each probe line, computes the model's prediction with the same configuration, and prints one line per probe, naming each address by its region and offset.

```text id="compare-out"
T00 U R buf       model=0 entry=2  qemu=0 agree
T01 U W buf       model=0 entry=2  qemu=0 agree
T02 U X buf       model=1 entry=2  qemu=1 agree
T03 U R buf+0x010 model=0 entry=0  qemu=0 agree
T04 U W buf+0x010 model=7 entry=0  qemu=7 agree
T05 U W buf+0x0fc model=0 entry=2  qemu=0 agree
T06 U W buf+0x100 model=7 entry=-  qemu=7 agree
T07 U R buf+0x400 model=0 entry=4  qemu=0 agree
T08 U X buf+0x400 model=0 entry=4  qemu=0 agree
T09 U W buf+0x7fc model=7 entry=4  qemu=7 agree
T10 U R buf+0x800 model=5 entry=-  qemu=5 agree
T11 U R uart      model=5 entry=-  qemu=5 agree
T12 U R buf+0x00e model=5 entry=0  qemu=5 agree
T13 U R lck       model=0 entry=5  qemu=0 agree
T14 M W spare     model=0 entry=-  qemu=0 agree
T15 M R lck       model=0 entry=5  qemu=0 agree
T16 M W lck       model=7 entry=5  qemu=7 agree
T17 M X buf       model=0 entry=2  qemu=0 agree
agree 18/18
```

Eighteen agreements out of eighteen. The `entry` column is the model's explanation, which QEMU cannot give: it names the entry that decided, or `-` when none matched, which is why the comparison is more useful than a pass or fail. When a line differs, there are exactly three suspects. The model may have a rule wrong, the firmware may have asked the wrong question (a wrong address in the table, a probe running in the wrong mode, a handler that recorded the wrong cause), or the emulator may deviate from the specification. The next section meets the third case.

<details><summary>The comparison function</summary>

```python id="compare-fn"
def compare(lines, G=0, rule=check):
    """print model against QEMU for every probe; return the number of agreements"""
    cfgs, addrs = with_grain(CFG, ADDR, G)
    got = {}
    for ln in lines:                          # QEMU lines look like: T04 U W <address> cause=7 mtval=...
        if ln.startswith('T'):
            f = ln.split()
            got[int(f[0][1:])] = int(f[4].split('=')[1])
    agree = 0
    for n, (priv, kind, a) in enumerate(PROBES):
        ok, e = rule(cfgs, addrs, a, 4, kind, priv)
        want = 0 if ok else CAUSE[kind]
        same = want == got.get(n)
        agree += same
        print('T%02d %s %s %-9s model=%d entry=%-2s qemu=%s %s'
              % (n, priv, kind, name(a), want, '-' if e is None else e, got.get(n), 'agree' if same else 'DIFFER'))
    print('agree %d/%d' % (agree, len(PROBES)))
    return agree
```

</details>

<Quiz id="q4" />

## The 4 KiB grain run {#grain}

A platform may implement PMP with a grain coarser than 4 bytes, as [the grain section of the boundary chapter](/pmp-as-a-security-boundary#grain) explained: with grain $2^{G+2}$ bytes, NA4 cannot be selected when $G \ge 1$, a NAPOT register reads back bits $G-2$ down to 0 as ones when $G \ge 2$, and an OFF or TOR register reads back bits $G-1$ down to 0 as zeros. What an NA4 write becomes is the implementation's choice, since the A field is WARL (write any value, read back a legal one): the QEMU release used here ignores the write, Ibex treats the entry as OFF, and newer QEMU treats it as NAPOT; the model follows the run and keeps the byte at its previous value, 0. The model applies the three read-back rules to the register values before matching, which is how software is meant to learn what the hardware will do.

```python id="grain"
def with_grain(cfgs, addrs, G):
    """the values the registers read back on a hart whose grain is 2^(G+2) bytes"""
    out_c, out_a = [], []
    for c, ad in zip(cfgs, addrs):
        a = (c >> 3) & 3
        if G >= 1 and a == NA4:
            c, a = 0, OFF                    # NA4 cannot be selected: this hart ignores the write, leaving the byte 0
        if a == NAPOT and G >= 2:
            ad |= (1 << (G - 1)) - 1         # bits G-2 .. 0 read as ones
        elif a in (OFF, TOR) and G >= 1:
            ad &= ~((1 << G) - 1)            # bits G-1 .. 0 read as zeros
        out_c.append(c)
        out_a.append(ad)
    return out_c, out_a
```

QEMU's RV32 CPU takes a `pmp-granularity` property, and the same binary runs again with the grain set to 4096 bytes, so $G = 10$.

> [!REALRUN] On a real machine
>
> The same firmware on QEMU's `virt` machine with the CPU's PMP grain set to 4 KiB:
>
> ```text id="qemu-out-g4k"
> grain probe: pmpaddr0 = 0xfffffc00
> pmpcfg0 = 0x001b1d00  pmpcfg1 = 0x0000990d
> pmpaddr0..5 = 0x20080000 0x200401ff 0x200801ff 0x20080000 0x20080000 0x200c01ff
> T00 U R 0x80200000 cause=0
> T01 U W 0x80200000 cause=0
> T02 U X 0x80200000 cause=1 mtval=0x80200000
> T03 U R 0x80200010 cause=0
> T04 U W 0x80200010 cause=0
> T05 U W 0x802000fc cause=0
> T06 U W 0x80200100 cause=7 mtval=0x80200100
> T07 U R 0x80200400 cause=5 mtval=0x80200400
> T08 U X 0x80200400 cause=1 mtval=0x80200400
> T09 U W 0x802007fc cause=7 mtval=0x802007fc
> T10 U R 0x80200800 cause=5 mtval=0x80200800
> T11 U R 0x10000000 cause=5 mtval=0x10000000
> T12 U R 0x8020000e cause=0
> T13 U R 0x80300000 cause=0
> T14 M W 0x80400000 cause=0
> T15 M R 0x80300000 cause=0
> T16 M W 0x80300000 cause=7 mtval=0x80300000
> T17 M X 0x80200000 cause=0
> ```

![Four register pictures, before and after the 4 KiB grain. The grain probe: all ones written, 0xfffffc00 read back, bits 9 to 0 cleared, so the lowest set bit is bit 10 and G is 10. Entry 0: the NA4 byte 0x11 is refused and reads 0x00, so the read-only word disappears. Entries 3 and 4: both TOR registers lose their low ten bits and become equal, so the range is empty. Entry 2: the NAPOT register gains ones in bits 8 to 0, so a read of the register describes 4 KiB where 256 bytes were written.](figures/grain-effect.svg)

*Figure 4. What a 4 KiB grain does to the lab's registers. Three entries change meaning although the firmware is unchanged.*

The grain probe now reads back with bits 9 to 0 clear; the lowest set bit is bit 10, so $G = 10$ and the grain is $2^{12} = 4096$ bytes, as requested. Three entries changed meaning.

- Entry 0 disappeared. Its NA4 byte did not stick, and the whole byte reads 0, so there is no read-only island any more: T04 and T12 now succeed under entry 2.
- Entries 3 and 4 lost their low ten bits and read back the same value, so entry 4's TOR range is empty. T07 and T08 now fault, because the TOR area has no entry and entry 2, as QEMU matches it, stops 256 bytes after the buffer's base.
- Entry 2 reads back with nine trailing ones, a NAPOT encoding of 4 KiB rather than 256 bytes. Yet T06, T07, T09 and T10, all inside that 4 KiB but outside the original 256 bytes, still fault.

The cross-check with the grain model makes the third point precise.

```text id="compare-grain"
T06 U W buf+0x100 model=0 entry=2  qemu=7 DIFFER
T07 U R buf+0x400 model=0 entry=2  qemu=5 DIFFER
T09 U W buf+0x7fc model=0 entry=2  qemu=7 DIFFER
T10 U R buf+0x800 model=0 entry=2  qemu=5 DIFFER
agree 14/18
```

Fourteen lines agree and four differ, and all four are accesses that a 4 KiB entry 2 would admit. The model follows the specification's description, in which a register's read-back value is its value, so a hart with a 4 KiB grain cannot hold a 256-byte NAPOT region at all and the entry covers the whole page. QEMU coarsened the TOR and OFF registers for matching as well as for read-back, which is what emptied entry 4, but for the NAPOT entry it kept the written 256-byte value for matching and coarsened only the value software reads back. Software that trusts the read-back value, as the specification's grain-detection procedure invites it to, would believe the page is covered while the hart protects a quarter of a kilobyte. On hardware such as Ibex the grain is built into the match logic itself, so the two views cannot drift apart; the lesson of the run is that an emulator is one implementation, and a cross-check against a model is how its deviations are found. This is the behaviour of the QEMU release these runs used; later QEMU releases match NAPOT entries at the grain, as the model does, and turn a refused NA4 entry into NAPOT, so a newer emulator prints a different 4 KiB transcript, and the comparison to make is against the model rather than against the transcript on this page.

![A grid with eighteen rows, one per probe, and two columns of causes, the 4-byte grain and the 4 KiB grain, each cell coloured green for 0 and red for a fault, with the cause number inside. Rows T04, T07, T08 and T12 change between the columns: T04 and T12 go from fault to 0, T07 and T08 from 0 to a fault. A third column marks the four rows where the grain model and QEMU differ: T06, T07, T09 and T10.](figures/results-grid.svg)

*Figure 5. QEMU's causes for the eighteen probes at both grains, and the rows where the grain model disagrees with QEMU.*

<Quiz id="q5" />

## Exercises: a locked page, an Smepmp case and a planted bug {#exercises}

**Exercise 1.** Add a U-mode write to the locked page to the probe list. Predict the model's answer and QEMU's cause before reading on.

> [!SOLUTION] Show solution
>
> 1. Entry 5 is the lowest-numbered entry matching the page, and it matches all four bytes.
> 2. It is locked, so the M-mode shortcut does not apply; the W bit decides, and the byte `0x99` has only R.
> 3. The model returns (False, 5), and QEMU reports cause 7 with the page's address in `mtval`, the same answer it gave the M-mode store of T16. A locked entry is enforced for every privilege mode, which is why plain PMP can restrict M-mode only by restricting the lower modes with it.

**Exercise 2.** Suppose the hart implements Smepmp and the firmware sets [`mseccfg.MMWP`](/smepmp-machine-mode-lockdown#mmwp) before the probes. Which lines change, and what must the firmware do first?

> [!SOLUTION] Show solution
>
> 1. MMWP turns "no match in M-mode" from allow into deny. Only T14 matches nothing in M-mode, so it is the one probe that changes, from cause 0 to cause 7. T15 to T17 match entries and keep their results.
> 2. The firmware's own code, data and stack in the first megabyte, the UART and the power-off device match no entry either, so after MMWP the next fetch and the next print would fault. Entries for them must be added first, numbered after entry 5 so that the lab's entries keep priority.
> 3. In the model, `check` needs an `mseccfg` argument and one change: the last line returns `priv == 'M' and not mmwp`. Setting MML as well changes the meaning of every L bit; [the Smepmp chapter](/smepmp-machine-mode-lockdown#mml) gives the full table, and adding it to the model is the natural next step before targeting a core such as Ibex, whose PMP always includes Smepmp.

**Exercise 3.** Plant a bug: delete the partial-match line from `check`, so that the lowest-numbered entry matching any byte decides with its permission bits. Which probe exposes it?

> [!SOLUTION] Show solution
>
> 1. With the line gone, T12 is decided by entry 0 as before, but now by entry 0's R bit, which is set. The model says the load succeeds.
> 2. QEMU still reports cause 5, so the cross-check prints one DIFFER line and seventeen agreements.
> 3. This is the test that any hardware PMP check must pass and that a naive implementation fails: matching any byte is cheaper in hardware than matching all bytes, and the difference is exactly one misaligned load across an entry boundary. The next lab builds the check logic in SystemVerilog and [plants the same bug there](/lab-pmp-checker-in-systemverilog#planted-bugs).
>
> <details><summary>The cross-check with the planted bug</summary>
>
> ```text id="compare-bug"
> T12 U R buf+0x00e model=0 entry=0  qemu=5 DIFFER
> agree 17/18
> ```
>
> </details>

<Quiz id="q6" />

## From QEMU to Ibex {#ibex}

The model and the harness were written against the specification, so retargeting them to a real core is a matter of parameters and a few documented differences. [Ibex](/open-riscv-cores-for-security-research#ibex), the small open-source core used throughout this series, documents three PMP parameters: `PMPEnable`, off by default, without which every PMP register reads 0; `PMPNumRegions`, 4 by default and at most 16; and `PMPGranularity`, 0 by default and at most 31, with NA4 treated as OFF whenever the grain is above 4 bytes. A model for Ibex therefore needs the number of entries and G as inputs, and the firmware's table must fit in the configured entries; the lab's six entries would need `PMPNumRegions` raised from its default. Ibex also always includes Smepmp 1.0 when PMP is enabled, so the model extension of Exercise 2 is needed before the cross-check can run there, even if the firmware never writes `mseccfg`.

Two further differences affect the harness rather than the rules. Ibex gates a load or store on the PMP result before the request reaches the bus, but it does not gate instruction fetches: a denied fetch is still issued, and the error is registered and raised when the fetched word would be executed. Its documentation therefore warns against placing read-sensitive devices on the instruction fetch bus. For the harness this means a fetch probe on Ibex faults at the same place but may have touched the bus, which matters when the probe target is a device. And in Ibex's CHERIoT configuration, capability checks replace PMP entirely: no PMP check happens and PMP CSR accesses raise an illegal-instruction exception, so the harness's first `csrw` would trap.

Ibex also splits a misaligned load or store into two aligned word accesses and checks each against PMP separately, so T12 succeeds there and the cross-check would flag it; since an aligned word can never straddle a 4-byte-granular entry, a partial-match probe for Ibex has to come from a wider access than the core performs, and the next lab tests that rule directly on the check logic instead.

<Quiz id="q7" />

The same thirty lines of Python serve again in [the next lab](/lab-pmp-checker-in-systemverilog#golden-model), where they become the golden model for PMP check logic written in SystemVerilog, driven by generated vectors under Verilator, with the any-byte bug of Exercise 3 planted in hardware and caught the same way.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, the Physical Memory Protection section (encodings, priority and matching, locking, the grain and its read-back rules, the fence after PMP writes), the `mstatus`, `mepc`, `mcause` and `mtval` sections, and the Smepmp chapter.
- QEMU documentation, "RISC-V System emulator" and "'virt' Generic Virtual Platform": the `-bios none` option, the device map of the `virt` machine and the CPU properties.
- lowRISC, Ibex documentation, "Physical Memory Protection (PMP)": the parameters, the Smepmp support, the fetch behaviour and the CHERIoT configuration.
