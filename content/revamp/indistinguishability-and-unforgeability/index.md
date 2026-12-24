---
title: "Indistinguishability and Unforgeability: IND-EAV, IND-CPA, IND-CCA and EUF-CMA"
slug: "indistinguishability-and-unforgeability"
date: "2026-12-24"
updated: "2026-12-24"
description: "The standard security definitions for encryption and authentication: the eavesdropper, chosen-plaintext and chosen-ciphertext games, how they relate, and existential and strong unforgeability for MACs and signatures, each with the attack that shows why the definition is shaped the way it is."
tags: [cryptography, ind-cpa, ind-cca, semantic-security, padding-oracle, euf-cma, mac, digital-signatures]
series: "cryptography"
series_order: 11
teaches: [crypto-semantic-security, crypto-ind-eav, crypto-ind-cpa, crypto-deterministic-encryption-fails-cpa, crypto-real-or-random, crypto-multi-message-security, crypto-ind-cca, crypto-cca1-vs-cca2, crypto-padding-oracle, crypto-security-notion-hierarchy, crypto-mac-syntax, crypto-euf-cma, crypto-forgery-goals, crypto-signature-euf-cma, crypto-seuf-cma, crypto-one-time-mac]
mentions: [one-time-pad, ecb-mode, cbc-mode, ctr-mode, pkcs7-padding, length-extension, hmac, textbook-rsa, elgamal, authenticated-encryption, hybrid-argument, security-games]
prerequisites: [security-games]
merged_from: []
---

The [previous chapter](/security-games) turned "secure" into a game: a challenger runs the scheme, an adversary plays, and the scheme is secure when no efficient adversary does noticeably better than a trivial strategy. That framework leaves one question open. Which game? An encryption scheme can resist someone who only listens and still collapse against someone who can get chosen messages encrypted, and a tag can be hard to forge on a message of the attacker's choosing while easy to forge on some random message.

This chapter fixes the games that the rest of the course uses. For confidentiality they are the eavesdropper, chosen-plaintext and chosen-ciphertext games; for integrity they are existential and strong unforgeability under chosen-message attack. Each definition comes with an attack, usually run as a short Python program, that explains why the definition takes its shape.

## Semantic security and indistinguishability {#semantic-security}

What should a ciphertext hide? Goldwasser and Micali gave the first precise answer in 1982 under the name **semantic security**: whatever an efficient adversary can compute about the plaintext from the ciphertext, it could also compute without the ciphertext. Formally, for every adversary there must be a simulator, a second machine that sees only public facts such as the plaintext's length, which computes any function of the plaintext about as well, up to a negligible difference.

The intuition is right, but a proof must build a simulator for every adversary and every function, which is heavy going. In 1984 Goldwasser and Micali proved semantic security equivalent to a simpler condition: the adversary picks two messages, sees the encryption of one, and cannot tell which. Cryptographers prove this **indistinguishability** condition, and the course uses it throughout. Its three standard variants differ in what else the adversary may do.

## The eavesdropper game: IND-EAV {#ind-eav}

The weakest attacker is passive and sees one ciphertext. Figure 1, read with its solid arrows only, shows the game.

