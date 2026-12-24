---
title: "Modular Arithmetic: Remainders, Congruences and Fast Exponentiation"
slug: "modular-arithmetic"
date: "2026-12-24"
updated: "2026-12-24"
description: "The arithmetic of remainders that public-key cryptography runs on: the division algorithm, congruences and the ring of integers modulo n, when division works, what big-number operations cost, and square-and-multiply exponentiation with the timing leak it invites."
tags: [cryptography, modular-arithmetic, congruence, linear-congruences, modular-exponentiation, square-and-multiply, constant-time]
series: "cryptography"
series_order: 3
teaches: [crypto-division-algorithm, crypto-congruence-and-residue-classes, crypto-integers-mod-n, crypto-linear-congruences, crypto-bignum-cost, crypto-square-and-multiply, crypto-windowed-exponentiation, crypto-constant-time-exponentiation]
mentions: [check-digits, linear-congruential-generator, montgomery-multiplication, montgomery-ladder, timing-attack]
prerequisites: [secret-writing-and-the-security-mindset]
merged_from: []
---

Most of the public-key algorithms in this series compute with remainders. RSA, Diffie-Hellman key exchange, ElGamal encryption and the Digital Signature Algorithm each fix a modulus $n$ and carry out every addition and multiplication "modulo $n$". Symmetric algorithms use the same idea in other forms. AES multiplies bytes as polynomials and reduces the products by one fixed polynomial with coefficients in $\{0, 1\}$, and SHA-256 adds its 32-bit words modulo $2^{32}$, which means it simply drops the carry out of the top bit.

What sets cryptography apart from other users of remainders is the choice of modulus. A hash table can use almost any modulus that spreads keys evenly. RSA uses the product of two large secret primes and AES uses one particular irreducible polynomial; later chapters show why those choices carry the security. This chapter builds the arithmetic they all share: remainders and congruences, the integers modulo $n$, when division is possible, what the operations cost on numbers thousands of bits long, and the exponentiation algorithm at the centre of RSA, together with the timing leak that made constant-time code a requirement.

## Division with remainder {#division}

Everyone learns at school that 17 divided by 5 is 3 with remainder 2. Modular arithmetic begins by making that sentence precise for every integer, negative ones included, because an imprecise remainder is where many implementation bugs start.

> [!THEOREM] The division algorithm
> For every integer $a$ and every integer $n > 0$ there is exactly one pair of integers $q$ (the quotient) and $r$ (the remainder) with
>
> $$a = qn + r, \qquad 0 \le r < n.$$

The name is misleading: the theorem says that $q$ and $r$ exist and are unique, but it gives no procedure for finding them. Long division, or the divider in a processor, does the computing. For $a = 17$ and $n = 5$ the pair is $q = 3$, $r = 2$, since $17 = 3 \cdot 5 + 2$. For $a = -17$ the quotient has to be $-4$, because $-17 = (-4) \cdot 5 + 3$ and the remainder 3 lies in the allowed range. The tempting split $-17 = (-3) \cdot 5 - 2$ has a negative remainder, so the theorem does not accept it.

> [!PROOF]
> **Existence.** Look at the integers $a - kn$ for all integers $k$. Some of them are nonnegative (take $k = -|a|$, which gives $a + |a| n \ge 0$), so by the well-ordering principle there is a smallest nonnegative one; call it $r = a - qn$. If $r \ge n$, then $r - n = a - (q + 1)n$ would be a smaller nonnegative member of the same list, which is impossible. Hence $0 \le r < n$.
>
> **Uniqueness.** Suppose $a = q_1 n + r_1 = q_2 n + r_2$ with both remainders in $\{0, \dots, n - 1\}$. Then $(q_1 - q_2)n = r_2 - r_1$. The right side lies strictly between $-n$ and $n$, and the only multiple of $n$ in that range is 0. So $r_1 = r_2$, and then $q_1 = q_2$.

> [!DEFINITION] Remainder and divisibility
> For $n > 0$, $a \bmod n$ is the remainder $r$ of the division algorithm: the unique number in $\{0, 1, \dots, n-1\}$ that differs from $a$ by a multiple of $n$. We write $a \mid b$, read "$a$ divides $b$", when $b = ka$ for some integer $k$, and $a \nmid b$ when no such $k$ exists.

So $17 \bmod 5 = 2$ and $-17 \bmod 5 = 3$. In mathematics a remainder is always between 0 and $n - 1$.

**Programming languages disagree.** Python's `%` operator follows the mathematical convention, so `(-17) % 5` is 3. C, C++ and Java truncate the quotient toward zero instead: `-17 / 5` is $-3$ and `-17 % 5` is $-2$, so the remainder takes the sign of the dividend. Both answers satisfy $a = qn + r$; the languages pick different quotients. The usual repair in C is `((a % n) + n) % n`, which turns $-2$ into 3 and leaves nonnegative remainders unchanged. Forgetting it is a classic bug in hand-written modular code: a subtraction produces a negative intermediate, and the program carries a "remainder" outside $\{0, \dots, n-1\}$ into the next step without any error.

The program below prints both conventions side by side. Python's `divmod` returns the floor quotient and the mathematical remainder. The function `c_rem` imitates C by truncating the quotient toward zero, and `math.fmod`, which follows the C library, agrees with it.

