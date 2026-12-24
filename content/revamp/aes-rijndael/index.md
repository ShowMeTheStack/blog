---
title: "AES (Rijndael): The State, the Four Round Steps and the Key Schedule"
slug: "aes-rijndael"
date: "2026-12-24"
updated: "2026-12-24"
description: "How AES works byte by byte: the competition that chose Rijndael, the state and its rounds, SubBytes, ShiftRows, MixColumns and AddRoundKey, the key schedule, the three key sizes, the best known attacks and why hardware support changed which cipher people pick."
tags: [cryptography, aes, rijndael, block-ciphers, s-box, mixcolumns, key-schedule, aes-ni]
series: "cryptography"
series_order: 19
teaches: [aes-selection, aes-state-and-rounds, aes-subbytes, aes-shiftrows, aes-mixcolumns, aes-addroundkey, aes-key-schedule, aes-variants-and-security, aes-ni]
mentions: [finite-fields, substitution-permutation-network, mds-matrix, related-key-attack, cache-timing-attack, grover-search]
prerequisites: [block-ciphers-and-spn, feistel-networks-and-des, finite-fields]
merged_from: []
---

When a browser opens an HTTPS page, when a laptop opens its encrypted disk, and when a phone joins a Wi-Fi network, the block cipher doing the work is almost always AES, the Advanced Encryption Standard. It maps a 128-bit block to another 128-bit block under a key that is 128, 192 or 256 bits long. This chapter takes it apart one step at a time, computes each step by hand on small examples, and then puts the steps back together into a program that reproduces the test vectors printed in the standard.

You will need the substitution-permutation network template from the chapter on block ciphers, because AES is one, and arithmetic in the finite field $GF(2^8)$ from the chapter on finite fields, because every byte operation in AES lives there. The chapter on Feistel networks and DES is the point of comparison throughout. The Python programs here are toy models written for learning; real systems should use a vetted cryptographic library.

## How Rijndael became AES {#selection}

Twenty years after its publication, DES was showing its age. Its 56-bit key could be searched by special-purpose hardware, and its 64-bit block was too small for the amounts of data people had started to encrypt. In 1997 the US National Institute of Standards and Technology (NIST) published an open call for a replacement. The requirements were a 128-bit block, keys of 128, 192 and 256 bits, and good performance on everything from 8-bit smart cards to 64-bit servers.

The process was public from start to finish. Fifteen candidates were submitted, analysed by researchers around the world and discussed at open conferences. In 1999 NIST named five finalists:

| Finalist | Designers | Structure |
|---|---|---|
| Rijndael | Daemen and Rijmen | SPN |
| Serpent | Anderson, Biham and Knudsen | SPN |
| Twofish | Schneier and colleagues | Feistel |
| RC6 | Rivest and colleagues | modified Feistel |
| MARS | Burwick and colleagues at IBM | mixed (heterogeneous) |

The judging criteria were resistance to every known attack, software speed on 32-bit and 64-bit processors, speed and small memory on 8-bit smart cards, key agility (how quickly the cipher can switch to a new key), the gate count in hardware, and simplicity. In October 2000 NIST announced Rijndael as the winner, and the standard, FIPS 197, was published in November 2001.

No finalist was best at everything. Serpent had a larger security margin but was slower in software, and Twofish offered similar security but was more intricate and harder to implement correctly. Rijndael was strong on every criterion at once: a comfortable margin, fast software, efficient hardware and a short specification. It also has no unexplained constants. Every number in it follows from a stated rule, which made it easier to trust than DES, whose S-box design criteria stayed secret for years.

The name joins those of its designers, Joan Daemen and Vincent Rijmen, both from KU Leuven in Belgium. Rijndael and AES are not quite the same cipher. Rijndael allows block sizes of 128, 192 and 256 bits, and AES keeps only the 128-bit block while keeping all three key sizes.

**Why an SPN.** A Feistel round, as in DES, changes only half of the block. An SPN round processes the whole block, and AES reaches full diffusion (each output bit is a function of all the input bits) after two rounds, while a 128-bit Feistel cipher needs at least four. The SPN layout also gives AES sixteen independent S-box lookups per round, which hardware can do in parallel and software can do with vector instructions. Finally, every AES step is defined by arithmetic in $GF(2^8)$, so the designers could prove bounds on its resistance to known attacks instead of only estimating them.

<Quiz id="q1" />

## The state and the round {#state}

AES does not see the block as a string of 128 bits. It arranges the 16 bytes $b_0, b_1, \dots, b_{15}$ in a $4 \times 4$ grid called the **state**, filling it column by column: $b_0$ to $b_3$ go down the first column, $b_4$ to $b_7$ down the second, and so on. Each column is a 32-bit word. For the plaintext `00112233445566778899aabbccddeeff` used in the standard's examples, the first column holds `00 11 22 33` and the first row reads `00 44 88 cc`.

![A four by four grid of bytes. The sixteen input bytes 00, 11, 22 and so on up to ff are written down the first column, then the second, the third and the fourth, so the first row reads 00 44 88 cc and the first column reads 00 11 22 33. Each cell also shows its byte index b0 to b15.](figures/state.svg)

*Figure 1. The state is filled column by column, so a column is four consecutive input bytes.*

The column order matters because one of the four round steps, MixColumns, works on columns. A round of AES applies four steps to the state:

1. **SubBytes** replaces every byte by its image under a fixed S-box. It is the only nonlinear step and provides confusion.
2. **ShiftRows** rotates the rows by different amounts, moving bytes between columns.
3. **MixColumns** multiplies each column by a fixed matrix, so every output byte of a column depends on all four input bytes.
4. **AddRoundKey** XORs a 16-byte round key into the state. It is the only step that uses the key.

ShiftRows and MixColumns together provide diffusion. Encryption starts with an extra AddRoundKey using round key $K_0$, before any round, so that the first S-boxes already see key-dependent input. AES-128 then runs ten rounds, and the tenth round leaves out MixColumns. In total AES-128 is one initial key addition, nine full rounds and one shorter final round, using eleven round keys.

