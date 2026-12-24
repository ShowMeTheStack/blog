---
title: "Perfect Secrecy and Stream Ciphers: The One-Time Pad, Shannon's Bound and Keystreams"
slug: "perfect-secrecy-and-stream-ciphers"
date: "2026-12-24"
updated: "2026-12-24"
description: "What it means for a ciphertext to reveal nothing, why the one-time pad achieves it and every such cipher needs a key as long as the message, and how a stream cipher trades that guarantee for a short key, a pseudorandom keystream and a nonce that must not repeat."
tags: [cryptography, perfect-secrecy, one-time-pad, shannon, stream-cipher, pseudorandom-generator, nonce, keystream-reuse]
series: "cryptography"
series_order: 14
teaches: [crypto-perfect-secrecy-definition, crypto-perfect-secrecy-equivalences, crypto-otp-security-proof, crypto-shannon-key-bound, crypto-cost-of-information-theoretic-security, crypto-prg-stream-cipher, crypto-stream-cipher-eav-reduction, crypto-nonce-based-stream-cipher, crypto-nonce-vs-iv, crypto-nonce-strategies, crypto-keystream-reuse, crypto-crib-dragging]
mentions: [crypto-perfect-secrecy, crypto-one-time-pad, crypto-nonce, venona, wep, pptp, beast-attack, quantum-key-distribution, shamir-secret-sharing, chacha20, tls-1-3-record-nonce, wireguard]
prerequisites: [pseudorandomness]
merged_from: []
---

In 1949 Claude Shannon published "Communication Theory of Secrecy Systems" in the Bell System Technical Journal. The paper grew out of a classified report he had finished in 1945, and it followed by a year his paper that founded information theory. Shannon did something no cipher designer before him had done: he defined an unbreakable cipher precisely, as a statement about probabilities, and then proved which ciphers meet the definition and what they must cost. Throughout, he assumed that the enemy knows the system in use, so that only the key is secret.

This chapter follows his argument and then takes the step that modern cryptography takes away from it. The first half defines perfect secrecy, proves that the one-time pad has it, and proves that every cipher with it needs a key at least as long as the message. The second half keeps the pad's structure but replaces the long random key with the output of a [pseudorandom generator](/pseudorandomness), which gives a stream cipher, and then shows how stream ciphers fail when a keystream is used twice. The [history chapter](/secret-writing-and-the-security-mindset#shannon) stated Shannon's results in brief; here they are proved and put to work.

## Secrecy as a statement about probability {#definition}

An encryption scheme is three algorithms. $\mathsf{Gen}$ picks a key from a key space $\mathcal K$, $\mathsf{Enc}$ takes a key and a message from the set $\mathcal M$ of possible messages (the message space) and returns a ciphertext in $\mathcal C$, and $\mathsf{Dec}$ turns a key and a ciphertext back into the message.

To talk about what an eavesdropper learns, treat everything as random. The message is a random variable $M$ with some distribution over $\mathcal M$, called the prior. It describes what the eavesdropper already believes before seeing any traffic: an order to a field unit is far more likely to read "hold position" than to be a poem. The key $K$ is chosen by $\mathsf{Gen}$ independently of $M$, and the ciphertext is the random variable $C = \mathsf{Enc}_K(M)$. After seeing one value $c$ of $C$, the eavesdropper's belief becomes the posterior $\Pr[M = m \mid C = c]$, which Bayes' rule from [probability for cryptographers](/probability-for-cryptographers) computes. Shannon asked that seeing the ciphertext change nothing at all.

> [!DEFINITION] Perfect secrecy
> A scheme $(\mathsf{Gen}, \mathsf{Enc}, \mathsf{Dec})$ with message space $\mathcal M$ is **perfectly secret** if, for every probability distribution of $M$ over $\mathcal M$, every message $m \in \mathcal M$ and every ciphertext $c$ with $\Pr[C = c] > 0$,
>
> $$\Pr[M = m \mid C = c] = \Pr[M = m].$$

