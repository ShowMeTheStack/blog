---
title: "Lab: Build a Tiny Hypervisor I: Boot to HS, a G Stage and the World Switch"
slug: "build-a-tiny-hypervisor-1"
date: "2026-12-22"
updated: "2026-12-22"
description: "A lab in four steps on QEMU's virt machine: start in M-mode and drop to HS-mode, give a guest 2 MiB of RAM through a G stage, switch into the guest and back, and answer its SBI console and shutdown calls."
tags: [risc-v, hypervisor, h-extension, virtualization, bare-metal, qemu, sbi, lab]
series: "riscv"
series_order: 38
teaches: [lab-hyp-boot-to-hs, lab-hyp-gstage-map, vcpu-world-switch, vcpu-state, vcpu-exit-dispatch, lab-hyp-sbi-console]
mentions: [hedeleg-hideleg, hstatus-fields, g-stage-translation, vs-ecall-to-hs, hypervisor-as-sbi, trap-handler-context-save]
prerequisites: [virtual-interrupts-and-guest-timers]
merged_from: []
---

The six chapters before this one took the hypervisor extension apart: the V bit and the five modes, the G stage, guest-page faults, trap-and-emulate, SBI for guests and virtual interrupts. In this lab you put the parts together into a working hypervisor of about 350 lines of C and assembly. It boots QEMU's virt machine with no firmware, runs one guest in VS-mode, prints what the guest asks it to print and powers the machine off when the guest asks to shut down. [The second part of the lab](/build-a-tiny-hypervisor-2) extends the same program with an emulated UART, a guest timer and guest memory that is filled in on demand.

You build the hypervisor in four steps, and each step ends with output you can check:

1. M-mode starts the machine, sends the guest's traps to HS-mode and drops to HS-mode.
2. HS-mode builds a G stage that gives the guest 2 MiB of RAM.
3. A vCPU structure and a world switch move the hart into the guest and back.
4. An exit handler answers the guest's SBI calls for a console and for shutdown.

**Prerequisites:** [the V bit, the five modes and the H CSRs](/h-extension-modes-and-csrs), [two-stage translation](/two-stage-translation), [SBI for guests](/hypervisor-sbi-and-virtual-instructions), and bare-metal start-up code as in [the boot chapter](/riscv-boot-sbi-and-device-trees) and [the first bare-metal labs](/riscv-bare-metal-labs-1).

## The machine you will build {#machine}

A hypervisor and its guest share one hart and one block of RAM, so the first decision is where everything lives. On QEMU's virt machine with no firmware, a few instructions of the reset ROM at 0x1000 jump in M-mode to 0x80000000, and the hypervisor's code, data and stack sit there. The G-stage page tables start at 0x80100000 in a region of their own. The guest's 2 MiB of RAM is host memory from 0x80200000 upwards, but the G stage shows it to the guest at guest physical address (GPA) 0x80000000, where a RISC-V kernel expects RAM on this machine. The guest's code starts at the bottom of its RAM, and its only data, a message, sits 1 MiB higher.

![Two columns of memory with addresses growing upwards. Host physical memory: the hypervisor at 0x80000000, the G-stage tables at 0x80100000 (root 16 KiB, level 1 4 KiB), guest code at 0x80200000 and guest data at 0x80300000, with the UART at 0x10000000 and the power-off device at 0x100000 below. Guest physical memory: guest code at GPA 0x80000000 and the message at GPA 0x80100000, with arrows to their host copies. The G stage adds 2 MiB; nothing else is mapped for the guest.](figures/memory-map.svg)

*Figure 1. Where the hypervisor, its tables and the guest live, as the host and as the guest see them.*

The hypervisor and the guest are linked into one ELF file, which QEMU loads with `-kernel`. One link gives every symbol one address, and for the guest that is a host physical address (HPA): the linker puts the guest's first instruction at 0x80200000, while the guest sees that instruction at GPA 0x80000000 and executes it there. There are two ways to reconcile the numbers. The G stage could map the guest at GPA = HPA, or the guest could avoid absolute addresses so that it runs wherever it is placed. This lab takes the second way. It keeps the guest at the address a real kernel would use, and it makes the translation visible in every address the hypervisor prints.

The guest therefore names its data only with `lla`, which assembles to an `auipc` and an `addi` and computes the address [relative to the pc](/riscv-assembly-to-executable). The G stage moves the code and the data by the same 2 MiB, so the distance between them is unchanged and the computed address is the right GPA. A guest that stored an absolute address, for example a pointer written with `.dword msg`, would hold a host address and break.

The program is four files. `hyp1-entry.S` holds the M-mode start and the world switch, `hyp1.c` the hypervisor, `guest1.S` the guest, and the link script `hyp1.ld` pins each region to its address. Build and run the finished lab with:

```sh id="build"
riscv64-unknown-elf-gcc -march=rv64gc_h -mabi=lp64d -mcmodel=medany \
    -nostdlib -ffreestanding -T hyp1.ld \
    -o hyp1.elf hyp1-entry.S hyp1.c guest1.S
qemu-system-riscv64 -machine virt -cpu rv64,h=true -bios none -m 128M \
    -nographic -nic none -kernel hyp1.elf
```

On macOS the Homebrew cross compiler is called `riscv64-elf-gcc`, with the same flags. `-cpu rv64,h=true` asks QEMU for the hypervisor extension, and `-nic none` leaves the machine without a network card. QEMU ends when the hypervisor writes to the power-off device; if a mistake leaves it running, type Ctrl-A and then X.

<details><summary>Full program: hyp1.ld</summary>

```ld id="linker"
/* hyp1.ld: where the tiny hypervisor's pieces live in host physical memory */
OUTPUT_ARCH("riscv")
ENTRY(_start)
SECTIONS
{
  . = 0x80000000;                          /* the reset ROM jumps here, M-mode */
  .text : { *(.text.init) *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) *(.srodata .srodata.*) }
  .data : { *(.data .data.*) *(.sdata .sdata.*) }
  .bss : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) }
  . = ALIGN(16) + 0x4000;
  stack_top = .;                           /* 16 KiB of stack for M-mode and HS-mode */
  . = 0x80100000;
  .gstage : { *(.gstage) }                 /* G-stage page tables, 16 KiB root first */
  . = 0x80200000;
  .guest : { *(.guest) }                   /* guest code: its 2 MiB of RAM starts here */
  . = 0x80300000;
  .guest.data : { *(.guest.data) }         /* guest data, 1 MiB further on */
}
```

</details>

When all four steps are done, the run prints:

