---
title: "Message Authentication Codes and HMAC"
slug: "macs-and-hmac"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a message authentication code promises, how the forgery game makes the promise precise, and what a MAC leaves to the protocol. Then why the obvious ways to key a hash fail, and how HMAC, the most widely deployed MAC, avoids those failures."
tags: [cryptography, mac, hmac, euf-cma, suf-cma, length-extension, hkdf, kmac]
series: "cryptography"
series_order: 28
teaches: [crypto-integrity-and-authenticity, crypto-mac-syntax, crypto-euf-cma, crypto-suf-cma, crypto-prf-is-a-mac, crypto-mac-replay-and-reordering, crypto-tag-guessing, crypto-multi-user-mac-security, crypto-mac-vs-signature, crypto-secret-prefix-mac, crypto-length-extension-attack, crypto-secret-suffix-mac, crypto-envelope-mac, crypto-hmac, crypto-nmac, crypto-hmac-key-and-truncation, crypto-hmac-security-proof, crypto-hkdf, crypto-kmac-and-keyed-blake2]
mentions: [counter-mode, malleability, merkle-damgard, sha-256, sha-3, cshake, birthday-bound, prf, hybrid-argument, encrypt-then-mac, digital-signatures, non-repudiation, cbc-mac, cmac, pmac, poly1305, ghash, tls-1-3, bgp-hijack, rpki, keeloq, wireguard]
prerequisites: [counter-mode-and-malleability, indistinguishability-and-unforgeability, pseudorandomness, probability-for-cryptographers, hash-functions-and-merkle-damgard, sha-2-sha-3-and-modern-hashes]
merged_from: []
---

Encryption hides what a message says. It does not tell the receiver whether the message arrived as it was sent, and the chapter on [counter mode](/counter-mode-and-malleability) showed how cheaply an attacker can change a ciphertext it cannot read. A message authentication code, or MAC, is the tool that detects such changes. This chapter pins down what a MAC must achieve and what it leaves to the protocol, then builds one from a hash function. The obvious ways of doing that break in instructive ways, and HMAC, the design that replaced them, is found in almost every secure protocol today.

**Prerequisites:** [counter mode and malleability](/counter-mode-and-malleability), [the forgery game for MACs](/indistinguishability-and-unforgeability), [pseudorandom functions](/pseudorandomness), the [birthday bound and hybrid arguments](/probability-for-cryptographers), [Merkle-Damgård hashing](/hash-functions-and-merkle-damgard) and [SHA-2 and SHA-3](/sha-2-sha-3-and-modern-hashes).

## Encryption does not detect tampering {#tampering}

A bank receives encrypted payment orders. Suppose the order `Pay Bob $00100` is encrypted with a stream cipher, as in counter mode, so that the ciphertext is the plaintext XORed with a keystream. Flipping bit $i$ of the ciphertext flips bit $i$ of the decrypted text and changes nothing else. An attacker who knows or guesses the layout of the order XORs the ciphertext with the difference between the old text and the text it wants, and the bank decrypts `Pay Eve $10000`. The attacker never learned the key or the keystream.

Secrecy and integrity are separate properties, and a scheme can have either one without the other. A stock-price feed is public yet must not be altered; the encrypted order above is secret yet easy to alter. Integrity needs a second tool, and the program below adds it: the sender computes a tag over the nonce and the ciphertext with a MAC, and the bank recomputes the tag before it acts. The keystream comes from SHA-256 in counter mode so that the program needs only the standard library. Like every program in this series, it is written for learning; real systems use a vetted library.

```python title="tamper.py"
# A toy stream cipher (SHA-256 in counter mode) and a bank that checks a MAC.
import hashlib
import hmac


def keystream(key, nonce, n):
    blocks = (hashlib.sha256(key + nonce + i.to_bytes(4, "big")).digest()
              for i in range((n + 31) // 32))
    return b"".join(blocks)[:n]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


enc_key, mac_key, nonce = b"E" * 16, b"M" * 32, b"nonce-01"
msg = b"Pay Bob $00100"
ct = xor(msg, keystream(enc_key, nonce, len(msg)))
tag = hmac.new(mac_key, nonce + ct, hashlib.sha256).digest()

evil = xor(ct, xor(msg, b"Pay Eve $10000"))     # no key needed
print("bank decrypts:", xor(evil, keystream(enc_key, nonce, len(evil))))
check = hmac.new(mac_key, nonce + evil, hashlib.sha256).digest()
print("tag check:", "accept" if hmac.compare_digest(tag, check) else "reject")
```

```text output-of="tamper"
bank decrypts: b'Pay Eve $10000'
tag check: reject
```

Decryption alone hands the bank the attacker's order, and only the tag exposes it. The MAC here is HMAC, built in the [second half of the chapter](#hmac). The tag covers the ciphertext together with the nonce; whether a MAC should cover the plaintext or the ciphertext is a question a later chapter answers in full.

<Quiz id="q1" />

## Integrity and authenticity {#integrity}

**Integrity** means that the receiver detects any unauthorised change to a message. **Authenticity** means that the receiver can be sure the message came from the party it claims to come from. With a shared secret key the two arrive together: only a key holder can produce a valid tag, so a valid tag shows both that the message is unchanged and that a key holder sent it.

The setting has three parties, shown in Figure 1. The sender and the receiver share a key $k$. The adversary controls the channel: it reads every message and tag, and it can change them, drop them or inject its own. It wins if the receiver accepts a message that the sender never sent.

![Two boxes, Sender and Receiver, each labelled "holds k". An arrow from sender to receiver carries the pair (m, t), with t = Mac(k, m) written beside it. Below the receiver, an arrow leads to "Vrfy(k, m, t): accept or reject". A dashed double arrow connects the middle of the channel to a red box below, Adversary, which "reads, changes, injects".](figures/mac-setting.svg)

