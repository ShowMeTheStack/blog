---
title: "CHERI I: From Pointers to Capabilities (Bounds, Permissions, Tags and Monotonicity)"
slug: "cheri-capabilities"
date: "2026-12-23"
updated: "2026-12-23"
description: "A CHERI capability is a pointer that carries its own bounds and permissions, protected by a hidden tag bit that no data store can set. This chapter builds the capability from a plain pointer, works through bounds checks, permission masks, monotonic derivation and tag clearing with a small model, and explains pure-capability and hybrid code, DDC, PCC and the Morello prototype."
tags: [hardware-security, cheri, capabilities, memory-safety, risc-v, morello, tagged-memory, bounds-checking]
series: "Hardware Security"
series_order: 35
teaches: [hws-capability-model, hws-capability-fields, hws-tag-bit-integrity, hws-monotonicity, hws-capability-permissions, hws-pure-vs-hybrid-cheri]
mentions: [acls-vs-capabilities, buffer-overflow, use-after-free]
prerequisites: [memory-aliasing-attacks-on-pmp, pointer-arithmetic-and-arrays]
merged_from: []
---

Every protection mechanism so far in this series answers the question "may this *mode* touch this range of memory?" PMP, an MPU and a page table keep a table of regions and consult it on each access. CHERI (Capability Hardware Enhanced RISC Instructions) answers a different question: "may this *pointer* touch this range, and in which ways?" The pointer itself carries the answer, in extra bits that the hardware checks on every load, store and jump, and that software can shrink but never grow.

This chapter builds a capability from a plain pointer, one field at a time, and checks each rule on a small model: bounds, permissions, monotonic derivation and the tag bit. It ends with the two ways of running code on a CHERI processor, pure-capability and hybrid, and with Arm's Morello prototype.

**Prerequisites:** [pointer arithmetic](/pointer-arithmetic-and-arrays) for what `p + 1` means and for the one-past-the-end rule, and [the PMP chapters](/riscv-pmp) up to [memory aliasing](/memory-aliasing-attacks-on-pmp) for how a region table protects memory and where it falls short.

## Why the pointer is the wrong unit of protection {#pointer-problem}

A C pointer is an integer. The hardware cannot tell `buf + 3` from `buf + 30`, a pointer into a freed object from one into a live object, or a pointer read from a network packet from one the program created. All are integers in a register, and a load through any of them succeeds if the page table or PMP lets the mode touch that address.

