---
title: "RISC and CISC, Stacks, Function Calls and Talking to Devices"
slug: "risc-cisc-stacks-and-io"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a program sits in memory, the two big families of instruction sets, how instructions are packed into formats, why function calls need a stack, how a CPU talks to a screen with an ordinary store, and why one instruction set can run on many different chips."
tags: [how-computers-work, simplepc, risc, cisc, instruction-formats, stack, function-calls, memory-mapped-io, isa]
series: "how-computers-work"
series_order: 18
teaches: [hcw-program-memory-layout, hcw-risc-vs-cisc, hcw-micro-ops, hcw-risc-v-open-isa, hcw-instruction-formats, hcw-function-call, hcw-stack-and-stack-pointer, hcw-return-address, hcw-indirect-jump, hcw-call-and-ret, hcw-memory-mapped-io, hcw-isa-vs-implementation, hcw-backward-compatibility]
mentions: [risc-vs-cisc, call-stack, return-address, memory-mapped-vs-port-mapped-io, isa-as-contract, arm, x86]
prerequisites: [assembly-language-first-programs, instruction-sets-and-machine-code, the-cpu-at-work-and-speed-tricks, inside-the-cpu-simplepc]
merged_from: []
---

The last two chapters gave SimplePC a precise instruction set and then wrote small programs for it in assembly language. This chapter steps back and looks at the machine from a little further away. It asks how a whole program sits in memory, how SimplePC compares with the processors in phones and laptops, how instructions of different kinds share the same 16 bits, what a program needs in order to reuse a piece of code from many places, and how a CPU that only knows LOAD and STORE can still put something on a screen. It ends with the idea that makes the whole software industry possible: one instruction set, many different chips.

As in the [assembly chapter](/assembly-language-first-programs), instructions are written in the precise form: `LOAD R0, #5` puts the constant 5 into R0, and `LOAD R0, [50]` copies the byte stored at address 50.

## How a program sits in memory {#memory-layout}

A SimplePC program is a list of 16-bit instructions stored in RAM, one after another. Each instruction takes two bytes, so the first one fills addresses 0 and 1, the second fills 2 and 3, and so on. The data the program works on sits in other bytes of the same RAM.

Take a small program that triples a number. The number 5 has been placed at address 50, and the program leaves its answer at address 51.

| Address | Instruction | Machine code (hex) |
|---|---|---|
| 0 | LOAD R0, [50] | 1032 |
| 2 | ADD R1, R0, R0 | 3200 |
| 4 | ADD R0, R1, R0 | 3040 |
| 6 | STORE R0, [51] | 2033 |
| 8 | HALT | C000 |

The first ADD makes R1 equal to $5 + 5 = 10$, and the second makes R0 equal to $10 + 5 = 15$. Tripling takes two additions because SimplePC has no multiply instruction.

When the machine is switched on, the program counter (PC) holds 0. From then on the CPU repeats the same cycle: read the two bytes at the address in the PC, move the PC on by 2, decode the instruction, execute it, and start again. A jump simply writes a new address into the PC. In the trace below, the At column is the address each instruction was fetched from, and PC is the value the PC holds after that cycle.

| Cycle | At | Instruction | PC | R0 | R1 | Mem[51] |
|---|---|---|---|---|---|---|
| 1 | 0 | LOAD R0, [50] | 2 | 5 | 0 | 0 |
| 2 | 2 | ADD R1, R0, R0 | 4 | 5 | 10 | 0 |
| 3 | 4 | ADD R0, R1, R0 | 6 | 15 | 10 | 0 |
| 4 | 6 | STORE R0, [51] | 8 | 15 | 10 | 15 |
| 5 | 8 | HALT | 10 | 15 | 10 | 15 |

The CPU has no idea what the program is for. It does not know where the program starts or ends, or that the bytes at 50 and 51 are data. It only knows the address in its PC. The program works because the programmer arranged memory sensibly: instructions from address 0 upward, data well above them, and a HALT at the end of the code. Without that HALT the PC would keep climbing and eventually reach address 50, and the CPU would read the bytes stored there as if they were an instruction.