```python title="remainders.py"
import math


def c_rem(a, n):
    """The remainder C and Java compute: the quotient is truncated toward zero."""
    q = abs(a) // abs(n)
    if (a < 0) != (n < 0):
        q = -q
    return a - q * n


for a, n in [(17, 5), (-17, 5), (-23, 7)]:
    q, r = divmod(a, n)                   # Python: floor quotient, so 0 <= r < n
    assert a == q * n + r and 0 <= r < n
    c = c_rem(a, n)
    assert c == math.fmod(a, n)           # fmod follows C's rule
    fixed = c_rem(c_rem(a, n) + n, n)     # the C idiom ((a % n) + n) % n
    print(f"a = {a:3d}, n = {n}: q = {q:2d}, r = {r}   C gives {c:2d}, fixed {fixed}")
```

```text output-of="remainders"
a =  17, n = 5: q =  3, r = 2   C gives  2, fixed 2
a = -17, n = 5: q = -4, r = 3   C gives -2, fixed 3
a = -23, n = 7: q = -4, r = 5   C gives -2, fixed 5
```

<Quiz id="q1" />

## Clock arithmetic and congruence {#congruence}

Cryptographic algorithms treat two numbers that differ by a multiple of $n$ as the same number. The everyday picture is a clock: 17:00 on a 24-hour clock is 5 o'clock on a 12-hour dial. Walking 17 steps around a dial with 12 positions makes one full lap and then 5 more steps, so the walk ends on 5. On a dial with 5 positions the same walk makes 3 laps and then 2 more steps. The remainder is where you stop; the quotient counts the laps, and the dial forgets it.

![Two dials side by side. On the twelve-position dial a red arrow starts at the top, passes a dashed circle marking one full lap and stops on the highlighted position five. On the five-position dial the arrow passes a dashed circle marking three laps and stops on the highlighted position two. Under each dial the division is written out.](figures/clocks.svg)

*Figure 1. The same 17 steps on two dials. The dial keeps the remainder and forgets the number of laps.*

> [!DEFINITION] Congruence
> Let $n > 0$. Integers $a$ and $b$ are **congruent modulo $n$**, written $a \equiv b \pmod n$, when $n \mid (a - b)$. Equivalently, $a$ and $b$ leave the same remainder: $a \bmod n = b \bmod n$.

The two forms of the definition agree. If $a = q_1 n + r$ and $b = q_2 n + r$ share the remainder $r$, then $a - b = (q_1 - q_2)n$ is a multiple of $n$. Conversely, if $a - b = kn$ and $a = qn + r$, then $b = (q - k)n + r$ with the same $r$ in range, and by uniqueness that $r$ is the remainder of $b$.

For example, modulo 12 we have $38 \equiv 14 \equiv -10$. The differences $38 - 14$ and $14 - (-10)$ both equal 24, which is $2 \cdot 12$, and all three numbers leave remainder 2: $38 = 3 \cdot 12 + 2$, $14 = 1 \cdot 12 + 2$ and $-10 = (-1) \cdot 12 + 2$.

Mind the two uses of "mod". In $a \equiv b \pmod n$ it qualifies a relation between two numbers, which is either true or false. In $a \bmod n$ it is an operation that produces a number. The statement $38 \equiv 14 \pmod{12}$ is true, and $38 \bmod 12 = 2$ is a computation.

Congruence modulo $n$ behaves like equality in three ways. It is reflexive ($a \equiv a$, since $n \mid 0$), symmetric (if $n$ divides $a - b$ it divides $b - a$) and transitive (if $n$ divides $a - b$ and $b - c$, it divides their sum $a - c$). A relation with these three properties is an **equivalence relation**, and it splits the integers into disjoint classes. The class of $a$ is

$$[a] = \{\dots, a - 2n,\ a - n,\ a,\ a + n,\ a + 2n, \dots\} = \{a + kn : k \in \mathbb{Z}\},$$

called the **residue class** of $a$. The division algorithm puts every integer in exactly one of $[0], [1], \dots, [n-1]$, so there are exactly $n$ classes. Figure 2 sorts the integers from $-5$ to 14 into the five classes modulo 5.

![Twenty consecutive integers written in four rows of five. Each of the five shaded columns is one residue class, headed by its name in square brackets, and numbers in the same column differ by multiples of five.](figures/residues.svg)

*Figure 2. Writing the integers in rows of five turns each column into one residue class modulo 5.*

<Quiz id="q2" />

## The integers modulo n {#ring}

To compute with classes we pick one representative from each, the remainders $0$ to $n - 1$, and define the operations on them.

> [!DEFINITION] The ring $\mathbb{Z}/n\mathbb{Z}$
> $\mathbb{Z}/n\mathbb{Z}$ is the set $\{0, 1, \dots, n-1\}$ with addition and multiplication done as for integers and then reduced: $a +_n b = (a + b) \bmod n$ and $a \cdot_n b = (ab) \bmod n$. Each element stands for its whole residue class.

On the 12-hour clock, $7 + 8 = 15$ reduces to 3 (eight hours after seven o'clock it is three o'clock), and $7 \cdot 8 = 56 = 4 \cdot 12 + 8$ reduces to 8.

