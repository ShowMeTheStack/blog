---
title: "Memory-Safety Errors at the Machine Level: Spatial and Temporal Bugs in the RISC-V Stack Frame and Heap"
slug: "memory-safety-errors-on-riscv"
date: "2026-12-24"
updated: "2026-12-24"
description: "A memory-safety error is an access outside an object's bounds or outside its lifetime. This chapter shows both kinds in small C programs, follows a stack overflow into the saved return address of a RISC-V frame, maps the steps of an attack with the Eternal War model, and tests stack canaries, W^X and ASLR on the same toy program."
tags: [hardware-security, memory-safety, buffer-overflow, use-after-free, risc-v, stack-canary, wx, aslr, pmp]
series: "Hardware Security"
series_order: 58
teaches: [hws-spatial-vs-temporal-errors, hws-riscv-frame-and-saved-ra, hws-eternal-war-model, hws-classic-mitigations-canary-wx-aslr]
mentions: [buffer-overflow, stack-smashing, use-after-free, riscv-prologue-epilogue, stack-smashing-defenses, hardening-flags]
prerequisites: [case-study-opentitan, riscv-branches-jumps-and-calling-convention, secure-coding-in-c]
merged_from: []
---

The isolation mechanisms of the previous part keep one program away from another. They do nothing about a program that damages itself. A C program that writes one byte past an array, or reads through a pointer after `free`, can corrupt its own data and its own return addresses, and an attacker who controls its input can steer that damage. The Chromium project reports that around 70% of its high-severity security bugs are memory-safety problems, and that half of those are uses after free.

This chapter looks at such bugs from the machine's side. It separates the two kinds of error, follows one overflow into a RISC-V stack frame byte by byte, lays out the steps from a bug to a hijacked program, and then tests the three classic mitigations on the chapter's own toy program. Every experiment runs a small program written here under `qemu-riscv64`, the user-mode emulator for 64-bit RISC-V Linux, and stops at the crash or at the mitigation's response.

