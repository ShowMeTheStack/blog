---
title: "From Transistors to Turing Machines"
slug: "from-transistors-to-turing-machines"
date: "2026-12-24"
updated: "2026-12-24"
description: "How transistors become gates, how loops and a clock give memory, how a stored-program computer runs, and how Turing's bare machine defines computation, sets its limits with the halting problem, and leads to the claim about speed that quantum computers put in doubt."
tags: [quantum-computing, transistors, cmos, flip-flops, stored-program-computer, turing-machines, church-turing-thesis, halting-problem]
series: "quantum-computing"
series_order: 2
teaches: [qc-transistor-switch, qc-cmos-logic, qc-latches-and-flip-flops, qc-synchronous-logic, qc-stored-program-computer, qc-fetch-decode-execute, qc-turing-machine, qc-universal-turing-machine, qc-church-turing-thesis, qc-halting-problem, qc-diagonal-argument, qc-extended-church-turing-thesis]
mentions: [qc-nand-universality, qc-ripple-carry-adder, qc-tunnelling-leakage, qc-dram, qc-probabilistic-turing-machine, qc-p-equals-bpp, qc-shors-algorithm]
prerequisites: [information-is-physical]
merged_from: []
---

The [previous chapter](/information-is-physical) turned bits into voltages and showed that NAND gates alone can build any circuit, an adder included. A sheet of logic gates is still a long way from a laptop that runs whatever program you hand it, and this chapter covers that distance in four steps. It builds gates out of transistors, adds memory and a clock, wires the parts into a small computer that keeps its program in memory, and then strips that computer down to the abstract machine Alan Turing described. The abstract machine lets us ask what computers can do in principle, and the answer includes a question that no computer can settle. The last section states a claim about speed that quantum computers call into doubt, which is the reason this series exists.

**Prerequisites:** bits as voltages, logic gates, NAND universality and the ripple-carry adder from [Information is physical](/information-is-physical).

The Python programs in this chapter are small models written for learning; real chips and processors are designed and checked with tested simulation tools.

## The transistor as a switch {#transistor-switch}

A logic gate is a rule on voltages. A high voltage stands for 1 and a low one for 0, and a NAND gate, for example, drives its output low exactly when both inputs are high. Building such a rule takes a component whose current, between two of its wires, is switched on or off by the voltage on a third. That component is the transistor. Nearly every chip made today uses one family of transistors, the MOSFETs, a name that abbreviates metal-oxide-semiconductor field-effect transistor.

A MOSFET has three terminals, called the **source**, the **drain** and the **gate**. The gate voltage $V_G$ produces an electric field, and the field decides whether a thin conducting path, the channel, forms in the silicon from source to drain. In an **n-type** transistor a high $V_G$ creates the channel, current flows, and the switch is closed; a low $V_G$ leaves no channel, and the switch is open. A **p-type** transistor behaves the other way round and conducts when its gate is low. Why an electric field can create a channel in silicon is a question of semiconductor physics. The rest of the chapter needs only the switch behaviour, since every logic gate below is a few of these switches wired together.

> [!WARNING]
> The word *gate* now has two meanings. The gate of a transistor is one of its three terminals, while a logic gate such as NAND is a whole circuit made of transistors. The context tells you which one is meant.

**Leakage.** An open switch should pass no current at all, yet an "off" transistor always leaks a little. Some electrons cross the thin insulating layer above the channel, and the short gap between source and drain, by quantum tunnelling: they pass through an energy barrier that classical physics says they cannot cross. Thinner barriers leak more, so leakage grows as transistors shrink, and chip designers have to budget power and heat for it. Quantum mechanics is therefore already at work inside every laptop, though only as a nuisance. A later chapter, on the Schrödinger equation, shows where tunnelling comes from.

**The CMOS inverter.** One transistor of each kind makes an inverter, the NOT gate. The p-type sits between the supply voltage $V_{DD}$, which is high, and the output. The n-type sits between the output and ground, which is low. The input wire drives both gates. When the input is 1, the n-type conducts and the p-type is open, so the output is connected to ground and reads 0. When the input is 0, the p-type conducts and the n-type is open, so the output is connected to the supply and reads 1. Pairing the two kinds like this is called **CMOS**, for complementary MOS.

![Two panels. Panel (a) is a grid of four switches: an n-type transistor is open with its gate low and closed with its gate high, and a p-type transistor is closed with its gate low and open with its gate high. Panel (b) is a CMOS inverter, the NOT gate: a p-type transistor between the supply rail and the output, an n-type transistor between the output and ground, and the input wired to both gates. A high input closes the n-type and pulls the output low; a low input closes the p-type and pulls the output high.](figures/transistor-switches.svg)

