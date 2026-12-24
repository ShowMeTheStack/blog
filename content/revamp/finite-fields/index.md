---
title: "Finite Fields: GF(p), GF(2^n) and the Arithmetic Inside AES"
slug: "finite-fields"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a field is, which finite fields exist, prime fields and the special primes that make elliptic curves fast, and the binary fields built from polynomials over GF(2), down to xtime, MixColumns and the inversion inside the AES S-box."
tags: [cryptography, finite-fields, galois-fields, prime-fields, binary-fields, irreducible-polynomials, aes, xtime, mixcolumns, s-box]
series: "cryptography"
series_order: 7
teaches: [crypto-field-definition, crypto-zero-divisors, crypto-finite-field-orders, crypto-field-characteristic, crypto-prime-fields, crypto-special-primes-fast-reduction, crypto-polynomials-over-gf2, crypto-irreducible-polynomials, crypto-binary-extension-fields, crypto-primitive-element-and-log-tables, crypto-xtime-and-mixcolumns, crypto-gf2n-inverses, crypto-field-choice]
mentions: [hws-aes-sbox-gf28, hws-gcm-and-ghash, lagrange-interpolation, shamir-secret-sharing, reed-solomon-codes, carry-less-multiplication]
prerequisites: [euler-fermat-and-the-crt]
merged_from: []
---

The integers modulo $n$ let us add, subtract and multiply, but [division](/modular-arithmetic#division-mod-n) works only for the elements that are coprime to $n$. Cryptography keeps running into that limitation. Solving an equation, inverting a matrix, undoing an encryption step or interpolating a polynomial all need division by every value that is not zero. A **field** is a number system in which that always works, and a **finite field** is one with finitely many elements, so that every value fits in a fixed number of bits and every computation is exact.

Two families of finite fields carry almost all of modern cryptography. Prime fields $GF(p)$ are the integers modulo a prime, and Diffie-Hellman, DSA and most elliptic curves compute in them. Binary fields $GF(2^n)$ have bit strings as elements, and AES treats every byte of its state as an element of $GF(2^8)$. This chapter builds both, shows how the particular primes and polynomials in the standards make the arithmetic fast, and ends inside the AES S-box.

## What makes a field {#field}

You already know three fields: the rational numbers $\mathbb{Q}$, the real numbers $\mathbb{R}$ and the complex numbers $\mathbb{C}$. In each one you can add, subtract, multiply and divide by anything except 0, and the familiar rules of algebra hold. The definition lists exactly those rules, using the language of [groups](/groups-for-cryptography).

> [!DEFINITION] Field
> A field is a set $F$ with an addition and a multiplication such that
> 1. $(F, +)$ is an abelian group with identity 0;
> 2. the nonzero elements $F \setminus \{0\}$ form an abelian group under multiplication, with identity 1;
> 3. multiplication distributes over addition: $a(b + c) = ab + ac$.

The second rule is the demanding one. It says every nonzero $a$ has a multiplicative inverse $a^{-1}$ with $a \cdot a^{-1} = 1$, so division $b / a$ means $b \cdot a^{-1}$.

The integers $\mathbb{Z}$ fail this rule: 2 has no integer inverse, because $\frac{1}{2}$ is not an integer. The integers modulo 6 fail it too. The multiples of 2 modulo 6 are only 0, 2 and 4, so no $b$ gives $2b \equiv 1 \pmod 6$.

Something worse happens in $\mathbb{Z}/6\mathbb{Z}$: $2 \cdot 3 = 6 \equiv 0$. Two nonzero elements whose product is 0 are called **zero divisors**, and a field never has them. Suppose $ab = 0$ with $a \neq 0$. Multiplying both sides by $a^{-1}$ gives $b = a^{-1} \cdot 0 = 0$. The practical consequence is cancellation: in a field, $ax = ay$ with $a \neq 0$ forces $x = y$, so an equation $ax = c$ has exactly one solution. In $\mathbb{Z}/6\mathbb{Z}$ the equation $2x = 4$ has the two solutions $x = 2$ and $x = 5$, and $2x = 3$ has none.

> [!THEOREM] When the integers modulo n form a field
> $\mathbb{Z}/n\mathbb{Z}$ is a field if and only if $n$ is prime.

> [!PROOF]
> If $n = rs$ with $1 < r, s < n$, then $r$ and $s$ are nonzero modulo $n$ but $rs \equiv 0$, so they are zero divisors and $\mathbb{Z}/n\mathbb{Z}$ is not a field. If $n$ is prime, every $a$ with $1 \le a \le n - 1$ has $\gcd(a, n) = 1$, so the [extended Euclidean algorithm](/gcd-and-modular-inverses) finds integers $u, v$ with $au + nv = 1$. Reducing modulo $n$ gives $au \equiv 1$, so $u$ is the inverse of $a$. The remaining rules are inherited from the integers.

<Quiz id="q1" />

## Which finite fields exist {#orders}

The number of elements of a finite field is its **order**. A famous theorem, proved in algebra courses and quoted here without proof, says which orders are possible.

> [!THEOREM] Orders of finite fields
> A finite field with $q$ elements exists if and only if $q = p^k$ for a prime $p$ and an integer $k \ge 1$. Any two finite fields of the same order are isomorphic: they have the same structure, with the elements renamed.

Since the size determines the field up to renaming, we can speak of *the* field of order $q$ and write $GF(q)$, for "Galois field" after Évariste Galois, or $\mathbb{F}_q$. There are fields with 2, 3, 4, 5, 7, 8 and 9 elements, and none with 6, 10, 12 or 15. Be careful with the prime powers that are not primes. A field with 4 elements exists, but it is not $\mathbb{Z}/4\mathbb{Z}$, where $2 \cdot 2 = 0$. It is built from polynomials, as the later sections of this chapter show for every power of 2.

The second number that describes a field is its **characteristic**: the smallest $m$ such that adding 1 to itself $m$ times gives 0. In $\mathbb{Z}/7\mathbb{Z}$ seven 1s add up to 0, so the characteristic is 7. The characteristic of $GF(p^k)$ is always $p$. It must be a prime, because if $m = rs$ with $r, s > 1$, then $(r \cdot 1)(s \cdot 1) = m \cdot 1 = 0$ would be a product of two nonzero elements equal to 0.

Characteristic 2 has a consequence that shapes all of the binary arithmetic later in this chapter. If $1 + 1 = 0$, then for every element $a$

$$
a + a = (1 + 1)\,a = 0,
$$

so every element is its own negative, and subtraction is the same operation as addition. When the elements are bit strings, that operation is XOR.

> [!DEEPER] Going deeper: why the order must be a prime power
> In a field of characteristic $p$, the multiples $0, 1, 1 + 1, \dots$ of 1 form a copy of $\mathbb{Z}/p\mathbb{Z}$ inside it, its **prime subfield**. The whole field is then a vector space over that subfield: you can add elements and multiply them by the scalars $0, \dots, p - 1$. A finite vector space has a finite basis $e_1, \dots, e_k$, and each element is exactly one combination $c_1 e_1 + \dots + c_k e_k$ with $p$ choices for every coefficient, so there are $p^k$ elements. Showing that a field of every order $p^k$ exists, and that it is unique, takes more work: one proves that irreducible polynomials of every degree exist over $GF(p)$ and builds the field from one of them, as this chapter does for $p = 2$.

<Quiz id="q2" />

## Prime fields {#prime-fields}

The simplest finite fields are the **prime fields** $GF(p) = \{0, 1, \dots, p - 1\}$ with addition and multiplication modulo a prime $p$. Every nonzero element is coprime to $p$, so every nonzero element has an inverse, as the proof above showed.

Take $p = 7$. Addition and multiplication are ordinary clock arithmetic: $5 + 4 = 9 \equiv 2$, and $3 \cdot 5 = 15 \equiv 1$. The second line says that 3 and 5 are inverses of each other, so $3^{-1} = 5$ and $5^{-1} = 3$. Division is multiplication by an inverse:

$$
\frac{4}{3} = 4 \cdot 3^{-1} = 4 \cdot 5 = 20 \equiv 6 \pmod 7,
$$

and indeed $6 \cdot 3 = 18 \equiv 4$. Figure 1 shows the whole multiplication table. Every row of $GF(7)$ contains each nonzero value exactly once, including exactly one 1, which is why every inverse exists and is unique.

![Two tables. The upper one is the multiplication table of GF(7) for the values 1 to 6, with the cell holding 1 highlighted in every row: 1 times 1, 2 times 4, 3 times 5, 4 times 2, 5 times 3 and 6 times 6. Every row holds each of the values 1 to 6 once. The lower one shows the rows of 2 and 3 in Z/6Z for the multipliers 1 to 5: the row of 2 is 2, 4, 0, 2, 4 and the row of 3 is 3, 0, 3, 0, 3, with the zeros highlighted and no 1 in either row.](figures/gf7-table.svg)

*Figure 1. Every row of GF(7) contains a 1, so every nonzero element has an inverse. In Z/6Z the rows of 2 and 3 contain no 1 and do contain 0.*

The program below finds each inverse by searching its row for the 1, checks it against two methods from earlier chapters (Python's `pow(a, -1, p)`, which runs the extended Euclidean algorithm, and $a^{p-2}$ from [Fermat's little theorem](/euler-fermat-and-the-crt)), and then tests which $\mathbb{Z}/n\mathbb{Z}$ are fields for $n$ from 6 to 12. Like every program in this chapter, it is a toy for learning; real systems use a vetted cryptographic library.

