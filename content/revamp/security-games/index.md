---
title: "Breaking a Cipher and the Security Game"
slug: "security-games"
date: "2026-12-24"
updated: "2026-12-24"
description: "What it means to break an encryption scheme: the four attack goals and why definitions target distinguishing, attack models as oracles, the WEP failure, efficient adversaries and the unary security parameter, and the security game with its advantage, baselines and negligible bounds."
tags: [cryptography, security-definitions, attack-goals, attack-models, security-games, advantage, negligible-function, wep]
series: "cryptography"
series_order: 10
teaches: [crypto-attack-goals, crypto-distinguishing-attack, crypto-simulation-paradigm, crypto-mac-signature-hash-goals, crypto-attack-oracles, crypto-padding-oracle, crypto-wep-failure, crypto-computational-worldview, crypto-ppt-adversary, crypto-unary-security-parameter, crypto-security-game, crypto-advantage, crypto-indistinguishability-game, crypto-game-baselines, crypto-randomised-adversary, crypto-game-hopping, crypto-non-uniform-adversary, crypto-negligible-closure, crypto-secure-scheme]
mentions: [crypto-attack-models, crypto-negligible-function, crypto-union-bound, crypto-hybrid-argument, crypto-difference-lemma, crypto-birthday-bound, crypto-one-time-pad, crypto-security-parameter, ecb-mode, cbc-mode, rc4, padding-oracle]
prerequisites: [probability-for-cryptographers]
merged_from: []
---

Vigenère's cipher was called unbreakable for three centuries, Enigma's operators trusted its enormous number of settings, and the engineers who designed Wi-Fi's first encryption believed it was safe because they could not see how to break it. All three fell, and in each case the root cause was the same. Nobody had written down precisely what the attacker was allowed to do and what would count as a break, so nobody could check the design against it.

Modern cryptography replaces that habit with a recipe. First write a formal **definition** of security, then **prove** that the scheme meets it, under an explicitly stated assumption such as "factoring large numbers is hard". A definition has two parts, and together they are called a **security model**: the attacker's **goal** (what counts as a win) and the attacker's **power** (what the attacker may observe and ask for). This chapter builds both parts and then packages them into the tool every later chapter uses, the security game.