*Figure 1. Transistors as voltage-controlled switches, and the CMOS inverter built from one of each kind.*

In either steady state exactly one of the two transistors conducts, so current never runs straight from the supply into ground, and the inverter draws almost no current while it holds its output. Current flows when the output changes: the charge on the output wire has to be filled or drained, and for a brief moment during the change both transistors are partly on. A CMOS circuit therefore uses power essentially only when it switches, which is why CMOS became the standard way to build digital logic.

**NAND from four transistors.** A NAND gate's output must be 0 only when both inputs are 1. Two n-types placed in series between the output and ground form a path that conducts only when both are on, that is, only when $A = 1$ and $B = 1$. Two p-types placed in parallel between the supply and the output form a path that conducts when either one is on, that is, when $A = 0$ or $B = 0$. For each input pattern exactly one of the two paths conducts, and the output is $\overline{A \cdot B}$. The gate uses 4 transistors, and no two-input gate built in this complementary style uses fewer. Because NAND is universal, copies of this one 4-transistor cell are enough to build any circuit at all, including every processor in the rest of this chapter.

![A NAND gate. The supply rail feeds two p-type transistors side by side, driven by A and by B, which join at the output. From the output two n-type transistors, driven by A and by B, run in series down to ground. A truth table beside it shows that the output is low only when both inputs are high.](figures/nand-cmos.svg)

*Figure 2. A CMOS NAND gate: a parallel pull-up to the supply and a series pull-down to ground.*

The program models each transistor as a switch and each network as switches in series or in parallel. For every input it checks that exactly one network conducts and that the result is the intended logic, and it counts the transistors.

```python title="cmos.py"
# Switch-level model of CMOS gates: every transistor is a switch set by its gate voltage.
def conducts(net, x):    # net is ("n"|"p", input) or ("series"|"parallel", net, net)
    if net[0] == "n":
        return x[net[1]] == 1                  # n-type: closed when its gate is high
    if net[0] == "p":
        return x[net[1]] == 0                  # p-type: closed when its gate is low
    parts = [conducts(sub, x) for sub in net[1:]]
    return all(parts) if net[0] == "series" else any(parts)

def size(net):               # number of transistors in a network
    return 1 if net[0] in ("n", "p") else sum(size(sub) for sub in net[1:])

GATES = {  # name: inputs, pull-up network (to supply), pull-down network (to ground), logic
    "NOT": ("a", ("p", "a"), ("n", "a"), lambda x: 1 - x["a"]),
    "NAND": ("ab", ("parallel", ("p", "a"), ("p", "b")),
             ("series", ("n", "a"), ("n", "b")), lambda x: 1 - (x["a"] & x["b"])),
}
for name, (ins, up, down, logic) in GATES.items():
    rows = []
    for k in range(2 ** len(ins)):
        x = {v: (k >> (len(ins) - 1 - i)) & 1 for i, v in enumerate(ins)}
        u, d = conducts(up, x), conducts(down, x)
        assert u != d and int(u) == logic(x)   # one path conducts, and it gives the right bit
        rows.append("".join(str(x[v]) for v in ins) + "->" + str(int(u)))
    print(f"{name:4} {size(up) + size(down)} transistors:", "  ".join(rows))
```

```text id="cmos-out"
NOT  2 transistors: 0->1  1->0
NAND 4 transistors: 00->1  01->1  10->1  11->0
```

The assertion `u != d` is the CMOS rule in one line. If both networks conducted, the supply would be shorted to ground; if neither did, the output would float at no defined voltage.

<Quiz id="q1" />

## Memory and the clock {#memory-and-clock}

Every circuit so far is **combinational**: signals flow from inputs to outputs without loops, and the output depends only on the present input. Such a circuit cannot remember anything. Take the inputs away and the outputs go with them. A computer has to hold numbers while it works on them, and holding a value needs a loop in the wiring.

**A latch.** Connect two inverters in a ring, each output feeding the other inverter's input, and call the two outputs $Q$ and $\overline{Q}$. If $Q = 1$, the second inverter makes $\overline{Q} = 0$, and the first inverter, seeing 0, keeps $Q$ at 1. The mirror state $Q = 0$, $\overline{Q} = 1$ is just as self-consistent. The other two combinations contradict themselves, because with $Q = \overline{Q} = 1$ the first inverter would drive $Q$ to 0. The ring therefore has exactly two stable states, and it stays in whichever one it is put. This is a **latch**, and it stores one bit for as long as the power stays on.

