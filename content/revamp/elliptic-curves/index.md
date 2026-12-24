---
title: "Elliptic Curves over the Reals and over Finite Fields"
slug: "elliptic-curves"
date: "2026-12-24"
updated: "2026-12-24"
description: "The group behind elliptic-curve cryptography: the Weierstrass equation, the chord-and-tangent rule and its formulas, curves over prime fields, Hasse's bound on the number of points, group structure and cofactors, point compression and projective coordinates."
tags: [cryptography, elliptic-curves, weierstrass-form, point-addition, hasse-theorem, cofactor, supersingular-curves, point-compression, projective-coordinates]
series: "cryptography"
series_order: 34
teaches: [elliptic-curve-weierstrass-form, elliptic-curve-discriminant, point-at-infinity, singular-cubic-curves, montgomery-and-edwards-forms, chord-and-tangent-rule, elliptic-curve-addition-formulas, elliptic-curve-group-law, elliptic-curves-over-prime-fields, finding-points-on-a-curve, hasse-theorem, trace-of-frobenius, schoof-point-counting, elliptic-curve-group-structure, elliptic-curve-cofactor, supersingular-curves, binary-elliptic-curves, point-compression, projective-coordinates]
mentions: [ecdlp, scalar-multiplication, pohlig-hellman, mov-attack, bilinear-pairings, sato-tate, curve25519, p-256, euler-criterion, extended-euclidean-algorithm, karatsuba, index-calculus, ghs-attack, safecurves]
prerequisites: [groups-for-cryptography, gcd-and-modular-inverses, euler-fermat-and-the-crt, finite-fields, elgamal-and-hybrid-encryption]
merged_from: []
---

To reach the 128-bit security level, RSA needs a 3072-bit modulus. A group built from an elliptic curve reaches the same level with keys of 256 bits, so its keys and signatures are much smaller and its operations faster. This is why phones, smart cards and most TLS connections use elliptic-curve cryptography. Victor Miller (in 1985) and Neal Koblitz (in 1987) proposed it independently, and Koblitz argued that discrete logarithms on these curves are likely harder than in the integers modulo a prime. For well-chosen curves that expectation has held up.

This chapter builds the group. It starts over the real numbers, where a curve can be drawn and adding two points is a geometric construction. It then moves to a finite field, where the same formulas hold and the picture becomes a scatter of dots. The [next chapter](/ecdlp-and-scalar-multiplication) studies the discrete logarithm in these groups and how to compute large multiples of a point quickly.

