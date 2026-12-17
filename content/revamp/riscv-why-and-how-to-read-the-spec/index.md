---
title: "Why RISC-V, and How to Read Its Specification"
slug: "riscv-why-and-how-to-read-the-spec"
date: "2026-12-22"
updated: "2026-12-22"
description: "What it means for RISC-V to be an open instruction set, how a small base and optional extensions combine into names such as RV64GC, and how to find and read an answer in the two volumes of the RISC-V specification."
tags: [risc-v, instruction-set-architecture, rv64gc, isa-string, specification, ratification]
series: "riscv"
series_order: 1
teaches: [riscv-open-isa, riscv-base-and-extensions, riscv-xlen-and-bases, riscv-isa-string-basics, riscv-spec-volumes, riscv-ratification-states, riscv-ecosystem]
mentions: [risc-vs-cisc, risc-v-as-teaching-isa, condition-codes-vs-compare-and-branch]
prerequisites: [demystifying-instruction-set-architecture]
merged_from: []
---

RISC-V is a family of instruction sets that runs on processors as small as a sensor's microcontroller and as large as a Linux server, and anyone may build a processor for it without asking permission or paying a royalty. This series teaches it from the 64-bit base up to vectors, the privileged architecture and the hypervisor extension.

Two questions come before the first instruction. The first is what a name such as RV64GC promises about a processor: which instructions it runs, how wide its registers are, and what it may leave out. The second is where the precise answer to a question about RISC-V lives. That answer is always in the official specification, so this chapter shows how the specification is organised and how to read one of its instruction descriptions line by line.