A bare ring has no input for choosing its state. A few extra logic gates add one. The resulting circuit, the **D flip-flop**, takes two inputs, the data $D$ and the clock, and drives one output $Q$. At each **rising edge** of the clock, the moment the clock goes from 0 to 1, the flip-flop copies $D$ into $Q$, and it holds that value until the next rising edge, whatever $D$ does in between. Put $n$ flip-flops side by side on a shared clock and you have an $n$-bit **register**.

Random-access memory (RAM) arranges cells in a grid, and a decoder turns a row's number, its **address**, into a signal that selects that row for reading or writing. The fast memory inside a processor uses latch-type cells of several transistors each. Main memory keeps each bit as a small electric charge in a capacitor, reached through one transistor, which costs far less per bit; its rows are selected by address in the same way.

**Why a clock.** Loops bring a timing problem. In a circuit with feedback a signal can run round the loop and change the very inputs that produced it, so "the output" means nothing until everything stops changing. Synchronous design fixes this with a **clock**, a square wave that ticks at a fixed rate. Registers change only at the clock's rising edges. Between edges, the combinational logic between registers settles to its new values, and the next edge captures them. The clock period must therefore be longer than the slowest combinational path. A 3 GHz clock ticks $3 \times 10^9$ times per second, so its period is

$$
T = \frac{1}{3 \times 10^{9}\ \text{s}^{-1}} \approx 0.333\ \text{ns},
$$

and every path from one register to the next must settle in a third of a nanosecond. With a shorter period a register would capture a value still in transit, such as a sum whose carries have not finished rippling.