**Prerequisites:** [cyclic groups and Pohlig-Hellman](/groups-for-cryptography), [modular inverses and square roots modulo a prime](/gcd-and-modular-inverses), [the Chinese remainder theorem](/euler-fermat-and-the-crt#crt), [finite fields](/finite-fields) and the discrete-logarithm setting of [ElGamal](/elgamal-and-hybrid-encryption).

## The curve equation {#weierstrass}

An elliptic curve is the set of solutions of a cubic equation in two variables, plus one extra point. Over a field whose characteristic is neither 2 nor 3, such as the real numbers or the integers modulo a prime $p > 3$, every such curve can be brought into one short form.

> [!DEFINITION] Elliptic curve in short Weierstrass form
> Let $K$ be a field of characteristic other than 2 and 3, and let $a, b \in K$ satisfy
> $$\Delta = -16(4a^3 + 27b^2) \neq 0 .$$
> The elliptic curve $E$ consists of the points $(x, y) \in K^2$ with
> $$y^2 = x^3 + ax + b,$$
> together with one more point $\mathcal{O}$, the **point at infinity**.

The number $\Delta$ is the **discriminant**. It is zero exactly when the cubic $x^3 + ax + b$ has a repeated root, and the section on [singular curves](#singular) shows why such curves are excluded. The point $\mathcal{O}$ has no coordinates in the plane. It helps to picture it infinitely far up the $y$-axis, where all vertical lines meet. It will be the zero element of the group.

Two examples recur. For $y^2 = x^3 - x$ we have $a = -1$, $b = 0$ and $\Delta = -16(4 \cdot (-1)^3 + 0) = 64$. For $y^2 = x^3 + 1$ we have $a = 0$, $b = 1$ and $\Delta = -16 \cdot 27 = -432$. Both are nonzero, so both equations define elliptic curves.

The restriction on the characteristic comes from the steps that reach the short form. Completing the square in $y$ divides by 2, and removing the $x^2$ term divides by 3. Fields of characteristic 2 therefore need a longer equation, which appears with the [binary curves](#binary).

## Two shapes over the reals {#shapes}

Over $\mathbb{R}$ the curve is symmetric about the $x$-axis, because $(x, y)$ and $(x, -y)$ satisfy the same equation. Points exist only where the cubic $x^3 + ax + b$ is at least zero, so the shape depends on how many real roots the cubic has.

- **Three real roots, all different.** Then the curve falls into two pieces: a closed oval between the two smaller roots and an unbounded branch that starts at the largest. The cubic $x^3 - x = (x + 1)\,x\,(x - 1)$ has roots $-1$, 0 and 1, so $y^2 = x^3 - x$ has an oval over $[-1, 0]$ and a branch from $x = 1$.
- **One real root.** The curve is a single unbounded piece. Over the reals $x^3 + 1$ vanishes only at $x = -1$, so $y^2 = x^3 + 1$ is one piece that starts there.

![Two panels. Left: the curve y squared = x cubed minus x, with red dots at its roots minus 1, 0 and 1 on the x-axis. It consists of a closed oval between minus 1 and 0 and a separate branch that starts at 1 and opens to the right. Right: the curve y squared = x cubed plus 1, with a red dot at its only root minus 1. It is a single piece that starts at minus 1 and opens to the right.](figures/real-shapes.svg)

*Figure 1. A cubic with three real roots gives two pieces; a cubic with one real root gives one.*

Neither shape resembles an ellipse, and these curves are not ellipses at all. They owe their name to **elliptic integrals**, which arose in the eighteenth century from the problem of measuring the arc length of an ellipse. Those integrals contain the square root of a cubic or quartic polynomial, and the curve $y^2 = x^3 + ax + b$ is where such a square root naturally lives. Euler noticed that the integrals satisfy addition laws, and Abel, Jacobi and Weierstrass made the theory precise in the nineteenth century. In modern language their addition law is the group law of this chapter.

Simpler curves do not help cryptography. Lines and conics can be parametrised by rational functions, and the groups one can build on them are copies of the multiplicative or additive group of a field, where discrete logarithms are no harder than in $\mathbb{F}_p^*$. Smooth cubics are the simplest curves whose points form a genuinely different group.

## Singular curves {#singular}

When $\Delta = 0$ the cubic has a repeated root and the curve has a **singular point**, a point where the tangent is not defined. There are two kinds. The curve $y^2 = x^3 + x^2$ crosses itself at the origin with two different tangents, which is called a **node**. The curve $y^2 = x^3$ comes to a sharp point at the origin, which is called a **cusp**. The condition $\Delta \neq 0$ says exactly that the curve has neither.

The addition rule of the next sections still works on the nonsingular points of such a curve, and they still form a group. The problem is which group. On the nodal curve the nonsingular points form a copy of the multiplicative group $K^*$, through the map $(x, y) \mapsto (y + x)/(y - x)$. On the cuspidal curve they form a copy of the additive group $(K, +)$, through $(x, y) \mapsto x/y$, with $\mathcal{O} \mapsto 0$. Someone who used a singular curve by mistake would get a discrete logarithm no harder than in $\mathbb{F}_p^*$ in the first case. In the second case it takes a single division.

The program in the box adds every pair of nonsingular points on $y^2 = x^3$ modulo 97 and confirms that $x/y$ turns each sum into an ordinary sum modulo 97. It then solves a discrete logarithm by dividing two numbers. Any code that accepts curve parameters from outside must therefore check that $4a^3 + 27b^2 \neq 0$.

<details><summary>Full program: the cusp turns the logarithm into a division</summary>

```python title="cusp.py"
# The cuspidal curve y^2 = x^3 modulo 97. The map (x, y) -> x/y sends each
# nonsingular point to a number mod p, and point addition to ordinary addition.
p = 97

def add(P, Q):                       # the chord-and-tangent rule with a = b = 0
    if P is None: return Q
    if Q is None: return P
    (x1, y1), (x2, y2) = P, Q
    if x1 == x2 and (y1 + y2) % p == 0: return None
    lam = 3 * x1 * x1 * pow(2 * y1, -1, p) if P == Q else (y2 - y1) * pow(x2 - x1, -1, p)
    x3 = (lam * lam - x1 - x2) % p
    return (x3, (lam * (x1 - x3) - y1) % p)

phi = lambda P: 0 if P is None else P[0] * pow(P[1], -1, p) % p
pts = [None] + [(x, y) for x in range(p) for y in range(p)
                if (x, y) != (0, 0) and (y * y - x ** 3) % p == 0]
print("nonsingular points, with O:", len(pts))
print("phi(P+Q) == phi(P)+phi(Q) for all pairs:",
      all(phi(add(P, Q)) == (phi(P) + phi(Q)) % p for P in pts for Q in pts))

G, Q = pts[5], pts[40]               # a "discrete log" problem Q = [k]G
k = phi(Q) * pow(phi(G), -1, p) % p  # solved by one division
R = None
for _ in range(k): R = add(R, G)
print("G =", G, " Q =", Q, " k =", k, " [k]G == Q:", R == Q)
```

```text id="cusp-out"
nonsingular points, with O: 97
phi(P+Q) == phi(P)+phi(Q) for all pairs: True
G = (3, 30)  Q = (36, 75)  k = 63  [k]G == Q: True
```

</details>

<Quiz id="q1" />

## Montgomery and Edwards forms {#forms}

The short Weierstrass form is the reference form, but two other equations are common in practice because their formulas are faster or more uniform.

- A **Montgomery curve** has the equation $Bv^2 = u^3 + Au^2 + u$. Curve25519 has this form, and its $u$-coordinate alone supports a fast, regular method for computing multiples of a point.
- An **Edwards curve** has the equation $x^2 + y^2 = 1 + dx^2y^2$. When $d$ is not a square, its addition formula needs no special case for doubling or for the identity, which on this curve is the ordinary point $(0, 1)$.

These equations describe the same objects in other coordinates. A change of variables turns every Montgomery or Edwards curve into a short Weierstrass curve. In the other direction, a Weierstrass curve has a Montgomery form when it has a point of order 2 meeting one further condition, and an Edwards form when it has a point of order 4. The group, and the difficulty of its discrete logarithm, stay the same; only the formulas change. A later chapter returns to Curve25519.

## Adding two points with a chord {#chord}

A line meets a cubic curve in exactly three points, as long as a point where the line is tangent counts twice and $\mathcal{O}$ counts as the place where vertical lines meet the curve. This is a case of Bézout's theorem, and the whole group law grows out of it.

Take two points $P$ and $Q$ with different $x$-coordinates. The line through them meets the curve at a third point $R^*$, and the sum is the mirror image of that point in the $x$-axis:

$$P + Q = -R^*, \qquad \text{where } -(x, y) = (x, -y).$$

The top panel of Figure 2 shows this on the curve $y^2 = x^3 - 7x + 10$ with $P = (1, 2)$ and $Q = (3, 4)$. The line through them is $y = x + 1$. It meets the curve again at $R^* = (-3, -2)$, so $P + Q = (-3, 2)$.

![Two panels showing the curve y squared = x cubed minus 7x plus 10, a single branch. Top, the chord rule: an orange line through P = (1, 2) and Q = (3, 4) meets the curve again at R* = (minus 3, minus 2), drawn in red; a dashed vertical segment leads up to its mirror image P + Q = (minus 3, 2), drawn in green. Bottom, the tangent rule: the orange tangent at P = (1, 2) meets the curve again at R* = (minus 1, 4); a dashed vertical segment leads down to 2P = (minus 1, minus 4).](figures/chord-tangent.svg)

*Figure 2. The chord rule adds two points; the tangent rule doubles one.*

It is tempting to drop the reflection and define the sum as $R^*$ itself. That operation is commutative, but it has no identity element and it is not associative, so it does not make a group. The program in the [formulas section](#formulas) finds three points where its two bracketings disagree.

With the reflection, $\mathcal{O}$ becomes the identity. The vertical line through $P$ and $-P$ meets the curve at $P$, at $-P$ and at $\mathcal{O}$. So the third point is $\mathcal{O}$, whose mirror image is $\mathcal{O}$ again, and

$$P + (-P) = \mathcal{O}.$$

In the same way, the line through $P$ and $\mathcal{O}$ is the vertical line through $P$, whose third point is $-P$. Reflecting gives $P + \mathcal{O} = P$.

## Doubling with a tangent {#tangent}

To add $P$ to itself, let $Q$ slide along the curve towards $P$. The chord turns into the tangent at $P$, which touches the curve twice at $P$ and meets it once more at a point $R^*$, and then $[2]P = -R^*$. The slope of the tangent comes from differentiating $y^2 = x^3 + ax + b$ implicitly:

$$2y\,\frac{dy}{dx} = 3x^2 + a, \qquad \frac{dy}{dx} = \frac{3x^2 + a}{2y}.$$

At $P = (1, 2)$ on our curve the slope is $(3 - 7)/4 = -1$. The tangent $y = 3 - x$ meets the curve again at $R^* = (-1, 4)$, so $[2]P = (-1, -4)$, as the bottom panel of Figure 2 shows.

Two cases give $\mathcal{O}$ instead of a point in the plane, and code that forgets them divides by zero.

1. If $Q = -P$, the line is vertical and $P + Q = \mathcal{O}$.
2. If $P = Q$ and $y = 0$, the tangent is vertical and $[2]P = \mathcal{O}$. These points are exactly $(r, 0)$ for the real roots $r$ of the cubic, and each has order 2. On $y^2 = x^3 - x$ the three points $(-1, 0)$, $(0, 0)$ and $(1, 0)$ all have order 2.

Adding $P$ to itself repeatedly gives $[n]P = P + P + \cdots + P$ with $n$ terms. This operation is **scalar multiplication**, and every elliptic-curve scheme is built on it.

<Quiz id="q2" />

## The addition formulas {#formulas}

The geometry turns into two short formulas. Write $P = (x_1, y_1)$ and $Q = (x_2, y_2)$, and let $\lambda$ be the slope of the line:

$$
\lambda = \begin{cases}
\dfrac{y_2 - y_1}{x_2 - x_1} & \text{if } P \neq Q,\\[2ex]
\dfrac{3x_1^2 + a}{2y_1} & \text{if } P = Q.
\end{cases}
$$

The line is $y = \lambda x + \nu$ with $\nu = y_1 - \lambda x_1$. Substituting it into the curve equation and collecting terms gives

$$x^3 - \lambda^2 x^2 + (a - 2\lambda\nu)\,x + (b - \nu^2) = 0 .$$

The three roots of this cubic are the $x$-coordinates of the three intersection points: $x_1$, $x_2$ and the unknown $x_3$. By Vieta's formulas the roots of a monic cubic add up to minus the coefficient of $x^2$, so $x_1 + x_2 + x_3 = \lambda^2$. The third point lies on the line at height $\lambda x_3 + \nu$, and its reflection is the sum:

$$
\begin{aligned}
x_3 &= \lambda^2 - x_1 - x_2,\\
y_3 &= \lambda(x_1 - x_3) - y_1 .
\end{aligned}
$$

For doubling the same argument runs with the tangent line, which counts $x_1$ twice.

**Example.** Both points lie on $y^2 = x^3 - 7x + 10$, because $2^2 = 1 - 7 + 10$ and $4^2 = 27 - 21 + 10$. For $P + Q$ the slope is $\lambda = (4 - 2)/(3 - 1) = 1$, so $x_3 = 1 - 1 - 3 = -3$ and $y_3 = 1 \cdot (1 - (-3)) - 2 = 2$. Thus $P + Q = (-3, 2)$, and $2^2 = -27 + 21 + 10$ confirms it. For $[2]P$ the slope is $\lambda = (3 - 7)/4 = -1$, so $x_3 = 1 - 2 = -1$ and $y_3 = -1 \cdot (1 - (-1)) - 2 = -4$. Thus $[2]P = (-1, -4)$, and $16 = -1 + 7 + 10$.

The program below applies the formulas with exact fractions. Like every program in this series it is written for learning, and real systems use a vetted library.

```python title="ec_real.py"
# Chord-and-tangent addition on y^2 = x^3 - 7x + 10 with exact fractions.
from fractions import Fraction as F

a, b = -7, 10
O = None                                     # the point at infinity

def on_curve(P):
    return P is O or P[1] ** 2 == P[0] ** 3 + a * P[0] + b

def add(P, Q):
    if P is O: return Q
    if Q is O: return P
    (x1, y1), (x2, y2) = P, Q
    if x1 == x2 and y1 == -y2:               # vertical line: the sum is O
        return O
    if P == Q: lam = F(3 * x1 ** 2 + a, 2 * y1)    # tangent slope
    else:      lam = F(y2 - y1, x2 - x1)           # chord slope
    x3 = lam ** 2 - x1 - x2                  # third root, by Vieta
    return (x3, lam * (x1 - x3) - y1)        # reflected third point

def show(R): return "O" if R is O else "(%s, %s)" % R

P, Q = (F(1), F(2)), (F(3), F(4))
R = add(P, P)
for name, S in [("P+Q", add(P, Q)), ("2P", R), ("P+(-P)", add(P, (P[0], -P[1]))),
                ("(P+Q)+2P", add(add(P, Q), R)), ("P+(Q+2P)", add(P, add(Q, R)))]:
    print("%-9s = %-18s on curve: %s" % (name, show(S), on_curve(S)))
def star(U, V):                              # third intersection, never reflected
    x, y = add(U, V); return (x, -y)
print("without reflection, (P*Q)*2P == P*(Q*2P):", star(star(P, Q), R) == star(P, star(Q, R)))
```

```text id="real-out"
P+Q       = (-3, 2)            on curve: True
2P        = (-1, -4)           on curve: True
P+(-P)    = O                  on curve: True
(P+Q)+2P  = (13, 46)           on curve: True
P+(Q+2P)  = (13, 46)           on curve: True
without reflection, (P*Q)*2P == P*(Q*2P): False
```

The two bracketings $(P + Q) + [2]P$ and $P + (Q + [2]P)$ land on the same point $(13, 46)$, as associativity requires. The last line repeats the experiment for the operation without reflection, and there the two bracketings give different points.

**Cost.** One addition or doubling needs one inversion (for the division in $\lambda$) and two multiplications, plus one or two squarings and a few additions; the usual summary is $1I + 2M$. Over a finite field an inversion is far more expensive than a multiplication, and the [last section](#projective) shows how implementations avoid it.

<Quiz id="q3" />

## The group of points {#group}

> [!THEOREM] The group law
> For an elliptic curve $E$ over a field $K$, the set $E(K)$ of its points with coordinates in $K$, together with $\mathcal{O}$, is an abelian group under chord-and-tangent addition. The identity is $\mathcal{O}$ and the inverse of $(x, y)$ is $(x, -y)$.

Most of the axioms are quick to check. **Closure** holds because the formulas use only field operations, so the sum of two points with coordinates in $K$ again has coordinates in $K$. This is also why the formulas carry over to finite fields. The **identity** and **inverses** came out of the chord section. **Commutativity** holds because the line through $P$ and $Q$ is the line through $Q$ and $P$. **Associativity** is the hard axiom. A direct proof expands both sides of $(P + Q) + R = P + (Q + R)$ as rational functions, with many cases and pages of algebra, and the clean proof uses the theory of divisors on curves. This chapter takes it as given; the program above checked one instance.

The earlier chapters wrote groups multiplicatively, and elliptic-curve groups are written additively. The translation is mechanical.

| Multiplicative group | Elliptic-curve group |
|---|---|
| product $g \cdot h$ | sum $P + Q$ |
| identity 1 | identity $\mathcal{O}$ |
| inverse $g^{-1}$ | negative $-P$ |
| power $g^n$ | multiple $[n]P$ |
| generator $g$ of order $q$ | base point $G$ of order $q$ |
| logarithm: $k$ with $h = g^k$ | logarithm: $k$ with $Q = [k]G$ |

Every result from earlier chapters about groups and their cyclic subgroups (Lagrange's theorem, generators, Pohlig-Hellman, ElGamal) carries over through this table. Elliptic-curve ElGamal, for example, is ElGamal with each product replaced by a sum and each power by a multiple.

## The same formulas modulo a prime {#mod-p}

Cryptography needs finite groups, so the coordinates move from $\mathbb{R}$ to the field $\mathbb{F}_p$ of integers modulo a prime $p > 3$. The set $E(\mathbb{F}_p)$ consists of $\mathcal{O}$ and the pairs $(x, y)$ of integers modulo $p$ with

$$y^2 \equiv x^3 + ax + b \pmod p,$$

where $4a^3 + 27b^2 \not\equiv 0 \pmod p$. The formulas for $\lambda$, $x_3$ and $y_3$ stay exactly as they were, with each division read as multiplication by a modular inverse. The pictures lose their meaning, but the algebra behind them (lines, Vieta's formulas, the group law) holds in every field. Figure 3 plots the curve $y^2 = x^3 + 2x + 3$ over $\mathbb{F}_{97}$, the main example of the next sections.

![A square grid with x and y running from 0 to 96, holding the 99 points of the curve y squared = x cubed plus 2x plus 3 modulo 97 as blue dots, which look scattered at random. A dashed horizontal line at y = 48.5 is a mirror: every dot has a partner reflected in it. Thin orange segments, all parallel, show the line y = 4x + 39 wrapping around the grid; it passes through the black points P = (17, 10) and Q = (95, 31) and the red point R* = (1, 43). The green point P + Q = (1, 54) is the mirror image of R*.](figures/dots97.svg)

*Figure 3. A curve over a finite field is a set of dots, but lines and reflections still make sense.*

Two features of the real picture survive. The points come in pairs $(x, y)$ and $(x, p - y)$, because $-y \equiv p - y$, so the dots are symmetric about the horizontal line $y = 48.5$, which plays the part of the $x$-axis. And the line $y \equiv 4x + 39$ through $P$ and $Q$ wraps around the square and meets the curve in exactly one more point, $R^*$, whose mirror image is $P + Q$.

## Finding points {#finding-points}

Working modulo $p$ needs two operations besides addition and multiplication.

**Inversion.** Each slope needs an inverse modulo $p$. The [extended Euclidean algorithm](/gcd-and-modular-inverses#inverse) computes it in $O((\log p)^2)$ bit operations, and in Python it is `pow(d, -1, p)`.

**Square roots.** To find the points with a given $x$, compute $c = x^3 + ax + b \bmod p$ and ask whether $c$ is a square. [Euler's criterion](/gcd-and-modular-inverses#sqrt) answers with one exponentiation. If $c^{(p-1)/2} \equiv 1$, then $c$ is a nonzero square and there are two points $(x, \pm\sqrt{c})$. If $c = 0$ there is the single point $(x, 0)$. Otherwise $c^{(p-1)/2} \equiv -1$ and no point has this $x$.

**Example.** Take $y^2 = x^3 + x + 1$ over $\mathbb{F}_5$, whose squares are 0, 1 and 4. The table lists $c = x^3 + x + 1 \bmod 5$ for each $x$.

| $x$ | $c$ | square? | points |
|---|---|---|---|
| 0 | 1 | yes | $(0, 1)$, $(0, 4)$ |
| 1 | 3 | no | none |
| 2 | 1 | yes | $(2, 1)$, $(2, 4)$ |
| 3 | 1 | yes | $(3, 1)$, $(3, 4)$ |
| 4 | 4 | yes | $(4, 2)$, $(4, 3)$ |

That makes 8 points in the plane, and 9 with $\mathcal{O}$. Half of the nonzero residues are squares, so roughly half of the values of $x$ give two points and the rest give none. A curve over $\mathbb{F}_p$ therefore has about $p$ points.

<details><summary>Full program: the points over the field of 5 elements</summary>

```python title="points_f5.py"
# Find every point of y^2 = x^3 + x + 1 over the field of 5 elements.
# Euler's criterion decides whether c = x^3 + x + 1 is a square; for a
# field this small the square roots are found by trying every y.
p, a, b = 5, 1, 1
points = ["O"]
for x in range(p):
    c = (x ** 3 + a * x + b) % p
    e = pow(c, (p - 1) // 2, p)          # 1: square, p - 1: non-square, 0: c = 0
    roots = [y for y in range(p) if y * y % p == c]
    kind = {0: "zero", 1: "square", p - 1: "non-square"}[e]
    print("x = %d  c = %d  c^2 = %d  %-10s  y = %s" % (x, c, e, kind, roots))
    points += [(x, y) for y in roots]
print(len(points), "points:", points)
```

```text id="f5-out"
x = 0  c = 1  c^2 = 1  square      y = [1, 4]
x = 1  c = 3  c^2 = 4  non-square  y = []
x = 2  c = 1  c^2 = 1  square      y = [1, 4]
x = 3  c = 1  c^2 = 1  square      y = [1, 4]
x = 4  c = 4  c^2 = 1  square      y = [2, 3]
9 points: ['O', (0, 1), (0, 4), (2, 1), (2, 4), (3, 1), (3, 4), (4, 2), (4, 3)]
```

</details>

## Adding and doubling modulo 97 {#worked-97}

Take $E: y^2 = x^3 + 2x + 3$ over $\mathbb{F}_{97}$ with $P = (17, 10)$ and $Q = (95, 31)$. Both points lie on the curve. For $P$, $10^2 = 100 \equiv 3$ and $17^3 + 2 \cdot 17 + 3 = 4950 \equiv 3$. For $Q$, $31^2 = 961 \equiv 88$ and $95^3 + 2 \cdot 95 + 3 = 857568 \equiv 88$.

**Addition.** The slope is $\lambda = (31 - 10)/(95 - 17) = 21/78$. The inverse of 78 is 51, because $78 \cdot 51 = 3978 = 41 \cdot 97 + 1$, so $\lambda = 21 \cdot 51 = 1071 \equiv 4$. Then

$$
\begin{aligned}
x_3 &= 4^2 - 17 - 95 = -96 \equiv 1,\\
y_3 &= 4\,(17 - 1) - 10 = 54,
\end{aligned}
$$

and $P + Q = (1, 54)$. As a check, $54^2 = 2916 \equiv 6 = 1 + 2 + 3$.

**Doubling.** The numerator is $3 \cdot 17^2 + 2 = 869 \equiv 93$. The denominator $2 \cdot 10 = 20$ has inverse 34, since $20 \cdot 34 = 680 = 7 \cdot 97 + 1$, so $\lambda = 93 \cdot 34 = 3162 \equiv 58$. Then

$$
\begin{aligned}
x_3 &= 58^2 - 2 \cdot 17 = 3330 \equiv 32,\\
y_3 &= 58\,(17 - 32) - 10 = -880 \equiv 90,
\end{aligned}
$$

so $[2]P = (32, 90)$. Indeed $90^2 = 8100 \equiv 49$ and $32^3 + 64 + 3 = 32835 \equiv 49$.

The program repeats both computations and then counts the points by testing every pair $(x, y)$.

```python title="ec97.py"
# Point arithmetic on y^2 = x^3 + 2x + 3 over the field of 97 elements.
p, a, b = 97, 2, 3

def on_curve(P):
    return P is None or (P[1] ** 2 - (P[0] ** 3 + a * P[0] + b)) % p == 0

def add(P, Q):
    if P is None: return Q
    if Q is None: return P
    (x1, y1), (x2, y2) = P, Q
    if x1 == x2 and (y1 + y2) % p == 0: return None     # P + (-P) = O
    if P == Q: num, den = 3 * x1 * x1 + a, 2 * y1
    else:      num, den = y2 - y1, x2 - x1
    inv = pow(den, -1, p)                    # extended Euclid inside pow
    lam = num * inv % p
    print("  slope = %d / %d = %d * %d = %d" % (num % p, den % p, num % p, inv, lam))
    x3 = (lam * lam - x1 - x2) % p
    return (x3, (lam * (x1 - x3) - y1) % p)

P, Q = (17, 10), (95, 31)
for name, (U, V) in [("P+Q", (P, Q)), ("2P", (P, P))]:
    R = add(U, V)
    print(name, "=", R, " on curve:", on_curve(R))
N = 1 + sum(on_curve((x, y)) for x in range(p) for y in range(p))
print("points:", N, " trace t =", p + 1 - N, " |t| <= 2*sqrt(p):", (p + 1 - N) ** 2 <= 4 * p)
```

```text id="ec97-out"
  slope = 21 / 78 = 21 * 51 = 4
P+Q = (1, 54)  on curve: True
  slope = 93 / 20 = 93 * 34 = 58
2P = (32, 90)  on curve: True
points: 100  trace t = -2  |t| <= 2*sqrt(p): True
```

The curve has 100 points including $\mathcal{O}$. The next section explains why a number this close to 97 was to be expected.

## Hasse's theorem {#hasse}

Each $x$ gives 0, 1 or 2 points, and on average one, so $\#E(\mathbb{F}_p)$ should be near $p + 1$, where the extra 1 is $\mathcal{O}$. Helmut Hasse proved in 1933 that it is always near.

> [!THEOREM] Hasse's theorem
> For every elliptic curve $E$ over $\mathbb{F}_p$,
> $$\bigl|\#E(\mathbb{F}_p) - (p + 1)\bigr| \le 2\sqrt{p}.$$

The difference is called the **trace of Frobenius**, $t = p + 1 - \#E(\mathbb{F}_p)$, and the theorem says $|t| \le 2\sqrt{p}$. For $p = 97$ we have $2\sqrt{97} \approx 19.7$, so every curve over $\mathbb{F}_{97}$ has between 78.3 and 117.7 points, that is, from 79 to 117. Our curve has 100, so $t = 97 + 1 - 100 = -2$. The curve over $\mathbb{F}_5$ has 9 points, so $t = -3$, within the bound $2\sqrt{5} \approx 4.47$. For a 256-bit prime the order lies within about $2^{129}$ of $p$. That window is tiny compared with $p$, so the number of points is essentially the size of the field.

The bound is tight. Deuring showed, and Waterhouse extended the result to fields of prime-power order, that every integer $t$ with $|t| \le 2\sqrt{p}$ is the trace of some curve over $\mathbb{F}_p$. For curves chosen at random, the traces approximately follow the **Sato-Tate law**, also called the semicircle law. They cluster near 0, with density proportional to $\sqrt{4p - t^2}$, which falls to zero at the Hasse bound. Figure 4 shows this for 20000 random curves modulo 1009.

![A histogram of the trace t for 20000 random curves modulo 1009, with 15 bars, each covering 9 consecutive values of t, from minus 67 to 67. Dashed red vertical lines mark the Hasse bound at about minus 63.5 and 63.5. The bars are tallest near the middle and much shorter at the two ends. An orange curve, the semicircle law, runs close to the tops of the bars, with individual bars a little above or below it.](figures/traces.svg)

*Figure 4. Traces of random curves fill the Hasse interval and pile up in the middle, following the semicircle law.*

<Quiz id="q4" />

## Counting points on large curves {#counting}

For $p = 97$ the program simply tried every pair. Testing each $x$ with Euler's criterion would still take $O(p)$ steps, which is hopeless for $p \approx 2^{256}$. Yet a designer must know the exact order before trusting a curve, because, as the [next section](#structure) explains, the order decides whether the discrete logarithm is hard.

René Schoof published a polynomial-time algorithm in 1985. It finds $t$ modulo many small primes $\ell$ and combines the residues with the [Chinese remainder theorem](/euler-fermat-and-the-crt#crt). Since $t$ lies in an interval of width $4\sqrt{p}$, the residue determines $t$ once the product of the primes exceeds $4\sqrt{p}$. For a 256-bit prime the primes up to about 100 are enough. With fast arithmetic, Schoof's algorithm takes about $O((\log p)^5)$ bit operations. Improvements by Elkies and Atkin, which give the **SEA** algorithm, bring this down to about $O((\log p)^4)$ and make counting the points of a 256-bit curve routine. Point counting is a cost paid once, when the curve is generated, and never during a protocol.

> [!DEEPER] Going deeper: how Schoof finds t modulo ℓ
> The Frobenius map $\pi(x, y) = (x^p, y^p)$ fixes every point with coordinates in $\mathbb{F}_p$, but it moves points whose coordinates lie in extension fields. On every point of the curve it satisfies
> $$\pi^2 - [t]\,\pi + [p] = 0,$$
> which is where the name "trace of Frobenius" comes from. Schoof restricts this identity to the $\ell$-torsion points, those with $[\ell]P = \mathcal{O}$. Their $x$-coordinates are the roots of the division polynomial $\psi_\ell$, whose degree is about half of $\ell^2$. Working with polynomials modulo $\psi_\ell$ and the curve equation, he computes $\pi^2(P) + [p \bmod \ell]P$ for a generic $\ell$-torsion point $P$ and compares it with $[\tau]\pi(P)$ for $\tau = 0, 1, \dots, \ell - 1$. The match gives $t \bmod \ell$. Elkies primes, for which $\pi$ has an eigenvector in the $\ell$-torsion, allow a factor of $\psi_\ell$ of degree only $(\ell - 1)/2$, which is the main saving in SEA.

## Group structure and the cofactor {#structure}

Hasse's theorem fixes the size of the group, and a second theorem limits its shape: $E(\mathbb{F}_p)$ is either cyclic, $\mathbb{Z}_n$, or a product $\mathbb{Z}_{n_1} \times \mathbb{Z}_{n_2}$ of two cyclic groups with $n_1 \mid n_2$. The program below finds the largest order of any point on four small curves. When that order equals the number of points $N$, some point generates the whole group, so the group is cyclic. The column $q$ is the largest prime factor of $N$, and $k$ is used in the [next section](#supersingular).

```python title="structure.py"
# Point orders on four small curves y^2 = x^3 + ax + b over F_p.
def group(p, a, b):
    pts = [(x, y) for x in range(p) for y in range(p) if (y * y - x**3 - a * x - b) % p == 0]
    def add(P, Q):
        if P is None: return Q
        (x1, y1), (x2, y2) = P, Q
        if x1 == x2 and (y1 + y2) % p == 0: return None
        lam = ((3 * x1 * x1 + a) * pow(2 * y1, -1, p) if P == Q
               else (y2 - y1) * pow(x2 - x1, -1, p)) % p
        x3 = (lam * lam - x1 - x2) % p
        return (x3, (lam * (x1 - x3) - y1) % p)
    def order(P):                         # add P to itself until O appears
        n, R = 1, P
        while R is not None: R, n = add(R, P), n + 1
        return n
    return len(pts) + 1, max(order(P) for P in pts)

def largest_prime_factor(n):
    return max(d for d in range(2, n + 1) if n % d == 0 and all(d % e for e in range(2, d)))

for p, a, b in [(5, 1, 1), (17, 2, 2), (97, 2, 3), (67, 1, 0)]:
    N, top = group(p, a, b)
    q = largest_prime_factor(N)
    k = next(k for k in range(1, q) if pow(p, k, q) == 1)   # q divides p^k - 1
    print("p=%-2d a=%d b=%d  N=%-3d t=%-2d  largest order %-2d  q=%-2d  k=%d"
          % (p, a, b, N, p + 1 - N, top, q, k))
```

```text id="structure-out"
p=5  a=1 b=1  N=9   t=-3  largest order 9   q=3   k=2
p=17 a=2 b=2  N=19  t=-1  largest order 19  q=19  k=9
p=97 a=2 b=3  N=100 t=-2  largest order 50  q=5   k=4
p=67 a=1 b=0  N=68  t=0   largest order 68  q=17  k=2
```

- The curve over $\mathbb{F}_5$ has a point of order 9, so its group is $\mathbb{Z}_9$. The other candidate, $\mathbb{Z}_3 \times \mathbb{Z}_3$, has no element of order 9.
- The curve $y^2 = x^3 + 2x + 2$ over $\mathbb{F}_{17}$ has 19 points. As 19 is prime, any point except $\mathcal{O}$ has order 19 and generates the group.
- The curve over $\mathbb{F}_{97}$ has 100 points, but no point has order above 50. Its group is $\mathbb{Z}_2 \times \mathbb{Z}_{50}$, which fits the theorem because 2 divides 50.

For cryptography the important number is $q$. The [Pohlig-Hellman algorithm](/groups-for-cryptography#pohlig-hellman) splits a discrete logarithm into one smaller problem for each prime factor of the group order, so the attacker's work is set by the largest prime factor. That makes the curve over $\mathbb{F}_{97}$ worthless for cryptography: $100 = 2^2 \cdot 5^2$, and its hardest piece is a logarithm in a group of order 5. Hasse's theorem guarantees the size of the group and says nothing about its factors.

Curves for cryptography are therefore chosen with $N = hq$, where $q$ is a large prime and $h$ is a small **cofactor**. The NIST curves such as P-256 have $h = 1$. Curves that also have a Montgomery or Edwards form always have an order divisible by 4, and they use $h = 4$ or $h = 8$; Curve25519 has $h = 8$ and was found by searching for the smallest coefficient that gave an order of this shape. Protocols then work in the subgroup of prime order $q$ generated by a base point $G$.

<Quiz id="q5" />

## Supersingular and ordinary curves {#supersingular}

A curve over $\mathbb{F}_p$ with $p > 3$ is **supersingular** when $t = 0$, so that it has exactly $p + 1$ points, and **ordinary** otherwise. The last row of the program is the supersingular curve $y^2 = x^3 + x$ over $\mathbb{F}_{67}$, with 68 points.

Supersingular curves are weak for schemes that rely on the discrete logarithm. A **pairing** (the Weil or Tate pairing) maps the subgroup of order $q$ into the multiplicative group of the extension field $\mathbb{F}_{p^k}$. Here $k$, the **embedding degree**, is the smallest exponent with $q \mid p^k - 1$. The MOV attack of Menezes, Okamoto and Vanstone carries the elliptic-curve logarithm along this map into that field, where index-calculus methods solve it in subexponential time. Supersingular curves have $k \le 6$, and over a prime field $p > 3$ they have $k = 2$, so a curve over a 256-bit field turns into a logarithm in a field of only about 512 bits.

The last column of the program shows the difference on a small scale. For the supersingular curve, $q = 17$ already divides $67^2 - 1$. For the ordinary curve over $\mathbb{F}_{17}$, with $q = 19$, the first power that works is the ninth. On ordinary curves of cryptographic size, $k$ is so large that the field $\mathbb{F}_{p^k}$ is far too big to work in, which is why standard elliptic-curve cryptography uses ordinary curves. Supersingular curves still have uses: pairing-based cryptography needs a small embedding degree and chooses such curves, or special ordinary curves, on purpose.

<Quiz id="q6" />

## Binary curves and extension fields {#binary}

Fields of characteristic 2 need a different equation, because the short form divides by 2. Over $\mathbb{F}_{2^m}$ the standard ordinary curve is

$$y^2 + xy = x^3 + ax^2 + b, \qquad b \neq 0,$$

and $b \neq 0$ is exactly the condition for it to be nonsingular. Arithmetic in [binary fields](/finite-fields#binary-fields) is XOR and shifting with no carries, which made these curves attractive for FPGAs and ASICs. NIST standardised a family of them, with names such as B-163 and K-233.

They have since fallen out of favour. In 2002 Gaudry, Hess and Smart showed that for some binary curves over fields of composite degree, Weil descent (the GHS attack) moves the logarithm onto a hyperelliptic curve defined over a smaller field, a setting in which index-calculus methods work. The standardised curves were not broken by it, but the extra structure made cryptographers wary. Meanwhile software for prime fields became just as fast, and the SafeCurves criteria of Bernstein and Lange accept no binary curve. NIST deprecated the binary curves when it revised SP 800-186 in 2023.

Extension fields $\mathbb{F}_{p^k}$ with $k > 1$ appear mainly in pairing-based cryptography, where the pairing takes values in such a field. An element of $\mathbb{F}_{p^2}$ is a pair $a_0 + a_1 i$, and Karatsuba's trick multiplies two of them with 3 base-field multiplications instead of 4. It computes $a_0 b_0$, $a_1 b_1$ and $(a_0 + a_1)(b_0 + b_1)$, and recovers the cross term $a_0 b_1 + a_1 b_0$ by subtracting the first two from the third.

## Sending a point {#compression}

A point on a curve over a 256-bit field consists of two 32-byte coordinates. The SEC 1 standard encodes it **uncompressed** as the byte 04 followed by $x$ and $y$, which takes 65 bytes. But $y$ is one of the two square roots of $x^3 + ax + b$, and the two roots $y$ and $p - y$ have opposite parity because $p$ is odd. So the **compressed** encoding sends $x$ with a prefix byte that records the parity, 02 for even $y$ and 03 for odd $y$, which takes 33 bytes.

To decompress, compute $c = x^3 + ax + b$ and a square root of $c$. When $p \equiv 3 \pmod 4$ the root has the closed form $y = c^{(p+1)/4} \bmod p$ from the [square-roots section](/gcd-and-modular-inverses#sqrt). If $y^2 \not\equiv c$, the value $x$ belongs to no point and the input must be rejected. If the parity of $y$ disagrees with the prefix, replace $y$ by $p - y$. When $p \equiv 1 \pmod 4$ the closed form does not apply, and a general square-root method such as the Tonelli-Shanks algorithm is needed.

The program checks this on the base point of P-256, a standard curve over a 256-bit prime with $p \equiv 3 \pmod 4$, using the coordinates published in its standard.

```python title="compress.py"
# Compress and decompress the base point G of P-256 (parameters from SP 800-186).
def h(s): return int(s.replace(" ", ""), 16)   # hex, grouped as the standard prints it
p = 2**256 - 2**224 + 2**192 + 2**96 - 1
a = p - 3
b = h("5ac635d8 aa3a93e7 b3ebbd55 769886bc 651d06b0 cc53b0f6 3bce3c3e 27d2604b")
Gx = h("6b17d1f2 e12c4247 f8bce6e5 63a440f2 77037d81 2deb33a0 f4a13945 d898c296")
Gy = h("4fe342e2 fe1a7f9b 8ee7eb4a 7c0f9e16 2bce3357 6b315ece cbb64068 37bf51f5")
assert (Gy * Gy - (Gx**3 + a * Gx + b)) % p == 0, "G is not on the curve"

def encode(x, y, compressed):
    if compressed:
        return bytes([2 + (y & 1)]) + x.to_bytes(32, "big")   # 02 even, 03 odd
    return b"\x04" + x.to_bytes(32, "big") + y.to_bytes(32, "big")

def decompress(data):
    x = int.from_bytes(data[1:], "big")
    c = (x**3 + a * x + b) % p
    y = pow(c, (p + 1) // 4, p)          # a square root, because p % 4 == 3
    assert y * y % p == c, "x is not the x-coordinate of a point"
    if (y & 1) != data[0] - 2:
        y = p - y                        # take the other root
    return x, y

full, short = encode(Gx, Gy, False), encode(Gx, Gy, True)
print("p mod 4 =", p % 4)
print("uncompressed:", len(full), "bytes, starts", full[:3].hex())
print("compressed:  ", len(short), "bytes, starts", short[:3].hex())
print("decompressed y equals Gy:", decompress(short) == (Gx, Gy))
```

```text id="compress-out"
p mod 4 = 3
uncompressed: 65 bytes, starts 046b17
compressed:   33 bytes, starts 036b17
decompressed y equals Gy: True
```

The published $y$-coordinate of the base point is odd, so its compressed form starts with 03. Compression almost halves the size of a public key, at the price of one modular exponentiation to decompress it.

<Quiz id="q7" />

## Projective coordinates {#projective}

Every affine addition needs an inversion, and an inversion modulo a prime typically costs as much as 20 to 100 multiplications. Computing $[k]P$ for a 256-bit $k$ takes hundreds of additions and doublings, so implementations postpone the divisions. They store a point as three or four numbers and divide only once, at the end.

- **Homogeneous** (projective) coordinates $(X : Y : Z)$ stand for the point $x = X/Z$, $y = Y/Z$.
- **Jacobian** coordinates $(X : Y : Z)$ stand for $x = X/Z^2$, $y = Y/Z^3$.
- **Extended** coordinates $(X : Y : T : Z)$, used with Edwards curves, stand for $x = X/Z$, $y = Y/Z$ and carry the extra value $T = XY/Z$.

Many triples name the same point, since scaling by any nonzero $\mu$ (with the matching powers of $\mu$) changes nothing, and on a Weierstrass curve the point at infinity gets a representation of its own with $Z = 0$ (the identity of an Edwards curve is the ordinary point $(0, 1)$ and needs none). Clearing denominators in the affine formulas gives formulas with only multiplications ($M$) and squarings ($S$). One inversion at the end converts the result back to $(x, y)$.

| Coordinates | Doubling | Addition |
|---|---|---|
| affine | $1I + 2M$ | $1I + 2M$ |
| homogeneous | $5M + 6S$ | $12M + 2S$ |
| Jacobian | $1M + 8S$ | $11M + 5S$ |
| extended (Edwards) | $4M + 4S$ | $8M$ |

With the common estimates $S \approx 0.8M$ and an inversion at the cheap end, $I \approx 20M$, a Jacobian doubling costs about $7.4M$, against at least $22M$ for an affine one. The coordinate system is purely an implementation choice: it represents the same group element and gives the same final answer. The program in the box implements the Jacobian formulas, counts their multiplications and squarings, and computes $[10]P$ on the curve modulo 97 with a single inversion.

<details><summary>Full program: Jacobian coordinates with an operation count</summary>

```python title="jacobian.py"
# Jacobian coordinates (X : Y : Z) stand for the affine point (X/Z^2, Y/Z^3).
# Doubling and addition need no inversion; the counters record field
# multiplications (M) and squarings (S). Curve y^2 = x^3 + 2x + 3 mod 97.
p, a = 97, 2
cost = {"M": 0, "S": 0, "I": 0}
def mul(u, v): cost["M"] += 1; return u * v % p
def sqr(u):    cost["S"] += 1; return u * u % p
def inv(u):    cost["I"] += 1; return pow(u, -1, p)

def double(P):                           # 1M + 8S (multiplying by a is not counted)
    X, Y, Z = P
    XX, YY, ZZ = sqr(X), sqr(Y), sqr(Z)
    YYYY = sqr(YY)
    S = 2 * (sqr(X + YY) - XX - YYYY) % p
    M = (3 * XX + a * sqr(ZZ)) % p
    T = (sqr(M) - 2 * S) % p
    return T, (mul(M, S - T) - 8 * YYYY) % p, (sqr(Y + Z) - YY - ZZ) % p

def add(P, Q):                           # 11M + 5S, for P != +-Q
    (X1, Y1, Z1), (X2, Y2, Z2) = P, Q
    Z1Z1, Z2Z2 = sqr(Z1), sqr(Z2)
    U1, U2 = mul(X1, Z2Z2), mul(X2, Z1Z1)
    S1, S2 = mul(mul(Y1, Z2), Z2Z2), mul(mul(Y2, Z1), Z1Z1)
    H, r = (U2 - U1) % p, 2 * (S2 - S1) % p
    I = sqr(2 * H); J = mul(H, I); V = mul(U1, I)
    X3 = (sqr(r) - J - 2 * V) % p
    Y3 = (mul(r, V - X3) - 2 * mul(S1, J)) % p
    return X3, Y3, mul((sqr(Z1 + Z2) - Z1Z1 - Z2Z2) % p, H)

def to_affine(P):                        # the one inversion
    X, Y, Z = P
    zi = inv(Z); zi2 = sqr(zi)
    return mul(X, zi2), mul(mul(Y, zi2), zi)

P, Q = (17, 10, 1), (95, 31, 1)
for name, f in [("2P", lambda: double(P)), ("P+Q", lambda: add(P, Q))]:
    for k in cost: cost[k] = 0
    R = f()
    print("%-3s Jacobian %s cost %dM + %dS" % (name, R, cost["M"], cost["S"]), end="  ")
    print("-> affine", to_affine(R))

for k in cost: cost[k] = 0
R, G = P, P                              # 2P, 3P, ..., 10P with no inversion until the end
for _ in range(9): R = add(R, G) if R != G else double(R)
print("10P =", to_affine(R), " inversions used:", cost["I"])
```

```text id="jacobian-out"
2P  Jacobian (93, 66, 20) cost 1M + 8S  -> affine (32, 90)
P+Q Jacobian (86, 68, 59) cost 11M + 5S  -> affine (1, 54)
10P = (80, 87)  inversions used: 1
```

</details>

The Jacobian results convert back to $(32, 90)$ and $(1, 54)$, the points computed by hand, and the nine steps from $P$ to $[10]P$ used one inversion where affine arithmetic would have used nine.

<Quiz id="q8" />

## A curve to try by hand {#exercise}

The curve $y^2 = x^3 + 2x + 2$ over $\mathbb{F}_{17}$ has 19 points. Check that $P = (5, 1)$ lies on it, compute $[2]P$, and check that 19 points is allowed by Hasse's theorem. What is the cofactor?

> [!SOLUTION] Show solution
> 1. $5^3 + 2 \cdot 5 + 2 = 137 = 8 \cdot 17 + 1$ and $1^2 = 1$, so $P$ is on the curve.
> 2. The slope is $\lambda = (3 \cdot 5^2 + 2)/(2 \cdot 1) = 77/2$. Since $77 = 4 \cdot 17 + 9$, the numerator is 9, and $2^{-1} = 9$ because $2 \cdot 9 = 18 \equiv 1$. So $\lambda = 9 \cdot 9 = 81 \equiv 13$.
> 3. $x_3 = 13^2 - 2 \cdot 5 = 159 = 9 \cdot 17 + 6$, so $x_3 = 6$, and $y_3 = 13\,(5 - 6) - 1 = -14 \equiv 3$. Hence $[2]P = (6, 3)$. Check: $3^2 = 9$ and $6^3 + 2 \cdot 6 + 2 = 230 = 13 \cdot 17 + 9$.
> 4. Here $p + 1 = 18$ and $2\sqrt{17} \approx 8.25$, so Hasse allows from 10 to 26 points. The count 19 is inside, with $t = -1$.
> 5. Since 19 is prime, Lagrange's theorem allows only the orders 1 and 19. So $P$ generates the whole group, and the cofactor is 1.

This group has only 19 elements, and its discrete logarithm can be found by listing $P, [2]P, [3]P, \dots$ until the target appears. The [next chapter](/ecdlp-and-scalar-multiplication) asks how hard the same problem is when the group has about $2^{256}$ elements, and how $[k]P$ is computed when $k$ has 256 bits.