![A tall column of memory cells. At the top, addresses 0, 2, 4, 6 and 8 each hold one two-byte instruction of the tripling program, from LOAD R0, [50] down to HALT, and a brace beside them is labelled program (code). A gap of unused cells follows. Lower down, address 50 holds 5 and address 51 holds 15, with a brace labelled data. An arrow labelled PC points at address 0.](figures/memory-layout.svg)

*Figure 1. The tripling program in memory after it has run: code from address 0, data at 50 and 51, and the PC starting at 0.*

Real computers go further and keep code and data in separate regions of memory that the hardware can protect from each other. The [next chapter](/what-an-operating-system-does) shows how the operating system sets those regions up.

<Quiz id="q1" />

## Two philosophies: RISC and CISC {#risc-cisc}

SimplePC has only thirteen instructions. That is partly to keep it small enough to trace by hand, but it also follows one of the two broad ways of designing a real instruction set.

> [!DEFINITION] RISC (reduced instruction set computer)
> An instruction set with a fairly small number of simple instructions, usually all the same width, each designed to finish quickly, often in one clock cycle. Arithmetic works on registers, and only load and store instructions touch memory. The hardware that runs it can be simple and fast.

> [!DEFINITION] CISC (complex instruction set computer)
> An instruction set with many instructions, some of which do several things at once, such as reading memory and adding in a single step. Instructions vary in length and in how many clock cycles they take.

The best-known RISC family is **ARM**, which runs in almost every smartphone and in Apple's recent Mac laptops. The best-known CISC family is **x86**, made by Intel and AMD and found in most desktop and laptop PCs. The x86 family began in 1978 and has grown ever since, until it now has thousands of instructions.

A concrete case shows the difference. Suppose a program wants to add the number stored at address 50 to the value in R2. On SimplePC, as on any RISC machine, the arithmetic unit only works on registers, so it takes two instructions:

| RISC style (SimplePC) | CISC style (imagined) |
|---|---|
| LOAD R1, [50] | ADD R2, R2, [50] |
| ADD R2, R2, R1 | |

The CISC version names the memory address inside the ADD itself. SimplePC has no such instruction; the right-hand column only shows what a CISC machine allows. The CISC program is shorter, but the hardware must now be able to fetch from memory in the middle of an addition, and every instruction like this makes the decoder and the control unit more complicated.

Instruction length differs in the same way. Every SimplePC instruction is 2 bytes, and the main instructions of ARM and RISC-V are all 32 bits wide, so the CPU always knows that the next instruction starts a fixed number of bytes later. An x86 instruction can be anywhere from 1 to 15 bytes long, and the CPU has to decode part of it before it knows where the next one begins.

Neither design is better in every way; each makes a different trade. RISC hardware is simpler to build and uses less power, which is why it dominates phones, tablets and other battery-powered devices. A CISC instruction can do more work, so programs need fewer instructions, at the cost of more complicated hardware.

Today the line between the two is blurry. A modern x86 chip does not carry out a complicated instruction in one go. Its front end breaks each instruction into a few small, simple steps and runs those on a fast, RISC-like core.

> [!DEFINITION] Micro-operation (micro-op)
> One of the small internal steps that a processor splits a complex instruction into. Programs never see micro-ops; they are part of how a chip carries out its instruction set.

A newer RISC family is **RISC-V** (pronounced "risk five"). ARM and x86 are owned by companies, and building an ARM chip requires a licence. RISC-V is an open standard: anyone may build and sell chips that follow it, with no licence fee to pay. RISC-V now turns up more and more in small embedded chips, in research and in teaching; its base integer set has just 40 instructions.

SimplePC belongs firmly in the RISC camp. It has few instructions, every instruction is the same 16 bits wide, and its arithmetic works only on registers.

![Two panels side by side. The RISC panel lists few simple instructions, one fixed width, arithmetic only on registers, simple low-power hardware, the examples ARM, RISC-V and SimplePC, and the places phones and tablets. Below it two equal-width bars stand for LOAD R1, [50] and ADD R2, R2, R1. The CISC panel lists many instructions, some doing several jobs, variable width, more complex hardware, the example x86, and the places laptops and desktops. Below it one longer bar stands for ADD R2, R2, [50].](figures/risc-cisc.svg)