Three features of this definition matter later. It holds for every prior, so the scheme cannot count on messages being unpredictable; it has to work even when the eavesdropper is nearly sure what was sent. It places no limit on the eavesdropper: running time, memory and cleverness appear nowhere, because the statement is about probabilities that exist whether or not anyone computes them. And it speaks about a single ciphertext, a point the [next section](#equivalent) returns to.

A two-bit example shows the definition at work. Messages, keys and ciphertexts are the strings $00, 01, 10, 11$, the key is uniform, encryption is bitwise XOR, $c = m \oplus k$, and the prior gives each message probability $1/4$. If Alice sends $00$, the ciphertext is $10$ exactly when the key is $10$, so $\Pr[\mathsf{Enc}_K(00) = 10] = \Pr[K = 10] = 1/4$. If she sends $01$, the ciphertext is $10$ exactly when the key is $11$, again with probability $1/4$. The same holds for every message and every ciphertext: each ciphertext appears with probability $1/4$ whichever message was sent. An eavesdropper who sees $10$ has no reason to favour any message, and the posterior stays at $1/4$ for each.

![Two rows. In the top row the message 00 goes into a box labelled Enc_K, and a bar chart to its right shows the four ciphertexts 00, 01, 10 and 11, each with a bar of height 1/4. The bottom row is the same for the message 01, with four equal bars of 1/4. A note at the bottom says the charts are identical, so the ciphertext hides the message.](figures/same-distribution.svg)

*Figure 1. Under a uniform two-bit key, the ciphertext has the same distribution whichever message goes in.*

## Three equivalent forms {#equivalent}

The definition talks about posteriors, which depend on the prior. Two other forms leave the prior out and ask only how the ciphertext is distributed when the message is fixed, which is much easier to check.

> [!THEOREM] Equivalent forms of perfect secrecy
> For a scheme with message space $\mathcal M$, the following statements are equivalent.
>
> - (i) The scheme is perfectly secret.
> - (ii) For all messages $m_0, m_1 \in \mathcal M$ and every ciphertext $c$, $\Pr[\mathsf{Enc}_K(m_0) = c] = \Pr[\mathsf{Enc}_K(m_1) = c]$, where the probability is over the key alone.
> - (iii) For all messages $m_0, m_1$, the random variables $\mathsf{Enc}_K(m_0)$ and $\mathsf{Enc}_K(m_1)$ have the same distribution.

> [!PROOF]
> Forms (ii) and (iii) say the same thing, since two distributions on $\mathcal C$ are equal exactly when they give every $c$ the same probability. Write $p_m(c) = \Pr[\mathsf{Enc}_K(m) = c]$. Because $K$ is independent of $M$, $p_m(c)$ is also $\Pr[C = c \mid M = m]$, so Bayes' rule reads
>
> $$
> \begin{aligned}
> &\Pr[M = m \mid C = c] \\
> &\quad = \frac{p_m(c)\,\Pr[M = m]}{\Pr[C = c]} .
> \end{aligned}
> $$
>
> From (i) to (ii): take a prior that gives every message positive probability, such as the uniform one. For $c$ with $\Pr[C = c] > 0$, (i) says the left side equals $\Pr[M = m]$, and cancelling it gives $p_m(c) = \Pr[C = c]$, which does not depend on $m$. For $c$ with $\Pr[C = c] = 0$, every $p_m(c)$ is zero. Either way (ii) holds.
>
> From (ii) to (i): call the common value $p(c)$. For any prior, $\Pr[C = c] = \sum_m \Pr[M = m]\, p(c) = p(c)$, and Bayes' rule gives
>
> $$
> \begin{aligned}
> &\Pr[M = m \mid C = c] \\
> &\quad = \frac{p(c)\,\Pr[M = m]}{p(c)} = \Pr[M = m].
> \end{aligned}
> $$

Form (iii) is the one later chapters use. It says that the ciphertext's distribution depends on the key and on nothing else, and it is the eavesdropping game of [the indistinguishability chapter](/indistinguishability-and-unforgeability), IND-EAV, with no limit placed on the adversary. The adversary names two messages, receives an encryption of one of them, and has to say which. Under (iii) the ciphertext it receives has the same distribution in both cases, so no strategy, however slow, guesses correctly with probability other than exactly $1/2$.

The guarantee covers one ciphertext; the definition says nothing about two ciphertexts under the same key. Even the one-time pad fails here: XOR-ing two of its ciphertexts made with one key gives $c_1 \oplus c_2 = m_1 \oplus m_2$, and the key has disappeared from the result. The section on [keystream reuse](#reuse) shows how much that reveals.

<Quiz id="q1" />

## The one-time pad {#otp}

The cipher that meets Shannon's definition is older than the definition. Frank Miller, a Sacramento banker, described it in 1882 as a way to protect telegrams. Gilbert Vernam at AT&T arrived at it independently in 1917 for teleprinters, combining each character of the message tape with a character of a key tape. Joseph Mauborgne of the US Army Signal Corps insisted that the key tape be truly random and that no tape be used twice. Shannon's proof that the system could not be broken came about three decades after Vernam's machine.

> [!DEFINITION] One-time pad
> Fix a length $n$. Messages, keys and ciphertexts are $n$-bit strings, $\mathcal M = \mathcal K = \mathcal C = \{0,1\}^n$.
>
> - $\mathsf{Gen}$ picks $k$ uniformly from all $2^n$ strings.
> - $\mathsf{Enc}_k(m) = m \oplus k$.
> - $\mathsf{Dec}_k(c) = c \oplus k$.

Decryption undoes encryption because XOR is associative, $a \oplus a$ is the all-zero string and $a \oplus 0 = a$:

$$
\begin{aligned}
\mathsf{Dec}_k(\mathsf{Enc}_k(m)) &= (m \oplus k) \oplus k\\
&= m \oplus (k \oplus k) = m.
\end{aligned}
$$

Encryption and decryption are the same function, XOR with $k$, so one routine does both, and applying it twice returns the input. A function with that property is called an involution.

> [!THEOREM] The one-time pad is perfectly secret
> For every $n$, the one-time pad on $n$-bit strings is perfectly secret.

> [!PROOF]
> Fix a message $m$ and a ciphertext $c$. The equation $m \oplus K = c$ holds exactly when $K = m \oplus c$, so
>
> $$\Pr[\mathsf{Enc}_K(m) = c] = \Pr[K = m \oplus c] = 2^{-n}.$$
>
> The right-hand side does not depend on $m$, which is form (ii).

The step that carries the proof is that, for a fixed message, the map $k \mapsto m \oplus k$ is a bijection of $\{0,1\}^n$. Each ciphertext is reached by exactly one key, and a uniform key spreads probability evenly over the ciphertexts. Both halves are needed. The bijection alone is not enough when the key is biased, as the program below shows.

A one-byte example makes the bijection concrete. The letter `i` is $01101001$ in ASCII. With the key $10110100$,

$$
\begin{aligned}
m &= 01101001\\
k &= 10110100\\
c = m \oplus k &= 11011101 .
\end{aligned}
$$

Bob computes $11011101 \oplus 10110100 = 01101001$ and reads `i`. Now suppose an eavesdropper suspects the message was `A`, which is $01000001$. The key $k' = c \oplus m' = 11011101 \oplus 01000001 = 10011100$ turns that message into the same ciphertext, and it is exactly as likely to have been chosen as $k$. Each of the 256 possible bytes has its own key that maps it to $c$, so the ciphertext gives no reason to prefer any of them.

The program checks the definition by listing every case for two-bit messages. It is a toy for learning, as are all the programs in this chapter; real systems use a vetted cryptographic library. To show that the pad works for any prior, it uses a lopsided one: $1/2$, $1/4$, $1/8$ and $1/8$ for the messages $00$ to $11$. It then repeats the calculation with a biased key that is $00$ half the time.

```python title="otp_check.py"
# Perfect secrecy of the 2-bit one-time pad, checked case by case.
# A toy for learning; real systems use a vetted cryptographic library.
from fractions import Fraction as F

MSGS = range(4)                       # 00, 01, 10, 11
prior = [F(1, 2), F(1, 4), F(1, 8), F(1, 8)]   # deliberately uneven


def posteriors(key):                  # key[k] = Pr[K = k]
    for c in MSGS:
        joint = [prior[m] * key[m ^ c] for m in MSGS]  # Pr[M=m, C=c]
        pc = sum(joint)
        post = " ".join(f"{j / pc}" for j in joint)
        print(f"  c={c:02b}  Pr[C=c]={pc}  Pr[M=m|C=c]: {post}")


print("uniform key")
posteriors([F(1, 4)] * 4)
print("biased key")
posteriors([F(1, 2), F(1, 6), F(1, 6), F(1, 6)])
```

```text id="otp-out"
uniform key
  c=00  Pr[C=c]=1/4  Pr[M=m|C=c]: 1/2 1/4 1/8 1/8
  c=01  Pr[C=c]=1/4  Pr[M=m|C=c]: 1/2 1/4 1/8 1/8
  c=10  Pr[C=c]=1/4  Pr[M=m|C=c]: 1/2 1/4 1/8 1/8
  c=11  Pr[C=c]=1/4  Pr[M=m|C=c]: 1/2 1/4 1/8 1/8
biased key
  c=00  Pr[C=c]=1/3  Pr[M=m|C=c]: 3/4 1/8 1/16 1/16
  c=01  Pr[C=c]=1/4  Pr[M=m|C=c]: 1/3 1/2 1/12 1/12
  c=10  Pr[C=c]=5/24  Pr[M=m|C=c]: 2/5 1/5 3/10 1/10
  c=11  Pr[C=c]=5/24  Pr[M=m|C=c]: 2/5 1/5 1/10 3/10
```

With the uniform key every posterior row equals the prior, even though the prior is far from uniform. With the biased key, seeing the ciphertext $00$ raises the probability of the message $00$ from $1/2$ to $3/4$, because the key that maps $00$ to itself is the likeliest one. A pad drawn from a flawed random source therefore leaks information about the message.

**The group does the work.** Nothing in the proof needs XOR in particular. Take any [group](/groups-for-cryptography) $G$, let messages, keys and ciphertexts be elements of $G$, choose the key uniformly and encrypt by $c = m \circ k$. For a fixed $m$ the map $k \mapsto m \circ k$ is again a bijection of $G$, so every ciphertext has probability $1/|G|$ for every message. With $G = \mathbb Z/26\mathbb Z$ and letters as numbers, this is the Vigenère cipher with a random key as long as the message, and it is perfectly secret. The modular form $c = (m + k) \bmod p$ reappears in secret sharing and in information-theoretic MACs. Practice uses XOR because it is fast in hardware and software, works on strings of any length, and is its own inverse.

<Quiz id="q2" />

## The pad in the field {#history}

The pad was used where the stakes justified its logistics. The Washington-Moscow hotline, set up in 1963, encrypted its teleprinter traffic with one-time pads, and the key tapes travelled between the two capitals by diplomatic courier.

The best-known failure shows what the words "one time" protect. In the VENONA project, which ran from 1943 to 1980, American and British analysts read Soviet intelligence cables that should have been unreadable. Under wartime pressure, the Soviet office that produced pad pages had issued some pages twice, so the same key material protected more than one message. About 3,000 messages were decrypted in part or in full, among them cables that exposed the Rosenberg spy ring. None of this work attacked the pad as Shannon defined it; every break came through a page that had been used twice.

## How long the key must be {#shannon-bound}

Shannon measured keys and messages by their entropy $H$, the average number of bits of uncertainty they carry, and proved that perfect secrecy requires

$$H(K) \ge H(M).$$

The key must hold at least as much uncertainty as the message. A uniform $n$-bit key has $H(K) = n$, the most any $n$-bit key can have. Real messages carry much less: English text holds about 1.5 bits of information per character, although each character takes 8 bits to store. The pad spends a full random bit on every message bit regardless. That waste is the price of a guarantee that must hold for every prior, including the uniform one, against an adversary with unlimited computing power. The same inequality explains why reuse fails: two messages under one key would need $H(K) \ge H(M_1, M_2)$, which one key's worth of randomness cannot supply.

The counting version of the bound is the one engineers quote.

> [!THEOREM] Shannon's bound on key size
> If a scheme with key space $\mathcal K$ and message space $\mathcal M$ is perfectly secret, then $|\mathcal K| \ge |\mathcal M|$. For $n$-bit messages, the key must be at least $n$ bits long.

> [!PROOF]
> Suppose $|\mathcal K| < |\mathcal M|$. Use the uniform prior, so every message has positive probability, and fix a ciphertext $c$ with $\Pr[C = c] > 0$. Let
>
> $$\mathcal M(c) = \{\mathsf{Dec}_k(c) : k \in \mathcal K\}$$
>
> be the set of messages that $c$ can decrypt to. Each key contributes one message, so $|\mathcal M(c)| \le |\mathcal K| < |\mathcal M|$, and some message $m^*$ lies outside $\mathcal M(c)$. No key encrypts $m^*$ to $c$, because by correctness $\mathsf{Enc}_k(m^*) = c$ would give $\mathsf{Dec}_k(c) = m^*$. Hence $\Pr[\mathsf{Enc}_K(m^*) = c] = 0$. Since $\Pr[C = c] > 0$, some other message $m'$ has $\Pr[\mathsf{Enc}_K(m') = c] > 0$, and form (ii) fails.

