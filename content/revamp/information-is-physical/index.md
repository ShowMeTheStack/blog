---
title: "Information Is Physical: Bits, Gates and Circuits"
slug: "information-is-physical"
date: "2026-12-24"
updated: "2026-12-24"
description: "Where a bit lives and who decides what it means, binary numbers and binary addition, logic gates and Boolean algebra, why NAND alone can build every circuit, how gates become an adder, and how many Boolean functions there are."
tags: [quantum-computing, bits, binary-numbers, logic-gates, boolean-algebra, nand, adders, circuits]
series: "quantum-computing"
series_order: 1
teaches: [qc-information-is-physical, qc-bits-and-binary, qc-logic-gates, qc-boolean-algebra, qc-universal-gate-sets, qc-adder-circuits, qc-boolean-functions]
mentions: [qc-qubit, qc-reversible-gates, qc-quantum-gates, qc-circuit-complexity]
prerequisites: []
merged_from: []
---

A quantum computer stores and processes information in a different kind of physical system from the one inside a laptop. To see what changes when that system obeys quantum mechanics, we first need a clear picture of what an ordinary computer does with ordinary information. This chapter builds that picture from the ground up: what a bit is and where it lives, how strings of bits name numbers, how gates combine bits, the algebra the gates obey, how one kind of gate can build all the others, how gates are wired into a circuit that adds, and how many different jobs a circuit could do at all. Every one of these ideas returns later in the series, when qubits take the place of bits and quantum gates take the place of logic gates.

The programs in the chapter are small Python models written for learning; real chips are designed with logic-synthesis tools that do the same work at a vastly larger scale. Each program checks itself against Python's built-in arithmetic and bit operators.

**Prerequisites:** school arithmetic. Nothing else is assumed.

## Every bit needs a carrier {#carriers}

Take the word "yes". Pencilled on a sheet of paper, it is a trail of graphite on cellulose fibres. Spoken, it is a pattern of pressure in the air that travels to a listener's ear. On a hard disk, the same word is stored as the magnetisation direction of tiny patches of metal, and in an optical fibre it is a sequence of pulses of light. The message is the same each time, and each time some physical thing is carrying it. Remove the carrier and the message is gone.

The simplest useful carrier has exactly two states that can be told apart. A switch is open or closed. A wire sits at a high voltage or a low one. A capacitor is charged or empty. A magnetic domain points north-up or north-down. Each of these systems can hold one bit.

The two states are not yet information on their own. Someone has to agree that a closed switch means 1 and an open one means 0, or that a high voltage on a certain wire means "the door is locked". This agreement is a convention, and the convention is what turns a physical state into a symbol. Physics has no preference between the labels. A designer may call the high voltage 1 or call it 0; as long as everyone who sets the wire and everyone who reads it uses the same rule, the information is the same. All the carrier has to offer is a pair of states that can be distinguished without error and switched between on demand.

> [!DEFINITION] Bit
> A bit is the quantity of information held by a system with two distinguishable states, labelled 0 and 1. The convention that maps the states to meanings is what makes them carry information, and the choice of which state is called 0 is arbitrary.

![Three panels, one above the other. Top: a switch drawn twice, open with its lever raised and labelled 0, and closed with its lever down across both contacts and labelled 1. Middle: a voltage plotted against time that starts low, rises to high and falls back to low, with the three stretches labelled 0, 1 and 0. Bottom: a row of five magnetic domains drawn as boxes with arrows pointing up, down, down, up and up, read as the bits 1, 0, 0, 1 and 1 under the rule that north-up means 1.](figures/carriers.svg)

*Figure 1. Three carriers of a bit. In each one the physics gives two states and a convention names them 0 and 1.*

The physicist Rolf Landauer, who worked at IBM, turned this observation into a principle: **information is physical**. Every stored bit is a state of some physical system, so every operation on bits, from copying to erasing, is a physical event and is governed by the laws of physics. He studied the physics of computing in a 1961 paper showing that erasing a bit, an operation that cannot be undone, must give off heat, and later gave the principle its name in a 1991 essay.

The principle is also the reason quantum computers exist. If computing is physics, then a carrier that obeys different physics may be able to compute different things, or the same things at a very different cost. The carriers in Figure 1 obey classical physics, where a switch is definitely open or definitely closed. Later chapters replace them with carriers that obey quantum mechanics and ask exactly what that buys.

<Quiz id="q1" />

## Counting in base two {#binary}

Everything a computer stores is a pattern of bits, so the first thing to learn is how many patterns there are and how a pattern names a number.

One bit has two patterns, 0 and 1. Two bits have four: 00, 01, 10 and 11. A third bit doubles the count again, since each of those four can be followed by a 0 or by a 1, which gives 8 patterns. Every extra bit doubles the count, so $n$ bits have $2^n$ patterns. A row of ten light switches can be set in $2^{10} = 1024$ different ways, and picking one of those settings carries exactly as much information as answering ten yes-or-no questions.

Ordinary numbers are written in base ten, where each digit is weighted by a power of ten:

$$
407 = 4\cdot 10^2 + 0\cdot 10^1 + 7\cdot 10^0 .
$$

Base two works the same way with powers of two. A pattern of $n$ bits $b_{n-1}\dots b_1 b_0$ stands for

$$
b_{n-1}\dots b_1 b_0 = \sum_{i=0}^{n-1} b_i\, 2^i ,
$$

