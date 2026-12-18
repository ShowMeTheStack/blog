---
title: "Compressed Instructions: the C Extension and Code Density"
slug: "riscv-compressed-instructions"
date: "2026-12-22"
updated: "2026-12-22"
description: "How RISC-V mixes 16-bit and 32-bit instructions in one stream: the length rule, the nine compressed formats and three quadrants, the x8 to x15 register subset, the one-to-one expansion into base instructions, 2-byte alignment, a code-size measurement and the Zc extensions."
tags: [risc-v, compressed-instructions, rvc, code-density, instruction-encoding, alignment]
series: "riscv"
series_order: 10
teaches: [rvc-formats-and-quadrants, rvc-register-subset, rvc-expansion-rules, instruction-length-encoding, ialign-and-2-byte-targets, rvc-code-density, zc-extensions]
mentions: [encode-decode-hex, riscv-immediate-encoding, riscv-assembler-directives]
prerequisites: [riscv-assembly-to-executable]
merged_from: []
---

Almost every RISC-V instruction in the chapters so far has been 4 bytes long, and many of them do not need that much room. `addi a0, a0, 1` spends twelve bits on an immediate that would fit in two and names `a0` twice. `sd ra, 24(sp)` spends five bits on a base register that is almost always `sp`. The C extension, the "c" in `rv64gc`, gives the most common instructions a second encoding that is 16 bits long. The two lengths mix freely in one instruction stream, and every 16-bit instruction does exactly what one 32-bit instruction does, so the extension adds shorter spellings of existing instructions and no new operations. The few short instructions in [the disassembly of the startup code](/riscv-assembly-to-executable#objdump) were of this kind.

This chapter shows how the processor tells the two lengths apart, what fits in 16 bits, how the short encodings are organised, what they change about alignment, and how much smaller a compiled program becomes.

**Prerequisites:** [From assembly to executable](/riscv-assembly-to-executable) for the assembler, its directives and `objdump`, and [RV64I](/riscv-registers-and-integer-instructions#immediates) for the 32-bit formats and how their immediates are encoded. [The six RISC-V formats](/mips-instruction-set-architecture#riscv-formats) recaps the 32-bit layouts, and [decoding a word](/mips-instruction-set-architecture#decoding) shows how to read a hex encoding field by field.

## Two lengths in one instruction stream {#two-lengths}

When instructions come in two lengths, the processor has to find where each one starts before it can decode it. Earlier architectures solved this with a mode. ARM's original Thumb and MIPS16 were separate 16-bit instruction sets, and a program switched between them and the 32-bit set with special jump instructions, so compilers, linkers and debuggers had to track which mode every function was in. Later designs such as Thumb-2 and microMIPS mixed 16-bit and 32-bit instructions inside one mode. RISC-V left room for short instructions in its encoding from the start, so it needs no mode at all: every instruction states its own length in its lowest bits.

The instruction stream is a sequence of 16-bit **parcels** at even addresses. The processor looks at the two lowest bits of the parcel at the program counter.

- If bits 1:0 are `00`, `01` or `10`, the parcel is a complete 16-bit instruction, and the next instruction starts at pc + 2.
- If bits 1:0 are `11`, the parcel is the first half of a 32-bit instruction, and the next instruction starts at pc + 4. Every 32-bit instruction of the base set ends in `11`.

Parcels are stored little-endian, and the parcel at the lowest address holds the lowest-numbered bits of the instruction. The length bits are therefore always the two lowest bits of the byte at the instruction's own address, whatever the endianness of data in memory, and the fetch unit knows the length after reading one byte.

![Top: a 16-bit parcel with bits 15 to 0, bits 1 and 0 highlighted. If bits 1:0 are 00, 01 or 10, the parcel is a whole 16-bit instruction and the next starts at pc + 2; if they are 11, it is the first half of a 32-bit instruction and the next starts at pc + 4. Bottom: the parcels 0505, 0513 and 0015 at addresses 1000, 1002 and 1004. 0505 ends in 01 and is c.addi a0, 1; 0513 ends in 11, so with the next parcel it forms the word 0x00150513, addi a0, a0, 1.](figures/length-rule.svg)

*Figure 1. The length rule, and a stream in which the same addition appears in both lengths.*

Figure 1 decodes six bytes that start at address 1000. The parcel there is `0x0505`, whose low hex digit 5 is binary 0101, so bits 1:0 are `01` and the instruction is 16 bits long: it is `c.addi a0, 1`. The next parcel, at 1002, is `0x0513`; its low digit 3 is binary 0011, so this instruction is 32 bits long and takes the parcel at 1004 as its upper half. The word `0x00150513` is `addi a0, a0, 1`, the same addition in 4 bytes, and the next instruction starts at 1006.

Two encodings are illegal on purpose. A parcel of 16 zero bits is permanently reserved as an illegal instruction, so a jump into zeroed memory traps at once. An instruction made entirely of one bits is illegal too, which catches the other common pattern of empty or missing memory.

The value `11` reads "32 bits or longer". The encoding leaves room for instructions of more than two parcels, and the specification calls the longest instruction an implementation supports ILEN, but no ratified standard extension uses that room, so every standard instruction today is 16 or 32 bits.

> [!DEEPER] Going deeper
>
> Older editions of the unprivileged specification also fixed the patterns for longer instructions: a 32-bit instruction had to have bits 4:2 different from `111`, bits 5:0 equal to `011111` marked a 48-bit instruction, and bits 6:0 equal to `0111111` a 64-bit one. The current edition keeps the room for longer instructions but no longer defines those patterns, so a decoder for today's standard extensions looks only at bits 1:0. A side effect of the rule is noted in the specification itself: a processor without C knows that every instruction ends in `11`, so its instruction cache can store 30 of the 32 bits.

<Quiz id="q1" />

## What a 16-bit instruction can say {#what-fits}

Sixteen bits minus the two length bits leaves 14 for everything else, and three 5-bit register numbers alone would need 15. A compressed instruction therefore gives something up. The specification lists the four situations in which a 16-bit form exists:

- the immediate or address offset is small;
- one of the registers is `x0`, the link register `ra` (`x1`) or the stack pointer `sp` (`x2`), so the opcode can imply it;
- the destination is the same register as the first source, as in `addi a0, a0, 1`;
- the registers are among the eight most popular ones.

**The popular registers.** Many compressed instructions have 3-bit register fields, written rd′, rs1′ and rs2′ (read "rd prime"). A 3-bit field names one of `x8` to `x15`: add 8 to the field value.

| 3-bit field | 000 | 001 | 010 | 011 | 100 | 101 | 110 | 111 |
|---|---|---|---|---|---|---|---|---|
| integer | `s0` | `s1` | `a0` | `a1` | `a2` | `a3` | `a4` | `a5` |
| floating point | `fs0` | `fs1` | `fa0` | `fa1` | `fa2` | `fa3` | `fa4` | `fa5` |

[The calling convention](/riscv-branches-jumps-and-calling-convention#calling-convention) was arranged so that the first six argument registers and the first two saved registers land on `x8` to `x15`, the registers compilers use most. The group is contiguous and aligned: in binary, `x8` to `x15` are `01000` to `01111`, so the decoder rebuilds the 5-bit number by putting `01` in front of the three bits. The floating-point registers `f8` to `f15` are mapped the same way for the compressed floating-point loads and stores.

**The stack pointer is implied.** Saving and restoring registers on the stack is so common that loads and stores relative to `sp` have their own forms, which do not encode the base at all and spend the bits on a full 5-bit register field instead. `c.sdsp s2, 16(sp)` can therefore save `s2` (`x18`), which no 3-bit field can name.

**Offsets are scaled.** When the base address is aligned, the offset of an aligned doubleword is a multiple of 8, so its three lowest bits are always zero and compressed loads and stores do not store them. Their offsets are unsigned and count in units of the access size: `c.ldsp` reaches 0 to 504 bytes above `sp` in steps of 8, `c.lwsp` 0 to 252 in steps of 4, and the register-based `c.ld` reaches 0 to 248 bytes and `c.lw` 0 to 124.

The assembler applies these rules by itself whenever the target includes C. The file below holds instructions that do and do not fit, and the disassembler option `-M no-aliases` prints the 16-bit ones with their `c.` names:

```asm id="forms"
# forms.S: which instructions get a 16-bit encoding
        .text
        .globl f
f:
        addi  sp, sp, -32     # a prologue
        sd    ra, 24(sp)
        sd    s0, 16(sp)
        addi  s0, sp, 32
        addi  a0, a0, 1       # small immediate, rd = rs1
        addi  a0, a0, 100     # immediate too large
        li    a0, 31
        li    a0, 42
        add   t0, t0, t1      # CR format: any registers
        and   a0, a0, a1      # CA format: x8-x15 only
        and   t0, t0, t1
        add   a0, a1, a2      # three different registers
        ld    a0, 128(a4)
        lw    t0, 4(t1)
        .option push
        .option norvc
        addi  a0, a0, 1       # the same addi, kept at 32 bits
        .option pop
```

```console id="forms-out"
$ riscv64-linux-gnu-gcc -march=rv64gc -c forms.S
$ riscv64-linux-gnu-objdump -d -M no-aliases forms.o | grep '^ '
   0:	1101                	c.addi	sp,-32
   2:	ec06                	c.sdsp	ra,24(sp)
   4:	e822                	c.sdsp	s0,16(sp)
   6:	1000                	c.addi4spn	s0,sp,32
   8:	0505                	c.addi	a0,1
   a:	06450513          	addi	a0,a0,100
   e:	457d                	c.li	a0,31
  10:	02a00513          	addi	a0,zero,42
  14:	929a                	c.add	t0,t1
  16:	8d6d                	c.and	a0,a1
  18:	0062f2b3          	and	t0,t0,t1
  1c:	00c58533          	add	a0,a1,a2
  20:	6348                	c.ld	a0,128(a4)
  22:	00432283          	lw	t0,4(t1)
  26:	00150513          	addi	a0,a0,1
```

A compressed instruction shows up in two ways: its encoding has 4 hex digits instead of 8, and the address after it grows by 2 instead of 4. Without `-M no-aliases`, `objdump` prints both lengths with the base names, so `addi a0,a0,1` at 8 and at 26 look the same apart from the encoding. Line by line:

- The whole four-instruction prologue compresses. $-32$ fits the 6-bit immediate of `c.addi`, so the assembler uses `c.addi sp,-32`; a larger frame, such as $-48$, would need `c.addi16sp`, which adds a multiple of 16 to `sp`. Both saves are `c.sdsp`, and `addi s0, sp, 32` is `c.addi4spn`, which adds a multiple of 4 to `sp` and writes one of the popular registers. The prologue takes 8 bytes instead of 16.
- `c.addi` and `c.li` take a 6-bit signed immediate, from $-32$ to $31$. The 1 and the 31 fit; 100 and 42 do not.
- `add t0, t0, t1` compresses because `c.add` uses 5-bit fields and accepts any registers. `c.and` uses 3-bit fields, so `and a0, a0, a1` compresses and `and t0, t0, t1` (`x5` and `x6`) does not.
- `add a0, a1, a2` has three different registers, and every compressed arithmetic instruction overwrites its first source.
- `ld a0, 128(a4)` fits `c.ld`, since `a0` and `a4` are popular registers and 128 is a multiple of 8 below 248. `lw t0, 4(t1)` uses registers outside the group and stays 4 bytes.
- `.option norvc` tells the assembler to stop choosing 16-bit forms until `.option pop` restores the earlier setting, so the last `addi` keeps its 32-bit encoding.

The 15 instructions take 42 bytes; without C they would take 60.

<Quiz id="q2" />

## Nine formats in three quadrants {#formats}

The 16-bit instructions use nine formats. The names say what each is for, and the register fields say which registers it can reach.

| Format | Meaning | Register fields | Examples |
|---|---|---|---|
| CR | register | rd/rs1 and rs2, 5 bits each | `c.add`, `c.mv`, `c.jr` |
| CI | immediate | rd/rs1, 5 bits | `c.addi`, `c.li`, `c.ldsp` |
| CSS | stack-relative store | rs2, 5 bits | `c.sdsp` |
| CIW | wide immediate | rd′ | `c.addi4spn` |
| CL | load | rd′, rs1′ | `c.lw`, `c.ld` |
| CS | store | rs2′, rs1′ | `c.sw`, `c.sd` |
| CA | arithmetic | rd′/rs1′, rs2′ | `c.and`, `c.subw` |
| CB | branch or arithmetic | rs1′ | `c.beqz`, `c.srli`, `c.andi` |
| CJ | jump | none | `c.j` |

Only CR, CI and CSS can name all 32 registers. The layouts share a few rules that keep the decoder small. Bits 1:0 hold the length and quadrant, and bits 15:13 hold `funct3`, which selects the operation (CR uses four bits, 15:12). A 5-bit destination always sits in bits 11:7, the same place as `rd` in a 32-bit instruction, and the source fields also have fixed homes: rs2 in bits 6:2, rs1′ in bits 9:7 and rs2′ in bits 4:2. Signed immediates are always sign-extended from bit 12. As in the 32-bit formats, immediate bits are scattered across the word so that as many as possible stay in the same position from one format to the next.

![Top: c.add sp, a0, the word 0x912a in CR format: funct4 1001 in bits 15 to 12, rd/rs1 00010 in bits 11 to 7, rs2 01010 in bits 6 to 2, op 10. It expands to add sp, sp, a0, the R-type word 0x00a10133: funct7 0000000, rs2 01010, rs1 00010, funct3 000, rd 00010, opcode 0110011. Bottom: c.addi a0, 1, the word 0x0505 in CI format: funct3 000, imm bit 5 = 0, rd/rs1 01010, imm bits 4 to 0 = 00001, op 01. It expands to addi a0, a0, 1, the I-type word 0x00150513, whose destination field holds the same 01010.](figures/cr-ci-expand.svg)

*Figure 2. A CR and a CI instruction above the 32-bit instructions they stand for.*

Figure 2 decodes two of them. `0x912a` is binary 1001 0001 0010 1010. Bits 1:0 are `10`, and `funct4` = 1001 is `c.add`; bits 11:7 are 00010, register 2 (`sp`), and bits 6:2 are 01010, register 10 (`a0`). The CR destination is also the first source, so the instruction is `add sp, sp, a0`. `0x0505` has `funct3` = 000 in quadrant `01`, which is `c.addi`, with `rd` = 01010 (`a0`) and an immediate whose bit 5 is 0 and whose bits 4:0 are 00001, so it adds 1 to `a0`. In both pairs the destination bits are copied unchanged into bits 11:7 of the 32-bit word.

**The quadrant map.** Bits 1:0 split the 16-bit space into three **quadrants**, `00`, `01` and `10`; the fourth value, `11`, belongs to the 32-bit instructions. Within a quadrant, `funct3` selects one of eight major opcodes. Figure 3 shows the whole map for RV64.

![A table with one row per value of bits 15:13 and one column per quadrant. Quadrant 0: c.addi4spn, c.fld, c.lw, c.ld (c.flw on RV32), reserved, c.fsd, c.sw, c.sd (c.fsw on RV32). Quadrant 1: c.addi and c.nop, c.addiw (c.jal on RV32), c.li, c.lui and c.addi16sp, the arithmetic group c.srli, c.srai, c.andi, c.sub, c.xor, c.or, c.and, c.subw and c.addw, then c.j, c.beqz, c.bnez. Quadrant 2: c.slli, c.fldsp, c.lwsp, c.ldsp (c.flwsp on RV32), the CR group c.jr, c.mv, c.ebreak, c.jalr and c.add, then c.fsdsp, c.swsp, c.sdsp (c.fswsp on RV32). Six cells that differ between RV64 and RV32 are highlighted. Bits 1:0 = 11 is the space of the 32-bit instructions.](figures/quadrants.svg)

*Figure 3. The RV64C opcode map. The highlighted cells mean something else on RV32.*

Each quadrant has a theme. Quadrant 0 holds the loads and stores through the popular registers and `c.addi4spn`. Quadrant 1 holds constants, arithmetic, jumps and branches. Quadrant 2 holds the stack-relative loads and stores, `c.slli` and the CR group, where one opcode covers `c.jr`, `c.mv`, `c.ebreak`, `c.jalr` and `c.add`, told apart by bit 12 and by which register fields are zero.

**RV64C differs from RV32C in six cells.** On RV64, 64-bit integer loads and stores and the W instructions matter more than single-precision values and short calls, so five RV32 opcodes are given new meanings: `c.flw`, `c.fsw`, `c.flwsp` and `c.fswsp` become `c.ld`, `c.sd`, `c.ldsp` and `c.sdsp`, and `c.jal` becomes `c.addiw`. In the sixth cell, `c.subw` and `c.addw` exist only on RV64 and are reserved on RV32. An RV64 program therefore has no 16-bit call: `jal ra, f` is always 4 bytes, although `c.jalr` still calls through a register.

**Problem.** The disassembler of an RV64 core shows the 16-bit word `0x6188`. Which instruction is it, and what does it expand to?

> [!SOLUTION] Show solution
>
> 1. Write the word in binary, with bit 15 on the left: 0110 0001 1000 1000.
> 2. Bits 1:0 are `00`, so this is quadrant 0, and bits 15:13 are `011`, which is `c.ld` on RV64.
> 3. Read the CL fields. Bits 12:10 are offset bits 5:3 = 000, bits 9:7 are rs1′ = 011, bits 6:5 are offset bits 7:6 = 00, and bits 4:2 are rd′ = 010. The offset is 0.
> 4. Add 8 to each register field: rs1′ = 3 gives `x11` (`a1`) and rd′ = 2 gives `x10` (`a0`).
> 5. The instruction is `c.ld a0, 0(a1)`, which expands to `ld a0, 0(a1)`. On an RV32 core with F, the same 16 bits are `c.flw fa0, 0(a1)`, so a disassembler must know the base ISA before it can name a compressed instruction.

<Quiz id="q3" />

## One compressed instruction, one base instruction {#expansion}

The C extension was designed under one constraint: every 16-bit instruction expands into exactly one 32-bit instruction of the base integer set, or of F and D for the floating-point loads and stores. The constraint has three consequences.

- A processor can implement C with a small expander in front of its 32-bit decoder. The rest of the pipeline never sees a 16-bit instruction.
- A compiler can ignore C completely and leave the choice to the assembler and linker, as `forms.S` showed. A compiler that knows about C can still help, for example by preferring the popular registers.
- C adds no operations. A program that runs correctly without C computes the same results with it; only its size and its addresses change. The one architectural rule C relaxes is instruction alignment, the subject of the next section.

The table lists the integer instructions of RV64C with their expansions and the limits on their operands.

| 16-bit | Expands to | Limits |
|---|---|---|
| `c.lwsp rd, u(sp)` | `lw rd, u(sp)` | rd ≠ `x0`; u = 0 to 252, step 4 |
| `c.ldsp rd, u(sp)` | `ld rd, u(sp)` | rd ≠ `x0`; u = 0 to 504, step 8 |
| `c.swsp`, `c.sdsp` | `sw`, `sd` with base `sp` | as `c.lwsp`, `c.ldsp` |
| `c.lw`, `c.sw` | `lw`, `sw` | rd′/rs2′, rs1′; u = 0 to 124, step 4 |
| `c.ld`, `c.sd` | `ld`, `sd` | rd′/rs2′, rs1′; u = 0 to 248, step 8 |
| `c.j off` | `jal x0, off` | $-2048$ to $2046$ bytes |
| `c.jr rs1` | `jalr x0, 0(rs1)` | rs1 ≠ `x0` |
| `c.jalr rs1` | `jalr ra, 0(rs1)` | rs1 ≠ `x0` |
| `c.beqz`, `c.bnez` | `beq`, `bne rs1′, x0, off` | $-256$ to $254$ bytes |
| `c.li rd, i` | `addi rd, x0, i` | i = $-32$ to $31$ |
| `c.lui rd, i` | `lui rd, i` | rd ≠ `x0`, `sp`; i = $-32$ to $31$, i ≠ 0 |
| `c.addi rd, i` | `addi rd, rd, i` | rd ≠ `x0`; i = $-32$ to $31$, i ≠ 0 |
| `c.addiw rd, i` | `addiw rd, rd, i` | rd ≠ `x0`; i = 0 allowed |
| `c.addi16sp i` | `addi sp, sp, i` | i = $-512$ to $496$, step 16, i ≠ 0 |
| `c.addi4spn rd′, u` | `addi rd′, sp, u` | u = 4 to 1020, step 4 |
| `c.slli rd, s` | `slli rd, rd, s` | s = 1 to 63 |
| `c.srli`, `c.srai`, `c.andi` | `srli`, `srai`, `andi` on rd′ | s = 1 to 63; i = $-32$ to $31$ |
| `c.mv rd, rs2` | `add rd, x0, rs2` | rs2 ≠ `x0` |
| `c.add rd, rs2` | `add rd, rd, rs2` | rs2 ≠ `x0` |
| `c.and`, `c.or`, `c.xor`, `c.sub` | the same on rd′, rs2′ | rd′ is also the first source |
| `c.addw`, `c.subw` | `addw`, `subw` on rd′, rs2′ | RV64 only |
| `c.nop` | `addi x0, x0, 0` | |
| `c.ebreak` | `ebreak` | |

The ranges follow from the field widths. `c.j` has an 11-bit signed offset, which holds $-1024$ to $1023$, counted in units of 2 bytes, so it reaches $-1024 \times 2 = -2048$ to $1023 \times 2 = 2046$ bytes. `c.beqz` has 8 bits and reaches $-256$ to $254$. A `c.lui` immediate of $-32$ to $31$ is the upper part of the result, so it builds the multiples of 4096 from $-131072$ to $126976$. `c.addiw` with immediate 0 is allowed because it is useful: it expands to `sext.w rd`, which sign-extends the low 32 bits.

There is no 16-bit multiply or divide, no branch that compares two registers, no byte or halfword load and no CSR access. These are either rare or need too many operand bits. A branch such as `bne a5, a1, loop` always takes 4 bytes.

Two expansions deserve a closer look. `c.jalr` writes pc + 2 into `ra`, since the next instruction is 2 bytes away, while a 32-bit `jalr` writes pc + 4, so strictly the hardware passes the instruction length along with the expansion. `c.mv` expands to `add rd, x0, rs2`, while the canonical `mv` pseudo-instruction is `addi rd, rs, 0`; the result is the same.

**Leftover encodings.** An operand that would make an instruction useless, such as `x0` as a destination or a zero immediate, frees an encoding for something else.

- `c.lui` with `sp` as destination is `c.addi16sp`; `c.mv` with rs2 = `x0` is `c.jr`; `c.add` with rs2 = `x0` is `c.jalr`, and with both fields zero it is `c.ebreak`.
- `c.addi` with `x0` and immediate 0 is `c.nop`, the word `0x0001`.
- Some leftovers are **reserved** for future standard use, so software must not emit them: `c.addi16sp`, `c.addi4spn` and `c.lui` with a zero immediate, `c.jr` with `x0`, and `c.lwsp`, `c.ldsp` or `c.addiw` with `x0` as destination. The all-zero word, a `c.addi4spn` with immediate 0, is the permanent illegal instruction.
- Others are **HINTs**: `c.nop` with a nonzero immediate (that is, `c.addi x0, i`), `c.addi` with a nonzero register and immediate 0, `c.li` and `c.lui` with destination `x0`, `c.mv` and `c.add` with destination `x0`, `c.slli` with shift 0 or destination `x0`, and `c.srli` and `c.srai` with shift 0. A HINT changes no architectural state, so a simple core runs it as the harmless instruction it looks like, while a newer core may treat it as advice. `c.add x0, x2` to `c.add x0, x5`, for example, are the compressed non-temporal locality hints.

Compressed instructions are also allowed inside the constrained LR/SC loops of [the atomics chapter](/riscv-atomics-lr-sc-and-amos#constrained), wherever their 32-bit expansions are allowed.

<Quiz id="q4" />

## Alignment: 32-bit instructions on 2-byte boundaries {#ialign}

The specification calls the alignment that instruction addresses must have **IALIGN**, measured in bits, and allows only two values. Without C, IALIGN is 32: every instruction starts at a multiple of 4, and a taken branch or jump to an address that is not a multiple of 4 raises an **instruction-address-misaligned** exception, cause code 0 in [the list of trap causes](/riscv-trap-causes#cause-codes). The exception is reported on the branch or jump itself, which makes the bug easy to find, and a branch that is not taken raises nothing.

With C, IALIGN is 16. Every instruction starts at an even address, and a 32-bit instruction may start at an address of the form $4k + 2$ because a 16-bit one came before it. The base ISA was prepared for this from the beginning: branch and jump offsets have always counted in units of 2 bytes, and `jalr` clears bit 0 of its target. No branch or jump can produce an odd target, so with C no instruction can raise an instruction-address-misaligned exception at all. Return addresses, function pointers and the saved trap pc in `mepc` or `sepc` may end in hex 2, 6, A or E; bit 0 of `mepc` is always zero.

The program below makes the difference visible. It contains no compressed instructions, and its first instruction jumps 6 bytes ahead, to an address that is even but not a multiple of 4.

```asm id="jump2"
# jump2.S: a jump to an address that is a multiple of 2 but not of 4
        .text
        .globl _start
_start:
        j     target          # jal zero, target: 6 bytes ahead
        .2byte 0              # two bytes of padding, never executed
target:                       # _start + 6
        li    a0, 0           # exit status 0
        li    a7, 93          # system call 93: exit
        ecall
```

Built with `-march=rv64g`, so that the file really contains only 32-bit instructions, and run on QEMU's `rv64` CPU, which has C, and on the same CPU with C switched off:

```console id="jump2-run"
$ riscv64-linux-gnu-gcc -march=rv64g -static -nostdlib -o jump2 jump2.S
$ qemu-riscv64 -cpu rv64 ./jump2
$ echo $?
0
$ qemu-riscv64 -cpu rv64,c=false ./jump2 2>&1 | grep exception
qemu: unhandled CPU exception 0 - aborting
```

With C, the jump is legal and the program exits with status 0. Without C, the same bytes stop at the jump with exception 0, instruction address misaligned. QEMU's user mode turns some exceptions into the signals Linux would send (an illegal instruction becomes SIGILL), but it has no case for this one, so it prints the exception number and a register dump (cut off here by `grep`) and stops; on a real Linux system the kernel would send the process a SIGBUS signal. The binary is identical in both runs. Whether the jump is legal depends only on whether the hart implements C.

**Instructions that cross a boundary.** A 32-bit instruction at $4k + 2$ has one parcel in each of two aligned words, so it can straddle a cache line or a page. Fetching it may need two cache accesses, which is the hardware's problem, but a page boundary also concerns the operating system.

![Four instructions in a row: c.addi a0, 1 at 0x1ff8 (2 bytes), lw t0, 4(t1) at 0x1ffa (4 bytes), addi a0, a0, 100 at 0x1ffe (4 bytes) and c.li a0, 5 at 0x2002 (2 bytes). A dashed line marks the page boundary at 0x2000, between the two parcels of the addi. If the page at 0x2000 is not mapped, fetching the addi is an instruction page fault with sepc = 0x1ffe and stval = 0x2000, the part that is missing.](figures/stream.svg)

*Figure 4. A mixed stream in which the third instruction straddles a page boundary.*

In Figure 4 the `addi` starts at 0x1ffe, 2 bytes before the 4 KiB page boundary at 0x2000, so its second parcel lies on the next page. If the page at 0x2000 is not mapped, the second parcel cannot be fetched, and the hart takes an instruction page fault. The privileged specification fixes what the handler sees: `sepc` points to the beginning of the instruction, 0x1ffe, and if `stval` is written with a nonzero value, it holds 0x2000, the address of the part that faulted. The kernel maps the missing page and resumes at `sepc`, so the instruction is fetched again from its first byte. [Page faults](/riscv-satp-tlb-and-page-faults#page-faults) covers the handler side.

> [!DEEPER] Going deeper
>
> On some cores M-mode can switch C off at run time by clearing the C bit of `misa`. Doing so raises IALIGN to 32, which would strand a program whose next instruction sits at $4k + 2$, so the specification suppresses such a write: if the instruction after the write is not 4-byte aligned, `misa` keeps its old value. For the same reason, bit 1 of `mepc` and `sepc` is masked to 0 on reads while C is off, but stays writable.

<Quiz id="q5" />

<Quiz id="q6" />

## When an instruction must stay 4 bytes {#norvc}

The assembler compresses every instruction it can when the target includes C. Usually that is what you want, but some code depends on the exact size of each instruction.

- A vectored trap table has one 4-byte slot per interrupt cause, usually holding a jump. A compressed jump would shift every later entry by 2 bytes, so such tables are assembled without C, as in [the chapter on mtvec](/riscv-trap-entry-and-return#xtvec).
- Code that is rewritten while it may be running, such as a patchable call site, often relies on replacing one instruction with one aligned 32-bit store.
- A computed jump into a table of instructions, `base + 4 * i`, needs every entry to be 4 bytes.

The assembler directive `.option norvc`, one of the [directives](/riscv-assembly-to-executable#directives) of the chapter on executables, turns compression off from that point, and `.option rvc` turns it back on. `.option push` saves the current settings and `.option pop` restores them, which is the safer pattern used in `forms.S`, because the code after the block gets whatever setting it had before. Assembling a whole file with `-march=rv64g` has the same effect for that file. These directives only stop the assembler from choosing 16-bit encodings. The hardware still has IALIGN = 16, and 4-byte alignment of the table itself is the job of an alignment directive such as `.balign 4`.

**Padding.** When an alignment directive pads code, it fills the gap with no-ops. Without C the only no-op is the 4-byte `nop`, `0x00000013`, so only gaps that are a multiple of 4 can be filled. With C the 2-byte `c.nop`, `0x0001`, is available, and a 6-byte gap becomes one `nop` and one `c.nop`.

## How much smaller programs get {#density}

Code density matters in two places. In a microcontroller, program memory costs money, and smaller code may fit a cheaper chip. In any processor, smaller code means fewer bytes fetched and more of a program's hot code in the instruction cache.

The saving follows from simple arithmetic. If the instruction sequence is the same with and without C, and a fraction $f$ of the instructions have 16-bit forms, each of those saves 2 of its 4 bytes, so the code shrinks by

$$
\frac{2f}{4} = \frac{f}{2}.
$$

A function of 100 instructions, 60 of them compressible, takes $100 \times 4 = 400$ bytes without C and $60 \times 2 + 40 \times 4 = 280$ bytes with it, 30% less. The specification reports that typically 50% to 60% of the instructions in a program can be compressed, which by the same formula gives its quoted saving of 25% to 30%.

To measure it, the file `dens.c` defines five small functions of the kind found in any C library: a string length, an array sum, an insertion sort, a binary search and the Adler-32 checksum. Compiled at `-O2` with and without C, the two `.text` sections compare as follows.

> [!REALRUN] On a real machine
>
> GCC 15.2 and binutils 2.46 for riscv64 Linux:
>
> ```console id="density-run"
> $ riscv64-linux-gnu-gcc -O2 -march=rv64gc -c -o dens-c.o dens.c
> $ riscv64-linux-gnu-gcc -O2 -march=rv64g -c -o dens-g.o dens.c
> $ riscv64-linux-gnu-size -A dens-c.o dens-g.o | grep -E '^(dens|\.text )'
> dens-c.o  :
> .text                280      0
> dens-g.o  :
> .text                408      0
> ```
>
> Both builds contain 102 instructions, the same operations in the same order, so the rv64g build is $102 \times 4 = 408$ bytes, and the rv64gc build has $(408 - 280)/2 = 64$ compressed instructions. That is $f = 64/102 = 62.7\%$, and the saving is $128/408 = 31.4\%$, half of $f$ as the formula says. The plain `size` command without `-A` reports 400 and 528 bytes of "text", because it also counts the 120 bytes of `.eh_frame`, the unwinding tables, which C does not shrink; measured that way the saving looks like 24.2%.

The result is a property of the code, so a different compiler version or flag gives a different number, but the mechanism is always the one in the formula. Both builds behave identically. The driver `main.c` calls the five functions and prints what they return, and built with `-march=rv64gc` or with `-march=rv64g` it prints the same lines:

```text id="dens-out"
my_strlen = 10
sum       = 150
isort     = 1 2 3 5 8 9
find 8    = 4
adler32   = 390005814
```

<details><summary>Full program</summary>

```c title="dens.c"
/* dens.c: five small functions, built with and without the C extension */
#include <stddef.h>

size_t my_strlen(const char *s)
{
    const char *p = s;
    while (*p)
        p++;
    return (size_t)(p - s);
}

long sum(const long *a, long n)
{
    long s = 0;
    for (long i = 0; i < n; i++)
        s += a[i];
    return s;
}

void isort(int *a, int n)
{
    for (int i = 1; i < n; i++) {
        int x = a[i], j = i - 1;
        while (j >= 0 && a[j] > x) {
            a[j + 1] = a[j];
            j--;
        }
        a[j + 1] = x;
    }
}

int find(const int *a, int n, int key)
{
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == key)
            return mid;
        if (a[mid] < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

unsigned adler32(const unsigned char *p, size_t n)
{
    unsigned a = 1, b = 0;
    for (size_t i = 0; i < n; i++) {
        a = (a + p[i]) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}
```

```c title="main.c"
/* main.c: calls the five functions of dens.c and prints what they return */
#include <stddef.h>
#include <stdio.h>

size_t my_strlen(const char *s);
long sum(const long *a, long n);
void isort(int *a, int n);
int find(const int *a, int n, int key);
unsigned adler32(const unsigned char *p, size_t n);

int main(void)
{
    long v[] = {10, 20, 30, 40, 50};
    int a[] = {9, 3, 8, 1, 5, 2};
    const char *s = "compressed";

    isort(a, 6);
    printf("my_strlen = %zu\n", my_strlen(s));
    printf("sum       = %ld\n", sum(v, 5));
    printf("isort     = %d %d %d %d %d %d\n", a[0], a[1], a[2], a[3], a[4], a[5]);
    printf("find 8    = %d\n", find(a, 6, 8));
    printf("adler32   = %u\n", adler32((const unsigned char *)s, my_strlen(s)));
    return 0;
}
```

</details>

**What compresses badly.** Code shrinks less when it uses registers outside `x8` to `x15` in the restricted formats, large immediates and offsets, three-register arithmetic, branches that compare two registers, or floating-point arithmetic, which has no 16-bit forms at all (only the floating-point loads and stores do). Loops over small integer arrays, with their prologues, epilogues and stack accesses, compress well.

> [!REALRUN] On a real machine
>
> The array sum from `dens.c`, disassembled from both builds (rv64gc first, then rv64g):
>
> ```console id="sum-dis"
> $ riscv64-linux-gnu-objdump -d --disassemble=sum dens-c.o | grep '^ '
>   1a:	00b05c63          	blez	a1,32 <.L10>
>   1e:	058e                	slli	a1,a1,0x3
>   20:	87aa                	mv	a5,a0
>   22:	95aa                	add	a1,a1,a0
>   24:	4501                	li	a0,0
>   26:	6398                	ld	a4,0(a5)
>   28:	07a1                	addi	a5,a5,8
>   2a:	953a                	add	a0,a0,a4
>   2c:	feb79de3          	bne	a5,a1,26 <.L9>
>   30:	8082                	ret
>   32:	4501                	li	a0,0
>   34:	8082                	ret
> $ riscv64-linux-gnu-objdump -d --disassemble=sum dens-g.o | grep '^ '
>   28:	02b05463          	blez	a1,50 <.L10>
>   2c:	00359593          	slli	a1,a1,0x3
>   30:	00050793          	mv	a5,a0
>   34:	00b505b3          	add	a1,a0,a1
>   38:	00000513          	li	a0,0
>   3c:	0007b703          	ld	a4,0(a5)
>   40:	00878793          	addi	a5,a5,8
>   44:	00e50533          	add	a0,a0,a4
>   48:	feb79ae3          	bne	a5,a1,3c <.L9>
>   4c:	00008067          	ret
>   50:	00000513          	li	a0,0
>   54:	00008067          	ret
> ```
>
> Ten of the twelve instructions compress, so the function takes 28 bytes instead of 48. The two that stay are the branches: `blez` compares with zero but is a `bge`, and `bne a5, a1` compares two registers. `ret` is `c.jr ra`. The compiler also wrote the address computation as `add a1,a1,a0` in the rv64gc build and as `add a1,a0,a1` in the rv64g build: it made the destination the first source so that `c.add` could be used.

**Fewer bytes, fewer misses.** The specification cites measurements in which RVC fetches 25% to 30% fewer instruction bits, which reduces instruction-cache misses by 20% to 25%, roughly the effect of doubling the instruction cache. The price is paid in the fetch unit: it must find instruction boundaries, and a 32-bit instruction may straddle a cache line, as Figure 4 showed.

<Quiz id="q7" />

## Beyond C: the Zc extensions {#zc}

The specification now names the parts of C separately, so that small cores can choose. **Zca** is C without the floating-point loads and stores, **Zcf** holds `c.flw`, `c.flwsp`, `c.fsw` and `c.fswsp` and exists only on RV32, and **Zcd** holds `c.fld`, `c.fldsp`, `c.fsd` and `c.fsdsp`. C is the same as Zca, plus Zcf on RV32 with F, plus Zcd with D, so `rv64gc` names exactly what it always did.

Three further extensions add 16-bit instructions that C never had. **Zcb** adds simple ones that suit any core: byte and halfword loads and stores, zero and sign extension, `c.not` and `c.mul`. **Zcmp** and **Zcmt** are meant for microcontrollers. They take over the encodings of the compressed double-precision loads and stores, so a core cannot have both Zcd and either of them.

> [!DEEPER] Going deeper
>
> - **Zcb** puts its byte and halfword loads and stores (`c.lbu`, `c.lh`, `c.lhu`, `c.sb` and the matching halfword store) in the reserved quadrant-0 slot of Figure 3 and its one-register operations (`c.zext.b`, `c.sext.b`, `c.zext.h`, `c.sext.h`, `c.zext.w`, `c.not`) and `c.mul` in free corners of the arithmetic group. Some of them exist only with another extension: `c.mul` needs M (or [Zmmul](/riscv-multiply-and-divide#why-extension)), `c.sext.b` needs Zbb.
> - **Zcmp** has `cm.push`, `cm.pop`, `cm.popret` and `cm.popretz`, which save or restore `ra` and a list of `s` registers and adjust `sp` in one 16-bit instruction, plus `cm.mva01s` and `cm.mvsa01`, which move two registers at once. These break the one-to-one rule on purpose: one instruction does many loads or stores. The original C design left out load-multiple and store-multiple because a page fault in the middle needs a way to restart the instruction and because the compiler would have to arrange registers for it; it suggested calling shared save and restore routines instead, which GCC does with `-msave-restore`.
> - **Zcmt** has `cm.jt` and `cm.jalt`, which jump or call through a table of addresses held in memory, so that a frequently called function costs 2 bytes per call site.
> - **Zce** is a bundle for microcontrollers. Without F it means Zca, Zcb, Zcmp and Zcmt (on RV64 always these four), so an RV32IMC core of this kind is described as RV32IM_Zce.

<Quiz id="q8" />

## A last exercise: a prologue by hand {#exercise}

Write a prologue in 32-bit instructions that allocates 48 bytes of stack and saves `ra`, `s0`, `s1` and `s2`, then decide which instructions compress and count the bytes of both versions.

> [!SOLUTION] Show solution
>
> 1. The 32-bit version is five instructions, $5 \times 4 = 20$ bytes:
>
>    `addi sp, sp, -48`, `sd ra, 40(sp)`, `sd s0, 32(sp)`, `sd s1, 24(sp)`, `sd s2, 16(sp)`.
>
> 2. $-48$ is a nonzero multiple of 16 between $-512$ and $496$, so the first instruction is `c.addi16sp`.
> 3. The stores are relative to `sp` with offsets that are multiples of 8 below 504, so they are `c.sdsp`. `c.sdsp` has a 5-bit source field, so `s2` (`x18`) fits as well as `s0` and `s1`.
> 4. All five compress: $5 \times 2 = 10$ bytes, half of the 20.

The next chapter, [CSRs, fence.i and the extension landscape](/riscv-csrs-fence-i-and-the-extension-landscape), covers the control and status registers and the instruction that makes newly written code visible to instruction fetch, and it explains [how names such as `rv64gc` and `rv32im_zce` are put together](/riscv-csrs-fence-i-and-the-extension-landscape#isa-strings).

## Sources {#sources}

- The RISC-V Instruction Set Manual, Volume I: Unprivileged Architecture, version 20250508: the chapters on the base instruction-length encoding, the "C" extension for compressed instructions (version 2.0) and the "Zc*" extensions for code size reduction.
- The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, version 20250508: `misa`, `mepc`, `mcause` and `mtval`.