```text id="hyp1-out" output-of="hyp1"
M:  medeleg 0xf0b504, mret to HS-mode
HS: running, hstatus 0x200000000
HS: hgatp mode 8, VMID 1, root 0x80100000
HS: GPA 0x80000000 -> HPA 0x80200000, 2 MiB
HS: entering the guest at GPA 0x80000000
HS: DBCN write, 22 bytes at GPA 0x80100000 (HPA 0x80300000)
Hello from the guest!
HS: SRST type 0, reason 0: guest stopped
HS: exit count 2 (cause 10: 2)
```

Lines that start with `M:` or `HS:` come from the hypervisor; the greeting between them comes from the guest. Each step adds some of these lines, so you can build the program a step at a time and compare as you go.

To run a step before the later ones exist, start from the full `hyp1.c` at the end of Step 4 and cut `hs_main` short. After Step 1, `hs_main` is just its `hstatus` print followed by `power_off(0)`. After Step 2, it also writes 0 to `satp`, `hedeleg` and `hideleg` and calls `gstage_init()` before `power_off(0)`. In Step 3 add the loop, with the `handle_exit` of Step 4 minus its `cause == 10` branch.

## Step 1: from M-mode to HS-mode {#boot-to-hs}

**Objective:** leave M-mode for HS-mode, with every trap the guest can cause routed to HS-mode.

After reset the hart runs in M-mode with no firmware underneath. Before the hypervisor can run, HS-mode needs permission to touch memory, the guest's traps must be sent to HS-mode instead of M-mode, and an `mret` must land in HS-mode. The start code does all three:

```asm id="boot"
        .equ DELEG, (1 << 2) | (1 << 8) | (1 << 10) | (1 << 12) | (1 << 13) | (1 << 15) | (0xf << 20)

        .section .text.init
        .globl _start
_start:                                  # M-mode, pc = 0x80000000
        la   sp, stack_top
        la   t0, m_trap
        csrw mtvec, t0                   # a trap nobody delegated: report it
        li   t0, -1
        csrw pmpaddr0, t0                # PMP entry 0 covers all of memory
        li   t0, 0x1f
        csrw pmpcfg0, t0                 # NAPOT, R W X: HS and VS may use it
        li   t0, DELEG
        csrw medeleg, t0                 # these exceptions go to HS-mode
        csrr a0, medeleg
        call m_report                    # print the bits that stuck
        li   t0, (3 << 11) | (1 << 39)
        csrc mstatus, t0                 # MPP = 0 and MPV = 0
        li   t0, 1 << 11
        csrs mstatus, t0                 # MPP = 1: supervisor
        la   t0, hs_main
        csrw mepc, t0
        mret                             # V = 0, privilege S: HS-mode
```

The PMP entry comes first. On a hart with PMP, an access from S-mode or U-mode that matches no entry fails, so without an entry nothing below M-mode could even fetch an instruction. Entry 0 here has `pmpaddr0` all ones and `pmpcfg0` equal to 0x1f, which means NAPOT matching with read, write and execute allowed, over the whole address space. [The PMP chapter](/riscv-pmp) explains the encoding.

The second job is delegation. Every trap goes to M-mode unless a bit in `medeleg` sends that exception to HS-mode, and only from there can `hedeleg` pass it on to the guest. The hypervisor must see every exception a guest can cause that it may have to handle or pass on:

| Cause | Exception | Why HS-mode needs it |
|---|---|---|
| 2 | illegal instruction | the hypervisor may emulate the instruction |
| 8 | `ecall` from U-mode or VU-mode | system calls of the guest's processes, handed on to the guest |
| 10 | `ecall` from VS-mode | the guest's SBI calls |
| 12, 13, 15 | instruction, load and store page faults | faults in the guest's own page tables, handed on to the guest |
| 20, 21, 23 | instruction, load and store guest-page faults | the G stage has no mapping for the access |
| 22 | virtual instruction | the guest used something the H extension keeps for HS-mode |

Bits 20 to 23 together make 0xf00000, and bits 2, 8, 10, 12, 13 and 15 make 0x4 + 0x100 + 0x400 + 0x1000 + 0x2000 + 0x8000 = 0xb504, so `medeleg` should read 0xf0b504 after the write. The code reads the register back and prints it, because `medeleg` is WARL: a bit that an implementation cannot delegate reads back as 0. This lab's guest has no processes and no page tables, so the hypervisor sets `hedeleg` to 0 and every trap the guest takes is an exit the hypervisor can count; a guest kernel would want bits 8, 12, 13 and 15 passed on to it.

The `m_trap` handler at `mtvec` is there for mistakes. A trap that was not delegated goes to M-mode, and without a handler the hart would jump to whatever `mtvec` held after reset and fail silently. This one prints `mcause` and `mepc` and powers the machine off with an error.

Last comes the drop to HS-mode. With the H extension, `mret` takes the privilege from `mstatus.MPP` and the virtualization mode from `mstatus.MPV`, bit 39. The code clears both fields and then sets MPP to 1, supervisor, so `mret` enters S-mode with V = 0, which is HS-mode. With MPV = 1 the same `mret` would enter VS-mode instead, and `hs_main` would run as if it were a guest: its first read of `hstatus` would raise a virtual-instruction exception (cause 22) into an HS-mode that has no trap handler yet.

**Check.** The run should now print the first two lines of the output. The second comes from `hs_main`, the C entry point of HS-mode, and reads `hstatus`, a CSR that exists only with the H extension. In its value 0x200000000 the only nonzero field is VSXL, bits 33:32, which holds 2: VS-mode runs with 64-bit registers.

> [!TIP]
> If QEMU prints nothing, check that `_start` comes first in the image (the link script puts `.text.init` first) and that `sp` is set before the first `call`. If the run stops with `M:  unexpected trap`, the cause it prints names the exception that was not delegated.

Try it: delete `(1 << 10) |` from the definition of DELEG and predict what the run prints.

> [!SOLUTION] Show solution
>
> 1. The first line now shows `medeleg` 0xf0b104, which is 0xf0b504 minus the 0x400 of bit 10.
> 2. The lines up to "entering the guest" are unchanged, because the G stage does not depend on delegation.
> 3. The guest's first instruction that traps is its `ecall`, an environment call from VS-mode, cause 10. Its `medeleg` bit is clear, so the trap goes to M-mode instead of HS-mode.
> 4. `m_trap` prints `M:  unexpected trap, mcause 10` with the guest's pc and powers off with an error, so QEMU exits with status 1. The greeting never appears, because the hypervisor never saw the SBI call.

<Quiz id="q1" />

## Step 2: a G stage for 2 MiB of guest RAM {#g-stage}

