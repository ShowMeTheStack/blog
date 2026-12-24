---
title: "Attacks on Block Ciphers: Key Search, Linear and Differential Cryptanalysis, Related Keys and Side Channels"
slug: "attacks-on-block-ciphers"
date: "2026-12-24"
updated: "2026-12-24"
description: "The families of attacks on block ciphers, each tried on a small toy cipher: exhaustive and multi-target key search, linear cryptanalysis with the piling-up lemma, differential cryptanalysis, related-key attacks, and the cache and power side channels that threaten real AES implementations."
tags: [cryptography, block-ciphers, cryptanalysis, linear-cryptanalysis, differential-cryptanalysis, related-key-attack, side-channels, aes]
series: "cryptography"
series_order: 20
teaches: [block-cipher-attack-taxonomy, exhaustive-key-search, false-positive-keys, multi-target-key-search, linear-cryptanalysis, piling-up-lemma, matsui-algorithms, differential-cryptanalysis, differential-probability, truncated-differential, impossible-differential, related-key-attack, aes-security-evidence, cache-timing-attack, differential-power-analysis, side-channel-countermeasures]
mentions: [difference-distribution-table, linear-approximation-table, wide-trail-strategy, branch-number, aes-key-schedule, aes-ni, key-derivation-function, masking, bitslicing]
prerequisites: [security-games, probability-for-cryptographers, block-ciphers-and-spn, feistel-networks-and-des, aes-rijndael]
merged_from: []
---

The last three chapters built block ciphers: the [substitution-permutation network](/block-ciphers-and-spn), the [Feistel network and DES](/feistel-networks-and-des), and [AES](/aes-rijndael). This chapter tries to break them. In the sense of the [security games](/security-games) chapter, an attack succeeds if it recovers the key, or tells the cipher apart from a random permutation, with less work than trying every key. Attacks differ in what the attacker is given. In a **known-plaintext** attack the attacker sees pairs of plaintext and ciphertext that someone else chose. In a **chosen-plaintext** attack the attacker picks the plaintexts and has them encrypted.

Each family of attacks is run here against a small toy cipher, where the key is short enough to check every answer by search. The Python programs are toy models written for learning; real systems should use a vetted cryptographic library.

## Six families of attacks {#families}

Every published attack on a block cipher belongs to one of six families, shown in Figure 1.

![Six boxes in two groups. The left group, labelled "attacks on the mathematics", holds five boxes: exhaustive search (works on every cipher, tries the keys one by one), linear cryptanalysis (known plaintext, biased equations), differential cryptanalysis (chosen plaintext, biased differences), related-key attacks (encryptions under related keys) and algebraic attacks (solving equations). The right group, labelled "attacks on the implementation", holds one box: side channels (time, power, electromagnetic emission and sound).](figures/attack-families.svg)

*Figure 1. The six families of attacks on block ciphers and what each one needs.*

- **Exhaustive search** tries keys until one fits. It works against every cipher, and its cost depends only on the key length $\kappa$: about $2^{\kappa}$ trials.
- **Linear cryptanalysis** finds an equation between plaintext, ciphertext and key bits that holds a little more or less often than half the time. It needs only known plaintexts.
- **Differential cryptanalysis** follows pairs of plaintexts with a fixed difference and exploits output differences that appear more often than chance. It needs chosen plaintexts.
- **Related-key attacks** ask for encryptions under several keys that differ in a way the attacker knows, such as $k$ and $k \oplus \delta$, and exploit the key schedule.
- **Algebraic attacks** write the cipher as a system of polynomial equations in the key bits and try to solve it.
- **Side-channel attacks** ignore the mathematics and measure the device: how long it takes, how much power it draws, what it radiates. Their success depends on the implementation.

The first five attack the cipher as a mathematical function and apply to every implementation alike. The last attacks one particular implementation.

A cipher whose best attack is exhaustive search is called **ideal**: nothing about its structure helps the attacker. Cryptanalysts call any attack faster than exhaustive search a **break**, even when it is far beyond practical reach. A break that saves a factor of four on a search of $2^{128}$ keys is a real result, because it measures how close the design comes to ideal, but it leaves real data exactly as safe as it was.

<Quiz id="q1" />

## Exhaustive key search {#key-search}

The attacker holds one plaintext block $P$ and its ciphertext $C$ under an unknown $\kappa$-bit key. Trying keys in any fixed order, the right key is equally likely to be at any position, so on average the search ends halfway through, after about

$$
\frac{2^{\kappa}}{2} = 2^{\kappa - 1}
$$

encryptions. For DES, with $\kappa = 56$, that is $2^{55}$, and in 1998 a purpose-built machine searched DES keys in a few days. For AES-128 it is $2^{127}$, far beyond any computer that could be built.