The argument is pure counting, an instance of the pigeonhole principle, and so it applies to every cipher, whether it uses XOR, modular addition or a substitution table. Figure 2 draws it for a small cipher: messages $0$ to $7$, encryption $c = (m + k) \bmod 8$, and only four keys, $k \in \{0, 1, 2, 3\}$.

![Eight circles in a row labelled 0 to 7 represent the message space. A ciphertext box labelled c = 5 at the top sends four arrows, labelled by the keys 0, 1, 2 and 3, to the circles 5, 4, 3 and 2, which are shaded as the set M(c). The circles 0, 1, 6 and 7 are unshaded and marked ruled out: no key decrypts 5 to them.](figures/pigeonhole.svg)

*Figure 2. With four keys, the ciphertext 5 can decrypt to only four of the eight messages, so seeing it rules the other four out.*

The full program lists $\mathcal M(c)$ for every ciphertext, compares $\Pr[\mathsf{Enc}_K(m) = 5]$ for two messages, and applies Bayes' rule.

<details><summary>Full program: a cipher with too few keys</summary>

```python title="shannon_bound.py"
# A cipher with fewer keys than messages cannot be perfectly secret.
# Messages and ciphertexts are 0..7; the key is one of only 4 shifts.
# A toy for learning; real systems use a vetted cryptographic library.
from fractions import Fraction as F

MSGS, KEYS = range(8), range(4)
enc = lambda k, m: (m + k) % 8
dec = lambda k, c: (c - k) % 8

for c in MSGS:
    reach = sorted({dec(k, c) for k in KEYS})          # the set M(c)
    print(f"c={c}: M(c)={reach}  ruled out={sorted(set(MSGS) - set(reach))}")

# Condition (ii) fails: compare Pr[Enc_K(m) = 5] for two messages.
for m in (2, 0):
    p = F(sum(enc(k, m) == 5 for k in KEYS), len(KEYS))
    print(f"Pr[Enc_K({m}) = 5] = {p}")

# Uniform prior Pr[M = m] = 1/8 and uniform key: Bayes' rule after c = 5.
joint = {m: F(1, 8) * F(sum(enc(k, m) == 5 for k in KEYS), 4) for m in MSGS}
pc = sum(joint.values())
print(f"Pr[C=5] = {pc}; Pr[M=m | C=5]:", *(joint[m] / pc for m in MSGS))
```