![A vertical flow. The plaintext block enters an AddRoundKey with round key K0. Then a dashed box labelled rounds 1 to 9 holds SubBytes, ShiftRows, MixColumns and AddRoundKey with key Kr, repeated each time. The final round 10 has SubBytes, ShiftRows and AddRoundKey with K10 but no MixColumns, and produces the ciphertext block. A legend colours SubBytes as confusion, ShiftRows and MixColumns as diffusion, and AddRoundKey as key mixing.](figures/rounds.svg)

*Figure 2. AES-128 encryption. The final round has no MixColumns.*

**Why the last round has no MixColumns.** MixColumns is linear over $GF(2)$, and so is the XOR with the last round key. Suppose the last round did end with MixColumns $M$ followed by the key $K$. Then the output would be $M(x) \oplus K = M(x \oplus M^{-1}(K))$. Anyone can apply $M^{-1}$ to a ciphertext, because $M$ is public, and they would see $x \oplus K'$ with $K' = M^{-1}(K)$, which has the same form as if the final MixColumns had never been there. A final MixColumns therefore adds no security. Leaving it out saves time and, as the section on the [inverse cipher](#mixcolumns) shows, lets decryption use the same sequence of operations as encryption.

<Quiz id="q2" />

## SubBytes: the only nonlinear step {#subbytes}

A cipher built only from XORs, rotations and matrix multiplications over $GF(2)$ would be linear, and a linear cipher falls to a system of linear equations: a few known plaintext and ciphertext pairs determine the key. SubBytes is where AES stops being linear. It applies the same 8-bit S-box to each of the 16 bytes.

**The field.** AES treats a byte $b_7 b_6 \dots b_0$ as the polynomial $b_7 x^7 + \dots + b_1 x + b_0$ with coefficients in $GF(2)$. Adding two bytes is XOR. Multiplying them is polynomial multiplication followed by reduction modulo

$$
p(x) = x^8 + x^4 + x^3 + x + 1,
$$

which as a bit pattern is `0x11B`. This $p(x)$ is irreducible, so every nonzero byte has a multiplicative inverse, and it is the smallest irreducible polynomial of degree 8 when the polynomials are read as binary numbers. The designers took the first polynomial in a standard table, so the choice leaves no room to hide a trapdoor. The same field $GF(2^8)$ is used by many Reed-Solomon error-correcting codes.

**Step 1: inversion.** The S-box first replaces a byte $a$ by its inverse $a^{-1}$ in $GF(2^8)$. The byte `0x00` has no inverse, and AES maps it to `0x00` by convention. A neat way to compute the inverse uses the fact that the nonzero bytes form a group of order 255, so $a^{255} = 1$ and $a^{254} = a^{-1}$. The same power sends 0 to 0, so the convention comes for free.

**Step 2: an affine map.** The inverse $c = a^{-1}$ then passes through a fixed affine map over $GF(2)$, bit by bit:

$$
\begin{aligned}
s_i = c_i &\oplus c_{(i+4) \bmod 8} \oplus c_{(i+5) \bmod 8} \\
&\oplus c_{(i+6) \bmod 8} \oplus c_{(i+7) \bmod 8} \oplus d_i ,
\end{aligned}
$$

where $d$ is the constant byte `0x63`, or `01100011` in binary. Read as whole bytes, the formula says: XOR $c$ with its rotations left by one, two, three and four places, then XOR with `0x63`.

![The input byte 0x53 goes through step 1, the inverse in the field GF(2^8), which is nonlinear and sends 0x00 to 0x00; for this input it gives 0xCA, and then step 2, an affine map over GF(2) made of XORs of rotations and an XOR with the constant 0x63, gives the output 0xED for the input 0x53](figures/sbox.svg)

*Figure 3. The S-box is a field inversion followed by an affine map.*

**A worked byte.** The standard's own example is the byte `0x53`, which is `01010011`, the polynomial $x^6 + x^4 + x + 1$. Its inverse modulo $p(x)$ is `0xCA`. For the affine step, write `0xCA` = `11001010` and its rotations. In the table, "rotate k" means rotate left by k places:

| Value | Bits | Hex |
|---|---|---|
| $c$ | `11001010` | `ca` |
| rotate 1 | `10010101` | `95` |
| rotate 2 | `00101011` | `2b` |
| rotate 3 | `01010110` | `56` |
| rotate 4 | `10101100` | `ac` |
| $d$ | `01100011` | `63` |
| XOR | `11101101` | `ed` |

So `S(0x53) = 0xed`. The program below builds the whole table this way and checks four entries against the S-box printed in FIPS 197.

```python title="sbox.py"
# The AES S-box built from its definition: inverse in GF(2^8), then an affine map.
# For learning only; real systems use a vetted library.
def mul(a, b):                    # product in GF(2^8), modulo x^8+x^4+x^3+x+1
    r = 0
    while b:
        r ^= a if b & 1 else 0
        a = (a << 1) ^ (0x11B if a & 0x80 else 0)
        b >>= 1
    return r

def inv(a):                       # a^254, which is a^-1 for a != 0 and 0 for a = 0
    r = 1
    for _ in range(254):
        r = mul(r, a)
    return r

def affine(b):                    # XOR of b and its rotations by 1 to 4, then 0x63
    rotl = lambda k: ((b << k) | (b >> (8 - k))) & 0xFF
    return b ^ rotl(1) ^ rotl(2) ^ rotl(3) ^ rotl(4) ^ 0x63

SBOX = [affine(inv(x)) for x in range(256)]
INV_SBOX = [SBOX.index(y) for y in range(256)]   # InvSubBytes: undo the table

if __name__ == "__main__":
    print(f"inv(53) = {inv(0x53):02x}  S(53) = {SBOX[0x53]:02x}  InvS(ed) = {INV_SBOX[0xED]:02x}")
    assert (SBOX[0x00], SBOX[0x01], SBOX[0x53], SBOX[0xFF]) == (0x63, 0x7C, 0xED, 0x16)  # FIPS 197
    print("first row:", " ".join(f"{v:02x}" for v in SBOX[:16]))
    print("fixed points:", sum(s == x for x, s in enumerate(SBOX)),
          " opposite fixed points:", sum(s == x ^ 0xFF for x, s in enumerate(SBOX)))
```

```text id="sbox-out"
inv(53) = ca  S(53) = ed  InvS(ed) = 53
first row: 63 7c 77 7b f2 6b 6f c5 30 01 67 2b fe d7 ab 76
fixed points: 0  opposite fixed points: 0
```

The first row is the first row of the table in the standard. Real implementations store the S-box as a 256-byte table and never compute an inverse at run time.

**Why the inverse.** Nyberg showed in 1993 that the map $a \mapsto a^{-1}$ has excellent properties against the two main statistical attacks. Its differential uniformity is 4, the smallest possible for a power map that permutes the bytes, and its nonlinearity is the highest known for an 8-bit permutation. In concrete terms, for the AES S-box:

- For every nonzero input difference $\Delta$, no output difference occurs for more than 4 of the 256 inputs. The best differential probability through one S-box is $4/256 = 2^{-6}$.
- Every linear relation between input bits and output bits holds with probability between $1/2 - 2^{-4}$ and $1/2 + 2^{-4}$, so its bias is at most $2^{-4}$.
- Each output bit, written as a polynomial in the eight input bits, has degree 7, the highest possible for a permutation of bytes.
- No byte maps to itself, and no byte maps to its complement ($S(x) \ne x$ and $S(x) \ne \bar{x}$ for all $x$).

The program in the box measures the first three properties from the table.

**Why the affine step.** The inverse alone has a very short algebraic description: it is the single power $a^{254}$, and an attacker could write the whole cipher as a system of simple equations in the field. It also fixes 0 and 1. The affine map is linear over $GF(2)$ but not over $GF(2^8)$, so it destroys the short field description: the S-box as a polynomial over $GF(2^8)$ has nine terms and degree 254. The constant `0x63` removes the fixed points. The affine map changes neither the differential nor the linear properties, because composing with an invertible affine map only relabels the differences and the masks.

<details><summary>Full program: measuring the S-box and the MixColumns matrix</summary>

```python title="properties.py"
# Measured properties of the AES S-box and the MixColumns matrix, for learning only.
from itertools import combinations
from sbox import SBOX, inv, mul

# Differences: DDT[a][b] counts the x with S(x) ^ S(x ^ a) = b.
ddt_max = 0
for a in range(1, 256):
    row = [0] * 256
    for x in range(256):
        row[SBOX[x] ^ SBOX[x ^ a]] += 1
    ddt_max = max(ddt_max, max(row))
print(f"largest DDT entry: {ddt_max} of 256")

# Linear approximations: for masks (a, b), count the x with parity(a & x) = parity(b & S(x)).
def walsh(f):                     # fast Walsh-Hadamard transform of a +1/-1 vector
    f, h = f[:], 1
    while h < 256:
        for i in range(0, 256, 2 * h):
            for j in range(i, i + h):
                f[j], f[j + h] = f[j] + f[j + h], f[j] - f[j + h]
        h *= 2
    return f

def parity(v):
    return bin(v).count("1") & 1

lat_max = max(max(abs(v) for v in walsh([1 - 2 * parity(b & SBOX[x]) for x in range(256)])[1:])
              for b in range(1, 256))
print(f"largest |count - 128|: {lat_max // 2}, so the largest bias is {lat_max // 2}/256")

# Algebraic degree: the largest monomial in the algebraic normal form of any output bit.
def anf(bits):                    # Moebius transform
    a = bits[:]
    for i in range(8):
        for x in range(256):
            if x >> i & 1:
                a[x] ^= a[x ^ (1 << i)]
    return a

degs = {max(bin(m).count("1") for m, c in enumerate(anf([SBOX[x] >> bit & 1 for x in range(256)])) if c)
        for bit in range(8)}
print("algebraic degree of the output bits:", sorted(degs))

# The S-box as a polynomial over GF(2^8) (interpolation): c_0 = S(0) and, for k >= 1,
# c_k = sum of S(x) * x^(255 - k) over all x, with x^0 = 1 also for x = 0.
POW = [[1] * 256 for _ in range(256)]
for x in range(256):
    for e in range(1, 256):
        POW[x][e] = mul(POW[x][e - 1], x)

def poly(f):
    c = [f[0]] + [0] * 255
    for k in range(1, 256):
        for x in range(256):
            c[k] ^= mul(f[x], POW[x][255 - k])
    return {k: v for k, v in enumerate(c) if v}

print("field inverse alone:", len(poly([inv(x) for x in range(256)])), "term;",
      "fixed points", [x for x in range(256) if inv(x) == x])
terms = poly(SBOX)
print("S-box:", len(terms), "terms, degrees", sorted(terms), f"constant {terms[0]:02x}")

# MDS: every square submatrix of the MixColumns matrix is invertible (determinant != 0).
M = [[2, 3, 1, 1], [1, 2, 3, 1], [1, 1, 2, 3], [3, 1, 1, 2]]

def det(A):                       # Laplace expansion; in GF(2^8) every sign is +
    if len(A) == 1:
        return A[0][0]
    d = 0
    for j in range(len(A)):
        d ^= mul(A[0][j], det([row[:j] + row[j + 1:] for row in A[1:]]))
    return d

subs = [[[M[r][c] for c in cols] for r in rows] for n in range(1, 5)
        for rows in combinations(range(4), n) for cols in combinations(range(4), n)]
print(f"{len(subs)} square submatrices, {sum(det(A) != 0 for A in subs)} invertible")
```

```text id="properties-out"
largest DDT entry: 4 of 256
largest |count - 128|: 16, so the largest bias is 16/256
algebraic degree of the output bits: [7]
field inverse alone: 1 term; fixed points [0, 1]
S-box: 9 terms, degrees [0, 127, 191, 223, 239, 247, 251, 253, 254] constant 63
69 square submatrices, 69 invertible
```

</details>

**The inverse S-box.** Decryption needs $S^{-1}$. It undoes the two steps in reverse order: first the inverse of the affine map, then the field inverse (which is its own inverse). Both $S$ and $S^{-1}$ are stored as 256-byte tables. When you write your own, remember the $0 \mapsto 0$ convention: a field-inverse routine that fails or returns garbage on zero gives a wrong S-box entry for `0x00`, and the error shows up only on inputs that hit that byte.

<Quiz id="q3" />

## ShiftRows: moving bytes between columns {#shiftrows}

If AES had only SubBytes, MixColumns and AddRoundKey, each column would be encrypted on its own, and the cipher would split into four independent 32-bit ciphers. ShiftRows prevents that. It rotates row $i$ of the state left by $i$ byte positions, so row 0 stays put, row 1 moves one place, row 2 two places and row 3 three places. Writing $s_{r,c}$ for the byte in row $r$ and column $c$, the rows after ShiftRows are

$$
\begin{aligned}
&s_{0,0}\ \ s_{0,1}\ \ s_{0,2}\ \ s_{0,3}\\
&s_{1,1}\ \ s_{1,2}\ \ s_{1,3}\ \ s_{1,0}\\
&s_{2,2}\ \ s_{2,3}\ \ s_{2,0}\ \ s_{2,1}\\
&s_{3,3}\ \ s_{3,0}\ \ s_{3,1}\ \ s_{3,2}
\end{aligned}
$$

![Two four by four grids. Before: the columns hold bytes a, b, c and d, each in its own colour, with a row number. After ShiftRows: row 0 is unchanged, row 1 reads b1 c1 d1 a1, row 2 reads c2 d2 a2 b2 and row 3 reads d3 a3 b3 c3. The rows are rotated left by 0, 1, 2 and 3 positions, so every column of the result has one byte of each colour.](figures/shiftrows.svg)

*Figure 4. After ShiftRows, every column holds one byte from each of the four old columns.*

The offsets 0, 1, 2 and 3 are all different, and that is the whole point. Each new column collects one byte from each old column, so the next MixColumns combines bytes that started in four different columns. If all rows moved by the same amount, the columns would only be renamed, and no byte would ever meet a byte from another column. The larger Rijndael blocks, with six or eight columns, use other offsets chosen with the same goal.

ShiftRows followed by MixColumns gives the two-round diffusion mentioned earlier. After one round, a change in one input byte has spread through MixColumns to the four bytes of one column. The next ShiftRows sends those four bytes to four different columns, and the next MixColumns spreads each of them through its column, so after two rounds all 16 bytes depend on the changed byte. A program later in the chapter shows this happening.

The inverse, **InvShiftRows**, rotates row $i$ to the right by $i$ positions, which is the same as rotating it left by $4 - i$: row 1 left by 3, row 2 left by 2 and row 3 left by 1. Row 2 is its own inverse, since rotating four bytes by two places twice brings them back.

## MixColumns: mixing inside a column {#mixcolumns}

MixColumns treats each column of the state as a vector of four bytes and multiplies it by a fixed $4 \times 4$ matrix over $GF(2^8)$:

$$
\begin{pmatrix} r_0\\ r_1\\ r_2\\ r_3 \end{pmatrix} =
\begin{pmatrix}
02 & 03 & 01 & 01\\
01 & 02 & 03 & 01\\
01 & 01 & 02 & 03\\
03 & 01 & 01 & 02
\end{pmatrix}
\begin{pmatrix} a_0\\ a_1\\ a_2\\ a_3 \end{pmatrix}
$$

The entries are bytes written in hexadecimal, so 02 is the polynomial $x$ and 03 is $x + 1$. Each row is the row above it rotated one place right, which makes the matrix **circulant**. Additions in the product are XORs.

**Multiplying by 02 and 03.** The designers chose the coefficients 01, 02 and 03 because they are cheap. Multiplying by 01 does nothing. Multiplying by 02 means multiplying the polynomial by $x$: shift the byte left by one bit, and if a bit fell off the top, reduce. Since $x^8 \equiv x^4 + x^3 + x + 1 \pmod{p(x)}$, reducing means XORing with `0x1B`, the bit pattern of $x^4 + x^3 + x + 1$. This operation has a name, **xtime**: `02·a` is `a << 1` when the top bit of `a` is 0, and `(a << 1) ^ 0x1B` when it is 1, keeping only the low eight bits in both cases. Multiplying by 03 is one xtime and one XOR, because `03·a = 02·a ^ a`.

**A worked column.** Take the column `db 13 53 45`, a standard test value. Its first output byte is `r0 = 02·db ^ 03·13 ^ 53 ^ 45`.

1. `0xdb` is `11011011`. Its top bit is 1, so shift to `10110110` (`0xb6`) and XOR with `0x1b`, which gives `02·db = ad`.
2. `0x13` has top bit 0, so `02·13 = 26`, and `03·13 = 26 ^ 13 = 35`.
3. Then `r0 = ad ^ 35 ^ 53 ^ 45 = 8e`.

The other three output bytes follow from the other rows. The program computes the whole column, checks that the inverse matrix gives the column back, and feeds the matrix every column with exactly one nonzero byte.

```python title="mixcolumns.py"
# MixColumns on one column, built from xtime (multiplication by 02 in GF(2^8)).
def xtime(a):
    return ((a << 1) ^ 0x1B) & 0xFF if a & 0x80 else a << 1

def mul(a, c):                    # a times a small constant c, by doubling and adding
    r = 0
    while c:
        r ^= a if c & 1 else 0
        a, c = xtime(a), c >> 1
    return r

def mix(col, rows):               # one matrix-vector product; addition is XOR
    return [mul(col[0], r[0]) ^ mul(col[1], r[1]) ^ mul(col[2], r[2]) ^ mul(col[3], r[3])
            for r in rows]

M = [(2, 3, 1, 1), (1, 2, 3, 1), (1, 1, 2, 3), (3, 1, 1, 2)]
M_INV = [(0x0E, 0x0B, 0x0D, 0x09), (0x09, 0x0E, 0x0B, 0x0D),     # InvMixColumns
         (0x0D, 0x09, 0x0E, 0x0B), (0x0B, 0x0D, 0x09, 0x0E)]

col = [0xDB, 0x13, 0x53, 0x45]
print(f"02*db = {xtime(0xDB):02x}, 03*13 = {mul(0x13, 3):02x}")
out = mix(col, M)
print("MixColumns:", " ".join(f"{b:02x}" for b in out))
assert out == [0x8E, 0x4D, 0xA1, 0xBC] and mix(out, M_INV) == col
one = [mix([v if i == j else 0 for j in range(4)], M) for i in range(4) for v in range(1, 256)]
print("one active byte in, active bytes out:", sorted({sum(b != 0 for b in o) for o in one}))
```

```text id="mixcolumns-out"
02*db = ad, 03*13 = 35
MixColumns: 8e 4d a1 bc
one active byte in, active bytes out: [4]
```

**Branch number 5.** Call a byte *active* if it is nonzero (or, in an attack, if it carries a difference). The MixColumns matrix is **MDS** (maximum distance separable): for any nonzero input column, the number of active input bytes plus the number of active output bytes is at least 5, which is called its **branch number**. A column with one active byte gives four active bytes out, as the program shows, and a column with two active bytes gives at least three. A matrix is MDS exactly when every square submatrix of it is invertible, and the measuring program in the S-box section checks all 69 of them. For an attacker following a difference through the cipher, this means that one active S-box in a round forces at least four active S-boxes in the next, and each of those costs a factor of up to $2^{-6}$ in probability.

**InvMixColumns.** The inverse matrix is again circulant, with first row `0e 0b 0d 09`, and each later row is the one above rotated right by one place. These coefficients are not cheap. Multiplying by `0x0E` = $x^3 + x^2 + x$ takes three xtimes and two XORs, so decryption is slower than encryption in software that computes MixColumns directly instead of using lookup tables. The designers accepted this because many modes of operation, such as counter mode, use only the encryption direction.

> [!DEEPER] Going deeper: the equivalent inverse cipher
> A straightforward decryption round runs InvShiftRows, InvSubBytes, AddRoundKey, InvMixColumns, which is a different order from an encryption round. Two facts allow it to be reordered. InvShiftRows and InvSubBytes commute, because one moves bytes and the other changes each byte on its own. InvMixColumns and AddRoundKey can be swapped if the round key is passed through InvMixColumns first, because InvMixColumns is linear: $M^{-1}(x \oplus k) = M^{-1}(x) \oplus M^{-1}(k)$. After both changes a decryption round reads InvSubBytes, InvShiftRows, InvMixColumns, AddRoundKey with a modified key, the same shape as an encryption round, and hardware can share one datapath for both directions. FIPS 197 calls this the equivalent inverse cipher. The modified keys are computed once per key, and the full program in the [whole cipher](#whole-cipher) section decrypts both ways and checks that they agree.

<Quiz id="q4" />

## AddRoundKey and the order of the steps {#addroundkey}

AddRoundKey XORs the 16 bytes of the round key into the 16 bytes of the state. It is the only step that touches the key, and it is its own inverse, since $(x \oplus k) \oplus k = x$.

XOR is the natural choice here. It works bit by bit with no carries, so in hardware it is one XOR gate per bit with no carry chain, and in software it takes the same time for every value, which leaves nothing for a timing attack to measure. Some ciphers add the key modulo a power of two instead (IDEA works modulo $2^{16}$ and Threefish modulo $2^{64}$), which also works, but carries make hardware larger and add a small bias that the analysis has to account for.

Each of the four steps has a job, and the cipher is only as strong as the combination. SubBytes alone would be a fixed byte substitution, broken by frequency analysis. Without SubBytes, the cipher would be linear. Without MixColumns, each byte would be encrypted on its own. Without ShiftRows, the bytes of one column would never leave it, and AES would be four independent ciphers on 32-bit columns, each small enough to attack by itself. The [whole cipher](#whole-cipher) section tests that last claim.

## The key schedule {#key-schedule}

AES-128 needs eleven 16-byte round keys from one 16-byte key. The **key schedule** (or key expansion) produces them as a sequence of 4-byte words $W[0], W[1], \dots$; round key $r$ is the four words $W[4r]$ to $W[4r+3]$. AES-128 needs $11 \times 16 = 176$ bytes, which is 44 words.

The first four words are the key itself. After that, when $i$ is not a multiple of 4, each word is the XOR of the word four places back and the word just before it:

$$
W[i] = W[i-4] \oplus W[i-1] .
$$

When $i$ is a multiple of 4, the word $W[i-1]$ first goes through a function usually called $g$, made of three steps:

$$
\begin{aligned}
T &= \mathrm{RotWord}(W[i-1]),\\
W[i] &= W[i-4] \oplus \mathrm{SubWord}(T)\\
&\quad \oplus \mathrm{Rcon}[i/4] .
\end{aligned}
$$

- **RotWord** rotates the four bytes of a word one place left, $(a_0, a_1, a_2, a_3) \mapsto (a_1, a_2, a_3, a_0)$.
- **SubWord** applies the S-box to each of the four bytes.
- **Rcon[j]** is the word $(rc_j, 0, 0, 0)$, where $rc_j = x^{j-1}$ in $GF(2^8)$. The bytes start at `01` and double each time: `01 02 04 08 10 20 40 80`, and then the next doubling of `80` overflows and is reduced to `1b`, and the tenth is `36`.

![On the left, the four key words W[0] to W[3]. On the right, the four words W[4] to W[7] of the round 1 key. Each new word is the XOR, drawn as a circled plus, of the word to its left and the new word above it. The first new word W[4] instead takes the output of a function g applied to W[3]: RotWord, then SubWord, then an XOR with the round constant.](figures/keyschedule.svg)

*Figure 5. One step of the AES-128 key schedule. Only the first word of each round key goes through the S-box.*

**A trace.** For the key `2b7e151628aed2a6abf7158809cf4f3c` from the standard's example, the first four words are `2b7e1516`, `28aed2a6`, `abf71588` and `09cf4f3c`. To get $W[4]$:

1. RotWord of `09cf4f3c` is `cf4f3c09`.
2. SubWord gives `8a84eb01` (for instance, the S-box sends `cf` to `8a`).
3. XOR with Rcon[1] = `01000000` gives `8b84eb01`.
4. XOR with $W[0]$ = `2b7e1516` gives $W[4]$ = `a0fafe17`.

Then $W[5] = W[1] \oplus W[4]$ = `28aed2a6` ⊕ `a0fafe17` = `88542cb1`, and so on. The program expands the key, prints the first two new words and the last round key, and checks the last word against the standard. It handles all three key sizes, which the next paragraph explains.

```python title="keyschedule.py"
# AES key expansion (FIPS 197): Nk key words grow into 4*(Nr+1) round-key words.
from sbox import SBOX             # the S-box program above

def expand(key):
    nk = len(key) // 4                       # 4, 6 or 8 words
    nr = nk + 6                              # 10, 12 or 14 rounds
    w = [list(key[4 * i:4 * i + 4]) for i in range(nk)]
    rc = 1
    for i in range(nk, 4 * (nr + 1)):
        t = w[i - 1][:]
        if i % nk == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]      # RotWord, then SubWord
            t[0] ^= rc                                 # Rcon
            rc = (rc << 1) ^ (0x11B if rc & 0x80 else 0)
        elif nk == 8 and i % nk == 4:
            t = [SBOX[b] for b in t]                   # AES-256 only
        w.append([a ^ b for a, b in zip(w[i - nk], t)])
    return w

if __name__ == "__main__":
    w = expand(bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c"))
    hexw = lambda i: bytes(w[i]).hex()
    print("words:", len(w), " W[4] =", hexw(4), " W[5] =", hexw(5))
    print("round 10 key:", "".join(hexw(i) for i in range(40, 44)))
    assert hexw(43) == "b6630ca6"                      # FIPS 197, Appendix A.1
    print("words for 24- and 32-byte keys:", len(expand(bytes(24))), len(expand(bytes(32))))
```

```text id="keyschedule-out"
words: 44  W[4] = a0fafe17  W[5] = 88542cb1
round 10 key: d014f9a8c9ee2589e13f0cc8b6630ca6
words for 24- and 32-byte keys: 52 60
```

**Longer keys.** The rule is the same with $N_k$ key words in place of 4: $W[i] = W[i - N_k] \oplus W[i-1]$, with $g$ applied when $i$ is a multiple of $N_k$. AES-192 has $N_k = 6$, runs 12 rounds and needs 13 round keys, which is 52 words. AES-256 has $N_k = 8$, runs 14 rounds and needs 60 words, and it adds one more step: when $i \bmod 8 = 4$, $W[i-1]$ goes through SubWord (without RotWord or Rcon) before the XOR. With eight words between S-box steps the schedule would otherwise be close to linear for long stretches, and the extra SubWord gives it more nonlinearity, which matters most against related-key attacks.

**Properties.** The AES key schedule was designed to be fast and simple, and that has consequences.

- Its diffusion is low. Each word depends on only two earlier words, so a difference in the key spreads slowly through the round keys. Related-key attacks, in which the attacker sees encryptions under several keys with a known relation, exploit exactly that.
- It is invertible. The recurrence can be run backwards: from any four consecutive words, the same XORs give the words before them. So **any single round key reveals the master key**. An attacker who learns 128 bits of round key, for example the last round key through a side channel, has the whole key. The [hardware-security chapter on AES](/aes-inside-out#key-schedule) shows how attacks on the last round use this.
- The round constants make the rounds differ from one another. Without them, every step of the schedule would apply the same function, and a key with all sixteen bytes equal would give round keys in which every word has four equal bytes. Slide attacks, which match one round of encryption against a shifted copy, and other attacks on symmetric patterns exploit exactly that kind of regularity.

<Quiz id="q5" />

## The whole cipher, checked against the standard {#whole-cipher}

With the four steps and the key schedule written, a complete AES is a short loop: AddRoundKey with $K_0$, then $N_r - 1$ full rounds, then a final round without MixColumns. The program in the box implements encryption, the straightforward inverse cipher and the equivalent inverse cipher for all three key sizes, and checks them against the four examples in FIPS 197 (one AES-128 example traced in full in Appendix B, and one example for each key size in Appendix C).

<details><summary>Full program: AES-128, AES-192 and AES-256 with both decryption orders</summary>

```python title="aes.py"
# AES-128/192/256 from FIPS 197, for learning only (real systems use a vetted library).
# The state is a list of 16 bytes in input order: s[r + 4*c] is row r of column c.
from sbox import SBOX, INV_SBOX, mul
from keyschedule import expand

def sub_bytes(s, box=SBOX):
    return [box[b] for b in s]

def shift_rows(s, sign=1):        # row r moves left by r places (right when sign = -1)
    return [s[r + 4 * ((c + sign * r) % 4)] for c in range(4) for r in range(4)]

def mix_columns(s, m=(2, 3, 1, 1)):
    out = []
    for c in range(4):
        col = s[4 * c:4 * c + 4]
        for r in range(4):        # row r of the circulant matrix is m rotated right by r
            out.append(mul(col[0], m[-r % 4]) ^ mul(col[1], m[(1 - r) % 4])
                       ^ mul(col[2], m[(2 - r) % 4]) ^ mul(col[3], m[(3 - r) % 4]))
    return out

INV_M = (0x0E, 0x0B, 0x0D, 0x09)

def add_round_key(s, w, r):       # XOR the four words W[4r..4r+3]
    return [b ^ k for b, k in zip(s, sum(w[4 * r:4 * r + 4], []))]

def encrypt(block, key):
    w = expand(key)
    nr = len(w) // 4 - 1
    s = add_round_key(list(block), w, 0)
    for r in range(1, nr):
        s = add_round_key(mix_columns(shift_rows(sub_bytes(s))), w, r)
    return bytes(add_round_key(shift_rows(sub_bytes(s)), w, nr))   # no MixColumns

def decrypt(block, key):          # the inverse cipher: undo the steps in reverse order
    w = expand(key)
    nr = len(w) // 4 - 1
    s = add_round_key(list(block), w, nr)
    for r in range(nr - 1, 0, -1):
        s = sub_bytes(shift_rows(s, -1), INV_SBOX)
        s = mix_columns(add_round_key(s, w, r), INV_M)
    return bytes(add_round_key(sub_bytes(shift_rows(s, -1), INV_SBOX), w, 0))

def decrypt_equivalent(block, key):   # encryption's step order, with adjusted round keys
    w = expand(key)
    nr = len(w) // 4 - 1
    dw = [list(x) for x in w]
    for r in range(1, nr):            # pass the middle round keys through InvMixColumns
        k = mix_columns(sum(w[4 * r:4 * r + 4], []), INV_M)
        dw[4 * r:4 * r + 4] = [k[4 * j:4 * j + 4] for j in range(4)]
    s = add_round_key(list(block), dw, nr)
    for r in range(nr - 1, 0, -1):
        s = add_round_key(mix_columns(shift_rows(sub_bytes(s, INV_SBOX), -1), INV_M), dw, r)
    return bytes(add_round_key(shift_rows(sub_bytes(s, INV_SBOX), -1), dw, 0))

P = "00112233445566778899aabbccddeeff"
VECTORS = [   # (key, plaintext, ciphertext) from FIPS 197: Appendix B, then C.1, C.2, C.3
    ("2b7e151628aed2a6abf7158809cf4f3c",
     "3243f6a8885a308d313198a2e0370734", "3925841d02dc09fbdc118597196a0b32"),
    ("000102030405060708090a0b0c0d0e0f", P, "69c4e0d86a7b0430d8cdb78070b4c55a"),
    ("000102030405060708090a0b0c0d0e0f1011121314151617", P, "dda97ca4864cdfe06eaf70a0ec0d7191"),
    ("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
     P, "8ea2b7ca516745bfeafc49904b496089"),
]

if __name__ == "__main__":
    for k, p, c in VECTORS:
        key, pt = bytes.fromhex(k), bytes.fromhex(p)
        ct = encrypt(pt, key)
        ok = ct.hex() == c and decrypt(ct, key) == pt and decrypt_equivalent(ct, key) == pt
        print(f"AES-{8 * len(key)}: {ct.hex()}  {'matches FIPS 197' if ok else 'MISMATCH'}")
```

```text id="aes-out"
AES-128: 3925841d02dc09fbdc118597196a0b32  matches FIPS 197
AES-128: 69c4e0d86a7b0430d8cdb78070b4c55a  matches FIPS 197
AES-192: dda97ca4864cdfe06eaf70a0ec0d7191  matches FIPS 197
AES-256: 8ea2b7ca516745bfeafc49904b496089  matches FIPS 197
```

</details>

All four ciphertexts match, and both decryption orders return the plaintext. Having a working cipher, we can test the claims about diffusion. The next program flips the lowest bit of the first plaintext byte, runs the initial key addition and some number of full rounds on both plaintexts, and counts the state bytes that differ. It does this twice: once with ShiftRows and once with ShiftRows removed.

```python title="diffusion.py"
# How far a one-bit change in the plaintext spreads, round by round, with and without ShiftRows.
from aes import sub_bytes, shift_rows, mix_columns, add_round_key
from keyschedule import expand

def rounds(block, w, n, shift=True):     # the initial key addition and n full rounds
    s = add_round_key(list(block), w, 0)
    for r in range(1, n + 1):
        s = sub_bytes(s)
        if shift:
            s = shift_rows(s)
        s = add_round_key(mix_columns(s), w, r)
    return s

w = expand(bytes.fromhex("000102030405060708090a0b0c0d0e0f"))
p = bytes.fromhex("00112233445566778899aabbccddeeff")
q = bytes([p[0] ^ 1]) + p[1:]            # flip the lowest bit of byte 0
for shift in (True, False):
    changed = []
    for n in (1, 2, 3, 9):
        a, b = rounds(p, w, n, shift), rounds(q, w, n, shift)
        changed.append([i for i in range(16) if a[i] != b[i]])
    print("with" if shift else "without", "ShiftRows, bytes changed after 1, 2, 3, 9 rounds:",
          [len(c) for c in changed])
    print("  columns touched after 9 rounds:", sorted({i // 4 for i in changed[-1]}))
```

```text id="diffusion-out"
with ShiftRows, bytes changed after 1, 2, 3, 9 rounds: [4, 16, 16, 16]
  columns touched after 9 rounds: [0, 1, 2, 3]
without ShiftRows, bytes changed after 1, 2, 3, 9 rounds: [4, 4, 4, 4]
  columns touched after 9 rounds: [0]
```

With ShiftRows the change reaches one column after one round and the whole state after two. Without it, nine rounds later the change is still confined to column 0, and the other twelve bytes are exactly what they would have been. That cipher is really four 32-bit block ciphers side by side. A complete codebook for a 32-bit block has $2^{32}$ entries, against $2^{128}$ for the real block, and an attacker can analyse each column on its own.

<Quiz id="q6" />

## Key sizes, security and speed {#variants}

The three variants of AES differ only in the key length and the number of rounds:

| Variant | Key | Rounds $N_r$ | Round keys | Key-schedule words |
|---|---|---|---|---|
| AES-128 | 128 bits | 10 | 11 | 44 |
| AES-192 | 192 bits | 12 | 13 | 52 |
| AES-256 | 256 bits | 14 | 15 | 60 |

**Which one to use.** AES-128 gives 128-bit security against classical attacks, which is far beyond any search anyone can run. A large quantum computer running Grover's search algorithm would reduce the cost of a key search to about $2^{64}$ steps for a 128-bit key, and that is why AES-256 is recommended where a 128-bit margin against quantum search is wanted, and where regulations demand it. AES-192 is rarely used. The extra rounds cost time: AES-256 does 14 rounds where AES-128 does 10, so it is about $14/10 = 1.4$ times slower, with or without hardware support.

A common mistake is to assume that AES-256 is more secure than AES-128 in every respect. Against single-key attacks, which are the realistic setting, both are far out of reach. In the related-key model, where the attacker can ask for encryptions under keys related to the secret key in a chosen way, AES-256 is actually the weaker of the two, because its key schedule spreads differences more slowly. Biryukov and Khovratovich attacked the full AES-256 in that model in 2009 with a cost of $2^{99.5}$. Properly generated keys are never related in that way, so the attack is considered unrealistic, but it does show that a longer key is not automatically a stronger cipher.

**The best attacks.** The best known attack on the full cipher with a single key is the biclique attack of Bogdanov, Khovratovich and Rechberger (2011). It recovers an AES-128 key with about $2^{126.1}$ operations, AES-192 with $2^{189.7}$ and AES-256 with $2^{254.4}$. That is a factor of about four below brute force for AES-128, and it needs a huge amount of chosen plaintext, so it changes nothing in practice. Its value is as a measurement: after more than twenty years of analysis, nobody has done meaningfully better than trying keys.

Attacks that do beat brute force by a wide margin work only on versions with fewer rounds. The **security margin** is the number of rounds that no known attack reaches:

| Cipher | Rounds | Rounds reached by the best attack | Margin |
|---|---|---|---|
| AES-128 | 10 | 7 | 3 |
| AES-192 | 12 | 9 | 3 |
| AES-256 | 14 | 9 | 5 |
| DES | 16 | 16 (brute force) | 0 |

DES has no margin because its 56-bit key can simply be searched. The next chapter, on attacks on block ciphers, explains the differential, linear and other attacks behind the reduced-round results.

> [!DEEPER] Going deeper: algebraic attacks
> Because the S-box is built from field inversion, its input $x$ and output $y$ (ignoring the affine map and zero) satisfy $xy = 1$, which is a quadratic equation. Expanded into bits, each S-box can be described by 23 quadratic equations over $GF(2)$ in its 16 input and output bits. Courtois and Pieprzyk (2002) wrote all of AES-128 this way, as a system of about 8,000 quadratic equations in about 1,600 variables, and proposed solving it with linearisation techniques. Solving sparse quadratic systems is hard in general, the hoped-for efficient method has never been demonstrated on AES, and the approach remains a theoretical concern.

**Hardware support.** In 2010 Intel shipped processors with the AES-NI instructions. AESENC performs one full encryption round on a 128-bit register, AESENCLAST the final round without MixColumns, AESDEC and AESDECLAST the rounds of the equivalent inverse cipher, AESIMC applies InvMixColumns to a round key for that cipher, and AESKEYGENASSIST helps compute the key schedule. ARMv8 processors have similar instructions, AESE, AESD, AESMC and AESIMC. AES-NI is now standard on practically every x86-64 processor.

The effect on speed is large. Typical costs per byte of AES on current processors and chips:

| Implementation | Cycles per byte | Safe against cache timing |
|---|---|---|
| Table lookups in C | 15 to 25 | no |
| Bitsliced software | 6 to 10 | yes |
| AES-NI | 0.6 to 1.0 | yes |
| ARMv8 crypto extensions | 1.0 to 1.5 | yes |
| Pipelined FPGA or ASIC | under 0.5 | depends on the design |

The effect on security is just as important. Fast AES software without special instructions uses large lookup tables indexed by bytes that depend on the key, and which table entries are in the cache reveals those bytes to a cache-timing attack. AES-NI runs in constant time with no data-dependent memory accesses, so it removes that leak entirely. The [hardware-security chapter on AES](/aes-inside-out#ttables) explains the table method and how [bitslicing](/aes-inside-out#bitsliced) avoids its leak.

Hardware support also decides which cipher people choose. On a processor without AES instructions, such as older ARM phone chips, the stream cipher ChaCha20 from an earlier chapter is faster and naturally constant-time. On modern x86-64 and ARMv8 processors, AES-GCM is usually faster than ChaCha20-Poly1305, often reaching well under one cycle per byte. TLS 1.3 offers both, so each side can pick the one its hardware runs best.

<Quiz id="q7" />

## A last exercise: finishing the first round key {#last-exercise}

The key schedule trace above stopped at $W[5]$ = `88542cb1`. Compute $W[6]$ and $W[7]$, the rest of round key 1, and then count the S-box lookups that one AES-128 encryption makes, including the key schedule.

> [!SOLUTION] Show solution
> 1. Neither 6 nor 7 is a multiple of 4, so both words are plain XORs. $W[6] = W[2] \oplus W[5]$ = `abf71588` ⊕ `88542cb1` = `23a33939`.
> 2. $W[7] = W[3] \oplus W[6]$ = `09cf4f3c` ⊕ `23a33939` = `2a6c7605`. Round key 1 is therefore `a0fafe1788542cb123a339392a6c7605`, as printed in Appendix A of FIPS 197.
> 3. The cipher runs SubBytes in each of its 10 rounds, on 16 bytes each time: $10 \times 16 = 160$ lookups.
> 4. The key schedule applies SubWord once for each round key after the first, that is 10 times, at 4 lookups each: $10 \times 4 = 40$ lookups.
> 5. The total is $160 + 40 = 200$ S-box lookups. An implementation that keeps the expanded key for many blocks pays the 40 only once.

The next chapter turns from building block ciphers to attacking them: brute force and its limits, then the differential and linear attacks that the S-box and MixColumns properties in this chapter were designed to resist.

## Sources {#sources}

- NIST, FIPS PUB 197, "Advanced Encryption Standard (AES)", November 2001 (updated 2023).
- J. Daemen and V. Rijmen, *The Design of Rijndael: AES, the Advanced Encryption Standard*, Springer, 2002.
- J. Nechvatal et al., "Report on the Development of the Advanced Encryption Standard (AES)", NIST, October 2000.
- K. Nyberg, "Differentially Uniform Mappings for Cryptography", EUROCRYPT 1993.
- A. Bogdanov, D. Khovratovich and C. Rechberger, "Biclique Cryptanalysis of the Full AES", ASIACRYPT 2011.
- A. Biryukov and D. Khovratovich, "Related-Key Cryptanalysis of the Full AES-192 and AES-256", ASIACRYPT 2009.
- N. Courtois and J. Pieprzyk, "Cryptanalysis of Block Ciphers with Overdefined Systems of Equations", ASIACRYPT 2002.
- S. Gueron, "Intel Advanced Encryption Standard (AES) New Instructions Set", Intel white paper, 2010.
- E. Käsper and P. Schwabe, "Faster and Timing-Attack Resistant AES-GCM", CHES 2009.
- E. Rescorla, RFC 8446, "The Transport Layer Security (TLS) Protocol Version 1.3", 2018.
