---
title: "Intel SGX I: Enclaves, the EPC, the EPCM and Measurement"
slug: "intel-sgx-enclaves-and-measurement"
date: "2026-12-23"
updated: "2026-12-23"
description: "How an Intel SGX enclave lives inside an ordinary process while the operating system stays untrusted: the Enclave Page Cache and its map, the access check that runs after every page walk, the instructions that create, measure, enter, interrupt and evict an enclave, and MRENCLAVE as a SHA-256 over the build."
tags: [hardware-security, sgx, enclaves, trusted-execution, epc, epcm, mrenclave, attestation, memory-isolation]
series: "Hardware Security"
series_order: 46
teaches: [hws-sgx-enclave-model, hws-epc-and-epcm, hws-enclave-lifecycle, hws-mrenclave-measurement, hws-enclave-entry-exit-aex, hws-sgx-paging]
mentions: [hws-tee-design-space, page-table-entry]
prerequisites: [trustzone-for-application-processors, virtual-memory]
merged_from: []
---

TrustZone splits a machine into [two worlds](/trustzone-for-application-processors#worlds) and trusts everything that runs in the Secure one, including a secure operating system. Intel SGX draws the boundary much more tightly. It trusts only the processor package and the code the application itself puts inside a small protected region, and it treats the operating system, the hypervisor, the firmware and every other process as potential attackers. The protected region is called an **enclave**, and this chapter explains how the hardware keeps one safe while the untrusted operating system still owns the page tables, schedules the threads and decides which enclave pages stay in memory.

SGX was introduced by McKeen and colleagues at Intel in 2013 (HASP workshop). Costan and Devadas wrote the most complete public analysis of it in 2016, and this chapter follows their reading of the architecture. The next chapter, [SGX II](/sgx-attestation-and-sealing), builds sealing and attestation on the measurement defined here.

**Prerequisites:** [the TEE design space](/trusted-execution-environments-concepts#enclaves) for where enclaves sit among the other isolation styles, and [page-table entries](/virtual-memory#pte) for the page walk that SGX extends.

## An enclave inside a process {#enclave-model}

An enclave is a contiguous range of a process's virtual address space whose pages are backed by protected physical memory. The range is called **ELRANGE**; it starts at the enclave's base address, its size is a power of two, and the base is aligned to the size, so a single mask tells the hardware whether an address falls inside it. Everything else in the process, the heap, the stack, the shared libraries and the code that called into the enclave, is **untrusted memory**, and the enclave can read and write it like any other part of the process. Code outside ELRANGE, however, cannot read or write enclave pages, and a byte of enclave code can only run from inside ELRANGE.

![A process's virtual address space drawn as a tall column with the stack at the top, shared libraries, the heap and the program code below, and a highlighted band labelled ELRANGE containing the enclave's TCS, code, data and SSA pages. Arrows map the ELRANGE pages to physical frames inside a region labelled EPC within the processor-reserved memory, and map the other pages to ordinary DRAM. A note says that enclave code may read and write the whole process, while nothing outside may touch the ELRANGE pages.](figures/enclave-in-process.svg)

*Figure 1. An enclave is a range of one process's address space. Its pages live in the EPC; the rest of the process stays in ordinary memory, and the enclave can still use it.*

Enclave code runs at ring 3, with the same privileges as the application that hosts it. It cannot issue system calls or take interrupts: instructions that would hand control to the operating system or expose the processor's configuration, among them `SYSCALL`, `INT`, `CPUID` and, on the first generation, `RDTSC`, raise an invalid-opcode fault inside an enclave. When enclave code needs the operating system it leaves the enclave, lets the untrusted host code make the call, and re-enters with the result. This gives the two directions of a typical SGX program their names: an **ECALL** enters the enclave to run one of its exported functions, and an **OCALL** leaves it temporarily to ask the host for a service such as a file read. The [TEE concepts chapter](/trusted-execution-environments-concepts#switch-cost) measured what each of these crossings costs.

The trusted computing base of an enclave is therefore the processor (silicon and microcode) plus the enclave's own code. The operating system, the hypervisor, the BIOS, device drivers, other processes and other enclaves are outside it. Two things are outside SGX's promises as well, as the [threat-model comparison](/trusted-execution-environments-concepts#threat-models) noted. It does not protect availability: the OS can refuse to schedule an enclave or destroy it at any time. And it does not hide what the hardware leaks through shared resources: caches, page faults and interrupts remain visible to the OS, which is why the attack chapters of this series return to enclaves so often.

## The EPC and the EPCM {#epc-epcm}

At boot the firmware reserves a range of physical memory for the processor, the **processor reserved memory** (PRM). Inside it lies the **Enclave Page Cache** (EPC), the pool of 4 KiB frames that hold enclave pages, and the metadata the hardware keeps about them. Memory accesses that resolve into the PRM from outside enclave mode are not faults; they hit an **abort page**: writes are dropped and reads return a value whose bits are all set to 1. So the OS can map an EPC frame into its own page tables and read it, and sees nothing.

On the first SGX processors (the Skylake client parts) the PRM was at most 128 MiB, of which about 93 MiB were usable as EPC; the rest held the hardware's metadata and the integrity tree of the memory encryption engine, and Intel's maximum before the third-generation Xeon Scalable processors was 256 MiB. The third-generation Xeon Scalable (Ice Lake) parts raised the limit to 512 GB per socket, 1 TB on a two-socket board, by dropping the integrity tree in favour of plain memory encryption. On client processors the story went the other way: Intel's datasheets for the desktop processors of the 11th generation list SGX under deprecated technologies, and the 12th-generation datasheets say it is no longer supported. Since then SGX has been a server feature.

The hardware needs to know, for every EPC frame, which enclave owns it, what the frame is for and where in that enclave's address space it is supposed to appear. That record is the **Enclave Page Cache Map** (EPCM), one entry per EPC frame, stored in the PRM where software cannot read or write it. Costan and Devadas list the fields:

| EPCM field | Meaning |
|:--|:--|
| VALID | 0 for a free frame |
| BLOCKED | the page is being evicted |
| R, W, X | what enclave code may do with the page |
| PT | page type: REG, SECS, TCS or VA |
| ENCLAVESECS | the enclave that owns the page, identified by its SECS |
| ADDRESS | the linear (virtual) address the page must be mapped at |

Two page types hold hardware structures. The **SECS** (SGX Enclave Control Structure) is one page per enclave holding its base address, size, attributes, the measurement being built and the identity of its signer; no software, including the enclave, can read it. A **TCS** (Thread Control Structure) is one page per enclave thread, described in the section on [entry and exit](#entry-exit-aex). **REG** pages hold the enclave's code and data, and **VA** pages store the version numbers used by [paging](#paging). The SSA pages in Figure 1 are ordinary REG pages set aside as a thread's **state save area**, where the hardware parks the registers when the thread is interrupted; the section on [entry and exit](#entry-exit-aex) shows how they are used.

### The check after the page walk {#epcm-check}

SGX adds nothing to the load and store units. The OS still builds the page tables, the page walker still translates a virtual address into a physical one, and the ordinary permission bits still apply. SGX adds its check at the end of the walk, just before the translation enters the TLB. Figure 2 follows it.

![A flowchart that starts at the end of a page walk. Outside enclave mode: if the physical address is in the PRM the translation is replaced by the abort page, otherwise it enters the TLB. Inside enclave mode: if the virtual address is outside ELRANGE, a PRM target becomes the abort page and any other target enters the TLB with execution disabled. If the virtual address is inside ELRANGE, the physical page must be in the EPC, the EPCM entry must be valid and not blocked, its type must be REG, its owner must be the current enclave and its recorded address must equal the virtual address; any failure is a page fault, and on success the EPCM R, W and X bits are combined with the page-table permissions.](figures/epcm-check.svg)

*Figure 2. The SGX access check runs after the page walk and before the TLB fill. A translation that fails any test inside ELRANGE raises a page fault.*

Outside enclave mode there is a single rule: a translation that lands in the PRM becomes the abort page. Inside enclave mode the hardware first asks whether the virtual address lies in ELRANGE. If it does not, the enclave is touching its host's untrusted memory, which is allowed for reads and writes, but the TLB entry is marked non-executable, so enclave code can only run from ELRANGE. If the address is inside ELRANGE, the physical frame must be in the EPC, and its EPCM entry must be valid, must not be blocked, must have type REG (SECS, TCS and VA pages are off limits to software), must name the current enclave as owner, and must record this very virtual address. Then the EPCM permission bits are combined with the page-table ones. Any failed test is a page fault, which the OS handles like any other.

The ADDRESS test is the one that matters most against a malicious OS. Without it, the OS could swap two enclave pages in the page tables, so that the enclave's call to a safe function lands in a dangerous one. With it, every EPC page can appear at exactly one virtual address in exactly one enclave. The program below models the check for a small EPC of eight frames owned by two enclaves, A and B. Enclave A's pages are mapped at linear pages 2000 to 2003 and B's at 3001; each access names the frame the OS chose to map, which is how the attacks enter the model.

```python id="epcm-core"
def check(who, lpage, frame, access):
    """who: 'OS' or an enclave name; access: 'r', 'w' or 'x'."""
    if who == "OS":                       # not in enclave mode
        return "abort page" if frame in PRM else "allowed"
    if lpage not in ELRANGE[who]:         # untrusted memory of the host
        return "abort page" if frame in PRM else "allowed (no execute)"
    if frame not in PRM:
        return "#PF: ELRANGE page outside the EPC"
    valid, blocked, ptype, owner, addr, r, w, x = EPCM[frame]
    if not valid:
        return "#PF: frame is free"
    if blocked:
        return "#PF: page is blocked"
    if ptype != "REG":
        return "#PF: not a regular page"
    if owner != {"A": SECS_A, "B": SECS_B}[who]:
        return "#PF: another enclave owns it"
    if addr != lpage:
        return "#PF: linear address mismatch"
    if not {"r": r, "w": w, "x": x}[access]:
        return "#PF: EPCM forbids " + access
    return "allowed"
```

<details><summary>Full program</summary>

```python id="epcm-full"
"""A model of the SGX access check that runs after the page walk.

Pages are numbered (4 KiB each). Physical frames 100-107 are the EPC; the
EPCM has one entry per frame. The page walk itself (linear page -> frame) is
the OS's business, so each access names the frame the OS chose.
"""
PRM = range(100, 108)            # physical frames inside the processor-reserved memory
SECS_A, SECS_B = 100, 104        # frame of each enclave's SECS
ELRANGE = {"A": range(2000, 2016), "B": range(3000, 3016)}   # linear pages

# frame: (valid, blocked, type, owner SECS, linear page, R, W, X)
EPCM = {
    100: (1, 0, "SECS", None,  None, 0, 0, 0),
    101: (1, 0, "TCS",  SECS_A, 2000, 0, 0, 0),
    102: (1, 0, "REG",  SECS_A, 2001, 1, 0, 1),   # code
    103: (1, 0, "REG",  SECS_A, 2002, 1, 1, 0),   # data
    104: (1, 0, "SECS", None,  None, 0, 0, 0),
    105: (1, 0, "REG",  SECS_B, 3001, 1, 1, 0),   # enclave B's data
    106: (1, 1, "REG",  SECS_A, 2003, 1, 1, 0),   # blocked for eviction
    107: (0, 0, None,   None,  None, 0, 0, 0),    # free
}


def check(who, lpage, frame, access):
    """who: 'OS' or an enclave name; access: 'r', 'w' or 'x'."""
    if who == "OS":                       # not in enclave mode
        return "abort page" if frame in PRM else "allowed"
    if lpage not in ELRANGE[who]:         # untrusted memory of the host
        return "abort page" if frame in PRM else "allowed (no execute)"
    if frame not in PRM:
        return "#PF: ELRANGE page outside the EPC"
    valid, blocked, ptype, owner, addr, r, w, x = EPCM[frame]
    if not valid:
        return "#PF: frame is free"
    if blocked:
        return "#PF: page is blocked"
    if ptype != "REG":
        return "#PF: not a regular page"
    if owner != {"A": SECS_A, "B": SECS_B}[who]:
        return "#PF: another enclave owns it"
    if addr != lpage:
        return "#PF: linear address mismatch"
    if not {"r": r, "w": w, "x": x}[access]:
        return "#PF: EPCM forbids " + access
    return "allowed"


ACCESSES = [
    ("A", 2002, 103, "r"),   # its own data page
    ("A", 2001, 102, "w"),   # write to its code page
    ("OS", 5000, 102, "r"),  # the OS maps enclave code and reads it
    ("A", 2002, 105, "r"),   # OS pointed A's data page at B's frame
    ("A", 2002, 102, "r"),   # OS pointed A's data page at A's code frame
    ("A", 2003, 106, "r"),   # a page being evicted
    ("A", 7000, 300, "r"),   # host memory outside the EPC
]
for who, lpage, frame, access in ACCESSES:
    print(f"{who:>2} {access} linear {lpage} -> frame {frame}: "
          f"{check(who, lpage, frame, access)}")
```

</details>

Seven accesses go through it: a normal read, a write to a code page, the OS reading enclave code through a mapping of its own, two remappings by the OS, a read of a page that is being evicted, and a read of ordinary host memory.

```text id="epcm-out" output-of="epcm_check"
 A r linear 2002 -> frame 103: allowed
 A w linear 2001 -> frame 102: #PF: EPCM forbids w
OS r linear 5000 -> frame 102: abort page
 A r linear 2002 -> frame 105: #PF: another enclave owns it
 A r linear 2002 -> frame 102: #PF: linear address mismatch
 A r linear 2003 -> frame 106: #PF: page is blocked
 A r linear 7000 -> frame 300: allowed (no execute)
```

The fifth line is the remapping attack: the OS pointed linear page 2002 at frame 102, which belongs to enclave A, holds valid code and would pass an ownership check. Only the recorded address catches it. The real EPCM has the same shape, and the real check runs in the page-miss handler, so a hit in the TLB costs nothing extra; that is also why the TLB must be flushed whenever a logical processor leaves an enclave, a point that [paging](#paging) depends on.

<Quiz id="q1" />

<Quiz id="q2" />

## The lifecycle: from ECREATE to EREMOVE {#lifecycle}

Enclaves are built by the untrusted OS, using privileged instructions that the hardware checks at every step. The instructions are the leaves of two x86 instructions: `ENCLS` for ring 0 (ECREATE, EADD and the rest) and `ENCLU` for ring 3 (EENTER, EEXIT, ERESUME and a few more). Figure 3 shows the states an enclave passes through.

![A state machine for an enclave. From "no enclave", ECREATE leads to "being built", where EADD and EEXTEND loop; EINIT leads to "initialised", where EENTER and EEXIT, AEX and ERESUME loop, and EBLOCK, ETRACK, EWB and ELDU move single pages out of and back into the EPC; EREMOVE on every page, the SECS last, returns to "no enclave". Side labels show that EADD and EEXTEND fail after EINIT and that EENTER fails before it.](figures/lifecycle.svg)

*Figure 3. The enclave lifecycle. Building and running are separated by EINIT: pages can be added only before it, and threads can enter only after it.*

**ECREATE** allocates an EPC page as the SECS and copies the enclave's parameters into it: base address, size, attributes and the size of each SSA frame. It checks that the size is a power of two and the base aligned to it, clears the INIT attribute, and starts the measurement with the first hash block. **EADD** takes a 4 KiB source page in ordinary memory and copies it into a free EPC frame, filling the EPCM entry from a small descriptor called SECINFO (page type REG or TCS, permissions R, W, X) and from the virtual address the loader asked for. The source page's contents are copied, but they are not yet part of the measurement. **EEXTEND** adds 256 bytes of an EPC page's contents to the measurement, so measuring a whole page takes 16 of them; the loader chooses which pages to measure. The SGX1 instructions can add pages only before initialisation, so the enclave's whole memory layout, including its heap and stacks, is laid out and committed at build time; the deeper box at the end of this section describes how SGX2 relaxes this.

**EINIT** closes the build. The loader hands it a **SIGSTRUCT**, a structure signed by the enclave author with a 3072-bit RSA key and public exponent 3; it carries the expected measurement, the attributes the enclave may run with, the author's product id and [security version number](/sgx-attestation-and-sealing#tcb). EINIT checks the signature, compares the finished measurement with the expected one, records the signer identity in the SECS, and sets the INIT attribute. From this moment EADD and EEXTEND fail on this enclave and EENTER starts working. On the first SGX processors EINIT also demanded a launch token issued by an Intel-signed launch enclave; later processors with flexible launch control let the OS choose which signing key the launch policy accepts.

**EREMOVE** frees an EPC page. It refuses while a thread is inside the enclave, and the SECS can only be removed after every other page of the enclave is gone.

> [!DEEPER] Going deeper: SGX2 and pages added at run time
>
> SGX2, the second version of the instruction set, lets the OS add a zero-filled page to a running enclave with EAUG, restrict a page's permissions with EMODPR, and change its type with EMODT, for example to turn a page into a TCS or to mark it for removal. Each of these changes sits in a pending or modified state in the EPCM until the enclave itself confirms it with EACCEPT (or EACCEPTCOPY, which also fills the page) from inside; the enclave can also widen permissions with EMODPE without the OS. The confirmation step is what keeps the OS from silently inserting or weakening a page: nothing becomes usable until code that is already measured and running agrees. Dynamic heaps and thread pools in the Intel SDK rely on it, and the [controlled-channel chapter](/attacks-on-enclaves-controlled-channels#defences) returns to EAUG because a lazily added page is also a lazily faulting one.

<Quiz id="q3" />

## MRENCLAVE: the measurement {#measurement}

Because the OS builds the enclave, nothing about the build can be taken on trust. SGX therefore records the build in a hash, and that hash is the identity the rest of SGX works with: the key it seals data under, the value a remote verifier compares with the one the author published. The hash is **MRENCLAVE**, a SHA-256 kept in the SECS. SHA-256 consumes 64-byte blocks and keeps a 32-byte running state, and each build instruction feeds it a fixed number of blocks:

- ECREATE feeds one block: the tag `ECREATE\0`, the SSA frame size, the enclave size, and zeros. The base address is left out on purpose, so the same enclave can be loaded at different addresses and still measure the same.
- EADD feeds one block: the tag `EADD\0\0\0\0`, the page's offset from the enclave base, and the first 48 bytes of SECINFO, which carry the page type and permissions. The page's contents are absent.
- EEXTEND feeds five blocks: a header with the tag `EEXTEND\0` and the offset of a 256-byte chunk, then the four 64-byte blocks of that chunk.
- EINIT runs the SHA-256 finalisation, and the SECS field becomes the final digest.

So a fully measured page costs $1 + 16 \times 5 = 81$ blocks, and the order of the instructions is part of the hash as much as their arguments are. Figure 4 draws the chain.

![A chain of SHA-256 blocks drawn in three rows. The first block is ECREATE with the tag, SSA frame size and size. Then, for each page, one EADD block with the offset and SECINFO, followed by sixteen EEXTEND groups of five blocks each: a header with the offset of the 256-byte chunk and four blocks of page content. The last arrow is EINIT, which finalises the hash into the 32-byte MRENCLAVE stored in the SECS. A caption inside notes that a page measured in full contributes 81 blocks.](figures/measurement-chain.svg)

*Figure 4. MRENCLAVE is a running SHA-256 over the build. Layout comes from EADD blocks, contents from EEXTEND blocks, and EINIT finalises the digest.*

The measured address is the offset within the enclave, so a loader that EADDs two pages at swapped addresses, or EEXTENDs them in the other order, produces a different MRENCLAVE even though the same bytes went in. Permissions are measured too: a data page EADDed as executable changes the hash. And the attributes in the SECS (debug mode, 64-bit mode, the XSAVE features the enclave may use) are deliberately not in it; they are covered by the signature and by attestation instead, so one measurement can serve an enclave whether or not a given processor extension is enabled. The DEBUG attribute shows why the signature and the attestation must cover them: a debug enclave can be read and written from ring 0 through the EDBGRD and EDBGWR instructions, so it keeps no secrets from the OS, and a verifier that looked at MRENCLAVE alone could not tell it from a production build of the same pages.

The program below builds a toy measurement for an enclave of 64 KiB whose first four pages are a TCS at offset 0x0000, a code page at 0x1000, a data page at 0x2000 and an SSA page at 0x3000. The loader measures the first three and leaves the SSA unmeasured, as real loaders do for pages whose contents are overwritten before use. The class follows the block layouts above; the fields are little-endian and the hash is Python's `hashlib.sha256`.

```python id="mrenclave-core"
class Measurement:
    def __init__(self, size, ssaframesize=1):
        self.h = hashlib.sha256()
        self.blocks = 0
        self.extend(b"ECREATE\0" + ssaframesize.to_bytes(4, "little")
                    + size.to_bytes(8, "little") + bytes(44))

    def extend(self, block):
        assert len(block) % 64 == 0
        self.h.update(block)
        self.blocks += len(block) // 64

    def eadd(self, offset, ptype, perms):
        self.extend(b"EADD\0\0\0\0" + offset.to_bytes(8, "little")
                    + secinfo(ptype, perms))

    def eextend(self, offset, data):             # one 256-byte chunk
        self.extend(b"EEXTEND\0" + offset.to_bytes(8, "little")
                    + bytes(48) + data)

    def add_page(self, offset, ptype, perms, content, measure=True):
        self.eadd(offset, ptype, perms)
        if measure:
            for i in range(0, PAGE, CHUNK):
                self.eextend(offset + i, content[i:i + CHUNK])

    def einit(self):
        return self.h.hexdigest()[:16]
```

<details><summary>Full program</summary>

```python id="mrenclave-full"
"""A toy MRENCLAVE: SHA-256 over the ECREATE, EADD and EEXTEND records.

The record layouts follow the architectural definitions: 64-byte blocks
tagged "ECREATE\0", "EADD\0\0\0\0" and "EEXTEND\0", little-endian fields,
and 256 bytes of page content per EEXTEND.
"""
import hashlib

PAGE, CHUNK = 4096, 256
PT_TCS, PT_REG = 1, 2
R, W, X = 1, 2, 4


def secinfo(ptype, perms):
    flags = perms | (ptype << 8)       # bits 2:0 R W X, bits 15:8 page type
    return flags.to_bytes(8, "little") + bytes(40)   # first 48 bytes


class Measurement:
    def __init__(self, size, ssaframesize=1):
        self.h = hashlib.sha256()
        self.blocks = 0
        self.extend(b"ECREATE\0" + ssaframesize.to_bytes(4, "little")
                    + size.to_bytes(8, "little") + bytes(44))

    def extend(self, block):
        assert len(block) % 64 == 0
        self.h.update(block)
        self.blocks += len(block) // 64

    def eadd(self, offset, ptype, perms):
        self.extend(b"EADD\0\0\0\0" + offset.to_bytes(8, "little")
                    + secinfo(ptype, perms))

    def eextend(self, offset, data):             # one 256-byte chunk
        self.extend(b"EEXTEND\0" + offset.to_bytes(8, "little")
                    + bytes(48) + data)

    def add_page(self, offset, ptype, perms, content, measure=True):
        self.eadd(offset, ptype, perms)
        if measure:
            for i in range(0, PAGE, CHUNK):
                self.eextend(offset + i, content[i:i + CHUNK])

    def einit(self):
        return self.h.hexdigest()[:16]


def build(code, data, ssa=bytes(PAGE), order=("tcs", "code", "data", "ssa")):
    tcs = (bytes(32) + (0x1000).to_bytes(8, "little")).ljust(PAGE, b"\0")   # OENTRY at byte 32
    pages = {"tcs": (0x0000, PT_TCS, 0, tcs, True),
             "code": (0x1000, PT_REG, R | X, code, True),
             "data": (0x2000, PT_REG, R | W, data, True),
             "ssa": (0x3000, PT_REG, R | W, ssa, False)}
    m = Measurement(size=0x10000)
    for name in order:
        m.add_page(*pages[name])
    return m


code = bytes([0x55, 0x48, 0x89, 0xe5, 0xc3]).ljust(PAGE, b"\x90")
data = b"enclave data".ljust(PAGE, b"\0")
m = build(code, data)
print("blocks hashed:", m.blocks)
print("MRENCLAVE          ", m.einit())
print("one code byte flip ", build(code[:4] + b"\xc9" + code[5:], data).einit())
print("one SSA byte flip  ", build(code, data, ssa=b"\x01" + bytes(PAGE - 1)).einit())
print("data before code   ", build(code, data, order=("tcs", "data", "code", "ssa")).einit())
```

</details>

The program prints the number of blocks hashed and the first 16 hex digits of four measurements: the reference build, the same build with one byte of code changed, the same build with one byte of the unmeasured SSA page changed, and the same pages added in a different order.

```text id="mrenclave-out" output-of="mrenclave"
blocks hashed: 245
MRENCLAVE           7f28518369e1eaa5
one code byte flip  81f73dba50923269
one SSA byte flip   7f28518369e1eaa5
data before code    80a296eedf2b7d30
```

The count checks out: one ECREATE block, three measured pages at 81 blocks each, and one EADD block for the unmeasured SSA page give $1 + 3 \times 81 + 1 = 245$. The third line is the lesson about what measurement covers. A page that the loader never EEXTENDs can hold anything, so an enclave's security rests on its author measuring every page whose contents matter, above all the TCS pages, since the TCS holds the entry point. A loader that skips a TCS could point the entry anywhere in the enclave.

**MRSIGNER.** EINIT also records a second identity: **MRSIGNER**, the SHA-256 of the RSA public key modulus from the SIGSTRUCT. MRENCLAVE identifies one exact build; MRSIGNER identifies everyone the same author signs, so a new version of an enclave keeps its MRSIGNER while its MRENCLAVE changes. The [next chapter](/sgx-attestation-and-sealing#egetkey) shows why sealing keys are usually bound to MRSIGNER and attestation to MRENCLAVE.

**Problem.** A loader builds an enclave with 12 pages: 1 TCS page, 5 code pages and 6 data pages. It measures the TCS and the code pages fully and leaves the data pages unmeasured. How many 64-byte blocks does SHA-256 process before EINIT finalises?

> [!SOLUTION] Show solution
>
> 1. ECREATE contributes 1 block.
> 2. Each measured page contributes 1 EADD block and 16 EEXTENDs of 5 blocks: $1 + 80 = 81$ blocks. There are $1 + 5 = 6$ measured pages, so $6 \times 81 = 486$ blocks.
> 3. Each unmeasured page contributes only its EADD block: 6 blocks.
> 4. In total,
>
>    $$
>    1 + 486 + 6 = 493
>    $$
>
>    blocks, that is $493 \times 64 = 31552$ bytes hashed. Changing any byte of the data pages would leave the result unchanged.

<Quiz id="q4" />

## Entering, leaving and being interrupted {#entry-exit-aex}

A thread enters an enclave through a TCS. The **TCS** holds the offset of the entry point (OENTRY), the offset of the thread's save area (OSSA), the number of save-area frames (NSSA), the index of the frame in use (CSSA), and the offsets the hardware loads into the FS and GS base registers for the enclave's thread-local storage. A TCS can be used by one logical processor at a time, so an enclave that wants four threads inside at once needs four TCS pages.

**EENTER** takes the TCS address in RBX and an **asynchronous exit pointer** (AEP) in RCX, switches the processor into enclave mode, and jumps to the entry point. It refuses if CSSA has reached NSSA, because the thread would have nowhere to save its state if it were interrupted. **EEXIT** takes a target address in RBX and jumps there in non-enclave mode. It leaves most registers as they are, so enclave code clears the registers that held secrets before executing it. The ECALL and OCALL pattern of the previous section is built from these two: an OCALL is an EEXIT to a host stub followed by an EENTER back into the same TCS.

Interrupts, page faults and other exceptions cannot be delivered into the enclave, since the handlers belong to the untrusted OS. Instead the processor performs an **asynchronous enclave exit** (AEX), drawn in Figure 5.

![A timeline in two lanes, enclave and host. The enclave runs until an interrupt arrives. The AEX step saves the general registers and the XSAVE state into the current SSA frame inside the EPC, increments CSSA in the TCS, loads synthetic values into the registers, and sets RIP to the AEP in the host. The OS handler runs in the host lane and returns to the AEP with IRET. The host stub executes ERESUME with the same TCS, which restores the registers from the SSA frame, decrements CSSA and continues the enclave where it stopped.](figures/aex-flow.svg)

*Figure 5. An asynchronous exit saves the enclave's state in its own SSA frame and hands the OS a scrubbed processor. ERESUME undoes it.*

The AEX saves the general registers and the extended state (XSAVE with the feature mask from the enclave's attributes) into the current **state save area** (SSA) frame, whose size the author fixed at ECREATE, and increments CSSA. The SSA is made of ordinary REG pages inside the enclave, so the OS cannot read or change the saved state. The hardware then loads synthetic values into the registers, restores the host's stack pointers, and sets the instruction pointer to the AEP, so the OS's exception handler sees a thread stopped at the AEP with no enclave secrets in sight. When the handler returns, the host stub at the AEP executes **ERESUME** with the same TCS; it restores the saved state, decrements CSSA and continues inside the enclave. If an exception should be handled by the enclave itself, for instance a division by zero in its own code, the host instead calls EENTER again: CSSA is now 1, so the new entry runs on the second SSA frame and can inspect the first. On processors that support it, an enclave can also ask, through its MISCSELECT attribute, for the faulting address and error code of a page fault or general-protection fault to be written into the SSA frame's MISC region, so that the in-enclave handler learns what the OS handler learned; [several defences](/attacks-on-enclaves-controlled-channels#defences) against page-fault channels are built on this.

Every AEX is visible to the OS as an interrupt returning to the AEP, and the OS controls when interrupts arrive. The SGX-Step framework of Van Bulck, Piessens and Strackx (2017, SysTEX workshop) uses a precisely timed APIC timer to force an AEX after every single enclave instruction, which turns the coarse per-page signals below into per-instruction ones; the chapter on [single-stepping](/single-stepping-enclaves-and-mcus) works through it and through the defences that detect too-frequent exits.

<Quiz id="q5" />

## Paging the EPC and what the OS learns from it {#paging}

The EPC is small compared with the memory enclaves may want, so the OS must be able to evict enclave pages to ordinary DRAM and bring them back, and it must be able to do so without being trusted. Three properties have to survive the trip: the contents stay confidential, they cannot be modified, and the OS cannot bring back an old copy of the page. Figure 6 shows the instructions that achieve this.

![Top, the EPC with a page marked blocked, a version array page with 512 slots and a free frame; below it, untrusted DRAM. EBLOCK marks the page, ETRACK starts counting the enclave's logical processors, inter-processor interrupts force an AEX on each so every TLB is flushed, and EWB encrypts the page with a fresh 8-byte version, writes the ciphertext and a MAC-protected PCMD record to the untrusted DRAM, stores the version in a VA slot and frees the frame. ELDU decrypts the DRAM copy into a free frame, checks the MAC against the version in the slot, clears the slot and restores the EPCM entry. Under both, the eviction sequence as five stacked steps.](figures/epc-paging.svg)

*Figure 6. Evicting an EPC page. The version stored in a VA slot is what prevents the OS from replaying an old copy.*

Eviction starts with **EBLOCK**, which sets the BLOCKED bit in the page's EPCM entry so that no new TLB entry for it can be created. The OS then executes **ETRACK** on the enclave's SECS, which starts counting the logical processors that were running the enclave, and sends each of them an inter-processor interrupt. The interrupt causes an AEX, and leaving the enclave flushes that processor's TLB, so the stale translation disappears. Only when every tracked processor has exited does **EWB** succeed: it encrypts the page and authenticates it with a fresh 8-byte **version** number, writes the ciphertext and the metadata into untrusted memory, stores the version in a slot of a **version array** (VA) page, and frees the frame. A VA page is an EPC page of type VA created by EPA; at 8 bytes per slot a 4 KiB page holds 512 versions, and VA pages can themselves be evicted into slots of other VA pages, forming a tree whose root stays in the EPC.

**ELDU** (or ELDB, which brings the page back already blocked) reverses the trip into a free frame: it decrypts, checks the authentication tag against the version in the named slot, and clears the slot. Because the slot is cleared, an old ciphertext can be loaded only once, and never again after a newer eviction of the same page overwrote its version. The OS never sees the key, the version or the plaintext. What it does control is the choice of which page to evict and when, and that is the point to take from this section.

Consider how the OS learns which enclave page a thread is using. It unmaps the page in the page tables, or evicts it, and waits. When the enclave touches the page, the processor raises a page fault, which is an AEX; the handler receives the faulting address with the low 12 bits cleared, so it learns the page but nothing inside it. It restores the page, resumes the enclave and repeats. The result is a precise, noise-free trace of the sequence of 4 KiB pages the enclave touches, for code and for data, and the page an enclave touches often depends on its secrets: a lookup table that spans several pages reveals the index, and an `if` whose branches sit on different pages reveals the condition. Xu, Cui and Peinado named this a **controlled-channel attack** in 2015 (IEEE S&P) and recovered text and images from applications in shielded systems with it; the chapter on [attacks on enclaves](/attacks-on-enclaves-controlled-channels#controlled-channel) reproduces the attack on a model and covers [the defences](/attacks-on-enclaves-controlled-channels#defences), which range from keeping all secret-dependent code and data inside one page to detecting the exits.

Two facts from this section carry over to the attack chapters. SGX protects the contents of enclave memory from the OS, and the EPCM check guarantees that the enclave sees its own memory correctly. The address stream, at page granularity, and the timing of every exit stay with the OS by design, because the OS keeps the page tables and the interrupts.

<Quiz id="q6" />

<Quiz id="q7" />

## Encryption in DRAM {#mee}

Everything so far protects enclaves from software. An attacker with physical access can [read DRAM directly](/physical-attacks-on-memory), by probing the memory bus or by freezing and moving the modules, and can replay old contents. The first SGX processors answered this with a **memory encryption engine** (MEE) in the memory controller: every cache line of the PRM is encrypted before it leaves the processor, authenticated with a MAC, and protected against replay by a tree of counters whose root lives on the die. The chapter on [counter trees and the SGX MEE](/counter-trees-and-sgx-mee) derives the tree, its cost in extra memory traffic and the reason it limited the EPC to a few hundred mebibytes. The third-generation Xeon Scalable (Ice Lake) processors that first offered hundreds of gigabytes of EPC replaced it with plain [AES-XTS](/cipher-modes-for-memory-and-storage#xts) encryption, with no tree and no MAC, which protects confidentiality but no longer detects a modified or replayed line. From the fourth generation (Sapphire Rapids) Intel added a per-line MAC back, so a modified line is detected again, but no server processor has brought back the counter tree, so replaying an old line remains undetected. The EPCM and the access check of this chapter are the same on every generation.

## Where to look next {#next}

Take the toy measurement program and add an EADD of a second TCS page at offset 0x4000 that the loader leaves unmeasured. The MRENCLAVE changes, because the EADD block records the new page and its type, but a malicious loader could still choose the entry point inside that page. Then ask which of the EPCM checks in Figure 2 would stop the same loader from mapping the enclave's own data page at the address of the TCS. The [next chapter](/sgx-attestation-and-sealing) turns MRENCLAVE and MRSIGNER into keys and signed reports, and asks what happens to those guarantees when a processor's microcode has to be patched.

## Sources {#sources}

- F. McKeen, I. Alexandrovich, A. Berenzon, C. V. Rozas, H. Shafi, V. Shanbhogue and U. R. Savagaonkar, "Innovative Instructions and Software Model for Isolated Execution", HASP 2013.
- V. Costan and S. Devadas, "Intel SGX Explained", IACR Cryptology ePrint Archive, report 2016/086.
- Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3D (Intel SGX).
- Y. Xu, W. Cui and M. Peinado, "Controlled-Channel Attacks: Deterministic Side Channels for Untrusted Operating Systems", IEEE Symposium on Security and Privacy 2015.
- J. Van Bulck, F. Piessens and R. Strackx, "SGX-Step: A Practical Attack Framework for Precise Enclave Execution Control", SysTEX 2017.
