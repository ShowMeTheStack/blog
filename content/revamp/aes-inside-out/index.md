---
title: "AES Inside Out: Rounds, the S-box, the Key Schedule and T-Table Implementations"
slug: "aes-inside-out"
date: "2026-12-23"
updated: "2026-12-23"
description: "AES at the level of bytes, as side-channel and fault attacks see it: the state and its rounds, the S-box built from field inversion, MixColumns, the key schedule and why it runs backwards, the first-round intermediate, and the table, bitsliced and hardware implementations with what each leaks."
tags: [hardware-security, cryptography, aes, s-box, key-schedule, t-tables, bitslicing, side-channels]
series: "hardware-security"
series_order: 18
teaches: [hws-aes-round-structure, hws-aes-sbox-gf28, hws-aes-key-schedule, hws-aes-ttables, hws-aes-first-round-intermediate, hws-bitsliced-aes]
mentions: [hws-security-strength-bits]
prerequisites: [crypto-essentials-for-hardware-security]
merged_from: []
---

AES is the block cipher inside nearly every chip that protects data: memory encryption engines, secure boot ROMs, disk controllers, smart cards and the crypto instructions of every current processor family. No practical attack on its mathematics is known. The attacks in this series go after its implementations instead: the power an S-box draws, the cache line a table lookup touches, a fault injected into the ninth round. Each of them targets one specific byte inside the cipher, so this chapter takes AES apart at the level of bytes.

The chapter follows the worked example of the standard itself, NIST FIPS 197, through one round, computes the S-box and MixColumns by hand, derives the first round key, and builds a small Python implementation that reproduces the standard's example vectors. It then introduces the byte that almost every side-channel attack targets, and compares three ways of implementing AES: lookup tables, bitslicing and dedicated hardware.

**Prerequisites:** [Cryptography essentials for hardware security](/crypto-essentials-for-hardware-security) for block ciphers, keys and security strength in bits.

## The state and the round structure {#rounds}

AES is the cipher Rijndael, designed by Joan Daemen and Vincent Rijmen, restricted to one block size; it won NIST's public competition and was published as FIPS 197 in 2001. It encrypts blocks of 128 bits under a key of 128, 192 or 256 bits. The 16 bytes of a block are arranged as a $4 \times 4$ matrix of bytes called the **state**, filled column by column: input byte $i$ goes to row $i \bmod 4$ and column $\lfloor i/4 \rfloor$. The first four bytes of the input therefore form column 0, the next four column 1, and so on.

Encryption is a sequence of rounds, and each round applies up to four steps to the state:

- **SubBytes** replaces every byte $b$ by $S(b)$, using one fixed 8-bit substitution box, the S-box. It is the only step that is not linear.
- **ShiftRows** rotates row $r$ of the state to the left by $r$ positions. Row 0 stays in place.
- **MixColumns** multiplies each column by a fixed $4 \times 4$ matrix, so that every output byte of a column depends on all four input bytes of that column.
- **AddRoundKey** XORs a 16-byte round key into the state.

The cipher first XORs round key 0 into the input. Rounds 1 to $N_r - 1$ apply all four steps, and the last round $N_r$ skips MixColumns. The number of rounds depends on the key length:

| Variant | Key bits | Key words $N_k$ | Rounds $N_r$ | Round keys |
|---|---|---|---|---|
| AES-128 | 128 | 4 | 10 | 11 |
| AES-192 | 192 | 6 | 12 | 13 |
| AES-256 | 256 | 8 | 14 | 15 |