so the pattern 1101 is $1101_2 = 1\cdot 8 + 1\cdot 4 + 0\cdot 2 + 1\cdot 1 = 13$. The small 2 after the digits says that they are binary. The rightmost bit $b_0$ has the smallest weight and is called the **least significant bit** (LSB); the leftmost bit is the **most significant bit** (MSB).

The smallest number $n$ bits can hold is 0, all zeros. The largest is all ones, and since $1 + 2 + 4 + \dots + 2^{n-1} = 2^n - 1$, the $2^n$ patterns name the numbers $0$ to $2^n - 1$, each exactly once. A **byte** is 8 bits, so it holds a value from 0 to 255. Text is stored the same way: the ASCII code gives every character a number, with A as $65 = 01000001_2$ and B as 66. A megabyte of plain text is about a million characters at one byte each, which means some eight million two-state systems sitting on a disk.

To convert a number $N$ into binary, divide by two again and again. The remainder $N \bmod 2$, which is what is left after dividing by 2, is the coefficient of $2^0$, because every other term of the sum is even. Halving $N$ and discarding the remainder moves each bit down one position, so the remainder from the second division is the bit for $2^1$, and repeating the step produces the bits one at a time. For 45:

$$
\begin{aligned}
45 &= 2\cdot 22 + 1\\
22 &= 2\cdot 11 + 0\\
11 &= 2\cdot 5 + 1\\
5 &= 2\cdot 2 + 1\\
2 &= 2\cdot 1 + 0\\
1 &= 2\cdot 0 + 1
\end{aligned}
$$

The first remainder is the LSB, so the bits are read from the bottom up: $45 = 101101_2$. As a check, $32 + 8 + 4 + 1 = 45$. This pattern happens to read the same in both directions, which hides the usual mistake. For 6 the remainders come out as 0, 1, 1; read from the bottom they give $110_2 = 6$, while read from the top they give $011_2 = 3$.

```python title="binary.py"
# Decimal to binary by repeated halving, and back by place values.
def to_binary(n, show=False):
    bits = []
    while n > 0:
        q, r = divmod(n, 2)
        if show:
            print(f"{n:3d} = 2*{q:<3d}+ {r}")
        bits.append(str(r))
        n = q
    return "".join(reversed(bits)) or "0"    # read the remainders bottom to top

def to_decimal(s):
    return sum(int(b) * 2**i for i, b in enumerate(reversed(s)))

print("45 ->", to_binary(45, show=True))
print("1101 ->", to_decimal("1101"))
for n in range(4096):                        # check against Python's own conversion
    assert to_binary(n) == format(n, "b") and to_decimal(format(n, "b")) == n
print("0 to 4095 agree with format() and int()")
for ch in "AB":
    print(ch, ord(ch), format(ord(ch), "08b"))
```

```text id="binary-out"
 45 = 2*22 + 1
 22 = 2*11 + 0
 11 = 2*5  + 1
  5 = 2*2  + 1
  2 = 2*1  + 0
  1 = 2*0  + 1
45 -> 101101
1101 -> 13
0 to 4095 agree with format() and int()
A 65 01000001
B 66 01000010
```

Binary addition is the school method with a smaller base. Add the columns from the right; whenever a column adds up to 2 or more, write the remainder and carry 1 to the next column, exactly as a column that reaches ten carries in decimal. Here is $1011_2 + 0110_2$, which is $11 + 6$:

```text
carries 1 1 1
          1 0 1 1
        + 0 1 1 0
        ---------
        1 0 0 0 1
```

In column 0 (the rightmost), $1 + 0 = 1$ with no carry. In column 1, $1 + 1 = 10_2$: write 0 and carry 1. In column 2, $0 + 1$ plus the carry is again $10_2$, and so is column 3, $1 + 0$ plus the carry. The final carry has no column left to go into, so it becomes a fifth bit, and the sum is $10001_2 = 17$, which is indeed $11 + 6$.

### A register holds one pattern {#one-pattern}

A **register** is a row of $n$ bits inside a processor. At any moment it is in exactly one of its $2^n$ patterns, and writing down which one takes $n$ bits. The number $2^n$ counts the possibilities; the register itself holds a single value. A 64-bit register can be in any of $2^{64}$ patterns, and to describe its current state you list 64 bits.

Keep this in mind, because it is where quantum computing begins to differ. Describing the state of $n$ qubits takes $2^n$ numbers in general, one for every pattern, as a later chapter on tensor products shows. Much of this series is about what that gap between $n$ and $2^n$ gives a quantum computer, and what it does not.

<Quiz id="q2" />

<Quiz id="q3" />

## Logic gates and truth tables {#gates}

A computer changes bits with **logic gates**. A logic gate is a rule that takes some input bits and produces one output bit. A logic gate with $k$ inputs has only $2^k$ possible input patterns, so listing the output for each of them describes it completely. That list is its **truth table**.

The simplest logic gate, **NOT**, has one input and flips it. It is written $\lnot a$ or $\bar a$.

| $a$ | $\lnot a$ |
|---|---|
| 0 | 1 |
| 1 | 0 |

Three two-input logic gates do most of the work. **AND**, written $a \land b$, gives 1 only when both inputs are 1. **OR**, written $a \lor b$, gives 1 when at least one input is 1. **XOR** (exclusive or), written $a \oplus b$, gives 1 when the inputs differ.

| $ab$ | $a \land b$ | $a \lor b$ | $a \oplus b$ |
|---|---|---|---|
| 00 | 0 | 0 | 0 |
| 01 | 0 | 1 | 1 |
| 10 | 0 | 1 | 1 |
| 11 | 1 | 1 | 0 |