```python title="gf7.py"
# Arithmetic in GF(7), and a test of which Z/nZ are fields.
p = 7
print("5 + 4 =", (5 + 4) % p, "   3 * 5 =", (3 * 5) % p)

inv = {}
for a in range(1, p):
    inv[a] = next(b for b in range(1, p) if a * b % p == 1)  # find the 1 in row a
    assert inv[a] == pow(a, -1, p) == pow(a, p - 2, p)         # Euclid and Fermat agree
print("inverses:", "  ".join(f"{a}->{inv[a]}" for a in inv))
print("4 / 3 =", 4 * inv[3] % p)

for n in range(6, 13):
    units = [a for a in range(1, n) if any(a * b % n == 1 for b in range(n))]
    zd = [(a, b) for a in range(2, n) for b in range(a, n) if a * b % n == 0]
    if len(units) == n - 1:
        verdict = "a field"
    else:
        verdict = f"not a field ({zd[0][0]} * {zd[0][1]} = 0)"
    print(f"{'Z/%dZ' % n:6} {len(units):2d} of {n - 1:2d} nonzero invertible, {verdict}")
```

```text output-of="gf7"
5 + 4 = 2    3 * 5 = 1
inverses: 1->1  2->4  3->5  4->2  5->3  6->6
4 / 3 = 6
Z/6Z    2 of  5 nonzero invertible, not a field (2 * 3 = 0)
Z/7Z    6 of  6 nonzero invertible, a field
Z/8Z    4 of  7 nonzero invertible, not a field (2 * 4 = 0)
Z/9Z    6 of  8 nonzero invertible, not a field (3 * 3 = 0)
Z/10Z   4 of  9 nonzero invertible, not a field (2 * 5 = 0)
Z/11Z  10 of 10 nonzero invertible, a field
Z/12Z   4 of 11 nonzero invertible, not a field (2 * 6 = 0)
```

Only 7 and 11 give fields. The line for 9 deserves a second look: 9 is a prime power, so a field with 9 elements exists, but $\mathbb{Z}/9\mathbb{Z}$ is not it, since $3 \cdot 3 \equiv 0$. A composite modulus never gives a field, and code that divides modulo a composite number silently produces wrong answers for the elements without inverses.

Prime fields are where public-key cryptography based on discrete logarithms lives. Finite-field Diffie-Hellman and DSA work in the multiplicative group $GF(p)^*$ of nonzero elements, with primes of 2048 to 4096 bits. Elliptic-curve cryptography uses points whose coordinates lie in $GF(p)$, for primes of 256 to 521 bits.

## Primes chosen for fast reduction {#special-primes}