*Figure 1. The message authentication setting. The adversary sees and controls everything on the channel except the key.*

In April 2018 an attacker announced false BGP routes for address space belonging to Amazon's Route 53 DNS service. Traffic from some networks reached the attacker's server, which gave forged DNS answers for a cryptocurrency wallet site and sent users to a phishing copy of it. BGP routers accepted route announcements with no check of who had made them. RPKI and BGPsec use signatures for routing information that everyone must be able to check, and MACs protect the connection between two neighbouring routers that share a key.

Many messages need integrity and no secrecy at all. The metadata of a software package repository lists public package names and their hashes, and a mirror must not be able to change it. A wireless sensor network broadcasts commands that every node may read but no outsider may forge. 

## The syntax of a MAC {#mac-syntax}

> [!DEFINITION] Message authentication code
> A MAC is a triple of efficient algorithms (Gen, Mac, Vrfy).
> - $\mathrm{Gen}(1^\lambda)$ outputs a key $k$, a uniformly random string of $\lambda$ bits.
> - $\mathrm{Mac}(k, m)$ takes the key and a message $m$ of any length and outputs a tag $t$ of $n$ bits.
> - $\mathrm{Vrfy}(k, m, t)$ outputs 1 (accept) or 0 (reject).
>
> **Correctness:** $\mathrm{Vrfy}(k, m, \mathrm{Mac}(k, m)) = 1$ for every key $k$ and message $m$.

Most MACs are **deterministic**: a given key and message produce one fixed tag. The receiver recomputes $\mathrm{Mac}(k, m)$ and accepts exactly when it equals $t$. The comparison should take the same time whether the tags differ in the first byte or the last, which is what Python's `hmac.compare_digest` does; a comparison that stops at the first mismatch tells a timing attacker how many leading bytes of a guess were right. A MAC whose Mac algorithm uses randomness can have many valid tags for one message, and it must then specify its own Vrfy.

