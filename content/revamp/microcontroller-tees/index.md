---
title: "TEEs for Microcontrollers: Sancus, TIMBER-V, uTango, ESP-TEE, MultiZone and openIPE"
slug: "microcontroller-tees"
date: "2026-12-23"
updated: "2026-12-23"
description: "A microcontroller has no MMU, little memory and one hardware rule to keep trusted code apart from the rest. This chapter compares six ways to write that rule: the program counter (Sancus, TI IPE and openIPE), memory tags (TIMBER-V), and a monitor in the most privileged mode with PMP or the SAU (MultiZone, ESP-TEE, uTango), with a worked ESP32-C6 memory map and a two-world TEE that runs on QEMU."
tags: [hardware-security, tee, microcontroller, risc-v, pmp, sancus, timber-v, esp-tee, utango, multizone, openipe, msp430]
series: "Hardware Security"
series_order: 44
teaches: [hws-sancus, hws-timber-v, hws-pmp-based-mcu-tee, hws-esp-tee, hws-openipe]
mentions: [hws-tee-requirements, hws-trustzone-m-states, hws-pmp-entry-budget]
prerequisites: [trusted-execution-environments-concepts]
merged_from: []
---

A trusted execution environment on an application processor can lean on an MMU, a hypervisor and megabytes of RAM. A microcontroller has two or three privilege modes, a few hundred kilobytes of SRAM, a short table of protected address ranges, and a budget that rules out anything large. A TEE for such a chip is a small trusted layer plus one hardware rule that keeps untrusted code away from trusted code and data; the designs differ mainly in the rule.

Six designs are compared here through one template. Sancus and the TI IPE feature behind openIPE let the program counter decide who may touch what; TIMBER-V stores two tag bits with every word of memory; MultiZone, ESP-TEE and uTango keep a small monitor in the most privileged mode and rewrite the protection table, PMP on RISC-V or the SAU on Armv8-M, to switch worlds. ESP-TEE on the ESP32-C6 is worked through with its real memory map, and a two-world TEE of the same shape runs on QEMU.