Every multiplication in $GF(p)$ is followed by a reduction modulo $p$. For a $k$-bit prime the product of two elements has up to $2k$ bits, and reducing it by a general method costs on the order of $k^2$ bit operations, about as much as the multiplication itself. An elliptic-curve signature performs thousands of these reductions, so the standards choose primes that make the reduction cheap. The trick is to pick $p$ close to a power of 2.

**Mersenne primes.** If $p = 2^k - 1$, then $2^k \equiv 1 \pmod p$. Split a number $a$ into its high bits and its low $k$ bits, $a = a_{\mathrm{hi}} \cdot 2^k + a_{\mathrm{lo}}$. Replacing $2^k$ by 1 gives

$$
a \equiv a_{\mathrm{hi}} + a_{\mathrm{lo}} \pmod p,
$$

which is a shift, a mask and an addition. Repeat until the result has at most $k$ bits. With the friendly prime $31 = 2^5 - 1$ and $a = 1000$: the high part is $1000 \gg 5 = 31$ and the low 5 bits are 8, so $a \equiv 31 + 8 = 39$. One more fold gives $1 + 7 = 8$, and indeed $1000 = 32 \cdot 31 + 8$.

Mersenne primes are rare. Only 52 are known as of 2025, and the only exponents up to 521 that give one are 2, 3, 5, 7, 13, 17, 19, 31, 61, 89, 107, 127 and 521. There is no Mersenne prime of 256 bits, for example. The NIST curve P-521 uses $2^{521} - 1$, the largest prime of this list.

**Pseudo-Mersenne primes.** For $p = 2^k - c$ with a small $c$, we have $2^k \equiv c$, so

$$
a \equiv a_{\mathrm{hi}} \cdot c + a_{\mathrm{lo}} \pmod p,
$$

which costs one multiplication by the small number $c$. With $29 = 2^5 - 3$: $1000 \equiv 31 \cdot 3 + 8 = 101$, and $101 \equiv 3 \cdot 3 + 5 = 14$. Curve25519 works modulo $2^{255} - 19$, so its reduction multiplies the high half by 19 and adds. It is the curve behind the X25519 key exchange that TLS 1.3 and the Signal protocol use.

**Generalised Mersenne (Solinas) primes.** These are sums and differences of a few powers of 2 whose exponents are multiples of the word size. The prime of NIST P-256 is

$$
p_{256} = 2^{256} - 2^{224} + 2^{192} + 2^{96} - 1.
$$

Its $2^{256}$ can be rewritten in terms of lower powers, so the high 32-bit words of a product are added and subtracted into the low ones in rearranged positions, with no multiplications at all. Curve448 uses the Solinas prime $2^{448} - 2^{224} - 1$.

The program folds the two friendly examples, checks the published hexadecimal form of the P-256 prime, and reduces a product of two field elements modulo $2^{255} - 19$ and $2^{521} - 1$, comparing each result with Python's `%`.

<details><summary>Full program: folding modulo special primes, with its output</summary>

```python title="reduce.py"
# Reduction modulo special primes by folding, checked against Python's %.
import hashlib


def fold(a, k, c):              # p = 2^k - c, so 2^k = c (mod p)
    p, mask, folds = (1 << k) - c, (1 << k) - 1, 0
    while a >> k:
        a, folds = (a >> k) * c + (a & mask), folds + 1   # a_hi * c + a_lo
    return (a - p if a >= p else a), folds


for k, c in [(5, 1), (5, 3)]:
    r, folds = fold(1000, k, c)
    print(f"1000 mod {(1 << k) - c} = {r} after {folds} folds")

p256 = 2**256 - 2**224 + 2**192 + 2**96 - 1
assert f"{p256:x}" == "ffffffff00000001" + "0" * 24 + "ffffffff" * 3   # SP 800-186

for name, k, c in [("2^255 - 19", 255, 19), ("2^521 - 1", 521, 1)]:
    p = (1 << k) - c
    x, y = (int.from_bytes(hashlib.shake_256(s + name.encode()).digest(80), "big") % p
            for s in (b"x", b"y"))   # two fixed field elements
    r, folds = fold(x * y, k, c)
    assert r == x * y % p
    print(f"p = {name}: a {(x * y).bit_length()}-bit product, {folds} fold, same as %")
```

```text output-of="reduce"
1000 mod 31 = 8 after 2 folds
1000 mod 29 = 14 after 2 folds
p = 2^255 - 19: a 504-bit product, 1 fold, same as %
p = 2^521 - 1: a 1038-bit product, 1 fold, same as %
```

</details>

In the run, a 504-bit product modulo $2^{255} - 19$ and a 1038-bit product modulo $2^{521} - 1$ each needed a single fold, plus at most one final subtraction of $p$, and both agreed with `%`. Real implementations split the numbers into machine words and fold word by word, but the algebra is the same.

<Quiz id="q3" />

## Polynomials over GF(2) {#polynomials}

Prime fields have prime sizes. AES wants a field whose elements are bytes, which means a field with $2^8 = 256$ elements, and no prime field has that size. The construction that provides it repeats the step from integers to $\mathbb{Z}/p\mathbb{Z}$, with polynomials in place of integers.

> [!DEFINITION] Polynomials over GF(2)
> A polynomial over $GF(2)$ has coefficients 0 or 1. Polynomials are added coefficient by coefficient modulo 2, and multiplied in the usual way with every coefficient of the result reduced modulo 2.

Store a polynomial as a bit string, with bit $i$ holding the coefficient of $x^i$: $x^2 + x$ is 110 and $x + 1$ is 011. Adding coefficients modulo 2 is XOR, so

$$
\begin{aligned}
(x^2 + x) + (x + 1) &= x^2 + 1,\\
110 \oplus 011 &= 101 .
\end{aligned}
$$

The two $x$ terms cancel, as $1 + 1 = 0$ says they must. Multiplication works like the long multiplication of school, except that the shifted copies are combined with XOR, so no carries ever move between positions. This is **carry-less multiplication**:

$$
(x + 1)(x + 1) = x^2 + 2x + 1 = x^2 + 1 ,
$$

because the coefficient 2 is 0 modulo 2.