This definition hides a question. The element 7 stands for the whole class $\{\dots, -5, 7, 19, \dots\}$, so the answer must not depend on which member of the class we happened to use. It does not:

> [!THEOREM] Reducing at any point gives the same answer
> If $a \equiv a'$ and $b \equiv b' \pmod n$, then $a + b \equiv a' + b'$ and $ab \equiv a'b' \pmod n$.

> [!PROOF]
> Write $a' = a + sn$ and $b' = b + tn$. Then $a' + b' = (a + b) + (s + t)n$ and $a'b' = ab + (at + bs + stn)n$. Each differs from the original result by a multiple of $n$.

This has a large practical consequence. In a long computation you may reduce after every operation, or whenever it is convenient, and the final answer is the same. If both operands are already reduced, a product is less than $n^2$, so a program working modulo a 2048-bit $n$ never multiplies numbers of more than 2048 bits or stores a product of more than 4096 bits. Without the theorem the numbers would grow at every step.

$\mathbb{Z}/n\mathbb{Z}$ keeps the familiar laws of integer arithmetic. Addition and multiplication are commutative and associative, multiplication distributes over addition, 0 is the identity for addition and 1 the identity for multiplication. Every element $a$ has an additive inverse, $n - a$ for $a \neq 0$ (and 0 for $a = 0$), because $a + (n - a) = n \equiv 0$. A set with two operations obeying these laws is a commutative ring, which is why $\mathbb{Z}/n\mathbb{Z}$ is called the ring of integers modulo $n$.

Take $n = 97$, a prime that behaves like a real cryptographic modulus in miniature, with $a = 53$ and $b = 71$.

- Sum: $53 + 71 = 124$, which reduces to 27.
- Difference: $53 - 71 = -18$, which reduces to 79. Equivalently, add the additive inverse of 71, which is $97 - 71 = 26$: $53 + 26 = 79$.
- Product: $53 \cdot 71 = 3763 = 38 \cdot 97 + 77$, which reduces to 77.

The next program repeats these, replaces $a$ and $b$ by other members of their classes to watch the theorem at work, and multiplies the forty numbers from 50 to 89 together, once reducing after every step and once reducing only at the end.

```python title="ring97.py"
n = 97
a, b = 53, 71
print("sum       ", a + b, "->", (a + b) % n)
print("difference", a - b, "->", (a - b) % n, "  and 53 + (97 - 71) ->", (a + (n - b)) % n)
print("product   ", a * b, "=", (a * b) // n, "* 97 +", (a * b) % n)

# Swap a and b for other members of their classes: the answers do not move.
for a2, b2 in [(a + n, b), (a - 2 * n, b + 5 * n)]:
    assert (a2 + b2) % n == (a + b) % n and (a2 * b2) % n == (a * b) % n

# The product 50 * 51 * ... * 89, reduced after every step or once at the end.
step, biggest = 1, 0
for x in range(50, 90):
    biggest = max(biggest, step * x)
    step = step * x % n
whole = 1
for x in range(50, 90):
    whole *= x
assert step == whole % n
print("stepwise", step, "largest intermediate", biggest, "below", n * n)
print("at the end", whole % n, "after a", len(str(whole)), "digit integer")
```

```text output-of="ring97"
sum        124 -> 27
difference -18 -> 79   and 53 + (97 - 71) -> 79
product    3763 = 38 * 97 + 77
stepwise 11 largest intermediate 8004 below 9409
at the end 11 after a 74 digit integer
```

Both routes give 11. The stepwise route never held a number above 8004, while the other built a 74-digit integer first. With a 2048-bit modulus and thousands of factors, only the first route is possible.

<Quiz id="q3" />

## Subtraction always works, division sometimes {#division-mod-n}

Subtraction needs nothing new: $a - b \equiv a + (n - b) \pmod n$, as the example above showed. Division is different. Dividing by $b$ would mean multiplying by an element $b^{-1}$ with $b \cdot b^{-1} \equiv 1 \pmod n$, and such an element does not always exist.

Try to solve $2x \equiv 1 \pmod 6$. For $x = 0, 1, \dots, 5$ the values of $2x \bmod 6$ are 0, 2, 4, 0, 2, 4, and 1 never appears. The reason is parity: $2x - 1$ is odd, so it is never a multiple of 6. The same argument works whenever $b$ and $n$ share a factor $d > 1$: every number of the form $bx - kn$ is a multiple of $d$, so it can never equal 1. Figure 3 shows the whole multiplication table modulo 6. The value 1 appears only in rows 1 and 5, the two elements that share no factor with 6.

![The full multiplication table modulo six. The row for two is outlined in red and contains only zeros, twos and fours. The two cells whose product is one, at one times one and five times five, are shaded green.](figures/table6.svg)

*Figure 3. Multiplication modulo 6. Only 1 and 5 have inverses.*

