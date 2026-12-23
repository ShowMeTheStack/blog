---
title: "Logic Locking and the SAT Attack: Protecting a Design From the Foundry"
slug: "logic-locking-and-the-sat-attack"
date: "2026-12-24"
updated: "2026-12-24"
description: "Logic locking adds key gates so that a chip works only after the design house loads a secret key. This chapter locks a small comparator, breaks it with the oracle-guided SAT attack, and follows the defences that answer it (SARLock, TTLock and SFLL) and camouflaging, which falls to the same attack."
tags: [hardware-security, supply-chain, logic-locking, sat-attack, sfll, camouflaging, ip-piracy]
series: "hardware-security"
series_order: 146
teaches: [hws-logic-locking, hws-sat-attack, hws-sat-resilient-locking, hws-camouflaging]
mentions: [hws-overproduction-and-ip-piracy]
prerequisites: [supply-chain-counterfeits-and-split-manufacturing]
merged_from: []
---

Few chip designers own a fabrication plant. A design house sends the complete layout of its chip to a foundry, often in another country, and the foundry turns it into silicon. Whoever holds the layout holds the design: the foundry could make more chips than it was paid for and sell the extras, or extract the circuit and sell it to a competitor. These are the [overproduction and IP piracy](/supply-chain-counterfeits-and-split-manufacturing#overproduction) threats of the previous chapter, and logic locking is the main defence against them that lives in the design itself.

Logic locking adds extra inputs, called key inputs, and extra logic gates, so that the circuit computes the right function only when the key inputs carry a secret value. The foundry builds the chip without knowing that value. After fabrication, the design house loads the key into tamper-proof memory on each chip, a step called activation, and only activated chips are sold.

This chapter locks a circuit small enough to check by hand, measures how badly a wrong key breaks it, and then breaks it with the oracle-guided SAT attack that Subramanyan, Ray and Malik published in 2015 (HOST). It then follows the defences designed against that attack (point functions, SARLock, TTLock and stripped-functionality locking), the attacks that answer them, and camouflaging, a layout technique that falls to the same attack. Every circuit here is the chapter's own toy, enumerated in Python; no real chip is attacked.

**Prerequisites:** [The hardware supply chain](/supply-chain-counterfeits-and-split-manufacturing) for who the foundry is and what overproduction means, and Boolean logic with AND, OR and XOR gates.

## The foundry as the adversary {#foundry}

The layout a design house sends contains every mask of the chip. From the masks, the foundry can rebuild the netlist, the list of logic gates and the wires that join them. Anyone else can do the same from a chip bought on the market by [removing its layers one at a time, imaging each](/hardware-trojans#post-silicon) and tracing the cells and wires. Logic locking therefore assumes that the attacker has the locked netlist, including the logic gates that the key inputs drive, and knows the locking algorithm. The attacker lacks only the key.

Most of the literature uses a threat model with two parts:

- **The locked netlist**, with every logic gate, every wire and the position of every key input.
- **An oracle**: an activated chip bought on the open market. The attacker can apply any input pattern and read the outputs, but cannot read the key out of its tamper-proof memory.

An attack that uses both is **oracle-guided**; one that uses only the netlist is **oracle-less**. For a sequential circuit, the oracle-guided attacker also needs to set and read every flip-flop. The [scan chain](/debug-ports-as-attack-surface#ship) built for manufacturing test provides exactly that, and with it a sequential circuit behaves like a combinational one: flip-flop outputs become extra inputs and flip-flop inputs become extra outputs. The attacks in this chapter assume such access.

![A flow from top to bottom. The design house locks the netlist and keeps the key. It sends the layout, every mask, to the foundry, which builds locked chips. At activation the key is loaded into tamper-proof memory, and working chips go to market. On the right, in red, the attacker's two assets: a netlist rebuilt from the masks, taken at the foundry, and an activated chip bought on the market, used as an oracle. Both feed the SAT attack, which outputs the key.](figures/foundry-flow.svg)

*Figure 1. Where logic locking sits in the supply chain, and what an oracle-guided attacker holds.*

**Activation in EPIC.** Roy, Koushanfar and Markov proposed the first combinational locking scheme, EPIC, in 2008 (DATE). Besides inserting key-controlled XOR gates, EPIC gives a protocol that lets the design house activate each chip without ever sending the key in the clear. The design house holds a master key pair, and the public half is built into the design. On first power-up, each chip uses an on-chip [true random number generator](/true-random-number-generators#rbg-chain) to create its own random key pair and reports the public half through the foundry. The design house answers with the common key that makes the logic work, encrypted with its private master key and with that chip's public key. Only that chip can remove the outer layer, and the master-key layer proves that the answer came from the design house. Each activation is therefore a deliberate act of the design house, which can count the chips it activates, so an overproduced chip stays locked, as with the [active metering](/supply-chain-counterfeits-and-split-manufacturing#overproduction) of the previous chapter. EPIC recommended keys of at least 64 bits.

The protocol protects the key in transit. The attacks below ignore it and recover the common key from the logic, and since every chip of a design shares that key, recovering it from one chip lets the foundry activate every chip it overproduced.

## Locking with XOR gates {#key-gates}

EPIC's locking step is simple. Pick a wire $w$ in the netlist, cut it, and insert a logic gate between the wire's driver and everything the wire fed. If the chosen key bit is 0, the new logic gate is an XOR, $w' = w \oplus k$. If the chosen bit is 1, it is an XNOR, $w' = \overline{w \oplus k}$. With the correct bit, both logic gates pass $w$ through unchanged, since $w \oplus 0 = w$ and $\overline{w \oplus 1} = w$. With the wrong bit, both invert $w$, as if a stray inverter had been placed on the wire. The literature calls such inserted XOR and XNOR gates **key gates**.

The running example is a 2-bit comparator. Its inputs are two 2-bit numbers, $ab$ and $cd$, and its output $y$ is 1 when $ab > cd$. Five logic gates compute it:

$$
\begin{aligned}
n_1 &= a \wedge \bar c, & n_2 &= \overline{a \oplus c},\\
n_3 &= b \wedge \bar d, & n_4 &= n_2 \wedge n_3,\\
y &= n_1 \vee n_4 .
\end{aligned}
$$

The wire $n_1$ says that the high bits decide ($a = 1$ and $c = 0$). Otherwise the high bits must be equal ($n_2$) and the low bits must decide ($n_3$). We lock the comparator with one key-controlled XOR or XNOR gate on each of the four internal wires and choose the correct key $k_1k_2k_3k_4 = 1010$, so $n_1$ and $n_3$ get XNOR gates and $n_2$ and $n_4$ get XOR gates (Figure 2).

![The comparator as a gate diagram. Three gates on the left compute a AND NOT c, a XNOR c, and b AND NOT d. Each output passes through a key gate: XNOR with key bit k1, XOR with k2, XNOR with k3, giving n1, n2 and n3. An AND gate combines n2 and n3, and its output passes through an XOR key gate with k4 to give n4. An OR gate combines n1 and n4 into y. The correct key is k1 k2 k3 k4 = 1010.](figures/locked-comparator.svg)

*Figure 2. The comparator locked with four key-controlled XOR and XNOR gates. With the correct key 1010 each of them passes its wire through unchanged.*

The model evaluates both circuits for an input $x$, the 4-bit number $abcd$, and a key, the 4-bit number $k_1k_2k_3k_4$:

```python title="toy.py"
"""A 2-bit comparator y = [ab > cd], and the same circuit locked with four key gates."""
CORRECT_KEY = 0b1010                   # k1 k2 k3 k4


def bits(v, n):                        # v as n bits, most significant first
    return [(v >> (n - 1 - i)) & 1 for i in range(n)]


def original(x):                       # x = abcd read as a 4-bit number
    a, b, c, d = bits(x, 4)
    n1 = a & (1 - c)                   # a = 1, c = 0: ab is larger
    n2 = 1 - (a ^ c)                   # the high bits are equal
    n3 = b & (1 - d)                   # b = 1, d = 0
    n4 = n2 & n3
    return n1 | n4


def locked(x, key):
    a, b, c, d = bits(x, 4)
    k1, k2, k3, k4 = bits(key, 4)
    n1 = 1 - ((a & (1 - c)) ^ k1)      # XNOR key gate
    n2 = (1 - (a ^ c)) ^ k2            # XOR key gate
    n3 = 1 - ((b & (1 - d)) ^ k3)      # XNOR key gate
    n4 = (n2 & n3) ^ k4                # XOR key gate
    return n1 | n4
```

**Does the type of logic gate give the key away?** In Figure 2 it does: an XNOR gate on a key input means the bit is 1. A real netlist hides this. The design is synthesised again after locking, and synthesis moves inverters freely. An XNOR is an XOR followed by an inverter, and the inverter can be absorbed into the logic gates the wire drives. After synthesis, the attacker sees each key input entering an XOR gate or an XNOR gate whose polarity says nothing reliable about the key bit.

**Brute force.** With $L$ key bits there are $2^L$ keys, and testing one candidate on the chip would mean comparing outputs on all $2^M$ input patterns of an $M$-input circuit. At EPIC's 64 bits, the $2^{64} \approx 1.8 \times 10^{19}$ candidates are already out of reach. The attacks in this chapter succeed because they never enumerate keys one by one on a real circuit.

## Output corruption {#corruption}

A wrong key has to make the chip useless; otherwise an overproduced chip with a guessed key would still sell. **Output corruption** measures this: the share of input patterns on which a wrong key gives a wrong output. For circuits with many outputs, designers measure the Hamming distance between the correct and the wrong output words. Rajendran and colleagues (DATE 2012; journal version in IEEE Transactions on Computers) used fault-analysis tools to place the key-controlled XOR gates where they make that distance large. The natural target is 50 percent, the point at which a wrong output tells the user nothing about the right one, the same ideal the [pin-swapping defence against split-manufacturing attacks](/supply-chain-counterfeits-and-split-manufacturing#proximity-attack) aimed for. A distance near 100 percent would be as useless to the defender as one near 0, since the user could simply invert every output.

The program below counts, for every key of the comparator, the inputs on which the locked circuit disagrees with the original. Its second part looks for inputs that expose a single key bit, which the next section needs.

<details><summary>Full program</summary>

```python title="corruption.py"
from toy import original, locked, CORRECT_KEY

truth = [original(x) for x in range(16)]
assert [locked(x, CORRECT_KEY) for x in range(16)] == truth

counts = [sum(locked(x, key) != truth[x] for x in range(16)) for key in range(16)]
for row in range(4):
    print("   ".join(f"{k:04b}: {counts[k]:2d}" for k in range(4 * row, 4 * row + 4)))
wrong_keys = [c for k, c in enumerate(counts) if k != CORRECT_KEY]
print(f"keys that work: {counts.count(0)} of 16")
mean = sum(wrong_keys) / 15
print(f"a wrong key gives {mean:.1f} wrong outputs of 16 on average ({mean / 16:.0%})")

# sensitization: an input on which the output depends on one key bit alone
for i in range(4):
    m = 1 << (3 - i)
    exposing = [f"{x:04b}" for x in range(16)
                if len({locked(x, k) for k in range(16) if k & m}) == 1
                and len({locked(x, k) for k in range(16) if not k & m}) == 1
                and locked(x, m) != locked(x, 0)]
    print(f"k{i + 1} alone decides y for: {', '.join(exposing) or 'no input'}")
```

</details>

```text id="corruption-out" output-of="corruption"
0000: 14   0001: 10   0010: 14   0011: 10
0100: 11   0101: 13   0110: 13   0111: 11
1000:  8   1001:  4   1010:  0   1011: 12
1100:  5   1101:  7   1110:  3   1111:  9
keys that work: 1 of 16
a wrong key gives 9.6 wrong outputs of 16 on average (60%)
k1 alone decides y for: no input
k2 alone decides y for: no input
k3 alone decides y for: no input
k4 alone decides y for: no input
```

Only the correct key 1010 works, and the average wrong key spoils 60 percent of the outputs. The average hides a spread: key 1110 is wrong on only 3 of 16 inputs, so a pirate holding it would own a comparator that works most of the time. Corruption should be judged per key, including the best wrong key.

Two keys are **equivalent** if they give the same output on every input; an attacker needs any key equivalent to the correct one. Here the correct key is alone in its class, which EPIC prefers. Circuits rich in XOR gates behave differently: EPIC's authors note that an XOR tree works with 50 percent of all keys, because inverting an even number of an XOR tree's inputs leaves its output unchanged.

<Quiz id="q1" />

## Exposing one key bit at a time {#sensitization}

The first oracle-guided attack borrowed a tool from manufacturing test. Rajendran, Pino, Sinanoglu and Karri (DAC 2012) observed that test-pattern generators can find an input that carries the value of one internal wire to an output, which test engineers call sensitizing the wire. If an input pattern makes the output depend on one key bit and nothing else, a single query to the activated chip reveals that bit.

Take the comparator with only one key gate, the XOR on $n_4$. The input $abcd = 0000$ gives $n_1 = 0$, so the OR gate passes $n_4$ to the output. It also gives $n_2 = 1$ and $n_3 = 0$, so $n_4 = (1 \wedge 0) \oplus k_4 = k_4$ and $y = k_4$. The chip answers $y = 0$, so $k_4 = 0$.

With four key inputs the same trick fails. To pass $n_4$ to $y$ the attacker must know that $n_1 = 0$, and $n_1$ depends on $k_1$ for every input. The last four lines of the program's output confirm it: no input of the comparator makes $y$ depend on one key bit alone. Rajendran and colleagues turned this into a defence. Place the key-controlled XOR gates where their effects interfere, on paths that converge, so that no key bit can be sensitized without knowing the others. Subramanyan, Ray and Malik showed that such circuits still fall, to an attack that never isolates a key bit.

<Quiz id="q2" />

## The SAT attack {#sat-attack}

Suppose the attacker has queried the chip on a few inputs and found a key that reproduces every answer. That key may still be wrong on an input never tried, and checking it on every input would cost $2^M$ queries. The SAT attack avoids both problems. It chooses each query so that it is guaranteed to remove wrong keys, and it can tell when no wrong key is left.

> [!DEFINITION] Distinguishing input pattern
> For a locked circuit $C(X, K)$ and two keys $K_1$ and $K_2$, an input $X_d$ is a **distinguishing input pattern (DIP)** if $C(X_d, K_1) \ne C(X_d, K_2)$.

On a DIP the chip's answer can agree with at most one of the two keys, so the query removes at least one of them, together with every other key that gives the same wrong output on $X_d$.

**The algorithm.** SAT, short for Boolean satisfiability, is the problem of finding values for the variables of a Boolean formula that make the formula true, or showing that no such values exist. A SAT solver is a program that solves it. No method is known to be fast on every formula, but solvers handle the formulas that come from real circuits well in practice. The attacker writes the locked netlist as a Boolean formula and builds a **miter**: two copies of the circuit that share the input $X$ but have separate keys $K_1$ and $K_2$, joined by an XOR gate that is 1 when their outputs differ. With $(X_j, Y_j)$ the queries so far and the chip's answers, a SAT solver searches for $X$, $K_1$ and $K_2$ that satisfy

$$
\begin{aligned}
&C(X, K_1) \ne C(X, K_2)\ \wedge \\
&\textstyle\bigwedge_{j} \big[C(X_j, K_1) = Y_j \wedge C(X_j, K_2) = Y_j\big].
\end{aligned}
$$

1. Ask the solver for a DIP $X_i$ between two keys that agree with every answer so far.
2. Query the chip on $X_i$ and record its answer $Y_i$.
3. Add the constraint that both keys reproduce $Y_i$ on $X_i$, and go back to step 1.
4. When the solver reports that the formula cannot be satisfied, no two keys consistent with the answers disagree on any input. Ask the solver for any key that reproduces all the answers; it is equivalent to the correct key.

Each round removes at least one class of equivalent keys, so the loop ends. When it ends, all surviving keys agree on every input and the correct key survives, so every survivor computes the original function. The attack never needs the original netlist, only the chip's answers.

**The attack on the comparator.** With 16 keys, the program can enumerate instead of calling a solver. It keeps the set of keys that agree with every answer, takes the smallest input on which two of them disagree, queries the chip and removes the keys that disagree with the chip. A SAT solver would return whichever DIP it finds first, which need not be the smallest.

```python title="sat_attack.py"
from toy import original, locked

oracle = original                      # the activated chip: answers queries, hides its key
keys = set(range(16))                  # every key is a candidate at the start
step = 0
while True:
    # distinguishing inputs: two candidate keys give different outputs on them
    dips = [x for x in range(16) if len({locked(x, k) for k in keys}) > 1]
    if not dips:
        break
    x = dips[0]                        # take the smallest one
    y = oracle(x)
    before = len(keys)
    keys = {k for k in keys if locked(x, k) == y}
    step += 1
    print(f"DIP {step}: abcd = {x:04b}, chip gives y = {y}, "
          f"removed {before - len(keys):2d}, left {len(keys):2d}")
print("no distinguishing input left; keys:", [f"{k:04b}" for k in sorted(keys)])
```

```text id="sat-out" output-of="sat_attack"
DIP 1: abcd = 0000, chip gives y = 0, removed 12, left  4
DIP 2: abcd = 0010, chip gives y = 0, removed  2, left  2
DIP 3: abcd = 0100, chip gives y = 1, removed  1, left  1
no distinguishing input left; keys: ['1010']
```

The first query can be checked by hand. At $abcd = 0000$, the locked circuit computes

$$
y = \bar k_1 \vee \big((\bar k_2 \wedge \bar k_3) \oplus k_4\big),
$$

and the chip says $y = 0$, since 00 is not greater than 00. That forces $k_1 = 1$ and $k_4 = \bar k_2 \wedge \bar k_3$, which leaves 4 keys: 1001, 1010, 1100 and 1110. One query removed 12 of the 15 wrong keys, and two more finish the job (Figure 3). Three queries out of 16 possible inputs gave the attacker the key, and with it the original function.

![A 4 by 4 grid of the 16 keys of the comparator, coloured by the query that removes them. DIP 1 at abcd = 0000 removes 12 keys, DIP 2 at 0010 removes 2 more, DIP 3 at 0100 removes 1, and only the correct key 1010 survives.](figures/dip-grid.svg)

*Figure 3. The SAT attack on the comparator. Each distinguishing input removes every key that disagrees with the chip's answer.*

**At scale.** Subramanyan, Ray and Malik ran the attack on 21 benchmark circuits, each locked by six published schemes at several area overheads: 441 locked circuits in all. It found a correct key for 418 of them (95 percent) within a 10-hour limit, and 397 (90 percent) needed 250 or fewer queries to the chip. At 5 percent area overhead, which the authors considered a realistic budget, every circuit fell except one, each in under 8 minutes and with fewer than $10^4$ queries. Randomly placed XOR and XNOR gates as in EPIC and the interference-based placement of the previous section both fell. The number of queries depends on how many keys each DIP removes and has little to do with the $2^L$ size of the key space.

> [!DEEPER] Going deeper
> The attacker cannot use the more direct formulation "find $K$ such that $C(X, K)$ equals the original circuit for all $X$", a quantified Boolean formula, because the original circuit is exactly what the attacker does not have; the chip only answers individual queries. The SAT attack replaces the missing formula with the growing list of answers. Each round makes the formula bigger (two more copies of the circuit), which is why the attack sometimes runs out of time on circuits that need thousands of DIPs. For those, the same paper gives a partial-break algorithm: run the attack on a slice of the circuit, then find key bits that every key consistent with the answers must share (the backbones of the formula), which fixes those bits for the whole circuit.

<Quiz id="q3" />

## Point functions: one key per query {#point-functions}

The 2015 paper also explains which circuits resisted. One hard benchmark contains a wide AND tree, $y = x_1 \wedge \cdots \wedge x_N$. Locked as $y = \bigwedge_i (x_i \oplus k_i)$, its output is 1 on exactly one input, the complement of the key. Every key is then alone in its class, and a query on which the chip answers 0 rules out just one key, the one whose complement is that query. The authors estimated that an attacker choosing DIPs at random needs about $2^{N-1}$ queries.

A function that is 1 on exactly one input is a **point function**, and SAT-resilient locking builds the AND tree's weakness into a lock on purpose. **SARLock** (Yasin, Mazumdar, Rajendran and Sinanoglu, HOST 2016) adds an equality-test block to the circuit that flips the output when the input equals the key, and masks the flip for the correct key $K^*$, which is hard-wired into the mask:

$$
y = f(X) \oplus \big([X = K] \wedge [K \ne K^*]\big).
$$

A wrong key $K$ is then wrong on one input only, $X = K$. Every DIP is wrong for exactly one key, so each query removes one key, and the attack needs $2^k - 1$ queries for $k$ key bits. **Anti-SAT** (Xie and Srivastava, CHES 2016) reaches the same effect with two complementary blocks that meet at an AND gate. Both are meant to be added on top of conventional key gates, so the circuit keeps high corruption from the key gates while the point function makes the DIP count exponential.

![Two architectures, each with input X and a key K from tamper-proof memory. Top, SARLock: the original circuit f computes the output, and an equality-test block checks X = K, masked when K is the correct key; its flip signal feeds an XOR on the output. Bottom, TTLock and SFLL-HD: a stripped circuit, wrong on the protected inputs, feeds an XOR; the restore unit tests whether the Hamming distance between X and K equals h and drives the XOR. In SARLock, cutting the flip signal leaves the original circuit; in SFLL, it leaves the stripped circuit, which is still wrong.](figures/point-function.svg)

*Figure 4. Point-function locking. Removing the SARLock block restores the original design; removing the SFLL restore unit leaves a circuit that is still wrong on the protected inputs.*

The program below locks the comparator three ways with the same 4-bit key: the four key-controlled XOR and XNOR gates, SARLock, and TTLock, which the next section explains. It runs the DIP loop for 1000 simulated attackers, each preferring the inputs in its own random order, as different SAT solvers would, and reports the number of DIPs and the corruption.

```python id="point-core"
def sarlock(x, key):                   # original circuit, flipped when x equals the key
    return original(x) ^ (x == key and key != KS)


def ttlock(x, key):                    # stripped at x = KS, restored when x equals the key
    return original(x) ^ (x == KS) ^ (x == key)
```

<details><summary>Full program</summary>

```python title="point_lock.py"
import random
from toy import original, locked, CORRECT_KEY as KS


def sarlock(x, key):                   # original circuit, flipped when x equals the key
    return original(x) ^ (x == key and key != KS)


def ttlock(x, key):                    # stripped at x = KS, restored when x equals the key
    return original(x) ^ (x == KS) ^ (x == key)


def attack(circuit, order):            # the DIP loop; returns the number of DIPs
    keys, n = set(range(16)), 0
    while True:
        dips = [x for x in order if len({circuit(x, k) for k in keys}) > 1]
        if not dips:
            return n
        keys = {k for k in keys if circuit(dips[0], k) == original(dips[0])}
        n += 1


for name, c in [("XOR key gates", locked), ("SARLock", sarlock), ("TTLock", ttlock)]:
    runs = [attack(c, random.Random(s).sample(range(16), 16)) for s in range(1000)]
    bad = sum(c(x, k) != original(x) for k in range(16) if k != KS for x in range(16))
    print(f"{name:13s} DIPs min {min(runs):2d} mean {sum(runs) / 1000:4.1f} max {max(runs):2d}"
          f"   a wrong key spoils {bad / 15:3.1f} of 16 outputs")
```

</details>

```text id="point-out" output-of="point_lock"
XOR key gates DIPs min  3 mean  3.3 max  5   a wrong key spoils 9.6 of 16 outputs
SARLock       DIPs min 15 mean 15.0 max 15   a wrong key spoils 1.0 of 16 outputs
TTLock        DIPs min  1 mean  8.4 max 15   a wrong key spoils 2.0 of 16 outputs
```

SARLock always needs 15 DIPs, $2^4 - 1$, more than four times as many as the XOR and XNOR gates need on average, and the SARLock count doubles with every key bit added. The price is visible in the last column: a wrong SARLock key spoils one output in 16. Two families of attack exploit that price.

- **Approximate attacks.** If a wrong key is wrong on one input in $2^{64}$, a pirate can live with it. AppSAT (Shamsi and colleagues, HOST 2017) runs the SAT attack but mixes in random queries, estimates the error rate of the current key, and stops once the error is small. Against XOR and XNOR gates combined with SARLock, it recovers the key bits of the XOR and XNOR gates and leaves a circuit that is wrong only on the point function's rare inputs. The Double DIP attack (Shen and Zhou, GLSVLSI 2017) reaches the same result with queries that each remove at least two wrong keys.
- **Removal.** The SARLock block is a separate structure. Tracing where the key inputs go leads to the equality-test block, the mask and the flip signal that feeds the output, and cutting them out leaves the original circuit without any key. Anti-SAT hides its block better, but its flip signal comes from an AND gate whose two inputs are strongly biased towards opposite values. The signal probability skew attack of Yasin and colleagues (IEEE Transactions on Emerging Topics in Computing) finds that AND gate, fixes the flip signal at 0 and synthesises the original circuit back.

<Quiz id="q4" />

<Quiz id="q5" />

## Stripping functionality: SFLL {#sfll}

Removal works on SARLock because the original circuit is still in the netlist. TTLock (Yasin and colleagues, GLSVLSI 2017) changes the circuit itself. The designer **strips** functionality: the circuit is modified so that it gives the wrong output on a protected input, here the input equal to the secret key $K^*$. A **restore unit** compares the input with the key loaded into the chip and flips the output when they match:

$$
y = f(X) \oplus [X = K^*] \oplus [X = K].
$$

With $K = K^*$ the two flips cancel. With a wrong key, the output is wrong on two inputs: the protected one, which nothing restores, and $X = K$, which is flipped needlessly. The TTLock row of the program shows 2.0 of 16. Cutting the restore unit now leaves the stripped circuit, which is still wrong on the protected input. The DIP count changes too: a query on any other input removes one key, but a query that happens to hit the protected input is wrong for every wrong key and ends the attack at once. Hence the minimum of 1 and the mean of 8.4. With $k$ key bits, the chance that a query hits the protected input is about $2^{-k}$.

**SFLL-HD.** Yasin, Sengupta, Nabeel, Ashraf, Rajendran and Sinanoglu generalised TTLock as stripped-functionality logic locking (CCS 2017). In SFLL-HD$^h$, the stripped circuit is wrong on every input at Hamming distance $h$ from $K^*$, and the restore unit flips the output on every input at Hamming distance $h$ from the loaded key $K$. With $h = 0$ this is TTLock. The number of protected inputs is $\binom{k}{h}$, and when the circuit has $n > k$ inputs and the restore unit compares $k$ of them, each protected pattern of those $k$ bits covers $2^{n-k}$ inputs. The paper proves two bounds that pull in opposite directions:

- SFLL-HD$^h$ is $\big(k - \lceil \log_2 \binom{k}{h} \rceil\big)$-secure against the SAT attack. Roughly, an attacker who makes $q$ queries succeeds with probability no better than about $q$ divided by 2 to that power.
- A removal attack recovers a circuit that is still wrong on $2^{n-k}\binom{k}{h}$ inputs.

Values of $h$ near 0 or $k$ give the most SAT resilience; $h = k/2$ gives the most removal resilience and the most corruption.

The program below measures the trade-off by brute force for $k = n = 8$ and the secret key $K^* = 10110010$. The function $f$ cancels when a locked output is compared with the chip's, so the model only needs the error pattern of each key: the inputs where its flips and the stripped circuit's flips disagree. As before, 100 simulated attackers each choose DIPs in their own random order.

<details><summary>Full program</summary>

```python title="sfll.py"
import math
import random

k, KS = 8, 0b10110010                  # 8 key bits; the secret key chosen for the example
N = 1 << k
hd = [bin(v).count("1") for v in range(N)]


def attack(err, order):                # the DIP loop on error masks; returns the DIP count
    alive, n = set(range(N)), 0
    while True:
        dip = 0
        for K in alive:
            dip |= err[K]              # x is a DIP iff some surviving key errs on it
        if not dip:
            return n
        x = next(x for x in order if dip >> x & 1)
        alive, n = {K for K in alive if not err[K] >> x & 1}, n + 1


print(" h  C(k,h)  wrong outputs per wrong key   DIPs min  mean  max   k - ceil(log2 C)")
for h in range(k // 2 + 1):
    flips = [sum(1 << x for x in range(N) if hd[x ^ K] == h) for K in range(N)]
    err = [flips[KS] ^ f for f in flips]   # where key K's output differs from the chip's
    wrong = [bin(e).count("1") for e in err if e]
    runs = [attack(err, random.Random(s).sample(range(N), N)) for s in range(100)]
    c, w = math.comb(k, h), sum(wrong) / len(wrong)
    print(f"{h:2d}  {c:5d}  {w:8.1f} of {N} ({w / N:5.1%})   {min(runs):5d} {sum(runs) / 100:6.1f}"
          f" {max(runs):4d}   {k - math.ceil(math.log2(c)):8d}")
```

</details>

```text id="sfll-out" output-of="sfll"
 h  C(k,h)  wrong outputs per wrong key   DIPs min  mean  max   k - ceil(log2 C)
 0      1       2.0 of 256 ( 0.8%)       3  123.3  255          8
 1      8      15.6 of 256 ( 6.1%)       3   27.7   80          5
 2     28      50.1 of 256 (19.6%)       4   13.4   30          3
 3     56      87.8 of 256 (34.3%)       5    9.4   18          2
 4     70     102.5 of 256 (40.0%)       5    7.7   12          1
```

At $h = 0$ the simulated attackers need 123.3 DIPs on average, about half of the 255 wrong keys, while a wrong key spoils 2 outputs of 256. At $h = 4$ a wrong key spoils 40 percent of the outputs, but 7.7 DIPs suffice on average. Values of $h$ above 4 mirror those below, since a distance $h$ from a key is a distance $k - h$ from its complement. At $h = 4$ that symmetry makes the complement of $K^*$ an equivalent key, and the attack may return either one; both compute the original function. The last column is the paper's bound, which falls with the DIP counts (Figure 5).

![Two plots against the Hamming distance h from 0 to 4 for SFLL-HD with 8 key bits. Top: the mean number of DIPs over 100 simulated attackers, with grey bars from the smallest to the largest count, falls from 123.3 at h = 0 to 27.7, 13.4, 9.4 and 7.7. Bottom: the share of outputs a wrong key spoils rises from 0.8 percent to 6.1, 19.6, 34.3 and 40.0 percent.](figures/sfll-tradeoff.svg)

*Figure 5. The SFLL-HD trade-off, simulated with 8 key bits: more corruption means fewer queries for the SAT attack.*

**Cost and evidence.** The SFLL paper reports overheads of 8 percent area, 5 percent power and 0.5 percent delay on designs of more than 100,000 logic gates. Its authors also fabricated an Arm Cortex-M0 microcontroller in 65 nm, locked with 128-bit SFLL-HD$^0$ plus 128 bits of conventional XOR-gate locking, at a cost of 2.16 percent area, 5.62 percent power and 5.38 percent delay over the chip without locking. AppSAT ran for 46 hours against it and did not find the SFLL key.

**Where SFLL breaks.** The proofs cover the SAT attack and removal under the paper's threat model, and they assume the stripped circuit gives nothing away about the protected inputs. Sirone and Subramanyan attacked that assumption with functional analysis attacks (DATE 2019, extended in IEEE TIFS 2020). The stripped circuit computes $f(X) \oplus [\mathrm{HD}(X, K^*) = h]$, and the comparison with $K^*$ leaves structural and functional traces in the netlist that analysis can find. The attacks defeated 65 of 80 SFLL-HD-locked circuits (81 percent), and 90 percent of the successful attempts needed only the netlist, with no queries to a chip.

<Quiz id="q6" />

<Quiz id="q7" />

## Camouflaging {#camouflaging}

Camouflaging hides what logic gates do instead of adding keys, and it targets a different attacker: someone who buys a chip and reverse-engineers its layers, while the foundry knows the layout anyway. Rajendran, Sam, Sinanoglu and Karri analysed it in 2013 (CCS) for a cell built with dummy contacts, contacts that look like connections under a microscope but are not. Depending on which contacts are real, the same-looking cell computes NAND, NOR or XOR. The reverse engineer's netlist therefore contains unknown logic gates, each one of a few functions.

The paper used the test engineer's tools, justification and sensitization, to judge whether an attacker could resolve camouflaged logic gates one at a time, as key bits were resolved, and chose the gates to camouflage so that this fails and the extracted netlist's outputs are corrupted. By its estimate, camouflaging 63 well-chosen logic gates, 2.6 percent of a circuit of more than 2400 logic gates, would cost an attacker who applies a billion input patterns per second several thousand years.

A camouflaged cell that may be one of four functions is a logic gate with two hidden key bits that select its function, and the working chip is the oracle. The SAT attack therefore applies with no change. El Massad, Garg and Tripunitara made this argument at NDSS 2015 and decamouflaged every benchmark circuit they tried, with the camouflaged logic gates chosen by the interference method or at random, in under 2500 seconds (about 40 minutes), against brute-force estimates of $10^{10}$ to $10^{41}$ years.

The program below camouflages the four two-input cells of the comparator, each of which may be AND, OR, XOR or XNOR. The $4^4 = 256$ ways to read the cells play the part of an 8-bit key.

<details><summary>Full program</summary>

```python title="camo.py"
from itertools import product
from toy import bits, original

CELL = {"AND": lambda p, q: p & q, "OR": lambda p, q: p | q,
        "XOR": lambda p, q: p ^ q, "XNOR": lambda p, q: 1 - (p ^ q)}


def camouflaged(x, g1, g2, g3, g4):    # four cells that look alike under a microscope
    a, b, c, d = bits(x, 4)
    n2, n3 = CELL[g2](a, c), CELL[g3](b, 1 - d)
    return CELL[g1](a, 1 - c) | CELL[g4](n2, n3)


readings = set(product(CELL, repeat=4))   # 4 x 4 x 4 x 4 ways to read the cells
step = 0
while True:
    dips = [x for x in range(16) if len({camouflaged(x, *r) for r in readings}) > 1]
    if not dips:
        break
    x = dips[0]
    readings = {r for r in readings if camouflaged(x, *r) == original(x)}
    step += 1
    print(f"query {step}: abcd = {x:04b}, {len(readings):3d} of 256 readings left")
print("readings that fit:", sorted(readings))
```

</details>

```text id="camo-out" output-of="camo"
query 1: abcd = 0000,  72 of 256 readings left
query 2: abcd = 0001,  40 of 256 readings left
query 3: abcd = 0010,  11 of 256 readings left
query 4: abcd = 0011,   9 of 256 readings left
query 5: abcd = 0100,   3 of 256 readings left
query 6: abcd = 0110,   1 of 256 readings left
readings that fit: [('AND', 'XNOR', 'AND', 'AND')]
```

Six queries identify all four cells, and the reading that remains is the comparator's real one. Camouflaged cells are larger, slower and draw more power than ordinary cells, so designers camouflage only a small fraction of the logic gates. Camouflaging that resists the SAT attack needs the same point-function ideas as locking, with the same corruption trade-off.

<Quiz id="q8" />

## Judging a locking scheme {#evaluation}

The history above suggests the questions a locking proposal must answer, and the questions an interviewer asks about one.

- **Threat model.** Oracle-guided or oracle-less, and whether the attacker has scan access. Scan access turns a sequential design into the combinational problem the SAT attack solves, which is why some schemes also lock or scramble the scan chain.
- **Exact attacks.** How the number of DIPs grows with the key size, measured by running the SAT attack and its variants, and backed by a bound where the scheme has one.
- **Approximate attacks.** How small the error of a recovered key can be made, which depends on corruption.
- **Removal and structural attacks.** Whether the protection logic can be found by signal probability skew or by analysing the netlist, and what remains if it is cut out.
- **Corruption.** The share of outputs a wrong key spoils, for the average key and the best wrong key.
- **Overhead.** Area, power and delay, against a budget such as the 5 percent the SAT-attack paper considered realistic.
- **Key management.** Who loads the key and whether every chip shares it. With one common key, the key from a single broken chip activates every chip of the design.

Two of these rows pull against each other. A wrong key that corrupts many outputs disagrees with the chip on many inputs, so almost any query rules out many such keys at once. Corruption and SAT resilience therefore cannot both be maximal in one point-function block. Practical designs combine key-controlled XOR gates for corruption with a point-function block for resilience and accept that each layer has a known attack.

**A last exercise.** A design uses SFLL-HD$^h$ with $k = 128$ key bits compared with 128 inputs, and $h = 2$. How many inputs does it protect, and what security level against the SAT attack does the bound give?

> [!SOLUTION] Show solution
>
> 1. The protected inputs are those at Hamming distance 2 from the key:
>
>    $$
>    \binom{128}{2} = \frac{128 \cdot 127}{2} = 8128 .
>    $$
>
> 2. The bound subtracts the base-2 logarithm of that count, rounded up. Since $2^{12} = 4096 < 8128 < 8192 = 2^{13}$, the rounded logarithm is 13:
>
>    $$
>    \begin{aligned}
>    128 - \lceil \log_2 8128 \rceil &= 128 - 13\\
>    &= 115 .
>    \end{aligned}
>    $$
>
> 3. So the design is 115-secure against the SAT attack, and a removal attack leaves a circuit that is wrong on 8128 inputs, since $n = k$ gives $2^{n-k} = 1$.

The next chapter, on [physically unclonable functions](/physically-unclonable-functions#concept), turns to secrets that differ from chip to chip, the ingredient that a common locking key lacks.

## Sources {#sources}

- Roy, Koushanfar and Markov, "EPIC: Ending Piracy of Integrated Circuits", DATE 2008.
- Rajendran, Pino, Sinanoglu and Karri, "Security Analysis of Logic Obfuscation", DAC 2012.
- Rajendran, Sam, Sinanoglu and Karri, "Security Analysis of Integrated Circuit Camouflaging", CCS 2013.
- Subramanyan, Ray and Malik, "Evaluating the Security of Logic Encryption Algorithms", HOST 2015.
- El Massad, Garg and Tripunitara, "Integrated Circuit (IC) Decamouflaging: Reverse Engineering Camouflaged ICs within Minutes", NDSS 2015.
- Rajendran, Zhang, Zhang, Rose, Pino, Sinanoglu and Karri, "Fault Analysis-Based Logic Encryption", IEEE Transactions on Computers 64(2), 2015.
- Yasin, Mazumdar, Rajendran and Sinanoglu, "SARLock: SAT Attack Resistant Logic Locking", HOST 2016.
- Xie and Srivastava, "Mitigating SAT Attack on Logic Locking", CHES 2016.
- Shamsi, Li, Meade, Zhao, Pan and Jin, "AppSAT: Approximately Deobfuscating Integrated Circuits", HOST 2017.
- Shen and Zhou, "Double DIP: Re-Evaluating Security of Logic Encryption Algorithms", GLSVLSI 2017.
- Yasin, Sengupta, Schafer, Makris, Sinanoglu and Rajendran, "What to Lock? Functional and Parametric Locking", GLSVLSI 2017.
- Yasin, Sengupta, Nabeel, Ashraf, Rajendran and Sinanoglu, "Provably-Secure Logic Locking: From Theory To Practice", CCS 2017.
- Yasin, Mazumdar, Sinanoglu and Rajendran, "Removal Attacks on Logic Locking and Camouflaging Techniques", IEEE Transactions on Emerging Topics in Computing.
- Sirone and Subramanyan, "Functional Analysis Attacks on Logic Locking", DATE 2019; extended version in IEEE Transactions on Information Forensics and Security, 2020.