**Objective:** give the guest 2 MiB of RAM at GPA 0x80000000, backed by the host memory from 0x80200000 upwards.

With `hgatp.MODE` set to Sv39x4, every guest physical address goes through [a page-table walk like Sv39](/two-stage-translation), with the root table four times larger. A GPA has 41 bits: the page offset in bits 11:0, VPN[0] in bits 20:12, VPN[1] in bits 29:21 and VPN[2] in bits 40:30. VPN[2] has 11 bits, so the root table has $2^{11} = 2048$ entries of 8 bytes each, $2048 \times 8 = 16384$ bytes or 16 KiB, and it must be aligned to 16 KiB. The lower tables keep the usual 512 entries.

The guest's RAM starts at GPA 0x80000000, which is $2^{31}$. Its bits 40:30 hold $2^{31} / 2^{30} = 2$ and its bits 29:21 hold 0. A leaf PTE at level 1 maps a 2 MiB megapage, exactly the size of the guest's RAM, so two entries do the whole job: entry 2 of the root points to a level-1 table, and entry 0 of that table is a leaf whose page starts at HPA 0x80200000 and covers the whole 2 MiB.

```c id="gstage"
static void gstage_init(void)
{
    uint64_t hpa = (uint64_t)guest_image;       /* 0x80200000, 2 MiB aligned */
    /* root: GPA bits 40:30 pick one of 2048 entries; it points to gl1 */
    groot[(GUEST_GPA >> 30) & 2047] = ((uint64_t)gl1 >> 12) << 10 | PTE_V;
    /* level 1: GPA bits 29:21; a leaf here maps a 2 MiB megapage */
    gl1[(GUEST_GPA >> 21) & 511] = (hpa >> 12) << 10 | PTE_V | PTE_R | PTE_W | PTE_X
                                   | PTE_U | PTE_A | PTE_D;
    csr_write(hgatp, 8UL << 60 | 1UL << 44 | (uint64_t)groot >> 12);
    asm volatile("hfence.gvma zero, zero" ::: "memory");
    uint64_t h = csr_read(hgatp);
    print("HS: hgatp mode %d, VMID %d, root %x\n", h >> 60, (h >> 44) & 0x3fff,
          (h & ((1UL << 44) - 1)) << 12);
    print("HS: GPA %x -> HPA %x, %d MiB\n", GUEST_GPA, gstage_walk(GUEST_GPA), GUEST_SIZE >> 20);
}
```

`groot` and `gl1` are arrays of 2048 and 512 entries that the link script places in the section `.gstage`, which starts at 0x80100000 in host memory. `groot` is declared with 16 KiB alignment and `gl1` follows it 16 KiB higher. Both start as zeros, and a zero entry is invalid.

A PTE holds a physical page number in bits 53:10 and flags in bits 7:0, [as in Sv39](/riscv-sv39-page-tables). The pointer in the root has only V set, because a valid entry with R, W and X all 0 points to the next level. The leaf sets R, W and X so the guest may do anything with its RAM, and three more details matter:

- U must be 1. For the G stage every access counts as a U-mode access, the guest kernel's included, so a leaf with U = 0 would turn each guest access into a guest-page fault.
- A and D are set from the start. When they are clear, an implementation may either set them in hardware or raise a fault, and presetting them avoids the question.
- A megapage's physical address must be 2 MiB aligned. 0x80200000 is.

`hgatp` then gets MODE 8 (Sv39x4) in bits 63:60, VMID 1 in bits 57:44 and the root's page number in bits 43:0, here 0x80100000 shifted right by 12, which gives 0x80100 for the field. Writing `hgatp` does not by itself order the earlier page-table stores before later G-stage walks. The privileged specification asks for an HFENCE.GVMA when the tables have changed or a VMID is reused, and `hfence.gvma zero, zero` flushes G-stage translations for every address and every VMID.

Last, the hypervisor checks its own work. It reads `hgatp` back and decodes the fields, and it asks `gstage_walk` where GPA 0x80000000 leads. That function walks the tables in software with the same three-level algorithm the hardware uses; you will meet it again in Step 4.

**Check.** The run should now also print lines 3 and 4. Mode 8 means the hart accepted Sv39x4: the fields of `hgatp` are WARL, so an unsupported mode would read back as something else. The privileged specification allows VMIDLEN to be 0, in which case VMID reads back as 0; under QEMU it reads back as written. If the guest later stops at its first instruction with cause 20, an instruction guest-page fault, look at the leaf first, and at U in particular.

Try it: map the same 2 MiB with 4 KiB pages instead of one megapage. How many leaf entries does that take, and how much memory do the G-stage tables use?

> [!SOLUTION] Show solution
>
> 1. The guest's RAM holds $2\ \text{MiB} / 4\ \text{KiB} = 512$ pages, so 512 leaf entries, which fill one level-0 table exactly.
> 2. `gl1[0]` becomes a pointer (only V set) to that level-0 table, and entry $i$ of the level-0 table maps GPA $\text{0x80000000} + 4096 i$ to HPA $\text{0x80200000} + 4096 i$.
> 3. The tables then take $16 + 4 + 4 = 24$ KiB instead of $16 + 4 = 20$ KiB, and every TLB miss costs one more level of walk. A TLB can also cover the guest's RAM with one megapage entry, against 512 entries for 4 KiB pages, which is why hypervisors prefer large G-stage pages.

<Quiz id="q2" />

## Step 3: the vCPU and the world switch {#world-switch}

**Objective:** enter the guest with `sret` and come back to the C code at the guest's next trap, with nothing lost on either side.

### What a vCPU holds {#vcpu-state}

A virtual CPU is the state the hart must hold to run the guest, kept in memory while the guest is not running. In this lab it is `struct vcpu`, laid out in Figure 2:

- 32 slots for the guest's integer registers, with register $x_n$ at offset $8n$ (x0 is never used);
- 32 slots for the host's registers at offset $256 + 8n$, of which the world switch uses the callee-saved ones;
- `sepc`, the guest's pc, and `spp`, which records whether the guest was in VS-mode or VU-mode;
- `hstatus`, with SPV and the controls the hypervisor sets for this guest;
- eight of the VS CSRs: `vsstatus`, `vsie`, `vstvec`, `vsscratch`, `vsepc`, `vscause`, `vstval` and `vsatp`;
- 24 exit counters, one per exception cause.