The tag length $n$ depends on the primitive: 128 bits for MACs built from AES, and 256 or 512 bits for HMAC with SHA-256 or SHA-512. Protocols sometimes send only part of a tag, for example a 96-bit prefix of an HMAC-SHA256 tag. Truncation saves bandwidth and costs security, since a random guess of a 96-bit tag is right with probability $2^{-96}$. The section on [tag length](#tag-length) returns to this trade.

## Unforgeability under chosen-message attack {#euf-cma}

A sender tags many messages over a key's lifetime, and the adversary sees all of them. In many protocols it can also influence what gets tagged, for instance by sending an email that a server then stores with a tag. A useful definition therefore lets the adversary obtain tags on messages of its own choice and still asks it to produce one new valid pair. Figure 2 shows the game.

![The EUF-CMA game as a message sequence between Challenger on the left and Adversary on the right. The challenger starts with k from Gen and an empty set Q. Inside a box labelled "repeated q times", the adversary sends a query m_i and the challenger answers with t_i = Mac(k, m_i) and adds m_i to Q. Finally the adversary sends a forgery (m*, t*). The caption below reads: the adversary wins if Vrfy(k, m*, t*) = 1 and m* was never queried.](figures/euf-cma.svg)

*Figure 2. The forgery game. Tags on chosen messages are free; the forgery must be on a new message.*

> [!DEFINITION] Existential unforgeability under chosen-message attack (EUF-CMA)
> 1. The challenger runs Gen to get a key $k$ and sets $Q$ to the empty set.
> 2. The adversary $\mathcal{A}$ asks for tags on messages of its choice, adaptively, $q$ times in all. Each answer is $t_i = \mathrm{Mac}(k, m_i)$, and $m_i$ is added to $Q$.
> 3. $\mathcal{A}$ outputs a pair $(m^*, t^*)$.
> 4. The outcome is $\mathrm{Forge} = 1$ if $\mathrm{Vrfy}(k, m^*, t^*) = 1$ and $m^* \notin Q$, and 0 otherwise.
>
> The advantage of $\mathcal{A}$ is $\Pr[\mathrm{Forge} = 1]$. The MAC is EUF-CMA secure if every efficient adversary has negligible advantage.

"Existential" means that any new message counts, even meaningless bytes. The condition $m^* \notin Q$ rules out the trivial win of handing back a pair the challenger already produced.

For real parameters, asymptotic statements are replaced by concrete ones: $\mathrm{Adv}(t, q, \ell) \le \epsilon$ says that an adversary running in time $t$ with $q$ queries on messages of at most $\ell$ blocks forges with probability at most $\epsilon$. Two bounds proved for standard MACs show how the shape of $\epsilon$ matters:

$$
\begin{aligned}
\text{HMAC-SHA256:}\quad \epsilon &\le 2\epsilon_{\mathrm{PRF}} + \frac{q^2}{2^{257}},\\
\text{AES-CMAC:}\quad \epsilon &\le \epsilon_{\mathrm{PRP}} + \frac{q^2\ell^2}{2^{128}}.
\end{aligned}
$$

Here $\epsilon_{\mathrm{PRF}}$ is the advantage of an attacker against SHA-256's compression function used as a pseudorandom function, and $\epsilon_{\mathrm{PRP}}$ is the advantage against AES as a pseudorandom permutation. Take $q = 2^{32}$ tags on messages of $\ell = 2^{16}$ blocks (one mebibyte each for AES). The CMAC term is $2^{64} \cdot 2^{32} / 2^{128} = 2^{-32}$, while the HMAC term is $2^{64}/2^{257} = 2^{-193}$. The CMAC term grows with both the number and the length of the messages, because AES has only a 128-bit block and the birthday bound on that block sets the limit. The [next chapter](/cbc-mac-cmac-and-polynomial-macs) derives it.

## Strong unforgeability {#suf-cma}

EUF-CMA does not count a new tag on a message that was already queried. **Strong unforgeability (SUF-CMA)** does: the game is the same, but the adversary wins with any valid pair $(m^*, t^*)$ that differs from every pair $(m_i, t_i)$ it received.

For a deterministic MAC the two notions coincide. Each message has exactly one valid tag, so a valid pair whose message was queried is the very pair the challenger returned. The notions differ only for randomised MACs, where an attacker might turn one valid tag into another for the same message. The difference matters later in the series. The theorem that encrypt-then-MAC gives authenticated encryption needs strong unforgeability, because an attacker who could re-tag a ciphertext would obtain a fresh valid ciphertext to submit for decryption.

<Quiz id="q2" />

## A pseudorandom function is a MAC {#prf-mac}

The shortest route to a secure MAC goes through a [pseudorandom function](/pseudorandomness). A PRF's outputs on new inputs look like fresh random strings, even to someone who has seen its outputs on other inputs, and that is exactly the property a tag needs.

> [!THEOREM] PRF implies MAC
> Let $F : \{0,1\}^\lambda \times \{0,1\}^{\ell} \to \{0,1\}^n$ be a PRF such that no adversary making $q$ queries distinguishes $F_k$ from a random function with advantage more than $\epsilon_F$. Then the deterministic MAC $\mathrm{Mac}_k(m) = F_k(m)$ on messages of $\ell$ bits is EUF-CMA secure against $q$ queries, with advantage at most
> $$\epsilon_F + \frac{1}{2^n}.$$

The term $1/2^n$ cannot be avoided by any MAC with $n$-bit tags, because a forger may simply guess. The theorem says that a good PRF loses nothing beyond that guess and its own distinguishing advantage.

> [!DEEPER] Going deeper
> **The proof in two steps.** Start from the real forgery game against $\mathrm{Mac}_k = F_k$. In the second game, replace $F_k$ by a truly random function $R$. Any forger whose success probability changes by more than $\epsilon_F$ between the two games turns into a distinguisher for $F$: the distinguisher runs the forger, answers its tag queries with its own oracle, and outputs 1 if the forgery verifies. So the two success probabilities differ by at most $\epsilon_F$. In the second game, $R(m^*)$ on a message that was never queried is uniform and independent of everything the forger has seen, so its $t^*$ matches with probability exactly $2^{-n}$. Adding the two terms gives the bound.

HMAC is a PRF on inputs of any length, as the section on [HMAC's security](#hmac-security) explains, so it is a MAC by this theorem. CBC-MAC, the classic MAC built from a block cipher, is a PRF only on inputs of one fixed length and so gives only a fixed-length MAC. The next chapter shows how its variable-length use breaks and how CMAC repairs it.

## What a MAC does not stop {#replay}

The forgery game counts only new messages. An old pair $(m, t)$ sent a second time is not a forgery, and a secure MAC accepts it every time. Take a garage opener whose remote sends "open" with a valid tag. An attacker who records one press can replay it the next night, and the opener has no reason to refuse.

The fix lives in the protocol and needs state. The sender puts a counter, or a timestamp, inside the MAC input. The receiver stores the highest counter it has accepted and rejects any message whose counter is not larger. The program in the box below models such an opener. A first press with counter 41 opens the door, and the same recorded press sent again is rejected as a replay. An attacker who resends the old tag with the counter raised to 42 is rejected for a bad tag, and the fob's genuine next press with counter 42 opens the door.

<details><summary>Full program: a garage opener with a counter</summary>

```python title="replay.py"
# A garage opener that puts a counter inside the MAC input.
import hashlib
import hmac

KEY = b"shared by the fob and the opener"


def tag(counter, cmd):
    data = counter.to_bytes(8, "big") + cmd
    return hmac.new(KEY, data, hashlib.sha256).digest()


class Opener:
    def __init__(self):
        self.last = 0                  # the highest counter accepted so far

    def receive(self, counter, cmd, t):
        if not hmac.compare_digest(t, tag(counter, cmd)):
            return "reject (bad tag)"
        if counter <= self.last:
            return "reject (replay)"
        self.last = counter
        return "open"


door = Opener()
press = (41, b"open", tag(41, b"open"))          # the attacker records this
print("fob press:     ", door.receive(*press))
print("replayed:      ", door.receive(*press))
print("old tag, n=42: ", door.receive(42, b"open", press[2]))
print("next press:    ", door.receive(42, b"open", tag(42, b"open")))
```

```text output-of="replay"
fob press:      open
replayed:       reject (replay)
old tag, n=42:  reject (bad tag)
next press:     open
```

</details>

The counter travels in the clear, but raising it does not help the attacker, because the counter is part of the tagged data and the old tag no longer verifies. Rolling-code key fobs for cars work on this principle. Their weak point has often been the cipher underneath: KeeLoq, used in many fobs, has a small key and a structure that published algebraic and slide attacks exploit, so the counter scheme is only as strong as the MAC under it.

Reordering and deletion are the same kind of problem. Every message in a sequence may carry a valid tag, and the attacker may still swap two of them or drop one. The TLS record layer puts a sequence number, kept by both ends and never sent, into the MAC input of every record. Since TCP delivers bytes in order, any reordered, replayed or missing record fails verification. DTLS runs over UDP, where reordering is normal, so it sends the sequence number explicitly and accepts numbers inside a sliding window of recent values, rejecting any it has already seen.

<Quiz id="q3" />

## How long a tag must be {#tag-length}

Any MAC with $n$-bit tags can be forged by guessing, with probability $2^{-n}$ per attempt. For $n = 128$ that is $2^{-128}$, far below anything that matters. For a 32-bit tag it is $2^{-32} \approx 2.3 \times 10^{-10}$, which looks tiny until one counts attempts. An attacker who can submit 1000 forgeries a second to an online service needs $2^{32}$ attempts on average, which takes about 50 days at that rate. Short tags are therefore acceptable only where the number of failed verifications is strictly limited, for instance when a device locks or a connection is closed after a few failures.

**Many users.** A large service gives each of $u$ users an independent key, and an attacker is satisfied with a forgery against any one of them. A [hybrid argument](/probability-for-cryptographers) gives

$$
\mathrm{Adv}^{\mathrm{mu}}(t, q, u) \le u \cdot \mathrm{Adv}(t, q),
$$

so the multi-user setting costs $\log_2 u$ bits of security. HMAC-SHA256 aimed at 128-bit security keeps 88 bits with $u = 2^{40}$ users. A MAC with a 128-bit block-cipher birthday term fares worse. With $u = 2^{20}$ users and $q = 2^{44}$ tags per user, each user's term is $2^{88}/2^{128} = 2^{-40}$, and the total is

$$
2^{20} \cdot \frac{2^{88}}{2^{128}} = 2^{-20},
$$

about one chance in a million that some user's key can be forged. For a service of that size, this is a real concern.

<Quiz id="q4" />

## MACs or digital signatures {#mac-vs-signature}

A digital signature also produces a value that authenticates a message, but it uses a key pair: a private key signs and a public key verifies. The two tools differ in ways that decide which one a design needs.

| | MAC | Digital signature |
|---|---|---|
| Keys | one shared secret key | private key signs, public key verifies |
| Who can verify | only holders of the key | anyone who has the public key |
| Non-repudiation | no | yes |
| Cost | nanoseconds for a short message | hundreds of microseconds to sign with RSA |
| Setup | a shared secret must exist first | the public key can be published |
| Size | tags of 128 to 512 bits | for example 512 bits (Ed25519) up to 4096 bits (RSA-4096) |

**Non-repudiation** means that a third party can be convinced who wrote a message. A MAC cannot provide it. Both parties hold the key, so either of them could have computed any valid tag, and a receiver who shows a judge a tagged message proves nothing, since the receiver could have made the tag itself. Non-repudiation needs signatures, which a later chapter builds.

Use a MAC when the parties already share a key, as they do after a TLS handshake. Use a signature when third parties must verify, when no secret can be shared in advance, or when the author must not be able to deny the message later: software updates, the chains of signed keys that vouch for websites, and signed documents. TLS uses both, signatures in the handshake to authenticate the server and a MAC or an authenticated cipher for the bulk data.

<Quiz id="q5" />

## The secret-prefix MAC and length extension {#secret-prefix}

The first idea is to mix in the key and hash: $\mathrm{Mac}_k(m) = H(k \,\|\, m)$. With SHA-256 or any other [Merkle-Damgård hash](/hash-functions-and-merkle-damgard) this fails at once. The hash pads its input, cuts it into blocks and runs a compression function $f$ along the chain. The digest is the complete chaining value after the last block. So the tag $t$ hands the attacker the internal state of the hash at the end of $k \,\|\, m \,\|\, \mathrm{pad}$, and the attacker can keep going.

![A Merkle-Damgård chain drawn left to right. IV enters the first box f, which also takes the block "k ‖ m" from above; its output enters a second f, which takes "pad"; the result is the tag t. A bracket under this part reads "server, uses k; tag t is sent". From t a dashed red arrow enters a third, dashed box f, which takes "m′ ‖ pad′" from above and outputs t*. A red bracket under this part reads "attacker, no k; starts from t".](figures/length-extension.svg)

*Figure 3. Length extension. The attacker continues the server's chain from the tag without knowing the key.*

The padding of a Merkle-Damgård hash depends only on the length of its input. The attacker knows the length of $m$ and, from the protocol or by trying a few values, the length of $k$. It computes the padding $\mathrm{pad}$ that the server's hash appended, sets the chaining value to $t$ and hashes an extra string $m'$, with the final padding computed for the total length. The result is $H(k \,\|\, m \,\|\, \mathrm{pad} \,\|\, m')$, a valid tag for the longer message $m \,\|\, \mathrm{pad} \,\|\, m'$.

> [!THEOREM] The secret-prefix MAC is not EUF-CMA
> If $H$ is a Merkle-Damgård hash, then $\mathrm{Mac}_k(m) = H(k \,\|\, m)$ is not EUF-CMA secure.

The adversary makes a single query $m_1$ and receives $t_1 = H(k \,\|\, m_1)$. It outputs $m^* = m_1 \,\|\, \mathrm{pad} \,\|\, m'$ for any $m'$ it likes, together with $t^*$ computed by extension from $t_1$. Since $m^*$ is longer than $m_1$, it was never queried, and the forgery succeeds with probability 1. The program below does this against SHA-256, using a plain-Python SHA-256 whose chaining value can be set by the caller (Python's `hashlib` does not allow that). The helper is in the box after the output, and the forged tag is checked against `hashlib`.

```python title="length_ext.py"
# Length extension: forge H(k || m) for a longer message without the key.
import hashlib
from sha256 import md_pad, sha256

key = b"server-secret-16"                     # 16 bytes; the attacker never sees it
msg = b"file=report.pdf&perm=read"
tag = hashlib.sha256(key + msg).digest()      # the tag the attacker observes

# The attacker knows msg, tag and the key length, and nothing else.
glue = md_pad(len(key) + len(msg))            # the padding SHA-256 appended
extra = b"&perm=write"
state = [int.from_bytes(tag[i:i + 4], "big") for i in range(0, 32, 4)]
done = len(key) + len(msg) + len(glue)        # bytes already in the chain
forged_tag = sha256(extra, state, done)       # continue from the tag
forged_msg = msg + glue + extra

print("glue bytes:   ", len(glue))
print("forged length:", len(forged_msg))
real = hashlib.sha256(key + forged_msg).digest()
print("server accepts forgery:", real == forged_tag)
```

```text output-of="length_ext"
glue bytes:    23
forged length: 59
server accepts forgery: True
```

The key and message fill 41 bytes, so SHA-256 appended the byte 0x80, 14 zero bytes and an 8-byte length, which makes 23 bytes of glue and one full 64-byte block. The forged message is the 25-byte original, the 23 glue bytes and the 11 bytes of `&perm=write`, 59 bytes in all. A server that parses key-value pairs and lets the last `perm` win would now grant write access.

<details><summary>Full program: SHA-256 with a settable chaining value</summary>

```python title="sha256.py"
"""SHA-256 from FIPS 180-4 in plain Python, for learning (real systems use a vetted library).

Unlike hashlib, it lets a caller start from any chaining value, which is what length extension needs.
"""
import hashlib

M32 = 0xFFFFFFFF
PRIMES = [p for p in range(2, 312) if all(p % d for d in range(2, p))][:64]


def iroot(n, k):
    """Floor of the k-th root of n, by Newton's method on integers."""
    x = 1 << (n.bit_length() // k + 1)
    while True:
        y = ((k - 1) * x + n // x ** (k - 1)) // k
        if y >= x:
            return x
        x = y


# The standard's constants: 32 fractional bits of the cube roots of the first 64 primes (K)
# and of the square roots of the first 8 primes (IV).
K = [iroot(p << 96, 3) & M32 for p in PRIMES]
IV = [iroot(p << 64, 2) & M32 for p in PRIMES[:8]]


def rotr(x, n):
    return ((x >> n) | (x << (32 - n))) & M32


def compress(state, block):
    """One call of the compression function: a 64-byte block and eight 32-bit words in, eight words out."""
    w = [int.from_bytes(block[i:i + 4], "big") for i in range(0, 64, 4)]
    for t in range(16, 64):
        s0 = rotr(w[t - 15], 7) ^ rotr(w[t - 15], 18) ^ (w[t - 15] >> 3)
        s1 = rotr(w[t - 2], 17) ^ rotr(w[t - 2], 19) ^ (w[t - 2] >> 10)
        w.append((w[t - 16] + s0 + w[t - 7] + s1) & M32)
    a, b, c, d, e, f, g, h = state
    for t in range(64):
        t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[t] + w[t]
        t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c))
        a, b, c, d, e, f, g, h = (t1 + t2) & M32, a, b, c, (d + t1) & M32, e, f, g
    return [(x + y) & M32 for x, y in zip(state, (a, b, c, d, e, f, g, h))]


def md_pad(n):
    """The bytes SHA-256 appends to an n-byte message: 0x80, zeros, then the length in bits."""
    return b"\x80" + b"\x00" * ((55 - n) % 64) + (8 * n).to_bytes(8, "big")


def sha256(data, state=IV, done=0):
    """Hash data, starting from chaining value `state` after `done` bytes were already processed."""
    data = data + md_pad(done + len(data))
    for i in range(0, len(data), 64):
        state = compress(state, data[i:i + 64])
    return b"".join(x.to_bytes(4, "big") for x in state)


for sample in (b"", b"abc", b"x" * 55, b"x" * 56, b"y" * 200):
    assert sha256(sample) == hashlib.sha256(sample).digest()
```

</details>

<Quiz id="q6" />

## The key at the end, or at both ends {#suffix-envelope}

Putting the key last, $\mathrm{Mac}_k(m) = H(m \,\|\, k)$, defeats length extension, because the attacker would have to append after the secret. It fails in another way. Suppose $m$ and $m'$ are two messages of the same length, a whole number of blocks long, whose chaining values after the last block agree. Everything the hash does afterwards depends only on that chaining value, the key and the length, so $H(m \,\|\, k) = H(m' \,\|\, k)$ for every key. The attack needs no key and no queries until the very end.

1. Offline, find such a colliding pair $m$, $m'$ for $H$.
2. Ask for the tag $t$ of $m$.
3. Output $(m', t)$, which verifies under whatever key the server holds.

A [birthday search](/probability-for-cryptographers) finds a collision of an $n$-bit chaining value with about $2^{n/2}$ hash evaluations. For SHA-256 that is $2^{128}$ work, well short of the $2^{256}$ one would hope a MAC with a 256-bit key and tag would require. Worse, the MAC inherits every future collision attack on $H$, and MD5 and SHA-1 already have practical ones. The program below runs the attack on a toy Merkle-Damgård hash whose chaining value is only 24 bits long, so that the collision search finishes in a moment.

```python title="suffix_collision.py"
# Secret-suffix MAC H(m || k) on a toy Merkle-Damgard hash with a 24-bit state.
import hashlib

IV = bytes(3)


def f(h, block):                     # toy compression function, 16-byte blocks
    return hashlib.sha256(h + block).digest()[:3]


def toy_hash(msg):
    msg += b"\x80" + bytes(-(len(msg) + 9) % 16) + len(msg).to_bytes(8, "big")
    h = IV
    for i in range(0, len(msg), 16):
        h = f(h, msg[i:i + 16])
    return h


seen = {}                            # offline: no key, no queries
for n in range(1 << 24):
    m = b"invoice %08d" % n          # exactly one 16-byte block
    h = f(IV, m)
    if h in seen:
        break
    seen[h] = m
m1, m2 = seen[h], m
print("collision after", n + 1, "messages:", m1.decode(), "and", m2.decode())
for key in (b"k", b"a much longer secret key"):
    t1, t2 = toy_hash(m1 + key), toy_hash(m2 + key)
    print(f"key of {len(key):2} bytes: tags {t1.hex()} {t2.hex()} equal={t1 == t2}")
```

```text output-of="suffix_collision"
collision after 1321 messages: invoice 00000476 and invoice 00001320
key of  1 bytes: tags 61f58e 61f58e equal=True
key of 24 bytes: tags e6c631 e6c631 equal=True
```

The birthday bound predicts a first collision after about $\sqrt{\pi/2 \cdot 2^{24}} \approx 5134$ messages on average. This search was lucky and stopped after 1321. Once the two invoices collide, their tags agree under both keys, and under every other key too.

**Keys at both ends.** The envelope MAC $H(k_1 \,\|\, m \,\|\, k_2)$ blocks both attacks above, and it still falls. Preneel and van Oorschot showed in 1995 that an attacker who collects about $2^{n/2}$ tagged messages finds a pair whose internal chaining values collide, and that such an internal collision leads to forgeries. All three constructions were proposed on intuition, and none had a proof that survived. HMAC came from the opposite direction: a construction designed around a security proof.

The last two rows, NMAC and HMAC, are defined in the next two sections and listed here for comparison.

| Construction | Status | Reason |
|---|---|---|
| $H(k \,\|\, m)$ | insecure | length extension, one query |
| $H(m \,\|\, k)$ | weak | an offline collision transfers to every key |
| $H(k_1 \,\|\, m \,\|\, k_2)$ | weak | internal collisions after about $2^{n/2}$ queries |
| NMAC | secure if $f$ is a PRF | two independent keys |
| HMAC | secure under the same assumption | one key, standard hash interface |

## HMAC {#hmac}

HMAC was designed by Mihir Bellare, Ran Canetti and Hugo Krawczyk, published at CRYPTO 1996, and standardised as RFC 2104 in 1997 and later by NIST as FIPS 198-1. It uses the hash twice and needs no change to the hash itself.

> [!DEFINITION] HMAC
> Let $H$ be a hash with a block size of $B$ bytes and an output of $L$ bytes ($B = 64$ and $L = 32$ for SHA-256). A key longer than $B$ bytes is first replaced by its hash; the key is then padded on the right with zero bytes to exactly $B$ bytes. With $\mathrm{ipad}$ the byte 0x36 repeated $B$ times and $\mathrm{opad}$ the byte 0x5c repeated $B$ times,
> $$
> \begin{aligned}
> \mathrm{HMAC}_k(m) = H\big(&(k \oplus \mathrm{opad}) \,\|\,\\
> &H((k \oplus \mathrm{ipad}) \,\|\, m)\big).
> \end{aligned}
> $$
> We write $k_{\mathrm{in}} = k \oplus \mathrm{ipad}$ and $k_{\mathrm{out}} = k \oplus \mathrm{opad}$.

![Diagram of HMAC. At the top, a box "k, zero-padded to B bytes" splits into two boxes: "k ⊕ ipad = k_in" (ipad: 0x36 repeated) on the left and "k ⊕ opad = k_out" (opad: 0x5c repeated) on the right. The left one feeds a box H(k_in ‖ m), which also takes the message m from the left. Its output, the inner digest of L bytes, runs down and right into a box H(k_out ‖ inner), which also takes k_out from above. That box outputs the tag HMAC(k, m).](figures/hmac.svg)

*Figure 4. HMAC is an inner hash of the keyed message and an outer hash of the keyed inner digest.*

Length extension does not work on HMAC. The chaining value an attacker could extend belongs to the inner hash, and the attacker never sees it. The tag is the output of the outer hash, whose input always has the same length, one key block of $B$ bytes followed by an $L$-byte digest. Extending the outer hash would produce the hash of a longer outer input, and no verifier ever computes one. Because $\mathrm{ipad} \ne \mathrm{opad}$, the inner and outer key blocks always differ.

The program below writes HMAC-SHA256 from the definition and compares it with Python's `hmac` module and with four test cases from RFC 4231. Case 6 uses a 131-byte key, longer than the block, so the key is hashed first; case 5 is the RFC's example of an output truncated to 128 bits.

```python title="hmac_scratch.py"
# HMAC-SHA256 written from FIPS 198-1, checked against RFC 4231 and Python's hmac.
import hashlib
import hmac

B = 64                                       # SHA-256 block size in bytes


def my_hmac(key, msg):
    if len(key) > B:
        key = hashlib.sha256(key).digest()   # long keys are hashed first
    key = key.ljust(B, b"\x00")              # then padded with zero bytes
    k_in = bytes(x ^ 0x36 for x in key)
    k_out = bytes(x ^ 0x5C for x in key)
    inner = hashlib.sha256(k_in + msg).digest()
    return hashlib.sha256(k_out + inner).digest()


rfc4231 = [  # (test case, key, data, first 8 bytes of the published tag)
    (1, b"\x0b" * 20, b"Hi There", "b0344c61d8db3853"),
    (2, b"Jefe", b"what do ya want for nothing?", "5bdcc146bf60754e"),
    (6, b"\xaa" * 131, b"Test Using Larger Than Block-Size Key - Hash Key First",
     "60e431591ee0b67f"),
    (5, b"\x0c" * 20, b"Test With Truncation", "a3b6167473100ee0"),
]
for case, key, data, start in rfc4231:
    tag = my_hmac(key, data)
    ok = tag.hex().startswith(start) and tag == hmac.new(key, data, "sha256").digest()
    print(f"case {case}: key {len(key):3} bytes  tag {tag.hex()[:16]}...  {ok}")
print("case 5 cut to 128 bits:", my_hmac(b"\x0c" * 20, b"Test With Truncation")[:16].hex())
```

```text output-of="hmac_scratch"
case 1: key  20 bytes  tag b0344c61d8db3853...  True
case 2: key   4 bytes  tag 5bdcc146bf60754e...  True
case 6: key 131 bytes  tag 60e431591ee0b67f...  True
case 5: key  20 bytes  tag a3b6167473100ee0...  True
case 5 cut to 128 bits: a3b6167473100ee06e0c796c2955552b
```

## HMAC and NMAC {#nmac}

The proof of HMAC goes through a cleaner relative. Write $H_K$ for the hash run with its initial chaining value replaced by a secret $K$. **NMAC** with two keys is

$$
\mathrm{NMAC}_{K_1, K_2}(m) = H_{K_1}\big(H_{K_2}(m)\big).
$$

HMAC is the single-key, practical instance of NMAC. The first compression of the inner hash processes the block $k_{\mathrm{in}}$ from the standard IV, and its output $f(\mathrm{IV}, k_{\mathrm{in}})$ plays the role of $K_2$. In the same way $f(\mathrm{IV}, k_{\mathrm{out}})$ plays $K_1$. Because the two XOR constants differ, a random $k$ yields two derived keys that behave as essentially independent ones, which is what the NMAC analysis requires. HMAC keeps the standard IV, so any library hash works unchanged. Implementations compute the two derived chaining values once per key and reuse them, which saves two compressions on every message.

## Using HMAC well {#hmac-practice}

**Names and tag length.** HMAC with SHA-256 is written HMAC-SHA256 and gives 256-bit tags; HMAC-SHA384 gives 384-bit tags.

**Key length.** The key should be at least $L$ bytes long, 32 bytes for SHA-256. A shorter key is easier to search for than the tag is to guess. A key longer than $B$ bytes gains nothing, because it is hashed down to $L$ bytes before use. For HMAC-SHA256 a uniformly random 32-byte key, half of the 64-byte block, is the standard choice.

**Truncation.** RFC 2104 allows sending only the leftmost $t$ bits of the tag, with $t$ at least half the hash output and at least 80 bits. The guessing probability rises from $2^{-8L}$ to $2^{-t}$, and the security level falls with it. IPsec ESP uses HMAC-SHA256-128, whose 128-bit tags are judged enough against forgery. Older protocols used 96-bit tags, such as HMAC-SHA1-96 in early IPsec, which is now a marginal choice. For anything security-critical, keep at least 128 bits.

**Cost.** HMAC costs two hashes: the inner one over the key block and the whole message, the outer one over a short fixed input. With the two key blocks precomputed, SHA-256 needs $\lceil (m + 9)/64 \rceil$ compressions for an $m$-byte message, and HMAC-SHA256 needs one more than that.

| Message | SHA-256 | HMAC, key blocks cached | HMAC from scratch |
|---|---|---|---|
| 0 bytes | 1 | 2 | 4 |
| 1 MiB | 16385 | 16386 | 16388 |

For long messages HMAC therefore runs at the speed of the hash, a few hundred megabytes per second on a laptop core without hash instructions and several times that with the SHA extensions of modern x86 and Arm processors. For short messages the second hash at least doubles the work, and a short HMAC-SHA256 takes under a microsecond.

## Why HMAC is secure {#hmac-security}

> [!THEOREM] Security of HMAC (Bellare, 2006)
> Suppose the compression function $f$, keyed by its chaining value, is a PRF: no adversary making $q$ queries distinguishes it from a random function with advantage more than $\epsilon_f$. Then HMAC with $n$-bit output is a PRF against $q$ queries, with advantage
> $$\epsilon \le 2\epsilon_f + \frac{q^2}{2^{n+1}}.$$

For SHA-256, $n = 256$ and the last term is $q^2/2^{257}$, the bound quoted for HMAC-SHA256 earlier. The 1996 paper proved a similar result under an extra assumption, a weak form of collision resistance for the iterated hash; Bellare's 2006 proof removed it.

> [!DEEPER] Going deeper
> **The game hops.** Game 0 is the real HMAC. In Game 1 the outer hash, which is a single application of $f$ keyed by $K_1$ to a short input, is replaced by a truly random function; a distinguisher for $f$ bounds the change by $\epsilon_f$. What remains is the inner iterated hash $H_{K_2}$. It is not a PRF, since length extension distinguishes it, but it only needs to be *almost universal*: two distinct messages should give the same inner digest with small probability. A second step shows that a collision of the inner hash yields a distinguisher for $f$, which costs another $\epsilon_f$, plus the chance $q^2/2^{n+1}$ that some two of the $q$ random-looking inner digests collide. In the last game a random function receives distinct inputs, so its outputs are independent uniform strings and the adversary's advantage is zero.

Pseudorandomness of the compression function is a weaker assumption than collision resistance, and this has a practical consequence. MD5 collisions are found in seconds, yet the collision attacks do not show that MD5's compression function fails as a PRF, so HMAC-MD5 has no practical break. The margin is thin, and new designs should use HMAC with SHA-256 or better.

The HMAC bound does not depend on the message length. MACs built from a 128-bit block cipher degrade with both the number of queries $q$ and the length $\ell$ in blocks. In simplified form, the standard bounds are:

| MAC | Forgery bound |
|---|---|
| HMAC-SHA256 | $2\epsilon_{\mathrm{PRF}} + q^2/2^{257}$ |
| AES-CMAC | $\epsilon_{\mathrm{PRP}} + q^2\ell^2/2^{128}$ |
| PMAC with AES | $\epsilon_{\mathrm{PRP}} + q^2\ell/2^{128}$ |
| Poly1305 with ChaCha20 | $\epsilon_{\mathrm{PRF}} + q\ell/2^{106}$ |
| GHASH in GCM | $\epsilon_{\mathrm{PRP}} + q\ell/2^{128}$ |

HMAC is the safest of these for very long messages or very many tags under one key.

<Quiz id="q7" />

## HMAC in protocols, and HKDF {#hkdf}

HMAC is the most widely deployed MAC. The TLS 1.2 record layer offered HMAC-SHA256 and HMAC-SHA384; IPsec uses HMAC in both IKEv2 and ESP; SSH uses it for its packets; JSON Web Tokens signed with HS256, HS384 or HS512 carry HMAC tags; and OAuth 1.0 signed requests with HMAC-SHA1.

TLS 1.3 removed MAC-based record protection and allows only authenticated ciphers such as [AES-GCM and ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305). HMAC stayed at the centre of the protocol all the same, because every key TLS 1.3 uses is derived with HKDF, a key derivation function built from HMAC and specified in RFC 5869.

> [!DEFINITION] HKDF
> - **Extract:** $\mathrm{PRK} = \mathrm{HMAC}(\mathrm{salt}, \mathrm{IKM})$. The input keying material IKM may be far from uniform, such as a Diffie-Hellman shared secret; extraction concentrates its entropy into a short pseudorandom key. The salt is optional, and a random one is used where available.
> - **Expand:** $T_0$ is empty, $T_i = \mathrm{HMAC}(\mathrm{PRK},\ T_{i-1} \,\|\, \mathrm{info} \,\|\, i)$ with $i$ as one byte, and the output keying material is $T_1 \,\|\, T_2 \,\|\, \cdots$ cut to the length wanted.

The `info` string labels what a key is for. Two different labels give unrelated keys from one PRK, so a single handshake secret can yield separate keys for encryption and for authentication, and for each direction. The program in the box below builds HKDF-SHA256 from HMAC, reproduces the first test case of RFC 5869, which derives 42 bytes from a 22-byte input, and then expands two 16-byte keys labelled "client key" and "server key", which come out unrelated.

<details><summary>Full program: HKDF-SHA256 checked against RFC 5869</summary>

```python title="hkdf.py"
# HKDF-SHA256 (RFC 5869) from HMAC, checked against the RFC's test case 1.
import hashlib
import hmac


def extract(salt, ikm):
    return hmac.new(salt, ikm, hashlib.sha256).digest()


def expand(prk, info, length):
    okm, t, i = b"", b"", 1
    while len(okm) < length:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        okm, i = okm + t, i + 1
    return okm[:length]


ikm = bytes([0x0B] * 22)
salt = bytes(range(0x00, 0x0D))          # 13 bytes
info = bytes(range(0xF0, 0xFA))          # 10 bytes
prk = extract(salt, ikm)
okm = expand(prk, info, 42)
print("PRK starts", prk.hex()[:16], "| OKM starts", okm.hex()[:16])
print("RFC 5869 test 1:", prk.hex().startswith("077709362c2e32df")
      and okm.hex().startswith("3cb25f25faacd57a"))
for label in (b"client key", b"server key"):
    print(label.decode(), "->", expand(prk, label, 16).hex())
```

```text output-of="hkdf"
PRK starts 077709362c2e32df | OKM starts 3cb25f25faacd57a
RFC 5869 test 1: True
client key -> 281ccea31fb7e6922d7ec3268e37fd20
server key -> 72da2e82b09a0ca7395ae265fef4457b
```

</details>

Because the counter $i$ is a single byte, one PRK can be expanded to at most 255 blocks, or 8160 bytes with SHA-256, far more than any protocol needs.

<Quiz id="q8" />

## Keyed hashing without HMAC: KMAC and BLAKE2 {#kmac-blake2}

HMAC's double hashing exists to repair Merkle-Damgård. A hash with a different structure may not need the repair. SHA-3 is a [sponge](/sha-2-sha-3-and-modern-hashes): its output reveals only part of the internal state and the hidden capacity part stays secret, so there is no length extension, and $H(k \,\|\, m)$ with SHA3-256 is already a secure MAC. HMAC-SHA3-256 is defined, mainly so that software written against the HMAC interface can switch hashes, but wrapping SHA-3 in HMAC out of habit wastes a second pass. NIST recommends KMAC instead, a MAC defined on cSHAKE that absorbs the key once.

BLAKE2 has a keyed mode built in: the key, padded to a full block, becomes the first block the hash processes, and the MAC is a single pass over the message. In Python it is the call `hashlib.blake2b(m, key=k)`. Keyed BLAKE2b is about twice as fast as HMAC-BLAKE2b and faster than HMAC-SHA256 on processors without SHA instructions, and with a 512-bit output it shows no birthday degradation at any realistic number of queries. The keyed mode is used by libsodium's `crypto_generichash` (BLAKE2b) and by the mac1 and mac2 fields of WireGuard's handshake (BLAKE2s). It is not a NIST standard, which matters for products that must follow FIPS rules.

How these hashes look in silicon, and how the same ideas carry over to authenticating memory, is the subject of the hardware-security chapter on [hashes, MACs and lightweight AEAD](/hashes-macs-and-lightweight-aead).

## A last exercise {#last-exercise}

A device authenticates 60-byte firmware commands with $\mathrm{Mac}_k(m) = \mathrm{SHA256}(k \,\|\, m)$ and a 20-byte key. An attacker records one command and its tag. How many glue bytes does a length-extension forgery insert between the recorded command and the attacker's extra text, and what should the designers change?

> [!SOLUTION] Show solution
> 1. The hashed input is $20 + 60 = 80$ bytes.
> 2. SHA-256 appends the byte 0x80, then zero bytes, then an 8-byte length, so that the total is a multiple of 64. Since $80 + 1 + 8 = 89$, the padded input fills 128 bytes, and the number of zero bytes is $128 - 89 = 39$.
> 3. The glue is $1 + 39 + 8 = 48$ bytes, and the forged command is $60 + 48 = 108$ bytes followed by the extra text.
> 4. The fix is HMAC-SHA256 (or KMAC) with a fresh random 32-byte key, a tag of at least 128 bits, and a counter inside the MAC input so that recorded commands cannot be replayed.

The [next chapter](/cbc-mac-cmac-and-polynomial-macs) builds MACs from block ciphers and from polynomials, where the bounds in the table above come from.