The greatest common divisor $\gcd(b, n)$ is the largest positive integer that divides both $b$ and $n$, and $b$ and $n$ are called coprime when $\gcd(b, n) = 1$, that is, when they share no factor larger than 1. The rule is that $b$ has a multiplicative inverse modulo $n$ exactly when $\gcd(b, n) = 1$. The argument above proves the "only if" half. The "if" half, together with a fast way to find the inverse, is the extended Euclidean algorithm of the next chapter. Cancellation has the same restriction: $2 \cdot 1 \equiv 2 \cdot 4 \pmod 6$ although $1 \not\equiv 4$, so a common factor may be cancelled from both sides of a congruence only when it is coprime to $n$.

**Linear congruences.** The equation $ax \equiv b \pmod n$ asks for every $x$ in $\mathbb{Z}/n\mathbb{Z}$ that satisfies it. Let $d = \gcd(a, n)$.

- If $d = 1$, then $a$ has an inverse and there is exactly one solution, $x \equiv a^{-1} b$.
- If $d > 1$ and $d \nmid b$, there is no solution: $ax - b$ would have to be a multiple of $n$ and therefore of $d$, but $d$ divides $ax$ and does not divide $b$.
- If $d \mid b$, divide everything by $d$ to get $(a/d)\,x \equiv b/d \pmod{n/d}$. Now $a/d$ and $n/d$ are coprime, so there is a unique solution $x_0$ modulo $n/d$, and it gives $d$ solutions modulo $n$: $x_0, x_0 + n/d, \dots, x_0 + (d-1)\,n/d$.

> [!EXAMPLE] Solving $6x \equiv 15 \pmod{21}$
> 1. $d = \gcd(6, 21) = 3$, and $3 \mid 15$, so there are 3 solutions modulo 21.
> 2. Divide through by 3: $2x \equiv 5 \pmod 7$.
> 3. The inverse of 2 modulo 7 is 4, since $2 \cdot 4 = 8 \equiv 1$. Multiply both sides by 4: $x \equiv 4 \cdot 5 = 20 \equiv 6 \pmod 7$.
> 4. Lift back to modulo 21: $x \in \{6, 13, 20\}$. As a check, $6 \cdot 13 = 78 = 3 \cdot 21 + 15$.

The program solves a few congruences with this rule and confirms each answer by trying every $x$. Python's `pow(a, -1, m)` returns an inverse modulo $m$; the next chapter shows how such a function works.

<details><summary>Full program: solving linear congruences</summary>

```python title="lincong.py"
from math import gcd


def solve(a, b, n):
    """Every x in 0..n-1 with a*x = b (mod n), by the gcd rule."""
    d = gcd(a, n)
    if b % d:
        return []
    a1, b1, n1 = a // d, b // d, n // d
    x0 = pow(a1, -1, n1) * b1 % n1        # a1 has an inverse mod n1
    return [x0 + i * n1 for i in range(d)]


for a, b, n in [(2, 1, 6), (6, 15, 21), (4, 6, 10), (3, 4, 7)]:
    xs = solve(a, b, n)
    assert xs == [x for x in range(n) if (a * x - b) % n == 0]   # brute force agrees
    print(f"{a}x = {b} (mod {n}): d = {gcd(a, n)}, solutions {xs}")
print("2x mod 6 for x = 0..5:", [2 * x % 6 for x in range(6)])
```

```text output-of="lincong"
2x = 1 (mod 6): d = 2, solutions []
6x = 15 (mod 21): d = 3, solutions [6, 13, 20]
4x = 6 (mod 10): d = 2, solutions [4, 9]
3x = 4 (mod 7): d = 1, solutions [6]
2x mod 6 for x = 0..5: [0, 2, 4, 0, 2, 4]
```

</details>

<Quiz id="q4" />

## What the operations cost {#cost}

Cryptographic numbers have 2048 bits or more, so we need to know which operations stay cheap at that size. Costs are measured in $k$, the number of bits. A big number is stored as an array of machine words, often called limbs; a 2048-bit number fills 32 words of 64 bits.

- **Addition and subtraction** make one pass over the words with a carry: $O(k)$.
- **Schoolbook multiplication** multiplies every word of one operand by every word of the other: $O(k^2)$. Two 2048-bit numbers need $32 \cdot 32 = 1024$ word products.
- **Reduction modulo $n$** is long division of a $2k$-bit number by a $k$-bit one: also $O(k^2)$.
- **Karatsuba multiplication** splits each operand into two halves and gets by with three half-size products instead of four, which gives $O(k^{\log_2 3}) \approx O(k^{1.585})$.
- **FFT-based multiplication** (Schönhage and Strassen) reaches $O(k \log k \log\log k)$.

At 1024 to 4096 bits, real libraries use schoolbook multiplication or Karatsuba. FFT methods only pay off for operands far larger than any key.

| Operation on $k$-bit numbers | Schoolbook | Fast |
|---|---|---|
| addition, subtraction | $O(k)$ | $O(k)$ |
| multiplication | $O(k^2)$ | $O(k^{1.585})$ |
| reduction modulo $n$ | $O(k^2)$ | $O(k^{1.585})$ |
| gcd, modular inverse | $O(k^2)$ | $O(k \log^2 k \log\log k)$ |
| $a^e \bmod n$ with $k$-bit $e$ | $O(k^3)$ | $O(k^{2.585})$ |

The last row comes from the exponentiation algorithm later in this chapter, which uses about $2k$ modular multiplications of $O(k^2)$ each.