The rule is $N_r = N_k + 6$, where $N_k$ is the key length in 32-bit words. The security strength of each variant is its key length in bits ([security strength](/crypto-essentials-for-hardware-security#strength)); AES-128 is the common choice in hardware, and AES-256 is used where a larger margin is required.

![Left: the 16 input bytes numbered 0 to 15 fill a 4 by 4 state column by column, so bytes 0 to 3 form column 0. Right: AES-128 encryption as a column of boxes. The input is XORed with round key 0. Rounds 1 to 9 each apply SubBytes, ShiftRows, MixColumns and AddRoundKey. Round 10 applies SubBytes, ShiftRows and AddRoundKey and gives the output.](figures/aes-rounds.svg)

*Figure 1. The state layout and the round structure of AES-128. The last round has no MixColumns.*

The missing MixColumns in the last round costs no security. MixColumns is linear and uses no key, so for any state $x$ and round key $K$,

$$
\mathrm{MC}(x) \oplus K = \mathrm{MC}\big(x \oplus \mathrm{MC}^{-1}(K)\big).
$$

A final MixColumns followed by the last key addition could be undone by anyone holding the ciphertext, so it would only add work. Leaving it out also lets decryption run the inverse steps in the same order as encryption runs the forward ones.

**One column through round 1.** FIPS 197 encrypts the input bytes `32 43 f6 a8`, `88 5a 30 8d`, `31 31 98 a2`, `e0 37 07 34` (the four columns, in hex) under the key `2b 7e 15 16`, `28 ae d2 a6`, `ab f7 15 88`, `09 cf 4f 3c`. The table follows column 0 through the first round:

| Step | Column 0 |
|---|---|
| input | `32 43 f6 a8` |
| XOR the first four key bytes `2b 7e 15 16` | `19 3d e3 be` |
| SubBytes | `d4 27 11 ae` |
| ShiftRows | `d4 bf 5d 30` |
| MixColumns | `04 66 81 e5` |
| XOR the first column of round key 1, `a0 fa fe 17` | `a4 9c 7f f2` |

For instance $\mathtt{0x32} \oplus \mathtt{0x2b} = \mathtt{0x19}$ and $\mathtt{0x04} \oplus \mathtt{0xa0} = \mathtt{0xa4}$. After ShiftRows the column holds one byte from each of the four columns: `d4` stayed in row 0, while `bf`, `5d` and `30` arrived from columns 1, 2 and 3. MixColumns then mixes those four bytes. As a result, after two rounds every byte of the state depends on every byte of the input and of the key. A hardware designer reads the same table as a datapath: 16 S-box evaluations, a fixed wiring permutation, a small XOR network and a 128-bit XOR per round.

## SubBytes: field inversion plus an affine map {#sbox}

The S-box is where AES gets its nonlinearity, and it is the step that side-channel attacks aim at. It is defined by arithmetic on bytes, so a hardware designer can build it as a table or as a circuit.

**Bytes as polynomials.** A byte $b_7 b_6 \dots b_0$ stands for the polynomial $b_7 x^7 + \dots + b_1 x + b_0$ with coefficients 0 or 1. Adding two bytes adds coefficients modulo 2, which is XOR. Multiplying two bytes multiplies the polynomials and takes the remainder modulo

$$
m(x) = x^8 + x^4 + x^3 + x + 1,
$$

written $\mathtt{0x11b}$ as a 9-bit number. Since $m(x)$ is irreducible, the 256 bytes form a finite field, written $\mathrm{GF}(2^8)$, and every nonzero byte has a multiplicative inverse.

Multiplying by $x$ (the byte $\mathtt{0x02}$) is the operation FIPS 197 calls **xtime**: shift the byte left by one bit, and if a 1 fell out of bit 7, XOR the result with $\mathtt{0x1b}$, since $x^8 = x^4 + x^3 + x + 1$ modulo $m(x)$. Any product is a sum of xtimes: multiply by each set bit of the second factor and XOR the partial results. The standard's own example is $\mathtt{0x57} \cdot \mathtt{0x83} = \mathtt{0xc1}$.

**The S-box.** For an input byte $b$, the S-box takes the inverse $b^{-1}$ in $\mathrm{GF}(2^8)$, with 0 mapped to 0, and then applies an affine map over bits. Writing $y = b^{-1}$, output bit $i$ is

$$
\begin{aligned}
s_i = {} & y_i \oplus y_{(i+4) \bmod 8} \oplus y_{(i+5) \bmod 8} \\
& \oplus y_{(i+6) \bmod 8} \oplus y_{(i+7) \bmod 8} \oplus c_i,
\end{aligned}
$$

where $c = \mathtt{0x63}$. The same map is easier to compute with rotations: $s = y \oplus \mathrm{rotl}(y,1) \oplus \mathrm{rotl}(y,2) \oplus \mathrm{rotl}(y,3) \oplus \mathrm{rotl}(y,4) \oplus \mathtt{0x63}$, where $\mathrm{rotl}(y,n)$ rotates the byte left by $n$ bits.

![The S-box computed for the byte 0x53: a box labelled inverse in GF(2^8) turns 0x53 into 0xca, since 0x53 times 0xca is 0x01 in the field. Below, six rows of bits, 0xca, its left rotations by 1, 2, 3 and 4 bits and the constant 0x63, are XORed, giving 11101101, which is 0xed in hex.](figures/sbox-53.svg)

*Figure 2. S(0x53) = 0xed: the inverse, then the affine map as an XOR of rotations and a constant.*

The program below computes the standard's example: it finds the inverse of $\mathtt{0x53}$ by search, prints the five rotations and the constant, XORs them, and then uses the same multiplication for one MixColumns column, which the next section works by hand.

```python title="gf.py"
def xtime(b):                        # multiply by x, reduce by x^8 + x^4 + x^3 + x + 1
    b <<= 1
    return b ^ 0x11B if b & 0x100 else b

def gmul(a, b):                      # shift-and-add: one xtime per bit of b
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r

rot = lambda v, s: ((v << s) | (v >> (8 - s))) & 0xFF
print(f"57 * 83 = {gmul(0x57, 0x83):02x}")
inv = next(y for y in range(1, 256) if gmul(0x53, y) == 1)
print(f"inverse of 53 = {inv:02x}   (53 * {inv:02x} = {gmul(0x53, inv):02x})")
terms = [inv, rot(inv, 1), rot(inv, 2), rot(inv, 3), rot(inv, 4), 0x63]
for t in terms:
    print(f"  {t:08b}")
s = terms[0] ^ terms[1] ^ terms[2] ^ terms[3] ^ terms[4] ^ terms[5]
print(f"S(53) = {s:08b} = {s:02x}")
col = [0xD4, 0xBF, 0x5D, 0x30]
out = [gmul(col[r], 2) ^ gmul(col[(r + 1) % 4], 3) ^ col[(r + 2) % 4] ^ col[(r + 3) % 4]
       for r in range(4)]
print("MixColumns(d4 bf 5d 30) =", " ".join(f"{b:02x}" for b in out))
```

```text output-of="gf"
57 * 83 = c1
inverse of 53 = ca   (53 * ca = 01)
  11001010
  10010101
  00101011
  01010110
  10101100
  01100011
S(53) = 11101101 = ed
MixColumns(d4 bf 5d 30) = 04 66 81 e5
```

The inverse is $\mathtt{0xca}$, and the XOR of the six rows is $\mathtt{0xed}$, which is the entry in row 5, column 3 of the S-box table in FIPS 197. In the same way $S(\mathtt{0x19}) = \mathtt{0xd4}$, the first SubBytes output of the worked example.

**Why inversion and why the affine map.** Inversion in $\mathrm{GF}(2^8)$ has the best resistance known for an 8-bit permutation to the two classic analytic attacks on block ciphers. Differential cryptanalysis takes pairs of inputs with a fixed XOR, the input difference, and asks how often their outputs have a given XOR, the output difference. Linear cryptanalysis looks for an XOR of some input bits and some output bits that is 0 noticeably more or less often than half the time. For inversion, for any nonzero input difference, no output difference occurs for more than 4 of the 256 inputs, so a difference passes one S-box with probability at most $4/256 = 2^{-6}$. Inversion alone, however, is a simple algebraic function and maps 0 and 1 to themselves. The affine map hides the algebra and removes fixed points: $S(b) \ne b$ and $S(b) \ne b \oplus \mathtt{0xff}$ for every byte $b$.

> [!DEEPER] Going deeper
> The linear counterpart of the differential bound: for any nonzero input mask $\alpha$ and output mask $\beta$, the parity $\alpha \cdot b \oplus \beta \cdot S(b)$ is 0 for between 112 and 144 of the 256 inputs, so the largest correlation is $32/256 = 2^{-3}$. Daemen and Rijmen combine these per-S-box bounds with the branch number of MixColumns (next section) in what they call the wide trail strategy: any trail over four rounds activates at least 25 S-boxes, so a four-round differential trail has probability at most $2^{-150}$. That is why the attacks in this series work on implementations instead of on the mathematics.

<Quiz id="q1" />

## ShiftRows and MixColumns: spreading each byte {#mixcolumns}

ShiftRows is a fixed permutation of the 16 byte positions. In hardware it costs nothing but wiring, and in software it is a byte shuffle. MixColumns treats each column $(a_0, a_1, a_2, a_3)$ as a vector over $\mathrm{GF}(2^8)$ and multiplies it by a fixed matrix:

$$
\begin{bmatrix} b_0 \\ b_1 \\ b_2 \\ b_3 \end{bmatrix}
=
\begin{bmatrix} 2 & 3 & 1 & 1 \\ 1 & 2 & 3 & 1 \\ 1 & 1 & 2 & 3 \\ 3 & 1 & 1 & 2 \end{bmatrix}
\begin{bmatrix} a_0 \\ a_1 \\ a_2 \\ a_3 \end{bmatrix}.
$$

The entries are the bytes $\mathtt{0x01}$, $\mathtt{0x02}$ and $\mathtt{0x03}$, and every addition is XOR. FIPS 197 describes the same operation as multiplying the column, read as a polynomial with byte coefficients, by $a(x) = \{03\}x^3 + \{01\}x^2 + \{01\}x + \{02\}$ modulo $x^4 + 1$. Each row of the matrix is the row above rotated right by one, which is why one formula, $b_r = 2a_r \oplus 3a_{r+1} \oplus a_{r+2} \oplus a_{r+3}$ with indices modulo 4, gives all four outputs. Multiplying by 2 is one xtime, and multiplying by 3 is $\mathrm{xtime}(a) \oplus a$, so MixColumns needs only shifts and XORs.

**Worked column.** Take column 0 after ShiftRows in round 1, $(\mathtt{0xd4}, \mathtt{0xbf}, \mathtt{0x5d}, \mathtt{0x30})$. The first output byte is

$$
b_0 = 2 \cdot \mathtt{0xd4} \oplus 3 \cdot \mathtt{0xbf} \oplus \mathtt{0x5d} \oplus \mathtt{0x30}.
$$

1. $\mathtt{0xd4}$ is 11010100 in binary. Shifting left gives $\mathtt{0xa8}$ and a 1 falls out of bit 7, so $2 \cdot \mathtt{0xd4} = \mathtt{0xa8} \oplus \mathtt{0x1b} = \mathtt{0xb3}$.
2. $\mathtt{0xbf}$ also has bit 7 set, so $2 \cdot \mathtt{0xbf} = \mathtt{0x7e} \oplus \mathtt{0x1b} = \mathtt{0x65}$ and $3 \cdot \mathtt{0xbf} = \mathtt{0x65} \oplus \mathtt{0xbf} = \mathtt{0xda}$.
3. Adding up, $\mathtt{0xb3} \oplus \mathtt{0xda} = \mathtt{0x69}$, then $\mathtt{0x69} \oplus \mathtt{0x5d} = \mathtt{0x34}$, then $\mathtt{0x34} \oplus \mathtt{0x30} = \mathtt{0x04}$.

The other three rows give $\mathtt{0x66}$, $\mathtt{0x81}$ and $\mathtt{0xe5}$, as the program printed and as the table in the [round structure](#rounds) shows.

![MixColumns on one column. The input column 0xd4, 0xbf, 0x5d, 0x30 enters on the left. Four rows show how each output byte is formed: 2 times 0xd4 XOR 3 times 0xbf XOR 0x5d XOR 0x30 gives 0x04, and the rotated coefficient rows give 0x66, 0x81 and 0xe5 in the other rows. The first row shows the partial products 0xb3 and 0xda of the first two terms.](figures/mixcolumns.svg)

*Figure 3. MixColumns on column 0 of round 1. The coefficients rotate by one position from row to row.*

The matrix is chosen so that a change spreads as widely as possible. If two input columns differ in one byte, the outputs differ in all four bytes, and in general the number of differing bytes at the input plus the number at the output is at least 5 (unless both are 0). This minimum, the **branch number** of MixColumns, is the largest possible for a $4 \times 4$ byte matrix; such matrices are called MDS (maximum distance separable) matrices. Together with the S-box bound of the previous section, the branch number gives the wide trail argument described in that section's Going deeper box: every trail through several rounds must pass through many S-boxes.

<Quiz id="q2" />

## The key schedule {#key-schedule}

AES-128 needs 11 round keys of 16 bytes, 176 bytes in all, and expands them from the 16-byte key. The expansion works on 32-bit words $w_0, w_1, \dots, w_{43}$. The first four words are the key. Every later word is

$$
w_i = w_{i-4} \oplus t_i,
$$

where $t_i = w_{i-1}$ unless $i$ is a multiple of 4. For those, $t_i = \mathrm{SubWord}(\mathrm{RotWord}(w_{i-1})) \oplus \mathrm{Rcon}_{i/4}$: RotWord rotates the four bytes left by one position, SubWord applies the S-box to each byte, and the round constant $\mathrm{Rcon}_j$ is the word whose first byte is $x^{j-1}$ in $\mathrm{GF}(2^8)$ and whose other bytes are 0. The ten constants are $\mathtt{0x01}$, $\mathtt{0x02}$, $\mathtt{0x04}$, $\mathtt{0x08}$, $\mathtt{0x10}$, $\mathtt{0x20}$, $\mathtt{0x40}$, $\mathtt{0x80}$, $\mathtt{0x1b}$ and $\mathtt{0x36}$; the last two have been reduced modulo $m(x)$. The constants make every step of the schedule a different function. Without them, a key whose bytes are all equal would give round keys whose bytes are equal within each word, so symmetry between the columns of the state would survive every round, and identical rounds are what slide attacks exploit. Round key $r$ is the four words $w_{4r}$ to $w_{4r+3}$.

**The first round key, by hand.** With the example key, the steps for $w_4$ to $w_7$ are:

| Step | Word |
|---|---|
| $w_3$ | `09 cf 4f 3c` |
| RotWord | `cf 4f 3c 09` |
| SubWord | `8a 84 eb 01` |
| XOR Rcon `01 00 00 00` | `8b 84 eb 01` |
| XOR $w_0$ = `2b 7e 15 16`, giving $w_4$ | `a0 fa fe 17` |
| $w_5 = w_1 \oplus w_4$ = `28 ae d2 a6` XOR `a0 fa fe 17` | `88 54 2c b1` |
| $w_6 = w_2 \oplus w_5$ = `ab f7 15 88` XOR `88 54 2c b1` | `23 a3 39 39` |
| $w_7 = w_3 \oplus w_6$ = `09 cf 4f 3c` XOR `23 a3 39 39` | `2a 6c 76 05` |

The first SubWord byte, for instance, is $S(\mathtt{0xcf}) = \mathtt{0x8a}$, and $\mathtt{0x8a} \oplus \mathtt{0x01} = \mathtt{0x8b}$. The word $w_4$ is the `a0 fa fe 17` that the worked round XORed into column 0.

![The first step of the AES-128 key schedule. Four boxes hold the key words w0 to w3. From w3 an arrow goes through RotWord, SubWord and an XOR with the round constant, and the result is XORed with w0 to give w4. Then w5 is w1 XOR w4, w6 is w2 XOR w5 and w7 is w3 XOR w6. Each box shows the word's bytes from the table above.](figures/key-schedule.svg)

*Figure 4. How w4 to w7, round key 1, come from the key. Only the first word of each round key passes through the S-box.*

**The schedule runs backwards.** Each step can be undone: from $w_i$ and $w_{i-1}$,

$$
w_{i-4} = w_i \oplus t_i,
$$

and $t_i$ depends only on $w_{i-1}$. Starting from the four words of round key 10, $w_{40}$ to $w_{43}$, the earlier words come out one at a time, down to $w_0$ to $w_3$, which is the key. This matters for attacks. The last round has no MixColumns, so each ciphertext byte depends on one byte of round key 10 and one state byte, and many side-channel and fault attacks therefore recover round key 10. Because the AES-128 schedule is invertible, round key 10 gives the master key at once, as does any other complete round key. The [fault attack on AES](/differential-fault-analysis-on-aes) uses exactly this.

In hardware, the schedule is either computed once and stored, 176 bytes for AES-128, or computed on the fly, one round key per round, next to the datapath. On-the-fly expansion saves the storage but forces decryption, which needs round key 10 first, either to run the schedule forward once per key or to store round key 10 as a separate decryption key.

> [!DEEPER] Going deeper
> AES-192 and AES-256 run the same recurrence with $N_k = 6$ and $N_k = 8$ words, using $w_{i-N_k}$ in place of $w_{i-4}$ and applying RotWord, SubWord and Rcon when $i$ is a multiple of $N_k$. AES-256 adds a plain SubWord (without RotWord or Rcon) when $i \bmod 8 = 4$. The schedule state is then 6 or 8 words, so a single 4-word round key is not enough to run it backwards: an attacker needs 192 or 256 consecutive bits of expanded key, for example two consecutive round keys of AES-256. The problem at the end of this chapter works through the consequence.

<Quiz id="q3" />

## A reference AES in Python {#reference}

The later chapters need an AES that can print every intermediate value, so this chapter builds one. It follows FIPS 197 line by line, works for all three key lengths, and checks itself against the standard's vectors. Its core is the encryption loop:

```python id="aes-encrypt"
def encrypt(block, key, trace=None):
    rk = expand_key(key)
    nr = len(rk) - 1
    s = add_round_key(list(block), rk[0])
    for r in range(1, nr + 1):
        steps = [s]
        s = sub_bytes(s)
        steps.append(s)
        s = shift_rows(s)
        steps.append(s)
        if r < nr:                 # the last round has no MixColumns
            s = mix_columns(s)
            steps.append(s)
        s = add_round_key(s, rk[r])
        if trace is not None:
            trace.append(steps + [rk[r]])
    return bytes(s)
```

<details><summary>Full program</summary>

```python title="aes_ref.py"
"""AES (FIPS 197) in pure Python, written to be read: slow and table-based, so not constant time.

The state is a list of 16 bytes in FIPS 197 order: byte i sits in row i % 4 and column i // 4.
"""


def xtime(b):                      # multiply by x in GF(2^8), reduce by x^8 + x^4 + x^3 + x + 1
    b <<= 1
    return b ^ 0x11B if b & 0x100 else b


def gmul(a, b):                    # shift-and-add multiplication in GF(2^8)
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def inverse(a):                    # a^254 is the inverse of a; 0 maps to 0
    r = 1
    for _ in range(254):
        r = gmul(r, a)
    return r


def rotl8(v, s):
    return ((v << s) | (v >> (8 - s))) & 0xFF


def affine(b):                     # FIPS 197 affine map, written with rotations
    return b ^ rotl8(b, 1) ^ rotl8(b, 2) ^ rotl8(b, 3) ^ rotl8(b, 4) ^ 0x63


SBOX = [affine(inverse(x)) for x in range(256)]
INV_SBOX = [SBOX.index(y) for y in range(256)]
RCON = [1]
for _ in range(9):
    RCON.append(xtime(RCON[-1]))


def sub_bytes(s):
    return [SBOX[b] for b in s]


def shift_rows(s):                 # row r moves left by r: new[r][c] = old[r][c + r]
    return [s[r + 4 * ((c + r) % 4)] for c in range(4) for r in range(4)]


def mix_column(a, m=(2, 3, 1, 1)):  # one column times the circulant matrix whose first row is m
    return [gmul(a[0], m[(0 - r) % 4]) ^ gmul(a[1], m[(1 - r) % 4])
            ^ gmul(a[2], m[(2 - r) % 4]) ^ gmul(a[3], m[(3 - r) % 4]) for r in range(4)]


def mix_columns(s, m=(2, 3, 1, 1)):
    return [b for c in range(4) for b in mix_column(s[4 * c:4 * c + 4], m)]


def add_round_key(s, k):
    return [a ^ b for a, b in zip(s, k)]


def expand_key(key):               # 16, 24 or 32 key bytes -> Nr + 1 round keys of 16 bytes
    nk = len(key) // 4
    nr = nk + 6
    w = [list(key[4 * i:4 * i + 4]) for i in range(nk)]
    for i in range(nk, 4 * (nr + 1)):
        t = w[i - 1]
        if i % nk == 0:            # RotWord, SubWord, then the round constant
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= RCON[i // nk - 1]
        elif nk > 6 and i % nk == 4:
            t = [SBOX[b] for b in t]
        w.append([a ^ b for a, b in zip(w[i - nk], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(nr + 1)]


def encrypt(block, key, trace=None):
    rk = expand_key(key)
    nr = len(rk) - 1
    s = add_round_key(list(block), rk[0])
    for r in range(1, nr + 1):
        steps = [s]
        s = sub_bytes(s)
        steps.append(s)
        s = shift_rows(s)
        steps.append(s)
        if r < nr:                 # the last round has no MixColumns
            s = mix_columns(s)
            steps.append(s)
        s = add_round_key(s, rk[r])
        if trace is not None:
            trace.append(steps + [rk[r]])
    return bytes(s)


def decrypt(block, key):
    rk = expand_key(key)
    nr = len(rk) - 1
    s = add_round_key(list(block), rk[nr])
    for r in range(nr - 1, -1, -1):
        s = [s[r_ + 4 * ((c - r_) % 4)] for c in range(4) for r_ in range(4)]   # InvShiftRows
        s = [INV_SBOX[b] for b in s]
        s = add_round_key(s, rk[r])
        if r > 0:
            s = mix_columns(s, (14, 11, 13, 9))                                  # InvMixColumns
    return bytes(s)


def key_from_last_round_key(k10):  # AES-128: run the schedule backwards from round key 10
    w = [None] * 44
    for j in range(4):
        w[40 + j] = list(k10[4 * j:4 * j + 4])
    for i in range(43, 3, -1):     # w[i] = w[i-4] ^ t(w[i-1]), so w[i-4] = w[i] ^ t(w[i-1])
        t = w[i - 1]
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= RCON[i // 4 - 1]
        w[i - 4] = [a ^ b for a, b in zip(w[i], t)]
    return bytes(sum(w[0:4], []))


def hexs(b):
    return " ".join(f"{x:02x}" for x in b)
```

```python title="aes_demo.py"
# Runs aes_ref.py on the FIPS 197 examples: the round states of Appendix B, the three
# vectors of Appendix C (encrypt and decrypt), and the key schedule run backwards.
from aes_ref import encrypt, decrypt, expand_key, key_from_last_round_key, hexs

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
pt = bytes.fromhex("3243f6a8885a308d313198a2e0370734")
trace = []
ct = encrypt(pt, key, trace)
names = ["round 1 start", "after SubBytes", "after ShiftRows", "after MixColumns", "round key 1"]
for name, s in zip(names, trace[0]):
    print(f"{name:16} {hexs(s)}")
print(f"{'round 2 start':16} {hexs(trace[1][0])}")
print(f"{'output':16} {hexs(ct)}")

vectors = [("000102030405060708090a0b0c0d0e0f", "69c4e0d86a7b0430d8cdb78070b4c55a"),
           ("000102030405060708090a0b0c0d0e0f1011121314151617", "dda97ca4864cdfe06eaf70a0ec0d7191"),
           ("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
            "8ea2b7ca516745bfeafc49904b496089")]
p = bytes.fromhex("00112233445566778899aabbccddeeff")
for k, c in vectors:
    k, c = bytes.fromhex(k), bytes.fromhex(c)
    ok = encrypt(p, k) == c and decrypt(c, k) == p
    print(f"AES-{8 * len(k)}: {len(expand_key(k)) - 1} rounds, Appendix C {'ok' if ok else 'FAILED'}")

k10 = expand_key(key)[10]
print(f"{'round key 10':16} {hexs(k10)}")
print(f"{'key from it':16} {hexs(key_from_last_round_key(k10))}")
```

</details>

The S-box is built from its definition, as inverse plus affine map, and the round constants by repeated xtime, so nothing is copied from the standard's tables. Run on the FIPS 197 example, the program prints the state in byte order (column 0 first) at each step of round 1, the ciphertext, the three example vectors of the standard for AES-128, AES-192 and AES-256, and the key recovered from round key 10:

```text id="aes-demo-out" output-of="aes_demo"
round 1 start    19 3d e3 be a0 f4 e2 2b 9a c6 8d 2a e9 f8 48 08
after SubBytes   d4 27 11 ae e0 bf 98 f1 b8 b4 5d e5 1e 41 52 30
after ShiftRows  d4 bf 5d 30 e0 b4 52 ae b8 41 11 f1 1e 27 98 e5
after MixColumns 04 66 81 e5 e0 cb 19 9a 48 f8 d3 7a 28 06 26 4c
round key 1      a0 fa fe 17 88 54 2c b1 23 a3 39 39 2a 6c 76 05
round 2 start    a4 9c 7f f2 68 9f 35 2b 6b 5b ea 43 02 6a 50 49
output           39 25 84 1d 02 dc 09 fb dc 11 85 97 19 6a 0b 32
AES-128: 10 rounds, Appendix C ok
AES-192: 12 rounds, Appendix C ok
AES-256: 14 rounds, Appendix C ok
round key 10     d0 14 f9 a8 c9 ee 25 89 e1 3f 0c c8 b6 63 0c a6
key from it      2b 7e 15 16 28 ae d2 a6 ab f7 15 88 09 cf 4f 3c
```

Every line agrees with the standard: the first four bytes of each state line are the column traced by hand, the output is the ciphertext of the standard's example, and running the schedule backwards from round key 10 returns the key. This implementation looks up a table with secret indices, so it is for teaching and testing only; the rest of the chapter is about what such lookups reveal.

## The first-round intermediate {#first-round}

Almost every side-channel attack on AES targets the same value. Write $p_i$ for byte $i$ of the plaintext, $k_i$ for byte $i$ of the key (which is round key 0), and

$$
v_i = S(p_i \oplus k_i)
$$

for the output of the first SubBytes at position $i$. Each $v_i$ depends on the known plaintext byte and on one key byte only. An attacker who can test a guess for $k_i$ against some observation of $v_i$ attacks the key one byte at a time, with 256 guesses per byte and $16 \times 256 = 4096$ guesses for the whole AES-128 key, instead of $2^{128}$ guesses for the key at once, as [the essentials chapter](/crypto-essentials-for-hardware-security#kerckhoffs) counted. Every one of the observations below compares a prediction for each guess with what the device showed.

- **Power and electromagnetic analysis** predict the power drawn when $v_i$ is computed or stored, for instance from its Hamming weight $\mathrm{HW}(v_i)$, the number of 1 bits ([why power leaks](/why-power-leaks), [correlation power analysis](/correlation-power-analysis)).
- **Cache attacks** observe the memory address of a table lookup whose index is $p_i \oplus k_i$ (the T-tables of the next section).
- **Fault attacks** usually work at the other end of the cipher: a fault injected in one of the last rounds spreads to a few ciphertext bytes, and comparing correct and faulty ciphertexts tests guesses for bytes of round key 10, with the same one-byte-at-a-time guessing described below.

In the worked example, $p_0 = \mathtt{0x32}$ and $k_0 = \mathtt{0x2b}$, so $p_0 \oplus k_0 = \mathtt{0x19}$ and $v_0 = S(\mathtt{0x19}) = \mathtt{0xd4}$, with $\mathrm{HW}(\mathtt{0xd4}) = 4$.

![The first-round intermediate for byte 0. The plaintext byte p0 = 0x32 and the key byte k0 = 0x2b enter an XOR, giving the index x = 0x19, and the index enters the S-box, giving v0 = 0xd4 as output. Three observation points are marked: the table address 4x when x indexes a table, the power drawn by v0, which depends on HW(v0) = 4, and, for faults, the round that is disturbed.](figures/first-round.svg)

*Figure 5. The first-round intermediate. One key byte, one known plaintext byte, and the places where an implementation can reveal it.*

**Why the attacker looks after the S-box.** The XOR before the S-box also depends on one key byte, but it is a poor target for power analysis. A wrong guess $k_i \oplus \delta$ predicts $p_i \oplus k_i \oplus \delta$, which differs from the true value by the fixed pattern $\delta$, so its predicted Hamming weights stay close to the true ones. Over all 256 inputs, the Hamming weights of $x$ and $x \oplus \mathtt{0x01}$ have correlation 0.75, and those of $x$ and $x \oplus \mathtt{0xff}$ have correlation $-1$, so the guess with every bit flipped predicts the same leakage with the sign reversed, and an attack that ranks guesses by the magnitude of the correlation cannot tell it from the right one. After the S-box the picture changes. For the key byte $\mathtt{0x2b}$, the Hamming weights predicted by the 255 wrong guesses have correlations of magnitude at most 0.23 with the true ones, and the correct guess stands out. The nonlinearity that protects AES against cryptanalysis is what makes its first-round intermediate such a good target.

The same reasoning applies at the end of the cipher. The last round has no MixColumns, so after ShiftRows each ciphertext byte $c_j$ satisfies $c_j = S(u) \oplus k^{(10)}_j$ for one state byte $u$ at the input of the last round. An attacker who knows $c_j$ can guess one byte of round key 10 and compute $u = S^{-1}(c_j \oplus k^{(10)}_j)$. A hardware core that keeps the state in one register leaks the number of bits that flip when the ciphertext overwrites the last-round input, and these guesses predict those flips. The invertible key schedule then turns round key 10 into the key.

<Quiz id="q4" />

## T-tables: one round in 16 lookups {#ttables}

On 32-bit and 64-bit processors, the fastest table-based AES merges SubBytes, ShiftRows and MixColumns of a round into four lookups per column. Daemen and Rijmen describe this implementation in their book on the design of the cipher, and widely used libraries such as OpenSSL implemented AES this way for many years.

Write the state at the start of a round as bytes $a_{r,c}$. After SubBytes and ShiftRows, column $j$ holds $S(a_{0,j})$, $S(a_{1,j+1})$, $S(a_{2,j+2})$ and $S(a_{3,j+3})$, with column indices modulo 4. MixColumns multiplies each of these bytes by one column of the matrix, so define four tables of 256 words of 4 bytes:

$$
\begin{aligned}
T_0[x] &= (2 \cdot S(x),\ S(x),\ S(x),\ 3 \cdot S(x)), \\
T_1[x] &= (3 \cdot S(x),\ 2 \cdot S(x),\ S(x),\ S(x)),
\end{aligned}
$$

and $T_2$, $T_3$ likewise, each the previous table rotated by one byte. Output column $j$ of round $r$ is then four lookups and four XORs:

$$
\begin{aligned}
e_j = {} & T_0[a_{0,j}] \oplus T_1[a_{1,j+1}] \oplus T_2[a_{2,j+2}] \\
& \oplus T_3[a_{3,j+3}] \oplus w_{4r+j}.
\end{aligned}
$$

A round costs 16 lookups and 16 XORs of 32-bit words. Each table has $256 \times 4 = 1024$ bytes, 1 KiB, and the four tables take 4 KiB. The last round has no MixColumns, so it uses the plain S-box, either a 256-byte table or a fifth 1 KiB table. For the example, $S(\mathtt{0x19}) = \mathtt{0xd4}$, $2 \cdot \mathtt{0xd4} = \mathtt{0xb3}$ and $3 \cdot \mathtt{0xd4} = \mathtt{0x67}$, so $T_0[\mathtt{0x19}]$ holds the bytes `b3 d4 d4 67`.

**Where the leak comes from.** In round 1 the index into $T_0$ for byte 0 is $a_{0,0} = p_0 \oplus k_0$, and the same holds for all 16 bytes: every first-round index is a plaintext byte XOR a key byte. A table stored in memory is spread over [cache lines](/caches-for-attackers#geometry). With 64-byte lines and a table that starts at a line boundary, entry $x$ sits at byte offset $4x$, in line $\lfloor 4x/64 \rfloor = \lfloor x/16 \rfloor$, so the line number is the upper 4 bits of the index. An attacker who learns which line of $T_0$ was touched learns the upper 4 bits of $p_0 \oplus k_0$, and since $p_0$ is known, the upper 4 bits of $k_0$. Doing this for all 16 bytes gives 64 of the 128 key bits.

![T-table T0 as 16 cache lines of 64 bytes, numbered 0 to 15, each holding 16 entries of 4 bytes. Line 1 holds entries 0x10 to 0x1f and is highlighted. Beside it: p0 = 0x32 XOR k0 = 0x2b gives the index 0x19 at byte offset 100; its upper 4 bits, 1, select the line, and its lower 4 bits, 9, select the entry within the line. The attacker sees only the line, so k0 is narrowed to the range 0x20 to 0x2f, 16 values.](figures/ttable-lines.svg)

*Figure 6. The first-round lookup into T0 for byte 0. The cache line touched reveals the upper half of the index.*

The program builds the tables from the S-box, computes round 1 of the example with T-tables, and works out the leak for byte 0 and for three line sizes:

```python title="ttable.py"
from aes_ref import SBOX, gmul, expand_key, add_round_key

T0 = [gmul(s, 2) << 24 | s << 16 | s << 8 | gmul(s, 3) for s in SBOX]   # rows 0..3 of one column
ror = lambda w, n: (w >> n | w << (32 - n)) & 0xFFFFFFFF
T = [[ror(w, 8 * i) for w in T0] for i in range(4)]                    # T1, T2, T3 are rotations
print(f"T0[19] = {T0[0x19]:08x}, one table = {256 * 4} bytes")

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
pt = bytes.fromhex("3243f6a8885a308d313198a2e0370734")
rk = expand_key(key)
a = add_round_key(list(pt), rk[0])                                       # round 1 start, a[r + 4c]
cols = []
for c in range(4):                                                       # four lookups per column
    w = T[0][a[4 * c]] ^ T[1][a[1 + 4 * ((c + 1) % 4)]] \
        ^ T[2][a[2 + 4 * ((c + 2) % 4)]] ^ T[3][a[3 + 4 * ((c + 3) % 4)]]
    cols.append(w ^ int.from_bytes(bytes(rk[1][4 * c:4 * c + 4]), "big"))
print("round 1 by T-tables:", " ".join(f"{w:08x}" for w in cols))

line = lambda x: 4 * x // 64                                              # 64-byte lines, table at a line start
p, k = 0x32, 0x2B
print(f"p = {p:02x}, k = {k:02x}: index {p ^ k:02x}, byte offset {4 * (p ^ k)}, line {line(p ^ k)}")
cands = [g for g in range(256) if line(p ^ g) == line(p ^ k)]
print(f"key bytes that touch the same line: {cands[0]:02x}..{cands[-1]:02x} ({len(cands)} values)")
for B in (32, 64, 128):
    lines = 256 * 4 // B
    print(f"{B:3}-byte lines: {B // 4:2} entries per line, {lines:2} lines, {lines.bit_length() - 1} key bits per byte")
```

```text output-of="ttable"
T0[19] = b3d4d467, one table = 1024 bytes
round 1 by T-tables: a49c7ff2 689f352b 6b5bea43 026a5049
p = 32, k = 2b: index 19, byte offset 100, line 1
key bytes that touch the same line: 20..2f (16 values)
 32-byte lines:  8 entries per line, 32 lines, 5 key bits per byte
 64-byte lines: 16 entries per line, 16 lines, 4 key bits per byte
128-byte lines: 32 entries per line,  8 lines, 3 key bits per byte
```

The four columns equal the state at the start of round 2 printed by the reference implementation, so the tables compute the same round. The leak per key byte is $\log_2$ of the number of lines a table spans, $\log_2(1024/B)$ for lines of $B$ bytes: 5 bits for 32-byte lines, 4 bits for 64-byte lines and 3 bits for 128-byte lines. Longer lines leak fewer bits, and a table that spans more than one line always leaks some.

Bernstein showed in 2005 that the total running time of a table-based AES, measured over many encryptions, reveals the key. Osvik, Shamir and Tromer then turned the cache-line argument above into practical attacks (CT-RSA 2006). Their first-round attack determines the top 4 bits of every key byte, half of the key, and a second-round attack recovers the rest from lookups whose index mixes several key bytes. Against Linux disk encryption they reported recovering the full key after 800 writes to the encrypted partition, taking 65 ms of measurements. The [cache attack classes](/cache-attack-classes) chapter works through these attacks and their measurements.

> [!DEEPER] Going deeper
> A table that does not start at a line boundary straddles 17 lines, and the line boundaries cut the index at a fixed offset, so the attacker still learns about 4 bits per byte once the offset is known. Shrinking the table helps less than it seems: a 256-byte S-box table spans four 64-byte lines and still leaks 2 bits per key byte. Loading every line of the table before each encryption hides which line was used from an attacker who probes after the encryption, but an attacker who can interrupt the encryption or time it from outside defeats it. The fixes that work remove secret-dependent addresses altogether, which is the subject of the next section.

<Quiz id="q5" />

<Quiz id="q6" />

## Constant-time AES: bitslicing {#bitsliced}

An implementation is **constant time**, a term from [timing as a signal](/timing-as-a-signal-and-cycle-counters#root), when its control flow, the addresses it accesses and the operands of any instruction whose latency depends on its data (division on many processors, for example) do not depend on secret data. Then caches, branch predictors and execution time carry no information about the key. Table-based AES fails this test by construction. The S-box has to be computed without a table, and the way to do that fast in software is **bitslicing**, which Biham introduced for DES in 1997.

**The idea.** Write each byte as 8 separate bits and compute the S-box as a Boolean circuit of AND, XOR and NOT gates. One logic gate on single bits is slow, but a processor computes AND or XOR on whole registers. Store the bytes transposed: register $j$ holds bit $j$ of every byte, and byte number $n$ always sits in bit position $n$ of each register. One bit position, which carries one whole byte spread over 8 registers, is called a lane. A gate that ANDs bit 1 and bit 2 of a byte then becomes one AND instruction on register 1 and register 2, and it computes that gate for every lane at once. With 64-bit registers, each instruction evaluates one gate in 64 S-boxes at once, and the instruction sequence is the same whatever the data, so it is constant time by construction.

The circuit has to come from the definition of the S-box. The inverse is $x^{254}$, since $x^{255} = 1$ for every nonzero $x$, and $x^{254}$ can be reached with 7 squarings and 6 multiplications through $x^3, x^7, x^{15}, x^{31}, x^{63}, x^{127}$ and $x^{254}$. A multiplication of two bitsliced bytes needs one AND for each of the 64 pairs of bits and XORs to add and reduce them. Squaring is linear in $\mathrm{GF}(2^8)$ and needs XORs only. The affine map is XORs, plus NOTs for the four 1 bits of $\mathtt{0x63}$. The program below evaluates this circuit with one lane for every possible byte, so it computes the entire S-box at once, and counts the logic gates:

```python id="bitslice-core"
def mul(a, b):                             # 64 ANDs for the partial products, XORs to add them
    c = [None] * 15
    for i in range(8):
        for j in range(8):
            add(c, i + j, AND(a[i], b[j]))
    return reduce(c)

def square(a):                             # linear in GF(2^8): bit i moves to 2i, no AND at all
    c = [None] * 15
    for i in range(8):
        c[2 * i] = a[i]
    return reduce(c)

r = X
for _ in range(6):                         # x^3, x^7, x^15, x^31, x^63, x^127
    r = mul(square(r), X)
inv = square(r)                            # x^254 = x^-1 (and 0 -> 0)
```

<details><summary>Full program</summary>

```python title="bitslice.py"
from aes_ref import SBOX

LANES = 256                                # one lane per byte value: lane x carries the byte x
ONES = (1 << LANES) - 1
X = [sum((x >> j & 1) << x for x in range(LANES)) for j in range(8)]   # slice j = bit j of every lane
count = {"AND": 0, "XOR": 0, "NOT": 0}

def AND(a, b): count["AND"] += 1; return a & b
def XOR(a, b): count["XOR"] += 1; return a ^ b
def NOT(a): count["NOT"] += 1; return a ^ ONES

def add(c, k, t):                          # c[k] ^= t, counting a gate only when c[k] is not empty
    c[k] = t if c[k] is None else XOR(c[k], t)

def reduce(c):                             # x^8 = x^4 + x^3 + x + 1, from the top coefficient down
    for k in range(14, 7, -1):
        if c[k] is not None:
            for d in (4, 3, 1, 0):
                add(c, k - 8 + d, c[k])
    return [0 if v is None else v for v in c[:8]]

def mul(a, b):                             # 64 ANDs for the partial products, XORs to add them
    c = [None] * 15
    for i in range(8):
        for j in range(8):
            add(c, i + j, AND(a[i], b[j]))
    return reduce(c)

def square(a):                             # linear in GF(2^8): bit i moves to 2i, no AND at all
    c = [None] * 15
    for i in range(8):
        c[2 * i] = a[i]
    return reduce(c)

r = X
for _ in range(6):                         # x^3, x^7, x^15, x^31, x^63, x^127
    r = mul(square(r), X)
inv = square(r)                            # x^254 = x^-1 (and 0 -> 0)
out = [XOR(XOR(XOR(XOR(inv[i], inv[(i + 4) % 8]), inv[(i + 5) % 8]), inv[(i + 6) % 8]),
           inv[(i + 7) % 8]) for i in range(8)]
out = [NOT(v) if 0x63 >> i & 1 else v for i, v in enumerate(out)]        # add the constant 0x63
got = [sum((out[j] >> x & 1) << j for j in range(8)) for x in range(LANES)]
print(f"{LANES} S-box outputs at once with {count['AND']} AND, {count['XOR']} XOR, {count['NOT']} NOT")
print("equal to the table for every input:", got == SBOX)
```

</details>

```text output-of="bitslice"
256 S-box outputs at once with 384 AND, 599 XOR, 4 NOT
equal to the table for every input: True
```

The circuit uses $6 \times 64 = 384$ AND gates and 987 logic gates in all, and it agrees with the table on all 256 inputs. It is correct but large. Hardware designers found far smaller circuits by computing the inverse in a tower of smaller fields, $\mathrm{GF}(2^8)$ built as a quadratic extension of $\mathrm{GF}(2^4)$: Canright's compact S-box (CHES 2005) needs 120 logic gates, and an improvement by Boyar and Peralta needs 117, of which 82 are XORs and 35 are ANDs or ORs, about an eighth of the direct circuit.

**Käsper and Schwabe (CHES 2009).** Emilia Käsper and Peter Schwabe showed that a bitsliced AES can be faster than table-based AES on ordinary processors. Their threat model is the cache-timing attacker of Bernstein and of Osvik, Shamir and Tromer, who shares the machine with the victim; their goal was AES in counter mode with no secret-dependent addresses at all.

- **Layout.** The Intel Core 2 has 16 XMM registers of 128 bits. They encrypt 8 blocks at once, which fills 8 registers: register $i$ holds bit $i$ of all $8 \times 16 = 128$ state bytes. Counter mode supplies 8 independent blocks, since its input blocks are known counters.
- **The round.** Each logic gate of the Canright and Boyar-Peralta S-box became one instruction. With the register copies the two-operand instructions need, SubBytes takes 163 instructions: 128 logic instructions and 35 moves. They ordered the bits so that ShiftRows is one byte shuffle per register, 8 instructions, and MixColumns is 43 instructions of rotations and XORs. A whole round, with 8 XORs for AddRoundKey, takes 222 instructions for 8 blocks, or $222/128 \approx 1.73$ instructions per byte.
- **Results.** They reported 7.59 cycles per byte on a Core 2 Q9550, against 10.60 cycles per byte for the table-based code of Bernstein and Schwabe on the same machine, and 6.92 cycles per byte on a Core i7 920 (both for 4096-byte packets).
- **Cost.** The speed needs 8 independent blocks. For 40-byte packets the bitsliced code took 28.71 cycles per byte against 19.34 for tables, and a sequential mode such as CBC encryption cannot fill the 8 lanes from one message.

Bitslicing removes the cache and timing channels, but the power drawn still depends on the data: every register holds secret bits, and their Hamming weights leak exactly as before. Against power analysis a bitsliced AES still needs [masking](/masking-in-software).

<Quiz id="q7" />

## AES in hardware and in the instruction set {#hardware}

A hardware AES computes the S-box in logic or in a small ROM next to the datapath, so there is no cache and no memory address that depends on the key. The main design choice is the width of the datapath.

- A **round-based** core holds the 128-bit state in a register and has 16 S-boxes for the state and 4 for the key schedule. It completes one round per cycle, so an AES-128 block takes about 10 cycles plus the initial key addition.
- A **serialized** core processes one byte at a time through a single S-box and takes hundreds of cycles per block, in a fraction of the area.

Area is measured in **gate equivalents** (GE): the area of the design divided by the area of a two-input NAND gate in the same cell library. At EUROCRYPT 2011, Moradi, Poschmann, Ling, Paar and Wang reported what was then the smallest AES-128 encryption core: 2400 GE in a 0.18 µm library, 226 cycles per block, with an 8-bit datapath. In their area breakdown the state and key registers take 843 and 835 GE and the single S-box only 233 GE, so in a small core the storage takes far more area than the S-box. At 100 kHz, a typical clock for a passive RFID tag, 226 cycles per 128-bit block gives about 57 kbit/s. The same paper reports a version protected by a threshold implementation, a hardware form of masking, at 11031 GE and 266 cycles, about 4.6 times the area ([masking in hardware](/masking-in-hardware) explains it).

A hardware AES has no cache channel, but its power still leaks. A round-based core overwrites the state register once per cycle, and the Hamming distance between consecutive values of that register, for example between the input of the last round and the ciphertext that overwrites it, is the classic target of power analysis against such cores.

Processors now offer AES as instructions: AES-NI on x86, the AESE, AESD and AESMC instructions on Arm, and the scalar cryptography extensions [Zkne and Zknd](/crypto-instructions-and-accelerators#rv64-aes) on RISC-V. One instruction performs a round, or part of one, on data in registers, and is designed to run with latency that does not depend on the data. They are faster than table lookups and have no table whose addresses could leak, so they are the usual choice wherever they exist. The [crypto instructions and accelerators](/crypto-instructions-and-accelerators) chapter covers them, and [cipher modes for memory and storage](/cipher-modes-for-memory-and-storage) turns the block cipher of this chapter into the CTR, XTS and GCM modes that memory encryption uses.

## Problem: one round key of AES-256 {#aes256-problem}

A fault attack on an AES-256 implementation recovers the complete last round key, 16 bytes, and nothing else. Can the attacker now run the key schedule backwards to the 32-byte key, as for AES-128? If not, how much work remains, and what more would the attacker need?

> [!SOLUTION] Show solution
>
> 1. The AES-256 schedule works on words with $N_k = 8$: $w_i = w_{i-8} \oplus t_i$, where $t_i$ depends on $w_{i-1}$. Going backwards, $w_{i-8} = w_i \oplus t_i$ needs $w_i$ and $w_{i-1}$, and every step back needs 8 consecutive known words, 256 bits.
> 2. The last round key is $w_{56}$ to $w_{59}$, only 4 words. Three steps back work, since $w_{51}$, $w_{50}$ and $w_{49}$ need only words of the round key. The next step, $w_{48} = w_{56} \oplus t_{56}$, needs $w_{55}$, which is unknown, and so does every step after it.
> 3. Any 8 consecutive words determine the whole schedule. The 4 unknown words $w_{52}$ to $w_{55}$ hold
>
>    $$
>    4 \times 32 = 128
>    $$
>
>    unknown bits, and every value of them is consistent with the known round key. Exhaustive search therefore costs $2^{128}$ trials, the same as a brute-force attack on AES-128.
> 4. The attacker must therefore attack a second, neighbouring round: recover round key 13 ($w_{52}$ to $w_{55}$), for instance by peeling off the last round with the known round key 14 and repeating the attack one round earlier. With two consecutive round keys, 8 words, the schedule runs backwards to $w_0$ to $w_7$, the key.

## Sources {#sources}

- NIST, FIPS 197, *Advanced Encryption Standard (AES)*, 2001, updated 2023: the cipher, the worked example and the example vectors.
- Daemen and Rijmen, *The Design of Rijndael*, Springer, 2002.
- Paar and Pelzl, *Understanding Cryptography*, Springer, 2010, the AES chapter.
- Bernstein, "Cache-timing attacks on AES", 2005.
- Osvik, Shamir and Tromer, "Cache Attacks and Countermeasures: the Case of AES", CT-RSA 2006.
- Biham, "A Fast New DES Implementation in Software", FSE 1997.
- Canright, "A Very Compact S-Box for AES", CHES 2005.
- Käsper and Schwabe, "Faster and Timing-Attack Resistant AES-GCM", CHES 2009.
- Moradi, Poschmann, Ling, Paar and Wang, "Pushing the Limits: A Very Compact and a Threshold Implementation of AES", EUROCRYPT 2011.