![A column of 8-byte slots with byte offsets. Guest registers gpr[0] to gpr[31] at offsets 0 to 255: x0 at 0 (never used), ra at 8, a0 at 80, a7 at 136, t6 at 248. Host registers at 256 + 8n: ra at 264, sp at 272, s0 at 320, s11 at 472. Then sepc at 512, spp at 520, hstatus at 528, eight VS CSRs from 536 and 24 exit counters from 600 to 791.](figures/vcpu-layout.svg)

*Figure 2. The layout of struct vcpu. The assembly of the world switch knows only the offsets.*

While V = 1, the guest's accesses to `sstatus`, `stvec`, `sscratch` and the other supervisor CSRs [reach the VS copies](/h-extension-modes-and-csrs). The hypervisor writes those copies before each entry (`vcpu_load`) and reads them back after each exit (`vcpu_save`). With one vCPU on one hart nothing else touches them, so this lab would run without the copying, but a hypervisor that runs two vCPUs on one hart must swap them, and the structure is ready for that.

Some state is deliberately missing. `scause`, `stval`, `htval` and `htinst` describe one exit, and the handler reads them at once, so they are never saved. The floating-point and vector registers are absent because this guest does not use them. Virtual interrupts and timers (`hvip`, `htimedelta` and `vstimecmp`) arrive in the second part of the lab; `hvip` also holds the one writable bit of `vsip`. A complete vCPU would also swap `senvcfg` and `scounteren`, which have no VS copy and keep working while V = 1.

<Quiz id="q3" />

### The run loop {#run-loop}

HS-mode's main function first writes 0 to three CSRs whose reset values the privileged specification leaves open: `satp`, so that the hypervisor's own loads and stores are not translated, and `hedeleg` and `hideleg`, so that every guest trap is an exit. It then sets up the G stage and runs the guest in a loop: load its state, switch to it, save its state when it comes back, and let `handle_exit` decide whether to go round again.

```c id="run-loop"
void hs_main(void)
{
    struct vcpu *v = &vcpu0;
    print("HS: running, hstatus %x\n", v->hstatus = csr_read(hstatus));
    csr_write(satp, 0);                         /* HS-mode itself: no translation */
    csr_write(hedeleg, 0);                      /* every guest trap is an exit */
    csr_write(hideleg, 0);
    gstage_init();
    print("HS: entering the guest at GPA %x\n", v->sepc);
    do {
        vcpu_load(v);                           /* the guest's CSRs, SPV, SPP, sepc */
        vcpu_run(v);                            /* hyp1-entry.S: returns at the next exit */
        vcpu_save(v);                           /* the guest's CSRs back into *v */
    } while (handle_exit(v) == 0);
    report_exits(v);
    power_off(0);
}
```

`vcpu_load` writes the eight VS CSRs, then `hstatus` with SPV set, `sstatus.SPP` from `v->spp`, and `sepc` from `v->sepc`. Together, SPV = 1 and SPP = 1 make the next `sret` enter VS-mode. The loop must set SPV before every entry, because `sret` executed in HS-mode clears it after using it. The guest's `hstatus` starts as the value the hart had at boot, so fields the hypervisor does not mean to change, such as VSXL, keep their legal values.

### Switching worlds {#switch}

The world switch is the one piece that must be assembly, because it moves every general register. Figure 3 shows one round trip.

```asm id="switch"
# void vcpu_run(struct vcpu *v): run the guest until it traps
vcpu_run:
        .irp n, 1,2,3,4,8,9,18,19,20,21,22,23,24,25,26,27
        sd   x\n, 256+\n*8(a0)           # host ra, sp, gp, tp, s0-s11
        .endr
        csrw sscratch, a0                # the exit path finds the vCPU here
        la   t0, guest_exit
        csrw stvec, t0
        .irp n, 1,2,3,4,5,6,7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\n, \n*8(a0)               # the guest's registers, all but a0
        .endr
        ld   a0, 10*8(a0)                # the guest's a0 goes last
        sret                             # SPV = 1 and SPP = 1: VS-mode

        .balign 4
guest_exit:                              # HS-mode, V = 0, after a guest trap
        csrrw a0, sscratch, a0           # a0 = the vCPU, sscratch = guest a0
        .irp n, 1,2,3,4,5,6,7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\n, \n*8(a0)
        .endr
        csrr t0, sscratch
        sd   t0, 10*8(a0)                # the guest's a0
        .irp n, 1,2,3,4,8,9,18,19,20,21,22,23,24,25,26,27
        ld   x\n, 256+\n*8(a0)           # the host's registers come back
        .endr
        ret                              # as if vcpu_run returned
```

`vcpu_run` is called like an ordinary C function, so its caller already assumes that the `t` and `a` registers are lost, [as the calling convention says](/riscv-branches-jumps-and-calling-convention). Only `ra`, `sp` and `s0` to `s11` must survive, together with `gp` and `tp`, which the C code expects to find unchanged but the guest may change. That makes 16 registers, saved in `host[n]` at offset $256 + 8n$. Next, `sscratch` gets the vCPU's address for the way back and `stvec` gets `guest_exit`. The guest's registers are loaded through `a0`, and `a0` itself comes last because loading it destroys the base address. Then `sret` sets V to 1 because SPV is 1, the privilege to S because SPP is 1, and the pc to `sepc`. The hart is now in VS-mode, about to fetch from GPA 0x80000000 through the G stage.

The guest runs until it traps. Its `ecall` is delegated by `medeleg` bit 10, and `hedeleg` cannot pass cause 10 on to the guest, so HS-mode takes it: V becomes 0, SPV and SPP become 1, `sepc` holds the guest's pc and the hart jumps to `guest_exit`. At that moment every general register still holds a guest value, so the handler has no free register to work with. `csrrw a0, sscratch, a0` solves that in one instruction: it puts the vCPU's address in `a0` and parks the guest's `a0` in `sscratch`. This works because `sscratch` belongs to HS-mode: when the guest wrote `sscratch`, the write went to `vsscratch`. The handler then stores x1 to x31 except `a0`, fetches the guest's `a0` from `sscratch`, reloads the host's registers from `host[]` and executes `ret`. `ra` now holds the host's return address into `hs_main`, so to the C code `vcpu_run` has simply returned. [The trap-entry chapter](/riscv-trap-entry-and-return) uses the same swap for an ordinary kernel.

![Two lanes, HS-mode with V = 0 on the left and VS-mode with V = 1 on the right. In HS-mode: 1 vcpu_load writes the guest CSRs, SPV = 1, SPP = 1 and sepc; 2 vcpu_run saves host ra, sp, gp, tp and s0 to s11, sets sscratch and stvec, loads guest x1 to x31 with a0 last and executes sret. An arrow labelled sret leads to 3 in VS-mode, where the guest runs until a trap. An arrow labelled trap leads back to 4, guest_exit, which swaps a0 and sscratch, saves the guest registers, loads the host registers and returns; 5 vcpu_save and handle_exit resume at step 1 or stop.](figures/world-switch.svg)