Two of these columns are arithmetic in disguise. XOR is addition modulo 2: $1 + 1 = 2$, and $2 \bmod 2 = 0$. AND is ordinary multiplication of bits, since $1 \cdot 1 = 1$ and any product with a 0 in it is 0. With addition and multiplication available, bits can be treated as numbers, and that is how adders are built later in the chapter.

Putting a NOT after an AND or an OR gives two more logic gates. **NAND** is $\lnot(a \land b)$; it gives 0 only when both inputs are 1. **NOR** is $\lnot(a \lor b)$; it gives 1 only when both inputs are 0.

| $ab$ | $\lnot(a \land b)$ | $\lnot(a \lor b)$ |
|---|---|---|
| 00 | 1 | 1 |
| 01 | 1 | 0 |
| 10 | 1 | 0 |
| 11 | 0 | 0 |

Circuit diagrams draw each logic gate with its own symbol, with the inputs on the left and the output on the right. A small circle on the output means "then invert".

![Six logic gate symbols in two rows of three. Top row: NOT, a triangle with a small circle at its tip, labelled with the formula not a; AND, a shape with a flat back and a round front, labelled a and b; OR, a shape with a curved back and a pointed front, labelled a or b. Bottom row: XOR, the OR shape with a second curved line behind it, labelled a xor b; NAND, the AND shape with a small circle at the output, labelled not of a and b; NOR, the OR shape with a small circle at the output, labelled not of a or b.](figures/symbols.svg)

*Figure 2. The six logic gates of this chapter. The circle on NOT, NAND and NOR marks an inverted output.*

NAND and NOR look like minor variations of AND and OR. The next two sections show that they are in fact the most important logic gates of all.

## Boolean algebra {#boolean-algebra}

Logic gates can be chained into long expressions, and to simplify them or to prove two circuits equal we need rules for calculating with bits. George Boole worked out such rules in 1847, in a short book that treated logic as a kind of algebra. Bits with NOT, AND and OR form what is now called a **Boolean algebra**. In it AND behaves like multiplication and OR behaves somewhat like addition.

The basic identities can each be checked by trying $a = 0$ and $a = 1$:

$$
\begin{aligned}
a \land 1 &= a, & a \land 0 &= 0, & a \land a &= a,\\
a \lor 0 &= a, & a \lor 1 &= 1, & a \lor a &= a,\\
a \land \lnot a &= 0, & a \lor \lnot a &= 1, & \lnot\lnot a &= a.
\end{aligned}
$$

AND and OR are both **commutative** ($a \land b = b \land a$) and **associative** ($(a \land b) \land c = a \land (b \land c)$, and the same for OR). Each one also distributes over the other:

$$
\begin{aligned}
a \land (b \lor c) &= (a \land b) \lor (a \land c),\\
a \lor (b \land c) &= (a \lor b) \land (a \lor c).
\end{aligned}
$$

The first law is the familiar $a(b + c) = ab + ac$. The second has no counterpart in ordinary arithmetic: $a + bc = (a + b)(a + c)$ is false for numbers, as $a = b = c = 1$ shows, where the left side is 2 and the right side is 4. For bits the same choice gives $1 \lor (1 \land 1) = 1$ and $(1 \lor 1) \land (1 \lor 1) = 1$, and the law holds on every other input too. This is where the analogy with school algebra stops being a safe guide.

How do we know the second law holds on every input? A formula in $k$ variables has a truth table of $2^k$ rows, and two formulas are equal exactly when their tables agree on every row. The law above has three variables, so checking it means comparing 8 rows. The method is purely mechanical, which is one reason machines are so good at reasoning about circuits.

The two most useful identities for circuit work are named after Augustus De Morgan.

> [!THEOREM] De Morgan's laws
> For all bits $a$ and $b$,
> $$
> \begin{aligned}
> \lnot(a \land b) &= \lnot a \lor \lnot b,\\
> \lnot(a \lor b) &= \lnot a \land \lnot b .
> \end{aligned}
> $$
> Put into words, the negation of an AND is the OR of the negated inputs, and the negation of an OR is the AND of the negated inputs.

> [!PROOF]
> For the first law, compute both sides on all four rows:
>
> | $ab$ | $\lnot a$ | $\lnot b$ | $\lnot a \lor \lnot b$ | $a \land b$ | $\lnot(a \land b)$ |
> |---|---|---|---|---|---|
> | 00 | 1 | 1 | 1 | 0 | 1 |
> | 01 | 1 | 0 | 1 | 0 | 1 |
> | 10 | 0 | 1 | 1 | 0 | 1 |
> | 11 | 0 | 0 | 0 | 1 | 0 |
>
> The column for $\lnot a \lor \lnot b$ and the last column agree on every row. For the second law, apply the first to the inputs $\lnot a$ and $\lnot b$ and use $\lnot\lnot a = a$: this gives $\lnot(\lnot a \land \lnot b) = a \lor b$. Negating both sides gives $\lnot a \land \lnot b = \lnot(a \lor b)$.

The program below does the truth-table check by machine. It confirms some identities, both of De Morgan's laws and the second distributive law, and it catches a tempting wrong version of De Morgan's first law, which forgets to switch AND to OR.

<details><summary>Full program: truth-table proofs of identities</summary>

