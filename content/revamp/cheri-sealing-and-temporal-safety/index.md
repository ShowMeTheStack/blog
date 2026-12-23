---
title: "CHERI III: Sealing, Sentries, Compartments and Temporal Safety by Revocation"
slug: "cheri-sealing-and-temporal-safety"
date: "2026-12-23"
updated: "2026-12-23"
description: "Bounds and permissions stop a pointer from reaching the wrong bytes while an object is alive. This chapter teaches the two CHERI mechanisms that cover the rest: sealing, which turns a capability into an unforgeable token and gives safe function pointers and compartment calls, and sweeping revocation, which kills every pointer to freed memory before the memory is reused."
tags: [hardware-security, cheri, capabilities, sealing, sentries, compartments, temporal-safety, use-after-free, revocation]
series: "Hardware Security"
series_order: 37
teaches: [hws-sealed-capabilities, hws-sentries, hws-cheri-compartment-call, hws-capability-revocation, hws-cheri-temporal-safety]
mentions: [hws-monotonicity, use-after-free, double-free]
prerequisites: [cheri-compressed-bounds]
merged_from: []
---

The first two CHERI chapters gave every pointer a tag, bounds and permissions, and showed that a capability can only ever be narrowed. That protects a live object from a pointer that wanders. Two problems remain. A program also needs pointers that must be used in exactly one way, such as a function pointer that may be called but never read, or a handle to another compartment's private state that the holder may pass around but never open. And bounds say nothing about time: a capability to a freed object keeps its tag and its bounds, and the next object placed at that address inherits an alias it never asked for.

CHERI answers the first problem with sealing and the second with revocation. This chapter works through both: the object type field and the instructions that seal and unseal, sentries as safe code pointers, a compartment call step by step, and then quarantine plus a sweep that clears the tag of every dangling capability before the memory is reused, with the costs measured in the two papers that introduced it.

