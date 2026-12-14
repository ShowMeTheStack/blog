---
title: "How a Computer Runs a Program"
slug: "how-do-computers-work"
date: "2024-01-09T00:18:32.675Z"
updated: "2026-12-13"
description: "A processor runs only machine code for its own instruction set. This chapter follows one small program through the three routes to machine code (compiling with an assembler, interpreting, and just-in-time compilation) and through the loader that turns an executable file into a running process."
tags: [operating-systems, machine-code, compiler, assembler, interpreter, jit, program-loading, elf]
series: "Operating Systems"
series_order: 1
teaches: [compilation-vs-interpretation, jit, assembler, program-loading]
mentions: [stored-program-concept, fetch-execute-cycle, instruction-set-architecture, machine-code, bytecode, two-pass-assembly, relocation, linker, elf-format, dynamic-loader, entry-point, bss-segment, aslr, deoptimization, on-stack-replacement, w-xor-x, memory-hierarchy, system-call-idea]
prerequisites: [your-first-steps-into-c-programming]
merged_from: [how-do-computers-work]
---

You write a file `sum.c`, type two commands, and the terminal prints `total = 9`. Between the text file and that line of output, three things happen. A translator turns the C text into instructions the processor understands, the operating system places those instructions in memory and starts them, and the processor carries them out one at a time. Python and Java programs take different routes to the same place, and the differences explain what people mean when they call a language compiled, interpreted or just-in-time compiled.

This chapter starts with the one thing a processor can run, machine code. It then follows one small program through the three kinds of translator and ends with the loader, the part of the operating system that turns an executable file into a running process.

**Prerequisites:** you should have compiled and run a C program, as in [Your First Steps](/your-first-steps-into-c-programming). Addresses and bytes are written in hexadecimal, so 0x10 is 16.

## The processor runs only machine code {#machine-code}

Every route in this chapter ends with the processor running machine code.

A processor understands one language, the instruction set of its family, and each instruction is a short pattern of bits. Under the **stored-program** idea, these bit patterns sit in the same memory as the data they work on. Memory cannot tell a word that holds an instruction from a word that holds the number 37; a word is an instruction only when the processor fetches it as one. A new program is therefore just new memory contents. That is what makes compilers, loaders and JIT compilers possible: each of them writes bytes that later run as instructions.

The processor runs instructions in a loop called the **fetch-execute cycle**. The register PC (program counter) holds the address of the next instruction. In the fetch step the processor reads the word at that address into the instruction register IR and adds the instruction's length to PC. In the execute step it decodes IR and does what it says: an arithmetic operation, a load from memory, a store to memory, or a jump that writes a new value into PC. Then it fetches again.

Figure 1 runs three instructions on a simple machine with 4-byte instructions. They are stored at addresses 1000, 1004 and 1008 hex, and the data word LOC at 2000 hex holds 37. Registers R2, R3 and R4 start at 5, 25 and 0.

| Instruction | New PC | Effect |
|:--|:--|:--|
| Load R2, LOC | 1004 | R2 ← 37, reads LOC |
| Add R4, R2, R3 | 1008 | R4 ← 62 |
| Store R4, LOC | 100C | LOC ← 62, writes LOC |