```python title="boolean.py"
# Prove Boolean identities by checking every row of the truth table.
from itertools import product

NOT = lambda a: 1 - a

def first_failure(f, g, k):
    """Return the first row where f and g differ, or None if they agree on all 2**k rows."""
    for row in product((0, 1), repeat=k):
        if f(*row) != g(*row):
            return row
    return None

laws = [
    ("a AND (NOT a) = 0",  lambda a: a & NOT(a), lambda a: 0, 1),
    ("NOT (NOT a) = a",    lambda a: NOT(NOT(a)), lambda a: a, 1),
    ("De Morgan, first",   lambda a, b: NOT(a & b), lambda a, b: NOT(a) | NOT(b), 2),
    ("De Morgan, second",  lambda a, b: NOT(a | b), lambda a, b: NOT(a) & NOT(b), 2),
    ("a OR (b AND c)",     lambda a, b, c: a | (b & c), lambda a, b, c: (a | b) & (a | c), 3),
    ("NOT(a AND b) = NOT a AND NOT b", lambda a, b: NOT(a & b), lambda a, b: NOT(a) & NOT(b), 2),
]
for name, f, g, k in laws:
    bad = first_failure(f, g, k)
    print(f"{name:31s} {2**k} rows: " + ("holds" if bad is None else f"fails at {bad}"))
a = b = c = 1
print("with numbers: a + b*c =", a + b * c, " (a + b)*(a + c) =", (a + b) * (a + c))
```

```text id="boolean-out"
a AND (NOT a) = 0               2 rows: holds
NOT (NOT a) = a                 2 rows: holds
De Morgan, first                4 rows: holds
De Morgan, second               4 rows: holds
a OR (b AND c)                  8 rows: holds
NOT(a AND b) = NOT a AND NOT b  4 rows: fails at (0, 1)
with numbers: a + b*c = 2  (a + b)*(a + c) = 4
```

</details>

A common misconception is that gates are about truth, falsehood or human reasoning because the names come from logic. A gate only maps bits to bits. The same AND gate that checks "the door is closed and the seat belt is fastened" in a car also multiplies two one-digit binary numbers in an adder. The meaning lives in the convention that the designer attaches to the wires, just as it did for the carriers in the first section.

<Quiz id="q4" />

## NAND is enough {#nand}

Suppose a factory can make only one kind of logic gate, the NAND. Can it still build every circuit? It can, and the constructions take a few lines each.

**NOT.** Join the two inputs of a NAND, so that both receive $a$. Since $a \land a = a$, the output is $\lnot(a \land a) = \lnot a$. That is one NAND gate.

**AND.** A NAND followed by a NOT undoes the inversion: $\mathrm{NAND}(\mathrm{NAND}(a, b), \mathrm{NAND}(a, b)) = \lnot\lnot(a \land b) = a \land b$. The first NAND's output feeds both inputs of the second, so this takes two NAND gates.

**OR.** De Morgan's second law, negated, says $a \lor b = \lnot(\lnot a \land \lnot b)$. Make $\lnot a$ and $\lnot b$ with two input-tied NANDs and feed them into a third: $a \lor b = \mathrm{NAND}(\mathrm{NAND}(a, a), \mathrm{NAND}(b, b))$. That is three NAND gates.

![Three small NAND circuits, one above the other. First, NOT: the input a splits at a dot into both inputs of one NAND, whose output is not a. Second, AND: inputs a and b enter a NAND, whose output splits at a dot into both inputs of a second NAND, whose output is a and b. Third, OR: input a feeds both inputs of an upper NAND and input b feeds both inputs of a lower NAND; their outputs, not a and not b, are the two inputs of a third NAND, whose output is a or b. The headings give the gate counts 1, 2 and 3.](figures/nand-builds.svg)

*Figure 3. NOT, AND and OR made from one, two and three NAND gates.*

The other logic gates follow. NAND and NOR are AND and OR followed by NOT, and XOR can be written as $a \oplus b = (a \lor b) \land \lnot(a \land b)$, which is 1 when at least one input is 1 but not both. So every logic gate in this chapter can be made from NANDs alone. The section on circuits as functions proves that every truth table can be made from NOT, AND and OR, and therefore from NAND as well.

```python title="nand.py"
# NOT, AND, OR and XOR built from NAND gates only, checked against Python's bit operators.
from itertools import product

def NAND(a, b):
    return 1 - (a & b)

def NOT(a):                     # 1 NAND, inputs tied together
    return NAND(a, a)

def AND(a, b):                  # 2 NANDs: NAND, then NOT
    n = NAND(a, b)
    return NAND(n, n)

def OR(a, b):                   # 3 NANDs, by De Morgan
    return NAND(NAND(a, a), NAND(b, b))

def XOR(a, b):                  # (a OR b) AND NOT(a AND b)
    return AND(OR(a, b), NAND(a, b))

print("a b | NOT a  AND  OR  XOR")
for a, b in product((0, 1), repeat=2):
    assert NOT(a) == 1 - a and AND(a, b) == a & b and OR(a, b) == a | b and XOR(a, b) == a ^ b
    print(f"{a} {b} |   {NOT(a)}     {AND(a, b)}    {OR(a, b)}   {XOR(a, b)}")
```

```text id="nand-out"
a b | NOT a  AND  OR  XOR
0 0 |   1     0    0   0
0 1 |   1     0    1   1
1 0 |   0     0    1   1
1 1 |   0     1    1   0
```

> [!DEFINITION] Universal set of logic gates
> A set of logic gates is **universal** if every Boolean function can be built from logic gates in the set alone.

NAND by itself is universal, and so is NOR, by the mirror-image argument: a NOR with tied inputs is a NOT, a NOR followed by a NOT is an OR, and De Morgan's first law turns two NOTs and a NOR into an AND.

