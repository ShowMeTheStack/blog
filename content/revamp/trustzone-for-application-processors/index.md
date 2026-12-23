---
title: "Arm TrustZone on Application Processors: Worlds, EL3, the TZASC and OP-TEE"
slug: "trustzone-for-application-processors"
date: "2026-12-23"
updated: "2026-12-23"
description: "TrustZone splits an Arm application processor into a Secure and a Non-secure world that share the cores, the memory and the bus. This chapter covers the two security states and EL3, the SMC world switch, the NS bit and the address space controller, OP-TEE and a trusted-application call, the attack classes that have hit TrustZone systems, and the Realm extension that followed."
tags: [hardware-security, arm, trustzone, el3, secure-monitor, smc, tzasc, op-tee, tee, boomerang, clkscrew]
series: "Hardware Security"
series_order: 45
teaches: [hws-trustzone-a-worlds, hws-el3-secure-monitor, hws-tzasc-and-ns-bit, hws-op-tee-architecture, hws-trustzone-attack-classes]
mentions: [hws-amba-axi-ahb-apb, hws-tee-design-space]
prerequisites: [microcontroller-tees]
merged_from: []
---

A phone keeps a few things its operating system should never be able to read: the keys behind its payment and streaming apps, the fingerprint templates, the key that checks firmware updates. The operating system has millions of lines of code and a long history of exploits, so the keys cannot live under its control. Arm's answer for application processors, **TrustZone**, present since the Armv6 generation, runs a second, smaller software stack on the same cores and gives the hardware two labels for everything, Secure and Non-secure. Memory, peripherals, interrupts and bus transactions all carry one of the two, and the Non-secure side can never touch anything labelled Secure.

A small monitor, trusted OS and Non-secure program run on an emulated Cortex-A53 so that each step of a world switch is visible.