![Left, memory: Load R2, LOC at address 1000 hex, Add R4, R2, R3 at 1004, Store R4, LOC at 1008, and the data word LOC at 2000 holding 37, which becomes 62. Right, the processor's registers: PC goes from 1000 to 100C, R2 from 5 to 37, R3 stays 25, R4 goes from 0 to 62. An address travels from the processor to memory and a word travels back. Below, the cycle fetch, decode, execute, and back to fetch, with the count 3 fetches plus 2 data accesses equals 5 memory accesses.](figures/fetch-execute.svg)

*Figure 1. Three instructions and one data word in the same memory. Each instruction is fetched before it runs.*

Add computes 37 + 25 = 62, so the program adds R3 to the number at LOC; it uses memory 5 times: 3 fetches and 2 data accesses. A common mistake is to count only the Load and the Store; every instruction is itself read from memory first. The register-level detail (the MAR and MDR registers, the buses) and the bottleneck these accesses create are covered in [What a Computer Is](/introduction-to-computer-organization-and-architecture#fetch-execute), which traces [the same three instructions](/introduction-to-computer-organization-and-architecture#trace) register by register.

**Machine code belongs to one instruction set.** An **instruction set architecture** (ISA) fixes which instructions exist, how each is encoded in bits, which registers they name and how they address memory. The two families you meet most are x86-64 (most laptops and servers) and AArch64 (phones, Apple laptops and many servers). An assembler on a Linux PC encoded these instructions as follows:

| Assembly | ISA | Bytes | Length |
|:--|:--|:--|:--|
| `mov al, 0x61` | x86-64 | b0 61 | 2 |
| `mov eax, 0x61` | x86-64 | b8 61 00 00 00 | 5 |
| `mov rax, 0x61` | x86-64 | 48 c7 c0 61 00 00 00 | 7 |
| `ret` | x86-64 | c3 | 1 |
| `mov w0, #0x61` | AArch64 | the word 52800c20 | 4 |
| `ret` | AArch64 | the word d65f03c0 | 4 |

The three x86-64 moves put the same value 0x61 into registers of 8, 32 and 64 bits and take 2, 5 and 7 bytes. x86-64 instructions are 1 to 15 bytes long, while every AArch64 instruction is exactly 4 bytes. The same bytes mean something unrelated on the other family, so an executable built for an x86-64 laptop cannot run on an ARM phone. Even on one processor, a Linux executable does not run on Windows, because the file format and the way a program asks the operating system for services differ. The instruction set as a contract between hardware and software, and [the RISC and CISC styles](/demystifying-instruction-set-architecture#risc-vs-cisc) that AArch64 and x86-64 represent, are the subject of [The Instruction Set Architecture](/demystifying-instruction-set-architecture).

<Quiz id="q1" />

<Quiz id="q2" />

## Three routes from source code to machine code {#three-routes}

People write in C, Python or Java because machine code is tied to one ISA, has no names or types, and needs several instructions for one line of C. Something has to translate, and Figure 2 shows the three common arrangements.

![Three columns. Compiled C: sum.c goes through gcc (compile and assemble) to the object file sum.o, through the linker to the executable sum, and through the loader, after which the CPU runs your machine code. Interpreted Python: the Python source file is compiled as a whole to bytecode, cached as a .pyc file, and the interpreter loop runs that bytecode, so the CPU runs the interpreter's machine code. Java with a JIT: Sum.java goes through javac to bytecode in Sum.class; the JVM interprets it and counts calls; hot methods go through the JIT compiler at run time, and the CPU runs the generated code. Tools in blue run before the program starts and tools in orange run while it runs.](figures/three-routes.svg)

*Figure 2. Three routes from source code to running instructions. The colour of each tool shows when it runs.*

- **Ahead-of-time compilation** (C, C++, Rust, Go). A compiler translates the whole program into machine code before it runs. The result is an executable file, and the compiler is not needed while the program runs.
- **Interpretation** (CPython, the usual Python). The program text is translated into a simpler form, and an interpreter, itself a compiled program, reads that form and carries it out step by step. The processor runs the interpreter's machine code the whole time, and the program's own code never becomes machine code.
- **Just-in-time (JIT) compilation** (Java on the HotSpot virtual machine, JavaScript in browsers). The program is shipped as portable bytecode, starts out interpreted, and the parts that run often are compiled to machine code while the program runs.

The .NET runtime for C# skips the interpreter: it compiles each method with a quick JIT the first time it is called and recompiles hot methods with an optimising one.

Being compiled or interpreted is a property of an implementation rather than of a language. Interpreters for C exist, CPython compiles every file to bytecode before running any of it, and PyPy runs Python through a JIT compiler. Asked in an interview whether Java is compiled or interpreted, the precise reply is that it is both: `javac` compiles the source to bytecode ahead of time, and the Java virtual machine (JVM) interprets that bytecode and JIT-compiles the parts that run often.

<Quiz id="q3" />

## Compilers and assemblers {#compiler}

The C program below is the example for the rest of the chapter. It adds the four numbers in an array.

```c title="sum.c"
#include <stdio.h>

int values[4] = {3, 1, 4, 1};   /* initialised data */
int total;                      /* starts at 0 */

int sum(const int *a, int n) {
    int s = 0;
    for (int i = 0; i < n; i++)
        s += a[i];
    return s;
}

int main(void) {
    total = sum(values, 4);
    printf("total = %d\n", total);
    return 0;
}
```

After `gcc sum.c -o sum`, running `./sum` prints `total = 9`. The command `gcc` runs four steps in turn: the preprocessor handles `#include`, the compiler proper translates C into assembly language, the assembler turns the assembly into an object file of machine code, and the linker joins that object file with the C library into the executable `sum`. Each step, the file it writes and the errors it catches are the subject of [Compile Time vs Run Time](/compile-time-versus-run-time#pipeline).

A compiler sees the whole program before it runs, so it can spend time on optimisation. With the option `-O2`, gcc turned the loop of `sum` into four instructions: add the next int to the running total, advance the pointer by 4 bytes, compare it with the end of the array, and jump back if they differ.

Compiling ahead of time has these consequences.

- **Speed.** The translation cost is paid once, before the program runs, and the program then runs as machine code with no translator in the way.
- **Early errors.** Syntax errors and type errors are reported before the program exists.
- **Portability is lost.** The executable is tied to one ISA and one operating system, and each target needs its own build.
- **Debugging.** A debugger maps machine code back to source lines through the debug information that `gcc -g` adds, so compiled programs are debugged at the level of the source; optimisation makes that mapping less exact. The debugger is introduced in [Debugging with gdb](/simple-debugging-with-gdb).

### The assembler {#assembler}

An **assembler** translates **assembly language**, a text form of machine code: one line per instruction, names (mnemonics) for operations and registers, and labels in place of addresses. Here is `sum` written by hand in x86-64 assembly.

```asm title="sum.s"
        .intel_syntax noprefix
        .text
        .globl  sum
sum:                            # int sum(const int *a, int n)
        xor     eax, eax        # s = 0
        test    esi, esi        # compare n with 0
        jle     done            # n <= 0: done is defined later
next:
        add     eax, [rdi]      # s += *a
        add     rdi, 4          # a++ (an int is 4 bytes)
        dec     esi             # n--
        jnz     next            # n != 0: back to next
done:
        ret                     # the result is in eax
        .section .note.GNU-stack,"",@progbits
```

On x86-64 Linux the first argument arrives in register `rdi`, the second in `esi`, and the return value goes in `eax`. Lines that start with a dot are **directives**: they tell the assembler which section to fill, which names to export, and (in the last line) that the program does not need an executable stack. They produce no instructions. The command `gcc -c sum.s` assembles the file, and linked with a small `main` it prints `sum = 9` for the four values and `sum of none = 0` for an empty array. The disassembler `objdump -d` shows the bytes the assembler produced, with the offset of each instruction on the left:

```text
   0:	31 c0                	xor    eax,eax
   2:	85 f6                	test   esi,esi
   4:	7e 0a                	jle    10 <done>
   6:	03 07                	add    eax,DWORD PTR [rdi]
   8:	48 83 c7 04          	add    rdi,0x4
   c:	ff ce                	dec    esi
   e:	75 f6                	jne    6 <next>
  10:	c3                   	ret
```

The disassembler writes `jne` where the source says `jnz`; both names denote the same instruction, byte 75.

<details><summary>Full program</summary>

```c title="main_asm.c"
#include <stdio.h>

int sum(const int *a, int n);   /* defined in sum.s */

int main(void) {
    int values[4] = {3, 1, 4, 1};
    printf("sum = %d\n", sum(values, 4));
    printf("sum of none = %d\n", sum(values, 0));
    return 0;
}
```

Build it with `gcc -c sum.s` and then `gcc main_asm.c sum.o -o main_asm`.

</details>

**Two passes.** Most lines translate on their own: `xor eax, eax` is always 31 c0. The jumps do not, because a jump stores where to go, and `jle done` names a label that the assembler has not yet seen. An assembler therefore reads the file twice, as Figure 3 shows.

- **Pass 1** adds up the length of each instruction and records the offset of every label in a **symbol table**. Here next is at 6 and done at 10 hex.
- **Pass 2** emits the bytes, looking up each label in the symbol table.

A short jump on x86-64 stores a one-byte **displacement**, a signed distance measured from the address of the next instruction. When a jump executes, the fetch has already moved PC past it, so the processor adds the displacement to that PC:

$$
\begin{aligned}
\text{disp} &= \text{target}\\
&\quad - (\text{address of jump} + \text{length}).
\end{aligned}
$$

For `jle done` at 4, of length 2, the displacement is $\text{0x10} - 6 = +10$, stored as 0a. For `jnz next` at e, it is $6 - \text{0x10} = -10$, stored in one byte as the two's-complement pattern $256 - 10 = 246$, which is f6.

![A table with offset, bytes and source for each instruction of sum: 0 31 c0 xor eax, eax; 2 85 f6 test esi, esi; 4 7e 0a jle done; 6 03 07 next: add eax, [rdi]; 8 48 83 c7 04 add rdi, 4; c ff ce dec esi; e 75 f6 jnz next; 10 c3 done: ret. A blue arrow from the end of jle (offset 6) to done (10) is labelled +10 = 0a. A red arrow from the end of jnz (offset 10) back to next (6) is labelled −10 = f6. Below, the symbol table from pass 1, next = 6 and done = 10, and the rule of pass 2: each jump stores the target minus the address of the next instruction.](figures/two-pass-assembler.svg)

*Figure 3. Pass 1 finds the labels; pass 2 turns each jump's target into a distance from the next instruction.*

**Problem.** The 3-byte instruction `nop dword ptr [rax]` (bytes 0f 1f 00), which does nothing, is inserted into `sum.s` directly after `add eax, [rdi]`. Which bytes does the assembler now emit for `jle done` and `jnz next`?

> [!SOLUTION] Show solution
>
> 1. Pass 1 again. Offsets up to `next` do not change, so next is still 6. The loop body grows by 3: `add rdi, 4` moves to b, `dec esi` to f, `jnz next` to 11, and done to
>
>    $$
>    \text{0x10} + 3 = \text{0x13}.
>    $$
>
> 2. `jle done` still ends at 6, so its displacement is
>
>    $$
>    \text{0x13} - 6 = 13,
>    $$
>
>    and the bytes are 7e 0d.
>
> 3. `jnz next` at 11 ends at 13 hex, so its displacement is
>
>    $$
>    6 - \text{0x13} = -13,
>    $$
>
>    stored as $256 - 13 = 243$, and the bytes are 75 f3. Assembling the changed file and disassembling it shows exactly these bytes.

> [!DEEPER] Going deeper: why assembly is only nearly one-to-one, and what the linker fills in
>
> **Several encodings per mnemonic.** One line of assembly gives one machine instruction, but the choice of encoding belongs to the assembler, as the three `mov` rows of the encoding table show. A one-byte displacement reaches only −128 to +127 bytes. For a farther target the assembler must use the 6-byte form of `jle` (bytes 0f 8e and a 4-byte displacement), which moves every later label, which can push other jumps out of range. x86 assemblers therefore repeat pass 1 until the lengths stop changing, a process called branch relaxation.
>
> **Pseudo-instructions.** Assemblers for RISC-V and MIPS accept pseudo-instructions such as `li` (load immediate), which become one or two real instructions depending on the size of the constant. Directives, as seen above, produce no instructions at all.
>
> **Holes for the linker.** The assembler cannot know the address of `printf`, which lives in the C library. Disassembling the object file of `sum.c` shows the call to `printf` as e8 00 00 00 00 with a relocation entry `R_X86_64_PLT32 printf-0x4` beside it. The four zero bytes are a hole, and the entry tells the linker how to fill it: with the distance to the **PLT stub** of `printf`, a small piece of code the linker adds to `sum`, measured from the end of the instruction, 4 bytes past the start of the hole, which is the same next-instruction rule as above. The linker cannot use the distance to `printf` itself, because the C library is placed at a different address on every run. The stub jumps through a table slot that the dynamic loader fills with the real address of `printf` at load time. Symbol resolution, static and shared libraries and the dynamic loader are covered in [Libraries and Linking](/what-is-the-c-library).

<Quiz id="q4" />

## Interpreters {#interpreter}

An **interpreter** is a program that carries out another program's instructions itself. A short C program shows the core of every interpreter: it runs a made-up instruction set, called bytecode, for a machine that keeps its values on a stack.

```c title="vm.c"
#include <stdio.h>

enum { PUSH, ADD, PRINT, HALT };   /* the opcodes */

int main(void) {
    /* bytecode for: print 3 + 1 + 4 + 1 */
    int code[] = { PUSH, 3, PUSH, 1, ADD, PUSH, 4, ADD,
                   PUSH, 1, ADD, PRINT, HALT };
    int stack[16], sp = 0;     /* sp = number of values on the stack */
    int pc = 0;                /* index of the next instruction */
    int executed = 0;

    for (;;) {
        int op = code[pc++];                          /* fetch */
        executed++;
        switch (op) {                                 /* decode */
        case PUSH:  stack[sp++] = code[pc++];         break;
        case ADD:   sp--; stack[sp - 1] += stack[sp]; break;
        case PRINT: printf("%d\n", stack[--sp]);      break;
        case HALT:  printf("%d instructions\n", executed);
                    return 0;
        }
    }
}
```

It prints `9`, the same total as `sum.c`, and then `9 instructions`: four PUSH, three ADD, one PRINT and one HALT, stored in 13 ints because each PUSH carries its operand. The loop is the fetch-execute cycle of Figure 1 written in software: `code[pc++]` fetches, the `switch` decodes, and each `case` executes. The array `code` is plain data that only this loop gives meaning to, and the processor runs the loop's machine code throughout.

The loop also shows where interpretation loses speed. For every bytecode instruction the interpreter fetches from an array, jumps through the `switch`, and moves values through the stack in memory, where compiled code would use one machine instruction and a register. That overhead is paid again every time a line runs, so interpreted loops often run 10 to 100 times slower than compiled ones; the timings in the next section measure it.

**CPython compiles first.** CPython, the standard Python, has the same design on a larger scale. When you run a file with `python3`, it first compiles the whole file to bytecode and only then starts its interpreter loop. Suppose the first line of the file is `print("first line")` and the second is `total = 6 *`. Running it prints nothing at all: compilation stops at line 2 with `SyntaxError: invalid syntax` before line 1 has run. If the second line is `total = 6 * width` instead, the file compiles, line 1 prints `first line`, and only then does line 2 fail with `NameError: name 'width' is not defined`. A syntax error is found when the whole file is compiled; an undefined name is found only when its line runs.

The `dis` module prints the bytecode of a function. For this two-line function

```python title="area.py"
def area(w, h):
    return w * h
```

CPython produced:

```text
  1           RESUME                   0

  2           LOAD_FAST_BORROW_LOAD_FAST_BORROW 1 (w, h)
              BINARY_OP                5 (*)
              RETURN_VALUE
```

The left column is the source line. CPython's virtual machine is a stack machine like the one in `vm.c`: load both arguments onto the stack, multiply the top two values, return the result. The instruction names change between CPython releases, since bytecode is an internal format. When a module is imported, CPython saves its bytecode in a `.pyc` file inside a `__pycache__` directory and reuses it while the source is unchanged. The file name carries the interpreter's version, and the file starts with a magic number that identifies the bytecode format, so a `.pyc` file is only as portable as the interpreter that wrote it.

Ahead-of-time compilation and interpretation compare as follows.

| | Compiled | Interpreted |
|:--|:--|:--|
| Processor runs | the program's machine code | the interpreter's machine code |
| A hot loop | fastest | often 10 to 100 times slower |
| Found before the program runs | syntax and type errors | syntax errors (in Python) |
| Shipped as | one executable per ISA and OS | source or bytecode, run by an interpreter |
| After an edit | rebuild, then run | run again |

<Quiz id="q5" />

## Just-in-time compilation {#jit}

Interpretation is portable and starts at once; machine code is fast. A **JIT compiler** combines the two: the program starts out interpreted, and the code that runs often, the **hot** code, is compiled to machine code while the program runs. HotSpot, the usual JVM, works like this.

1. `javac` compiles `Hot.java` to bytecode in `Hot.class`. The same class file runs on any JVM, on any ISA.
2. The JVM interprets the bytecode and counts, for each method, how often it is called and how often its loops go round.
3. When a count crosses a threshold, a compiler thread translates the method into machine code. A quick compiler runs first, and a slower optimising compiler later recompiles the hottest methods using the profile collected so far. A method stuck in a long loop can be switched to compiled code in the middle of that loop, which is called **on-stack replacement** (OSR).
4. The optimiser speculates on what the profile shows, for example that a branch is never taken or that a call always reaches the same class, and protects each guess with a cheap check. If a check ever fails, the JVM **deoptimises**: it abandons the compiled code, continues that call in the interpreter, and may compile the method again later.

**The mechanism in 25 lines.** At its core a JIT writes instruction bytes into memory and then jumps to them. The program below builds a function that multiplies by a number `k`, known only when the program runs, and calls it.

```c title="jit.c"
#define _DEFAULT_SOURCE                /* for MAP_ANONYMOUS */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

int main(int argc, char *argv[]) {
    int k = argc > 1 ? atoi(argv[1]) : 7;   /* known only at run time */
    unsigned char code[] = {
        0x89, 0xf8,                /* mov  eax, edi     */
        0x69, 0xc0, 0, 0, 0, 0,    /* imul eax, eax, k  */
        0xc3 };                    /* ret               */
    memcpy(&code[4], &k, 4);       /* write k into the instruction */

    unsigned char *mem = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) { perror("mmap"); return 1; }
    memcpy(mem, code, sizeof code);            /* code written as data */
    if (mprotect(mem, 4096, PROT_READ | PROT_EXEC) != 0) {
        perror("mprotect"); return 1;
    }
    int (*times_k)(int) = (int (*)(int))mem;   /* data called as code */
    printf("times_k(6) = %d\n", times_k(6));
    return 0;
}
```

It prints `times_k(6) = 42`, and run as `./jit 9` it prints `times_k(6) = 54`. The `memcpy` places `k` in the four bytes after 69 c0, least significant byte first as x86-64 stores integers, so 7 becomes 07 00 00 00 and −3 becomes fd ff ff ff. The code is specialised: the constant sits inside the instruction, which an ahead-of-time compiler could not do for a value read at run time. This is the stored-program idea from the first section at work, with bytes written as data and then executed as instructions. The bytes are x86-64 machine code, so the program runs only on x86-64.

The order of the calls matters. `mmap` asks the operating system for one page of memory that may be read and written, and `mprotect` then changes it to read and execute. Many systems refuse memory that is writable and executable at the same time, a policy called **W^X** (write xor execute), because an attacker who can write into such memory can run anything. A production JIT follows the same rule, and on processors such as AArch64 it must also make the instruction cache forget the old contents of the page before running the new code.

> [!REALRUN] On a real machine
>
> The loop `for (i = 0; i < n; i++) s += i % 7;` was timed with $n$ = 50,000,000 in C (gcc `-O2`) and in Java, and with $n$ = 5,000,000 in CPython, on an Intel Core i9-13900K. The Java program times five rounds of the same call; `-Xint` switches the JIT compiler off.
>
> ```text
> $ ./hot
> C: 149999997, 0.50 ns per iteration
> $ java Hot
> round 1: 149999997, 0.69 ns per iteration
> round 2: 149999997, 0.56 ns per iteration
> round 3: 149999997, 0.61 ns per iteration
> round 4: 149999997, 0.54 ns per iteration
> round 5: 149999997, 0.54 ns per iteration
> $ java -Xint Hot
> round 1: 149999997, 4.08 ns per iteration
> round 2: 149999997, 4.08 ns per iteration
> round 3: 149999997, 4.06 ns per iteration
> round 4: 149999997, 4.06 ns per iteration
> round 5: 149999997, 4.04 ns per iteration
> $ python3 hot.py
> Python: 14999995, 16.44 ns per iteration
> ```
>
> With the JIT, Java runs the loop about as fast as compiled C; without it, Java is about 7.5 times slower, and CPython is about 33 times slower than C. Round 1 is already fast because on-stack replacement compiled the loop within the first call. With the option `-XX:+PrintCompilation` the JVM lists its decisions: `Hot::work` was compiled by OSR at level 3 (the quick compiler) and then at level 4 (the optimising one), and about 30 milliseconds later the line `made not entrant: uncommon trap` reports a deoptimisation, after which `Hot::work` was compiled again.

<details><summary>Full program</summary>

```java title="Hot.java"
public class Hot {
    static long work(int n) {
        long s = 0;
        for (int i = 0; i < n; i++)
            s += i % 7;
        return s;
    }

    public static void main(String[] args) {
        int n = 50_000_000;
        for (int round = 1; round <= 5; round++) {
            long t0 = System.nanoTime();
            long r = work(n);
            double ns = (System.nanoTime() - t0) / (double) n;
            System.out.printf("round %d: %d, %.2f ns per iteration%n",
                              round, r, ns);
        }
    }
}
```

```c title="hot.c"
#define _POSIX_C_SOURCE 199309L        /* for clock_gettime */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static long work(int n) {
    long s = 0;
    for (int i = 0; i < n; i++)
        s += i % 7;
    return s;
}

int main(int argc, char *argv[]) {
    int n = argc > 1 ? atoi(argv[1]) : 50000000;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    long r = work(n);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double ns = (t1.tv_sec - t0.tv_sec) * 1e9 + (t1.tv_nsec - t0.tv_nsec);
    printf("C: %ld, %.2f ns per iteration\n", r, ns / n);
    return 0;
}
```

```python title="hot.py"
import time


def work(n):
    s = 0
    for i in range(n):
        s += i % 7
    return s


n = 5_000_000
t0 = time.perf_counter()
r = work(n)
ns = (time.perf_counter() - t0) * 1e9 / n
print(f"Python: {r}, {ns:.2f} ns per iteration")
```

</details>

**When a JIT wins and when it loses.** A JIT compiler knows things an ahead-of-time compiler cannot: which branches the program actually takes, which classes actually reach a call, and which processor it is running on, so it can use that processor's newest instructions. It pays for this while the program runs. The program starts slowly while code is still interpreted (warm-up), compilation uses processor time and memory, timing is less predictable, and some platforms forbid generating code at run time. Ahead-of-time compilation is therefore also available for bytecode languages: GraalVM Native Image compiles Java to an ordinary executable, and Android's runtime mixes ahead-of-time and JIT compilation guided by profiles.

<Quiz id="q6" />

## Loading a program {#loading}

"What happens when you type `./sum` and press Enter?" is a classic interview question, and its answer is the operating system's first job in this series. An executable file on disk is only bytes; a **loader** turns it into a running process, and [What Is a Process](/processes#program-vs-process) separates the two.

1. **A process asks for the program.** The shell creates a new process, and that process asks the kernel to replace its program with the file `sum` through the `execve` system call, a request from a program to the operating system. Creating processes with `fork` and `exec` is covered in [fork, exec, wait and Shell Plumbing](/processes-creating-processes).
2. **The kernel checks the file.** It checks the execute permission and the first bytes of the file. On Linux an executable is an [ELF file](/system-calls#elf), which starts with the bytes 7f 45 4c 46 (7f followed by "ELF"), a header that gives the **entry point**, the address of the first instruction to run, and a table of **segments**, each with its address, size and permissions.
3. **It maps the segments.** The code segment becomes readable and executable, and the data segment readable and writable. Mapping only records which part of the file backs each range of addresses (a **memory area**) and with which permissions; it fills in no page-table entries and copies nothing. The first time the program touches a page, a page fault makes the kernel find that page, in the page cache of recently used file data or by reading the disk, and add the page-table entry. This is [demand paging](/demand-paging-and-copy-on-write). The `.bss` section, the global variables that start at zero such as `total`, occupies no bytes in the file and gets pages filled with zeros.
4. **It builds the stack.** The command-line arguments and environment strings are copied onto a new stack, together with `argc` and pointers to them.
5. **The dynamic loader runs.** Because `sum` uses the shared C library, its file names a program interpreter, `ld-linux-x86-64.so.2`. The kernel maps that dynamic loader as well and starts it. The loader maps `libc.so`, fills in the addresses of functions such as `printf`, runs the libraries' start-up code, and jumps to the entry point of `sum`.
6. **The C runtime calls main.** The entry point is `_start`, start-up code from the C library, which calls `__libc_start_main`, which calls `main(argc, argv, envp)`. When `main` returns, its value goes to `exit`, which flushes the output buffers and asks the kernel to end the process. The kernel then frees its memory and every other resource it held.

![Left, the file sum on disk: ELF header with the entry point, program headers, then .text (code, read and execute), .rodata (constants, read only) and .data (values, read and write); .bss has a size but no bytes in the file. Right, the new process's memory from low addresses at the top to high at the bottom: .text, .rodata, .data, .bss filled with zeros, heap, a free gap, the shared libraries libc.so and ld-linux.so, and the stack with argc, argv and the environment. Arrows map each file section to its region, the one for .bss dashed. Below, the start-up order: the kernel's execve maps sum and ld-linux.so, ld-linux.so loads libc and resolves names, then _start, then __libc_start_main, then main.](figures/exec-to-process.svg)

*Figure 4. The loader maps parts of the file into the new address space; several pieces of code run before main.*

Which region of Figure 4 each kind of C variable lands in is the subject of [Scope, Lifetime, and Where Variables Live](/you-cannot-get-it-everywhere-scopes#memory-layout), and [What Is a Process](/processes#layout) reads these regions in a running process.

So `main` is the first function you wrote that runs, but other code runs before it. A function marked with `__attribute__((constructor))` runs before `main` too: a test program whose constructor prints `setup runs first` and whose `main` prints `main runs second` prints the two lines in that order. A statically linked program, built with `gcc -static`, carries its own copy of the library code, has no program interpreter, and starts directly at `_start`.

> [!REALRUN] On a real machine
>
> The executable `sum` from this chapter, built by gcc on x86-64 Linux, and a small program `where` that prints the address of its own `main`:
>
> ```text
> $ readelf -hW sum | grep -E 'Type|Entry'
>   Type:                              DYN (Position-Independent Executable file)
>   Entry point address:               0x1060
> $ nm sum | grep -wE '_start|main'
> 0000000000001060 T _start
> 0000000000001192 T main
> $ readelf -lW sum | grep -E 'interpreter|LOAD'
>       [Requesting program interpreter: /lib64/ld-linux-x86-64.so.2]
>   LOAD           0x000000 0x0000000000000000 0x0000000000000000 0x000608 0x000608 R   0x1000
>   LOAD           0x001000 0x0000000000001000 0x0000000000001000 0x0001e5 0x0001e5 R E 0x1000
>   LOAD           0x002000 0x0000000000002000 0x0000000000002000 0x000170 0x000170 R   0x1000
>   LOAD           0x002db8 0x0000000000003db8 0x0000000000003db8 0x000268 0x000270 RW  0x1000
> $ ./where; ./where
> main is at 0x59a7e9173149
> main is at 0x641f4c96c149
> ```
>
> The entry point 0x1060 is `_start`, and `main`, at 0x1192, lies further on. The four LOAD segments are the headers and linking tables, the code (R E, read and execute), the constants and the data (RW). The last two columns before the flags are the size in the file and the size in memory, and the data segment is 8 bytes larger in memory (0x270 against 0x268) because of the zero-filled `total` and padding. The file is a position-independent executable, so these addresses are offsets: each run the kernel places the program at a new random base (address-space layout randomisation), and `main` moves. It moves by whole pages only, so the last three hex digits, 149, the offset inside a 4096-byte page, are the same in both runs. Built with `-static`, the same program has no interpreter line and grows from 16,056 to 816,912 bytes.


> [!DEEPER] Going deeper: a small kernel's loader
>
> The teaching kernel xv6 does the same job in one short C file, starting with [kexec()](xv6:kernel/exec.c#kexec). It opens the file, checks the ELF magic number and builds a new page table. For each loadable segment in the table of segments it allocates pages for the segment's size in memory and then copies the file's bytes into them with [loadseg()](xv6:kernel/exec.c#loadseg). The size in memory may exceed the size in the file, and the bytes beyond the file size stay zero, because uvmalloc zero-fills every page it allocates. That is how `.bss` appears, even when it shares a page with `.data`. It then adds a stack with one guard page below it, a page that is mapped but marked inaccessible to user code ([uvmclear()](xv6:kernel/vm.c#uvmclear) clears its PTE_U bit), so a stack overflow faults instead of overwriting data. It copies the argument strings and the array of pointers to them onto the stack, and sets the saved program counter to the file's entry point. Only at the end does it switch the process to the new page table and free the old one, so a failed `exec` leaves the calling program untouched. Unlike Linux, xv6's exec reads every page of the program up front. It never loads program pages from the file on a page fault (its only fault-time allocation is the lazily grown heap of `sbrk`, in [vmfault()](xv6:kernel/vm.c#vmfault)), and it has no dynamic loader, since its programs are statically linked.

**Problem.** A program declares `static int big[1000000];` and assigns to only its last element. On a system with 4-byte ints and 4096-byte pages, how much does the array add to the executable file, and how much memory can it occupy while the program runs?

> [!SOLUTION] Show solution
>
> 1. The array holds
>
>    $$
>    1{,}000{,}000 \times 4 = 4{,}000{,}000
>    $$
>
>    bytes, all zero at the start, because static storage without an initialiser starts at zero.
>
> 2. Zero-initialised static storage goes in `.bss`, and the file records only its size. The file barely changes: on the machine above, the program with the array was 15,984 bytes, slightly smaller than `sum` at 16,056, and its data segment had 600 bytes in the file against 4,000,648 in memory.
>
> 3. In memory the array spans at least
>
>    $$
>    \left\lceil \frac{4{,}000{,}000}{4096} \right\rceil = 977
>    $$
>
>    pages, or 978 if it does not start on a page boundary and straddles one more. On the machine above, `big` starts at address 0x4040 and touches page numbers 4 to 3d4 hex, which is exactly 977 pages. The loader only maps them; each page gets a frame filled with zeros the first time it is touched. A program that writes only the last element therefore uses about one page of physical memory for the array, although all 977 are reserved in its address space.

> [!PROSES] Practice in Proses
> - [Booting, from firmware to init](proses:topic/p01-boot) steps from power-on to the first process, the program that starts every other.
> - [exec: a new program in the same process](proses:topic/p02-exec) shows what exec keeps and what it replaces, including a command that fails.
> - [Non-executable pages and shuffled addresses](proses:topic/prot-nx-aslr) runs a program several times to see how its addresses move and why a page is not both writable and executable.

<Quiz id="q7" />

<Quiz id="q8" />

## Where the bytes wait: storage and memory {#hierarchy}

The loader reads pages from storage into memory, and the processor works from caches and registers. Typical access times are:

| Level | Typical access time |
|:--|:--|
| Registers | under 1 ns |
| L1 cache | about 1 ns |
| L3 cache | 10 to 20 ns |
| Main memory (DRAM) | 50 to 100 ns |
| SSD | 50 to 100 µs |
| Hard disk | 5 to 10 ms |

The executable `sum` lives on the SSD. Loading brings each page into DRAM the first time it is touched, and while the loop in `sum` runs, its instructions and the four ints sit in the L1 cache and the running total in a register. Reading a page from an SSD takes about 100 µs, roughly 1000 times a DRAM access of 100 ns, and a 5 ms hard-disk read lasts 5,000,000 cycles of a 1 GHz processor. These gaps are why the loader maps pages lazily and why every processor has caches, which work because programs reuse recent data (temporal locality) and its neighbours (spatial locality). The hierarchy, locality and caches are treated fully in [Memory and I/O Around the Processor](/memory-and-io-around-the-processor).

## Where the operating system comes in {#os-role}

Picture the same machine with no operating system. To print one line and save one file, `sum` would need its own code for the screen, the disk and the keyboard, and its own memory set-up, all rewritten for the next machine with a different disk. Nothing would decide which of two programs runs when, and nothing would stop one program from overwriting another.

This chapter has already met several of the services that fill that gap. The loader builds a process from a file, `printf` works on every machine because the operating system drives the devices and a program only asks it to write bytes, and the page permissions behind W^X are kept in tables only the kernel may change. [What an Operating System Does](/why-os) takes up these jobs in turn: sharing the processor among many programs, protecting them from each other, and giving each its own memory.

**Exercise.** Using the steps of this chapter, describe in order what runs when you type `python3` followed by the name of a file whose only line is `print("hi")`.

> [!SOLUTION] Show solution
>
> 1. The shell's new process calls `execve` on the file `python3`, an ordinary compiled executable. The kernel maps it, maps its dynamic loader and builds the stack with `argv` holding python3 and the file name.
> 2. The dynamic loader maps the shared libraries (the C library, and the Python runtime library if the interpreter is built that way), resolves their names and jumps to `_start`, which calls the interpreter's `main`.
> 3. The interpreter reads the file, compiles the whole file to bytecode, and starts its fetch-dispatch loop on that bytecode, in the way `vm.c` does.
> 4. The bytecode calls the built-in `print`, compiled C code inside the interpreter, which writes `hi` and a newline through a `write` system call.
> 5. At the end of the file the interpreter exits, and the kernel frees the process's memory. The processor ran machine code all along, but only the interpreter's: no machine code was ever generated for the one-line program.
