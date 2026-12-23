---
title: "RISC-V Enclaves: Keystone, Penglai and the Security Monitor in Machine Mode"
slug: "riscv-enclaves-keystone-and-penglai"
date: "2026-12-23"
updated: "2026-12-23"
description: "A RISC-V core has no enclave instructions, so Keystone builds enclaves out of machine mode and the PMP table: a small security monitor flips entry permissions on every switch, measures enclaves and signs attestation reports. This chapter works through that design with a toy monitor on QEMU, then shows how Penglai and CURE lift its scaling limits and what TEESec found when Keystone ran on out-of-order cores."
tags: [hardware-security, tee, enclave, risc-v, keystone, penglai, cure, teesec, pmp, security-monitor, attestation]
series: "Hardware Security"
series_order: 49
teaches: [hws-keystone-security-monitor, hws-keystone-enclave-lifecycle, hws-penglai-guarded-page-table, hws-cure-customisable-enclaves, hws-teesec-findings]
mentions: [hws-pmp-entry-budget, sbi-calling-convention, hws-enclave-lifecycle]
prerequisites: [attacks-on-enclaves-controlled-channels, riscv-boot-sbi-and-device-trees]
merged_from: []
---

Intel built SGX into the processor with new instructions and an encrypted memory pool. A RISC-V core has none of that, only a machine mode below the operating system and a [PMP table](/riscv-pmp) that machine mode owns. In 2020, Lee, Kohlbrenner, Shinde, Asanović and Song showed at EuroSys that these two things are enough: a small program in M-mode, the security monitor, can carve enclaves out of ordinary RAM, keep the operating system out of them and sign statements about what runs inside. Their framework is Keystone, the pattern every later RISC-V enclave system follows or argues with.

This chapter builds a toy monitor on QEMU, follows an enclave from creation to destruction, then turns to the two problems the pattern leaves open: it cannot scale past a handful of enclaves, and it inherits every leak of the core underneath. Penglai and CURE answer the first with a little hardware; TEESec measured the second.

