---
title: "TEEs, Secure Boot and Attestation in Interview Questions"
slug: "tees-boot-and-attestation-interview-questions"
date: "2026-12-23"
updated: "2026-12-23"
description: "Twenty-seven interview questions on trusted execution environments, secure and measured boot, attestation, keys and debug: the TEE design space, microcontroller TEEs, TrustZone, SGX, controlled channels, Keystone, SEV-SNP, TDX, CCA, PCR chains, DICE, key ladders, JTAG and OpenTitan, each with a worked answer that links to the chapter teaching it."
tags: [hardware-security, interview-questions, tee, trustzone, sgx, keystone, sev-snp, tdx, secure-boot, attestation, tpm, dice, jtag, opentitan]
series: "hardware-security"
series_order: 57
teaches: [hws-question-bank-tees-boot-and-attestation]
mentions: [hws-tee-requirements, hws-trustzone-a-worlds, hws-sgx-sealing-keys, hws-keystone-security-monitor, hws-tdx-seam-and-tdx-module, hws-pcr-extend]
prerequisites: [case-study-opentitan]
merged_from: []
---

Interviews for platform-security, firmware and confidential-computing roles circle one question: which piece of hardware or firmware do you have to trust, what does it protect you from, and what did it cost? Part VI of this course answered it for trusted execution environments of every size, for the boot chain that sets them up, for the measurements and keys that let a remote party believe them, and for the debug port that could undo all of it. This chapter collects twenty-seven questions on that material. Each question comes first and its full answer sits in a box underneath, so you can work on paper before you compare. Every answer links to the chapter that teaches the idea in depth. Four short Python programs work out the numbers that take more than a line of arithmetic; their models follow the specifications and papers, and their devices are invented. The questions grow harder within each group, and the last one is a whiteboard design that uses most of them.

**Prerequisites:** Part VI of this series, from [what a TEE must provide](/trusted-execution-environments-concepts) to [the OpenTitan case study](/case-study-opentitan).

## The design space and microcontroller TEEs {#design-space}

Four questions on how a TEE is built, what the hardware rule that separates trusted from untrusted code costs, and what the simplest TEEs get wrong.

### Question 1. Five ways to build a TEE {#five-ways}

An interviewer names five systems: Arm TrustZone, Intel SGX, Keystone, AMD SEV-SNP and a secure element. (a) For each, name the unit that is protected, the hardware rule that separates it from the rest, and whether the operating system and the hypervisor are inside its trusted computing base. (b) A customer asks whether to put a key server in an enclave or in a confidential virtual machine. What does each choice buy and cost?