**Prerequisites:** [TEEs for microcontrollers](/microcontroller-tees#esp-tee) for a REE-to-TEE service call, the [TEE vocabulary](/trusted-execution-environments-concepts#vocabulary), and the [TrustZone-M chapter](/trustzone-m) for the microcontroller variant, which this chapter contrasts with several times; the [TEE concepts chapter](/trusted-execution-environments-concepts#five-ways) places TrustZone among the five ways to build a TEE.

## Two worlds and four exception levels {#worlds}

An Armv8-A core has four exception levels. EL0 runs applications, EL1 an operating system kernel, EL2 a hypervisor and EL3 the most privileged firmware. The Security Extension adds a second dimension: the core is at every moment in one of two **security states**, Secure or Non-secure, independent of the exception level; together they give the grid of Figure 1. The Non-secure half is the **Normal world**: a hypervisor at EL2, Linux or Android at EL1, apps at EL0. The Secure half is the **Secure world**: a trusted OS at Secure EL1 and trusted applications at Secure EL0. EL3 belongs to the Secure side and hosts the **Secure Monitor**, the only code that moves the core from one world to the other.

![A grid with Secure world on the left and Normal world on the right and rows EL3, EL2, EL1, EL0. EL3 spans both columns as the Secure Monitor, always Secure, whose SCR_EL3.NS bit picks the world below. Secure EL2 is the optional partition manager since Armv8.4 and Normal EL2 the hypervisor. Secure EL1 holds the trusted OS and Normal EL1 the rich OS kernel with the TEE driver. Secure EL0 holds the trusted applications and Normal EL0 the applications with libteec and tee-supplicant. A note says that crossing between the worlds happens only through EL3: SMC in, ERET out.](figures/worlds-el.svg)

*Figure 1. Security state and exception level are independent. EL3 is always Secure; the NS bit it keeps decides which world the levels below it belong to.*

One bit chooses the world for everything below EL3. The Secure Configuration Register `SCR_EL3` has a bit called **NS**: when it is 0, EL0 and EL1 (and EL2, on cores that implement Secure EL2 and enable it) are in the Secure state, and when it is 1 they are Non-secure. Only EL3 can write this register, so a kernel exploit in the Normal world cannot flip itself into the Secure world. Secure EL2 arrived with Armv8.4, so that a Secure partition manager can keep several trusted OSes apart.

The security state is also an address bit. The system has two **physical address spaces**, one Secure and one Non-secure, and every memory access carries one extra address bit beyond the physical address, the NS attribute, that says which one it targets. The rules are the same ones the [TrustZone-M chapter](/trustzone-m#states) gave, now expressed through translation tables:

- Code in the Non-secure state can only reach the Non-secure address space. Its translation tables have no say in the matter: whatever they contain, the output address is Non-secure.
- Code in the Secure state can reach both. Each translation table entry has an NS bit that selects the Non-secure or the Secure address space for that page, so the trusted OS maps the Normal world's buffers with NS set and its own memory with NS clear. With the MMU off, Secure accesses go to the Secure address space.

Whether the two labels land on the same DRAM cells is decided outside the core, by the bus components of the [TZASC section](#bus): typically most DRAM answers to both labels, a slice at the top only to Secure transactions, and a few peripherals (the crypto engine, the fuse controller, the secure timer) only to Secure ones.

Keep the two TrustZones apart. On a Cortex-M with [TrustZone-M](/trustzone-m) the security state follows the address of the executing instruction, a crossing is a function call through an `SG` instruction, and there is no monitor. On an application processor the state is a register bit owned by EL3, a crossing is an `SMC` exception into the monitor, and the monitor saves and restores the register file by hand. `SG`, `NSC` and `SAU` belong to the first design, `SMC`, `EL3` and `SCR_EL3.NS` to the second.

<Quiz id="q1" />

## The Secure Monitor: SMC and the world switch {#monitor}

A world switch is a privilege change plus a context switch, and the `SMC` (Secure Monitor Call) instruction starts it. The Normal world's kernel or the trusted OS executes it; it traps to EL3 as a synchronous exception, and the monitor reads the exception class in `ESR_EL3` to learn why it was entered: the code is 0x17 for an `SMC` executed in AArch64 and 0x13 for one executed in AArch32. A second `SCR_EL3` bit, SMD, lets the monitor disable `SMC` from the levels below entirely.

The context switch is the part people underestimate. In the 32-bit Armv7 design the monitor mode had banked copies of a few registers and the two worlds had separate copies of the system registers. In AArch64 nothing is banked by security state: the general-purpose registers `x0` to `x30`, the two stack pointers, `ELR_EL1`, `SPSR_EL1`, `VBAR_EL1`, `SCTLR_EL1`, the translation-table base registers and the rest of the EL1 state are one set, used by whichever world is running. The monitor therefore saves them for the world that called and restores them for the world that will run, then flips `SCR_EL3.NS` and executes `ERET`. Figure 2 shows the round trip.

![Three lanes: Normal world EL1 at the top, the Secure Monitor at EL3 in the middle, the Secure world EL1 at the bottom. Step 1: the Normal world executes smc with the function in x0 and the arguments in x1 and x2. Step 2: the monitor saves the Non-secure registers, clears NS, restores the Secure registers and executes eret. Step 3: the trusted OS serves the request, puts the result in x0 and executes smc. Step 4: the monitor saves the Secure registers, sets NS, restores the Non-secure registers and executes eret. Step 5: the Normal world continues after its smc with the result in x0.](figures/smc-switch.svg)

*Figure 2. One round trip through the monitor. Each `SMC` costs a full save of one world and a full restore of the other, because AArch64 shares the EL1 registers between the worlds.*

**The calling convention.** Arm's SMC Calling Convention gives the 32-bit function identifier in `w0` a fixed layout: bit 31 is 1 for a **fast call** that the monitor completes with interrupts masked and 0 for a **yielding call** that the trusted OS may suspend and resume; bit 30 says whether the arguments are 32-bit or 64-bit; bits 29 to 24 name the **owner** of the function (0 for the architecture, 2 for the silicon vendor, 4 for the standard services such as PSCI, and the range 50 to 63 for trusted OSes); bits 15 to 0 are the function number. Arguments travel in the registers after `x0`, results come back in `x0` to `x3`. The owner field is what lets one monitor serve power management, vendor services and a trusted OS at once.

**A monitor you can read.** The program below is a toy TrustZone-A system: a monitor at EL3, a trusted OS at Secure EL1 with one service (add two numbers and count the calls in Secure RAM), and a Non-secure EL1 program that calls it. The caller's registers arrive in `frame`, where the exception entry code pushed them. `RD` and `WR` read and write a system register, `EC` extracts the exception class, and `ns` and `sw` are the two saved contexts, one per world.

```c id="el3-sync"
void el3_sync(uint64_t *frame)
{
    uint64_t esr = RD(esr_el3);
    int from_ns = (int)(RD(scr_el3) & SCR_NS);
    if (EC(esr) != 0x17) {                          /* 0x17: SMC executed in AArch64 */
        put("EL3: unexpected exception, EC = "); put_hex(EC(esr)); end_line();
        exit_qemu();
    }
    if (from_ns) {
        save(&ns, frame);
        put("EL3: SMC from Non-secure, EC = "); put_hex(EC(esr));
        put(", function "); put_hex(frame[0]);
        put(", saved 31 general and 9 system registers"); end_line();
        if (frame[0] != FN_ADD) {
            ns.x[0] = (uint64_t)-1;                 /* SMCCC: unknown function */
            WR(scr_el3, SCR_RW | SCR_NS);
            restore(&ns, frame);
            return;
        }
```

`save` copies the 31 general registers out of the frame and reads the nine system registers these two worlds depend on: the two stack pointers, `ELR_EL1`, `SPSR_EL1`, `VBAR_EL1`, `SCTLR_EL1`, `TPIDR_EL1`, and the EL3 return address and state, `ELR_EL3` and `SPSR_EL3` (the translation-table registers are left out because the toy runs with the MMU off). `restore` does the reverse, and the assembly that follows pops the frame and executes `ERET`. A function the monitor does not know is answered on the spot: the reply goes into the saved Non-secure `x0` and the same world is restored. A known function crosses the boundary:

```c id="el3-sync-return"
        sw.x[0] = frame[0]; sw.x[1] = frame[1]; sw.x[2] = frame[2];
        WR(scr_el3, SCR_RW);
        put("EL3: SCR_EL3.NS = 0, ");
        put(secure_started ? "resuming Secure EL1 after its last SMC" : "ERET to Secure EL1 for the first time");
        end_line();
        secure_started = 1;
        restore(&sw, frame);
    } else {
        save(&sw, frame);
        switches++;
        ns.x[0] = frame[0];                         /* the result travels in x0 */
        WR(scr_el3, SCR_RW | SCR_NS);
        put("EL3: SMC from Secure, EC = "); put_hex(EC(esr));
        put(", SCR_EL3.NS = 1, Non-secure registers restored, round trip "); put_dec(switches); end_line();
        restore(&ns, frame);
    }
}
```

A Normal-world call copies the request into the Secure world's `x0` to `x2` and resumes it with NS clear. A call from the Secure world leaves a stored Secure context that ends right after the trusted OS's own `SMC`, so the next request resumes it there, the way OP-TEE resumes a suspended thread. The trusted OS is a loop around one `SMC`:

```c id="s-main"
void s_main(uint64_t fn, uint64_t a, uint64_t b)
{
    for (;;) {
        volatile uint64_t *calls = (volatile uint64_t *)SECURE_RAM;
        *calls += 1;
        put("S  : CurrentEL = "); put_dec(RD(CurrentEL) >> 2);
        put(", request "); put_hex(fn); put("("); put_dec(a); put(", "); put_dec(b);
        put("), call counter in Secure RAM = "); put_dec(*calls); end_line();
        uint64_t result = (fn == FN_ADD) ? a + b : (uint64_t)-1;
        put("S  : SMC with the result "); put_dec(result); end_line();
        register uint64_t x0 __asm__("x0") = result;
        register uint64_t x1 __asm__("x1") = 0;
        register uint64_t x2 __asm__("x2") = 0;
        __asm__ volatile("smc #0" : "+r"(x0), "+r"(x1), "+r"(x2) :: "memory");
        fn = x0; a = x1; b = x2;                    /* the next request arrives in x0..x2 */
    }
}
```

The whole C side follows; the assembly beside it is only the vector tables and the frame push and pop.

<details><summary>Full program</summary>

```c title="worlds.c"
/* worlds.c: the Secure Monitor at EL3, a tiny trusted OS at Secure EL1 and a Non-secure EL1 program. */
#include <stdint.h>

#define SECURE_RAM   0x0e000000ull      /* the board's Secure-only RAM; absent from the Non-secure address space */
#define FN_ADD       0x82000000u        /* SMCCC: fast call (bit 31), SMC32 (bit 30 clear), owner 2 = SiP, function 0 */
#define SCR_NS       (1ull << 0)
#define SCR_RW       (1ull << 10)       /* EL1 runs AArch64 */
#define SPSR_EL1H    0x3c5ull           /* DAIF masked, EL1 with SP_EL1 */
#define EC(esr)      ((unsigned)((esr) >> 26))
#define DFSC(esr)    ((unsigned)((esr) & 0x3f))

#define RD(r) ({ uint64_t v; __asm__ volatile("mrs %0, " #r : "=r"(v)); v; })
#define WR(r, v) __asm__ volatile("msr " #r ", %0" :: "r"((uint64_t)(v)))

extern char stack_s_el1_top[], stack_ns_el1_top[], vectors_s_el1[], vectors_ns_el1[];

/* ---- output through semihosting */
static void sh(uint64_t op, const void *arg)
{
    register uint64_t x0 __asm__("x0") = op;
    register const void *x1 __asm__("x1") = arg;
    __asm__ volatile("hlt #0xf000" : "+r"(x0) : "r"(x1) : "memory");
}
static char line[200];
static unsigned pos;
static void put(const char *s) { while (*s) line[pos++] = *s++; }
static void put_dec(uint64_t v)
{
    char t[20];
    int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) line[pos++] = t[--n];
}
static void put_hex(uint64_t v)
{
    char t[16];
    int n = 0;
    put("0x");
    do { t[n++] = "0123456789abcdef"[v & 15]; v >>= 4; } while (v);
    while (n) line[pos++] = t[--n];
}
static void end_line(void)
{
    line[pos++] = '\n';
    line[pos] = 0;
    pos = 0;
    sh(0x04, line);                                 /* SYS_WRITE0 */
}
static void exit_qemu(void)
{
    static const uint64_t block[2] = { 0x20026, 0 };     /* ADP_Stopped_ApplicationExit, code 0 */
    sh(0x18, block);                                     /* SYS_EXIT */
    for (;;) ;
}

/* ---- one saved world: 31 general registers and the system registers EL1 code depends on */
struct ctx {
    uint64_t x[31];
    uint64_t sp_el0, sp_el1, elr_el1, spsr_el1, vbar_el1, sctlr_el1, tpidr_el1;
    uint64_t elr_el3, spsr_el3;                     /* where and how the world resumes */
};
static struct ctx ns, sw;                           /* the Non-secure and the Secure world */

void *memcpy(void *d, const void *s, unsigned long n)  /* the compiler may call it for struct copies */
{
    char *dp = d; const char *sp = s;
    while (n--) *dp++ = *sp++;
    return d;
}
static int secure_started;
static unsigned switches;

static void save(struct ctx *c, const uint64_t *frame)
{
    for (int i = 0; i < 31; i++) c->x[i] = frame[i];
    c->sp_el0 = RD(sp_el0);      c->sp_el1 = RD(sp_el1);     c->elr_el1 = RD(elr_el1);
    c->spsr_el1 = RD(spsr_el1);  c->vbar_el1 = RD(vbar_el1); c->sctlr_el1 = RD(sctlr_el1);
    c->tpidr_el1 = RD(tpidr_el1);
    c->elr_el3 = RD(elr_el3);    c->spsr_el3 = RD(spsr_el3);
}
static void restore(const struct ctx *c, uint64_t *frame)
{
    for (int i = 0; i < 31; i++) frame[i] = c->x[i];
    WR(sp_el0, c->sp_el0);       WR(sp_el1, c->sp_el1);      WR(elr_el1, c->elr_el1);
    WR(spsr_el1, c->spsr_el1);   WR(vbar_el1, c->vbar_el1);  WR(sctlr_el1, c->sctlr_el1);
    WR(tpidr_el1, c->tpidr_el1);
    WR(elr_el3, c->elr_el3);     WR(spsr_el3, c->spsr_el3);
    __asm__ volatile("isb");
}

void ns_main(void);
void s_main(uint64_t fn, uint64_t a, uint64_t b);

/* ---- EL3: boot */
void el3_boot(uint64_t *frame)
{
    put("EL3: CurrentEL = "); put_dec(RD(CurrentEL) >> 2);
    put(", SCR_EL3.NS = "); put_dec(RD(scr_el3) & SCR_NS); put(" (Secure state)"); end_line();

    *(volatile uint64_t *)SECURE_RAM = 0;           /* a call counter the trusted OS keeps in Secure RAM */
    put("EL3: wrote 0 to Secure RAM at "); put_hex(SECURE_RAM); end_line();

    ns.elr_el3 = (uint64_t)ns_main;   ns.spsr_el3 = SPSR_EL1H;
    ns.sp_el1 = (uint64_t)stack_ns_el1_top;   ns.vbar_el1 = (uint64_t)vectors_ns_el1;
    ns.sctlr_el1 = RD(sctlr_el1);
    sw = ns;
    sw.elr_el3 = (uint64_t)s_main;
    sw.sp_el1 = (uint64_t)stack_s_el1_top;    sw.vbar_el1 = (uint64_t)vectors_s_el1;

    WR(scr_el3, SCR_RW | SCR_NS);
    put("EL3: SCR_EL3.NS = 1, ERET to Non-secure EL1"); end_line();
    restore(&ns, frame);
}

/* ---- EL3: the Secure Monitor's SMC handler */
void el3_sync(uint64_t *frame)
{
    uint64_t esr = RD(esr_el3);
    int from_ns = (int)(RD(scr_el3) & SCR_NS);
    if (EC(esr) != 0x17) {                          /* 0x17: SMC executed in AArch64 */
        put("EL3: unexpected exception, EC = "); put_hex(EC(esr)); end_line();
        exit_qemu();
    }
    if (from_ns) {
        save(&ns, frame);
        put("EL3: SMC from Non-secure, EC = "); put_hex(EC(esr));
        put(", function "); put_hex(frame[0]);
        put(", saved 31 general and 9 system registers"); end_line();
        if (frame[0] != FN_ADD) {
            ns.x[0] = (uint64_t)-1;                 /* SMCCC: unknown function */
            WR(scr_el3, SCR_RW | SCR_NS);
            restore(&ns, frame);
            return;
        }
        sw.x[0] = frame[0]; sw.x[1] = frame[1]; sw.x[2] = frame[2];
        WR(scr_el3, SCR_RW);
        put("EL3: SCR_EL3.NS = 0, ");
        put(secure_started ? "resuming Secure EL1 after its last SMC" : "ERET to Secure EL1 for the first time");
        end_line();
        secure_started = 1;
        restore(&sw, frame);
    } else {
        save(&sw, frame);
        switches++;
        ns.x[0] = frame[0];                         /* the result travels in x0 */
        WR(scr_el3, SCR_RW | SCR_NS);
        put("EL3: SMC from Secure, EC = "); put_hex(EC(esr));
        put(", SCR_EL3.NS = 1, Non-secure registers restored, round trip "); put_dec(switches); end_line();
        restore(&ns, frame);
    }
}

/* ---- EL1 (both worlds): synchronous exception at the current level */
static unsigned ns_faults;
void el1_sync(uint64_t *frame)
{
    (void)frame;
    uint64_t esr = RD(esr_el1);
    put("NS : data abort, EC = "); put_hex(EC(esr));
    put(", DFSC = "); put_hex(DFSC(esr));
    put(" (synchronous external abort) at "); put_hex(RD(far_el1)); end_line();
    ns_faults++;
    WR(elr_el1, RD(elr_el1) + 4);                   /* skip the refused load and carry on */
}
void el_unexpected(void)
{
    put("unexpected exception"); end_line();
    exit_qemu();
}

/* ---- Secure EL1: a trusted OS with one service */
void s_main(uint64_t fn, uint64_t a, uint64_t b)
{
    for (;;) {
        volatile uint64_t *calls = (volatile uint64_t *)SECURE_RAM;
        *calls += 1;
        put("S  : CurrentEL = "); put_dec(RD(CurrentEL) >> 2);
        put(", request "); put_hex(fn); put("("); put_dec(a); put(", "); put_dec(b);
        put("), call counter in Secure RAM = "); put_dec(*calls); end_line();
        uint64_t result = (fn == FN_ADD) ? a + b : (uint64_t)-1;
        put("S  : SMC with the result "); put_dec(result); end_line();
        register uint64_t x0 __asm__("x0") = result;
        register uint64_t x1 __asm__("x1") = 0;
        register uint64_t x2 __asm__("x2") = 0;
        __asm__ volatile("smc #0" : "+r"(x0), "+r"(x1), "+r"(x2) :: "memory");
        fn = x0; a = x1; b = x2;                    /* the next request arrives in x0..x2 */
    }
}

/* ---- Non-secure EL1: the rich OS */
static uint64_t smc_call(uint64_t fn, uint64_t a, uint64_t b)
{
    register uint64_t x0 __asm__("x0") = fn;
    register uint64_t x1 __asm__("x1") = a;
    register uint64_t x2 __asm__("x2") = b;
    __asm__ volatile("smc #0" : "+r"(x0) : "r"(x1), "r"(x2) : "memory");
    return x0;
}
void ns_main(void)
{
    put("NS : CurrentEL = "); put_dec(RD(CurrentEL) >> 2);
    put(", reading Secure RAM at "); put_hex(SECURE_RAM); end_line();
    (void)*(volatile uint32_t *)SECURE_RAM;
    put("NS : reads refused so far: "); put_dec(ns_faults); end_line();

    uint64_t r = smc_call(FN_ADD, 20, 22);
    put("NS : result "); put_dec(r); end_line();
    r = smc_call(FN_ADD, 100, 200);
    put("NS : result "); put_dec(r); end_line();
    r = smc_call(0x82000001u, 1, 2);
    put("NS : unknown function returns "); put_hex(r); end_line();
    put("NS : done"); end_line();
    exit_qemu();
}
```

</details>

> [!REALRUN] On a real machine
>
> The image runs on QEMU's `virt` board with its Security Extension switched on, one Cortex-A53, no firmware other than the program itself. The board gives the Secure world 16 MiB of RAM at address 0x0e000000 that does not exist in the Non-secure address space, which is what the Non-secure program tries to read first. The function identifier 0x82000000 is a fast 32-bit call owned by the silicon vendor, function 0.
>
> ```text id="demo-output"
> EL3: CurrentEL = 3, SCR_EL3.NS = 0 (Secure state)
> EL3: wrote 0 to Secure RAM at 0xe000000
> EL3: SCR_EL3.NS = 1, ERET to Non-secure EL1
> NS : CurrentEL = 1, reading Secure RAM at 0xe000000
> NS : data abort, EC = 0x25, DFSC = 0x10 (synchronous external abort) at 0xe000000
> NS : reads refused so far: 1
> EL3: SMC from Non-secure, EC = 0x17, function 0x82000000, saved 31 general and 9 system registers
> EL3: SCR_EL3.NS = 0, ERET to Secure EL1 for the first time
> S  : CurrentEL = 1, request 0x82000000(20, 22), call counter in Secure RAM = 1
> S  : SMC with the result 42
> EL3: SMC from Secure, EC = 0x17, SCR_EL3.NS = 1, Non-secure registers restored, round trip 1
> NS : result 42
> EL3: SMC from Non-secure, EC = 0x17, function 0x82000000, saved 31 general and 9 system registers
> EL3: SCR_EL3.NS = 0, resuming Secure EL1 after its last SMC
> S  : CurrentEL = 1, request 0x82000000(100, 200), call counter in Secure RAM = 2
> S  : SMC with the result 300
> EL3: SMC from Secure, EC = 0x17, SCR_EL3.NS = 1, Non-secure registers restored, round trip 2
> NS : result 300
> EL3: SMC from Non-secure, EC = 0x17, function 0x82000001, saved 31 general and 9 system registers
> NS : unknown function returns 0xffffffffffffffff
> NS : done
> ```
>
> The core starts at EL3 in the Secure state. The Non-secure program's read of Secure RAM comes back as a data abort whose fault code 0x10 means a synchronous external abort: the bus refused the transaction and the core reported it. The two service calls then show the monitor's bookkeeping, and the counter in Secure RAM shows the trusted OS keeping state between calls. A function the monitor does not know returns -1, the convention's "not supported" value.

In production the monitor is Trusted Firmware-A's runtime at EL3, which also implements the power-state interface PSCI: when Linux switches a core on or off, it executes `SMC` with a PSCI function identifier and the EL3 firmware does the work. Everything that must survive a compromised kernel meets at EL3, and a bug there is a bug in the [trusted computing base](/trusted-execution-environments-concepts#tcb) of both worlds.

> [!DEEPER] Going deeper
>
> The toy monitor saves nine system registers because that is all its two worlds use. A real monitor saves the whole EL1 state for each world: both translation-table bases and the translation control register, the memory attribute registers, the thread-ID registers, the debug and performance-monitor control registers, and the timer control, so that neither world can observe or disturb the other through registers that are architecturally shared. It keeps one such pair of contexts per core, because each core runs its own monitor instance and may be in a different world. Interrupts that arrive during the switch are masked by the exception entry itself, which is why the monitor's own code paths are kept short: the Normal world's interrupt latency grows by the length of the longest fast call.

<Quiz id="q2" />

## The NS bit on the bus: TZASC and TZPC {#bus}

Inside the core the security state is a register bit. On the bus it becomes a wire. Every AXI transaction carries protection bits, and one of them, the NS bit, says whether the transaction is Non-secure; the AHB and APB buses of the [SoC chapter](/soc-anatomy-for-security#amba) carry the same bit under their own names. The core sets it from the physical address space it is accessing, so a Secure-state access to a page whose translation entry says NS still goes out as a Non-secure transaction. Other bus masters (a DMA engine, a GPU, a display controller) set the bit from configuration that Secure firmware programs at boot, and many add a small **Non-secure access identifier** (NSAID) so that filters can tell one Non-secure master from another.

The filters are the **TrustZone Address Space Controller** (TZASC) in front of DRAM and the **TrustZone Protection Controller** (TZPC) in front of the peripherals. The TZPC is a register with one bit per peripheral that says whether Non-secure transactions may reach it. The TZASC holds the policy; the rest of this section follows Arm's TZC-400.

![A bar representing 256 MiB of DRAM from 0x80000000 up to 0x8fffffff, and most of it is region 0, the background. Three programmed regions sit near the top: region 1 at offset 224 MiB, 32 MiB for the trusted OS, Secure only; region 2 at offset 192 MiB, 32 MiB of shared memory for both worlds; region 3 at offset 176 MiB, 1 MiB of decoded video that only the display controller, NSAID 5, may read from the Normal world. Region 0, the rest, is open to Secure and Non-secure transactions with any NSAID. Three transactions below: the Non-secure CPU with NSAID 0 writing region 1 gets DECERR, the display with NSAID 5 reading region 3 gets OKAY, and the Secure CPU reading region 1 gets OKAY.](figures/tzasc-dram.svg)

*Figure 3. A TZASC partition of 256 MiB of DRAM into a Secure-only slice, a shared slice and a video buffer that only the display controller may read from the Normal world. Region 0 covers everything no programmed region covers.*

The controller sits on the path to the memory controller and checks each transaction against a small table of **regions**. Region 0 is the background: it covers every address no other region claims, it cannot be moved, and only its permissions are programmable. Up to 8 further regions have a base and a top on a 4 KiB grain, so the low 12 address bits are not compared. Every region has two Secure permission bits, read and write, and two 16-bit masks of Non-secure identifiers, one for reads and one for writes: a Non-secure transaction with identifier $i$ may read the region exactly when bit $i$ of the read mask is set. Up to 4 **filter units**, one per memory channel, each apply any subset of the regions. Regions must not overlap; an address claimed by two regions is reported as an overlap error.

A transaction that fails the check is not forwarded. The controller's action register chooses the reaction: return a bus error, **DECERR**, to the master, raise an interrupt, both, or neither (Trusted Firmware-A's driver chooses DECERR), and the fail registers latch the address, the NS bit, the direction, the privilege and the identifier. On the CPU side a DECERR becomes a synchronous external abort, the same abort the demo showed; the emulated board has no TZASC and simply has no Secure RAM in the Non-secure address space, so the interconnect decoded nothing at that address.

A Python model makes the rule precise. A region is a base, a top, two Secure bits and two identifier sets; a check finds the region that covers the address and tests the right permission.

```python id="tzasc-check"
def check(regions, addr, ns, write, nsaid=0):
    """one bus transaction: returns ('OKAY' or 'DECERR', region number)"""
    hits = [r for r in regions[1:] if r.covers(addr)]
    if len(hits) > 1:
        return 'DECERR (overlap)', hits[0].num
    r = hits[0] if hits else regions[0]
    if not ns:
        ok = r.s_wr if write else r.s_rd
    else:
        ok = nsaid in (r.ns_wr if write else r.ns_rd)
    return ('OKAY' if ok else 'DECERR'), r.num
```

The partition of Figure 3 and eight transactions give this trace. The CPU in the Non-secure state carries identifier 0 and the display controller identifier 5.

```text id="tzasc-output"
1  NS CPU     read  0x81400000 (base +  20 MiB) -> region 0 OKAY
2  NS CPU     write 0x8e600000 (base + 230 MiB) -> region 1 DECERR
3  S  CPU     read  0x8e600000 (base + 230 MiB) -> region 1 OKAY
4  NS display read  0x8b000000 (base + 176 MiB) -> region 3 OKAY
5  NS CPU     read  0x8b000000 (base + 176 MiB) -> region 3 DECERR
6  NS display write 0x8b000000 (base + 176 MiB) -> region 3 DECERR
7  NS CPU     write 0x8c800000 (base + 200 MiB) -> region 2 OKAY
8  S  CPU     read  0x8c800000 (base + 200 MiB) -> region 2 OKAY
first failure recorded: address 0x8e600000, NS = 1, direction = write, NSAID = 0
refused transactions: 3 of 8
Secure-only DRAM: 32 MiB of 256 MiB = 12.5%, 8192 pages of 4 KiB
programming error: region 4: base and size must be multiples of 4 KiB
```

Transactions 4 to 6 are the interesting ones. The video buffer is decrypted by the Secure world and must reach the screen, but no Normal-world software may copy it out: the display controller's identifier is allowed to read, the CPU's is not, and nobody Non-secure may write. The identifier masks turn a two-way split into a per-master policy without any help from the cores. The last line shows the grain: a region whose base is 2 KiB past a page boundary cannot be expressed, since the base register has no bits for it.

<details><summary>Full program</summary>

```python title="tzasc_model.py"
"""tzasc_model.py: a model of a TrustZone address space controller in front of one DRAM.

The model follows the TZC-400 shape: a background region 0 that covers everything, up to eight programmable
regions on a 4 KiB grain, and for each region a Secure read and write enable plus a 16-bit mask of the
Non-secure access identifiers (NSAIDs) allowed to read and to write. A transaction that fails gets a bus error
(DECERR) and is recorded in the fail registers.
"""
KIB, MIB = 1024, 1024 * 1024
DRAM_BASE, DRAM_SIZE = 0x80000000, 256 * MIB
GRAIN = 4 * KIB
ALL_IDS = set(range(16))


class Region:
    def __init__(self, num, base, size, s_rd, s_wr, ns_rd, ns_wr, note):
        if base % GRAIN or size % GRAIN:
            raise ValueError("region %d: base and size must be multiples of 4 KiB" % num)
        self.num, self.base, self.top = num, base, base + size - 1
        self.s_rd, self.s_wr, self.ns_rd, self.ns_wr, self.note = s_rd, s_wr, ns_rd, ns_wr, note

    def covers(self, addr):
        return self.base <= addr <= self.top


def check(regions, addr, ns, write, nsaid=0):
    """one bus transaction: returns ('OKAY' or 'DECERR', region number)"""
    hits = [r for r in regions[1:] if r.covers(addr)]
    if len(hits) > 1:
        return 'DECERR (overlap)', hits[0].num
    r = hits[0] if hits else regions[0]
    if not ns:
        ok = r.s_wr if write else r.s_rd
    else:
        ok = nsaid in (r.ns_wr if write else r.ns_rd)
    return ('OKAY' if ok else 'DECERR'), r.num


REGIONS = [
    Region(0, DRAM_BASE, DRAM_SIZE, True, True, ALL_IDS, ALL_IDS, 'background: ordinary Non-secure DRAM'),
    Region(1, DRAM_BASE + 224 * MIB, 32 * MIB, True, True, set(), set(), 'trusted OS and its applications'),
    Region(2, DRAM_BASE + 192 * MIB, 32 * MIB, True, True, ALL_IDS, ALL_IDS, 'shared memory for world crossings'),
    Region(3, DRAM_BASE + 176 * MIB, 1 * MIB, True, True, {5}, set(), 'decoded video: display (NSAID 5) reads'),
]

# (who, NSAID, write?, address): the CPU in Non-secure state uses NSAID 0; the display controller is NSAID 5
TRACE = [
    ('NS CPU', 0, False, DRAM_BASE + 20 * MIB),
    ('NS CPU', 0, True, DRAM_BASE + 230 * MIB),
    ('S  CPU', None, False, DRAM_BASE + 230 * MIB),
    ('NS display', 5, False, DRAM_BASE + 176 * MIB),
    ('NS CPU', 0, False, DRAM_BASE + 176 * MIB),
    ('NS display', 5, True, DRAM_BASE + 176 * MIB),
    ('NS CPU', 0, True, DRAM_BASE + 200 * MIB),
    ('S  CPU', None, False, DRAM_BASE + 200 * MIB),
]


def ids(s):
    if s == ALL_IDS:
        return 'any NSAID'
    if not s:
        return 'none'
    return 'NSAID ' + ','.join(str(i) for i in sorted(s))


def main():
    print('DRAM 0x%x..0x%x (%d MiB), region grain %d KiB' % (DRAM_BASE, DRAM_BASE + DRAM_SIZE - 1,
                                                             DRAM_SIZE // MIB, GRAIN // KIB))
    for r in REGIONS:
        size = (r.top - r.base + 1) // MIB
        print('region %d 0x%x..0x%x %3d MiB: S %s%s, NS read %s, NS write %s  (%s)' % (
            r.num, r.base, r.top, size, 'r' if r.s_rd else '-', 'w' if r.s_wr else '-',
            ids(r.ns_rd), ids(r.ns_wr), r.note))
    print()
    fails = []
    for n, (who, nsaid, write, addr) in enumerate(TRACE, 1):
        ns = nsaid is not None
        verdict, reg = check(REGIONS, addr, ns, write, nsaid or 0)
        print('%d  %-10s %-5s 0x%x (base + %3d MiB) -> region %d %s' % (
            n, who, 'write' if write else 'read', addr, (addr - DRAM_BASE) // MIB, reg, verdict))
        if verdict != 'OKAY':
            fails.append((addr, ns, write, nsaid or 0))
    addr, ns, write, nsaid = fails[0]
    print('first failure recorded: address 0x%x, NS = %d, direction = %s, NSAID = %d' % (
        addr, ns, 'write' if write else 'read', nsaid))
    print('refused transactions: %d of %d' % (len(fails), len(TRACE)))
    secure_only = sum(r.top - r.base + 1 for r in REGIONS[1:] if not r.ns_rd and not r.ns_wr)
    print('Secure-only DRAM: %d MiB of %d MiB = %.1f%%, %d pages of %d KiB' % (
        secure_only // MIB, DRAM_SIZE // MIB, 100.0 * secure_only / DRAM_SIZE, secure_only // GRAIN, GRAIN // KIB))
    try:
        Region(4, DRAM_BASE + 10 * MIB + 2 * KIB, 64 * KIB, True, True, set(), set(), 'misaligned')
    except ValueError as e:
        print('programming error:', e)


if __name__ == '__main__':
    main()
```

</details>

Two consequences follow from the controller sitting outside the cores. The partition is only as good as the boot code that programs it: the TZASC registers are Secure-only, and if the early firmware leaves a region open, nothing in the core will notice. And caches sit between the core and the controller: a cached line carries its NS attribute, so a Non-secure access to a Secure line misses rather than hits, but the two worlds still share the cache's sets and ways, the opening the [side-channel class](#side-channels) below exploits.

**Interrupts carry the label too.** The generic interrupt controller sorts interrupts into three groups: Group 0, which is always Secure and always signalled as FIQ; Secure Group 1; and Non-secure Group 1. In the Secure state, Secure Group 1 interrupts arrive as IRQ and the other two as FIQ; in the Non-secure state, Non-secure Group 1 arrives as IRQ and the other two as FIQ. The monitor sets `SCR_EL3.FIQ` so that an FIQ taken in the Normal world goes to EL3, which switches worlds and hands the interrupt to the trusted OS. In the mirror case, a Normal-world interrupt arriving while a trusted application runs, the trusted OS gets an FIQ, suspends the application's thread and returns through the monitor so that Linux can serve its device, then resumes the thread on the next call. OP-TEE calls the two kinds native and foreign interrupts.

<Quiz id="q3" />

<Quiz id="q4" />

## OP-TEE: a trusted OS and a trusted-application call {#optee}

What runs in the Secure world is a software choice, and the open-source one is **OP-TEE** (Open Portable TEE), maintained under the Trusted Firmware project. It implements GlobalPlatform's two TEE interfaces: the **TEE Client API** that Normal-world programs use to reach a trusted application, and the **TEE Internal Core API** that trusted applications program against, with its storage, cryptography, time and big-number parts. Figure 4 places the pieces.

![Two columns. Normal world, left: an application with libteec and the tee-supplicant daemon at EL0, the Linux TEE driver at EL1 with the shared memory and the SMC. Secure world, right: the trusted applications at Secure EL0, one page table each, and the OP-TEE core at Secure EL1 with its threads, loader and RPC. A bar at the bottom spans both columns: Trusted Firmware-A at EL3 with the OP-TEE dispatcher. Numbered steps on the arrows: 1 the app calls InvokeCommand; 2 the driver writes the message and executes SMC; 3 the world switch; 4 the dispatcher enters OP-TEE and a thread takes the call; 5 an RPC back to tee-supplicant for the TA file; 6 the thread enters the TA and the result returns the same way.](figures/optee-call.svg)

*Figure 4. OP-TEE and its Normal-world side. A command takes two world switches on the way in and out, and more if the trusted OS has to ask the Normal world for a file.*

The Secure-world half is the OP-TEE core at Secure EL1 and the trusted applications (TAs) at Secure EL0. Each TA has its own translation table, so a TA can read neither another TA nor the core, and a crashing TA takes only itself down. TAs are identified by a UUID and export five entry points that the core calls: create and destroy, session open and close, and invoke command. The core has a fixed pool of threads; each yielding call from the Normal world takes one, and a thread that has to wait for the Normal world is suspended with its registers saved, the mechanism the toy monitor showed in miniature.

The Normal-world half has three parts. **libteec** implements the Client API for applications. The **TEE driver** in the Linux kernel owns the shared memory and the `SMC` instruction; applications never execute `SMC` themselves, because the instruction is privileged and the driver must translate pointers into something the Secure world can use. The **tee-supplicant** daemon answers the trusted OS's remote procedure calls (RPCs): it reads TA files, stores the encrypted blobs of secure storage, and talks to the replay-protected block of the flash.

**One command, end to end.** An application wants a TA to sign a message.

1. It calls `TEEC_InitializeContext`, then `TEEC_OpenSession` with the TA's UUID. The driver fills a message structure in shared memory and executes `SMC` with OP-TEE's "call with argument" identifier, a yielding 32-bit call with owner 50 and function number 4, and the physical address of the message.
2. Trusted Firmware-A at EL3 saves the Normal world and enters OP-TEE, which takes a thread for the call.
3. The TA is not loaded yet, so OP-TEE returns to the Normal world with a result whose upper half is 0xFFFF, the RPC marker, asking tee-supplicant for the TA file. The supplicant copies the file into shared memory, the driver re-enters OP-TEE, and the thread resumes.
4. OP-TEE checks the file. The TA is signed with the vendor's RSA key over a SHA-256 digest (PSS padding by default in current releases, PKCS#1 v1.5 also accepted), and may also be encrypted with AES-GCM under a per-device key. The loader maps it at Secure EL0 and calls its create and open-session entry points.
5. The application calls `TEEC_InvokeCommand` with a command number and up to four parameters, each a value or a memory reference. The driver passes a memory reference as the physical address of a registered shared buffer, never as a raw pointer. OP-TEE maps it into the TA with the NS bit set and calls the invoke entry point; the TA signs the message into the shared buffer and returns.
6. The result crosses back through EL3 and the application reads the signature from the shared buffer.

**Secure storage.** A TA's persistent objects end up in a Normal-world directory that tee-supplicant manages, because the Secure world usually has no storage of its own. Each file is encrypted and integrity-protected before it leaves the Secure world: OP-TEE derives a device key from the hardware unique key with HMAC-SHA256, a per-TA key from that and the TA's UUID, and a fresh per-file key stored encrypted under the per-TA key; the data is protected with AES-GCM and a hash tree over the blocks. Confidentiality and integrity against the Normal world are therefore solid. Freshness is the gap: a Normal-world attacker can put back yesterday's encrypted file, and nothing in the file says that it is old. The fix is a monotonic counter in a place the Normal world cannot rewind, the **RPMB** partition of the eMMC or UFS flash, which authenticates each write with a key only the Secure world knows and keeps its own write counter. GlobalPlatform's rollback-protection levels make the gap visible: OP-TEE reports level 1000 when its storage is backed by RPMB and level 0, no rollback protection, when it is not.

<Quiz id="q5" />

## Attack classes against TrustZone systems {#attacks}

Sandro Pinto and Nuno Santos surveyed TrustZone systems and their attacks in 2019 (ACM Computing Surveys). The hardware split has rarely been broken; [the software on each side of it often has](/trusted-execution-environments-concepts#enclave-vs-world-vs-vm). Four classes recur.

### Interface bugs: the confused deputy {#interface}

The Secure world can read and write all of Normal-world memory, and it takes requests from Normal-world applications that it knows almost nothing about. In 2017 Aravind Machiry and nine co-authors named the resulting class of bugs **BOOMERANG** (NDSS). The trusted OS and its TAs validate pointers from the Normal world against one rule, "it must not point into Secure memory", because that is the only distinction the Secure world can see. The Normal-world kernel's own distinctions, kernel against user memory and one process against another, are invisible from the other side.

![Four boxes from top to bottom joined by arrows. A malicious app in the Normal world at EL0, which has the intent, sends a request whose output pointer is a kernel page. The TEE driver at Normal EL1 checks only that the pointer is not in Secure memory and passes it on. A trusted application at Secure EL0, which has the authority, decrypts and writes the output through the pointer. The result, in red: a kernel page in the Normal world is overwritten, because the Secure world may write anywhere in Normal memory.](figures/boomerang.svg)

*Figure 5. A BOOMERANG attack. The app cannot write kernel memory, the TA can, and the TA writes wherever the app points because it cannot tell kernel memory from the app's own.*

An unprivileged app asks a TA for a service whose output goes to a caller-supplied buffer, for example a decryption. It sets the output pointer to the physical address of a kernel page holding its own credentials. The driver's pointer check passes, since the address is in Non-secure memory. The TA performs the operation and writes the result to the page: the app has written kernel memory with the TA's authority, a classic [confused deputy](/trustzone-m#pin). An input pointer gives a read of any physical page of the Normal world in the same way.

The authors found exploitable instances in four commercial TrustZone stacks and built two working exploits, an arbitrary Normal-world memory read and a root privilege escalation; in Qualcomm's key-store TA alone they found three call chains that read arbitrary physical memory. OP-TEE was better placed because it already forced bulk data through registered shared-memory regions, but even there they found bugs in the pointer-handling code of the Normal-world driver, which its developers fixed.

Three defences were compared. **Dedicated shared memory**: TAs may only touch buffers in a region the driver set up for the calling process; cheap, but it breaks every TA that takes a pointer, and the region bookkeeping is itself attack surface. **Page-table introspection**: the trusted OS walks the Normal-world page tables to see whether the pointer belongs to the caller, which needs a copy of the kernel's memory-layout logic inside the TEE. **Cooperative semantic reconstruction**, their proposal: the trusted OS asks the Normal-world kernel, through an RPC, whether the address belongs to the calling process, and the kernel answers from its own page tables. The kernel is trusted for this one question, as it already owns the process. In their OP-TEE prototype the check added 26.891 µs per pointer, 21.909 µs of it in the Normal-world kernel, against 21.777 µs for the shared-memory scheme, and needed 91 changed lines in the trusted OS.

### Side channels across the world boundary {#side-channels}

The worlds share the cores, the caches and the branch predictors, and the hardware labels data without hiding when it is used. In 2016 Moritz Lipp, Daniel Gruss, Raphael Spreitzer, Clémentine Maurice and Stefan Mangard showed cross-core cache attacks on unrooted Android phones (ARMageddon, USENIX Security) and applied one to TrustZone: a [Prime+Probe](/evict-time-and-prime-probe) measurement around a call to the key-store trustlet (the vendor's name for a trusted application) on an Alcatel One Touch Pop 2 distinguished a valid signing key from an invalid one from the cache sets the trustlet touched. On a Samsung Galaxy S6 the Secure world flushed the caches on every world switch; probing repeatedly while the trustlet ran defeated that too. TrustZone's confidentiality claim covers reads of Secure memory and says nothing about the timing footprint of Secure code. Defences are the ones the [cache-attack chapters](/defending-caches) develop: constant-time code inside TAs, cache partitioning between the worlds, and flushing on the switch, whose cost is paid on every call.

### Fault attacks from software: CLKSCREW {#faults}

TrustZone trusts the physical environment: the same voltage and clock feed both worlds, and the Normal-world kernel drives the regulators. In 2017 Adrian Tang, Simha Sethumadhavan and Salvatore Stolfo (CLKSCREW, USENIX Security) showed that this is enough to break the Secure world from software. On a Nexus 6 they pushed a core's frequency beyond its operating point from a Normal-world kernel driver for a few hundred cycles, timed to land inside a Secure-world computation, and read the corrupted result. Against an AES service a one-byte fault in the input of the eighth round took on average 20 attempts, after which a differential fault analysis produced 3650 key hypotheses in about 12 minutes, one of them the key. Against the RSA signature check that guards trustlet loading, one useful fault in 65 attempts let them load a self-signed trustlet. The defences are physical rather than architectural: hardware limits on the frequency and voltage pairs the regulators accept, separate regulators for the Secure world, and redundant computation that detects a fault. The [chapter on undervolting and DVFS attacks](/undervolting-and-dvfs-fault-attacks) returns to the mechanism.

### Downgrade and rollback of trusted code {#rollback}

Trusted applications are files in the Normal world, signed by the vendor. A signature proves who made a file and says nothing about when; an older TA with a known vulnerability carries a signature as valid as the patched one. In a 2017 preprint, Yue Chen, Yulong Zhang, Zhi Wang and Tao Wei showed that devices from Google, Samsung and Huawei would load older trustlets and demonstrated it against Qualcomm's QSEE. The same holds for the encrypted secure-storage files of the previous section. The defence in both cases is a [monotonic version record](/secure-boot-and-chains-of-trust#anti-rollback) that the Normal world cannot rewind: OP-TEE keeps a version database for TAs in secure storage and refuses an older version, and that database protects against rollback only when it lives behind RPMB.

The four classes say where to look when reviewing a TrustZone product: every pointer that crosses the boundary, every shared microarchitectural resource, every physical control the Normal world keeps, and every file the Secure world reads from the Normal world.

<Quiz id="q6" />

<Quiz id="q7" />

## From two worlds to four: the RME {#rme}

TrustZone has one Secure world, owned by the device maker, and every TA trusts the trusted OS and the vendor's code inside it. That fits a phone but not a cloud, where a customer wants a virtual machine that neither the hypervisor nor the operator's firmware can read. Armv9-A answers with the **RME** (Realm Management Extension), the hardware under Arm's Confidential Compute Architecture. It generalises the NS bit into two bits and the two physical address spaces into four: Non-secure, Secure, **Realm** and **Root**. A second bit in `SCR_EL3`, NSE at bit 62, combines with NS: NS alone still selects the Non-secure world, both clear selects Secure, and both set selects Realm. Root is EL3 itself, which now sits outside all three worlds rather than inside the Secure one.

A Realm is a confidential virtual machine. A small management monitor at Realm EL2 creates and runs these machines on behalf of the Normal-world hypervisor, which keeps scheduling and memory allocation but cannot read their memory. Instead of a TZASC with eight regions, a [**Granule Protection Table**](/confidential-vms-tdx-cca-cove#gpt-lookup) records the world of every 4 KiB granule of physical memory, and a granule protection check on every access refuses the wrong world, so memory can move between worlds at page granularity under EL3's control. The [confidential-VM chapter](/confidential-vms-tdx-cca-cove#cca-worlds) covers this design beside Intel TDX, and the [SGX chapters](/intel-sgx-enclaves-and-measurement#enclave-model) that follow this one take the opposite decision: no privileged world at all, only enclaves inside ordinary processes.

<Quiz id="q8" />

## Exercise: a buffer for the camera {#exercise}

A phone's camera pipeline decrypts protected video into DRAM. The design needs a 6 MiB buffer that the Secure world writes, that the display controller (identifier 5) and the video encoder (identifier 9) read, and that no Normal-world CPU access may reach. The TZASC of Figure 3 is in use. The buffer is to start at offset 160 MiB from the DRAM base.

1. Write the region: base, top and the four permission fields.
2. A Normal-world driver with identifier 0 reads the first word of the buffer. What happens, step by step, on the bus and in the core?
3. The encoder is later found to write diagnostic frames back into the buffer. Which single field changes, and what does that cost in protection?

> [!SOLUTION] Show solution
>
> 1. With a 4 KiB grain both ends are expressible. The base is the DRAM base plus 160 MiB and the top is the base plus 6 MiB minus one byte:
>
>    $$
>    \begin{aligned}
>    \text{base} &= \text{0x80000000} + 160 \cdot 2^{20}\\
>    &= \text{0x8A000000},\\
>    \text{top} &= \text{base} + 6 \cdot 2^{20} - 1\\
>    &= \text{0x8A600000} - 1.
>    \end{aligned}
>    $$
>
>    Secure read and write are both enabled, the Non-secure read mask has bits 5 and 9 set, which is $2^5 + 2^9 = 544$, and the Non-secure write mask is 0. The region does not overlap regions 1 to 3, which start at 176 MiB and above.
>
> 2. The core in the Non-secure state issues a read with the NS bit set and identifier 0. The controller finds the new region, looks up bit 0 of its read mask, finds it clear, and returns DECERR without forwarding the read. The core receives the error and takes a synchronous external abort, as in the demo; the controller's fail registers hold the address, NS = 1, direction read and identifier 0, and the Secure world can read them from the interrupt handler and log the attempt.
>
> 3. Only the Non-secure write mask changes, to bit 9 alone, which is 512. The cost is that any Normal-world software able to program the encoder's DMA descriptors can now overwrite protected frames, so the integrity of the buffer rests on the encoder's own address checks rather than on the TZASC.

## Sources {#sources}

- Arm, *Arm Architecture Reference Manual for A-profile architecture*: security states, exception levels, `SCR_EL3`, the SMC exception class and the physical address spaces.
- Arm, *SMC Calling Convention*, and the Linux `arm-smccc` header that encodes it.
- Arm, *CoreLink TZC-400 TrustZone Address Space Controller Technical Reference Manual*, with the Trusted Firmware-A driver as a cross-check.
- Trusted Firmware-A documentation: the interrupt framework and the EL3 context structures.
- OP-TEE documentation: core architecture, trusted applications, secure storage and the GlobalPlatform APIs.
- S. Pinto and N. Santos, "Demystifying Arm TrustZone: A Comprehensive Survey", ACM Computing Surveys 51(6), 2019.
- A. Machiry et al., "BOOMERANG: Exploiting the Semantic Gap between Trusted and Untrusted Execution", NDSS 2017.
- M. Lipp, D. Gruss, R. Spreitzer, C. Maurice and S. Mangard, "ARMageddon: Cache Attacks on Mobile Devices", USENIX Security 2016.
- A. Tang, S. Sethumadhavan and S. Stolfo, "CLKSCREW: Exposing the Perils of Security-Oblivious Energy Management", USENIX Security 2017.
- Y. Chen, Y. Zhang, Z. Wang and T. Wei, "Downgrade Attack on TrustZone", arXiv preprint, 2017.