> [!DEFINITION] Irreducible polynomial
> A polynomial of degree at least 1 is **irreducible** over $GF(2)$ if it cannot be written as a product of two polynomials of degree at least 1.

Irreducible polynomials play the part of the primes. For degree 2 or 3 there is a quick test: such a polynomial factors exactly when it has a factor of degree 1, that is, a root, and over $GF(2)$ there are only two values to try. Here $f(0)$ is the constant term and $f(1)$ is the number of terms modulo 2.

- $x^2 + x + 1$: $f(0) = 1$ and $f(1) = 1 + 1 + 1 = 1$. No root, so it is irreducible, and it is the only irreducible polynomial of degree 2.
- $x^2 + 1$: $f(1) = 1 + 1 = 0$, so it has the root 1, and indeed $x^2 + 1 = (x + 1)^2$.
- $x^4 + x + 1$ has no root either, since $f(0) = 1$ and $f(1) = 1$. A quartic without roots could still be a product of two quadratics without roots, but the only such product is $(x^2 + x + 1)^2 = x^4 + x^2 + 1$. So $x^4 + x + 1$ is irreducible, while $x^4 + x^2 + 1$, which has no root, is not.

The polynomial AES uses is $m(x) = x^8 + x^4 + x^3 + x + 1$. Its coefficient string is 1 0001 1011, which is 0x11B in hexadecimal.

The program stores polynomials as Python integers, multiplies them carry-lessly, tests irreducibility by trying every possible factor up to half the degree, and counts the irreducible polynomials of a few degrees.

<details><summary>Full program: polynomials over GF(2) as integers</summary>

```python title="gf2poly.py"
# Polynomials over GF(2) stored as integers: bit i is the coefficient of x^i.
def clmul(a, b):                 # multiply, adding the shifted copies with XOR
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = a << 1, b >> 1
    return r


def pmod(a, m):                  # remainder of a divided by m
    while a.bit_length() >= m.bit_length():
        a ^= m << (a.bit_length() - m.bit_length())
    return a


def irreducible(f):              # no factor of degree 1 up to deg(f) / 2
    d = f.bit_length() - 1
    return d >= 1 and all(pmod(f, g) for g in range(2, 1 << (d // 2 + 1)))


print("(x+1)(x+1) =", bin(clmul(0b11, 0b11)), "   0x57 + 0x83 =", hex(0x57 ^ 0x83))
for name, f in [("x^2+x+1", 0b111), ("x^2+1", 0b101), ("x^4+x+1", 0b10011),
                ("x^4+x^2+1", 0b10101), ("x^8+x^4+x^3+x+1", 0x11B)]:
    print(f"{name:17} irreducible: {irreducible(f)}")
for d in (2, 3, 4, 8):
    print(f"degree {d}: {sum(map(irreducible, range(1 << d, 2 << d)))} irreducible")
```

</details>

```text output-of="gf2poly"
(x+1)(x+1) = 0b101    0x57 + 0x83 = 0xd4
x^2+x+1           irreducible: True
x^2+1             irreducible: False
x^4+x+1           irreducible: True
x^4+x^2+1         irreducible: False
x^8+x^4+x^3+x+1   irreducible: True
degree 2: 1 irreducible
degree 3: 2 irreducible
degree 4: 3 irreducible
degree 8: 30 irreducible
```

AES could have used any of the 30 irreducible polynomials of degree 8, and 0x11B is the first of them in numerical order.

> [!DEEPER] Going deeper: counting irreducible polynomials
> The number of irreducible polynomials of degree $n$ over $GF(2)$ is
> $$
> I(n) = \frac{1}{n} \sum_{d \mid n} \mu(d)\, 2^{n/d},
> $$
> where $\mu$ is the Möbius function ($\mu(1) = 1$, $\mu(2) = -1$, and $\mu(d) = 0$ when $d$ has a square factor). For $n = 8$ only $d = 1$ and $d = 2$ contribute, so $I(8) = (2^8 - 2^4)/8 = 30$, and for $n = 4$, $I(4) = (2^4 - 2^2)/4 = 3$. Since $I(n)$ is close to $2^n / n$, about one polynomial in $n$ of degree $n$ is irreducible, so a random search finds one quickly at any size.

## Building the binary fields {#binary-fields}

With irreducible polynomials in hand, the construction mirrors the prime fields exactly.

> [!THEOREM] Binary extension fields
> Let $p(x)$ be a polynomial of degree $n$ over $GF(2)$. The polynomials of degree less than $n$, added with XOR and multiplied modulo $p(x)$, form a field if and only if $p(x)$ is irreducible. The field has $2^n$ elements, one for each $n$-bit string, and it is $GF(2^n)$.