</details>

```text id="shannon-out"
c=0: M(c)=[0, 5, 6, 7]  ruled out=[1, 2, 3, 4]
c=1: M(c)=[0, 1, 6, 7]  ruled out=[2, 3, 4, 5]
c=2: M(c)=[0, 1, 2, 7]  ruled out=[3, 4, 5, 6]
c=3: M(c)=[0, 1, 2, 3]  ruled out=[4, 5, 6, 7]
c=4: M(c)=[1, 2, 3, 4]  ruled out=[0, 5, 6, 7]
c=5: M(c)=[2, 3, 4, 5]  ruled out=[0, 1, 6, 7]
c=6: M(c)=[3, 4, 5, 6]  ruled out=[0, 1, 2, 7]
c=7: M(c)=[4, 5, 6, 7]  ruled out=[0, 1, 2, 3]
Pr[Enc_K(2) = 5] = 1/4
Pr[Enc_K(0) = 5] = 0
Pr[C=5] = 1/8; Pr[M=m | C=5]: 0 0 1/4 1/4 1/4 1/4 0 0
```

Every ciphertext rules out half the messages. After seeing $5$, the eavesdropper knows the message is one of $2, 3, 4, 5$, each now with probability $1/4$ instead of $1/8$.

The theorem gives an inequality. A scheme may have more keys than messages, for example a pad with one extra key bit that encryption ignores, but the extra keys buy nothing. The one-time pad meets the bound with equality, $|\mathcal K| = |\mathcal M|$, and in that sense it is optimal.

> [!DEEPER] Going deeper
> Shannon also characterised the schemes that meet the bound with equality. If $|\mathcal M| = |\mathcal K| = |\mathcal C|$ and the scheme is perfectly secret, then every key is chosen with the same probability $1/|\mathcal K|$, and for every message $m$ and ciphertext $c$ exactly one key maps $m$ to $c$. Each key therefore acts as a permutation of the message space. Written as a table with keys as rows and messages as columns, the ciphertexts form a Latin square, in which every ciphertext appears once in each row and once in each column. The one-time pad's XOR table is one such square, and the theorem says that every perfectly secret scheme of minimal size has this shape.

<Quiz id="q3" />

## Why the pad stays in the drawer {#impractical}

Shannon's bound puts the pad in a dilemma. To send $n$ secret bits, Alice and Bob must first share $n$ secret random bits. If they have a channel that can carry $n$ bits secretly, they could send the message over it. The pad lets them move the secret channel in time, a courier now for a message later, but it never lets them do without it. Three practical problems follow.