Take the classic case. A 16-byte array `buf` sits at address 0x1000, so its last byte is at 0x100f, and a saved function pointer sits at 0x1010, right after it. A loop copies 20 bytes into `buf`; bytes 16 to 19 land at 0x1010 to 0x1013 and overwrite the low half of the function pointer, and the next call through it goes wherever the attacker's bytes say. This is the [buffer overflow](/secure-coding-in-c#buffer-overflow) of the secure-coding chapter, and it is a failure of **spatial safety**: an access left the object its pointer was created for. A [use-after-free](/memory-leaks-can-leave-you-broke#use-after-free) is a failure of **temporal safety**: a pointer outlives its object and now reaches someone else's data. Bounds and the tag give spatial safety; temporal safety needs the [revocation](/cheri-sealing-and-temporal-safety#revocation) of a later chapter.

Region tables cannot stop this. PMP has [at most 64 entries](/pmp-in-practice-reconfiguration-and-limits#entry-budget) on a RISC-V hart, and a [microcontroller MPU](/cortex-m-exceptions-and-mpu#mpu) has a handful of regions, far fewer than the thousands of objects a program allocates. Even with unlimited entries, `buf` and the function pointer live in the same writable region, so the write goes through. The table says who may touch a region, and nothing about which object a pointer was meant for.

The [access-matrix chapter](/protection-and-the-access-matrix#storing) described two ways of storing the same matrix: by column, as an access-control list attached to each object, and by row, as a list of capabilities held by each subject. A page table and PMP are column-wise: the object (a region) carries who may use it. CHERI is the row-wise view brought down to the instruction set: the subject (running code) holds its rights in the pointers in its registers, and an object that no held pointer names is unreachable even if its address is known.

## What a capability holds {#fields}

A CHERI capability is a pointer widened to twice the address size: 128 bits on a 64-bit machine, 64 bits on a 32-bit one. The CHERI ISA calls this width CLEN. Beside those bits sits one more bit that software can never address directly, the tag. The fields are:

- the **address**, which is what a C program sees when it reads the pointer as an integer;
- the **bounds**, a lower bound *base* (inclusive) and an upper bound *top* (exclusive), so the length is top minus base;
- the **permissions**, a mask saying what the capability may be used for: load, store, execute, load and store other capabilities, and a few more (the [permissions section](#permissions) lists all 12);
- the **object type**, which says whether the capability is sealed and, if so, with which type; a sealed capability cannot be dereferenced or modified until it is unsealed by matching authority, which is the subject of [the third CHERI chapter](/cheri-sealing-and-temporal-safety#sealing);
- **flags**, of which CHERI-RISC-V uses one, the encoding-mode flag described in [the last section](#pure-vs-hybrid);
- the **tag**, one bit that says whether the whole value is a valid capability.

In the 128-bit CHERI-RISC-V format the 64-bit address takes half the bits. The other 64 hold 16 permission bits (12 architectural and 4 for software), the flag bit, an 18-bit object type, 27 bits that encode the bounds relative to the address, and 2 reserved bits. Twenty-seven bits cannot hold two independent 64-bit addresses, so the bounds are stored in a compressed floating-point style, which is why a capability's bounds cannot always be set to an arbitrary byte range. [CHERI II](/cheri-compressed-bounds#cheri-128) works through that encoding. For this chapter the bounds are exact, as the hardware delivers for small objects.

![Top row: a single box, the 64-bit address of an ordinary pointer. Bottom row: a 128-bit capability made of permissions (16 bits), a flag bit, an 18-bit object type, 27 bounds bits and the 64-bit address, with a red one-bit tag box to the left, held outside the addressable word.](figures/pointer-vs-capability.svg)

*Figure 1. A pointer is an address. A capability is an address plus bounds, permissions and an object type in the same 128-bit word, protected by a tag held outside the word.*

CHERI ISA version 9 widens the general-purpose registers themselves: each of the 32 integer registers can hold a capability, and integer instructions simply read and write the address part. An instruction that produces an integer writes it into the address field of the **null capability**, a value with tag 0, no permissions, base 0 and the full address space as its length. Register `x0`, read as a capability, is this null capability. Integer arithmetic therefore cannot produce a usable pointer.

New instructions read fields (CGetTag, CGetBase, CGetLen, CGetPerm), derive capabilities (CSetBounds, CAndPerm, CIncOffset, CSetAddr), move capabilities between registers and memory (CLC, CSC) and jump through them (CJALR). Every load, store and instruction fetch is authorised by a capability, named in the instruction or implicit, and passes four checks before memory is touched: the tag is set, the capability is unsealed, it carries the needed permission, and its bounds cover every byte of the access.

The model below keeps a capability as a small record with exact bounds; `check` applies the tag, permission and bounds tests in the order the specification assigns to them when several fail at once.

```python id="cap-check"
PERM_BITS = ['G', 'X', 'R', 'W', 'LC', 'SC', 'SL', 'SEAL', 'INVOKE', 'UNSEAL', 'SR', 'CID']

@dataclass(frozen=True)
class Cap:
    address: int
    base: int           # inclusive lower bound
    top: int            # exclusive upper bound
    perms: int          # 12 architectural permission bits
    tag: bool = True

    def has(self, name):
        return bool(self.perms >> PERM_BITS.index(name) & 1)

def check(cap, width, need):
    """The checks every access passes, in CHERI's priority order: tag, permission, then bounds."""
    if not cap.tag:
        return 'tag'
    if not cap.has(need):
        return need
    if cap.address < cap.base or cap.address + width > cap.top:
        return 'length'
    return None
```

<Quiz id="q1" />

## Bounds: the overflow that cannot happen {#bounds}

The idea of bounds is older than CHERI; the 2014 paper by Woodruff, Watson, Chisnall and colleagues (ISCA 2014) made it a RISC instruction-set feature. Their capability was 256 bits wide, with a full 64-bit base and a full 64-bit length beside a 31-bit permission field, on an FPGA soft core running a 64-bit MIPS instruction set. The compressed 128-bit format came later; the rule is the same.

The rule: an access of `width` bytes at `address` through a capability is allowed only if

$$
\begin{aligned}
\text{base} &\le \text{address} \quad\text{and} \\
\text{address} + \text{width} &\le \text{top}.
\end{aligned}
$$

Both ends are checked and the whole access must fit. In the friendly layout, the heap allocator holds a capability for the heap region, 0x1000 to 0x2000, and `malloc(16)` returns a capability derived from it with base 0x1000 and top 0x1000 + 16 = 0x1010; in the model this is `set_bounds(heap, 16)`. Now the 20-byte copy runs. Byte 15 goes to 0x100f, and 0x100f + 1 = 0x1010 is not above the top, so it is stored. Byte 16 goes to 0x1010, and 0x1010 + 1 is above the top, so the processor raises a **length violation** and the function pointer at 0x1010 is untouched. A 4-byte store at 0x100e also traps, because it ends at 0x100e + 4 = 0x1012, beyond the top, even though its first byte is inside.

```text id="out-bounds"
buf = CSetBounds(heap, 16): address 0x1000 base 0x1000 top 0x1010 perms 0x3d tag 1
store 1 B at 0x100f via buf: ok
store 1 B at 0x1010 via buf: trap: Length violation (cause 0x01)
store 4 B at 0x100e via buf: trap: Length violation (cause 0x01)
p = CIncOffset(buf, 20): address 0x1014 tag 1, no trap yet
load 4 B at 0x1014 via p: trap: Length violation (cause 0x01)
```

The last two lines show that moving the address out of bounds is allowed: `p = buf + 20` produces a valid capability whose address, 0x1014, lies outside its bounds, and nothing happens until `p` is dereferenced. C code computes out-of-bounds pointers all the time, in loops that step past the end and in the one-past-the-end idiom, and CHERI keeps that code working; only the access traps. The compressed encoding limits how far the address may stray before the bounds can no longer be recovered, a topic of [the next chapter](/cheri-compressed-bounds#representable-range).

![A strip of 24 byte cells from 0x1000 upward. The first 16 are the buffer, with base 0x1000 and top 0x1010; the saved function pointer follows. Bytes 0 to 15 of the copy are stored; byte 16 at 0x1010 exceeds the top and raises a length violation; a 4-byte store at 0x100e traps too because it ends at 0x1012, past the top.](figures/bounds-trap.svg)

*Figure 2. The 20-byte copy into a 16-byte buffer. The first byte past the top traps before the saved pointer is touched; a store that starts inside but ends outside traps as well.*

Compare this with the [stack canary](/secure-coding-in-c#stack-canary), a secret word the compiler places between the buffer and the return address and checks just before the function returns. By then the overflow has happened, every byte up to the canary is already overwritten, and the check protects only the return address. A canary also relies on the attacker not knowing its value, so a read of the stack defeats it. Bounds stop the first out-of-bounds byte at the time of the write, for any object on the stack, the heap or in global data, with no secret to learn. A read past the end of a buffer, the shape of bug behind Heartbleed, traps in the same way as a write.

Bounds come from allocation events. The kernel places bounds on the initial mappings a process receives, the run-time linker on function pointers and globals, the heap allocator on each `malloc` result, and the compiler on pointers taken to stack variables. The programmer writes ordinary C; the compiler emits CSetBounds where an object is created. A capability's bounds are therefore those of an allocation, which is why the write into `name` in [the tag section](#tag) may spill into a neighbouring field of the same struct: the struct is the allocation.

<Quiz id="q2" />

## Permissions: what the pointer may do {#permissions}

Bounds say where a capability may reach. Permissions say what it may do there. CHERI-RISC-V defines 12 architectural permission bits, numbered 0 to 11, and the hardware checks the relevant one on every use:

- **0 Global**: storing this capability through a capability that lacks bit 6
- **1 Permit_Execute**: using it as the program counter capability, so fetching instructions through it
- **2 Permit_Load**: data loads
- **3 Permit_Store**: data stores
- **4 Permit_Load_Capability**: loading a capability with its tag kept
- **5 Permit_Store_Capability**: storing a tagged capability
- **6 Permit_Store_Local_Capability**: storing capabilities whose Global bit is clear
- **7 Permit_Seal**: sealing other capabilities with a type in its bounds
- **8 Permit_Invoke**: invoking a sealed pair for a compartment call
- **9 Permit_Unseal**: unsealing capabilities of a type in its bounds
- **10 Permit_Access_System_Registers**: access to privileged CSRs and special capability registers
- **11 Permit_Set_CID**: setting the compartment identifier

The first six matter most for memory safety. Bits 1 to 3 give a capability the familiar read, write and execute split, enforced per pointer rather than per page, so a data pointer cannot be jumped to and a code pointer cannot be written through. Bits 4 and 5 separate data from pointers: a capability that may load bytes but lacks Permit_Load_Capability still works as a `char *`, but any capability loaded through it arrives with its tag cleared, so a network buffer can be made unable to yield a usable pointer whatever bytes it contains. Bits 0 and 6 control where a capability may be stored and support the [compartment model](/cheri-sealing-and-temporal-safety#compartment-call) of the third chapter, which also covers bits 7 to 11.

In the model the permission mask is an integer with these bit positions, and the heap capability carries Global, load, store, load-capability and store-capability:

$$
\begin{aligned}
\text{perms} &= 2^0 + 2^2 + 2^3 + 2^4 + 2^5 \\
             &= 1 + 4 + 8 + 16 + 32 = 61,
\end{aligned}
$$

which is 0x3d in hex. Permissions are changed with one instruction, CAndPerm, which replaces the mask with the bitwise AND of the old mask and an integer register. To hand a callee a read-only view of `buf`, the caller clears Permit_Store and Permit_Store_Capability, bits 3 and 5, and $61 - 8 - 32 = 21$ remains, which is 0x15 in hex. A load through the result works; a store raises a **Permit_Store violation**. The last line of the output tries to add execute and store rights back with a mask that has those bits set: an AND can only keep bits already present, so the mask is still 0x15 afterwards.

```text id="out-perms"
buf perms 0x3d = G R W LC SC
ro = CAndPerm(buf, ~(W|SC)): perms 0x15 = G R LC
load 4 B at 0x1000 via ro: ok
store 4 B at 0x1000 via ro: trap: Permit_Store violation (cause 0x13)
CAndPerm(ro, G|X|R|W|LC): perms 0x15 = G R LC
```

A failed check raises a precise exception: the faulting instruction has no effect and every earlier one has completed. Each failed check has its own cause. CHERI-RISC-V reports a capability fault with exception code 28 (0x1c) in `mcause` or `scause` and places a capability cause code and the index of the failing register in the trap value register. The cause codes in this chapter are length violation 0x01, tag violation 0x02, seal violation 0x03, type violation 0x04, and for permissions 0x11 for execute, 0x12 for load, 0x13 for store, 0x14 for loading and 0x15 for storing capabilities. When several checks fail on one instruction, the architecture fixes the order: tag before seal and type, those before the permissions, and length after every permission check. The model's `check` follows this order, which is why an untagged capability with bad bounds reports a tag violation in the [monotonicity output](#monotonicity).

<Quiz id="q3" />

## Monotonicity: software can only shrink a capability {#monotonicity}

**Monotonicity** is the rule that a new capability can be derived from an existing one only by operations that narrow its rights. Bounds can be shrunk but neither widened nor moved; permissions can be dropped but not regained; the tag can be cleared but not set by data operations. Together with the tag, it gives **provenance**: every valid capability in the system descends, through a chain of narrowing steps, from one of the root capabilities the hardware provides at reset.

The CHERI ISA enforces this with four mechanisms; the first, second and fourth show up in the model, and the third belongs to the [sealing instructions](/cheri-sealing-and-temporal-safety#sealing) of the third chapter.

1. **Limited expressivity.** Some instructions cannot express an increase at all. CAndPerm is a bitwise AND, so no operand can set a permission bit. This is the `and_perm` function.
2. **Clearing the tag on write-back.** Other instructions could express an increase, so the hardware lets the operation through but writes the result with its tag cleared. CSetBounds sets the base to the current address and the top to address plus the requested length; if the new range is not inside the old one, the result is untagged. The same happens to CIncOffset and CSetAddr when the new address cannot be represented together with the bounds, and to any derivation from a sealed capability.
3. **Exceptions.** Where an operation needs an authorising capability, such as sealing or unsealing with a capability that lacks the right permission or type, the instruction traps. Earlier CHERI versions also trapped when CSetBounds asked for wider bounds; version 9 follows Arm Morello and clears the tag instead, because a trap on an arithmetic instruction is awkward for pipelines and for compilers, while a cleared tag is caught at the next dereference, or earlier by an explicit CGetTag check in software.
4. **Clearing the tag on data stores.** A capability sitting in memory can be overwritten by ordinary stores, which is how an overflow corrupts a pointer. Tagged memory clears the tag of every word a data store touches, so a capability modified behind the hardware's back loses its validity. The [tag section](#tag) works this through.

```python id="derive"
def set_bounds(cap, length):
    """CSetBounds: base becomes the address, top becomes address + length.
    The tag is cleared if the new bounds are not inside the old ones."""
    new = replace(cap, base=cap.address, top=cap.address + length)
    inside = cap.base <= new.base and new.top <= cap.top
    return replace(new, tag=cap.tag and inside)

def and_perm(cap, mask):
    """CAndPerm: perms AND mask. A bitwise AND can clear a bit but never set one."""
    return replace(cap, perms=cap.perms & mask)

def inc_offset(cap, delta):
    """CIncOffset: the address moves, the bounds stay. Nothing traps until a dereference."""
    return replace(cap, address=cap.address + delta)
```

A derivation tree makes the rule concrete. At reset the hardware provides a root capability covering the whole address space with every permission. The kernel derives the process's mappings from it; the allocator derives the heap region 0x1000 to 0x2000 and drops the execute and sealing permissions; `malloc(16)` derives `buf` with 16 bytes; a callee receives `ro`, the read-only view. Each child lies inside its parent in both bounds and permissions. Now a bug, or an attacker, asks CSetBounds for 32 bytes starting at `buf`: the requested top, 0x1000 + 32 = 0x1020, lies beyond `buf`'s top of 0x1010, so the result comes back with tag 0. Shrinking to 8 bytes works as expected.

```text id="out-mono"
small = CSetBounds(buf, 8): address 0x1000 base 0x1000 top 0x1008 perms 0x3d tag 1
big = CSetBounds(buf, 32): address 0x1000 base 0x1000 top 0x1020 perms 0x3d tag 0
load 4 B at 0x1000 via big: trap: Tag violation (cause 0x02)
```

The load through `big` is at 0x1000, inside both the requested and the original bounds, and it still traps: the tag check comes first, and the tag is gone.

![A tree. The root covers the whole address space with all 12 permissions. The heap, 0x1000 to 0x2000 with G R W LC SC, is derived by CSetBounds and CAndPerm. From it, buf (0x1000 to 0x1010) and rec (0x1010 to 0x1030) are derived by CSetBounds. From buf, ro (G R LC) is derived by CAndPerm, and a 32-byte request wider than buf gives big with tag 0, drawn dashed in red.](figures/derivation-tree.svg)

*Figure 3. A derivation tree. Each valid capability lies inside its parent in bounds and permissions. The request that would widen `buf` is written back untagged.*

Monotonicity has a consequence that makes compartments possible: the rights reachable by a piece of code are exactly the capabilities in its registers plus, recursively, whatever can be loaded through them. The two intended exceptions are the invocation of a sealed capability and the delivery of an exception, where control passes to code that is trusted to use the gained rights correctly, a compartment switcher or the kernel's trap handler. Both return in [CHERI III](/cheri-sealing-and-temporal-safety#compartment-call).

A common misconception is that a privileged mode can widen a capability. Machine mode has no instruction for it either; what it has is its own root capabilities, from which it may derive anything, and a capability it hands down stays as narrow as it was made. Privilege in CHERI is a matter of which capabilities you hold, and the RISC-V mode system sits beside it unchanged.

<Quiz id="q4" />

## The tag: one hidden bit that stops forgery {#tag}

Bounds and permissions are stored in the capability's own 128 bits, in ordinary addressable memory. A program that can write bytes can write those bits. What stops it from writing a capability of its choosing is the tag.

Each capability register has a tag bit, and each capability-sized, capability-aligned word of memory has one too: on a 64-bit machine, one bit for every 16 bytes. The memory tag has no address: no load reads it and no store writes it as data. It is set in exactly one way, by a capability store (CSC) of a value whose register tag is set, and it is cleared whenever a data store of any width touches any byte of the word. A capability load (CLC) brings the word and its tag back into a register together. In the model, `Memory` keeps the bytes in a byte array and the tags in a side table that only `store_cap` can set.

```python id="tagged-memory"
    def store_data(self, cap, value, width):
        fail = check(cap, width, 'W')
        if fail is None:
            self.data[cap.address:cap.address + width] = value.to_bytes(width, 'little')
            for w in self.words(cap.address, width):
                self.tags.pop(w, None)          # a data store clears the tag of every word it touches
        return fail

    def load_cap(self, cap):
        """CLC: needs R; without LC the loaded tag is cleared instead of trapping."""
        fail = check(cap, CAP_BYTES, 'R')
        if fail:
            return fail, None
        tag = self.tags.get(cap.address, False) and cap.has('LC')
        image = self.caps.get(cap.address, Cap(0, 0, 0, 0, False))
        return None, replace(image, address=int.from_bytes(self.data[cap.address:cap.address + 8],
                                                           'little'), tag=tag)
```

Here is the overflow again, inside one allocation, where bounds do not intervene. A 32-byte record `rec` at 0x1010 holds a 16-byte `name` field at 0x1010 and a capability `next` at 0x1020 as its second field. The program stores `next` with CSC, and the tag of the word at 0x1020 becomes 1. A capability load gets it back with tag 1, which is how structures containing pointers are copied: CLC and CSC carry the tags along, so a `memcpy` of a record keeps its pointers valid. Then the program copies a 20-byte string into `name` through `rec`. The bounds of `rec` cover the whole record, so bytes 16 to 19 are written at 0x1020 to 0x1023, into the low half of `next`. The hardware clears the tag of the word at 0x1020 as part of the first of those stores. The next CLC returns the corrupted value with tag 0, and the first load through it is a **tag violation**.

```text id="out-tags"
CSC next into 0x1020 via rec: ok; tag[0x1020] = 1
CLC from 0x1020 via rec: ok; loaded tag 1
20 data bytes into name at 0x1010 via rec: ok; tag[0x1020] = 0
CLC from 0x1020 via rec: ok; loaded tag 0
load 4 B via the loaded next: trap: Tag violation (cause 0x02)
16 data bytes shaped like a capability at 0x1030, then CLC: tag 0
load 4 B via the forged value: trap: Tag violation (cause 0x02)
```

The last two lines are the forgery attempt. The program writes 16 bytes that are bit for bit the image of a valid capability, with data stores, into a word at 0x1030, then loads them with CLC. The bytes are all there and the tag is 0, because no capability store set it. The same holds for bytes that arrive from a file, a socket or a DMA engine: they are data, and no sequence of data operations turns them into a valid capability. An untagged value is still data: it can be copied through capability registers, compared and printed; only dereferencing, sealing, jumping and invoking require the tag.

![Three rows of three 16-byte words at 0x1010, 0x1020 and 0x1030, each with a tag box. Row 1: the word at 0x1020 holds the capability next with tag 1. Row 2: a 20-byte write into name spills into 0x1020 and its tag becomes 0. Row 3: 16 bytes shaped like a capability are written as data into 0x1030 and its tag stays 0.](figures/tag-clear.svg)

*Figure 4. One hidden tag per 16-byte word. A data store that touches any byte of the word clears it; only a capability store of a tagged register sets it.*

Two limits follow. First, the tag protects the pointer and says nothing about the data around it: the overflow into `name` did corrupt the bytes of `next`, and the program finds out at the next use. Finer bounds, one capability per field, are possible when the compiler or programmer asks for them. Second, the tag says nothing about time. A capability to an object that was freed and reallocated still has its tag, its bounds and the right permissions; stopping that use is the job of revocation, covered in [CHERI III](/cheri-sealing-and-temporal-safety#revocation).

**Where the tags live.** DRAM has no spare bit per 16 bytes, and the CHERI ISA report describes three places to put the tags. The first is wide memory: ECC DIMMs carry extra bits per word, and a system that controls its memory controller can use some of them for tags. The second is a dedicated tag channel, for example an 8-bit interface beside a 1024-bit one, again one bit per 128 bits. The third, used in the Cambridge prototypes, is a **tag table** in ordinary DRAM: one bit per 16-byte word means the table takes $1/128$ of the memory it covers, about 0.78 percent, and a **tag controller** next to the memory controller fetches the tag line for each data line, with its own **tag cache** so that most requests never reach the table. Joannou, Woodruff, Kovacsics and colleagues (ICCD 2017) showed that a hierarchical table, with a root level in which one bit says whether any tag in a whole block of the leaf table is set, lets the cache cover far more memory, because most memory holds no capabilities at all. Tags travel through the cache hierarchy beside the data, so a line and its tags are always written together, and [DMA engines](/dma-attacks-and-iommus#core-side) that are not capability-aware write with tags cleared.

<Quiz id="q5" />

<Quiz id="q6" />

## Pure-capability and hybrid code: PCC and DDC {#pure-vs-hybrid}

Watson, Woodruff, Neumann and colleagues (IEEE Symposium on Security and Privacy, 2015) described CHERI as a **hybrid** capability system: a processor that runs existing code unchanged, with a conventional MMU and process model, while letting any part of the software use capabilities. Two special capability registers make the hybrid work.

The **program counter capability** (PCC) extends the program counter with bounds and permissions. Every instruction fetch is checked against it, so code can run only inside the PCC's bounds and only if it has Permit_Execute. A jump through a capability installs that capability as the new PCC. Pure-capability and legacy code both execute under PCC.

The **default data capability** (DDC) authorises loads and stores made with plain integer addresses. When a legacy `lw` instruction computes an address from an integer register, the processor checks the DDC's tag, bounds and permissions as if the access went through the DDC. Give a legacy library a DDC that covers only its own data, and the library is confined to that region however buggy it is.

CHERI-RISC-V decides which kind of access an instruction makes with the **encoding-mode flag** in PCC. In integer encoding mode the ordinary RISC-V load, store, jump and AUIPC opcodes take integer addresses: loads and stores are checked against DDC, while a jump only moves the address of PCC, whose bounds and permissions still apply to the fetch. In capability encoding mode the same opcodes take capability operands, so `lw` becomes a capability-relative load and the instruction stream stays dense. The mode is part of PCC, so it is saved and restored on context switches and set by the trap vector capability on exception entry. In version 9 an integer address is checked against the DDC's bounds but is no longer offset by its base.

1. **Legacy code** compiled for plain RISC-V runs with PCC and DDC set by the kernel to cover its address space. It gains nothing inside, and the kernel can still box it.
2. **Hybrid code** keeps integer pointers by default and marks selected pointers as capabilities with a source annotation. A network parser can hand its callers capabilities to buffers while the rest of the program stays as it was. This is the model the 2015 paper evaluated with a hybrid FreeBSD kernel and selected libraries.
3. **Pure-capability code** compiles every pointer as a capability: `void *`, function pointers, return addresses and the stack pointer. This is what the CheriBSD operating system and Morello software stacks use today.

![Three columns. Legacy process: code runs under PCC and integer pointers reach memory through DDC. Hybrid: most pointers go through DDC, but one annotated capability pointer carries its own bounds to a small buffer. Pure-capability: every pointer carries bounds, DDC is crossed out and PCC still bounds the code.](figures/hybrid-models.svg)

*Figure 5. Legacy, hybrid and pure-capability code on the same processor. PCC always bounds instruction fetch; DDC bounds integer-addressed data accesses; pure-capability code carries bounds in every pointer and needs DDC for nothing.*

Pure-capability code pays with pointer size. A pointer grows from 8 bytes to 16 and must be aligned to 16, so a linked-list node with a 64-bit value and two pointers grows from $8 + 8 + 8 = 24$ bytes to $16 + 16 + 16 = 48$ bytes, the value padded to its own 16-byte slot. Pointer-heavy structures take more cache space, and the cost on a real program depends on how many pointers it stores, which is one reason the hybrid path exists. In CHERI C, `intptr_t` is a capability while `size_t` and `ptrdiff_t` stay 8 bytes, and code that parks a pointer in a `long` loses the tag and gets a tag violation on the way back.

**Morello.** Arm's Morello is the first CHERI processor at the scale of a server-class core: an Armv8-A superscalar core extended with 128-bit capabilities and a tag bit, delivered to researchers as a prototype system-on-chip on development boards in 2022 under the UK's Digital Security by Design programme. Morello runs CheriBSD and pure-capability Linux ports, and two of its design decisions, clearing the tag on a non-monotonic operation and leaving integer addresses unrelocated by DDC, were adopted into CHERI ISA version 9 and so into CHERI-RISC-V. The microcontroller variant, CHERIoT, uses 64-bit capabilities with a different encoding and has [its own chapter](/cheriot-for-microcontrollers#format).

<Quiz id="q7" />

## Where this chapter stops {#limits}

The model in this chapter has exact bounds, no sealing and no notion of time, and each omission is a chapter of its own. Real 128-bit capabilities compress the bounds into 27 bits, so `malloc(4100)` may receive a capability whose bounds are slightly wider than 4100 bytes, and an allocator must pad accordingly; [CHERI II](/cheri-compressed-bounds#alignment) works through the encoding and its representable ranges. [Sealing](/cheri-sealing-and-temporal-safety#sealing) turns a capability into an opaque token that only a matching unseal or a compartment call can open, and [revocation](/cheri-sealing-and-temporal-safety#revocation) finds and clears capabilities to freed memory so that a use-after-free fails as surely as an overflow does. The cost in silicon area, cycles and memory, measured on a small core, is the subject of the [CHERIoT chapter](/cheriot-for-microcontrollers#cost).

A last exercise before the quiz. A function receives `ro`, the read-only 16-byte view of `buf` from [the permissions section](#permissions), and executes CIncOffset by 12 followed by a 4-byte load, then CIncOffset by a further 4 followed by another 4-byte load, then CSetBounds with length 4 at the current address. Which operations trap, and which produce a capability with a cleared tag?

> [!SOLUTION] Show solution
> 1. After CIncOffset by 12 the address is 0x1000 + 12 = 0x100c; the bounds are unchanged. The 4-byte load ends at 0x100c + 4 = 0x1010, which is not above the top, and `ro` has Permit_Load, so the load succeeds.
> 2. After the second CIncOffset the address is 0x1010, equal to the top. The capability stays tagged, because moving the address is allowed. The 4-byte load would end at 0x1010 + 4 = 0x1014, above the top of 0x1010: a length violation, cause 0x01, is raised.
> 3. CSetBounds with length 4 at address 0x1010 asks for the range 0x1010 to 0x1014, which lies outside the original range 0x1000 to 0x1010 of `ro`. No trap is raised; the result is written back with its tag cleared, and any later load through it reports a tag violation, cause 0x02, before the bounds are even looked at.

<Quiz id="q8" />

## Sources {#sources}

- R. N. M. Watson, P. G. Neumann, J. Woodruff, M. Roe and others, "Capability Hardware Enhanced RISC Instructions: CHERI Instruction-Set Architecture (Version 9)", University of Cambridge technical report UCAM-CL-TR-987, 2023.
- J. Woodruff, R. N. M. Watson, D. Chisnall, S. W. Moore and others, "The CHERI capability model: Revisiting RISC in an age of risk", ISCA 2014.
- R. N. M. Watson, J. Woodruff, P. G. Neumann, S. W. Moore and others, "CHERI: A hybrid capability-system architecture for scalable software compartmentalization", IEEE Symposium on Security and Privacy 2015.
- A. Joannou, J. Woodruff, R. Kovacsics, S. W. Moore and others, "Efficient tagged memory", ICCD 2017.
- Arm, Morello program documentation, and the Arm Architecture Reference Manual Supplement, Morello for A-profile Architecture.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, for the PMP entry count.

<details><summary>Full program</summary>

```python title="capmodel.py"
"""A small model of CHERI capabilities: bounds, permissions, the tag and tagged memory.

The model follows the CHERI protection model (CHERI ISA version 9, CHERI-RISC-V): a capability is
an address with bounds, a permission mask and a hidden tag; every load and store is checked in the
architecture's priority order (tag, then permission, then bounds); deriving a capability can only
shrink it; a data store into memory clears the tag of every capability-sized word it touches.
Addresses are friendly numbers in a 16 KiB toy memory; nothing here needs a CHERI toolchain.
"""
from dataclasses import dataclass, replace

PERM_BITS = ['G', 'X', 'R', 'W', 'LC', 'SC', 'SL', 'SEAL', 'INVOKE', 'UNSEAL', 'SR', 'CID']
CAUSE = {'length': ('Length', 0x01), 'tag': ('Tag', 0x02), 'R': ('Permit_Load', 0x12),
         'W': ('Permit_Store', 0x13), 'LC': ('Permit_Load_Capability', 0x14),
         'SC': ('Permit_Store_Capability', 0x15)}
CAP_BYTES = 16          # a 128-bit capability: two 64-bit words, plus the tag held outside them


def perms(*names):
    return sum(1 << PERM_BITS.index(n) for n in names)


@dataclass(frozen=True)
class Cap:
    address: int
    base: int           # inclusive lower bound
    top: int            # exclusive upper bound
    perms: int          # 12 architectural permission bits
    tag: bool = True

    def has(self, name):
        return bool(self.perms >> PERM_BITS.index(name) & 1)

    def names(self):
        return ' '.join(n for n in PERM_BITS if self.has(n))

    def __str__(self):
        return 'address 0x%x base 0x%x top 0x%x perms 0x%02x tag %d' % (
            self.address, self.base, self.top, self.perms, self.tag)


def check(cap, width, need):
    """The checks every access passes, in CHERI's priority order: tag, permission, then bounds."""
    if not cap.tag:
        return 'tag'
    if not cap.has(need):
        return need
    if cap.address < cap.base or cap.address + width > cap.top:
        return 'length'
    return None


def set_bounds(cap, length):
    """CSetBounds: base becomes the address, top becomes address + length.
    The tag is cleared if the new bounds are not inside the old ones."""
    new = replace(cap, base=cap.address, top=cap.address + length)
    inside = cap.base <= new.base and new.top <= cap.top
    return replace(new, tag=cap.tag and inside)


def and_perm(cap, mask):
    """CAndPerm: perms AND mask. A bitwise AND can clear a bit but never set one."""
    return replace(cap, perms=cap.perms & mask)


def inc_offset(cap, delta):
    """CIncOffset: the address moves, the bounds stay. Nothing traps until a dereference."""
    return replace(cap, address=cap.address + delta)


class Memory:
    """Bytes plus one hidden tag per 16-byte aligned word. Only a capability store sets a tag."""

    def __init__(self, size):
        self.data = bytearray(size)
        self.tags = {}          # word address -> True; absent means tag 0
        self.caps = {}          # word address -> the capability image stored there

    def words(self, address, width):
        first = address // CAP_BYTES * CAP_BYTES
        return range(first, address + width, CAP_BYTES)

    def store_data(self, cap, value, width):
        fail = check(cap, width, 'W')
        if fail is None:
            self.data[cap.address:cap.address + width] = value.to_bytes(width, 'little')
            for w in self.words(cap.address, width):
                self.tags.pop(w, None)          # a data store clears the tag of every word it touches
        return fail

    def load_data(self, cap, width):
        fail = check(cap, width, 'R')
        value = int.from_bytes(self.data[cap.address:cap.address + width], 'little')
        return fail, (None if fail else value)

    def store_cap(self, cap, value):
        """CSC: needs W; storing a tagged value also needs SC."""
        fail = check(cap, CAP_BYTES, 'W') or (check(cap, CAP_BYTES, 'SC') if value.tag else None)
        if fail is None:
            self.caps[cap.address] = value
            self.data[cap.address:cap.address + 8] = value.address.to_bytes(8, 'little')
            self.tags[cap.address] = value.tag
        return fail

    def load_cap(self, cap):
        """CLC: needs R; without LC the loaded tag is cleared instead of trapping."""
        fail = check(cap, CAP_BYTES, 'R')
        if fail:
            return fail, None
        tag = self.tags.get(cap.address, False) and cap.has('LC')
        image = self.caps.get(cap.address, Cap(0, 0, 0, 0, False))
        return None, replace(image, address=int.from_bytes(self.data[cap.address:cap.address + 8],
                                                           'little'), tag=tag)


def verdict(fail):
    if fail is None:
        return 'ok'
    name, code = CAUSE[fail]
    return 'trap: %s violation (cause 0x%02x)' % (name, code)


def main():
    mem = Memory(16 * 1024)
    root = Cap(0, 0, 1 << 64, perms(*PERM_BITS))
    heap = set_bounds(replace(root, address=0x1000), 0x1000)
    heap = and_perm(heap, perms('G', 'R', 'W', 'LC', 'SC'))
    print('heap:', heap, '=', heap.names())

    print('--- bounds')
    buf = set_bounds(heap, 16)
    print('buf = CSetBounds(heap, 16):', buf)
    for addr, width in [(0x100f, 1), (0x1010, 1), (0x100e, 4)]:
        print('store %d B at 0x%x via buf:' % (width, addr),
              verdict(mem.store_data(replace(buf, address=addr), 0x41, width)))
    p = inc_offset(buf, 20)
    print('p = CIncOffset(buf, 20): address 0x%x tag %d, no trap yet' % (p.address, p.tag))
    print('load 4 B at 0x%x via p:' % p.address, verdict(mem.load_data(p, 4)[0]))

    print('--- permissions')
    print('buf perms 0x%02x =' % buf.perms, buf.names())
    ro = and_perm(buf, ~perms('W', 'SC'))
    print('ro = CAndPerm(buf, ~(W|SC)): perms 0x%02x =' % ro.perms, ro.names())
    print('load 4 B at 0x1000 via ro:', verdict(mem.load_data(ro, 4)[0]))
    print('store 4 B at 0x1000 via ro:', verdict(mem.store_data(ro, 0x41, 4)))
    rx = and_perm(ro, perms('G', 'X', 'R', 'W', 'LC'))
    print('CAndPerm(ro, G|X|R|W|LC): perms 0x%02x =' % rx.perms, rx.names())

    print('--- monotonicity')
    small = set_bounds(buf, 8)
    print('small = CSetBounds(buf, 8):', small)
    big = set_bounds(buf, 32)
    print('big = CSetBounds(buf, 32):', big)
    print('load 4 B at 0x1000 via big:', verdict(mem.load_data(big, 4)[0]))

    print('--- tagged memory')
    rec = set_bounds(replace(heap, address=0x1010), 32)
    nxt = set_bounds(replace(heap, address=0x1800), 32)
    print('rec = CSetBounds(heap + 0x10, 32):', rec)
    slot = replace(rec, address=0x1020)
    print('CSC next into 0x1020 via rec: %s; tag[0x1020] = %d' % (
        verdict(mem.store_cap(slot, nxt)), mem.tags.get(0x1020, 0)))
    fail, copy = mem.load_cap(slot)
    print('CLC from 0x1020 via rec: %s; loaded tag %d' % (verdict(fail), copy.tag))
    for i, byte in enumerate(b'a' * 20):
        mem.store_data(replace(rec, address=0x1010 + i), byte, 1)
    print('20 data bytes into name at 0x1010 via rec: ok; tag[0x1020] = %d' % mem.tags.get(0x1020, 0))
    fail, copy = mem.load_cap(slot)
    print('CLC from 0x1020 via rec: %s; loaded tag %d' % (verdict(fail), copy.tag))
    print('load 4 B via the loaded next:', verdict(mem.load_data(copy, 4)[0]))
    forge = set_bounds(replace(heap, address=0x1030), 16)
    for i, word in [(0, 0x1800), (8, 0x1820)]:
        mem.store_data(replace(forge, address=0x1030 + i), word, 8)
    fail, fake = mem.load_cap(forge)
    print('16 data bytes shaped like a capability at 0x1030, then CLC: tag %d' % fake.tag)
    print('load 4 B via the forged value:', verdict(mem.load_data(fake, 4)[0]))


if __name__ == '__main__':
    main()
```

</details>