*Figure 2. RISC and CISC compared. The same job takes two short, equal instructions in RISC style and one longer instruction in CISC style.*

<Quiz id="q2" />

<Quiz id="q3" />

## Instruction formats: one layout per kind {#formats}

Every SimplePC instruction has 16 bits: 4 for the opcode, 3 for a register Rd, 3 for a register Rs1, and 6 for a last field that is either a third register or a number. Not every instruction needs all of these. An ADD needs three registers and no number. A LOAD with a constant needs one register and a number. A jump needs no registers at all, only an address.

Think of the paper forms at a government office. Every form has its form number printed in the same top corner, and the number tells the clerk what the boxes below it mean. On one form the third box is your date of birth; on another the same box is a vehicle number. The clerk reads the corner first and then knows how to read the rest. The opcode is the form number of an instruction, and the layouts it selects are called **instruction formats**. SimplePC has three.

> [!DEFINITION] Instruction format
> A layout that says what each group of bits in an instruction means. An instruction set may have several formats; the opcode tells the CPU which one an instruction uses.

- **R-type** (register): opcode, Rd, Rs1, Rs2, and 3 unused bits at the end. The instructions that use it are ADD, SUB, AND, OR, CMP and NOT. NOT has only one source, so its Rs2 field is all zeros, and CMP writes no register, so its Rd field is all zeros.
- **I-type** (immediate): opcode, one register, 3 unused bits, and a 6-bit number. The two LOADs and STORE use it. The number is a constant for `LOAD R0, #5` and an address for `LOAD R0, [50]` and `STORE R0, [51]`. In a STORE the register is the one being copied out, even though it sits where Rd usually goes.
- **J-type** (jump): opcode and one 12-bit address. JMP, JZ, JN and HALT use it. A jump needs no registers, so the three fields after the opcode merge into one long address. HALT uses J-type with an address of all zeros.

![Three horizontal bars stacked on top of each other, each 16 bits long with bit numbers 15, 12, 9, 6, 3 and 0 marked above. The R-type bar is split into opcode (4 bits), Rd (3), Rs1 (3), Rs2 (3) and an unused part (3). The I-type bar is split into opcode (4), register (3), unused (3) and a 6-bit immediate or address. The J-type bar is split into opcode (4) and a 12-bit address. The opcode box lines up in the same place in all three bars.](figures/formats.svg)

*Figure 3. SimplePC's three formats. The opcode always sits in bits 15 to 12.*

A 12-bit field can hold $2^{12} = 4096$ different values, far more than SimplePC's 256 bytes of memory, so a jump can reach every address. A 6-bit field can only hold the values 0 to 63, which is why LOAD and STORE can reach only the first 64 addresses.

| Instruction | Type | Bits | Hex |
|---|---|---|---|
| ADD R1, R0, R0 | R | 0011 001 000 000 000 | 3200 |
| CMP R0, R2 | R | 1000 000 000 010 000 | 8010 |
| LOAD R0, [50] | I | 0001 000 000 110010 | 1032 |
| JMP 30 | J | 1001 000000011110 | 901E |
| HALT | J | 1100 000000000000 | C000 |

The opcode sits in bits 15 to 12 in every format. That is a deliberate choice: the decode step always looks at the same four bits first, and only then decides how to split up the other twelve. If the opcode moved around, the CPU would need to know the format before it could find the opcode, which is impossible.

The order matters when you read machine code by hand, too. Look at `LOAD R0, [50]` in the table. Its last six bits are 110010. If you forgot to check the opcode and read them in the R-type way, you would see 110 and take it for register R6. The opcode 0001 says I-type, so those six bits are one number, 50.

Real instruction sets use the same trick. ARM has register formats, immediate formats and branch formats, and RISC-V defines 6 basic formats, called R, I, S, B, U and J. With only one layout, every instruction would have to carry fields it never uses, and in a fixed number of bits that waste would leave less room for the fields that matter. The same reasoning holds for 32-bit and 64-bit machines.