It is tempting to think that the pair {AND, OR} is universal as well, but no circuit of AND and OR gates can compute NOT. To see why, feed a circuit made only of AND and OR gates an input of all zeros. Every gate then sees only zeros, and both $0 \land 0$ and $0 \lor 0$ are 0, so every wire in the circuit carries 0, including the output. A NOT must turn 0 into 1, so no such circuit can be a NOT. The next program makes the point by brute force. It starts from the two inputs and keeps feeding everything it has built into the allowed gates until nothing new appears. With AND and OR it reaches only 4 of the 16 possible two-input functions, all of them 0 on the all-zero row; with NAND alone, or NOR alone, it reaches all 16.

<details><summary>Full program: what AND and OR, NAND, or NOR can reach</summary>

```python title="closure.py"
# Which two-input functions can a gate set build from the inputs a and b?
# A function is stored as its truth table: the outputs on the rows ab = 00, 01, 10, 11.
from itertools import product

ROWS = list(product((0, 1), repeat=2))
A = tuple(a for a, b in ROWS)
B = tuple(b for a, b in ROWS)

def closure(gates):
    built = {A, B}
    while True:                 # feed every pair of built functions into every gate
        new = {tuple(map(g, f, h)) for g in gates for f in built for h in built}
        if new <= built:
            return built
        built |= new

and_or = closure([lambda x, y: x & y, lambda x, y: x | y])
print("AND and OR build", len(and_or), "of 16:", sorted(and_or))
print("all of them give 0 on row 00:", all(f[0] == 0 for f in and_or))
print("NAND alone builds", len(closure([lambda x, y: 1 - (x & y)])), "of 16")
print("NOR alone builds", len(closure([lambda x, y: 1 - (x | y)])), "of 16")
```

```text id="closure-out"
AND and OR build 4 of 16: [(0, 0, 0, 1), (0, 0, 1, 1), (0, 1, 0, 1), (0, 1, 1, 1)]
all of them give 0 on row 00: True
NAND alone builds 16 of 16
NOR alone builds 16 of 16
```

</details>

The four functions that AND and OR can reach are $a \land b$, $a$, $b$ and $a \lor b$. Universality will come up again twice in this series: once for reversible gates, which never lose information, and once for quantum gates, where a small fixed set of gates is enough to approximate any quantum operation.

There is also a practical reason why chip designers like NAND, and it has to do with cost. Nearly every chip today is built in CMOS, where each logic gate is made of transistors that come in complementary pairs. A two-input NAND or NOR needs 4 transistors and a NOT needs 2. A CMOS logic gate built in one stage always inverts, so an AND is made as a NAND followed by a NOT, which costs 6. No two-input logic gate is cheaper than a NAND or a NOR, so the logic on a chip is mostly NANDs, NORs and inverters, alongside flip-flops, memory and other special cells. Because NAND is universal, its low cost carries over to whole circuits.

> [!DEEPER] Going deeper: why a CMOS NAND has four transistors
> A CMOS logic gate has a pull-down network of n-type transistors between the output and ground and a pull-up network of p-type transistors between the output and the supply. An n-type transistor conducts when its input is 1 and a p-type one when its input is 0. In a NAND the two n-type transistors are in series, so the output is pulled to 0 only when both inputs are 1; the two p-type transistors are in parallel, so the output is pulled to 1 whenever either input is 0. Exactly one network conducts for every input pattern, so the output is always driven and no current flows from supply to ground once it settles. A NOR swaps the arrangement: n-type in parallel and p-type in series. Because a 1 on an input can only switch an n-type transistor on, and that pulls the output towards 0, a single stage can only invert, and a non-inverting AND gate needs a second stage.

<Quiz id="q5" />

## Wiring logic gates into an adder {#adders}

Logic gates become useful when they are wired together. A **circuit** is a set of logic gates in which outputs feed inputs. One output may drive several inputs, which is called **fan-out**. There are no loops: signals flow one way, from the circuit's inputs to its outputs, so every output settles to a value that depends only on the current inputs. (Circuits with loops can store bits, which makes them a different kind of object, used for memory.)

### The half adder and the full adder {#full-adder}

The smallest adder adds two bits $a$ and $b$. There are four cases: $0 + 0 = 0$, $0 + 1 = 1$, $1 + 0 = 1$ and $1 + 1 = 10_2$. Read each answer as two digits, a carry on the left and a sum on the right: the sum digit is exactly XOR of the inputs and the carry digit is exactly AND. A **half adder** is therefore one XOR gate and one AND gate that share the same two inputs by fan-out.

A column in the middle of a long addition has three bits to add: $a$, $b$ and the carry coming in from the right, $c_{in}$. A **full adder** takes these three and returns two bits: the sum $s$ for this column and the carry $c_{out}$ for the next one. The sum bit is 1 if one or three of the inputs are 1, that is, if the count of 1s is odd, and a chain of XORs computes exactly that:

$$
s = a \oplus b \oplus c_{in} .
$$

The carry out is 1 if two or more of the inputs are 1. That happens either when $a$ and $b$ are both 1, or when exactly one of them is 1 (that is, $a \oplus b = 1$) and the carry in is 1:

$$
c_{out} = (a \land b) \lor \big((a \oplus b) \land c_{in}\big) .
$$