**Prerequisites:** [what a TEE must provide](/trusted-execution-environments-concepts), [TrustZone-M](/trustzone-m#states) for the Secure and Non-secure states that uTango builds on, and the PMP chapters for [the matching rules](/pmp-as-a-security-boundary) and [the entry budget](/pmp-in-practice-reconfiguration-and-limits#entry-budget).

## One template for six designs {#template}

Six questions, asked of every design, bring out the differences.

1. **Isolation rule.** Which hardware check separates trusted memory from the rest, and what information does it use: the privilege mode, the program counter, a tag stored with the data, or a table of address ranges?
2. **Entry and exit.** How does untrusted code call trusted code, where may it enter, and what is cleared on the way out?
3. **Attestation.** How does a remote party learn which code is running, and which key signs the answer?
4. **Interrupts.** Can trusted code be interrupted, and if so, who saves and clears the registers?
5. **Trusted computing base.** Which software must be correct for the isolation to hold: nothing, a boot ROM, a monitor, or a whole secure firmware?
6. **Known attacks.** What has been published against the design or its class, and what it cost to fix.

![A card with six labelled rows: isolation rule, entry and exit, attestation, interrupts, trusted computing base, known attacks. Below it, hanging from the card, four boxes headed program counter, tags, M-mode plus PMP, Secure state plus SAU, each naming the designs of this chapter: Sancus, TI IPE and openIPE; TIMBER-V; MultiZone and ESP-TEE; uTango.](figures/template.svg)

*Figure 1. The six questions asked of every design, and the four kinds of isolation rule the designs use.*

## Sancus: the program counter decides {#sancus}

Sancus 2.0, presented by Noorman and colleagues in ACM Transactions on Privacy and Security in 2017, extends the openMSP430, a 16-bit core with no privilege modes, so that memory access rights depend on which code is running rather than on which mode the core is in. A protected software module has a text section (code and constants) and a data section, and the hardware enforces three rules:

1. the data section can be accessed only while the program counter is inside the module's text section;
2. the text section can be entered only at one entry point;
3. the text section is never written, and can be read only from inside the module.

The second rule stops an attacker from jumping into the middle of a module and running a fragment of its code with the module's rights; the third stops untrusted code from reading constants or keys out of the text section. Multiple logical entry points are dispatched in software through the single physical one, with an identifier in a register.

![A memory strip with four regions: unprotected memory, the module's text section with its entry point marked at the left edge, the module's data section, and more unprotected memory. Two program-counter positions are shown. With the PC inside the text section, arrows to the data section and to the text section are marked allowed. With the PC outside, an arrow to the entry point is marked allowed, while arrows to the middle of the text section and to the data section are marked denied.](figures/sancus-pc.svg)

*Figure 2. Sancus access control. The same address is allowed or denied depending on where the program counter is.*

The rule is small enough to write down. With friendly addresses, the module's text section is 0x8000 to 0x83FF with the entry point at 0x8000, and its data section is 0x0400 to 0x05FF, below the text section.

```python id="sancus-rule"
MODULE = {"text": (0x8000, 0x8400), "entry": 0x8000, "data": (0x0400, 0x0600)}   # friendly MSP430-style addresses


def sancus_allows(pc, kind, addr, m=MODULE):
    """kind is 'r', 'w' or 'x'. The three rules of the Sancus memory access logic for one module."""
    inside = m["text"][0] <= pc < m["text"][1]
    if m["text"][0] <= addr < m["text"][1]:            # the text section: code and constants
        if kind == "x":
            return inside or addr == m["entry"]       # rule 2: enter only at the entry point
        return inside and kind == "r"                 # rule 3: never written, read only from inside
    if m["data"][0] <= addr < m["data"][1]:            # the data section
        return inside                                 # rule 1: only while the module's own code runs
    return True                                       # unprotected memory: no rule applies
```

A read of 0x0410 is allowed with the PC at 0x8010 and denied with the PC at 0x1000; a jump from 0x1000 to 0x8000 is allowed and a jump to 0x8010 is denied; even the module itself cannot write 0x8010, since text is read-only. The program's printout, shown after the TIMBER-V rule, lists these cases.

**Identity and keys.** A module's identity is the hash of its text section together with its layout, the start and end addresses of both sections. Keys form a hierarchy: the node key $K_N$ is fixed in the hardware when the chip is made, a software provider's key $K_{N,SP}$ is derived from it, and a module key $K_{N,SP,SM}$ is derived from that and the module's identity when the `protect` instruction loads the module. The hardware stores the module key and lets only that module use it, through instructions that compute a MAC or encrypt and decrypt. Remote attestation is a MAC over a nonce with the module key, which the provider can recompute from its own $K_{N,SP}$ and the expected identity; an `attest` instruction lets one module check another on the same node. All cryptography is symmetric, one sponge construction (SpongeWrap over spongent).

**Interrupts and the trusted computing base.** Sancus 2.0 makes modules uninterruptible, so no register content leaks to a handler. The trusted computing base is the hardware alone: no operating system or boot code is trusted, and the untrusted OS does the loading.

**Cost.** On an FPGA the unmodified openMSP430 runs at 51 MHz and Sancus at about 39 MHz for up to 8 modules, because the per-module comparators sit on the address path. The crypto unit needs about 90 cycles per input byte at the 128-bit security level, so attesting over a 16-byte nonce costs about $16 \times 90 = 1440$ cycles plus a fixed overhead.

**Known attacks.** In 2018, Van Bulck, Piessens and Strackx ([Nemesis](/interrupt-latency-side-channels), ACM CCS) showed that interrupt latency leaks the duration of the instruction executing when the interrupt arrives: on an interruptible Sancus prototype, a one-cycle difference revealed which branch of a password comparison ran. In 2022, Bognar, Van Bulck and Piessens (Mind the Gap, IEEE S&P) found attacks on the formally verified interruptible variant SancusV, from implementation errors to a DMA-based side channel. Both concern the interruptible extensions: question 4 of the template is where small TEEs are most often broken.

<Quiz id="q1" />

## TIMBER-V: two tag bits per word {#timber-v}

TIMBER-V, presented by Weiser and colleagues at NDSS 2019, isolates with tags rather than the program counter. Every 32-bit word of memory carries 2 extra bits, which encode four tags: N for normal, untrusted memory; TU for trusted user memory, the enclaves; TS for trusted supervisor memory, used by the trust manager; and TC for trusted callable, the words that may serve as entry points. A hardware tag engine checks the tag on every access against the mode of the running code. A small trust manager, TagRoot, runs in trusted supervisor mode; the untrusted operating system runs in normal supervisor mode and untrusted applications in normal user mode, so the trusted and untrusted worlds are horizontal neighbours at each privilege level.

![A grid with one row per mode (untrusted N-domains, TU-mode enclave, TS-mode TagRoot, M-mode) and one column per tag (N, TC, TU, TS). Each cell shows the allowed access letters: untrusted code may read, write and fetch N words and may only enter at a TC word; TU-mode may read and fetch TC words, use TU words fully and leave into N words, but may not touch TS words; TS-mode may use everything except fetching TU words; M-mode sees every tag. A line above says that two tag bits per 32-bit word encode the four tags.](figures/timber-tags.svg)

*Figure 3. TIMBER-V tags. The tag of the word and the mode of the running code together decide the access.*

The paper gives the policy as a table; r, w and x are read, write and fetch, e is entering a trusted domain by fetching a TC word, and l is leaving it by fetching an N word.

| Access from | N-tag | TC-tag | TU-tag | TS-tag |
|---|---|---|---|---|
| N-domains (untrusted OS and apps) | rwx | e | none | none |
| TU-mode (an enclave) | rwl | rx | rwx | none |
| TS-mode (TagRoot) | rwl | rwx | rw | rwx |
| M-mode | rwx | rwx | rwx | rwx |

Untrusted code may only enter trusted memory at a TC word, which plays the role of Sancus's entry point, except that a module may have many. An enclave may read and fetch TC words but may not write them, so it cannot forge entry points. TagRoot may not fetch TU words, so a malicious enclave cannot make the trust manager execute enclave code; the paper compares this with SMEP on x86. Domain switches happen by fetching a word with a different tag, with no software in between.

```python id="timber-rule"
# rows: who accesses; columns: the tag of the word; letters: r read, w write, x fetch, e enter, l leave
POLICY = {
    "N":  {"N": "rwx", "TC": "e",   "TU": "",    "TS": ""},
    "TU": {"N": "rwl", "TC": "rx",  "TU": "rwx", "TS": ""},
    "TS": {"N": "rwl", "TC": "rwx", "TU": "rw",  "TS": "rwx"},
    "M":  {"N": "rwx", "TC": "rwx", "TU": "rwx", "TS": "rwx"},
}


def timber_allows(mode, kind, tag):
    return kind in POLICY[mode][tag]


def tag_bytes(ram_bytes, tag_bits=2, word_bytes=4):
    words = ram_bytes // word_bytes
    return words * tag_bits // 8
```

<details><summary>Output of the models program</summary>

```text id="models-out"
Sancus checks (pc, access, address -> allowed):
  pc=0x8010 r 0x0410 -> True
  pc=0x1000 r 0x0410 -> False
  pc=0x1000 x 0x8000 -> True
  pc=0x1000 x 0x8010 -> False
  pc=0x8010 w 0x8010 -> False
  pc=0x1000 r 0x2000 -> True
TIMBER-V checks (mode, access, tag -> allowed):
  N  r TU -> False
  N  e TC -> True
  TU w TS -> False
  TS x TU -> False
  M  w TS -> True
tags for 64 KiB of RAM: 4096 bytes (6.25% of the RAM)
tags for 128 KiB of RAM: 8192 bytes (6.25% of the RAM)
ESP-TEE SRAM: TEE 0x4080_0000-0x4080_cfff (52 KiB), REE 0x4080_d000-0x4087_ffff (460 KiB)
  TEE DRAM holds the 3 KiB stack and the 1 KiB interrupt stack; 16 KiB stay for data and heap
  TOR entries for the REE: base 0x4080_d000, top 0x4088_0000 -> pmpaddr 0x1020_3400 and 0x1022_0000
  one NAPOT entry for all of HP SRAM: pmpaddr 0x1020_ffff
uTango: 215 cycles per 10 ms tick at 40 MHz = 215/400000 = 0.054% of the CPU, 5.38 us per switch
Sancus: 16 bytes at about 90 cycles per byte = about 1440 cycles
```

</details>

Tags alone do not separate one enclave from another, because every enclave's memory carries the same TU tag. For that TIMBER-V adds a memory protection unit, and an access succeeds only when the tag check and the MPU both allow it. Enclaves claim memory with checked store instructions that atomically test a word's tag and change it, so an enclave can take over N-tagged heap or stack words from the untrusted side and give them back, with heap and stack interleaved between domains at word granularity.

**Entry, attestation and interrupts.** TagRoot creates enclaves, measures them, and offers attestation and sealing as services; it is itself interruptible. On an interrupt in trusted code, TagRoot saves the context in an interrupt frame marked with an unforgeable TC-tagged header, so the untrusted OS cannot resume an enclave from a forged frame. The trusted computing base is TagRoot plus whatever M-mode code emulates missing hardware.

**Cost.** Two bits per 32-bit word is $2/32 = 6.25\%$ of the memory. For a chip with 64 KiB of RAM that is $16384$ words, $32768$ tag bits, $4096$ bytes of tag storage. In the authors' Spike simulator model, a simple core that checks tags in series pays 25.2% in run time on average, and a core with a tag cache that checks in parallel pays 2.6%. The paper states that TIMBER-V does not address software side channels.

<Quiz id="q2" />

## A monitor in the privileged mode: MultiZone and uTango {#pmp-monitor}

The third kind of rule needs no new hardware: a monitor in the most privileged mode owns the protection table and uses it to fence the less privileged mode into its region. On RISC-V that is M-mode, U-mode and the PMP table; on Armv8-M, the Secure and Non-secure states and the [SAU](/trustzone-m#attribution). A call into the TEE is a trap (`ecall` on RISC-V), and the monitor's trap handler is the only way in. The PMP rule from [the earlier chapter](/pmp-as-a-security-boundary) does the rest: an entry with L clear binds only S-mode and U-mode, M-mode ignores it, and an address that no entry matches is denied to U-mode, so the monitor's own memory needs no entry at all, which spares [a tight budget](/pmp-in-practice-reconfiguration-and-limits#entry-budget).

**MultiZone** (Hex Five) is the commercial example on RISC-V. Its runtime, about 4 KB of assembly, runs in M-mode and schedules up to 4 zones, each a U-mode program with up to 8 memory-mapped resources, such as a flash range, a RAM range or a peripheral. Switching zones means rewriting the PMP entries for the next zone's resources. Zones talk through messages passed by the runtime rather than shared memory, and the vendor reports a CPU overhead below 0.01%.

**uTango** (Oliveira, Gomes and Pinto, IEEE Access 2022) does the same on Armv8-M, where the table is the SAU. In the dual-world TrustZone-M model one Secure world holds all trusted firmware, and the authors measured the result: off-the-shelf builds of [Trusted Firmware-M](/trustzone-m#tfm) run to 33 K source lines on one board and 40 K on another. uTango keeps only a kernel in the Secure world and runs applications, RTOSes and trusted services alike in several *Non-Secure Virtual Worlds*, each a Non-secure program confined by the SAU and scheduled round-robin from the secure SysTick timer. On every switch the kernel reprograms all eight SAU regions of the Musca-B1 board, so the region count limits only how many resources one world may own; the bus-level filters (the memory and peripheral protection controllers) are set once at boot. Worlds exchange fixed 12-byte messages through registers, with no shared memory. The measured world switch is exactly 215 cycles, $5.4\ \mu s$ at the board's 40 MHz, and the whole kernel is 4300 bytes of binary (2677 source lines). At a 10 ms tick, one switch per tick costs $215 / 400000 = 0.054\%$ of the processor. The threat model covers compromised worlds, local or remote; physical and side-channel attacks are out of scope.

**Keystone** applies the same pattern on application-class RISC-V cores, with an enclave runtime in S-mode, and has [its own chapter](/riscv-enclaves-keystone-and-penglai#pmp-wall); ESP-TEE is the microcontroller version.

<Quiz id="q3" />

## ESP-TEE on the ESP32-C6: a worked memory map {#esp-tee}

ESP-TEE is Espressif's TEE for its RISC-V chips, shipped as source in ESP-IDF. On the ESP32-C6 the TEE runs in M-mode, the application (the [REE](/trusted-execution-environments-concepts#vocabulary), for rich execution environment) runs in U-mode under FreeRTOS, and three mechanisms enforce the split: the core's PMP with 16 entries at 4-byte granularity, Espressif's PMA unit, which attaches attributes such as read-execute or read-write to address ranges, and the APM, a filter on the bus that also sees the low-power core and the DMA engine, which never pass through the CPU's PMP (the [IOPMP chapter](/iopmp-protection-for-bus-initiators) treats that gap).

**The SRAM split.** The chip has 512 KB of HP SRAM from `0x4080_0000` to `0x4087_FFFF`. The TEE's linker script puts the TEE first: an instruction region of 32 KiB by default, then a data region of 20 KiB, so 52 KiB in all, and the REE gets the rest, 460 KiB from `0x4080_D000`. Inside the TEE's 20 KiB of data sit its 3 KiB stack and its 1 KiB interrupt stack, leaving 16 KiB for data and heap; both region sizes are build options.

![The 512 KB HP SRAM of the ESP32-C6 drawn as a vertical bar with the lowest address at the bottom. The lowest 32 KiB is the TEE instruction region, the next 20 KiB the TEE data region with its 3 KiB stack and 1 KiB interrupt stack marked, and the remaining 460 KiB above is the REE, split into REE instructions (read-execute) and REE data (read-write). Brackets on the right show the PMP entries: a TOR base at the REE start, a TOR entry ending the REE instruction region with R and X, a TOR entry ending at the top with R and W; the TEE region is labelled "no PMP entry: U-mode denied; PMA marks IRAM RX and DRAM RW".](figures/esp-map.svg)

*Figure 4. The default ESP-TEE SRAM layout on the ESP32-C6 and the PMP entries that describe the REE part. The TEE needs no entry of its own.*

**The PMP entries.** Neither 52 KiB nor 460 KiB is a power of two, so NAPOT entries will not do; the TEE uses [top-of-range (TOR) entries](/riscv-pmp#modes), which describe the range from the previous entry's address to their own. One entry at the REE's start with A set to off serves as the base, a second ends the REE's instruction region with R and X, and a third ends at the top of SRAM with R and W, so the REE's executable and writable memory are separate. The TEE's own 52 KiB is matched by no entry, so a U-mode access there is denied, and three PMA entries mark its instruction region read-execute and its data region read-write so that the TEE cannot execute its own data. The REE's flash is fenced the same way, with TOR entries behind the TEE's own code and read-only data at the start of the flash address space.

**Flash partitions.** The TEE's firmware lives in a flash partition of its own (`tee_0`, at least 192 KB), with further partitions for secure storage and for TEE over-the-air update data; the documentation's example table has the TEE at offset `0x10000` with 192 KB, then a 64 KB secure storage partition, then the 1 MB application. The PMP guards the cache and MMU registers through which flash is read, and the APM guards the SPI1 controller registers through which it is written. [Secure Boot](/secure-boot-and-chains-of-trust#esp32-c6) verifies the TEE image and Flash Encryption keeps its contents unreadable, but by default the REE can still *write* the secure-storage and OTA-data partitions through SPI1. A build option routes every SPI1 flash operation of the REE through TEE services instead, and the documentation measures the price on a 1 MB partition in 256-byte chunks. Reading takes 262.01 ms with the TEE disabled, 279.86 ms with the TEE enabled and 359.73 ms with SPI1 routed through it, so the option itself costs 28.5% and the TEE as a whole 37.3%; writing takes 3394.23 ms, 3415.64 ms and 3778.65 ms, so the option costs 10.6% and the whole 11.3%.

**A call from the REE to the TEE.** The REE calls `esp_tee_service_call(argc, ...)`: the first argument counts everything that follows it, the service identifier included, so a service that takes two values is called with a count of 3; the second is the service identifier, and up to eight more are the service's own arguments, each a 32-bit word; one 32-bit value comes back. The call executes `ecall`, which traps into the TEE's M-mode handler. The secure service dispatcher checks that the argument count is in range, that the identifier names a service, and that the count matches what the service declared, then loads the arguments into a0 to a7 and calls the handler. The dispatcher does not know which arguments are pointers, so each service checks its own: a helper accepts a buffer only when every byte of it lies in REE SRAM, low-power RAM or the REE's flash window, and a service that skipped that check would read or write TEE memory on the REE's behalf, the confused deputy of the [TrustZone-M chapter](/trustzone-m#pin). When the service returns, the dispatcher drops back to U-mode and the REE resumes after the call.

**Interrupts.** The TEE and the REE each have a vector table, one interrupt line is reserved for secure interrupts, and TEE interrupts have priority. Four cases follow. A TEE interrupt during TEE code and an REE interrupt during REE code are handled in place, in M-mode and U-mode respectively. A TEE interrupt during REE code traps to the TEE handler and returns to the REE. An REE interrupt during TEE code also traps to the TEE handler first, which jumps to the REE's U-mode handler and comes back to the TEE afterwards. That last case is where a careless design leaks: the REE handler runs while TEE registers hold partial results, so the TEE must save and clear them before the jump.

**Attestation.** An [attestation](/measured-boot-and-remote-attestation) service reports the signature status and firmware hashes of the running software. Secure Boot covers the second-stage bootloader, the TEE and the REE with one signing key, and the flash encryption key lives in eFuses that neither world can read.

<Quiz id="q4" />

## A two-world TEE on QEMU {#two-worlds}

The ESP-TEE shape is small enough to build. The program below runs on QEMU's 32-bit `virt` machine with no firmware: a TEE in M-mode sets up two PMP entries, drops into a REE in U-mode, and from then on runs only when the REE traps. An `ecall` is a service call; any other trap is a fault, which the TEE reports and skips so the run continues. The layout uses friendly addresses: the TEE's code, data and stack in the first 64 KiB of RAM, the REE in 64 KiB at `0x8010_0000`, and a 4 KiB shared buffer at `0x8020_0000`. The UART that prints is at `0x1000_0000`, and only the TEE may touch it.

```c id="tee-setup"
static unsigned napot(unsigned base, unsigned size) {
    return (base >> 2) | ((size >> 3) - 1);
}

static void setup_pmp(void) {
    unsigned a0 = napot(REE_BASE, REE_SIZE), a1 = napot(SHARED, SHARED_SZ);
    csrw(pmpaddr0, a0); csrw(pmpaddr1, a1);
    /* entry 0 NAPOT RWX, entry 1 NAPOT RW, L = 0 on both */
    csrw(pmpcfg0, 0x1f | 0x1b << 8);
```

Both entries have L clear, so they bind only U-mode; the TEE region and the UART have no entry at all. The dispatcher follows the ESP-TEE register convention, a0 the count, a1 the service identifier, a2 onwards the arguments and a0 the result on the way back, except that the toy's count leaves the identifier out, so the add service, which takes two values, is called with a count of 2. The `puts` service is the one handed a pointer; add, count and exit are three more branches of the same dispatcher, in the full program.

```c id="dispatcher"
/* every pointer from the REE: [p, p + n) must lie in REE memory */
static int in_ree(unsigned p, unsigned n) {
    return (p - REE_BASE < REE_SIZE && n <= REE_SIZE - (p - REE_BASE))
        || (p - SHARED < SHARED_SZ && n <= SHARED_SZ - (p - SHARED));
}

    /* the puts service: a2 is a pointer the REE chose */
    if (id == SVC_PUTS && argc == 1) {
        if (!in_ree(f->a2, 1)) {
            puts_("refused: pointer "); hex(f->a2);
            puts_(" is not REE memory\n");
            return (unsigned)-1;
        }
        puts_("service puts: ");
        for (const char *p = (const char *)f->a2;
             in_ree((unsigned)p, 1) && *p; p++)
            *UART = (unsigned char)*p;
        puts_("\n");
        return 0;
    }
```

The `puts` service prints only while every byte lies in REE memory, so a string that runs off the end of the REE region cannot make the TEE read its own memory. The REE tries eight things in turn: a plain call, a string of its own, a pointer into TEE memory, a service that does not exist, a direct load from TEE memory, a direct store to the UART, a jump into TEE code, and two calls to a service that keeps state in the TEE.

```c id="ree-main"
REE_TEXT void ree_main(void) {
    unsigned sum = tee_call(2, SVC_ADD, 2, 3);      /* 1: plain call */
    tee_call(1, SVC_PUTS, (unsigned)ree_msg, 0);    /* 2: pointer into REE */
    tee_call(1, SVC_PUTS, TEE_BASE + 0x1000, 0);    /* 3: pointer into TEE */
    tee_call(0, 7, 0, 0);                           /* 4: no such service */
    /* 5: read TEE memory directly */
    unsigned x = *(volatile unsigned *)(TEE_BASE + 0x1000);
    *(volatile unsigned char *)UART = 'x';          /* 6: write the UART */
    ((void (*)(void))TEE_BASE)();                   /* 7: jump into TEE code */
    tee_call(0, SVC_COUNT, 0, 0);                   /* 8: TEE keeps state */
    tee_call(0, SVC_COUNT, 0, 0);
    tee_call(0, SVC_EXIT, sum + x, 0);
    for (;;) ;
}
```

```text id="two-worlds-out"
TEE: entry 0 = REE 64 KiB at 0x8010_0000, RWX, pmpaddr 0x2004_1fff
TEE: entry 1 = shared 4 KiB at 0x8020_0000, RW, pmpaddr 0x2008_01ff
TEE: no entry covers the TEE or the UART, so U-mode is denied there
TEE: entering the REE in U-mode
service add(2, 3) = 5
service puts: hello from U-mode
refused: pointer 0x8000_1000 is not REE memory
refused: no service 7
REE fault: load access fault (mcause 5) at 0x8000_1000
REE fault: store access fault (mcause 7) at 0x1000_0000
REE fault: instruction access fault (mcause 1) at 0x8000_0000
service count = 1
service count = 2
TEE: REE asked to stop
```

![Left, the REE in U-mode; right, the TEE in M-mode with a trap stub, a dispatcher that checks argc, the id and that pointers lie in REE memory, and a service that returns by mret with the result in a0. A second, dashed path shows a direct load of TEE memory refused by the PMP because no entry matches, raising a load access fault with cause 5, which the handler reports before skipping the instruction and returning by mret.](figures/two-worlds.svg)

*Figure 5. The two paths from the REE into the TEE: a service call through the dispatcher, and a fault through the same trap handler.*

The three faults carry the three cause codes the PMP can raise for U-mode: 5 for a load, 7 for a store and 1 for an instruction fetch, each with the offending address in `mtval`. The pointer into TEE memory never faults, because the TEE could have read it; the `puts` service refused it, the software half of isolation that no PMP entry provides. The REE's own string is accepted because the REE's code, constants and stack are linked into its own region; a string literal left in the TEE's read-only data would have been refused the same way.

<details><summary>Full program</summary>

```c title="tee.c"
/* A two-world TEE on QEMU's virt machine. The TEE runs in M-mode, sets two
   PMP entries so that U-mode may use only the REE region and a shared buffer,
   drops into the REE, and from then on runs only when the REE traps: an ecall
   is a service call through the dispatcher, anything else is a fault that
   gets reported. */
#define UART      ((volatile unsigned char *)0x10000000)
#define TEE_BASE  0x80000000u
#define REE_BASE  0x80100000u
#define REE_SIZE  0x10000u
#define SHARED    0x80200000u
#define SHARED_SZ 0x1000u
#define csrr(r) ({ unsigned v_; asm volatile("csrr %0, " #r : "=r"(v_)); v_; })
#define csrw(r, v) asm volatile("csrw " #r ", %0" : : "r"((unsigned)(v)))

enum { SVC_ADD = 0, SVC_PUTS = 1, SVC_COUNT = 2, SVC_EXIT = 3 };
struct frame {
    unsigned ra, t0, t1, t2, a0, a1, a2, a3, a4, a5, a6, a7, t3, t4, t5, t6;
};
extern void enter_ree(unsigned entry, unsigned stack);
extern void pass(void);
extern void ree_main(void);
extern unsigned _ree_stack_top[];
static unsigned counter;             /* TEE state the REE can only ask about */

static void puts_(const char *s) { while (*s) *UART = (unsigned char)*s++; }
static void hex(unsigned v) {        /* 0x1234_5678: underscore after four digits */
    puts_("0x");
    for (int i = 28; i >= 0; i -= 4) {
        *UART = (unsigned char)"0123456789abcdef"[(v >> i) & 15];
        if (i == 16) *UART = '_';
    }
}
static void dec(unsigned v) {
    char b[10]; int n = 0;
    do b[n++] = (char)('0' + v % 10); while (v /= 10);
    while (n) *UART = (unsigned char)b[--n];
}

static unsigned napot(unsigned base, unsigned size) {
    return (base >> 2) | ((size >> 3) - 1);
}

static void setup_pmp(void) {
    unsigned a0 = napot(REE_BASE, REE_SIZE), a1 = napot(SHARED, SHARED_SZ);
    csrw(pmpaddr0, a0); csrw(pmpaddr1, a1);
    /* entry 0 NAPOT RWX, entry 1 NAPOT RW, L = 0 on both */
    csrw(pmpcfg0, 0x1f | 0x1b << 8);
    puts_("TEE: entry 0 = REE 64 KiB at "); hex(REE_BASE);
    puts_(", RWX, pmpaddr "); hex(csrr(pmpaddr0)); puts_("\n");
    puts_("TEE: entry 1 = shared 4 KiB at "); hex(SHARED);
    puts_(", RW, pmpaddr "); hex(csrr(pmpaddr1)); puts_("\n");
    puts_("TEE: no entry covers the TEE or the UART, so U-mode is denied there\n");
}

/* every pointer from the REE: [p, p + n) must lie in REE memory */
static int in_ree(unsigned p, unsigned n) {
    return (p - REE_BASE < REE_SIZE && n <= REE_SIZE - (p - REE_BASE))
        || (p - SHARED < SHARED_SZ && n <= SHARED_SZ - (p - SHARED));
}

static unsigned dispatch(struct frame *f) {
    unsigned argc = f->a0, id = f->a1;  /* a0 = argument count, a1 = service */
    if (id == SVC_ADD && argc == 2) {
        puts_("service add("); dec(f->a2); puts_(", "); dec(f->a3);
        puts_(") = "); dec(f->a2 + f->a3); puts_("\n");
        return f->a2 + f->a3;
    }
    /* the puts service: a2 is a pointer the REE chose */
    if (id == SVC_PUTS && argc == 1) {
        if (!in_ree(f->a2, 1)) {
            puts_("refused: pointer "); hex(f->a2);
            puts_(" is not REE memory\n");
            return (unsigned)-1;
        }
        puts_("service puts: ");
        for (const char *p = (const char *)f->a2;
             in_ree((unsigned)p, 1) && *p; p++)
            *UART = (unsigned char)*p;
        puts_("\n");
        return 0;
    }
    if (id == SVC_COUNT && argc == 0) {
        puts_("service count = "); dec(++counter); puts_("\n");
        return counter;
    }
    if (id == SVC_EXIT) { puts_("TEE: REE asked to stop\n"); pass(); }
    puts_("refused: no service "); dec(id); puts_("\n");
    return (unsigned)-1;
}

static const char *cause_name(unsigned c) {
    return c == 1 ? "instruction access fault"
         : c == 5 ? "load access fault"
         : c == 7 ? "store access fault" : "other trap";
}

void tee_trap(struct frame *f) {
    unsigned cause = csrr(mcause), epc = csrr(mepc);
    if (cause == 8) {                    /* ecall from U-mode: a service call */
        f->a0 = dispatch(f); csrw(mepc, epc + 4); return;
    }
    puts_("REE fault: "); puts_(cause_name(cause));
    puts_(" (mcause "); dec(cause); puts_(") at "); hex(csrr(mtval)); puts_("\n");
    if (cause == 1) csrw(mepc, f->ra);  /* a bad jump: back to the REE's caller */
    else csrw(mepc, epc + 4);           /* a bad load or store: skip 4 bytes */
}

int main(void) {
    setup_pmp();
    puts_("TEE: entering the REE in U-mode\n");
    enter_ree((unsigned)ree_main, (unsigned)_ree_stack_top);
    return 0;
}
```

```c title="ree.c"
/* The REE: runs in U-mode inside its own 64 KiB region.
   It may only reach the TEE through ecall. */
#define REE_TEXT __attribute__((section(".ree.text"), noinline))
#define TEE_BASE  0x80000000u
#define UART      0x10000000u
enum { SVC_ADD = 0, SVC_PUTS = 1, SVC_COUNT = 2, SVC_EXIT = 3 };

static const char ree_msg[] __attribute__((section(".ree.rodata"))) =
    "hello from U-mode";

static inline unsigned tee_call(unsigned argc, unsigned id,
                                unsigned x, unsigned y) {
    register unsigned a0 asm("a0") = argc, a1 asm("a1") = id;
    register unsigned a2 asm("a2") = x, a3 asm("a3") = y;
    asm volatile("ecall" : "+r"(a0) : "r"(a1), "r"(a2), "r"(a3) : "memory");
    return a0;                           /* the service's return value */
}

REE_TEXT void ree_main(void) {
    unsigned sum = tee_call(2, SVC_ADD, 2, 3);      /* 1: plain call */
    tee_call(1, SVC_PUTS, (unsigned)ree_msg, 0);    /* 2: pointer into REE */
    tee_call(1, SVC_PUTS, TEE_BASE + 0x1000, 0);    /* 3: pointer into TEE */
    tee_call(0, 7, 0, 0);                           /* 4: no such service */
    /* 5: read TEE memory directly */
    unsigned x = *(volatile unsigned *)(TEE_BASE + 0x1000);
    *(volatile unsigned char *)UART = 'x';          /* 6: write the UART */
    ((void (*)(void))TEE_BASE)();                   /* 7: jump into TEE code */
    tee_call(0, SVC_COUNT, 0, 0);                   /* 8: TEE keeps state */
    tee_call(0, SVC_COUNT, 0, 0);
    tee_call(0, SVC_EXIT, sum + x, 0);
    for (;;) ;
}
```

```asm title="start.S"
# Reset, the drop into U-mode and the trap stub (RV32, no C extension, so a faulting load or store is 4 bytes)
        .section .text.init
        .globl _start
_start:
        la   sp, _stack_top
        la   t0, trap_entry
        csrw mtvec, t0
        call main
        j    pass                     # power QEMU off (main never returns in this program)

# enter_ree(a0 = entry, a1 = REE stack top): never returns; the TEE lives on in its trap handler
        .globl enter_ree
enter_ree:
        csrw mepc, a0
        li   t0, 0x1800
        csrc mstatus, t0              # MPP = U
        la   t0, _stack_top
        csrw mscratch, t0             # the stack the trap stub switches to
        mv   sp, a1
        mret

        .align 4
trap_entry:                           # every trap from U-mode lands here, in M-mode
        csrrw sp, mscratch, sp        # sp = TEE stack, mscratch = the REE's sp
        addi sp, sp, -64
        sw   ra, 0(sp)
        sw   t0, 4(sp)
        sw   t1, 8(sp)
        sw   t2, 12(sp)
        sw   a0, 16(sp)
        sw   a1, 20(sp)
        sw   a2, 24(sp)
        sw   a3, 28(sp)
        sw   a4, 32(sp)
        sw   a5, 36(sp)
        sw   a6, 40(sp)
        sw   a7, 44(sp)
        sw   t3, 48(sp)
        sw   t4, 52(sp)
        sw   t5, 56(sp)
        sw   t6, 60(sp)
        mv   a0, sp
        call tee_trap                 # C: dispatch a service call or report a fault
        lw   ra, 0(sp)
        lw   t0, 4(sp)
        lw   t1, 8(sp)
        lw   t2, 12(sp)
        lw   a0, 16(sp)
        lw   a1, 20(sp)
        lw   a2, 24(sp)
        lw   a3, 28(sp)
        lw   a4, 32(sp)
        lw   a5, 36(sp)
        lw   a6, 40(sp)
        lw   a7, 44(sp)
        lw   t3, 48(sp)
        lw   t4, 52(sp)
        lw   t5, 56(sp)
        lw   t6, 60(sp)
        addi sp, sp, 64
        csrrw sp, mscratch, sp        # back to the REE's sp
        mret

        .include "exit.S"
```

</details>

What the toy leaves out is instructive. It has no interrupts at all, so ESP-TEE's fourth case never arises. It gives the REE one RWX region where ESP-TEE gives it separate RX and RW regions. It has no attestation, no sealed storage and no bus-level filter, so a [DMA engine](/dma-attacks-and-iommus) could read the TEE's SRAM. And its 14 free PMP entries would go quickly: ESP-TEE's configuration uses all 16.

<Quiz id="q5" />

## openIPE: a program-counter TEE made open and interruptible {#openipe}

Texas Instruments' MSP430 microcontrollers with FRAM have shipped a Sancus-like feature since 2014 under the name Intellectual Property Encapsulation, or IPE. One region of memory, whose bounds sit in two registers at a granularity of 1 kB, can be read or written only by code executing inside it, and the same program-counter rule applies to the DMA controller and the JTAG debugger. An illegal read returns the constant `0x3FFF` instead of faulting. An immutable bootcode sets the region up at every reset from an 8-byte configuration structure, normally stored inside the IPE region itself; if IPE is enabled and the structure is invalid, which could mean tampering, the bootcode mass-erases the persistent memory.

IPE is closed. In 2024, Bognar, Magnus, Piessens and Van Bulck (USENIX Security) found a gap in the hardware rule that they named *controlled call corruption*: untrusted code could point the stack pointer into the IPE region and execute a `call`, whose implicit push of the return address was written into protected memory. Register contents also leaked on interrupts, since the hardware clears nothing, and the single entry point that Sancus enforces in hardware is left to software convention on IPE. The authors proposed hardware fixes and a software framework that uses the MPU as a stopgap.

**openIPE** (Bognar and Van Bulck, IEEE EuroS&P 2025) re-implements the IPE specification on the openMSP430 core, the same core Sancus extends, and makes it extensible. The memory backbone enforces the access rules below, where "IPE entry" is the designated entry region; the fixes from the 2024 paper are built in; and the proprietary bootcode is replaced by a firmware layer, a small program in its own protected region that runs at reset to configure the IPE registers and may take on other trusted tasks. A symbolic-execution validator checks the firmware and example IPE programs for interface sanitisation bugs; it found a register-leak bug in the 2024 software framework.

| Access from | Untrusted | Firmware | IPE | IPE entry |
|---|---|---|---|---|
| Untrusted code | rwx | r | none | x |
| Firmware | rwx | rwx | rwx | rwx |
| IPE code (with entry) | rwx | r | rwx | rwx |
| DMA | rw | r | none | none |
| Debug unit | rw | r | none | none |

On an FPGA the framework is cheap: the baseline openMSP430 uses 2,311 look-up tables and 1,110 flip-flops, openIPE 2,582 and 1,191, which is 11.7% more logic and 7.3% more flip-flops.

**Secure interrupts.** The paper's case study is the fourth question of the template. An interrupt during IPE code has two dangers: an untrusted handler sees or corrupts the registers, and the latency with which the interrupt is taken reveals how long the interrupted instruction took, the Nemesis channel. The authors implement and measure four answers on openIPE. Disabling interrupts in software costs 8 bytes and 6 cycles but forbids secure scheduling and is error-prone; disabling them in hardware during IPE execution is free but equally restrictive. SW-IRQ, a scheme from earlier work, saves and clears registers in software stubs for 15 extra look-up tables and 282 bytes and 198 cycles of software, and leaves the latency channel open. Their own FW-IRQ routes every interrupt through the firmware layer, which keeps a split vector table, decides whether a context switch is needed, saves and clears the registers, and pads the interrupt latency to a constant computed from the timer, as SancusV did in hardware. It costs 674 bytes and 417 cycles per interrupt against the 6 cycles of an unprotected switch, but the latency is deterministic, which a real-time design can budget. The trusted computing base is the hardware plus the firmware layer; the threat model admits all untrusted software, the DMA controller and the debug unit, and excludes physical attacks on the memory.

<Quiz id="q6" />

## Comparing the six {#comparison}

| Design | Rule | Hardware change | Trusted software | Interruptible trusted code |
|---|---|---|---|---|
| Sancus 2.0 | program counter | comparators per module, crypto unit | none | no (yes in SancusV, with padding) |
| TI IPE / openIPE | program counter | IPE logic on the memory backbone | bootcode / firmware layer | yes, FW-IRQ pads latency |
| TIMBER-V | tags and an MPU | tag memory, tag engine, checked instructions | TagRoot | yes, frames with unforgeable headers |
| MultiZone | M-mode and PMP | none | runtime in assembly | yes, the runtime handles them |
| ESP-TEE | M-mode, PMP, PMA, APM | APM filter | TEE firmware | yes, four cases |
| uTango | Secure state and SAU | none beyond Armv8-M | kernel | yes, Secure SysTick drives switches |

The rule decides the granularity: program-counter and tag designs protect a module or even a word, while PMP and SAU designs protect a world and need the monitor to multiplex worlds in time. The designs with no trusted software, Sancus and IPE, are also the ones where interrupts were hardest, because there is no monitor to save and clear state; every design that supports interrupts pays for it in a monitor or in padding. And nothing in the table by itself stops a bus master: Sancus and openIPE extend the rule to DMA and the debugger, ESP-TEE adds the APM, uTango relies on the memory protection controllers, and TIMBER-V's authors note that tags could be extended to peripherals.

> [!DEEPER] Going deeper
>
> A fifth kind of rule puts a security level into the core itself. muTEE, described by Cilardo, García-Rodríguez, Merlos Espín and Nardone in the journal Internet of Things in 2026, modifies the CV32E40S core so that it carries a secure-level flag, Secure or Non-Secure, beside the privilege mode. Two new instructions enter and leave the secure level, the core boots at the secure level, and the PMP check takes the level into account, so a region can be reserved for secure-level code whatever the privilege mode. A ROM holds the root of trust for measurement and the identity keys, and a first-stage bootloader in that ROM authenticates and measures the secure monitor before it runs. Two choices set the design apart from the enclave systems above: all of its cryptography is symmetric, and there is a single secure domain shared by the trusted services instead of many mutually distrusting enclaves, a simplification the authors made so that the platform can meet the industrial security standard IEC 62443-4-2, whose requirements they map one by one. In the template's terms the rule is a mode bit, as in TrustZone-M, the trusted software is the ROM bootloader and the monitor, and the hardware change is the core and its PMP.

Later parts return to the attacks on these designs. [Interrupt-latency](/interrupt-latency-side-channels) and [single-stepping channels](/single-stepping-enclaves-and-mcus) (Nemesis on Sancus; M-Step on TrustZone-M, by Rodrigues, Bognar, Pinto and Van Bulck at USENIX Security 2026) belong to the interrupt-channel part. [Fault injection against PMP-based monitors](/faults-against-pmp-and-isolation) comes later: Nashimoto, Suzuki, Ueno and Homma (TCHES 2022) skipped the instructions that rewrite PMP entries on a switch so that untrusted code kept its access, and multi-glitch attacks on TrustZone-M (Saß, Mitev and Sadeghi, USENIX Security 2023) defeated the glitch detectors meant to stop that. A monitor that writes the PMP on every switch, as MultiZone and Keystone do, offers more such targets than one that writes it once at boot, as ESP-TEE does.

<Quiz id="q7" />

## Exercise: a minimal PMP TEE {#exercise}

An interviewer describes a RISC-V microcontroller with 8 PMP entries, M-mode and U-mode, 256 KiB of SRAM at `0x2000_0000`, a UART at `0x1000_0000` and a DMA engine, and asks for the smallest TEE that keeps a 48 KiB trusted region at the start of SRAM private, lets the untrusted application use the rest with separate executable and writable parts, and lets the application print through the TEE. How many entries does it take, and what does the DMA engine do to the design?

> [!SOLUTION] Show solution
>
> 1. The trusted region needs no entry. Memory that no PMP entry matches is denied to U-mode and open to M-mode, so the 48 KiB at the start of SRAM is private as long as no entry covers it.
> 2. The application's 208 KiB is not a power of two, and neither is 48 KiB, so TOR entries are the natural choice: one base entry with A off at `0x2000_C000`, one TOR entry with R and X at the end of the application's code, and one TOR entry with R and W at `0x2004_0000`. That is 3 entries, which leaves 5 of the 8 free.
> 3. The UART needs no entry either: with no match, U-mode stores to it fault, and the application prints through an `ecall` service whose handler checks that the string lies inside the application's region.
> 4. The DMA engine never passes through the core's PMP. If the application can program it, it can copy the trusted 48 KiB out, so either the TEE keeps the DMA registers for itself (no entry covers them, and a DMA service copies on the application's behalf after checking both addresses) or the chip needs a bus-level filter such as an IOPMP or ESP-TEE's APM. Without one of the two, the TEE is not private.

## Sources {#sources}

- Noorman et al., "Sancus 2.0", ACM Transactions on Privacy and Security 20(3), 2017. Van Bulck, Piessens and Strackx, "Nemesis", ACM CCS 2018. Bognar, Van Bulck and Piessens, "Mind the Gap", IEEE S&P 2022.
- Weiser et al., "TIMBER-V", NDSS 2019. Oliveira, Gomes and Pinto, "uTango", IEEE Access 10, 2022. Hex Five, MultiZone Security SDK documentation.
- Espressif, ESP-TEE documentation and source for the ESP32-C6 in ESP-IDF; ESP32-C6 Technical Reference Manual.
- Bognar and Van Bulck, "openIPE", IEEE EuroS&P 2025. Bognar, Magnus, Piessens and Van Bulck, "Intellectual Property Exposure", USENIX Security 2024.
- Nashimoto et al., TCHES 2022(1); Saß, Mitev and Sadeghi, USENIX Security 2023; Rodrigues et al., "M-Step", USENIX Security 2026.
- Cilardo et al., "μTEE", Internet of Things 36, 2026.