Every entry in the table is a polynomial in $k$. Doubling the modulus from 2048 to 4096 bits makes a schoolbook exponentiation about $2^3 = 8$ times slower, which users can afford. Searching for a $k$-bit secret by brute force takes $2^k$ tries, and each extra bit doubles that. Cryptography relies on this gap between a polynomial cost for the honest parties and an exponential cost for the attacker.

> [!DEEPER] Going deeper
> Write two $k$-bit numbers as $x = x_1 B + x_0$ and $y = y_1 B + y_0$ with $B = 2^{k/2}$. Then
>
> $$\begin{aligned} xy &= x_1 y_1 B^2 + x_0 y_0 \\ &\quad + \big((x_1 + x_0)(y_1 + y_0) - x_1 y_1 - x_0 y_0\big) B, \end{aligned}$$
>
> so three products of half size suffice. The running time satisfies $T(k) = 3T(k/2) + O(k)$, whose solution is $O(k^{\log_2 3})$. The extra additions make Karatsuba slower than schoolbook multiplication for small operands, so libraries switch to it only above a tuned threshold of a few dozen words.

<Quiz id="q5" />

## Modular arithmetic outside cryptography {#everyday}

Remainders turn up in plenty of places that have nothing to do with secrets, and knowing them makes the cryptographic uses feel less exotic.

**Check digits.** Payment card numbers end in a Luhn check digit. Starting from the right, double every second digit, subtract 9 from any result above 9, and add everything up; the number is valid when the sum is $\equiv 0 \pmod{10}$. The scheme catches every single mistyped digit and almost every swap of two neighbouring digits (the exception is 09 and 90). ISBN-10 book numbers weight the ten digits by 10, 9, ..., 1 and require the weighted sum to be $\equiv 0 \pmod{11}$, writing X for a check value of 10. Because 11 is prime, this catches every single-digit error and every swap of two neighbouring digits. Many national identity numbers use similar rules.

**Hash tables.** The simplest hash function puts key $k$ in bucket $k \bmod m$ of a table with $m$ buckets.

**Machine integers.** A $w$-bit unsigned integer is an element of $\mathbb{Z}/2^w\mathbb{Z}$: when a sum overflows, the hardware discards the carry, which is exactly reduction modulo $2^w$. Two's complement uses the same ring with the representatives $-2^{w-1}$ to $2^{w-1} - 1$ instead of $0$ to $2^w - 1$, so the bit pattern of $2^{32} - 1$ reads as $-1$ in a signed 32-bit integer. This is why the additions modulo $2^{32}$ in SHA-256 are ordinary processor additions.

**Linear congruential generators.** The update $x_{i+1} = (a x_i + c) \bmod m$ produces a stream of numbers that looks irregular. With $a = 5$, $c = 3$, $m = 16$ and $x_0 = 7$ it gives 6, 1, 8, 11, 10, 5, 12, 15. Such generators are fast and fine for simulations, but useless for keys: a few consecutive outputs reveal $a$ and $c$, and with them every future output.

The program below tests a sample card number and a sample ISBN, adds two numbers as 32-bit unsigned integers, reads an all-ones bit pattern as a signed integer and runs the small generator.

<details><summary>Full program: check digits, 32-bit wraparound and a small generator</summary>

```python title="everyday.py"
import ctypes


def luhn_ok(number):
    total = 0
    for i, ch in enumerate(reversed(str(number))):
        d = int(ch) * (2 if i % 2 else 1)      # double every second digit from the right
        total += d - 9 if d > 9 else d
    return total % 10 == 0


def isbn10_ok(isbn):
    vals = [10 if c == "X" else int(c) for c in isbn if c != "-"]
    return sum((10 - i) * v for i, v in enumerate(vals)) % 11 == 0


print("Luhn 79927398713:", luhn_ok(79927398713), "  79927398714:", luhn_ok(79927398714))
print("ISBN 0-306-40615-2:", isbn10_ok("0-306-40615-2"), "  0-306-40615-3:", isbn10_ok("0-306-40615-3"))
print("uint32 4000000000 + 500000000 =", ctypes.c_uint32(4000000000 + 500000000).value)
print("the bits of 4294967295 read as int32:", ctypes.c_int32(4294967295).value)
x, seq = 7, []
for _ in range(8):
    x = (5 * x + 3) % 16
    seq.append(x)
print("LCG x -> (5x + 3) mod 16 from 7:", seq)
```

```text output-of="everyday"
Luhn 79927398713: True   79927398714: False
ISBN 0-306-40615-2: True   0-306-40615-3: False
uint32 4000000000 + 500000000 = 205032704
the bits of 4294967295 read as int32: -1
LCG x -> (5x + 3) mod 16 from 7: [6, 1, 8, 11, 10, 5, 12, 15]
```

</details>

Changing the last digit breaks each check, and the 32-bit sum comes out as $4\,500\,000\,000 - 2^{32} = 205\,032\,704$.

## Modular exponentiation {#modexp}

RSA encrypts a message $m$ by computing $m^e \bmod n$, and Diffie-Hellman computes $g^x \bmod p$. The bases, exponents and moduli all have thousands of bits, so the first question is whether such a power can be computed at all.