**False positives.** A key that maps $P$ to $C$ need not be the right one. Under a wrong key the cipher behaves like a random permutation of $n$-bit blocks, so it sends $P$ to $C$ with probability $2^{-n}$. Among the $2^{\kappa}$ keys, about

$$
\frac{2^{\kappa}}{2^{n}}
$$

wrong keys pass the test. For AES-128, with $\kappa = n = 128$, that is $2^{128}/2^{128} = 1$: one pair is expected to leave the right key and one impostor. A second pair removes it, since a wrong key passes both with probability $(2^{-128})^2 = 2^{-256}$. For DES the ratio is $2^{56}/2^{64} = 2^{-8}$, and one pair almost always suffices.

**A toy to attack.** The experiments in this chapter use the toy SPN from the [SPN chapter](/block-ciphers-and-spn#toy-spn) with the same 4-bit S-box and bit permutation, stretched to four rounds. Its key is 16 bits, and the five round keys are that key rotated left by 0, 4, 8, 12 and 16 bits, so the last round key $K_5$ equals the key itself. Block and key are both 16 bits, the same proportion as AES-128.

```python title="toy16.py"
# toy16.py: a 16-bit, four-round SPN with a 16-bit key, for learning only.
S = [0xE, 0x4, 0xD, 0x1, 0x2, 0xF, 0xB, 0x8, 0x3, 0xA, 0x6, 0xC, 0x5, 0x9, 0x0, 0x7]
SINV = [S.index(y) for y in range(16)]


def sub(x, box=S):                 # the S-box on each of the four nibbles
    return sum(box[x >> 4 * j & 0xF] << 4 * j for j in range(4))


def perm(x):                       # bit i moves to 4*(i % 4) + i // 4
    return sum((x >> i & 1) << 4 * (i % 4) + i // 4 for i in range(16))


def round_keys(k):                 # K1..K5: k rotated left by 0, 4, 8, 12, 16 bits
    return [(k << 4 * r | k >> (16 - 4 * r)) & 0xFFFF for r in range(5)]


def encrypt(x, k):
    K = round_keys(k)
    for r in range(3):             # rounds 1 to 3: key, S-boxes, permutation
        x = perm(sub(x ^ K[r]))
    return sub(x ^ K[3]) ^ K[4]    # round 4: key, S-boxes, last key


if __name__ == "__main__":
    blocks = {encrypt(x, 0xBEEF) for x in range(1 << 16)}
    print("one key permutes all 65536 blocks:", len(blocks) == 1 << 16)
```

Run on its own, the module checks that encryption under one key is a permutation of all 65,536 blocks. The next program searches all keys for a secret key, using the pairs for the plaintexts 0x0000 and 0xFFFF. It then counts, for the plaintext 0, how many keys send it to each possible ciphertext.

```python title="keysearch.py"
# keysearch.py: exhaustive search on toy16, and the false keys it turns up.
from collections import Counter
from math import exp, factorial
from toy16 import encrypt

SECRET = 0x2A71
pairs = [(p, encrypt(p, SECRET)) for p in (0x0000, 0xFFFF)]
one = [k for k in range(1 << 16) if encrypt(pairs[0][0], k) == pairs[0][1]]
both = [k for k in one if encrypt(pairs[1][0], k) == pairs[1][1]]
print("keys that fit pair 1:", " ".join(f"{k:#06x}" for k in one))
print("keys that fit both  :", " ".join(f"{k:#06x}" for k in both))

# For the plaintext 0, how many of the 65536 keys land on each ciphertext?
hits = Counter(encrypt(0, k) for k in range(1 << 16))
spread = Counter(hits[c] for c in range(1 << 16))
print("keys per ciphertext:  ", "".join(f"{j:7d}" for j in range(5)))
print("ciphertexts counted:  ", "".join(f"{spread[j]:7d}" for j in range(5)))
print("Poisson with mean 1:  ", "".join(f"{(1 << 16) * exp(-1) / factorial(j):7.0f}" for j in range(5)))
```

```text id="keysearch-out"
keys that fit pair 1: 0x0010 0x2a71
keys that fit both  : 0x2a71
keys per ciphertext:         0      1      2      3      4
ciphertexts counted:     24137  24071  12034   4053   1011
Poisson with mean 1:     24109  24109  12055   4018   1005
```

The first pair leaves two keys: the secret 0x2A71 and the impostor 0x0010. The second pair removes the impostor. The table shows that "one false positive on average" hides a spread. The number of keys that hit a given ciphertext follows a Poisson distribution with mean 1, as it would for random permutations, so for about 37% of ciphertexts no key at all gives that ciphertext, while some ciphertexts are reached by three or four keys.

**Many targets.** Now suppose the attacker has pairs from $t$ users with independent keys, for example because every user encrypts the same known file header. Each trial key is encrypted once and the result is looked up in a table of all $t$ ciphertexts, so one trial tests all users at once. The first key found arrives after about

$$
\frac{2^{\kappa}}{t}
$$

trials. With $t = 2^{40}$ users of AES-128, that is $2^{128}/2^{40} = 2^{88}$.

<details><summary>Full program: key search against 1, 16 and 256 users</summary>

```python title="multitarget.py"
# multitarget.py: one exhaustive search aimed at many users' keys at once.
import random
from toy16 import encrypt

H0, H1 = 0x0000, 0xFFFF            # two known headers that every user encrypts
E0 = [encrypt(H0, k) for k in range(1 << 16)]
E1 = [encrypt(H1, k) for k in range(1 << 16)]
rng = random.Random(7)


def trials_until_first_key(t):
    known = {}
    for k in rng.sample(range(1 << 16), t):        # t users with t different keys
        known.setdefault(E0[k], set()).add(E1[k])
    for k in range(1 << 16):                       # try the keys 0, 1, 2, ...
        if E1[k] in known.get(E0[k], ()):
            return k + 1


for t in (1, 16, 256):
    runs = [trials_until_first_key(t) for _ in range(1000)]
    print(f"{t:3d} targets: average {sum(runs) / len(runs):6.0f} trials,"
          f" predicted {((1 << 16) + 1) / (t + 1):6.0f}")
```

```text id="multitarget-out"
  1 targets: average  32400 trials, predicted  32768
 16 targets: average   3943 trials, predicted   3855
256 targets: average    263 trials, predicted    255
```

</details>

The toy shows the same effect. Averaged over 1000 searches, one target took 32,400 trials, 16 targets 3,943 and 256 targets 263, close to the exact expectation $(2^{16} + 1)/(t + 1)$.

The attacker does not choose whose key falls out, but in many settings any key will do. With a billion users, $t = 10^9 \approx 2^{30}$, the cost of finding some AES-128 key drops to $2^{98}$, while for AES-256 it stays at $2^{256}/2^{30} = 2^{226}$. Both numbers are out of reach today, but the security margin of AES-128 shrinks by every bit of $\log_2 t$. This is one reason to choose 256-bit keys for systems with very many users and long lifetimes.

<Quiz id="q2" />

## Linear cryptanalysis {#linear}

Linear cryptanalysis, introduced by Mitsuru Matsui in 1993, looks for a **linear approximation**: an equation that XORs some plaintext bits and some ciphertext bits and equals the XOR of some key bits,

$$
P[\alpha] \oplus C[\beta] = K[\gamma],
$$

where $P[\alpha]$ is the parity of the plaintext bits selected by the mask $\alpha$, and so on. If the equation holds with probability $1/2 + \varepsilon$, the number $\varepsilon$ is its **bias**. For a random permutation any such equation holds for exactly half of the inputs on average, so the bias is 0, and a cipher with a noticeably biased equation can be told apart from one.

The bias starts inside the S-boxes. The [linear approximation table](/block-ciphers-and-spn#sboxes) of the toy S-box lists, for each input mask $a$ and output mask $b$, how often $a \cdot x = b \cdot S(x)$ holds. For example, the masks 1 and 7 agree for 14 of the 16 inputs, a bias of $14/16 - 1/2 = 3/8$. The attacker chains such approximations through the rounds. The permutation carries the output mask of one S-box to the input masks of S-boxes in the next round, and the round keys add key bits to the right-hand side.

**Combining biases.** How biased is a chain? The answer is a classic lemma.

> [!THEOREM] Piling-up lemma (Matsui)
> Let $X_1, \dots, X_r$ be independent random bits with $\Pr[X_i = 0] = 1/2 + \varepsilon_i$. Then
>
> $$
> \begin{aligned}
> &\Pr[X_1 \oplus \cdots \oplus X_r = 0]\\
> &\quad = \frac{1}{2} + 2^{r-1} \prod_{i=1}^{r} \varepsilon_i .
> \end{aligned}
> $$

> [!PROOF]
> Write $\Pr[X_i = 0] - \Pr[X_i = 1] = 2\varepsilon_i$, which is the expected value of $(-1)^{X_i}$. Because the bits are independent, the expected value of a product of such signs equals the product of their expected values, and $(-1)^{X_1} \cdots (-1)^{X_r} = (-1)^{X_1 \oplus \cdots \oplus X_r}$. So the XOR has $\Pr[0] - \Pr[1] = \prod 2\varepsilon_i = 2^r \prod \varepsilon_i$, and its bias is half of that.

Two S-boxes with bias $1/4$ each give $2 \cdot (1/4)^2 = 1/8$. Every extra approximation multiplies the bias by $2\varepsilon_i < 1$, so long chains become very weak. In a real cipher the bits are not exactly independent, so the lemma gives an estimate.

**How much data.** To see a bias of $\varepsilon$ in $N$ samples, the excess $\varepsilon N$ must stand out above the random fluctuation of a fair coin, which is about $\sqrt{N}/2$. That happens once $N$ is a small multiple of

$$
\frac{1}{\varepsilon^2}.
$$

**Matsui's two algorithms.** Algorithm 1 uses an approximation over all $r$ rounds. The attacker counts how often the left-hand side $P[\alpha] \oplus C[\beta]$ is 0. If the value that occurs more often is 0 and $\varepsilon > 0$, or it is 1 and $\varepsilon < 0$, the key parity $K[\gamma]$ is 0, and otherwise it is 1, so one key bit falls out by majority vote. Algorithm 2 recovers more bits. It uses an approximation over fewer rounds and guesses the key bits of the outer rounds that touch the approximation's active S-boxes. For each guess it partially encrypts or decrypts every known pair and measures the bias. The right guess shows the predicted bias, and a wrong guess scrambles the bits through the S-boxes and shows a bias near 0. Matsui's version for DES covers rounds 2 to $r - 1$ and guesses key bits of the first and the last round. The toy attack below covers rounds 1 to 3 and guesses only the last round.

**The toy trail.** Figure 2 shows an approximation over the first three rounds of the toy cipher. It enters with the plaintext mask 0x0006, passes through 6 active S-boxes, and leaves with the mask 0x7007 on the input of the fourth round's S-boxes.

![A grid of the toy cipher's four rounds, each a row of four S-boxes, with the permutation wiring between rows. Active S-boxes and wires are highlighted. Round 1: the S-box of nibble 0 takes mask 6 to mask 3, with bias 1/4. Round 2: the S-boxes of nibbles 0 and 1 each take mask 1 to mask 7, bias 3/8. Round 3: the S-boxes of nibbles 0, 1 and 2 each take mask 3 to mask 9, bias minus 3/8. Round 4: the S-boxes of nibbles 0 and 3 receive mask 7 each and are marked "guess these 8 key bits".](figures/linear-trail.svg)

*Figure 2. A three-round linear trail in the toy cipher. Its six active S-boxes pile up to a bias of about 0.059.*

One S-box has bias $1/4$ and five have bias $\pm 3/8$. By the piling-up lemma,

$$
\begin{aligned}
|\varepsilon| &= 2^{5} \cdot \tfrac{1}{4} \cdot \left(\tfrac{3}{8}\right)^{5}\\
&= \tfrac{243}{4096} \approx 0.0593,
\end{aligned}
$$

so $1/\varepsilon^2 \approx 284$ known pairs are the minimum and a few thousand are plenty. The attack guesses the 8 bits of $K_5$ that feed the two active S-boxes of round 4.

```python title="linear.py"
# linear.py: Matsui's Algorithm 2 on toy16, from known plaintexts only.
import random
from toy16 import SINV, encrypt

SECRET = 0x2A71
N = 8000                           # known plaintext-ciphertext pairs
rng = random.Random(2)
data = [(p, encrypt(p, SECRET)) for p in (rng.randrange(1 << 16) for _ in range(N))]


def parity(x):
    return bin(x).count("1") & 1


bias = {}                          # guess g = (nibble 3, nibble 0) of K5
for g in range(256):
    k3, k0 = g >> 4, g & 0xF
    zeros = 0
    for p, c in data:              # undo the last round on nibbles 0 and 3
        u = SINV[c & 0xF ^ k0] | SINV[c >> 12 ^ k3] << 12
        zeros += parity(p & 0x0006) == parity(u & 0x7007)
    bias[g] = zeros / N - 0.5
for g in sorted(bias, key=lambda g: -abs(bias[g]))[:3]:
    print(f"guess {g >> 4:x}.{g & 15:x}: bias {bias[g]:+.4f}")
print(f"true K5 nibbles 3 and 0: {SECRET >> 12:x}.{SECRET & 15:x}")
```

```text id="linear-out"
guess 2.1: bias -0.0574
guess 2.8: bias +0.0367
guess 2.7: bias +0.0357
true K5 nibbles 3 and 0: 2.1
```

The right guess stands out with a bias of $-0.0574$, close to the predicted size 0.0593. Its sign is the parity of the key bits that the approximation sums, which the attacker does not know in advance and does not need. The runners-up share the right nibble 3 and are wrong only in nibble 0, so they undo half of the last round correctly and keep part of the bias. The attack used 8,000 known pairs and $256 \times 8000$ partial decryptions of one round, and found 8 key bits without choosing a single plaintext.

**DES.** For DES, the most biased single S-box approximation is in S-box 5, with bias $20/64 \approx 2^{-1.7}$. Matsui's best approximation over 14 rounds, rounds 2 to 15, has a bias of about $2^{-21.3}$, so $1/\varepsilon^2 \approx 2^{42.6}$. In 1994 he recovered a full DES key from $2^{43}$ known plaintexts, the first experimental cryptanalysis of DES.

The lesson for designers is to use S-boxes with small biases and a mixing layer that forces many S-boxes into every trail, since each one multiplies the bias down. The best linear attack on the full AES would need about $2^{135}$ known plaintexts, more than the $2^{128}$ different blocks that exist.

<Quiz id="q3" />

## Differential cryptanalysis {#differential}

Differential cryptanalysis, published by Eli Biham and Adi Shamir in 1990, studies how a difference between two inputs travels through the cipher. Take a pair $x, x'$ with XOR difference $\Delta x = x \oplus x'$. Key addition leaves the difference unchanged, because $(x \oplus k) \oplus (x' \oplus k) = x \oplus x'$. Only the S-boxes change it, and they do so with probabilities that can be tabulated. For an $m$-bit S-box the **differential probability** is

$$
\begin{aligned}
&DP(\Delta x, \Delta y)\\
&\quad = \frac{\bigl|\{x : S(x) \oplus S(x \oplus \Delta x) = \Delta y\}\bigr|}{2^m},
\end{aligned}
$$

the entry of the [difference distribution table](/block-ciphers-and-spn#sboxes) divided by $2^m$. For a random permutation of $n$-bit blocks, the output difference of a pair is close to uniform: each value appears with probability about $2^{-n}$. A **differential characteristic** is a sequence of differences, one per round, whose probability is noticeably higher than $2^{-n}$. Pairs that follow it betray the key bits of the last round.

The attack needs pairs of plaintexts with a chosen difference, so it works in the chosen-plaintext model, which asks more of the attacker than the known plaintexts of linear cryptanalysis. The model is realistic all the same: a server that encrypts data supplied by the attacker next to its own secrets gives exactly this access.

**The toy trail.** Figure 3 follows the plaintext difference 0x00B0 through the toy cipher.

![The same grid of four rounds of four S-boxes. Highlighted path: in round 1 the S-box of nibble 1 takes difference B to 2 with probability 8/16. The permutation keeps that bit in nibble 1. In round 2 the same S-box takes 2 to 5 with probability 6/16. The permutation sends the two bits of 5 to nibbles 0 and 2. In round 3 those two S-boxes each take 2 to 5 with probability 6/16. The permutation leaves difference 5 on nibbles 0 and 2 at the input of round 4, where both S-boxes are marked "guess these 8 key bits". Nibbles 1 and 3 of round 4 carry no difference.](figures/differential-trail.svg)

*Figure 3. A three-round differential trail in the toy cipher, with probability 27/1024.*

In round 1 the S-box of nibble 1 turns B into 2 for 8 of its 16 inputs. The permutation keeps that single bit in nibble 1, where the next S-box turns 2 into 5 with probability $6/16$. The two bits of 5 move to nibbles 0 and 2, and both of those S-boxes turn 2 into 5 again. The fourth round therefore receives the difference 0x0505 with probability

$$
\frac{8}{16} \cdot \left(\frac{6}{16}\right)^{3} = \frac{27}{1024} \approx 0.026,
$$

about one pair in 38. The attack guesses the 8 bits of $K_5$ in nibbles 0 and 2. For each guess it undoes the last round on every pair and counts the pairs that show difference 5 in both nibbles. A pair whose ciphertexts differ in nibble 1 or 3 cannot have followed the trail, so it is thrown away first.

```python title="differential.py"
# differential.py: 8 bits of toy16's last round key from chosen plaintext pairs.
import random
from toy16 import SINV, encrypt

SECRET = 0x2A71                    # the key the attacker is after
DIFF, N = 0x00B0, 1000             # the plaintext difference and the number of pairs
rng = random.Random(1)
pairs = []
for _ in range(N):                 # the attacker obtains E(P) and E(P xor DIFF)
    p = rng.randrange(1 << 16)
    c1, c2 = encrypt(p, SECRET), encrypt(p ^ DIFF, SECRET)
    if (c1 ^ c2) & 0xF0F0 == 0:    # nibbles 1 and 3 must not differ
        pairs.append((c1, c2))

count = {}                         # guess g = (nibble 2, nibble 0) of K5
for g in range(256):
    k2, k0 = g >> 4, g & 0xF
    count[g] = sum(SINV[c1 & 0xF ^ k0] ^ SINV[c2 & 0xF ^ k0] == 5 and
                   SINV[c1 >> 8 & 0xF ^ k2] ^ SINV[c2 >> 8 & 0xF ^ k2] == 5
                   for c1, c2 in pairs)
print(f"{len(pairs)} of {N} pairs pass the filter")
for g in sorted(count, key=lambda g: -count[g])[:3]:
    print(f"guess {g >> 4:x}.{g & 15:x}: {count[g]} pairs show difference 5 in both")
print(f"true K5 nibbles 2 and 0: {SECRET >> 8 & 15:x}.{SECRET & 15:x}")
```

```text id="differential-out"
74 of 1000 pairs pass the filter
guess a.1: 26 pairs show difference 5 in both
guess 2.1: 18 pairs show difference 5 in both
guess 3.1: 14 pairs show difference 5 in both
true K5 nibbles 2 and 0: a.1
```

The trail predicts $1000 \cdot 27/1024 \approx 26.4$ right pairs, and the true guess collects 26. A wrong guess decrypts the pairs into scrambled values, and only a few of them land on difference 5 by chance. The filter keeps 74 pairs, more than the trail alone explains, because other trails also end with no difference in nibbles 1 and 3. The attack cost 2,000 chosen plaintexts.

**Estimating before attacking.** A designer can bound such a trail without running anything. Suppose a two-round SPN with 4-bit S-boxes, whose best first-round transition has probability $6/16$, and whose mixing layer forces at least 3 active S-boxes in round two, each passing its difference with probability at most $4/16$. Every two-round trail then has probability at most

$$
\frac{6}{16} \cdot \left(\frac{4}{16}\right)^{3} = \frac{6}{1024} \approx 0.006,
$$

and an attacker needs on the order of $1024/6 \approx 170$ chosen pairs.

**AES.** The AES S-box has largest differential probability $4/256 = 2^{-6}$, the best value any S-box built from a power map on bytes achieves, as the [AES chapter](/aes-rijndael#subbytes) showed. MixColumns has branch number 5, which forces at least 5 active S-boxes in any two consecutive rounds and at least 25 in any four. Every four-round trail therefore has probability at most

$$
(2^{-6})^{25} = 2^{-150},
$$

below the $2^{-128}$ that a 128-bit block allows an attacker to detect. Trail-based attacks stop long before the full cipher.

**Truncated and impossible differentials.** Two refinements go further. A **truncated differential**, introduced by Lars Knudsen in 1994, records only which bytes or words differ, without the exact values. One truncated pattern gathers many characteristics, and its probability is their sum. An **impossible differential** uses a difference that can never appear after a given number of rounds. Any key guess that makes some pair show it must be wrong and is discarded, so probability 0 becomes a filter. Impossible-differential attacks are among the best on AES-128 and reach 7 of its 10 rounds.

<Quiz id="q4" />

## Related-key attacks {#related-key}

A **related-key attack** gives the attacker encryptions under several unknown keys that are related in a known way, such as $k$ and $k \oplus \delta$ for a difference $\delta$ the attacker picks. The attack works when related keys give related round keys, so that a key difference cancels a state difference round after round.

The best-known example is the attack of Alex Biryukov and Dmitry Khovratovich from 2009 on the full AES-256, with a cost of about $2^{99.5}$. No comparable attack exists on AES-128, so in this model the longer key is the weaker cipher. The reason is the key schedule. Both versions apply SubWord to one word in four on average. AES-128 does so once every 4 words, and AES-256 twice every 8 words. But in AES-256 each new word depends on the word 8 positions back instead of 4, so a difference in the key spreads through the round keys more slowly, and related-key differentials pass through it with higher probability. A longer key makes a cipher stronger only if the key schedule scales with it.

Most cryptographers consider the model unrealistic. Properly generated keys are independent random strings, or come from a **key derivation function** (KDF), for example HKDF from a later chapter, and a KDF maps related inputs to unrelated outputs. NIST's evaluation of AES does not count related-key results as a practical threat. The attacks still taught designers something, and ciphers designed after AES aim for related-key security too.

The model becomes real when a system derives its keys carelessly. Deriving the encryption key of each file as $k \oplus \text{counter}$ hands the attacker exactly the related keys the attack assumes. A KDF avoids the problem.

<Quiz id="q5" />

## The case for trusting AES {#trust}

After more than two decades of attacks, five reasons support the trust placed in AES.

1. **No practical attack.** The best attack on the full cipher, the biclique attack, lowers the cost of AES-128 key recovery from $2^{128}$ to $2^{126.1}$, a factor of $2^{1.9} \approx 3.7$, and needs vast amounts of chosen plaintext.
2. **A security margin.** AES-128 has 10 rounds, and the best attacks that beat exhaustive search by a wide margin reach 7.
3. **A transparent design.** Every constant has a stated origin: the S-box is field inversion plus an affine map, and MixColumns is an MDS matrix. Nothing is unexplained.
4. **A public selection.** AES was chosen in an open competition in which the candidates attacked each other's designs.
5. **Scale.** AES protects so much data that anyone who broke it would gain enormously, and so the incentive to find a break is as large as it can be.

The best results against AES-128 in each family are:

| Attack | Best result |
|---|---|
| Exhaustive search | $2^{128}$ trials |
| Biclique | full 10 rounds at $2^{126.1}$ |
| Differential | 7 of 10 rounds |
| Linear | 7 of 10 rounds |
| Impossible differential | 7 of 10 rounds |
| Square (integral) | 7 of 10 rounds |
| Related-key | full AES-256 at $2^{99.5}$, in an unrealistic model |
| Algebraic (XSL, Gröbner bases) | no practical result |

<Quiz id="q6" />

## Side channels {#side-channels}

A side channel is physical information that leaks from a running implementation: its timing, its power consumption, its electromagnetic emission, even its sound. The mathematics of AES is not involved at all. The attacks read the key from the way a particular program or chip computes with it, so a cipher with no weakness on paper can still lose its key.

**Cache timing.** Fast AES software without special instructions uses **T-tables**: four tables of 256 entries of 4 bytes, each 1 KB, that combine SubBytes, ShiftRows and MixColumns into one lookup per byte (the [hardware-security chapter on AES](/aes-inside-out#ttables) shows how). The first-round lookups use the index $x = p \oplus k$, a plaintext byte XOR a key byte. A cache line holds 64 bytes, so each table spans $1024/64 = 16$ lines and the line that a lookup touches reveals the top 4 bits of $x$.

![A tall rectangle labelled "T-table, 1024 bytes" divided into 16 horizontal cache lines numbered 0 to 15, each labelled "64 bytes, 16 entries". Line 1 is highlighted. To the left, the computation: plaintext byte 0x3C XOR key byte 0x2B gives index 0x17, whose top 4 bits, 1, select line 1. To the right, the attacker's view: "line 1 was touched", so the top 4 bits of the key byte are 1 XOR 3 = 2.](figures/ttable-cache.svg)

*Figure 4. Which cache line a T-table lookup touches reveals the top half of the index, and with a known plaintext, the top half of a key byte.*

An attacker who shares the cache can see which lines were touched. With **Flush+Reload**, the attacker shares the table's memory with the victim, flushes a line, lets the victim run, and times a reload: a fast reload means the victim used that line. With **Prime+Probe**, the attacker fills a cache set with its own data and later times its own accesses to find what the victim evicted. Each observation gives 4 bits of a key byte in the first round, and lookups in the second round give the rest. In 2005 Daniel Bernstein recovered a full AES key from an OpenSSL server by measuring its timing over a network. That result is why AES libraries became constant-time and why processors gained AES instructions. The [chapter on cache attacks](/cache-attack-classes) and the [Flush+Reload chapter](/flush-reload) treat these channels in depth.

**Power analysis.** A CMOS circuit draws current mainly when its bits switch, so its power consumption tracks the **Hamming distance** between the old and new value of a register. In **differential power analysis**, introduced by Paul Kocher, Joshua Jaffe and Benjamin Jun in 1999, the attacker records power traces while the device encrypts known plaintexts. For each guess of one key byte, the attacker predicts the switching activity of an intermediate value, such as the S-box output $S(p \oplus k)$, and correlates the prediction with the measurements, a form of the attack called correlation power analysis. The right guess correlates best.

The program below simulates that attack on one AES S-box lookup. It builds the S-box from inversion in $GF(2^8)$ and the affine map and checks three entries against FIPS 197. Each trace is the number of 1 bits of the S-box output, which is the Hamming distance from a register cleared to zero, plus Gaussian noise with standard deviation 10.

<details><summary>Full program: correlation power analysis on simulated traces</summary>

```python title="cpa.py"
# cpa.py: correlation power analysis on simulated traces of one AES S-box lookup.
import random
from statistics import correlation

exp, log, x = [0] * 255, [0] * 256, 1
for i in range(255):               # powers of the generator 3 in GF(2^8)
    exp[i], log[x] = x, i
    x ^= (x << 1) ^ (0x11B if x & 0x80 else 0)
inv = [0] + [exp[-log[a] % 255] for a in range(1, 256)]
rot = lambda b, r: ((b << r) | (b >> (8 - r))) & 0xFF
SBOX = [b ^ rot(b, 1) ^ rot(b, 2) ^ rot(b, 3) ^ rot(b, 4) ^ 0x63 for b in inv]
print("S-box agrees with FIPS 197:", (SBOX[0x00], SBOX[0x01], SBOX[0x53]) == (0x63, 0x7C, 0xED))

HW = [bin(v).count("1") for v in range(256)]          # bits set = bits that switch
KEY, rng = 0x2B, random.Random(5)
pt = [rng.randrange(256) for _ in range(5000)]
trace = [HW[SBOX[p ^ KEY]] + rng.gauss(0, 10) for p in pt]   # leak plus noise

for n in (100, 300, 1000, 5000):
    r = [correlation(trace[:n], [HW[SBOX[p ^ g]] for p in pt[:n]]) for g in range(256)]
    rank = sorted(range(256), key=lambda g: -r[g])
    print(f"{n:5d} traces: best guess {rank[0]:#04x} (r = {r[rank[0]]:.3f}),"
          f" true key ranked {rank.index(KEY) + 1}")
```

</details>

```text id="cpa-out"
S-box agrees with FIPS 197: True
  100 traces: best guess 0x6e (r = 0.290), true key ranked 28
  300 traces: best guess 0x84 (r = 0.152), true key ranked 2
 1000 traces: best guess 0x2b (r = 0.117), true key ranked 1
 5000 traces: best guess 0x2b (r = 0.137), true key ranked 1
```

With 100 traces a wrong guess wins by chance and the true key 0x2B ranks 28th. From 1000 traces on, it ranks first. The correlation it settles to can be predicted. The number of 1 bits of a random byte has variance $8 \cdot \tfrac{1}{4} = 2$, the noise has variance $10^2 = 100$, so the best possible correlation is $\sqrt{2/102} \approx 0.14$, and the program measures 0.137. On real unprotected devices, a few thousand traces recover a full AES key. The chapters on [correlation power analysis](/correlation-power-analysis) and [differential power analysis](/differential-power-analysis) work through real measurement setups.

**Countermeasures.**

- **Constant-time code** has no branches and no memory addresses that depend on secret data. **Bitslicing** computes the S-box with AND, XOR and NOT on many blocks in parallel, so no table is ever indexed by a secret.
- **Hardware instructions** such as AES-NI compute whole rounds inside the processor with no data-dependent memory access.
- **Masking** splits every secret value into random shares, $x = x_1 \oplus x_2$, and computes on the shares so that no single intermediate value depends on the key. An attacker must then combine leakage from several points, and the number of traces needed grows exponentially with the number of shares. The [chapter on masking in software](/masking-in-software) builds a masked AES.
- **Shuffling** performs the 16 S-box lookups of a round in a random order, so each trace point mixes many lookups and the attacker needs more traces to line them up.

<Quiz id="q7" />

<Quiz id="q8" />

## What the attacks mean for a user of AES {#advice}

Read together, the attacks give practical advice. Cryptanalysis of AES has stalled far from any practical result, while side channels have recovered real keys from real systems, so the most serious threat to AES lies in its implementation. Use AES-128 by default. Choose AES-256 when a margin against future quantum search or a compliance rule calls for it, or for systems with very many keys. Use a vetted constant-time library, and derive related keys with a KDF.

Above all, do not use the block cipher on its own. A block cipher encrypts one 128-bit block, and encrypting each block of a message independently, the mode called ECB, shows which blocks repeat. Real messages need a mode of operation, and in practice an authenticated one such as GCM or CCM. The [next chapter](/ecb-cbc-and-classical-modes) starts there.

## Sources {#sources}

- M. Matsui, "Linear Cryptanalysis Method for DES Cipher", EUROCRYPT 1993.
- M. Matsui, "The First Experimental Cryptanalysis of the Data Encryption Standard", CRYPTO 1994.
- E. Biham and A. Shamir, "Differential Cryptanalysis of DES-like Cryptosystems", Journal of Cryptology 4(1), 1991.
- L. R. Knudsen, "Truncated and Higher Order Differentials", FSE 1994.
- J. Daemen and V. Rijmen, *The Design of Rijndael*, Springer, 2002.
- A. Biryukov and D. Khovratovich, "Related-Key Cryptanalysis of the Full AES-192 and AES-256", ASIACRYPT 2009.
- A. Bogdanov, D. Khovratovich and C. Rechberger, "Biclique Cryptanalysis of the Full AES", ASIACRYPT 2011.
- D. J. Bernstein, "Cache-timing attacks on AES", 2005.
- P. Kocher, J. Jaffe and B. Jun, "Differential Power Analysis", CRYPTO 1999.
- NIST, FIPS 197, "Advanced Encryption Standard (AES)", 2001 (updated 2023).