1. **Key generation, distribution and storage.** The key must come from a physical source of randomness, such as thermal noise, radioactive decay or a quantum measurement. Filling the pad with the output of a pseudorandom generator defeats the purpose: the pad then holds only as much entropy as the generator's seed, and the theorem above says such a scheme is not perfectly secret.
2. **No reuse.** A second message under the same key leaks $m_1 \oplus m_2$, which frequency analysis and crib dragging can take apart, as the [last section](#reuse) shows.
3. **No integrity.** Flipping bit $i$ of the ciphertext flips bit $i$ of the decrypted message, and the receiver cannot tell. In ASCII the digits `1` and `9` are 0x31 and 0x39, whose XOR 0x08 has a single bit set. An attacker who knows where the amount sits in a pad-encrypted "PAY 100" can XOR that ciphertext byte with 0x08, and Bob decrypts "PAY 900", all without knowing anything about the key.

The key volume alone rules the pad out for everyday traffic.

| Task | Data sent | Pad needed |
|---|---|---|
| An email | 10 KB | 10 KB |
| An hour of web browsing | 500 MB | 500 MB |
| An hour of video calling | 1.5 GB | 1.5 GB |
| A monthly backup | 1 TB | 1 TB |

Every byte of pad must be generated, delivered in advance and destroyed after one use. A stream cipher covers all four rows with one 32-byte key.

Information-theoretic security still has niches. Some government and financial links run quantum key distribution, which produces shared random bits at rates of kilobits per second, and use the bits as a one-time pad. Shamir's secret sharing, met in later chapters, uses the same algebra as the modular pad, and some voting and multiparty computation protocols rely on it too.

Everything else lies on the other side of a line. Information-theoretic security costs $|\mathcal K| \ge |\mathcal M|$. **Computational security** allows $|\mathcal K|$ far smaller than $|\mathcal M|$, at the price of protecting only against efficient adversaries and only under an assumption, such as the assumption that some generator's output cannot be told from random by any efficient test. Stream ciphers, AES and RSA all live on the computational side. Moving from the one-time pad to a stream cipher takes exactly two changes: the adversary is assumed to be efficient, and the truly random pad gives way to a pseudorandom keystream.

## Stretching a short key into a keystream {#prg-cipher}

A **stream cipher** encrypts by XOR-ing the message, bit by bit or byte by byte, with a **keystream** computed from a short key. The simplest one takes the keystream straight from a [pseudorandom generator](/pseudorandomness) $G : \{0,1\}^\lambda \to \{0,1\}^n$ with $n > \lambda$, a function whose output no efficient algorithm can tell apart from a uniform $n$-bit string when the $\lambda$-bit seed is uniform.

> [!DEFINITION] The PRG stream cipher $\Pi_G$
> - $\mathsf{Gen}$ picks a key $k$ uniformly from $\{0,1\}^\lambda$.
> - $\mathsf{Enc}_k(m) = m \oplus G(k)$ for $m \in \{0,1\}^n$.
> - $\mathsf{Dec}_k(c) = c \oplus G(k)$.

Correctness is the pad's argument with $G(k)$ in place of $k$. The ratio $n/\lambda$ is the generator's **expansion factor**. Figure 3 sets the two schemes side by side.

![Two panels. On the left, the one-time pad: a key k of n bits and a message m of n bits meet at an XOR circle that outputs the ciphertext c; a note says the key is as long as the message. On the right, the stream cipher: a short key k of lambda bits enters a box G, whose long output G(k) of n bits meets the message m at an XOR circle that outputs c; a note says the key is much shorter than the message.](figures/otp-vs-stream.svg)

*Figure 3. The one-time pad XORs the message with a random key of the same length; a stream cipher XORs it with a generator's output from a short key.*

| | One-time pad | Stream cipher $\Pi_G$ |
|---|---|---|
| What is XORed with $m$ | the key $k$ itself, uniform | $G(k)$, computed from $k$ |
| Key length | $n$, the message length | $\lambda$, much shorter than $n$ |
| Security | information-theoretic | computational |
| Reuse of the key | forbidden | allowed if every message gets a fresh nonce, a per-message value defined [below](#many-messages) |
| Secure against | every adversary | every efficient adversary, if $G$ is secure |

For a concrete instance, let $G : \{0,1\}^{128} \to \{0,1\}^{256}$ be the first 256 bits of a real stream cipher's keystream with its nonce input held fixed. Alice picks a 128-bit key, computes $G(k)$ and sends $c = m \oplus G(k)$; Bob, holding the same key, recomputes $G(k)$ and XORs it off. The expansion factor is $256/128 = 2$. Real designs expand far more: ChaCha20, the subject of a later chapter, produces up to $2^{38}$ bytes of keystream from one 256-bit key and nonce.

$\Pi_G$ does not contradict Shannon's bound, because it is not perfectly secret. With a 128-bit key there are only $2^{128}$ possible keystreams among the $2^{256}$ possible pads, so each ciphertext can decrypt to at most $2^{128}$ messages. An adversary with unlimited time could try every key and rule the rest out. The security claim is only that no efficient adversary can do so.

The program below uses SHAKE128, an extendable-output hash function from the SHA-3 standard that Python provides, as a stand-in for $G$, and first checks Python's SHAKE128 against the example value NIST publishes for the empty input. The key is the 16 bytes with values 0 to 15 and the message is 32 bytes, so the keystream is 256 bits long, as in the instance above.

```python title="prg_stream.py"
# A stream cipher Enc_k(m) = m XOR G(k), with SHAKE128 standing in for
# the PRG G. A toy for learning; real systems use a vetted library.
import hashlib

# SHAKE128 of the empty string, first 32 bytes (NIST example values).
KAT = "7f9c2ba4e88f827d616045507605853ed73b8093f6efbc88eb1a6eacfa66ef26"
assert hashlib.shake_128(b"").hexdigest(32) == KAT


def G(key, n):                        # stretch the key to n bytes
    return hashlib.shake_128(key).digest(n)


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


key = bytes(range(16))                # 128-bit key 000102...0f (fixed, for the demo)
msg = b"MEET AT THE OLD OAK TREE AT NOON"
ct = xor(msg, G(key, len(msg)))
print(f"key {8 * len(key)} bits, keystream {8 * len(msg)} bits")
print("ciphertext", ct.hex())
print("decrypts to", xor(ct, G(key, len(ct))).decode())
```

```text id="prg-out"
key 128 bits, keystream 256 bits
ciphertext d50d5c12fec49250f3e00112e40cd5885186e832395d25961a19cff8695bb481
decrypts to MEET AT THE OLD OAK TREE AT NOON
```

## Why a secure generator gives a secure cipher {#reduction}

> [!THEOREM] Security of the PRG stream cipher
> If $G$ is a secure pseudorandom generator, then $\Pi_G$ has indistinguishable encryptions in the presence of an eavesdropper (IND-EAV security).

The proof is a [reduction](/reduction-proofs). Suppose an efficient adversary $A$ wins the eavesdropping game against $\Pi_G$ with probability $1/2 + \varepsilon$. Build a distinguisher $B$ for the generator. $B$ receives a challenge string $z$ of $n$ bits, which is either $G(k)$ for a uniform seed $k$ or a uniform $n$-bit string, and does the following.

1. Run $A$ and receive its two messages $m_0, m_1$.
2. Pick a bit $b$ at random and give $A$ the ciphertext $c = m_b \oplus z$.
3. Receive $A$'s guess $b'$, and output "pseudorandom" if $b' = b$ and "random" otherwise.

If $z = G(k)$, then $A$ sees exactly the real game against $\Pi_G$, and $B$ says "pseudorandom" with probability $1/2 + \varepsilon$. If $z$ is uniform, then $c$ is a one-time pad encryption, which is perfectly secret, so $A$ guesses right with probability exactly $1/2$. The difference between the two cases is $B$'s distinguishing advantage:

$$
\begin{aligned}
&\Pr[B(G(k)) = 1] - \Pr[B(z) = 1] \\
&\quad = \left(\tfrac12 + \varepsilon\right) - \tfrac12 = \varepsilon .
\end{aligned}
$$

$B$ runs $A$ once and does one XOR, so it is efficient whenever $A$ is. A secure generator has only negligible distinguishing advantage against efficient algorithms, so $\varepsilon$ is negligible. The only way to beat the stream cipher is to tell the generator's output from random. Perfect secrecy appears inside the proof as the random world, which is where the first half of this chapter pays off.

![A row of three boxes. On the left, the PRG challenger sends a string z to the middle box, B, which picks a bit b. The right box, A, sends B the messages m0 and m1, receives m_b XOR z, and returns its guess b-prime. B sends its answer back to the challenger. Notes underneath say that z is G(k) for a uniform k or a uniform string, that B answers pseudorandom exactly when b-prime equals b, that if z = G(k) A plays the real game, and that if z is random A faces a one-time pad and wins with probability exactly 1/2.](figures/reduction.svg)

*Figure 4. The distinguisher $B$ uses its challenge as the keystream and turns $A$'s success into an advantage against $G$.*

<Quiz id="q4" />

## One key, many messages {#many-messages}

The theorem covers a single message per key. Under a chosen-plaintext attack, where the adversary can ask for encryptions of messages of its choice (the IND-CPA game), $\Pi_G$ collapses completely, because its encryption is deterministic.

The attack takes one query. The adversary submits $m_0 \ne m_1$ as its challenge and receives $c^* = m_b \oplus G(k)$. It then asks the encryption oracle for $m_0$ and receives $c_0 = m_0 \oplus G(k)$. The keystream cancels in $c^* \oplus c_0 = m_b \oplus m_0$, which is the all-zero string exactly when $b = 0$. The adversary guesses $b = 0$ when it sees zeros and $b = 1$ otherwise, and it is always right. The same attack defeats every deterministic scheme, since equal messages then give equal ciphertexts.

The fix is to give each message its own keystream. A **pseudorandom function** $F : \{0,1\}^\lambda \times \{0,1\}^r \to \{0,1\}^n$ turns a key and an $r$-bit input into a pseudorandom output, and the input becomes a **nonce** $\nu$ that changes from message to message.

> [!DEFINITION] Nonce-based stream cipher
> - $\mathsf{Enc}_k(\nu, m) = m \oplus F_k(\nu)$; the sender transmits the pair $(\nu, c)$, with the nonce in the clear.
> - $\mathsf{Dec}_k(\nu, c) = c \oplus F_k(\nu)$.

If $F$ is a secure PRF and no nonce is used twice under one key, this scheme is IND-CPA secure. Each pair (key, nonce) gives its own keystream, and to an efficient adversary the keystreams of different nonces look like independent uniform strings, so every ciphertext it sees is in effect a fresh one-time pad. The nonce need not be secret; it only has to be new.

The program plays 1000 IND-CPA games against each scheme with the one-query attack above. As its PRF it uses HMAC-SHA256 on the nonce followed by a block counter, which it checks against a published test vector first.

<details><summary>Full program: the attack against a fixed keystream and against fresh nonces</summary>

```python title="cpa_attack.py"
# The chosen-plaintext attack on a fixed keystream, and how a nonce stops it.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib, hmac, random

# HMAC-SHA256, the PRF below, against RFC 4231 test case 2.
RFC4231 = "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"
assert hmac.new(b"Jefe", b"what do ya want for nothing?", hashlib.sha256).hexdigest() == RFC4231


def keystream(key, nonce, n):         # F_k(nonce), stretched by a block counter
    out = b"".join(hmac.new(key, nonce + i.to_bytes(4, "big"), hashlib.sha256).digest()
                   for i in range(-(-n // 32)))
    return out[:n]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


rng = random.Random(2026)             # seeded so the output repeats; real keys come from secrets
m0, m1 = b"ATTACK AT DAWN", b"RETREAT AT TEN"
for scheme in ("fixed keystream", "fresh nonce"):
    wins, counter = 0, 0
    for trial in range(1000):
        key, b = rng.randbytes(16), rng.randrange(2)
        def enc(m):                   # the encryption oracle
            global counter
            counter += 1
            nonce = bytes(12) if scheme == "fixed keystream" else counter.to_bytes(12, "big")
            return xor(m, keystream(key, nonce, len(m)))
        challenge = enc([m0, m1][b])
        guess = 0 if xor(challenge, enc(m0)) == bytes(len(m0)) else 1
        wins += guess == b
    print(f"{scheme}: adversary right in {wins} of 1000 games")
```

</details>

```text id="cpa-out"
fixed keystream: adversary right in 1000 of 1000 games
fresh nonce: adversary right in 507 of 1000 games
```

With a fixed keystream the attack never misses. With fresh nonces the test never finds zeros, so the adversary always answers $b = 1$ and is right only in the games where $b$ happened to be 1, which is about half of them.

<Quiz id="q5" />

## Nonces and IVs {#nonces}

Two words for the per-message input are easy to confuse. A **nonce** ("number used once") must be unique under a given key; it may be predictable, and a simple counter is fine. An **initialisation vector** (IV), in the strict sense, must be random and unpredictable to the adversary. CBC mode, covered in a later chapter, needs an IV. When TLS 1.0 used predictable CBC IVs (the IV of each record was simply the final ciphertext block of the record before it), the BEAST attack of 2011 turned that predictability into a chosen-plaintext attack that recovered cookies.

| Scheme | Input | Requirement | If violated |
|---|---|---|---|
| ChaCha20 | nonce | unique | keystream reused |
| AES-CTR | nonce | unique | keystream reused |
| AES-CBC | IV | random, unpredictable | chosen-plaintext attacks such as BEAST |
| AES-GCM | nonce | unique | lost confidentiality and forged messages |

Keeping nonces unique is the implementer's job, and there are three standard ways to do it.

- **A counter.** Start at zero and add one per message. A 32-bit counter allows $2^{32}$, about $4 \times 10^9$, messages under one key and stays unique as long as it never wraps around; before it would wrap, the key must change.
- **A random nonce.** Draw $r$ random bits per message. This needs no stored state, but by the birthday bound a repeat becomes likely after about $2^{r/2}$ messages. For a 96-bit nonce that is about $2^{48}$ messages, which is comfortable; for a short nonce the bound arrives far too soon.
- **A hybrid.** A fixed prefix, such as a connection or sender identifier, followed by a counter.

TLS 1.3 uses the hybrid idea. The handshake derives a 12-byte IV for each direction of the connection, and each record's nonce is that IV XORed with the record's 64-bit sequence number, padded on the left with zeros to 12 bytes. The sequence number never repeats within a connection, so neither does the nonce, and nothing about the nonce has to be sent.

WEP, the original Wi-Fi encryption, shows what a short nonce costs. Its IV had only 24 bits, so by the birthday bound repeats were likely after about $2^{12} = 4096$ packets. Modern designs use nonces of at least 96 bits, a margin of about $2^{48}$, and the safe default when in doubt is a counter. The program computes the birthday probabilities, simulates WEP-sized IVs, and builds the first TLS 1.3 record nonces for an example IV.

<details><summary>Full program: nonce collisions and TLS 1.3 record nonces</summary>

```python title="nonces.py"
# How fast random nonces collide, and how TLS 1.3 builds per-record nonces.
# A toy for learning; real systems use a vetted cryptographic library.
import math, random


def p_repeat(q, r):                   # Pr[some repeat among q random r-bit nonces]
    return -math.expm1(-q * (q - 1) / 2 ** (r + 1))


for r, q in ((24, 2 ** 12), (24, 2 ** 13), (96, 2 ** 32), (96, 2 ** 48)):
    print(f"r={r:2}  q=2^{int(math.log2(q))}  Pr[repeat] = {p_repeat(q, r):.3g}")

rng = random.Random(2026)             # seeded so the output repeats
firsts = []
for trial in range(1000):             # draw 24-bit IVs until one repeats
    seen = set()
    while (iv := rng.getrandbits(24)) not in seen:
        seen.add(iv)
    firsts.append(len(seen) + 1)
print("WEP-sized IVs: median packets to the first repeat", sorted(firsts)[500])

iv = bytes.fromhex("a0a1a2a3a4a5a6a7a8a9aaab")   # a 12-byte per-session IV
for seq in (0, 1, 2, 255):
    pad = seq.to_bytes(12, "big")     # 64-bit sequence number, zero-padded on the left
    print(f"record {seq:3}: nonce {bytes(a ^ b for a, b in zip(iv, pad)).hex()}")
```

</details>

```text id="nonces-out"
r=24  q=2^12  Pr[repeat] = 0.393
r=24  q=2^13  Pr[repeat] = 0.865
r=96  q=2^32  Pr[repeat] = 1.16e-10
r=96  q=2^48  Pr[repeat] = 0.393
WEP-sized IVs: median packets to the first repeat 4894
record   0: nonce a0a1a2a3a4a5a6a7a8a9aaab
record   1: nonce a0a1a2a3a4a5a6a7a8a9aaaa
record   2: nonce a0a1a2a3a4a5a6a7a8a9aaa9
record 255: nonce a0a1a2a3a4a5a6a7a8a9aa54
```

After $2^{12}$ random 24-bit IVs a repeat has already happened with probability 0.393, and in the simulation half the runs saw one within 4894 packets. A 96-bit nonce reaches the same probability only after $2^{48}$ messages. The TLS nonces differ only in their last bytes, which is all uniqueness requires.

<Quiz id="q6" />

<Quiz id="q7" />

## When a keystream is used twice {#reuse}

> [!THEOREM] Keystream reuse
> If two messages are encrypted with the same keystream $s$, so that $c_1 = m_1 \oplus s$ and $c_2 = m_2 \oplus s$, then $c_1 \oplus c_2 = m_1 \oplus m_2$.

The proof is one line, $c_1 \oplus c_2 = m_1 \oplus s \oplus m_2 \oplus s = m_1 \oplus m_2$, and it holds whether $s$ came from a true pad, a PRG or a PRF with a repeated nonce. The eavesdropper never learns $s$ and does not need to.

![On the left, a single keystream box s sends one arrow to an XOR with message m1, giving ciphertext c1, and another to an XOR with message m2, giving ciphertext c2. Both ciphertexts travel right to an XOR marked attacker, whose output is m1 XOR m2. A note at the top right says the keystream cancels.](figures/keystream-reuse.svg)

*Figure 5. Two ciphertexts under one keystream: XOR-ing them cancels the keystream and leaves the XOR of the messages.*

The XOR of two messages is far from random. Where the two ASCII texts have the same character, it is a zero byte. A space (0x20) XORed with a letter flips the letter's case bit, so word boundaries stand out. Frequency analysis and crib dragging, described below, recover both texts from it. Known plaintext is even quicker: anyone who knows $m_1$ computes $m_2 = c_1 \oplus c_2 \oplus m_1$, and fixed file headers of JPEG, PDF and ZIP files hand the attacker their first bytes for free.

Reused keystreams broke real systems. WEP, from the 1997 IEEE 802.11 standard, encrypted each packet with RC4 under a key made by joining a 24-bit IV to a 40-bit secret key. There are only $2^{24}$, about 16.8 million, IVs, and on a busy network they repeated within hours. Predictable headers in IP and ARP packets supplied known plaintext, tools automated the rest, and WEP was completely broken (the [next chapter](/lfsrs-rc4-and-stream-cipher-security) adds RC4's own weaknesses). Microsoft's Point-to-Point Tunneling Protocol, as analysed in 1999, used the same RC4 key for both directions of a connection, so XOR-ing the client's traffic with the server's gave the XOR of the two plaintexts; the fix was an independent key per direction. Early SSH implementations and many proprietary protocols made the same mistake.

**Crib dragging** turns $m_1 \oplus m_2$ into text. The analyst guesses a word likely to appear in one message, such as " the ", XORs it into $m_1 \oplus m_2$ at every offset, and looks for readable output. Where the guess sits in one message, the result is the other message's text at that position; elsewhere it is usually gibberish. Each hit suggests longer guesses, and the analyst extends both messages step by step. The program encrypts two 32-byte sentences under one keystream and drags " the " across their XOR.

<details><summary>Full program: crib dragging</summary>

```python title="crib_drag.py"
# Two messages under one keystream, and crib dragging on their XOR.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib

m1 = b"send the money to the north gate"
m2 = b"the attack starts at dawn today."
s = hashlib.shake_128(b"one key, one nonce, used twice").digest(len(m1))
c1 = bytes(a ^ b for a, b in zip(m1, s))
c2 = bytes(a ^ b for a, b in zip(m2, s))

x = bytes(a ^ b for a, b in zip(c1, c2))      # the attacker's view: m1 XOR m2
assert x == bytes(a ^ b for a, b in zip(m1, m2))   # the keystream has cancelled
print("c1 XOR c2 =", x.hex())

crib = b" the "                               # a guess at a common word
plain = set(b"abcdefghijklmnopqrstuvwxyz .")
for pos in range(len(x) - len(crib) + 1):
    other = bytes(a ^ b for a, b in zip(x[pos:], crib))
    if set(other) <= plain:                   # readable text: a candidate hit
        print(f"offset {pos:2}: the other message reads {other.decode()!r}")

# Known plaintext: anyone who learns m1 reads m2 outright.
print("m2 =", bytes(a ^ b ^ c for a, b, c in zip(c1, c2, m1)).decode())
```

</details>

```text id="crib-out"
c1 XOR c2 = 070d0b4441001c0443064f1d111852001c00151c45440f181c541c4f03000d4b
offset  4: the other message reads 'attac'
offset 17: the other message reads ' at d'
offset 27: the other message reads 'owhhk'
m2 = the attack starts at dawn today.
```

The hits at offsets 4 and 17 are real: the first message has " the " at both places, and the second message's text there appears. The hit at offset 27 is a false positive, readable letters that form no word. An analyst would now try "attack" at offset 4, read six characters of the first message, and continue from there. The zero bytes in the XOR mark positions where the two sentences share a character.

The rule that follows is short: under one key, each nonce encrypts one message. That is why TLS 1.3 builds its nonces from record sequence numbers and why WireGuard sends an explicit 64-bit counter with every packet.

<Quiz id="q8" />

## An exercise: two telegrams on one pad {#exercise}

An operator encrypts the two-letter message `HI` with a one-time pad and, against the rules, encrypts a second two-letter message with the same pad. The eavesdropper intercepts the ciphertexts 0x5A 0x1F and 0x5C 0x19 and correctly guesses that the first message was `HI`, which is 0x48 0x49 in ASCII. What was the second message?

> [!SOLUTION] Show solution
> 1. XOR the ciphertexts byte by byte. The pad cancels, leaving $m_1 \oplus m_2$: 0x5A $\oplus$ 0x5C = 0x06 for the first byte and 0x1F $\oplus$ 0x19 = 0x06 for the second.
> 2. XOR in the known first message, using
>
>    $$m_2 = c_1 \oplus c_2 \oplus m_1 .$$
>
>    The first byte is 0x06 $\oplus$ 0x48 = 0x4E, and 0x06 $\oplus$ 0x49 = 0x4F gives the second.
> 3. The bytes 0x4E and 0x4F are `N` and `O`, so the second message is `NO`. The pad itself, 0x12 0x56, was never needed, although the eavesdropper can now compute it as $c_1 \oplus m_1$ and read any third message sent with it.

The next chapter turns to how keystream generators are actually built, from linear feedback shift registers to RC4, and to what an attacker can do when the generator itself is weak.