**Prerequisites:** [CHERI I](/cheri-capabilities) for tags, bounds, permissions and [monotonicity](/cheri-capabilities#monotonicity), and [CHERI II](/cheri-compressed-bounds#why-compress) for the compressed bounds that fix the field widths used here. [Use after free](/memory-leaks-can-leave-you-broke#use-after-free) and [double free](/memory-leaks-can-leave-you-broke#double-free) are assumed as bug classes.

## Sealing: a capability as a token {#sealing}

Every capability carries an **object type** field, written otype. In the 128-bit CHERI-RISC-V format the field is 18 bits wide; in the CHERI ISA's 64-bit format it is 4 bits, and CHERIoT's 64-bit format stores 3 bits and implies a fourth from whether the capability is executable, as the [CHERIoT chapter](/cheriot-for-microcontrollers#sealing) explains. In the 128-bit format a capability whose otype holds the all-ones value is an ordinary, unsealed pointer (CHERIoT uses 0 for this). Any other value means the capability is **sealed**, and a sealed capability has two properties that hardware enforces on every instruction:

- It cannot be dereferenced. A load, a store or an instruction fetch through it raises a seal violation.
- It cannot be modified. An instruction that would change its address, bounds or permissions produces an untagged result.

What the holder can do is copy it, store it in memory, pass it in a register, and compare it. In other words a sealed capability is a token: proof that someone with authority handed over a reference, which only a party with matching authority can turn back into a usable pointer.

![A 128-bit capability drawn as a row of fields: permissions, object type, bounds and address, with the one-bit tag beside it. Below, the same capability in two states. Unsealed, with otype all ones: load, store and arithmetic are allowed. Sealed with otype 42: load, store and arithmetic are refused, only copy and compare remain. To the right, the type space from 0 to 262143: software types 0 to 262139 at the bottom, the four values the reference model reserves at the top, with 262143 marked unsealed and 262142 marked sentry.](figures/sealed-types.svg)

*Figure 1. The otype field decides whether a capability is a pointer or a token. The top of the type space belongs to the architecture.*

**Who may seal.** Sealing requires authority. The instruction `CSeal cd, cs1, cs2` seals the capability in `cs1` with the type given by the *address* of a second capability `cs2`, and `cs2` must authorise it: it must be tagged and unsealed, carry the Permit_Seal permission, and its address must lie inside its own bounds. The result is tagged only if every condition holds and `cs1` was not already sealed. So a capability with Permit_Seal and bounds $[32, 48)$ is a key ring for exactly the sixteen types 32 to 47, and the address picks which key is in use. With the address at 42, `CSeal` produces type 42; moving the address to 50, outside the bounds, produces an untagged result.

**Who may unseal.** `CUnseal cd, cs1, cs2` reverses the operation. Now `cs2` needs Permit_Unseal, its address must again lie within its bounds, and that address must equal the otype of the sealed `cs1`. One more detail matters for compartments: the Global permission of the result is the AND of the two inputs, so unsealing with a local authority yields a local capability.

**The reserved types.** The architecture keeps the top of the type space for itself. With an 18-bit field the values run from 0 to $2^{18} - 1 = 262143$. The all-ones value 262143 means unsealed, 262142 marks a sentry (next section), and two more values are set aside for experimental features; the ISA's table marks the twelve values below those as reserved as well. The CHERI-RISC-V reference model enforces only the top four, so in that model software may seal with types 0 up to $262143 - 4 = 262139$, and `CSeal` with a larger type yields an untagged capability.

The chapter's first program is a small Python model of these rules. Its sealing and unsealing functions are a direct transcription of the conditions above.

```python id="seal-core"
def cseal(cs1, cs2):
    """cd = cs1 sealed with type cs2.addr; the tag is cleared when cs2 cannot authorise it."""
    ok = cs2.tag and not cs2.sealed() and "S" in cs2.perms
    ok = ok and in_bounds(cs2, cs2.addr) and cs2.addr <= MAX_OTYPE
    ok = ok and cs1.tag and not cs1.sealed()
    return cs1.copy(otype=cs2.addr, tag=bool(ok))


def cunseal(cs1, cs2):
    """cd = cs1 unsealed; cs2 needs Permit_Unseal and an address equal to cs1's type."""
    ok = cs2.tag and not cs2.sealed() and "U" in cs2.perms
    ok = ok and in_bounds(cs2, cs2.addr) and cs2.addr == cs1.otype
    ok = ok and cs1.tag and cs1.sealed() and cs1.otype <= MAX_OTYPE
    return cs1.copy(otype=UNSEALED, tag=bool(ok))
```

The program builds a sealing authority with bounds $[32, 48)$ and address 42, a code capability for the range `[0x4000, 0x5000)` with permissions read, execute and Permit_Invoke (shown as `IRX`), and a data capability for `[0x8000, 0x8400)` with read, write and Permit_Invoke (`IRW`). It seals both and then tries the operations above. The first six lines of its output:

```text id="seal-out-1"
sealed code : [0x4000, 0x5000) addr 0x4000 IRX sealed otype 42
sealed data : [0x8000, 0x8400) addr 0x8000 IRW sealed otype 42
load via sealed data: seal violation
CUnseal with address 42: [0x8000, 0x8400) addr 0x8000 IRW unsealed
CUnseal with address 43: untagged
CSeal with address 50   : untagged
```

A load through the sealed data capability faults even though it has the read permission and its address is in bounds. Unsealing with the right key restores the pointer; the wrong key gives nothing, and a sealing attempt from outside the authority's bounds gives nothing.

<details><summary>Full program</summary>

```python title="seal.py"
"""A small model of CHERI sealing: CSeal, CUnseal, CSealEntry, CJALR and CInvoke.

The capability has the fields of CHERI I (tag, base, top, address, permissions) plus an
object type. The rules follow the CHERI ISA: a sealed capability is immutable and cannot be
dereferenced; sealing and unsealing need an authorising capability whose address names the
type; a sentry is unsealed by the jump that uses it; CInvoke opens a sealed pair atomically.
"""

OTYPE_BITS = 18                       # the 128-bit CHERI-RISC-V format
UNSEALED = 2**OTYPE_BITS - 1          # all ones
SENTRY = 2**OTYPE_BITS - 2
RESERVED = 4                          # the top four type values belong to the architecture
MAX_OTYPE = UNSEALED - RESERVED


class Cap:
    def __init__(self, base, top, addr, perms, otype=UNSEALED, tag=True):
        self.base, self.top, self.addr = base, top, addr
        self.perms, self.otype, self.tag = set(perms), otype, tag

    def sealed(self):
        return self.otype != UNSEALED

    def copy(self, **changes):
        c = Cap(self.base, self.top, self.addr, self.perms, self.otype, self.tag)
        for k, v in changes.items():
            setattr(c, k, v)
        return c

    def __str__(self):
        if not self.tag:
            return "untagged"
        kind = "unsealed" if not self.sealed() else "sentry" if self.otype == SENTRY else "sealed otype %d" % self.otype
        return "[%#x, %#x) addr %#x %s %s" % (self.base, self.top, self.addr, "".join(sorted(self.perms)), kind)


def in_bounds(c, a):
    return c.base <= a < c.top


def cseal(cs1, cs2):
    """cd = cs1 sealed with type cs2.addr; the tag is cleared when cs2 cannot authorise it."""
    ok = cs2.tag and not cs2.sealed() and "S" in cs2.perms
    ok = ok and in_bounds(cs2, cs2.addr) and cs2.addr <= MAX_OTYPE
    ok = ok and cs1.tag and not cs1.sealed()
    return cs1.copy(otype=cs2.addr, tag=bool(ok))


def cunseal(cs1, cs2):
    """cd = cs1 unsealed; cs2 needs Permit_Unseal and an address equal to cs1's type."""
    ok = cs2.tag and not cs2.sealed() and "U" in cs2.perms
    ok = ok and in_bounds(cs2, cs2.addr) and cs2.addr == cs1.otype
    ok = ok and cs1.tag and cs1.sealed() and cs1.otype <= MAX_OTYPE
    return cs1.copy(otype=UNSEALED, tag=bool(ok))


def cseal_entry(cs1):
    """Any executable capability may become a sentry; no authority is needed."""
    return cs1.copy(otype=SENTRY, tag=cs1.tag and not cs1.sealed())


def load(c):
    """A load through c: the fault name, or 'ok'."""
    if not c.tag:
        return "tag violation"
    if c.sealed():
        return "seal violation"
    if "R" not in c.perms:
        return "permit-load violation"
    if not in_bounds(c, c.addr):
        return "length violation"
    return "ok"


def cjalr(target, pcc, imm=0):
    """Jump through target; return (fault or None, new PCC, link capability)."""
    if not target.tag:
        return "tag violation", None, None
    if target.sealed() and (target.otype != SENTRY or imm != 0):
        return "seal violation", None, None
    if "X" not in target.perms:
        return "permit-execute violation", None, None
    if not in_bounds(target, target.addr + imm):
        return "length violation", None, None
    link = cseal_entry(pcc.copy(addr=pcc.addr + 4))
    return None, target.copy(otype=UNSEALED, addr=target.addr + imm), link


def cinvoke(code, data):
    """The sealed-pair call: every check in the order the ISA applies them."""
    for cap, name in ((code, "code"), (data, "data")):
        if not cap.tag:
            return "tag violation on the %s capability" % name
    for cap, name in ((code, "code"), (data, "data")):
        if not cap.sealed() or cap.otype > MAX_OTYPE:
            return "seal violation on the %s capability" % name
    if code.otype != data.otype:
        return "type violation (%d vs %d)" % (code.otype, data.otype)
    for cap, name in ((code, "code"), (data, "data")):
        if "I" not in cap.perms:
            return "permit-invoke violation on the %s capability" % name
    if "X" not in code.perms:
        return "permit-execute violation on the code capability"
    if "X" in data.perms:
        return "permit-execute violation on the data capability"
    if not in_bounds(code, code.addr):
        return "length violation on the code capability"
    pcc = code.copy(otype=UNSEALED)
    idc = data.copy(otype=UNSEALED)
    return "enter: PCC = %s; c31 = %s" % (pcc, idc)


if __name__ == "__main__":
    # a sealing authority for types 32 to 47, pointing at type 42
    sealer = Cap(32, 48, 42, "SU")
    code = Cap(0x4000, 0x5000, 0x4000, "RXI")       # the compartment's code
    data = Cap(0x8000, 0x8400, 0x8000, "RWI")       # its private data
    scode, sdata = cseal(code, sealer), cseal(data, sealer)
    print("sealed code :", scode)
    print("sealed data :", sdata)
    print("load via sealed data:", load(sdata))
    print("CUnseal with address 42:", cunseal(sdata, sealer))
    print("CUnseal with address 43:", cunseal(sdata, sealer.copy(addr=43)))
    print("CSeal with address 50   :", cseal(data, sealer.copy(addr=50)))
    print("CInvoke(code, data) ->", cinvoke(scode, sdata))
    other = cseal(data, sealer.copy(addr=43))
    print("CInvoke(code, other)->", cinvoke(scode, other))
    print("CInvoke(data, code) ->", cinvoke(sdata, scode))
    # sentries
    fn = cseal_entry(Cap(0x4000, 0x5000, 0x4100, "RX"))
    pcc = Cap(0x1000, 0x2000, 0x1230, "RX")
    print("sentry      :", fn)
    print("load via sentry:", load(fn))
    fault, newpcc, link = cjalr(fn, pcc)
    print("CJALR sentry:", fault or "ok", "| PCC =", newpcc, "| link =", link)
    print("CJALR sentry, offset 8:", cjalr(fn, pcc, 8)[0])
    print("CJALR sealed otype 42 :", cjalr(scode, pcc)[0])
```

</details>

> [!DEEPER] Going deeper: why the type comes from an address
>
> Using the address of the authorising capability as the type means that type authority is delegated with the same instruction set as memory authority. A supervisor that holds Permit_Seal over $[0, 262140)$ can hand a library the sub-range $[32, 48)$ with `CSetBounds`, and monotonicity guarantees the library cannot widen it back. Nothing new had to be invented for type management: the bounds machinery of CHERI I does the job, and a sealing capability can be stored, passed and revoked like any other.

<Quiz id="q1" />

<Quiz id="q2" />

## Sentries: code pointers that can only be entered {#sentries}

A function pointer in C is a plain address, and that is why it is such a popular target: overwrite it and the next indirect call goes wherever the attacker wants. With CHERI an attacker cannot forge a code capability, but a program that holds an unsealed code capability can still read instructions through it, adjust its address to land in the middle of a function, or derive a pointer to any byte of the code it covers.

A **sentry** (sealed entry capability) removes those options. It is a code capability sealed with the reserved type 262142. Like any sealed capability it can neither be dereferenced nor modified. Unlike a capability sealed with a software type, it needs no key to open: the jump instruction unseals it. `CJALR` checks that the target is tagged and executable, that its address lies in bounds, and, if the target is sealed, that it is a sentry *and* the immediate offset is zero; a sentry with a non-zero offset, or a capability sealed with any other type, raises a seal violation. If the checks pass, the unsealed capability becomes the new [program counter capability](/cheri-capabilities#pure-vs-hybrid), PCC, and execution starts at the sentry's address and nowhere else. The idea is older than CHERI: the M-machine of Carter, Keckler and Dally (ASPLOS 1994) had "enter capabilities" with the same one-way property.

Creating a sentry needs no authority at all. `CSealEntry cd, cs1` turns any executable capability into one, keeping its bounds, permissions and address. CHERI-RISC-V also creates sentries by itself: every jump-and-link, `CJAL` or `CJALR`, writes the return capability into the link register already sealed as a sentry. The callee can return through it and nothing else. It cannot read the caller's code through it, cannot move it to a different return address, and cannot store it somewhere and later load it as a data pointer.

![A call and return drawn as a timeline between a caller box and a callee box. Step 1: the caller holds a sentry to the callee's entry at 0x4100 and executes CJALR. Step 2: the hardware unseals the sentry into PCC and writes a sealed return sentry for 0x1234 into the link register. Step 3: the callee runs; a load through the return sentry is marked as a seal violation and an attempt to move its address to 0x1240 is marked as untagged. Step 4: CJALR through the return sentry, with zero offset, returns to 0x1234 exactly.](figures/sentry-return.svg)

*Figure 2. A sentry can be entered and nothing else. The return capability written by the call is itself a sentry, so the callee can return only to where the caller left off.*

The model continues with a sentry at address `0x4100` inside `[0x4000, 0x5000)` and a caller whose PCC sits at `0x1230`:

```text id="seal-out-2"
sentry      : [0x4000, 0x5000) addr 0x4100 RX sentry
load via sentry: seal violation
CJALR sentry: ok | PCC = [0x4000, 0x5000) addr 0x4100 RX unsealed | link = [0x1000, 0x2000) addr 0x1234 RX sentry
CJALR sentry, offset 8: seal violation
CJALR sealed otype 42 : seal violation
```

The link capability points at `0x1234`, the instruction after the 4-byte `CJALR`, and comes out sealed as a sentry. What a sentry does for control flow is the capability version of what a shadow stack and landing pads do with separate mechanisms: the return address cannot be rewritten, and an indirect call lands only on an entry point that somebody deliberately published. The difference is that here the guarantee rides on the pointer itself, so it holds wherever the pointer travels, including through memory an attacker can write.

> [!DEEPER] Going deeper: sentries and the kernel
>
> Signal handlers and other callbacks are function pointers that user code hands to the kernel. If the kernel had to unseal them, it would need an unsealing authority for user types, and a mistake there would leak that authority. The CHERI ISA therefore lets an exception return unseal a sentry when it installs the handler's capability into PCC, exactly as a jump does, so the kernel never holds an unsealed version. The same report notes a second benefit of sealing the link register on every call: fewer unsealed code capabilities in registers means fewer gadgets for code-reuse attacks.

<Quiz id="q3" />

## A compartment call, step by step {#compartment-call}

A compartment is a piece of code with private data that other code may call but may not inspect. CHERI builds it from a **sealed pair**: a code capability and a data capability sealed with the same software type. The caller holds both, but, as tokens, neither is usable on its own. The instruction `CInvoke cs1, cs2` opens them together, atomically, and only into the callee's own instruction stream. Its checks run in a fixed order:

| Check | Failure |
|---|---|
| Both capabilities are tagged | tag violation |
| Both are sealed with a software type (no reserved type) | seal violation |
| The two otypes are equal | type violation |
| Both carry Permit_Invoke | permit-invoke violation |
| The code capability is executable, the data capability is not | permit-execute violation |
| The code capability's address lies within its bounds | length violation |

If all pass, the unsealed code capability becomes PCC and the unsealed data capability is written into capability register 31, the invoked data capability or IDC. Execution continues at the code capability's address, which is the compartment's entry point. The callee finds its private data in register 31 and nothing else of the caller's environment has changed.

![Three columns labelled caller, hardware and callee. The caller holds a sealed code capability for 0x4000 to 0x5000 and a sealed data capability for 0x8000 to 0x8400, both with type 42, and issues CInvoke. The hardware column lists the checks: tags, both sealed, types equal, Permit_Invoke on both, code executable and data not, address in bounds. The callee column shows PCC set to the unsealed code capability at 0x4000 and c31 set to the unsealed data capability; the callee's entry code then saves the caller's return sentry, switches to its own stack and clears the other registers.](figures/compartment-call.svg)

*Figure 3. CInvoke opens a sealed pair only if the two halves match and only into the callee's entry point. The callee's own entry code completes the switch.*

The model's compartment is the pair sealed in the previous section: the code capability `[0x4000, 0x5000)` and the data capability `[0x8000, 0x8400)`, both with type 42.

```text id="seal-out-3"
CInvoke(code, data) -> enter: PCC = [0x4000, 0x5000) addr 0x4000 IRX unsealed; c31 = [0x8000, 0x8400) addr 0x8000 IRW unsealed
CInvoke(code, other)-> type violation (42 vs 43)
CInvoke(data, code) -> permit-execute violation on the code capability
```

The second line pairs the code with a data capability sealed as type 43 by a neighbour with the same key ring: the types differ, so the call faults before any permission is examined. The third swaps the operands; the "code" operand is now a non-executable data capability and the fifth check fails. An attacker who holds one half of a pair, or two halves of different compartments, gets nothing from `CInvoke`.

**What the hardware does not do.** `CInvoke` is a single instruction and it only changes PCC and register 31. Everything else that makes a compartment switch safe is done by the callee's entry code, a short trusted trampoline that runs before the compartment's real function:

1. It saves the caller's return sentry and any callee-saved registers that must survive, typically in a per-thread trusted stack that only the trampoline can reach.
2. It installs the compartment's own stack capability, so the callee never writes through the caller's stack pointer.
3. It clears every register that is not an argument, so no stray capability of the caller leaks in.
4. It then jumps to the function. The return path reverses the steps and ends with a `CJALR` through the saved sentry, which puts control back at the instruction after the call.

The [local and global permissions](/cheri-capabilities#permissions) from CHERI I are what keep a stack pointer from escaping during the call. A stack capability is local, and local capabilities can only be stored through a capability that has Permit_Store_Local_Capability. The trampoline gives the callee a stack with that permission and withholds it from heap and global memory, so a callee that receives a pointer into the caller's stack as an argument can use it during the call but cannot park a copy where it would outlive the call. The CHERIoT RTOS makes this trampoline, the *switcher*, the only holder of the unsealing key for all compartments; [the next chapter](/cheriot-for-microcontrollers#call) follows it step by step.

> [!DEEPER] Going deeper: sealing in the RISC-V standardisation of CHERI
>
> The sealed pair and `CInvoke` come from the Cambridge research architecture. The RISC-V specification for CHERI, still a draft at the time of writing, keeps the idea of a capability type but defines only two values: 0 for an unsealed capability and 1 for a sealed entry capability, which serves both as a call target and as a return target. There is no sealing by software type and no `CInvoke`; compartment switching is built from sentries and a trusted switcher, as CHERIoT does, and the draft notes that further type values may be added later, for example to tell call sentries from return sentries. The research design is still the right one to learn first, because it shows every check that a compartment boundary needs, whichever instruction performs it.

**The cost.** The invoke itself is a single instruction, a jump with the checks above added. The trampoline is where the time goes: saving and clearing registers, switching stacks and, in a full RTOS, zeroing the stack region the callee will use. The published per-call numbers belong to the particular switcher measured, so they appear in the [CHERIoT chapter](/cheriot-for-microcontrollers#call) with their source.

<Quiz id="q4" />

## Why bounds do not stop a dangling pointer {#use-after-free}

Spatial safety is a statement about one allocation: the capability returned by `malloc` reaches exactly the bytes of that allocation and no others. Temporal safety is a statement about time: after `free`, no capability may reach the allocation at all. Bounds give the first and say nothing about the second.

Consider a 48-byte object `a` allocated at `0x1000`, so its capability has bounds `[0x1000, 0x1030)`. The program stores that capability on its stack, frees `a`, and later allocates a 32-byte object `d`. An ordinary allocator reuses the lowest free chunk and hands back a capability with bounds `[0x1000, 0x1020)`. The stale capability on the stack is still tagged, still has bounds `[0x1000, 0x1030)`, and every byte of `d` lies inside them. A write through the stale pointer corrupts `d`, with no bounds fault, because from the hardware's point of view nothing is out of bounds. A double free fails for the same reason: `free` receives a tagged capability with plausible bounds and cannot tell that the chunk is already free unless the allocator keeps its own bookkeeping, and that bookkeeping is exactly what heap exploits attack.

![Memory from 0x1000 to 0x1040 drawn as a bar. In the top row object a occupies 0x1000 to 0x1030 and a stale capability on the stack points at it. In the bottom row, after free and a new malloc, object d occupies 0x1000 to 0x1020; the same stale capability with bounds 0x1000 to 0x1030 still covers d entirely, and a second new capability for d, with bounds 0x1000 to 0x1020, covers only d. The overlap is shaded and labelled alias.](figures/dangling-alias.svg)

*Figure 4. After reuse, the stale capability and the new one alias the same bytes, and both pass every spatial check.*

The two properties CHERI I established are what make a fix possible. Capabilities [cannot be forged](/cheri-capabilities#tag), so every pointer to `a` was derived from the one `malloc` returned. And because [derivation only narrows](/cheri-capabilities#monotonicity), every such derived capability has its base inside `a`'s original range, however far its address has been moved. A revoker therefore knows exactly what to look for: tagged capabilities whose base falls in freed memory. In a program with raw integer pointers there is no way to tell a stale pointer from an integer that happens to hold a heap address, which is why garbage collectors for C are conservative and why software temporal-safety schemes keep lists of pointer locations.

<Quiz id="q5" />

## Quarantine and sweep: revocation {#revocation}

In 2019 Xia and colleagues at Cambridge published CHERIvoke (MICRO 2019), the first design and cost analysis of heap temporal safety built on CHERI tags. The idea has three parts.

1. **Quarantine.** `free` does not return a chunk to the free list. It parks the chunk in a quarantine buffer, so no new object can be placed there yet.
2. **Shadow map.** The allocator keeps one bit for every 16-byte granule of the heap, and sets the bits of every quarantined chunk. The map costs $1/128$ of the heap: 16 bytes of heap per bit, 8 bits per byte.
3. **Sweep.** When the quarantine is full, a sweep visits every memory location that can hold a capability, which means the heap itself, the stack, global data and the register files. For each tagged capability whose base points into the heap, it looks up the shadow bit of that base; if the bit is set, it clears the tag in place. When the sweep ends, the shadow bits are cleared and the quarantined chunks join the free list.

After the sweep there is no tagged capability anywhere whose base lies in the released memory, so the next object placed there has no aliases. The check uses the base rather than the current address because of monotonicity: an attacker can move a stale pointer's address out of the freed region, but cannot move its base.

![Four panels. Panel 1, before free: a 256-byte heap in sixteen granules holds objects a (granules 0 to 2), b (granule 3) and c (granules 4 to 10); capabilities on a stack and in a global point to them, and a capability stored inside c points into a. The shadow row is all zeros. Panel 2, after free of a and b: granules 0 to 3 are shaded quarantine and the shadow row reads 1111 followed by twelve zeros; the stale capabilities are still tagged. Panel 3, the sweep: each slot is visited, the base of each capability is looked up in the shadow row, and the three capabilities into a and b have their tag cleared while the capability to c survives. Panel 4: the shadow row is all zeros again, granules 0 to 3 are free, and a new object d occupies granules 0 and 1 with a fresh capability only.](figures/quarantine-sweep.svg)

*Figure 5. One cycle of CHERIvoke on the toy heap: free paints the shadow map, the sweep clears tags of capabilities whose base is painted, then the memory is released.*

The second program runs this cycle on a 256-byte heap with 16 granules and a quarantine limit of a quarter of the heap, 64 bytes. Memory that can hold capabilities is a dictionary of named slots. The sweep is the heart of it:

```python id="sweep-core"
    def sweep(self, memory):
        self.sweeps += 1
        killed = []
        for where, slot in memory.items():
            if isinstance(slot, Cap) and slot.tag:
                if HEAP_BASE <= slot.base < HEAP_BASE + HEAP_SIZE and self.shadow[self.granule(slot.base)]:
                    slot.tag = False                # the revocation: tag cleared in place
                    killed.append("%s at %s" % (slot.name, where))
        for base, length in self.quarantine:
            for g in range(self.granule(base), self.granule(base + length)):
                self.shadow[g] = 0                  # unpaint
            self.free.append((base, length))
        self.free.sort()
        released = self.quarantined()
        self.quarantine = []
        return "sweep %d: scanned %d slots, cleared %d tag(s): %s; released %d bytes" % (
            self.sweeps, len(memory), len(killed),
            ", ".join(killed) or "none", released)
```

The program allocates `a` (40 bytes, rounded up to 48), `b` (16 bytes) and `c` (100 bytes, rounded up to 112), stores their capabilities on the stack and in a global, and stores inside `c` a capability `a2` that points 16 bytes into `a`. Then it frees `a` and `b`:

```text id="revoke-out"
malloc -> a [0x1000, 0x1030) tagged
malloc -> b [0x1030, 0x1040) tagged
malloc -> c [0x1040, 0x10b0) tagged
shadow: 0000000000000000
free(a): quarantined 48 bytes (quarantine 48/64)
shadow: 1110000000000000
stack+0 after free: a [0x1000, 0x1030) tagged
free(b): quarantined 16 bytes (quarantine 64/64)
sweep 1: scanned 5 slots, cleared 3 tag(s): a at stack+0, b at stack+16, a2 at heap c+0; released 64 bytes
shadow: 0000000000000000
stack+0   : a [0x1000, 0x1030) UNTAGGED
stack+16  : b [0x1030, 0x1040) UNTAGGED
global g  : c [0x1040, 0x10b0) tagged
heap c+0  : a2 [0x1010, 0x1018) UNTAGGED
free(a): rejected, untagged
malloc -> d [0x1000, 0x1020) tagged | reuses a's old granules: True
shadow bitmap: 16 bits = 2 bytes for a 256-byte heap (1/128)
```

<details><summary>Full program</summary>

```python title="revoke.py"
"""Quarantine and sweeping revocation on a toy CHERI heap.

The heap is 256 bytes in 16 granules of 16 bytes; one shadow bit per granule says "in quarantine".
Memory that can hold capabilities (the heap itself, a stack and a global area) is a list of slots,
each holding a capability or plain data. free() moves a chunk into quarantine and paints its shadow
bits; when the quarantine reaches a quarter of the heap, a sweep visits every slot and clears the
tag of every capability whose base lies in a painted granule; the painted chunks then return to the
free list. The model is deterministic and has no randomness.
"""

HEAP_BASE, HEAP_SIZE, GRANULE = 0x1000, 256, 16
GRANULES = HEAP_SIZE // GRANULE
QUARANTINE_LIMIT = HEAP_SIZE // 4


class Cap:
    def __init__(self, base, length, name):
        self.base, self.top, self.addr, self.tag, self.name = base, base + length, base, True, name

    def __str__(self):
        return "%s [%#x, %#x) %s" % (self.name, self.base, self.top, "tagged" if self.tag else "UNTAGGED")


class Heap:
    def __init__(self):
        self.free = [(HEAP_BASE, HEAP_SIZE)]        # (base, length) chunks, first fit
        self.live = {}                              # base -> length
        self.quarantine = []                        # (base, length)
        self.shadow = [0] * GRANULES
        self.sweeps = 0

    def granule(self, address):
        return (address - HEAP_BASE) // GRANULE

    def malloc(self, length, name):
        length = -(-length // GRANULE) * GRANULE     # round up to whole granules
        for i, (base, size) in enumerate(self.free):
            if size >= length:
                self.free[i] = (base + length, size - length)
                if size == length:
                    del self.free[i]
                self.live[base] = length
                return Cap(base, length, name)
        raise MemoryError("out of heap")

    def free_(self, cap, memory):
        if not cap.tag or cap.base not in self.live:
            return "free(%s): rejected, %s" % (cap.name, "untagged" if not cap.tag else "not a live allocation")
        length = self.live.pop(cap.base)
        self.quarantine.append((cap.base, length))
        for g in range(self.granule(cap.base), self.granule(cap.base + length)):
            self.shadow[g] = 1                      # paint
        note = "free(%s): quarantined %d bytes (quarantine %d/%d)" % (cap.name, length, self.quarantined(), QUARANTINE_LIMIT)
        if self.quarantined() >= QUARANTINE_LIMIT:
            note += "\n" + self.sweep(memory)
        return note

    def quarantined(self):
        return sum(length for _, length in self.quarantine)

    def sweep(self, memory):
        self.sweeps += 1
        killed = []
        for where, slot in memory.items():
            if isinstance(slot, Cap) and slot.tag:
                if HEAP_BASE <= slot.base < HEAP_BASE + HEAP_SIZE and self.shadow[self.granule(slot.base)]:
                    slot.tag = False                # the revocation: tag cleared in place
                    killed.append("%s at %s" % (slot.name, where))
        for base, length in self.quarantine:
            for g in range(self.granule(base), self.granule(base + length)):
                self.shadow[g] = 0                  # unpaint
            self.free.append((base, length))
        self.free.sort()
        released = self.quarantined()
        self.quarantine = []
        return "sweep %d: scanned %d slots, cleared %d tag(s): %s; released %d bytes" % (
            self.sweeps, len(memory), len(killed),
            ", ".join(killed) or "none", released)


if __name__ == "__main__":
    heap = Heap()
    memory = {}                                     # slots that may hold capabilities
    a = heap.malloc(40, "a")                        # rounds up to 48
    b = heap.malloc(16, "b")
    c = heap.malloc(100, "c")                       # rounds up to 112
    memory["stack+0"], memory["stack+16"], memory["global g"] = a, b, c
    memory["heap c+0"] = Cap(a.base + 16, 8, "a2")  # a pointer into the middle of a, stored inside c
    memory["heap c+16"] = 12345                     # plain data
    for cap in (a, b, c):
        print("malloc ->", cap)
    print("shadow:", "".join(map(str, heap.shadow)))
    print(heap.free_(a, memory))
    print("shadow:", "".join(map(str, heap.shadow)))
    print("stack+0 after free:", memory["stack+0"])
    print(heap.free_(b, memory))
    print("shadow:", "".join(map(str, heap.shadow)))
    for where in ("stack+0", "stack+16", "global g", "heap c+0"):
        print("%-9s : %s" % (where, memory[where]))
    print(heap.free_(a, memory))                    # a double free through the dead capability
    d = heap.malloc(32, "d")
    print("malloc ->", d, "| reuses a's old granules:", d.base == a.base)
    bits = GRANULES
    print("shadow bitmap: %d bits = %d bytes for a %d-byte heap (1/%d)" % (bits, bits // 8, HEAP_SIZE, HEAP_SIZE // (bits // 8)))
```

</details>

Three things in this run deserve a second look. After `free(a)` the stale capability on the stack is still tagged; quarantine alone changes nothing about pointers, it only stops reuse. The capability `a2`, whose address is in the middle of `a`, is found through its base and dies with the others, while `c`'s capability, whose base lies in an unpainted granule, survives untouched. And the second `free(a)` is refused by the allocator with no bookkeeping at all, because the capability it receives is untagged; the double free has become a tag fault rather than a corrupted free list.

**What it costs.** Two quantities govern the cost: how much memory a sweep must read, and how often a sweep happens. The sweep reads everything that may contain capabilities, at roughly memory bandwidth. Its frequency is set by the free rate divided by the quarantine size: a program that frees 50 MiB per second against a quarantine limit of 100 MiB forces a sweep every 2 seconds. If each sweep reads 1 GiB at 10 GiB/s, it takes 0.1 s, and the sweeping overhead is $0.1 / 2 = 0.05$, that is 5 percent of run time. Doubling the quarantine halves the frequency at the price of memory. CHERIvoke set the limit at a quarter of the heap and, running SPEC CPU2006 programs with a quarantining allocator and a model of the sweep on an x86 machine, reported an average execution-time overhead of 4.7 percent with a maximum of 51 percent, and 12.5 percent more memory on average, with the shadow map below 1 percent of the heap.

<Quiz id="q6" />

<Quiz id="q7" />

## Cornucopia: making the sweep cheap {#cornucopia}

CHERIvoke modelled the costs. In 2020 Filardo and colleagues built the full system and called it Cornucopia (IEEE Symposium on Security and Privacy 2020): a kernel revocation service for CheriABI processes on FreeBSD, working with the process's allocator. The division of work follows the three parts above. The allocator keeps the quarantine and paints the shadow bitmap, which lives in a region of the process's own address space mapped by the kernel. When the quarantine fills, the allocator calls the kernel, which sweeps the process's memory and the registers of its stopped threads, and the allocator then clears the bits and releases the chunks. Three optimisations bring the sweep below the simple bandwidth estimate.

- **Skip lines without tags.** A `CLoadTags` instruction returns the tag bits of a whole cache line of capability-sized words without loading the data. A line whose tags are all zero holds no capabilities and is skipped, so plain data costs one tag fetch rather than a full read.
- **Skip pages without capability stores.** The kernel marks each page as *full-clean* once a sweep finds no capabilities in it, and as *sweep-clean* once no capability store has hit it since the last visit. Capability stores to a sweep-clean page trap once, which clears the mark. A page that is both full-clean and sweep-clean cannot contain a stale capability and is skipped entirely.
- **Sweep concurrently.** The first pass runs while the program keeps executing. It then stops the threads and revisits only the pages that accepted capability stores during the first pass, plus the registers, so the pause is short.

On SPEC CPU2006 the authors report a geometric-mean overhead of 5.8 percent when the application thread performs revocation itself and 1.9 percent when revocation is offloaded to a separate thread, with a worst case of 8.9 percent offloaded against 26.2 percent sequential on the hardest benchmark, all with a quarantine of a quarter of the heap and a memory overhead target of 33 percent. On the same benchmark subset they list the published overheads of software schemes that must track pointers without tags: 45 percent for DangSan, 16 percent for pSweeper, 52 percent for Oscar, 18 percent for CRCount and 68 percent for BOGO. On their own FPGA system they also ran AddressSanitizer, which detects rather than prevents the bug, and measured about 100 percent, a figure the paper itself notes is higher than its usual cost on x86.

**The load barrier.** The remaining pause is the final stop-the-world pass, and the authors called it Cornucopia's most pressing limitation. In 2024 the same group published Cornucopia Reloaded (ASPLOS 2024), which replaces the pass with a per-page barrier on capability loads. Each page-table entry carries a *capability load generation* bit that the hardware compares with a generation bit in the core; when they differ, any load of a tagged capability from that page traps. A revocation now begins by flipping the core's bit, after which the first capability load from each page traps once, the kernel sweeps that page, updates its entry and resumes the thread. Pages are swept on demand, in the order the program touches them, and a background sweep finishes the rest; the stale capabilities a thread could load are gone before the load completes. The paper reports that application pauses nearly disappear at no extra wall-clock or CPU-time cost over Cornucopia, with a median of 87 percent of Cornucopia's extra DRAM traffic. The microcontroller version of the same idea, where every capability load checks a revocation bit directly and the sweep is a small background engine, is the *load filter* of CHERIoT, taught in the [next chapter](/cheriot-for-microcontrollers#load-filter).

> [!DEEPER] Going deeper: what revocation does not cover
>
> Revocation as described is about the heap. Stack memory is reused on every call, so a sweep would have to run far too often; CHERI instead relies on stack capabilities being local, which keeps them off the heap and out of globals, and on zeroing the stack region a callee receives, as the CHERIoT switcher does. Quarantine also prevents reuse but does not erase the freed data, so a later reader of the chunk, once it is reallocated, sees the previous contents. Cornucopia measured zeroing on allocation at up to 3.3 percent of cycles on its worst benchmark. Finally, the shadow bitmap and the quarantine list are allocator metadata: a bug that lets an attacker clear a shadow bit before the sweep leaves the corresponding pointers alive, which is the thread the fault chapter picks up.

## What a fault does to a sealed or revoked capability {#faults}

Everything above assumes the bits of a capability stay what the hardware wrote. Physical fault injection, a voltage glitch or a laser pulse that flips a bit or skips an instruction, breaks that assumption, and two 2026 preprints asked what then happens to CHERI. Schreyer, working in a QEMU emulation of pure-capability CHERI-RISC-V, showed that one or two faults in capability metadata are enough for a buffer overflow, a control-flow hijack, a data-only attack or a use after free, and that skipping the metadata check on a capability store gives a control-flow hijack or a data-only attack with as little as one fault; the study also found that sentries raise the bar, because a control-flow attacker must supply a tagged capability or spend a second fault to restore a tag. Thoma, Malenko, Yan and Shaw, in a Spike-based simulator study, analysed faults on capabilities and on the capability-management instructions, showed attacks that still break the memory-safety guarantees, and evaluated countermeasures; they conclude that CHERI raises the bar for fault attacks without preventing them. Schreyer proposes error-correcting codes on capability memory, authentication codes over capability fields, redundant execution of the checks and integrity verification of the revocation bitmap. The sealing and revocation guarantees of this chapter therefore hold against software, and [the fault chapter](/faults-against-pmp-and-isolation) treats the physical attacker in full.

## CHERI revocation and memory tagging side by side {#vs-mte}

An interviewer who hears "CHERI stops use after free" will ask how that compares with Arm's Memory Tagging Extension, which also targets temporal bugs and ships in phones today. The mechanisms are different in kind. MTE stores a 4-bit tag with every 16-byte granule of memory and a copy of the tag in the top byte of the pointer; a load or store faults when the two disagree. An allocator gives each new object a fresh colour, so a stale pointer usually carries the wrong one. With 16 colours, a stale pointer that reaches a reallocated granule still matches with probability $1/16$, about 6 percent, and the attacker who can retry picks the lucky attempt. CHERI revocation is deterministic: after the sweep, no tagged capability to the freed memory exists anywhere, so there is nothing to retry. The price is the sweep, and the quarantine memory that spaces sweeps out; MTE pays instead with tag storage on every byte of memory and a tag check on every access. Spatially the two also differ: MTE detects an overflow only when it crosses into a granule of another colour, while a CHERI bounds check is exact to the byte. The [memory tagging chapter](/memory-tagging-mte-and-adi) later in the series works through MTE's modes and detection probabilities on their own terms.

<Quiz id="q8" />

**Problem.** A server keeps a 512 MiB heap and frees on average 32 MiB of objects per second. Its revoker uses CHERIvoke's policy: a sweep starts when the quarantine reaches one quarter of the heap, and a sweep reads 2 GiB of capability-bearing memory at 8 GiB/s. What fraction of run time goes to sweeping, and how large is the shadow bitmap?

> [!SOLUTION] Show solution
>
> 1. The quarantine limit is a quarter of the heap:
>
>    $$
>    512 / 4 = 128 \text{ MiB}.
>    $$
>
> 2. At 32 MiB freed per second the quarantine fills every
>
>    $$
>    128 / 32 = 4 \text{ s}.
>    $$
>
> 3. One sweep reads 2 GiB at 8 GiB/s and takes $2 / 8 = 0.25$ s, so sweeping takes
>
>    $$
>    0.25 / 4 = 0.0625 = 6.25 \text{ percent}
>    $$
>
>    of run time.
>
> 4. The shadow bitmap holds one bit per 16-byte granule, so it is $1/128$ of the heap:
>
>    $$
>    512 \text{ MiB} / 128 = 4 \text{ MiB}.
>    $$
>
> Doubling the quarantine to half the heap would halve the sweep rate and the overhead, at the cost of 256 MiB held back from reuse.

## Sources {#sources}

- R. N. M. Watson et al., "Capability Hardware Enhanced RISC Instructions: CHERI Instruction-Set Architecture (Version 9)", University of Cambridge Computer Laboratory technical report UCAM-CL-TR-987, 2023: the object type field and its reserved values, the sealing permissions, and the CSeal, CUnseal, CSealEntry, CJALR and CInvoke semantics.
- H. Xia, J. Woodruff, S. Ainsworth, N. W. Filardo, M. Roe, A. Richardson, P. Rugg, P. G. Neumann, S. W. Moore, R. N. M. Watson and T. M. Jones, "CHERIvoke: Characterising Pointer Revocation using CHERI Capabilities for Temporal Memory Safety", MICRO 2019.
- N. W. Filardo, B. F. Gutstein, J. Woodruff, S. Ainsworth, L. Paul-Trifu et al., "Cornucopia: Temporal Safety for CHERI Heaps", IEEE Symposium on Security and Privacy 2020.
- N. W. Filardo, B. F. Gutstein, J. Woodruff et al., "Cornucopia Reloaded: Load Barriers for CHERI Heap Temporal Safety", ASPLOS 2024.
- N. P. Carter, S. W. Keckler and W. J. Dally, "Hardware Support for Fast Capability-based Addressing", ASPLOS 1994: the M-machine's enter capabilities.
- E. S. Schreyer, "CHERI under Fault Injection: An Emulation-Based Security Evaluation of Capability Hardware Enhanced RISC Instructions", arXiv preprint, 2026; J. P. Thoma, M. Malenko, Y. Yan and C. Shaw, "Rotten CHERIs: A Comprehensive Study of Faults in CHERI RISC-V", Cryptology ePrint Archive preprint, 2026.
- Arm, "Armv8.5-A Memory Tagging Extension" white paper: the 4-bit tag per 16-byte granule and its copy in the pointer's top byte.