The "only if" half is the same argument as for integers. If $p(x) = f(x) g(x)$ with both factors of degree at least 1, then $f$ and $g$ are nonzero elements whose product is $p(x) \equiv 0$, a pair of zero divisors. With the reducible modulus $x^2 + 1$, for example, $(x + 1)(x + 1) = x^2 + 1 \equiv 0$. The "if" half uses the extended Euclidean algorithm on polynomials, which the section on [inverses](#inverses) runs.

Two warnings follow from the theorem. First, $GF(2^8)$ is a different structure from $\mathbb{Z}/256\mathbb{Z}$, even though both have 256 elements stored in a byte. In $\mathbb{Z}/256\mathbb{Z}$ we have $2 \cdot 128 = 256 \equiv 0$, so it has zero divisors and only the odd numbers have inverses, and $\mathtt{0x57} + \mathtt{0x83} = \mathtt{0xDA}$ with carries, whereas $GF(2^8)$ gives the XOR $\mathtt{0xD4}$. Second, every irreducible polynomial of degree 8 gives the same field up to renaming, but the bit-level arithmetic differs. AES reduces with 0x11B, so $x^8$ becomes $x^4 + x^3 + x + 1$ and the product $\mathtt{0x80} \cdot \mathtt{0x02}$ is $\mathtt{0x1B}$. The Reed-Solomon codes in QR codes reduce with $x^8 + x^4 + x^3 + x^2 + 1$ (0x11D) instead, where the same product is $\mathtt{0x1D}$. Code that mixes the two conventions gives wrong answers without any error.

In AES an element is a byte, and the byte's bits are the coefficients. Figure 2 shows the byte 0x57 from the AES standard and what multiplying it by $x$ does.

![The byte 0x57 drawn as eight boxes holding 0 1 0 1 0 1 1 1, labelled from x to the 7 down to 1, which reads as the polynomial x to the 6 plus x to the 4 plus x squared plus x plus 1. A second row shows the bits shifted one place left, 1 0 1 0 1 1 1 0, which is 0xAE: the top bit of 0x57 was 0, so nothing is reduced. A third row shows 0xAE shifted left: a 1 falls out of the top, so the result 0101 1100 is XORed with 0001 1011, giving 0100 0111, the byte 0x47 again in hexadecimal.](figures/byte-poly.svg)

*Figure 2. A byte is a polynomial of degree at most 7. Multiplying by x shifts left; when a 1 falls out of the top, the rule for x to the 8 adds 0x1B back in.*

Reading the bits of 0x57 = 0101 0111 from the left gives

$$
\mathtt{0x57} = x^6 + x^4 + x^2 + x + 1 .
$$

Addition is XOR: with $\mathtt{0x83} = x^7 + x + 1$, the $x$ and 1 terms cancel and $\mathtt{0x57} + \mathtt{0x83} = x^7 + x^6 + x^4 + x^2 = \mathtt{0xD4}$, the value the program above printed. Multiplication by $x$ raises every exponent by one, $\mathtt{0x57} \cdot \mathtt{0x02} = x^7 + x^5 + x^3 + x^2 + x = \mathtt{0xAE}$, and since the degree stays below 8 nothing is reduced. A product whose degree reaches 8 or more is reduced by subtracting, that is XORing, shifted copies of $m(x)$ until the degree drops below 8.

> [!EXAMPLE] The product 0x57 · 0x13 in GF(2^8)
> Here $\mathtt{0x13} = x^4 + x + 1$. Multiplying $x^6 + x^4 + x^2 + x + 1$ by each of the three terms and adding gives
> $$
> \begin{aligned}
> &x^{10} + x^8 + x^6 + x^5 + x^4 \\
> {}+{} &x^7 + x^5 + x^3 + x^2 + x \\
> {}+{} &x^6 + x^4 + x^2 + x + 1 .
> \end{aligned}
> $$
> Pairs of equal terms cancel ($x^6$, $x^5$, $x^4$, $x^2$ and $x$ each appear twice), leaving $x^{10} + x^8 + x^7 + x^3 + 1$. To remove $x^{10}$, add $x^2 m(x) = x^{10} + x^6 + x^5 + x^3 + x^2$:
> $$
> x^8 + x^7 + x^6 + x^5 + x^2 + 1 .
> $$
> To remove $x^8$, add $m(x) = x^8 + x^4 + x^3 + x + 1$:
> $$
> \begin{aligned}
> &x^7 + x^6 + x^5 + x^4 + x^3 + x^2 + x \\
> &= 1111\,1110 = \mathtt{0xFE}.
> \end{aligned}
> $$

<Quiz id="q4" />

## GF(16) by powers of a generator {#gf16}

Multiplying by shifting and XORing takes a loop over the bits. A small field shows a faster way, which also explains a classic table-based implementation of AES. Take $GF(16)$ with $p(x) = x^4 + x + 1$, so the elements are 4-bit strings, and call the element $x$ by the name $\alpha$. Since $p(\alpha) = 0$, we get $\alpha^4 = \alpha + 1$ (minus and plus agree in characteristic 2). Each new power of $\alpha$ is the previous one shifted left, and when a 1 reaches position 4 it is replaced by $\alpha + 1$, that is, XORed with 0011.

The 15 nonzero elements form the group $GF(16)^*$ under multiplication, and the program shows that the powers $\alpha^0, \dots, \alpha^{14}$ are 15 different elements, so they are all of them. An element whose powers run through every nonzero element is a **primitive element**, a generator of the [cyclic group](/groups-for-cryptography) $GF(q)^*$. Every finite field has one.

![Fifteen nodes on a circle, one for each power of alpha from alpha to the 0 to alpha to the 14, each labelled with its exponent inside and its 4-bit value outside: 0001, 0010, 0100, 1000, 0011, 0110, 1100, 1011, 0101, 1010, 0111, 1110, 1111, 1101, 1001. Arrows run clockwise from each power to the next. The arrow from alpha to the 14 returns to alpha to the 0, because alpha to the 15 equals 1. The centre reads: times alpha is one step; multiply by adding exponents mod 15.](figures/gf16-cycle.svg)

*Figure 3. The nonzero elements of GF(16) as the powers of alpha = x, modulo x to the 4 plus x plus 1. Multiplying by alpha moves one step around the cycle.*

Once every nonzero element is written as a power of $\alpha$, multiplication is addition of exponents modulo 15:

$$
\alpha^i \cdot \alpha^j = \alpha^{(i + j) \bmod 15}.
$$

For example $0110 = \alpha^5$ and $1110 = \alpha^{11}$, so their product is $\alpha^{16} = \alpha^1 = 0010$. In code this needs two tables, the **antilog** table from exponent to element and the **log** table from element to exponent, and a product becomes two lookups, an addition and a third lookup. The program builds both tables and compares the table method with direct multiplication for all 256 pairs.

<details><summary>Full program: GF(16) by logs and antilogs</summary>

```python title="gf16.py"
# GF(16) with p(x) = x^4 + x + 1: the powers of alpha = x, and multiplying by logs.
P, ORDER = 0b10011, 15

def mul(a, b):                   # shift-and-add, reducing as we go
    r = 0
    for _ in range(4):
        if b & 1:
            r ^= a
        b, a = b >> 1, a << 1
        if a & 0b10000:
            a ^= P
    return r

exp = [1]
for i in range(ORDER):
    exp.append(mul(exp[-1], 0b0010))            # multiply by alpha
log = {exp[i]: i for i in range(ORDER)}
assert len(log) == ORDER and exp[ORDER] == 1   # 15 distinct powers: alpha is primitive
for row in range(4):
    print("   ".join(f"α^{i:<2} = {exp[i]:04b}" for i in range(4 * row, 4 * row + 4)))

def mul_log(a, b):
    return 0 if 0 in (a, b) else exp[(log[a] + log[b]) % ORDER]

assert all(mul_log(a, b) == mul(a, b) for a in range(16) for b in range(16))
print("0110 * 1110 =", f"{mul_log(0b0110, 0b1110):04b}", "  (all 256 products agree)")
```

</details>

```text output-of="gf16"
α^0  = 0001   α^1  = 0010   α^2  = 0100   α^3  = 1000
α^4  = 0011   α^5  = 0110   α^6  = 1100   α^7  = 1011
α^8  = 0101   α^9  = 1010   α^10 = 0111   α^11 = 1110
α^12 = 1111   α^13 = 1101   α^14 = 1001   α^15 = 0001
0110 * 1110 = 0010   (all 256 products agree)
```

Software AES implementations have used the same idea for $GF(2^8)$, with a log table and an antilog table of 256 entries each. Lookups whose addresses depend on secret bytes leak those bytes through the cache, so modern implementations prefer the constant-time techniques of [bitsliced AES](/aes-inside-out#bitsliced) or the processor's AES instructions.

> [!DEEPER] Going deeper: x is not primitive in the AES field
> In $GF(16)$ with $x^4 + x + 1$ the element $x$ happens to be primitive, but that depends on the modulus. In the AES field the powers of $x$ = 0x02 return to 1 after only 51 steps, so 0x02 generates a subgroup of 51 elements. AES log tables use 0x03 = $x + 1$ instead, whose powers reach all 255 nonzero bytes. The order of any element divides $|GF(2^8)^*| = 255 = 3 \cdot 5 \cdot 17$, which is why 51 was a possible answer. An irreducible polynomial for which $x$ is primitive is called a **primitive polynomial**; 0x11B is irreducible without being primitive.

<Quiz id="q5" />

## XOR, xtime and MixColumns {#xtime}

The binary fields are popular because their arithmetic maps onto the cheapest operations a processor or a circuit has. Addition is XOR: one instruction handles a whole machine word, with no carry chain, no overflow and no conditional subtraction of a modulus. Compare $GF(p)$, where every addition must check whether the sum passed $p$ and subtract it if so. AES MixColumns, below, surrounds its few multiplications with XORs.

Multiplication by $x$ is the operation AES calls **xtime**. Shift the byte left by one bit. If the bit that fell out of position 7 was a 1, the result contains $x^8$, which the modulus turns into $x^4 + x^3 + x + 1$, so XOR the byte with $\mathtt{0x1B}$. If the bit was 0, do nothing more. Figure 2 shows both cases: $\text{xtime}(\mathtt{0x57}) = \mathtt{0xAE}$ needs no reduction, and $\text{xtime}(\mathtt{0xAE}) = \mathtt{0x47}$ does. Applying the reduction unconditionally is a classic bug, and so is testing the wrong bit.

From xtime every product follows. Multiplication by $\mathtt{0x03} = x + 1$ is $\text{xtime}(a) \oplus a$. A general product $a \cdot b$ writes $b$ in binary and XORs together $a \cdot x^i$ for every set bit $i$, each obtained by repeated xtime. For $\mathtt{0x13} = \mathtt{0x10} \oplus \mathtt{0x02} \oplus \mathtt{0x01}$, the program below prints $\mathtt{0x57} \cdot x^i$ for $i = 0, \dots, 4$; then

$$
\mathtt{0x57} \cdot \mathtt{0x13} = \mathtt{0x07} \oplus \mathtt{0xAE} \oplus \mathtt{0x57} = \mathtt{0xFE},
$$

the same answer as the long-hand product.

The MixColumns step of AES multiplies each 4-byte column of the state by a fixed matrix over $GF(2^8)$:

$$
\begin{pmatrix} b_0 \\ b_1 \\ b_2 \\ b_3 \end{pmatrix} =
\begin{pmatrix}
2 & 3 & 1 & 1 \\
1 & 2 & 3 & 1 \\
1 & 1 & 2 & 3 \\
3 & 1 & 1 & 2
\end{pmatrix}
\begin{pmatrix} a_0 \\ a_1 \\ a_2 \\ a_3 \end{pmatrix}.
$$

Every entry is 1, 2 or 3, so an output byte such as $b_0 = 2a_0 \oplus 3a_1 \oplus a_2 \oplus a_3$ costs two xtime operations and a handful of XORs. That choice is what makes MixColumns cheap in software and small in hardware, where xtime is a rewiring plus three XOR gates. The program checks one column of the first round of the worked example in the AES standard.

```python title="xtime.py"
# xtime, multiplication by repeated xtime, and one MixColumns column (FIPS 197).
def xtime(a):                       # multiply by x
    a <<= 1
    return a ^ 0x11B if a & 0x100 else a     # reduce only if bit 7 was set


def gmul(a, b):                     # XOR together a * x^i for every set bit i of b
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


row = [0x57]
for _ in range(4):
    row.append(xtime(row[-1]))
print("0x57 times 1, x, x^2, x^3, x^4:", " ".join(f"{v:02x}" for v in row))
print("0x57 * 0x13 =", hex(gmul(0x57, 0x13)))

M = [[2, 3, 1, 1], [1, 2, 3, 1], [1, 1, 2, 3], [3, 1, 1, 2]]
col = [0xD4, 0xBF, 0x5D, 0x30]
out = [gmul(m0, col[0]) ^ gmul(m1, col[1]) ^ gmul(m2, col[2]) ^ gmul(m3, col[3])
       for m0, m1, m2, m3 in M]
print("MixColumns(d4 bf 5d 30) =", " ".join(f"{v:02x}" for v in out))
assert gmul(0x57, 0x13) == 0xFE and out == [0x04, 0x66, 0x81, 0xE5]  # FIPS 197
```

```text output-of="xtime"
0x57 times 1, x, x^2, x^3, x^4: 57 ae 47 8e 07
0x57 * 0x13 = 0xfe
MixColumns(d4 bf 5d 30) = 04 66 81 e5
```

The hardware view of the same arithmetic, with the XORs laid out as a circuit, is in [ShiftRows and MixColumns](/aes-inside-out#mixcolumns).

<Quiz id="q6" />

## Inverses and the AES S-box {#inverses}

Every nonzero element of $GF(2^n)$ has an inverse, and there are two standard ways to compute it.

**Extended Euclid on polynomials.** The algorithm from the [GCD chapter](/gcd-and-modular-inverses) works unchanged with polynomial division in place of integer division. Since $p(x)$ is irreducible, $\gcd(a(x), p(x)) = 1$ for every nonzero $a$, and the algorithm finds $s(x)$ and $t(x)$ with

$$
a(x)\,s(x) + p(x)\,t(x) = 1 .
$$

Reducing modulo $p(x)$ leaves $a(x)\,s(x) \equiv 1$, so $s$ is the inverse.

**Fermat's way.** $GF(2^n)^*$ is a group of order $2^n - 1$, so $a^{2^n - 1} = 1$ for every nonzero $a$, and multiplying by $a^{-1}$ gives

$$
a^{-1} = a^{2^n - 2}.
$$

In the AES field that is $a^{254}$. With square-and-multiply, $254 = 1111\,1110$ in binary costs 7 squarings and 6 multiplications, and hardware designs often compute it through smaller "tower" fields instead.

The program below implements both. Its Euclidean loop keeps the invariant $r_1 \equiv s_1 \cdot a \pmod{m(x)}$, so when the remainder $r_1$ reaches 1, $s_1$ is the inverse. It confirms that the two methods agree on all 255 nonzero bytes and that the inverse of 0x53 is $\mathtt{0xCA}$.

<details><summary>Full program: inverses by extended Euclid and by Fermat</summary>

```python title="invert.py"
# Inverses in GF(2^8) two ways: extended Euclid on polynomials, and a^254.
AES = 0x11B


def gmul(a, b):                     # multiply modulo the AES polynomial
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = (a << 1) ^ (AES if a & 0x80 else 0), b >> 1
    return r


def clmul(a, b):                    # multiply without reduction
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = a << 1, b >> 1
    return r


def pdivmod(a, b):                  # polynomial long division over GF(2)
    q = 0
    while a.bit_length() >= b.bit_length():
        s = a.bit_length() - b.bit_length()
        q, a = q ^ (1 << s), a ^ (b << s)
    return q, a


def inv_euclid(a):                  # invariant: r = s * a (mod the AES polynomial)
    r0, r1, s0, s1 = AES, a, 0, 1
    while r1 != 1:
        q, r = pdivmod(r0, r1)
        r0, r1, s0, s1 = r1, r, s1, s0 ^ clmul(q, s1)
    return s1


def inv_fermat(a):                  # a^(2^8 - 2), the slow way: 254 multiplications
    r = 1
    for _ in range(254):
        r = gmul(r, a)
    return r


assert all(gmul(a, inv_euclid(a)) == 1 and inv_euclid(a) == inv_fermat(a)
           for a in range(1, 256))
print("inverse of 0x53:", hex(inv_euclid(0x53)), "  both methods agree on all 255")
```

```text output-of="invert"
inverse of 0x53: 0xca   both methods agree on all 255
```

</details>

Inversion is the heart of the AES S-box, the only nonlinear step of the cipher. SubBytes replaces each byte $a$ by $S(a)$ in two stages (Figure 4). First $a$ is replaced by its inverse in $GF(2^8)$, with 0 sent to 0 since it has none. Then an affine map over $GF(2)$ is applied to the 8 bits $b_0, \dots, b_7$ of the result:

$$
b_i' = b_i \oplus b_{i+4} \oplus b_{i+5} \oplus b_{i+6} \oplus b_{i+7} \oplus c_i ,
$$

with indices modulo 8 and the constant $c = \mathtt{0x63}$.

![A vertical pipeline of three stages. The input byte 0x53 enters a box labelled inverse in GF(2^8), with the note nonlinearity against linear and differential attacks. Out comes 0xCA, since 0x53 times 0xCA is 1. It enters a second box labelled affine map over GF(2), with the note hides the algebraic structure. Out comes 0xED, which is the S-box value of the input byte.](figures/sbox-pipeline.svg)

*Figure 4. The AES S-box on the byte 0x53: invert in the field, then apply the affine map.*

Each stage has its own job. Inversion supplies the nonlinearity: it spreads input differences and destroys linear relations between input and output bits so thoroughly that differential and linear cryptanalysis, which later chapters on block ciphers treat, gain very little against it. But inversion alone has a very compact algebraic description, $a \mapsto a^{254}$, which algebraic attacks could exploit. The affine map is linear over $GF(2)$ but not over $GF(2^8)$, so it breaks that description, and its constant 0x63 removes the fixed points that inversion has at 0 and 1. The program builds the whole S-box this way and checks it against values printed in the AES standard.

```python title="sbox.py"
# The AES S-box: inversion in GF(2^8), then an affine map over GF(2) (FIPS 197).
def gmul(a, b):
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = (a << 1) ^ (0x11B if a & 0x80 else 0), b >> 1
    return r


def inverse(a):                     # a^254 by square-and-multiply; sends 0 to 0
    r = 1
    for bit in f"{254:b}":
        r = gmul(r, r)
        if bit == "1":
            r = gmul(r, a)
    return r


def affine(b):                      # b xor its rotations by 1..4 bits, xor 0x63
    rot = lambda v, n: ((v << n) | (v >> (8 - n))) & 0xFF
    return b ^ rot(b, 1) ^ rot(b, 2) ^ rot(b, 3) ^ rot(b, 4) ^ 0x63


sbox = [affine(inverse(a)) for a in range(256)]
print("0x53 -> inverse", hex(inverse(0x53)), "-> S-box", hex(sbox[0x53]))
col = [0x19, 0x3D, 0xE3, 0xBE]                  # a column from FIPS 197, Appendix B
print("S-box of 19 3d e3 be:", " ".join(f"{sbox[a]:02x}" for a in col))
assert sbox[0x53] == 0xED and [sbox[a] for a in col] == [0xD4, 0x27, 0x11, 0xAE]
assert sorted(sbox) == list(range(256)) and sbox[0] == 0x63
print("256 different outputs: the S-box is a permutation")
```

```text output-of="sbox"
0x53 -> inverse 0xca -> S-box 0xed
S-box of 19 3d e3 be: d4 27 11 ae
256 different outputs: the S-box is a permutation
```

The rotations in `affine` are a compact way to write the formula above: XORing a byte with its left rotations by 1 to 4 places puts $b_{i-1}, \dots, b_{i-4}$ beside $b_i$ in position $i$, which are the indices $i + 7, \dots, i + 4$ modulo 8. How hardware builds the same S-box from smaller fields is in [SubBytes](/aes-inside-out#sbox).

<Quiz id="q7" />

## Why cryptography works in fields {#why-fields}

The same few properties explain why fields appear in nearly every primitive.

- **Exact arithmetic.** Every result is another field element of the same size. Nothing is rounded, so decryption undoes encryption exactly, and nothing overflows its storage.
- **Efficiency.** $GF(p)$ arithmetic is integer multiplication followed by a reduction, which the special primes make cheap. $GF(2^n)$ arithmetic is XOR and shifts, and processors offer carry-less multiplication instructions for it: PCLMULQDQ on x86 and PMULL on ARM.
- **A cyclic group for free.** For every finite field, $GF(q)^*$ is cyclic of order $q - 1$. That is the setting of the discrete logarithm problem and of Diffie-Hellman. In $GF(7)^*$, for example, the powers of 3 are 3, 2, 6, 4, 5, 1, so 3 is a generator.
- **Polynomials behave.** Over any field, a polynomial of degree $d$ is fixed by its values at $d + 1$ points, and Lagrange interpolation recovers it. The interpolation formula divides by differences of points, so it needs a field.

That last property is the basis of **Shamir secret sharing**. The dealer picks a polynomial whose constant term is the secret and whose other coefficients are random, and gives each party the value of the polynomial at a different point. A small example over $GF(7)$: hide the secret 3 in the line $f(x) = 3 + 2x$ and hand out the shares $f(1) = 5$ and $f(2) = 7 \equiv 0$. Either share alone fits a line with any constant term, so it reveals nothing. Together, Lagrange interpolation at 0 gives

$$
\begin{aligned}
f(0) &= 5 \cdot \frac{0 - 2}{1 - 2} + 0 \cdot \frac{0 - 1}{2 - 1}\\
&= 5 \cdot 2 = 10 \equiv 3 .
\end{aligned}
$$

Linear algebra over finite fields is just as common. Reed-Solomon error-correcting codes work over $GF(2^8)$, lattice-based cryptography computes with vectors and matrices over $\mathbb{Z}/q\mathbb{Z}$, and multivariate schemes use systems of equations over $GF(2)$ or other small fields.

## Choosing a field for the job {#which-field}

The table collects the fields this chapter met and the primitives that use them.

| Primitive | Field | An element is |
|---|---|---|
| AES (SubBytes, MixColumns) | $GF(2^8)$, modulus 0x11B | a byte |
| GHASH in AES-GCM | $GF(2^{128})$ | a 128-bit block |
| NIST P-256 | $GF(p_{256})$ | a 256-bit integer |
| X25519, Ed25519 | $GF(2^{255} - 19)$ | a 255-bit integer |
| Diffie-Hellman, DSA | $GF(p)^*$, 2048-4096-bit $p$ | an integer modulo $p$ |
| XOR-based ciphers | $GF(2)^n$ | a vector of $n$ bits |

GHASH reduces with $x^{128} + x^7 + x^2 + x + 1$; its role in authenticated encryption is covered in [cipher modes for memory and storage](/cipher-modes-for-memory-and-storage). The last row is a vector space rather than a field of size $2^n$: XORing a keystream into a message adds vectors over $GF(2)$ bit by bit, with no multiplication between positions.

Elliptic curves can be defined over prime fields or over binary fields, and both kinds were standardised. Binary fields add without carries and suit custom hardware, while prime fields run on the integer multipliers that every processor already has. In current practice the prime fields won. On x86 the integer multiply instruction MULX outperforms the carry-less multiply PCLMULQDQ at the sizes elliptic curves need, and the security analysis of curves over prime fields is simpler.

<Quiz id="q8" />

## An AES product to try by hand {#exercise}

The AES standard's own example multiplies 0x57 by $\mathtt{0x83}$. Compute the product with xtime and XOR, using the powers $\mathtt{0x57} \cdot x^i$ that the xtime program began.

> [!SOLUTION] Show solution
> 1. Write $\mathtt{0x83} = 1000\,0011 = \mathtt{0x80} \oplus \mathtt{0x02} \oplus \mathtt{0x01}$, so the product is $\mathtt{0x57} \cdot x^7 \oplus \mathtt{0x57} \cdot x \oplus \mathtt{0x57}$.
> 2. Continue the xtime chain from $\mathtt{0x57} \cdot x^4 = \mathtt{0x07}$. Its top bit is 0 and stays 0 for three more shifts: $\mathtt{0x0E}$, $\mathtt{0x1C}$, $\mathtt{0x38}$. So $\mathtt{0x57} \cdot x^7 = \mathtt{0x38}$.
> 3. From the chain, $\mathtt{0x57} \cdot x = \mathtt{0xAE}$.
> 4. XOR the three terms:
>
> $$
> \begin{aligned}
> \mathtt{0x38} \oplus \mathtt{0xAE} &= \mathtt{0x96},\\
> \mathtt{0x96} \oplus \mathtt{0x57} &= \mathtt{0xC1}.
> \end{aligned}
> $$
>
> So $\mathtt{0x57} \cdot \mathtt{0x83} = \mathtt{0xC1}$ in $GF(2^8)$. In $\mathbb{Z}/256\mathbb{Z}$ the same bytes would give $87 \cdot 131 \bmod 256 = 133 = \mathtt{0x85}$.

The prime fields of this chapter need primes of hundreds or thousands of bits, and nobody can find those by trial division. The next chapter, [primality testing and factoring](/primality-testing-and-factoring), shows how such primes are found and why multiplying two of them is easy while splitting the product is not.