Both formulas fall out of two half adders and an OR. The first half adder adds $a$ and $b$ and gives $a \oplus b$ and $a \land b$. The second adds $a \oplus b$ and $c_{in}$ and gives the final sum $s$ and the carry $(a \oplus b) \land c_{in}$. An OR of the two carries is $c_{out}$. For the row $a = b = c_{in} = 1$, the sum is $1 \oplus 1 \oplus 1 = 1$ and the carry is $1 \lor (0 \land 1) = 1$, so the output is $11_2 = 3$, which is $1 + 1 + 1$.

![A full adder drawn with gates. On the left are the inputs a, b and carry in. A dashed box labelled half adder 1 holds an XOR gate and an AND gate, both fed by a and b. The XOR output, a xor b, goes into a second dashed box labelled half adder 2, which holds another XOR and another AND, both also fed by carry in. The second XOR gives the sum s. The outputs of the two AND gates enter an OR gate on the right, whose output is carry out.](figures/full-adder.svg)

*Figure 4. A full adder: two half adders and an OR gate that combines their carries.*

### Chaining full adders {#ripple}

An adder for $n$-bit numbers is a row of $n$ full adders, one per column, in which the carry out of each feeds the carry in of its neighbour on the left. The first stage has no carry coming in, so its $c_0$ is fixed at 0 (or that stage is a half adder). The carry out of the last stage is the extra top bit of the sum. This is a **ripple-carry adder**, named for the way the carry moves through it from right to left.

Here is the addition $1011_2 + 0110_2$ from earlier, with $a_i$ and $b_i$ the bits in column $i$. The rows run from the leftmost stage to the rightmost, as in Figure 5, but the carries are produced from the bottom row upwards:

| stage | $c_i$ | $a_i$ | $b_i$ | $s_i$ | $c_{i+1}$ |
|---|---|---|---|---|---|
| 3 | 1 | 1 | 0 | 0 | 1 |
| 2 | 1 | 0 | 1 | 0 | 1 |
| 1 | 0 | 1 | 1 | 0 | 1 |
| 0 | 0 | 1 | 0 | 1 | 0 |

The output $c_4 s_3 s_2 s_1 s_0$ is $10001_2 = 17$, the same result as the column addition by hand.

![Four boxes in a row labelled FA3, FA2, FA1 and FA0 from left to right. Above them the bits of a, 1 0 1 1, and of b, 0 1 1 0, are written one column per box, with a line from each column into its box. A carry of 0 enters FA0 from the right. Arrows between the boxes carry c1 = 0 from FA0 to FA1, c2 = 1 from FA1 to FA2 and c3 = 1 from FA2 to FA3. Below the boxes the sum bits are 0, 0, 0 and 1 from FA3 to FA0, and the carry out of FA3, c4 = 1, runs down to become the leftmost sum bit, giving 1 0 0 0 1.](figures/ripple.svg)

*Figure 5. A 4-bit ripple-carry adder adding 1011 and 0110. Each carry must arrive before the next stage can finish.*

The program builds the full adder from two half adders, chains four of them, prints the trace above and then checks the adder against Python's `+` on every pair of 4-bit numbers.

```python title="adder.py"
# A full adder made of two half adders and an OR, chained into a 4-bit ripple-carry adder.
def half_adder(a, b):
    return a ^ b, a & b                      # (sum, carry) = (XOR, AND)

def full_adder(a, b, c_in):
    s1, c1 = half_adder(a, b)
    s, c2 = half_adder(s1, c_in)
    return s, c1 | c2                        # OR the two carries

def ripple(a_bits, b_bits, trace=False):     # bit lists, least significant bit first
    carry, out = 0, []
    for i, (a, b) in enumerate(zip(a_bits, b_bits)):
        s, c_next = full_adder(a, b, carry)
        if trace:
            print(f"stage {i}: a={a} b={b} c_in={carry} -> s={s} c_out={c_next}")
        out.append(s)
        carry = c_next
    return out + [carry]                     # the last carry is the extra sum bit

bits = lambda n: [(n >> i) & 1 for i in range(4)]
value = lambda bs: sum(b << i for i, b in enumerate(bs))
r = ripple(bits(11), bits(6), trace=True)
print("1011 + 0110 =", "".join(map(str, reversed(r))), "=", value(r))
assert all(value(ripple(bits(x), bits(y))) == x + y for x in range(16) for y in range(16))
print("all 256 pairs of 4-bit numbers agree with +")
```

```text id="adder-out"
stage 0: a=1 b=0 c_in=0 -> s=1 c_out=0
stage 1: a=1 b=1 c_in=0 -> s=0 c_out=1
stage 2: a=0 b=1 c_in=1 -> s=0 c_out=1
stage 3: a=1 b=0 c_in=1 -> s=0 c_out=1
1011 + 0110 = 10001 = 17
all 256 pairs of 4-bit numbers agree with +
```

The output of a real ripple adder is correct only after the carries have settled through every stage, and that sets its speed. Stage $i$ cannot produce its final carry until stage $i - 1$ has produced $c_i$. If one full adder takes time $\tau$ to produce its carry, the worst case for an $n$-bit adder is $n\tau$, which grows linearly with $n$; adding $0111\dots1$ and 1 makes a carry travel the whole length. A 64-bit ripple adder therefore needs $64\tau$ in the worst case, which is why fast processors use cleverer carry schemes that compute many carries at once.

Multiplication, comparison and division are built the same way, from adders and a few more logic gates. Today's processors hold billions of transistors, and every logic gate in one could in principle be rebuilt from NANDs. In principle, too, anything it computes could be written as one enormous truth table, which leads to the question of the next section.

<Quiz id="q6" />

## Circuits as functions {#functions}

A circuit with $n$ inputs and $m$ outputs computes a function