> [!SOLUTION] Show solution
>
> 1. TrustZone protects a **world**: the Secure state, chosen by one bit that only EL3 writes, labels every memory access and bus transaction, and the TZASC refuses Non-secure transactions to Secure memory. The trusted OS and every trusted application are inside the trusted computing base; the Normal-world OS and hypervisor are outside it ([worlds](/trustzone-for-application-processors#worlds)).
> 2. SGX protects an **enclave inside one process**: a range of the process's address space whose pages live in the EPC, with a check after every page walk that the frame belongs to this enclave at this address. The OS, the hypervisor, the firmware and every other process are outside the base; only the processor and the enclave's own code are inside ([the enclave model](/intel-sgx-enclaves-and-measurement#enclave-model)).
> 3. Keystone protects a **contiguous physical region** with two PMP entries and a security monitor in machine mode that flips permission bits on every switch. The monitor and the enclave's runtime are trusted; the host OS is excluded ([the Keystone stack](/riscv-enclaves-keystone-and-penglai#stack)).
> 4. SEV-SNP protects a **whole virtual machine**: one AES key per VM in the memory controller and a Reverse Map Table that gives every physical page one owner and one guest address. The hypervisor is excluded; the guest kernel is trusted by its owner ([what a malicious hypervisor can do](/confidential-vms-amd-sev#threat-model)). A secure element protects **a separate chip** with its own CPU and memory; nothing on the application processor is trusted, and the price is a narrow, slow interface.
> 5. The enclave gives the smaller base, since the guest kernel and its drivers are outside it, and the smaller attack surface for a verifier to judge: one MRENCLAVE names one build. It costs a rewrite, because the server must be split into enclave and host halves and every system call leaves the enclave, and it leaves page faults and interrupts visible to the OS. The confidential VM runs the unmodified server with its kernel, so the verifier has to trust a launch digest over a whole image, and the interface to the hypervisor (the #VC path in SEV-ES, the #VE path in TDX) becomes the attack surface instead ([the five ways](/trusted-execution-environments-concepts#five-ways), [enclave, world or virtual machine](/trusted-execution-environments-concepts#enclave-vs-world-vs-vm)).

### Question 2. Tags or entries {#tags-vs-entries}

TIMBER-V keeps two tag bits with every 32-bit word of memory. (a) What fraction of memory do the tags add, and how many bytes of tag storage does a chip with 64 KiB of SRAM need? (b) An ESP-TEE-style monitor on a RISC-V microcontroller with 16 PMP entries must give the untrusted application separate executable and writable regions whose sizes are not powers of two. How many entries does that take, and why does the trusted region need none? (c) Name one thing the tag design can do that the PMP design cannot.

The program below works through this group's numbers and the next group's decoders.

```python id="tee-core"
def tag_storage(ram_bytes, tag_bits=2, word_bits=32):
    """TIMBER-V: words of RAM, tag bits, and the bytes those tag bits occupy."""
    words = ram_bytes * 8 // word_bits
    return words, words * tag_bits, words * tag_bits // 8


def switch_share(cycles, mhz, tick_ms):
    """Percentage of the processor spent on one switch per tick."""
    return 100 * cycles / (mhz * 1000 * tick_ms)


def smc(fid):
    """Decode an SMC Calling Convention function identifier."""
    fast, conv, owner, fn = fid >> 31 & 1, fid >> 30 & 1, fid >> 24 & 0x3F, fid & 0xFFFF
    name = OWNERS.get(owner, 'Trusted Application' if 48 <= owner <= 49 else
                      'Trusted OS' if 50 <= owner <= 63 else 'reserved')
    return ('fast' if fast else 'yielding'), ('SMC64' if conv else 'SMC32'), owner, name, fn
```

<details><summary>Full program</summary>

```python id="tee-full"
"""Design-space and TrustZone questions worked by code: TIMBER-V tag storage, the share of a processor
that a world switch costs, Sancus and openIPE cycle counts, the Sancus program-counter rule applied to
six accesses, three SMC function identifiers decoded, and a TZC-400 region with its identifier masks.
The rules follow the papers and specifications; the memory sizes and addresses are the chapter's own."""


def tag_storage(ram_bytes, tag_bits=2, word_bits=32):
    """TIMBER-V: words of RAM, tag bits, and the bytes those tag bits occupy."""
    words = ram_bytes * 8 // word_bits
    return words, words * tag_bits, words * tag_bits // 8


def switch_share(cycles, mhz, tick_ms):
    """Percentage of the processor spent on one switch per tick."""
    return 100 * cycles / (mhz * 1000 * tick_ms)


TEXT, ENTRY, DATA = (0x8000, 0x83FF), 0x8000, (0x0400, 0x05FF)


def sancus(pc, op, addr):
    """Sancus access control for one module: data only from inside, one entry point, text never written."""
    inside = TEXT[0] <= pc <= TEXT[1]
    if DATA[0] <= addr <= DATA[1]:
        return 'ok' if inside else 'deny: PC outside the module'
    if TEXT[0] <= addr <= TEXT[1]:
        if op == 'x':
            return 'ok' if addr == ENTRY or inside else 'deny: not the entry point'
        if op == 'w':
            return 'deny: text is never written'
        return 'ok' if inside else 'deny: text is readable only from inside'
    return 'ok'                                   # unprotected memory


OWNERS = {0: 'Arm Architecture', 1: 'CPU service', 2: 'SiP service', 3: 'OEM service',
          4: 'Standard Secure service', 5: 'Standard Hypervisor', 6: 'Vendor Hypervisor'}


def smc(fid):
    """Decode an SMC Calling Convention function identifier."""
    fast, conv, owner, fn = fid >> 31 & 1, fid >> 30 & 1, fid >> 24 & 0x3F, fid & 0xFFFF
    name = OWNERS.get(owner, 'Trusted Application' if 48 <= owner <= 49 else
                      'Trusted OS' if 50 <= owner <= 63 else 'reserved')
    return ('fast' if fast else 'yielding'), ('SMC64' if conv else 'SMC32'), owner, name, fn


def tzc_region(base, size, readers, writers, grain=4096):
    """A TZC-400 region: 4 KiB-aligned base and size, two 16-bit NSAID masks; None if not expressible."""
    if base % grain or size % grain:
        return None
    return base, base + size - 1, sum(1 << i for i in readers), sum(1 << i for i in writers)


if __name__ == '__main__':
    for kib in (64, 128):
        words, bits, nbytes = tag_storage(kib * 1024)
        print(f'TIMBER-V: {kib} KiB of RAM is {words} words, {bits} tag bits, {nbytes} bytes of tags '
              f'({100 * bits / (kib * 1024 * 8):.2f}%)')
    us = 215 / 40
    print(f'uTango: 215 cycles at 40 MHz = {us:.3f} us; share at a 10 ms tick {switch_share(215, 40, 10):.3f}%, '
          f'at a 1 ms tick {switch_share(215, 40, 1):.2f}%')
    print(f'Sancus: attest over a 16-byte nonce costs about {16 * 90} cycles, {16 * 90 / 39:.1f} us at 39 MHz')
    print(f'openIPE: FW-IRQ at 417 cycles against a 6-cycle unprotected switch is {417 / 6:.1f} times slower')
    probes = [(0x8010, 'r', 0x0410), (0x1000, 'r', 0x0410), (0x1000, 'x', 0x8000),
              (0x1000, 'x', 0x8010), (0x8010, 'w', 0x8010), (0x1000, 'r', 0x8020)]
    for n, (pc, op, addr) in enumerate(probes, 1):
        print(f'S{n} PC={pc:#06x} {op} {addr:#06x}: {sancus(pc, op, addr)}')
    for fid in (0xC4 << 24 | 3, 0x32 << 24 | 4, 0x82 << 24 | 1):     # PSCI CPU_ON, OP-TEE call with arg, a SiP call
        kind, conv, owner, name, fn = smc(fid)
        print(f'SMC 0x{fid >> 16:04X}_{fid & 0xFFFF:04X}: {kind} {conv} call, owner {owner} ({name}), function {fn}')
    base, top, rmask, wmask = tzc_region(96 << 20, 12 << 20, readers=(3, 7), writers=())
    print(f'TZC region: base {base:#x} top {top:#x} NS read mask {rmask:#x} ({rmask}) NS write mask {wmask:#x}')
    print(f'TZC region at base {(96 << 20) + 2048:#x}: {"expressible" if tzc_region((96 << 20) + 2048, 12 << 20, (3,), ()) else "not expressible at a 4 KiB grain"}')
```

</details>

```text id="tee-out" output-of="tee_q"
TIMBER-V: 64 KiB of RAM is 16384 words, 32768 tag bits, 4096 bytes of tags (6.25%)
TIMBER-V: 128 KiB of RAM is 32768 words, 65536 tag bits, 8192 bytes of tags (6.25%)
uTango: 215 cycles at 40 MHz = 5.375 us; share at a 10 ms tick 0.054%, at a 1 ms tick 0.54%
Sancus: attest over a 16-byte nonce costs about 1440 cycles, 36.9 us at 39 MHz
openIPE: FW-IRQ at 417 cycles against a 6-cycle unprotected switch is 69.5 times slower
S1 PC=0x8010 r 0x0410: ok
S2 PC=0x1000 r 0x0410: deny: PC outside the module
S3 PC=0x1000 x 0x8000: ok
S4 PC=0x1000 x 0x8010: deny: not the entry point
S5 PC=0x8010 w 0x8010: deny: text is never written
S6 PC=0x1000 r 0x8020: deny: text is readable only from inside
SMC 0xC400_0003: fast SMC64 call, owner 4 (Standard Secure service), function 3
SMC 0x3200_0004: yielding SMC32 call, owner 50 (Trusted OS), function 4
SMC 0x8200_0001: fast SMC32 call, owner 2 (SiP service), function 1
TZC region: base 0x6000000 top 0x6bfffff NS read mask 0x88 (136) NS write mask 0x0
TZC region at base 0x6000800: not expressible at a 4 KiB grain
```

> [!SOLUTION] Show solution
>
> 1. Two bits per 32-bit word is $2/32 = 6.25\%$. A chip with 64 KiB of SRAM has $65536 / 4 = 16384$ words, so $32768$ tag bits, which is $4096$ bytes of tag storage, as the first output line shows ([TIMBER-V](/microcontroller-tees#timber-v)). The tags separate trusted from untrusted memory at the granularity of a word, and a memory protection unit still has to separate one enclave from another, since all enclave memory carries the same TU tag.
> 2. Sizes that are not powers of two rule out NAPOT entries, so the monitor uses top-of-range entries: one entry with its address mode off as the base, one TOR entry with R and X at the end of the application's code, and one TOR entry with R and W at the top of SRAM, three entries in all. The trusted region needs none because an access from U-mode that matches no PMP entry is denied, while M-mode walks through; memory that no entry describes is therefore private to the monitor for free ([ESP-TEE's memory map](/microcontroller-tees#esp-tee)).
> 3. The tag design can hand a single word of heap or stack from the untrusted side to an enclave and back, with checked store instructions that test and change a tag atomically, so heap and stack can be interleaved between domains. A PMP design protects contiguous ranges and must multiplex worlds in time, which is why its switch rewrites configuration bytes. The tag design paid 25.2% in run time on a simple core that checks tags in series and 2.6% with a tag cache, in the authors' simulation.

### Question 3. The cost of a world switch {#switch-share}

uTango switches between two worlds in exactly 215 cycles on a Cortex-M33 at 40 MHz. (a) How long is that, and what share of the processor does one switch per tick cost at a 10 ms tick and at a 1 ms tick? (b) Sancus's crypto unit needs about 90 cycles per input byte. What does attesting over a 16-byte nonce cost, in cycles and in time at 39 MHz? (c) openIPE's firmware-routed interrupts cost 417 cycles against 6 for an unprotected context switch. What does the firmware do with those cycles, and what is the saving worth?

> [!SOLUTION] Show solution
>
> 1. At 40 MHz a cycle is 25 ns, so 215 cycles are $215 / 40 = 5.375\ \mu s$, which the uTango paper rounds to 5.4. A 10 ms tick is 400000 cycles, so one switch per tick is $215 / 400000 = 0.054\%$ of the processor; at a 1 ms tick it is ten times more, 0.54%. Either way the switch is cheap because the kernel rewrites the eight SAU regions and nothing else; the cost of a monitor-based TEE is in its trusted code and its interrupt latency rather than in its switch ([a monitor in machine mode](/microcontroller-tees#pmp-monitor)).
> 2. Sixteen bytes at 90 cycles per byte are about 1440 cycles plus a fixed overhead, and at 39 MHz that is $1440 / 39 \approx 36.9\ \mu s$. The frequency is itself a cost: the unmodified openMSP430 synthesised at 51 MHz and Sancus at about 39, because the per-module comparators sit on the address path ([Sancus](/microcontroller-tees#sancus)).
> 3. The firmware layer keeps a split vector table, decides whether a context switch is needed, saves and clears the registers so the untrusted handler sees none of the module's state, and pads the interrupt latency to a constant computed from the timer, so that the latency no longer reveals how long the interrupted instruction took. That last step closes the Nemesis channel, in which a one-cycle difference in interrupt latency told the two branches of a password comparison apart. The 417 cycles are $417 / 6 \approx 69.5$ times the unprotected switch, but the latency is deterministic, which a real-time design can budget ([openIPE's secure interrupts](/microcontroller-tees#openipe)).

### Question 4. Who may read this word {#pc-rule}

A Sancus module has its text section at 0x8000 to 0x83FF with the entry point at 0x8000 and its data section at 0x0400 to 0x05FF. Give the verdict on six accesses: a read of 0x0410 with the program counter at 0x8010; the same read with the program counter at 0x1000; a jump from 0x1000 to 0x8000; a jump from 0x1000 to 0x8010; a write to 0x8010 from inside the module; a read of 0x8020 from 0x1000. Then explain how Texas Instruments' IPE, which applies the same program-counter rule, was still broken by a `call` instruction.

> [!SOLUTION] Show solution
>
> 1. Sancus has three rules: the data section is accessible only while the program counter is inside the text section, the text section can be entered only at the entry point, and the text section is never written and can be read only from inside ([Sancus](/microcontroller-tees#sancus)). Lines S1 to S6 of the output apply them.
> 2. S1 is allowed, since the program counter is inside the module. S2 is denied: the same address, but the code running is untrusted. S3 is allowed because 0x8000 is the entry point; S4 is denied because 0x8010 is not, which stops an attacker from running a fragment of the module with the module's rights. S5 is denied even from inside, since text is read-only for everyone. S6 is denied because untrusted code may not read constants or keys out of the text section.
> 3. IPE's gap, named controlled call corruption by Bognar, Magnus, Piessens and Van Bulck in 2024, is an access the rule did not consider: untrusted code points the stack pointer into the protected region and executes `call`, and the implicit push of the return address is a write into protected memory performed by the hardware on behalf of code whose program counter is outside. The rule looked at explicit loads and stores; the push was neither. The fix is to treat every write, implicit ones included, under the same rule, which openIPE builds in, and to keep a single hardware-enforced entry point rather than a software convention ([openIPE](/microcontroller-tees#openipe)).

<Quiz id="q1" />

## TrustZone on application processors {#trustzone}

Three questions on the Secure Monitor's calling convention, the address space controller, and the bug class that has broken more TrustZone products than the hardware ever has.

### Question 5. Decode the function identifier {#smc-id}

A Linux kernel executes `SMC` with 0xC400_0003 in `w0`; a few microseconds later the OP-TEE driver executes `SMC` with 0x3200_0004. For each identifier, say whether the call is fast or yielding, whether its arguments are 32-bit or 64-bit, who owns the function, and what the function number is. Which of the two may the trusted OS suspend, and why does that matter for the Normal world's interrupt latency?

![The 32 bits of the function identifier 0xC400_0003 drawn as four fields: bit 31 set, labelled fast call; bit 30 set, labelled SMC64; bits 29 to 24 holding 000100, labelled owner 4, standard secure service; bits 15 to 0 holding 3, labelled function 3. Below it the same fields for 0x3200_0004: bit 31 clear, yielding; bit 30 clear, SMC32; owner 110010, which is 50, trusted OS; function 4.](figures/smc-id.svg)

*Figure 1. Two SMC function identifiers decoded field by field. The owner field lets one monitor serve power management and a trusted OS at once.*

> [!SOLUTION] Show solution
>
> 1. The SMC Calling Convention fixes the layout: bit 31 is 1 for a fast call and 0 for a yielding call, bit 30 is 0 for 32-bit and 1 for 64-bit arguments, bits 29 to 24 name the owner and bits 15 to 0 the function ([the calling convention](/trustzone-for-application-processors#monitor)).
> 2. 0xC400_0003 has bits 31 and 30 set and the owner bits 000100, so it is a fast SMC64 call owned by the standard secure services, function 3. That is PSCI's CPU_ON: Linux asks the EL3 firmware to power on a core, and the monitor completes the call with interrupts masked.
> 3. 0x3200_0004 has bits 31 and 30 clear and the owner bits 110010, which is 50, the first trusted-OS owner. It is OP-TEE's yielding 32-bit "call with argument", function 4, carrying the physical address of a message in shared memory.
> 4. Only the yielding call may be suspended: OP-TEE takes a thread for it, and when the trusted application has to wait for the Normal world, for a file or because a Normal-world interrupt arrived, the thread's registers are saved and the call returns to Linux with an RPC marker, to be resumed on the next `SMC`. A fast call cannot be suspended, so the Normal world's interrupt latency grows by the length of the longest fast call, which is why monitors keep fast calls short ([OP-TEE](/trustzone-for-application-processors#optee)).

### Question 6. A region for the display {#tzasc-region}

A TZC-400 guards 256 MiB of DRAM whose base is address 0. The Secure world decrypts video into a 12 MiB buffer at offset 96 MiB that the display controller (identifier 3) and the video encoder (identifier 7) must read, that no Normal-world CPU access may reach, and that only the Secure world writes. (a) Give the region's base, top and four permission fields. (b) What happens when a Normal-world driver with identifier 0 reads the buffer? (c) The product team later asks for the buffer to start 2 KiB past the 96 MiB mark. What do you tell them?

> [!SOLUTION] Show solution
>
> 1. The base is $96 \times 2^{20} = \text{0x6000000}$ and the top is the base plus 12 MiB minus one byte, 0x6BFFFFF. Secure read and write are enabled. The Non-secure read mask has bits 3 and 7 set, which is $2^3 + 2^7 = 136$, written 0x88; the Non-secure write mask is 0. The program's TZC lines print the same values ([the TZASC](/trustzone-for-application-processors#bus)).
> 2. The read arrives with the NS bit set and identifier 0. The controller finds the region, tests bit 0 of the read mask, finds it clear, and refuses to forward the transaction and acts as its action register says: in the usual setting it returns DECERR to the core and may raise an interrupt (the other setting completes the access silently, returning zeros for reads and dropping writes), and it latches the address, the NS bit, the direction and the identifier in its fail registers. With the DECERR setting the bus error becomes a synchronous external abort in the core, so the driver faults without the core having any notion of Secure memory. The display controller's identifier passes the same test, which is how a two-way split becomes a per-master policy.
> 3. The region registers compare addresses on a 4 KiB grain; the low 12 bits of base and top are not stored. A base 2 KiB past a page boundary is not expressible, as the last output line shows, so the buffer has to move to a page boundary or the region has to start one page early and give those 2 KiB the buffer's permissions.

### Question 7. The semantic gap {#boomerang}

An unprivileged Android app asks a trusted application to decrypt a blob into a buffer and passes, as the output pointer, the physical address of a kernel page that holds its own credentials. (a) Why does the trusted OS's pointer check pass, and what has the app achieved? (b) Three defences were compared by the BOOMERANG authors; describe each and give the measured cost of the one they proposed. (c) Why was OP-TEE less exposed than the commercial stacks?

> [!SOLUTION] Show solution
>
> 1. The Secure world can read and write every Normal-world page, and the only distinction it can check is whether a pointer lands in Secure memory. Kernel against user memory, and one process against another, are Normal-world distinctions the trusted OS cannot see. The pointer is Non-secure, so the check passes; the trusted application writes the decrypted blob into the kernel page with its own authority, and the app has written kernel memory. Machiry and nine co-authors named the class BOOMERANG in 2017 and found exploitable instances in four commercial stacks ([the confused deputy](/trustzone-for-application-processors#interface)).
> 2. Dedicated shared memory lets trusted applications touch only buffers in a region the driver set up for the calling process; it is cheap but breaks every trusted application that takes a pointer. Page-table introspection has the trusted OS walk the Normal-world page tables itself, which copies the kernel's memory-layout logic into the TEE. Cooperative semantic reconstruction, their proposal, has the trusted OS ask the kernel through an RPC whether the address belongs to the calling process; the kernel is trusted for that one question, which it had to be trusted with anyway because it owns the process. In their OP-TEE prototype the check cost 26.891 µs per pointer, of which 21.909 µs were spent in the Normal-world kernel, against 21.777 µs for the dedicated-memory scheme, so the round trip into the kernel is about 81% of the cost and the extra over the cheap scheme is about 5.1 µs, or 23%. It needed 91 changed lines in the trusted OS.
> 3. OP-TEE already forced bulk data through registered shared-memory regions, so trusted applications rarely saw raw pointers; the bugs found there were in the Normal-world driver's own pointer handling and were fixed.

<Quiz id="q2" />

## Intel SGX {#sgx}

Four questions on the measurement, the check after the page walk, the sealing policies and what a verified quote proves.

### Question 8. Count the blocks {#mrenclave-blocks}

A loader builds an enclave of 12 pages: 1 TCS page, 7 code pages and 4 data pages. It measures the TCS and the code pages fully and adds the data pages without measuring them. (a) How many 64-byte blocks does SHA-256 process before EINIT finalises, and how many bytes is that? (b) The loader swaps the contents of two data pages. Does MRENCLAVE change? It instead issues the two EADDs in the other order. Now? (c) Why is the enclave's base address left out of the measurement?

The second program builds a toy measurement that follows the real block layouts and tries all three variants.

```python id="sgx-core"
class Measure:
    """ECREATE, EADD and EEXTEND feed fixed numbers of 64-byte blocks to one running SHA-256."""
    def __init__(self, size):
        self.h, self.blocks = hashlib.sha256(), 0
        self.feed(block(b'ECREATE\0', (4096).to_bytes(8, 'little'), size.to_bytes(8, 'little')))

    def feed(self, data):
        self.h.update(data)
        self.blocks += len(data) // 64

    def eadd(self, offset, ptype, perms):
        secinfo = bytes([perms, 0, 0, 0, 0, 0, 0, 0, ptype]) + bytes(39)        # 48 bytes of SECINFO
        self.feed(block(b'EADD\0\0\0\0', offset.to_bytes(8, 'little'), secinfo))

    def eextend(self, offset, content):
        for k in range(0, PAGE, CHUNK):               # 16 chunks of 256 bytes, 5 blocks each
            self.feed(block(b'EEXTEND\0', (offset + k).to_bytes(8, 'little')) + content[k:k + CHUNK])
```

<details><summary>Full program</summary>

```python id="sgx-full"
"""SGX, controlled-channel and RISC-V enclave questions worked by code: a toy MRENCLAVE that counts
SHA-256 blocks and shows what a change in contents, in order or in an unmeasured page does; a toy
EGETKEY with the two sealing policies and the version rules; the SGAxe fraction; a page-fault channel
against a table lookup; Keystone's entry budget; Penglai's ownership bits; CURE's identifier space.
The block layouts follow Intel's documentation; the hashes are hashlib's, not the hardware's."""
import hashlib
import hmac

PAGE, CHUNK = 4096, 256


def block(*parts):
    data = b''.join(parts)
    return data + bytes(64 - len(data))              # one 64-byte SHA-256 block, zero padded


class Measure:
    """ECREATE, EADD and EEXTEND feed fixed numbers of 64-byte blocks to one running SHA-256."""
    def __init__(self, size):
        self.h, self.blocks = hashlib.sha256(), 0
        self.feed(block(b'ECREATE\0', (4096).to_bytes(8, 'little'), size.to_bytes(8, 'little')))

    def feed(self, data):
        self.h.update(data)
        self.blocks += len(data) // 64

    def eadd(self, offset, ptype, perms):
        secinfo = bytes([perms, 0, 0, 0, 0, 0, 0, 0, ptype]) + bytes(39)        # 48 bytes of SECINFO
        self.feed(block(b'EADD\0\0\0\0', offset.to_bytes(8, 'little'), secinfo))

    def eextend(self, offset, content):
        for k in range(0, PAGE, CHUNK):               # 16 chunks of 256 bytes, 5 blocks each
            self.feed(block(b'EEXTEND\0', (offset + k).to_bytes(8, 'little')) + content[k:k + CHUNK])

    def digest(self):
        return self.h.hexdigest()[:16]


def build(pages):
    """pages: (offset, type, perms, content, measured)."""
    m = Measure(16 * PAGE)
    for off, ptype, perms, content, measured in pages:
        m.eadd(off, ptype, perms)
        if measured:
            m.eextend(off, content)
    return m


def egetkey(root, enc, policy, isvsvn, cpusvn, cur_cpusvn=3, epoch=b'epoch-1'):
    """Toy EGETKEY: HMAC over the fields a seal key depends on, with the two version rules."""
    if isvsvn > enc['isvsvn']:
        return 'refused: ISVSVN above the enclave\'s own'
    if cpusvn > cur_cpusvn:
        return 'refused: CPUSVN newer than the platform\'s'
    fields = [policy, enc['debug'], enc['prodid'], isvsvn, cpusvn, epoch]
    fields += [enc['mrenclave']] * ('MRENCLAVE' in policy) + [enc['mrsigner']] * ('MRSIGNER' in policy)
    return hmac.new(root, repr(fields).encode(), 'sha256').hexdigest()[:12]


def page_channel(secret, entry_bytes):
    """Pages touched by table[secret[i]] when entries are entry_bytes long and the table starts a page."""
    return [b * entry_bytes // PAGE for b in secret]


if __name__ == '__main__':
    code = [bytes([0x90 + i]) * PAGE for i in range(7)]
    data = [bytes([0xD0 + i]) * PAGE for i in range(4)]
    tcs = bytes(PAGE)
    layout = [(0x0000, 1, 0, tcs, True)] + [(0x1000 * (i + 1), 2, 5, code[i], True) for i in range(7)]
    layout += [(0x8000 + 0x1000 * i, 2, 3, data[i], False) for i in range(4)]
    ref = build(layout)
    print(f'reference build: {ref.blocks} blocks ({ref.blocks * 64} bytes hashed), MRENCLAVE {ref.digest()}')
    swapped_contents = layout[:8] + [(0x8000, 2, 3, data[1], False), (0x9000, 2, 3, data[0], False)] + layout[10:]
    print(f'data pages 0 and 1 swap contents: MRENCLAVE {build(swapped_contents).digest()}')
    swapped_order = layout[:8] + [layout[9], layout[8]] + layout[10:]
    print(f'data pages 0 and 1 EADDed in the other order: MRENCLAVE {build(swapped_order).digest()}')
    changed = list(layout)
    changed[3] = (0x3000, 2, 5, code[2][:100] + b'\x01' + code[2][101:], True)
    print(f'one byte of code page 2 changed: MRENCLAVE {build(changed).digest()}')
    root = b'root-seal-key-of-processor-A'
    v1 = dict(mrenclave='m1', mrsigner='acme', prodid=7, isvsvn=1, debug=0)
    v2 = dict(v1, mrenclave='m2', isvsvn=2)
    print(f'MRSIGNER policy: v1 at ISVSVN 1 {egetkey(root, v1, "MRSIGNER", 1, 3)}; '
          f'v2 asking for ISVSVN 1 {egetkey(root, v2, "MRSIGNER", 1, 3)}; v2 at ISVSVN 2 {egetkey(root, v2, "MRSIGNER", 2, 3)}')
    print(f'v1 asking for ISVSVN 2: {egetkey(root, v1, "MRSIGNER", 2, 3)}')
    print(f'MRENCLAVE policy: v1 {egetkey(root, v1, "MRENCLAVE", 1, 3)}; v2 {egetkey(root, v2, "MRENCLAVE", 2, 3)}')
    print(f'debug build of v2 under MRSIGNER: {egetkey(root, dict(v2, debug=1), "MRSIGNER", 2, 3)}; '
          f'CPUSVN 4 requested on a CPUSVN 3 platform: {egetkey(root, v2, "MRSIGNER", 2, 4)}')
    print(f'SGAxe: 148.6 of {11 * 16} round-key bytes is {100 * 148.6 / 176:.1f}%')
    secret = bytes.fromhex('a3 07 f2 5b 44 c9 10 8e 7d 36 e1 92 0b 6f c4 59'.replace(' ', ''))
    faults = page_channel(secret, 64)
    print('page faults for 16 lookups in a table of 64-byte entries:', ' '.join(map(str, faults)))
    per_page = PAGE // 64
    print(f'{per_page} entries per page: each fault leaves {per_page} candidates of 256, '
          f'{8 - per_page.bit_length() + 1} of 8 bits learned, {16 * (8 - per_page.bit_length() + 1)} of 128 key bits')
    print('with 16-byte entries the table fits one page; pages touched:', sorted(set(page_channel(secret, 16))))
    for n in (8, 16, 64):
        print(f'Keystone with {n} PMP entries: {(n - 2) // 2} resident enclaves')
    for gib in (1, 16, 512):
        kib = (gib << 30) // PAGE * 2 // 8 // 1024
        print(f'Penglai ownership record for {gib} GiB: {kib} KiB' if kib < 1024 else
              f'Penglai ownership record for {gib} GiB: {kib // 1024} MiB')
    print(f'CURE: 4-bit identifiers give {2 ** 4} values, {2 ** 4 - 3} for enclaves after the OS, monitor and firmware')
```

</details>

```text id="sgx-out" output-of="sgx_q"
reference build: 653 blocks (41792 bytes hashed), MRENCLAVE 1f48062612e127da
data pages 0 and 1 swap contents: MRENCLAVE 1f48062612e127da
data pages 0 and 1 EADDed in the other order: MRENCLAVE 5dcbb92a390c2802
one byte of code page 2 changed: MRENCLAVE 86f86c40a9af4de9
MRSIGNER policy: v1 at ISVSVN 1 d6596770c064; v2 asking for ISVSVN 1 d6596770c064; v2 at ISVSVN 2 99e272dd4ea5
v1 asking for ISVSVN 2: refused: ISVSVN above the enclave's own
MRENCLAVE policy: v1 75880cd61a4e; v2 133ada230119
debug build of v2 under MRSIGNER: 371441ccc556; CPUSVN 4 requested on a CPUSVN 3 platform: refused: CPUSVN newer than the platform's
SGAxe: 148.6 of 176 round-key bytes is 84.4%
page faults for 16 lookups in a table of 64-byte entries: 2 0 3 1 1 3 0 2 1 0 3 2 0 1 3 1
64 entries per page: each fault leaves 64 candidates of 256, 2 of 8 bits learned, 32 of 128 key bits
with 16-byte entries the table fits one page; pages touched: [0]
Keystone with 8 PMP entries: 3 resident enclaves
Keystone with 16 PMP entries: 7 resident enclaves
Keystone with 64 PMP entries: 31 resident enclaves
Penglai ownership record for 1 GiB: 64 KiB
Penglai ownership record for 16 GiB: 1 MiB
Penglai ownership record for 512 GiB: 32 MiB
CURE: 4-bit identifiers give 16 values, 13 for enclaves after the OS, monitor and firmware
```

> [!SOLUTION] Show solution
>
> 1. ECREATE feeds one block. Each EADD feeds one block, and each EEXTEND feeds five blocks for a 256-byte chunk, so a fully measured page costs $1 + 16 \times 5 = 81$ blocks and an unmeasured page costs 1 ([the measurement](/intel-sgx-enclaves-and-measurement#measurement)). With $1 + 7 = 8$ measured pages and 4 unmeasured ones,
>
>    $$
>    1 + 8 \times 81 + 4 = 653
>    $$
>
>    blocks, that is $653 \times 64 = 41792$ bytes hashed. The program's first line agrees.
> 2. Swapping the contents of two unmeasured pages leaves MRENCLAVE unchanged, since their bytes never entered the hash: the second output line repeats the first digest. Swapping the order of the two EADDs changes it, because each EADD block records the page's offset and SECINFO, and the hash is over the sequence of blocks. Layout and order are measured even for pages whose contents are not.
> 3. The ECREATE block carries the SSA frame size and the enclave size and leaves out the base address, so that the same enclave loads at different virtual addresses with the same measurement. EADD records offsets from the base for the same reason. The lesson for an enclave author is that the measurement covers exactly what the loader chose to EEXTEND; a TCS page left unmeasured would let a malicious loader choose the entry point.

![Twelve enclave pages in a row. Each measured page carries the label 1 EADD block plus 16 EEXTENDs of 5 blocks, 81; each of the four unmeasured data pages carries 1 EADD block. Above the row an ECREATE block, below it the total 1 plus 8 times 81 plus 4 equals 653 blocks feeding one SHA-256.](figures/mrenclave-blocks.svg)

*Figure 2. What each page contributes to MRENCLAVE. The four unmeasured pages still contribute their layout.*

### Question 9. Which test catches it {#epcm-tests}

An operating system hostile to an enclave tries four things: it maps the enclave's linear page 2002 at an EPC frame that belongs to the same enclave but was added for page 2003; it maps an EPC frame into its own page tables and reads it; it waits for the enclave to call a function that the enclave's host stub placed in untrusted memory; and it reads a page that it is in the middle of evicting. For each, name the test in the SGX access check that decides the outcome and what the outcome is. Then say what the OS still learns from the check that fails.

> [!SOLUTION] Show solution
>
> 1. The check runs after the page walk, before the TLB fill. Inside enclave mode an address in ELRANGE must translate to an EPC frame whose EPCM entry is valid, unblocked, of type REG, owned by this enclave and recorded at this very linear address, and the EPCM permissions are combined with the page-table ones ([the check after the page walk](/intel-sgx-enclaves-and-measurement#epcm-check)).
> 2. The remapping passes the ownership test, since the frame does belong to the enclave, and fails the ADDRESS test, since the EPCM recorded linear page 2003 for it: a page fault. Without this test the OS could swap a safe function for a dangerous one inside the enclave's own code.
> 3. The OS's own read is outside enclave mode, so a single rule applies: a translation that lands in the processor reserved memory becomes the abort page, reads return all ones and writes are dropped. No fault, and no data.
> 4. The enclave's call into untrusted memory is an address outside ELRANGE: reads and writes are allowed there, but a code fetch from inside the enclave to an address outside it raises a general-protection fault, #GP(0), with no faulting address. Enclave code runs only from ELRANGE. The read during eviction fails the BLOCKED test, which is what lets EWB finish safely once every processor has flushed its TLB ([paging](/intel-sgx-enclaves-and-measurement#paging)).
> 5. The two page faults (the remap and the blocked page) reach the OS through an asynchronous exit with the faulting address rounded to its page; the #GP arrives the same way but without an address, and the abort-page read raises nothing. The OS learns which 4 KiB page the enclave touched and when, which is the raw material of the controlled channel in Question 12.

### Question 10. Seal to whom {#sealing-policy}

A wallet enclave from a signer called Acme ships as release 1.0 with ISVSVN 1 and later as release 2.0 with ISVSVN 2, after a fix for a key-leaking bug. (a) Under which key policy can release 2.0 read what release 1.0 sealed, and why can release 1.0 not read what release 2.0 seals? (b) A debug build of release 2.0 requests the same key. What happens? (c) What does sealing not protect against, and what would the owner of the machine do to make every sealed blob unreadable before selling it?

> [!SOLUTION] Show solution
>
> 1. Under the MRENCLAVE policy each build derives its own key, so the 2.0 key differs from the 1.0 key and data would have to be re-sealed by the old build. Under the MRSIGNER policy the key depends on the signer, the product id, a requested ISVSVN and a requested CPUSVN, and a release may request its own ISVSVN or any lower value. Release 2.0 requests ISVSVN 1 and obtains the key release 1.0 used; the output shows the two keys equal. Release 1.0 cannot request ISVSVN 2, so it cannot derive the key that the fixed release seals under, and an operating system that loads the vulnerable build on purpose gains nothing ([EGETKEY](/sgx-attestation-and-sealing#egetkey)).
> 2. DEBUG is always part of the derivation, whatever the request masks, so the debug build gets a different key, as the output shows. A debugger can read the memory of a debug enclave, so a production key must never be derivable by one.
> 3. Sealing gives confidentiality and integrity against the OS and nothing for freshness: the OS can present an older blob, so a counter kept in sealed form can be rolled back; a monotonic counter in trusted hardware or a remote service is needed. It also does not protect the key while in use, which is what the attacks of Question 11 exploit. The owner changes the owner epoch through the firmware, which changes every derived key on the machine at once; restoring the value makes the blobs readable again.

### Question 11. What a quote proves {#quote-proves}

A relying party receives an ECDSA quote under DCAP. (a) List, in order, what it checks before it believes the enclave's identity. (b) SGAxe recovered on average 148.6 of the 176 round-key bytes of the quoting enclave's AES schedule on an attested-as-trusted machine. What fraction is that, why was the rest easy, and why did the use of EPID make the consequence worse than a DCAP leak would have been? (c) What did Intel's TCB recovery achieve, and what could it not achieve?

> [!SOLUTION] Show solution
>
> 1. The chain from the Intel root to the PCK cert; the PCK's TCB level against the TCB Info collateral, which yields a status such as UpToDate or OutOfDate; the PCK's signature on the quoting enclave's report and that report's identity against the QE Identity collateral; that the QE report's REPORTDATA hashes the attestation public key carried in the quote; the attestation key's signature over header and body; and finally the body itself, the expected MRENCLAVE or MRSIGNER, a minimum ISVSVN, DEBUG clear and a REPORTDATA that hashes the nonce or channel key the relying party expected ([DCAP](/sgx-attestation-and-sealing#dcap)). The first five steps are mechanical; the last is policy.
> 2. An AES-128 key schedule is eleven round keys of 16 bytes, 176 bytes, and $148.6 / 176 \approx 84.4\%$. The round keys are related by the key schedule, so the missing bytes follow from the known ones within seconds. The recovered seal key decrypted the sealed EPID private key, and an EPID signature in unlinkable mode cannot be traced to one member of the group, so one leaked key signed on behalf of every processor in the group, and since the attacker's quotes were indistinguishable from honest ones, Intel had no leaked key and no attributable signature to put on EPID's revocation lists; the anonymity that protects users also hid the thief ([TCB recovery](/sgx-attestation-and-sealing#tcb)).
> 3. The recovery raised a CPUSVN component through microcode, published new TCB Info, and made the attestation service answer GROUP_OUT_OF_DATE for platforms without the update, so relying parties that insist on an up-to-date status reject them. It could not invalidate the leaked keys, whose quotes still verified, and it could not tell whether a key had leaked before the update, which is why a quote proves a build on a genuine processor at a TCB Intel considered sound when the collateral was issued, and nothing about undisclosed holes ([what attestation proves](/sgx-attestation-and-sealing#limits)).

<Quiz id="q3" />

## The operating system as attacker, and RISC-V enclaves {#channels-and-keystone}

Four questions on the channel an untrusted OS always keeps, and on building enclaves out of machine mode and the PMP table.

### Question 12. Reading a secret through page faults {#page-channel}

An enclave looks up a 256-entry table of 64-byte entries, aligned to a page, once per byte of a 16-byte key. The OS unmaps the table's pages and records the faults. (a) How many pages does the table span, and what does one fault tell the OS about the index? (b) The fault sequence for the first four lookups is 2, 0, 3, 1. Which key bytes are possible? (c) How many key bits leak over the 16 lookups, and what changes if the entries are 16 bytes long? (d) Name two defences and what each costs.

> [!SOLUTION] Show solution
>
> 1. The table is $256 \times 64 = 16384$ bytes, four pages, with 64 entries per page. A lookup with index $s$ touches page $\lfloor 64 s / 4096 \rfloor = \lfloor s / 64 \rfloor$, so a fault reveals the top two bits of the index and leaves 64 candidates of 256. The channel is deterministic: Xu, Cui and Peinado showed in 2015 that an OS watching page faults gets a noise-free trace at 4 KiB granularity ([the controlled channel, step by step](/attacks-on-enclaves-controlled-channels#controlled-channel)).
> 2. Page 2 means the byte lies in 128 to 191, page 0 in 0 to 63, page 3 in 192 to 255 and page 1 in 64 to 127. The program's secret begins 0xa3, 0x07, 0xf2, 0x5b, and its fault line begins 2 0 3 1.
> 3. Two bits per lookup over 16 lookups is 32 of the 128 key bits. With 16-byte entries the table is 4096 bytes and fits one page, so every lookup faults on the same page and the OS learns nothing from this table, which is the simplest defence: keep every secret-dependent access inside one page. The refinement that a 4 KiB granularity invites is to combine the page trace with cache or single-stepping measurements, which later chapters cover ([what one page can and cannot reveal](/attacks-on-enclaves-controlled-channels#granularity)).
> 4. T-SGX wraps enclave code in hardware transactions so that a page fault aborts the transaction and is handled inside the enclave rather than by the OS, and reported about 50% run-time overhead and under 30% storage overhead in its benchmarks. Page-fault-oblivious code pays in a rewrite and in speed. Both suppress faults, and Van Bulck and colleagues showed in 2017 that the OS can still read the accessed and dirty bits of page-table entries and observe the cache behaviour of the page tables themselves, with no fault at all, so a defence has to hide the access pattern rather than the fault ([accessed and dirty bits](/attacks-on-enclaves-controlled-channels#ad-bits), [defences and what they cost](/attacks-on-enclaves-controlled-channels#defences)).

![A 16 KiB table drawn as four pages side by side, each holding 64 entries of 64 bytes, labelled indices 0 to 63, 64 to 127, 128 to 191 and 192 to 255. Four arrows from the key bytes 0xa3, 0x07, 0xf2 and 0x5b land on pages 2, 0, 3 and 1, and the OS's fault log below reads 2 0 3 1. A caption notes that each fault fixes two bits of the index.](figures/page-channel.svg)

*Figure 3. One fault per lookup, two bits per fault. The OS never sees inside a page.*

### Question 13. Three bytes flip {#keystone-switch}

A Keystone security monitor runs on a core with 16 PMP entries. (a) How many enclaves can be resident at once, and how many with 64 entries? (b) Exactly which configuration bytes change when the host asks the monitor to run enclave A, and which change back on exit? (c) A colleague simplifies the exit path to clear the shared buffer's permission bits instead of switching its entry off. What happens the next time the host writes a nonce into the buffer?

> [!SOLUTION] Show solution
>
> 1. Entry 0 covers the monitor with every permission clear and the last entry covers all of memory with everything allowed; each enclave takes one entry for its private memory and one for the buffer it shares with the host. With 16 entries that leaves $(16 - 2) / 2 = 7$ enclaves, and with 64 it leaves 31, as the program prints ([PMP as the wall](/riscv-enclaves-keystone-and-penglai#pmp-wall)).
> 2. On run the monitor sets A's private entry to read, write and execute, switches A's shared-buffer entry on with read and write, and clears every permission bit of the last entry, so host memory matches only an entry that denies everything. No address register changes, which is why the switch is cheap. On exit the three bytes are written back: private entry to deny, shared entry off, catch-all entry to allow.
> 3. The buffer is host memory. With its entry left in NAPOT mode and all permissions clear, that entry is the lowest-numbered match for the host's store, and the lowest-numbered matching entry decides. The store is denied with a store access fault, exception code 7, the nonce never reaches the buffer, and the enclave reads whatever was there before. The entry must be off while the host runs so that the catch-all entry decides ([the switch](/riscv-enclaves-keystone-and-penglai#pmp-wall)).

### Question 14. Two signatures {#keystone-attest}

A verifier receives an attestation report from a Keystone enclave. (a) What did the root of trust do at the last reset to make the report checkable? (b) What is in the report, who signs it, and what does the verifier check? (c) Why does Keystone hash pages together with their virtual addresses, and why does the host operating system verify nothing? (d) Which published attack extracted a Keystone platform's measurement key without touching the monitor's code?

> [!SOLUTION] Show solution
>
> 1. Before any other code ran, the root of trust measured the monitor image, generated a fresh attestation key pair, stored it in the monitor's private memory, and signed the monitor's measurement together with the new public key with a device secret that only the hardware can see. The monitor holds a key that was vouched for once, at boot ([the attestation chain](/riscv-enclaves-keystone-and-penglai#attestation)).
> 2. The report carries the monitor's measurement, the enclave's measurement and a block of data the enclave chooses, typically the verifier's nonce or the public half of a key exchange, signed by the monitor with its attestation key (ed25519 in Keystone). The verifier checks the root of trust's signature over the monitor measurement and public key, the monitor's signature over the report, and compares both measurements with the values it expects. The data block binds the report to this exchange so it cannot be replayed.
> 3. The host places the enclave anywhere in physical memory, so a hash over physical addresses would change with every load; hashing contents with the virtual addresses they are mapped at, plus the configuration, makes the measurement reproducible, and the monitor first checks that the host-built page tables point only inside the region and map no page twice ([lifecycle](/riscv-enclaves-keystone-and-penglai#lifecycle)). The host verifies nothing because it is the party the enclave distrusts; in the toy monitor of [the Keystone chapter](/riscv-enclaves-keystone-and-penglai#attestation) the host checks a nonce only so that its demonstration can show the round trip.
> 4. The memory-aliasing attack of Louka and colleagues in 2026 made two physical addresses reach one DRAM cell through a rogue memory-module configuration, so the host read enclave memory and the platform's measurement key through an address the PMP table did not cover, with the monitor's code untouched ([aliasing attacks on PMP](/memory-aliasing-attacks-on-pmp)).

### Question 15. Pages instead of entries {#penglai-bits}

Penglai keeps an ownership record for every physical page and guards the host's page tables; CURE puts a 4-bit enclave identifier on every bus transaction. (a) With two status bits per 4 KiB page, how large is the ownership record for 1 GiB, 16 GiB and 512 GiB of memory? (b) Why does the guarded page table avoid a second lookup on every memory access, and what hardware does it need? (c) How many enclaves can CURE name at once, and what does the identifier buy that a PMP entry cannot?

> [!SOLUTION] Show solution
>
> 1. One gibibyte is $2^{18}$ pages, so $2^{19}$ bits, 64 KiB; 16 GiB needs 1 MiB and 512 GiB needs 32 MiB, as the program prints. The record grows with memory rather than with a fixed register count, which is why the prototype hosted thousands of enclaves where Keystone stops at 7 on 16 entries ([Penglai](/riscv-enclaves-keystone-and-penglai#penglai)).
> 2. Checking ownership on every access would be a second lookup per access; designs that do pay about 25% on average. Penglai instead confines all host page tables to one physical area whose bounds sit in two registers that only the monitor writes, extends the walker to trap if a table page lies outside that area, and covers the area with a PMP entry so the host cannot write an entry directly; the monitor writes an entry only after checking the target page's owner. Every mapping was therefore checked when it was created and no unchecked table is ever walked. The hardware changes are the extended walker and the two registers, 0.81% more lookup tables and 0.73% more flip-flops on the Rocket prototype.
> 3. Four bits give 16 identifiers; the OS, the monitor and the firmware take three, leaving 13 for enclaves. Because the identifier travels on the bus, filters at the memory controller, at each peripheral and in front of each DMA engine can decide by enclave, so a sensor or accelerator can be bound to one enclave and the shared cache can be partitioned by ways per identifier; a PMP entry constrains only the hart it lives in ([CURE](/riscv-enclaves-keystone-and-penglai#cure)).

<Quiz id="q4" />

## Confidential virtual machines {#confidential-vms}

Four questions on the Reverse Map Table, the guest's side of the bargain, the ciphertext channel, and how four vendors give a whole VM integrity.

### Question 16. The size of the RMP {#rmp-size}

SEV-SNP keeps one 16-byte Reverse Map Table entry per 4 KiB page of system memory. (a) What fraction of memory does the table take, and how large is it for a server with 128 GiB? (b) A hypervisor mounts the SEVered move: guest 7's page at guest address 1 lives in system page 11, and the hypervisor repoints guest address 1 at system page 12, which the RMP records for guest 7 at guest address 2. Trace the check. (c) Why can the hypervisor not simply copy an old ciphertext back over page 11?

The third program models the table and the guest's validation record.

```python id="cvm-core"
    def guest_access(self, asid, gpa, spa):           # after the nested walk gpa -> spa
        r = self.e.get(spa)
        if r is None:
            return 'fault: page is not assigned to any guest'
        if r['asid'] != asid:
            return f'fault: ASID {r["asid"]} owns the page'
        if r['gpa'] != gpa:
            return f'fault: RMP records gPA {r["gpa"]}, access says {gpa}'
        if not r['validated']:
            return 'validation fault: Validated is clear'
        return 'ok'

    def pvalidate(self, asid, gpa, spa, record):
        r = self.e[spa]
        if r['asid'] != asid or r['gpa'] != gpa:
            return 'fault'
        if gpa in record:
            return 'already validated once: the guest stops'
        r['validated'] = True
        record.add(gpa)
        return 'validated'
```

<details><summary>Full program</summary>

```python id="cvm-full"
"""Confidential-VM questions worked by code: the size of SEV-SNP's Reverse Map Table, the RMP check
against a remap, a direct write and a page swap, PVALIDATE with the guest's own record, the ciphertext
side channel on a deterministic address-tweaked cipher (a keyed hash stands in for AES-XEX), and the
metadata sizes of Arm CCA's Granule Protection Table and Intel TDX's integrity MAC. All models."""
import hmac

PAGE = 4096


def rmp_bytes(mem_bytes):
    return mem_bytes // PAGE * 16


class RMP:
    def __init__(self):
        self.e = {}                                   # spa -> dict(asid, gpa, validated)

    def rmpupdate(self, spa, asid, gpa):              # the hypervisor's instruction: always clears Validated
        self.e[spa] = dict(asid=asid, gpa=gpa, validated=False)

    def guest_access(self, asid, gpa, spa):           # after the nested walk gpa -> spa
        r = self.e.get(spa)
        if r is None:
            return 'fault: page is not assigned to any guest'
        if r['asid'] != asid:
            return f'fault: ASID {r["asid"]} owns the page'
        if r['gpa'] != gpa:
            return f'fault: RMP records gPA {r["gpa"]}, access says {gpa}'
        if not r['validated']:
            return 'validation fault: Validated is clear'
        return 'ok'

    def hv_write(self, spa):
        return 'fault: assigned page' if spa in self.e else 'ok'

    def pvalidate(self, asid, gpa, spa, record):
        r = self.e[spa]
        if r['asid'] != asid or r['gpa'] != gpa:
            return 'fault'
        if gpa in record:
            return 'already validated once: the guest stops'
        r['validated'] = True
        record.add(gpa)
        return 'validated'


def encrypt(key, addr, value):                        # deterministic, address-tweaked: same (addr, value) -> same bytes
    return hmac.new(key, addr.to_bytes(8, 'little') + value.to_bytes(16, 'little'), 'sha256').hexdigest()[:8]


if __name__ == '__main__':
    for gib in (32, 64, 128):
        print(f'RMP for {gib} GiB: {rmp_bytes(gib << 30) >> 20} MiB plus a 16 KiB header; '
              f'{100 * 16 / PAGE:.2f}% of memory')
    rmp, record = RMP(), set()
    for gpa, spa in ((1, 11), (2, 12), (3, 13), (4, 14)):
        rmp.rmpupdate(spa, asid=7, gpa=gpa)
        rmp.pvalidate(7, gpa, spa, record)
    print(f'guest 7 reads gPA 1 at SPA 11: {rmp.guest_access(7, 1, 11)}')
    print(f'hypervisor redirects gPA 1 to SPA 12: {rmp.guest_access(7, 1, 12)}')
    print(f'hypervisor writes SPA 11 directly: {rmp.hv_write(11)}')
    rmp.rmpupdate(20, asid=7, gpa=1)                  # a fresh page, honestly assigned at gPA 1
    print(f'hypervisor swaps SPA 20 in at gPA 1: {rmp.guest_access(7, 1, 20)}')
    print(f'naive guest validates again: {RMP.pvalidate(rmp, 7, 1, 20, set())}; '
          f'guest with a record: {rmp.pvalidate(7, 1, 20, record)}')
    key, rax = b'vm-key', 0x1F8
    exponent = 0xA5C3
    seen = [encrypt(key, rax, exponent >> (15 - i) & 1) for i in range(16)]
    print(f'16 exits, RAX holds one exponent bit each: {len(set(seen))} distinct ciphertexts')
    dictionary = {encrypt(key, rax, 0): 0, encrypt(key, rax, 1): 1}
    print('recovered bits:', ''.join(str(dictionary[c]) for c in seen), f'= {int("".join(str(dictionary[c]) for c in seen), 2):#06x}')
    counter = [encrypt(key, rax, v) for v in range(16)]
    print(f'a 4-bit counter at the same slot: {len(set(counter))} distinct ciphertexts')
    print(f'the value 0 at RAX and at RCX: {"same" if encrypt(key, 0x1F8, 0) == encrypt(key, 0x308, 0) else "different"} ciphertext')
    for gib in (64,):
        granules = (gib << 30) // PAGE
        print(f'CCA GPT for {gib} GiB at 4 KiB granules: {granules * 4 // 8 >> 20} MiB of 4-bit GPIs; '
              f'RMP for the same memory {rmp_bytes(gib << 30) >> 20} MiB, {rmp_bytes(gib << 30) // (granules * 4 // 8)} times more')
    print(f'TDX Ci mode: 28 MAC bits per 512-bit line is {100 * 28 / 512:.1f}% metadata')
```

</details>

```text id="cvm-out" output-of="cvm_q"
RMP for 32 GiB: 128 MiB plus a 16 KiB header; 0.39% of memory
RMP for 64 GiB: 256 MiB plus a 16 KiB header; 0.39% of memory
RMP for 128 GiB: 512 MiB plus a 16 KiB header; 0.39% of memory
guest 7 reads gPA 1 at SPA 11: ok
hypervisor redirects gPA 1 to SPA 12: fault: RMP records gPA 2, access says 1
hypervisor writes SPA 11 directly: fault: assigned page
hypervisor swaps SPA 20 in at gPA 1: validation fault: Validated is clear
naive guest validates again: validated; guest with a record: already validated once: the guest stops
16 exits, RAX holds one exponent bit each: 2 distinct ciphertexts
recovered bits: 1010010111000011 = 0xa5c3
a 4-bit counter at the same slot: 16 distinct ciphertexts
the value 0 at RAX and at RCX: different ciphertext
CCA GPT for 64 GiB at 4 KiB granules: 8 MiB of 4-bit GPIs; RMP for the same memory 256 MiB, 32 times more
TDX Ci mode: 28 MAC bits per 512-bit line is 5.5% metadata
```

> [!SOLUTION] Show solution
>
> 1. Sixteen bytes per 4096 is $1/256$ of memory, about 0.39%. A server with 128 GiB has $2^{37} / 2^{12} = 2^{25}$ pages, so the table is $2^{25} \times 16 = 2^{29}$ bytes, 512 MiB, plus a 16 KiB header; firmware reserves it at boot and the hypervisor never maps it writable ([the RMP](/confidential-vms-amd-sev#snp-rmp)).
> 2. After the nested walk produces system page 12, the hardware reads its RMP entry. The page is assigned, and to ASID 7, so the ownership tests pass; the recorded guest address is 2 and the access says 1, so the gPA test fails and the hypervisor receives a fault instead of the guest decrypting the page. The second output line is this trace. The same single gPA field defeats aliasing, since two guest addresses cannot both equal it.
> 3. A hypervisor write to an assigned page is refused outright, the third output line, so no old ciphertext can be copied back. If the hypervisor reassigns the page to gain write access, `RMPUPDATE` clears Validated, and Question 17 is about what the guest does with that.

![A nested page walk producing system page 12, then an RMP entry for page 12 with the fields assigned 1, ASID 7, gPA 2, validated 1. Three tests are drawn as ticks and a cross: assigned, tick; ASID equals 7, tick; gPA equals 1, cross, because the entry says 2. The output is a fault to the hypervisor.](figures/rmp-check.svg)

*Figure 4. The RMP check after the nested walk. SEVered's remap passes two tests and fails the third.*

### Question 17. Validate once {#pvalidate-once}

(a) The hypervisor swaps a fresh page, correctly assigned to guest 7 at guest address 1 but holding ciphertext of its own choosing, in place of the guest's page. What does the hardware report, and what must the guest do to turn that report into a detected attack? (b) CacheWarp changed guest memory on SEV-SNP without writing it. How, why did the RMP not object, and what did the fix cost?

> [!SOLUTION] Show solution
>
> 1. The swapped page passes the assignment and gPA tests, because the hypervisor assigned it honestly, and fails the Validated test, so the guest takes a validation fault. A naive guest validates the page and continues on attacker-chosen contents; the program's last PVALIDATE line shows the difference. A correct guest keeps its own record of which guest addresses it has validated, validates each exactly once when the hypervisor first provides it, and treats a validation fault on an address already in the record as an attack; the Linux guest panics in exactly this case ([PVALIDATE](/confidential-vms-amd-sev#pvalidate)).
> 2. CacheWarp used `INVD`, which invalidates every cache line without writing dirty lines back. The hypervisor interrupted the guest after a write-back, let it execute a stretch of code that stored a variable, and executed `INVD` at the second interrupt; the dirty line vanished and DRAM still held the old value, so a password-check flag or a pushed return address reverted. The RMP governs writes to DRAM, and no write occurred: the guest's own store was never completed. AMD's fix was a microcode update that makes `INVD` behave as `WBINVD` while SNP guests run, published in November 2023 for the third EPYC generation; the first two generations never claimed memory integrity and received no fix. The cost is negligible, since `INVD` has no legitimate use once an operating system runs ([CacheWarp](/confidential-vms-amd-sev#cachewarp)).

### Question 18. Same value, same ciphertext {#ciphertext-channel}

A guest runs a constant-time exponentiation that keeps the current exponent bit in RAX, and the hypervisor forces one exit per iteration and reads the 16-byte block of the encrypted save area that holds RAX. (a) How many distinct ciphertexts does it see over a 16-bit exponent, and what else does it need to read the exponent? (b) Why does the address tweak of the cipher not help, and what would a 4-bit counter at the same slot show? (c) Name the hardware defence and the software defence, and say what each costs.

> [!SOLUTION] Show solution
>
> 1. The memory encryption is deterministic: the same 16-byte value at the same physical address gives the same ciphertext for the life of the guest. The RAX slot holds 0 or 1, so sixteen exits produce exactly 2 distinct ciphertexts, as the program shows. One dictionary entry, a moment at which the hypervisor knows RAX was 0, for instance the register the #VC handler disclosed for an emulated instruction, labels both classes, and the exponent reads off; the program recovers 0xa5c3 ([the ciphertext side channel](/confidential-vms-amd-sev#cipherleaks)).
> 2. The tweak derived from the physical address separates addresses from each other: the value 0 at the RAX slot and at the RCX slot encrypt differently, as the last ciphertext line shows. The attacker watches one address, where the tweak is constant. A 4-bit counter at the slot gives up to 16 distinct ciphertexts, one per value, and a collision test tells when the counter returns to an earlier value without knowing any plaintext.
> 3. In hardware and firmware there are two answers. AMD's firmware patch after CipherLeaks adds randomness when the processor saves registers into the VMSA on each exit, so an unchanged register no longer gives an unchanged ciphertext; and on the newer EPYC parts a guest's policy can require ciphertext hiding, so that reads of its private pages by anyone else return a fixed value, which the attestation report records. The first costs a firmware update, the second a hardware generation. In software, the guest kernel masks the registers it spills to its own memory on context switches, and cryptographic code is compiled so that secrets never sit at fixed addresses as repeated values, which costs performance and a rewrite of libraries. Constant-time code removes timing differences and leaves the values, and the values were what leaked.

### Question 19. Four tables for one promise {#integrity-compare}

Compare how SEV-SNP, Intel TDX, Arm CCA and RISC-V CoVE stop a hypervisor from remapping or altering a confidential VM's memory: name the structure, who writes it, and what it records. Then compute the size of CCA's Granule Protection Table for 64 GiB at 4 KiB granules and compare it with the RMP for the same memory, and say what TDX stores beside each cache line in its cryptographic integrity mode.

> [!SOLUTION] Show solution
>
> 1. SEV-SNP uses the Reverse Map Table, indexed by system physical address, written only through `RMPUPDATE` and by the Secure Processor firmware, recording owner, guest address and validation. TDX moves the trusted part into a new processor mode ([SEAM and the TDX module](/confidential-vms-tdx-cca-cove#tdx-seam)): the TDX module runs in SEAM root mode, owns the secure extended page tables of every trust domain, and the hypervisor calls it through SEAMCALL to add or remove pages; each domain's memory is encrypted under a private host key identifier that the hypervisor cannot use. CCA records the world of every physical granule in the [Granule Protection Table](/confidential-vms-tdx-cca-cove#cca-worlds), which EL3 writes, and a granule protection check on every access refuses a wrong-world access; the RMM, Arm's monitor firmware at EL2 of the realms' own world, manages realms on the hypervisor's behalf. CoVE keeps the RISC-V monitor pattern: a TEE security manager in a confidential supervisor domain and a memory tracking table, Smmtt, that records each page's domain; both are drafts at the time of writing ([CoVE](/confidential-vms-tdx-cca-cove#cove), [the three designs side by side](/confidential-vms-tdx-cca-cove#comparison)).
> 2. A granule protection information field is 4 bits, sixteen to an 8-byte table entry. For 64 GiB there are $2^{24}$ granules, so $2^{24} \times 4$ bits is $2^{23}$ bytes, 8 MiB. The RMP for the same memory is 256 MiB, 32 times larger, because an RMP entry records an owner, a guest address and permissions where a GPI records only a world; the per-guest address check in CCA is done by each confidential VM's own stage 2 tables, which the RMM owns ([a granule protection lookup, step by step](/confidential-vms-tdx-cca-cove#gpt-lookup)).
> 3. In cryptographic integrity mode the memory controller stores, with every 64-byte line written under a private key, a 1-bit TD owner flag and a 28-bit MAC computed over the ciphertext, the address tweak, the owner bit and a per-platform MAC key; the 28 bits are $28 / 512 \approx 5.5\%$ of the line. In logical integrity mode only the owner bit is stored, so a hypervisor write to a trust domain's page is detected because it clears the bit, but a corruption of the ciphertext that leaves the owner bit intact, by a hardware interposer or a Rowhammer flip, passes; the MAC of Ci mode catches that too. Neither mode has a freshness input, so a stale line replayed together with its metadata verifies in both; replay protection is what SGX's original memory encryption engine had and what TDX gave up for scale ([TDX memory: keys, the TD-owner bit and the MAC](/confidential-vms-tdx-cca-cove#tdx-memory)). Who is in the TDX trusted computing base follows from the first point: the processor, the TDX module and the guest itself, with the hypervisor outside it.

<Quiz id="q5" />

<Quiz id="q6" />

## Boot, measurement and keys {#boot-and-keys}

Five questions on the chain of trust, the fuse counter, the ROM's cost, the PCR chain and the key ladder.

### Question 20. Verified or measured {#verified-vs-measured}

Decide and justify: (a) A measured boot prevents a modified bootloader from running. (b) The boot ROM must be signed. (c) A stage must verify the signature on the next image before it parses that image's header. Then give the six checks a stage performs on the next image, in order, and say which one the length field of the header belongs to.

> [!SOLUTION] Show solution
>
> 1. False. A measured boot hashes the image, records the hash where the image cannot later alter it, and runs the image anyway; the decision belongs to whoever reads the record later. A verified boot refuses the image on the device. Most platforms do both ([root and chain](/secure-boot-and-chains-of-trust#root-and-chain)).
> 2. False. The ROM is the root of trust: nothing runs before it that could check a signature, so a signature on the ROM would be checked by nobody. Its argument is immutability, mask ROM that no software or debugger can change, plus fused key digests.
> 3. False as stated, and that is the problem. The header must be parsed to find the signature, so some code runs on attacker-controlled bytes before any signature is checked; that code must bound every field it reads. The order is: parse the header with bound checks, recompute the image digest and compare, identify the key by hashing it and finding the digest in a fuse slot that is not revoked, verify the signature over header and digest, check the version against the fused floor, and only then jump to the verified copy ([one stage, step by step](/secure-boot-and-chains-of-trust#one-stage)). The length field belongs to the first step: a 2-byte length can claim 65535 bytes for a 4 KiB buffer, and a stage that trusts it before checking it is the classic boot ROM bug.

### Question 21. A counter that only goes up {#rollback-budget}

An ESP32-C6 build enables anti-rollback for both the TEE and the application, so the TEE takes the top 3 bits of the 16-bit security-version field. The application floor is at 9. (a) After two security releases, where is the floor and how many steps remain? (b) A correctly signed application of version 10 is then installed. What happens? (c) Why is the counter unary, and when should the floor be burned?

The fourth program works through these numbers and the ones that follow.

```python id="boot-core"
def unary(version, width=16):
    return format((1 << version) - 1, f'0{width}b')


def floor_steps(width, reserved, floor, releases):
    usable = width - reserved
    return usable, floor + releases, usable - (floor + releases)


def extend(pcr, digest):
    return h(pcr, digest)                             # PCR_new = H(PCR_old || digest)


def chain(events):
    pcr = bytes(32)                                   # the SHA-256 bank resets to 32 zero bytes
    for e in events:
        pcr = extend(pcr, h(e))
    return pcr.hex()[:16]


def walk(state, tms):
    for bit in tms:
        state = TAP[state][int(bit)]
    return state
```

<details><summary>Full program</summary>

```python id="boot-full"
"""Boot, measurement, key and debug questions worked by code: a unary anti-rollback counter, the
ESP32-C6 signature timings in cycles and the padding to a flash page, a PCR extend chain and its replay,
a DICE compound identifier, a forward-only key ladder, and the JTAG TAP state machine driven by TMS.
HMAC-SHA256 stands in for the hardware derivation functions; everything else follows the specifications."""
import hashlib
import hmac


def unary(version, width=16):
    return format((1 << version) - 1, f'0{width}b')


def floor_steps(width, reserved, floor, releases):
    usable = width - reserved
    return usable, floor + releases, usable - (floor + releases)


def h(*parts):
    m = hashlib.sha256()
    for p in parts:
        m.update(p if isinstance(p, bytes) else p.encode())
    return m.digest()


def extend(pcr, digest):
    return h(pcr, digest)                             # PCR_new = H(PCR_old || digest)


def chain(events):
    pcr = bytes(32)                                   # the SHA-256 bank resets to 32 zero bytes
    for e in events:
        pcr = extend(pcr, h(e))
    return pcr.hex()[:16]


def kdf(key, *data):
    return hmac.new(key, b'|'.join(d if isinstance(d, bytes) else d.encode() for d in data), 'sha256').digest()


TAP = {'Test-Logic-Reset': ('Run-Test/Idle', 'Test-Logic-Reset'), 'Run-Test/Idle': ('Run-Test/Idle', 'Select-DR-Scan'),
       'Select-DR-Scan': ('Capture-DR', 'Select-IR-Scan'), 'Capture-DR': ('Shift-DR', 'Exit1-DR'),
       'Shift-DR': ('Shift-DR', 'Exit1-DR'), 'Exit1-DR': ('Pause-DR', 'Update-DR'), 'Pause-DR': ('Pause-DR', 'Exit2-DR'),
       'Exit2-DR': ('Shift-DR', 'Update-DR'), 'Update-DR': ('Run-Test/Idle', 'Select-DR-Scan'),
       'Select-IR-Scan': ('Capture-IR', 'Test-Logic-Reset'), 'Capture-IR': ('Shift-IR', 'Exit1-IR'),
       'Shift-IR': ('Shift-IR', 'Exit1-IR'), 'Exit1-IR': ('Pause-IR', 'Update-IR'), 'Pause-IR': ('Pause-IR', 'Exit2-IR'),
       'Exit2-IR': ('Shift-IR', 'Update-IR'), 'Update-IR': ('Run-Test/Idle', 'Select-DR-Scan')}


def walk(state, tms):
    for bit in tms:
        state = TAP[state][int(bit)]
    return state


if __name__ == '__main__':
    usable, new_floor, left = floor_steps(16, 3, 9, 2)
    print(f'16-bit field, 3 bits for the TEE: {usable} usable; floor 9 after 2 releases is {new_floor}, {left} steps left')
    usable, new_floor, left = floor_steps(16, 3, 7, 3)
    print(f'floor 7 after 3 releases is {new_floor}, {left} steps left')
    print(f'unary floor 7: {unary(7)}; floor 8: {unary(8)}; a binary 7 -> 8 would clear {bin(7 & ~8).count("1")} bits')
    print(f'version 10 against floor {floor_steps(16, 3, 9, 2)[1]}: {"refused" if 10 < floor_steps(16, 3, 9, 2)[1] else "accepted"}')
    rsa, ecdsa = 10.2e-3 * 40e6, 83.9e-3 * 40e6
    print(f'ROM at 40 MHz: RSA-3072 {rsa:.0f} cycles, ECDSA P-256 {ecdsa:.0f} cycles, ratio {ecdsa / rsa:.1f}; '
          f'public keys {384 // 64} times larger for RSA')
    app = 900
    padded = -(-app // 64) * 64
    print(f'a {app} KB application pads to {padded} KB ({padded - app} KB of padding); the signature block follows at {padded} KB')
    events = ['stage 1: loader image A', 'stage 2: kernel image B', 'stage 3: configuration C']
    print(f'PCR after three extends: {chain(events)}; replayed from the event log: {chain(list(events))}')
    print(f'stages 1 and 2 in the other order: {chain([events[1], events[0], events[2]])}')
    print(f'configuration D instead of C: {chain(events[:2] + ["stage 3: configuration D"])}')
    uds = b'unique-device-secret'
    cdi0 = kdf(uds, h('layer 0 firmware'))
    cdi1 = kdf(cdi0, h('layer 1 firmware'))
    print(f'DICE: CDI0 {cdi0.hex()[:12]}, CDI1 {cdi1.hex()[:12]}; '
          f'a changed layer 0 gives CDI0 {kdf(uds, h("layer 0 firmware, patched")).hex()[:12]}')
    root = b'otp-root-key'
    creator = kdf(root, h('ROM image'), 'ROM_EXT binding')
    owner_int = kdf(creator, 'BL0 binding')
    owner_root = kdf(owner_int, 'kernel binding')
    print(f'key ladder: creator {creator.hex()[:12]} -> owner intermediate {owner_int.hex()[:12]} -> owner root {owner_root.hex()[:12]}')
    print(f'with a different ROM_EXT: owner root {kdf(kdf(kdf(root, h("ROM image"), "other ROM_EXT"), "BL0 binding"), "kernel binding").hex()[:12]}')
    for tms in ('0100', '01100', '11111'):
        start = 'Shift-DR' if tms == '11111' else 'Test-Logic-Reset'
        print(f'TMS {tms} from {start}: {walk(start, tms)} after {len(tms)} TCK cycles')
```

</details>

```text id="boot-out" output-of="boot_q"
16-bit field, 3 bits for the TEE: 13 usable; floor 9 after 2 releases is 11, 2 steps left
floor 7 after 3 releases is 10, 3 steps left
unary floor 7: 0000000001111111; floor 8: 0000000011111111; a binary 7 -> 8 would clear 3 bits
version 10 against floor 11: refused
ROM at 40 MHz: RSA-3072 408000 cycles, ECDSA P-256 3356000 cycles, ratio 8.2; public keys 6 times larger for RSA
a 900 KB application pads to 960 KB (60 KB of padding); the signature block follows at 960 KB
PCR after three extends: 399e034893b26a41; replayed from the event log: 399e034893b26a41
stages 1 and 2 in the other order: c0977a7c0abcb3c7
configuration D instead of C: 26e812634c4561cd
DICE: CDI0 943da3dbec44, CDI1 9caf138b7c75; a changed layer 0 gives CDI0 94daecfe3a36
key ladder: creator 781d60c73528 -> owner intermediate d2130d4bd3d8 -> owner root 898e9afcf6d8
with a different ROM_EXT: owner root 11fb5e73fdb1
TMS 0100 from Test-Logic-Reset: Shift-DR after 4 TCK cycles
TMS 01100 from Test-Logic-Reset: Shift-IR after 5 TCK cycles
TMS 11111 from Shift-DR: Test-Logic-Reset after 5 TCK cycles
```

> [!SOLUTION] Show solution
>
> 1. With 3 bits reserved, $16 - 3 = 13$ bits remain for the application, so the floor can reach 13. Two releases move it from 9 to 11, leaving $13 - 11 = 2$ steps, versions 12 and 13 ([anti-rollback](/secure-boot-and-chains-of-trust#anti-rollback)). Vendors therefore raise the security version only for releases that fix a security bug and keep the ordinary release number elsewhere.
> 2. Version 10 is below the floor of 11. Its signature verifies and its key is trusted, and the bootloader still refuses it with a rollback error: signatures establish authorship, the counter establishes recency.
> 3. A fuse goes from 0 to 1 once. Raising a binary 7, 0111, to 8, 1000, would clear three bits, which no fuse can do, so the version is the number of burned bits and every raise only sets more of them, at the price of one bit per step. The floor should be burned when the new image has booted and confirmed itself, after its self-test; burning on first verification would strand a device whose new release crashes at start, with a floor only the broken image satisfies.

### Question 22. RSA or ECDSA in the ROM {#esp-timing}

The ESP32-C6 ROM verifies an RSA-3072 signature in about 10.2 ms and an ECDSA P-256 signature in about 83.9 ms, with the CPU at 40 MHz. (a) Convert both to cycles and give the ratio; why is ECDSA slower to verify? (b) What does ECDSA win, and by how much? (c) A 900 KB application is signed. Where does its signature block sit, and why is the application padded first?

> [!SOLUTION] Show solution
>
> 1. At 40 MHz, $10.2\ \text{ms} \times 40\ \text{MHz} = 408000$ cycles and $83.9\ \text{ms} \times 40\ \text{MHz} = 3356000$ cycles, a ratio of about 8.2. RSA verification is one modular exponentiation with a small public exponent, while ECDSA verification needs two scalar multiplications on the curve ([the ESP32-C6 chain](/secure-boot-and-chains-of-trust#esp32-c6)).
> 2. Key size at a comparable security strength: a P-256 public key is 64 bytes against 384 bytes of RSA modulus, 6 times smaller, and the signature shrinks in the same proportion. Only one scheme can be enabled per device, so the choice is boot time against flash and fuse budget.
> 3. The application is padded to the next multiple of the flash MMU page, 64 KB by default: 900 KB becomes 960 KB, with 60 KB of padding, and the signature block follows at the 960 KB mark in its own 4 KB sector. The flash MMU maps flash in whole pages, so without the padding the last page would expose unverified bytes after the image's end, and the signature covers the padding for the same reason.

### Question 23. Replay the log {#pcr-replay}

A platform extends three measurements into a SHA-256 PCR during boot: the loader, the kernel and a configuration file. (a) Write the extend rule and the initial value, and explain why the verifier can recompute the final PCR from an event log that lists only the three digests. (b) The verifier's replay differs from the quoted PCR. Give two different causes. (c) Why does the quote carry a nonce, and does DICE need a TPM to give a microcontroller the same kind of identity?

> [!SOLUTION] Show solution
>
> 1. The rule is $\text{PCR}_{\text{new}} = H(\text{PCR}_{\text{old}} \,\|\, \text{digest})$ and the SHA-256 bank's PCRs that boot measurements use start as 32 zero bytes. The final value depends on every digest and on their order, and it can be reached only by extending, so a verifier holding the three digests recomputes the chain and compares; the program's PCR line shows the replay equal to the chain ([PCRs and the extend rule](/measured-boot-and-remote-attestation#pcr-extend)).
> 2. One of the measured components differs from what the log claims, as the "configuration D" line shows, or the same components were measured in a different order, as the "other order" line shows. The log says what the platform claims happened; the PCR, signed by the TPM, says what was actually extended. A log that does not replay to the quoted value is rejected without deciding which line lies ([the event log and its replay](/measured-boot-and-remote-attestation#event-log)).
> 3. A quote signs the selected PCRs together with qualifying data the verifier supplied; a fresh nonce there proves the quote was made after the challenge and is no replay of an older, honest state ([the quote](/measured-boot-and-remote-attestation#quote)). DICE needs no TPM ([DICE](/measured-boot-and-remote-attestation#dice)): at reset an immutable layer combines the unique device secret with the measurement of the first mutable code through a one-way function to make the layer-0 compound device identifier, each layer derives the next identifier from its own and the measurement of the code it hands over to, and keys derived from the identifiers attest the chain; a changed layer 0 gives a different identifier, as the DICE line shows.

![Three boxes in a row labelled extend, each taking the previous PCR value and one digest and producing the next value; the first starts from 32 zero bytes. Below the chain the event log lists the three digests, and a verifier recomputes the chain from the log and compares the result with the quoted PCR. A second row shows the same digests with the first two swapped producing a different final value.](figures/pcr-chain.svg)

*Figure 5. The extend chain and its replay. Order is part of the value.*

### Question 24. Advance the key manager {#key-ladder}

OpenTitan's key manager derives a creator root key, an owner intermediate key and an owner root key, one stage after another, and sideloads keys to the AES, KMAC and OTBN blocks. (a) What is mixed in at each stage, and why can the owner's kernel not compute the creator root key? (b) Why does a different ROM_EXT yield different owner keys, and why is that a feature? (c) What does sideloading buy, and what does the Disabled state do?

> [!SOLUTION] Show solution
>
> 1. Every advance runs a keyed hash, KMAC, with the current internal key as the key and the stage's inputs as data. The creator root key is derived from the OTP root key with the hash of the ROM image, a hardware revision secret, the life-cycle state, the device identifier and the binding value for the ROM_EXT; the owner intermediate key mixes the creator secret from flash with the binding for the first owner code; the owner root key mixes the owner root secret with the binding for the kernel. That is the key manager documentation's description; in the Earl Grey boot code that [the case study](/case-study-opentitan#key-manager) follows, the ROM only writes the first binding and the ROM_EXT performs the advances, binding its own measurement for the owner intermediate key and the BL0 measurement for the owner root key. The internal key is replaced by the output at each step, and a keyed hash cannot be inverted, so code running at the owner root stage holds no way back to the creator stage; the transitions are irreversible for the power cycle ([key ladders](/keys-in-hardware#key-ladder), [OpenTitan's stages](/secure-boot-and-chains-of-trust#opentitan), [the key manager in Earl Grey](/case-study-opentitan#key-manager)).
> 2. The ROM_EXT's binding enters the creator-stage derivation, so every later key depends on which ROM_EXT ran; the program's last ladder line shows a different owner root key for a different ROM_EXT. A kernel loaded under a modified boot chain therefore cannot decrypt data that the genuine chain sealed. That is measured boot enforced by key derivation rather than by a verifier.
> 3. Sideloading sends a derived key straight into the AES, KMAC or OTBN key registers, so software never holds the bytes and a software compromise cannot read them; software may clear a sideload slot, which re-randomises it ([sideloading keys](/keys-in-hardware#sideload)). Disabled is reached by advancing past the owner root key or by command: the internal key is re-randomised so no further derivation is possible, while the sideload slots stay usable; Invalid, entered on a life-cycle deactivation or a fault, wipes everything and is terminal.

<Quiz id="q7" />

## Debug ports and the root of trust {#debug-and-rot}

Three questions on the port that can undo every protection above, the states a chip passes through, and a whiteboard walk through a silicon root of trust.

### Question 25. Reach Shift-DR {#tap-path}

A JTAG test access port is in Test-Logic-Reset. (a) Which TMS sequence brings it to Shift-DR, and in how many TCK cycles? To Shift-IR? (b) Why does holding TMS high for five cycles reset the controller from any state? (c) A RISC-V debug module offers system bus access. What can a debugger reach through it, while the hart is running, and which protection does it bypass?

![The sixteen states of the JTAG TAP controller drawn as two columns, the data-register column and the instruction-register column, with Test-Logic-Reset and Run-Test/Idle at the top. The path Test-Logic-Reset, Run-Test/Idle, Select-DR-Scan, Capture-DR, Shift-DR is drawn as a thick line labelled with the TMS bits 0, 1, 0, 0.](figures/tap-path.svg)

*Figure 6. Four clocks from reset to Shift-DR. Every transition is decided by TMS alone.*

> [!SOLUTION] Show solution
>
> 1. TMS 0 moves from Test-Logic-Reset to Run-Test/Idle, 1 to Select-DR-Scan, 0 to Capture-DR and 0 to Shift-DR: the sequence 0100, four TCK cycles, as the program's TAP line shows. For Shift-IR the path goes through Select-IR-Scan: 01100, five cycles. Data then shifts in on TDI and out on TDO on every clock while TMS stays 0 ([JTAG and the TAP controller](/debug-ports-as-attack-surface#jtag)).
> 2. From any state, five consecutive 1s on TMS reach Test-Logic-Reset: the longest path is from Shift-DR or Shift-IR through the exit and update states to Select-DR-Scan and Select-IR-Scan, and the program confirms five from Shift-DR. The controller therefore needs no reset pin.
> 3. System bus access is a bus initiator inside the debug module: it uses physical addresses, reaches memory without involving any hart, and works while the hart runs ([the RISC-V debug architecture](/debug-ports-as-attack-surface#riscv-debug)). It does not pass through the hart, so the hart's PMP and address translation never see its accesses; only a bus-level filter or the debug module's own authentication stands between a connected debugger and every byte of RAM and every peripheral. That is why a debug port left open in production defeats a PMP-based TEE without a single software bug.

### Question 26. Shipping the debug port {#ship-debug}

A product manager wants the debug port kept usable in the field "for support". (a) What should the chip's life-cycle state machine look like, and how is a transition authorised on OpenTitan? (b) What does the RISC-V debug specification let a chip expose while the debug module is not authenticated, and how would you authenticate it? (c) Obermaier and Tatschner broke the firmware readout protection of an STM32F0 in three ways. Name them and say what each tells a designer.

> [!SOLUTION] Show solution
>
> 1. The states run from RAW through TEST_UNLOCKED and TEST_LOCKED, then DEV, PROD or PROD_END, with RMA for returns and SCRAP as the terminal state. Production states disable the debug features of the test states; an RMA state re-enables debugging after the device's secrets have been wiped, which is the right answer to "support". On OpenTitan a conditional transition needs a 128-bit token held in OTP, the counter of transition attempts is incremented before the token is checked and the total is limited to 24, and every attempt ends in an inert state until reset, so a guessing attack is bounded by construction ([life-cycle states](/debug-ports-as-attack-surface#life-cycle)).
> 2. While `authenticated` is clear the debug module must not interact with the rest of the platform; every register reads as zero except `authenticated`, `authbusy` and `version` in the status register, `dmactive` in the control register and the `authdata` register. The specification leaves the mechanism open: a challenge-response through `authdata`, with the chip presenting a challenge and the debugger returning a value computed with a per-device secret, is the usual design, and a chip that offers no way to authenticate a debugger should omit `authdata`. A fixed password is the weak form: Goodspeed's bootloader attacks showed that a byte-by-byte compare leaks through timing, so the compare must be constant-time and rate-limited ([debug authentication](/debug-ports-as-attack-surface#debug-auth)).
> 3. Cold-boot stepping: with the common low-protection configuration, which blocks flash but leaves SRAM readable, resetting the chip after a precisely timed run, dumping SRAM through the debug interface and repeating one step later extracted read-protected firmware from the program's intermediate values ([attacks on debug ports](/debug-ports-as-attack-surface#debug-attacks)). A downgrade: the protection level sits in two option bytes whose encoding maps 65534 of the 65536 values to level 1, so level 2 is one bit flip away from level 1; the authors induced that flip with UV-C light at 254 nm on the decapsulated chip and the debug port came back. The lesson is that the encoding of the strongest level must be far, in Hamming distance, from every weaker one, and that an erased or faulted value must decode to the strongest level. A race condition in the debug interface let read-protected flash be read directly through an iterative approach, which says that the lock must sit on the bus access path in hardware rather than in the debug logic's software-visible state. Each attack cost little equipment, which is the threat model a shipped device must assume.

### Question 27. Whiteboard: boot a silicon root of trust {#rot-design}

Walk through what OpenTitan does from reset until the owner's kernel runs, naming for each step the block that holds the state it depends on, and then explain what the alert handler does when a sensor reports a fault during that boot.

> [!SOLUTION] Show solution
>
> 1. The ROM, in mask ROM, starts in a state the life-cycle controller has decoded from OTP ([life cycle, OTP and the first check at reset](/case-study-opentitan#life-cycle-otp-rom)), after the ROM controller has hashed the ROM and, in DEV, PROD and PROD_END, the power manager has released the core only on a matching digest. It programs the enhanced PMP so that only ROM is executable and flash is readable but not executable until a check has passed; after verifying the ROM_EXT the ROM opens that one region for execution before jumping, which stops code planted anywhere else in flash from running even if a later check were skipped ([OpenTitan's chain](/secure-boot-and-chains-of-trust#opentitan)).
> 2. It reads the Silicon Creator's code-signing keys from an OTP partition with four ECDSA P-256 slots and four ML-DSA-87 slots, whose state partition marks each slot blank, provisioned or revoked, and accepts a key only if its type, test, dev or prod, matches the life-cycle state. It picks the ROM_EXT slot with the higher security version, then the higher version, verifies its ECDSA P-256 signature and, in every life-cycle state except the TEST_UNLOCKED ones and unless OTP disables that check, its ML-DSA-87 signature, and falls back to the other slot on failure. This follows the current documentation; the first manufactured Earl Grey, which [the case study](/case-study-opentitan#secure-boot) describes, used SPHINCS+ as its second scheme.
> 3. Before jumping, it advances the key manager to the creator root key, mixing in the ROM hash, the life-cycle state, the device identifier and the ROM_EXT binding, so the ROM_EXT receives keys bound to itself and can never derive the ROM's. The ROM_EXT locks the creator's regions against writes, makes only the BL0 region executable, verifies BL0 with the Silicon Owner's keys and the owner's minimum security version, advances the key manager again, and BL0 does the same for the kernel. As Question 24 notes, the Earl Grey boot code that [the case study](/case-study-opentitan#key-manager) follows divides the key-manager work differently: the ROM only writes the first binding, and the ROM_EXT performs the advances and binds its own measurement and then BL0's. At the end the chain has executed only code signed by the creator and then by the owner, and the kernel holds keys that exist only under this exact chain.
> 4. A sensor alert arrives at the alert handler through a differential, pinged channel. The handler assigns it to one of four classes, A to D, counts it in that class's accumulator and raises an interrupt; when the count passes the class's threshold, or software fails to clear the interrupt within the class's timeout, escalation begins and walks through up to four phases with programmable delays, each driving one of four escalation severities, which the chip wires to actions such as an NMI to the processor, lowering privilege, wiping the key manager's secrets and finally a reset. A ping timer, reseeded about every 500 thousand cycles, pings every alert sender and escalation receiver so that a cut wire is itself an alert, and a receiver that stops seeing pings escalates on its own ([the alert handler](/case-study-opentitan#alert-handler), which gives Earl Grey's wiring of the four severities). The interviewer's follow-up is where an attacker would aim: the fuses that hold the key states, the debug port that could halt the ROM between verify and jump, and the glitch that skips the branch, which the enhanced PMP, the life-cycle lock and the redundant checks answer in turn.

<Quiz id="q8" />

What the interviewer asks after the whiteboard is usually the same for every design in this part: suppose the attacker owns the DRAM. Enclaves without memory encryption, PMP monitors and TrustZone partitions all fail that test, SEV-SNP and TDX pass it until an alias or a cache trick reaches around the table, and the boot chain passes it only if it verifies a copy in memory the attacker cannot write. The next part of this course leaves the trusted-computing question for a while and asks what happens inside a trusted program when a pointer goes wrong, starting with [memory-safety errors at the machine level](/memory-safety-errors-on-riscv).

## Sources {#sources}

- Weiser et al., "TIMBER-V", NDSS 2019; Oliveira, Gomes and Pinto, "uTango", IEEE Access 2022; Noorman et al., "Sancus 2.0", ACM TOPS 2017; Bognar and Van Bulck, "openIPE", IEEE EuroS&P 2025; Bognar, Magnus, Piessens and Van Bulck, "Intellectual Property Exposure", USENIX Security 2024; Van Bulck, Piessens and Strackx, "Nemesis", ACM CCS 2018.
- Arm, *SMC Calling Convention* and *Power State Coordination Interface*; Arm, *CoreLink TZC-400 Technical Reference Manual*; Machiry et al., "BOOMERANG", NDSS 2017.
- Costan and Devadas, "Intel SGX Explained", IACR ePrint 2016/086; Intel SGX DCAP documentation; van Schaik, Kwong, Genkin and Yarom, "SGAxe", 2020; Xu, Cui and Peinado, "Controlled-Channel Attacks", IEEE S&P 2015; Shih, Lee, Kim and Peinado, "T-SGX", NDSS 2017; Van Bulck et al., "Telling Your Secrets without Page Faults", USENIX Security 2017.
- Lee et al., "Keystone", EuroSys 2020; Feng et al., "Scalable Memory Protection in the PENGLAI Enclave", OSDI 2021; Bahmani et al., "CURE", USENIX Security 2021; Louka et al., "Physical Memory Please", uASC 2026.
- AMD, *AMD64 Architecture Programmer's Manual* Volume 2 and the SEV-SNP white paper; Li et al., "CipherLeaks", USENIX Security 2021; Zhang et al., "CacheWarp", USENIX Security 2024; Intel, *TDX Module Base Architecture Specification*; Arm, *Arm Architecture Reference Manual Supplement* for the RME (the extension that adds realms and the root world).
- NIST SP 800-193; Espressif, ESP-IDF Secure Boot v2 and anti-rollback documentation for the ESP32-C6; TCG, *TPM 2.0 Library Part 1: Architecture*; TCG, *DICE Layering Architecture*; lowRISC, OpenTitan documentation (secure boot, key manager, life-cycle controller, alert handler); RISC-V Debug Specification 1.0; IEEE Std 1149.1; Obermaier and Tatschner, "Shedding too much Light on a Microcontroller's Firmware Protection", WOOT 2017.
