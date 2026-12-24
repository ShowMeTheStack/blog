---
title: "Code-Reuse Attacks and Why They Motivate CFI: ROP and JOP in Concept, on RISC-V"
slug: "code-reuse-attacks-and-their-defences"
date: "2026-12-24"
updated: "2026-12-24"
description: "When memory can be writable or executable but never both, an attacker who controls a code pointer reuses instructions that are already in the program. This chapter explains gadgets, return-oriented and jump-oriented programming, what RISC-V's alignment and compressed instructions change, and the defences that code reuse forced into hardware."
tags: [hardware-security, code-reuse, rop, jop, gadgets, risc-v, wx, aslr, cfi, shadow-stack, landing-pads]
series: "Hardware Security"
series_order: 59
teaches: [hws-code-reuse-concept, hws-gadget-notion, hws-rop-jop-concept, hws-why-wx-is-not-enough]
mentions: [hws-classic-mitigations-canary-wx-aslr, jal-jalr-linking]
prerequisites: [memory-safety-errors-on-riscv]
merged_from: []
---

The previous chapter ended with a corrupted return address and a crash. Its toy program, `greet`, let a long name overwrite the saved `ra`, and the [W^X policy](/memory-safety-errors-on-riscv#wx) made sure that the corrupted address could not lead to code written into the stack, because the stack is not executable. This chapter asks what an attacker can still do in that situation. The answer, first published in 1997 and made general in 2007, is to run code that is already in the program, in an order the program never intended.

These code-reuse attacks are the main reason that modern processors check where indirect jumps and returns go. RISC-V's shadow stacks and landing pads, Arm's pointer authentication and Intel's CET were designed chiefly against them. The chapter explains the idea at the level of the published papers, shows on the chapter's own toy programs why the classic mitigations do not stop it, and ends with the ladder of defences that the following chapters build in detail.

**Prerequisites:** [memory-safety errors on RISC-V](/memory-safety-errors-on-riscv) for the stack frame, the saved `ra`, the Eternal War model and the classic mitigations; [jumps that link](/riscv-branches-jumps-and-calling-convention#jal-jalr) for `jal` and `jalr`.

## Three ways to change what a program runs {#three-ways}

An attacker who has found a memory error wants the program to do something its author did not write. There are three ways to change the code a running program executes:

- **Code corruption** overwrites the program's instructions in memory.
- **Code injection** writes new instructions into a writable area, such as the stack or the heap, and redirects control there.
- **Code reuse** redirects control through instructions that are already in memory, in an order the program never intended.

W^X stops the first two. Code pages are executable but not writable, so they cannot be corrupted, and data pages are writable but not executable, so injected bytes cannot run. Code reuse needs neither: it writes only data, such as a return address or a function pointer, and every instruction it runs was put in the program by its compiler.

**Return-into-libc.** The first published form of code reuse was posted to the Bugtraq mailing list in August 1997 by Solar Designer, who had also written a Linux patch that made the stack non-executable. Instead of pointing the overwritten return address at injected code, the attacker points it at the start of a function that is already loaded, typically one in the C library (libc), which nearly every Unix program maps. On 32-bit x86, where arguments travel on the stack, the overflow also writes the arguments that the function will read, so one overflow amounts to a call such as "run this command". A library function that starts a program is the classic target.

For a decade this was considered a limited attack. It could only call whole functions, one after another, with no branches or loops in between, and it seemed that removing dangerous functions from the library would weaken it further.

Figure 1 shows why the problem is deeper than a few dangerous functions. A program's **control-flow graph** (CFG) has one node per basic block and one edge per transfer the program can legitimately make: a call goes to the callee's first instruction, a return goes back to the instruction after the call that entered the function. A code-reuse attack adds no nodes, because it writes no code. It adds edges that the graph does not have, by corrupting the value an indirect transfer reads. The graph in Figure 1 belongs to a small program that combines the previous chapter's `greet` with a function pointer `reply` that normally calls `polite`. The program with that pointer appears [later in this chapter](#jop).

![A control-flow graph of a small program. main has four blocks: entry, call greet, call via reply, and puts with the return. greet has entry, copy the name and ret; polite has entry, printf and ret. Solid arrows are the legitimate edges: call greet goes to greet's entry and greet's ret comes back to the block after the call; the indirect call via reply goes to polite's entry and polite's ret comes back to the block after it. Two dashed red arrows are edges that no source line creates: greet's ret landing on printf in the middle of polite, and the indirect call landing on copy the name in the middle of greet. Every node is existing code.](figures/cfg.svg)

*Figure 1. A code-reuse attack adds edges to the control-flow graph and uses only nodes that already exist.*

Only some transfers can gain new edges. A direct branch or `jal` carries its offset inside the instruction, and code pages are not writable, so its edge is fixed. An indirect transfer takes its target from a register, and that register was often loaded from memory the attacker can write. On RISC-V that instruction is `jalr` with its compressed forms `c.jr` and `c.jalr`. Returns are `jalr` through a link register, normally `ra` (`x1`) and sometimes the alternate link register `t0` (`x5`), and they are backward edges. Indirect calls and jumps go through other registers and are forward edges. The [CFI chapter](/control-flow-integrity-principles#transfers) tabulates the forms.

<Quiz id="q1" />

## Gadgets: code the attacker did not write {#gadgets}

In 2007, Hovav Shacham removed both limits of return-into-libc in "The Geometry of Innocent Flesh on the Bone" (ACM CCS). His building blocks were not whole functions but short instruction sequences, each two or three instructions long, that end in a return.

> [!DEFINITION] Gadget
> A **gadget** is a short sequence of instructions already present in executable memory that ends in an indirect control transfer whose target the attacker controls: a return, an indirect jump or an indirect call. When the gadget's last instruction executes, control passes to wherever the attacker arranged, usually the next gadget.

A gadget does one small thing, such as loading a register, adding two registers or storing a value, and then hands control on. Shacham showed that the gadgets in one version of the GNU C library were enough to load and store memory, do arithmetic and logic, branch conditionally and make system calls. Such a set is **Turing complete**: chained together, the gadgets can compute anything a program could, so return-into-libc is no longer limited to straight-line calls, and deleting library functions does not help.

**Instructions nobody wrote.** Shacham's paper explains with an analogy why x86 is full of gadgets. x86 instructions vary in length from one byte to fifteen, and nothing in memory marks where one ends. He compares x86 code to English written without spaces or punctuation: the processor knows where to start reading, but a reader who starts elsewhere finds other words. His example comes from the libc function `ecb_crypt`, where two instructions occupy ten bytes:

```text
f7 c7 07 00 00 00     test $0x00000007, %edi
0f 95 45 c3           setnzb -61(%ebp)
```

Starting one byte later, the same bytes decode as a 32-bit move, an exchange, an increment and then `c3`, which is the one-byte x86 return instruction. That is a gadget the compiler never emitted.

The paper counted how often this happens. In the 975,626 bytes of library code covered by named functions, 5,483 bytes had the value `c3`, one in every 178 bytes, more often than the one in 256 that random bytes would give, because real returns are common. Only 3,429 of those `c3` bytes were actual return instructions. The other 2,054, about 37%, were parts of other instructions: immediate constants, address offsets and the register-selecting byte of common instructions. Shacham stated as his thesis that any large enough body of x86 code contains enough useful sequences for arbitrary computation. Gadgets found in such unintended instructions are called **unintended gadgets**; gadgets that end in a real return the compiler emitted are **intended gadgets**.

> [!DEEPER] Going deeper: why unintended returns are hard to remove
> Shacham considered compiler changes that would avoid `c3` bytes: a single exit per function, avoiding the register `%ebx` where its encoding produces `c3`, and shifting code so that offsets avoid the value. Even with every unintended `c3` gone, an attacker could still start in the middle of an instruction that precedes a real return, and x86 has four return opcodes (`c3`, `c2`, `cb` and `ca`, with and without a stack adjustment and a segment change). Removing all four values from every instruction would mean avoiding four of the 256 possible byte values everywhere. The paper therefore concluded that such countermeasures would impede the attack without preventing it.

<Quiz id="q2" />

## Return-oriented programming {#rop}

Shacham called the technique **return-oriented programming** (ROP). Its central idea is that the stack becomes the program. The attacker's overflow writes a sequence of gadget addresses, together with any data the gadgets will load, into the stack. When the vulnerable function returns, its return lands at the first gadget. That gadget does its small piece of work and ends in a return, which reads the next address from the stack, and so on. The stack pointer plays the role of the program counter, and each gadget plays the role of one instruction of a strange machine.

Figure 2 draws the idea. The data on the stack never executes; it only decides which existing code runs next.

![Left: the stack, overwritten by an overflow, holding from bottom to top buf, then A1 in the slot of the saved ra, data for G1, A2, data for G2 and A3. It is writable and not executable, and sp moves up through the addresses like a program counter. Right: the code, executable and not writable, with three gadgets G1, G2 and G3, each doing one small step, loading ra from the stack, popping its frame and returning. Blue arrows go from A1 to G1, A2 to G2 and A3 to G3; red arrows show G1's return reaching G2 and G2's return reaching G3.](figures/rop-stack.svg)

*Figure 2. Return-oriented programming in concept: addresses on the stack choose which existing code runs next.*

**What RISC-V changes.** On x86 the return instruction pops its target straight from the stack, so any sequence ending in `c3` continues at the next stack slot. On RISC-V, `ret` is `jalr x0, 0(ra)`: it jumps to the value in the register `ra` and reads no memory. A sequence ending in `ret` is useful to an attacker only if something before it loads `ra` from memory the attacker wrote. The natural candidates are function epilogues of non-leaf functions, which end with exactly that pattern: load `ra` and the saved `s` registers from the frame, move `sp` up past the frame, return. A leaf function never saves `ra`, so its `ret` is useless to a ROP attacker unless `ra` is already under control. RISC-V gadgets are therefore mostly tails of functions, and each one both does its work through the registers it restores and fetches the next target from the stack.

Fixed-length instructions do not make ROP impossible. In 2008, Buchanan, Roemer, Shacham and Savage showed in "When Good Instructions Go Bad" (ACM CCS) that return-oriented programming works on SPARC, a RISC machine with fixed-length, aligned 32-bit instructions. They built a Turing-complete set of gadgets from pieces of the Solaris C library, and on SPARC every such piece consists of instructions the compiler emitted. Two later studies reached the same conclusion for RISC-V.

- In 2020, Jaloyan, Markantonakis, Akram, Robin, Mayes and Naccache published what they described as the first analysis of ROP on RISC-V (ACM AsiaCCS). They pointed out that the classic gadget search, which disassembles backwards from each return, finds only straight-line sequences, and they described gadgets that span several linear code sequences joined by jumps. Such gadgets can jump over a check that a compiler places before an indirect jump. Their threat model was a deliberately planted backdoor in C source on a 64-bit RISC-V Linux system with canaries, W^X and ASLR enabled.
- Also in 2020, Gu and Shacham reported in a preprint that gadgets from a version of the GNU C library give RISC-V ROP Turing-complete computation and arbitrary function calls.

In the attack chain of the [Eternal War model](/memory-safety-errors-on-riscv#eternal-war), ROP corrupts a code pointer at step 3 (a saved return address), needs known gadget addresses at step 4, is triggered by a return at step 5, and at step 6 runs reused code. It corrupts **backward edges**, the returns.

## Jump-oriented and call-oriented programming {#jop}

If returns are the only door, a defender can guard returns. Two papers showed that other indirect transfers work just as well. In 2010, Checkoway, Davi, Dmitrienko, Sadeghi, Shacham and Winandy showed in "Return-Oriented Programming without Returns" (ACM CCS) that on x86 and Arm, sequences ending in an indirect jump can take the place of returns. In 2011, Bletsch, Jiang, Freeh and Liang described **jump-oriented programming** (JOP) in "Jump-Oriented Programming: A New Class of Code-Reuse Attack" (ACM AsiaCCS), which does without the stack and without returns altogether.

JOP replaces the stack-as-program with three parts, shown in Figure 3:

1. A **dispatch table** in memory the attacker controls, listing the addresses of the gadgets in the order they should run.
2. A **dispatcher gadget**, a short sequence that advances a register through the table, loads the next address and jumps to it.
3. **Functional gadgets**, each doing one small operation and ending in an indirect jump back to the dispatcher.

The dispatcher plays the role of the program counter and the return-free functional gadgets play the instructions. **Call-oriented programming** (COP) is the same idea with gadgets that end in indirect calls. JOP and COP corrupt **forward edges**, the indirect jumps and calls, so a defence that checks only returns does not see them.

![A dispatch table in data on the left lists F1, F2 and F3. In the middle, a dispatcher gadget takes the next entry, loads the address and jumps to it. On the right, three functional gadgets F1, F2 and F3 each do one operation and jump back. Blue arrows go from the dispatcher to each functional gadget; dashed red arrows go from each functional gadget back to the dispatcher.](figures/jop.svg)

*Figure 3. Jump-oriented programming: a dispatcher gadget replaces the stack as the program counter.*

**A corrupted forward edge in the toy program.** The previous chapter corrupted a return. The program below corrupts the other kind of code pointer, a function pointer stored right after a 16-byte array in a structure, and then calls through it.

```c title="reply.c"
#include <stdio.h>
#include <string.h>

struct request {
    char name[16];
    void (*reply)(const char *);    /* a code pointer after the array */
};

static void polite(const char *who)
{
    printf("hello %s\n", who);
}

int main(void)
{
    static char line[64];
    struct request r;
    r.reply = polite;
    if (fgets(line, sizeof line, stdin) == NULL)
        return 1;
    line[strcspn(line, "\n")] = '\0';
    strcpy(r.name, line);           /* bug: no length check */
    r.reply(r.name);                /* indirect call through memory */
    puts("main returns normally");
    return 0;
}
```

On 64-bit RISC-V the structure is 24 bytes: `name` at offset 0 and the 8-byte pointer `reply` at offset 16. Figure 4 places it at address 2000, so `name` covers 2000 to 2015 and `reply` covers 2016 to 2023, holding the address of `polite`. A name of $L$ characters makes `strcpy` write $L + 1$ bytes, from 2000 to $2000 + L$.

![struct request at address 2000, drawn twice. With the name Ada, name holds A, d, a and the terminating zero in its first 4 bytes, and reply, at 2016 to 2023, holds the address of polite. With a name of 23 characters, name holds 16 bytes of 0x41 and reply holds, lowest byte first, seven bytes of 0x41 and a zero. The structure ends at 2024, so the copy never leaves it.](figures/reply-layout.svg)

*Figure 4. The toy's structure before and after a 23-character name.*

A name of 23 characters fills `name` with its first 16 and the pointer with the next 7, and the terminating zero lands on byte 2023, the highest byte of the pointer, because the data is little-endian. The pointer now holds `0x0041414141414141`. The program was built without optimisation, once without and once with `-fstack-protector-strong`, and run under `qemu-riscv64`; each input file holds a name and a newline:

```text output-of="reply_runs"
$ qemu-riscv64 ./reply < ada.txt
hello Ada
main returns normally
[exit status 0]
$ qemu-riscv64 ./reply < name23.txt
[exit status 139]
$ qemu-riscv64 ./reply-ssp < name23.txt
[exit status 139]
```

The call `r.reply(r.name)` compiles to a load of the pointer and a `jalr ra` through the loaded register. `jalr` clears bit 0 of the target, nothing is mapped at that address, the instruction fetch faults, and the program dies by `SIGSEGV`, status $128 + 11 = 139$. The stack canary changes nothing. The copy never leaves the 24-byte structure, so the canary above it is untouched, and the call happens before `main` returns, which is the only moment the canary is checked. An attacker who chose those seven bytes would choose the call's target. Pointed at the start of a function, the call is return-into-libc through a forward edge; pointed into the middle of one, it is the first step of JOP or COP. The toy stops at the crash.

<Quiz id="q3" />

## What compressed instructions change {#compressed}

Shacham's thesis rests on x86's density: every byte offset is a possible instruction start. RISC-V restricts where an instruction may start, and how much it restricts depends on one extension.

The RISC-V specification calls the required instruction alignment IALIGN. Without the C extension, every instruction is 32 bits and IALIGN is 32, so instructions start only at multiples of 4. `jalr` clears only bit 0 of its target, so a jump to an address that is 2 more than a multiple of 4 is possible, but the hart then raises an instruction-address-misaligned exception, reported on the jump itself. With the C extension, 16-bit instructions exist and IALIGN is 16, so an instruction may start at any even address, including the middle of a 32-bit instruction. Linux distributions for RISC-V build for RV64GC, which includes C.

Figure 5 shows the effect on friendly numbers. In a region of 1000 bytes of code, an x86 decoder can start at any of 1000 offsets. RISC-V with C has 500 possible starts, one per halfword, and RISC-V without C has 250, one per word, all of them the starts of instructions the compiler wrote.

![Three strips of the same 12 bytes. Top, x86: a tick at every byte, 12 possible starts. Middle, RISC-V with C: a tick every 2 bytes, 6 starts; the strip holds addi s4,s0,1024 in its first 4 bytes and lui a0,0x80820 in the next 4, and the upper halves of the two instructions are marked as hidden instructions c.lw and c.jr ra. Bottom, RISC-V without C: a tick every 4 bytes, 3 starts, all at the beginnings of instructions.](figures/decode.svg)

*Figure 5. Where an instruction may start in 12 bytes of code on x86, on RISC-V with C, and on RISC-V without C.*

Jaloyan and colleagues gave examples of such overlaps. The 16-bit encodings are recognised by their lowest two bits, which are anything but `11`, and the instruction `addi s4, s0, 1024` happens to have upper half `0x4004`, which is a valid compressed load. The listing below assembles that instruction and one more, both full 32-bit instructions because neither fits a 16-bit form, and decodes the result three times: from the first byte, from byte 2 and from byte 6.

```asm title="overlap.S"
# Two ordinary 32-bit instructions; neither has a 16-bit form.
        .text
        .globl _start
_start:
        addi    s4, s0, 1024
        lui     a0, 0x80820
```

```text output-of="overlap"
from byte 0:
   0:  40040a13  addi s4,s0,1024
   4:  80820537  lui a0,0x80820
from byte 2:
   2:  4004      c.lw s1,0(s0)
from byte 6:
   6:  8082      c.jr ra
```

The listing prints each instruction as a number, most significant digit first, while memory holds instructions in 16-bit parcels, lowest first. The halfword at byte 2 is therefore the upper half of the first instruction, `0x4004`, and the halfword at byte 6 is the upper half of the second, `0x8082`. That value is the encoding of `c.jr ra`, the compressed form of `ret`. A jump to byte 6 therefore runs a return that no compiler emitted. Any 32-bit instruction whose upper halfword is `0x8082` hides one, the same way `c3` bytes hide inside x86 instructions. Unintended gadgets exist on RISC-V with C, but there are far fewer starting points than on x86, and the 16-bit encodings must line up with the following instructions as well.

Alignment therefore helps less than it seems. Without C, all gadgets are intended, but SPARC showed that intended gadgets suffice. With C, unintended ones return. Alignment reduces the attacker's choice of starting points without removing it. The landing-pad extension uses the same fact in the defender's favour: it requires every valid target of an indirect jump to be a special 4-byte aligned instruction, as [the landing-pad chapter explains](/riscv-zicfilp-landing-pads#alignment).

<Quiz id="q4" />

## Why W^X is not enough {#wx-not-enough}

W^X is a rule about pages. It answers the question "may these bytes be executed?" and answers it correctly: code may, data may not. Code reuse never asks that question of data. Every instruction it runs lives in a page that is legitimately executable, and the only things it writes are values in data pages: return addresses, function pointers, dispatch tables. W^X checks neither who wrote a code pointer nor whether its target is one the program meant to reach, and code reuse relies on exactly these two gaps.

In the Eternal War model, W^X acts at the last step, where it stops injected code from running. Code reuse passes that step with existing code. The [SoK by Szekeres and colleagues](/memory-safety-errors-on-riscv#eternal-war) lists page permissions with 0% overhead and names code reuse as the attack that bypasses them. The [measurements the previous chapter quoted for microcontrollers](/memory-safety-errors-on-riscv#embedded) say the same thing in numbers: on the Em-RIPE benchmark of 105 attack combinations, the execute-never bit and a stack canary together stopped 85, and the 20 that remained were code-reuse attacks; only the authors' control-flow-integrity monitor stopped all 105.

The toy programs show the pieces. In `greet`, the saved `ra` held the attacker's bytes; in `reply`, the function pointer did. In both programs every page kept its correct permissions. The canary caught `greet` only because that overflow ran through it on the way to the saved `ra`; in `reply` the canary was never touched, and the call came first. What would have stopped them is a check at the moment of the transfer: is this return going back to its caller, and is this call going to a function that this call site may call? That check is control-flow integrity.

<Quiz id="q5" />

## The defence ladder {#defence-ladder}

Each defence against code reuse acts at one step of the attack chain and leaves the others open. Figure 6 maps them. The list below starts with the oldest, ASLR, and ends with the defences that act earliest in the chain.

![Four attack steps from top to bottom: corrupt a code pointer, give it a known address, use it in a transfer, run reused code. Beside them, the defence that cuts each: capabilities and pointer authentication at the first step, because they make a corrupted pointer unusable (capabilities stop the overflowing write itself only with sub-object bounds), ASLR at the second (a leak defeats it), shadow stacks for returns and landing pads for calls and jumps at the third, and W^X at the last, which reused code passes. A dashed red arrow labelled leak goes from the first step straight to the third, skipping ASLR. A note below says that data-only attacks corrupt no code pointer, so no rung sees them.](figures/ladder.svg)

*Figure 6. The defence ladder against code reuse, mapped to the steps of the attack. Capabilities sit at the first step with sub-object bounds; with default bounds their tags stop the call.*

**ASLR hides the addresses.** A chain needs the addresses of its gadgets, so [address space layout randomisation](/memory-safety-errors-on-riscv#aslr) moves each module to a random base at every run. Randomisation shifts whole modules, though, so the distance between two instructions in one library never changes. If the attacker learns one address in a library, everything in it follows. With friendly numbers: a function known to sit 6,000 bytes into its library is seen, through an [information leak](/data-oriented-attacks-and-information-leaks#leaks), at address 4,206,000; the library's base is therefore 4,200,000, and every gadget in that library is at 4,200,000 plus its fixed offset.

Without a leak, the attacker can guess. In 2004, Shacham, Page, Pfaff, Goh, Modadugu and Boneh showed in "On the Effectiveness of Address-Space Randomization" (ACM CCS) that on 32-bit Linux with PaX ASLR their attack needed to guess only the offset of the C library's code, which had 16 bits of randomness. Against a server that forks a fresh worker after each crash, every worker has the same layout, so the attacker tries each of the 65,536 positions at most once:

$$
\begin{aligned}
\text{expected tries} &= \frac{65{,}536 + 1}{2}\\
&\approx 32{,}769.
\end{aligned}
$$

They report that their attack against Apache took 216 seconds on average. Re-randomising after every crash makes each try independent, with expected 65,536 tries, which is less than twice as many: the paper's point that re-randomisation adds at most one bit. 64-bit address spaces allow more bits. The kernel default for library mappings on 64-bit RISC-V Linux is 18 bits, or 262,144 positions, so a forking server needs about four times as many expected tries as in the 16-bit attack. That slows guessing without stopping it, and distributions can raise the setting (up to 24 bits on Sv39). More bits never help against a leak. Finer randomisation inside a module does not help either: in 2013, Snow, Monrose, Davi, Dmitrienko, Liebchen and Sadeghi showed with just-in-time code reuse (IEEE S&P) that a repeatable memory disclosure lets an attacker read code pages at run time and find gadgets in the randomised layout itself. ASLR raises the cost of code reuse, but on its own it does not stop it.

**Shadow stacks guard returns.** A shadow stack keeps a second copy of every return address in memory that ordinary stores cannot write, and each return compares the two copies. A ROP chain overwrites only the ordinary copy, so the first corrupted return fails the check. The [CFI chapter](/control-flow-integrity-principles#shadow-stacks) explains the designs, and [Zicfiss](/riscv-zicfiss-shadow-stacks) is RISC-V's hardware version. A shadow stack is precise for returns but does nothing for indirect jumps and calls, so JOP and COP pass it.

**Landing pads guard indirect calls and jumps.** With [Zicfilp](/riscv-zicfilp-landing-pads), an indirect call or jump through any register other than `x1`, `x5` and `x7` must land on an `lpad` instruction, which the compiler places at the start of each function whose address is taken. `x1` and `x5` are the link registers that returns use, and `x7` is reserved for jumps that software guards itself. A jump into the middle of a function, where most gadgets start, raises a software-check exception. The bare-metal program below runs on QEMU's model of a RISC-V machine with landing pads switched on in machine mode. It stores a function pointer in memory and calls through it twice: once holding `log_msg`, which starts with a pad, and once holding `log_msg + 4`, the address of its second instruction, as a corrupted pointer might.

```asm id="lpad-key"
call_through:                           # call what the pointer holds
        mv   s1, ra
        ld   a5, 0(s2)
        jalr ra, 0(a5)                  # indirect call: a pad expected
        mv   ra, s1
        ret

        .balign 4
log_msg:
        auipc x0, 0                     # lpad 0: a pad for any label
        mv   s3, ra
        la   a0, m_log
        call puts
        mv   ra, s3
        ret
```

```text output-of="lpad_reuse"
pointer = log_msg:     log_msg ran
pointer = log_msg + 4: trap, mcause 18, mtval 2
```

The first call lands on the pad and the function runs. The second jumps to `mv s3, ra`, which is not a pad, and the hart traps before executing it, with exception code 18 (software check) and trap value 2 (landing-pad fault); the handler reports this and resumes after the call. `lpad` is encoded as `auipc` with destination `x0`, so on a core without the extension it is a harmless no-op. Landing pads are coarse without labels: any function that starts with a pad is still a valid target from any call site. Labels narrow that set, as [the landing-pad chapter](/riscv-zicfilp-landing-pads#labels) shows.

<details><summary>Full program</summary>

```asm title="lpad_reuse.S"
# A function pointer kept in memory is loaded and called through jalr
# twice, with Zicfilp landing pads switched on in M mode. First it holds
# log_msg, whose first instruction is a landing pad; then it holds
# log_msg + 4, an address inside the function, as a corrupted pointer
# might. Smepmp is switched on only because QEMU implements mseccfg,
# where the MLPE bit lives, together with it; its own bits stay 0.
        .equ UART, 0x10000000
        .equ MSECCFG, 0x747
        .equ MLPE, 1 << 10              # mseccfg.MLPE: pads in M mode
        .equ MPELP_BIT, 41              # mstatus.MPELP on RV64

        .option norvc
        .section .text.init
        .globl _start
_start: la   t0, trap
        csrw mtvec, t0
        li   t0, MLPE
        csrs MSECCFG, t0                # landing pads on in M mode
        la   s2, _stack_top             # a free word of RAM: the pointer

        la   t0, log_msg                # the value the program stores
        sd   t0, 0(s2)
        la   a0, m_first
        call puts
        call call_through

        la   t0, log_msg + 4            # the value after a corruption
        sd   t0, 0(s2)
        la   a0, m_second
        call puts
        call call_through
        j    pass

        .balign 4
call_through:                           # call what the pointer holds
        mv   s1, ra
        ld   a5, 0(s2)
        jalr ra, 0(a5)                  # indirect call: a pad expected
        mv   ra, s1
        ret

        .balign 4
log_msg:
        auipc x0, 0                     # lpad 0: a pad for any label
        mv   s3, ra
        la   a0, m_log
        call puts
        mv   ra, s3
        ret

        .balign 4
trap:   mv   s4, ra                     # ra: just after the jalr
        la   a0, m_trap
        call puts
        csrr a1, mcause
        call putdec
        la   a0, m_tval
        call puts
        csrr a1, mtval
        call putdec
        li   t0, UART
        li   t1, '\n'
        sb   t1, 0(t0)
        li   t0, 1
        slli t0, t0, MPELP_BIT
        csrc mstatus, t0                # expect no pad after mret
        csrw mepc, s4                   # resume after the call
        mret

puts:                                   # print the string at a0
        li   t0, UART
1:      lbu  t1, 0(a0)
        beqz t1, 2f
        sb   t1, 0(t0)
        addi a0, a0, 1
        j    1b
2:      ret

putdec:                                 # print a1 (below 100) in decimal
        li   t0, UART
        li   t3, 10
        blt  a1, t3, 1f
        divu t4, a1, t3
        addi t4, t4, '0'
        sb   t4, 0(t0)
        remu a1, a1, t3
1:      addi a1, a1, '0'
        sb   a1, 0(t0)
        ret

        .include "exit.S"

        .section .rodata
m_first:  .asciz "pointer = log_msg:     "
m_second: .asciz "pointer = log_msg + 4: "
m_log:    .asciz "log_msg ran\n"
m_trap:   .asciz "trap, mcause "
m_tval:   .asciz ", mtval "

```

</details>

**Pointer authentication signs the pointers.** Arm's [pointer authentication](/cet-bti-and-pointer-authentication#pac-idea) stores a short keyed MAC in the unused upper bits of a return address or function pointer when it is created and checks it before use. Bytes written by an overflow carry no valid MAC unless the attacker guesses one, so the corrupted pointer faults when it is authenticated. It makes corrupted pointers unusable on both edges, but a pointer that was signed legitimately can still be reused in another place unless the signature binds a context such as the stack pointer.

**Capabilities make pointers unforgeable.** On a [CHERI](/cheri-capabilities#tag) machine every pointer, including every code pointer, is a capability with bounds, permissions and a hidden validity tag that ordinary data writes clear. Overflowing bytes into a function pointer clears its tag, and the call faults. In `reply.c` the copy stays inside `r`, the object whose bounds the pointer carries, so by default the bounds do not stop it, and it is the cleared tag on `reply` that makes the call fault. With sub-object bounds switched on, an option compilers offer but do not enable by default, the bounds of `name` would stop the overflow itself, at the first step of the [Eternal War chain](/memory-safety-errors-on-riscv#eternal-war) instead of at the call.

The defences differ in what they stop and what they cost:

| Defence | Guards | Leaves open |
|---|---|---|
| ASLR | addresses of code | leaks, and guessing where the bits are few |
| Shadow stack | returns | JOP, COP |
| Landing pads (unlabelled) | indirect calls and jumps | any pad as target |
| Pointer authentication | signed pointers | reuse of signed pointers |
| Capabilities | every pointer | reuse of capabilities the program holds |

Their reported costs differ too. ASLR adds no measurable overhead (0% in the SoK). Software shadow stacks cost 3% to 14% (Burow et al.). On the 64-bit CVA6 core, shadow stacks and landing pads together added 1.0% area, reported by Manoni and colleagues in 2026, and the same design ran the MiBench automotive programs at most 15.6% slower. For pointer authentication on return and function pointers, Liljestrand and colleagues estimated under 0.5% in 2019 (PARTS) by emulating the signing instructions on a core that lacked them. Capabilities grow every pointer from 8 to 16 bytes.

None of these defences looks at data that is not a code pointer. An overflow that changes a flag such as `admin` in [the previous chapter](/memory-safety-errors-on-riscv#spatial-temporal) never touches a return or an indirect call, so every rung of this ladder lets it pass. That is the subject of [the next chapter](/data-oriented-attacks-and-information-leaks#two-kinds).

<Quiz id="q6" />

<Quiz id="q7" />

## Exercise: which defence stops which chain {#exercise}

A 64-bit RISC-V Linux program has W^X, ASLR and a shadow stack, but no landing pads. Two attackers each have a stack overflow and an information leak. The first builds a return-oriented chain; the second corrupts a function pointer and builds a jump-oriented chain. Which attack does each deployed defence stop, and what would stop the second attacker?

> [!SOLUTION] Show solution
> 1. W^X stops neither. Both attackers run only existing code from executable pages, and they write only data.
> 2. ASLR stops neither, because both have a leak. One leaked code address gives a library's base, and every gadget in that library is the base plus a fixed offset.
> 3. The shadow stack stops the first attacker. The first corrupted return in the chain loads an address that differs from the shadow copy, and the check fails before the gadget runs.
> 4. The shadow stack does not stop the second attacker. A jump-oriented chain transfers control with indirect jumps through registers other than the link registers, which are forward edges, and returns that do happen still match their shadow copies.
> 5. The second attacker is stopped by a forward-edge defence: landing pads, which refuse any target that is not an `lpad`, so gadgets in the middle of functions become unusable, with labels to narrow the remaining function entries; pointer authentication on the function pointer; or capabilities, whose tags make the overwritten pointer unusable.

## Sources {#sources}

- Solar Designer, "return-to-libc" attack, Bugtraq mailing list, August 1997.
- H. Shacham, "The Geometry of Innocent Flesh on the Bone: Return-into-libc without Function Calls (on the x86)", ACM CCS, 2007.
- E. Buchanan, R. Roemer, H. Shacham and S. Savage, "When Good Instructions Go Bad: Generalizing Return-Oriented Programming to RISC", ACM CCS, 2008.
- S. Checkoway, L. Davi, A. Dmitrienko, A.-R. Sadeghi, H. Shacham and M. Winandy, "Return-Oriented Programming without Returns", ACM CCS, 2010.
- T. Bletsch, X. Jiang, V. W. Freeh and Z. Liang, "Jump-Oriented Programming: A New Class of Code-Reuse Attack", ACM AsiaCCS, 2011.
- G.-A. Jaloyan, K. Markantonakis, R. N. Akram, D. Robin, K. Mayes and D. Naccache, "Return-Oriented Programming on RISC-V", ACM AsiaCCS, 2020.
- G. Gu and H. Shacham, "Return-Oriented Programming in RISC-V", preprint, 2020.
- H. Shacham, M. Page, B. Pfaff, E.-J. Goh, N. Modadugu and D. Boneh, "On the Effectiveness of Address-Space Randomization", ACM CCS, 2004.
- K. Z. Snow, F. Monrose, L. Davi, A. Dmitrienko, C. Liebchen and A.-R. Sadeghi, "Just-In-Time Code Reuse: On the Effectiveness of Fine-Grained Address Space Layout Randomization", IEEE Symposium on Security and Privacy, 2013.
- L. Szekeres, M. Payer, T. Wei and D. Song, "SoK: Eternal War in Memory", IEEE Symposium on Security and Privacy, 2013.
- G. Roascio, N. Maunero and G. Costa, "Control-Flow Integrity for Resource-Constrained Devices", Computers & Security, 2026.
- N. Burow et al., "Control-Flow Integrity: Precision, Security, and Performance", ACM Computing Surveys, 2017.
- H. Liljestrand, T. Nyman, K. Wang, C. Chinea Perez, J.-E. Ekberg and N. Asokan, "PAC it up: Towards Pointer Integrity using ARM Pointer Authentication", USENIX Security, 2019.
- S. Manoni, E. Parisi, R. Tedeschi, D. Rossi, A. Acquaviva and A. Bartolini, "CVA6-CFI: A First Glance at RISC-V Control-Flow Integrity Extensions", IEEE ISCAS, 2026.
- The RISC-V Instruction Set Manual, Volume I (Unprivileged), the chapters on the base integer instructions, the C extension and control-flow integrity.
