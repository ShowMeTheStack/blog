---
title: "Groups for Cryptography: Orders, Generators, Discrete Logarithms and Lagrange's Theorem"
slug: "groups-for-cryptography"
date: "2026-12-24"
updated: "2026-12-24"
description: "The algebra behind Diffie-Hellman, elliptic curves and RSA: group axioms, the units modulo n, element orders and generators, cyclic groups, the discrete logarithm problem with baby-step giant-step, Pollard's rho and Pohlig-Hellman, and Lagrange's theorem."
tags: [cryptography, group-theory, cyclic-groups, discrete-logarithm, baby-step-giant-step, pollard-rho, pohlig-hellman, lagrange-theorem, safe-primes]
series: "cryptography"
series_order: 5
teaches: [crypto-group-axioms, crypto-unit-group, crypto-cayley-table, crypto-element-order, crypto-generators-and-safe-primes, crypto-cyclic-groups, crypto-discrete-log-problem, crypto-baby-step-giant-step, crypto-pollard-rho-dlog, crypto-pohlig-hellman, crypto-lagrange-theorem]
mentions: [diffie-hellman, elgamal, elliptic-curve-groups, rsa, quadratic-residues, eulers-totient, index-calculus]
prerequisites: [gcd-and-modular-inverses]
merged_from: []
---

Every encryption scheme needs an operation that can be undone. A block cipher mixes a round key into its state with XOR, and XOR-ing the same key again removes it. Diffie-Hellman key exchange multiplies numbers modulo a prime, and the scheme works because every nonzero number modulo a prime has an inverse. Elliptic-curve cryptography "adds" points on a curve, and each point has a negative that cancels it. These three settings look different, but they obey the same four rules, and a set with an operation that obeys them is called a **group**.

Studying groups in general pays off twice. A fact proved once for all groups holds for XOR, for numbers modulo $p$ and for curve points alike. And the security of Diffie-Hellman, ElGamal and elliptic-curve schemes rests on one question about groups, the discrete logarithm problem, whose difficulty depends on how the group is built. This chapter develops the group theory those schemes need, the algorithms that attack discrete logarithms, and the rules for choosing a group that resists them.

