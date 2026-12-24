---
title: "The GCD, the Extended Euclidean Algorithm and Modular Inverses"
slug: "gcd-and-modular-inverses"
date: "2026-12-24"
updated: "2026-12-24"
description: "Greatest common divisors and Euclid's algorithm, why it is fast and where it is slowest, the binary GCD, Bezout's identity and the extended algorithm that finds modular inverses, the RSA private exponent, square roots modulo a prime, and when a factor may be cancelled."
tags: [cryptography, gcd, euclidean-algorithm, extended-euclid, bezout, modular-inverse, rsa, quadratic-residues]
series: "cryptography"
series_order: 4
teaches: [crypto-divisibility-and-gcd, crypto-euclidean-algorithm, crypto-euclid-step-bound, crypto-binary-gcd, crypto-bezout-identity, crypto-extended-euclid, crypto-modular-inverse, crypto-rsa-private-exponent, crypto-quadratic-residues, crypto-modular-square-roots, crypto-cancellation-law]
mentions: [lame-theorem, fibonacci-numbers, tonelli-shanks, point-compression, euler-totient, units-mod-n]
prerequisites: [modular-arithmetic]
merged_from: []
---

Here is a small RSA key in the making. Take the primes $p = 61$ and $q = 53$, so the public modulus is $n = pq = 3233$. A later chapter explains why the key generator also needs the number $(p-1)(q-1) = 60 \cdot 52 = 3120$, and why the public exponent $e = 17$ must share no factor with it. The private key is the number $d$ with

$$17d \equiv 1 \pmod{3120}.$$

Trying $d = 1, 2, 3, \dots$ would find it here, but real moduli have hundreds of digits and no search could finish. This chapter builds the tool that finds $d$ in a handful of divisions: the greatest common divisor, Euclid's algorithm for computing it, and the extended form of that algorithm, which turns a gcd of 1 into a modular inverse. Along the way it answers two questions the [modular arithmetic](/modular-arithmetic) chapter left open, namely which elements can be divided by and when a factor may be cancelled, and it ends with square roots modulo a prime, which elliptic-curve systems need.

## Divisibility and the greatest common divisor {#gcd}

> [!DEFINITION] Divisibility, gcd and coprimality
> For integers $a$ and $b$, **$a$ divides $b$**, written $a \mid b$, when $b = ka$ for some integer $k$. When $a$ and $b$ are not both 0, their **greatest common divisor** $\gcd(a, b)$ is the largest positive integer dividing each of them. By convention $\gcd(0, 0) = 0$. The numbers $a$ and $b$ are **coprime** when $\gcd(a, b) = 1$.

The divisors of 12 are 1, 2, 3, 4, 6 and 12, and the divisors of 18 are 1, 2, 3, 6, 9 and 18. The two lists share 1, 2, 3 and 6, so $\gcd(12, 18) = 6$. Figure 1 draws the two lists as overlapping regions. The pair 15 and 28 shares only the divisor 1, so they are coprime even though neither is prime. Every integer divides 0, because $0 = 0 \cdot a$, so the common divisors of 0 and 7 are the divisors of 7 and $\gcd(0, 7) = 7$.

![Two overlapping ovals. The left oval, labelled divisors of 12, holds 4 and 12 on its own; the right oval, labelled divisors of 18, holds 9 and 18 on its own. The shared middle region holds 1, 2, 3 and 6, and 6 is circled and marked as the gcd.](figures/divisors.svg)

*Figure 1. The common divisors of 12 and 18 are the overlap. The gcd is its largest element.*

A few rules make gcds easy to reason about.

- The order does not matter: $\gcd(a, b) = \gcd(b, a)$. Signs do not matter either, since $d \mid a$ exactly when $d \mid -a$.
- Zero is neutral: $\gcd(a, 0) = |a|$.
- Subtracting one number from the other keeps the gcd: $\gcd(a, b) = \gcd(a, b - a)$. Repeating the subtraction gives $\gcd(a, b) = \gcd(a, b \bmod a)$.
- Every common divisor of $a$ and $b$ divides $\gcd(a, b)$. In Figure 1 the common divisors 1, 2, 3 and 6 all divide 6. The gcd is therefore the greatest common divisor in two senses: it is the largest, and every other common divisor is one of its divisors.
- **Euclid's lemma.** If a prime $p$ divides a product $ab$, then $p \mid a$ or $p \mid b$. The prime matters: $6 \mid 4 \cdot 9$, yet 6 divides neither 4 nor 9.

