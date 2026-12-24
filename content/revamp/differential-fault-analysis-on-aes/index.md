---
title: "Differential Fault Analysis on AES: From One Faulty Ciphertext to the Key"
slug: "differential-fault-analysis-on-aes"
date: "2026-12-24"
updated: "2026-12-24"
description: "Differential fault analysis compares a correct ciphertext with one computed under a fault and keeps only the key guesses that explain the difference. This chapter follows a single corrupted byte through the last rounds of AES, filters the last round key down to one value, recovers the AES-128 key, and shows which countermeasures stop the attack and what they cost."
tags: [hardware-security, fault-injection, differential-fault-analysis, aes, piret-quisquater, countermeasures]
series: "hardware-security"
series_order: 124
teaches: [hws-dfa-principle, hws-piret-quisquater-dfa, hws-dfa-countermeasures]
mentions: [hws-aes-key-schedule, hws-fault-model-parameters]
prerequisites: [fault-models]
merged_from: []
---

AES has no known weakness that lets an attacker find the key from plaintexts and ciphertexts meaningfully faster than trying keys. A chip that runs AES can still give its key away if it makes a mistake. In 1996 Boneh, DeMillo and Lipton showed that one wrong computation inside an RSA signature computed with the Chinese remainder theorem reveals a factor of the modulus, and [the next chapter](/fault-attacks-on-rsa-and-ecc#bellcore) works through their attack. Their method relied on the algebra of modular arithmetic, so it seemed limited to public-key schemes. Within weeks Biham and Shamir showed that block ciphers fall too, with a method they called **differential fault analysis** (DFA).

This chapter teaches DFA on AES. It uses the algorithm-level fault model that [the fault-models chapter](/fault-models#parameters) ended with: one byte of the AES state takes a wrong, unknown value at a chosen round. Every experiment runs the reference AES from [AES inside out](/aes-inside-out#reference) in Python, with the fault simulated by changing a byte of the state inside the program, on the FIPS 197 example key and plaintext.

**Prerequisites:** [fault models](/fault-models), and from [AES inside out](/aes-inside-out) the [round structure](/aes-inside-out#rounds), [MixColumns](/aes-inside-out#mixcolumns) and [the key schedule](/aes-inside-out#key-schedule).

## The fault attacker and the idea of DFA {#principle}

**Threat model.** The attacker holds a device, such as a smart card or a secure element, that encrypts with a key it never releases. The attacker can choose or at least repeat the input and read every output. The attacker can also disturb the device while it computes, with a [clock or voltage glitch](/why-faults-happen-timing-violations#common-root), an electromagnetic pulse or a laser, as the [injection techniques chapter](/em-laser-and-other-injection-techniques#comparison) described. The attacker cannot read the key out of memory, and does not control the fault exactly: the fault model states what the attacker can count on, for example "one byte of the state, at the start of round 9, takes a random wrong value".

**The idea.** The attacker runs the same input twice, once undisturbed and once with a fault, and gets a correct ciphertext $C$ and a faulty ciphertext $C^*$. Both come from the same plaintext and the same key, so everything before the fault is identical in the two runs. The difference $C \oplus C^*$ is caused only by the fault and by the rounds that came after it. The attacker guesses the key bits that those last rounds use, undoes the rounds on both ciphertexts under each guess, and asks whether the difference that comes out agrees with the fault model. A wrong guess usually produces a difference that the fault could not have caused, and it is discarded. Each new pair of ciphertexts discards more guesses, until one remains. The name comes from differential cryptanalysis, which also follows XOR differences through a cipher. There the attacker chooses the input difference; here the fault puts the difference into the middle of the computation.

**A one-byte example.** The last round of AES ends with SubBytes, ShiftRows and AddRoundKey, so each ciphertext byte has the form $c = S(x) \oplus k$, where $x$ is a state byte, $S$ is the S-box and $k$ is a byte of the last round key. Suppose a fault flips bit 0 of $x$, so the faulty run computes $c^* = S(x \oplus 1) \oplus k$. For a guess $g$ of the key byte the attacker computes

$$
S^{-1}(c \oplus g) \oplus S^{-1}(c^* \oplus g)
$$

and keeps $g$ only if the result is 1, the known fault. For the right guess the two terms are $x$ and $x \oplus 1$, so the test always passes.

![Two rows, one for the correct run and one for the faulty run of the last S-box. In the correct row the byte x enters the S-box, the result is XORed with the key byte k and gives c. In the faulty row x XOR 1 enters, giving c star. Below, the attacker takes a guess g, XORs it into c and into c star, applies the inverse S-box to both and compares the XOR of the results with the fault, 1. Two boxes on the right list the result for the example: the first pair, c = 0x3b and c star = 0xf7, leaves the guesses 0x1c and 0xd0; the second pair, c = 0x68 and c star = 0xc4, leaves 0x7c and 0xd0; only 0xd0 is in both.](figures/dfa-idea.svg)

*Figure 1. The DFA test on one byte. A guess survives a pair if undoing the S-box under that guess reproduces the fault.*

The program runs the test with the secret byte `0xd0` on two inputs, `0x3c` and `0x9a`.

```python title="one_byte.py"
# The idea of DFA on one byte of the last round, c = S(x) ^ k, when a fault flips bit 0 of x.
from aes_ref import SBOX, INV_SBOX

K = 0xD0                       # the secret key byte; the attacker never sees it
E = 0x01                       # the fault model: bit 0 of the S-box input flips


def fits(c, cf):               # guesses k for which undoing S on both outputs gives difference E
    return [k for k in range(256) if INV_SBOX[c ^ k] ^ INV_SBOX[cf ^ k] == E]


alive = set(range(256))
for x in (0x3C, 0x9A):         # two inputs, each computed once correctly and once with the fault
    c, cf = SBOX[x] ^ K, SBOX[x ^ E] ^ K
    guesses = fits(c, cf)
    alive &= set(guesses)
    print(f"c = {c:02x}, faulty c = {cf:02x}: {len(guesses)} guesses fit:",
          " ".join(f"{k:02x}" for k in guesses))
print("left after both pairs:", " ".join(f"{k:02x}" for k in sorted(alive)))
```

```text id="one-byte-out"
c = 3b, faulty c = f7: 2 guesses fit: 1c d0
c = 68, faulty c = c4: 2 guesses fit: 7c d0
left after both pairs: d0
```

Each pair leaves two of the 256 guesses, and the two pairs together leave only the key byte. One pair can never leave fewer than two. If $g$ passes, so does $g \oplus c \oplus c^*$, because that guess swaps the two terms of the test: $c \oplus (g \oplus c \oplus c^*) = c^* \oplus g$. Guesses therefore come in pairs, and the AES S-box allows at most two such pairs for any input and output difference, so a real fault leaves 2 or 4 guesses for a byte; a pair that leaves none shows that the fault did not follow the model.

<Quiz id="q1" />

## Biham and Shamir's attack on DES {#des}

Biham and Shamir presented DFA at CRYPTO 1997 against DES, the block cipher standard of the time. They used the fault model of Boneh, DeMillo and Lipton, whose RSA attack is called the [Bellcore attack](/fault-attacks-on-rsa-and-ecc#bellcore) after the laboratory where they worked: a transient fault flips one bit of a register at a random moment, and the attacker knows neither where nor when. DES is a Feistel cipher with 16 rounds; each round passes the 32-bit right half through a function F, made of eight small S-boxes, and XORs the result into the left half. Biham and Shamir assumed the flipped bit sits in the right half of some round, which gives $16 \times 32 = 512$ possible positions.

The attacker encrypts one unknown plaintext twice, and if the two ciphertexts differ, assumes that exactly one run was hit. A fault in the right half of round 16 shows up as a single differing bit in the right half of the ciphertext, and the left half differs only in the outputs of the one or two S-boxes that bit feeds. The attacker guesses the 6 key bits of each such S-box in the last round and discards the guesses that cannot produce the observed output difference. On average about four 6-bit values survive per active S-box. Faults in rounds 14 and 15 are handled in the same way with one more guess, the position of the fault. Since one pair rarely leaves a single value, the attacker keeps a counter for every 6-bit guess of every S-box and adds one for each pair that allows it; the right value is counted most often.

Their program found the whole 48-bit last subkey from between 50 and 200 ciphertexts, with simulated random single faults in all rounds. The last subkey holds 48 of the 56 key bits, and the other 8 are found by trying all $2^8 = 256$ values. Faults confined to the last few rounds cut the need to about 10 ciphertexts, and faults at a chosen position to about 3. With the last subkey known, the last round can be peeled off and the same data attacked again, which breaks triple DES and DES with 16 independent subkeys. The method applies to almost any secret-key cipher, because it needs only a last round that the attacker can undo under a key guess.

## How a byte fault spreads through the last two rounds {#propagation}

AES rounds mix bytes much faster than DES rounds mix bits, and that is what makes the fault pattern useful. Recall that the state is a $4 \times 4$ array of bytes, numbered 0 to 15 column by column, so byte $i$ sits in row $i \bmod 4$ and column $\lfloor i/4 \rfloor$. Rounds 1 to 9 apply SubBytes, ShiftRows, MixColumns and AddRoundKey; round 10 leaves out MixColumns.

Follow a fault that changes byte 0 at the start of round 9, before its SubBytes.

1. SubBytes works byte by byte, so only byte 0 differs afterwards, by some unknown non-zero value $\delta$.
2. ShiftRows leaves row 0 in place, so the difference stays in byte 0, row 0 of column 0.
3. MixColumns multiplies column 0 by its matrix. The input difference is $(\delta, 0, 0, 0)$, so the output difference is $\delta$ times the first column of the matrix, $(2\delta, \delta, \delta, 3\delta)$, with multiplication in $\mathrm{GF}(2^8)$. All four bytes of column 0 now differ, and their differences are tied together by one unknown byte.
4. AddRoundKey XORs the same key into both runs and leaves the differences unchanged.
5. In round 10, SubBytes turns each of the four differences into a new unknown value, ShiftRows moves row $r$ of column 0 to column $(0 - r) \bmod 4$, and AddRoundKey again leaves the differences alone.

The ciphertexts therefore differ in exactly four bytes, at positions 0, 13, 10 and 7 (row 0 of column 0, row 1 of column 3, row 2 of column 2, row 3 of column 1). The other twelve bytes are equal. A fault that hits byte 5 instead, row 1 of column 1, is moved by ShiftRows into column 0 as well, where the matrix turns it into $(3\delta, 2\delta, \delta, \delta)$, so it changes the same four ciphertext bytes. Whatever byte the fault hits, the four changed positions identify which column of the last MixColumns it went through.

A fault one round earlier spreads further. A byte changed at the start of round 8 fills one column after round 8's MixColumns. Round 9's ShiftRows sends the four bytes of that column to four different columns, one byte each, and round 9's MixColumns fills every column. All 16 ciphertext bytes then differ, but each column of the round-10 input still carries the pattern of a single byte passed through MixColumns.

![Two rows of 4 by 4 byte grids. Top row, a fault at the start of round 9: one shaded byte in the first grid; after SubBytes and ShiftRows still one byte, labelled delta; after MixColumns the first column is shaded and labelled 2 delta, delta, delta, 3 delta; after round 10 four shaded bytes on a diagonal, positions 0, 7, 10 and 13 of the ciphertext. Bottom row, a fault at the start of round 8: one byte, then one full column after round 8's MixColumns, then one byte in each column after round 9's ShiftRows, then all 16 bytes shaded in the ciphertext.](figures/fault-spread.svg)

*Figure 2. How a one-byte fault spreads. A fault in round 9 changes four ciphertext bytes; a fault in round 8 changes all sixteen.*

<Quiz id="q2" />

## Filtering round key 10 {#filtering}

In 2003 Piret and Quisquater turned this pattern into an attack on any substitution-permutation network and applied it to AES at CHES 2003. Their fault model is the one above: a random byte fault, a model they chose because single-bit faults are much harder to cause in practice.

**The equations.** Write $C$ and $C^*$ for the correct and faulty ciphertexts and $K$ for round key 10. Each ciphertext byte is $C_p = S(v_p) \oplus K_p$, where $v_p$ is the round-10 input byte that ShiftRows moves to position $p$. A guess $(g_0, g_{13}, g_{10}, g_7)$ for the four key bytes at the changed positions gives four differences at the input of the last SubBytes,

$$
\Delta_p = S^{-1}(C_p \oplus g_p) \oplus S^{-1}(C^*_p \oplus g_p).
$$

The guess is kept if there is one non-zero byte $\delta$ with

$$
(\Delta_0, \Delta_{13}, \Delta_{10}, \Delta_7) = (2\delta, \delta, \delta, 3\delta).
$$

**Counting the survivors.** There are $2^{32}$ guesses for four bytes. A wrong guess gives four differences that behave like random bytes, and they match one of the 255 allowed patterns with probability $255/2^{32}$. About

$$
2^{32} \cdot \frac{255}{2^{32}} = 255 \approx 2^8
$$

guesses therefore survive one pair. A second pair with an independent fault value is a second, independent filter, and the expected number of wrong guesses that pass both is

$$
2^{32} \cdot \left(\frac{255}{2^{32}}\right)^2 \approx 1.5 \times 10^{-5},
$$

so after two pairs only the right guess is left. If the attacker does not know which row of the column the fault was in, there are four patterns, one per column of the matrix, so about four times as many guesses survive one pair.

**Doing it efficiently.** The attacker never loops over $2^{32}$ guesses. For each changed byte it computes, once, which key byte guesses give which difference $\Delta_p$, a table of 256 entries. Then, for each of the 255 values of $\delta$, it looks up the guesses that give $2\delta$, $\delta$, $\delta$ and $3\delta$ in the four tables and combines them. The helper module does exactly that, and also holds the fault hook: an AES-128 encryption that XORs an error into one state byte at the start of a chosen round.

<details><summary>The helper module: the fault hook and the filter</summary>

```python title="dfa.py"
"""Helpers for the fault programs: a fault hook around aes_ref.py and the last-round key filter."""
from itertools import product
from aes_ref import expand_key, add_round_key, sub_bytes, shift_rows, mix_columns, gmul, INV_SBOX

MC_ROW = (2, 3, 1, 1)                  # first row of the MixColumns matrix


def encrypt_fault(block, key, rnd=None, pos=0, err=0):
    """AES-128. If rnd is given, XOR err into state byte pos at the start of round rnd."""
    rk = expand_key(key)
    s = add_round_key(list(block), rk[0])
    for r in range(1, 11):
        if r == rnd:
            s[pos] ^= err
        s = sub_bytes(s)
        s = shift_rows(s)
        if r < 10:
            s = mix_columns(s)
        s = add_round_key(s, rk[r])
    return bytes(s)


def out_positions(col):
    """The ciphertext bytes that column col of the round-10 input ends up in (after ShiftRows)."""
    return [r + 4 * ((col - r) % 4) for r in range(4)]


def byte_table(c, cf):
    """Key byte guesses k for one ciphertext byte, grouped by the difference they imply
    at the input of the last SubBytes."""
    t = {}
    for k in range(256):
        t.setdefault(INV_SBOX[c ^ k] ^ INV_SBOX[cf ^ k], []).append(k)
    return t


def column_candidates(ct, ft, col, rows=(0, 1, 2, 3)):
    """Guesses for the four bytes of round key 10 at out_positions(col) that agree with one
    non-zero byte, in one of `rows`, entering the last MixColumns in column col."""
    tabs = [byte_table(ct[p], ft[p]) for p in out_positions(col)]
    found = set()
    for j in rows:
        coef = [MC_ROW[(j - r) % 4] for r in range(4)]     # column j of the matrix
        for d in range(1, 256):
            lists = [tabs[r].get(gmul(coef[r], d), []) for r in range(4)]
            found.update(product(*lists))
    return found
```

</details>

The next program injects two faults with random error values into byte 0 at the start of round 9, on the FIPS 197 example, and filters after each one, once assuming the attacker knows the fault was in row 0 and once allowing all four rows.

```python title="dfa_round9.py"
# A byte fault at the start of round 9: which ciphertext bytes change, and how many guesses
# for four bytes of round key 10 survive one and then two faulty encryptions.
import random
from aes_ref import expand_key, hexs
from dfa import encrypt_fault, out_positions, column_candidates

key = bytes.fromhex("000102030405060708090a0b0c0d0e0f")      # the FIPS 197 AES-128 example
pt = bytes.fromhex("00112233445566778899aabbccddeeff")
rng = random.Random(2026)                                     # fault values: random, fixed seed
ct = encrypt_fault(pt, key)
k10 = expand_key(key)[10]
true4 = tuple(k10[p] for p in out_positions(0))
alive = {"row known": None, "row unknown": None}
for n in (1, 2):
    err = rng.randrange(1, 256)
    ft = encrypt_fault(pt, key, rnd=9, pos=0, err=err)
    print(f"fault {n}: error {err:02x}, bytes that differ:", [i for i in range(16) if ct[i] != ft[i]])
    for name, rows in (("row known", (0,)), ("row unknown", range(4))):
        c = column_candidates(ct, ft, 0, rows)
        alive[name] = c if alive[name] is None else alive[name] & c
        print(f"  {name}: {len(c)} fit this pair, {len(alive[name])} fit every pair,",
              f"true bytes among them: {true4 in alive[name]}")
print("round key 10, bytes 0 13 10 7:", hexs(true4))
```

```text id="round9-out"
fault 1: error 1f, bytes that differ: [0, 7, 10, 13]
  row known: 256 fit this pair, 256 fit every pair, true bytes among them: True
  row unknown: 992 fit this pair, 992 fit every pair, true bytes among them: True
fault 2: error 52, bytes that differ: [0, 7, 10, 13]
  row known: 240 fit this pair, 1 fit every pair, true bytes among them: True
  row unknown: 976 fit this pair, 1 fit every pair, true bytes among them: True
round key 10, bytes 0 13 10 7: 13 2b a7 17
```

Both faults change bytes 0, 7, 10 and 13, as the propagation predicted. The first pair leaves 256 of the $2^{32}$ guesses when the row is known and 992 when it is not, close to the estimates of 255 and about four times that. The second pair leaves one guess in both cases, the true bytes of round key 10. Every count is a multiple of 16, because each of the four bytes contributes its guesses in pairs, as in the one-byte example, so each allowed $\delta$ adds $2^4 = 16$ guesses or a multiple of it.

![A funnel of three bars on a logarithmic scale. The top bar is all 2 to the 32 guesses for four key bytes. The middle bar shows what survives the first faulty pair: 256 guesses when the fault row is known and 992 when it is not. The bottom bar shows that 1 guess, the true key bytes, survives the second pair.](figures/candidates.svg)

*Figure 3. Each faulty pair is an independent filter on the four key bytes of one column.*

<Quiz id="q3" />

## From round key 10 to the key {#whole-key}

One column of the last MixColumns reaches four bytes of round key 10, so four columns need faults. The attacker cannot aim a fault at a column, but sees from the changed ciphertext bytes which column each fault went through, and sorts the pairs. Two faults per column, eight faulty ciphertexts in all, give the whole round key.

Round key 10 is enough, because the AES-128 key schedule [runs backwards](/aes-inside-out#key-schedule): each word satisfies $w_{i-4} = w_i \oplus t_i$, where $t_i$ depends only on $w_{i-1}$, so the four words of round key 10 give the earlier words one at a time, down to the key. The program below does all of this, and then the round-8 version of the next section. Its output:

```text id="key-out"
(a) round-9 faults at bytes 0, 4, 8, 12, row unknown
  column 0: 992 guesses after one fault, 1 after two
  column 1: 1008 guesses after one fault, 1 after two
  column 2: 992 guesses after one fault, 1 after two
  column 3: 960 guesses after one fault, 1 after two
  round key 10: 13 11 1d 7f e3 94 4a 17 f3 07 a7 8b 4d 2b 30 c5
  key from it:  00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f True
(b) round-8 faults at byte 0, fault column known
  fault 1: 16 ciphertext bytes differ
    guesses per column [256, 256, 240, 240], whole round key: 3774873600 = 2^31.8
  fault 2: 16 ciphertext bytes differ
    guesses per column [1, 1, 1, 1], whole round key: 1 = 2^0.0
  key: 00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f True
  expanded round key 10: 13 11 1d 7f e3 94 4a 17 f3 07 a7 8b 4d 2b 30 c5
```

<details><summary>Full program</summary>

```python title="dfa_key.py"
# The whole AES-128 key from faulty encryptions of one plaintext.
# (a) Round-9 faults: two per column of the last MixColumns, eight faulty ciphertexts.
# (b) Round-8 faults (Piret and Quisquater): one fault reaches all four columns, two suffice.
import random
from math import log2, prod
from aes_ref import expand_key, key_from_last_round_key, hexs
from dfa import encrypt_fault, out_positions, column_candidates

key = bytes.fromhex("000102030405060708090a0b0c0d0e0f")      # the FIPS 197 AES-128 example
pt = bytes.fromhex("00112233445566778899aabbccddeeff")
rng = random.Random(2026)                                     # fault values: random, fixed seed
ct = encrypt_fault(pt, key)


def assemble(alive):                  # one surviving guess per column -> round key 10 -> key
    k10 = [0] * 16
    for col, cands in enumerate(alive):
        (guess,) = cands
        for p, b in zip(out_positions(col), guess):
            k10[p] = b
    return bytes(k10)


print("(a) round-9 faults at bytes 0, 4, 8, 12, row unknown")
alive = []
for col in range(4):
    counts, live = [], None
    for _ in range(2):
        ft = encrypt_fault(pt, key, rnd=9, pos=4 * col, err=rng.randrange(1, 256))
        c = column_candidates(ct, ft, col)
        live = c if live is None else live & c
        counts.append(len(live))
    alive.append(live)
    print(f"  column {col}: {counts[0]} guesses after one fault, {counts[1]} after two")
k10 = assemble(alive)
print("  round key 10:", hexs(k10))
print("  key from it: ", hexs(key_from_last_round_key(k10)), key_from_last_round_key(k10) == key)

print("(b) round-8 faults at byte 0, fault column known")
alive = [None] * 4
for n in (1, 2):
    ft = encrypt_fault(pt, key, rnd=8, pos=0, err=rng.randrange(1, 256))
    print(f"  fault {n}: {sum(a != b for a, b in zip(ct, ft))} ciphertext bytes differ")
    for col in range(4):
        c = column_candidates(ct, ft, col, rows=((0 - col) % 4,))   # row fixed by the fault column
        alive[col] = c if alive[col] is None else alive[col] & c
    sizes = [len(a) for a in alive]
    print(f"    guesses per column {sizes}, whole round key: {prod(sizes)} = 2^{log2(prod(sizes)):.1f}")
k10 = assemble(alive)
print("  key:", hexs(key_from_last_round_key(k10)), key_from_last_round_key(k10) == key)
print("  expanded round key 10:", hexs(expand_key(key)[10]))
```

</details>

In part (a) every column falls to two faults, and the recovered round key 10, `13 11 1d 7f ...`, is the one in the FIPS 197 example; running the schedule backwards gives the key `00 01 02 ... 0f`. The attacker needs no plaintext for this: both runs used the same unknown input, and only the ciphertexts entered the computation.

> [!DEEPER] Going deeper
> Other positions and other key sizes change the bookkeeping. A fault at the start of round 10 changes one ciphertext byte and passes through no MixColumns, so the attacker must know more about the fault value: Giraud's attack, presented at the AES 2004 conference, assumes a single flipped bit there and filters each key byte as in the one-byte example. A fault in the key schedule instead of the state spreads through the round keys and needs its own equations. For AES-192 and AES-256 the last round key (round key 12 or 14) alone does not determine the key, because the schedule state is 6 or 8 words and one round key holds only 4, so the attacker repeats the attack one round further in, using the recovered last round key to peel off the last round, and obtains the round key before it.

<Quiz id="q4" />

## One fault in round 8 {#round-eight}

A fault at the start of round 8 is worth four round-9 faults. As the [propagation](#propagation) section showed, round 9's ShiftRows hands each column of round 9 exactly one non-zero byte, so each column of the round-10 input satisfies the same equations as before, with its own unknown $\delta$ and a row fixed by the column the fault went through. One pair filters all four columns at once, each to about $2^8$ guesses, so about $2^{32}$ candidates remain for the whole round key. A second pair leaves one. This is the result Piret and Quisquater reported: AES-128 broken with only 2 faulty ciphertexts, if the fault strikes between the MixColumns of rounds 7 and 8. Part (b) of the program reproduces it. After the first fault the columns keep 256, 256, 240 and 240 guesses, $3774873600 \approx 2^{31.8}$ candidates in all, and the second fault leaves exactly one, the right key.

An attacker who does not know which column the round-8 fault hit tries all four, which multiplies the count by at most 4. A bad pair does not mislead the attacker either: a fault that struck a round earlier gives differences with no single-byte structure, so combined with a good pair it leaves no candidate, and the attacker drops it.

**One fault is enough.** In 2011 Tunstall, Mukhopadhyay and Ali showed that a single random byte fault at the input of round 8 suffices. Their first step is the filter above and leaves, in expectation, $2^{32}$ candidates. The second step uses a relation the first ignores. The four differences at the output of round 8's MixColumns, which is the input of round 9, came from one byte, so they must have the form $(2f, f, f, 3f)$ for one non-zero $f$. Each candidate for round key 10 gives round key 9 through the key schedule, so the attacker can undo round 9 under each candidate and test that form. Four bytes must match one of 255 patterns, which a wrong candidate does with probability $255/2^{32}$, so about

$$
2^{32} \cdot \frac{255}{2^{32}} \approx 2^8
$$

candidates survive, the number the authors reported. With one known plaintext and its ciphertext, the attacker tries those 256 keys directly. The second step must go through all $2^{32}$ candidates, which is practical in compiled code on a PC and too slow for this chapter's pure-Python AES.

![The round-8 attack as three stages. A single faulty ciphertext pair enters. Stage one filters each of the four columns of round key 10 to about 2 to the 8 guesses, about 2 to the 32 candidates for the whole round key. Stage two derives round key 9 from each candidate, undoes round 9 and keeps candidates whose four differences have the form 2f, f, f, 3f, about 2 to the 8 candidates. Stage three tests the remaining keys against one known plaintext and ciphertext pair and leaves the key.](figures/round-eight.svg)

*Figure 4. The single-fault attack on round 8. The second stage uses the structure that round 8's MixColumns gives to the differences.*

<Quiz id="q5" />

## What stops DFA, and what it costs {#countermeasures}

Every DFA needs the same two things: a faulty ciphertext that leaves the device, and a correct ciphertext of the same input to compare it with. Countermeasures attack the first, and they fall into three groups: detect the fault and release nothing, make the released output useless, or prevent the fault from happening. The general hardware and software mechanisms have their own chapters, [fault countermeasures in hardware](/fault-countermeasures-in-hardware) and [in software](/fault-countermeasures-in-software); here the question is what each does against DFA.

**Compute twice and compare.** The device encrypts twice, in time on the same circuit or in space on two copies (the [temporal](/fault-countermeasures-in-hardware#temporal) and [spatial](/fault-countermeasures-in-hardware#spatial) redundancy of hardware design), and releases the ciphertext only if both agree; otherwise it withholds the output and, after repeated mismatches, can erase its key. AES is a permutation and every round is invertible, so any change to the state changes the ciphertext; a fault in one copy is therefore always detected. A variant runs the decryption on the result and compares it with the plaintext, which catches the same faults and lets the second computation use different hardware. The cost is about twice the time or twice the area. The program puts 1000 random byte faults, at random rounds, positions and values, into one copy, and then puts each of them into both copies.

```python id="defence-core"
def device(f1, f2, infect=False):            # f1, f2: the fault in each copy, (round, byte, error)
    a, b = encrypt_fault(pt, key, *f1), encrypt_fault(pt, key, *f2)
    if a == b:
        return a                             # the copies agree: release the result
    return bytes(x ^ rng.randrange(256) for x in a) if infect else None


faults = [(rng.randrange(1, 11), rng.randrange(16), rng.randrange(1, 256)) for _ in range(1000)]
none = (None, 0, 0)
for name, pairs in (("fault in one copy", [(f, none) for f in faults]),
                    ("same fault in both copies", [(f, f) for f in faults])):
    out = [device(f1, f2) for f1, f2 in pairs]
    bad = sum(o is not None and o != ct for o in out)
    print(f"{name}: {sum(o is None for o in out)} withheld, {bad} faulty outputs released")
```

<details><summary>Full program</summary>

```python title="dfa_defence.py"
# Compute twice and compare, against two kinds of fault, and infection on a mismatch.
import random
from aes_ref import expand_key
from dfa import encrypt_fault, out_positions, column_candidates

key = bytes.fromhex("000102030405060708090a0b0c0d0e0f")
pt = bytes.fromhex("00112233445566778899aabbccddeeff")
rng = random.Random(2026)                    # every fault and every mask is random, fixed seed
ct = encrypt_fault(pt, key)


def device(f1, f2, infect=False):            # f1, f2: the fault in each copy, (round, byte, error)
    a, b = encrypt_fault(pt, key, *f1), encrypt_fault(pt, key, *f2)
    if a == b:
        return a                             # the copies agree: release the result
    return bytes(x ^ rng.randrange(256) for x in a) if infect else None


faults = [(rng.randrange(1, 11), rng.randrange(16), rng.randrange(1, 256)) for _ in range(1000)]
none = (None, 0, 0)
for name, pairs in (("fault in one copy", [(f, none) for f in faults]),
                    ("same fault in both copies", [(f, f) for f in faults])):
    out = [device(f1, f2) for f1, f2 in pairs]
    bad = sum(o is not None and o != ct for o in out)
    print(f"{name}: {sum(o is None for o in out)} withheld, {bad} faulty outputs released")

alive = None                                 # infection: the round-9 attack on what is released
for err in (0x1F, 0x52):
    out = device((9, 0, err), none, infect=True)
    c = column_candidates(ct, out, 0)
    alive = c if alive is None else alive & c
true4 = tuple(expand_key(key)[10][p] for p in out_positions(0))
print(f"infected outputs: {len(alive)} guesses fit both pairs, true bytes among them: {true4 in alive}")
```

</details>

```text id="defence-out"
fault in one copy: 1000 withheld, 0 faulty outputs released
same fault in both copies: 0 withheld, 1000 faulty outputs released
infected outputs: 0 guesses fit both pairs, true bytes among them: False
```

**Where duplication fails.** The second line is the weakness. A fault that hits both copies in the same way gives two equal wrong results, and the device releases them. Biham and Shamir examined this defence in their paper: with 512 possible single-bit positions, two independent random faults coincide with probability $1/512$, so the attacker collects the same data with 512 times as many encryptions, about 100000 instead of about 200. The same reasoning for a random byte fault at a fixed round of AES gives $16 \times 255 = 4080$ possible faults and a coincidence probability of $1/4080 \approx 0.000245$. This raises the attacker's cost but does not stop the attack. Worse, real faults are often repeatable: a laser aimed at one spot with the same timing, or a glitch that always upsets the same slow path, produces the same effect in both computations, and temporal duplication on one circuit is most exposed to it. Spatial duplication on two copies has also fallen to two laser spots fired at once, one on each copy, as [the injection techniques chapter](/em-laser-and-other-injection-techniques#defences) described. A fault that corrupts the input before both copies start, such as a destroyed plaintext register, gives two equal results too, as Biham and Shamir also noted. And in software, the comparison is a branch that one [instruction skip](/fault-models#instruction-skip) can remove, the problem that [hardened checks](/fault-countermeasures-in-software#one-skip) address.

**Infection.** An infective countermeasure releases an output on a mismatch, but one that carries no information: the faulty state is mixed with fresh randomness, so the released value is unrelated to the fault. Since the device always releases something, there is also no comparison branch for a fault to skip. The last line of the program applies the idealised version, a fresh random mask over the whole output, to two round-9 faults, and the filter keeps no guess at all. Gierlichs, Schmidt and Tunstall proposed such a scheme for block ciphers in 2012, interleaving the real rounds with redundant and dummy rounds in random order. Real infection is harder than a fresh mask: Battistello and Giraud showed in 2013 that faults in the last round still left the released output related to the key, Tupsamudre, Bisht and Mukhopadhyay proposed a repaired, more randomised version in 2014, and Battistello and Giraud attacked that one in 2016 through the number of rounds it executed, which the infection did not protect. [Infective computation](/fault-countermeasures-in-software#infection) is treated in detail with the software countermeasures.

**Prevention.** Glitch, voltage and light [sensors](/fault-countermeasures-in-hardware#sensors) and shielding make faults harder to cause, and random delays or shuffling make a fault harder to place at round 8 or 9. They raise the cost of each fault; they do not make a released faulty ciphertext harmless, so devices combine them with detection.

**How the defence is evaluated.** A designer runs fault campaigns against the protected design, in [simulation of the RTL or netlist](/fault-simulation-emulation-and-formal-analysis#rtl-simulation) and later on silicon with the injection techniques an attacker would use, and reports for each fault model the [fraction of faults detected](/fault-campaign-statistics#binomial), the fraction released unchanged and the fraction released faulty. The last number is what DFA feeds on, and it must be checked against repeated and multiple faults as well as single ones.

![Three panels. Left, duplication: the plaintext enters two AES copies, a comparator releases the ciphertext when they agree and withholds it when they differ; a fault in one copy is withheld. Middle, the same fault in both copies: both outputs are equally wrong, the comparator sees agreement and the faulty ciphertext leaves the device. Right, infection: on a mismatch the faulty state is mixed with a fresh random value before release, so the output is random and the key filter keeps no guess.](figures/defences.svg)

*Figure 5. Duplication stops a fault in one copy and misses a fault repeated in both. Infection releases an output that carries no information about the fault.*

> [!DEEPER] Going deeper
> Detection and infection both act only when the fault changes the result. In 2018 Dobraunig, Eichlseder, Korak, Mangard, Mendel and Primas showed with statistical ineffective fault attacks (SIFA) that the faults that change nothing also leak. A stuck-at-0 fault on a state byte is ineffective exactly when the byte was already 0, so the encryptions that come out correct and are released form a biased sample of the intermediate value. Collecting the correct outputs under repeated faults and testing which key guess makes that intermediate biased recovers the key without a single faulty ciphertext, through duplication and infection alike. Defences against SIFA are still a research topic; the proposals correct errors instead of only detecting them, or arrange a masked computation so that whether a fault is ineffective does not depend on unmasked data. This is also why a fault model with set and reset effects, from [the fault-models chapter](/fault-models#bit-effects), matters for block ciphers: the data dependence of those effects is the leak.

<Quiz id="q6" />

<Quiz id="q7" />

## Where the attack's assumptions break {#limits}

The attack in this chapter assumed that the fault hits one byte of the state, between two known MixColumns, and that the device releases the faulty ciphertext together with a correct one of the same input. A fault on several bytes that round 9's ShiftRows moves into the same column of the last MixColumns breaks the single-byte pattern. A fault on several bytes of one column at the start of round 9 does not, because ShiftRows sends them to different columns and each still gives a single-byte pattern. A fault that changes the round counter or skips a round needs a different analysis. Without a correct ciphertext of the same input there is nothing to compare with, so a device that never encrypts the same input twice, for example because a counter or random nonce enters every block, rules out the classical attack. It does not rule out everything: in 2013 Fuhr, Jaulmes, Lomné and Thillard attacked AES with faulty ciphertexts only, using a fault whose wrong values are biased, and SIFA needs only correct ones. Every countermeasure above also rests on a fault model: duplication assumes that the two computations do not fail in the same way, and infection assumes that no fault escapes the infection, which is exactly where the published attacks on it struck. The attacks on public-key algorithms in [the next chapter](/fault-attacks-on-rsa-and-ecc) need even less, one faulty signature and no correct one.

**Problem.** A fault changes byte 10 of the AES state at the start of round 9. Which four ciphertext bytes change, and which difference pattern $(\Delta_{r=0}, \dots, \Delta_{r=3})$ in terms of the unknown $\delta$ must the attacker test at the input of the last SubBytes?

> [!SOLUTION] Show solution
>
> 1. Byte 10 sits in row $10 \bmod 4 = 2$ and column $\lfloor 10/4 \rfloor = 2$. SubBytes keeps the difference in that byte.
> 2. ShiftRows moves row 2 left by two positions, so the byte goes to column $(2 - 2) \bmod 4 = 0$, row 2. The fault passes through column 0 of the last MixColumns, like the fault on byte 0.
> 3. The input difference is $(0, 0, \delta, 0)$, so the output difference is $\delta$ times column 2 of the matrix:
>
>    $$
>    \begin{aligned}
>    (\Delta_{r=0}, \Delta_{r=1}) &= (\delta, 3\delta),\\
>    (\Delta_{r=2}, \Delta_{r=3}) &= (2\delta, \delta).
>    \end{aligned}
>    $$
>
> 4. Round 10's ShiftRows moves row $r$ of column 0 to column $(0 - r) \bmod 4$, so the changed ciphertext bytes are 0, 13, 10 and 7, the same four as for byte 0. The attacker cannot tell from the ciphertext which row was hit, which is why the filter tries all four columns of the matrix when the row is unknown.

<Quiz id="q8" />

## Sources {#sources}

- Biham and Shamir, "Differential Fault Analysis of Secret Key Cryptosystems", CRYPTO 1997.
- Boneh, DeMillo and Lipton, "On the Importance of Checking Cryptographic Protocols for Faults", EUROCRYPT 1997.
- Piret and Quisquater, "A Differential Fault Attack Technique against SPN Structures, with Application to the AES and KHAZAD", CHES 2003.
- Tunstall, Mukhopadhyay and Ali, "Differential Fault Analysis of the Advanced Encryption Standard Using a Single Fault", WISTP 2011.
- Giraud, "DFA on AES", Advanced Encryption Standard, AES 2004.
- Fuhr, Jaulmes, Lomné and Thillard, "Fault Attacks on AES with Faulty Ciphertexts Only", FDTC 2013.
- Gierlichs, Schmidt and Tunstall, "Infective Computation and Dummy Rounds: Fault Protection for Block Ciphers without Check-before-Output", LATINCRYPT 2012.
- Battistello and Giraud, "Fault Analysis of Infective AES Computations", FDTC 2013.
- Battistello and Giraud, "A Note on the Security of CHES 2014 Symmetric Infective Countermeasure", COSADE 2016.
- Tupsamudre, Bisht and Mukhopadhyay, "Destroying Fault Invariant with Randomization: A Countermeasure for AES Against Differential Fault Attacks", CHES 2014.
- Dobraunig, Eichlseder, Korak, Mangard, Mendel and Primas, "SIFA: Exploiting Ineffective Fault Inductions on Symmetric Cryptography", IACR Transactions on Cryptographic Hardware and Embedded Systems 2018.
- Joye and Tunstall (eds.), Fault Analysis in Cryptography, Springer 2012.
- NIST FIPS 197, Advanced Encryption Standard (AES).