The direct approach computes $a^e$ and reduces once at the end. With a 2048-bit $a$ and an exponent near $2^{2048}$, the number $a^e$ has about $2048 \cdot 2^{2048} = 2^{2059}$ bits. Even the count of its bits is a number with more than 600 digits, and no conceivable memory could hold it. Reducing after every multiplication keeps the numbers small, but multiplying by $a$ one time after another still takes $e - 1$ multiplications, about $2^{2048}$ of them, for a total cost of $O(2^k k^2)$. Both routes are exponential in $k$.

The fix uses the binary form of the exponent, $e = (e_{k-1} \dots e_1 e_0)_2$:

$$a^e = \prod_{i=0}^{k-1} \left(a^{2^i}\right)^{e_i}.$$

The powers $a, a^2, a^4, a^8, \dots$ each come from the previous one by a single squaring. The usual form of the algorithm reads the bits from the most significant end:

1. Set $r = 1$.
2. For each bit of $e$, from the most significant to the least: set $r = r^2 \bmod n$, and if the bit is 1, set $r = r \cdot a \bmod n$.
3. Return $r$.

This is **square-and-multiply**, also called the binary method or repeated squaring. It works because squaring doubles the exponent held in $r$ and multiplying by $a$ adds one to it, and appending a bit $b$ to a binary number $p$ gives $2p + b$.

> [!PROOF]
> Let $p_j$ be the integer whose binary digits are the top $j$ bits of $e$, so $p_0 = 0$, $p_{j+1} = 2p_j + e_{k-1-j}$ and $p_k = e$. Claim: after $j$ steps, $r \equiv a^{p_j} \pmod n$. This holds for $j = 0$ since $r = 1 = a^0$. If it holds after step $j$, step $j + 1$ produces $(a^{p_j})^2 \cdot a^{b} = a^{2p_j + b} = a^{p_{j+1}}$, where $b$ is the next bit (the multiplication by $a$ happens only when $b = 1$). By the theorem on reducing at any point, reducing modulo $n$ after each operation does not change the class. After all $k$ steps, $r \equiv a^e$.

Here is $7^{13} \bmod 11$ by hand. In binary $13 = 1101$, so there are four steps.

| Bit | Square | Multiply by 7 | $r$ now holds |
|---|---|---|---|
| 1 | $1^2 = 1$ | $1 \cdot 7 = 7$ | $7^1$ |
| 1 | $7^2 = 49 \equiv 5$ | $5 \cdot 7 = 35 \equiv 2$ | $7^3$ |
| 0 | $2^2 = 4$ | skipped | $7^6$ |
| 1 | $4^2 = 16 \equiv 5$ | $5 \cdot 7 = 35 \equiv 2$ | $7^{13}$ |

The result is 2. A second route confirms it: $7^2 \equiv 5$, $7^4 \equiv 5^2 = 25 \equiv 3$ and $7^8 \equiv 3^2 = 9$, so $7^{13} = 7^8 \cdot 7^4 \cdot 7 \equiv 9 \cdot 3 \cdot 7 = 189 = 17 \cdot 11 + 2 \equiv 2$.

![Four columns, one per bit of the exponent. A start box feeds the first column. Each column has a blue squaring box on top and an orange box below that multiplies by seven, except the column for the zero bit, whose lower box is dashed and marked skip. Under each column is the power of seven the accumulator holds, and the last column feeds a green result box.](figures/sqmul.svg)

*Figure 4. Square-and-multiply for $7^{13} \bmod 11$. The label under each column is the power the accumulator holds.*

**Cost.** Each bit costs one squaring and at most one multiplication, so a $k$-bit exponent needs at most $2k$ modular multiplications, that is $2(\lfloor \log_2 e \rfloor + 1)$. Each one costs $O(k^2)$ with schoolbook arithmetic, so the whole exponentiation costs $O(k^3)$ for a $k$-bit modulus and exponent. For $k = 2048$ that is at most 4096 multiplications in place of roughly $2^{2048}$.

The program below runs the algorithm with a trace, checks it against Python's built-in three-argument `pow`, and then counts the multiplications for a 127-bit exponent. Like every program in this chapter, it is a toy for learning; real systems use a vetted library whose arithmetic is written to resist the attacks at the end of this chapter.

```python title="modexp.py"
def modexp(a, e, n, trace=False):
    """Left-to-right square-and-multiply: square for every bit, multiply on a 1 bit."""
    r, mults = 1, 0
    for bit in bin(e)[2:]:
        r = r * r % n
        mults += 1
        squared = r
        if bit == "1":
            r = r * a % n
            mults += 1
        if trace:
            step = "multiply" if bit == "1" else "skip    "
            print(f"bit {bit}: square -> {squared:2d}, {step} -> {r}")
    return r, mults


r, m = modexp(7, 13, 11, trace=True)
print("7^13 mod 11 =", r, "with", m, "modular multiplications")
assert r == pow(7, 13, 11) == 7**13 % 11

n = 2**127 - 1                      # a prime modulus of 127 bits
a, e = 2, 3**80                   # e = 3^80 has 127 bits
r, m = modexp(a, e, n)
assert r == pow(a, e, n)
print("127-bit exponent:", m, "multiplications, bound", 2 * e.bit_length())
```

