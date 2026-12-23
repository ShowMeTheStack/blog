---
title: "CFI on x86 and Arm: Intel CET, Arm BTI and Pointer Authentication"
slug: "cet-bti-and-pointer-authentication"
date: "2026-12-23"
updated: "2026-12-23"
description: "Intel CET protects returns with a hardware shadow stack and indirect calls with ENDBR64 landing pads; Arm marks landing pads with BTI and signs pointers with a short MAC hidden in their unused upper bits. This chapter works through each mechanism on small models, computes how many PAC bits a pointer has and what a guess costs, and explains signing gadgets, pointer replay and the PACMAN speculative oracle."
tags: [hardware-security, cfi, intel-cet, shadow-stack, ibt, arm-bti, pointer-authentication, pac, pacman]
series: "Hardware Security"
series_order: 64
teaches: [hws-intel-cet, hws-arm-bti, hws-pointer-authentication, hws-pac-bits-and-keys, hws-pac-limits]
mentions: [hws-shadow-stack-concept, hws-lpad-instruction]
prerequisites: [riscv-zicfiss-shadow-stacks]
merged_from: []
---

The two previous chapters built control-flow integrity into RISC-V with [landing pads](/riscv-zicfilp-landing-pads) and [shadow stacks](/riscv-zicfiss-shadow-stacks). Intel and Arm shipped hardware for the same problem years earlier, and they made different choices. Intel's Control-flow Enforcement Technology (CET) keeps a second, protected copy of every return address and requires a marker instruction at every indirect-branch target. Arm also marks branch targets, with Branch Target Identification (BTI), but protects return addresses and other pointers in a different way: Pointer Authentication (PAC) stores a short cryptographic code inside the pointer itself and checks it before the pointer is used.

This chapter runs each mechanism on a small model and ends with a table comparing the RISC-V, x86 and Arm designs. Pointer authentication gets the most space, because its security rests on numbers the chapter computes: how many bits the code has and how many guesses an attacker gets.