$$
f : \{0,1\}^n \to \{0,1\}^m ,
$$

where $\{0,1\}^n$ denotes every string of $n$ bits. A full adder is a function $\{0,1\}^3 \to \{0,1\}^2$, and an $n$-bit ripple adder is a function $\{0,1\}^{2n} \to \{0,1\}^{n+1}$. Quantum algorithms keep exactly this picture: the input is a bit string, and the goal is some function of it.

### How many functions there are {#counting}

How many different single-output functions of $n$ bits exist? The truth table has $2^n$ rows, and each row's output can be chosen as 0 or 1 independently of the others, so there are

$$
2^{2^n}
$$

functions. Two inputs give $2^4 = 16$ functions, among them AND, OR, XOR, NAND and NOR. Three inputs give $2^8 = 256$. Ten inputs give $2^{1024}$, which has 309 decimal digits, and $n = 64$, the width of one machine word, gives $2^{2^{64}}$.

Now count circuits instead. A circuit with $g$ logic gates can be written down by listing, for each logic gate, its type and the wires that feed it. To pick one wire out of roughly $g$ you need roughly $\log_2 g$ bits. A full description therefore fits in $c\, g \log_2 g$ bits, where $c$ is a fixed constant, and the number of distinct circuits with $g$ logic gates is at most $2^{c\, g \log_2 g}$. Each circuit computes one function. If circuits with $g$ logic gates are to cover all $2^{2^n}$ functions, then $c\, g \log_2 g$ must be at least $2^n$, and that forces $g$ to be roughly $2^n/n$. Claude Shannon gave this argument in 1949 for circuits of relay switches, and it carries over to logic gates with the same conclusion: **most functions of $n$ bits need about $2^n/n$ logic gates.** Almost every function is exponentially expensive.

The functions people actually want, such as addition, multiplication, sorting and searching, are rare exceptions that have small circuits. The counting argument also has a limit that is easy to miss: it proves that hard functions exist without naming a single one. Proving that some specific, named function needs a large circuit is a question of computational hardness, which a later chapter takes up.

<details><summary>Full program: counting functions and circuits</summary>

```python title="counting.py"
# Count the Boolean functions of n bits, and the gates a counting argument says most of them need.
from math import log2

for n in (2, 3, 4, 10):
    count = 2 ** (2 ** n)                    # 2**n rows, each output 0 or 1
    shown = count if count < 10**6 else f"{len(str(count))} decimal digits"
    print(f"n = {n:2d}: 2^{2 ** n} functions = {shown}")

def circuits_log2(n, g):
    # each gate: a type (AND, OR, NOT) and two of the n + g wires; then pick the output wire
    return g * (log2(3) + 2 * log2(n + g)) + log2(n + g)

for n in (10, 20, 30):
    g = 1
    while circuits_log2(n, g) < 2 ** n:      # too few circuits to cover 2**(2**n) functions
        g *= 2
    lo, hi = g // 2, g
    while hi - lo > 1:                       # binary search for the smallest such g
        mid = (lo + hi) // 2
        lo, hi = (mid, hi) if circuits_log2(n, mid) < 2 ** n else (lo, mid)
    print(f"n = {n}: at least {hi} gates for some function; 2^n/n = {2 ** n // n}")
```

```text id="counting-out"
n =  2: 2^4 functions = 16
n =  3: 2^8 functions = 256
n =  4: 2^16 functions = 65536
n = 10: 2^1024 functions = 309 decimal digits
n = 10: at least 72 gates for some function; 2^n/n = 102
n = 20: at least 33161 gates for some function; 2^n/n = 52428
n = 30: at least 21354789 gates for some function; 2^n/n = 35791394
```

</details>

The second half of the program makes the counting concrete. It finds the smallest gate count for which there are enough circuits to go round, and that number stays within a small factor of $2^n/n$ as $n$ grows.

> [!DEEPER] Going deeper: the counting bound in detail
> Allow each logic gate to be AND, OR or NOT and to take its inputs from any of the $n + g$ wires (the $n$ circuit inputs and the outputs of the $g$ logic gates), and let one wire be the output. Then there are at most $(n + g)\,\big(3(n + g)^2\big)^g$ circuits with $g$ logic gates, so the logarithm of the count is $g\,\big(\log_2 3 + 2\log_2(n + g)\big) + \log_2(n + g)$. For $g$ below $2^n$ the bracket is at most about $2n + 3.6$, so covering all functions requires $g \gtrsim 2^n/(2n + 3.6)$. The same estimate shows more: circuits that small can compute only a vanishing fraction of all functions, so a function chosen at random needs on the order of $2^n/n$ logic gates with probability close to 1. Lupanov showed in 1958 that about $2^n/n$ logic gates are also always enough, so the bound is tight up to the constant.

### The multiplexer and sum of products {#sum-of-products}

One small function appears all over processors. A **multiplexer** has two data inputs $a$ and $b$ and a selector $s$; it outputs $a$ when $s = 0$ and $b$ when $s = 1$. Processors use multiplexers to choose between values, for example which of two results to write into a register. As a formula,

$$
\mathrm{MUX}(s, a, b) = (\lnot s \land a) \lor (s \land b) .
$$

If $s = 0$, the right-hand term vanishes (it is 0) and the left-hand term equals $a$. If $s = 1$, the left-hand term is 0 and the right-hand one equals $b$.

