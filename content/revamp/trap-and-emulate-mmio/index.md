---
title: "The Hypervisor Extension IV: Trap-and-Emulate MMIO and Decoding htinst"
slug: "trap-and-emulate-mmio"
date: "2026-12-22"
updated: "2026-12-22"
description: "A hypervisor leaves the pages of an emulated device out of its guest's G stage, so every guest load or store to a device register traps. This chapter follows one such store through htinst or an HLVX fetch, the decoder and a software 16550, and counts what it costs: two exits for every character a polling driver prints."
tags: [risc-v, hypervisor, h-extension, virtualization, mmio, trap-and-emulate, htinst, device-emulation, uart]
series: "riscv"
series_order: 35
teaches: [unmapped-device-pages, htinst-transformed-instructions, mmio-decode, device-model-dispatch, emulation-sepc-advance, exits-per-device-operation]
mentions: [trap-and-emulate, guest-page-fault-causes, hlv-hlvx-hsv, riscv-immediate-encoding, rvc-expansion-rules, device-interface-registers]
prerequisites: [guest-page-faults-and-hlv]
merged_from: []
---

The [previous chapter](/guest-page-faults-and-hlv) backed guest RAM on first touch: a guest-page fault on an address inside the guest's RAM gets a host page and a G-stage leaf, and the faulting instruction runs again. Other guest-page faults land on addresses that are not RAM at all. A guest kernel prints by storing bytes to a UART at 0x10000000, claims interrupts by loading from the PLIC, and powers the machine off by storing to a small test device. The hypervisor gives its guest none of these devices. It lets every access to them fault, works out what the guest was trying to do, and does it in software. This is [trap-and-emulate](/protection-virtual-everything#trap-and-emulate) applied to memory-mapped I/O.

This chapter follows one such access from the fault to a device model and back. It covers why device pages stay out of the G stage, what `htinst` tells the hypervisor about the trapping instruction and what to do when it says nothing, how a load or store is decoded and handed to a device model, why `sepc` then moves on by 4 or 2 bytes, and why printing one character through an emulated 16550 UART costs the guest two exits. One bare-metal program on QEMU does all of it with a guest that prints `hi`.