> [!DEEPER] Going deeper
> RISC-V's extra formats exist so that register numbers always sit in the same bit positions. A store (S-type) needs two source registers and an address offset but no destination, so it splits its number into two pieces placed around the register fields. The B and J formats scramble the bits of their offsets in a fixed way so that as many bits as possible line up with the I and S formats. That keeps the decoding hardware small, at the price of machine code that is harder to read by hand.

<Quiz id="q4" />

## The stack and function calls {#stack}

Think about the Share button in a phone app. It appears on the photo screen, in the chat screen and in the settings screen. The code behind it is written once. After you finish sharing, the app takes you back to whichever screen you came from. Somehow the shared code knows where to return to.

> [!DEFINITION] Function
> A block of code that can be used, or **called**, from many places in a program. When it finishes, it **returns** to the instruction just after the place it was called from. Other names for the same idea are subroutine and procedure.

The place to go back to is called the **return address**. It is different for every caller, so it cannot be written into the function. The caller has to leave it somewhere, and processors use a stack for this.

> [!DEFINITION] Stack
> A pile of values where the last one put on is the first one taken off (last in, first out). Putting a value on top is a **push**; taking the top value off is a **pop**. A pile of plates works the same way.

> [!DEFINITION] Stack pointer (SP)
> A register that holds the address of the top of the stack. The memory a stack lives in is plain RAM like any other; only the stack pointer, and the way programs use it, give that memory its last-in, first-out behaviour.

A call does two things: it pushes the return address, which is the address of the instruction after the call, and then it jumps to the function. A return does the opposite: it pops the top value and jumps to it.

Consider a machine with 2-byte instructions, like SimplePC, but with a real stack. The stack sits just below address 200 and grows downward, toward lower addresses. When the stack is empty, SP holds 200. A push moves SP down by one and writes the value there; a pop reads the value at SP and moves SP up by one. The main program calls function A from address 8, and A, which starts at address 40, calls function B from address 44. The Stack column lists the saved return addresses from the bottom up, so the top item comes last.

| Step | What happens | SP | Stack | Next PC |
|---|---|---|---|---|
| 1 | main calls A from 8 | 199 | 10 | 40 |
| 2 | A calls B from 44 | 198 | 10, 46 | 80 |
| 3 | B returns | 199 | 10 | 46 |
| 4 | A returns | 200 | (empty) | 10 |

![Three snapshots of the same stack, side by side, each drawn as a column of memory cells at addresses 199, 198 and 197 with the stack growing downward and an arrow labelled SP pointing at the top item. In the first snapshot, after main calls A, cell 199 holds 10, return to main, and SP is 199. In the second, after A calls B, cell 198 also holds 46, return to A, and SP is 198. In the third, after B returns, 46 has been popped, only 10 remains, and SP is back at 199.](figures/stack.svg)

*Figure 4. The stack during the nested calls. Each call adds a return address on top; each return removes the top one.*

The last-in, first-out order is exactly what nested calls need. The function called most recently is always the first to finish, and its return address is always the one on top. If the return addresses were kept in a queue instead, where the oldest value comes out first, B would return to 10 in the middle of main and skip the rest of A.

### Faking a call on SimplePC {#fake-call}

SimplePC has no CALL and no RET instruction. Can a program imitate them with the instructions it does have? This program moves the two tripling additions into a separate routine at address 30, jumps there with JMP, and jumps back with another JMP. It also writes the return address, 8, into address 60 as a note, the way a real call would save it.

| Address | Instruction | Purpose |
|---|---|---|
| 0 | LOAD R0, #5 | the number to triple |
| 2 | LOAD R7, #8 | the return address |
| 4 | STORE R7, [60] | leave it as a note |
| 6 | JMP 30 | "call" the routine |
| 8 | STORE R0, [50] | keep the answer |
| 10 | HALT | |
| 30 | ADD R1, R0, R0 | R1 = R0 + R0 |
| 32 | ADD R0, R1, R0 | R0 = R1 + R0 |
| 34 | JMP 8 | "return" |

The run takes 9 cycles. The routine turns 5 into 15, the JMP 8 at address 34 lands back on the STORE, and address 50 ends up holding 15. The program seems to work, but the note at address 60 was never read. The routine returns to 8 because 8 is written into its last instruction. SimplePC has no instruction that means "jump to the address stored at 60", so the note is of no use.

