---
title: "Masking II: Glitches, Threshold Implementations, Domain-Oriented Masking and Verification"
slug: "masking-in-hardware"
date: "2026-12-24"
updated: "2026-12-24"
description: "A masked AND gate that is secure on paper can leak in silicon because signals arrive at different times. This chapter shows how glitches combine shares, how threshold implementations and domain-oriented masking stop them, and how designers check a masked circuit before and after it is built."
tags: [hardware-security, side-channels, power-analysis, masking, glitches, threshold-implementations, domain-oriented-masking, probing-model, verification]
series: "hardware-security"
series_order: 117
teaches: [hws-glitch-leakage, hws-threshold-implementations, hws-domain-oriented-masking, hws-robust-probing-model, hws-masking-verification-tools]
mentions: [hws-isw-and-gadget]
prerequisites: [masking-in-software]
merged_from: []
---

[Masking](/masking-in-software) splits every secret bit into random shares, and the [ISW AND gadget](/masking-in-software#isw) multiplies two shared values without ever forming the secret. The security proof assumes that every wire carries one well-defined value. Software comes close to that assumption, because an instruction writes one result at a time. Hardware does not: every logic gate of a circuit evaluates in parallel in every clock cycle, signals reach a logic gate at different times, and its output can change several times before it settles. These extra transitions are called **glitches**, and the [power model chapter](/why-power-leaks#model-limits) showed that they consume current like any other transition.

In 2005, Mangard, Popp and Gammel showed that single masked CMOS logic gates leak because of glitches (CT-RSA 2005). The same year, Mangard, Pramstaller and Oswald designed and manufactured an ASIC with unmasked and masked AES implementations and reported, from simulations and measurements, that the masked versions also leaked through glitches at the outputs of logic gates (CHES 2005). This chapter explains why that happens, then teaches the two constructions that fixed it, threshold implementations and domain-oriented masking, the probing model that describes glitches precisely, and how masked hardware is verified. Every trace in the chapter is simulated from a stated model; no device is measured.

**Prerequisites:** [Masking I](/masking-in-software) for shares, the probing model and the ISW AND gadget, and [leakage assessment with TVLA](/leakage-assessment-tvla) for the fixed-versus-random test and its higher-order form.

## How a glitch combines shares {#glitches}

Take a first-order masked AND built from the same four products and one random bit as the [ISW gadget of Masking I](/masking-in-software#isw), but with one cross term, blinded by $z$, in each output share; the ISW gadget adds both cross terms to $c_1$. The inputs are $a = a_0 \oplus a_1$ and $b = b_0 \oplus b_1$, and one fresh random bit $z$ blinds the cross terms:

$$
\begin{aligned}
q_0 &= a_0 b_0 \oplus (a_0 b_1 \oplus z),\\
q_1 &= a_1 b_1 \oplus (a_1 b_0 \oplus z).
\end{aligned}
$$

The outputs satisfy $q_0 \oplus q_1 = (a_0 \oplus a_1)(b_0 \oplus b_1) = ab$. Now build $q_0$ from gates in the ISW order: one AND gate forms $a_0 b_1$ and an XOR adds $z$ to it, a second AND gate forms $a_0 b_0$, and a final XOR adds the two. Each of these nets, once settled, is independent of $a$ and $b$, so in the probing model every single wire is safe. Adding the two products first would be wrong even without glitches, because that net settles at $a_0 b$, the obvious split that [Masking I rejects](/masking-in-software#isw).

Suppose the two shares of $b$ reach the gates first, then $a_0$, and $z$ last, because it comes from a random number generator on a longer path. Each net starts the cycle at 0. When $b_0$ and $b_1$ arrive, $a_0$ is still 0, so both AND outputs stay at 0. When $a_0$ arrives, it reaches both AND gates at once. The bit $z$ has not arrived yet, so the XOR after $a_0 b_1$ passes $a_0 b_1$ through unchanged, and $q_0$ becomes

$$
a_0 b_0 \oplus a_0 b_1 = a_0 (b_0 \oplus b_1) = a_0\, b .
$$

For a moment the output net holds the unmasked $b$, gated only by one share of $a$. When $z$ arrives, $q_0$ settles at its correct, masked value.

![Top: the gates of q0. a0 and b1 enter one AND gate whose output an XOR combines with z; a0 and b0 enter a second AND gate; a final XOR adds the two to give q0. Bottom: a table of three moments for a0 = 1. In the first row the b shares arrive and q0 stays 0. In the second row a0 arrives and q0 becomes a0 times b. In the third row z = 1 arrives and q0 flips. With b = 1 (b0 = 1, b1 = 0) the output goes 0, 1, 0 and changes twice; with b = 0 (b0 = 1, b1 = 1) it goes 0, 0, 1 and changes once.](figures/glitch.svg)

*Figure 1. One output share of the unregistered masked AND. The intermediate value $a_0 b$ depends on both shares of $b$, so the number of transitions depends on $b$.*

The power drawn by the net follows its transitions. In this model the net changes once when $a_0$ arrives if $a_0 b = 1$, and once more when $z$ arrives if $z = 1$, so the number of transitions is $a_0 b + z$. Averaged over the random shares and $z$, that is $\tfrac12$ when $b = 0$ and $1$ when $b = 1$. The average power now depends on the secret $b$, which is a first-order leak, although every share is uniformly random and the algebra is correct.

Whether the masked AND leaks this way depends on the arrival order, and the designer does not choose it: wire lengths, placement, temperature and the supply voltage do. A small program counts the arrival orders of the four signals $a_0$, $b_0$, $b_1$ and $z$ for which the average number of transitions of $q_0$ depends on $a$ or $b$. It uses the `toggles` function of the toggle model, listed in full in the [verification section](#verification).

<details><summary>Full program: counting the leaking arrival orders</summary>

```python title="orders.py"
from itertools import permutations, product
import numpy as np
from glitch import toggles

# One bit of each design; every secret a, b and every value of the shares and random bit, all equally likely.
w = np.array(list(product((0, 1), repeat=5)))          # columns: a, b, a0, b0, z
a, b, a0, b0, z = w.T
s = dict(a0=a0, a1=a ^ a0, b0=b0, b1=b ^ b0, z=z)
s.update(R0=s["a0"] & s["b1"] ^ z)
gates = {"no register": (lambda c: c["a0"] & c["b0"] ^ c["a0"] & c["b1"] ^ c["z"], ["a0", "b0", "b1", "z"]),
         "registered":  (lambda c: c["a0"] & c["b0"] ^ c["R0"], ["a0", "b0", "R0"])}
for name, (f, cone) in gates.items():
    leaky = 0
    for order in permutations(cone):
        t = toggles(f, order, s)
        means = {t[(a == x) & (b == y)].mean() for x in (0, 1) for y in (0, 1)}
        leaky += len(means) > 1
    print(f"q0, {name}: {leaky} of {len(list(permutations(cone)))} arrival orders leak")
```

```text output-of="orders"
q0, no register: 8 of 24 arrival orders leak
q0, registered: 0 of 6 arrival orders leak
```

</details>

For the gate as written, 8 of the 24 orders leak: exactly those in which $a_0$ arrives after both shares of $b$. The second line of the output belongs to the next section. Real circuits are less tidy than this model, since signals can also glitch on their way through the AND gates, but the conclusion is the same: a combinational net can, for a moment, compute any function of the settled signals that feed it.

> [!DEFINITION] Glitch leakage
> A combinational net is driven by a set of settled signals, the inputs and register outputs of its cone of logic. Because of glitches, its activity in a cycle can depend on any function of those signals. If the signals in the cone of one net together determine a secret, for example both shares $b_0$ and $b_1$, that net can leak the secret at first order.

<Quiz id="q1" />

## Registers stop glitches {#registers}

A register, a row of flip-flops, samples its input at the clock edge and holds that value for the whole next cycle. Its output changes at most once per cycle, so the glitches of the logic in front of it do not pass through. Placing a register cuts the cone of logic: the nets after it see only the settled value.

The fix for the masked AND is to blind each cross term and store it before it meets anything else:

$$
\begin{aligned}
c_0 &= a_0 b_1 \oplus z \quad \text{(stored in a register)},\\
q_0 &= a_0 b_0 \oplus c_0 .
\end{aligned}
$$

The net $q_0$ is now driven by $a_0$, $b_0$ and the register output $c_0$. These three bits are jointly independent of $a$ and $b$: $a_0$ and $b_0$ are uniform shares, and $c_0$ is masked by the fresh $z$. Whatever glitches occur, the activity of $q_0$ is a function of these three bits, so it carries no information about $a$ or $b$. The net in front of the register, $a_0 b_1 \oplus z$, sees $a_0$, $b_1$ and $z$, which are also independent of the secrets. The program above confirms it: with the register, 0 of the 6 arrival orders of $a_0$, $b_0$ and $c_0$ leak.

The cost is latency and area: the AND takes one clock cycle instead of none, and each blinded cross term needs a flip-flop. The fresh bit $z$ must also be truly random and new in every cycle, because a reused or biased $z$ no longer hides $a_0 b_1$.

Registers matter for a second reason. Synthesis tools optimise logic across signal boundaries. Given $a_0 b_0 \oplus a_0 b_1 \oplus z$, a tool may legally rewrite it as $a_0 (b_0 \oplus b_1) \oplus z$, which creates a settled net equal to $b$. A register between the two terms, together with attributes that forbid the tool from merging the share domains, keeps the intended structure in the netlist.

<Quiz id="q2" />

## Threshold implementations {#ti}

The registered AND is secure only because a register sits at one exact point inside the gadget. Ten years before that registered AND was published as part of domain-oriented masking (the next section), in 2006, Nikova, Rechberger and Rijmen had proposed a different design rule, **threshold implementations** (TI), under which a whole block of combinational logic is safe against glitches by construction, whatever the arrival order inside it (ICICS 2006). TI still needs registers, but only between nonlinear stages, as the end of this section explains. A function $f$ of shared inputs is split into component functions $f_1, f_2, \ldots$, each computing one output share, and the sharing must have three properties.

> [!DEFINITION] Threshold implementation (first order)
> With every input shared as $x = x_1 \oplus x_2 \oplus \cdots \oplus x_s$:
>
> 1. **Correctness.** The output shares add up to the correct result: $f_1 \oplus f_2 \oplus \cdots = f(x, y, \ldots)$.
> 2. **Non-completeness.** Each component function is independent of at least one share of every input; in the common form, $f_i$ does not use the shares with index $i$.
> 3. **Uniformity.** If the input sharing is uniform, the output sharing is uniform: for each value of the inputs, every valid sharing of the output occurs equally often.

Non-completeness is what defeats glitches. Each component function is a separate block of logic whose cone lacks one share of each input, so even the worst glitch inside it computes a function of an incomplete set of shares, which is independent of the secret.

The AND gate shows how it works. With three shares of $x$ and of $y$, the nine products $x_i y_j$ are distributed so that output share $i$ avoids index $i$ (Figure 2):

$$
\begin{aligned}
z_1 &= x_2 y_2 \oplus x_2 y_3 \oplus x_3 y_2,\\
z_2 &= x_3 y_3 \oplus x_1 y_3 \oplus x_3 y_1,\\
z_3 &= x_1 y_1 \oplus x_1 y_2 \oplus x_2 y_1 .
\end{aligned}
$$

![Three boxes, one per output share. The first box receives only the shares with indices 2 and 3 of x and y and computes x2y2, x2y3 and x3y2. The second receives indices 3 and 1 and computes x3y3, x1y3 and x3y1. The third receives indices 1 and 2 and computes x1y1, x1y2 and x2y1. Below, a 3 by 3 grid of the products x_i y_j shows that each of the nine products appears in exactly one box.](figures/ti-and.svg)

*Figure 2. The three-share threshold implementation of AND. Each component function lacks one share index, and the nine products are covered exactly once.*

Every product appears exactly once, so correctness holds. Two shares are not enough for AND: the cross product $x_1 y_2$ uses both indices of a two-share sharing, so the component that computes it would miss no index. In general, a function of algebraic degree $t$ (the largest number of variables multiplied together in one term when the function is written as an XOR of ANDs; AND has degree 2) needs at least $t + 1$ shares for a first-order TI, which gives three for AND; Nikova, Rijmen and Schläffer gave the full treatment of nonlinear functions in the journal version of the theory (Journal of Cryptology 2011). The program checks correctness for every sharing and counts how often each output sharing occurs.

```python title="ti_and.py"
from itertools import product
from collections import Counter

def ti_and(x, y):                          # three shares each: x = (x1, x2, x3)
    x1, x2, x3 = x
    y1, y2, y3 = y
    z1 = (x2 & y2) ^ (x2 & y3) ^ (x3 & y2)  # never touches x1 or y1
    z2 = (x3 & y3) ^ (x1 & y3) ^ (x3 & y1)  # never touches x2 or y2
    z3 = (x1 & y1) ^ (x1 & y2) ^ (x2 & y1)  # never touches x3 or y3
    return z1, z2, z3

def sharings(v):                           # the 4 ways to split bit v into 3 shares
    return [(a, b, a ^ b ^ v) for a, b in product((0, 1), repeat=2)]

def refresh(z, r1, r2):                    # add a fresh sharing of 0
    return z[0] ^ r1, z[1] ^ r2, z[2] ^ r1 ^ r2

for x, y in product((0, 1), repeat=2):
    plain, fresh = Counter(), Counter()
    for xs, ys in product(sharings(x), sharings(y)):
        z = ti_and(xs, ys)
        assert z[0] ^ z[1] ^ z[2] == x & y            # correctness
        plain[z] += 1
        for r1, r2 in product((0, 1), repeat=2):
            fresh[refresh(z, r1, r2)] += 1
    print(f"x={x} y={y}  plain {sorted(plain.values())}  refreshed {sorted(fresh.values())}")
```

```text output-of="ti_and"
x=0 y=0  plain [3, 3, 3, 7]  refreshed [16, 16, 16, 16]
x=0 y=1  plain [3, 3, 3, 7]  refreshed [16, 16, 16, 16]
x=1 y=0  plain [3, 3, 3, 7]  refreshed [16, 16, 16, 16]
x=1 y=1  plain [1, 5, 5, 5]  refreshed [16, 16, 16, 16]
```

Each pair of inputs has $4 \times 4 = 16$ input sharings, and an output bit has 4 valid three-share sharings, so a uniform TI would produce each of them 4 times. The plain AND gives 3, 3, 3 and 7 when $xy = 0$, and 1, 5, 5 and 5 when $xy = 1$. The sharing is correct and non-complete but not uniform, and no better choice of terms exists: Beyne and Bilgin proved that no nonlinear function of two bits, the AND gate included, has a uniform three-share TI (SAC 2016), re-proving an earlier observation. The usual remedies are more shares, or fresh randomness: adding a random sharing of zero, $(r_1, r_2, r_1 \oplus r_2)$, costs two random bits and makes every output sharing occur 16 times out of 64.

**Why uniformity matters.** Non-uniformity does not leak inside the AND itself. It leaks in the next nonlinear layer, whose component functions each see two of the three output shares. When $xy = 0$, the pair $(z_2, z_3) = (1, 1)$ occurs in 3 of the 16 input sharings, and when $xy = 1$ it occurs in 1 of them, so a pair of shares that should be uniform carries information about $xy$.

**Why registers sit between stages.** Non-completeness holds within one stage. If the outputs of the AND fed a second TI stage directly, a component of the second stage would combine $z_2$ and $z_3$ in one cone, and the cones of $z_2$ and $z_3$ together contain every share of $x$ and $y$. A TI circuit therefore puts a register after every nonlinear stage. A TI design needs all three conditions together: non-complete components, uniform (or refreshed) sharings between stages, and registers that separate the stages. The [probing section](#robust-probing) checks each combination exhaustively.

Moradi, Poschmann, Ling, Paar and Wang built the first threshold implementation of a complete AES at EUROCRYPT 2011, computing the S-box with small functions in subfields of $GF(2^8)$, each shared as a TI, and noted that it could still be broken by sophisticated attacks with enough measurements. The usual reason is the order: a first-order TI removes the first-order leak but leaves higher-order statistics, which the second-order test in the [verification section](#verification) finds.

> [!DEEPER] Going deeper
> **Higher-order TI.** Bilgin, Gierlichs, Nikova, Nikov and Rijmen extended the rules to order $d$ (ASIACRYPT 2014): any $d$ component functions together must miss one share of each input, which needs at least $t d + 1$ input shares for a function of degree $t$. A second-order TI of AND needs $2 \cdot 2 + 1 = 5$ shares, and the share count grows quickly. They also showed that a $d$-th order TI protects against univariate attacks only, since probes in different cycles can be combined.
>
> **Fewer shares.** Reparaz, Bilgin, Nikova, Gierlichs and Verbauwhede showed at CRYPTO 2015 that non-completeness can be applied to $d + 1$ shares if the cross terms are refreshed with fresh randomness and registered before they are combined (consolidated masking schemes). That construction is very close to domain-oriented masking, the subject of the next section.
>
> **Uniformity without new randomness.** Daemen's "changing of the guards" (CHES 2017) restores uniformity by reusing shares from neighbouring S-boxes instead of fresh random bits.

<Quiz id="q3" />

<Quiz id="q4" />

## Domain-oriented masking {#dom}

In 2016, Gross, Mangard and Korak introduced **domain-oriented masking** (DOM), which reaches any protection order $d$ with $d + 1$ shares (ACM Workshop on Theory of Implementation Security). DOM groups the shares into **domains**: domain $i$ holds share $i$ of every variable. Linear operations stay inside each domain. The AND is where domains meet, and the registered masked AND of the [previous section](#registers) is exactly the first-order DOM AND (Figure 3).

![Left column, domain 0: a0 and b0 enter an AND gate whose output goes to an XOR that produces q0. Right column, domain 1: a1 and b1 enter an AND gate that feeds the XOR producing q1. In the middle, two cross-domain products a0 b1 and a1 b0 are each XORed with the same fresh bit z and pass through a register before reaching the output XOR of their own domain. A dashed line through the registers marks the clock edge.](figures/dom-and.svg)

*Figure 3. The first-order DOM AND. Inner-domain products stay in their domain; cross-domain products are blinded by $z$ and registered before they are integrated.*

The gadget has three steps.

1. **Calculation.** Form all $(d + 1)^2$ products $a_i b_j$. The $d + 1$ products with $i = j$ are inner-domain terms; the other $d(d + 1)$ are cross-domain terms.
2. **Resharing.** Blind each cross-domain term with a fresh random bit, using the same bit $z_{ij}$ for $a_i b_j$ and $a_j b_i$, so $d(d + 1)/2$ random bits per AND, and store every blinded term in a register.
3. **Integration.** Output share $i$ is the inner term $a_i b_i$ plus the registered cross terms $a_i b_j \oplus z_{ij}$ of its own domain.

The random bits cancel in pairs, so the output is correct. The products and the random-bit count are those of the [ISW AND gadget](/masking-in-software#isw); the hardware contribution is the order of operations, blind first and register before the integration, so that no combinational net ever mixes two domains without a fresh mask between them. For $d = 1$ this means 4 products and 1 random bit; for $d = 2$, 9 products and 3 random bits; for $d = 3$, 16 products and 6 random bits.

Here is the first-order DOM AND in SystemVerilog. In a pipelined design the inner-domain products are registered too, so that both halves of each output share arrive in the same cycle.

```systemverilog title="dom_and.sv"
// First-order domain-oriented masked AND: q0 ^ q1 = (a0 ^ a1) & (b0 ^ b1), one cycle later.
module dom_and (
    input  logic clk,
    input  logic a0, b0,           // domain 0 shares
    input  logic a1, b1,           // domain 1 shares
    input  logic z,                // one fresh random bit per cycle
    output logic q0, q1            // output shares, one per domain
);
    logic i0, i1, c0, c1;
    always_ff @(posedge clk) begin
        i0 <= a0 & b0;             // inner-domain terms
        i1 <= a1 & b1;
        c0 <= (a0 & b1) ^ z;       // cross-domain terms, blinded by z before the register
        c1 <= (a1 & b0) ^ z;
    end
    assign q0 = i0 ^ c0;           // integration: each output sees only registered values
    assign q1 = i1 ^ c1;
endmodule
```

A testbench drives all 32 combinations of the four input shares and $z$ in Icarus Verilog, checks the result after the clock edge, and counts how often $q_0 = 1$ for each value of $a$ and $b$.

<details><summary>Full program: the testbench</summary>

```systemverilog title="tb_dom_and.sv"
module tb_dom_and;
    logic clk = 0, a0, b0, a1, b1, z, q0, q1;
    int ok = 0, ones[4];
    dom_and dut (.clk(clk), .a0(a0), .b0(b0), .a1(a1), .b1(b1), .z(z), .q0(q0), .q1(q1));
    initial begin
        foreach (ones[i]) ones[i] = 0;
        for (int v = 0; v < 32; v++) begin
            {a0, a1, b0, b1, z} = v[4:0];
            #1 clk = 1;
            #1 clk = 0;
            if ((q0 ^ q1) == ((a0 ^ a1) & (b0 ^ b1))) ok++;
            ones[{a0 ^ a1, b0 ^ b1}] += int'(q0);
        end
        $display("%0d of 32 input combinations give q0 ^ q1 = a & b one cycle later", ok);
        for (int ab = 0; ab < 4; ab++)
            $display("a=%0d b=%0d: q0 = 1 in %0d of 8 cases", ab >> 1, ab & 1, ones[ab]);
        $finish;
    end
endmodule
```

</details>

```text output-of="dom_and_sim"
32 of 32 input combinations give q0 ^ q1 = a & b one cycle later
a=0 b=0: q0 = 1 in 4 of 8 cases
a=0 b=1: q0 = 1 in 4 of 8 cases
a=1 b=0: q0 = 1 in 4 of 8 cases
a=1 b=1: q0 = 1 in 4 of 8 cases
```

The gadget is correct, and each output share is 1 in exactly half of the cases whatever $a$ and $b$ are. Synthesised with Yosys, the module becomes 12 cells: 4 AND gates, 4 XOR gates and 4 flip-flops, where an unprotected AND is a single AND gate.

**DOM-independent and DOM-dependent.** The gadget above assumes that the sharings of $a$ and $b$ are independent. If they are not, for example when one variable is multiplied by a function of itself as happens inside an S-box, the cross terms can cancel the masks. Gross, Mangard and Korak's DOM-dependent multiplier first blinds $b$ with a fresh shared random value $r$, registers it, and then recombines $b \oplus r$, which is safe because $r$ hides it. Then $ab = a(b \oplus r) \oplus ar$: the first product is linear in the shares of $a$, and the second is a DOM-independent AND of the independent $a$ and $r$. The price is more random bits.

**Cost in practice.** Gross, Mangard and Korak reported a first-order DOM AES that needs 18 fresh random bits per S-box evaluation and about 6 kGE (one kGE is the area of a thousand two-input NAND gates), takes 246 clock cycles per encryption, and can be synthesised up to the 15th protection order (CT-RSA 2017). The comparison with TI at first order is summarised below.

| | TI (AND) | DOM (AND) |
|---|---|---|
| shares at first order | 3 | 2 |
| shares at order $d$ (degree 2) | $2d + 1$ | $d + 1$ |
| fresh random bits | none in the gadget, 2 per refresh | $d(d + 1)/2$ |
| registers | after each nonlinear stage | inside every AND |
| why glitches do not leak | non-complete components | registered blinded cross terms |

<Quiz id="q5" />

## The robust probing model {#robust-probing}

The probing model of the [first masking chapter](/masking-in-software#probing) lets an adversary read the values of $d$ wires. Faust, Grosso, Merino Del Pozo, Paglialonga and Standaert gave the hardware version at TCHES 2018: a **robust probing model**, in which each probe also returns what a physical default would add to it.

> [!DEFINITION] Extended probes
> - A **glitch-extended probe** on a wire returns the values of all settled signals in its combinational cone, that is, the circuit inputs and register outputs that feed it through logic without a register in between.
> - A **transition-extended probe** on a wire returns its value in two consecutive cycles. For a register, that is the old and the new value it holds.
> - A **coupling-extended probe** on a wire also returns the values of the wires physically adjacent to it.
>
> A circuit is **glitch-robust $d$-probing secure** if the joint distribution of the values returned by any $d$ glitch-extended probes is independent of the secrets.

The [glitch section](#glitches) is this definition in action. A glitch-extended probe on $q_0$ of the unregistered AND returns $(a_0, b_0, b_1, z)$, which reveals $b$. On the registered AND it returns $(a_0, b_0, c_0)$, which is independent of $a$ and $b$.

The transition-extended probe catches a different mistake. A serial design that stores share $a_0$ in a register in one cycle and $a_1$ in the same register in the next cycle leaks the [Hamming distance](/why-power-leaks#hw-hd) $\mathrm{HD}(a_0, a_1) = \mathrm{HW}(a_0 \oplus a_1) = \mathrm{HW}(a)$, a first-order leak of the secret from a single register. It is the hardware form of the [register-overwrite leak of masked software](/masking-in-software#pitfalls).

At first order, the check is mechanical: for every net, list the settled signals in its cone, enumerate every secret, every sharing and every random bit, and compare the distributions of the listed signals across secrets. The key function of a small program does exactly that.

```python title="probe.py" id="probe-key"
def leaky(d):
    """Names of the probes whose observed values depend on the secrets."""
    seen = {p: {} for p in d["probes"]}
    for vals, s in worlds(d["secrets"], d["shares"], d.get("randoms", ()), d.get("first", 0)):
        for reg, f in d.get("regs", {}).items():      # register outputs, in order
            s[reg] = f(s)
        for p, cone in d["probes"].items():           # a probe sees every stable signal in its cone
            seen[p].setdefault(vals, Counter())[tuple(s[c] for c in cone)] += 1
    return [p for p, by in seen.items() if len({frozenset(c.items()) for c in by.values()}) > 1]
```

<details><summary>Full program: the exhaustive check and the six designs</summary>

```python title="probe.py"
"""Exhaustive first-order check of glitch-extended probes (one probe at a time)."""
from itertools import product
from collections import Counter


def worlds(secrets, shares, randoms, first):
    """Every value of the secret bits, every sharing of them, every value of the random bits."""
    nfree = len(secrets) * (shares - 1) + len(randoms)
    for vals in product((0, 1), repeat=len(secrets)):
        for free in product((0, 1), repeat=nfree):
            s, k = {}, 0
            for name, v in zip(secrets, vals):
                part = free[k:k + shares - 1]
                k += shares - 1
                last = v
                for b in part:
                    last ^= b
                for i, b in enumerate(part + (last,)):
                    s[f"{name}{first + i}"] = b
            s.update(zip(randoms, free[k:]))
            yield vals, s


def leaky(d):
    """Names of the probes whose observed values depend on the secrets."""
    seen = {p: {} for p in d["probes"]}
    for vals, s in worlds(d["secrets"], d["shares"], d.get("randoms", ()), d.get("first", 0)):
        for reg, f in d.get("regs", {}).items():      # register outputs, in order
            s[reg] = f(s)
        for p, cone in d["probes"].items():           # a probe sees every stable signal in its cone
            seen[p].setdefault(vals, Counter())[tuple(s[c] for c in cone)] += 1
    return [p for p, by in seen.items() if len({frozenset(c.items()) for c in by.values()}) > 1]
```

```python title="gadgets.py"
from probe import leaky

PAIRS = {1: (2, 3), 2: (3, 1), 3: (1, 2)}       # TI output share i uses input shares j and k


def ti(a, b, j, k):                            # one TI component function, as a register input
    return lambda s: (s[f"{a}{j}"] & s[f"{b}{j}"]) ^ (s[f"{a}{j}"] & s[f"{b}{k}"]) ^ (s[f"{a}{k}"] & s[f"{b}{j}"])


def stage1(refresh):                           # registers Z1..Z3 hold x*y, optionally re-masked
    mask = {1: ("r",), 2: ("t",), 3: ("r", "t")} if refresh else {1: (), 2: (), 3: ()}
    regs = {}
    for i, (j, k) in PAIRS.items():
        f, m = ti("x", "y", j, k), mask[i]
        regs[f"Z{i}"] = lambda s, f=f, m=m: f(s) ^ sum(s[v] for v in m) % 2
    return regs


dom = dict(secrets="ab", shares=2, randoms=["z"])
dom_regs = {"R0": lambda s: s["a0"] & s["b1"] ^ s["z"], "R1": lambda s: s["a1"] & s["b0"] ^ s["z"]}
tri = dict(secrets="xyc", shares=3, first=1, randoms=["r", "t"])
all_xy = [f"{v}{n}" for v in "xy" for n in (1, 2, 3)]    # the cones of Zj and Zk together
w_reg = {f"w{i}": [f"Z{j}", f"Z{k}", f"c{j}", f"c{k}"] for i, (j, k) in PAIRS.items()}
designs = {
    "DOM AND, no register": dict(dom, probes={"q0": ["a0", "b0", "b1", "z"], "q1": ["a1", "b1", "b0", "z"]}),
    "DOM AND, registered": dict(dom, regs=dom_regs, probes={"q0": ["a0", "b0", "R0"], "q1": ["a1", "b1", "R1"],
                                                            "c0": ["a0", "b1", "z"], "c1": ["a1", "b0", "z"]}),
    "TI AND, one stage": dict(tri, probes={f"z{i}": [f"x{j}", f"x{k}", f"y{j}", f"y{k}"] for i, (j, k) in PAIRS.items()}),
    "two TI ANDs, no register": dict(tri, probes={f"w{i}": all_xy + [f"c{j}", f"c{k}"] for i, (j, k) in PAIRS.items()}),
    "two TI ANDs, register": dict(tri, regs=stage1(False), probes=w_reg),
    "two TI ANDs, register + refresh": dict(tri, regs=stage1(True), probes=w_reg),
}
for name, d in designs.items():
    bad = leaky(d)
    print(f"{name:32s}", "leaks at " + " ".join(bad) if bad else f"all {len(d['probes'])} probes secure")
```

</details>

Six designs go through the check: the masked AND without and with its register, one TI AND, and a second TI AND, $w = (xy) \cdot c$, fed by the first in three ways.

```text output-of="gadgets"
DOM AND, no register             leaks at q0 q1
DOM AND, registered              all 4 probes secure
TI AND, one stage                all 3 probes secure
two TI ANDs, no register         leaks at w1 w2 w3
two TI ANDs, register            leaks at w1 w2 w3
two TI ANDs, register + refresh  all 3 probes secure
```

The last three lines are the rule of the TI section in numbers. Without a register, the cone of each second-stage component reaches back to every share of $x$ and $y$. With a register but no refresh, each component sees two of the three non-uniform shares $Z_j$, whose joint distribution depends on $xy$. Only the registered and refreshed version is secure.

**Composition.** Enumeration works for a gadget with a few inputs, but a full AES has thousands of nets and 128 key bits. Larger designs are proved secure piece by piece, using gadget properties that compose. A gadget is **non-interfering** (NI) if any $t \le d$ probes inside it can be simulated from at most $t$ shares of each input. It is **strongly non-interfering** (SNI) if any $t_1$ probes on internal wires together with $t_2$ probes on output shares, $t_1 + t_2 \le d$, can be simulated from only $t_1$ shares of each input, so the output probes cost nothing; this stops probes from accumulating across a chain of gadgets. Faust and his co-authors defined glitch-robust versions of these properties and showed that they compose in the robust model. Cassiers and Standaert later introduced **probe-isolating non-interference** (PINI): $t_1$ internal probes together with the output shares of a set $A$ of domains, with $t_1 + |A| \le d$, can be simulated from the input shares of the same domains $A$ plus at most $t_1$ other domains (IEEE TIFS 2020). A probe on output share $i$ thus costs only input share $i$. Any circuit made of PINI gadgets is PINI, so composition needs no extra refreshes. The Hardware Private Circuits gadgets of Cassiers, Grégoire, Levi and Standaert are glitch-robust PINI multipliers built on this idea (IEEE Transactions on Computers 2021).

> [!DEEPER] Going deeper
> A first-order DOM AND is glitch-robust secure as a single gadget, as the exhaustive check shows, but its proof assumes independent input sharings. When one sharing feeds both inputs of a multiplier somewhere in a larger circuit, the cross terms can combine shares of the same variable, which is why composed DOM designs insert refresh gadgets or use DOM-dependent or PINI multipliers where sharings meet again. Transitions add a further condition: a gadget proved secure against glitch-extended probes can still leak when a register or a long wire is reused for different shares in consecutive cycles, so serial designs are checked with transition-extended probes too. Cassiers and Standaert extended the robust model and its composition results to transitions and glitches together (TCHES 2021).

<Quiz id="q6" />

## Verifying a masked design {#verification}

A masked circuit can be correct and still leak, so verification asks two questions: does the circuit compute the right function, and is it secure in a stated probing model at a stated order? Correctness is checked by simulation like any other RTL. Security is checked at several levels, from the gadget to the chip (Figure 4).

![A flow from left to right in four stages, each a box with a short label. RTL and netlist: the masked design is synthesised with share domains kept apart. Formal check: exact tools test every probe set on small gadgets in the glitch- and transition-robust model. Statistical check: a netlist simulator collects probe values for fixed and random inputs and tests them on whole ciphers. Traces: TVLA on simulated traces before fabrication, then on measured traces of an FPGA or chip prototype. A return arrow from every check to the design marks a found leak.](figures/verify-flow.svg)

*Figure 4. How masked hardware is verified. Each stage covers what the previous one cannot reach: exact proofs for gadgets, statistics for whole netlists, and measurements for the effects no model contains.*

**Exact tools.** These decide whether a netlist is secure in the model, with no statistics involved, at the price of size limits. maskVerif, by Barthe, Belaïd, Dupressoir, Fouque, Grégoire and Strub (EUROCRYPT 2015), checks probing security and later the robust model with glitches and transitions (ESORICS 2019). REBECCA, by Bloem, Gross, Iusupov, Könighofer, Mangard and Winter (EUROCRYPT 2018), verifies netlists at the gate level in the presence of glitches using a SAT solver and an approximation of the correlation between signals and secrets; the approximation is conservative, so it can report leaks that do not exist but misses none. SILVER, by Knichel, Sasdrich and Moradi (ASIACRYPT 2020), computes exact distributions with binary decision diagrams and tests probing security, NI, SNI, PINI and uniformity under glitch-extended probes. Coco, by Gigerl, Hadzic, Primas, Mangard and Bloem (USENIX Security 2021), applies the same kind of formal analysis to masked software running on the netlist of a real processor core. The small program above is the smallest member of this family: it enumerates one probe at a time.

**Statistical tools.** Exact tools struggle with whole ciphers at higher orders, because the number of probe sets grows quickly: a circuit with 1000 probe positions has 499,500 pairs of probes and 166,167,000 triples. PROLEAD, by Müller and Moradi (TCHES 2022), simulates the netlist on many random inputs, records the values of glitch- and transition-extended probes for fixed and random input classes, and tests each probe set with a statistical test on its table of observed values. It scales to complete cipher implementations, and its answer is statistical: a probe set that shows no dependence after a given number of simulations is reported as not detected, and the tool gives no guarantee beyond that.

**Simulated and measured traces.** A designer can also simulate power traces from the netlist, counting the transitions of every net in a timing simulation, and run the fixed-versus-random test on them before the chip exists. The program below does this on the toggle model of the [glitch section](#glitches): each trace is the total number of transitions of all output nets of one masked AND on bytes, eight AND gates side by side, plus Gaussian noise with $\sigma = 2$. The fixed class uses $a = b = \mathtt{0xFF}$; the random class draws both bytes at random, and a fair coin picks the class of each trace.

```python title="glitch_tvla.py"
import numpy as np
from glitch import traces, welch_t

rng = np.random.default_rng(2026)                     # fixed seed
N, FIXED = 20_000, 0xFF                               # traces per design; the fixed a and b
sq = lambda x: (x - x.mean()) ** 2                    # centred square for the second-order test
for design in ("DOM, no register", "DOM, registered", "TI, three shares"):
    fixed = rng.integers(0, 2, N).astype(bool)        # a fair coin picks fixed or random inputs
    a = np.where(fixed, FIXED, rng.integers(0, 256, N))
    b = np.where(fixed, FIXED, rng.integers(0, 256, N))
    x = traces(design, a, b, rng)
    F, R = x[fixed], x[~fixed]
    print(f"{design:17s} mean toggles {F.mean():5.2f} fixed, {R.mean():5.2f} random"
          f"   t1 = {welch_t(F, R):6.1f}   t2 = {welch_t(sq(F), sq(R)):6.1f}")
```

<details><summary>Full program: the toggle model on bytes</summary>

```python title="glitch.py"
"""Toggle-count glitch model of masked AND gates on bytes, and Welch's t (numpy)."""
import numpy as np

SIGMA = 2.0                                  # Gaussian noise added to every trace


def toggles(f, order, s):
    """Every signal starts the cycle at 0; the signals in `order` arrive one at a time.
    Return how often the output net f changes, bit by bit."""
    cur = {k: np.zeros_like(v) for k, v in s.items()}
    out, count = f(cur), 0
    for name in order:
        cur[name] = s[name]
        new = f(cur)
        count = count + (new != out)
        out = new
    return count


def bits(v):                                 # bytes -> array of shape (n, 8) of 0/1
    return (v[:, None] >> np.arange(8)) & 1


def split(v, n, rng):                        # n shares of every byte in v
    sh = [rng.integers(0, 256, len(v)) for _ in range(n - 1)]
    last = v.copy()
    for r in sh:
        last ^= r
    return sh + [last]


def nets(design):
    """Output nets of each design (functions of the current signal values) and the arrival order."""
    if design == "DOM, no register":         # q_i = a_i b_i ^ a_i b_j ^ z, all combinational
        return [lambda c: c["a0"] & c["b0"] ^ c["a0"] & c["b1"] ^ c["z"],
                lambda c: c["a1"] & c["b1"] ^ c["a1"] & c["b0"] ^ c["z"]], ["b0", "b1", "a0", "a1", "z"]
    if design == "DOM, registered":          # R_i = a_i b_j ^ z was stored in the previous cycle
        return [lambda c: c["a0"] & c["b0"] ^ c["R0"],
                lambda c: c["a1"] & c["b1"] ^ c["R1"]], ["R0", "R1", "b0", "b1", "a0", "a1"]
    pairs = [(1, 2), (2, 0), (0, 1)]         # TI: output share i uses input shares j and k only
    return [lambda c, j=j, k=k: c[f"a{j}"] & c[f"b{j}"] ^ c[f"a{j}"] & c[f"b{k}"] ^ c[f"a{k}"] & c[f"b{j}"]
            for j, k in pairs], ["b0", "b1", "b2", "a0", "a1", "a2"]


def traces(design, a, b, rng):
    """One leakage sample per encryption: total toggles of all output nets plus noise."""
    n = 3 if design.startswith("TI") else 2
    s = {f"a{i}": bits(v) for i, v in enumerate(split(a, n, rng))}
    s.update({f"b{i}": bits(v) for i, v in enumerate(split(b, n, rng))})
    z = bits(rng.integers(0, 256, len(a)))
    s.update(z=z, R0=s["a0"] & s["b1"] ^ z, R1=s["a1"] & s["b0"] ^ z)
    fs, order = nets(design)
    total = sum(toggles(f, order, s).sum(axis=1) for f in fs)
    return total + rng.normal(0.0, SIGMA, len(a))


def welch_t(x, y):
    return (x.mean() - y.mean()) / np.sqrt(x.var(ddof=1) / len(x) + y.var(ddof=1) / len(y))
```

</details>

```text output-of="glitch_tvla"
DOM, no register  mean toggles 16.00 fixed, 12.03 random   t1 =   75.5   t2 =  -13.2
DOM, registered   mean toggles 11.99 fixed, 12.01 random   t1 =   -0.5   t2 =   -7.9
TI, three shares  mean toggles 12.01 fixed, 12.04 random   t1 =   -0.6   t2 =  -21.7
```

The unregistered AND fails the first-order test by a wide margin, $t = 75.5$ against the threshold of 4.5. Its averages follow from the [glitch section](#glitches): each bit position contributes $(a_0 + a_1) b + 2z$ transitions, whose average is $b + 1$, so the byte averages $\mathrm{HW}(b) + 8$, which is 16 for $b = \mathtt{0xFF}$ and 12 for a random $b$. The registered DOM AND and the TI AND have the same average of 12 in both classes and pass.

The second-order column fails for all three designs, and that is expected: they are [first-order designs](/masking-in-software#order), and all their output shares switch in the same cycle, so the leak sits in the variance of the sample, which the centred square turns into a difference of means, as the [leakage assessment chapter](/leakage-assessment-tvla#higher-order) derives. Figure 5 shows the same tests as the number of traces grows. The first-order $t$ of the unregistered design grows like $\sqrt{N}$, while the two secure designs stay near zero; the second-order $t$ of all three designs crosses the threshold somewhere between 1000 and 10000 traces.

![Two panels with a logarithmic axis of traces from 250 to 20000. Top: the absolute first-order t. The unregistered DOM AND starts near 8.5 at 250 traces and climbs to 75.5 at 20000; the registered DOM AND and the three-share TI AND stay below 2, under the dashed threshold at 4.5. Bottom: the absolute second-order t. All three designs start below 4.5, cross it between 1000 and 10000 traces, and reach 13.2, 7.9 and 21.7 at 20000.](figures/tvla-glitch.svg)

*Figure 5. First-order and second-order $|t|$ against the number of simulated traces for the three designs.*

Simulated traces only contain the effects the model contains. This model has no transitions between cycles, no coupling and no supply noise, so a pass on simulated traces says that the design is free of the leaks the model can express. The last step is measurement: the [TVLA procedure](/leakage-assessment-tvla#procedure) on traces of an FPGA or chip prototype, where the threshold of 4.5 is crossed or not by the real physics. A pass there means no leak was detected with that many traces and that setup; a fail is a leak.

<Quiz id="q7" />

## A last exercise {#exercise}

A designer needs a second-order DOM AND, $d = 2$. How many shares, products, cross-domain registers and fresh random bits does it need, and what does a glitch-extended probe on output share $q_0$ return?

> [!SOLUTION] Show solution
>
> 1. Order $d = 2$ needs $d + 1 = 3$ shares per variable, so $a = a_0 \oplus a_1 \oplus a_2$ and likewise for $b$.
> 2. The calculation step forms all products:
>
>    $$
>    (d + 1)^2 = 3^2 = 9 .
>    $$
>
>    Three are inner-domain terms $a_i b_i$ and $d(d + 1) = 6$ are cross-domain terms.
> 3. Each of the 6 cross-domain terms is blinded and stored, so 6 registers hold blinded cross terms.
> 4. The pairs $(i, j)$ and $(j, i)$ share one random bit:
>
>    $$
>    \frac{d(d + 1)}{2} = \frac{2 \cdot 3}{2} = 3 .
>    $$
>
> 5. Output share $q_0 = a_0 b_0 \oplus (a_0 b_1 \oplus z_{01}) \oplus (a_0 b_2 \oplus z_{02})$, where the two bracketed terms come from registers. A glitch-extended probe on $q_0$ returns $a_0$, $b_0$ and the two register outputs. Each register output is masked by its own fresh bit, and $a_0$ and $b_0$ are single shares, so the four values are independent of $a$ and $b$.
> 6. At second order, two probes may be combined. Probes on the registers holding $a_0 b_1 \oplus z_{01}$ and $a_1 b_0 \oplus z_{01}$ together give $a_0 b_1 \oplus a_1 b_0$, because the shared mask cancels. That value still lacks the third shares $a_2$ and $b_2$, so it is independent of $a$ and $b$, which is why the gadget needs three shares at this order.

The constructions in this chapter change the values a circuit handles. The [next chapter](/hiding-countermeasures) turns to hiding, which changes the physics instead: shuffling, random delays and logic styles that draw the same power for every value.

## Sources {#sources}

- Mangard, Popp and Gammel, on the side-channel leakage of masked CMOS logic gates, CT-RSA 2005.
- Mangard, Pramstaller and Oswald, "Successfully Attacking Masked AES Hardware Implementations", CHES 2005.
- Nikova, Rechberger and Rijmen, "Threshold Implementations Against Side-Channel Attacks and Glitches", ICICS 2006.
- Nikova, Rijmen and Schläffer, "Secure Hardware Implementation of Nonlinear Functions in the Presence of Glitches", Journal of Cryptology, 2011.
- Moradi, Poschmann, Ling, Paar and Wang, "Pushing the Limits: A Very Compact and a Threshold Implementation of AES", EUROCRYPT 2011.
- Bilgin, Gierlichs, Nikova, Nikov and Rijmen, "Higher-Order Threshold Implementations", ASIACRYPT 2014.
- Reparaz, Bilgin, Nikova, Gierlichs and Verbauwhede, "Consolidating Masking Schemes", CRYPTO 2015.
- Gross, Mangard and Korak, "Domain-Oriented Masking: Compact Masked Hardware Implementations with Arbitrary Protection Order", ACM Workshop on Theory of Implementation Security, 2016.
- Gross, Mangard and Korak, "An Efficient Side-Channel Protected AES Implementation with Arbitrary Protection Order", CT-RSA 2017.
- Faust, Grosso, Merino Del Pozo, Paglialonga and Standaert, "Composable Masking Schemes in the Presence of Physical Defaults and the Robust Probing Model", TCHES 2018.
- Cassiers and Standaert, "Trivially and Efficiently Composing Masked Gadgets With Probe Isolating Non-Interference", IEEE TIFS, 2020.
- Cassiers, Grégoire, Levi and Standaert, "Hardware Private Circuits: From Trivial Composition to Full Verification", IEEE Transactions on Computers, 2021.
- Barthe, Belaïd, Dupressoir, Fouque, Grégoire and Strub, "Verified Proofs of Higher-Order Masking", EUROCRYPT 2015.
- Bloem, Gross, Iusupov, Könighofer, Mangard and Winter, "Formal Verification of Masked Hardware Implementations in the Presence of Glitches", EUROCRYPT 2018.
- Knichel, Sasdrich and Moradi, "SILVER: Statistical Independence and Leakage Verification", ASIACRYPT 2020.
- Gigerl, Hadzic, Primas, Mangard and Bloem, "Coco: Co-Design and Co-Verification of Masked Software Implementations on CPUs", USENIX Security 2021.
- Müller and Moradi, "PROLEAD: A Probing-Based Hardware Leakage Detection Tool", TCHES 2022.