**Prerequisites:** [guest-page faults, htval and HLV](/guest-page-faults-and-hlv) for causes 20, 21 and 23, `htval` and `hlvx.hu`; [two-stage translation](/two-stage-translation) for the G stage; [compressed instructions](/riscv-compressed-instructions#expansion) for how a 16-bit instruction expands; and [device interface registers](/memory-and-io-around-the-processor#device-registers) for what a device register is.

## Device pages stay out of the G stage {#unmapped}

A guest kernel is written for a real board. Its UART driver reads and writes the 16550's registers with ordinary byte loads and stores, its interrupt code loads from a claim register in the PLIC, and its shutdown code stores a special value to a device register. Nothing in these drivers knows that a hypervisor exists. For the hypervisor to keep control of the real devices, it has to see each of these accesses.

It sees them because of what it leaves out of the G stage. A RISC-V hypervisor usually presents its guest with the physical memory map of the board the guest kernel was built for, here QEMU's virt machine (Figure 1): RAM from 0x80000000, the CLINT at 0x2000000, the PLIC at 0xc000000, the UART at 0x10000000 with the virtio devices just above it, and the test device at 0x100000 that powers the machine off. Guest RAM gets G-stage leaves. The device windows get no G-stage entry at any time. A load from a device window is therefore a load guest-page fault (cause 21), and a store is a store/AMO guest-page fault (cause 23). Both trap to HS-mode, because guest-page faults [cannot be delegated](/h-extension-modes-and-csrs#trap-routing) to VS-mode, and the hypervisor emulates the access.

![A memory map with addresses growing upwards. At the top, guest RAM from 0x80000000, drawn green, has a G-stage leaf, so after the first touch the guest uses it at full speed. Below it, drawn orange with dashed borders, five device windows with no G-stage entry: the virtio devices just above the UART, the UART at 0x10000000, the PLIC at 0xc000000, the CLINT at 0x2000000 and the test device at 0x100000 near the bottom. A load from any of them is cause 21 and a store is cause 23; both reach the hypervisor, which emulates the access.](figures/gpa-map.svg)

*Figure 1. Guest RAM is mapped in the G stage; the device windows never are, so every access to them traps.*

Why not map a device page? There are three reasons.

1. **A register is not memory.** Reading the UART's receive register removes a byte from the input, storing to its transmit register sends a character, and reading the PLIC's claim register claims an interrupt. A page of host memory would only keep the stored value, and the next read would return whatever was written last. Side effects need code, and the hypervisor's code runs only if the access traps.
2. **The real devices belong to the host.** The real UART carries the host's console, and the real PLIC routes interrupts for the host and for every guest. Mapping either into one guest would let that guest read the host's input or mask another guest's interrupts.
3. **The G stage maps whole pages.** The 16550's eight registers sit together in the first bytes of one 4 KiB page. There is no way to map the line status register at offset 5, which a polling driver only reads, while trapping the transmit register at offset 0.

So RAM and devices differ in when they fault. A RAM page faults once, on first touch, and is then mapped for good. A device register faults on every access, by design, and the last two sections of this chapter count what that costs.

An instruction fetch from a device window is an instruction guest-page fault (cause 20). Guests do not run code out of a UART, so a hypervisor treats that fault as a guest bug and reports an access fault to the guest instead of emulating anything.

> [!DEEPER] Going deeper
>
> - **Passthrough.** A device that is not shared, such as one virtual function of a network card, can be given to a single guest. Its register pages are then mapped in the G stage, and an IOMMU translates the device's DMA through the same guest physical addresses, so the guest drives real hardware with no exits at all. The price is that the hypervisor no longer sees or controls that device.
> - **Doorbells.** Paravirtual devices such as virtio keep almost all of their state in guest RAM, in rings of buffer descriptors, and leave only a small register window in the trapped region. The guest fills the rings at full speed and touches a register only to ring a doorbell. The section on [exits per character](#two-exits) returns to this.

<Quiz id="q1" />

## What the trap tells the hypervisor {#trap-info}

When a guest load or store hits a device window, HS-mode receives the usual trap CSRs. `scause` says load (21) or store (23). `sepc` holds the guest virtual address of the instruction. `stval` holds the guest virtual address that faulted, and `htval` holds the guest physical address shifted right by 2, whose low two bits are taken from `stval`, as the [previous chapter](/guest-page-faults-and-hlv#trap-values) explained. In this chapter's program the guest has VS-stage translation off, so its virtual and physical addresses are equal, but a hypervisor must always use `htval` for the guest physical address.

Take the guest's read of the UART's line status register, at the UART's base plus 5. `htval` holds 0x4000001, and shifted left by 2 it gives the base plus 4. The low two bits of `stval`, binary 01, restore the 5:

$$
\begin{aligned}
\text{gpa} &= (\texttt{htval} \ll 2) \mid (\texttt{stval} \mathbin{\&} 3)\\
&= \text{base} + 4 + 1.
\end{aligned}
$$

The specification allows `htval` to be 0 on a guest-page fault, so a hypervisor written for any hardware falls back to [walking the guest's page table](/guest-page-faults-and-hlv#exercise) for `stval` when it reads 0. QEMU provides it for these faults, and this chapter's program relies on that.

The address and the direction are not enough to emulate the access. The trap does not say how many bytes were accessed, which register supplies the value for a store or receives it for a load, whether a loaded byte is sign-extended, or how long the instruction is, so that the guest can continue after it. All four are in the instruction. The hypervisor extension offers the hypervisor that instruction in `htinst`, and when `htinst` is 0 the hypervisor reads the instruction from the guest's memory itself.

## htinst: the instruction, transformed {#htinst}

On every trap into HS-mode the hardware writes `htinst` with one of four kinds of value: zero, a transformation of the trapping instruction, a custom value (allowed only when the trapping instruction is itself non-standard), or a special pseudoinstruction. Except where a pseudoinstruction is required, zero is always allowed, and it means that the hardware gives no information for this trap. Transformations are defined only for instructions that make explicit memory accesses: loads, stores, atomics, and the hypervisor's own HLV, HLVX and HSV.

**The transformed form.** The hardware writes a modified copy of the instruction, cheap to produce and enough to emulate it. For a load it keeps the opcode, `rd` and `funct3`, puts an address offset in bits 19:15, where `rs1` was, and zeroes the immediate in bits 31:20. For a store it keeps the opcode, `funct3` and `rs2`, puts the address offset in bits 19:15 and zeroes both parts of the immediate, bits 31:25 and 11:7. The base register and the immediate are not needed, because the trap already gave the address. The address offset is the positive difference between the faulting virtual address in `stval` and the virtual address the instruction computed. It can be nonzero only for a misaligned access that crosses into a second page, where `stval` points at the part that faulted.

![Four 32-bit words drawn as field boxes. The load lbu t0, 5(s1), the word 0x54c283, has imm 5, rs1 9, funct3 4, rd 5 and opcode 0x03; its transformation 0x4283 has zero in bits 31 to 20, an offset of 0 in bits 19 to 15, and funct3 4, rd 5 and opcode 0x03 kept. The store sb a0, 0(s1), the word 0xa48023, has imm 0, rs2 10, rs1 9, funct3 0, imm 0 and opcode 0x23; its transformation 0xa00023 keeps rs2 10, funct3 0 and opcode 0x23 and has zeros elsewhere. Kept fields are gold, zeroed fields grey.](figures/transformed.svg)

*Figure 2. The UART driver's two instructions and the transformed values a trap can put in `htinst`.*

Figure 2 transforms the two instructions of a polling UART driver. The load `lbu t0, 5(s1)` keeps `funct3` 4, `rd` 5 (`t0`) and opcode 0x03, so its transformation is

$$
(4 \ll 12) \mid (5 \ll 7) \mid \text{0x03} = \text{0x4283}.
$$

The store `sb a0, 0(s1)` keeps `rs2` 10 (`a0`), `funct3` 0 and opcode 0x23, which gives $(10 \ll 20) \mid \text{0x23} = \text{0xa00023}$.

**Compressed instructions.** A guest built for `rv64gc` contains many 16-bit instructions, and the assembler compresses a load or store whenever it can. For a compressed instruction the hardware expands it to its 32-bit equivalent, transforms that, and then clears bit 1. Bits 1:0 of a transformed instruction are therefore binary 11 when the trapping instruction was 4 bytes long and 01 when it was 2 bytes long, which tells the hypervisor how far to move `sepc` afterwards. For example, `c.sw a1, 0(a0)` expands to `sw a1, 0(a0)`, whose transformation is 0xb02023, and clearing bit 1 gives 0xb02021, the value a trap on `c.sw` puts in `htinst`.

**Checking before trusting.** A nonzero value is a transformed standard instruction only if bit 0 is 1 and setting bit 1 turns it into the encoding of a standard instruction; then the trapping instruction was of that kind. On RV64 the specification also requires software to confirm that bits 63:32 are zero, because a future extension may define values that agree with today's instructions in their low 32 bits. Any value that fits none of the cases may be treated exactly like zero. Once the opcode and `funct3` show a basic load or store, the decoder need not check that the immediate fields are zero.

**Pseudoinstructions.** A guest-page fault can also happen during [the guest's own page-table walk](/guest-page-faults-and-hlv#trap-values). If the guest's VS-stage page table sits in guest RAM that the hypervisor has not backed yet, the hardware's implicit read of a page-table entry faults in the G stage. Then `htval` holds the guest physical address of that page-table entry instead of the data's address, and if `htval` is nonzero, `htinst` must hold one of the special values below. Zero is not allowed in this case.

| value | meaning |
|---|---|
| 0x3000 | 64-bit read for VS-stage address translation (RV64) |
| 0x3020 | 64-bit write for VS-stage address translation (RV64) |
| 0x2000 | 32-bit read for VS-stage address translation (RV32) |
| 0x2020 | 32-bit write for VS-stage address translation (RV32) |

Their bits 1:0 are 00, so they can never be mistaken for a transformed instruction. They are shaped like `ld x0, 0(x0)` (0x3003) and `sd x0, 0(x0)` (0x3023) with the low bits cleared. A write occurs only when the hardware itself updates the A or D bits of a VS-level page-table entry. The right response to a pseudoinstruction is to [back the guest page](/guest-page-faults-and-hlv#first-touch) that holds the page table and return with `sepc` unchanged, so that the guest's instruction runs again. A hypervisor does not emulate such an access, because the instruction at `sepc` is not the access that faulted.

<Quiz id="q2" />

<Quiz id="q3" />

## When htinst is zero: fetching with HLVX {#fetch}

QEMU fills `htinst` with a transformed instruction for these loads and stores, as the run later in this chapter shows. The specification lets hardware write zero instead, and a hypervisor that depends on `htinst` fails on such hardware, so it needs a second way to find the instruction.

The second way is to read the instruction at `sepc` exactly as the guest's fetch did: through the guest's VS-stage page table and then the G stage, with the permission check of an instruction fetch. That is what [`hlvx.hu`](/guest-page-faults-and-hlv#hlv) does. It reads 16 bits, and it requires execute permission instead of read permission, so it works on guest code pages that are execute-only. The hypervisor reads one halfword first. If its bits 1:0 are 11, the instruction is 32 bits long and the hypervisor reads the next halfword as well. Reading in halfwords also handles an instruction that starts 2 bytes before the end of a page.

The program in this chapter then transforms the fetched instruction in software, exactly as the hardware would, so that everything after this point handles a single format:

```c id="fetch"
static u64 hlvx_hu(u64 gva)
{
    u64 v;
    asm volatile("hlvx.hu %0, (%1)" : "=r"(v) : "r"(gva));
    return v;
}

/* htinst was 0: read the instruction the way the guest fetched it, then transform it */
static u64 fetch_and_transform(u64 pc)
{
    u32 lo = hlvx_hu(pc);
    if ((lo & 3) == 3) {                   /* 32 bits: a second halfword follows */
        u32 i = lo | (u32)hlvx_hu(pc + 2) << 16;
        u32 keep = (i & 0x7f) == 0x23 ? 0x1f0707f : 0x7fff;
        return i & keep;                   /* rs2 or rd, funct3, opcode; the rest 0 */
    }
    u32 f3 = lo >> 13, r = 8 + ((lo >> 2) & 7);   /* rd' or rs2' names x8-x15 */
    if ((lo & 3) != 0 || (f3 & 3) < 2)
        return 0;                          /* not c.lw, c.ld, c.sw or c.sd */
    u32 w = (f3 & 3) << 12;                /* funct3 2 (word) or 3 (doubleword) */
    u32 t = (f3 & 4) ? 0x23 | w | r << 20 : 0x03 | w | r << 7;
    return t & ~2u;                        /* bit 1 = 0: the original was compressed */
}
```

For a 32-bit load the mask 0x7fff keeps the opcode, `rd` and `funct3`, and for a store the mask 0x1f0707f keeps the opcode, `funct3` and `rs2`. For a 16-bit instruction the function handles the four integer loads and stores of quadrant 0: `c.lw`, `c.ld`, `c.sw` and `c.sd`, with `funct3` 2, 3, 6 and 7. Their 3-bit register fields name `x8` to `x15`, hence the `8 +`. Each is rebuilt as the matching 32-bit load or store with a zero immediate, and bit 1 is cleared. A full hypervisor also handles the stack-pointer-relative forms of quadrant 2 (`c.lwsp`, `c.sdsp` and the others) and the byte and halfword forms of Zcb; `c.fld` and `c.fsd` are floating-point and are refused like the other FP accesses.

Reading the instruction after the trap has one hazard. Another vCPU of the same guest can rewrite the instruction, or change the guest's page table, between the trap and the fetch. A hypervisor therefore checks that what it fetched agrees with what the hardware reported: a load for cause 21 and a store for cause 23. The trap handler later in this chapter makes exactly that check.

> [!DEEPER] Going deeper
>
> - The `hlvx.hu` can itself fault. If the guest's code page has been removed from the G stage, HS-mode takes a guest-page fault on its own instruction while handling the guest's exit. A hypervisor runs the fetch with a recovery path: it catches that fault, backs or restores the page, and returns to the guest without moving `sepc`, so the guest's access faults again and the second attempt succeeds.
> - M-mode has the same pair of registers for traps that it takes from a guest: `mtinst` receives the same kinds of value as `htinst`, and `mtval2` the shifted guest physical address. Firmware that emulates misaligned accesses for a guest uses them in the same way.

<Quiz id="q4" />

## Decoding a load or a store {#decode}

Whichever way the transformed instruction arrived, the hypervisor needs five facts from it: the instruction length, the access size, the direction, the register, and whether a loaded value is sign-extended. RV64's base encodings make this short:

```c id="decode"
/* a transformed load or store (from htinst or from fetch_and_transform) */
static int decode(u64 t, struct access *a)
{
    if ((t >> 32) != 0 || (t & 1) == 0 || ((t >> 15) & 31) != 0)
        return -1;                         /* 0, a pseudoinstruction, or misaligned */
    a->len = (t & 2) ? 4 : 2;              /* bit 1 clear: a compressed original */
    t |= 2;
    u32 op = t & 0x7f, f3 = (t >> 12) & 7;
    if (op == 0x03 && f3 != 7) {           /* lb lh lw ld lbu lhu lwu */
        a->is_load = 1;
        a->reg = (t >> 7) & 31;            /* rd */
        a->size = 1 << (f3 & 3);
        a->sign = !(f3 & 4);
        return 0;
    }
    if (op == 0x23 && f3 <= 3) {           /* sb sh sw sd */
        a->is_load = 0;
        a->reg = (t >> 20) & 31;           /* rs2 */
        a->size = 1 << f3;
        a->sign = 0;
        return 0;
    }
    return -1;                             /* AMOs, FP, vector: not emulated here */
}
```

The first test rejects zero, the pseudoinstructions, anything with bits 63:32 set, and accesses with a nonzero address offset. A misaligned access to a device register has no sensible meaning, so this hypervisor refuses it. Bit 1 then gives the length, and setting it turns the value into an ordinary 32-bit load or store. Opcode 0x03 marks every load and opcode 0x23 every store. A load writes `rd` in bits 11:7, and a store reads `rs2` in bits 24:20. In `funct3`, the low two bits give the width as a power of two and bit 2 marks the unsigned loads:

| funct3 | load | store | bytes | loaded value |
|---|---|---|---|---|
| 0 | `lb` | `sb` | 1 | sign-extended |
| 1 | `lh` | `sh` | 2 | sign-extended |
| 2 | `lw` | `sw` | 4 | sign-extended |
| 3 | `ld` | `sd` | 8 | all 64 bits |
| 4 | `lbu` | | 1 | zero-extended |
| 5 | `lhu` | | 2 | zero-extended |
| 6 | `lwu` | | 4 | zero-extended |

`funct3` 7 is not a load, and a store above 3 does not exist on RV64. Every other opcode is refused as well, including real instructions that can reach a device: atomics such as `amoswap.w`, floating-point loads and stores, and vector loads and stores. A guest that aims one of them at a device window gets an access fault.

**Problem.** A guest takes a load guest-page fault on the UART's line status register, and `htinst` holds 0x5503 after the trap. What does `decode()` report, and what happens next in this hypervisor, whose UART model accepts only 1-byte accesses, as the 16550's registers are one byte wide?

> [!SOLUTION] Show solution
>
> 1. Bits 63:32 are zero and bit 0 is 1. Bits 19:15 are $(\text{0x5503} \gg 15) \mathbin{\&} 31 = 0$, so the address offset is 0.
> 2. Bits 1:0 are binary 11, so the trapping instruction was 4 bytes long: `len` is 4.
> 3. The opcode is $\text{0x5503} \mathbin{\&} \text{0x7f} = \text{0x03}$, a load. `funct3` is $(\text{0x5503} \gg 12) \mathbin{\&} 7 = 5$, which is `lhu`: a 2-byte, zero-extended load.
> 4. `rd` is $(\text{0x5503} \gg 7) \mathbin{\&} 31 = 10$, which is `a0`.
> 5. The instruction was `lhu a0, imm(rs1)` for some base and offset. The decoder succeeds, but the UART model accepts only 1-byte accesses and refuses it. A full hypervisor injects a load access fault (cause 5) into the guest; this chapter's program prints a `cannot emulate` line naming cause 21 and the instruction 0x5503, and stops.

<Quiz id="q5" />

## Dispatch to a device model {#dispatch}

With the access decoded, the hypervisor needs the device that owns the address. Each device model registers a window, a base and a size, together with a read function and a write function:

```c id="devices"
struct vdev {
    const char *name;
    u64 base, size;
    int (*read)(u64 off, int size, u64 *val);
    int (*write)(u64 off, int size, u64 val);
    int exits;
};

static struct vdev devs[] = {
    { "UART",  0x10000000, 0x100,  uart_read,  uart_write,  0 },
    { "POWER", 0x100000,   0x1000, power_read, power_write, 0 },
};

static struct vdev *find_dev(u64 gpa)
{
    for (u32 i = 0; i < sizeof devs / sizeof devs[0]; i++)
        if (gpa - devs[i].base < devs[i].size)
            return &devs[i];
    return 0;                              /* no device here */
}
```

`find_dev()` tests each window with a single unsigned comparison. If the address lies below the base, `gpa - base` wraps around to a huge number, so one test checks both ends of the window. A model never sees a guest physical address. It receives the offset into its own window and the access size, so the same model would work at any base address.

The access itself is a few lines:

```c id="emulate"
/* the access on the model: a load fills rd, a store hands over rs2 */
static int emulate(struct vdev *d, struct access *a, u64 off, u64 *val)
{
    if (a->is_load) {
        if (d->read(off, a->size, val) < 0)
            return -1;
        if (a->reg != 0)                   /* x0: the read still happens */
            regs[a->reg] = extend(*val, a->size, a->sign);
        return 0;
    }
    *val = regs[a->reg] & ones(a->size);
    return d->write(off, a->size, *val);
}
```

For a load the model's read function produces a value, and the hypervisor widens it to 64 bits according to the access size and sign and writes it into the guest's saved register `rd`. A load into `x0` still calls the read function and only skips the register write. That matters for registers with side effects: a guest that reads the PLIC's claim register into `zero` really has claimed an interrupt, as it would have on hardware. For a store the hypervisor takes the low `size` bytes of `rs2` and passes them to the write function.

The trap handler ties the steps together:

```c id="hs-trap"
void hs_trap(void)
{
    u64 cause = csrr(scause), pc = csrr(sepc), tinst = csrr(htinst);
    u64 gpa = csrr(htval) << 2 | (csrr(stval) & 3);
    int fetched = tinst == 0 || round == 2;   /* round 2 ignores htinst */
    if (fetched)
        tinst = fetch_and_transform(pc), nfetch++;
    struct access a;
    struct vdev *d = find_dev(gpa);
    if (decode(tinst, &a) < 0 || a.is_load != (cause == 21) || d == 0)
        give_up(cause, tinst);             /* a hypervisor would inject an access fault */
    u64 off = gpa - d->base, val;
    if (emulate(d, &a, off, &val) < 0)
        give_up(cause, tinst);
    record(cause, tinst, fetched, &a, d, off, val);
    csrw(sepc, pc + a.len);                /* past the emulated instruction */
    if (guest_off)
        end_round();                       /* the guest asked to power off */
}
```

It reads `scause`, `sepc`, `htinst`, `htval` and `stval` first, before anything else can trap and overwrite them. When anything fails (no device owns the address, the instruction does not decode, the direction disagrees with the cause, or the model refuses), a real hypervisor makes the guest see what a real board would do for an access that reaches no device. It injects a load access fault (cause 5) or a store/AMO access fault (cause 7) into the guest, which means doing in software what [a trap into VS-mode](/h-extension-modes-and-csrs#trap-routing) does in hardware: writing `vsepc`, `vscause` and `vstval`, updating `vsstatus` (SPP from the guest's previous privilege, SPIE from SIE, SIE cleared), and resuming the guest in VS-mode at the address in `vstvec`, and the guest kernel's handler deals with it ([the next chapter](/hypervisor-sbi-and-virtual-instructions#csr-emulation) writes this injection in code). A broken or hostile guest can therefore only hurt itself. This teaching program stops instead and prints what it could not emulate. Three names belong to the test around the hypervisor: `record()` prints one line per exit, and the program runs the guest twice, the second `round` ignoring `htinst` so that every instruction goes through `fetch_and_transform()`; `end_round()` runs when the guest powers off. The section after next shows both rounds.

The last step moves `sepc` past the instruction by `len`, 4 or 2 bytes. When the hypervisor returns with `sret`, the guest continues with the next instruction as though its load or store had completed normally. This is the opposite of the [first-touch case](/guest-page-faults-and-hlv#first-touch) in the previous chapter. There the hypervisor only made the page present and the hardware performed the access when the instruction ran again, so `sepc` had to stay where it was. Here the hypervisor has performed the access itself, and running the instruction again would perform it twice.

> [!DEEPER] Going deeper
>
> - Linux's KVM follows the same steps on RISC-V. On a load or store guest-page fault it uses `htinst` when bit 0 is set and otherwise reads the instruction from guest memory itself, then decodes it. When no device model inside the kernel claims the address, KVM returns to the user-space VMM, such as QEMU, with an MMIO exit that carries the address, the size and, for a store, the data. The register write for a load and the advance of `sepc` happen when the VMM runs the vCPU again. That round trip through user space costs much more than an exit handled in the kernel, which is one reason why KVM emulates some devices, such as the interrupt controller, inside the kernel.
> - Where the address comes from matters for security. The hypervisor must decide which device owns the address from `htval`, never from anything the guest controls, such as the registers of the decoded instruction. Otherwise a guest could make the hypervisor read or write memory outside its device windows.

<Quiz id="q6" />

## The virtual 16550 {#vuart}

A model has to behave like the chip the guest's driver was written for, at the offsets of the real chip. This one implements the part of the 16550 that a polling driver uses:

```c id="vuart"
#define LSR_THRE 0x20                      /* transmit holding register empty */
#define LSR_TEMT 0x40                      /* transmitter empty */

static int uart_read(u64 off, int size, u64 *val)
{
    if (size != 1)
        return -1;                         /* 16550 registers are one byte wide */
    *val = off == 5 ? LSR_THRE | LSR_TEMT : 0;   /* LSR: always ready; RBR: no input */
    return 0;
}

static int uart_write(u64 off, int size, u64 val)
{
    if (size != 1)
        return -1;
    if (off == 0 && nout < sizeof out)
        out[nout++] = val;                 /* THR: one character for the console */
    return 0;                              /* IER, FCR, LCR, MCR, SCR: accepted, ignored */
}
```

The 16550's registers are one byte wide. Offset 0 is the transmit holding register (THR) on a write and the receive buffer (RBR) on a read, offset 1 is the interrupt enable register, and offset 5 is the line status register (LSR). In the LSR, bit 5 (THRE, 0x20) says that the transmit holding register can take another byte and bit 6 (TEMT, 0x40) says that the transmitter is idle. The model's transmitter is never busy, because a byte copied into the hypervisor's buffer is sent at once, so every LSR read returns $\text{0x20} \mid \text{0x40} = \text{0x60}$. A real hypervisor passes each transmitted byte to the host's console, usually through a buffer that a host process reads, and a full buffer can make the guest wait, as a slow serial line would.

A fuller model keeps more state. With bit 7 of the line control register (DLAB) set, offset 0 holds the low byte of the baud-rate divisor instead of the transmit register, so the model must track the line control register to route the write. A model that accepts input sets bit 0 of the LSR (data ready) when the host has typed something, returns that byte from the RBR and raises the UART's interrupt line, which is the subject of [virtual interrupts](/virtual-interrupts-and-guest-timers#emulated-plic).

The model also has to decide what a wrong-sized access means. The chip defines only byte accesses, so a 4-byte `sw` to the THR has no meaning on real hardware. This model refuses every access that is not 1 byte wide, and the hypervisor turns that into an access fault for the guest. Another emulator might take the low byte and ignore the rest. Either choice is acceptable as long as the model defines it.

The second device in the program is QEMU's test device at 0x100000, which has one 4-byte register. Writing 0x5555 to it powers the machine off. Its model accepts only a 4-byte store at offset 0 and records that the guest asked to power off.

## One store, from the guest to the model and back {#one-store}

Figure 3 puts the pieces together for the store that prints one character.

![Two lanes, the guest in VS-mode on the left and the hypervisor in HS-mode on the right, time running down, with nine numbered steps. The guest executes sb a0, 0(s1) on a page that is not mapped, which raises a store guest-page fault, cause 23. The hypervisor rebuilds the guest physical address from htval and stval, takes the instruction from htinst, 0xa00023, or fetches it with hlvx.hu at sepc, decodes a 1-byte store from x10, finds the UART at offset 0 in its device table, and lets the model send the byte. It then moves sepc on by 4 and returns with sret, and the guest continues as if the store had completed.](figures/sb-path.svg)

*Figure 3. One emulated store. The guest executes one instruction and sees it complete; everything else happens in HS-mode.*

The program runs this on QEMU with nothing else around it. M-mode delegates load and store guest-page faults to HS-mode. HS-mode builds a G stage with one 1 GiB leaf that maps guest physical addresses from 0x80000000 to the same host addresses, leaves the first gibibyte, where every device lives, empty, and enters the guest in VS-mode. The guest is a polling UART driver followed by a power-off:

```asm id="guest"
# guest.S: the guest, run in VS-mode. It prints through a 16550 UART at 0x10000000 the way
# a polling driver does, then powers the machine off through the test device at 0x100000.
        .text
        .globl guest_entry
        .balign 4
guest_entry:
        la   s0, msg
        li   s1, 0x10000000        # the UART, as the guest sees it
next:   lbu  a0, 0(s0)             # the next character (guest RAM)
        beqz a0, done
wait:   lbu  t0, 5(s1)             # LSR: may I send?
        andi t0, t0, 0x20          # THRE, bit 5
        beqz t0, wait
        sb   a0, 0(s1)             # THR: send the byte
        addi s0, s0, 1
        j    next
done:   li   a0, 0x100000          # the power-off device
        li   a1, 0x5555            # the value that means "power off"
        c.sw a1, 0(a0)             # a 16-bit store
        j    done
msg:    .asciz "hi\n"
```

The guest runs twice. In the first round the hypervisor decodes `htinst`. In the second round it ignores `htinst`, fetches every instruction with `hlvx.hu` and transforms it in software, and it checks that each exit decodes to the same access with the same value as in the first round. The first round prints one line per exit:

```text id="mmio-out"
#  cause  decoded   from    access   reg  device   value   sepc
1  21    0x4283    htinst  load 1   x5   UART+5   0x60    +4
2  23    0xa00023  htinst  store 1  x10  UART+0   0x68    +4
3  21    0x4283    htinst  load 1   x5   UART+5   0x60    +4
4  23    0xa00023  htinst  store 1  x10  UART+0   0x69    +4
5  21    0x4283    htinst  load 1   x5   UART+5   0x60    +4
6  23    0xa00023  htinst  store 1  x10  UART+0   0xa     +4
7  23    0xb02021  htinst  store 4  x11  POWER+0  0x5555  +2
guest printed "hi\n" in 7 exits: UART 6, POWER 1; cause 21: 3, cause 23: 4
round 2, htinst ignored: 7 instructions fetched with hlvx.hu, same 7 accesses
```

<details><summary>Full program</summary>

```c id="mmio-full"
/* mmio.c: a guest prints "hi\n" through a UART that the G stage never maps.
 * Every access to a device traps to HS-mode, which decodes htinst (or the
 * instruction it fetches itself), runs a device model and moves sepc on.
 * QEMU virt, -bios none: M-mode sets up, HS-mode is the hypervisor, VS the guest. */
typedef unsigned long u64;
typedef unsigned int u32;

#define csrr(c)    ({ u64 v_; asm volatile("csrr %0, " #c : "=r"(v_)); v_; })
#define csrw(c, v) asm volatile("csrw " #c ", %0" : : "r"((u64)(v)))
#define csrs(c, v) asm volatile("csrs " #c ", %0" : : "r"((u64)(v)))
#define csrc(c, v) asm volatile("csrc " #c ", %0" : : "r"((u64)(v)))

asm(".include \"exit.S\"");

extern char guest_entry[];                 /* guest.S */
u64 regs[32];                              /* the guest's registers while HS runs */
static u64 groot[2048] __attribute__((aligned(16384)));
static int round = 1, guest_off, nexits, ncause[2], nfetch;
static char out[16];                       /* what the guest sent to the UART */
static u32 nout;
static u64 log1[16][3];                    /* round 1: decoded value, device, data */

/* ---------------------------------------------------------------- printing (HS, real UART) */
static int col;
static void putc_(char c)
{
    volatile char *uart = (volatile char *)0x10000000;
    while ((uart[5] & 0x20) == 0)
        ;
    uart[0] = c;
    col = c == '\n' ? 0 : col + 1;
}
static void puts_(const char *s) { while (*s) putc_(*s++); }
static void tab(int c) { do putc_(' '); while (col < c); }
static void dec(u64 v) { if (v >= 10) dec(v / 10); putc_('0' + v % 10); }
static void hex(u64 v)
{
    int d = 16;
    puts_("0x");
    while (d > 1 && ((v >> (4 * (d - 1))) & 15) == 0)
        d--;
    while (d-- > 0)
        putc_("0123456789abcdef"[(v >> (4 * d)) & 15]);
}

/* ---------------------------------------------------------------- device models */
#define LSR_THRE 0x20                      /* transmit holding register empty */
#define LSR_TEMT 0x40                      /* transmitter empty */

static int uart_read(u64 off, int size, u64 *val)
{
    if (size != 1)
        return -1;                         /* 16550 registers are one byte wide */
    *val = off == 5 ? LSR_THRE | LSR_TEMT : 0;   /* LSR: always ready; RBR: no input */
    return 0;
}

static int uart_write(u64 off, int size, u64 val)
{
    if (size != 1)
        return -1;
    if (off == 0 && nout < sizeof out)
        out[nout++] = val;                 /* THR: one character for the console */
    return 0;                              /* IER, FCR, LCR, MCR, SCR: accepted, ignored */
}

static int power_read(u64 off, int size, u64 *val)
{
    (void)off, (void)size;
    *val = 0;
    return 0;
}

static int power_write(u64 off, int size, u64 val)
{
    if (off != 0 || size != 4)
        return -1;
    if (val == 0x5555)
        guest_off = 1;                     /* the guest asked to power off */
    return 0;
}

struct vdev {
    const char *name;
    u64 base, size;
    int (*read)(u64 off, int size, u64 *val);
    int (*write)(u64 off, int size, u64 val);
    int exits;
};

static struct vdev devs[] = {
    { "UART",  0x10000000, 0x100,  uart_read,  uart_write,  0 },
    { "POWER", 0x100000,   0x1000, power_read, power_write, 0 },
};

static struct vdev *find_dev(u64 gpa)
{
    for (u32 i = 0; i < sizeof devs / sizeof devs[0]; i++)
        if (gpa - devs[i].base < devs[i].size)
            return &devs[i];
    return 0;                              /* no device here */
}

/* ---------------------------------------------------------------- decoding */
struct access { int len, size, is_load, reg, sign; };

/* a transformed load or store (from htinst or from fetch_and_transform) */
static int decode(u64 t, struct access *a)
{
    if ((t >> 32) != 0 || (t & 1) == 0 || ((t >> 15) & 31) != 0)
        return -1;                         /* 0, a pseudoinstruction, or misaligned */
    a->len = (t & 2) ? 4 : 2;              /* bit 1 clear: a compressed original */
    t |= 2;
    u32 op = t & 0x7f, f3 = (t >> 12) & 7;
    if (op == 0x03 && f3 != 7) {           /* lb lh lw ld lbu lhu lwu */
        a->is_load = 1;
        a->reg = (t >> 7) & 31;            /* rd */
        a->size = 1 << (f3 & 3);
        a->sign = !(f3 & 4);
        return 0;
    }
    if (op == 0x23 && f3 <= 3) {           /* sb sh sw sd */
        a->is_load = 0;
        a->reg = (t >> 20) & 31;           /* rs2 */
        a->size = 1 << f3;
        a->sign = 0;
        return 0;
    }
    return -1;                             /* AMOs, FP, vector: not emulated here */
}

static u64 hlvx_hu(u64 gva)
{
    u64 v;
    asm volatile("hlvx.hu %0, (%1)" : "=r"(v) : "r"(gva));
    return v;
}

/* htinst was 0: read the instruction the way the guest fetched it, then transform it */
static u64 fetch_and_transform(u64 pc)
{
    u32 lo = hlvx_hu(pc);
    if ((lo & 3) == 3) {                   /* 32 bits: a second halfword follows */
        u32 i = lo | (u32)hlvx_hu(pc + 2) << 16;
        u32 keep = (i & 0x7f) == 0x23 ? 0x1f0707f : 0x7fff;
        return i & keep;                   /* rs2 or rd, funct3, opcode; the rest 0 */
    }
    u32 f3 = lo >> 13, r = 8 + ((lo >> 2) & 7);   /* rd' or rs2' names x8-x15 */
    if ((lo & 3) != 0 || (f3 & 3) < 2)
        return 0;                          /* not c.lw, c.ld, c.sw or c.sd */
    u32 w = (f3 & 3) << 12;                /* funct3 2 (word) or 3 (doubleword) */
    u32 t = (f3 & 4) ? 0x23 | w | r << 20 : 0x03 | w | r << 7;
    return t & ~2u;                        /* bit 1 = 0: the original was compressed */
}

static u64 extend(u64 v, int size, int sign)
{
    int sh = 64 - 8 * size;
    return sign ? (u64)((long)(v << sh) >> sh) : v << sh >> sh;
}

static u64 ones(int size) { return size == 8 ? ~0UL : (1UL << 8 * size) - 1; }

/* ---------------------------------------------------------------- reporting */
static void give_up(u64 cause, u64 tinst)
{
    puts_("cannot emulate: cause ");
    dec(cause);
    puts_(", instruction ");
    hex(tinst);
    putc_('\n');
    asm volatile("li a0, 1\n j fail");
    __builtin_unreachable();
}

static void record(u64 cause, u64 tinst, int fetched, struct access *a,
                   struct vdev *d, u64 off, u64 val)
{
    ncause[cause == 23]++;
    d->exits++;
    if (round == 2) {                       /* the same accesses as round 1? */
        u64 *r = log1[nexits++];
        if (r[0] != tinst || r[1] != (u64)(d - devs) || r[2] != val)
            give_up(cause, tinst);
        return;
    }
    u64 *r = log1[nexits++];
    r[0] = tinst, r[1] = d - devs, r[2] = val;
    dec(nexits);
    tab(3); dec(cause);
    tab(9); hex(tinst);
    tab(19); puts_(fetched ? "hlvx" : "htinst");
    tab(27); puts_(a->is_load ? "load " : "store "); dec(a->size);
    tab(36); putc_('x'); dec(a->reg);
    tab(41); puts_(d->name); putc_('+'); dec(off);
    tab(50); hex(val);
    tab(58); puts_("+"); dec(a->len);
    putc_('\n');
}

static void end_round(void)
{
    if (round == 1) {
        puts_("guest printed \"");
        for (u32 i = 0; i < nout; i++)
            out[i] == '\n' ? puts_("\\n") : putc_(out[i]);
        puts_("\" in "); dec(nexits);
        puts_(" exits: UART "); dec(devs[0].exits);
        puts_(", POWER "); dec(devs[1].exits);
        puts_("; cause 21: "); dec(ncause[0]);
        puts_(", cause 23: "); dec(ncause[1]);
        putc_('\n');
        round = 2, guest_off = 0, nexits = nfetch = 0;
        for (int i = 0; i < 32; i++)
            regs[i] = 0;
        csrw(sepc, guest_entry);           /* run the guest again from the start */
        return;
    }
    puts_("round 2, htinst ignored: ");
    dec(nfetch);
    puts_(" instructions fetched with hlvx.hu, same ");
    dec(nexits);
    puts_(" accesses\n");
    asm volatile("j pass");
}

/* ---------------------------------------------------------------- one exit, in HS-mode */
/* the access on the model: a load fills rd, a store hands over rs2 */
static int emulate(struct vdev *d, struct access *a, u64 off, u64 *val)
{
    if (a->is_load) {
        if (d->read(off, a->size, val) < 0)
            return -1;
        if (a->reg != 0)                   /* x0: the read still happens */
            regs[a->reg] = extend(*val, a->size, a->sign);
        return 0;
    }
    *val = regs[a->reg] & ones(a->size);
    return d->write(off, a->size, *val);
}

void hs_trap(void)
{
    u64 cause = csrr(scause), pc = csrr(sepc), tinst = csrr(htinst);
    u64 gpa = csrr(htval) << 2 | (csrr(stval) & 3);
    int fetched = tinst == 0 || round == 2;   /* round 2 ignores htinst */
    if (fetched)
        tinst = fetch_and_transform(pc), nfetch++;
    struct access a;
    struct vdev *d = find_dev(gpa);
    if (decode(tinst, &a) < 0 || a.is_load != (cause == 21) || d == 0)
        give_up(cause, tinst);             /* a hypervisor would inject an access fault */
    u64 off = gpa - d->base, val;
    if (emulate(d, &a, off, &val) < 0)
        give_up(cause, tinst);
    record(cause, tinst, fetched, &a, d, off, val);
    csrw(sepc, pc + a.len);                /* past the emulated instruction */
    if (guest_off)
        end_round();                       /* the guest asked to power off */
}

/* ---------------------------------------------------------------- trap vector (HS) */
__attribute__((naked, aligned(4))) static void hs_vec(void)
{
    asm volatile(
        "        csrrw t0, sscratch, t0\n"   /* t0 = regs, sscratch = guest t0 */
        "        .irp n,1,2,3,4,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
        "        sd   x\\n, (\\n * 8)(t0)\n"
        "        .endr\n"
        "        csrr t1, sscratch\n"
        "        sd   t1, 40(t0)\n"
        "        csrw sscratch, t0\n"
        "        la   sp, _stack_top\n"
        "        call hs_trap\n"
        "        csrr t0, sscratch\n"
        "        .irp n,1,2,3,4,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
        "        ld   x\\n, (\\n * 8)(t0)\n"
        "        .endr\n"
        "        ld   t0, 40(t0)\n"
        "        sret\n");
}

/* ---------------------------------------------------------------- HS: build the G stage, enter the guest */
void hs_main(void)
{
    /* GPA 2 GiB to 3 GiB is guest RAM, at the same host addresses: one 1 GiB
     * leaf (V R W X U A D). GPA 0 to 1 GiB, where the devices are, stays empty. */
    groot[2] = (0x80000000UL >> 2) | 0xdf;
    csrw(hgatp, (8UL << 60) | (1UL << 44) | ((u64)groot >> 12));   /* Sv39x4, VMID 1 */
    asm volatile("hfence.gvma zero, zero");
    csrw(vsatp, 0);                        /* the guest translates nothing itself */
    csrw(stvec, hs_vec);
    csrw(sscratch, regs);
    csrs(hstatus, 1 << 7);                 /* SPV: sret enters V = 1 */
    csrs(sstatus, 1 << 8);                 /* SPP = S: VS-mode */
    puts_("#  cause  decoded   from    access   reg  device   value   sepc\n");
    csrw(sepc, guest_entry);
    asm volatile("sret");
    __builtin_unreachable();
}

/* ---------------------------------------------------------------- M-mode */
__attribute__((naked, aligned(4))) static void m_trap(void)
{
    asm volatile("li a0, 2\n j fail");     /* nothing should reach M-mode */
}

void m_main(void)
{
    csrw(mtvec, m_trap);
    csrw(pmpaddr0, -1UL);                  /* S and U may reach all memory */
    csrw(pmpcfg0, 0x1f);
    csrw(medeleg, (1 << 21) | (1 << 23));  /* load and store guest-page faults to HS */
    csrc(mstatus, 3UL << 11 | 1UL << 39);  /* MPP = 0, MPV = 0 */
    csrs(mstatus, 1 << 11);                /* MPP = S: mret enters HS-mode */
    csrw(mepc, hs_main);
    asm volatile("mret");
    __builtin_unreachable();
}

__attribute__((naked, section(".text.init"))) void _start(void)
{
    asm volatile("la sp, _stack_top\n"
                 "j m_main\n");
}
```

</details>

Each character costs a load of the LSR into `t0` (register 5) followed by a store of the character from `a0` (register 10): 0x68 is `h`, 0x69 is `i` and 0xa is the newline. Every LSR read returned 0x60, so the guest never waited. The `decoded` column shows the transformed instructions from Figure 2, 0x4283 and 0xa00023, so QEMU writes `htinst` for these faults. Exit 7 is the compressed `c.sw` to the test device. Its transformed value 0xb02021 ends in binary 01, the access is 4 bytes from `x11` (`a1`), and `sepc` moves on by 2. The last line confirms that the software transformation of the fetched instructions agrees with QEMU's `htinst` for all seven exits, so this hypervisor also works on hardware that writes zero.

## Why one character costs two exits {#two-exits}

The guest printed 3 characters and took $2 \times 3 + 1 = 7$ exits, 6 of them for the characters. On real hardware the LSR read is cheap and necessary, because a 16550 accepts one byte at a time and the driver must ask before each one. Under trap-and-emulate each of those accesses is a full exit: a trap into HS-mode, saving the guest's registers, decoding, the model, restoring the registers and an `sret`, many instructions of hypervisor code where the guest asked for one load. A driver that polls the status register before every write pays two exits per character:

$$
\text{exits} = 2n \text{ for } n \text{ characters.}
$$

A 12-character line costs 24 exits. The same rule holds for any device: the exits per device operation are the number of register accesses the driver makes for it, and a driver written for a real chip makes several.

![Two horizontal bars for printing the 12-character line "hello world" with a newline. The 16550 with a polling driver takes 24 exits, 12 loads of the line status register and 12 stores to the transmit register. The SBI debug console takes 1 exit, a single ecall that passes the whole buffer.](figures/exits-per-line.svg)

*Figure 4. One line of output through the emulated 16550 and through the SBI debug console.*

The model cannot remove these exits. The guest reads the LSR because its driver was written for a chip whose transmitter can be busy, and under trap-and-emulate the driver stays as it is. What can change is the device the guest uses. A [paravirtual](/protection-virtual-everything#paravirtualization) device is designed for a hypervisor. With the SBI debug console the guest passes the address and length of a whole buffer to the hypervisor in one `ecall` (Figure 4), which [the next chapter](/hypervisor-sbi-and-virtual-instructions#hypervisor-as-sbi) implements. With a virtio console the guest places buffers in a ring in its own RAM, which needs no exits, and then stores once to a notify register, one exit for any number of characters. For this reason a hypervisor often gives its guest a paravirtual console, such as the SBI console (`hvc0` in Linux) or virtio-console, and the guest is booted with `console=` pointing at it instead of the emulated UART.

<Quiz id="q7" />

## Counting exits by cause {#counting}

A hypervisor counts its exits, because the counts show where a guest spends time outside its own code. The natural key is `scause`: its interrupt bit and its exception code. This program counted 3 exits with cause 21 and 4 with cause 23, and in its summary line it also counted them by device: 6 for the UART and 1 for the test device.

The two views answer different questions. The cause buckets are broader than they look, because a guest-page fault on RAM, a first touch, lands in the same cause 21 or 23 buckets as an access to a device. A hypervisor that wants to know how many accesses it emulated counts after `find_dev()` has found a device, as this program's per-device counts do. The per-device counts then point to the device worth replacing: a guest whose UART dominates the count is a guest that should be using a paravirtual console. Interrupts that arrive while the guest runs are exits too, with the interrupt bit set in `scause`, and are counted in their own buckets.

In a real guest such counts depend on timing, such as how many timer interrupts arrive during a boot, so they change a little from run to run. This chapter's program has no interrupts, which is why its counts are exact.

## A last exercise {#exercise}

The guest is changed in two ways: it prints `ok` and a newline instead of `hi` and a newline, and the power-off store is written as the 4-byte `sw a1, 0(a0)` instead of `c.sw`. Predict the number of exits, the `decoded` value of the last exit and how far `sepc` moves for it.

> [!SOLUTION] Show solution
>
> 1. The message still has 3 characters, and each costs an LSR load and a THR store, so there are $2 \times 3 = 6$ UART exits. The power-off store adds one: 7 exits.
> 2. `sw a1, 0(a0)` keeps `rs2` 11, `funct3` 2 and opcode 0x23 in its transformation:
>
>    $$
>    \begin{aligned}
>    &(11 \ll 20) \mid (2 \ll 12) \mid \text{0x23}\\
>    &= \text{0xb02023}.
>    \end{aligned}
>    $$
>
> 3. Bits 1:0 are binary 11, so the instruction was 4 bytes long and `sepc` moves on by 4. The decoded access is the same 4-byte store from `x11` as before; only the length differs.

The next chapter turns to the exits a guest makes on purpose: its `ecall`s to the SBI, which the hypervisor implements, and the instructions that the H extension stops a guest from running with a virtual-instruction exception.