That hard-coded return breaks as soon as a second caller appears. In this version the main program triples 5 and then triples 4, and the routine's return jump has been changed to JMP 4 so that it fits the first caller.

| Address | Instruction |
|---|---|
| 0 | LOAD R0, #5 |
| 2 | JMP 30 |
| 4 | STORE R0, [50] |
| 6 | LOAD R0, #4 |
| 8 | JMP 30 |
| 10 | STORE R0, [51] |
| 12 | HALT |
| 30 | ADD R1, R0, R0 |
| 32 | ADD R0, R1, R0 |
| 34 | JMP 4 |

The first call goes well: 5 becomes 15 and the STORE at address 4 puts 15 into address 50. The second call, from address 8, turns 4 into 12, but JMP 4 sends it back to the first caller's return point. The STORE at 4 replaces the 15 at address 50 with 12, address 6 loads 4 again, address 8 calls again, and the CPU goes round the same 6 instructions, 4, 6, 8, 30, 32 and 34, for ever. The STORE at address 10 never runs, address 51 stays 0, and HALT is never reached.

> [!DEFINITION] Indirect jump
> A jump to an address that is held in a register or in memory, rather than written as a constant inside the instruction.

The missing piece is an indirect jump. Every SimplePC jump target is a fixed number inside the instruction, so one routine can only ever go back to one place.

### Real CALL and RET {#call-ret}

Real processors provide exactly what SimplePC lacks. On x86, a CALL instruction saves the return address by pushing it, then jumps to the function, and a RET instruction pops the top of the stack and jumps there. RET is an indirect jump: its target comes from memory. ARM does it slightly differently. Its BL instruction (branch and link) puts the return address into a special register, the link register, and the return jumps to the address in that register. A function on ARM that calls another function first saves the link register on the stack, so nesting still works.

The hardware supplies only a few pieces: a stack pointer register, and instructions that push, pop and jump. Everything else about the stack is an agreement between the people who write compilers, operating systems and programs: which way it grows, what else a function may store there, and which registers a function must leave as it found them. Such an agreement is called a **calling convention**.

<Quiz id="q5" />

<Quiz id="q6" />

## Talking to the outside world {#io}

Every program so far has ended quietly. Its answer sits in a register or a memory cell, and nobody can see it. A computer is only useful if it can show results on a screen, read keys and send data over a network.

SimplePC needs no new instruction for this. Suppose the people who built the machine wired address 63 to a small number display instead of to a RAM cell. Address 63 is the highest address a STORE can name, since its 6-bit field reaches only 63. This program triples 5 and shows the answer:

| Address | Instruction | Machine code (hex) |
|---|---|---|
| 0 | LOAD R0, #5 | 0005 |
| 2 | ADD R1, R0, R0 | 3200 |
| 4 | ADD R0, R1, R0 | 3040 |
| 6 | STORE R0, [63] | 203F |
| 8 | HALT | C000 |

To the CPU, `STORE R0, [63]` is a store like any other. It puts 63 on the address bus and 15 on the data bus. The difference is in the wiring outside the CPU: the circuit that watches the address bus selects the display instead of RAM when it sees 63, so the display lights up with 15. The CPU is not aware that anything special happened.

![A CPU box on the left with R0 holding 15. A line labelled address bus: 63 and a line labelled data bus: 15 run to one vertical bus bar. Thin plain taps from the bar lead to three RAM cells at addresses 60, 61 and 62. One highlighted tap with an arrowhead leads from the bar to a display at address 63, which shows 15. A label under the display says that no RAM cell sits behind it.](figures/mmio.svg)

*Figure 5. STORE R0, [63] uses the same buses as any store, but address 63 leads to the display.*

> [!DEFINITION] Memory-mapped I/O
> A way of connecting devices in which each device is given one or more addresses. The CPU talks to a device with its ordinary load and store instructions, and no special input/output instructions are needed.

A program can write to the display many times. This one counts down from 5:

