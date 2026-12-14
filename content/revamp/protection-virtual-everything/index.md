---
title: "Virtual Machines: Why, How, and Their Role in Protection"
slug: "protection-virtual-everything"
date: "2024-11-01T03:46:15.169Z"
updated: "2026-12-13"
description: "How a hypervisor runs complete operating systems as guests on shared hardware, from the Popek and Goldberg conditions through trap-and-emulate, binary translation, VT-x with KVM and nested paging, to the kinds of virtual machine, what happens to CPU, memory, I/O and storage underneath, live migration, and what a VM isolates that a container does not."
tags: [operating-systems, virtualization, virtual-machines, hypervisor, kvm, vt-x, nested-paging, containers, live-migration, protection]
series: "Operating Systems"
series_order: 57
teaches: [vmm-hypervisor, type1-type2, trap-and-emulate, binary-translation, hardware-assisted-virtualization, paravirtualization, nested-paging, vm-isolation, live-migration]
mentions: [popek-goldberg, sensitive-instructions, privileged-instructions, vmcs, vm-exit, kvm-api, shadow-page-tables, two-dimensional-page-walk, vpid, type0-partitions, emulation, jvm, containers, namespaces, cgroups, user-namespaces, steal-time, ballooning, double-paging, ksm-page-sharing, virtio, iommu, sr-iov, thin-provisioning, dirty-logging, pre-copy-migration, post-copy-migration, umip]
prerequisites: [why-os, a-brief-on-kinds-of-os-kernels, paging-and-the-tlb, page-table-structures-and-sharing, protection-and-the-access-matrix]
merged_from: [protection-virtual-everything]
---

A virtual machine (VM) runs a complete operating system, kernel included, as a guest on hardware shared with other guests. The guest kernel believes it controls the machine, yet a layer below it keeps the real control and can pause, move or destroy the guest at any time. This chapter shows how that works at nearly full speed, what it costs, and how much protection it buys.