**Prerequisites:** [modular arithmetic](/modular-arithmetic), including [square-and-multiply](/modular-arithmetic#modexp), and [modular inverses](/gcd-and-modular-inverses): $a$ has an inverse modulo $n$ exactly when $\gcd(a, n) = 1$.

## The four group axioms {#axioms}

> [!DEFINITION] Group
> A **group** $(G, \cdot)$ consists of a set $G$ and an operation $\cdot$ on it that obey four rules:
> 1. **closure:** $a \cdot b$ is in $G$ for all $a, b$ in $G$;
> 2. **associativity:** $(a \cdot b) \cdot c = a \cdot (b \cdot c)$;
> 3. **identity:** there is an element $e$ with $e \cdot a = a \cdot e = a$ for every $a$;
> 4. **inverses:** every $a$ has an $a^{-1}$ in $G$ with $a \cdot a^{-1} = a^{-1} \cdot a = e$.
>
> The group is **abelian** if also $a \cdot b = b \cdot a$ for all $a, b$. Its **order** $|G|$ is the number of elements.

Every group in this series is abelian. Two notations are in use. For numbers modulo $n$ we write the operation as multiplication: $ab$, identity 1, inverse $a^{-1}$, and repeated products $g^k$. For elliptic curves we write it as addition: $P + Q$, identity 0 (the point at infinity), inverse $-P$, and repeated sums $kP$. The notation changes nothing about the mathematics; $g^k$ and $kP$ both mean "apply the operation $k$ times".

Some familiar examples:

- $(\mathbb{Z}, +)$, the integers under addition, is an infinite abelian group with identity 0; the inverse of $a$ is $-a$.
- $(\mathbb{Z}/n\mathbb{Z}, +)$, the remainders $0, \dots, n-1$ under addition modulo $n$, is a finite abelian group of order $n$. The inverse of $a \ne 0$ is $n - a$.
- The nonzero real numbers under multiplication form a group in which the inverse of $a$ is $1/a$. Zero has to be left out because it has no reciprocal.
- The $n$-bit strings under XOR, written $(\{0,1\}^n, \oplus)$, form a group of order $2^n$.

The last example is the one symmetric cryptography uses constantly. Take $n = 3$. Closure holds because XOR of two 3-bit strings is a 3-bit string, for example `011` ⊕ `101` = `110`. The identity is `000`, since `101` ⊕ `000` = `101`. Every string is its own inverse: `101` ⊕ `101` = `000`. Each bit position is an independent copy of addition modulo 2, so this group behaves exactly like $(\mathbb{Z}/2\mathbb{Z})^3$. When a block-cipher round XORs a round key $k$ into the state, the inverse round XORs the same $k$, and the identity $x \oplus k \oplus k = x$ is the inverse axiom at work.

![Four boxes, one for each group axiom, each holding a worked XOR example on 3-bit strings: a result that is still 3 bits for closure, two groupings with the same answer for associativity, the all-zero string as identity, and a string XOR-ed with itself giving all zeros for inverses.](figures/xor-axioms.svg)

*Figure 1. The four axioms checked on 3-bit strings under XOR.*

A set and an operation can fail in instructive ways. The next program tests the axioms by brute force over a few small sets. Like every program in this chapter, it is a toy for learning; real systems use a vetted cryptographic library.

<details><summary>Full program</summary>

```python title="axioms.py"
# Check the four group axioms by brute force on a small finite set.
# A toy for learning; real systems use a vetted library.
def is_group(elems, op):
    S = set(elems)
    if any(op(a, b) not in S for a in S for b in S):
        return "not closed"
    if any(op(op(a, b), c) != op(a, op(b, c)) for a in S for b in S for c in S):
        return "not associative"
    ids = [e for e in S if all(op(e, a) == a == op(a, e) for a in S)]
    if not ids:
        return "no identity"
    e = ids[0]
    if any(all(op(a, b) != e for b in S) for a in S):
        return "identity " + str(e) + ", but some element has no inverse"
    return "a group, identity " + str(e)

print("3-bit strings, XOR:  ", is_group(range(8), lambda a, b: a ^ b))
print("011 XOR 101 =", format(0b011 ^ 0b101, "03b"))
print("{1,3,7,9}, x mod 10: ", is_group([1, 3, 7, 9], lambda a, b: a * b % 10))
print("{1..9},    x mod 10: ", is_group(range(1, 10), lambda a, b: a * b % 10))
print("{0..9},    x mod 10: ", is_group(range(10), lambda a, b: a * b % 10))
print("{0..9},    - mod 10: ", is_group(range(10), lambda a, b: (a - b) % 10))
```

</details>

```text output-of="axioms"
3-bit strings, XOR:   a group, identity 0
011 XOR 101 = 110
{1,3,7,9}, x mod 10:  a group, identity 1
{1..9},    x mod 10:  not closed
{0..9},    x mod 10:  identity 1, but some element has no inverse
{0..9},    - mod 10:  not associative
```

Multiplication modulo 10 on all ten remainders has an identity, but 0, 2 and 5 have no inverse. Dropping 0 does not help, because $2 \cdot 5 = 10$ reduces to 0 and leaves the set. Subtraction is closed, yet $(5 - 3) - 1 = 1$ while $5 - (3 - 1) = 3$. The only multiplicative set that passes is $\{1, 3, 7, 9\}$, the remainders that share no factor with 10. That is no accident, and the next section explains it.

<Quiz id="q1" />

## The units modulo n {#units}

> [!DEFINITION] The group of units
> For $n \ge 2$, the **units modulo $n$** are
>
> $$(\mathbb{Z}/n\mathbb{Z})^* = \{\, a \in \{1, \dots, n-1\} : \gcd(a, n) = 1 \,\},$$
>
> with multiplication modulo $n$. Its order is written $\varphi(n)$, Euler's function.

The units form an abelian group. Closure holds because a prime that divided $ab$ would divide $a$ or $b$, so $\gcd(a, n) = \gcd(b, n) = 1$ forces $\gcd(ab, n) = 1$, and reducing $ab$ modulo $n$ does not change its gcd with $n$. Associativity and commutativity come from ordinary integer multiplication. The identity is 1. For inverses, the previous chapter showed that $\gcd(a, n) = 1$ gives an $a^{-1}$ with $a a^{-1} \equiv 1$, and that inverse is itself coprime to $n$, since anything dividing both $a^{-1}$ and $n$ would divide 1.

A small group can be written out completely as a **Cayley table**, whose entry in row $a$ and column $b$ is $ab$. For $n = 10$ the units are $\{1, 3, 7, 9\}$, so $\varphi(10) = 4$.

![A 4 by 4 multiplication table for the units modulo 10, with rows and columns headed 1, 3, 7 and 9. The four cells equal to 1 are circled, one in each row and column, and the inverse pairs are listed beside the table.](figures/cayley10.svg)

*Figure 2. The Cayley table of the units modulo 10, with the identity circled in each row.*

Row 3 reads $3, 9, 1, 7$, so $3 \cdot 7 = 21 \equiv 1$ and $3^{-1} = 7$. Row 9 ends in 1 because $9 \cdot 9 = 81 \equiv 1$, so 9 is its own inverse. Each row and each column contains every element exactly once, like a Sudoku line. The reason is the inverse axiom: if $ab = ac$, multiplying by $a^{-1}$ gives $b = c$, so row $a$ never repeats an entry, and four distinct entries from a four-element set must be all of them. The program below prints the table, checks the permutation property for every row and column, and then looks at other moduli.

<details><summary>Full program</summary>

```python title="cayley.py"
from math import gcd

def units(n):
    return [a for a in range(1, n) if gcd(a, n) == 1]

G = units(10)
print("  x |" + "".join(f"{b:3}" for b in G))
for a in G:
    row = [a * b % 10 for b in G]
    print(f"{a:3} |" + "".join(f"{x:3}" for x in row))
    assert sorted(row) == G                       # every row is a permutation
for b in G:
    assert sorted(a * b % 10 for a in G) == G     # and so is every column
print("inverses:", {a: pow(a, -1, 10) for a in G})

def is_cyclic(n):
    U = units(n)
    return any(len({pow(g, k, n) for k in range(len(U))}) == len(U) for g in U)

print("units mod 8:", units(8), "squares:", [a * a % 8 for a in units(8)])
print("n <= 30, unit group not cyclic:", [n for n in range(2, 31) if not is_cyclic(n)])
```

```text output-of="cayley"
  x |  1  3  7  9
  1 |  1  3  7  9
  3 |  3  9  1  7
  7 |  7  1  9  3
  9 |  9  7  3  1
inverses: {1: 1, 3: 7, 7: 3, 9: 9}
units mod 8: [1, 3, 5, 7] squares: [1, 1, 1, 1]
n <= 30, unit group not cyclic: [8, 12, 15, 16, 20, 21, 24, 28, 30]
```

</details>

**Prime against composite modulus.** When $n = p$ is prime, every number from 1 to $p - 1$ is coprime to $p$, so $(\mathbb{Z}/p\mathbb{Z})^* = \{1, \dots, p-1\}$ and $\varphi(p) = p - 1$. For $p = 7$ that is all six of $1, \dots, 6$. A composite modulus loses the multiples of its prime factors, and the group can lose structure as well. Modulo 8 the units are $1, 3, 5, 7$ and every one of them squares to 1, so no single element can produce the others by repeated multiplication. The section on [cyclic groups](#cyclic) gives this property a name: for a prime modulus the group always has it, while the last line of the output lists the moduli up to 30 where it fails. The Chinese remainder theorem of the [next chapter](/euler-fermat-and-the-crt) explains these failures by splitting a unit group into a product of smaller ones.

**Why RSA hides a group order.** RSA works modulo $n = pq$ for two secret primes. The numbers from 1 to $n - 1$ that are not coprime to $n$ are the $q - 1$ multiples of $p$ and the $p - 1$ multiples of $q$, so

$$\varphi(n) = (n - 1) - (q - 1) - (p - 1) = (p - 1)(q - 1).$$

The modulus $n$ is public, but the group order $\varphi(n)$ is kept secret, and knowing it is as good as knowing the factors. From $n$ and $\varphi(n)$ one gets $p + q = n - \varphi(n) + 1$, and $p$ and $q$ are the roots of $t^2 - (p + q)t + n = 0$. With $n = 143$ and $\varphi(n) = 120$, $p + q = 24$ and the roots of $t^2 - 24t + 143$ are 11 and 13.

> [!DEEPER] Going deeper
> The list in the output follows a classical theorem: $(\mathbb{Z}/n\mathbb{Z})^*$ is cyclic exactly when $n$ is 2, 4, $p^k$ or $2p^k$ for an odd prime $p$. The smallest failure is $n = 8$; the next, $n = 12$, has units $1, 5, 7, 11$, which again all square to 1. Discrete-logarithm cryptography therefore works modulo a prime, where cyclicity is guaranteed.

<Quiz id="q2" />

## Element order and generators {#order}

Repeated multiplication by a fixed element walks through the group. In a finite group the walk has to return to the identity eventually, and how long that takes is the element's order.

> [!DEFINITION] Order, subgroup, generator
> The **order** $\mathrm{ord}(g)$ is the smallest $k > 0$ with $g^k = e$ (infinite if there is none). A **subgroup** $H \le G$ is a subset that contains $e$ and is closed under the operation and under inverses. The powers of $g$ form a subgroup $\langle g \rangle$ with $\mathrm{ord}(g)$ elements. A **generator** (for numbers modulo a prime, a **primitive root**) is an element with $\langle g \rangle = G$, which is the same as $\mathrm{ord}(g) = |G|$.

Modulo 7 the powers of 2 are $2, 4, 8 \equiv 1$, so $\mathrm{ord}(2) = 3$ and 2 reaches only $\{1, 2, 4\}$. The powers of 3 are $3, 2, 6, 4, 5, 1$, so $\mathrm{ord}(3) = 6$ and 3 is a generator. The element 6 is $-1$ modulo 7, and $6^2 = 36 \equiv 1$ gives $\mathrm{ord}(6) = 2$. Small numbers such as 2 look like natural generators, but 2 is not one modulo 7, and a protocol must check rather than assume.

**Safe primes.** A prime $p = 2q + 1$ with $q$ also prime is a **safe prime**. The group $(\mathbb{Z}/p\mathbb{Z})^*$ then has order $2q$, and it contains a subgroup of prime order $q$: the **quadratic residues**, the numbers that are squares modulo $p$. Any square $g = h^2$ with $h \not\equiv \pm 1$ generates that subgroup. Take $p = 23 = 2 \cdot 11 + 1$, a group of order 22. The element 2 is a square (since $5^2 = 25 \equiv 2$), and its order is 11 because

$$2^{11} = 2048 = 89 \cdot 23 + 1.$$

Its powers are $1, 2, 4, 8, 16, 9, 18, 13, 3, 6, 12$, which are exactly the eleven squares modulo 23.

**Testing for a generator.** The order of any element divides the group order, a fact proved in the [Lagrange section](#lagrange) below. So $g$ fails to generate exactly when $g^{(p-1)/r} = 1$ for some prime factor $r$ of $p - 1$, and the test is: $g$ generates $(\mathbb{Z}/p\mathbb{Z})^*$ if and only if $g^{(p-1)/r} \ne 1$ for every prime $r$ dividing $p - 1$. For a safe prime the prime factors of $p - 1 = 2q$ are 2 and $q$, so two checks decide it: $g^2 \ne 1$ and $g^q \ne 1$. That is two modular exponentiations even when $p$ has 2048 bits, which matters because factoring $p - 1$ for an arbitrary large prime would be hopeless.

```python title="orders.py"
def order(g, p):
    k, x = 1, g % p
    while x != 1:
        x, k = x * g % p, k + 1
    return k

print("orders mod 7:", {g: order(g, 7) for g in range(1, 7)})
print("powers of 3 mod 7:", [pow(3, k, 7) for k in range(7)])

p, q = 23, 11                                   # a safe prime: 23 = 2*11 + 1
print("2^11 =", 2**11, "=", 2**11 // p, "* 23 +", 2**11 % p)
sub = [pow(2, k, p) for k in range(q)]
squares = sorted({h * h % p for h in range(1, p)})
print("<2> =", sub)
print("same set as the squares mod 23:", sorted(sub) == squares)

def is_generator(g):                            # two checks suffice for a safe prime
    return pow(g, 2, p) != 1 and pow(g, q, p) != 1

gens = [g for g in range(1, p) if is_generator(g)]
assert gens == [g for g in range(1, p) if order(g, p) == p - 1]
print("generators mod 23:", gens, "count", len(gens))
```

```text output-of="orders"
orders mod 7: {1: 1, 2: 3, 3: 6, 4: 3, 5: 6, 6: 2}
powers of 3 mod 7: [1, 3, 2, 6, 4, 5, 1]
2^11 = 2048 = 89 * 23 + 1
<2> = [1, 2, 4, 8, 16, 9, 18, 13, 3, 6, 12]
same set as the squares mod 23: True
generators mod 23: [5, 7, 10, 11, 14, 15, 17, 19, 20, 21] count 10
```

The two-check test agrees with the slow order computation on every element, and it finds 10 generators modulo 23. The next section predicts that count.

<Quiz id="q3" />

## Cyclic groups {#cyclic}

A group is **cyclic** if some element generates it: $G = \langle g \rangle = \{g^k : k \in \mathbb{Z}\}$. Discrete-logarithm cryptography always works in a cyclic group, usually one of prime order, and the structure of such groups is completely known.

> [!THEOREM] Structure of a cyclic group
> Let $G = \langle g \rangle$ have order $n$.
> 1. For each divisor $d$ of $n$, the element $g^{n/d}$ generates a subgroup of order $d$, and it is the only subgroup of order $d$. There are no other subgroups.
> 2. $g^k$ generates $G$ exactly when $\gcd(k, n) = 1$, so $G$ has $\varphi(n)$ generators.
> 3. The map $g^k \mapsto k$ is an isomorphism from $G$ to $(\mathbb{Z}/n\mathbb{Z}, +)$: multiplying powers adds exponents modulo $n$.

> [!PROOF]
> The powers $g^0, \dots, g^{n-1}$ are distinct and $g^n = e$, so $g^a g^b = g^{(a + b) \bmod n}$, which is part 3. For part 2, $(g^k)^j = e$ exactly when $n$ divides $kj$; the least such $j > 0$ is $n / \gcd(k, n)$, which equals $n$ exactly when $\gcd(k, n) = 1$. For part 1, a subgroup $H \ne \{e\}$ contains some $g^k$ with $0 < k < n$; let $k$ be the smallest such. Dividing any exponent $m$ of an element of $H$ by $k$ leaves a smaller exponent whose power also lies in $H$, so that remainder is 0 and $H = \langle g^k \rangle$. Since $g^n = e$ is in $H$, $k$ divides $n$, and $H$ has $n / k$ elements. The subgroup of order $d$ is therefore $\langle g^{n/d} \rangle$, and it is unique.

Apply it to $(\mathbb{Z}/7\mathbb{Z})^*$, which has order 6 and generator 3. The divisors of 6 are 1, 2, 3 and 6, and the subgroups are

- order 1: $\{1\}$;
- order 2: $\langle 3^3 \rangle = \langle 6 \rangle = \{1, 6\}$;
- order 3: $\langle 3^2 \rangle = \langle 2 \rangle = \{1, 2, 4\}$;
- order 6: the whole group.

The generators are $3^k$ with $\gcd(k, 6) = 1$, that is $k = 1$ or $k = 5$, which gives 3 and $3^5 = 243 \equiv 5$. That is $\varphi(6) = 2$ generators, and the orders printed earlier confirm that only 3 and 5 have order 6. Modulo 23 the count is $\varphi(22) = 10$, as the program found.

![Left: a ring of six circles holding the powers of 3 modulo 7 in order, joined by arrows that each mean multiply by 3, the last arrow returning to 1. Right: the subgroup lattice of the same group, with the whole group at the top, the subgroups {1, 2, 4} and {1, 6} in the middle and {1} at the bottom, lines joining each subgroup to the ones it contains.](figures/powers-of-3.svg)

*Figure 3. Multiplying by 3 walks around all of the units modulo 7 (left); the subgroups correspond to the divisors 1, 2, 3 and 6 (right).*

Part 3 says that every cyclic group of order $n$ is a copy of addition modulo $n$ in disguise. The isomorphism is easy to state, but evaluating it at an element $h$ means finding the $k$ with $g^k = h$, and that is the problem of the next section.

<Quiz id="q4" />

## The discrete logarithm problem {#dlp}

> [!DEFINITION] The DLP
> Given a generator $g$ of a cyclic group $G$ of order $n$ and an element $h = g^x$, find $x$ (an integer from 0 to $n - 1$), written $\log_g h$.

Modulo 7, $3^4 = 81 \equiv 4$, so $\log_3 4 = 4$. Computing $3^4$ took a few multiplications. Going back from 4 to the exponent required trying exponents until one worked, which is trivial for six elements and hopeless for $2^{256}$ of them.

The two directions differ enormously in cost. Square-and-multiply computes $g^x$ with at most about $2 \log_2 x$ group operations, a few thousand for a 2048-bit exponent. The best algorithms that work in every group, using only the group operation and equality tests, need about $\sqrt{n}$ operations to compute a discrete logarithm. That gap is what Diffie and Hellman exploited in their 1976 key exchange: each party publishes $g^a$ or $g^b$, both compute $g^{ab}$, and an eavesdropper who could take logarithms would learn $a$. ElGamal's 1985 encryption and signature schemes and the Digital Signature Algorithm rest on the same problem. Any cyclic group with a hard DLP can host these schemes, and two families are used in practice: subgroups of $(\mathbb{Z}/p\mathbb{Z})^*$ for a large prime $p$, and the groups of points on elliptic curves, proposed for cryptography independently by Miller in 1985 and Koblitz in 1987.

> [!DEEPER] Going deeper
> The $\sqrt{n}$ figure is a lower bound for **generic** algorithms: Shoup proved in 1997 that an algorithm which treats group elements as opaque labels needs on the order of $\sqrt{r}$ operations, where $r$ is the largest prime factor of $n$. The group $(\mathbb{Z}/p\mathbb{Z})^*$ is not opaque: its elements are integers that can be factored, and **index calculus** algorithms use that to compute logarithms in subexponential time. That is why NIST's key-size guidance pairs a 2048-bit prime $p$ with only 112 bits of security and asks for 3072 bits to reach 128, while an elliptic-curve group, for which no such shortcut is known, reaches 128 bits with an order of about 256 bits.

<Quiz id="q5" />

## Baby-step giant-step {#bsgs}

Brute force tries $x = 0, 1, 2, \dots$ and can take up to $n$ steps. Shanks's baby-step giant-step method, published in 1971, trades memory for time and needs only about $2\sqrt{n}$.

Let $m = \lceil \sqrt{n} \rceil$. Every exponent $x < n$ can be written as $x = im + j$ with $0 \le i, j < m$, the quotient and remainder of $x$ divided by $m$. Then

$$h = g^{im + j} \iff h \, g^{-j} = (g^m)^i.$$

The method computes the left side for every $j$ (the **baby steps**) and stores the pairs $(h g^{-j}, j)$ in a hash table. It then computes the right side for $i = 0, 1, 2, \dots$ (the **giant steps**) and looks each value up. The first hit gives $i$ and $j$, and $x = im + j$.

Here it is by hand in $(\mathbb{Z}/23\mathbb{Z})^*$ with generator $g = 5$ and $h = 21$. The order is $n = 22$, so $m = 5$. The inverse of 5 is 14, because $5 \cdot 14 = 70 = 3 \cdot 23 + 1$.

1. Baby steps $h \cdot 14^j$ for $j = 0, \dots, 4$: $21, 18, 22, 9, 11$.
2. Giant steps use $g^m = 5^5 \equiv 20$. The powers $20^i$ for $i = 0, 1, 2$ are $1, 20, 9$.
3. The value 9 appears at giant step $i = 2$ and baby step $j = 3$, so $x = 2 \cdot 5 + 3 = 13$, and indeed $5^{13} \equiv 21$.

![Two rows of boxes. The top row holds the five baby steps, each obtained from the previous by multiplying by the inverse of 5. The bottom row holds the first three giant steps, each obtained by multiplying by 5 to the power m. A dashed line joins the box holding 9 in each row and is labelled with the resulting exponent.](figures/bsgs.svg)

*Figure 4. Baby steps and giant steps for $5^x \equiv 21 \pmod{23}$ meet at 9.*

The program solves a larger instance in the subgroup of prime order $q = 1000151$ inside the safe prime $p = 2q + 1$, and compares the work with brute force.

```python title="bsgs.py"
from math import isqrt

def bsgs(g, h, n, p):
    m = isqrt(n - 1) + 1                    # m = ceil(sqrt(n))
    baby, y, g_inv = {}, h, pow(g, -1, p)
    for j in range(m):                      # baby steps: store h * g^(-j) -> j
        baby.setdefault(y, j)
        y = y * g_inv % p
    gm, z = pow(g, m, p), 1
    for i in range(m):                      # giant steps: (g^m)^i, look each up
        if z in baby:
            return i * m + baby[z], m
        z = z * gm % p
    return None, m

q = 1000151
p = 2 * q + 1                               # a safe prime
g = 4                                       # a square other than 1, so its order is q
h = pow(g, 654321, p)
x, m = bsgs(g, h, q, p)
print("m =", m, " x =", x, " check:", pow(g, x, p) == h)

k, y = 0, 1                                 # brute force: try g^0, g^1, g^2, ...
while y != h:
    y, k = y * g % p, k + 1
print("brute force multiplications:", k, " BSGS at most:", 2 * m)
```

```text output-of="bsgs"
m = 1001  x = 654321  check: True
brute force multiplications: 654321  BSGS at most: 2002
```

Both the time and the table size are $O(\sqrt{n})$. For a group of order about $2^{256}$, $\sqrt{n} \approx 2^{128}$, and a table with $2^{128}$ entries could never be stored. The running time is out of reach too, but memory gives out first, and the next method removes it.

## Pollard's rho {#rho}

Pollard's rho method, published in 1978, keeps the $O(\sqrt{n})$ running time and needs only a constant amount of memory. It replaces the table by a walk that eventually repeats itself.

Define a step that maps an element $y = g^a h^b$ to a new element whose exponents $a, b$ are still known. The usual choice splits the group into three parts by $y \bmod 3$ and either multiplies by $h$ (adding 1 to $b$), squares (doubling $a$ and $b$) or multiplies by $g$ (adding 1 to $a$). The walk behaves like a random sequence, and a random sequence in a set of $n$ elements repeats a value after about $\sqrt{n}$ steps (the birthday bound). Drawn on paper, the sequence runs along a tail into a loop, like the Greek letter ρ. Floyd's cycle-finding trick detects the loop without storing it: a tortoise takes one step per round and a hare takes two, and they meet inside the loop.

At a meeting point $g^{a_1} h^{b_1} = g^{a_2} h^{b_2}$. Substituting $h = g^x$ gives

$$a_1 + b_1 x \equiv a_2 + b_2 x \pmod{n}, \qquad x \equiv \frac{a_2 - a_1}{b_1 - b_2} \pmod{n},$$

which works whenever $b_1 - b_2$ is invertible modulo $n$. With $n$ prime that fails only when $b_1 = b_2$, and the remedy is to start the walk again from a different point. The program below runs rho on the instance that baby-step giant-step just solved.

<details><summary>Full program</summary>

```python title="rho.py"
q = 1000151
p, g = 2 * q + 1, 4               # the same safe prime and generator of order q
h = pow(g, 654321, p)

def step(y, a, b):                # keeps y = g^a * h^b
    if y % 3 == 0:
        return y * h % p, a, (b + 1) % q
    if y % 3 == 1:
        return y * y % p, 2 * a % q, 2 * b % q
    return y * g % p, (a + 1) % q, b

def rho(a0):
    tort = hare = (pow(g, a0, p), a0, 0)
    rounds = 0
    while rounds == 0 or tort[0] != hare[0]:
        tort, hare, rounds = step(*tort), step(*step(*hare)), rounds + 1
    (_, a1, b1), (_, a2, b2) = tort, hare
    if (b1 - b2) % q == 0:
        return None, rounds       # a useless collision: start elsewhere
    return (a2 - a1) * pow(b1 - b2, -1, q) % q, rounds

a0 = 1
while (result := rho(a0))[0] is None:
    a0 += 1
x, rounds = result
print("start a0 =", a0, " x =", x, " check:", pow(g, x, p) == h)
print("rounds:", rounds, " group operations:", 3 * rounds)
```

```text output-of="rho"
start a0 = 1  x = 654321  check: True
rounds: 990  group operations: 2970
```

</details>

The tortoise and the hare met after 990 rounds, which is 2970 steps of the walk. That is close to $\sqrt{q} \approx 1000$ rounds, and the program held only two triples $(y, a, b)$ at any moment, where the baby-step table held 1001 entries. Rho is the practical generic attack, and it sets the security of elliptic-curve groups: a group of order about $2^{256}$ costs about $2^{128}$ operations to attack, so it offers about 128-bit security.

<Quiz id="q6" />

## Pohlig-Hellman and the choice of group order {#pohlig-hellman}

A large group is not automatically a hard one. Pohlig and Hellman showed in 1978 that a discrete logarithm in a group of order $n$ is only as hard as a discrete logarithm in the largest prime-order subgroup.

The idea is to project the problem into small subgroups. Suppose $n = q_1^{e_1} \cdots q_k^{e_k}$. Raising both sides of $h = g^x$ to the power $n / q_i^{e_i}$ gives

$$h^{\,n/q_i^{e_i}} = \left(g^{\,n/q_i^{e_i}}\right)^{x},$$

an equation in the subgroup of order $q_i^{e_i}$, where only $x \bmod q_i^{e_i}$ matters. That residue can be found one base-$q_i$ digit at a time, and each digit is a logarithm in a subgroup of prime order $q_i$, solved by brute force or baby-step giant-step. The residues modulo all the prime powers then determine $x$ modulo $n$, by the Chinese remainder theorem of the next chapter. The total cost is

$$O\Big(\sum_i e_i \big(\log n + \sqrt{q_i}\,\big)\Big)$$

group operations, which is tiny whenever every prime factor $q_i$ is small.

Take the prime $p = 1009$. The group $(\mathbb{Z}/1009\mathbb{Z})^*$ has order $1008 = 2^4 \cdot 3^2 \cdot 7$, whose largest prime factor is 7, and 11 is a generator. The program below recovers an exponent with a handful of digit trials.

```python title="pohlig.py"
p, g = 1009, 11                   # 11 generates all of (Z/1009Z)*
n = p - 1                         # 1008 = 2^4 * 3^2 * 7
factors = {2: 4, 3: 2, 7: 1}
h = pow(g, 500, p)                # pretend we do not know the 500

parts, tries = [], 0
for q, e in factors.items():
    gq = pow(g, n // q, p)        # has order q
    xq = 0
    for k in range(e):            # find x mod q^e one base-q digit at a time
        t = pow(h * pow(g, -xq, p) % p, n // q ** (k + 1), p)
        d = 0
        while pow(gq, d, p) != t:
            d, tries = d + 1, tries + 1
        xq += d * q ** k
    parts.append((xq, q ** e))
    print(f"x mod {q ** e:2} = {xq}")

x, M = 0, 1                       # glue the parts together (CRT)
for r, m in parts:
    x, M = x + M * ((r - x) * pow(M, -1, m) % m), M * m
print("x =", x, " check:", pow(g, x, p) == h, " digit trials:", tries)
```

```text output-of="pohlig"
x mod 16 = 4
x mod  9 = 5
x mod  7 = 3
x = 500  check: True  digit trials: 7
```

So 1009 is prime and still a bad choice for Diffie-Hellman. A prime modulus is not enough; the group order must have a large prime factor, and the protocol should work in the subgroup of that prime order. Safe primes deliver this directly: the order $2q$ has the large prime factor $q$, and the squares form the subgroup of order $q$. The finite-field Diffie-Hellman groups standardised in RFC 7919, such as its 2048-bit group, all use safe primes. Elliptic curves are chosen with a group order that is prime or a small cofactor times a prime; the NIST curve P-256 has prime order, and Curve25519 has cofactor 8.

<Quiz id="q7" />

## Lagrange's theorem {#lagrange}

The generator test and the list of possible subgroups both relied on one fact: the size of a subgroup divides the size of the group. That is Lagrange's theorem, and its proof cuts the group into equal pieces.

> [!DEFINITION] Coset and index
> For a subgroup $H \le G$ and an element $a \in G$, the **left coset** is $aH = \{ah : h \in H\}$. The **index** $[G : H]$ is the number of distinct cosets.

Take $G = (\mathbb{Z}/7\mathbb{Z})^*$ and $H = \{1, 2, 4\}$. Then $1H = \{1, 2, 4\}$ and $3H = \{3, 6, 12\} = \{3, 6, 5\}$. Every other coset repeats one of these two: $2H = 4H = H$ and $5H = 6H = 3H$. The six elements split into two blocks of three.

![The six units modulo 7 drawn as circles inside one large rounded rectangle, which is divided into two equal regions. The left region, labelled H, holds 1, 2 and 4. The right region, labelled 3H, holds 3, 6 and 5. A line below states that the index is 2.](figures/cosets.svg)

*Figure 5. The two cosets of $H = \{1, 2, 4\}$ split the six units modulo 7 into equal halves.*

> [!THEOREM] Lagrange's theorem
> For a finite group $G$ and any subgroup $H$, the order $|H|$ is a divisor of $|G|$, and $[G : H] = |G| / |H|$.

> [!PROOF]
> 1. Each coset has $|H|$ elements. Multiplying by $a$ pairs the elements of $H$ one to one with those of $aH$, because $ah_1 = ah_2$ gives $h_1 = h_2$ after multiplying by $a^{-1}$.
> 2. Two cosets are equal or disjoint. If $ah_1 = bh_2$, then $a = b h_2 h_1^{-1}$ lies in $bH$, so every $ah$ is in $bH$ and $aH \subseteq bH$; by symmetry the cosets are equal.
> 3. Since $e \in H$, each $a$ belongs to $aH$. The distinct cosets therefore cover $G$ without overlapping; there are $[G : H]$ of them with $|H|$ elements each, and $|G| = [G:H] \cdot |H|$.

Three consequences are used throughout cryptography.

1. **The order of an element divides the group order.** Apply the theorem to $H = \langle g \rangle$, which has $\mathrm{ord}(g)$ elements.
2. **$g^{|G|} = e$ for every $g$.** Write $|G| = \mathrm{ord}(g) \cdot c$; then $g^{|G|} = (g^{\mathrm{ord}(g)})^c = e^c = e$.
3. **The index is always a whole number,** so a group of order 6 can only have elements of order 1, 2, 3 or 6. The orders 4 and 5 cannot occur, which matches the orders found modulo 7.

**The link to RSA.** In $(\mathbb{Z}/n\mathbb{Z})^*$ with $n = pq$ the group order is $\varphi(n) = (p - 1)(q - 1)$, so consequence 2 says $m^{\varphi(n)} \equiv 1$ for every $m$ coprime to $n$. RSA picks exponents with $ed = 1 + k\varphi(n)$, and then

$$m^{ed} = m^{1 + k\varphi(n)} = m \cdot \left(m^{\varphi(n)}\right)^k \equiv m \pmod{n}.$$

The toy below uses $p = 11$ and $q = 13$, so $n = 143$ and $\varphi(n) = 120$. With $e = 7$ the decryption exponent is $d = 103$, since $7 \cdot 103 = 721 = 6 \cdot 120 + 1$. The program also tests Lagrange's corollaries on every unit of every modulus below 100.

<details><summary>Full program</summary>

```python title="lagrange.py"
from math import gcd

G, H = range(1, 7), [1, 2, 4]          # (Z/7Z)* and the subgroup generated by 2
print("cosets:", sorted({tuple(sorted(a * h % 7 for h in H)) for a in G}))

for n in range(2, 100):                # Lagrange, tested on every unit group
    U = [a for a in range(1, n) if gcd(a, n) == 1]
    for g in U:
        size = len({pow(g, k, n) for k in range(len(U))})
        assert len(U) % size == 0 and pow(g, len(U), n) == 1
print("every unit mod n < 100: ord(g) divides |G| and g^|G| = 1")

p, q, e = 11, 13, 7                    # toy RSA
n, phi = p * q, (p - 1) * (q - 1)
d = pow(e, -1, phi)
print("n =", n, " phi =", phi, " d =", d, " e*d =", e * d)
units = [m for m in range(n) if gcd(m, n) == 1]
assert all(pow(pow(m, e, n), d, n) == m for m in units)
print("decryption undoes encryption for all", len(units), "units mod", n)
print("and for all", n, "residues:", all(pow(m, e * d, n) == m for m in range(n)))
```

</details>

```text output-of="lagrange"
cosets: [(1, 2, 4), (3, 5, 6)]
every unit mod n < 100: ord(g) divides |G| and g^|G| = 1
n = 143  phi = 120  d = 103  e*d = 721
decryption undoes encryption for all 120 units mod 143
and for all 143 residues: True
```

The last line goes beyond what Lagrange's theorem proves: RSA also decrypts the 23 messages that share a factor with $n$, such as 0, 11 and 13. Lagrange says nothing about them because they are not in the group. The [next chapter](/euler-fermat-and-the-crt) proves it with Euler's theorem and the Chinese remainder theorem.

<Quiz id="q8" />

## A safe prime to try by hand {#exercise}

The prime $p = 47$ is safe, since $47 = 2 \cdot 23 + 1$. Decide whether 5 generates $(\mathbb{Z}/47\mathbb{Z})^*$, using the two-check test, and then say how many generators the group has and what orders its elements can have.

> [!SOLUTION] Show solution
> 1. The group order is $p - 1 = 46 = 2 \cdot 23$, so 5 generates exactly when $5^2 \not\equiv 1$ and $5^{23} \not\equiv 1$.
> 2. $5^2 = 25$, which is not 1.
> 3. For $5^{23}$, square and multiply: $5^2 = 25$, $5^4 = 625 = 13 \cdot 47 + 14 \equiv 14$, $5^8 \equiv 14^2 = 196 \equiv 8$, $5^{16} \equiv 64 \equiv 17$. Since $23 = 16 + 4 + 2 + 1$,
>
>    $$5^{23} \equiv 17 \cdot 14 \cdot 25 \cdot 5 \pmod{47}.$$
>
>    Step by step, $17 \cdot 14 = 238 \equiv 3$, then $3 \cdot 25 = 75 \equiv 28$, then $28 \cdot 5 = 140 \equiv 46$. So $5^{23} \equiv 46 \equiv -1$, which is not 1.
> 4. Both checks pass, so 5 is a generator. The value $-1$ in step 3 also shows that 5 is not a square modulo 47, because every square has $g^{23} = 1$.
> 5. The group is cyclic of order 46, so its generators are the powers $5^k$ with $\gcd(k, 46) = 1$. Among $k = 1, \dots, 45$ these are the odd values other than 23, which gives $\varphi(46) = 22$ generators. By Lagrange every element has order 1, 2, 23 or 46.

The next chapter turns the corollary $g^{|G|} = e$ into the theorems of Fermat and Euler, and adds the Chinese remainder theorem, which explains both the unit groups that fail to be cyclic and the RSA messages that lie outside the group.