**Prerequisites:** [the ladder of attacks](/what-cryptography-does#attack-models), [the security parameter](/secret-writing-and-the-security-mindset#key-sizes), and [negligible probabilities](/probability-for-cryptographers#negligible) with [the union bound](/probability-for-cryptographers#union-bound).

## What counts as a break {#goals}

> [!DEFINITION] Encryption scheme
> A symmetric encryption scheme is three algorithms. $\mathsf{Gen}$ outputs a key $k$. $\mathsf{Enc}_k(m)$ turns a message $m$ into a ciphertext $c$, possibly using fresh random coins. $\mathsf{Dec}_k(c)$ returns the message. Correctness requires $\mathsf{Dec}_k(\mathsf{Enc}_k(m)) = m$ for every key and message.

An attacker who sees ciphertexts might aim for any of four goals. They form a ladder, from the most ambitious to the most modest (Figure 1).

1. **Total break.** The attacker outputs the key $k$. Every past and future ciphertext under that key is then readable.
2. **Message recovery.** Given $c = \mathsf{Enc}_k(m)$, the attacker finds $m$ without learning $k$.
3. **Partial information.** The attacker learns some non-trivial fact about $m$: its first bit, its length, whether it contains the word "attack", whether it equals yesterday's message.
4. **Distinguishing.** The attacker picks two messages $m_0$ and $m_1$, is handed $c = \mathsf{Enc}_k(m_b)$ for a hidden bit $b$, and guesses $b$ correctly with probability noticeably above $1/2$.

![Four boxes stacked from top to bottom: total break, output the key k; message recovery, find m from c; partial information, learn any fact about m; distinguishing, tell Enc(m0) from Enc(m1). Arrows labelled implies join each box to the next one down. A side arrow runs from strongest at the top to weakest at the bottom, and the bottom box is highlighted with the note that a secure scheme must stop even the weakest goal.](figures/goals-ladder.svg)

*Figure 1. The four attack goals. Reaching any goal gives every goal below it.*

Each goal implies the next one down. The key decrypts the message, the message reveals every fact about itself, and a single fact such as the first bit tells $m_0$ from $m_1$ whenever the two messages differ in that bit. Read in the other direction, this chain is the reason definitions are written against distinguishing. A scheme that stops the weakest goal automatically stops all the stronger ones, so one definition covers the whole ladder.

The modest goals are real breaks. Suppose the plaintexts are sealed bids whose top bit says whether the bid exceeds a million. An attacker who guesses that bit correctly 51% of the time, when the base rate is 50%, has learned something the ciphertext was supposed to hide, and repeated over many auctions that small edge becomes money. Keeping the key secret is therefore far from enough; a scheme is broken as soon as its ciphertexts leak anything about the plaintext beyond what the attacker already knew.

<Quiz id="q1" />

## A secret key with a visible leak {#leaks}

Two small examples show schemes whose keys survive while their messages do not.

**ECB mode.** AES encrypts blocks of 16 bytes. The simplest way to encrypt a longer message, electronic codebook (ECB) mode, cuts it into blocks and encrypts each block on its own under the same key. Encryption is then a fixed function of the block, so equal plaintext blocks give equal ciphertext blocks (Figure 2). A message with blocks $m_1, m_2, m_1, m_3$ encrypts to $c_1, c_2, c_1, c_3$, and anyone can see that blocks 1 and 3 match. Nothing about the key leaks. Encrypt a bitmap image this way, however, and every run of identical pixels becomes a run of identical ciphertext blocks, so the outline of the picture survives; the well-known demonstration uses a picture of a penguin. The [first chapter of the series](/what-cryptography-does#ecosystem) showed this leak in a short program.

![Four plaintext blocks m1, m2, m1, m3 each pass through their own box E with the same key k and come out as c1, c2, c1, c3. The two equal plaintext blocks and the two equal ciphertext blocks share a highlight colour.](figures/ecb-blocks.svg)

*Figure 2. ECB: the key stays secret, but repeated blocks stay visible.*

**The reused XOR key.** A cipher that encrypts as $c = m \oplus k$ with the same key every time falls to a single known pair: from $(m, c)$ the attacker computes $k = m \oplus c$ and then decrypts every other ciphertext. The one-time pad uses the same formula and is perfectly secure, because its key is fresh for every message and so a known pair says nothing about the next one. [Vigenère's cipher](/secret-writing-and-the-security-mindset#vigenere) fell for the opposite reason: its short key repeats along the message, and repeated key material is exactly what Kasiski's attack exploits.

There is a second, equivalent way to phrase "the ciphertext reveals nothing", called the **simulation paradigm** and developed by Goldreich among others. Compare the real world, where the attacker sees $\mathsf{Enc}_k(m)$, with an ideal world where it sees something that carries no information about $m$ at all. The scheme is secure when whatever the attacker computes in the real world could have been computed, equally well, in the ideal world. The definitions of protocols such as zero-knowledge proofs are usually written in this style; for encryption, the game below is simpler to work with.

**Other primitives have other goals.** The encryption ladder does not transfer to every tool. For a message authentication code or a digital signature the goals, strongest first, are key recovery, **universal forgery** (producing a valid tag for any message the attacker names), **selective forgery** (for a message chosen in advance) and **existential forgery** (for at least one new message, perhaps meaningless). A secure MAC must resist even existential forgery. For a hash function the goals are finding a **preimage** of a given digest, a **second preimage** of a given input, or any **collision**. Each list again runs from hard to easy for the attacker, and definitions again target the easiest item.

<Quiz id="q2" />

## The attacker's powers as oracles {#models}

The [first chapter of the series](/what-cryptography-does#attack-models) ranked four attack models by what the attacker can see. In a formal definition each power becomes an **oracle**, a box the attacker may query as often as its running time allows.

| Model | The attacker gets | As an oracle |
|---|---|---|
| Ciphertext only (COA) | ciphertexts | none |
| Known plaintext (KPA) | pairs $(m_i, c_i)$ it did not choose | samples of random pairs |
| Chosen plaintext (CPA) | $\mathsf{Enc}_k(m_i)$ for $m_i$ of its choice | an encryption oracle |
| Chosen ciphertext (CCA) | also $\mathsf{Dec}_k(c_j)$ for $c_j$ of its choice | encryption and decryption oracles |

The models are nested. A ciphertext-only attacker is a known-plaintext attacker that asks for zero pairs, and a known-plaintext attacker can be simulated by a chosen-plaintext attacker that picks its messages at random. Security against a stronger model therefore implies security against every weaker one. Practice sets the bar at chosen-plaintext security as a minimum and chosen-ciphertext security wherever possible, because the stronger powers turn up in ordinary systems.

- **Known plaintext** is almost free. Email headers, the fixed layout of an HTTP request and the magic bytes at the start of a PDF or PNG file are predictable plaintext in nearly every ciphertext.
- **Chosen plaintext** happens whenever the attacker can make the system encrypt something: a web application that encrypts users' search queries, or an email client that encrypts incoming mail under S/MIME or PGP, encrypts whatever the attacker sends it.
- **Chosen ciphertext** happens whenever a system reacts visibly to a modified ciphertext. A TLS server that returned one error for bad padding and a different one for a bad MAC told the attacker something about the decryption of every ciphertext it was sent.

That last behaviour is a **padding oracle**. Vaudenay showed in 2002 that for CBC mode, an oracle that answers only "padding valid" or "padding invalid" is enough to decrypt any ciphertext, one byte at a time, without the key. A scheme proved secure only against chosen-plaintext attacks has no defence against it, which is why the definitions of the next chapter include a decryption oracle.

<Quiz id="q3" />

## WEP: a design for the wrong attacker {#wep}

WEP, the encryption in the original IEEE 802.11 Wi-Fi standard, is the textbook case of a scheme built against too weak an attacker. Each packet was encrypted with the stream cipher RC4 under the key $\mathit{IV} \,\|\, K$: a 24-bit initialisation vector sent in the clear with the packet, followed by a 40-bit key $K$ shared by everyone on the network and almost never changed. The designers seem to have pictured an eavesdropper with ciphertexts only.

Real attackers had more, and each extra power broke something.

- **Repeated IVs.** There are only $2^{24} \approx 16.8$ million IVs. Borisov, Goldberg and Wagner pointed out in 2001 that a busy access point sending 1500-byte packets at 11 Mbit/s goes through all of them in about 5 hours, and a repeat comes far sooner when IVs are random: by the [birthday bound](/probability-for-cryptographers#birthday), after about $\sqrt{\pi N/2} \approx 5134$ packets for $N = 2^{24}$. Two packets with the same IV share the same RC4 keystream, which is the reused XOR key of the previous section.
- **Known plaintext.** Packets begin with predictable headers (ARP, IP), and an attacker can send a packet to the network and watch it go out encrypted. Either way it gets plaintext and ciphertext pairs.
- **Key recovery.** Fluhrer, Mantin and Shamir showed in 2001 that RC4's key schedule leaks information about the key when the first key bytes are known and related, as WEP's IVs are. A purely passive listener who collects enough packets recovers the shared key itself, the top of the ladder in Figure 1.

The program below checks its RC4 against a published test vector, measures how soon random IVs repeat, and then uses one packet the attacker can predict to read another packet sent under the same IV.

<details><summary>Full program: RC4, IV repeats and keystream reuse</summary>

```python title="wep_iv.py"
# WEP's 24-bit IV: RC4 checked against RFC 6229, how soon random IVs repeat,
# and what a repeat gives away. A toy for learning; RC4 and WEP are broken.
import math
import random


def rc4(key, n):                           # n keystream bytes
    S, j = list(range(256)), 0
    for i in range(256):                   # key schedule
        j = (j + S[i] + key[i % len(key)]) % 256
        S[i], S[j] = S[j], S[i]
    out, i, j = [], 0, 0
    for _ in range(n):                     # output
        i = (i + 1) % 256
        j = (j + S[i]) % 256
        S[i], S[j] = S[j], S[i]
        out.append(S[(S[i] + S[j]) % 256])
    return bytes(out)


# RFC 6229: 40-bit key 0102030405, keystream bytes 0 to 15
assert rc4(bytes([1, 2, 3, 4, 5]), 16).hex() == "b2396305f03dc027ccc3524a0a1118a8"

N, rng = 2 ** 24, random.Random(2026)      # 2^24 IVs; seeded generator
firsts = []
for trial in range(200):                   # send packets with random IVs
    seen = set()
    while (iv := rng.randrange(N)) not in seen:
        seen.add(iv)
    firsts.append(len(seen) + 1)           # the packet that reused an IV
print(f"IV space: {N} values")
print(f"first repeat, average of 200 trials: {sum(firsts) / 200:.0f} packets")
print(f"birthday estimate sqrt(pi N / 2): {math.sqrt(math.pi * N / 2):.0f}")

# Two packets under one IV share a keystream; one known packet reveals the other
wep_key, iv = rng.randbytes(5), bytes([0, 0, 7])
known = b"ARP reply: 192.168.1.1 is here"   # a packet the attacker can predict
secret = b"PIN for the door lock is 4712!"   # same length, unknown to the attacker
ks = rc4(iv + wep_key, len(known))         # WEP's RC4 key is IV || shared key
c1, c2 = bytes(a ^ b for a, b in zip(known, ks)), bytes(a ^ b for a, b in zip(secret, ks))
print("recovered:", bytes(a ^ b ^ p for a, b, p in zip(c1, c2, known)).decode())
```

</details>

```text output-of="wep_iv"
IV space: 16777216 values
first repeat, average of 200 trials: 5254 packets
birthday estimate sqrt(pi N / 2): 5134
recovered: PIN for the door lock is 4712!
```

The average over 200 simulated networks, 5254 packets, sits close to the birthday estimate. The last line needs neither the key nor any cryptanalysis: XORing the two ciphertexts cancels the shared keystream and leaves $m_1 \oplus m_2$, and the known $m_1$ peels off. The lesson WEP teaches is to define security against the strongest attacker the deployment could plausibly face, before any design work begins.

<Quiz id="q4" />

## The computational view of security {#principles}

Ad-hoc confidence ("I tried hard and could not break it") failed at Bletchley Park against Enigma, failed for Netscape's export-grade SSL, and failed for WEP. Modern definitions rest instead on four principles.

1. **The adversary is an algorithm.** No assumption is made about its strategy. A theorem about "every adversary" covers attacks nobody has thought of yet.
2. **Efficient means probabilistic polynomial time (PPT).** The number of steps the adversary takes is at most some polynomial in $\lambda$, and it may toss coins. This is a generous allowance: an algorithm that takes $\lambda^{10}$ steps counts as efficient, although no one could run it at realistic sizes.
3. **Secure means every efficient adversary has negligible success.** The definition quantifies over all PPT adversaries, so the designer does not have to anticipate particular attacks.
4. **Security is conditional.** Each theorem says "if problem X is hard, the scheme is secure", for a well-studied X such as factoring, discrete logarithms or a lattice problem. An unconditional proof is out of reach for now, because it would show that P ≠ NP: if P = NP, the question "is there a key consistent with these known plaintext pairs?" is in NP, and an efficient algorithm could then find the key.

> [!DEFINITION] PPT algorithm
> An algorithm is **probabilistic polynomial time** if there is a polynomial $p$ such that on every input of length $n$ it halts within $p(n)$ steps, whatever its random coins turn out to be.

Conditional security has a useful side effect: it is **falsifiable**. If someone finds a fast factoring algorithm, the theorems say exactly which schemes are affected and which are not. "I could not break it" offers no such map.

Why not demand security against every adversary, however slow? Shannon proved in 1949 that [perfect secrecy](/secret-writing-and-the-security-mindset#shannon) requires a key at least as long as the message it protects. Allowing the adversary only polynomial time is what lets a 128-bit key protect gigabytes.

## The security parameter in unary {#security-parameter}

Every scheme takes a **security parameter** $\lambda$ (some texts write $\kappa$ or $n$), and honest algorithms and adversaries alike are measured against it. Setting $\lambda = 128$ means aiming at 128-bit security: no adversary running for about $2^{128}$ steps should win. AES-128, the collision resistance of SHA-256 and elliptic curves over fields of about 256 bits sit at this level.

The key generator is written $\mathsf{Gen}(1^\lambda)$, where $1^\lambda$ is a string of $\lambda$ ones: the security parameter in **unary**. This looks odd but solves a real problem. Running time is measured against the length of the input, and $1^\lambda$ has length $\lambda$, so "polynomial in the input length" means "polynomial in $\lambda$". If $\mathsf{Gen}$ received $\lambda$ in binary instead, its input would be only about $\log_2 \lambda$ bits long: for $\lambda = 128$, the 8 bits of 10000000. An algorithm allowed time polynomial in 8, say $8^2 = 64$ steps, could not even write down a 128-bit key. Unary input gives honest algorithms the time they need.

| Security level | Symmetric key | RSA modulus |
|---|---|---|
| 128 bits | AES-128 | 3072 bits |
| 192 bits | AES-192 | 7680 bits |
| 256 bits | AES-256 | 15360 bits |

The table, from NIST's key-management guidance, shows that the same $\lambda$ needs very different key sizes. The best attack on AES is essentially trying every key, so a 128-bit key gives 128 bits. Factoring falls to the number field sieve, which runs in sub-exponential time, so an RSA modulus must be 3072 bits long before factoring costs about $2^{128}$ operations.

<Quiz id="q5" />

## Security as a game {#game}

A **security game** turns a definition into an experiment that can be run, at least in principle. Two parties take part: a **challenger**, who plays the honest system and holds its secrets, and an **adversary** $\mathcal{A}$, the attacker. The game decides at the end whether the adversary won.

> [!DEFINITION] Security game
> A security game has five parts.
> 1. **Initialisation.** The challenger runs $\mathsf{Gen}(1^\lambda)$ and sets up any secret state.
> 2. **Query phase.** The adversary may call the oracles the model allows; the challenger answers.
> 3. **Challenge.** The challenger produces the object the adversary must attack.
> 4. **Guess.** The adversary outputs its answer.
> 5. **Winning predicate.** A fixed rule decides whether the answer wins; the game outputs 1 for a win and 0 otherwise.

> [!DEFINITION] Advantage
> The **advantage** of $\mathcal{A}$ is $\mathrm{Adv}(\mathcal{A}) = \bigl|\Pr[\mathsf{Game}(\mathcal{A}) = 1] - \text{baseline}\bigr|$, where the probability is over the key, the challenger's coins and the adversary's coins, and the baseline is the win probability of an adversary that ignores everything it sees.

The game behind encryption security is the **indistinguishability game** (Figure 3). The challenger generates $k \leftarrow \mathsf{Gen}(1^\lambda)$. The adversary outputs two messages $m_0, m_1$ of equal length. The challenger picks $b \xleftarrow{\text{\textdollar}} \{0,1\}$, meaning a bit chosen uniformly at random, and sends $c^* = \mathsf{Enc}_k(m_b)$. The adversary outputs a guess $b'$ and wins when $b' = b$. An adversary that ignores $c^*$ and flips a coin wins with probability exactly $1/2$, so the baseline is $1/2$ and

$$
\mathrm{Adv}(\mathcal{A}) = \Bigl|\Pr[b' = b] - \tfrac{1}{2}\Bigr|.
$$

![Two columns, the challenger on the left and the adversary on the right, time running down. The challenger generates k from Gen of 1 to the lambda. Dashed arrows carry optional queries and answers. The adversary sends m0 and m1 of equal length. The challenger picks a hidden bit b and returns c star, the encryption of m sub b. More dashed queries may follow. The adversary sends its guess b prime, and the challenger outputs 1 when b prime equals b.](figures/ind-game.svg)

*Figure 3. The indistinguishability game. Dashed arrows are the oracle queries the attack model allows.*

The messages must have equal length because most schemes reveal the length of what they encrypt; without the rule, the adversary would win by sending one short and one long message. An advantage of 0 means the ciphertext is useless to the adversary, and the largest possible advantage, $1/2$, means it always wins. The name of a game says which oracles the query phase offers: IND-EAV for an eavesdropper with none, IND-CPA with an encryption oracle, IND-CCA with decryption too. A few conventions apply throughout. The challenger's secrets are hidden from the adversary, which sees only what the oracles and the challenge give it; the adversary may use randomness; and only its total running time is restricted, so it may split its work between phases however it likes.

## Playing the game against the one-time pad {#otp-game}

Take the one-time pad with $\lambda = 4$, so every key and every message is a string of 4 bits, and $\mathsf{Enc}_k(m) = m \oplus k$. One run of the game might go as follows. The challenger draws $k = 1011$. The adversary chooses $m_0 = 0000$ and $m_1 = 1111$. The challenger's hidden bit is $b = 1$, so it sends

$$
c^* = 1111 \oplus 1011 = 0100.
$$

The adversary guesses $b' = 0$, and since $b' \ne b$ it loses this run. A single run says nothing about the advantage, which is a probability over all keys and coins. The program below computes it exactly by trying every key and both values of $b$. It also tries every deterministic adversary for this message pair, which is a table assigning a guess to each of the 16 possible values of $c^*$: there are $2^{16}$ such tables.

```python title="ind_game.py"
# The indistinguishability game against the one-time pad with 4-bit keys.
# A toy for learning; real systems use a vetted cryptography library.
from fractions import Fraction

LAM = 4
KEYS = range(2 ** LAM)                     # every 4-bit key, each equally likely


def pr_win(m0, m1, guess):                 # exact Pr[b' = b] over every key and bit
    wins = sum(guess((m1 if b else m0) ^ k) == b for k in KEYS for b in (0, 1))
    return Fraction(wins, 2 * len(KEYS))


m0, m1, k, b = 0b0000, 0b1111, 0b1011, 1   # one run of the game
c = (m1 if b else m0) ^ k                  # Enc_k(m_b) = m_b XOR k
print(f"k = {k:04b}, b = {b}, c* = {c:04b}; A guesses 0 and loses")
for bit, m in ((0, m0), (1, m1)):
    print(f"b = {bit}: c* takes {len({m ^ key for key in KEYS})} distinct values")

# a deterministic adversary is a table: one guessed bit for each of the 16 c*
advs = {pr_win(m0, m1, lambda x, t=t: (t >> x) & 1) - Fraction(1, 2)
        for t in range(2 ** 16)}
print(f"adversaries tried: {2 ** 16}, advantages seen:", *sorted(advs))
```

```text output-of="ind_game"
k = 1011, b = 1, c* = 0100; A guesses 0 and loses
b = 0: c* takes 16 distinct values
b = 1: c* takes 16 distinct values
adversaries tried: 65536, advantages seen: 0
```

Whichever bit the challenger picks, $c^*$ runs through all 16 strings, once each, as the key varies. The distribution of $c^*$ is uniform in both cases, so nothing the adversary computes from it can depend on $b$, and every one of the 65536 adversaries has advantage exactly 0. This argument never mentions running time, so the one-time pad is perfectly indistinguishable even against unbounded adversaries.

ECB fails the same game badly. The adversary sends $m_0 = X \| X$ and $m_1 = X \| Y$, two blocks each, and answers $b' = 0$ exactly when the two ciphertext blocks are equal. The next program builds a toy 16-byte block cipher, uses it in ECB mode on the four-block message of Figure 2, and plays the game 1000 times with a fresh key each time.

<details><summary>Full program: a toy block cipher in ECB mode, and the game</summary>

```python title="ecb_game.py"
# ECB mode over a toy 16-byte block cipher, then the distinguishing game.
# A toy for learning; real systems use AES from a vetted cryptography library.
import hashlib
import hmac
import random

# HMAC-SHA256 against RFC 4231, test case 2, before using it as a round function
tag = hmac.new(b"Jefe", b"what do ya want for nothing?", hashlib.sha256).hexdigest()
assert tag == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"


def f(key, i, half):                       # round function: 8 bytes of HMAC-SHA256
    return hmac.new(key, bytes([i]) + half, hashlib.sha256).digest()[:8]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def encrypt_block(key, x):                 # a 4-round Feistel network on 16 bytes
    left, right = x[:8], x[8:]
    for i in range(4):
        left, right = right, xor(left, f(key, i, right))
    return left + right


def decrypt_block(key, y):                 # the same rounds run backwards
    left, right = y[:8], y[8:]
    for i in reversed(range(4)):
        left, right = xor(right, f(key, i, left)), left
    return left + right


def ecb(key, msg):                         # every block on its own, same key
    return [encrypt_block(key, msg[j:j + 16]) for j in range(0, len(msg), 16)]


rng = random.Random(2026)                  # seeded, so every run prints the same
key = rng.randbytes(16)
m1, m2, m3 = b"PAY ALICE  100.0", b"PAY BOB    250.0", b"PAY CAROL   75.0"
blocks = ecb(key, m1 + m2 + m1 + m3)
assert all(decrypt_block(key, c) == m for c, m in zip(blocks, (m1, m2, m1, m3)))
print("ciphertext blocks:", " ".join(c[:4].hex() + ".." for c in blocks))
print("block 1 equals block 3:", blocks[0] == blocks[2])

# A sends m0 = X|X and m1 = X|Y and guesses 0 exactly when the halves match
X, Y, RUNS, wins = b"A" * 16, b"B" * 16, 1000, 0
for _ in range(RUNS):
    k, b = rng.randbytes(16), rng.randrange(2)
    c0, c1 = ecb(k, X + (Y if b else X))
    wins += (0 if c0 == c1 else 1) == b
print(f"games won: {wins} of {RUNS}, advantage {abs(wins / RUNS - 1 / 2)}")
```

</details>

```text output-of="ecb_game"
ciphertext blocks: 50a016af.. f906570a.. 50a016af.. f4f501f6..
block 1 equals block 3: True
games won: 1000 of 1000, advantage 0.5
```

The adversary wins every game, so its advantage is the maximum, $1/2$, although the key never leaves the challenger. The adversary did not even need an oracle, so ECB is not IND-EAV secure.

## Baselines and how to read an advantage {#baselines}

The baseline depends on the game. Where the adversary guesses a hidden bit, coin flipping wins half the time; where it must produce something new, such as a forged tag or a hash collision, an adversary that does nothing never wins.

| Game | Baseline | Advantage |
|---|---|---|
| IND-EAV, IND-CPA, IND-CCA | $1/2$ | $\lvert\Pr[\text{win}] - 1/2\rvert$ |
| PRG distinguishing | $1/2$ | $\lvert\Pr[D(G(s)) = 1] - \Pr[D(r) = 1]\rvert$ |
| PRF or PRP distinguishing | $1/2$ | $\lvert\Pr[D^{F_k} = 1] - \Pr[D^{f} = 1]\rvert$ |
| Forgery (EUF-CMA, sEUF-CMA) | $0$ | $\Pr[\text{forge}]$ |
| Collision resistance | $0$ | $\Pr[\text{collision}]$ |

The forgery, PRG and PRF games belong to later chapters; the table shows that every one of them fits the same five-part shape. Two misreadings are common. An advantage of $1/2$ in an indistinguishability game means the adversary wins with probability 1, which is total failure for the scheme. An advantage of 0.4 in a forgery game means forgeries succeed 40% of the time. And an advantage is never read off one run: the one-time-pad adversary above lost its run and still has advantage 0, and it would have the same advantage had it won.

<Quiz id="q6" />

## Randomised adversaries and game hopping {#hopping}

An adversary may flip coins $r$. Fixing the coins to a particular value $r$ gives a deterministic adversary $\mathcal{A}_r$, and since the win probability of $\mathcal{A}$ is the average of the win probabilities of the $\mathcal{A}_r$,

$$
\mathrm{Adv}(\mathcal{A}) \le \mathop{\mathbb{E}}_r\bigl[\mathrm{Adv}(\mathcal{A}_r)\bigr] \le \max_r \mathrm{Adv}(\mathcal{A}_r).
$$

Some fixed $r^*$ does at least as well as the randomised adversary on average. This is why impossibility results, like the one-time-pad program that only examined deterministic tables, may assume a deterministic adversary. The argument shows that a good $r^*$ exists without saying how to find it, and that limits its use: a reduction that runs $\mathcal{A}$ as a subroutine usually has to supply $\mathcal{A}$'s coins itself, and cannot simply assume it knows the best ones.

Most proofs do not analyse the real game in one step. They move through a sequence of games, a technique Shoup laid out in 2004 that builds on the game-based approach of Bellare and Rogaway from 1993. $\mathsf{Game}_0$ is the real game. Each next game makes one small change, such as replacing a pseudorandom value by a truly random one, and the last game $\mathsf{Game}_n$ is one no adversary can win beyond the baseline. Writing $p_i$ for the adversary's win probability in $\mathsf{Game}_i$, the triangle inequality gives

$$
|p_0 - p_n| \le \sum_{i=1}^{n} |p_{i-1} - p_i|,
$$

so if each hop changes the win probability negligibly, the real advantage is negligible. The [difference lemma](/probability-for-cryptographers#difference-lemma) and [hybrid arguments](/probability-for-cryptographers#hybrids) are the usual ways to bound a single hop.

## Efficient adversaries {#ppt}

Why limit the adversary to polynomial time at all? An adversary allowed $2^\lambda$ steps tries every key and breaks nearly every scheme, so the only schemes left standing would be information-theoretic ones like the one-time pad, with keys as long as the data. Polynomial time also matches reality, since a fixed computer does a number of steps polynomial in the size of what it processes, and it is what makes proofs work: a reduction turns a PPT adversary into a PPT algorithm for a hard problem, and that contradicts the assumption only if both run in polynomial time.

Oracle access is written $\mathcal{A}^{\mathcal{O}_1, \mathcal{O}_2}$. Each query and its answer count toward the adversary's running time, so a PPT adversary makes at most polynomially many queries. Concrete security statements track the number of queries $q$ separately, for example "advantage at most $q^2/2^{128}$".

> [!DEEPER] Going deeper
> **Non-uniform adversaries.** A uniform adversary is one algorithm for every $\lambda$. A non-uniform adversary also receives an advice string $a_\lambda$ of polynomial length that may differ for each $\lambda$, such as a precomputed table for that key size. Non-uniform adversaries are strictly stronger as a class, since the advice can encode answers that no single efficient algorithm computes. Definitions stay meaningful when they are allowed, and standard reductions carry the advice along, so a proof against uniform adversaries usually works for non-uniform ones too.
>
> **Strict and expected time.** Adversaries are normally strictly polynomial time: the bound holds for every choice of coins. Some reductions are only expected polynomial time, for instance when they repeat a step until a random event occurs (rejection sampling). The average number of repetitions is small, but no fixed bound holds for every run.

## Negligible advantage {#negligible}

The [previous chapter](/probability-for-cryptographers#negligible) defined a negligible function as one that eventually drops below every inverse polynomial. Written with the threshold made explicit, $\mathsf{negl}: \mathbb{N} \to \mathbb{R}_{\ge 0}$ is **negligible** when for every $c$ there is an $N_c$ such that $\mathsf{negl}(\lambda) < \lambda^{-c}$ for all $\lambda > N_c$.

The functions $2^{-\lambda}$ and $2^{-\sqrt{\lambda}}$ are negligible; $1/\lambda$ and $\lambda^{-100}$ are not (for $\lambda^{-100}$, the definition fails at $c = 101$). The second negligible function shows why the threshold matters. The plot in Figure 4 covers $\lambda$ from 1 to 50, and there $2^{-\sqrt{\lambda}}$ lies above the non-negligible $\lambda^{-2}$ the whole time.

![A plot with lambda from 1 to 50 across and the base-2 logarithm down, from 2 to the 0 at the top to 2 to the minus 16 at the bottom. 2 to the minus lambda is a straight line that leaves the bottom at lambda 16. 1 over lambda and lambda to the minus 2 fall slowly. 2 to the minus root lambda bends down slowly and stays above lambda to the minus 2 throughout.](figures/negl-plot.svg)

*Figure 4. Two negligible functions (blue) and two that are not (red). Being negligible is about the long run.*

```python title="negl.py"
# 2^-sqrt(lam) is negligible, but it needs a large lam before it drops below
# lam^-c. Work with base-2 logarithms to avoid tiny floating-point numbers.
import math


def log2s(lam):                            # log2 of each function at lam
    return {"2^-lam": -lam, "2^-sqrt(lam)": -math.sqrt(lam),
            "lam^-2": -2 * math.log2(lam), "1/lam": -math.log2(lam)}


for lam in (16, 50, 128):
    row = ", ".join(f"{f} = 2^{v:.1f}" for f, v in log2s(lam).items())
    print(f"lam = {lam}: {row}")

for c in (1, 2, 3, 4):                     # N_c: after it, 2^-sqrt(lam) < lam^-c
    # sqrt(lam) <= c log2(lam), squared to stay exact at powers of two
    n_c = max(lam for lam in range(2, 20000) if lam <= (c * math.log2(lam)) ** 2)
    print(f"c = {c}: 2^-sqrt(lam) < lam^-{c} for every lam > {n_c}")

above = all(-math.sqrt(lam) > -2 * math.log2(lam) for lam in range(2, 51))
print("2^-sqrt(lam) > lam^-2 for every lam from 2 to 50:", above)
```

```text output-of="negl"
lam = 16: 2^-lam = 2^-16.0, 2^-sqrt(lam) = 2^-4.0, lam^-2 = 2^-8.0, 1/lam = 2^-4.0
lam = 50: 2^-lam = 2^-50.0, 2^-sqrt(lam) = 2^-7.1, lam^-2 = 2^-11.3, 1/lam = 2^-5.6
lam = 128: 2^-lam = 2^-128.0, 2^-sqrt(lam) = 2^-11.3, lam^-2 = 2^-14.0, 1/lam = 2^-7.0
c = 1: 2^-sqrt(lam) < lam^-1 for every lam > 16
c = 2: 2^-sqrt(lam) < lam^-2 for every lam > 256
c = 3: 2^-sqrt(lam) < lam^-3 for every lam > 853
c = 4: 2^-sqrt(lam) < lam^-4 for every lam > 1897
2^-sqrt(lam) > lam^-2 for every lam from 2 to 50: True
```

Each threshold $N_c$ exists, which is all the definition asks, but they grow quickly: $2^{-\sqrt{\lambda}}$ passes below $\lambda^{-2}$ only after $\lambda = 256$. Even at $\lambda = 128$ it is about $2^{-11.3}$, larger than $\lambda^{-2} = 2^{-14}$. Asymptotic definitions say which functions eventually win; concrete parameters need the actual numbers.

Negligible functions earn their place in definitions through two closure properties.

> [!THEOREM] Closure of negligible functions
> If $\mathsf{negl}_1$ and $\mathsf{negl}_2$ are negligible and $p$ is a polynomial, then (i) $\mathsf{negl}_1 + \mathsf{negl}_2$ is negligible and (ii) $p \cdot \mathsf{negl}_1$ is negligible.

> [!PROOF]
> (i) Fix $c$. Both functions are eventually below $\lambda^{-(c+1)}$, so beyond the larger of the two thresholds their sum is below $2\lambda^{-(c+1)}$, which is less than $\lambda^{-c}$ once $\lambda > 2$.
>
> (ii) Fix $c$. For large $\lambda$ the polynomial satisfies $p(\lambda) \le \lambda^d$ for some $d$. Take $\lambda$ beyond the threshold where $\mathsf{negl}_1(\lambda) < \lambda^{-(c+d)}$; then $p(\lambda) \cdot \mathsf{negl}_1(\lambda) < \lambda^d \cdot \lambda^{-(c+d)} = \lambda^{-c}$.

Together they justify the union bound in proofs. If an adversary makes polynomially many queries and each one triggers a bad event with negligible probability, the chance that any bad event happens is at most a polynomial times a negligible function, which is negligible. The same reasoning lets a proof add up polynomially many game hops.

> [!DEFINITION] Secure scheme
> A scheme is **secure** for a given game if every PPT adversary $\mathcal{A}$ has advantage $\mathrm{Adv}(\mathcal{A}) \le \mathsf{negl}(\lambda)$ for some negligible function $\mathsf{negl}$.

<Quiz id="q7" />

## How small is negligible in practice {#concrete}

At $\lambda = 128$ a typical bound is an advantage of $2^{-128}$. An attack that succeeds with probability $2^{-128}$ per attempt needs on the order of $2^{128}$ attempts before it is expected to succeed once. A machine making $2^{60}$ attempts per second, far beyond any computer today, would need

$$
\frac{2^{128}}{2^{60}} = 2^{68} \text{ s} \approx 9.4 \times 10^{12} \text{ years},
$$

which is about 680 times the 13.8-billion-year age of the universe.

A non-negligible advantage is a different matter. An advantage of $1/128$ at $\lambda = 128$ points to a structural flaw, because an attack that succeeds with probability $1/\lambda$ per attempt can be repeated on fresh instances. After 640 independent attempts, five times $\lambda$, the chance that every one fails is

$$
\Bigl(1 - \tfrac{1}{128}\Bigr)^{640} \approx 0.0066,
$$

so the attack almost surely succeeds within $O(\lambda)$ attempts.

<Quiz id="q8" />

## An exercise: a cipher that adds a checksum {#exercise}

A designer takes the one-time pad on 8-bit messages and appends one extra bit to each ciphertext, the parity of the message (1 when the message has an odd number of 1 bits), so that the receiver can detect transmission errors. The ciphertext is $\mathsf{Enc}_k(m) = (m \oplus k,\ \mathrm{parity}(m))$. The key is still fresh for every message and still never leaks. Find an adversary in the indistinguishability game, without oracles, and its advantage.

> [!SOLUTION] Show solution
> 1. Choose $m_0 = 00000000$ (parity 0) and $m_1 = 00000001$ (parity 1). The two messages have equal length, as the game requires.
> 2. On receiving $c^* = (x, p)$, output $b' = p$.
> 3. The parity bit equals $b$ in every run, so $\Pr[b' = b] = 1$.
> 4. The advantage is $|1 - 1/2| = 1/2$, the maximum. The scheme falls to the weakest goal of Figure 1, by leaking one bit of partial information, while the key stays perfectly safe.

The [next chapter](/indistinguishability-and-unforgeability) gives the indistinguishability game its full set of oracles, connects it with semantic security, and writes the matching game for forging MACs and signatures.

## Sources {#sources}

- Shannon, "Communication Theory of Secrecy Systems", *Bell System Technical Journal* 28, 1949.
- Goldreich, *Foundations of Cryptography, Volume 1: Basic Tools*, Cambridge University Press, 2001.
- Bellare and Rogaway, "Random Oracles are Practical: A Paradigm for Designing Efficient Protocols", ACM CCS 1993.
- Shoup, "Sequences of Games: A Tool for Taming Complexity in Security Proofs", IACR ePrint 2004/332.
- Vaudenay, "Security Flaws Induced by CBC Padding: Applications to SSL, IPSEC, WTLS...", EUROCRYPT 2002.
- Fluhrer, Mantin and Shamir, "Weaknesses in the Key Scheduling Algorithm of RC4", SAC 2001.
- Borisov, Goldberg and Wagner, "Intercepting Mobile Communications: The Insecurity of 802.11", MobiCom 2001.
- IEEE Std 802.11, 1999 edition, "Wireless LAN Medium Access Control (MAC) and Physical Layer (PHY) Specifications", the clause on Wired Equivalent Privacy.
- NIST SP 800-57 Part 1 Rev. 5, *Recommendation for Key Management*, 2020.
- NIST FIPS 197, *Advanced Encryption Standard*, 2001.
- RFC 4231, "Identifiers and Test Vectors for HMAC-SHA-224, HMAC-SHA-256, HMAC-SHA-384, and HMAC-SHA-512", 2005.
- RFC 6229, "Test Vectors for the Stream Cipher RC4", 2011.
- Planck Collaboration, "Planck 2018 results. VI. Cosmological parameters", *Astronomy & Astrophysics* 641, A6, 2020.