*Figure 3. One round trip through the world switch, from the run loop into the guest and back.*

Count what one round trip costs in the switch alone. `vcpu_run` executes 52 instructions: 16 stores of host registers, 31 loads of guest registers, two CSR writes, the two instructions of `la` and the `sret`. `guest_exit` executes 50: the swap, 30 stores, a CSR read and a store for `a0`, 16 loads and the `ret`. Add the CSR copying in `vcpu_load` and `vcpu_save`, and every exit costs well over a hundred instructions and two changes of privilege before the handler even reads `scause`. That is why the second part of the lab counts exits, and why hypervisors prefer devices and timers that cause fewer of them.

Two more details matter once the hypervisor grows. First, `stvec` keeps pointing at `guest_exit` while the C code runs, so a trap in the hypervisor itself would be mistaken for a guest exit. Second, HS-mode runs with `sstatus.SIE` = 0, but an interrupt meant for HS-mode would still be taken while the guest runs, because interrupts for a more privileged mode are always enabled in a less privileged one. This lab enables no interrupts, and the second part uses that rule to keep a timer for the hypervisor.

**Check.** With `handle_exit` cut short as described before Step 1, the run prints line 5, then an `HS: exit cause 10 at pc ...` line and `HS: exit count 1 (cause 10: 1)`, which shows that the hart reached the guest and came back. If the run prints `HS: exit cause 20` right after line 5, `sepc` or the G-stage leaf is wrong (check U first). If it hangs, the trap did not reach `guest_exit`: check the `stvec` write and the `.balign 4` before the label. If registers come back wrong, compare the offsets in the assembly with Figure 2.

Try it: a kernel's trap handler often saves registers on its own stack through `sp`. Why must `guest_exit` not save the guest's registers through the guest's `sp`?

> [!SOLUTION] Show solution
>
> 1. The guest's `sp` holds a guest address: a guest virtual address, which for this guest without page tables equals a GPA.
> 2. HS-mode runs with `satp` = 0, which `hs_main` writes at the start, so a store through that number goes to the host physical address with the same value, which the G stage does not translate.
> 3. For this guest, GPA 0x80100000 is its message but HPA 0x80100000 is the hypervisor's G-stage root, so a guest that set `sp` there would make the hypervisor overwrite its own page table. A hostile guest could aim at any host memory this way.
> 4. The rule is that the hypervisor never uses a register the guest controls as a pointer. It finds the vCPU through `sscratch`, which the guest cannot reach.

<details><summary>Full program: hyp1-entry.S</summary>

```asm id="entry-full"
# hyp1-entry.S: the M-mode start and the world switch of the tiny hypervisor.
        .equ DELEG, (1 << 2) | (1 << 8) | (1 << 10) | (1 << 12) | (1 << 13) | (1 << 15) | (0xf << 20)

        .section .text.init
        .globl _start
_start:                                  # M-mode, pc = 0x80000000
        la   sp, stack_top
        la   t0, m_trap
        csrw mtvec, t0                   # a trap nobody delegated: report it
        li   t0, -1
        csrw pmpaddr0, t0                # PMP entry 0 covers all of memory
        li   t0, 0x1f
        csrw pmpcfg0, t0                 # NAPOT, R W X: HS and VS may use it
        li   t0, DELEG
        csrw medeleg, t0                 # these exceptions go to HS-mode
        csrr a0, medeleg
        call m_report                    # print the bits that stuck
        li   t0, (3 << 11) | (1 << 39)
        csrc mstatus, t0                 # MPP = 0 and MPV = 0
        li   t0, 1 << 11
        csrs mstatus, t0                 # MPP = 1: supervisor
        la   t0, hs_main
        csrw mepc, t0
        mret                             # V = 0, privilege S: HS-mode

        .balign 4
m_trap:                                  # M-mode: something was not delegated
        la   sp, stack_top
        call m_panic

        .text
        .globl vcpu_run
# void vcpu_run(struct vcpu *v): run the guest until it traps
vcpu_run:
        .irp n, 1,2,3,4,8,9,18,19,20,21,22,23,24,25,26,27
        sd   x\n, 256+\n*8(a0)           # host ra, sp, gp, tp, s0-s11
        .endr
        csrw sscratch, a0                # the exit path finds the vCPU here
        la   t0, guest_exit
        csrw stvec, t0
        .irp n, 1,2,3,4,5,6,7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        ld   x\n, \n*8(a0)               # the guest's registers, all but a0
        .endr
        ld   a0, 10*8(a0)                # the guest's a0 goes last
        sret                             # SPV = 1 and SPP = 1: VS-mode

        .balign 4
guest_exit:                              # HS-mode, V = 0, after a guest trap
        csrrw a0, sscratch, a0           # a0 = the vCPU, sscratch = guest a0
        .irp n, 1,2,3,4,5,6,7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
        sd   x\n, \n*8(a0)
        .endr
        csrr t0, sscratch
        sd   t0, 10*8(a0)                # the guest's a0
        .irp n, 1,2,3,4,8,9,18,19,20,21,22,23,24,25,26,27
        ld   x\n, 256+\n*8(a0)           # the host's registers come back
        .endr
        ret                              # as if vcpu_run returned
```

</details>

<Quiz id="q4" />

## Step 4: exit dispatch and an SBI console {#exit-dispatch}

**Objective:** answer the guest's SBI calls for console output and shutdown, count every exit, and stop the guest cleanly on anything else.

An exit is a trap from the guest into HS-mode, and `scause` says why it happened. Figure 4 shows what this hypervisor does with each cause.

![A table of exit causes. scause 10, ecall from VS-mode: an SBI call, sepc plus 4, resume. scause 20, 21 and 23, guest-page faults: report and stop. scause 22, virtual instruction: report and stop. Any other cause: report and stop. Below, the SBI call by a7 and a6: DBCN with function 0 prints the bytes and returns a0 = 0 and the count in a1; SRST with function 0 stops the guest; anything else returns a0 = -2, the error code for an unsupported call.](figures/exit-dispatch.svg)

*Figure 4. The exit dispatch of the tiny hypervisor, and the SBI calls it answers.*