There is a recipe that writes any truth table in this style, called the **sum of products**. For each row where the output is 1, write an AND of all the inputs, negating those that are 0 in that row. That AND term is 1 on exactly that one row. Then OR all the terms together. The result is 1 exactly on the rows where the table says 1, so it is the function. (A function that is 0 everywhere has no terms; it is the constant $a \land \lnot a$.) For the multiplexer the table has four 1-rows, $(s, a, b) = (0,1,0), (0,1,1), (1,0,1), (1,1,1)$, so the recipe gives four terms, which simplify to the two-term formula above.

Since the recipe works for every truth table, **{AND, OR, NOT} is universal**. NAND builds all three, so NAND is universal too, which completes the argument of the NAND section. The program below applies the recipe to the multiplexer and then to every one of the 256 functions of three bits.

<details><summary>Full program: sum of products for every function of three bits</summary>

```python title="sop.py"
# Sum of products: rebuild any truth table from AND, OR and NOT.
from functools import reduce
from itertools import product

NOT = lambda x: 1 - x
AND = lambda x, y: x & y
OR = lambda x, y: x | y

def sum_of_products(f, k):
    ones = [r for r in product((0, 1), repeat=k) if f(*r)]     # the rows where f is 1
    def built(*x):
        terms = [reduce(AND, [xi if ri else NOT(xi) for xi, ri in zip(x, r)]) for r in ones]
        return reduce(OR, terms, 0)                           # an empty OR is 0
    return built, ones

mux = lambda s, a, b: b if s else a
g, ones = sum_of_products(mux, 3)
print("MUX is 1 on the rows (s, a, b) =", ones)
rows = list(product((0, 1), repeat=3))
assert all(g(*r) == mux(*r) == OR(AND(NOT(r[0]), r[1]), AND(r[0], r[2])) for r in rows)
ok = 0
for t in range(2 ** 8):                      # every function of 3 bits, as an 8-bit table
    f = lambda *x: (t >> (4 * x[0] + 2 * x[1] + x[2])) & 1
    h, _ = sum_of_products(f, 3)
    ok += all(h(*r) == f(*r) for r in rows)
print("functions of 3 bits rebuilt correctly:", ok, "of", 2 ** 2 ** 3)
```

```text id="sop-out"
MUX is 1 on the rows (s, a, b) = [(0, 1, 0), (0, 1, 1), (1, 0, 1), (1, 1, 1)]
functions of 3 bits rebuilt correctly: 256 of 256
```

</details>

The sum of products is a proof of universality and a poor way to build circuits. A function with many 1-rows gets one AND term per row, and a typical function of $n$ bits is 1 on about half of its $2^n$ rows, so the recipe uses about $2^{n-1}$ terms of $n$ inputs each, far more than the best circuits for useful functions need.

<Quiz id="q7" />

<Quiz id="q8" />

## A last exercise: XOR from four NANDs {#last-exercise}

The NAND section built XOR as $(a \lor b) \land \lnot(a \land b)$. If each part is built from NANDs separately, how many NAND gates does that take? Then find a circuit for XOR that uses only four NANDs, and check it.

> [!SOLUTION] Show solution
> 1. The OR costs 3 NANDs, $\lnot(a \land b)$ is a single NAND, and the AND that joins them costs 2, so the direct construction uses $3 + 1 + 2 = 6$ NANDs.
> 2. Let $m = \mathrm{NAND}(a, b) = \lnot(a \land b)$, and compute
>    $$
>    \begin{aligned}
>    p &= \mathrm{NAND}(a, m),\\
>    q &= \mathrm{NAND}(b, m),\\
>    a \oplus b &= \mathrm{NAND}(p, q).
>    \end{aligned}
>    $$
>    That is $m$ plus three more NANDs, four in all; the output of the first NAND fans out to two NAND gates.
> 3. Why it works: $a \land m = a \land (\lnot a \lor \lnot b) = a \land \lnot b$, so $p = \lnot(a \land \lnot b)$. In the same way $q = \lnot(\lnot a \land b)$. The final NAND of $p$ and $q$ is, by De Morgan's first law, $(a \land \lnot b) \lor (\lnot a \land b)$, which is 1 exactly when the inputs differ.
> 4. Check by table: for $(a, b) = (0, 0)$, $m = 1$ and $p$ and $q$ are both 1, so the output is 0. For $(0, 1)$ and $(1, 0)$ one of $p$ and $q$ is 0, so the output is 1. For $(1, 1)$, $m = 0$, $p$ and $q$ are both 1 and the output is 0. That is the XOR column.

The circuits in this chapter were drawn from logic gates, and the logic gates were taken as given. The next chapter, [From Transistors to Turing Machines](/from-transistors-to-turing-machines), looks underneath the logic gates at the transistors that build them, and above the circuits at machines that have memory and loops.

## Sources {#sources}

- Rolf Landauer, "Irreversibility and Heat Generation in the Computing Process", *IBM Journal of Research and Development*, 1961.
- Rolf Landauer, "Information is Physical", *Physics Today*, 1991.
- George Boole, *The Mathematical Analysis of Logic*, Macmillan, Barclay and Macmillan, Cambridge, 1847.
- Claude E. Shannon, "The Synthesis of Two-Terminal Switching Circuits", *Bell System Technical Journal*, 1949.
- O. B. Lupanov, "A Method of Circuit Synthesis", *Izvestiya VUZ, Radiofizika*, 1958.
- Vint Cerf, RFC 20, "ASCII format for Network Interchange", 1969.
- Neil Weste and David Harris, *CMOS VLSI Design: A Circuits and Systems Perspective*, Addison-Wesley, 2011.