```text output-of="modexp"
bit 1: square ->  1, multiply -> 7
bit 1: square ->  5, multiply -> 2
bit 0: square ->  4, skip     -> 4
bit 1: square ->  5, multiply -> 2
7^13 mod 11 = 2 with 7 modular multiplications
127-bit exponent: 194 multiplications, bound 254
```

The exponent $3^{80}$ has 127 bits, 67 of them equal to 1, so the loop does $127 + 67 = 194$ modular multiplications, below the bound of 254.

## What RSA exponents cost {#rsa-cost}

RSA almost always uses the public exponent $e = 65537 = 2^{16} + 1$. In binary it is a 1, fifteen 0s and a final 1: 17 bits with only two of them set. The first squaring (of 1) and the first multiplication (into 1) do nothing, so implementations start with $r = a$ and skip them. That leaves 16 squarings and 1 multiplication, 17 modular multiplications in total, whatever the size of the modulus. This is why RSA encryption and signature verification are fast.

The private exponent $d$ is about as long as $n$, and roughly half of its bits are 1. For a 2048-bit modulus, decryption costs about 2048 squarings and 1024 multiplications on average, and up to $2 \cdot 2048 = 4096$ modular multiplications in the worst case. On average that is about 180 times the work of encryption, which is why servers that sign or decrypt a lot care so much about speed.

**Windowed exponentiation** reduces the multiplications. Process the exponent $w$ bits at a time: precompute the table $a^0, a^1, \dots, a^{2^w - 1}$, and for each $w$-bit chunk do $w$ squarings and then one multiplication by the table entry the chunk selects (none if the chunk is zero). The squarings stay at about $k$, while the multiplications fall from as many as $k$ to about $k/w + 2^w$. For $w = 4$ and $k = 2048$ that is $2048/4 + 16 = 528$ multiplications instead of up to 2048, with the squarings left out of both counts.

The program below compares the two methods on a 2048-bit exponent derived from SHAKE256, so that the numbers are fixed but look random. The window version uses hexadecimal digits as its 4-bit chunks and starts its count with the 14 multiplications that build the table.

<details><summary>Full program: square-and-multiply against 4-bit windows</summary>

```python title="window.py"
import hashlib

def window4(a, e, n):
    """Fixed 4-bit windows: one table multiply per nonzero hex digit of e."""
    table = [1, a % n]
    for _ in range(14):                       # a^2 .. a^15
        table.append(table[-1] * a % n)
    r, squarings, mults = 1, 0, 14
    for i, h in enumerate(format(e, "x")):
        if i:                                 # shift the partial result 4 bits left
            for _ in range(4):
                r, squarings = r * r % n, squarings + 1
        if h != "0":
            r, mults = r * table[int(h, 16)] % n, mults + 1
    return r, squarings, mults


stream = hashlib.shake_256(b"modular-arithmetic").digest(512)
n = int.from_bytes(stream[:256], "big") | (1 << 2047) | 1   # odd, 2048 bits
e = int.from_bytes(stream[256:], "big") | (1 << 2047)       # 2048-bit exponent
r, s, m = window4(5, e, n)
assert r == pow(5, e, n)
print("exponent bits", e.bit_length(), " one bits", bin(e).count("1"))
print("square-and-multiply: squarings", e.bit_length() - 1, " multiplies", bin(e).count("1") - 1)
print("4-bit window:        squarings", s, " multiplies", m)
```

```text output-of="window"
exponent bits 2048  one bits 1021
square-and-multiply: squarings 2047  multiplies 1020
4-bit window:        squarings 2044  multiplies 498
```

</details>

The squarings barely change, while the multiplications drop from 1020 to 498. That is below the estimate of 528 because some of the 512 hexadecimal digits are zero and the table needs only 14 multiplications.

> [!DEEPER] Going deeper
> Every modular multiplication ends with a reduction, and reduction is a division, the slowest arithmetic operation. **Montgomery multiplication** (Peter Montgomery, 1985) removes it. Choose $R = 2^k > n$ with $n$ odd, and represent each $x$ by $\tilde{x} = xR \bmod n$. The product $\tilde{x}\tilde{y}$ equals $xyR^2$, and the REDC step turns any $T < nR$ into $TR^{-1} \bmod n$ using two multiplications, an addition and a right shift by $k$ bits:
>
> $$\begin{aligned} m &= (T \bmod R) \cdot n' \bmod R, \\ t &= (T + mn)/R, \end{aligned}$$
>
> where $n' \equiv -n^{-1} \pmod R$, followed by one subtraction of $n$ if $t \ge n$. Applied to $\tilde{x}\tilde{y}$ it returns the representative of $xy$, so a whole exponentiation stays in this form and converts back only at the end. Reducing modulo a power of 2 amounts to keeping the low bits, so no division is left. Montgomery multiplication combined with windows is the standard engine of fast RSA and elliptic-curve code, and the [hardware view of public-key operations](/public-key-operations-in-hardware) shows how chips build it. The final conditional subtraction depends on the data, so constant-time code performs it with a mask, as described in the next section.

<Quiz id="q6" />

## Timing leaks and constant-time code {#timing}