```c id="exits"
static int sbi_call(struct vcpu *v)             /* 0: resume the guest, 1: stop it */
{
    uint64_t eid = v->gpr[17], fid = v->gpr[16], *a = &v->gpr[10];   /* a7, a6, a0 */
    if (eid == SBI_EXT_SRST && fid == 0) {      /* system reset: any type stops it */
        print("HS: SRST type %d, reason %d: guest stopped\n", a[0], a[1]);
        return 1;
    }
    if (eid == SBI_EXT_DBCN && fid == 0)        /* console write; a1 = bytes written */
        a[0] = dbcn_write(a[0], a[1], a[2], &a[1]);
    else
        a[0] = SBI_ERR_NOT_SUPPORTED;           /* a0: the error code */
    v->sepc += 4;                               /* resume after the ecall */
    return 0;
}

static int handle_exit(struct vcpu *v)          /* 0: resume the guest, 1: stop it */
{
    uint64_t cause = csr_read(scause);
    if (cause < 24)
        v->exits[cause]++;
    if (cause == 10)                            /* ecall from VS-mode: SBI */
        return sbi_call(v);
    print("HS: exit cause %d at pc %x, stval %x, htval %x: guest stopped\n",
          cause, v->sepc, csr_read(stval), csr_read(htval));
    return 1;                                   /* nothing else is emulated yet */
}
```

An SBI call uses [the SBI calling convention](/riscv-boot-sbi-and-device-trees): the extension ID in `a7`, the function ID in `a6`, arguments in `a0` to `a5`, an error code back in `a0` and a value in `a1`, with every other register preserved. The world switch saves and restores all of them, so the guest sees only `a0` and `a1` change. Most extension IDs are ASCII letters read as one number; DBCN and SRST each use four letters, so DBCN is the bytes 0x44, 0x42, 0x43 and 0x4e, and the code builds the IDs from the letters. Here the hypervisor [plays the SBI implementation for its guest](/hypervisor-sbi-and-virtual-instructions).

`sepc` needs care. The trap left it pointing at the `ecall` itself, so the handler adds 4 before resuming; `ecall` has no compressed form, so the instruction is always 4 bytes long. Without the addition the guest would execute the same `ecall` again and print its message forever. A system reset never resumes, so that branch returns before the addition. An extension or function the hypervisor does not implement gets SBI_ERR_NOT_SUPPORTED (-2), as the SBI specification requires. A guest kernel finds out what is available through the Base extension (EID 0x10), whose `sbi_probe_extension` call every SBI implementation must answer; this tiny hypervisor omits the Base extension, which is enough for this guest but not for a real kernel.

The console write is where the G stage pays off a second time. The guest passes its buffer as a physical address, and in the guest's world that is a GPA: here GPA 0x80100000 and 22 bytes. `dbcn_write` translates every byte with `gstage_walk` and checks the whole buffer before it prints any of it, returning SBI_ERR_INVALID_PARAM (-3) if any byte is outside the guest's RAM. GPA 0x80100000 is the same number as the HPA of the G-stage root, so a hypervisor that used the guest's number directly would print bytes of its own page table, and a guest could read any host memory that way. On success `a1` returns the number of bytes written.