**Prerequisites:** [control-flow integrity](/control-flow-integrity-principles#transfers) for forward and backward edges and [the idea of a shadow stack](/control-flow-integrity-principles#shadow-stacks), and [the Zicfiss chapter](/riscv-zicfiss-shadow-stacks) for how RISC-V protects returns.

## Two edges and three designs {#two-edges}

A [code-reuse attack](/code-reuse-attacks-and-their-defences) corrupts a code pointer and lets the program's own instructions do the rest. [Control-flow integrity](/control-flow-integrity-principles#transfers) checks two kinds of indirect transfer. A **backward edge** is a return, whose correct target is known exactly: the address after the call that created the frame. A **forward edge** is an indirect call or jump through a register, and the hardware can only check that its target is one of the allowed places.

- **RISC-V** uses explicit instructions: `sspush` and `sspopchk` keep a [shadow stack](/riscv-zicfiss-shadow-stacks), and an [`lpad`](/riscv-zicfilp-landing-pads) with a label marks each indirect target.
- **x86 (Intel CET)** builds the shadow stack into `CALL` and `RET`, and marks indirect targets with `ENDBR64`, which carries no label.
- **Arm** marks indirect targets with `BTI`, which says whether a call or a jump may arrive, and protects return addresses and other stored pointers with pointer authentication, which detects a changed pointer without keeping a second copy.

## Intel CET: the shadow stack {#cet-shadow-stack}

CET adds a register, the **shadow-stack pointer** (SSP), and a second stack in memory that ordinary stores cannot write. The ordinary stack keeps its usual contents: saved registers, local arrays and return addresses. The shadow stack holds only return addresses.

- `CALL` pushes the return address on the ordinary stack, as it always has, and also on the shadow stack at SSP.
- `RET` pops the return address from both stacks and compares the two. If they are equal, it returns. If they differ, the processor raises a **control-protection exception**, written #CP (vector 21), with error code 1, which the manual names NEAR-RET.

Take a small example. `main` sits at address 0x1000 and calls a function `f` at 0x2000, and the call pushes the return address 0x1004 on both stacks. Inside `f`, a buggy copy overflows a local buffer and overwrites the saved return address on the ordinary stack with 0x3000, an address the attacker chose. When `f` executes `RET` at 0x2008, it pops 0x3000 from the ordinary stack and 0x1004 from the shadow stack, and the mismatch raises #CP before the jump happens.

![Two columns. Left, the data stack on an ordinary writable page: f's 16-byte buffer, and above it the return address, first 0x1004, then overwritten with 0x3000 by an overflow from the buffer. Right, the shadow stack on a page marked R/W = 0 and D = 1, holding only 0x1004; an ordinary store to it causes a page fault. A CALL at 0x1000 pushes 0x1004 on both. At the bottom, RET at 0x2008 pops 0x3000 and 0x1004, finds them different, and raises #CP with error code 1, NEAR-RET.](figures/cet-shadow-stack.svg)

*Figure 1. The CET shadow stack. The overflow can reach the return address on the data stack but cannot write the shadow stack, so RET detects the change.*

The model below runs this toy program. Each instruction is a pair in a table, and the function `run` follows the two rules above. It also implements the forward-edge check of the [next section](#cet-ibt), which the third run uses.

```python id="cet-core"
def run(r1, smash=None):
    pc, stack, shadow, tracker = 0x1000, [], [], 'IDLE'
    while True:
        op, arg = PROG[pc]
        if tracker == 'WAIT_FOR_ENDBRANCH' and op != 'endbr64':
            raise CP('#CP(ENDBRANCH, code %d) at %#x' % (ENDBRANCH, pc))
        tracker = 'IDLE'
        if op in ('call', 'calli'):
            stack.append(pc + 4)              # CALL pushes the return address on both stacks
            shadow.append(pc + 4)
            if op == 'calli':
                tracker = 'WAIT_FOR_ENDBRANCH'
            pc = arg if op == 'call' else r1
        elif op == 'ret':
            ra, copy = stack.pop(), shadow.pop()
            if ra != copy:                    # RET pops both and compares
                raise CP('#CP(NEAR-RET, code %d) at %#x: return to %#x, shadow copy %#x'
                         % (NEAR_RET, pc, ra, copy))
            pc = ra
        elif op == 'halt':
            return 'halt at %#x, shadow stack empty' % pc if not shadow else 'halt'
        else:
            if op == 'body' and smash is not None:
                stack[-1] = smash             # the bug: an overflow rewrites the saved return address
            pc += 4
```

```text id="cet-out"
normal run:            halt at 0x1008, shadow stack empty
return overwritten:    #CP(NEAR-RET, code 1) at 0x2008: return to 0x3000, shadow copy 0x1004
indirect call 0x2004:  #CP(ENDBRANCH, code 3) at 0x2004
```

<details><summary>Full program</summary>

```python title="cetmodel.py"
"""A toy model of Intel CET: a shadow stack checks returns, an ENDBR tracker checks indirect calls.

The program is the chapter's own: main calls f directly, then calls through register r1. The model
raises a control-protection fault (#CP) with the error code the Intel SDM defines for each case.
"""
NEAR_RET, ENDBRANCH = 1, 3            # #CP error codes


class CP(Exception):
    pass


PROG = {                              # address -> (instruction, operand)
    0x1000: ('call', 0x2000),         # main: call f
    0x1004: ('calli', 'r1'),          #       call through register r1
    0x1008: ('halt', None),
    0x2000: ('endbr64', None),        # f:    the landing pad
    0x2004: ('body', None),           #       f's work (a buggy copy may overwrite the return address)
    0x2008: ('ret', None),
}


def run(r1, smash=None):
    pc, stack, shadow, tracker = 0x1000, [], [], 'IDLE'
    while True:
        op, arg = PROG[pc]
        if tracker == 'WAIT_FOR_ENDBRANCH' and op != 'endbr64':
            raise CP('#CP(ENDBRANCH, code %d) at %#x' % (ENDBRANCH, pc))
        tracker = 'IDLE'
        if op in ('call', 'calli'):
            stack.append(pc + 4)              # CALL pushes the return address on both stacks
            shadow.append(pc + 4)
            if op == 'calli':
                tracker = 'WAIT_FOR_ENDBRANCH'
            pc = arg if op == 'call' else r1
        elif op == 'ret':
            ra, copy = stack.pop(), shadow.pop()
            if ra != copy:                    # RET pops both and compares
                raise CP('#CP(NEAR-RET, code %d) at %#x: return to %#x, shadow copy %#x'
                         % (NEAR_RET, pc, ra, copy))
            pc = ra
        elif op == 'halt':
            return 'halt at %#x, shadow stack empty' % pc if not shadow else 'halt'
        else:
            if op == 'body' and smash is not None:
                stack[-1] = smash             # the bug: an overflow rewrites the saved return address
            pc += 4


def show(label, r1, smash=None):
    try:
        print('%-22s %s' % (label + ':', run(r1, smash)))
    except CP as e:
        print('%-22s %s' % (label + ':', e))


show('normal run', 0x2000)
show('return overwritten', 0x2000, smash=0x3000)
show('indirect call 0x2004', 0x2004)
```

</details>

In the normal run, `main` calls `f` directly and then through register `r1`, and every return matches. In the second run the overflow changes the return address, and the first `RET` raises #CP with code 1.

The compiler emits no extra instructions for returns, because `CALL` and `RET` do the work. The operating system enables CET with bit 23 of CR4, and the shadow stack with bit 0 of the model-specific registers `IA32_U_CET` (user mode) and `IA32_S_CET` (kernel mode). A program gets a shadow stack only if all its code was built to tolerate one, which the toolchain records in each object file. Code that unwinds the stack by hand, such as `longjmp` and C++ exceptions, pops the matching shadow-stack entries with `INCSSP`.

### Shadow-stack pages {#ss-pages}

Ordinary stores must not reach the shadow stack, and CET gets that from the page tables. A shadow-stack page is one whose leaf entry is read-only (R/W = 0) and dirty (D = 1). The processor sets the dirty bit only when it writes a page, so a read-only dirty page was rare before CET, and CET gives that combination the meaning "shadow stack". An ordinary store to such a page faults, and so does a shadow-stack push to an ordinary page. [Zicfiss](/riscv-zicfiss-shadow-stacks#ss-pages) does the same with its own unused combination of permission bits.

A few instructions may write the shadow stack directly. `WRSS` stores to it only if bit 1 of the CET register (WR_SHSTK_EN) is set, which is off by default, for runtimes that must build shadow-stack contents. `WRUSS` lets the kernel write a user shadow stack, and `RDSSP` reads SSP.

### Switching shadow stacks with tokens {#ss-tokens}

Threads and coroutines each need their own shadow stack, so software must be able to move SSP. If SSP could be loaded with any value, an attacker could point it at memory of their choice, so CET lets SSP move only to a place marked by a **restore token**.

A restore token is an 8-byte entry at the top of the target shadow stack. Its value is the address just above the token, with bit 0 set to 1 to mean 64-bit mode. A new shadow stack whose top is at 0x8000 therefore has its token at 0x7ff8, and the token holds 0x8001 as its value. The instruction `RSTORSSP` takes the address of a token, checks that the token's value points just above the token itself, and only then sets SSP to it. A token copied elsewhere fails the check, and only shadow-stack writes or the kernel can create one, so a memory-corruption bug cannot forge it. A failed check raises #CP with error code 4 (RSTORSSP). `SAVEPREVSSP` leaves a token on the old stack so that the program can switch back.

> [!DEEPER] Going deeper
>
> CET also defines shadow stacks for kernel code. An interrupt that enters the kernel switches to a supervisor shadow stack, whose pointer the processor loads from a model-specific register. Each supervisor shadow stack carries a **supervisor shadow-stack token** with a busy bit: on the switch the processor checks that the token points to itself and that the busy bit is 0, and then sets the bit, so a second processor that tries to use the same shadow stack at the same time faults (`SETSSBSY`, which software uses for the same purpose, reports #CP error code 5). For a signal, Linux pushes the old SSP onto the shadow stack in its own token format and checks it on `sigreturn`. Because a fork copies the address space, a shadow-stack page is copied on write like any other page, which forced Linux to keep track of "dirty" with a software bit for ordinary read-only pages, since the hardware dirty bit now has a second meaning.

<Quiz id="q1" />

## Intel CET: indirect branch tracking {#cet-ibt}

Indirect calls and jumps are covered by the second half of CET, **indirect branch tracking** (IBT). The compiler places `ENDBR64` at the start of every function that may be reached indirectly: every function whose address is taken or that is visible outside its file. The processor keeps a two-state tracker.

1. After an indirect `CALL` or `JMP`, the tracker moves from IDLE to WAIT_FOR_ENDBRANCH.
2. The next instruction must be `ENDBR64`, which returns the tracker to IDLE. Any other instruction raises #CP with error code 3, named ENDBRANCH.

In the third run of the model, register `r1` holds 0x2004, just after `f`'s `ENDBR64`. The indirect call finds an ordinary instruction there and raises #CP with code 3. A corrupted function pointer can reach only the start of a marked function, and not the middle of one, where most code-reuse gadgets begin.

![Top: a state diagram with two states, IDLE and WAIT_FOR_ENDBRANCH. An indirect CALL or JMP moves IDLE to WAIT_FOR_ENDBRANCH; an ENDBR64 moves it back to IDLE; any other instruction in WAIT_FOR_ENDBRANCH raises #CP with error code 3. Bottom: f's code at 0x2000 (ENDBR64), 0x2004 (body) and 0x2008 (RET). An indirect call to 0x2000 lands on ENDBR64 and is allowed; an indirect call to 0x2004 lands on the body and faults.](figures/ibt-tracker.svg)

*Figure 2. The IBT tracker. Every legitimate indirect target starts with ENDBR64; a call into the middle of a function faults.*

Three details make IBT practical.

- **Compatibility.** `ENDBR64` is encoded as the four bytes `F3 0F 1E FA`, in a range of the opcode space that older processors execute as a no-operation. The same binary runs on processors with and without CET.
- **Jump tables.** A `switch` compiled to a jump table would need `ENDBR64` at every case. When the compiler has checked the index against the table's bounds, it marks the jump with the NOTRACK prefix, which leaves the tracker in IDLE, if the operating system allows it (bit 4 of the CET register, NO_TRACK_EN).
- **Precision.** IBT has a single class of targets. Any indirect call may reach any function that starts with `ENDBR64`, which in a large program is thousands of functions. The RISC-V [landing pad](/riscv-zicfilp-landing-pads#labels) narrows this with a 20-bit label that the caller must match, and Arm's BTI, next, splits targets into calls and jumps.

<Quiz id="q2" />

## Arm BTI: landing pads with a type {#arm-bti}

Arm added Branch Target Identification in Armv8.5-A. The landing-pad instruction `BTI` comes in four forms: `BTI c` accepts calls, `BTI j` accepts jumps, `BTI jc` accepts both, and plain `BTI` accepts neither. Like `ENDBR64`, all four are encoded in the HINT space of the instruction set, which older Arm cores execute as no-operations.

Two pieces of state make the check work.

- **Guarded pages.** A page is checked only if its page-table entry has the GP bit (bit 50 of a stage 1 descriptor) set. A program built with BTI maps its code with the bit set, and an old library without `BTI` instructions is mapped without it, so the two can share a process.
- **BTYPE.** Each indirect branch writes a two-bit field of the processor state, PSTATE.BTYPE, that says what kind of branch it was. `BLR` (branch with link, an indirect call) sets 10. `BR` (an indirect jump) through register x16 or x17 sets 01. `BR` through any other register sets 11 when it is executed from a guarded page, and 01 from an unguarded one.

If the target is on a guarded page and BTYPE is not 00, the first instruction there must be a `BTI` form that accepts that BTYPE. Otherwise the processor raises a **Branch Target exception** (exception class 0x0D). The small program below computes the rule for each pair of branch and landing instruction.

```python title="btimodel.py"
"""Which landing instruction accepts which indirect branch on an Arm guarded page (SCTLR_ELx.BT = 1)."""
BRANCHES = [('BLR x5', 0b10), ('BR x16', 0b01), ('BR x5', 0b11)]   # (branch, BTYPE it sets)
LANDINGS = ['BTI', 'BTI c', 'BTI j', 'BTI jc', 'PACIASP', 'ADD']


def accepts(landing, btype, bt=1):
    if landing == 'BTI c':
        return btype != 0b11             # calls, and jumps through x16 or x17
    if landing == 'BTI j':
        return btype != 0b10             # jumps only
    if landing == 'BTI jc':
        return True
    if landing == 'PACIASP':
        return bt == 0 or btype != 0b11  # an implicit BTI c
    return False                         # plain BTI and every other instruction


print(('%-14s' % 'branch BTYPE' + ''.join('%-9s' % x for x in LANDINGS)).rstrip())
for name, btype in BRANCHES:
    row = ['ok' if accepts(x, btype) else 'trap' for x in LANDINGS]
    print(('%-7s %s    ' % (name, format(btype, '02b')) + ''.join('%-9s' % x for x in row)).rstrip())
```

```text id="bti-out"
branch BTYPE  BTI      BTI c    BTI j    BTI jc   PACIASP  ADD
BLR x5  10    trap     ok       trap     ok       ok       trap
BR x16  01    trap     ok       ok       ok       ok       trap
BR x5   11    trap     trap     ok       ok       trap     trap
```

Two entries need explaining. A jump through x16 or x17 is accepted by `BTI c` because linker stubs (the procedure linkage table and long-branch veneers) use these scratch registers to pass a call on to its function, so such a jump is the second half of a call. Every function entry can then use `BTI c`, while a jump through another register cannot enter a function at all. And `PACIASP`, which signs the return address at a function's entry ([below](#pac-idea)), counts as an implicit `BTI c`, so a function that starts with it needs no `BTI`. The `bt` argument models the control bit SCTLR_ELx.BT; when software clears it, `PACIASP` also accepts BTYPE 11.

BTI is finer than IBT and coarser than the RISC-V landing pad with its 20-bit label.

> [!REALRUN] On a real machine
>
> GCC compiles the same small function for both architectures. The function calls through a function pointer, so it saves the return address, and it is visible outside its file, so it may be called indirectly.
>
> ```sh title="cfi_asm.sh"
> cat > hook.c <<'C'
> void (*handler)(int);
> int run(int x) { handler(x); return x + 1; }
> C
> echo '--- x86-64: gcc -O2 -fcf-protection=full'
> gcc -O2 -fcf-protection=full -S -o - hook.c | grep -vE '^\s*\.|^\.|:$'
> gcc -O2 -fcf-protection=full -c hook.c && objdump -d hook.o | grep endbr64
> echo '--- AArch64: gcc -O2 -mbranch-protection=standard'
> aarch64-linux-gnu-gcc -O2 -mbranch-protection=standard -S -o - hook.c | grep -vE '^\s*\.|^\.|:$'
> ```
>
> ```text id="cfi-asm-out"
> --- x86-64: gcc -O2 -fcf-protection=full
> 	endbr64
> 	pushq	%rbx
> 	movl	%edi, %ebx
> 	call	*handler(%rip)
> 	leal	1(%rbx), %eax
> 	popq	%rbx
> 	ret
>    0:	f3 0f 1e fa          	endbr64
> --- AArch64: gcc -O2 -mbranch-protection=standard
> 	hint	25 // paciasp
> 	adrp	x1, .LANCHOR0
> 	stp	x29, x30, [sp, -32]!
> 	mov	x29, sp
> 	ldr	x1, [x1, #:lo12:.LANCHOR0]
> 	str	w0, [sp, 28]
> 	blr	x1
> 	ldr	w0, [sp, 28]
> 	ldp	x29, x30, [sp], 32
> 	hint	29 // autiasp
> 	add	w0, w0, 1
> 	ret
> ```
>
> The x86 function starts with `endbr64`, whose bytes are `F3 0F 1E FA`, and its `ret` needs nothing extra. The Arm function starts with `paciasp`, written as `hint 25` because it lives in the HINT space, and it has no `bti c`, since `paciasp` already serves as one. It signs the link register x30 before `stp` saves it on the stack and checks it with `autiasp` after `ldp` reloads it, just before `ret`.

<Quiz id="q3" />

## Pointer authentication: a MAC inside the pointer {#pac-idea}

Pointer authentication, added in Armv8.3-A, attaches to the pointer a short [**message authentication code**](/hashes-macs-and-lightweight-aead#hmac) that an attacker cannot compute, and checks it before the pointer is used. A 64-bit pointer carries more bits than the address space needs. With 48-bit virtual addresses, bits 48 to 63 of a valid user pointer are all zeros (or, in the top byte, a tag), so there is room for a code. A pointer whose upper bits have this valid form is called **canonical**.

Signing a pointer works like this.

1. The processor computes a keyed function of two 64-bit inputs, the pointer and a **modifier** (a context value chosen by the instruction, such as the stack pointer). The function is a [tweakable block cipher](/cipher-modes-for-memory-and-storage#tweakable): Arm specifies QARMA, designed for this purpose by Avanzi at Qualcomm, and also allows an implementation-defined algorithm.
2. It [truncates](/hashes-macs-and-lightweight-aead#tag-truncation) the result to the number of unused bits and writes it into them. The truncated result is the **pointer authentication code** (PAC).
3. Before the pointer is used, an authenticate instruction recomputes the code from the address, the same modifier and the same key, and compares it with the stored PAC. On a match it removes the PAC and leaves a plain address; on a mismatch the pointer becomes unusable.

The key is a 128-bit value in a system register that EL0 (user mode) cannot access. A bug that reads and writes arbitrary memory reveals signed pointers but never the key, so forging a pointer to a new address means guessing its PAC.

![A flow diagram. Signing: the return address 0x401a20 in LR, the modifier SP = 0x7ff0 and the 128-bit key IA enter a box labelled keyed MAC (QARMA); its output is truncated to 7 bits, 0x7d, which is written into bits 54 to 48 of the pointer; the signed pointer is stored on the stack. Authenticating: the stored pointer is split into the PAC and the address; the MAC is recomputed from the address, SP and key IA; equal codes give back 0x401a20 and RET proceeds; different codes give a pointer with an error code in bits 54 and 53 that faults when used.](figures/pac-flow.svg)

*Figure 3. Signing (PACIASP) and authenticating (AUTIASP) a return address. The key never leaves the processor; the modifier binds the code to a context.*

The most common use is return-address signing, as in the compiler output above: `PACIASP` signs the link register with key IA and the stack pointer as modifier before it is saved, and `AUTIASP` checks it after it is reloaded. Qualcomm's 2017 white paper explains why the design authenticates instead of encrypting: the address stays readable to branch predictors and debuggers, and a failed check is reported as corruption instead of an unpredictable jump.

## How many bits the PAC gets {#pac-bits}

The strength of a PAC is its width, and the width depends on how the operating system configures the address space. Two settings matter.

- **The virtual address size** (VA). Addresses use bits 0 to VA − 1. Bit 55 is never part of the PAC, because it selects between the lower (user) and upper (kernel) address range. The PAC can use bits VA to 54, which is 55 − VA bits.
- **Top Byte Ignore** (TBI). When TBI is on, the hardware ignores bits 56 to 63 during address translation so that software can store a tag there, and the PAC stays out of them. When TBI is off, those 8 bits also hold PAC bits.

For 48-bit addresses this gives 55 − 48 = 7 PAC bits with TBI on and 7 + 8 = 15 with TBI off.

![Two 64-bit pointers drawn as bars, bit 63 on the left and bit 0 on the right, for 48-bit virtual addresses. Top bar, TBI on: bits 63 to 56 are the tag byte, bit 55 selects the address range, bits 54 to 48 are the PAC (7 bits), bits 47 to 0 are the address. Bottom bar, TBI off: bits 63 to 56 hold PAC bits, bit 55 selects the range, bits 54 to 48 hold PAC bits, bits 47 to 0 are the address; the PAC is 8 + 7 = 15 bits.](figures/pac-bits.svg)

*Figure 4. Where the PAC goes in a pointer with 48-bit addresses. Top Byte Ignore keeps the top byte for tags and leaves 7 bits for the PAC.*

The program below does the same calculation for three address sizes and both TBI settings, and adds two columns: the probability that one random guess is right, $2^{-b}$ for a $b$-bit PAC, and the number of independent guesses an attacker needs for an even chance of at least one success.

```python title="pacbits.py"
from math import ceil, log


def pac_bits(va, tbi):
    # bits va..54 carry the PAC; bit 55 selects the upper or lower address range;
    # bits 56..63 carry PAC bits too, unless top-byte-ignore keeps them for a tag
    return (55 - va) + (0 if tbi else 8)


print('VA  TBI  PAC bits  P(one guess)  guesses for 50%')
for va in (39, 48, 52):
    for tbi in (True, False):
        b = pac_bits(va, tbi)
        p = 2.0 ** -b
        half = ceil(log(0.5) / log(1 - p))
        print(f'{va}  {"on " if tbi else "off"}  {b:8}  {p:12.2e}  {half:15,}')
```

```text id="pacbits-out"
VA  TBI  PAC bits  P(one guess)  guesses for 50%
39  on         16      1.53e-05           45,426
39  off        24      5.96e-08       11,629,080
48  on          7      7.81e-03               89
48  off        15      3.05e-05           22,713
52  on          3      1.25e-01                6
52  off        11      4.88e-04            1,420
```

The last column comes from the chance that $n$ independent guesses all fail, $(1 - 2^{-b})^n$. Setting it equal to one half and solving for $n$ gives

$$
n = \frac{\ln 0.5}{\ln(1 - 2^{-b})} \approx 0.69 \cdot 2^{b}.
$$

The range is wide. With 52-bit addresses and TBI on, the PAC has 3 bits and one guess in 8 succeeds. With 39-bit addresses and TBI off it has 24 bits. Linux keeps TBI on for user space, so a user pointer gets 55 − VA bits: 7 with 48-bit addresses and 16 with 39-bit addresses.

<Quiz id="q4" />

## Keys, instructions and what a failed check does {#pac-instructions}

**Five keys.** There are five 128-bit keys: IA and IB for instruction addresses (return addresses and function pointers), DA and DB for data pointers, and GA for the generic instruction `PACGA`. The key is fixed by the instruction encoding, so an attacker cannot make code authenticate with a different key, and two keys of each kind keep two uses apart. Linux gives each process random keys at `exec`; threads share them, and a `fork` child keeps its parent's.

**Instructions.** The families are named by operation, key and modifier.

- `PACIA Xd, Xn` signs the pointer in `Xd` with key IA and the modifier in `Xn`; `PACIB`, `PACDA` and `PACDB` use the other keys. `PACIZA` uses a modifier of zero, and `PACIASP` signs the link register with the stack pointer as modifier.
- `AUTIA Xd, Xn` and its siblings authenticate; `AUTIASP` is the partner of `PACIASP`.
- `XPACI` and `XPACD` strip a PAC without checking it, for code such as a debugger that needs the plain address.
- `PACGA Xd, Xn, Xm` computes a 32-bit code over two 64-bit registers. It is used to protect data, such as allocator metadata, by chaining several calls.
- Combined instructions authenticate and use in one step: `RETAA` (authenticate the link register, then return), `BRAA` and `BLRAA` (authenticate, then jump or call) and `LDRAA` (authenticate a data pointer, then load).

`PACIASP`, `AUTIASP` and a few others are in the HINT space and are no-operations on older cores; the combined instructions need hardware support.

**Failure.** In the original design `AUT` never traps. When the codes differ, it returns the address with a 2-bit error code in bits 54 and 53 (bits 62 and 61 when TBI is off): 01 for an A key, 10 for a B key. That pointer is not canonical, so the load or branch that uses it takes a translation fault. Detecting the error only at the use has a weakness. If code authenticates a pointer and then signs it again with another modifier, the bad pointer reaches the signing instruction. That instruction sees the non-canonical upper bits and corrupts the new PAC by inverting one fixed bit of it, so the result still fails, but the attacker knows which bit it is, reads the stored pointer, inverts the bit back and has a valid pointer to the address they chose. FEAT_FPAC, a later extension, makes `AUT` itself raise an exception (exception class 0x1C), which closes that gap.

> [!DEEPER] Going deeper
>
> A later revision of pointer authentication (FEAT_PAuth2) changes how the code is inserted and checked. Signing combines the PAC into the upper bits with exclusive-or instead of overwriting them, and authenticating combines the recomputed code in the same way. A correct code cancels out and leaves the canonical upper bits; a wrong one leaves a pattern of bits that is almost certainly not canonical, so no separate error code is written. Signing needs no separate check of its input any more: if the pointer's upper bits are not a valid extension of its address, they pass through the exclusive-or into the signed pointer and make the next authentication fail. The original design inverted one bit of the inserted PAC instead, which an attacker could undo, and FEAT_EPAC sets the inserted PAC to zero. Linux offers a `prctl` call (`PR_PAC_RESET_KEYS`) that gives a process fresh keys, and one that enables or disables individual keys per thread.

## A toy pointer-signing model {#toy-pac}

The model below follows the TBI-on configuration with 48-bit addresses, so the PAC has 7 bits in positions 48 to 54. HMAC-SHA-256 truncated to 7 bits stands in for QARMA; any good keyed function shows the same behaviour.

```python id="toypac-core"
VA, BITS = 48, 7                       # address bits 0..47, PAC in bits 48..54
KEY = bytes(range(16))                 # a 128-bit key (real keys are random per process)


def mac(addr, modifier, key=KEY):
    msg = addr.to_bytes(8, 'little') + modifier.to_bytes(8, 'little')
    tag = hmac.new(key, msg, hashlib.sha256).digest()
    return int.from_bytes(tag[:8], 'little') & ((1 << BITS) - 1)


def pac(addr, modifier):               # PACIA: insert the code above the address
    return addr | mac(addr, modifier) << VA


def aut(ptr, modifier):                # AUTIA: strip, recompute, compare
    addr = ptr & ((1 << VA) - 1)
    if ptr >> VA == mac(addr, modifier):
        return addr, 'ok'
    return addr | 0b01 << 53, 'fail'   # error code 01 (key A) in bits 54:53
```

The full program signs a return address 0x401a20 with the stack pointer 0x7ff0 as modifier and tries four things: authenticating it unchanged, changing the address to 0x401b00 while keeping the PAC, replacing it with a pointer that another call signed at the same stack pointer, and guessing the PAC for 0x401b00 by brute force.

```text id="toypac-out"
signed return address: PAC 0x7d on 0x401a20 (SP 0x7ff0)
authenticate, same SP      : ok -> 0x401a20
address changed to 0x401b00: fail -> bits 54:53 = 01, not canonical
replayed pointer, same SP  : ok -> 0x401c40
brute force on 7 PAC bits, 2000 trials each, seed 2026:
  new key after each crash : mean 133.0 guesses
  same key after each crash: mean 64.9 guesses
```

The changed pointer fails because 0x7d is the code for 0x401a20, and the code for 0x401b00 under the same key and modifier is different; two addresses share a 7-bit code with probability 1/128. The replayed pointer passes, although it is not the address this function's caller pushed: it was signed by the same key with the same modifier, and nothing in the code says which call it belongs to. The last two lines are the subject of the [limits section](#pac-limits).

<details><summary>Full program</summary>

```python title="toypac.py"
"""A toy model of Arm pointer authentication with 48-bit addresses and top-byte-ignore on (7 PAC bits).

HMAC-SHA-256 truncated to 7 bits stands in for QARMA. The key is fixed so the output is reproducible;
the brute-force part draws keys and guesses from random.Random(2026).
"""
import hashlib
import hmac
import random

VA, BITS = 48, 7                       # address bits 0..47, PAC in bits 48..54
KEY = bytes(range(16))                 # a 128-bit key (real keys are random per process)


def mac(addr, modifier, key=KEY):
    msg = addr.to_bytes(8, 'little') + modifier.to_bytes(8, 'little')
    tag = hmac.new(key, msg, hashlib.sha256).digest()
    return int.from_bytes(tag[:8], 'little') & ((1 << BITS) - 1)


def pac(addr, modifier):               # PACIA: insert the code above the address
    return addr | mac(addr, modifier) << VA


def aut(ptr, modifier):                # AUTIA: strip, recompute, compare
    addr = ptr & ((1 << VA) - 1)
    if ptr >> VA == mac(addr, modifier):
        return addr, 'ok'
    return addr | 0b01 << 53, 'fail'   # error code 01 (key A) in bits 54:53


SP, RA, OTHER, EVIL = 0x7ff0, 0x401a20, 0x401c40, 0x401b00
signed = pac(RA, SP)
print('signed return address: PAC %#04x on %#x (SP %#x)' % (signed >> VA, RA, SP))
addr, r = aut(signed, SP)
print('authenticate, same SP      : %s -> %#x' % (r, addr))
forged = (signed >> VA) << VA | EVIL
addr, r = aut(forged, SP)
print('address changed to %#x: %s -> bits 54:53 = %s, not canonical' % (EVIL, r, format(addr >> 53 & 3, '02b')))
replay = pac(OTHER, SP)                # a pointer signed by another call at the same SP
addr, r = aut(replay, SP)
print('replayed pointer, same SP  : %s -> %#x' % (r, addr))

rng, TRIALS = random.Random(2026), 2000


def fresh_key_trial():                 # every crash re-randomises the key (a new exec)
    n = 0
    while True:
        n += 1
        if rng.randrange(1 << BITS) == mac(EVIL, SP, rng.randbytes(16)):
            return n


def same_key_trial():                  # a forking server: the key survives every crash
    key, order = rng.randbytes(16), list(range(1 << BITS))
    rng.shuffle(order)
    return order.index(mac(EVIL, SP, key)) + 1


print('brute force on %d PAC bits, %d trials each, seed 2026:' % (BITS, TRIALS))
print('  new key after each crash : mean %.1f guesses' % (sum(fresh_key_trial() for _ in range(TRIALS)) / TRIALS))
print('  same key after each crash: mean %.1f guesses' % (sum(same_key_trial() for _ in range(TRIALS)) / TRIALS))
```

</details>

<Quiz id="q5" />

## Pointer integrity beyond returns: PAC it up {#parts}

In 2019, Liljestrand, Nyman, Wang, Chinea Perez, Ekberg and Asokan showed how to protect function pointers and data pointers with the same hardware ("PAC it up", USENIX Security). Their compiler, PARTS, extends LLVM.

**Threat model.** The attacker can read and write any memory of the process but cannot change code (no page is both writable and executable) or read the keys.

**Mechanism.** PARTS signs three kinds of pointer, each with its own key and modifier.

- **Data pointers** are signed with key DA when stored and authenticated when loaded. The modifier is a **type-id**, a hash of the pointer's type, so a pointer to a `struct account` cannot be swapped for a pointer to a `struct buffer`.
- **Function pointers** are signed with key IA and a type-id from the function's signature, the same restriction that [type-based software CFI](/control-flow-integrity-principles#policies) enforces.
- **Return addresses** are signed with key IB and a modifier combining the stack pointer with a compile-time **function-id**, so a return address signed in one function fails in any other, even at the same stack depth. This closes the replay of the toy model.

**Cost.** With no pointer-authentication hardware available, the authors estimated a PAC at 4 cycles from QARMA's published latency, replaced each PA instruction with four exclusive-ors, and ran nbench-byte on a Cortex-A53. They report under 0.5% overhead for return-address and function-pointer signing, and a geometric mean of 19.5% with data-pointer signing added (39.5% on the most pointer-heavy test).

**Limits.** Two pointers of the same type remain interchangeable. PARTS protects pointer integrity, but not the bounds or lifetime of the objects pointed to; those need [memory tagging](/memory-tagging-mte-and-adi) or [CHERI capabilities](/cheri-capabilities).

## Where PAC falls short {#pac-limits}

The security of pointer authentication rests on three assumptions: a wrong guess is rare and visible, the program never signs a pointer the attacker chose, and a signed pointer is accepted only in its own context. Each of them can fail.

### Guessing {#guessing}

A random guess for a $b$-bit PAC is right with probability $2^{-b}$. For a user pointer with 48-bit addresses and TBI on, $b = 7$, so one guess in 128 succeeds, a probability of about 0.0078. A wrong guess normally crashes the process, so how many guesses the attacker gets depends on what happens after a crash.

- If the program restarts with `exec`, the keys are new, every guess is an independent trial, and the expected number of guesses is $2^b = 128$. The simulation measured 133.0, within the spread of 2000 trials.
- If a server forks a fresh worker from the same parent after each crash, the keys never change, and the attacker can try the 128 codes in turn without repeating one. On average the right code is found after $(2^b + 1)/2 = 64.5$ guesses; the simulation measured 64.9. Qualcomm's white paper warns about exactly this fork-based worker model.

The defences are a wider PAC and crash monitoring, since a process that keeps crashing with authentication faults is under attack. With 16 bits, the even-chance figure from the table is 45,426 independent guesses, close to the 45,425 that the PARTS authors give.

### Signing gadgets and modifier reuse {#reuse}

An attacker who cannot compute a PAC can still collect PACs that the program computes.

- **Replay.** A signed pointer is valid wherever its key and modifier recur. Return-address signing with the stack pointer as modifier lets a return address saved by one function at stack depth 0x7ff0 be reused by any other function at the same depth, as the toy model showed. An ARM partner described this attack while the design was under review, according to the Qualcomm white paper: read the stack while different functions run at the same depth, collect signed return addresses, and chain them into a return-oriented sequence. PARTS's function-id is one answer.
- **Signing gadgets.** Any code path that signs a pointer the attacker controls (with a modifier the attacker can predict) is a **signing oracle**. If a function loads a pointer from writable memory and passes it to `PACIA`, the attacker writes a target there and lets the program sign it. The same is true of the authenticate-then-re-sign pattern described under [failure](#pac-instructions). Defences are careful code generation (sign values computed in registers, never values just loaded from memory), distinct modifiers for distinct uses, and FEAT_FPAC so that an authentication failure stops the program at once.
- **Key sharing.** Processes that share keys share PACs. After a `fork`, a compromised child can forge pointers for its parent, which matters for privilege-separated designs where one process keeps its privileges and another drops them.

<Quiz id="q6" />

### PACMAN: a speculative oracle {#pacman}

The guessing argument assumes that a wrong guess is visible, because it crashes. In 2022, Ravichandran, Na, Lang and Yan showed that speculative execution removes that assumption (ISCA 2022).

**Threat model.** The attacker has a memory-corruption bug in the victim (the kernel, in their demonstration) that can overwrite a signed pointer, and can run code on the same core to measure timing.

**Mechanism.** A **PACMAN gadget** is a short code pattern in the victim: a conditional branch, then an `AUT` instruction on a pointer from memory, then a load or branch through the result. The attacker trains the branch predictor so that the condition is predicted to enter the gadget, plants a pointer with a guessed PAC, and makes the victim run the code with the condition false. The processor executes the gadget [speculatively](/transient-execution-attacks-model). If the guess is right, the `AUT` produces a valid address and the speculative load fills a [TLB](/beyond-the-cache-core-timing-channels) entry for it. If the guess is wrong, the address is non-canonical and the speculative load does nothing visible. Then the branch resolves, the speculative work is discarded, and nothing crashes in either case. To see which case happened, the attacker uses [Prime+Probe](/evict-time-and-prime-probe) on the TLB. Before the victim runs, it fills one TLB set with entries for its own pages (the prime). Afterwards it touches those pages again and times the accesses (the probe). If the victim's speculative load added an entry to that set, the new entry evicted one of the attacker's, so the probe is slow; if the guess was wrong, nothing was evicted and the probe is fast.

![A timeline in two lanes. The victim lane: a mispredicted branch opens a speculative window; inside it AUT checks a pointer with a guessed PAC and a load uses the result; the branch resolves and the window is squashed, with no crash. The attacker lane: prime a TLB set before, probe it after. If the PAC was right, the load filled a TLB entry and the probe is slow; if it was wrong, the load faulted silently and the probe is fast. The attacker repeats with the next guess.](figures/pacman-oracle.svg)

*Figure 5. The PACMAN oracle. A wrong PAC guess inside a squashed speculative window leaves no crash, and the TLB state tells the attacker whether the guess was right.*

**Numbers.** On the Apple M1, whose kernel used 16-bit PACs, the authors report 2.69 ms per guess, so testing all 65,536 codes takes about 2.94 minutes. Over 50 repetitions in a noisy environment they found the correct PAC 45 times, and in the other 5 found none, with no false positives.

**Defences.** The paper proposes three directions. Keep PAC results from being used speculatively, with a fence after each authentication (costly, since authentications are frequent) or by speculating that every authenticated pointer is valid (which then needs Meltdown-style protection). Extend defences that hide speculative loads to the TLB, and treat the output of `AUT` as tainted in schemes that track speculative data. And fix the memory-corruption bug that PACMAN needs. FEAT_FPAC alone does not help, since a fault inside a squashed window is discarded too.

<Quiz id="q7" />

## RISC-V, x86 and Arm side by side {#comparison}

The [Zicfiss chapter](/riscv-zicfiss-shadow-stacks#cet) already compared the two shadow stacks.

| | RISC-V (Zicfiss, Zicfilp) | x86 (Intel CET) | Arm (BTI, PAC) |
|---|---|---|---|
| Returns | shadow stack, explicit `sspush` and `sspopchk` | shadow stack, implicit in `CALL` and `RET` | PAC on the return address (`PACIASP`, `AUTIASP`) |
| Shadow-stack pages | reserved combination R = 0, W = 1, X = 0 | read-only and dirty | (none for PAC) |
| Indirect targets | `lpad` with a 20-bit label | `ENDBR64`, one class | `BTI c`, `BTI j`, `BTI jc` |
| Older processors | `lpad` is a no-operation; shadow-stack instructions use may-be-operation encodings | `ENDBR64` is a no-operation | `BTI`, `PACIASP`, `AUTIASP` are no-operations |
| Failure | software-check exception, cause 18 | #CP, vector 21 | Branch Target exception; PAC fault at use, or at `AUT` with FEAT_FPAC |
| Protects data pointers | no | no | yes, with the DA and DB keys |
| Deterministic | yes | yes | BTI yes; PAC probabilistic, $2^{-b}$ per guess |

A shadow stack is exact: a return can go only to the address the matching call pushed. Pointer authentication trades exactness for reach: it protects function and data pointers too, and needs no second stack to allocate and switch. The two combine well, and Arm later added its own shadow stack, the Guarded Control Stack, so that returns are checked exactly while PAC protects the other pointers.

<Quiz id="q8" />

## A last exercise {#exercise}

A kernel for a 64-bit Arm server uses 48-bit virtual addresses for kernel pointers, with TBI off for the upper address range, and signs return addresses with `PACIBSP`. A network daemon on the same machine runs in user space with 48-bit addresses and TBI on, forks a worker per connection, and signs return addresses with `PACIASP`.

**Problem.** How many PAC bits does each have, and what is the expected number of guesses for an attacker who can crash the daemon's workers at will?

> [!SOLUTION] Show solution
>
> 1. The kernel's pointers keep bit 55 for range selection and give both bits 48 to 54 and the top byte to the PAC:
>
>    $$
>    b_{\text{kernel}} = (55 - 48) + 8 = 15.
>    $$
>
> 2. The daemon keeps the top byte for tags, so only bits 48 to 54 hold the PAC:
>
>    $$
>    b_{\text{daemon}} = 55 - 48 = 7.
>    $$
>
> 3. Every worker is forked from the same parent, so all workers share the parent's keys, and a crash does not change them. The attacker can enumerate the $2^7 = 128$ codes without repetition, and the expected number of guesses is
>
>    $$
>    \frac{2^7 + 1}{2} = 64.5.
>    $$
>
> 4. If the daemon used `exec` for each worker instead, every worker would get new keys and the expectation would rise to $2^7 = 128$ guesses, still small. The practical fixes are to monitor and throttle crashing workers and to re-execute the daemon so that its keys change.

The [next chapter](/memory-tagging-mte-and-adi) uses the top byte that TBI set aside: Arm's Memory Tagging Extension stores a small tag there and in memory, and checks every access, which turns the probabilistic argument of this chapter from pointers to whole objects.

## Sources {#sources}

- Intel, *Intel 64 and IA-32 Architectures Software Developer's Manual*, Control-flow Enforcement Technology.
- Arm, *Arm Architecture Reference Manual for A-profile architecture*, pointer authentication and branch target identification.
- Qualcomm Product Security, "Pointer Authentication on ARMv8.3: Design and Analysis of the New Software Security Instructions", white paper, 2017.
- H. Liljestrand, T. Nyman, K. Wang, C. Chinea Perez, J.-E. Ekberg and N. Asokan, "PAC it up: Towards Pointer Integrity using ARM Pointer Authentication", USENIX Security Symposium, 2019.
- J. Ravichandran, W. T. Na, J. Lang and M. Yan, "PACMAN: Attacking ARM Pointer Authentication with Speculative Execution", International Symposium on Computer Architecture (ISCA), 2022.
- The Linux kernel documentation on arm64 pointer authentication and Guarded Control Stack, and on x86 shadow stacks.