**Prerequisites:** [the RISC-V calling convention and prologues](/riscv-branches-jumps-and-calling-convention#prologue-epilogue) for `ra`, `s0` and stack frames; [secure coding in C](/secure-coding-in-c#buffer-overflow) for buffer overflows in C.

## Spatial and temporal errors {#spatial-temporal}

Every pointer in a C program is meant to refer to one object: an array, a structure, a block from `malloc`. That object has bounds, the range of addresses it occupies, and a lifetime, the stretch of time during which it exists. A local array lives until its function returns; a heap block lives from `malloc` until `free`.

> [!DEFINITION] Spatial and temporal safety
> An access is **spatially safe** if it stays inside the bounds of the object its pointer was derived from. It is **temporally safe** if it happens during that object's lifetime. A **spatial error** (an out-of-bounds read or write, such as a buffer overflow) breaks the first rule; a **temporal error** (a use after free, a double free, a pointer to a local variable used after its function returned) breaks the second.

The two properties are independent. A pointer can be inside its bounds and still temporally wrong, as when it points to a freed block. A bounds check alone therefore gives no temporal safety, and a lifetime check alone gives no spatial safety. The C standard makes both kinds of error undefined behaviour, so a compiler and a library owe the program nothing once one happens.

Figure 1 shows one error of each kind with friendly addresses.

![Top: an account object at address 1000 holds name, bytes 1000 to 1007, and admin, bytes 1008 to 1011. The loop writes name[8], which is byte 1008, the first byte of admin, so admin becomes 65. Bottom: one 16-byte heap block at address 2000 at three moments: holding alice for session, freed with session still pointing to it, and handed to other, which stores mallory, so reading through session gives mallory.](figures/errors.svg)

*Figure 1. A spatial error (top) and a temporal error (bottom).*

**A spatial error.** The structure below holds an 8-byte name and a flag. The loop condition `i <= 8` runs once too often and writes `name[8]`, one byte past the array.

```c title="account.c"
#include <stdio.h>
#include <stdlib.h>

struct account {
    char name[8];
    int admin;                      /* 0 means an ordinary user */
};

int main(void)
{
    struct account *a = calloc(1, sizeof *a);
    if (a == NULL)
        return 1;
    for (int i = 0; i <= 8; i++)    /* bug: <= writes name[8] */
        a->name[i] = 'A';
    printf("sizeof(struct account) = %zu\n", sizeof *a);
    printf("admin = %d\n", a->admin);
    free(a);
    return 0;
}
```

Built for 64-bit RISC-V Linux and run under `qemu-riscv64`, it prints `sizeof(struct account) = 12` and `admin = 65`. The structure is 8 bytes of name followed by a 4-byte `int`, so in Figure 1 `name[8]` is address 1008, the first byte of `admin`. 64-bit RISC-V Linux stores data little-endian (the ISA also permits big-endian data, but Linux and the standard ABIs use little-endian), so that byte is the lowest byte of the integer, and the character `'A'`, 0x41, turned `admin` from 0 into 65.

This error never leaves the 12-byte block that `calloc` returned. A monitor that only asks "does this access land in an allocated block?" sees nothing wrong. Brohet and Regazzoni's 2023 survey of memory-corruption defences for RISC-V makes this point about ARMOR, a hardware heap monitor that tracks every `malloc` and `free`: it catches accesses to unallocated memory but misses an overflow from one heap object into the next one, and none of the designs the survey reviews catches an overflow inside one object, because the allocator knows an object's size but not its fields. Changing a flag such as `admin` is a data-only attack, the subject of [a later chapter](/data-oriented-attacks-and-information-leaks).

**A temporal error.** The next program frees a block, asks for another of the same size, and then reads through the old pointer.

```c title="uaf.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char *session = malloc(16);
    if (session == NULL)
        return 1;
    strcpy(session, "alice");
    free(session);                  /* session now dangles */

    char *other = malloc(16);       /* same size as the freed block */
    if (other == NULL)
        return 1;
    strcpy(other, "mallory");

    printf("session = %s\n", session);  /* bug: use after free */
    free(other);
    return 0;
}
```

It prints `session = mallory`. The GNU C library keeps recently freed small blocks on per-thread lists and hands the most recent one back for the next request of the same size, so `other` received the very block `session` still points to (address 2000 in Figure 1). The dangling pointer now aliases a live object of someone else's choosing. This is why a use after free is dangerous: if the old object held a function pointer or a length, the new owner's bytes are read in its place. GCC warns about this simple case at compile time, because the `free` and the use sit next to each other in one function; in real programs they are usually far apart, and no warning appears.

A **double free** passes the same pointer to `free` twice. The allocator's own lists then hold one block twice, so two later `malloc` calls can return the same memory. The library detects some of these cases and aborts, but not all.

> [!DEEPER] Going deeper: even looking at a freed pointer is undefined
> The C standard says that the value of a pointer becomes indeterminate when the object it points to reaches the end of its lifetime. Comparing `session == other` after the `free` is therefore already undefined, although almost every compiler just compares the bits. Some sanitizers and capability machines use exactly this freedom: a [CHERI](/cheri-sealing-and-temporal-safety#revocation) system can revoke stale capabilities so that the old pointer can no longer be used at all.

<Quiz id="q1" />

## The RISC-V frame and the saved return address {#frame}

On RISC-V the return address does not live on the stack by default. `jal` and `jalr` write it into register `ra` (x1), and `ret` jumps back through `ra`. The trouble starts in a non-leaf function, one that calls others: its own calls overwrite `ra`, so its prologue stores `ra` in its stack frame and its epilogue loads it back just before `ret`. The calling convention also keeps the stack pointer 16-byte aligned and, when a frame pointer is used, keeps it in `s0`; the [RISC-V calling-convention chapter](/riscv-branches-jumps-and-calling-convention#frame-pointer) builds these frames by hand. Once `ra` sits in ordinary memory, a write that runs past a local array can reach it.

The toy program of this chapter has exactly that shape. `greet` copies a name into a 16-byte array with `strcpy`, which copies until it has copied the terminating zero byte, however far away that is.

```c title="greet.c"
#include <stdio.h>
#include <string.h>

void greet(const char *name)
{
    char buf[16];
    strcpy(buf, name);              /* bug: no length check */
    printf("hello %s\n", buf);
    fflush(stdout);                 /* print before any crash */
}

int main(void)
{
    static char line[64];
    if (fgets(line, sizeof line, stdin) == NULL)
        return 1;
    line[strcspn(line, "\n")] = '\0';
    greet(line);
    puts("greet returned normally");
    return 0;
}
```

To see where `buf` and the saved `ra` are, compile the program for 64-bit RISC-V Linux without optimisation and with `-fno-stack-protector` (the compiler used here turns the protector on by default, as several Linux distributions do), then disassemble `greet` with `objdump`. The listing below keeps the prologue up to the point where `buf`'s address is formed, and the epilogue; the calls in between are left out.

```text output-of="dis_plain"
<greet>:
    addi   sp,sp,-48
    sd     ra,40(sp)
    sd     s0,32(sp)
    addi   s0,sp,48
    sd     a0,-40(s0)
    addi   a5,s0,-32
    ...
    ld     ra,40(sp)
    ld     s0,32(sp)
    addi   sp,sp,48
    ret
```

Read it line by line. The prologue moves `sp` down by 48 bytes, stores `ra` 40 bytes above the new `sp` and the caller's `s0` 32 bytes above it, and then points `s0` at the old `sp`, the top of the frame. The argument `name` arrives in `a0` and is spilled to `s0 - 40`, because unoptimised code keeps every variable in memory. Finally `a5 = s0 - 32` is the address of `buf`, the first argument of `strcpy`. Measured from `s0`, the saved `ra` is at `s0 - 8` and the saved `s0` at `s0 - 16`.

Figure 2 places this frame at friendly addresses. Suppose `main` calls `greet` with `sp` = 1024. The prologue leaves `sp` = 976 and `s0` = 1024, so `buf` occupies 992 to 1007, the saved `s0` 1008 to 1015 and the saved `ra` 1016 to 1023. The slot at 984 holds `name` and the one at 976 is unused. Above 1024 lies the frame of `main`, with its own saved `s0` at 1024 and saved `ra` at 1032.

![A column of 8-byte slots, higher addresses at the top. greet is entered with sp = 1024 and its prologue moves sp to 976. Slots: 1016 saved ra, 1008 saved s0, 1000 and 992 buf, 984 the spilled argument name, 976 unused. Above 1024 lies main's frame: saved s0 at 1024 and saved ra at 1032. On the right, the bytes of a long name in each slot: 0 to 15 in buf, 16 to 23 on the saved s0, 24 to 31 on the saved ra, 32 to 39 on main's saved s0, and the terminating zero of a 40-character name on main's saved ra.](figures/frame.svg)

*Figure 2. The frame of `greet` without the stack protector, entered with `sp` = 1024.*

The offset that matters is the distance from the start of `buf` to the saved `ra`:

$$
(s_0 - 8) - (s_0 - 32) = 24 \text{ bytes.}
$$

The stack grows toward lower addresses, but `strcpy` writes toward higher ones, from `buf` up through the saved registers. A name of $L$ characters makes it write $L + 1$ bytes, from 992 to $992 + L$.

## What a long name does to the frame {#overflow}

The worked example is the program fed names of four lengths. The arithmetic predicts what each one damages:

- **3 characters** ("Ada"): 4 bytes, 992 to 995, all inside `buf`.
- **20 characters**: 21 bytes, 992 to 1012. Bytes 16 to 20 of the copy overwrite five of the eight bytes of the saved `s0`. `greet` restores a wrong `s0` into `main`, but the unoptimised `main` never uses `s0` again, so nothing visible happens.
- **24 characters**: the terminating zero lands at $992 + 24 = 1016$, the lowest byte of the saved `ra`. One zero byte changes the return address.
- **40 characters**: the copy covers 992 to 1032. The saved `ra` becomes eight bytes of 0x41, bytes 32 to 39 overwrite `main`'s saved `s0`, and the zero lands on the lowest byte of `main`'s saved `ra`.

Here is the unprotected build on all four inputs; each file holds a name and a newline, and the bracketed line is the exit status the shell reports.

```text output-of="plain_runs"
$ qemu-riscv64 ./greet < ada.txt
hello Ada
greet returned normally
[exit status 0]
$ qemu-riscv64 ./greet < name20.txt
hello AAAAAAAAAAAAAAAAAAAA
greet returned normally
[exit status 0]
$ qemu-riscv64 ./greet < name24.txt
hello AAAAAAAAAAAAAAAAAAAAAAAA
[exit status 139]
$ qemu-riscv64 ./greet < long.txt
hello AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
[exit status 139]
```

The 20-character run is the uncomfortable one: the frame was corrupted and the program carried on as if nothing had happened. Undefined behaviour does not promise a crash.

For the 40-character name, `ld ra,40(sp)` loads the eight bytes at 1016, all 0x41, and `ret` jumps there. `ret` is `jalr x0, 0(ra)`, which clears bit 0 of the target, so the program tries to fetch its next instruction from an address made of the byte 0x41 repeated eight times, with bit 0 cleared. Nothing is mapped there, so the fetch faults; on a RISC-V Linux machine the kernel would turn the instruction page fault into `SIGSEGV`, and under `qemu-riscv64` the emulator does the same and delivers `SIGSEGV`. The status 139 is $128 + 11$, the shell's way of reporting death by signal 11. With the 24-character name, the zeroed low byte moved the return address to another place inside the program's code, and running from there crashed the program as well.

The crash matters less than the reason for it. Whoever chooses bytes 24 to 31 of the input chooses the value `ret` loads into the program counter. Because the data is little-endian, byte 24 becomes the lowest byte of that value. The toy stops here, at the crash; the rest of the chapter is about what stops an attacker from going further.

**Problem.** In Figure 2, what is the shortest name that changes the saved `ra` at all, and what is the shortest name that replaces all eight of its bytes with characters of the name?

> [!SOLUTION] Show solution
> 1. A name of $L$ characters writes bytes 992 to $992 + L$, the last one being the terminating zero.
> 2. The saved `ra` starts at 1016. The first write to reach it is the terminator when
>
>    $$
>    992 + L = 1016, \quad L = 24.
>    $$
>
> 3. To fill all eight bytes, 1016 to 1023, with characters, the last character must land on 1023, so $992 + L - 1 = 1023$, which gives $L = 32$. The terminator then falls on 1024, in `main`'s frame.

<Quiz id="q2" />

## The Eternal War model {#eternal-war}

A memory bug is the first step of an attack, and an attacker needs several more. In 2013, Szekeres, Payer, Wei and Song described these steps as one general model in "SoK: Eternal War in Memory" (IEEE Symposium on Security and Privacy). Their point was that every defence acts at a particular step, so the model shows both which attacks a defence stops and which it leaves open. The model starts from an attacker who can feed input to a program that contains a memory error.

Figure 3 shows the path to a control-flow hijack, with the toy program's version of each step.

![Six steps from top to bottom, each with the toy program's version and the defence that can stop it. 1: a pointer goes out of bounds or dangles (strcpy runs past buf): memory safety. 2: the pointer is used to write or read (the copy writes 41 bytes): memory safety. 3: a code pointer is modified (the saved ra at buf + 24): code pointer integrity. 4: to an address the attacker knows (bytes of 0x41 are no real address): address space randomisation. 5: used by a return or indirect jump (ret loads the saved ra): control-flow integrity, a shadow stack or the canary check. 6: injected or reused code runs: non-executable data. The outcome is a control-flow hijack; data-only attacks and leaks leave the control-flow path at step 3.](figures/chain.svg)

*Figure 3. The attack chain of the Eternal War model, with the policy that can cut each step.*

1. **Make a pointer go out of bounds, or make it dangle.** This is the bug itself: `strcpy` running past `buf`, or `session` after its `free`.
2. **Use the pointer to write (or free), or to read.** Memory safety, enforced by bounds and lifetime checks, stops an attack at these first two steps and therefore stops every attack in the model.
3. **Modify something.** The attacker changes either code, a code pointer (a return address, a function pointer, a table of virtual functions), a data variable, or, on the read path, outputs data. Code integrity (code pages are not writable) blocks the first, code pointer integrity the second, data integrity the third.
4. **Give it a value that works:** the address of the code the attacker wants, or a chosen data value. The attacker must know addresses. Address space randomisation attacks this step by making them unknown.
5. **Get the program to use the corrupted value.** A code pointer only matters once an indirect call, an indirect jump or a return loads it into the program counter. Control-flow integrity checks the target at this moment, and a shadow stack keeps a second copy of each return address to compare against.
6. **Run the attacker's code:** either new code injected into a data area, or existing code reused in a new order. Non-executable data stops the first. Reused code is the subject of [the next chapter](/code-reuse-attacks-and-their-defences).

The model ends in four outcomes. A *code corruption attack* rewrites code. A *control-flow hijack* runs attacker-chosen code through a corrupted code pointer. A *data-only attack* changes a variable and lets the program use it, as `admin` above. An *information leak* reads data out through a corrupted pointer. The last two branch off at step 3 and never touch a code pointer, so the control-flow defences at steps 4 to 6 (address randomisation of code, control-flow integrity, non-executable data) are blind to them. A data-only attack still needs steps 4 and 5 on its own branch: a value that works, and legitimate code that uses the corrupted variable. The SoK places data space randomisation and data-flow integrity there; an information leak stops once the data has been output.

The toy program walks the chain as far as step 5. Brohet and Regazzoni group defences the same way, in three stages: *access validation* (checking each access, steps 1 and 2), *information obfuscation* (hiding the layout, step 4) and *corruption detection* (noticing a changed value before it is used, step 5).

Why not stop everything at step 1? Because full memory safety for C is expensive when added afterwards. The SoK collected the reported overheads: SoftBound with CETS, which checks both bounds and lifetimes, averaged 116% extra run time with a maximum of 300%, while stack canaries cost 0% on average and at most 5%, and non-executable pages and ASLR cost nothing measurable. The defences that were deployed are the cheap ones that act late in the chain. The next three sections test them on `greet`.

<Quiz id="q3" />

## Stack canaries {#canary}

A **stack canary** is a secret value that a protected function stores between its local arrays and its saved registers on entry, and checks just before it returns. A contiguous overflow from an array toward the saved `ra` must overwrite the canary first, so the check notices and the program aborts before `ret` uses the damaged address. In the Eternal War model it is a detector at step 5 for one kind of code pointer, the return address of the current function. The [levels of GCC's protector](/secure-coding-in-c#stack-canary) decide which functions get one; `-fstack-protector-strong`, the usual choice, protects every function that has a local array or takes the address of a local variable, so `greet` qualifies.

Here is `greet` compiled with `-fstack-protector-strong`, again showing the prologue and, after the calls, the part before the return:

```text output-of="dis_ssp"
<greet>:
    addi   sp,sp,-64
    sd     ra,56(sp)
    sd     s0,48(sp)
    addi   s0,sp,64
    sd     a0,-56(s0)
    auipc  a5,0x76
    ld     a5,1848(a5)
    ld     a4,0(a5)
    sd     a4,-24(s0)
    li     a4,0
    addi   a5,s0,-40
    ...
    auipc  a5,0x76
    ld     a5,1782(a5)
    ld     a4,-24(s0)
    ld     a5,0(a5)
    xor    a5,a5,a4
    li     a4,0
    beqz   a5,<greet+0x66>
    jal    <__stack_chk_fail>
    ld     ra,56(sp)
    ld     s0,48(sp)
    addi   sp,sp,64
    ret
```

The `auipc` and `ld` pair loads the address of the global `__stack_chk_guard`, which the C library fills with a random value when the program starts. The prologue copies the guard into the frame at `s0 - 24` and then clears `a4`, so the secret does not linger in a register. Before returning, the function loads the frame's copy and the guard, XORs them (the result is zero only if they are equal) and branches past the call to `__stack_chk_fail` when they match. That function prints a message and aborts the process.

The frame grew from 48 to 64 bytes, and `buf` moved down to `s0 - 40`, so the canary sits directly above it. Figure 4 compares the two frames at the same friendly addresses: with the protector, `buf` is 984 to 999, the canary 1000 to 1007, and the saved `ra` still 1016. The distance from `buf` to the saved `ra` is now $(s_0 - 8) - (s_0 - 40) = 32$ bytes, and any contiguous overflow that reaches the saved registers crosses the canary on the way.

![Two columns of 8-byte slots from 1016 down to 960. Left, no protector, 48-byte frame: saved ra 1016, saved s0 1008, buf 992 to 1007, name 984, unused 976; buf to saved ra is 24 bytes. Right, strong protector, 64-byte frame: saved ra 1016, saved s0 1008, canary 1000, buf 984 to 999, unused 976, name 968, unused 960; buf to saved ra is 32 bytes with the canary in between.](figures/canary.svg)

*Figure 4. The canary sits between `buf` and the saved registers.*

> [!REALRUN] On a real machine
> The protected build under `qemu-riscv64`, given names of 16, 17 and 40 characters. The library's message goes to the error stream and is shown here with the program's output.
>
> ```text output-of="ssp_runs"
> $ qemu-riscv64 ./greet-ssp < name16.txt
> hello AAAAAAAAAAAAAAAA
> greet returned normally
> [exit status 0]
> $ qemu-riscv64 ./greet-ssp < name17.txt
> hello AAAAAAAAAAAAAAAAA
> *** stack smashing detected ***: terminated
> [exit status 134]
> $ qemu-riscv64 ./greet-ssp < long.txt
> hello AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
> *** stack smashing detected ***: terminated
> [exit status 134]
> ```
>
> The 40-character name that crashed the unprotected build now ends in an orderly abort, status 134, which is $128 + 6$ for `SIGABRT`; the corrupted return address was never used. The 17-character name already aborts: its seventeenth character replaces the canary's lowest byte and its terminator lands on the next one. The 16-character name passes: its terminating zero lands on the canary's lowest byte, and the GNU C library always makes that byte zero, so the check still matches. The zero byte is deliberate. String functions stop at it, so an overflow through `strcpy` cannot write the canary back intact behind it, and a string read cannot print the canary out.

**What it costs.** Comparing the two disassemblies, the protector adds five instructions on entry and seven before the return, which run on every call, plus the call to `__stack_chk_fail` that runs only when the check fails; with one padding `nop` of the unprotected build gone, the whole function grew from 25 to 37 instructions. The frame grew by 16 bytes. For a function this small that is a lot in relative terms, but `-fstack-protector-strong` leaves alone functions that have no local arrays and take no local's address, and the SoK's figure of 0% average and 5% worst case is why canaries are on by default in many distributions.

**What it misses.** The canary detects one pattern: a contiguous write that runs from a stack array up through the canary to the saved registers, noticed at the moment of return.

- An **arbitrary write**, where the attacker controls the address as well as the value (an indexed store `buf[i] = c` with an attacker's `i`, or a corrupted pointer), can change the saved `ra` directly and leave the canary untouched. The SoK lists "direct overwrite" as the main way around stack cookies.
- A **leak** of the canary lets the attacker write it back unchanged, so the check passes.
- Anything the overflow damages **before** the return is used without a check. GCC's protector already places scalar locals and the copies of arguments below the arrays, out of reach of an overflow that runs upward, but another array in the frame, or a field next to a buffer inside one structure (like `admin` beside `name`), is still exposed.
- **Heap** overflows and uses after free are outside its reach, and so are corrupted function pointers anywhere.

> [!DEEPER] Going deeper: guessing a canary byte by byte
> The canary is chosen once per process and inherited by every child that `fork` creates. A server that forks a child per connection therefore presents the same canary again and again, and a wrong guess crashes only the child. In 2014, Bittau and colleagues showed in "Hacking Blind" (IEEE Symposium on Security and Privacy) that an attacker can then guess the canary one byte at a time: overwrite only its first unknown byte, and the child survives exactly when the guess is right. A 64-bit canary with a fixed zero byte has seven random bytes, so this takes at most $7 \times 256 = 1792$ attempts instead of about $2^{56}$ for a blind guess of all seven. Re-randomising the canary in each child, or executing a fresh program instead of forking, removes the shortcut.

<Quiz id="q4" />

## W^X: memory that is writable or executable {#wx}

Step 6 of the chain, in its oldest form, needs memory that is both writable and executable: the attacker writes machine code into a buffer and makes the corrupted return address point at it. **W^X** (write XOR execute, also called non-executable data, NX or DEP) is the policy that no memory is writable and executable at the same time. Code pages are readable and executable, data, heap and stack pages readable and writable. The SoK points out that W^X combines two of its policies: non-executable data stops injected code from running, and non-writable code stops code from being rewritten.

On RISC-V the mechanism is in the page tables. Every [Sv39 page-table entry](/riscv-sv39-page-tables#rwx) has separate R, W and X permission bits, and fetching an instruction from a page without X raises an instruction page fault, exception code 12, which Linux turns into `SIGSEGV`. The hardware allows a page with both W and X set; W^X is a rule the operating system follows when it creates mappings. Linux maps a program's stack without X unless the executable asks for an executable stack in its `PT_GNU_STACK` header.

The program below puts one instruction, `ret`, into an array on the stack and calls it. It injects nothing harmful; it only asks whether the stack can execute.

```c title="nx.c"
#include <stdio.h>

int main(void)
{
    /* one RISC-V instruction, ret (jalr x0, 0(ra)), as little-endian bytes */
    unsigned char code[4] = {0x67, 0x80, 0x00, 0x00};
    void (*f)(void) = (void (*)(void))code;

    __builtin___clear_cache((char *)code, (char *)code + sizeof code);
    puts("calling 4 bytes on the stack");
    fflush(stdout);
    f();
    puts("returned: this stack is executable");
    return 0;
}
```

The call to `__builtin___clear_cache` is a RISC-V detail: instructions written as data are not guaranteed to be visible to instruction fetch until the program executes `fence.i` or asks the kernel to synchronise the caches, which is what this builtin does on Linux. The program is built twice, once normally and once linked with `-z execstack`, which marks the stack executable:

```text output-of="nx_runs"
$ qemu-riscv64 ./nx
calling 4 bytes on the stack
[exit status 139]
$ qemu-riscv64 ./nx-execstack
calling 4 bytes on the stack
returned: this stack is executable
[exit status 0]
```

With the default layout, the fetch from the stack faults and the program dies with `SIGSEGV`. Under `qemu-riscv64` the emulator plays the kernel's part: it tracks the guest's page permissions, applies `PT_GNU_STACK`, and delivers `SIGSEGV` for the fetch. Only the build that asked for an executable stack runs the instruction and returns. For `greet`, this means that even an attacker who controls the saved `ra` cannot point it at code in `buf`.

**What it costs.** For ordinary programs nothing measurable: the SoK lists 0% for page permissions. The cost falls on programs that create code at run time. A just-in-time compiler must write code into a page and then switch the page from writable to executable (or map the same memory twice, once each way), and every switch is a system call.

**What it misses.** W^X stops injected code and code rewriting. It does not stop the corruption itself, and it does not stop an attacker who points the corrupted `ra` at code that is already executable: library functions, or short instruction sequences ending in a return. That code reuse is why W^X led to return-oriented programming. Data-only attacks and leaks never execute anything new, so W^X does not touch them either.

<Quiz id="q5" />

## ASLR: addresses the attacker does not know {#aslr}

Step 4 of the chain needs a number: the address of the code or data the attacker wants. **Address space layout randomisation** (ASLR) makes that number unknown by placing the stack, the heap, the shared libraries and, for a **position-independent executable** (PIE), the program itself at a different random address every time the program starts. A program that is not position-independent was linked for one fixed address and its code cannot move.

On 64-bit RISC-V, Linux shifts the area where libraries are mapped by a random number of 4 KiB pages; the default is 18 random bits, and the kernel allows up to 24 with Sv39, a limit it computes as the 39 bits of a virtual address minus the 12 bits of the page offset minus 3. With 18 bits there are

$$
2^{18} = 262144
$$

possible positions, spread over $2^{18} \times 2^{12} = 2^{30}$ bytes, 1 GiB. A blind guess of one address is right with probability $1/262144$. If every wrong guess crashes the program and it restarts with a fresh layout, each guess is a new independent try and the expected number of tries is 262144. If the layout stays the same between tries, as it does for the children of a forking server, the attacker can try each position once, and needs on average about half of them, $2^{17} = 131072$.

> [!REALRUN] On a real machine
> This program prints one address from each region:
>
> ```c title="where.c"
> #include <stdio.h>
> #include <stdlib.h>
>
> int counter = 1;
>
> int main(void)
> {
>     int local = 2;
>     int *heap = malloc(sizeof *heap);
>     printf("code  %p\n", (void *)main);
>     printf("data  %p\n", (void *)&counter);
>     printf("heap  %p\n", (void *)heap);
>     printf("stack %p\n", (void *)&local);
>     free(heap);
>     return 0;
> }
> ```
>
> Each build ran twice; the two columns are the two runs, and the last line of each block names the regions that moved.
>
> ```text output-of="where_runs"
> qemu-riscv64, static
>   code   0x104f4          0x104f4
>   data   0x87008          0x87008
>   heap   0x8f420          0x8f420
>   stack  0x726f7cffea2c   0x778170dfea2c
>   moved: stack
> qemu-riscv64, static PIE
>   code   0x55555555d58c   0x55555555d58c
>   data   0x5555555d6008   0x5555555d6008
>   heap   0x5555555de200   0x5555555de200
>   stack  0x7f94089fea1c   0x75df68f7da1c
>   moved: stack
> x86-64 Linux host, PIE
>   code   0x5e9b31c771a9   0x5c9be0c981a9
>   data   0x5e9b31c7a010   0x5c9be0c9b010
>   heap   0x5e9b4ff22010   0x5c9c03e6b010
>   stack  0x7ffd465de58c   0x7fffc9547d2c
>   moved: code data heap stack
> ```
>
> Under `qemu-riscv64` only the stack moved, because QEMU takes the guest's stack from the host's randomised memory map but places the program and its heap itself, at the same addresses every time, even for a PIE. The emulator is not a kernel, so it shows the non-PIE layout correctly and the PIE layout poorly. The same program built as a PIE for the Linux host that runs QEMU shows what a kernel with ASLR does: code, data, heap and stack all moved between the two runs. A 64-bit RISC-V Linux kernel randomises a PIE in the same way.

**What it costs.** The SoK lists 0% for randomising libraries, heap and stack, and 10% on average (26% at most) for PIE on 32-bit x86, where position-independent code gives up one of very few registers to find its data. RISC-V, like x86-64, forms addresses relative to the program counter with `auipc`, so position-independent code costs it little.

**What it misses.** ASLR hides addresses and fixes no bug. One leaked pointer reveals where its whole region sits, which is why the SoK names information leaks as the main way around it; the [data-oriented attacks chapter](/data-oriented-attacks-and-information-leaks) follows that thread. Repeated guessing works against forking servers, as computed above. And on 32-bit systems the randomness is small: Linux's default for 32-bit RISC-V is 8 bits, only 256 positions.

<Quiz id="q6" />

## Microcontrollers: no MMU, no ASLR, and what PMP gives instead {#embedded}

The three mitigations above assume an application processor with an MMU and an operating system that builds a fresh address space for every program. A microcontroller usually has neither. Its firmware is linked for fixed addresses in flash, its RAM is a few hundred kilobytes or less, and every task shares one physical address space. There is no page table to carry an X bit and no loader to shift anything at start-up, so ASLR is essentially absent and W^X must come from somewhere else.

On RISC-V that somewhere is **physical memory protection** (PMP), introduced in the [PMP chapter](/riscv-pmp). Each PMP entry gives an address range its own R, W and X bits, so firmware can make flash readable and executable and RAM readable and writable, which is W^X without an MMU; an instruction fetch from RAM then raises an instruction access fault, exception code 1. Figure 5 compares the two worlds.

![Left, a 64-bit RISC-V Linux process: stack, libraries, heap, data and code, each with its permissions and shifted by a random amount at start. Right, a microcontroller with PMP only: peripherals, stack, a guard region with no permissions, heap and data in SRAM, and code in flash, at addresses fixed at link time. In both, no region is writable and executable.](figures/memory.svg)

*Figure 5. W^X with page tables and random placement (left); W^X with PMP regions at fixed addresses (right).*

Three details decide whether this protection is real.

- **Machine mode.** On a small core the firmware often runs entirely in M-mode, and ordinary PMP entries do not restrict M-mode unless they are locked. The lock bit, and the stronger rules of [Smepmp](/smepmp-machine-mode-lockdown#mml), make M-mode obey the table too; [PMP as a security boundary](/pmp-as-a-security-boundary#lock) covers what the lock freezes.
- **Stack guards.** A PMP region with no permissions just below the stack turns a stack that grows into the heap, a spatial error of the stack itself, into an immediate fault instead of silent corruption.
- **A random canary.** Canaries work on a microcontroller, but a canary fixed at build time is the same on every device and every boot, so it must be seeded at start-up from a [true random number generator](/true-random-number-generators#seed-csr).

Published measurements show how far these cheap defences go on small devices. In 2026, Roascio, Maunero and Costa (Computers & Security) ran Em-RIPE, a port of the RIPE attack benchmark to 32-bit Arm microcontrollers, with 105 combinations of overflow attacks. The stack canary alone stopped 15 of them (14.3%), the execute-never bit alone 70 (66.7%), and both together 85 (81.0%). The 20 that remained were code-reuse attacks whose targets were not on the stack. The authors' control-flow-integrity monitor stopped all 105. For memory safety rather than mitigation, small RISC-V cores can use capabilities, as in [CHERIoT](/cheriot-for-microcontrollers).

<Quiz id="q7" />

## The three mitigations side by side {#comparison}

The table puts the toy program's results next to the Eternal War steps. "Stops" means what each defence did to `greet` or `nx` in this chapter's runs.

| Defence | Step it acts at | What it did here | What it misses | Reported cost |
|---|---|---|---|---|
| Stack canary | 5, before `ret` | abort, status 134 | arbitrary writes, leaks, damage used before the return, heap | 0% average, 5% at most |
| W^X | 6 | `SIGSEGV` on the stack fetch | code reuse, data-only attacks | 0% |
| ASLR with PIE | 4 | stack moved under QEMU; all regions moved on the host | leaks, guessing against forking servers | 0%; 10% for PIE on 32-bit x86 |

None of the three touches steps 1 to 3: the overflow still happens and the saved `ra` is still overwritten. They make the damage harder to use. That is the gap the rest of this part fills, with shadow stacks and landing pads that guard step 5 precisely, and with capabilities and memory tagging that move the defence back to step 1.

## Exercise: a bigger buffer {#exercise}

Change `char buf[16]` to `char buf[24]` in `greet.c` and compile it again without the protector. Predict, before looking, how far the saved `ra` is from the start of `buf`, and how many characters a name needs for its terminator to reach the lowest byte of the saved `ra`.

> [!SOLUTION] Show solution
> 1. The disassembly of the new build begins `addi sp,sp,-64`, `sd ra,56(sp)`, `sd s0,48(sp)` and `addi s0,sp,64`, so the frame is 64 bytes and the saved `ra` is still at `s0 - 8`.
> 2. The argument is spilled to `s0 - 56` and `buf` is formed as `s0 - 40`. The 24-byte array now ends at `s0 - 17`, directly below the saved `s0`.
> 3. The distance from `buf` to the saved `ra` is
>
>    $$
>    (s_0 - 8) - (s_0 - 40) = 32 \text{ bytes,}
>    $$
>
>    so a name of 32 characters puts its terminator on the lowest byte of the saved `ra`. The larger buffer only moved the saved `ra` eight bytes further away; a length check in `greet` is what prevents the overflow.

The next chapter starts from the same corrupted `ra` and asks what an attacker can do once W^X forbids new code: [reuse the code that is already there](/code-reuse-attacks-and-their-defences).

## Sources {#sources}

- L. Szekeres, M. Payer, T. Wei and D. Song, "SoK: Eternal War in Memory", IEEE Symposium on Security and Privacy, 2013.
- M. Brohet and F. Regazzoni, "A Survey on Thwarting Memory Corruption in RISC-V", ACM Computing Surveys, 2023.
- G. Roascio, N. Maunero and G. Costa, "Control-Flow Integrity for Resource-Constrained Devices", Computers & Security, 2026.
- A. Bittau, A. Belay, A. Mashtizadeh, D. Mazières and D. Boneh, "Hacking Blind", IEEE Symposium on Security and Privacy, 2014.
- R. E. Bryant and D. R. O'Hallaron, *Computer Systems: A Programmer's Perspective*, 3rd ed., the section on out-of-bounds memory references and buffer overflow.
- RISC-V ELF psABI, the calling convention (stack alignment, `ra` and the frame pointer `s0`).
- The RISC-V Instruction Set Manual, Volume II (Privileged), the chapters on Sv39 page tables, physical memory protection and exception codes.
- The Chromium Projects, "Memory safety".
- The Linux kernel, architecture configuration for RISC-V (`ARCH_MMAP_RND_BITS_MIN` and `_MAX`).