> [!DEFINITION] IND-EAV
> The challenger runs $k \leftarrow \mathsf{Gen}$. The adversary $\mathcal{A}$ outputs two messages $m_0, m_1$ with $|m_0| = |m_1|$. The challenger picks a hidden bit $b$ uniformly from $\{0, 1\}$ and returns $c^* = \mathsf{Enc}_k(m_b)$. The adversary outputs a guess $b'$. Its advantage is
> $$\mathrm{Adv}^{\text{IND-EAV}}(\mathcal{A}) = \left|\Pr[b' = b] - \tfrac{1}{2}\right|,$$
> and the scheme is IND-EAV secure if this is negligible for every efficient $\mathcal{A}$.

![Two lanes, challenger on the left and adversary on the right, time running down. The challenger generates k. Dashed blue arrows for encryption queries and dashed orange arrows for decryption queries may come first. The adversary sends m0 and m1 of equal length; the challenger picks b and returns c star, the encryption of m b. More dashed queries may follow, decryption only for c different from c star. The adversary sends its guess b prime and wins if it equals b. A legend says solid arrows belong to every game, blue dashed ones to IND-CPA and IND-CCA, orange dashed ones to IND-CCA only.](figures/ind-games.svg)

*Figure 1. The three indistinguishability games in one picture. IND-EAV uses only the solid arrows.*

The baseline is $\tfrac{1}{2}$ because an adversary that flips a coin is right half the time. The adversary chooses the messages, so a scheme is secure only if *every* pair is hard to tell apart, including the pair most convenient for the attacker.

**Why the lengths must match.** Practical encryption reveals plaintext length. Without the condition $|m_0| = |m_1|$, the adversary would submit a one-byte and a one-megabyte message and read $b$ off the ciphertext size, so no practical scheme could be secure. The condition is a deliberate concession that hides a real leak: Chen, Wang, Wang and Zhang showed in 2010 that the sizes of encrypted web responses often reveal which page a user opened or what a user typed into a web form. Hiding length means padding every message to a fixed size, which wastes bandwidth, so protocols leave it to the applications that need it.

**The one-time pad wins outright.** With a uniform key as long as the message, $c^* = k \oplus m_b$ is a uniformly random string whichever $b$ was chosen. The ciphertext then carries no information about $b$, and every adversary, even one with unlimited computing time, has advantage exactly $0$.

The one-time pad is deterministic, since for a fixed key the same message always gives the same ciphertext. That is harmless here, because the adversary sees only one ciphertext under the key; the trouble with determinism starts when it sees two.

<Quiz id="q1" />

## Chosen plaintexts: IND-CPA {#ind-cpa}

Real attackers rarely just listen. A web server encrypts cookies, form fields and search terms that a user, or a script the attacker planted in the user's browser, partly controls. A disk encrypts files that an attacker may have emailed to the victim. Two attacks on TLS, BEAST and CRIME, worked exactly this way: attacker-controlled data was encrypted next to a secret cookie, and the attacker learned the cookie from the resulting ciphertexts: from their blocks in BEAST, from their lengths in CRIME. The chosen-plaintext game gives the adversary this power in its cleanest form.

> [!DEFINITION] IND-CPA
> The IND-EAV game, with one addition: the adversary may query an encryption oracle $\mathsf{Enc}_k(\cdot)$ on messages of its choice, as often as it likes (polynomially many times), both before choosing $m_0, m_1$ and after receiving $c^*$.

Queries before the challenge let the adversary probe the scheme; queries after it let the adversary encrypt candidates and compare them with $c^*$. That second use already breaks a whole class of schemes.

> [!THEOREM] Deterministic encryption is not IND-CPA secure
> Every deterministic encryption scheme that keeps no state between calls loses the IND-CPA game with advantage $\tfrac{1}{2}$.

> [!PROOF]
> Let the adversary choose any two different messages $m_0 \ne m_1$ of equal length, receive $c^*$, and ask the oracle for $c_0 = \mathsf{Enc}_k(m_0)$. It outputs $b' = 0$ if $c^* = c_0$ and $b' = 1$ otherwise. If $b = 0$, then $c^*$ and $c_0$ are the same deterministic encryption of $m_0$, so they are equal and the guess is right. If $b = 1$, then $c^* = \mathsf{Enc}_k(m_1)$, which differs from $c_0$ because decryption must recover different messages from them. The adversary wins with probability $1$, so its advantage is $\tfrac{1}{2}$, with one query and a single comparison.

The consequence shapes every practical scheme. To resist chosen-plaintext attacks, encryption must be **randomised**, drawing fresh randomness on every call, or **stateful**, keeping a counter that never repeats. CBC mode uses a random initialisation vector (IV) and CTR mode a nonce, so that encrypting the same message twice gives different ciphertexts except with negligible probability.

ECB mode, which encrypts each block independently with the block cipher $E_k$, is deterministic and stateless, so the theorem applies. It fails even without a single oracle query. The adversary submits a two-block $m_0 = A \| A$ and $m_1 = A \| B$ with $A \ne B$, and outputs $0$ exactly when the two blocks of $c^*$ are equal. If $b = 0$, both blocks are $E_k(A)$. If $b = 1$, they are $E_k(A)$ and $E_k(B)$, which differ because $E_k$ is a permutation. The guess is always right and the advantage is again $\tfrac{1}{2}$. Since the attack makes no query, ECB is not even IND-EAV secure once messages are longer than one block.

The program below plays both attacks 1000 times each against ECB and against a randomised CTR mode, each game with a fresh key and a fresh hidden bit. Both modes run on a toy 8-byte block cipher, a four-round Feistel network built from HMAC-SHA-256, whose code is in the box under the program. The cipher is for learning only; real systems use AES from a vetted library.

```python title="cpa_games.py"
import random
from toycipher import B, encrypt_block, xor

rng = random.Random(2026)                  # seeded, so every run prints the same

def ecb(key, m):                           # deterministic and stateless
    return b"".join(encrypt_block(key, m[i:i + B]) for i in range(0, len(m), B))

def ctr(key, m):                           # randomised: a fresh nonce per call
    n = rng.getrandbits(64)
    pad = b"".join(encrypt_block(key, ((n + i) % 2**64).to_bytes(B, "big"))
                   for i in range(len(m) // B))
    return n.to_bytes(B, "big") + xor(m, pad)

def query_attack(enc, challenge):          # one oracle query on m0
    m0, m1 = b"A" * B, b"B" * B
    return 0 if challenge(m0, m1) == enc(m0) else 1

def ecb_attack(enc, challenge):            # no oracle query at all
    c = challenge(b"A" * 2 * B, b"A" * B + b"B" * B)
    return 0 if c[-2 * B:-B] == c[-B:] else 1

for scheme in (ecb, ctr):
    for adv in (query_attack, ecb_attack):
        wins = 0
        for _ in range(1000):
            key, b = rng.randbytes(16), rng.randrange(2)
            enc = lambda m: scheme(key, m)
            wins += adv(enc, lambda m0, m1: enc((m0, m1)[b])) == b
        print(f"{scheme.__name__} vs {adv.__name__}: won {wins}/1000, "
              f"advantage {abs(wins / 1000 - 0.5):.3f}")
```

<details><summary>The toy block cipher</summary>

```python title="toycipher.py"
"""A toy 8-byte block cipher: a 4-round Feistel network whose round function
is HMAC-SHA-256 under the key. For learning only; real systems use AES from a
vetted library."""
import hashlib
import hmac

B = 8                                    # block size in bytes


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def _f(key, rnd, half):                  # round function: 4 bytes out
    return hmac.new(key, bytes([rnd]) + half, hashlib.sha256).digest()[:4]


def encrypt_block(key, block):
    left, right = block[:4], block[4:]
    for rnd in range(4):
        left, right = right, xor(left, _f(key, rnd, right))
    return left + right


def decrypt_block(key, block):
    left, right = block[:4], block[4:]
    for rnd in reversed(range(4)):
        left, right = xor(right, _f(key, rnd, left)), left
    return left + right


if __name__ == "__main__":
    key = bytes(range(16))
    for m in (b"8 bytes!", bytes(B), b"\xff" * B):
        assert decrypt_block(key, encrypt_block(key, m)) == m
    print("decrypt(encrypt(m)) == m for 3 test blocks")
```

</details>

```text output-of="cpa_games"
ecb vs query_attack: won 1000/1000, advantage 0.500
ecb vs ecb_attack: won 1000/1000, advantage 0.500
ctr vs query_attack: won 511/1000, advantage 0.011
ctr vs ecb_attack: won 481/1000, advantage 0.019
```

Against ECB both adversaries win every game. Against CTR they win about half the time, like a coin: the fresh nonce makes $c^*$ differ from the oracle's answer whatever $b$ is, so both attacks always guess $1$. The leftover advantages are sampling noise, since with 1000 games the win fraction has standard deviation $\sqrt{0.25/1000} \approx 0.016$.

<Quiz id="q2" />

## Real-or-random and many messages {#real-or-random}

Two variants of the CPA game appear often in proofs.

In the **real-or-random** game, the adversary hands over one message $m$ and gets back $\mathsf{Enc}_k(m)$ or $\mathsf{Enc}_k(r)$, where $r$ is a fresh uniform string of the same length, and it must say which. The two-message game above is called **left-or-right** in this context. The two are equivalent up to a factor of 2 in the advantage: a left-or-right adversary with advantage $\varepsilon$ gives a real-or-random adversary with advantage at least $\varepsilon/2$, and the converse loses nothing. A factor of 2 keeps a negligible advantage negligible.

In the **multi-message** game, the adversary may ask for up to $q$ challenges, each a pair $(m_0^{(i)}, m_1^{(i)})$, and every challenge is answered with the same hidden bit $b$. One ciphertext changing at a time gives a chain of $q + 1$ games, from "all left" to "all right", and the [hybrid argument](/probability-for-cryptographers#hybrids) bounds the end-to-end gap by the sum of the $q$ neighbouring gaps. Each neighbouring gap is the advantage of a one-challenge adversary $\mathcal{B}$ that embeds its own challenge at the changed position and answers the other positions with its encryption oracle. So

$$\mathrm{Adv}^{\text{IND-CPA-}q}(\mathcal{A}) \le q \cdot \mathrm{Adv}^{\text{IND-CPA}}(\mathcal{B}).$$

For polynomial $q$ the bound stays negligible, so one-challenge security implies many-message security. In concrete terms the factor $q$ is a real loss: if every single-challenge adversary of a given running time has advantage at most $2^{-80}$, one that sees $2^{20}$ (about a million) ciphertexts may reach $2^{-60}$.

<Quiz id="q3" />

## Chosen ciphertexts: IND-CCA {#ind-cca}

The strongest standard attacker can also get ciphertexts of its choice decrypted. This sounds generous, but servers do it constantly: they decrypt whatever arrives and react to the result, by processing a request, returning an error, or taking longer.

> [!DEFINITION] IND-CCA (IND-CCA2)
> The IND-CPA game, plus a decryption oracle $\mathsf{Dec}_k(\cdot)$, available before and after the challenge, with one restriction: the adversary may not ask for $\mathsf{Dec}_k(c^*)$.

The restriction is necessary, since otherwise the adversary submits $c^*$, reads $m_b$ and wins every time. It forbids only the exact string $c^*$. A ciphertext that differs from $c^*$ in a single bit, or $c^*$ with an extra block appended, is a legal query. For a scheme that is not CCA secure, such a modified ciphertext often decrypts to something closely related to $m_b$, and the adversary learns $b$ from it.

Schemes whose ciphertexts can be changed into encryptions of related messages are called **malleable**. Textbook ElGamal, a public-key scheme taught later in the course, encrypts $m$ as $(g^r, m h^r)$, and anyone can double the second component to get $(g^r, 2 m h^r)$, a valid encryption of $2m$, without the key. A CCA adversary submits that modified pair, receives $2m_b$ and halves it.

> [!EXAMPLE] Doubling an ElGamal plaintext
> Work modulo the prime $p = 23$ with $g = 5$ and private key $x = 6$, so the public value is $h = 5^6 \bmod 23 = 8$. Encrypting $m = 3$ with randomness $r = 4$ gives $(g^r, m h^r) = (4, 6)$. The attacker sends $(4, 12)$ instead. Decryption divides the second component by $c_1^x = 4^6 \bmod 23 = 2$ and returns $12 \cdot 2^{-1} \bmod 23 = 6$, which is $2 \cdot 3$.

A decryption oracle can be far narrower than "decrypt anything" and still be fatal: the [next section](#padding-oracle) shows that a server reporting only whether the padding was valid leaks enough to read the whole message.

**Lunchtime and adaptive attacks.** The original chosen-ciphertext definition, due to Naor and Yung, allowed decryption queries only before the challenge. It is called **CCA1**, or a lunchtime attack: an employee uses a colleague's decryption device during the lunch hour, then later intercepts a target ciphertext but no longer has the device. Rackoff and Simon's stronger **CCA2** allows queries after the challenge as well, and "IND-CCA" usually means this version. The difference matters in practice, because the padding-oracle attack makes its queries after seeing the target. Reaching CCA2 normally requires authenticated encryption, which rejects every modified ciphertext before decrypting it.

<Quiz id="q4" />

## A padding oracle in action {#padding-oracle}

CBC mode decrypts a block $c_1$ that follows the IV as $m_1 = D_k(c_1) \oplus IV$, where $D_k$ is the block cipher's inverse. Before encrypting, the sender pads the message to a whole number of blocks with PKCS#7 padding: if $n$ bytes are missing, it appends $n$ copies of the byte $n$, so a message two bytes short of a block ends in `02 02`. After decrypting, the receiver checks the padding and strips it. Suppose the receiver reports, by an error message or a timing difference, whether the padding was valid. Vaudenay showed in 2002 that this single bit lets an attacker decrypt any ciphertext.

The attacker keeps $c_1$ and replaces the IV with a block $IV'$ of its choice. The receiver computes $m' = I \oplus IV'$, where $I = D_k(c_1)$ is the same intermediate block as before. The attacker tries all 256 values $g$ for the last byte of $IV'$. When the padding is reported valid, the last byte of $m'$ is almost certainly `01`, so the last byte of $I$ is $g \oplus \texttt{01}$, and XORing that with the last byte of the real IV gives the last plaintext byte. Figure 2 shows one such query.

![The attacker keeps block c1 and sends it with a chosen IV prime whose last byte is the guess g. The server decrypts c1 to the intermediate block I, XORs it with IV prime to get m prime, and checks the padding of m prime. Only the answer, yes or no, goes back to the attacker. A note says that a yes means m prime almost always ends in the byte 0x01, so the last byte of I is g XOR 0x01, which the attacker can then compute.](figures/padding-oracle.svg)

*Figure 2. One padding-oracle query. The server decrypts honestly and reveals one bit.*

"Almost certainly" has one exception. If the second-to-last byte of $m'$ happens to be `02`, a last byte of `02` is valid too. The attacker rules this out by changing the second-to-last byte of $IV'$ and asking again: true `01` padding stays valid, the lucky `02 02` does not. With the last byte of $I$ known, the attacker fixes the final byte of $IV'$ to make $m'$ end in `02` and searches the second-to-last byte for a valid `02 02`, and so on up to a full block of `08`s. Each byte costs at most 256 guesses, so $n$ bytes cost at most $256n$ queries, plus a few extra queries for the `02 02` check. The core of the attack:

```python id="padding-core"
def server(iv2, c):        # answers only "padding valid?" (PKCS#7)
    global queries
    queries += 1
    m = xor(decrypt_block(key, c), iv2)
    return 1 <= m[-1] <= B and m[-m[-1]:] == bytes([m[-1]]) * m[-1]

inter = bytearray(B)       # D_k(c1), learned from the last byte backwards
for p in range(1, B + 1):
    pos = B - p
    for g in range(256):
        iv2 = bytearray(B)
        iv2[pos + 1:] = bytes(x ^ p for x in inter[pos + 1:])
        iv2[pos] = g
        if server(bytes(iv2), c1):
            if p == 1:                 # rule out a lucky ...02 02 ending
                iv2[pos - 1] ^= 1
                if not server(bytes(iv2), c1):
                    continue
            inter[pos] = g ^ p
            break
```

<details><summary>Full program</summary>

```python title="padding_oracle.py"
import random
from toycipher import B, encrypt_block, decrypt_block, xor

rng = random.Random(7)
key, iv = rng.randbytes(16), rng.randbytes(B)          # the server's secret key
pad = lambda m: m + bytes([B - len(m) % B]) * (B - len(m) % B)
c1 = encrypt_block(key, xor(pad(b"BID 42"), iv))       # the intercepted (IV, c1)
queries = 0

def server(iv2, c):        # answers only "padding valid?" (PKCS#7)
    global queries
    queries += 1
    m = xor(decrypt_block(key, c), iv2)
    return 1 <= m[-1] <= B and m[-m[-1]:] == bytes([m[-1]]) * m[-1]

inter = bytearray(B)       # D_k(c1), learned from the last byte backwards
for p in range(1, B + 1):
    pos = B - p
    for g in range(256):
        iv2 = bytearray(B)
        iv2[pos + 1:] = bytes(x ^ p for x in inter[pos + 1:])
        iv2[pos] = g
        if server(bytes(iv2), c1):
            if p == 1:                 # rule out a lucky ...02 02 ending
                iv2[pos - 1] ^= 1
                if not server(bytes(iv2), c1):
                    continue
            inter[pos] = g ^ p
            break

plain = xor(inter, iv)
print(f"recovered {plain!r} with {queries} queries (bound 256*{B} = {256 * B})")
assert plain == pad(b"BID 42")
```

</details>

The secret is a sealed bid, the 6-byte message `BID 42`, padded with `02 02` to fill one 8-byte block of the toy cipher. The attacker never touches the key:

```text output-of="padding_oracle"
recovered b'BID 42\x02\x02' with 1034 queries (bound 256*8 = 2048)
```

The run used 1034 queries, about half the worst case of $256 \cdot 8 = 2048$, since on average the right guess turns up halfway through each search. CBC under a fresh random IV meets IND-CPA whenever its block cipher is secure, so this attack lies outside the CPA game altogether. It is a chosen-ciphertext attack, and it shows why IND-CPA is too weak once decryption errors are observable.

<Quiz id="q5" />

## How the notions relate {#hierarchy}

> [!THEOREM] The confidentiality hierarchy
> IND-CCA implies IND-CPA, and IND-CPA implies IND-EAV. Neither implication reverses.

The forward direction is immediate from the games. A CPA adversary is a CCA adversary that never uses its decryption oracle, so a scheme that defeats all CCA adversaries defeats all CPA adversaries. In the same way, an eavesdropper is a CPA adversary that makes no queries.

To show that an implication does not reverse, it is enough to exhibit one scheme that meets the weaker notion and fails the stronger.

- **EAV does not give CPA.** The one-time pad with its key reused for every message is deterministic and stateless. It is IND-EAV secure, since a single ciphertext is uniform, and by the theorem in the [IND-CPA section](#ind-cpa) it is not IND-CPA secure.
- **CPA does not give CCA.** Take any IND-CPA scheme and define $\mathsf{Enc}'_k(m) = \mathsf{Enc}_k(m) \| 0$, appending one bit. Decryption $\mathsf{Dec}'$ returns $\mathsf{Dec}_k(c)$ on $c \| 0$, but on any input ending in $1$ it returns the key $k$. A CPA adversary never meets $\mathsf{Dec}'$, and an extra constant bit cannot help it, so $\mathsf{Enc}'$ is still IND-CPA. A CCA adversary queries the decryption oracle on $0^n \| 1$, which is legal because it differs from $c^*$, which ends in $0$. It receives $k$ and decrypts $c^*$ itself.

![Three boxes stacked: IND-CCA at the top labelled strongest, IND-CPA in the middle, IND-EAV at the bottom labelled weakest. Solid arrows labelled implies point down from each box to the one below. Crossed-out dashed arrows point up between them. Beside the upper one: CBC is IND-CPA, yet a padding oracle breaks it. Beside the lower one: a reused one-time pad is IND-EAV, yet fails IND-CPA.](figures/hierarchy.svg)

*Figure 3. Each notion implies the one below it, and real schemes separate them.*

These separating schemes are contrived on purpose, to keep the proofs short. Real schemes show the same gaps: CBC mode meets IND-CPA and falls to a padding oracle (Figure 3), and textbook ElGamal meets IND-CPA under a standard assumption yet is malleable, as the doubling example showed, so it fails IND-CCA.

## Message authentication codes {#macs}

Confidentiality does not stop an attacker from changing a message. In CTR mode, flipping a ciphertext bit flips the same plaintext bit, so an attacker who knows that a payment message says `PAY 100` can turn it into `PAY 900` without learning the key. The receiver needs **integrity**, a guarantee that the message was not changed, and **authentication**, a guarantee that it came from someone holding the key. A message authentication code provides both.

> [!DEFINITION] Message authentication code
> A MAC is three algorithms. $\mathsf{Gen}(1^\lambda)$ outputs a key $k$. $\mathsf{Mac}_k(m)$ outputs a tag $t$; it may be deterministic, as HMAC and CBC-MAC are, or randomised. $\mathsf{Vrfy}_k(m, t)$ outputs $1$ (accept) or $0$ (reject). Correctness requires $\mathsf{Vrfy}_k(m, \mathsf{Mac}_k(m)) = 1$ for every key and message.

A deterministic MAC is verified by recomputing the tag and comparing. A MAC says nothing about secrecy, since the message travels in the clear beside its tag; a channel that needs both properties uses **authenticated encryption**, which pairs encryption with a MAC or builds both into one design.

## Existential unforgeability: EUF-CMA {#euf-cma}

> [!DEFINITION] EUF-CMA for MACs
> The challenger runs $k \leftarrow \mathsf{Gen}$. The adversary may ask a tagging oracle for $t_i = \mathsf{Mac}_k(m_i)$ on messages $m_1, \dots, m_q$ of its choice; let $Q = \{m_1, \dots, m_q\}$. It then outputs a pair $(m^*, t^*)$ and wins if
> $$\mathsf{Vrfy}_k(m^*, t^*) = 1 \quad\text{and}\quad m^* \notin Q.$$
> The MAC is EUF-CMA secure if $\Pr[\text{win}]$ is negligible for every efficient adversary.

![Two lanes, challenger on the left and adversary on the right. The challenger generates k. Inside a dashed box labelled repeat q times, the adversary sends a message m i, the challenger adds it to Q and returns the tag t i equal to Mac k of m i. The adversary then sends m star and t star. The challenger's lane says it wins if the tag verifies and m star is not in Q. A note below says that in the signature game the challenger first sends pk, the oracle is Sign with sk, and the adversary checks signatures itself with pk.](figures/mac-game.svg)

*Figure 4. The EUF-CMA game for a MAC, and how the signature game differs.*

The condition $m^* \notin Q$ rules out replaying a pair the oracle produced, since an old message with its genuine tag is no forgery. (Replay is a real threat, which protocols handle with sequence numbers or timestamps outside the MAC.) There is no hidden bit, so the baseline is $0$ and the advantage is the probability of winning.

The name lists the adversary's goal and its power. **Existential** means the adversary wins with a valid tag on *any* new message, possibly a meaningless one it picked for convenience. **Chosen-message attack** means it chooses which messages get tagged. Security against such a weak goal under such a strong attack is a strong guarantee. The goals form a ladder, from hardest for the attacker to easiest:

| Goal | The attacker can |
|---|---|
| Key recovery (total break) | find the key, then tag anything |
| Universal forgery | tag any message it is given, without the key |
| Selective forgery | tag one target message fixed before it sees any tags |
| Existential forgery | tag some message it has not queried, chosen at the end |

Ruling out the bottom rung rules out every rung above it. Selective security is easier to prove, and some signature proofs establish only that. A reduction can then guess the target message in advance, which turns a selective proof into an existential one at the price of a factor $1/|\mathcal{M}|$ in the advantage, where $\mathcal{M}$ is the message space. That is affordable only when the message space is small or the assumption has room to spare.

**A MAC that falls at once.** Let the key be a random 8-byte string and define $\mathsf{Mac}_k(m) = k \oplus m$ for 8-byte messages. One query reveals everything: from $t_1 = k \oplus m_1$, the adversary computes $k = t_1 \oplus m_1$ and tags any message as $t^* = t_1 \oplus m_1 \oplus m^* = k \oplus m^*$. Two tags also satisfy $t_1 \oplus t_2 = m_1 \oplus m_2$, a linear relation; a secure MAC needs structure far from linear. The program plays the forgery 1000 times against this MAC and against HMAC-SHA-256 cut to 8 bytes, with a fresh key in each game. Its last part counts keys for the one-time MAC of the [last section](#one-time-mac).

```python title="mac_games.py"
import hashlib, hmac, random

rng = random.Random(11)
xor_mac = lambda k, m: bytes(a ^ b for a, b in zip(k, m))
hmac_mac = lambda k, m: hmac.new(k, m, hashlib.sha256).digest()[:8]

def adversary(tag):                  # one tagging query, then a forgery
    m1 = b"pay $010"
    t1 = tag(m1)
    m_star = b"pay $990"             # a message never queried
    return m_star, bytes(a ^ b ^ c for a, b, c in zip(t1, m1, m_star)), {m1}

for name, mac in (("XOR MAC", xor_mac), ("HMAC-SHA-256/64", hmac_mac)):
    wins = 0
    for _ in range(1000):
        k = rng.randbytes(8)
        m_star, t_star, Q = adversary(lambda m: mac(k, m))
        wins += m_star not in Q and hmac.compare_digest(mac(k, m_star), t_star)
    print(f"{name}: {wins}/1000 forgeries accepted")

p, m1, a, b = 101, 17, 23, 58        # one-time MAC t = a*m + b mod p
t1 = (a * m1 + b) % p
keys = [(x, y) for x in range(p) for y in range(p) if (x * m1 + y) % p == t1]
hits = {sum((x * m + y) % p == t for x, y in keys)
        for m in range(p) if m != m1 for t in range(p)}
print(f"t1 = {t1}; keys left after one tag: {len(keys)}; "
      f"keys behind any new (m*, t*): {sorted(hits)}")
```

```text output-of="mac_games"
XOR MAC: 1000/1000 forgeries accepted
HMAC-SHA-256/64: 0/1000 forgeries accepted
t1 = 45; keys left after one tag: 101; keys behind any new (m*, t*): [1]
```

The same adversary that always beats the XOR MAC never beats HMAC.

A MAC game can also give the adversary a verification oracle, so that it may test candidate forgeries before committing to one. For MACs this changes little: a forger that makes $q$ verification queries can be turned into one that makes none by guessing which query will succeed, losing at most a factor of $q$.

<Quiz id="q6" />

## Why $H(k \| m)$ is not a MAC {#length-extension}

Hashing the key with the message looks like a natural MAC, $\mathsf{Mac}_k(m) = H(k \| m)$ with SHA-256, yet it fails EUF-CMA. SHA-256 follows the Merkle-Damgård design. It pads the input, cuts it into 64-byte blocks and feeds them one by one through a compression function, and the digest is the whole internal state after the last block. Holding $t = H(k \| m)$ and knowing the lengths of $k$ and $m$, an attacker loads $t$ as the state and keeps hashing. The result is $H(k \| m \| \mathit{pad} \| m')$ for any suffix $m'$, where $\mathit{pad}$ is the padding SHA-256 appended to $k \| m$, which depends only on the length. The message $m \| \mathit{pad} \| m'$ was never queried, so this is an existential forgery, and with a suffix such as `&admin=true` a damaging one. The hardware series chapter on [hashes and MACs](/hashes-macs-and-lightweight-aead#length-extension) runs this **length-extension attack** on a real SHA-256.

HMAC blocks the attack by nesting two hashes, $H(k_2 \| H(k_1 \| m))$ with two keys derived from $k$. The inner digest, the state an attacker would load, is hashed again under $k_2$ before release, so the visible tag cannot be extended into another tag.

## Signatures and the textbook RSA forgeries {#signatures}

A MAC needs a shared key, so whoever can verify a tag can also create one. A **digital signature** separates the two roles. $\mathsf{KeyGen}$ outputs a public key $pk$ and a secret key $sk$; $\mathsf{Sign}_{sk}(m)$ outputs a signature $\sigma$; anyone can run $\mathsf{Vrfy}_{pk}(m, \sigma)$. Only the holder of $sk$ can sign, and everyone can check, which is what a certificate authority needs when it signs TLS certificates and what a developer needs when signing a software release.

The EUF-CMA game for signatures is the MAC game with two changes, shown at the bottom of Figure 4. The challenger first gives the adversary $pk$, and the oracle signs with $sk$. A verification oracle would be pointless, since the adversary holds $pk$ and can verify any candidate itself. It wins with a valid $\sigma^*$ on a message it never asked to have signed.

**Textbook RSA signatures** sign by $\sigma = m^d \bmod n$ and verify by checking $\sigma^e \equiv m \pmod n$. They are not EUF-CMA secure, and two forgeries show why.

1. **Signature first, message second.** Choose any $\sigma^*$ and set $m^* = (\sigma^*)^e \bmod n$. The pair verifies by construction and needs no queries at all. The message is a random-looking number, but existential forgery does not ask for a meaningful message.
2. **Multiplying signatures.** Since $\sigma_1 \sigma_2 = m_1^d m_2^d = (m_1 m_2)^d \bmod n$, the product of two signatures is a signature on $m_1 m_2 \bmod n$. To get a chosen target signed, the attacker writes it as a product of two messages the signer is willing to sign and multiplies the two answers.

The program uses a toy key with $p = 47$, $q = 71$ and $e = 17$, far too small for real use, and tries both forgeries. Its last line signs the hash of each message instead of the message itself.

```python title="rsa_forge.py"
import hashlib

p, q, e = 47, 71, 17                     # a toy key; real keys have 2048+ bits
n, d = p * q, pow(e, -1, (p - 1) * (q - 1))
sign = lambda m: pow(m, d, n)            # textbook RSA: no hashing
verify = lambda m, s: pow(s, e, n) == m % n
print(f"n = {n}, e = {e}, d = {d}")

s_star = 1000                            # forgery 1: pick the signature first
m_star = pow(s_star, e, n)
print(f"no-message forgery: ({m_star}, {s_star}) valid: {verify(m_star, s_star)}")

m1, m2 = 6, 7                            # forgery 2: two queries give a third
s = sign(m1) * sign(m2) % n
print(f"sign(6)*sign(7) % n = {s}, valid on 42: {verify(42, s)}, "
      f"equals sign(42): {s == sign(42)}")

H = lambda m: int.from_bytes(hashlib.sha256(str(m).encode()).digest(), "big") % n
fdh_sign = lambda m: pow(H(m), d, n)     # hash first, then sign
s = fdh_sign(m1) * fdh_sign(m2) % n
print(f"hash-then-sign: product valid on 42: {pow(s, e, n) == H(42)}")
```

```text output-of="rsa_forge"
n = 3337, e = 17, d = 2273
no-message forgery: (2287, 1000) valid: True
sign(6)*sign(7) % n = 84, valid on 42: True, equals sign(42): True
hash-then-sign: product valid on 42: False
```

Choosing $\sigma^* = 1000$ yields a valid signature on 2287, and the signatures on 6 and 7 multiply to 84, the genuine signature on 42. Hashing before signing destroys both tricks: a forger who picks $\sigma^*$ first would need a message whose hash is $(\sigma^*)^e \bmod n$, which is a preimage problem, and hashes do not multiply. Deployed RSA signatures, PKCS#1 v1.5 and PSS, always hash and encode the message first.

<Quiz id="q7" />

## Strong unforgeability {#seuf-cma}

EUF-CMA leaves one door open. If the tagging algorithm is randomised, a message can have many valid tags, and an adversary that produces a *new* tag on a message it already queried has not won, since $m^* \in Q$. **Strong unforgeability** (sEUF-CMA) closes that door: the adversary wins with any valid pair $(m^*, t^*)$ that is not one of the pairs $(m_i, t_i)$ the oracle returned.

For a deterministic MAC with canonical verification, which recomputes the tag and accepts only that value, the two notions coincide: each message has exactly one valid tag, so a new valid pair must carry a new message. In general sEUF-CMA is strictly stronger. Take an EUF-CMA MAC and define $\mathsf{Mac}'_k(m) = \mathsf{Mac}_k(m) \| 0$, with a verifier that ignores the last bit. Forging $\mathsf{Mac}'$ on a new message is as hard as forging $\mathsf{Mac}$, so $\mathsf{Mac}'$ is EUF-CMA, but flipping the last bit of any returned tag gives a fresh valid pair, so it is not sEUF-CMA. That counterexample is itself deterministic; what breaks strong unforgeability is a verifier that accepts two tags for one message.

Strong unforgeability matters wherever an altered tag or signature could be fed back into the system.

- **Encrypt-then-MAC.** The proof that encrypting and then tagging the ciphertext gives IND-CCA security needs sEUF-CMA. If the MAC were merely EUF-CMA, the adversary might alter the challenge's tag, send the altered ciphertext, which differs from $c^*$, to the decryption oracle, and get $m_b$ back.
- **Authenticated key exchange.** Protocols that sign their transcripts must ensure that an attacker cannot produce a second valid transcript by re-randomising a signature.
- **Non-repudiation and transaction identifiers.** Systems that identify a signed transaction by its bytes break if anyone can re-randomise a signature and create a second valid copy of the same transaction.

<Quiz id="q8" />

## One-time MACs without assumptions {#one-time-mac}

Every MAC so far is secure only against efficient adversaries, under assumptions about hash functions or block ciphers. If the key is used for a single message, a MAC can be secure against adversaries with unlimited computing power, just as the one-time pad is for secrecy.

Work modulo a prime $p$. The key is a pair $(a, b)$ chosen uniformly from $\{0, \dots, p-1\}^2$, and

$$\mathsf{Mac}_{(a,b)}(m) = a m + b \bmod p.$$

The family $h_{a,b}(m) = am + b$ is **pairwise independent**: for any two different messages, the pair of tags is uniform over all $p^2$ possibilities. After one query on $m_1$ with answer $t_1$, the adversary knows $b = t_1 - a m_1$, but $a$ is still uniform: for each of the $p$ values of $a$ there is exactly one consistent $b$. A forgery $(m^*, t^*)$ with $m^* \ne m_1$ is valid when $a(m^* - m_1) \equiv t^* - t_1$, and since $m^* - m_1$ is invertible modulo $p$, exactly one value of $a$ satisfies it. The forger therefore succeeds with probability exactly $1/p$, whatever it does.

The last line of the MAC program's output checks this by brute force for $p = 101$, $m_1 = 17$ and the key $(23, 58)$, which tags $m_1$ as 45. Of the $101^2$ keys, 101 agree with that tag, and for every new message and every candidate tag exactly 1 of them makes the forgery valid. With $p$ near $2^{128}$, the chance becomes $2^{-128}$, negligible with no computational assumption. The key must be discarded after one use, because two tags give two linear equations and reveal both $a$ and $b$. Wegman and Carter showed how to stretch this idea to many messages by encrypting the hash with a fresh pad each time, the structure behind GMAC and Poly1305.

## A last exercise: rating a server {#exercise}

A file-upload service encrypts each file with AES-CBC under a random IV, appends HMAC-SHA-256 of the IV and ciphertext, and on download first checks the tag, rejecting the file without decrypting it if the tag is wrong. A tester notices that the error message for a bad tag differs from the one for bad padding. Which notions from this chapter does the design target, and does the error difference break it? How many queries would a padding oracle need for a 3-block file if the tag were checked after decryption instead?

> [!SOLUTION] Show solution
> 1. CBC with a random IV aims at IND-CPA. Adding a MAC over the IV and ciphertext and checking it first is Encrypt-then-MAC, which aims at IND-CCA, provided HMAC-SHA-256 is sEUF-CMA; it is deterministic with canonical verification, so EUF-CMA gives that.
> 2. With the tag checked first, every modified ciphertext fails the tag check and is never decrypted, so the padding error never appears for an attacker's ciphertext. The different messages leak nothing about the plaintext, and the oracle is closed.
> 3. If the padding were checked before the tag, each modified ciphertext would reach the padding check. A 3-block file has $3 \cdot 16 = 48$ bytes, since an AES block is 16 bytes, so the attack needs at most
> $$256 \cdot 48 = 12288$$
> padding queries, plus a few for the `02 02` checks.

The [next chapter](/reduction-proofs) turns the step in the first answer, "the scheme is secure provided HMAC is", into a proof technique: a reduction that converts any adversary against a construction into an adversary against the primitive underneath.

## Sources {#sources}

- Goldwasser and Micali, "Probabilistic Encryption and How to Play Mental Poker Keeping Secret All Partial Information", STOC 1982.
- Goldwasser and Micali, "Probabilistic Encryption", *Journal of Computer and System Sciences* 28, 1984.
- Bellare, Desai, Jokipii and Rogaway, "A Concrete Security Treatment of Symmetric Encryption", FOCS 1997.
- Naor and Yung, "Public-Key Cryptosystems Provably Secure against Chosen Ciphertext Attacks", STOC 1990.
- Rackoff and Simon, "Non-Interactive Zero-Knowledge Proof of Knowledge and Chosen Ciphertext Attack", CRYPTO 1991.
- Vaudenay, "Security Flaws Induced by CBC Padding: Applications to SSL, IPSEC, WTLS...", EUROCRYPT 2002.
- Chen, Wang, Wang and Zhang, "Side-Channel Leaks in Web Applications: a Reality Today, a Challenge Tomorrow", IEEE Symposium on Security and Privacy 2010.
- Goldwasser, Micali and Rivest, "A Digital Signature Scheme Secure Against Adaptive Chosen-Message Attacks", *SIAM Journal on Computing* 17, 1988.
- Bellare and Namprempre, "Authenticated Encryption: Relations among Notions and Analysis of the Generic Composition Paradigm", ASIACRYPT 2000.
- Wegman and Carter, "New Hash Functions and Their Use in Authentication and Set Equality", *Journal of Computer and System Sciences* 22, 1981.
- Krawczyk, Bellare and Canetti, RFC 2104, *HMAC: Keyed-Hashing for Message Authentication*, 1997.
- Housley, RFC 5652, *Cryptographic Message Syntax*, 2009 (the PKCS#7 padding rule).
- Moriarty, Kaliski, Jonsson and Rusch, RFC 8017, *PKCS #1: RSA Cryptography Specifications*, 2016.
- NIST FIPS 180-4, *Secure Hash Standard*, 2015.