![Two panels. Panel (a): two inverters in a ring, the upper one's output Q feeding the lower one, whose output not-Q feeds back; it is stable with Q high and not-Q low, or the other way round. Panel (b): three waveforms over twelve time slots for the clock, the data input D and the output Q, with dashed lines at the three rising clock edges. Q changes only at the dashed lines, where it takes the value D has there.](figures/clock.svg)

*Figure 3. A latch from two inverters, and a D flip-flop that samples D only at rising clock edges.*

The program finds the stable states of the ring by trying all four pairs, then drives a flip-flop with the waveforms of Figure 3.

<details><summary>Full program: the latch and the flip-flop</summary>

```python title="latch.py"
# Two inverters in a ring, then a D flip-flop driven by a clock.
def NOT(v):
    return 1 - v

# A state (Q, notQ) of the ring is stable when each inverter's output agrees with its input.
stable = [(q, nq) for q in (0, 1) for nq in (0, 1) if NOT(q) == nq and NOT(nq) == q]
print("stable states (Q, notQ):", stable)

# D flip-flop: Q copies D at a rising clock edge (clock 0 -> 1) and holds it otherwise.
clock = [0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0]
d     = [1, 1, 0, 0, 0, 0, 1, 1, 0, 1, 0, 0]
q, before, trace = 0, 0, []
for c, dv in zip(clock, d):
    if before == 0 and c == 1:
        q = dv                                  # capture at the edge
    trace.append(q)
    before = c
print("clock:", *clock)
print("D:    ", *d)
print("Q:    ", *trace)
```

```text id="latch-out"
stable states (Q, notQ): [(0, 1), (1, 0)]
clock: 0 1 1 0 0 1 1 0 0 1 1 0
D:     1 1 0 0 0 0 1 1 0 1 0 0
Q:     0 1 1 1 1 0 0 0 0 1 1 1
```

</details>

In the third slot $D$ drops to 0 but $Q$ stays at 1, because no edge has arrived. Between edges the flip-flop ignores its input completely.

Virtually every digital system is built this way, as registers separated by combinational logic, all driven by one clock. The **state** of such a machine is whatever its registers hold at a given moment. At every tick the logic, which never changes, computes the next state from the current one. A computation is then a sequence of states, each made from the one before by the same rule. That picture comes back with the Turing machine below, and again, with amplitudes in place of bits, in quantum circuits.

<Quiz id="q2" />

## The stored-program computer {#stored-program}

We now have logic gates that compute, registers that remember and a clock that keeps them in step. What turns these parts into a general-purpose computer is a decision about where the program lives. In a **stored-program** computer the instructions are bit patterns kept in the same memory as the data. The idea is usually credited to John von Neumann's report on the EDVAC computer, written in 1945, and so it is also called the von Neumann architecture, although several people, Turing among them, arrived at it independently.

A **control unit** runs one loop for as long as the machine is on. It *fetches* the word at the address held in the **program counter** (PC), *decodes* it into an operation and an operand, and *executes* it by steering data among the memory, the adder and the registers. This is the **fetch-decode-execute cycle**.

**A toy machine.** Our machine has 16 memory cells with addresses 0 to 15, each holding 8 bits, and one working register, the **accumulator** $A$. The PC holds the address of the next instruction. An instruction fills one cell: the upper 4 bits are the **opcode**, which names the operation, and the lower 4 bits are an address $x$. There are 8 instructions.

| Opcode | Instruction | Effect |
|---|---|---|
| `0000` | LOAD $x$ | $A \gets \mathrm{mem}[x]$ |
| `0001` | STORE $x$ | $\mathrm{mem}[x] \gets A$ |
| `0010` | ADD $x$ | $A \gets A + \mathrm{mem}[x]$ |
| `0011` | SUB $x$ | $A \gets A - \mathrm{mem}[x]$ |
| `0100` | JUMP $x$ | $\mathit{PC} \gets x$ |
| `0101` | JZ $x$ | if $A = 0$, then $\mathit{PC} \gets x$ |
| `0110` | JNZ $x$ | if $A \ne 0$, then $\mathit{PC} \gets x$ |
| `0111` | HALT | stop |

After each instruction the PC goes up by 1, unless a jump is taken, in which case $x$ replaces it. Arithmetic is on 8 bits, so results wrap around modulo 256.

Every instruction is an ordinary circuit. ADD sends $A$ and $\mathrm{mem}[x]$ through the ripple-carry adder of the previous chapter and opens the path from the adder's output back into $A$. JZ needs to know whether $A$ is zero, so the hardware ORs all eight bits of $A$ together and inverts the result, giving a signal that is 1 exactly when every bit is 0. The opcode goes to a decoder made of AND gates, one per opcode, each of which outputs 1 only for its own bit pattern. Those control lines set the multiplexers that decide which value reaches which register. A real processor has many registers, hundreds of instructions, 64-bit words and many tricks for running faster, but it runs the same loop.

**A program: $1 + 2 + \dots + n$.** Put $n$ in cell 13, the running sum $S$ in cell 14 (it starts at 0) and the constant 1 in cell 15. The program in cells 0 to 7 adds $n$ to $S$, lowers $n$ by one, and repeats until $n$ reaches 0.

| Cell | Code | Bits | Meaning |
|---|---|---|---|
| 0 | LOAD 14 | `00001110` | $A \gets S$ |
| 1 | ADD 13 | `00101101` | $A \gets S + n$ |
| 2 | STORE 14 | `00011110` | $S \gets A$ |
| 3 | LOAD 13 | `00001101` | $A \gets n$ |
| 4 | SUB 15 | `00111111` | $A \gets n - 1$ |
| 5 | STORE 13 | `00011101` | $n \gets A$ |
| 6 | JNZ 0 | `01100000` | loop if $n \ne 0$ |
| 7 | HALT | `01110000` | stop |

Trace it by hand with $n = 3$. The first pass makes $S = 3$ and $n = 2$, and JNZ sends the PC back to cell 0. The second pass makes $S = 5$ and $n = 1$. The third makes $S = 6$ and $n = 0$, so JNZ falls through to cell 7 and the machine halts. Each pass runs the 7 instructions in cells 0 to 6, so the machine executes $3 \times 7 + 1 = 22$ instructions in all and leaves $S = 6 = 3 \cdot 4 / 2$. Cells 8 to 12 stay unused. Program and data share the same 16 cells, so the layout has to keep them apart.

The program builds the memory from the instruction names, runs the cycle, and then runs it again after flipping one bit.

```python title="toy.py"
# A toy stored-program computer: 16 cells of 8 bits, an accumulator A and a program counter PC.
OPS = ["LOAD", "STORE", "ADD", "SUB", "JUMP", "JZ", "JNZ", "HALT"]   # opcodes 0000 to 0111

def run(mem):
    a, pc, count = 0, 0, 0
    while True:
        op, x = OPS[mem[pc] >> 4], mem[pc] & 0b1111    # fetch and decode
        pc, count = (pc + 1) % 16, count + 1            # PC moves on unless a jump is taken
        if op == "LOAD": a = mem[x]
        elif op == "STORE": mem[x] = a
        elif op == "ADD": a = (a + mem[x]) % 256        # 8-bit arithmetic wraps around
        elif op == "SUB": a = (a - mem[x]) % 256
        elif op == "JUMP" or (op == "JZ" and a == 0) or (op == "JNZ" and a != 0): pc = x
        elif op == "HALT": return count
        if op == "JNZ": print(f"  after a pass: S = {mem[14]}, n = {mem[13]}")

code = ["LOAD 14", "ADD 13", "STORE 14", "LOAD 13", "SUB 15", "STORE 13", "JNZ 0", "HALT 0"]
for flip in (False, True):
    mem = [OPS.index(op) << 4 | int(x) for op, x in (c.split() for c in code)] + [0] * 8
    mem[13], mem[14], mem[15] = 3, 0, 1                 # n = 3, S = 0, the constant 1
    if flip:
        mem[1] ^= 0b00010000                            # one bit: ADD 13 becomes SUB 13
    print("cells 0-7:", " ".join(f"{w:08b}" for w in mem[:8]))
    steps = run(mem)
    print(f"S = {mem[14]} after {steps} instructions")
```

```text id="toy-out"
cells 0-7: 00001110 00101101 00011110 00001101 00111111 00011101 01100000 01110000
  after a pass: S = 3, n = 2
  after a pass: S = 5, n = 1
  after a pass: S = 6, n = 0
S = 6 after 22 instructions
cells 0-7: 00001110 00111101 00011110 00001101 00111111 00011101 01100000 01110000
  after a pass: S = 253, n = 2
  after a pass: S = 251, n = 1
  after a pass: S = 250, n = 0
S = 250 after 22 instructions
```

**The program is data.** Nothing in memory marks a cell as an instruction. The bits in cell 0, `00001110`, are also the number 14, and an instruction LOAD 0 would put 14 into $A$. The machine treats a cell as an instruction only because the PC points at it. Flipping the lowest bit of the opcode in cell 1 turns ADD 13 into SUB 13, and the same hardware now computes $0 - 3 - 2 - 1 = -6$, which on 8 bits is $256 - 6 = 250$. Changing the numbers in the program cells changes what the machine computes, without touching a single wire.

> [!WARNING]
> It is tempting to say the computer "understands" ADD. It does not. The pattern `0010` in the upper four bits makes the decoder raise one control line, which opens the multiplexer path from the adder to the accumulator. The meaning is a convention of the designers. A quantum computer is no different: it applies fixed physical operations, and people arrange them so that the result is useful.

<Quiz id="q3" />

## The Turing machine {#turing-machine}

In 1936, about a decade before the first electronic computers ran, Turing asked what the smallest set of parts is that can still carry out any calculation a person could do by following rules. His answer has four parts.

> [!DEFINITION] Turing machine
> - A **tape** of cells, unbounded in both directions, each holding one symbol from a finite alphabet, here $\{0, 1, \sqcup\}$, where $\sqcup$ is the blank.
> - A **head** that sits on one cell, reads its symbol, writes a symbol there, and moves one cell left (L) or right (R).
> - A finite set of **states**, one of them the start state and some of them halting states.
> - A **transition table**: for each pair (state, symbol read), the symbol to write, the move, and the next state.
>
> In each step the machine looks up its current state and the symbol under the head, writes, moves and changes state. It stops when it enters a halting state.

Each part has a counterpart in the computer of the previous section. The tape corresponds to memory and the head to the processor reaching into it. The state does the job of the program counter, since it records how far through the procedure the machine has got, and the transition table plays the program. Adders, registers and clocks are all missing; even arithmetic has to be done by reading and rewriting symbols.

**Adding 1 in binary.** The head starts on the last digit, the least significant bit, in state $q_0$. Adding 1 there turns each 1 into 0 and passes a carry to the left. The first 0, or the blank past the leftmost digit, becomes 1 and absorbs the carry, and the machine switches to $q_1$. In $q_1$ it walks left to the blank before the number, steps back right onto the first digit and halts.

![A tape holding the binary number eleven between blank cells, with dots at both ends. The head arrow sits under its last digit, labelled "head, state q0". Below is the six-row transition table with columns state, read, write, move and next, the same rules as in the text.](figures/tm-increment.svg)

*Figure 4. The increment machine at its start on the input 1011, with its six-row table.*

Trace the input 1011, which is eleven, with the head on the last digit.

1. In $q_0$ the head reads 1, writes 0 and moves left. The tape reads 1010.
2. In $q_0$ it reads 1 again, writes 0 and moves left: 1000.
3. In $q_0$ it reads 0, writes 1, moves left and enters $q_1$: 1100.
4. In $q_1$ it reads the leading 1, leaves it and moves left onto the blank.
5. In $q_1$ it reads the blank, moves right onto the leading 1 and halts.

The tape holds 1100, which is twelve. With the input 111 the carry runs past the leftmost digit, the third row of the table turns the blank into a 1, and the result is 1000. The program runs the table and prints the tape after each step, with the head's cell in brackets.

```python title="tm.py"
# A Turing machine: a tape, a head, a state and a table. This table adds 1 to a binary number.
B = "_"                                           # the blank symbol
INCREMENT = {  # (state, symbol read) -> (symbol to write, move, next state)
    ("q0", "1"): ("0", -1, "q0"),                 # 1 plus the carry is 0; the carry moves left
    ("q0", "0"): ("1", -1, "q1"),                 # the carry stops here
    ("q0", B): ("1", -1, "q1"),                   # the carry ran past the leftmost digit
    ("q1", "0"): ("0", -1, "q1"), ("q1", "1"): ("1", -1, "q1"),   # walk left to the start
    ("q1", B): (B, +1, "halt"),                   # step back onto the first digit and stop
}
def run(table, digits, head, limit=10_000, show=False):
    tape, state, steps = dict(enumerate(digits)), "q0", 0   # cells not in the dict are blank
    while True:
        if show:                                  # the head's cell is shown in brackets
            row = "".join(f"[{tape.get(i, B)}]" if i == head else tape.get(i, B)
                          for i in range(-2, len(digits) + 1))
            print(f"step {steps}: {row}  {state}")
        if state == "halt" or steps == limit:
            used = "".join(tape.get(i, B) for i in range(min(tape), max(tape) + 1))
            return state, steps, used.strip(B)
        write, move, state = table[(state, tape.get(head, B))]
        tape[head], head, steps = write, head + move, steps + 1

if __name__ == "__main__":
    state, steps, result = run(INCREMENT, "1011", head=3, show=True)
    print(f"1011 + 1 = {result}, that is {int('1011', 2)} + 1 = {int(result, 2)}")
```

```text id="tm-out"
step 0: __101[1]_  q0
step 1: __10[1]0_  q0
step 2: __1[0]00_  q0
step 3: __[1]100_  q1
step 4: _[_]1100_  q1
step 5: __[1]100_  halt
1011 + 1 = 1100, that is 11 + 1 = 12
```

**One machine that runs them all.** A transition table is a finite list, every row a handful of symbols, so the table can be copied onto a tape like any other data. Turing used this to build a **universal machine** $U$. Given the table of any machine $M$ followed by an input $x$, $U$ simulates $M$ on $x$ step by step: it finds the row that matches $M$'s current state and symbol, carries out the write and the move on its copy of $M$'s tape, and records $M$'s new state. $U$ is a stored-program computer reduced to its essentials: the table on its tape is a program held in memory. The toy machine above and your laptop are approximations of $U$, and they fall short only in having finite memory where the tape has no end.

Nobody writes real software for Turing machines, and the tedium of doing so does not matter. The model is simple enough to prove theorems about, yet powerful enough to capture everything we call computation.

**Exercise.** Write a table for a machine that subtracts 1 from a binary number of at least 1, with the head starting on the last digit in state $q_0$, and trace it on 1100.

> [!SOLUTION] Show solution
>
> 1. Subtracting 1 at the last digit turns each 0 into 1 and passes a borrow to the left, so $(q_0, 0) \to (1, L, q_0)$.
> 2. The first 1 absorbs the borrow and becomes 0: $(q_0, 1) \to (0, L, q_1)$.
> 3. The walk home is the same as before: $(q_1, 0) \to (0, L, q_1)$, $(q_1, 1) \to (1, L, q_1)$ and $(q_1, \sqcup) \to (\sqcup, R, \text{halt})$.
> 4. On 1100 the first two steps turn the two final zeros into ones (1101, then 1111), the third turns the second digit into 0 and enters $q_1$ (1011), the fourth moves left onto the blank, and the fifth steps back and halts. The result is 1011, so twelve minus one is eleven, in 5 steps.
> 5. On 1000 the result is 0111, with a leading 0 left on the tape. On an input of zeros only, the borrow reaches the blank in state $q_0$, where the table has no row, so the machine stops without ever reaching the halting state. That is the right behaviour, since zero has no predecessor among the natural numbers.

<Quiz id="q4" />

## The Church-Turing thesis {#church-turing}

In 1936 three different answers appeared to the question of what "computable" should mean. Turing proposed his machines. Alonzo Church proposed the lambda calculus, in which every computation is built from defining functions and applying them. Stephen Kleene, building on work of Kurt Gödel, developed the general recursive functions, which start from a few simple functions on whole numbers and grow by composition and recursion. The three look nothing alike. Yet each can simulate the other two, so all three compute exactly the same functions. Every sensible model suggested later, programming languages among them, has turned out to compute that same class.

> [!DEFINITION] Church-Turing thesis
> If a step-by-step mechanical method can compute a function, then some Turing machine computes that function too.

It is called a thesis and not a theorem because "mechanical method" is an informal idea, a procedure a clerk could follow without insight, and no proof can connect an informal idea to a formal one. What supports it is evidence: for close to a century every proposed model of computation has turned out to be equivalent to the Turing machine or weaker.

Quantum computers do not threaten the thesis. A Turing machine can compute anything a quantum computer computes by writing down every amplitude of the quantum state (the $2^n$ numbers, one per bit pattern, that describe $n$ qubits, which a later chapter defines) and updating all of them one operation at a time, which is exactly what the NumPy simulators later in this series do. The price is size. A state of $n$ qubits has $2^n$ amplitudes, so 30 qubits need $2^{30} \approx 1.07 \times 10^9$ complex numbers. At 16 bytes each that is 16 GiB, and 50 qubits would need 16 PiB. The simulation is huge, but it is possible, and the thesis concerns only what can be computed at all. What quantum computers do threaten is a stronger claim about efficiency, which the last section takes up.

<Quiz id="q5" />

## Something no computer can do {#halting}

The thesis says which functions machines can compute. Some questions with perfectly clear yes-or-no answers turn out to have no machine that computes those answers. The most famous is the **halting problem**. Take an arbitrary machine $M$ and an input $x$, both written out as strings of symbols; will $M$, started on $x$, stop after finitely many steps?

Many cases are easy. The increment machine halts on every input. A machine whose only rule is "move right and stay in the same state" never halts. The halting problem asks for something much bigger, one procedure that answers correctly for every machine and every input.

> [!THEOREM] The halting problem is undecidable
> No Turing machine $H$ takes the description of any machine $M$ and any input $x$, always halts, and answers yes exactly when $M$ halts on $x$.

> [!PROOF]
> Suppose such an $H$ exists. A machine's description is a string of symbols, so it can be given to a machine as input, including to the machine it describes. Build a new machine $D$ that, on input $M$, runs $H(M, M)$ and then does the opposite of the answer: if $H$ says yes, $D$ loops forever, and if $H$ says no, $D$ halts. Now feed $D$ its own description.
>
> - Suppose $D$ halts when given $D$. Then $H(D, D)$ answered yes, which makes $D$ loop forever, against the supposition.
> - Suppose $D$ runs forever when given $D$. Then $H(D, D)$ answered no, which makes $D$ halt, again against the supposition.
>
> Both cases are impossible, so $H$ cannot exist.

Combined with the Church-Turing thesis, the theorem says that no mechanical procedure of any kind decides halting.

The argument is called **diagonal**. List every machine as a row of a table and every machine description as a column, and fill each entry with whether that row's machine halts on that column's input. $D$ is built to disagree with the diagonal: on input $M_i$ it does the opposite of what $M_i$ does on $M_i$. So $D$ differs from every row in at least one entry and cannot be any machine in the list, yet if $H$ existed, $D$ would be a machine. The same trick runs through two older results, which the box below describes, and all of these limits were found before the first electronic computer was switched on.

![A square table whose rows are four machines and whose columns are their descriptions used as inputs, with entries halts or loops. The diagonal entries are shaded. Below a dashed line, the row for D holds the opposite of each diagonal entry.](figures/diagonal.svg)

*Figure 5. The diagonal argument. Whatever the table says, D disagrees with machine i on input i.*

> [!DEEPER] Going deeper: Cantor and Gödel
>
> Georg Cantor used the diagonal trick to show that there are more real numbers than whole numbers. Suppose the reals between 0 and 1 could be listed as $r_1, r_2, \dots$, each written as an infinite decimal. Build a new number whose $i$-th digit differs from the $i$-th digit of $r_i$ (and avoids 0 and 9, so that no number has two decimal forms). It differs from every $r_i$, so the list was incomplete after all. Kurt Gödel used a version of the trick in 1931 to prove that any consistent system of axioms that can be listed mechanically and contains ordinary arithmetic leaves some true statement about whole numbers unprovable. His sentence says, in effect, "this statement has no proof in the system", which plays the part of $D$ running on its own description.

**What a timeout does.** An operating system that marks a program "not responding" is not deciding the halting problem. It reports that the program has not finished yet and makes a guess, which can be wrong in either direction. The program below gives a judge a fixed budget of steps and has it answer "halts" only if it sees the machine halt within that budget. The walker machine crosses a row of 1s and stops at the first blank, so a long enough row fools any budget.

```python title="timeout.py"
# A "halting decider" that waits a fixed number of steps, and machines that fool it.
from tm import B, INCREMENT, run

def judge(table, digits, head, budget):          # answers "halts" only if it saw a halt
    state, _, _ = run(table, digits, head, limit=budget)
    return "halts" if state == "halt" else "loops"

FOREVER = {("q0", s): (s, +1, "q0") for s in "01" + B}             # move right, never stop
WALKER = {("q0", "1"): ("1", +1, "q0"), ("q0", B): (B, +1, "halt")}  # cross the 1s, stop

cases = [("increment", INCREMENT, "1011", 3), ("forever", FOREVER, "1011", 0)]
cases += [(f"walker on {n} ones", WALKER, "1" * n, 0) for n in (101, 1001)]
for name, table, digits, head in cases:
    state, steps, _ = run(table, digits, head, limit=10_000)
    truth = f"halts after {steps} steps" if state == "halt" else f"still running at {steps}"
    verdicts = [judge(table, digits, head, budget) for budget in (100, 1000)]
    print(f"{name:20} {truth:24} judge(100): {verdicts[0]:5}  judge(1000): {verdicts[1]}")
```

```text id="timeout-out"
increment            halts after 5 steps      judge(100): halts  judge(1000): halts
forever              still running at 10000   judge(100): loops  judge(1000): loops
walker on 101 ones   halts after 102 steps    judge(100): loops  judge(1000): halts
walker on 1001 ones  halts after 1002 steps   judge(100): loops  judge(1000): loops
```

The judge is right about the forever machine only by luck: it never saw that machine halt, and it would give the same answer for a machine that halts after 10,001 steps. A larger budget only moves the failure further out.

Undecidable in general does not mean hard in every case. Compilers, verification tools and careful programmers prove that particular programs terminate every day. What is impossible is one method that works for all programs.

<Quiz id="q6" />

## Speed and the extended thesis {#extended-thesis}

The thesis above ignores running time completely. In practice running time is what matters, and a stronger claim speaks to it.

> [!DEFINITION] Extended Church-Turing thesis
> Whatever any physically buildable device computes efficiently, a probabilistic Turing machine, one that may toss fair coins as it runs, also computes efficiently.

"Efficiently" means that the number of steps grows at most polynomially with the size of the input, like $n^2$ or $n^3$ for an input of $n$ bits, as opposed to $2^n$; the next chapter makes this precise. Put another way, no physical computer is more than polynomially faster than a coin-tossing Turing machine.

The evidence is that many unusual computers have been proposed, including analogue machines, DNA computers, optical computers and imaginary computers made of colliding billiard balls, and as far as anyone knows, an ordinary computer can imitate each of them while losing at most a polynomial factor in time. Unlike the original thesis, this is a claim about physics: the physical world offers no computing power beyond what Turing machines already have.

**Why coins.** The thesis allows random coin flips because randomness is cheap: a noisy electronic component such as a diode produces fair random bits, so it would be strange to forbid them. Whether randomness really speeds up computation is unknown. Most theorists believe it does not, which is the conjecture $\mathrm{P} = \mathrm{BPP}$: every problem that a machine with coins solves efficiently, with a small chance of error, can also be solved efficiently without coins. Quantum mechanics, in contrast, is believed to help.

**Shor's challenge.** In 1994 Peter Shor gave the first strong reason to doubt the extended thesis. He showed that a quantum computer could factor large integers in a number of steps polynomial in their length. No known classical algorithm does this, and most experts believe none exists. If large quantum computers can be built and factoring truly has no efficient classical algorithm, then the extended thesis is false. Both conditions are needed, and neither is proven. The original thesis is untouched either way, since a classical machine can still factor; it just takes far longer.

Cryptography has relied on the extended thesis, quietly, since public-key cryptography was invented in the 1970s. The security of [RSA](/rsa), for example, assumes that nobody can build a device that factors large numbers quickly. A working quantum computer of sufficient size would break that assumption, which is why the last part of this series turns to cryptography that quantum computers are not known to break.

Judging a claim like Shor's takes several tools. The [next chapter](/what-makes-a-problem-hard) sorts problems into classes by how fast their cost grows with the input; reversible computation, the mathematics of complex vectors and the physics of the qubit follow before the algorithms themselves.

<Quiz id="q7" />

## Sources {#sources}

- J. von Neumann, "First Draft of a Report on the EDVAC", Moore School of Electrical Engineering, University of Pennsylvania, 1945.
- A. M. Turing, "On Computable Numbers, with an Application to the Entscheidungsproblem", *Proceedings of the London Mathematical Society* (2) 42, 1936.
- A. Church, "An Unsolvable Problem of Elementary Number Theory", *American Journal of Mathematics* 58, 1936.
- S. C. Kleene, "General Recursive Functions of Natural Numbers", *Mathematische Annalen* 112, 1936.
- K. Gödel, "Über formal unentscheidbare Sätze der Principia Mathematica und verwandter Systeme I", *Monatshefte für Mathematik und Physik* 38, 1931.
- P. W. Shor, "Algorithms for Quantum Computation: Discrete Logarithms and Factoring", *Proceedings of the 35th Annual Symposium on Foundations of Computer Science*, 1994.
- W. Diffie and M. E. Hellman, "New Directions in Cryptography", *IEEE Transactions on Information Theory* 22, 1976.