**Prerequisites:** [dual mode and privileged instructions](/why-os#dual-mode), [kernel structures](/a-brief-on-kinds-of-os-kernels), [paging and the TLB](/paging-and-the-tlb), [multi-level page tables](/page-table-structures-and-sharing) and [protection rings](/protection-and-the-access-matrix#rings).

## Host, hypervisor and guests {#host-vmm-guest}

The physical machine is the **host**. On it runs the **virtual machine manager (VMM)**, also called the **hypervisor**, and on the VMM run the **guests**, each a complete OS with its own applications and its own **virtual CPUs (vCPUs)**, memory and devices (Figure 1). The VMM maps these onto real resources by time-sharing, partitioning or emulating them.

![Three guests, Linux, Windows and FreeBSD, stand side by side. Each holds applications, a guest kernel and its own virtual CPUs, memory and devices. Below them a bar labelled VMM (hypervisor) maps virtual resources onto real ones, and below that the host hardware: real CPUs, RAM, disks and network cards.](figures/vmm-layers.svg)

*Figure 1. One host, one hypervisor and three guests, each with its own kernel.*

VMs became universal for four reasons. **Isolation**: a crash, a faulty driver or malware stays inside its guest. **Consolidation**: lightly loaded servers become guests on a few hosts, each keeping its own OS version. **Testing**: several OS versions share one machine, snapshots roll a broken guest back. **Migration**: a running guest moves to another host to balance load or leave failing hardware. A rented [cloud](/an-introduction-to-cloud-computing) server is a guest on someone else's host.

## What a machine must offer: Popek and Goldberg {#popek-goldberg}

IBM's VM/370 (1972) gave every user a virtual mainframe running a small single-user OS, CMS, on a slice of the disks called a minidisk. In 1974 Gerald Popek and Robert Goldberg asked what an instruction set must offer for an efficient VMM to exist. The x86 failed their test, so VMware (1999) used binary translation; hardware help came with Intel VT-x (2005) and AMD-V (2006), KVM joined Linux in 2007, and nested paging arrived in 2007 and 2008.

Popek and Goldberg ask three things of a VMM:

- **Fidelity.** A program in a guest behaves as on the real machine, apart from timing and the amount of resources.
- **Performance.** Most guest instructions run directly on the real CPU, and the VMM steps in only for a few.
- **Safety.** The VMM keeps complete control of the real resources, and a guest reaches nothing it was not given.

The performance rule excludes an interpreter: correct, but far too slow.

A **privileged** instruction traps in user mode and works in kernel mode, like loading the page-table base register. A **sensitive** instruction changes the machine's real configuration (control-sensitive) or behaves differently depending on it, for example on the current mode (behaviour-sensitive).

> [!THEOREM] Popek and Goldberg (1974)
>
> If every sensitive instruction of a machine is also privileged, a VMM with all three properties can be built by trap-and-emulate.

With the guest kernel in user mode, every sensitive instruction then traps and the VMM performs it for the guest. A sensitive but unprivileged instruction runs without a trap, unseen by the VMM, and gives the guest a wrong result.

So a VMM needs, one level further down, the protection hardware an OS needs: two modes, state that user code can read but not write, controlled mode transitions, and memory protection.

**Some x86 state.** Bit 9 of FLAGS is IF, the interrupt flag; the CPU takes interrupts only while IF is 1. `cli` clears IF, `pushf` pushes FLAGS and `popf` loads FLAGS from the stack. The low 2 bits of the CS register hold the current privilege level (CPL), 0 in the kernel and 3 in user code, and any program can read CS. GDTR holds the base and size of the segment table, and `lgdt` loads it.

**Problem.** On x86 without VT-x, a VMM runs the guest kernel in ring 3. For `hlt`, `lgdt`, `popf`, `mov ax, cs` and `add`, decide whether each is sensitive, whether it is privileged, and whether trap-and-emulate handles it.

> [!SOLUTION] Show solution
>
> | Instruction | Sensitive | Privileged | Trap-and-emulate |
> |:--|:--|:--|:--|
> | `hlt`, wait for an interrupt | yes | yes | works |
> | `lgdt`, load GDTR | yes | yes | works |
> | `popf`, load FLAGS with IF | yes | no | broken: in ring 3 it leaves IF unchanged without a trap |
> | `mov ax, cs` | yes, it reveals the CPL | no | broken: the guest kernel reads ring 3 where it expects ring 0 |
> | `add` | no | no | runs directly |
>
> Two of the five are sensitive but unprivileged, so classic x86 fails the condition; Robin and Irvine (2000) counted 17 such instructions. The danger lies in sensitive instructions that do not trap, so checking only the privileged ones misses it.

<Quiz id="q1" />

## Trap-and-emulate {#trap-and-emulate}

Under trap-and-emulate, the guest's processes and its kernel both run in real user mode. The VMM's record for each vCPU includes a **virtual mode**: virtual user mode while a guest process runs, virtual kernel mode while the guest kernel runs. Only the VMM runs in real kernel mode.

When the guest kernel executes `lgdt`, the instruction traps to the VMM (Figure 2). The vCPU record says virtual kernel mode, so the guest was entitled to it, and the VMM applies the effect to the vCPU's copy of GDTR and resumes the guest at the next instruction. A trap from virtual user mode would be passed to the guest kernel as a fault, as on real hardware. Every other instruction runs at full speed.

![Two dashed regions. The upper one, real user mode (ring 3), holds the guest process in virtual user mode and the guest kernel in virtual kernel mode; ordinary instructions such as add and mov run directly on the CPU. The lower one, real kernel mode (ring 0), holds the VMM with the vCPU record. Arrow 1 from the guest kernel down to the VMM: lgdt traps. Step 2 inside the VMM: the virtual mode is kernel, so lgdt is applied to the vCPU's GDTR. Arrow 3 back up: resume at the next instruction.](figures/trap-and-emulate.svg)

*Figure 2. Trap-and-emulate. The guest kernel runs deprivileged, and the VMM applies each trapped instruction to the virtual CPU.*

**Problem.** A guest kernel executes 1,000,000 instructions, 1 in 500 of them privileged. An ordinary instruction takes 1 cycle and one trap-and-emulate takes 2000 cycles; both numbers are assumed. How much slower does the guest kernel run?

> [!SOLUTION] Show solution
>
> 1. Traps: $1{,}000{,}000 / 500 = 2000$.
> 2. Ordinary instructions: $1{,}000{,}000 - 2000 = 998{,}000$ cycles.
> 3. Trap cost: $2000 \times 2000 = 4{,}000{,}000$ cycles.
> 4. In total
>
>    $$998{,}000 + 4{,}000{,}000 = 4{,}998{,}000$$
>
>    cycles against 1,000,000 natively, about 5 times slower. Only 0.2% of the instructions trap, yet they take 80% of the time: an event that is rare but 2000 times as expensive does not stay small.

**What `popf` breaks.** A guest kernel about to modify a queue runs `popf` with IF = 0 to disable interrupts. In ring 3, `popf` leaves IF unchanged without a trap, so the VMM never learns that the guest wanted interrupts off. A timer interrupt arrives, the VMM delivers it into the guest's critical section, and the half-modified queue can be corrupted.

## Binary translation {#binary-translation}

VMware's answer in 1999 was to rewrite guest kernel code just before it runs. Code in virtual user mode runs directly. Code in virtual kernel mode passes through a translator one **basic block** at a time, up to the next jump: ordinary instructions are copied, and each sensitive instruction is replaced by code that performs its effect on the vCPU record. Translated blocks stay in a **translation cache**, so a loop is translated once. This guest kernel block is about to run for the first time:

| Guest kernel code | After translation |
|:--|:--|
| `mov eax, [ebx]` | unchanged |
| `add eax, 4` | unchanged |
| `cli` | a store of 0 into the vCPU's IF; no trap at all |
| `mov [ebx], eax` | unchanged |
| `popf` | a call into the VMM, which updates the vCPU's flags |
| `jmp next` | a jump to the translated copy of `next` in the cache |

Three of the six lines change. Forgetting the jump is the classic mistake: the CPU would then run the guest's original code, where its sensitive instructions break again. Because the translator finds every sensitive instruction before it runs, binary translation works where trap-and-emulate cannot. Proses lacks a jump, so the replay runs the other five lines and shows `popf` failing under trap-and-emulate, while translation rewrites 2 instructions and stays correct.

<ProsesReplay input="verify/proses/bt-block.json" label="Replay this block under three techniques in Proses" />

## Hardware support: VT-x, AMD-V and KVM {#hardware-assist}

Intel VT-x adds two operating modes. **VMX root mode** is for the host, where Linux and KVM run in ring 0. **VMX non-root mode** is for guests and has its own rings 0 to 3, so a guest kernel really runs in ring 0 and `popf` and `mov ax, cs` behave as on bare hardware. Each vCPU has a **VMCS** (virtual machine control structure), a record in memory with the guest's state, the host's state and the events that must cause a **VM exit**. On an exit the CPU saves the guest state, loads the host state and records the reason; `VMRESUME` reloads the guest and continues it. AMD-V's VMCB does the same.

On Linux, KVM offers this through the device file `/dev/kvm`. A user-space VMM such as QEMU creates a VM and its vCPUs with `ioctl` calls ([I/O hardware](/io-hardware-interrupts-and-dma#block-char)), then calls `KVM_RUN` in a loop. Each call runs the guest until it needs the host. KVM handles many exits in the kernel, such as `cpuid` or a first touch of a guest page, and re-enters the guest at once; others, such as I/O to a device KVM does not emulate, return from `KVM_RUN` to the user-space VMM.

The machine used below has 32 logical CPUs with VT-x and its `ept`, `vpid` and `unrestricted_guest` features, and `/dev/kvm` belongs to the group kvm, so any member of that group can create VMs without root.

### A complete VMM in one page of C {#tinyvm}

The smallest useful VMM opens `/dev/kvm`, creates a VM (`KVM_CREATE_VM`), gives it 4 pages as guest physical 0 to 0x3fff (`KVM_SET_USER_MEMORY_REGION`), creates one vCPU (`KVM_CREATE_VCPU`) and maps its `kvm_run` area, where KVM reports each exit. The vCPU starts in real mode, the 16-bit mode of an x86 CPU after reset, with no paging; the program sets the code segment base to 0 and the instruction pointer to 0x1000. The guest has no firmware, disk or OS, only 9 bytes:

| Address | Bytes | Instruction |
|:--|:--|:--|
| 0x1000 | B0 03 | `mov al, 3` |
| 0x1002 | E6 10 | `out 0x10, al` |
| 0x1004 | FE C8 | `dec al` |
| 0x1006 | 75 FA | `jnz 0x1002` |
| 0x1008 | F4 | `hlt` |

AL is the low byte of RAX. `out` sends a byte to an I/O port; no device sits at port 0x10, so each `out` exits. The jump offset FA is $250 - 256 = -6$, counted from the next instruction: $\text{1008}_{16} - 6 = \text{1002}_{16}$.

**Problem.** KVM returns every `out` and the `hlt` to the program. How many instructions run, and how many exits reach the program?

> [!SOLUTION] Show solution
>
> 1. `mov` sets AL to 3, with no exit.
> 2. Round 1: `out` exits with value 3, `dec` makes AL 2, `jnz` jumps back. Round 2 exits with 2 and AL becomes 1. Round 3 exits with 1, AL becomes 0 and `jnz` falls through.
> 3. `hlt` exits and the program stops.
>
> $$1 + 3 \times 3 + 1 = 11 \text{ instructions},$$
>
> with 4 exits, 3 for I/O and 1 for HLT. The other 7 instructions never leave the guest.

The heart of the program is its loop:

```c id="tinyvm-loop"
    for (int n = 1;; n++) {
        if (ioctl(vcpu, KVM_RUN, 0) < 0)       /* guest runs until a VM exit */
            die("KVM_RUN");
        int why = run->exit_reason;
        char *data = (char *)run + run->io.data_offset;
        if (why == KVM_EXIT_IO)
            printf("exit %d: reason %d KVM_EXIT_IO port 0x%x value %d\n",
                   n, why, run->io.port, *data);
        else if (why == KVM_EXIT_DEBUG)
            printf("exit %d: reason %d KVM_EXIT_DEBUG next rip 0x%llx\n",
                   n, why, run->debug.arch.pc);
        else {
            printf("exit %d: reason %d %s\n", n, why,
                   why == KVM_EXIT_HLT ? "KVM_EXIT_HLT" : "not expected");
            break;
        }
    }
```

<details><summary>Full program</summary>

```c title="tinyvm.c"
/* tinyvm.c: the smallest useful KVM program. 1 VM, 4 pages of guest memory, 1 vCPU in real mode.
   The guest is 5 instructions (9 bytes); every out and the final hlt are VM exits that come back here.
   ./tinyvm step also asks KVM to single step the guest: then every instruction ends in a debug exit.
   gcc -std=c17 -Wall -Wextra -O0 -o tinyvm tinyvm.c ; timeout 10 ./tinyvm ; timeout 10 ./tinyvm step */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

static const unsigned char guest[] = {
    0xB0, 0x03,       /* mov al, 3       */
    0xE6, 0x10,       /* L: out 0x10, al */
    0xFE, 0xC8,       /* dec al          */
    0x75, 0xFA,       /* jnz L           */
    0xF4,             /* hlt             */
};

static void die(const char *m) { perror(m); exit(1); }

int main(int argc, char **argv) {
    int step = argc > 1 && strcmp(argv[1], "step") == 0;
    int kvm = open("/dev/kvm", O_RDWR);
    if (kvm < 0) die("/dev/kvm");
    printf("KVM API version %d\n", ioctl(kvm, KVM_GET_API_VERSION, 0));
    int vm = ioctl(kvm, KVM_CREATE_VM, 0);
    if (vm < 0) die("KVM_CREATE_VM");

    unsigned char *mem = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    memcpy(mem + 0x1000, guest, sizeof guest);
    struct kvm_userspace_memory_region r = {.slot = 0, .guest_phys_addr = 0, .memory_size = 0x4000,
                                            .userspace_addr = (unsigned long)mem};
    if (ioctl(vm, KVM_SET_USER_MEMORY_REGION, &r) < 0) die("KVM_SET_USER_MEMORY_REGION");

    int vcpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    if (vcpu < 0) die("KVM_CREATE_VCPU");
    int sz = ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0);
    struct kvm_run *run = mmap(NULL, sz, PROT_READ | PROT_WRITE, MAP_SHARED, vcpu, 0);

    struct kvm_sregs s;
    ioctl(vcpu, KVM_GET_SREGS, &s);
    s.cs.base = 0; s.cs.selector = 0;                 /* real mode, code segment at 0 */
    ioctl(vcpu, KVM_SET_SREGS, &s);
    struct kvm_regs g = {.rip = 0x1000, .rflags = 0x2};
    ioctl(vcpu, KVM_SET_REGS, &g);
    if (step) {
        struct kvm_guest_debug d = {.control = KVM_GUESTDBG_ENABLE | KVM_GUESTDBG_SINGLESTEP};
        if (ioctl(vcpu, KVM_SET_GUEST_DEBUG, &d) < 0) die("KVM_SET_GUEST_DEBUG");
    }

    for (int n = 1;; n++) {
        if (ioctl(vcpu, KVM_RUN, 0) < 0)       /* guest runs until a VM exit */
            die("KVM_RUN");
        int why = run->exit_reason;
        char *data = (char *)run + run->io.data_offset;
        if (why == KVM_EXIT_IO)
            printf("exit %d: reason %d KVM_EXIT_IO port 0x%x value %d\n",
                   n, why, run->io.port, *data);
        else if (why == KVM_EXIT_DEBUG)
            printf("exit %d: reason %d KVM_EXIT_DEBUG next rip 0x%llx\n",
                   n, why, run->debug.arch.pc);
        else {
            printf("exit %d: reason %d %s\n", n, why,
                   why == KVM_EXIT_HLT ? "KVM_EXIT_HLT" : "not expected");
            break;
        }
    }
    close(vcpu); close(vm); close(kvm);
    return 0;
}
```

</details>

It prints exactly the predicted exits:

```text output-of="tinyvm"
KVM API version 12
exit 1: reason 2 KVM_EXIT_IO port 0x10 value 3
exit 2: reason 2 KVM_EXIT_IO port 0x10 value 2
exit 3: reason 2 KVM_EXIT_IO port 0x10 value 1
exit 4: reason 5 KVM_EXIT_HLT
```

With the argument `step`, KVM single-steps the guest and every instruction ends in a debug exit: 10 debug, 3 I/O and 1 HLT, 14 exits for the same 11 instructions. A VMM that intervened after every instruction would fail the performance rule; with hardware support this guest needs 4 exits.

<details><summary>Output with single-stepping</summary>

```text output-of="tinyvm-step"
KVM API version 12
exit 1: reason 4 KVM_EXIT_DEBUG next rip 0x1002
exit 2: reason 2 KVM_EXIT_IO port 0x10 value 3
exit 3: reason 4 KVM_EXIT_DEBUG next rip 0x1004
exit 4: reason 4 KVM_EXIT_DEBUG next rip 0x1006
exit 5: reason 4 KVM_EXIT_DEBUG next rip 0x1002
exit 6: reason 2 KVM_EXIT_IO port 0x10 value 2
exit 7: reason 4 KVM_EXIT_DEBUG next rip 0x1004
exit 8: reason 4 KVM_EXIT_DEBUG next rip 0x1006
exit 9: reason 4 KVM_EXIT_DEBUG next rip 0x1002
exit 10: reason 2 KVM_EXIT_IO port 0x10 value 1
exit 11: reason 4 KVM_EXIT_DEBUG next rip 0x1004
exit 12: reason 4 KVM_EXIT_DEBUG next rip 0x1006
exit 13: reason 4 KVM_EXIT_DEBUG next rip 0x1008
exit 14: reason 5 KVM_EXIT_HLT
```

Each `out` produces two exits: first the I/O exit, in which the program plays the device and takes the byte, then the debug exit once the instruction completes.

</details>

<Quiz id="q2" />

> [!PROSES] Practice in Proses
> - [Binary translation and hardware support](proses:topic/virt-bt-hw) counts the traps and cycles of guest kernel code.
> - [What each technique costs](proses:topic/virt-cpu-cost) repeats the code and shows when translation pays.
> - [Translate once, run three times](proses:exercise/vrt-x-bt-cycles) asks you to work out the cycles.

## Memory: shadow page tables and nested paging {#nested-paging}

A guest program uses **guest virtual addresses**, which the guest OS translates with its page tables into **guest physical addresses**, believed to be RAM. The VMM's own table translates those into **host physical addresses**.

Before hardware help, the VMM built **shadow page tables** mapping guest virtual straight to host physical for the real MMU, and write-protected the guest's tables so that every change to them trapped and could be copied into the shadow.

With **nested paging** (Intel's EPT, AMD's NPT) the MMU walks both tables itself. The guest edits its tables without exits, and the TLB caches whole guest-virtual-to-host-physical translations, tagged with a per-vCPU VPID so that VM exits, entries and guest switches need not flush it. The price comes on a TLB miss: every guest table pointer is a guest physical address that needs its own host walk, a **two-dimensional walk** (Figure 3).

**Problem.** The guest table has 2 levels and the host table 2 levels. On a TLB miss, with nothing else cached, how many memory reads translate one guest virtual address?

> [!SOLUTION] Show solution
>
> 1. Guest CR3, the register with the top-level table's address, holds a guest physical address: 2 host reads translate it, then 1 read fetches the guest level-2 entry. That is 3.
> 2. The entry gives the guest level-1 table, again a guest physical address: 2 host reads and 1 guest read, 3 more.
> 3. The guest level-1 entry gives the data page's guest physical address, which needs 2 more host reads.
>
> $$3 + 3 + 2 = 8 \text{ reads},$$
>
> against 2 without a VM. With $n$ guest levels and $m$ host levels, each guest level costs $m + 1$ reads and the final address costs $m$:
>
> $$n(m+1) + m = (n+1)(m+1) - 1.$$
>
> On x86-64 with [4 levels](/page-table-structures-and-sharing#x86-64-levels) on both sides this is $5 \times 5 - 1 = 24$ reads, 6 times the native 4. Answering $4 + 4 = 8$ forgets that each guest entry needs its own host walk.

![Three rows, one for each guest physical address that must be translated. Row 1, guest CR3: host reads 1 and 2 (host L2 and host L1), then read 3 fetches the guest L2 entry. An arrow leads to row 2, the guest L1 table: host reads 4 and 5, then read 6 fetches the guest L1 entry. An arrow leads to row 3, the data page: host reads 7 and 8. Bottom: 3 + 3 + 2 = 8 reads; without a VM, 2.](figures/two-d-walk.svg)

*Figure 3. A two-dimensional walk with 2 guest and 2 host levels. Every guest table pointer is a guest physical address.*

<ProsesReplay input="verify/proses/walk-22.json" label="Replay the 8-read walk in Proses" />

As in a native [effective access time](/paging-and-the-tlb#emat), every access makes one data read and only a TLB miss adds the walk, so a high hit rate hides most of the cost. Nested paging is not always the winner: shadow tables make misses cheap and page-table writes expensive, nested paging the opposite, so the workload decides (third quiz question).

A virtually indexed, physically tagged L1 cache keeps working, because its index bits must lie within the page offset, which guest virtual, guest physical and host physical addresses share ([advanced cache optimizations](/advanced-cache-optimizations#vipt)).

<Quiz id="q3" />

## Kinds of virtual machine {#vm-kinds}

The kinds differ in where the virtualizing layer sits and what it imitates (Figure 4). VMs are so cheap to create that unused ones pile up: **virtual machine sprawl**.

![Four panels. Type 0: hardware, a VMM in firmware, and two partitions each holding a guest OS. Type 1: hardware, a hypervisor such as ESX or KVM, and two guest OSes. Type 2: hardware, a host OS, and on it a VMM application holding a guest OS next to an ordinary browser. Containers: hardware, one shared kernel, and two containers holding only applications and libraries.](figures/vm-kinds.svg)

*Figure 4. Where the virtualizing layer sits. Only the container column has a single kernel.*

**Type 0** hypervisors live in firmware and split the machine into partitions (domains) at boot: IBM's LPARs, Oracle's LDOMs. Each guest owns its CPUs, memory and devices, so nothing can be overcommitted, and every resource a guest asks for must fit separately. With fewer devices than guests, the VMM shares a device or a control partition serves the others.

**Type 1** hypervisors run on bare hardware as a special-purpose OS that schedules CPUs, manages memory and I/O and protects guests: VMware ESX, Citrix XenServer, Joyent SmartOS. A general-purpose OS that is also a VMM, Linux with KVM or Windows with Hyper-V, counts as type 1 too; a guest is then almost an ordinary process. On the machine above the `kvm_intel` module is loaded and `systemd-detect-virt` answers `none`: this Linux runs on real hardware and is itself the VMM.

**Type 2** VMMs are applications on an ordinary host OS: VMware Workstation, Parallels Desktop, VirtualBox. The host needs no changes. To use VT-x the VMM installs a kernel driver, since user code cannot execute VMX instructions, and the host OS adds overhead, so type 2 is usually slowest.

### Paravirtualization {#paravirtualization}

A **paravirtualized** guest OS is modified to cooperate with a VMM that offers a machine resembling, but not identical to, the hardware. Xen used this to run x86 guests without binary translation. A guest's page tables were read-only to it; to change entries it made a **hypercall**, the guest-to-VMM analogue of a system call, carrying a whole batch of updates. On 32-bit x86, Xen ran in ring 0, guest kernels in ring 1 and applications in ring 3, and Xen occupied the top 64 MB of every guest address space so that entering it needed no TLB flush.

For I/O, Xen emulates no real card. Each device has a **ring** of request slots in memory shared by guest and VMM, with two counters that only grow: `prod`, where the guest writes the next request, and `cons`, where the VMM reads the next. The slot is the counter modulo the ring size: with 8 slots, `prod` = 10 is slot 2, and with `cons` = 3 there are $10 - 3 = 7$ requests waiting; at 8 the guest must wait. Filling slots is plain memory traffic, and one notify hypercall reports a whole batch. This is the [bounded buffer](/bounded-buffer-problem#ring).

**Problem.** A VMM without nested paging traps every guest page-table write. In a guest, one `fork` changes 512 page-table entries, and then the guest sends 64 packets through an emulated card that needs 4 register writes per packet, each an exit. How many exits does an unmodified guest cause, and how many a paravirtual guest that batches its updates into one hypercall and its packets into one ring with one notify?

> [!SOLUTION] Show solution
>
> 1. Unmodified: 512 page-table exits and $64 \times 4 = 256$ register exits, $512 + 256 = 768$ in all.
> 2. Paravirtual: 1 hypercall and 1 notify, 2 exits.
>
> The work is the same; batching removes the exits. Counting 64 packet exits is the usual slip, since every register write of an emulated device exits.

Xen now uses VT-x and AMD-V and no longer needs modified guests, but paravirtual drivers live on as virtio. Amazon's cloud ran on Xen for years and has used its KVM-based Nitro hypervisor for new instance types since 2017.

### Programming environments and emulation {#jvm-emulation}

**Programming-environment virtualization** imitates no real hardware. The Java virtual machine is defined by a specification, with its own instruction set, bytecode. The JVM, a native program built for each OS and CPU, loads classes, verifies their bytecode (no stack overflow or underflow, no pointer arithmetic), collects garbage, and interprets bytecode or compiles hot methods to native code just in time ([how computers run programs](/how-do-computers-work#jit)). .NET's CLR works the same way.

```java title="Add.java"
public class Add {
    static int add(int a, int b) {
        return a + b * 2;
    }

    public static void main(String[] args) {
        System.out.println(add(3, 4));
    }
}
```

The program prints 11, and `javap -c Add` shows the bytecode of `add`:

```text
0: iload_0
1: iload_1
2: iconst_2
3: imul
4: iadd
5: ireturn
```

It is a stack machine with no registers: the loads push 3, 4 and 2, `imul` replaces 4 and 2 by 8, `iadd` replaces 3 and 8 by 11, and `ireturn` returns it.

**Emulation** runs a program for one CPU on a CPU with a different instruction set, so every guest instruction becomes host instructions: Apple's Rosetta ran PowerPC programs on Intel Macs, console emulators run old games, QEMU emulates many CPUs. An emulator interprets each instruction every time, or translates a block once and reuses it.

**Problem.** A guest loop of 50 instructions runs 16 million times on a host that executes 4 billion instructions per second. An interpreter spends 25 host instructions on every guest instruction executed; a translator spends 200 host instructions to translate each guest instruction once, then 2 per execution. Compare both with a native run.

> [!SOLUTION] Show solution
>
> 1. Guest instructions executed: $50 \times 16 \times 10^6 = 8 \times 10^8$. Natively, $8 \times 10^8 / (4 \times 10^9) = 0.2$ s.
> 2. Interpreter: $8 \times 10^8 \times 25 = 2 \times 10^{10}$ host instructions, 5 s, 25 times native.
> 3. Translator: $50 \times 200 = 10{,}000$ once, plus $8 \times 10^8 \times 2 = 1.6 \times 10^9$, so about 0.4 s, 2 times native.
>
> The 200 looks 8 times worse than 25, but it is paid 50 times while the 25 is paid 800 million times, which is why QEMU and Rosetta translate.

### Containers: one kernel, many views {#containers}

**Application containment** puts groups of processes in separate compartments of one kernel: Solaris zones, FreeBSD jails, and on Linux LXC and Docker. A container has its own applications, network stack, ports and user accounts, and a share of CPU and memory, but no kernel, so it starts and stops in milliseconds.

A Linux container combines **namespaces**, which decide what a process can see (PIDs, hostname, mounts, network, users, IPC), with **cgroups**, which decide how much it may use (CPU, memory, processes, disk I/O), plus a file-system image. This script builds a tiny one with `bwrap` and no root: a user namespace where we are uid 0, a PID namespace where the command is PID 1, a hostname, and an empty network namespace.

```sh title="box.sh"
#!/bin/sh
# box.sh: a tiny container. New user, PID, UTS and network namespaces, same kernel.
exec bwrap --ro-bind / / --proc /proc --dev /dev \
    --unshare-user --uid 0 --gid 0 \
    --unshare-pid --as-pid-1 \
    --unshare-uts --hostname box1 \
    --unshare-net \
    "$@"
```

A small script printed who and where it was, outside and then inside the box:

| | Hostname | Kernel | uid | Own PID | Processes visible |
|:--|:--|:--|:--|:--|:--|
| outside | the host's name | the host's | 1000 | a 7-digit number | about 700 |
| inside | box1 | the host's | 0 | 1 | 3 |

The kernel is the same because a container has none of its own. One process has two PIDs: the box's PID 1 is, from outside, an ordinary `sh` with a 7-digit PID, child of `bwrap`. Inside, `/proc/self/uid_map` reads `0 1000 1`, so uid 0 inside is uid 1000 outside, and reading `/etc/shadow` fails with "Permission denied". `systemd-detect-virt` answers `container-other` inside. The box stays in its creator's cgroup, which has no limits, so nothing caps what it uses; Docker gives each container its own cgroup. The autograder design in [protection practice](/protection-practice#decision-view) uses the same pieces.

<Quiz id="q4" />

> [!PROSES] Practice in Proses
> - [A virtual machine against a container](proses:topic/virt-vm-container) follows one read through each and counts kernels and exits.
> - [Namespaces: one kernel, many views](proses:topic/virt-namespaces) shows one process table through each container's window.
> - [Control groups](proses:topic/virt-cgroups) caps CPU and memory in a toy scheduler.

## CPU, memory, I/O and storage under a hypervisor {#os-components}

Underneath a guest, each OS component works differently: vCPUs are host threads, guest "physical" memory belongs to the VMM, devices are emulated, paravirtual or passed through, and a disk is a file.

### CPU: vCPUs, overcommit and steal time {#cpu-steal}

In KVM, a vCPU is the VMM thread that calls `KVM_RUN`, scheduled by the host like any thread. With **overcommit**, more vCPUs than cores, two schedulers stack: the guest picks a thread for each vCPU, the host picks which vCPUs get cores. A 10 ms guest time slice may then last 30 ms of real time, and if the host preempts a vCPU holding a [spinlock](/mutexes#spinlocks), the other vCPUs spin uselessly.

**Steal time** is time a vCPU was ready while the host ran something else; the guest sees a slow CPU. KVM reports it into guest memory, and Linux shows it as `st` in `top`, the eighth number of the `cpu` line in `/proc/stat`. A guest that counts timer interrupts to keep time falls behind, so Linux guests on KVM read the paravirtual kvm-clock instead.

**Problem.** A host has 8 cores and 3 VMs with 4 always-busy vCPUs each, shared equally. What share of a core does a vCPU get, what steal does the guest see, how long does a job needing 60 s of CPU take, and what if VM C shuts down?

> [!SOLUTION] Show solution
>
> 1. Count vCPUs, not VMs: $3 \times 4 = 12$ on 8 cores, so each gets $8/12 = 0.667$ of a core and waits the other 33.3% of the time, which is its steal.
> 2. The job gets 0.667 s of CPU per second: $60 / 0.667 = 90$ s.
> 3. Without C there are $2 \times 4 = 8$ vCPUs on 8 cores: a whole core each and no steal.
>
> Computing $(12 - 8)/8 = 50$% is the trap: 12 cores' worth was wanted and 4 were missing, so steal is $4/12 = 33.3$%.

<Quiz id="q5" />

### Memory: lazy guest memory, double paging, ballooning and page sharing {#memory-overcommit}

In KVM, guest physical memory is ordinary memory of the VMM process, and as with [demand paging](/demand-paging-and-copy-on-write#demand-paging) an untouched guest page occupies no RAM. Here a 256-page guest writes one byte into each of 64 pages; the host counts resident pages with `mincore`, then takes the 64 back with `madvise`:

```text output-of="guestmem"
guest memory: 256 pages of 4 KiB
before the guest runs: 1 pages in RAM
guest wrote 1 byte into 64 pages, VM exits: 66
after the guest ran:   65 pages in RAM
byte at guest physical 0x10000: 1
host: madvise(MADV_DONTNEED) on those 64 pages
now:                   1 pages in RAM
byte at guest physical 0x10000: 0
```

Of the 66 exits, 65 are first-touch nested-paging faults (64 data pages and the code page) that KVM resolved in the kernel, and one is `hlt`. The final 0 is a warning: the data is gone, so a host may take only pages the guest has given up.

<details><summary>Full program</summary>

```c title="kvmtiny.h"
/* kvmtiny.h: shared setup for the small KVM programs. 1 VM, 1 vCPU in real mode, code at guest physical 0x1000. */
#include <fcntl.h>
#include <linux/kvm.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static inline void die(const char *m) { perror(m); exit(1); }

struct vm { int kvm, vm, vcpu, stats; struct kvm_run *run; unsigned char *mem; size_t size; };

/* guest memory of `size` bytes at guest physical 0, `flags` for the slot (0 or KVM_MEM_LOG_DIRTY_PAGES) */
static inline void vm_open(struct vm *v, size_t size, unsigned flags, const unsigned char *code, size_t n) {
    v->kvm = open("/dev/kvm", O_RDWR);
    if (v->kvm < 0) die("/dev/kvm");
    v->vm = ioctl(v->kvm, KVM_CREATE_VM, 0);
    if (v->vm < 0) die("KVM_CREATE_VM");
    v->size = size;
    v->mem = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (v->mem == MAP_FAILED) die("mmap");
    memcpy(v->mem + 0x1000, code, n);
    struct kvm_userspace_memory_region r = {.slot = 0, .flags = flags, .guest_phys_addr = 0,
                                            .memory_size = size, .userspace_addr = (unsigned long)v->mem};
    if (ioctl(v->vm, KVM_SET_USER_MEMORY_REGION, &r) < 0) die("KVM_SET_USER_MEMORY_REGION");
    v->vcpu = ioctl(v->vm, KVM_CREATE_VCPU, 0);
    if (v->vcpu < 0) die("KVM_CREATE_VCPU");
    int sz = ioctl(v->kvm, KVM_GET_VCPU_MMAP_SIZE, 0);
    v->run = mmap(NULL, sz, PROT_READ | PROT_WRITE, MAP_SHARED, v->vcpu, 0);
    struct kvm_sregs s;
    ioctl(v->vcpu, KVM_GET_SREGS, &s);
    s.cs.base = 0; s.cs.selector = 0;
    ioctl(v->vcpu, KVM_SET_SREGS, &s);
    struct kvm_regs g = {.rip = 0x1000, .rflags = 0x2};
    ioctl(v->vcpu, KVM_SET_REGS, &g);
    v->stats = ioctl(v->vcpu, KVM_GET_STATS_FD, 0);
    if (v->stats < 0) die("KVM_GET_STATS_FD");
}

/* one counter of this vCPU from KVM's binary statistics, e.g. "exits" */
static inline uint64_t vm_stat(struct vm *v, const char *want) {
    struct kvm_stats_header h;
    if (pread(v->stats, &h, sizeof h, 0) != sizeof h) die("stats header");
    size_t dsz = sizeof(struct kvm_stats_desc) + h.name_size;
    char *buf = malloc(dsz * h.num_desc);
    if (pread(v->stats, buf, dsz * h.num_desc, h.desc_offset) < 0) die("stats desc");
    for (unsigned i = 0; i < h.num_desc; i++) {
        struct kvm_stats_desc *d = (void *)(buf + i * dsz);
        if (strcmp(d->name, want) == 0) {
            uint64_t x;
            if (pread(v->stats, &x, sizeof x, h.data_offset + d->offset) != sizeof x) die("stats data");
            free(buf);
            return x;
        }
    }
    free(buf);
    fprintf(stderr, "no stat %s\n", want);
    exit(1);
}

static inline void vm_close(struct vm *v) {
    close(v->stats); close(v->vcpu); close(v->vm); close(v->kvm);
    munmap(v->mem, v->size);
}

static inline double now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}
```

```c title="guestmem.c"
/* guestmem.c: guest memory is ordinary memory of the hypervisor process, and it is filled in lazily.
   1 MiB of guest memory = 256 pages. The guest writes 1 byte into each of 64 pages (guest physical 0x10000 on).
   mincore() counts which pages of the mapping are really in RAM. Then the host takes the 64 pages back with
   madvise(MADV_DONTNEED), the way a hypervisor frees a page the guest gave away.
   gcc -std=c17 -Wall -Wextra -O0 -o guestmem guestmem.c ; timeout 10 ./guestmem */
#define _GNU_SOURCE
#include "kvmtiny.h"

static const unsigned char code[] = {
    0xB8, 0x00, 0x10,                    /* mov ax, 0x1000         */
    0xB9, 0x40, 0x00,                    /* mov cx, 64             */
    0x8E, 0xC0,                          /* L: mov es, ax          */
    0x26, 0xC6, 0x06, 0x00, 0x00, 0x01,  /* mov byte [es:0], 1     */
    0x05, 0x00, 0x01,                    /* add ax, 0x100 (4 KB)   */
    0xE2, 0xF3,                          /* loop L                 */
    0xF4,                                /* hlt                    */
};

static int resident(struct vm *v) {
    int pages = v->size / 4096, n = 0;
    unsigned char vec[256];
    if (mincore(v->mem, v->size, vec) < 0) die("mincore");
    for (int i = 0; i < pages; i++) n += vec[i] & 1;
    return n;
}

int main(void) {
    struct vm v;
    vm_open(&v, 0x100000, 0, code, sizeof code);
    printf("guest memory: 256 pages of 4 KiB\n");
    printf("before the guest runs: %d pages in RAM\n", resident(&v));
    uint64_t e0 = vm_stat(&v, "exits");
    if (ioctl(v.vcpu, KVM_RUN, 0) < 0) die("KVM_RUN");
    if (v.run->exit_reason != KVM_EXIT_HLT) { printf("unexpected exit %d\n", v.run->exit_reason); return 1; }
    printf("guest wrote 1 byte into 64 pages, VM exits: %lu\n", (unsigned long)(vm_stat(&v, "exits") - e0));
    printf("after the guest ran:   %d pages in RAM\n", resident(&v));
    printf("byte at guest physical 0x10000: %d\n", v.mem[0x10000]);
    if (madvise(v.mem + 0x10000, 64 * 4096, MADV_DONTNEED) < 0) die("madvise");
    printf("host: madvise(MADV_DONTNEED) on those 64 pages\n");
    printf("now:                   %d pages in RAM\n", resident(&v));
    printf("byte at guest physical 0x10000: %d\n", v.mem[0x10000]);
    vm_close(&v);
    return 0;
}
```

</details>

Lazy allocation makes **memory overcommit** possible, promising VMs more memory than the host has. When memory runs short, the host has three tools.

- **Double paging.** The host swaps guest frames out without asking. It evicts frame G (one write); later the guest's own replacement also picks G, which looks cold, so the guest reads G (a fault, and the host reads it back from swap) and writes it to its own disk. Three I/Os for one eviction, because the host guessed blind: a last resort.
- **Ballooning.** A balloon driver in the guest asks the guest OS for pages and pins them, so the guest's replacement chooses what to give up: free pages, then clean page cache, then cold pages. The VMM frees the host frames behind them, as the `madvise` above did, and deflating returns them.
- **Page sharing.** VMs running the same OS hold identical kernel, library and zero pages. The VMM hashes pages, compares candidates in full, and maps identical ones to a single read-only frame; a write gets its own copy by [copy-on-write](/demand-paging-and-copy-on-write#copy-on-write). Linux's KSM (kernel samepage merging) scans memory marked with `madvise(MADV_MERGEABLE)`. Two KVM guests with equal pages 16 to 79 had 130 pages merged, $2 \times 65$ with the code pages, and 129 after one guest rewrote its page 20.

**Problem.** A host has 52 GB for guests and gives four VMs 16 GB each. Their working sets are 15, 13, 10 and 6 GB for A, B, C and D, and each has touched its whole allocation. What is the overcommit ratio, how much must the host reclaim, what do equal 3 GB balloons do, and what split is better?

> [!SOLUTION] Show solution
>
> 1. The VMs were given $4 \times 16 = 64$ GB on 52 GB, a ratio of $64/52 = 1.23$. The working sets add up to $15 + 13 + 10 + 6 = 44$ GB, which fits, so overcommit can work. The host must reclaim $64 - 52 = 12$ GB.
> 2. Free memory per guest is $16$ minus the working set: 1, 3, 6 and 10 GB. An equal 3 GB balloon finds only 1 GB free in A and takes the other 2 GB from A's working set, so A starts paging and slows down.
> 3. Split the 12 GB in proportion to free memory, 20 GB in all: A gives $12 \times 1/20 = 0.6$ GB, B 1.8, C 3.6 and D 6, and no working set is touched. Equal balloons hurt the busiest VM most.

<Quiz id="q6" />

### I/O and the cost of an exit {#io-virtualization}

With an **emulated device** the guest runs a normal driver, but every device-register access is a VM exit. A **paravirtual device** (virtio) puts requests into shared-memory rings, one exit per batch; with vhost-net the host kernel serves the virtio network device, so packets skip the user-space VMM. With **passthrough** one guest owns a real device that does DMA into its memory, and the **IOMMU**, an MMU for devices, confines that DMA to the guest's memory; **SR-IOV** splits one card into virtual functions, one per guest. Any I/O design comes down to the number of exits and the cost of one.

> [!REALRUN] On a real machine
>
> Three tiny KVM guests on an Intel Core i9-13900K ran a 1,000,000-iteration loop differing in one instruction: two `nop`s (no exit), `cpuid` (an exit KVM answers in the kernel) or `out` (an exit to the user-space VMM). The last row is 1,000,000 `getppid` system calls on the host.
>
> ```text
> loop body      loops  VM exits   returns        ms   ns/loop
> nop nop      1000000         2         1       0.2       0.2
> cpuid        1000000   1000198         1     507.9     507.9
> out 0x10     1000000   1000178   1000001    1118.7    1118.7
> getppid()    1000000         0         -      56.1      56.1
> ```
>
> Four runs agreed within 4 ns per loop. Guest code runs at full speed; an exit handled in KVM costs about 0.5 µs, 9 system calls' worth, since it saves and loads the whole guest state, and an exit to user space about 1.1 µs, 20 system calls. The 170 to 200 extra exits are host interrupts that arrived while the guest ran.

**Problem.** A guest sends 100,000 packets per second. With an emulated card its driver touches 4 device registers per packet, each an exit to the VMM; with virtio, a batch of 32 packets causes one exit. An exit to the VMM costs 1.1 µs. How much CPU goes to exits?

> [!SOLUTION] Show solution
>
> 1. Emulated: $4 \times 100{,}000 = 400{,}000$ exits per second, and
>
>    $$400{,}000 \times 1.1\ \mu\text{s} = 0.44 \text{ s per second},$$
>
>    44% of a core spent on exits alone.
> 2. Virtio: $100{,}000 / 32 = 3125$ exits per second, $3125 \times 1.1\ \mu\text{s} = 3.44$ ms per second, 0.34% of a core.
>
> That is 128 times fewer exits. Pricing an exit like a system call, 56 ns, would give a misleading 2.2%. Moving emulation into the kernel, as vhost does, makes each exit cheaper; only batching makes exits fewer.

In Proses, 64 packets with 4 register writes give 320 emulated exits (256 writes plus an acknowledgement each) and 2 virtio notifications.

<ProsesReplay input="verify/proses/io-batch.json" label="Replay 64 packets through three I/O paths in Proses" />

> [!DEEPER] Going deeper: a virtio device in xv6
> The teaching kernel xv6 runs as a guest under QEMU, and its disk is a virtio device, so its driver is a small paravirtual driver. [virtio_disk_rw](xv6:kernel/virtio_disk.c#virtio_disk_rw) chains three descriptors, a request header, the data block and a status byte, and puts the chain's first index into the next slot of the shared ring, `avail->ring[avail->idx % NUM]`. The counter `avail->idx` only grows, as `prod` does above. One store to the notify register then covers the request, and the caller sleeps until [virtio_disk_intr](xv6:kernel/virtio_disk.c#virtio_disk_intr) finds the finished request in the used ring and wakes it. [virtio_disk_init](xv6:kernel/virtio_disk.c#virtio_disk_init) negotiates features with the device and sets up the rings before any request, as every virtio driver does.

### Storage {#storage}

A guest's disk is a file on the host or a volume in a datastore, so copying the file copies the VM. Images are **thin-provisioned**: a 20 GB image made with `truncate` occupied 0 blocks, and 8 MB after 8 MB were written at its 4 GiB offset. Formats such as qcow2 let many VMs share a read-only base image, each with an overlay for its changes.

## Live migration {#live-migration}

**Live migration** moves a running guest to another host. The target creates an empty guest; the source sends all memory while the guest runs, then, round after round, the pages dirtied in the previous round. When few remain it pauses the guest, sends the rest with the vCPU state, and the guest continues on the target, keeping its MAC address. The basic scheme does not copy the disk, so it sits on shared storage.

The source finds dirtied pages by **dirty logging**: KVM keeps one bit per guest page and sets it on the first write; `KVM_GET_DIRTY_LOG` copies the bitmap to the VMM and clears it. A 256-page guest writes pages 16 to 23, exits, writes 18 and 21, exits, and writes 18 again:

```text output-of="dirtylog"
dirty logging on for 256 guest pages
before the guest runs: 0 dirty pages
after run 1: 9 dirty pages: 1 16 17 18 19 20 21 22 23
after run 2: 2 dirty pages: 18 21
after run 3: 1 dirty page: 18
```

Each call reports the changes since the previous one, one migration round. Page 1, the code, was never written by the guest yet was logged when KVM first mapped it writable: the log may report too much, never too little, since one missed write would corrupt the copy.

**Problem.** A guest with 8 GB of memory migrates over a link of 1 GB/s while dirtying 200 MB/s, every MB a new page in its round. The source stops and copies when 100 MB or less remain. How many rounds run, how long is the guest paused, and how much data moves in total?

> [!SOLUTION] Show solution
>
> | Round | Sends | Takes | Dirtied meanwhile |
> |:--|:--|:--|:--|
> | 0 | 8000 MB | 8 s | $200 \times 8 = 1600$ MB |
> | 1 | 1600 MB | 1.6 s | 320 MB |
> | 2 | 320 MB | 0.32 s | 64 MB |
>
> After 3 rounds 64 MB remain, under 100 MB, so the guest pauses and the last 64 MB go in 64 ms of downtime. In total $8000 + 1600 + 320 + 64 = 9984$ MB move in 9.984 s, while the guest stopped for only 64 ms. Calling the downtime $8000/1000 = 8$ s describes stop-and-copy from the start, without pre-copy.

![Four horizontal bars on one scale. Round 0 sends 8000 MB in 8 s while 1600 MB are dirtied. Round 1 sends 1600 MB in 1.6 s while 320 MB are dirtied. Round 2 sends 320 MB in 0.32 s while 64 MB are dirtied. The last bar, in red, is the pause: 64 MB in 64 ms. Each round is 200/1000 = 0.2 of the one before.](figures/precopy.svg)

*Figure 5. Pre-copy rounds shrink by the ratio of the dirty rate to the link rate.*

A round sending $S$ MB over $B$ MB/s takes $S/B$ seconds, in which a guest dirtying $D$ MB/s dirties $DS/B$ MB, so each round is $D/B$ times the last. With $D/B \ge 1$ rounds never shrink: at 1200 MB/s round 0 takes 8 s, in which the guest writes 9600 MB, more than its whole 8000 MB, so every page can be dirty again and each round resends all 8000 MB. Real guests rewrite the same hot pages, so the dirty set stops at the hot set's size. A migration that does not converge can cap the rounds and accept a longer pause, slow the vCPUs down, or switch to **post-copy**: the guest runs on the target at once and fetches each page from the source on first touch.

<Quiz id="q7" />

## What a VM isolates, and what a container does not {#vm-protection}

A VM puts a second kernel and a narrow interface between an attacker and the host: guest code reaches the host only through VM exits and the emulated devices, far less than the hundreds of system calls of a shared kernel. Container code calls straight into the host kernel, so one kernel bug exploited from a container compromises the host and every container on it. The VM boundary is strong but not absolute: bugs in VMMs and emulated devices have let guests escape, and CPU side channels such as [Spectre](/system-calls#meltdown) have leaked data between VMs sharing cores.

Being [uid 0](/protection-and-the-access-matrix#unix-domains) in a container is not being root. A lab container made with `bwrap` gives uid 0 every [capability](/beyond-the-access-matrix#linux-capabilities) within its own user namespace; a program inside tries four things (setting the clock to its current time and loading a 64-byte non-module, so nothing can change):

```text output-of="rootcan"
set the hostname to lab7         Operation not permitted
mount a tmpfs on /mnt            Operation not permitted
load a kernel module             Operation not permitted
set the host clock               Operation not permitted
```

It ran as uid 0 on the host's kernel. User namespaces form a tree; the initial one, created at boot, holds the real root and everything machine-wide, such as modules and the clock. For a resource owned by a namespace, like the container's hostname or mount namespace, the kernel checks the capability in the owning user namespace, so `CAP_SYS_ADMIN` inside suffices. For machine-wide resources it checks in the initial namespace, where the container's uid 0 has nothing, so `CAP_SYS_MODULE` and `CAP_SYS_TIME` fail on every Linux system. Here the hostname and mount failed too, because AppArmor's `unpriv_bwrap` profile denies every capability; under a privileged container manager they succeed.

> [!REALRUN] On a real machine
>
> Starting 200 of each, one after another, on one core of the same i9-13900K:
>
> ```text
> 200 starts of       total ms   mean us    min us    max us
> fork+exec true          36.6       183       170       337
> bwrap box, true        497.1      2485      2339      3144
> KVM VM to hlt          156.5       783       324      2517
> KVM VM close          3865.8     19329     11619     46190
> ```
>
> A container start took about 2.5 ms, 14 times a plain `fork` and `exec`. KVM created a VM and ran its first instruction in under 1 ms, and tore it down in about 19 ms; a second run agreed. A guest OS takes far longer than that to boot, so a slow VM start comes from the guest's boot and the hypervisor adds about a millisecond.

The rule: use a VM when the work needs its own kernel (a kernel module, another kernel version, Windows on a Linux host) or a kernel boundary against untrusted code. Otherwise a container is lighter and starts in milliseconds; it can bring its own libraries and its own uid 0, but it runs on the host's kernel.

<Quiz id="q8" />

The [next chapter](/system-calls) goes the other way, from the hypervisor's narrow interface to the much wider one every process uses, and measures what a single system call costs.