The subtraction rule holds because a number that divides $a$ and $b$ also divides $b - a$, and a number that divides $a$ and $b - a$ also divides their sum $b$. The two pairs therefore have exactly the same common divisors, and so the same largest one. The fourth and fifth rules need a tool from later in the chapter, and the proofs appear in the section on [Bezout's identity](#extended).

There is another way to see the gcd. Form every number $12x + 18y$ with integers $x$ and $y$. Each is a multiple of 6, since 6 divides both terms, and 6 itself appears, as $12 \cdot (-1) + 18 \cdot 1$. So 6 is the smallest positive number of that form. This is true for every pair, and it is the fact that will produce modular inverses.

<Quiz id="q1" />

## Euclid's algorithm {#euclid}

Listing divisors is hopeless for numbers with hundreds of digits, because nobody can factor them. Euclid's algorithm needs no factorisation at all. It rests on one identity, the subtraction rule above written with the larger number first:

$$\gcd(a, b) = \gcd(b,\; a \bmod b).$$

To see why it holds, write $a = qb + r$ with $r = a \bmod b$. A common divisor of $a$ and $b$ divides $r = a - qb$, and a common divisor of $b$ and $r$ divides $a = qb + r$. The pairs $(a, b)$ and $(b, r)$ have the same common divisors, so they have the same gcd. Replacing $(a, b)$ by $(b, r)$ makes the numbers smaller while keeping the answer, and repeating the step until the second number is 0 leaves $\gcd(g, 0) = g$.

> [!DEFINITION] Euclid's algorithm
> While $b \ne 0$: let $r = a \bmod b$, then set $a \leftarrow b$ and $b \leftarrow r$. When $b = 0$, return $a$.

The algorithm stops because each remainder is smaller than the divisor before it, $0 \le r < b$, and non-negative integers cannot keep getting smaller forever, so the remainders reach 0. For 252 and 105 it takes three divisions:

$$
\begin{aligned}
252 &= 2 \cdot 105 + 42,\\
105 &= 2 \cdot 42 + 21,\\
42 &= 2 \cdot 21 + 0.
\end{aligned}
$$

The last non-zero remainder, 21, is the gcd. The algorithm appears in Euclid's *Elements* from about 300 BCE, where it is stated for lengths of line segments, and it is among the oldest algorithms still in daily use.

```python title="euclid.py"
from math import gcd


def euclid(a, b, trace=False):
    """Greatest common divisor by repeated division with remainder."""
    a, b = abs(a), abs(b)
    while b != 0:
        q, r = divmod(a, b)
        if trace:
            print(f"  {a} = {q}*{b} + {r}")
        a, b = b, r
    return a


print("gcd(252, 105):")
print("  result", euclid(252, 105, trace=True))
for a, b in [(12, 18), (15, 28), (0, 7), (0, 0), (-12, 18)]:
    assert euclid(a, b) == gcd(a, b)          # the standard library agrees
    print(f"gcd({a}, {b}) = {euclid(a, b)}")
```

```text output-of="euclid"
gcd(252, 105):
  252 = 2*105 + 42
  105 = 2*42 + 21
  42 = 2*21 + 0
  result 21
gcd(12, 18) = 6
gcd(15, 28) = 1
gcd(0, 7) = 7
gcd(0, 0) = 0
gcd(-12, 18) = 6
```

The function takes absolute values first, so negative inputs give the same answer as positive ones, and the pair (0, 0) falls straight through the loop and returns the conventional 0. The order of the inputs does not matter either: if $a < b$, the first division has quotient 0 and simply swaps them.

<Quiz id="q2" />

## How many steps Euclid needs {#steps}

A cryptographic library runs this loop on numbers of 2048 bits or more, so the number of divisions matters. Two pictures explain why it is small.

The first is Euclid's own. Draw a $252 \times 105$ rectangle and cut off the largest squares that fit, which have side 105. Two of them fit, because $\lfloor 252/105 \rfloor = 2$, and they leave a $105 \times 42$ strip. Cut that strip into squares of side 42 and repeat. Each division in the algorithm is one round of cutting: the quotient counts the squares and the remainder is the width of the strip left over. The squares in the last round tile their strip exactly, and their side is the gcd, because a square of that side tiles every square cut before it.

![A 252 by 105 rectangle tiled by squares. Two large squares of side 105 fill the left part. The remaining strip, 42 wide and 105 tall, holds two squares of side 42 stacked on top of each other and below them two squares of side 21 side by side. Under the rectangle are the three division equations of Euclid's algorithm.](figures/tiling.svg)

*Figure 2. Euclid's algorithm as tiling. The smallest square, of side 21, measures every square above it.*

The second picture explains the speed. In every step the remainder is less than half of the number being divided: $a \bmod b < a/2$ whenever $b \le a$. If $b \le a/2$, the remainder is smaller than $b$ and so smaller than $a/2$. If $b > a/2$, the quotient is 1 and the remainder is $a - b < a/2$. After two steps the larger of the pair has at least halved, so the algorithm needs at most about $2\log_2 b$ divisions. Stated precisely, for $b \ge 1$ the number of divisions is at most

$$2\lfloor \log_2 b \rfloor + 1.$$

For 252 and 105 the bound allows 13 divisions and the algorithm uses 3.

**The slowest inputs.** Large quotients make the numbers shrink fast, so the slowest case is the one in which every quotient is 1. Running the step backwards from the end, $(1, 0)$, and always choosing quotient 1 builds the Fibonacci numbers $1, 1, 2, 3, 5, 8, 13, 21, \dots$, in which each number is the sum of the two before. Consecutive Fibonacci numbers are the worst inputs of their size:

$$
\begin{aligned}
21 &= 1 \cdot 13 + 8, & 13 &= 1 \cdot 8 + 5,\\
8 &= 1 \cdot 5 + 3, & 5 &= 1 \cdot 3 + 2,\\
3 &= 1 \cdot 2 + 1, & 2 &= 2 \cdot 1 + 0.
\end{aligned}
$$

That is 6 divisions for two-digit inputs, with every quotient 1 except the last, which cannot be 1 because the final remainder is 0. Gabriel Lamé proved in 1844 that the number of divisions never exceeds 5 times the number of decimal digits of the smaller input. His argument compares the remainders with Fibonacci numbers, which grow by a factor of about 1.618 per step, and it is one of the earliest analyses of an algorithm's running time.

The program below counts divisions, compares them with both bounds, and then searches every pair $1 \le b < a \le 1000$ for the slowest one. The winner is the Fibonacci pair (987, 610).

<details><summary>Full program: counting Euclid's steps</summary>

```python title="steps.py"
def steps(a, b):
    """Number of divisions Euclid's algorithm performs on (a, b)."""
    n = 0
    while b:
        a, b = b, a % b
        n += 1
    return n


fib = [1, 1]                                   # F1, F2, F3, ...
while len(fib) < 16:
    fib.append(fib[-1] + fib[-2])

print("pair          steps  bound  Lame")
for a, b in [(252, 105), (21, 13), (fib[15], fib[14])]:
    bound = 2 * (b.bit_length() - 1) + 1       # 2*floor(log2 b) + 1
    lame = 5 * len(str(b))                     # 5 * decimal digits of b
    assert steps(a, b) <= bound and steps(a, b) <= lame
    print(f"({a}, {b})".ljust(14), f"{steps(a, b):5} {bound:6} {lame:5}")

worst = max(steps(a, b) for a in range(2, 1001) for b in range(1, a))
pairs = [(a, b) for a in range(2, 1001) for b in range(1, a) if steps(a, b) == worst]
print("most steps for 1 <= b < a <= 1000:", worst, "at", pairs)
```

```text output-of="steps"
pair          steps  bound  Lame
(252, 105)         3     13    15
(21, 13)           6      7    10
(987, 610)        14     19    15
most steps for 1 <= b < a <= 1000: 14 at [(987, 610)]
```

</details>

The pair (987, 610) needs 14 divisions, close to Lamé's limit of 15 for a three-digit input, while a typical pair of that size needs far fewer.

<Quiz id="q3" />

## Cost in bits and the binary GCD {#binary-gcd}

For $k$-bit inputs the loop runs $O(k)$ times. Each step is a division of numbers with up to $k$ bits, but the cost of a schoolbook division depends on the length of its quotient, and the quotient lengths across the whole run add up to about $k$ bits. The total cost is therefore $O(k^2)$ bit operations, the same order as a single schoolbook multiplication. Asymptotically faster gcd algorithms exist, building on Schönhage's 1971 method, with total cost $O(k \log^2 k \log\log k)$ bit operations, and big-number libraries switch to them for very large inputs. For an RSA-size modulus of 2048 bits, the plain quadratic algorithm already takes only a few microseconds on a current processor.

Division is the most expensive of the basic operations, and in hardware it is the hardest to build. Josef Stein's **binary GCD** of 1967 needs only shifts, subtractions and comparisons, and it uses three facts.

1. If $a$ and $b$ are both even, then $\gcd(a, b) = 2\gcd(a/2, b/2)$.
2. If only one of them is even, halving it leaves the gcd unchanged, since 2 is not a common factor.
3. If both are odd, $\gcd(a, b) = \gcd(a, b - a)$, and $b - a$ is even, so the next step can halve it.

For 48 and 180, rule 1 applies twice and pulls out a factor 4, leaving 12 and 45. Rule 2 turns 12 into 3. The remaining steps work on 3 and 45, whose gcd is 3, so the answer is $4 \cdot 3 = 12$. Each step at least halves one of the numbers or makes it even, so the number of steps is linear in the bit length, and each step is a subtraction or a shift. That suits a circuit or a microcontroller without a divider. The program checks the method against the standard library on small pairs and on 2048-bit numbers made from a fixed hash output.

<details><summary>Full program: the binary GCD</summary>

```python title="binary_gcd.py"
from hashlib import shake_256
from math import gcd


def binary_gcd(a, b):
    """Stein's algorithm: only shifts, subtractions and comparisons."""
    if a == 0 or b == 0:
        return a | b
    shift = 0
    while (a | b) & 1 == 0:                    # both even: gcd = 2 * gcd(a/2, b/2)
        a, b, shift = a >> 1, b >> 1, shift + 1
    while a & 1 == 0:
        a >>= 1                                # 2 is not a common factor any more
    while b != 0:
        while b & 1 == 0:
            b >>= 1
        if a > b:
            a, b = b, a                        # keep a <= b, both odd
        b -= a                                 # odd - odd is even
    return a << shift


def big(label):
    """A fixed 2048-bit number derived from a label (no randomness)."""
    return int.from_bytes(shake_256(label.encode()).digest(256), "big")


print("binary_gcd(252, 105) =", binary_gcd(252, 105))
print("binary_gcd(48, 180) =", binary_gcd(48, 180))
x, y, z = big("x"), big("y"), big("z")
for a, b in [(x, y), (x * z, y * z), (x << 40, y << 25)]:
    assert binary_gcd(a, b) == gcd(a, b)
assert binary_gcd(x * z, y * z) == z * binary_gcd(x, y)
print("2048-bit inputs agree with math.gcd")
for a in range(200):
    for b in range(200):
        assert binary_gcd(a, b) == gcd(a, b)
print("all pairs below 200 agree")
```

```text output-of="binary_gcd"
binary_gcd(252, 105) = 21
binary_gcd(48, 180) = 12
2048-bit inputs agree with math.gcd
all pairs below 200 agree
```

</details>

> [!DEEPER] Going deeper
> The data-dependent branches of both algorithms leak timing information about their inputs, which matters when one input is secret, for instance when a library inverts a value derived from a private key. Constant-time implementations run a fixed number of iterations of a binary-GCD-style step and replace each branch with arithmetic selection. Bernstein and Yang's "safegcd" (2019) is a well-known design of this kind, and the [modular arithmetic](/modular-arithmetic#timing) chapter discusses the same leak for exponentiation.

## Bezout's identity and the extended algorithm {#extended}

The section on gcds observed that 6 is the smallest positive value of $12x + 18y$. That observation holds for every pair, and it is the key to inverses.

> [!THEOREM] Bezout's identity
> Let $a$ and $b$ be integers that are not both 0. There are integers $x$ and $y$ with
> $$ax + by = \gcd(a, b).$$
> Moreover $\gcd(a, b)$ is the smallest positive integer of the form $ax + by$, and the integers of that form are exactly the multiples of $\gcd(a, b)$.

> [!PROOF]
> Let $S$ be the set of positive integers of the form $ax + by$. It is not empty (it contains $a^2 + b^2$), so it has a smallest element $s = ax_0 + by_0$. Divide $a$ by $s$: $a = qs + r$ with $0 \le r < s$. Then $r = a(1 - qx_0) + b(-qy_0)$ has the same form, and since it is smaller than $s$ it cannot be positive, so $r = 0$ and $s \mid a$. In the same way $s \mid b$, so $s$ is a common divisor and $s \le \gcd(a, b)$. On the other side, $\gcd(a, b)$ divides $a$ and $b$, hence divides $ax_0 + by_0 = s$, so $\gcd(a, b) \le s$. Therefore $s = \gcd(a, b)$. Every $ax + by$ is a multiple of the gcd, and multiplying $x_0, y_0$ by $m$ gives $m \cdot \gcd(a, b)$.

The theorem promises $x$ and $y$; the **extended Euclidean algorithm** finds them. Euclid's algorithm produces remainders $r_0 = a$, $r_1 = b$, $r_2, r_3, \dots$ with $r_i = r_{i-2} - q_i r_{i-1}$. If two consecutive remainders are each written as a combination of $a$ and $b$, the next one is too, because it is the first minus $q_i$ times the second. So the algorithm keeps, beside every remainder $r_i$, a pair of coefficients with

$$a x_i + b y_i = r_i.$$

The first two rows are free: $a = a \cdot 1 + b \cdot 0$ and $b = a \cdot 0 + b \cdot 1$. Every later row applies the same update to all three columns. With $q = \lfloor r_{i-2} / r_{i-1} \rfloor$,

$$
\begin{aligned}
r_i &= r_{i-2} - q\, r_{i-1},\\
x_i &= x_{i-2} - q\, x_{i-1},\\
y_i &= y_{i-2} - q\, y_{i-1}.
\end{aligned}
$$

When the remainder reaches 0, the row above it holds the gcd and its coefficients. For $a = 252$ and $b = 105$ the table below has one row per remainder, and the last column checks the invariant:

| $q$ | $r$ | $x$ | $y$ | $252x + 105y$ |
|---|---|---|---|---|
| | 252 | 1 | 0 | 252 |
| | 105 | 0 | 1 | 105 |
| 2 | 42 | 1 | $-2$ | $252 - 210 = 42$ |
| 2 | 21 | $-2$ | 5 | $-504 + 525 = 21$ |
| 2 | 0 | 5 | $-12$ | $1260 - 1260 = 0$ |

The answer is $\gcd(252, 105) = 21 = 252 \cdot (-2) + 105 \cdot 5$. The same result comes out by hand if you run Euclid forwards and then substitute backwards, as Figure 3 shows: start from the last useful equation, $21 = 105 - 2 \cdot 42$, and replace each remainder by the equation that produced it. The table does that substitution as it goes, so it needs no second pass and no stored list of quotients.

![Two panels. The top panel, forward, lists the divisions 252 equals 2 times 105 plus 42 and 105 equals 2 times 42 plus 21, and rewrites each as a remainder: 42 equals 252 minus 2 times 105, and 21 equals 105 minus 2 times 42. The bottom panel, backward, starts from 21 equals 105 minus 2 times 42, substitutes the expression for 42 to get 105 minus 2 times the bracket 252 minus 2 times 105, and collects terms to 5 times 105 minus 2 times 252. An arrow from the forward expression for 42 points into the substitution.](figures/extgcd.svg)

*Figure 3. Back-substitution by hand. The extended algorithm keeps the coefficients on every row, so it reaches the same 252·(−2) + 105·5 = 21 in one pass.*

```python title="extgcd.py"
def ext_gcd(a, b, trace=False):
    """Return (g, x, y) with a*x + b*y = g = gcd(a, b)."""
    r0, r1 = a, b
    x0, x1 = 1, 0
    y0, y1 = 0, 1
    if trace:
        print("  q     r    x    y")
        print(f"{'':3} {r0:5} {x0:4} {y0:4}\n{'':3} {r1:5} {x1:4} {y1:4}")
    while r1 != 0:
        q = r0 // r1
        r0, r1 = r1, r0 - q * r1
        x0, x1 = x1, x0 - q * x1
        y0, y1 = y1, y0 - q * y1
        assert a * x1 + b * y1 == r1          # the invariant, on every row
        if trace:
            print(f"{q:3} {r1:5} {x1:4} {y1:4}")
    return r0, x0, y0


g, x, y = ext_gcd(252, 105, trace=True)
print(f"{g} = 252*({x}) + 105*({y})")
for a in range(1, 300):
    for b in range(1, 300):
        g, x, y = ext_gcd(a, b)
        assert a * x + b * y == g and a % g == 0 and b % g == 0
print("Bezout holds for every pair below 300")
```

```text output-of="extgcd"
  q     r    x    y
      252    1    0
      105    0    1
  2    42    1   -2
  2    21   -2    5
  2     0    5  -12
21 = 252*(-2) + 105*(5)
Bezout holds for every pair below 300
```

The coefficients are not unique: adding $105/21 = 5$ to $x$ and subtracting $252/21 = 12$ from $y$ gives another solution, $252 \cdot 3 + 105 \cdot (-7) = 21$. The last row of the table, $(5, -12)$, is exactly that step, since $252 \cdot 5 - 105 \cdot 12 = 0$. One of the two coefficients that the algorithm returns is usually negative.

> [!DEEPER] Going deeper
> Bezout's identity proves the two rules deferred from the first section. **Common divisors divide the gcd:** if $d \mid a$ and $d \mid b$, then $d$ divides $ax + by = \gcd(a, b)$. **Euclid's lemma:** suppose a prime $p$ divides $ab$ but not $a$. The only positive divisors of $p$ are 1 and $p$, so $\gcd(a, p) = 1$ and there are $x, y$ with $ax + py = 1$. Multiply by $b$: $abx + pby = b$. Both terms on the left are multiples of $p$, so $p \mid b$. The same argument shows more generally that if $n \mid ab$ and $\gcd(n, a) = 1$, then $n \mid b$.

<Quiz id="q4" />

## Modular inverses {#inverse}

> [!DEFINITION] Modular inverse
> An **inverse of $a$ modulo $n$** is a number $b \in \{0, 1, \dots, n-1\}$ with $ab \equiv 1 \pmod n$. It is written $a^{-1} \bmod n$.

> [!THEOREM] When an inverse exists
> The inverse of $a$ modulo $n$ exists if and only if $\gcd(a, n) = 1$. It is then unique, and the extended Euclidean algorithm computes it.

> [!PROOF]
> If $\gcd(a, n) = 1$, Bezout gives $ax + ny = 1$. Reducing modulo $n$ removes the $ny$ term, so $ax \equiv 1 \pmod n$ and $x \bmod n$ is an inverse. Conversely, if $ab \equiv 1 \pmod n$, then $ab = 1 + kn$ for some $k$, so $ab - kn = 1$. Any number dividing both $a$ and $n$ divides the left side and therefore divides 1, so $\gcd(a, n) = 1$. For uniqueness, suppose $ab_1 \equiv ab_2 \equiv 1$. Multiplying $a(b_1 - b_2) \equiv 0$ by an inverse $b_1$ gives $b_1 - b_2 \equiv 0$, so $b_1 = b_2$ in $\{0, \dots, n-1\}$.

The [modular arithmetic](/modular-arithmetic#division-mod-n) chapter proved the "only if" direction by noticing that $2x \bmod 6$ only ever reaches 0, 2 and 4. The extended algorithm supplies the other direction and the actual number. To invert 7 modulo 13, run Euclid on 13 and 7 and substitute backwards:

$$
\begin{aligned}
13 &= 1 \cdot 7 + 6, \qquad 7 = 1 \cdot 6 + 1,\\
1 &= 7 - 6 = 7 - (13 - 7) = 2 \cdot 7 - 13.
\end{aligned}
$$

So $7^{-1} \equiv 2 \pmod{13}$, and indeed $7 \cdot 2 = 14 = 13 + 1$. When the gcd is larger than 1, no inverse exists. Since $\gcd(6, 9) = 3$, the multiples $6x \bmod 9$ run through $0, 6, 3, 0, 6, 3, \dots$ and stay in the set $\{0, 3, 6\}$ of multiples of 3. They never reach 1.

The theorem says exactly which elements of $\mathbb{Z}/n\mathbb{Z}$ are invertible: those coprime to $n$. They are called the **units** modulo $n$, and together they form a set written $(\mathbb{Z}/n\mathbb{Z})^*$. Modulo 12 the units are 1, 5, 7 and 11, and each is its own inverse, as Figure 4 shows: $5 \cdot 5 = 25$, $7 \cdot 7 = 49$ and $11 \cdot 11 = 121$ are all one more than a multiple of 12. The number of units, 4 here, is the value of Euler's function $\varphi(12)$, which gets a chapter of its own later in the series. When $n$ is a prime $p$, every number from 1 to $p - 1$ is coprime to $p$, so every nonzero element has an inverse. Division by any nonzero $b$ is then multiplication by $b^{-1}$, and every division in a prime field, including the ones inside elliptic-curve formulas, comes down to computing a modular inverse.

![Twelve small circles arranged in a ring and labelled 0 to 11 like a clock face. The circles for 1, 5, 7 and 11 are filled and each carries a small loop showing that it is its own inverse; the other eight are plain. Beside the ring a legend reads: units modulo 12 are 1, 5, 7 and 11, four of twelve; 5 times 5 is 25, 7 times 7 is 49 and 11 times 11 is 121, each congruent to 1.](figures/units12.svg)

*Figure 4. The units modulo 12. Only the four numbers coprime to 12 have inverses, and each of them is its own.*

```python title="inverse.py"
def ext_gcd(a, b):
    x0, x1, y0, y1 = 1, 0, 0, 1
    while b:
        q = a // b
        a, b = b, a - q * b
        x0, x1 = x1, x0 - q * x1
        y0, y1 = y1, y0 - q * y1
    return a, x0, y0


def inverse(a, n):
    """The b in 0..n-1 with a*b = 1 (mod n); ValueError if none exists."""
    g, x, _ = ext_gcd(a % n, n)
    if g != 1:
        raise ValueError(f"{a} has no inverse mod {n} (gcd {g})")
    return x % n                               # x may be negative


print("7^-1 mod 13 =", inverse(7, 13), "  ext_gcd(7, 13) =", ext_gcd(7, 13))
print("units mod 12:", {a: inverse(a, 12) for a in range(12) if ext_gcd(a, 12)[0] == 1})
try:
    inverse(6, 9)
except ValueError as err:
    print(err, "  6x mod 9:", [6 * x % 9 for x in range(9)])
for n in range(2, 300):
    assert [inverse(a, n) for a in range(n) if ext_gcd(a, n)[0] == 1] == \
           [pow(a, -1, n) for a in range(n) if ext_gcd(a, n)[0] == 1]
print("agrees with pow(a, -1, n) for every n below 300")
```

```text output-of="inverse"
7^-1 mod 13 = 2   ext_gcd(7, 13) = (1, 2, -1)
units mod 12: {1: 1, 5: 5, 7: 7, 11: 11}
6 has no inverse mod 9 (gcd 3)   6x mod 9: [0, 6, 3, 0, 6, 3, 0, 6, 3]
agrees with pow(a, -1, n) for every n below 300
```

Two details in the function are the classic mistakes. It checks the gcd before returning, because the coefficient $x$ is meaningless as an inverse when the gcd is not 1. And it reduces $x$ modulo $n$, because Bezout coefficients are often negative and an inverse is expected in the range $0$ to $n-1$. The final loop compares the function with Python's built-in `pow(a, -1, n)`, which computes the same inverse.

Find the inverse of 11 modulo 26. (The affine cipher multiplies each letter, numbered 0 to 25, by a key such as 11, and decryption needs this inverse.)

> [!SOLUTION] Show solution
> 1. Euclid: $26 = 2 \cdot 11 + 4$, then $11 = 2 \cdot 4 + 3$, then $4 = 1 \cdot 3 + 1$. The gcd is 1, so the inverse exists.
> 2. Substitute backwards, starting from the last equation:
> $$
> \begin{aligned}
> 1 &= 4 - 3 = 4 - (11 - 2 \cdot 4)\\
>   &= 3 \cdot 4 - 11 = 3(26 - 2 \cdot 11) - 11\\
>   &= 3 \cdot 26 - 7 \cdot 11.
> \end{aligned}
> $$
> 3. Reduce modulo 26: $11 \cdot (-7) \equiv 1$, and $-7 \equiv 19$.
> 4. Check: $11 \cdot 19 = 209 = 8 \cdot 26 + 1$. So $11^{-1} \equiv 19 \pmod{26}$.

<Quiz id="q5" />

## The private exponent of RSA {#rsa}

Now the key from the opening can be finished. RSA needs $e$ to be coprime to $(p-1)(q-1) = 3120$, and the private exponent is $d = e^{-1} \bmod 3120$. Since 17 is prime and does not divide 3120, the gcd is 1. Euclid takes three divisions:

$$
\begin{aligned}
3120 &= 183 \cdot 17 + 9,\\
17 &= 1 \cdot 9 + 8,\\
9 &= 1 \cdot 8 + 1.
\end{aligned}
$$

Substituting backwards,

$$
\begin{aligned}
1 &= 9 - 8 = 9 - (17 - 9) = 2 \cdot 9 - 17\\
  &= 2(3120 - 183 \cdot 17) - 17\\
  &= 2 \cdot 3120 - 367 \cdot 17.
\end{aligned}
$$

So $17 \cdot (-367) \equiv 1 \pmod{3120}$ and $d = -367 + 3120 = 2753$. Anyone may know the pair $(n, e) = (3233, 17)$, while $d = 2753$ stays with its owner. Encrypting the message $m = 65$ gives $65^{17} \bmod 3233 = 2790$, computed with [square-and-multiply](/modular-arithmetic#modexp), and $2790^{2753} \bmod 3233$ gives back 65. The reason it comes back is visible in the product $ed = 17 \cdot 2753 = 46801 = 1 + 15 \cdot 3120$: the exponent is one more than a multiple of 3120, and the chapter on Euler's theorem shows that raising to such a power returns the original number modulo 3233.

The program below builds this key and checks every possible message. It is a toy for learning: real systems use a vetted library and moduli of 2048 bits or more, and they pad messages before encrypting them.

```python title="rsa_toy.py"
def ext_gcd(a, b):
    x0, x1, y0, y1 = 1, 0, 0, 1
    while b:
        q = a // b
        a, b = b, a - q * b
        x0, x1 = x1, x0 - q * x1
        y0, y1 = y1, y0 - q * y1
    return a, x0, y0


p, q, e = 61, 53, 17                           # toy primes and public exponent
n, phi = p * q, (p - 1) * (q - 1)
g, x, _ = ext_gcd(e, phi)
assert g == 1                                  # otherwise no private key exists
d = x % phi
print(f"n = {n}, phi = {phi}, x = {x}, d = {d}")
print(f"e*d = {e * d} = 1 + {e * d // phi}*{phi}")
m = 65
c = pow(m, e, n)
print(f"encrypt {m} -> {c}, decrypt {c} -> {pow(c, d, n)}")
assert d == pow(e, -1, phi)
assert all(pow(pow(m, e, n), d, n) == m for m in range(n))
print(f"all {n} messages 0..{n - 1} decrypt correctly")
```

```text output-of="rsa_toy"
n = 3233, phi = 3120, x = -367, d = 2753
e*d = 46801 = 1 + 15*3120
encrypt 65 -> 2790, decrypt 2790 -> 65
all 3233 messages 0..3232 decrypt correctly
```

If $\gcd(e, (p-1)(q-1)) > 1$, there is no private exponent at all, and the key generator must pick other primes or another $e$. With these primes, $e = 3$ would fail, because 3 divides 3120. The usual choice is $e = 65537 = 2^{16} + 1$, the smallest value that the US federal signature standard allows. It is prime, so it fails only when it divides $p - 1$ or $q - 1$, which almost never happens and which key generators check. Its binary form has only two 1 bits, so encryption and signature checks need just 16 squarings and one multiplication.

<Quiz id="q6" />

## Square roots modulo a prime {#sqrt}

Inverses undo multiplication. Elliptic-curve cryptography also needs to undo squaring. A point on a curve such as $y^2 = x^3 + 7$ can be stored as its $x$-coordinate alone, and the receiver must recover $y$ by taking a square root modulo the field prime.

> [!DEFINITION] Quadratic residue
> Let $p$ be an odd prime. A nonzero $a$ modulo $p$ is a **quadratic residue** (QR) if $a \equiv x^2 \pmod p$ for some $x$, and a **quadratic non-residue** (QNR) otherwise.

Modulo 7 the nonzero squares are $1^2 = 1$, $2^2 = 4$, $3^2 = 9 \equiv 2$, and then $4^2, 5^2, 6^2$ repeat them in reverse, because $(-x)^2 = x^2$ and $7 - x \equiv -x$. So the residues are 1, 2 and 4, and the non-residues are 3, 5 and 6. The same thing happens for every odd prime: $x$ and $-x$ have the same square, and $x^2 \equiv y^2$ means $p \mid (x - y)(x + y)$, so by Euclid's lemma $y = \pm x$. The squaring map is two-to-one on the nonzero elements, and exactly half of them, $(p-1)/2$, are quadratic residues.

> [!THEOREM] Euler's criterion
> For an odd prime $p$ and $a \not\equiv 0$,
> $$a^{(p-1)/2} \equiv \begin{cases} 1 \pmod p & \text{if } a \text{ is a QR},\\ -1 \pmod p & \text{if } a \text{ is a QNR}. \end{cases}$$

The proof uses Fermat's little theorem and appears in a later chapter. The test costs one modular exponentiation. Modulo 7 the exponent is 3, and $2^3 = 8 \equiv 1$ confirms that 2 is a residue, while $3^3 = 27 \equiv 6 \equiv -1$ confirms that 3 is not.

**Primes that are 3 modulo 4.** About half of all primes satisfy $p \equiv 3 \pmod 4$, and for them a square root has a closed form. Then $(p+1)/4$ is an integer, and for a residue $a$,

$$r = a^{(p+1)/4} \bmod p$$

is a square root of $a$. The check is short: $r^2 = a^{(p+1)/2} = a \cdot a^{(p-1)/2} \equiv a \cdot 1 = a$, using Euler's criterion. For $p = 7$ and $a = 2$ the exponent is 2, so $r = 2^2 = 4$, and indeed $4^2 = 16 \equiv 2$. The other root is $-4 \equiv 3$, and $3^2 = 9 \equiv 2$ as well. If $a$ is not a residue the formula still returns a number, but its square is $-a$, so a careful implementation squares the result and compares. For primes with $p \equiv 1 \pmod 4$ the formula does not apply, and the **Tonelli-Shanks** algorithm finds roots for every odd prime using $O((\log p)^2)$ modular multiplications.

This is what **point compression** uses. A curve point is sent as $x$ and one extra bit saying which of the two roots $\pm y$ is meant, for example whether $y$ is even. For the curve P-256 a compressed point takes 33 bytes instead of 65. On the toy curve $y^2 = x^3 + 7$ modulo 23, the point with $x = 1$ has $y^2 = 8$, whose roots are 10 and 13. The bit "even" selects 10.

<details><summary>Full program: residues, Euler's criterion and point compression</summary>

```python title="sqrt_mod.py"
def legendre(a, p):
    """Euler's criterion: 1 for a square, p - 1 (that is, -1) for a non-square."""
    return pow(a, (p - 1) // 2, p)


def sqrt_3mod4(a, p):
    """A square root of a modulo a prime p = 3 (mod 4), or None."""
    assert p % 4 == 3
    r = pow(a, (p + 1) // 4, p)
    return r if r * r % p == a % p else None


for p in (7, 23):
    squares = sorted({x * x % p for x in range(1, p)})
    assert all((legendre(a, p) == 1) == (a in squares) for a in range(1, p))
    print(f"p = {p}: {len(squares)} squares {squares}")
print("sqrt(2) mod 7 =", sqrt_3mod4(2, 7), "and", 7 - sqrt_3mod4(2, 7))
print("sqrt(5) mod 7 =", sqrt_3mod4(5, 7), "  legendre(5, 7) =", legendre(5, 7))

p = 23                                         # toy curve y^2 = x^3 + 7 over p
for x in (1, 2, 4):
    rhs = (x ** 3 + 7) % p
    y = sqrt_3mod4(rhs, p)
    if y is None:
        print(f"x = {x}: {rhs} is not a square, no point")
        continue
    even = y if y % 2 == 0 else p - y
    print(f"x = {x}: y^2 = {rhs}, y = {y} or {p - y}; compressed ({x}, even) -> y = {even}")
```

```text output-of="sqrt_mod"
p = 7: 3 squares [1, 2, 4]
p = 23: 11 squares [1, 2, 3, 4, 6, 8, 9, 12, 13, 16, 18]
sqrt(2) mod 7 = 4 and 3
sqrt(5) mod 7 = None   legendre(5, 7) = 6
x = 1: y^2 = 8, y = 13 or 10; compressed (1, even) -> y = 10
x = 2: 15 is not a square, no point
x = 4: y^2 = 2, y = 18 or 5; compressed (4, even) -> y = 18
```

</details>

The value $x = 2$ gives $y^2 = 15$, a non-residue modulo 23, so no point on the curve has that $x$-coordinate. A receiver that skips the residue test and accepts such an $x$ ends up computing with a point that is not on the curve, and invalid-point inputs of this kind are a known way to attack careless implementations.

<Quiz id="q7" />

## The cancellation law {#cancellation}

In ordinary arithmetic, $ax = ay$ with $a \ne 0$ gives $x = y$. Modulo $n$ the same step is allowed only for some $a$.

> [!THEOREM] Cancellation
> If $\gcd(a, n) = 1$ and $ax \equiv ay \pmod n$, then $x \equiv y \pmod n$.

The proof is one line once inverses exist: multiply both sides by $a^{-1}$. Without the gcd condition the law fails. Modulo 6, $2 \cdot 3 = 6 \equiv 0$ and $2 \cdot 0 = 0$, so $2 \cdot 3 \equiv 2 \cdot 0 \pmod 6$, yet $3 \not\equiv 0$. The factor 2 shares the divisor 2 with the modulus, and cancelling it throws information away: from $2x \equiv 2y \pmod 6$ we only learn that $6 \mid 2(x - y)$, that is, $3 \mid x - y$.

That example shows the general rule. If $d = \gcd(a, n)$, then $ax \equiv ay \pmod n$ means $n \mid a(x - y)$. Dividing by $d$ gives $(n/d) \mid (a/d)(x - y)$, and since $n/d$ and $a/d$ are coprime, the generalised Euclid's lemma from the section on [Bezout's identity](#extended) gives

$$x \equiv y \pmod{n/d}.$$

The cancellation survives, but only modulo the smaller number $n/d$. When $d = 1$ this is the theorem above. Algebra done modulo $n$, whether solving a congruence by hand or simplifying a protocol's equations, may cancel a factor only after checking that it is a unit.

<Quiz id="q8" />

The units modulo $n$ have a structure worth naming. The product of two units is a unit, since $(ab)^{-1} = b^{-1}a^{-1}$, 1 is a unit, and every unit has an inverse that is also a unit. A set with an operation that behaves this way is a group, and the [next chapter](/groups-for-cryptography) studies groups, beginning with $(\mathbb{Z}/n\mathbb{Z})^*$.