The system reset call has a type in `a0` (0 for shutdown, 1 for a cold reboot, 2 for a warm reboot) and a reason in `a1`. This hypervisor stops the guest for every type. The loop in `hs_main` then ends, the exit counts are printed, and `power_off` writes 0x5555 to [the virt machine's test device](/riscv-assembly-to-executable) at 0x100000, which stops QEMU. A hypervisor running several guests would stop only this one.

Every other exit is reported and stops the guest, because nothing is emulated yet. A guest-page fault (cause 20, 21 or 23) means the guest touched memory outside its 2 MiB, and a virtual-instruction exception (cause 22) means it tried something only HS-mode may do, such as reading `hgatp`. The second part of the lab turns several of these exits into emulation.

The whole guest fits in one short file:

```asm id="guest"
# guest1.S: a tiny guest for VS-mode. It uses only pc-relative addresses
# (lla), so it runs at GPA 0x80000000 although it is linked at 0x80200000.
        .equ DBCN, ('D' << 24) | ('B' << 16) | ('C' << 8) | 'N'
        .equ SRST, ('S' << 24) | ('R' << 16) | ('S' << 8) | 'T'
        .section .guest, "awx"
        .globl guest_image
guest_image:                     # the guest's first instruction
        li   a7, DBCN            # SBI extension: debug console
        li   a6, 0               # function 0: write
        lla  a1, msg             # a1: the message's guest physical address
        lla  a0, msg_end
        sub  a0, a0, a1          # a0: its length in bytes
        li   a2, 0               # a2: high half of the address
        ecall                    # exit to HS-mode, cause 10
        li   a7, SRST            # SBI extension: system reset
        li   a6, 0               # function 0: system_reset
        li   a0, 0               # reset_type 0: shutdown
        li   a1, 0               # reset_reason 0: none
        ecall                    # does not return
1:      j    1b

        .section .guest.data, "aw"
msg:    .ascii "Hello from the guest!\n"
msg_end:
```

It loads `a7` and `a6` for a console write, computes the message's GPA and length with two `lla` instructions, and calls the hypervisor. When the call returns, it loads the arguments for a shutdown and calls again.

**Check.** The run now prints the whole output shown at the start of the chapter. Line 6 shows the buffer at GPA 0x80100000 translated to HPA 0x80300000, the greeting follows, and the last line counts 2 exits, both with cause 10, one for each `ecall`.

> [!REALRUN] On a real machine
>
> Under QEMU, with a guest whose first instructions are `li t0, 0x80200000` and `sb zero, 0(t0)`, a store to the first byte past its RAM, the same hypervisor prints:
>
> ```text id="bad-out" output-of="hyp1-bad"
> M:  medeleg 0xf0b504, mret to HS-mode
> HS: running, hstatus 0x200000000
> HS: hgatp mode 8, VMID 1, root 0x80100000
> HS: GPA 0x80000000 -> HPA 0x80200000, 2 MiB
> HS: entering the guest at GPA 0x80000000
> HS: exit cause 23 at pc 0x80000006, stval 0x80200000, htval 0x20080000: guest stopped
> HS: exit count 1 (cause 23: 1)
> ```
>
> The store is cause 23, a store/AMO guest-page fault, taken by HS-mode because `hedeleg` can never hand guest-page faults to the guest. `stval` holds the guest virtual address, which equals the GPA because this guest has no page tables, and `htval` holds the GPA shifted right by 2: 0x20080000 shifted left by 2 gives back 0x80200000, the GPA. The pc is the GPA of the store itself, which follows the instructions the assembler generated for `li`.

Try it: make a cold reboot (type 1) restart the guest instead of stopping it.

> [!SOLUTION] Show solution
>
> 1. In `sbi_call`, test `a[0] == 1` before the code that stops the guest.
> 2. Reset the vCPU to its state at power-on: zero `gpr[]` and the eight VS CSRs, set `sepc` to GUEST_GPA and `spp` to 1. Leave `hstatus` as it is, since it holds the hypervisor's settings.
> 3. Return 0 without adding 4 to `sepc`, so the loop enters the guest at its first instruction again.
> 4. A true cold reboot would also restore the guest's RAM to the loaded image. This guest never writes its memory, so the reset registers are enough; a real hypervisor keeps a copy of the image or reloads it.

<details><summary>Full program: hyp1.c</summary>

```c id="hyp1-full"
/* hyp1.c: a tiny hypervisor for one guest on QEMU's virt machine (HS-mode) */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#define csr_read(c) ({ uint64_t v_; asm volatile("csrr %0, " #c : "=r"(v_)); v_; })
#define csr_write(c, x) asm volatile("csrw " #c ", %0" : : "r"((uint64_t)(x)))

#define UART ((volatile uint8_t *)0x10000000)   /* 16550: THR at 0, LSR at 5 */
#define POWER ((volatile uint32_t *)0x100000)   /* sifive_test device */
#define GUEST_GPA 0x80000000UL                  /* guest RAM, as the guest sees it */
#define GUEST_SIZE 0x200000UL                   /* 2 MiB */
#define PTE_V 1
#define PTE_R 2
#define PTE_W 4
#define PTE_X 8
#define PTE_U 16
#define PTE_A 64
#define PTE_D 128
#define HSTATUS_SPV (1UL << 7)
#define SSTATUS_SPP (1UL << 8)
#define SBI_EXT_DBCN ('D' << 24 | 'B' << 16 | 'C' << 8 | 'N')
#define SBI_EXT_SRST ('S' << 24 | 'R' << 16 | 'S' << 8 | 'T')
#define SBI_SUCCESS 0
#define SBI_ERR_NOT_SUPPORTED (-2)
#define SBI_ERR_INVALID_PARAM (-3)

extern char guest_image[];                      /* guest1.S, linked at 0x80200000 */

/* ---------------------------------------------------------------- printing */
static void uart_putc(char c)
{
    while (!(UART[5] & 0x20))                   /* LSR.THRE: room for a byte */
        ;
    UART[0] = c;
}

static void print(const char *fmt, ...)         /* %d decimal, %x hex, %s string */
{
    va_list ap;
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            uart_putc(*fmt);
            continue;
        }
        char f = *++fmt, buf[24];
        if (f == 's') {
            for (const char *s = va_arg(ap, const char *); *s; s++)
                uart_putc(*s);
            continue;
        }
        uint64_t x = va_arg(ap, uint64_t), base = f == 'x' ? 16 : 10;
        int n = 0;
        do {
            buf[n++] = "0123456789abcdef"[x % base];
            x /= base;
        } while (x);
        if (base == 16) {
            uart_putc('0');
            uart_putc('x');
        }
        while (n)
            uart_putc(buf[--n]);
    }
    va_end(ap);
}

static void power_off(uint32_t code)            /* 0: pass, else QEMU exits with code */
{
    *POWER = code ? (code << 16) | 0x3333 : 0x5555;
    for (;;)
        ;
}

/* ---------------------------------------------------------------- M-mode helpers */
void m_report(uint64_t medeleg)
{
    print("M:  medeleg %x, mret to HS-mode\n", medeleg);
}

void m_panic(void)
{
    print("M:  unexpected trap, mcause %d, mepc %x\n", csr_read(mcause), csr_read(mepc));
    power_off(1);
}

/* ---------------------------------------------------------------- the G stage */
static uint64_t groot[2048] __attribute__((section(".gstage"), aligned(16384)));
static uint64_t gl1[512] __attribute__((section(".gstage"), aligned(4096)));

static uint64_t gstage_walk(uint64_t gpa)       /* GPA -> HPA in software; 0: not mapped */
{
    uint64_t *table = groot;
    if (gpa >> 41)
        return 0;                               /* Sv39x4: a GPA has 41 bits */
    for (int level = 2; level >= 0; level--) {
        uint64_t shift = 12 + 9 * level;
        uint64_t pte = table[(gpa >> shift) & (level == 2 ? 2047 : 511)];
        if (!(pte & PTE_V))
            return 0;
        uint64_t pa = (pte >> 10) << 12;
        if (pte & (PTE_R | PTE_X))              /* a leaf */
            return pa | (gpa & ((1UL << shift) - 1));
        table = (uint64_t *)pa;
    }
    return 0;
}

static void gstage_init(void)
{
    uint64_t hpa = (uint64_t)guest_image;       /* 0x80200000, 2 MiB aligned */
    /* root: GPA bits 40:30 pick one of 2048 entries; it points to gl1 */
    groot[(GUEST_GPA >> 30) & 2047] = ((uint64_t)gl1 >> 12) << 10 | PTE_V;
    /* level 1: GPA bits 29:21; a leaf here maps a 2 MiB megapage */
    gl1[(GUEST_GPA >> 21) & 511] = (hpa >> 12) << 10 | PTE_V | PTE_R | PTE_W | PTE_X
                                   | PTE_U | PTE_A | PTE_D;
    csr_write(hgatp, 8UL << 60 | 1UL << 44 | (uint64_t)groot >> 12);
    asm volatile("hfence.gvma zero, zero" ::: "memory");
    uint64_t h = csr_read(hgatp);
    print("HS: hgatp mode %d, VMID %d, root %x\n", h >> 60, (h >> 44) & 0x3fff,
          (h & ((1UL << 44) - 1)) << 12);
    print("HS: GPA %x -> HPA %x, %d MiB\n", GUEST_GPA, gstage_walk(GUEST_GPA), GUEST_SIZE >> 20);
}

/* ---------------------------------------------------------------- the vCPU */
struct vcpu {
    uint64_t gpr[32];       /* offset 0: guest x0..x31, xn at 8n */
    uint64_t host[32];      /* offset 256: host xn at 256 + 8n */
    uint64_t sepc;          /* the guest's pc while it is not running */
    uint64_t spp;           /* 1: the guest was in VS-mode, 0: in VU-mode */
    uint64_t hstatus;       /* SPV and the hypervisor's controls for it */
    uint64_t vsstatus, vsie, vstvec, vsscratch, vsepc, vscause, vstval, vsatp;
    uint64_t exits[24];     /* exits counted by scause */
};
_Static_assert(offsetof(struct vcpu, host) == 256, "hyp1-entry.S expects host[] at 256");

void vcpu_run(struct vcpu *v);                  /* hyp1-entry.S */

static struct vcpu vcpu0 = { .sepc = GUEST_GPA, .spp = 1 };

static void vcpu_load(struct vcpu *v)           /* before entry: the guest's CSRs */
{
    csr_write(vsstatus, v->vsstatus);
    csr_write(vsie, v->vsie);
    csr_write(vstvec, v->vstvec);
    csr_write(vsscratch, v->vsscratch);
    csr_write(vsepc, v->vsepc);
    csr_write(vscause, v->vscause);
    csr_write(vstval, v->vstval);
    csr_write(vsatp, v->vsatp);
    csr_write(hstatus, v->hstatus | HSTATUS_SPV);
    uint64_t s = csr_read(sstatus) & ~SSTATUS_SPP;
    csr_write(sstatus, s | (v->spp ? SSTATUS_SPP : 0));
    csr_write(sepc, v->sepc);
}

static void vcpu_save(struct vcpu *v)           /* after an exit: read them back */
{
    v->sepc = csr_read(sepc);
    v->spp = (csr_read(sstatus) & SSTATUS_SPP) != 0;
    v->hstatus = csr_read(hstatus);
    v->vsstatus = csr_read(vsstatus);
    v->vsie = csr_read(vsie);
    v->vstvec = csr_read(vstvec);
    v->vsscratch = csr_read(vsscratch);
    v->vsepc = csr_read(vsepc);
    v->vscause = csr_read(vscause);
    v->vstval = csr_read(vstval);
    v->vsatp = csr_read(vsatp);
}

/* ---------------------------------------------------------------- exits */
static int64_t dbcn_write(uint64_t n, uint64_t gpa, uint64_t hi, uint64_t *written)
{
    for (uint64_t i = 0; i < n; i++)            /* check the whole buffer first */
        if (hi != 0 || gpa + i < gpa || gstage_walk(gpa + i) == 0)
            return SBI_ERR_INVALID_PARAM;
    print("HS: DBCN write, %d bytes at GPA %x (HPA %x)\n", n, gpa, gstage_walk(gpa));
    for (uint64_t i = 0; i < n; i++)
        uart_putc(*(volatile char *)gstage_walk(gpa + i));
    *written = n;
    return SBI_SUCCESS;
}

static void report_exits(struct vcpu *v)
{
    uint64_t total = 0;
    for (int c = 0; c < 24; c++)
        total += v->exits[c];
    print("HS: exit count %d (", total);
    for (int c = 0, first = 1; c < 24; c++)
        if (v->exits[c]) {
            print(first ? "cause %d: %d" : ", cause %d: %d", (uint64_t)c, v->exits[c]);
            first = 0;
        }
    print(")\n");
}

static int sbi_call(struct vcpu *v)             /* 0: resume the guest, 1: stop it */
{
    uint64_t eid = v->gpr[17], fid = v->gpr[16], *a = &v->gpr[10];   /* a7, a6, a0 */
    if (eid == SBI_EXT_SRST && fid == 0) {      /* system reset: any type stops it */
        print("HS: SRST type %d, reason %d: guest stopped\n", a[0], a[1]);
        return 1;
    }
    if (eid == SBI_EXT_DBCN && fid == 0)        /* console write; a1 = bytes written */
        a[0] = dbcn_write(a[0], a[1], a[2], &a[1]);
    else
        a[0] = SBI_ERR_NOT_SUPPORTED;           /* a0: the error code */
    v->sepc += 4;                               /* resume after the ecall */
    return 0;
}

static int handle_exit(struct vcpu *v)          /* 0: resume the guest, 1: stop it */
{
    uint64_t cause = csr_read(scause);
    if (cause < 24)
        v->exits[cause]++;
    if (cause == 10)                            /* ecall from VS-mode: SBI */
        return sbi_call(v);
    print("HS: exit cause %d at pc %x, stval %x, htval %x: guest stopped\n",
          cause, v->sepc, csr_read(stval), csr_read(htval));
    return 1;                                   /* nothing else is emulated yet */
}

/* ---------------------------------------------------------------- HS-mode main */
void hs_main(void)
{
    struct vcpu *v = &vcpu0;
    print("HS: running, hstatus %x\n", v->hstatus = csr_read(hstatus));
    csr_write(satp, 0);                         /* HS-mode itself: no translation */
    csr_write(hedeleg, 0);                      /* every guest trap is an exit */
    csr_write(hideleg, 0);
    gstage_init();
    print("HS: entering the guest at GPA %x\n", v->sepc);
    do {
        vcpu_load(v);                           /* the guest's CSRs, SPV, SPP, sepc */
        vcpu_run(v);                            /* hyp1-entry.S: returns at the next exit */
        vcpu_save(v);                           /* the guest's CSRs back into *v */
    } while (handle_exit(v) == 0);
    report_exits(v);
    power_off(0);
}
```

</details>

<Quiz id="q5" />

<Quiz id="q6" />

<Quiz id="q7" />

<Quiz id="q8" />

## Where this hypervisor stops {#limits}

The program already has the structure of every hardware-assisted hypervisor: the guest's instructions run directly on the hart in VS-mode, and every event the guest cannot handle alone reaches HS-mode as an exit. In every other way it is small. It runs one vCPU on one hart. The guest gets no devices, so any access outside its RAM stops it. It answers two SBI calls, and it does not implement the SBI Base extension that a real guest kernel calls first. Its RAM is mapped in full before the guest starts. It reports guest-page faults and virtual instructions instead of emulating them, and it never injects an exception or an interrupt into the guest.

> [!DEEPER] Going deeper
>
> Production hypervisors make the world switch save more. They swap `stvec` and `sscratch` so that the host's own traps keep their handler, they save and restore `hstatus`, `scounteren` and `senvcfg` around each entry, and they switch the floating-point and vector registers lazily, only when the guest's `vsstatus.FS` or `vsstatus.VS` shows it used them. They also avoid walking the G stage in software to read guest memory. The instructions `hlv.bu` and its relatives [load through both stages with the guest's permissions](/guest-page-faults-and-hlv), and a fault during such a load becomes an ordinary trap into HS-mode with `hstatus.GVA` set, which the hypervisor must then be ready to take. That is one more reason to restore the host's `stvec` after every exit.

[The second part of the lab](/build-a-tiny-hypervisor-2) adds four steps to the same program: a UART at GPA 0x10000000 that the G stage leaves unmapped and the hypervisor emulates, a guest timer injected through `hvip`, guest RAM backed on first touch, and a guest that turns on its own Sv39 so that both stages are active.