| Address | Instruction | Purpose |
|---|---|---|
| 0 | LOAD R0, #5 | the counter |
| 2 | LOAD R1, #1 | the step |
| 4 | LOAD R2, #0 | the value to stop at |
| 6 | STORE R0, [63] | show the counter |
| 8 | SUB R0, R0, R1 | count down by 1 |
| 10 | CMP R0, R2 | has it reached 0? |
| 12 | JZ 16 | if so, finish |
| 14 | JMP 6 | otherwise go round again |
| 16 | HALT | |

The display shows 5, then 4, 3, 2 and 1. The STORE at address 6 runs 5 times, the JMP at address 14 runs 4 times, and the whole run takes 28 instructions.

Address 63 is no longer a place to keep data. A value stored there goes to the display, and no RAM cell remembers it.

Real computers map many devices this way, usually at very high addresses. On a 64-bit machine there are so many addresses that devices never have to squeeze in among the first 64, as they do on SimplePC. Graphics memory is one example: storing a value at one of its addresses sets the colour of a pixel. A keyboard may have an address that, when loaded, gives the code of the last key pressed. A network card has addresses for the data it sends and receives. The machine needs no extra circuitry inside the CPU for any of this: the same buses, the same LOAD and STORE, the same cycle.

Someone still has to know which addresses each device uses and what the values mean. That knowledge lives in a **device driver**, a piece of software written for one kind of device. Devices also have **status registers**: addresses a driver loads from to ask whether the device is ready, for example whether a key has been pressed since the last read.

<Quiz id="q7" />

## The instruction set as a contract {#isa-contract}

An instruction set says *what* each instruction does. It does not say *how* the circuits must do it. A recipe is similar. It says to whisk two eggs, and it does not care whether you use a fork, a hand whisk or an electric mixer. Every cook who follows it gets the same dish, some faster than others.

> [!DEFINITION] Specification and implementation
> The **specification** of a CPU is its instruction set: what every instruction must do. An **implementation** is one particular design of circuits that does it. Many implementations can share one specification.

Engineers treat the instruction set as a fixed contract. Each new chip in a family is a different implementation, built from the same parts as before (logic gates, multiplexers, adders and flip-flops) but arranged better: faster adders, deeper pipelines, several ALUs working side by side. A new ARM phone chip runs the same instructions as one from several years earlier, only faster. The x86 family has kept its contract since 1978, so programs compiled decades ago still run on a new x86 laptop. Keeping old programs working on new chips is called **backward compatibility**.

The contract has two sides. The hardware promises to carry out every instruction in the set exactly as specified. The software promises to use only those instructions.

Imagine two companies that each build a SimplePC. Chip A is simple: it has one ALU and finishes one instruction before starting the next, taking 4 clock ticks for each. Chip B has a pipeline and a second ALU, and on the countdown program it averages 2 ticks per instruction. Both chips run the same countdown, the same 28 instructions, and both displays show 5, 4, 3, 2, 1.

| Chip | Instructions | Ticks each | Total | Display |
|---|---|---|---|---|
| A | 28 | 4 | 112 | 5 4 3 2 1 |
| B | 28 | 2 | 56 | 5 4 3 2 1 |

Chip B finishes in half the time. A program cannot tell the two apart except by timing them, because both keep the same contract: the same 13 instructions, with the same results.

The whole machine can be pictured in three layers. At the top is software: apps, the operating system, everything programmers write. At the bottom is hardware: transistors, logic gates and wires. Between them sits the instruction set, the one layer both sides agree on. Software is translated down to it, and hardware is built up to it.

<Quiz id="q8" />

## Going further {#going-further}

One question from this chapter is still open. Several programs now want to share one CPU, and a SimplePC program can write over any byte, including another program's code. The [next chapter](/what-an-operating-system-does) introduces the software that keeps order: the operating system, starting with how it boots and how it gives every program its own space in memory.

For the engineering version of these ideas, the computer organization series has [what an instruction set architecture specifies](/demystifying-instruction-set-architecture), the C series shows real stack frames in [how functions work in C](/how-do-functions-work-in-c), and [memory and I/O around the processor](/memory-and-io-around-the-processor) compares memory-mapped I/O with separate I/O instructions.