**Prerequisites:** [Demystifying instruction set architecture](/demystifying-instruction-set-architecture) for what an instruction set specifies, and the [six RISC-V instruction formats](/mips-instruction-set-architecture#riscv-formats) for the shape of a 32-bit instruction.

## An instruction set anyone may implement {#open-isa}

An instruction set architecture is the [contract between hardware and software](/demystifying-instruction-set-architecture#isa-contract): it lists the registers, the instructions and exactly what each instruction does, and leaves open how a processor achieves it. RISC-V is a [RISC design](/demystifying-instruction-set-architecture#risc-vs-cisc) in the sense of that chapter. Its base instructions are 32 bits long, only loads and stores touch memory, its two main bases RV32I and RV64I have 32 integer registers, and a branch [compares two registers itself](/demystifying-instruction-set-architecture#condition-codes) instead of reading condition flags set by an earlier instruction.

The work began at the University of California, Berkeley, in the summer of 2010, as an instruction set for research and teaching. The V in the name is the Roman numeral five: RISC-V is the fifth major RISC design from Berkeley, after RISC-I, RISC-II, SOAR and SPUR. The same qualities that suit research make it a good language for a course, which is why the computer organization series [teaches with it](/arkitek-the-architecture-workbench#why-risc-v).

**What open means.** The RISC-V specification is published under the Creative Commons Attribution 4.0 licence. Anyone may read it, design a processor that implements it, and sell that processor, with no licence agreement and no royalty to anyone. The two instruction sets in most computers today work differently. Arm licenses its architecture to the companies that build Arm processors, and x86 processors come from a small number of companies that hold the rights to build them.

Openness applies to the specification, and this distinction is a common interview question. A RISC-V processor design, the hardware description that a company turns into a chip, belongs to whoever wrote it. Some designs are published under open licences, such as Berkeley's Rocket and BOOM cores, and many commercial designs are proprietary. "RISC-V is open source" is therefore a loose phrase. The accurate statement is that the instruction set is an open standard that anyone may implement, and an implementation may be open or closed. The C language is a useful comparison: its standard is public, and both open and proprietary compilers implement it.

Openness has three practical consequences.

- A company may add its own instructions for a special purpose, such as a signal-processing step, in parts of the encoding space set aside for that use, and standard software keeps running on its chip. [A later section](#spec-words) shows where that space is.
- No single company can withdraw or redirect the instruction set. Several earlier instruction sets ended when their owners changed plans.
- Universities and small companies can build real processors without negotiating a licence first.

Openness does not make every RISC-V processor run every RISC-V program. Each designer chooses which optional parts to implement, so a program built for one chip may use instructions another chip lacks. The naming scheme later in this chapter, and the profiles of [a later chapter](/riscv-csrs-fence-i-and-the-extension-landscape#profiles), exist to manage exactly this.

<Quiz id="q1" />

## A small base plus extensions {#base-and-extensions}

Most instruction sets grow by accretion. x86 added MMX, then SSE in several generations, then AVX, and each new x86 processor keeps all of them so that old programs still run. RISC-V takes another route. Every processor implements one small **base integer instruction set**, and everything else comes in optional **extensions**. The specification aims to keep the base and each standard extension constant over time and to add new instructions as further optional extensions, so a program written for the base keeps its meaning.

The base holds what a compiler needs and nothing more: integer arithmetic and logic, loads and stores, branches and jumps, a memory fence, and the two instructions `ecall` and `ebreak` that call the execution environment or a debugger. The 32-bit base, RV32I, has 40 unique instructions. It has no multiply, no floating point and no atomic instructions. The instructions that read and write control and status registers, and the instruction-fetch fence `fence.i`, were part of the base in early versions of the specification and became the separate extensions Zicsr and Zifencei in 2019.

The standard extensions this series teaches are:

| Name | What it adds | Taught in |
|:--|:--|:--|
| M | integer multiply and divide | [Multiply and divide](/riscv-multiply-and-divide) |
| A | atomic memory operations | [Atomics](/riscv-atomics-lr-sc-and-amos) |
| F | single-precision floating point, with 32 floating-point registers | [Floating point](/riscv-floating-point-f-and-d) |
| D | double-precision floating point (requires F) | [Floating point](/riscv-floating-point-f-and-d) |
| C | 16-bit compressed forms of common instructions | [The C extension](/riscv-compressed-instructions) |
| Zicsr | instructions that access control and status registers | [CSRs and fence.i](/riscv-csrs-fence-i-and-the-extension-landscape) |
| Zifencei | `fence.i`, which makes stores visible to instruction fetch | [CSRs and fence.i](/riscv-csrs-fence-i-and-the-extension-landscape) |
| V | vector operations (requires D) | [The vector model](/rvv-vector-model) |
| H | the hypervisor extension | [The hypervisor extension](/h-extension-modes-and-csrs) |

Others exist, such as Q for quad-precision floating point and B for bit manipulation, and dozens of smaller ones whose names begin with Z. Figure 1 stacks the parts this series uses.

![A stack of layers. A dashed box labelled G, standing for I, M, A, F, D, Zicsr and Zifencei, holds three rows: the RV64I base at the bottom (integer operations, loads, stores, branches), the boxes Zicsr (CSR access) and Zifencei (fence.i) above it, and on top the single-letter extensions M, A, F and D. Beside the dashed box, outside it, a tall box for C, the 16-bit compressed forms. Above everything, V (vectors, used in Part III) and H (hypervisor, used in Part V). A line at the bottom reads RV64GC = G + C.](figures/base-extensions.svg)

*Figure 1. The base and the extensions this series uses. G names the general-purpose group; C is usually added to it, giving RV64GC.*

Some extensions depend on others. D needs F, because the double-precision instructions use the floating-point registers that F introduces, and F needs Zicsr, because floating point has a control and status register for rounding modes and exception flags. A processor that implements D therefore implements F and Zicsr as well.

## XLEN and the four bases {#xlen}

A base is described by two choices: how wide the integer registers are and how many there are. The specification calls the register width in bits **XLEN**. RV32I has XLEN = 32 and RV64I has XLEN = 64, with 32-bit and 64-bit address spaces respectively. Both have 32 integer registers, `x0` to `x31`, where [`x0` always reads as zero](/mips-instruction-set-architecture#registers), plus the program counter `pc`.

The other two bases, RV32E and RV64E, are the same as RV32I and RV64I with one change: they have 16 integer registers, `x0` to `x15`. They exist for the smallest microcontrollers, where half the register file saves noticeable area. Those four are all the bases there are today. Earlier editions of the manual sketched a 128-bit base, RV128I, for a distant future; the sketch was never ratified and has been removed.

This series uses RV64 throughout, so XLEN is 64 unless a sentence says otherwise. RV32 appears only where the difference teaches something.

**Same encoding, different result.** Every RV32I instruction encoding also exists in RV64I. It is tempting to conclude that RV64I is a strict superset of RV32I and that 32-bit programs run unchanged on a 64-bit processor. They do not, because in RV64I each of those instructions works on 64-bit registers.

Take register `a1` holding $2^{31} - 1 = 2147483647$, the largest signed 32-bit integer, and the instruction `addi a0, a1, 1`.

- On RV32I the true sum $2^{31} = 2147483648$ does not fit. The result is its low 32 bits, the pattern `0x80000000`, which as a signed number is $-2^{31} = -2147483648$. A following `blt a0, zero, ...` branches.
- On RV64I the same 32-bit instruction word produces $2^{31} = 2147483648$, a positive number, because the register has 64 bits of room. The same `blt` does not branch.

Shifts differ in the same way. A logical right shift `srli` brings zeros in at bit 63 instead of bit 31, so the low 32 bits of the result change whenever the upper half of the register was not zero.

RV64I adds 12 instructions to the 40 of RV32I: the 64-bit load and store `ld` and `sd`, the zero-extending load `lwu`, and nine **W instructions** (`addw`, `addiw`, `subw` and six shifts) that compute on the low 32 bits and sign-extend the result to 64. It also widens the shift amount of `slli`, `srli` and `srai` from 5 bits to 6. A 64-bit compiler uses the W instructions where C code computes with `int`; [the RV64I chapter](/riscv-registers-and-integer-instructions#word-ops) teaches them.

An RV32I binary therefore does not run unchanged on a processor that implements only RV64I. Its arithmetic would give different results, and its calling convention, system calls and executable file format are those of a 32-bit system as well. The specification treats the bases as distinct instruction sets on purpose: each can be designed for its own width without carrying instructions that only the other one needs.

> [!DEEPER] Going deeper
> The privileged specification gives a 64-bit processor an optional way to run 32-bit code. Machine mode may set the XLEN of supervisor and user mode separately through two fields of its status register, `mstatus.SXL` and `mstatus.UXL`, and the hardware then behaves as RV32 at those levels. The fields may be read-only, and many 64-bit processors fix them at 64. Even where they are writable, the operating system still needs a separate 32-bit system-call interface and libraries. The specification also notes that SPARC and MIPS, which chose strict 64-bit supersets of their 32-bit instruction sets, later stopped promising to run 32-bit code unchanged.

<Quiz id="q2" />

## Reading an ISA string {#isa-string}

A processor's data sheet, a compiler flag and a Linux boot message all describe the same thing with a short name, the **ISA string**, such as `rv64imafdc_zicsr_zifencei`. The specification's naming chapter gives the rules. The basic ones are:

1. The string begins with rv32 or rv64 and the base letter, i or e (RV32I, RV32E, RV64I or RV64E). Because G includes I, the letter g may stand in place of the i, as in rv64gc. Case does not matter; tools write it in lowercase.
2. Single-letter extensions follow in a fixed order: I or E, then M, A, F, D, G, Q, C, B, P, V, H. So `rv32imacv` is a valid string and `rv32imavc` is not.
3. The letter G abbreviates I, M, A, F and D together with Zicsr and Zifencei.
4. Multi-letter extensions come after all the single letters, and two multi-letter names are always separated by an underscore (tools also put one before the first). The letter after the Z names the single-letter extension that a Z extension is closest to (Zicsr and Zifencei belong with I, Zfa with F), and Z extensions are sorted by that letter first and alphabetically after it.
5. Extensions that another extension requires may be left out of the string, so `rv64id` means the same as `rv64ifd_zicsr`.

Figure 2 decodes RV64GC, the string this series assumes.

![The string rv64gc split into three parts. rv64 means a 64-bit base, XLEN = 64. g expands to i, m, a, f, d, zicsr and zifencei, each labelled: base integer, multiply and divide, atomics, single and double floating point, CSR instructions, instruction-fetch fence. c means compressed 16-bit instructions. Underneath, the full form rv64imafdc_zicsr_zifencei.](figures/isa-string.svg)

*Figure 2. Decoding `rv64gc`. Its long form is `rv64imafdc_zicsr_zifencei`.*

Rule 3 has a history worth knowing. Before 2019 the base included the CSR instructions and `fence.i`, and G meant only IMAFD. When those instructions moved into Zicsr and Zifencei, G was redefined to include them, so that `rv64g` kept describing the same processor. Older books and slides that say "G = IMAFD" describe that earlier arrangement.

**Problem.** A board's documentation describes its processor as `rv64imafdc_zicsr_zifencei_zba_zbb`. Write the equivalent string using G, in the usual form with underscores between extension names, and say what it adds to the RV64GC that this series assumes.

> [!SOLUTION] Show solution
>
> 1. The base is `rv64i`: 64-bit registers, 32 integer registers.
> 2. The letters `imafd` together with `zicsr` and `zifencei` are exactly G, so they collapse to `g`. What remains is `c` and the two Z extensions.
> 3. G comes before C in the canonical order, and multi-letter extensions follow the single letters, so the form is `rv64gc_zba_zbb`. The specification also accepts `rv64gczba_zbb`, because an underscore is required only between two multi-letter names; tools usually write the underscore anyway.
> 4. Compared with RV64GC it adds Zba and Zbb. The letter after the Z, b, places them with the bit-manipulation extension B: they add instructions for address computation and for basic bit operations.

**What this series assumes.** Parts I, II and IV assume RV64GC. Part III, on vectors, assumes RV64GCV, and Part V, on hypervisors, assumes RV64GC with H. The choice follows the RVA23 profile, a list of extensions that application processors, the kind that run Linux, are expected to support. RVA23 makes V mandatory for user mode and H mandatory for supervisor mode; in the earlier RVA22 profile, V was optional. [Profiles](/riscv-csrs-fence-i-and-the-extension-landscape#profiles), version numbers inside ISA strings and the names that begin with S and X are covered in [the extension-landscape chapter](/riscv-csrs-fence-i-and-the-extension-landscape#isa-strings), and [the setup chapter](/riscv-toolchain-and-qemu-setup#march-mabi) passes ISA strings to the compiler.

<Quiz id="q3" />

<Quiz id="q4" />

## Two volumes, and what lives where {#two-volumes}

The RISC-V Instruction Set Manual comes in two volumes, and knowing which one to open saves time.

**Volume I, the unprivileged specification,** describes everything that does not depend on a privilege mode: the four bases, the extensions M, A, F, D, Q, C, B and V, Zicsr and Zifencei, the counters a program may read, and the memory model RVWMO, which says in what order the loads and stores of one hart (short for hardware thread, the specification's word for a processor core or for one thread of a multithreaded core) become visible to another. Its closing chapters hold the opcode map, tables of every instruction's encoding, the naming rules and a guide to extending the instruction set.

**Volume II, the privileged specification,** describes what firmware and operating systems use: the control and status registers and their numbers, machine mode with its traps, physical memory protection and the trap-return instructions `mret` and `sret`, supervisor mode with page tables in the Sv39, Sv48 and Sv57 formats and `sfence.vma`, the supervisor timer extension Sstc, and the hypervisor extension.

A simple test decides most questions. If an instruction or register behaves the same in every privilege mode, it is in Volume I. If it exists to manage privilege, traps or translation, it is in Volume II. The test has one subtle case: `ecall` is an ordinary base instruction defined in Volume I, but what happens after it, the trap into a more privileged mode, is described in Volume II.

Several documents that a system programmer needs are in neither volume. They are separate specifications from RISC-V International: the Supervisor Binary Interface (SBI), through which an operating system calls its firmware; the psABI, which fixes the calling convention and the object-file format; the platform-level interrupt controller (PLIC) and the Advanced Interrupt Architecture; the profiles; and the vector intrinsics for C. Figure 3 maps the documents onto the parts of this series.

![Two large boxes for Volume I and Volume II, and a row of small boxes for separate documents. Volume I lists the bases, M, A, F, D, C, Zicsr and Zifencei, the memory model, V and the instruction tables, with arrows to Parts I, II and III. Volume II lists the CSRs, machine mode, supervisor mode and page tables, and the hypervisor extension, with arrows to Parts IV and V. The separate documents are SBI, psABI, PLIC, AIA and profiles.](figures/spec-map.svg)

*Figure 3. Where each part of this series finds its facts.*

**Normative text and commentary.** Paragraphs set apart as notes are commentary: they explain why a design choice was made, and the specification says they can be skipped by a reader who wants only the rules. The rules are the ordinary text. When a note and the rules seem to disagree, the rules win, and the note is usually describing a reason rather than a requirement.

**Versions.** Each edition of the manual is named by its date; the one this series cites is 20250508, from May 2025. Inside it, each base and extension carries its own version: RV64I is version 2.1, M 2.0, A 2.1, F and D 2.2, C 2.0 and V 1.0, and in Volume II the machine-level and supervisor-level architectures are version 1.13 and the hypervisor extension is version 1.0. When two sources disagree about a detail, check which versions they describe before deciding that one of them is wrong.

<Quiz id="q5" />

## Reading one instruction: addi {#reading-addi}

An instruction's description in the specification has two parts: an encoding diagram and a few sentences of prose. Reading one closely shows the conventions that every later chapter relies on. Figure 4 is the encoding of `addi`, add immediate, with the fields filled in for `addi a0, a1, 5`.

![The 32 bits of addi in five fields, high bit on the left. Bits 31 to 20 hold imm[11:0], 12 bits wide; bits 19 to 15 hold rs1, 5 bits; bits 14 to 12 hold funct3, 3 bits; bits 11 to 7 hold rd, 5 bits; bits 6 to 0 hold the opcode, 7 bits. For addi a0, a1, 5 the fields are 000000000101 (5), 01011 (x11, a1), 000 (ADDI), 01010 (x10, a0) and 0010011 (OP-IMM). Below, the 32 bits in groups of four with their hexadecimal digits 0, 0, 5, 5, 8, 5, 1, 3.](figures/addi-encoding.svg)

*Figure 4. The I-type encoding of `addi`, filled in for `addi a0, a1, 5`.*

Bit ranges are written high bit first, so `imm[11:0]` means bits 11 down to 0 of the immediate, and the field it labels occupies bits 31 down to 20 of the instruction. The opcode, bits 6 to 0, names a group of instructions; for `addi` it is OP-IMM, the integer operations with an immediate operand. The 3-bit field funct3 picks one operation inside the group: 000 is `addi`, and other values give `slti`, `andi`, `ori` and the rest. The register fields rd and rs1 are 5 bits wide, enough to name any of 32 registers.

The prose for `addi` opens with two sentences:

> ADDI adds the sign-extended 12-bit immediate to register *rs1*. Arithmetic overflow is ignored and the result is simply the low XLEN bits of the result.

Each phrase carries a rule.

- "The sign-extended 12-bit immediate": the 12-bit field is a [two's complement](/numbers-in-a-computer#twos-complement) number, [sign-extended](/numbers-in-a-computer#extension) to XLEN bits before the addition, so it can be any value from $-2048$ to $2047$.
- "Register *rs1*": the operand is the register whose number is in the rs1 field, and the result goes to the register named by rd.
- "Overflow is ignored": there is no overflow exception and no flag. A program that needs to detect overflow compares the result itself.
- "The low XLEN bits": the result wraps modulo $2^{\text{XLEN}}$. Writing the rule in terms of XLEN lets one sentence serve both bases, and it is the reason for the different results in the [RV32 and RV64 example](#xlen).

A sentence that follows in the specification, "ADDI *rd, rs1*, 0 is used to implement the MV *rd, rs1* assembler pseudoinstruction", shows how RISC-V gets by without a separate move instruction. The no-operation `nop` is `addi x0, x0, 0`, which writes to the zero register and so changes nothing.

**Encoding by hand.** For `addi a0, a1, 5`, the [ABI names](/mips-instruction-set-architecture#registers), which [the RV64I chapter](/riscv-registers-and-integer-instructions#abi-names) lists in full, give `a0` = `x10` and `a1` = `x11`. The fields in Figure 4 are the immediate 5, rs1 = 11, funct3 = 0, rd = 10 and the opcode 0010011, which is 19. Each field is shifted to its position by multiplying with a power of two:

$$
\begin{aligned}
&5 \cdot 2^{20} + 11 \cdot 2^{15} + 0 \cdot 2^{12}\\
&\quad + 10 \cdot 2^{7} + 19 = 5604627.
\end{aligned}
$$

In hexadecimal that is the word `0x00558513`, which is also what the grouped bits in Figure 4 read.

A negative immediate works the same way. The common first instruction of a function, `addi sp, sp, -16`, reserves 16 bytes of stack. Its 12-bit field holds $-16$ in two's complement, which is $4096 - 16 = 4080$, the bit pattern 1111 1111 0000. With `sp` = `x2` in both register fields, the word is `0xff010113`. [The calling-convention chapter](/riscv-branches-jumps-and-calling-convention#calling-convention) explains why stack frames move in steps of 16 bytes.

> [!REALRUN] On a real machine
> The GNU assembler and disassembler, given the two instructions above and told to use only the base instruction set (so that it does not replace `addi sp, sp, -16` with a 16-bit compressed form; `addi a0, a1, 5` has none, because the compressed add-immediate needs the same source and destination register), print each instruction word followed by its disassembly:
>
> ```text output-of="addi-words"
> 00558513 addi a0,a1,5
> ff010113 addi sp,sp,-16
> ```

<Quiz id="q6" />

## Reserved, custom and unspecified {#spec-words}

A few words in the specification have exact meanings, and misreading them leads to wrong conclusions about what a processor may do.

**Standard, reserved and custom.** The specification divides the encoding space of instructions, and of related spaces such as the control and status register numbers, into three disjoint parts.

- **Standard** encodings are those defined by RISC-V International, for the bases and the standard extensions. A base and the standard extensions are designed not to conflict; where two standard extensions reuse the same encodings, such as Zcmp and Zcd among the compressed extensions, the specification declares them incompatible, and a processor implements at most one of them.
- **Reserved** encodings are not defined yet. They are kept for future standard extensions, and once an extension uses one, it becomes standard. A program that uses a reserved encoding today has no promised meaning, and tomorrow the same bits may be a new instruction. Reserved space is what lets RISC-V grow without breaking software that followed the rules.
- **Custom** encodings will never be used by a standard extension. They are for vendors' own extensions, whose names begin with X. The opcode map sets aside four whole major opcodes, custom-0 to custom-3, for this purpose.

A vendor extension that stays in custom space is a **custom extension**, and software for the standard instruction set runs unchanged on that chip. A vendor extension that uses standard or reserved encodings is called **non-conforming**: it may collide with a future standard extension.

**UNSPECIFIED.** Where the architecture deliberately leaves behaviour open, the specification writes UNSPECIFIED. An extension, a platform standard or an implementation may then fix it. Misaligned loads and stores are an example of a deliberately open choice: a load whose address is not a multiple of its size may be handled in hardware, handled by an invisible trap into firmware, or reported to the program as an exception, depending on the execution environment. [The loads-and-stores chapter](/riscv-loads-stores-and-memory-ordering#alignment) covers the details.

**Implementation-defined.** The privileged specification uses this phrase for a choice that each implementation makes for itself, such as the address at which the program counter starts after reset. Where this series meets such a choice, it states the rule and then shows what QEMU does as one allowed implementation.

The control and status registers have their own vocabulary for fields (WARL, WLRL and WPRI), which [the CSR chapter](/riscv-csrs-fence-i-and-the-extension-landscape#field-rules) explains.

<Quiz id="q7" />

## Draft, frozen and ratified {#ratification}

Not every RISC-V document describes a finished design. Each module of the specification, whether a base or an extension, is in one of three states, which the manual's preface defines.

- **Draft:** expected to change before ratification.
- **Frozen:** not expected to change significantly before it is put up for ratification. Small fixes are still possible.
- **Ratified:** approved by RISC-V International and stable.

An extension usually goes through all three. A task group of RISC-V International writes a draft, freezes it, publishes it for public review, and the organisation then ratifies it. After ratification, a change in the minor version number must stay backward compatible, while a change in the major version number may break compatibility.

These states matter in practice. Some early chips implemented a 0.7 draft of the vector extension, and vector code written for that draft does not run on processors that implement the ratified version 1.0, because the encodings and some rules changed in between. For the same reason, LLVM accepts a draft extension only when the programmer asks for it with an explicit experimental option.

The manual itself went through these stages. The user-level specification was frozen at its version 2.0 in May 2014, and by its version 2.2 no part had been ratified yet. RV32I and RV64I, together with Zicsr, Zifencei, M, F, D, Q and C, were ratified by the board in early 2019, the A extension in December 2019, and the E bases later. The editions since 2024 contain only ratified material, which is why the sketch of RV128I disappeared. Everything this series teaches is ratified.

<Quiz id="q8" />

## The ecosystem around the specification {#ecosystem}

An instruction set is useful only with compilers, operating systems, simulators and hardware around it.

**RISC-V International** is the non-profit organisation that owns and maintains the specifications. It was founded in 2015 as the RISC-V Foundation, and in March 2020 it was incorporated in Switzerland as RISC-V International. Its members, from companies, universities and individuals, form the task groups that write new extensions, and its board ratifies them.

**Compilers and tools.** GCC has supported RISC-V since 2017, and LLVM made RISC-V an official, non-experimental target in 2019, so both of the major open compilers generate RISC-V code. The GNU binutils assembler, linker and disassembler and the GDB debugger support it as well.

**Operating systems.** Linux has included RISC-V support in its main source tree since early 2018, Debian and Ubuntu publish releases for RISC-V, and Fedora has a RISC-V port. FreeBSD also runs on RISC-V, and the real-time systems Zephyr and FreeRTOS support RISC-V microcontrollers.

**Simulators.** QEMU emulates RISC-V in two ways. In user mode it runs a single Linux program and passes the program's system calls to the host's kernel. In system mode it emulates a whole board, including memory, a serial port, timers and interrupt controllers. Spike, the RISC-V ISA simulator from the project's own software repositories, is small and follows the specification closely, and it is often used as the reference against which other implementations are checked. This series runs its programs with QEMU, which the next chapter installs.

**Hardware.** Real RISC-V processors range from microcontrollers, such as Espressif's chips with RISC-V cores, to Linux-capable boards from SiFive, StarFive and Milk-V. You do not need any of them for this series, since every program in it runs under QEMU.

## What to install next {#next}

The next chapter, [Setting up the RISC-V cross toolchain and QEMU](/riscv-toolchain-and-qemu-setup), installs a compiler that produces RISC-V code and the two QEMU emulators, and runs a first Linux program and a first bare-metal program. Before you go there, open the unprivileged specification and find the description of `addi` in the RV32I chapter; then look up `addiw` in the RV64I chapter and see how its single paragraph differs.

## Sources {#sources}

- *The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture*, version 20250508, RISC-V International.
- *The RISC-V Instruction Set Manual, Volume II: Privileged Architecture*, version 20250508, RISC-V International.
- *RVA23 Profiles*, RISC-V International.