**Prerequisites:** [PMP as a security boundary](/pmp-as-a-security-boundary) for the matching rules and [the entry budget](/pmp-in-practice-reconfiguration-and-limits#entry-budget), [the SBI](/riscv-boot-sbi-and-device-trees#sbi) for how S-mode calls into M-mode, [SGX measurement](/intel-sgx-enclaves-and-measurement#measurement) for the lifecycle and measurement, and [controlled channels](/attacks-on-enclaves-controlled-channels#controlled-channel) for the attack that enclave-owned page tables answer.

## The Keystone stack {#stack}

Keystone splits the machine into four layers. At the bottom, in M-mode, runs the **security monitor** (SM): it owns the PMP, creates and destroys enclaves, switches between host and enclave, holds the attestation key and signs reports. The paper reports 1.6 thousand lines of code for the monitor proper, on top of the existing M-mode firmware and a cryptographic library. Above it, in S-mode, two things take turns: the untrusted **host operating system**, and inside each enclave a small **runtime** that acts as the enclave's kernel. Keystone's runtime is called Eyrie; a minimal build is 1.8 thousand lines and a fully featured one 3.6 thousand. In U-mode run the untrusted host application and, inside the enclave, the **enclave application** (eapp). The paper's total trusted computing base for an eapp, hardware excluded, is 12 to 15 thousand lines.

![Four horizontal layers. U-mode: a host application on the left, an enclave application on the right. S-mode: the host operating system on the left, the Eyrie runtime on the right. M-mode: one wide box, the security monitor, which owns the PMP. Bottom: the hardware, a RISC-V core with its PMP table and a root of trust. The enclave application, the runtime, the monitor and the hardware are shaded as trusted; the host application and the operating system are marked untrusted. Arrows labelled ecall run from the operating system and from the runtime into the monitor.](figures/keystone-stack.svg)

*Figure 1. The Keystone stack. Everything the enclave trusts is shaded; the operating system is not among it.*

The operating system is hostile: it schedules the enclave, allocates its memory and handles its interrupts, and may lie about all three. The monitor, the runtime, the eapp and the processor are trusted. A physical attacker who reads DRAM is optional in Keystone's model, because unmodified RISC-V cores have no memory encryption.

### Calls into the monitor {#sbi}

The monitor is reached like any M-mode firmware: an `ecall` from S-mode traps into M-mode and the registers say what is wanted. Keystone adds its functions to the [SBI calling convention](/riscv-boot-sbi-and-device-trees#sbi) as an extension of its own, so `a7` names the extension and `a6` the function.

| Caller | Function | What the monitor does |
|---|---|---|
| host OS | create | validate the loaded image and measure it |
| host OS | run | start the enclave and boot its runtime |
| host OS | resume | continue a paused enclave |
| host OS | destroy | zero the memory and free the PMP entries |
| runtime | stop | pause the enclave and hand the core back to the host |
| runtime | exit | end the enclave and return to the host |
| runtime | attest | obtain a signed report |
| runtime | random | obtain 64 random bits |

The monitor knows which world made the trap and refuses the other side's functions: the host cannot attest, the runtime cannot create or destroy.

<Quiz id="q1" />

## PMP as the wall {#pmp-wall}

Three PMP rules from [the PMP chapter](/pmp-as-a-security-boundary#rules) carry this design: the lowest-numbered entry that matches an access decides it, an entry whose lock bit is clear binds S-mode and U-mode only, and an S-mode or U-mode access that matches no entry is denied.

At boot the monitor writes two entries. **Entry 0**, the highest priority, covers the monitor's code, data and stack with every permission bit clear; S-mode and U-mode are shut out, and M-mode ignores the entry because its lock bit is clear. **The last entry**, the lowest priority, covers all of memory with read, write and execute allowed. This is the [open-everything entry](/riscv-pmp#open-entry) of firmware: anything no higher entry claims is permitted.

Each enclave then costs **two entries** in this chapter's layout, which follows the paper's separate entry for the buffer. One covers the **enclave private memory** (EPM), a physically contiguous region holding the runtime, the eapp, their page tables and the enclave's free memory. The other covers the **untrusted shared memory** (UTM), a buffer in host memory through which the two sides pass arguments and results. The enclave entries sit between entry 0 and the last entry, so they take priority over the host's catch-all. Processors of the time had at most 16 M-mode PMP entries, the paper notes, as QEMU's `virt` machine does. With 2 entries reserved for the monitor and the host, 14 remain, and at 2 per enclave the monitor can hold $(16 - 2) / 2 = 7$ enclaves at once. The Keystone repository spends the second entry differently. It puts every enclave's shared buffer on the last entry and rewrites that entry at each switch: all of memory with RWX while the host runs, the running enclave's buffer while the enclave runs. There an enclave costs one entry and a 16-entry core holds 14.

![Sixteen PMP entries numbered 0 to 15, drawn twice side by side. Entry 0 is the monitor with no permissions in both columns. Entries 1 and 2 are enclave A's private memory and shared buffer, entries 3 and 4 enclave B's, entries 5 to 14 are free, and entry 15 is the host's all-memory entry. In the left column, host running, entry 1 shows no permissions, entry 2 is off and entry 15 shows RWX. In the right column, enclave A running, entry 1 shows RWX, entry 2 shows RW and entry 15 shows no permissions.](figures/pmp-layout.svg)

*Figure 2. The 16 entries of the chapter's monitor layout while the host runs and while enclave A runs. Only three configuration bytes change between the two columns.*

**The switch.** When the host asks to run enclave A, the monitor sets A's private entry to read, write and execute, sets A's shared-buffer entry to read and write, and clears every permission bit of the last entry. The host's memory is now out of reach: it matches only the last entry, which denies everything. When the enclave exits or is paused, the monitor reverses the three writes. A switch rewrites three configuration bytes and moves no address register, which is why [the reconfiguration chapter](/pmp-in-practice-reconfiguration-and-limits#toggle) uses it as the example of toggling.

One detail of this layout is easy to get wrong: while the host runs, the shared-buffer entry must be switched off (address mode OFF) rather than left matching with its permission bits clear. The buffer is host memory, so a matching entry 2 with no permissions would be the lowest-numbered match for every host access to it, and the host would fault on its own memory. The private-memory entry should match and deny while the host runs; that is what keeps the host out.

**Several cores.** Every hart has its own PMP table, and a switch changes only the table of the hart that performs it. Creating or destroying an enclave must reach every hart, or the host could read the region from a neighbouring core, so Keystone sends inter-processor interrupts at create and destroy, the only two moments the paper lists where tables must be synchronised.

<Quiz id="q2" />

<Quiz id="q3" />

## A toy monitor on QEMU {#toy-monitor}

The chapter's program builds a monitor of the same shape on QEMU's `virt` machine, with no firmware underneath. RAM begins at 0x80000000 and the monitor takes the first 64 KiB. The host, a bare S-mode program with paging off, lives in 64 KiB starting 1 MiB into RAM. The enclave image is 16 KiB at 0x80200000: a marker word, code, data and stack, with a 4 KiB shared buffer right after it. There is no Eyrie and no eapp: the enclave is one S-mode program, which keeps the switch visible without a page table in the way.

At boot the monitor counts its PMP entries by writing all ones to each address register and reading it back, hashes its own 64 KiB, standing in for what a root of trust would record, and writes entries 0 and 15.

```c id="sm-boot"
static void sm_boot(void) {
    sm_hash = measure(SM_BASE, SM_SIZE);                           /* what the root of trust would record */
    puts_("boot: "); dec(count_pmp_entries()); puts_(" PMP entries; monitor measured, hash "); hex(sm_hash, 16); puts_("\n");
    write_pmpaddr(0, napot(SM_BASE, SM_SIZE));
    set_cfg(0, PERM_NONE);                                         /* entry 0: the monitor, no S/U access, L clear */
    write_pmpaddr(OS_ENTRY, ~0ul);
    set_cfg(OS_ENTRY, PERM_RWX);                                   /* entry 15: all memory, RWX, the host's default */
    puts_("boot: entry 0 = monitor 64 KiB, no access; entry 15 = all memory, RWX\n");
    puts_("boot: entering the host in S-mode\n");
}
```

Creating an enclave takes the two free entries, points them at the regions the host named, sets the private entry to deny and leaves the shared-buffer entry off. Then it measures: every byte of the 16 KiB image goes through the hash. The enclave's initial context is a frame with the program counter at its entry point and the stack pointer at the top of its region.

```c id="sm-create"
static long sm_create(unsigned long epm, unsigned long epm_size, unsigned long utm, unsigned long utm_size) {
    if (enc.state != ST_FREE) return -1;
    if (!aligned(epm, epm_size) || !aligned(utm, utm_size)) return -2;
    if (epm < SM_BASE + SM_SIZE || utm < SM_BASE + SM_SIZE) return -3; /* never carve the monitor itself */
    enc.entry_epm = 1; enc.entry_utm = 2;                          /* the first two free entries of the toy */
    write_pmpaddr(enc.entry_epm, napot(epm, epm_size));
    set_cfg(enc.entry_epm, PERM_NONE);                             /* from now on the host is locked out */
    write_pmpaddr(enc.entry_utm, napot(utm, utm_size));
    set_cfg(enc.entry_utm, OFF);                                   /* the shared buffer stays the host's for now */
    enc.base = epm; enc.size = epm_size;
    enc.hash = measure(epm, epm_size);                             /* the measurement: every byte of the image */
    for (int i = 0; i < 31; i++) enc.ctx.x[i] = 0;
    enc.ctx.pc = (unsigned long)enclave_main;
    enc.ctx.x[1] = (unsigned long)_enclave_stack_top;
    enc.state = ST_STOPPED;
    puts_("create: enclave measured, hash "); hex(enc.hash, 16);
    puts_("; entries "); dec(enc.entry_epm); puts_(" and "); dec(enc.entry_utm); puts_(" taken\n");
    return 0;
}
```

The switch is the three configuration writes of Figure 2 plus a swap of contexts. The trap stub saves all 31 registers and the trap program counter into a frame on entry and restores them on exit, so the frame is the context and a world switch copies one frame out and another in.

```c id="sm-switch"
static void switch_world(struct frame *f, int to_enclave) {
    if (to_enclave) {
        set_cfg(enc.entry_epm, PERM_RWX);                          /* private memory: on */
        set_cfg(enc.entry_utm, PERM_RW);                           /* shared buffer: on */
        set_cfg(OS_ENTRY, PERM_NONE);                              /* everything else: off */
        host_ctx = *f; *f = enc.ctx;                               /* the trap frame is the context */
        puts_("run: entry 1 RWX, entry 2 RW, entry 15 none; entering the enclave\n");
    } else {
        set_cfg(enc.entry_epm, PERM_NONE);                         /* private memory: hidden again */
        set_cfg(enc.entry_utm, OFF);                               /* shared buffer: back to the host's entry */
        set_cfg(OS_ENTRY, PERM_RWX);
        enc.ctx = *f; *f = host_ctx;
        puts_("exit: entry 1 none, entry 2 off, entry 15 RWX; back in the host\n");
    }
    in_enclave = to_enclave;
}
```

The host drives the lifecycle: it reads the enclave region before and after creation, passes a nonce through the shared buffer, runs the enclave, checks the report, destroys it, reads the region again, then reloads the image with one byte changed and repeats.

```c id="host-main"
HOST void host_main(void) {
    volatile unsigned long *utm = (volatile unsigned long *)UTM_BASE;
    const struct report *r = (const struct report *)(UTM_BASE + 0x100);
    unsigned long result, first_hash;
    copy_image(IMAGE_COPY, EPM_BASE);                        /* keep the image: destroy will zero the region */
    peek(m_before);
    sm_call(FN_CREATE, EPM_BASE, EPM_SIZE, UTM_BASE, UTM_SIZE, 0);
    peek(m_after_create);
    utm[0] = 0x1234;                                         /* the nonce, through the shared buffer */
    sm_call(FN_RUN, 0, 0, 0, 0, &result);
    hputs(m_returned); hhex(result, 4); hputs(m_buffer); hhex(utm[1], 4); hputs(m_nl);
    first_hash = r->enclave_hash;
    hputs(r->nonce == 0x1234 ? m_nonce_ok : m_nonce_bad);
    peek(m_after_exit);
    sm_call(FN_DESTROY, 0, 0, 0, 0, 0);
    peek(m_after_destroy);
    copy_image(EPM_BASE, IMAGE_COPY);                        /* reload the image, with one byte changed */
    *(volatile unsigned char *)EPM_BASE ^= 1;
    sm_call(FN_CREATE, EPM_BASE, EPM_SIZE, UTM_BASE, UTM_SIZE, 0);
    utm[0] = 0x1234;
    sm_call(FN_RUN, 0, 0, 0, 0, &result);
    hputs(r->enclave_hash != first_hash ? m_differs : m_same);
    sm_call(FN_DESTROY, 0, 0, 0, 0, 0);
    sm_call(FN_SHUTDOWN, 0, 0, 0, 0, 0);                     /* the monitor powers the machine off */
}
```

The monitor's trap handler prints every fault it sees and skips the faulting instruction, so host and enclave survive their forbidden loads. The first half of the run:

```text id="toy-out-1"
boot: 16 PMP entries; monitor measured, hash dd55e539a31495bf
boot: entry 0 = monitor 64 KiB, no access; entry 15 = all memory, RWX
boot: entering the host in S-mode
host: reading enclave memory before create
host: read 0x5a5a5a5a5a5a5a5a
create: enclave measured, hash 1085e9d76e28f160; entries 1 and 2 taken
host: reading enclave memory after create
host fault: load access fault (mcause 5) at enclave + 0x0000; skipped
host: the load was refused
run: entry 1 RWX, entry 2 RW, entry 15 none; entering the enclave
enclave fault: load access fault (mcause 5) at host + 0x0100; skipped
attest: report = monitor hash, enclave hash, nonce, sealed with the device key
exit: entry 1 none, entry 2 off, entry 15 RWX; back in the host
host: enclave returned 0xd0d3, shared buffer holds 0xd0d3
host: report nonce matches
```

Before creation the enclave region is ordinary RAM and the host reads the marker word. After creation entry 1 matches the region with no permissions, the load traps into the monitor with cause 5, and the host sees its sentinel instead. On `run` the three bytes flip and the enclave starts; its forbidden load into host memory fails the same way, because the catch-all entry now denies everything. The enclave asks for a report, exits, and the host reads the answer from the shared buffer: the enclave's secret combined with the nonce 0x1234 is 0xd0d3, and the report carries the nonce back. The second half:

```text id="toy-out-2"
host: reading enclave memory after exit
host fault: load access fault (mcause 5) at enclave + 0x0000; skipped
host: the load was refused
destroy: enclave memory zeroed; entries 1 and 2 freed
host: reading enclave memory after destroy
host: read 0x0000000000000000
create: enclave measured, hash d291f3b12e258f29; entries 1 and 2 taken
run: entry 1 RWX, entry 2 RW, entry 15 none; entering the enclave
enclave fault: load access fault (mcause 5) at host + 0x0100; skipped
attest: report = monitor hash, enclave hash, nonce, sealed with the device key
exit: entry 1 none, entry 2 off, entry 15 RWX; back in the host
host: second measurement differs from the first
destroy: enclave memory zeroed; entries 1 and 2 freed
shutdown: host asked the monitor to power off
```

After exit the enclave is only paused and its memory stays denied. Destroy zeroes the 16 KiB and frees the entries, after which the host reads zeros. When the host reloads the image with one byte changed, the measurement changes, which is the point of measuring: a verifier compares it with the value it expects.

<details><summary>Full program</summary>

```c title="sm.c"
/* A toy security monitor in the shape of Keystone's: it runs in M-mode, owns the PMP, and offers the host
   (S-mode) and the enclave (also S-mode here) a handful of calls through ecall. Entry 0 hides the monitor,
   the last entry gives the host everything else, and each enclave spends two entries: one on its private
   memory and one on the buffer it shares with the host. The switch flips permissions and never moves an
   address. Measurements use a 64-bit FNV-1a hash and the report is sealed with a keyed hash, both stand-ins
   for the SHA-3 and ed25519 of the real monitor. */
#define UART        ((volatile unsigned char *)0x10000000)
#define SM_BASE     0x80000000ul
#define SM_SIZE     0x10000ul
#define HOST_BASE   0x80100000ul
#define EPM_BASE    0x80200000ul
#define EPM_SIZE    0x4000ul
#define UTM_BASE    0x80204000ul
#define UTM_SIZE    0x1000ul
#define EXT_ENCLAVE 0x454e434cul                          /* "ENCL": the toy's own extension id, in a7 (a real one would sit in the SBI vendor range) */
#define NPMP        16
#define OS_ENTRY    (NPMP - 1)
#define csrr(r) ({ unsigned long v_; asm volatile("csrr %0, " #r : "=r"(v_)); v_; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned long)(v)))

enum { FN_SHUTDOWN = 0, FN_CREATE = 1, FN_RUN = 2, FN_DESTROY = 3, FN_EXIT = 4, FN_ATTEST = 5 };
enum { PERM_NONE = 0x18, PERM_RW = 0x1b, PERM_RWX = 0x1f, OFF = 0x00 };   /* NAPOT configuration bytes */
enum { ST_FREE, ST_STOPPED, ST_RUNNING };
struct frame { unsigned long pc, x[31]; };                /* x[i] is register x(i+1): x[1] is sp, x[9] is a0 */
struct report { unsigned long sm_hash, enclave_hash, nonce, mac; };
struct enclave { int state, entry_epm, entry_utm; unsigned long base, size, hash; struct frame ctx; };

extern void enter_s(unsigned long entry, unsigned long stack);
extern void pass(void);
extern void host_main(void);
extern void enclave_main(void);
extern unsigned long _host_stack_top[], _enclave_stack_top[];

static const unsigned long device_key = 0x6b65797331323334ul;   /* the toy's "hardware-visible secret" */
static unsigned long sm_hash;
static struct enclave enc;
static struct frame host_ctx;
static int in_enclave;

static void puts_(const char *s) { while (*s) *UART = (unsigned char)*s++; }
static void hex(unsigned long v, int digits) { for (int i = 4 * digits - 4; i >= 0; i -= 4) *UART = (unsigned char)"0123456789abcdef"[(v >> i) & 15]; }
static void dec(unsigned long v) { char b[20]; int n = 0; do b[n++] = (char)('0' + v % 10); while (v /= 10); while (n) *UART = (unsigned char)b[--n]; }

static unsigned long fnv1a(const unsigned char *p, unsigned long n, unsigned long h) {
    for (unsigned long i = 0; i < n; i++) { h ^= p[i]; h *= 0x100000001b3ul; }
    return h;
}
static unsigned long measure(unsigned long base, unsigned long size) { return fnv1a((const unsigned char *)base, size, 0xcbf29ce484222325ul); }

/* PMP CSRs take an immediate register number, so each entry needs its own instruction */
#define PMPADDR_CASES(X) X(0) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15)
static void write_pmpaddr(int i, unsigned long v) {
    switch (i) {
#define X(n) case n: csrw(pmpaddr##n, v); break;
    PMPADDR_CASES(X)
#undef X
    }
}
static unsigned long read_pmpaddr(int i) {
    switch (i) {
#define X(n) case n: return csrr(pmpaddr##n);
    PMPADDR_CASES(X)
#undef X
    }
    return 0;
}
static void set_cfg(int i, unsigned long byte) {                   /* RV64: pmpcfg0 holds entries 0-7, pmpcfg2 holds 8-15 */
    int shift = 8 * (i % 8);
    unsigned long mask = 0xfful << shift, v;
    if (i < 8) { v = csrr(pmpcfg0); v = (v & ~mask) | (byte << shift); csrw(pmpcfg0, v); }
    else       { v = csrr(pmpcfg2); v = (v & ~mask) | (byte << shift); csrw(pmpcfg2, v); }
    asm volatile("sfence.vma zero, zero");
}
static unsigned long napot(unsigned long base, unsigned long size) { return (base >> 2) | ((size >> 3) - 1); }

static int count_pmp_entries(void) {                               /* an unimplemented entry reads back zero */
    int n = 0;
    for (int i = 0; i < NPMP; i++) { write_pmpaddr(i, ~0ul); if (read_pmpaddr(i)) n++; write_pmpaddr(i, 0); }
    return n;
}

static void sm_boot(void) {
    sm_hash = measure(SM_BASE, SM_SIZE);                           /* what the root of trust would record */
    puts_("boot: "); dec(count_pmp_entries()); puts_(" PMP entries; monitor measured, hash "); hex(sm_hash, 16); puts_("\n");
    write_pmpaddr(0, napot(SM_BASE, SM_SIZE));
    set_cfg(0, PERM_NONE);                                         /* entry 0: the monitor, no S/U access, L clear */
    write_pmpaddr(OS_ENTRY, ~0ul);
    set_cfg(OS_ENTRY, PERM_RWX);                                   /* entry 15: all memory, RWX, the host's default */
    puts_("boot: entry 0 = monitor 64 KiB, no access; entry 15 = all memory, RWX\n");
    puts_("boot: entering the host in S-mode\n");
}

static int aligned(unsigned long base, unsigned long size) { return size >= 8 && (size & (size - 1)) == 0 && (base & (size - 1)) == 0; }

static long sm_create(unsigned long epm, unsigned long epm_size, unsigned long utm, unsigned long utm_size) {
    if (enc.state != ST_FREE) return -1;
    if (!aligned(epm, epm_size) || !aligned(utm, utm_size)) return -2;
    if (epm < SM_BASE + SM_SIZE || utm < SM_BASE + SM_SIZE) return -3; /* never carve the monitor itself */
    enc.entry_epm = 1; enc.entry_utm = 2;                          /* the first two free entries of the toy */
    write_pmpaddr(enc.entry_epm, napot(epm, epm_size));
    set_cfg(enc.entry_epm, PERM_NONE);                             /* from now on the host is locked out */
    write_pmpaddr(enc.entry_utm, napot(utm, utm_size));
    set_cfg(enc.entry_utm, OFF);                                   /* the shared buffer stays the host's for now */
    enc.base = epm; enc.size = epm_size;
    enc.hash = measure(epm, epm_size);                             /* the measurement: every byte of the image */
    for (int i = 0; i < 31; i++) enc.ctx.x[i] = 0;
    enc.ctx.pc = (unsigned long)enclave_main;
    enc.ctx.x[1] = (unsigned long)_enclave_stack_top;
    enc.state = ST_STOPPED;
    puts_("create: enclave measured, hash "); hex(enc.hash, 16);
    puts_("; entries "); dec(enc.entry_epm); puts_(" and "); dec(enc.entry_utm); puts_(" taken\n");
    return 0;
}

static void switch_world(struct frame *f, int to_enclave) {
    if (to_enclave) {
        set_cfg(enc.entry_epm, PERM_RWX);                          /* private memory: on */
        set_cfg(enc.entry_utm, PERM_RW);                           /* shared buffer: on */
        set_cfg(OS_ENTRY, PERM_NONE);                              /* everything else: off */
        host_ctx = *f; *f = enc.ctx;                               /* the trap frame is the context */
        puts_("run: entry 1 RWX, entry 2 RW, entry 15 none; entering the enclave\n");
    } else {
        set_cfg(enc.entry_epm, PERM_NONE);                         /* private memory: hidden again */
        set_cfg(enc.entry_utm, OFF);                               /* shared buffer: back to the host's entry */
        set_cfg(OS_ENTRY, PERM_RWX);
        enc.ctx = *f; *f = host_ctx;
        puts_("exit: entry 1 none, entry 2 off, entry 15 RWX; back in the host\n");
    }
    in_enclave = to_enclave;
}

static long sm_destroy(void) {
    if (enc.state != ST_STOPPED) return -1;
    for (unsigned long *p = (unsigned long *)enc.base; p < (unsigned long *)(enc.base + enc.size); p++) *p = 0;
    set_cfg(enc.entry_epm, OFF); set_cfg(enc.entry_utm, OFF);
    enc.state = ST_FREE;
    puts_("destroy: enclave memory zeroed; entries 1 and 2 freed\n");
    return 0;
}

static void sm_attest(unsigned long nonce) {
    struct report *r = (struct report *)(UTM_BASE + 0x100);        /* the report goes to the shared buffer */
    r->sm_hash = sm_hash; r->enclave_hash = enc.hash; r->nonce = nonce;
    r->mac = fnv1a((const unsigned char *)r, 3 * sizeof(unsigned long), device_key);
    puts_("attest: report = monitor hash, enclave hash, nonce, sealed with the device key\n");
}

static const char *cause_name(unsigned long c) {
    return c == 1 ? "instruction access fault" : c == 5 ? "load access fault" : c == 7 ? "store access fault" : "other trap";
}

static void report_fault(struct frame *f, unsigned long cause) {
    unsigned long a = csrr(mtval);
    puts_(in_enclave ? "enclave fault: " : "host fault: "); puts_(cause_name(cause));
    puts_(" (mcause "); dec(cause); puts_(") at ");
    if (a >= EPM_BASE && a < EPM_BASE + EPM_SIZE) { puts_("enclave + 0x"); hex(a - EPM_BASE, 4); }
    else if (a >= HOST_BASE && a < HOST_BASE + 0x10000) { puts_("host + 0x"); hex(a - HOST_BASE, 4); }
    else if (a >= SM_BASE && a < SM_BASE + SM_SIZE) { puts_("monitor + 0x"); hex(a - SM_BASE, 4); }
    else { puts_("0x"); hex(a, 16); }
    puts_("; skipped\n");
    f->pc += 4;
}

void sm_trap(struct frame *f) {
    unsigned long cause = csrr(mcause);
    if (cause != 9) { report_fault(f, cause); return; }          /* 9: ecall from S-mode */
    f->pc += 4;
    unsigned long ext = f->x[16], fn = f->x[15];                  /* a7 = extension id, a6 = function id */
    unsigned long a0 = f->x[9], a1 = f->x[10], a2 = f->x[11], a3 = f->x[12];
    if (ext != EXT_ENCLAVE) { f->x[9] = (unsigned long)-1; return; }
    long err = 0;
    if (!in_enclave) {
        switch (fn) {
        case FN_SHUTDOWN: puts_("shutdown: host asked the monitor to power off\n"); pass(); break;
        case FN_CREATE:   err = sm_create(a0, a1, a2, a3); break;
        case FN_RUN:      if (enc.state != ST_STOPPED) { err = -1; break; }
                          enc.state = ST_RUNNING; switch_world(f, 1); return;
        case FN_DESTROY:  err = sm_destroy(); break;
        default:          err = -9;
        }
    } else {
        switch (fn) {
        case FN_EXIT:     enc.state = ST_STOPPED; switch_world(f, 0); f->x[9] = 0; f->x[10] = a0; return;
        case FN_ATTEST:   sm_attest(a0); break;
        default:          err = -9;                                /* the enclave may not create, run or destroy */
        }
    }
    f->x[9] = (unsigned long)err;
}

void sm_main(void) {
    sm_boot();
    enter_s((unsigned long)host_main, (unsigned long)_host_stack_top);
}
```

```c title="host.c"
/* The untrusted host: an "operating system" in S-mode with no page tables. It keeps a copy of the enclave
   image, asks the monitor to create, run and destroy the enclave, and tries to peek. Every string the host
   prints must live in host memory, so the messages are arrays placed in the host's own section. */
#define HOST        __attribute__((section(".host.text"), noinline))
#define HOST_RO     __attribute__((section(".host.rodata")))
#define UART        ((volatile unsigned char *)0x10000000)
#define HOST_BASE   0x80100000ul
#define EPM_BASE    0x80200000ul
#define EPM_SIZE    0x4000ul
#define UTM_BASE    0x80204000ul
#define UTM_SIZE    0x1000ul
#define IMAGE_COPY  (HOST_BASE + 0x4000)                   /* the host keeps the enclave image here */
#define EXT_ENCLAVE 0x454e434cul
enum { FN_SHUTDOWN = 0, FN_CREATE = 1, FN_RUN = 2, FN_DESTROY = 3 };
struct report { unsigned long sm_hash, enclave_hash, nonce, mac; };

static const char m_read[] HOST_RO = "host: reading enclave memory ";
static const char m_before[] HOST_RO = "before create\n";
static const char m_after_create[] HOST_RO = "after create\n";
static const char m_after_exit[] HOST_RO = "after exit\n";
static const char m_after_destroy[] HOST_RO = "after destroy\n";
static const char m_refused[] HOST_RO = "host: the load was refused\n";
static const char m_got[] HOST_RO = "host: read 0x";
static const char m_returned[] HOST_RO = "host: enclave returned 0x";
static const char m_buffer[] HOST_RO = ", shared buffer holds 0x";
static const char m_nonce_ok[] HOST_RO = "host: report nonce matches\n";
static const char m_nonce_bad[] HOST_RO = "host: report nonce differs\n";
static const char m_differs[] HOST_RO = "host: second measurement differs from the first\n";
static const char m_same[] HOST_RO = "host: second measurement equals the first\n";
static const char m_nl[] HOST_RO = "\n";

static inline __attribute__((always_inline)) long sm_call(unsigned long fn, unsigned long x0, unsigned long x1,
                                                           unsigned long x2, unsigned long x3, unsigned long *out) {
    register unsigned long a0 asm("a0") = x0, a1 asm("a1") = x1, a2 asm("a2") = x2, a3 asm("a3") = x3;
    register unsigned long a6 asm("a6") = fn, a7 asm("a7") = EXT_ENCLAVE;
    asm volatile("ecall" : "+r"(a0), "+r"(a1) : "r"(a2), "r"(a3), "r"(a6), "r"(a7) : "memory");
    if (out) *out = a1;
    return (long)a0;
}
HOST static void hputs(const char *s) { while (*s) *UART = (unsigned char)*s++; }
HOST static void hhex(unsigned long v, int digits) {
    for (int i = 4 * digits - 4; i >= 0; i -= 4) { int d = (v >> i) & 15; *UART = (unsigned char)(d < 10 ? '0' + d : 'a' + d - 10); }
}
HOST static void copy_image(unsigned long to, unsigned long from) {
    for (unsigned long i = 0; i < EPM_SIZE; i += 8) *(volatile unsigned long *)(to + i) = *(volatile unsigned long *)(from + i);
}
HOST static void peek(const char *when) {                  /* one load the PMP may refuse; the monitor skips it */
    unsigned long v;
    hputs(m_read); hputs(when);
    asm volatile("li %0, 0xbad\n\tld %0, 0(%1)" : "=&r"(v) : "r"(EPM_BASE) : "memory");
    if (v == 0xbad) hputs(m_refused);
    else { hputs(m_got); hhex(v, 16); hputs(m_nl); }
}

HOST void host_main(void) {
    volatile unsigned long *utm = (volatile unsigned long *)UTM_BASE;
    const struct report *r = (const struct report *)(UTM_BASE + 0x100);
    unsigned long result, first_hash;
    copy_image(IMAGE_COPY, EPM_BASE);                        /* keep the image: destroy will zero the region */
    peek(m_before);
    sm_call(FN_CREATE, EPM_BASE, EPM_SIZE, UTM_BASE, UTM_SIZE, 0);
    peek(m_after_create);
    utm[0] = 0x1234;                                         /* the nonce, through the shared buffer */
    sm_call(FN_RUN, 0, 0, 0, 0, &result);
    hputs(m_returned); hhex(result, 4); hputs(m_buffer); hhex(utm[1], 4); hputs(m_nl);
    first_hash = r->enclave_hash;
    hputs(r->nonce == 0x1234 ? m_nonce_ok : m_nonce_bad);
    peek(m_after_exit);
    sm_call(FN_DESTROY, 0, 0, 0, 0, 0);
    peek(m_after_destroy);
    copy_image(EPM_BASE, IMAGE_COPY);                        /* reload the image, with one byte changed */
    *(volatile unsigned char *)EPM_BASE ^= 1;
    sm_call(FN_CREATE, EPM_BASE, EPM_SIZE, UTM_BASE, UTM_SIZE, 0);
    utm[0] = 0x1234;
    sm_call(FN_RUN, 0, 0, 0, 0, &result);
    hputs(r->enclave_hash != first_hash ? m_differs : m_same);
    sm_call(FN_DESTROY, 0, 0, 0, 0, 0);
    sm_call(FN_SHUTDOWN, 0, 0, 0, 0, 0);                     /* the monitor powers the machine off */
}
```

```c title="enclave.c"
/* The enclave: code, data and stack inside its 16 KiB region. It runs in S-mode, reads a nonce from the shared
   buffer, computes with a secret the host must never see, tries one forbidden load, asks the monitor for an
   attestation report and exits through the monitor. */
#define ENCLAVE     __attribute__((section(".enclave.text"), noinline))
#define HOST_BASE   0x80100000ul
#define UTM_BASE    0x80204000ul
#define EXT_ENCLAVE 0x454e434cul
enum { FN_EXIT = 4, FN_ATTEST = 5 };

const unsigned long enclave_marker __attribute__((section(".enclave.marker"), used)) = 0x5a5a5a5a5a5a5a5a;      /* a recognisable first word */
static const unsigned long secret __attribute__((section(".enclave.rodata"))) = 0x5ec2e7;

static inline __attribute__((always_inline)) long enclave_call(unsigned long fn, unsigned long x0) {
    register unsigned long a0 asm("a0") = x0, a6 asm("a6") = fn, a7 asm("a7") = EXT_ENCLAVE;
    asm volatile("ecall" : "+r"(a0) : "r"(a6), "r"(a7) : "memory");
    return (long)a0;
}

ENCLAVE void enclave_main(void) {
    volatile unsigned long *utm = (volatile unsigned long *)UTM_BASE;
    unsigned long nonce = utm[0];
    unsigned long answer = (secret ^ nonce) & 0xffff;          /* a result that depends on the secret */
    utm[1] = answer;                                           /* out through the shared buffer */
    unsigned long peeked = *(volatile unsigned long *)(HOST_BASE + 0x100);   /* the host's memory: refused */
    (void)peeked;
    enclave_call(FN_ATTEST, nonce);                            /* the report lands in the shared buffer */
    enclave_call(FN_EXIT, answer);
    for (;;) ;
}
```

```asm title="start.S"
# Reset, the drop into S-mode and the trap stub of the toy security monitor (RV64, no C extension,
# so a faulting load or store is 4 bytes and the monitor can skip it with mepc + 4).
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        la   t0, trap_entry
        csrw mtvec, t0
        csrw medeleg, zero            # every trap from S-mode and U-mode lands in the monitor
        csrw mideleg, zero
        csrw satp, zero
        call sm_main
        j    pass

# enter_s(a0 = entry, a1 = stack top): first entry into the host, in S-mode; never returns
        .globl enter_s
enter_s:
        csrw mepc, a0
        li   t0, 0x1800
        csrc mstatus, t0
        li   t0, 0x0800
        csrs mstatus, t0              # MPP = S
        la   t0, _stack_top
        csrw mscratch, t0             # the stack the trap stub switches to
        mv   sp, a1
        mret

        .align 4
trap_entry:                           # every trap lands here, in M-mode; the frame is the context
        csrrw sp, mscratch, sp        # sp = monitor stack, mscratch = the trapped code's sp
        addi sp, sp, -256
        sd   x1, 8(sp)
        csrr x1, mscratch
        sd   x1, 16(sp)               # slot 2: the trapped code's sp
        sd   x3, 24(sp)
        sd   x4, 32(sp)
        sd   x5, 40(sp)
        sd   x6, 48(sp)
        sd   x7, 56(sp)
        sd   x8, 64(sp)
        sd   x9, 72(sp)
        sd   x10, 80(sp)
        sd   x11, 88(sp)
        sd   x12, 96(sp)
        sd   x13, 104(sp)
        sd   x14, 112(sp)
        sd   x15, 120(sp)
        sd   x16, 128(sp)
        sd   x17, 136(sp)
        sd   x18, 144(sp)
        sd   x19, 152(sp)
        sd   x20, 160(sp)
        sd   x21, 168(sp)
        sd   x22, 176(sp)
        sd   x23, 184(sp)
        sd   x24, 192(sp)
        sd   x25, 200(sp)
        sd   x26, 208(sp)
        sd   x27, 216(sp)
        sd   x28, 224(sp)
        sd   x29, 232(sp)
        sd   x30, 240(sp)
        sd   x31, 248(sp)
        csrr t0, mepc
        sd   t0, 0(sp)                # slot 0: the pc to return to
        mv   a0, sp
        call sm_trap                  # C: service call, fault report or world switch (may rewrite the frame)
        ld   t0, 0(sp)
        csrw mepc, t0
        ld   t0, 16(sp)
        csrw mscratch, t0             # the sp of the code we return to
        ld   x1, 8(sp)
        ld   x3, 24(sp)
        ld   x4, 32(sp)
        ld   x5, 40(sp)
        ld   x6, 48(sp)
        ld   x7, 56(sp)
        ld   x8, 64(sp)
        ld   x9, 72(sp)
        ld   x10, 80(sp)
        ld   x11, 88(sp)
        ld   x12, 96(sp)
        ld   x13, 104(sp)
        ld   x14, 112(sp)
        ld   x15, 120(sp)
        ld   x16, 128(sp)
        ld   x17, 136(sp)
        ld   x18, 144(sp)
        ld   x19, 152(sp)
        ld   x20, 160(sp)
        ld   x21, 168(sp)
        ld   x22, 176(sp)
        ld   x23, 184(sp)
        ld   x24, 192(sp)
        ld   x25, 200(sp)
        ld   x26, 208(sp)
        ld   x27, 216(sp)
        ld   x28, 224(sp)
        ld   x29, 232(sp)
        ld   x30, 240(sp)
        ld   x31, 248(sp)
        addi sp, sp, 256
        csrrw sp, mscratch, sp        # sp = that code's sp, mscratch = monitor stack again
        mret

        .include "exit.S"
```

</details>

## Lifecycle and attestation {#lifecycle}

The toy skips three things that make the real lifecycle interesting: the enclave has page tables, the measurement has to be reproducible, and the report has to convince someone who was not there; compare the [SGX lifecycle](/intel-sgx-enclaves-and-measurement#lifecycle).

**Create.** The host operating system allocates a contiguous physical region, loads the runtime and the eapp into it, builds the enclave's initial page tables inside it, then calls create. The monitor walks and checks the page tables: every mapping must point inside the region, and no physical page may be mapped twice. It then hashes every page's contents together with its virtual address and the enclave's configuration, using SHA-3; hashing virtual rather than physical addresses makes the measurement independent of where in RAM the operating system placed the enclave. Finally the monitor claims the PMP entries.

**Run, stop and resume.** The monitor switches the PMP and enters the runtime, which finishes the enclave's virtual memory setup and starts the eapp. From then on the enclave owns its page tables: the operating system never sees an enclave page fault, which is why Keystone enclaves escape [the controlled-channel attack](/attacks-on-enclaves-controlled-channels#controlled-channel) that a page-fault-watching OS mounts on SGX. An interrupt during enclave execution is delegated to the runtime, which saves what it needs and calls stop; the monitor then saves the enclave's registers, switches the PMP back and returns to the host, which later calls resume. A paused enclave's memory stays denied throughout.

**Exit and destroy.** The runtime calls exit when the eapp finishes. The host calls destroy, and the monitor zeroes the region before handing it back and frees its entries; the paper measures the zeroing at 4 to 11 thousand cycles per page.

![A sequence diagram with three lifelines: host OS, security monitor, enclave. Step 1, create: the monitor validates the page tables, measures the image and claims two PMP entries. Step 2, run: the monitor flips three entries and enters the enclave. Step 3, attest with a nonce: the monitor signs a report. Step 4, exit: the monitor flips the entries back and returns the result to the host. Step 5, destroy: the monitor zeroes the region and frees the entries. A note says that create and destroy also interrupt the other harts.](figures/enclave-switch.svg)

*Figure 3. One enclave's life, from the host's first call to the monitor's last. The PMP changes at steps 2 and 4 are local to the hart; steps 1 and 5 reach every hart.*

### The attestation chain {#attestation}

Attestation answers a remote party's question: which code is running inside this enclave, on which monitor, on a genuine device? Keystone builds the answer in two steps, one at every reset and one on demand.

At reset the [**root of trust**](/secure-boot-and-chains-of-trust#root-and-chain), a first-stage bootloader in on-chip ROM or a hardware engine, does four things before any other code runs: it measures the monitor image, generates a fresh attestation key pair from a secure random source, stores it in the monitor's private memory, and signs the monitor's measurement together with the new public key with a secret only the hardware can see. The device secret never leaves the root of trust; the monitor holds a key that was vouched for once, at boot.

On demand the monitor produces a **report** containing the monitor's measurement, the enclave's measurement and [a small block of data the enclave chooses](/sgx-attestation-and-sealing#local), typically a nonce from the verifier or the public half of a key exchange, so the report cannot be replayed and can start a secure channel. The monitor signs the report with its attestation key; Keystone uses ed25519. The verifier checks two signatures, the root of trust's over the monitor measurement and public key, and the monitor's over the report, and compares both measurements with the values it expected. In the toy the signature is a keyed hash and the host checks only the nonce; in the real system the host verifies nothing, since it is the party being kept out.

On the paper's boards, measuring dominated creation at 2 million to 7 million cycles per page, because SHA-3 ran in software; signing a report took 0.7 million to 1.6 million cycles for the same reason; and a switch between host and enclave, the frequent operation, took 1.8 thousand to 2.6 thousand cycles.

<Quiz id="q4" />

<Quiz id="q5" />

## Why Keystone stops at a handful of enclaves {#scaling}

Interviewers like to ask why a monitor-plus-PMP design cannot run hundreds of enclaves. The answer has four parts.

First, the **entry budget**. The PMP specification allows 0, 16 or 64 entries and common cores implement 16 or fewer; two are spoken for and each enclave needs one or two, so 7 enclaves can coexist on a 16-entry core in this chapter's layout (14 in the repository's) and 3 on an 8-entry Rocket. The budget has [its own section](/pmp-in-practice-reconfiguration-and-limits#entry-budget).

Second, **contiguity**. A PMP entry describes one contiguous physical range, and a NAPOT entry additionally wants a power-of-two size at matching alignment. An enclave's memory therefore must be one block allocated up front; it cannot grow a page at a time, and a system with fragmented free memory may be unable to create an enclave that would fit in total.

Third, **cross-core cost**. Every creation and destruction interrupts every other hart to update its table, and the paper observed that both took longer on the four-core board than on the single-core FPGA designs.

Fourth, **no memory encryption**. The region is protected by an access check inside the core and by nothing else. Anyone who reaches DRAM another way, through [a bus master without an IOPMP](/iopmp-protection-for-bus-initiators#why), a cold-boot reading or an [aliasing attack](/memory-aliasing-attacks-on-pmp), reads enclave memory in the clear. Keystone's answer, where the board offers it, is on-chip scratchpad RAM, which is small.

<Quiz id="q6" />

## Penglai: guarded page tables {#penglai}

In 2021, Feng, Lu, Du, Yang, Jiang, Xia, Zang and Chen presented Penglai at OSDI, a RISC-V enclave system built to remove the first two limits. Their observation: the monitor must know who owns each physical page and ensure the host's page tables never map a page the host does not own.

An **ownership record** does the first part: the monitor keeps a status for every physical page, host, enclave or monitor metadata, and only the monitor writes it. The expensive way to use such a record is a second lookup on every memory access, which the paper says costs 25.2 percent on average; Penglai avoids it with its **guarded page table**. All host page tables must live in one physical region, the host page table area, whose bounds sit in two new registers that only the monitor writes. The hardware page-table walker is extended to check, at every level, that the table page it is about to read lies inside that area, and to raise an exception to the monitor if it does not. The area itself is covered by a PMP entry, so the host cannot write a page-table entry directly; it asks the monitor, which writes the entry only if the target page belongs to the host.

Together the two give the guarantee: no host page table maps a secure page, because every entry was written by the monitor after an ownership check, and no table outside the area is ever walked. The monitor flushes TLB entries when ownership changes and at enclave switches, so a stale translation cannot keep a mapping alive, and the hardware traps if the host turns address translation off while the area registers are set. Enclaves run in U-mode with page tables the monitor maintains outside the host area. Any page can now be secure or not, without a PMP entry per enclave, and the only contiguous range left is the page-table area, small compared with the memory it describes.

![Left: physical memory as a column of pages. A small band near the bottom is the host page table area, covered by one PMP entry and holding the host's page tables. Above it, pages are coloured by owner, host, enclave A, enclave B and monitor, mixed freely. Right: the page-table walker checks each table page against the two area registers before reading it, and a table page outside the area raises an exception. Below, an arrow from the host OS to the monitor labelled map request, and one from the monitor to the area labelled write entry after ownership check.](figures/guarded-page-table.svg)

*Figure 4. Penglai's guarded page table. The host's tables are penned into one area that the walker refuses to leave, and only the monitor writes into it.*

A short model shows both checks: the host asks the monitor to map a page or link a table, a direct write to the area traps, and the walker refuses a table page outside the area. The model has 64 physical pages: the host page table area is pages 2 to 5, enclave A owns pages 40 to 47, the monitor owns pages 48 and 49, and every other page belongs to the host. Page 2 holds the root table; a request written as VPN 7.1 means index 7 in the root table and then index 1 in the table that entry points to, so a walk for it reads two table pages.

```python id="gpt-model"
def monitor_map(table, idx, page):
    """the host asks for a leaf entry; the monitor grants it only for a host-owned page"""
    global granted, refused
    if owner[page] != 'host':
        refused += 1
        return 'refused (page %d belongs to %s)' % (page, owner[page])
    tables[table][idx] = ('leaf', page)
    granted += 1
    return 'granted (page %d belongs to the host)' % page


def monitor_link(table, idx, next_table):
    """the host asks for a pointer to a next-level table; that table must lie in the HPT area"""
    global granted, refused
    if next_table not in HPT_AREA:
        refused += 1
        return 'refused (page %d is outside the HPT area)' % next_table
    tables[table][idx] = ('table', next_table)
    granted += 1
    return 'granted'
```

```text id="gpt-out"
map VPN 5 -> page 12: granted (page 12 belongs to the host)
map VPN 6 -> page 42: refused (page 42 belongs to enclave A)
link VPN 7 -> table at page 3: granted
map VPN 7.1 -> page 13: granted (page 13 belongs to the host)
link VPN 8 -> table at page 30: refused (page 30 is outside the HPT area)
host writes page 3 directly: trap (page 3 is in the HPT area)
walk VPN 5 from root page 2: page 12 after 1 level(s), every table page in the HPT area
walk VPN 7.1 from root page 2: page 13 after 2 level(s), every table page in the HPT area
walk VPN 5 from root page 30: fault (table page 30 is outside the HPT area)
5 requests to the monitor: 3 granted, 2 refused
Keystone with 16 PMP entries: (16 - 2) / 2 = 7 enclaves at once
guarded page table, 1 GiB: 262144 pages, 64 KiB of status bits, any page can be secure
guarded page table, 16 GiB: 4194304 pages, 1024 KiB of status bits, any page can be secure
```

The last three lines put the scaling in numbers. Keystone's budget on 16 entries is 7 enclaves in the chapter's layout, while the guarded page table's bookkeeping grows with memory, two status bits per page in this model, 64 KiB for 1 GiB and 1 MiB for 16 GiB, and the number of enclaves is bounded by memory and the monitor's tables rather than by the core.

<details><summary>Full program</summary>

```python title="gpt_model.py"
"""A model of Penglai's guarded page table: 64 physical pages, an ownership record per page, a host page-table
area (HPT area) that only the monitor writes, and a page-table walker that refuses any table page outside it.
The host never touches a page table directly: it asks the monitor, which checks the ownership of the target
page. Everything is deterministic; there is no randomness in this model."""
PAGES = 64                                   # physical pages of 4 KiB in the model
HPT_AREA = range(2, 6)                       # pages 2 to 5: the only place a host page table may live
owner = ['host'] * PAGES
for p in range(40, 48):
    owner[p] = 'enclave A'
for p in range(48, 50):
    owner[p] = 'monitor'
for p in HPT_AREA:
    owner[p] = 'HPT area'
tables = {p: {} for p in HPT_AREA}           # table page -> {index: ('leaf', page) | ('table', page)}
granted = refused = 0


def monitor_map(table, idx, page):
    """the host asks for a leaf entry; the monitor grants it only for a host-owned page"""
    global granted, refused
    if owner[page] != 'host':
        refused += 1
        return 'refused (page %d belongs to %s)' % (page, owner[page])
    tables[table][idx] = ('leaf', page)
    granted += 1
    return 'granted (page %d belongs to the host)' % page


def monitor_link(table, idx, next_table):
    """the host asks for a pointer to a next-level table; that table must lie in the HPT area"""
    global granted, refused
    if next_table not in HPT_AREA:
        refused += 1
        return 'refused (page %d is outside the HPT area)' % next_table
    tables[table][idx] = ('table', next_table)
    granted += 1
    return 'granted'


def host_direct_write(page):
    """a plain store by the host; the PMP entry over the HPT area makes it a trap"""
    if owner[page] != 'host':
        return 'trap (page %d is in the %s)' % (page, owner[page])
    return 'stored'


def walk(root, path):
    """the hardware walker: every table page it touches must be in the HPT area"""
    table = root
    for level, idx in enumerate(path):
        if table not in HPT_AREA:
            return 'fault (table page %d is outside the HPT area)' % table
        kind, page = tables.get(table, {}).get(idx, ('none', None))
        if kind == 'leaf':
            return 'page %d after %d level(s), every table page in the HPT area' % (page, level + 1)
        if kind == 'none':
            return 'page fault (no entry)'
        table = page
    return 'fault (walk ran out of levels)'


print('map VPN 5 -> page 12:', monitor_map(2, 5, 12))
print('map VPN 6 -> page 42:', monitor_map(2, 6, 42))
print('link VPN 7 -> table at page 3:', monitor_link(2, 7, 3))
print('map VPN 7.1 -> page 13:', monitor_map(3, 1, 13))
print('link VPN 8 -> table at page 30:', monitor_link(2, 8, 30))
print('host writes page 3 directly:', host_direct_write(3))
print('walk VPN 5 from root page 2:', walk(2, [5]))
print('walk VPN 7.1 from root page 2:', walk(2, [7, 1]))
print('walk VPN 5 from root page 30:', walk(30, [5]))
print('%d requests to the monitor: %d granted, %d refused' % (granted + refused, granted, refused))

ENTRIES = 16
print('Keystone with %d PMP entries: (%d - 2) / 2 = %d enclaves at once' % (ENTRIES, ENTRIES, (ENTRIES - 2) // 2))
for gib in (1, 16):
    pages = gib * 2**30 // 4096
    status_kib = pages * 2 // 8 // 1024                       # two status bits per page
    print('guarded page table, %d GiB: %d pages, %d KiB of status bits, any page can be secure' % (gib, pages, status_kib))
```

</details>

Penglai's second primitive addresses the fourth limit. A **Mountable Merkle Tree** gives enclave memory encryption and integrity without a tree over all of RAM: memory is covered by sub-trees of 4 MB each, the memory controller keeps 32 sub-tree roots on chip and mounts the one it needs on demand, and the roots of inactive sub-trees live in a protected metadata zone of about 2 MB that covers up to 512 GB. A third mechanism, shadow fork, starts a new enclave by forking a measured template instead of loading and measuring from scratch, which cuts the startup latency of a 16 MB enclave by three orders of magnitude and speeds up a MapReduce workload by 3.6 times.

The reported costs: the monitor is 6,399 lines; the hardware changes add 0.81 percent of lookup tables and 0.73 percent of flip-flops to a Rocket core on a Xilinx VC707 board, without the tree or encryption; CPU-bound benchmarks run at native speed and Redis, a memory-bound one, loses about 5 percent; the prototype hosts thousands of concurrent enclaves. The price is a hardware change, small but real: Penglai runs only on cores built with the extended walker and the area registers, where Keystone runs on any core with PMP.

<Quiz id="q7" />

## CURE: enclave identifiers on the bus {#cure}

In 2021, Bahmani, Brasser, Dessouky, Jauernig, Klimmek, Sadeghi and Stapf presented CURE at USENIX Security, with a different diagnosis: one enclave type does not fit every use, peripherals and DMA are left out, and cache side channels are an afterthought. CURE's hardware primitive is an **enclave identifier** that travels with every bus transaction. Each hart has an `eid` register that only the monitor writes, at setup, teardown and every switch; the identifier rides on the on-chip bus, and filters at the memory controller, at each peripheral and in front of each DMA device decide by identifier which regions a transaction may touch. The prototype uses 4 bits, so 16 identifiers, of which 0 is the operating system, one the monitor and one the firmware, leaving 13 for enclaves.

Three enclave types follow. **User-space enclaves** protect one process and keep their page tables inside enclave memory, which removes [the controlled channel](/attacks-on-enclaves-controlled-channels#defences); the OS still schedules them. **Kernel-space enclaves** contain their own runtime kernel and can own peripherals and cores exclusively, so a sensor or an accelerator can be bound to one enclave with no DMA from elsewhere reaching it. **Sub-space enclaves** isolate part of a privilege level from the rest of it; CURE runs its own monitor as one, separating the 544 lines of enclave management code from the rest of the M-mode firmware. Against cache attacks, CURE flushes the core-private caches at every switch and partitions the shared cache by ways assigned to enclaves by identifier; the partitioning logic added 516 lookup tables and 214 registers, 1.8 percent of the L2 cache logic. Across the paper's benchmarks the geometric mean overhead is 15.33 percent, most of it from flushing and from the kernel-space enclaves' heavier switches.

## Attacks on PMP enclaves {#attacks}

A PMP enclave is an access check in front of memory; an attack on it either goes around the check or leaks what it protects through a side channel.

**Cache side channels.** Keystone's monitor partitions nothing by default: enclave and host share the caches, and a host on another core can run [Prime+Probe](/evict-time-and-prime-probe) against the enclave's last-level cache sets. The paper offers a plugin for boards whose cache controller supports way masking, as the FU540's does: the enclave gets ways of its own while it runs, flushed at the switch, and the host cannot insert lines into them; the evaluation grants the enclave 8 of the 16 ways. The protection is optional and costs cache capacity.

**The core underneath.** In 2023, Ghaniyoun, Barber, Xiao, Zhang and Teodorescu presented TEESec at ISCA: a framework that runs a TEE's monitor and software on the register-transfer-level simulation of a core, before silicon, and searches the logs for enclave data and metadata anywhere they should not be. They state two principles. P1: no enclave data may be fetched into or remain in any microarchitectural structure when the core is not running the enclave. P2: microarchitectural state that enclave execution influenced must not affect code outside the enclave. The framework has three parts: a verification plan that lists every path by which data can enter a structure, explicit loads and stores and implicit prefetches and page walks; a constructor that assembles small test gadgets, 8 for setup, 12 for seeding and priming and 15 for the access paths, into 585 test cases; and an analysis of the logs that flags violations. They ran Keystone on two open out-of-order cores, BOOM and XiangShan, and found 10 distinct violations.

![Four boxes left to right. Verification plan: all memory access paths, explicit and implicit, and the monitor's functions. Gadget constructor: setup, helper and access gadgets assembled into test cases. RTL simulation: the core running Keystone and the test cases, logging every structure. Analysis: search the logs for enclave data and metadata outside enclave mode. Below, two rows of findings: eight data leaks D1 to D8 in the line fill buffer, register file and store buffer, and two metadata leaks M1 and M2 in the performance counters and the branch target buffer.](figures/teesec-flow.svg)

*Figure 5. TEESec runs the TEE on the core's own RTL and reads the logs. Ten violations of two principles on two cores.*

Eight violations leaked data and two leaked metadata.

- **D1.** BOOM's next-line prefetcher fetched the line after an accessible one into the [line fill buffer](/memory-pipeline-for-attackers#fill-buffers) with no PMP check, so a host load at the end of a page next to enclave memory pulled enclave data in.
- **D2.** A host that points its root page-table register at enclave memory makes the hardware walker read it; the walk faults, but on BOOM the request was not squashed and the line arrived in the fill buffer.
- **D3.** When the monitor zeroed a destroyed enclave, the stores missed in the L1 and stale lines sat in the fill buffer after the switch back to the host.
- **D4 to D7, on both cores.** When a load hits a PMP-protected line already in the L1, the cache request goes out in the same cycle as the fault and cannot be squashed, so the secret is forwarded to dependent instructions and written to the register file before the exception is handled. This leaked in every direction: enclave to host, monitor to host, enclave to enclave and host to enclave.
- **D8.** XiangShan's store buffer answered host loads with pending enclave stores after a switch.
- **M1.** No performance counter is reset at a switch, so a host that primes the counters, enters the enclave, interrupts it and reads them learns its control flow and access pattern.
- **M2.** The [branch target buffer](/branch-predictors-for-attackers#btb) tags only some address bits, so a host branch collides with an enclave branch in the same entry, and timing it afterwards tells the host whether the enclave branch was taken.

The paper's countermeasures map onto the findings. Flushing the fill buffer at a switch answers D3 and flushing the store buffer answers D8; clearing or tagging the counters and the predictor answers M1 and M2; serialising the PMP check with the cache access, or running both in parallel and zeroing the returned data when the check fails, answers D2 and D4 to D8, and XiangShan already does this for walker requests and lines that miss in L1, which is why it showed no D2; it showed no D1 because it has no L1 prefetcher. D1 is the case no flush can fix: the prefetcher brings the data in while the host is running, after the switch, so only a permission check on prefetches removes it. The paper leaves the performance cost of these changes to future work. The lesson for a monitor designer is that PMP decides whether a load, store or fetch may complete, while an out-of-order core also prefetches and walks page tables unchecked, and lets a faulting load's data travel before the fault lands.

**Faults and aliases.** Two attacks on the wall itself have their own chapters. A monitor that rewrites PMP bytes on every switch gives a fault-injection attacker a moment to skip the write and leave the host with the enclave's permissions; [the chapter on faults against isolation](/faults-against-pmp-and-isolation) follows the published attack. And PMP checks the address the core presents, so a second address that reaches the same DRAM cell bypasses it; [the aliasing chapter](/memory-aliasing-attacks-on-pmp) shows how far that goes against OpenSBI and Keystone firmware.

<Quiz id="q8" />

## Where the pattern is heading {#beyond}

Keystone's monitor is unmodified-hardware isolation at its limit: a handful of contiguous regions, no encryption, and whatever the core leaks. Penglai and CURE each add a little hardware to lift one wall. The standards track has taken the same turn: RISC-V's confidential-computing design, CoVE, keeps the M-mode monitor but gives it supervisor domains and a memory tracking table in place of PMP entries, so that isolated worlds are counted in pages; it appears [with Intel TDX and Arm CCA](/confidential-vms-tdx-cca-cove#cove), the designs it borrows from. The next chapter turns to [AMD SEV](/confidential-vms-amd-sev), where the protected unit is a whole virtual machine and the memory is encrypted.

A last exercise on the toy. Suppose the monitor's exit path were changed to clear the shared-buffer entry's permission bits instead of switching it off. Predict what happens to the host's next access to the buffer, the load of the enclave's answer right after the run call returns.

> [!SOLUTION] Show solution
>
> 1. The host's load targets the shared buffer. Entry 2 is now in NAPOT mode over exactly that buffer with R, W and X clear; entry 15 also matches, with everything allowed.
> 2. The lowest-numbered matching entry decides, so entry 2 decides.
> 3. Entry 2 has R clear and the access comes from S-mode, so the load is denied: a load access fault, cause 5, which the monitor reports as a host fault and skips, and the report loads that follow fail the same way.
> 4. The host prints whatever the register held instead of the answer, and the buffer stays unreachable until destroy switches entry 2 off. The fix is what the monitor does: while the host runs, the shared-buffer entry is OFF and the catch-all entry decides.

## Sources {#sources}

- [Keystone, Lee et al., EuroSys 2020](https://doi.org/10.1145/3342195.3387532)
- [Penglai, Feng et al., OSDI 2021](https://www.usenix.org/conference/osdi21/presentation/feng)
- [CURE, Bahmani et al., USENIX Security 2021](https://www.usenix.org/conference/usenixsecurity21/presentation/bahmani)
- [TEESec, Ghaniyoun et al., ISCA 2023](https://doi.org/10.1145/3579371.3589070)