Square-and-multiply has a branch, `if bit == "1"`, and the time it takes depends on the secret exponent. A 1 bit costs a squaring and a multiplication; a 0 bit costs only the squaring. In 1996 Paul Kocher showed that an attacker who can measure how long many private-key operations take, on inputs the attacker knows, can recover the exponent bit by bit. The attacker guesses the next bit, predicts for each input how long the work for that bit should take under the guess, and keeps the guess whose predictions agree with the measured times. Each correct bit makes the next prediction possible. Since that paper, any branch or memory access that depends on a secret is treated as a bug in cryptographic code.

Constant-time implementations remove the dependence in several ways.

- **The Montgomery ladder** (Montgomery, 1987) keeps two values, $r_0 = a^{p}$ and $r_1 = a^{p+1}$, and does one multiplication and one squaring for every bit, whatever its value: for a 0 bit, $(r_0, r_1) \leftarrow (r_0^2,\ r_0 r_1)$; for a 1 bit, $(r_0, r_1) \leftarrow (r_0 r_1,\ r_1^2)$. The sequence of operations is identical for all exponents of the same length. It is a standard method for scalar multiplication on elliptic curves. The price is 2 multiplications per bit, against 1.5 on average for square-and-multiply.
- **Selecting without branching.** Both candidates are computed and the right one is chosen with a bit mask or a conditional-move instruction (CMOV on x86), so the instruction stream does not depend on the secret.
- **Hiding table lookups.** A windowed exponentiation reads the table entry the secret chunk selects, and the cache can reveal which entry that was. Scatter-gather layouts interleave the entries so that every lookup touches the same cache lines, and newer code reads every entry and keeps the wanted one with a mask.

The program prints the operations each method performs for two 8-bit exponents with very different numbers of 1 bits. The ladder swaps its two registers with a mask computed from the bit rather than with an `if`. Python's big integers are themselves not constant-time, so this shows the pattern of operations and is not a safe implementation.

```python title="ladder.py"
def square_and_multiply_ops(e):
    """The operations square-and-multiply performs, starting from r = a."""
    return "".join("S" + ("M" if bit == "1" else "") for bit in bin(e)[3:])


def ladder(a, e, n, bits):
    """Montgomery ladder: every bit costs one multiply and one square."""
    r0, r1, ops = 1, a % n, ""
    for i in reversed(range(bits)):
        mask = -((e >> i) & 1)                    # all ones if the bit is 1, else 0
        r0, r1 = (r0 & ~mask) | (r1 & mask), (r1 & ~mask) | (r0 & mask)   # swap if 1
        r0, r1 = r0 * r0 % n, r0 * r1 % n
        r0, r1 = (r0 & ~mask) | (r1 & mask), (r1 & ~mask) | (r0 & mask)   # swap back
        ops += "MS"
    return r0, ops


n, a = 1009, 3
for e in [0b10000001, 0b11111111]:
    sm = square_and_multiply_ops(e)
    r, lad = ladder(a, e, n, 8)
    assert r == pow(a, e, n)
    print(f"e = {e:08b}  square-and-multiply {sm:<15} {len(sm):2d} ops   ladder {len(lad)} ops")
```

```text output-of="ladder"
e = 10000001  square-and-multiply SSSSSSSM         8 ops   ladder 16 ops
e = 11111111  square-and-multiply SMSMSMSMSMSMSM  14 ops   ladder 16 ops
```

The count of square-and-multiply operations reveals how many bits are set, and their order reveals where; the ladder's count is the same for both. The same pattern of squarings and multiplications can also be read from a chip's power consumption, which [simple power analysis](/simple-power-analysis) exploits, and [timing attacks on software](/timing-attacks-on-software) and [constant-time programming](/constant-time-programming) treat the measurement and the defences in depth.

<Quiz id="q7" />

## An exponent to try by hand {#exercise}

Compute $5^{19} \bmod 23$ with square-and-multiply, starting the accumulator at $r = 5$ for the leading bit, and count the modular multiplications.

> [!SOLUTION] Show solution
> 1. In binary $19 = 10011$. The leading 1 sets $r = 5$; the remaining bits are 0, 0, 1, 1.
> 2. Bit 0: square, $5^2 = 25 \equiv 2$. Now $r$ holds $5^2$.
> 3. Bit 0: square, $2^2 = 4$. Now $r$ holds $5^4$.
> 4. Bit 1: square, $4^2 = 16$; multiply, $16 \cdot 5 = 80 = 3 \cdot 23 + 11 \equiv 11$. Now $r$ holds $5^9$.
> 5. Bit 1: square, $11^2 = 121 = 5 \cdot 23 + 6 \equiv 6$; multiply, $6 \cdot 5 = 30 \equiv 7$. Now $r$ holds $5^{19}$.
>
> $$5^{19} \equiv 7 \pmod{23},$$
>
> using 4 squarings and 2 multiplications, 6 modular multiplications in all.

There is a shortcut you cannot use yet: $5^{22} \equiv 1 \pmod{23}$, so $5^{19}$ is the inverse of $5^3$ modulo 23. Finding inverses like that one efficiently, and proving they exist exactly when $\gcd(a, n) = 1$, is the work of the next chapter.
