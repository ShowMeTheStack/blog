---
title: "What Cryptography Does: Goals, Adversaries, Keys and the Systems Built on Them"
slug: "what-cryptography-does"
date: "2026-12-24"
updated: "2026-12-24"
description: "What cryptography protects and against whom: the four security goals, threat models and the ladder of attacks from ciphertext-only to chosen-ciphertext, Kerckhoffs' principle, symmetric and public-key cryptography and why real systems combine them, and the primitives, protocols and systems where security is won or lost."
tags: [cryptography, security-goals, threat-models, attack-models, kerckhoffs-principle, symmetric-cryptography, public-key-cryptography, hybrid-encryption]
series: "cryptography"
series_order: 1
teaches: [crypto-hostile-channel, crypto-security-goals, crypto-threat-models, crypto-attack-models, crypto-kerckhoffs-principle, crypto-symmetric-syntax, crypto-key-distribution-problem, crypto-public-key-syntax, crypto-hybrid-encryption, crypto-primitives-protocols-systems]
mentions: [tls, authenticated-encryption, padding-oracle, man-in-the-middle, public-key-infrastructure, ecb-mode, heartbleed, textbook-rsa]
prerequisites: []
merged_from: []
---

Alice is in a café, connected to its free Wi-Fi, and she types her card number into a shop's checkout page. The bytes leave her laptop as radio waves that anyone nearby can receive, pass through a router she has never seen, and cross several networks run by companies she has never heard of before they reach the shop. Anyone who controls one of those hops could read the number, change the amount or pretend to be the shop. Without cryptography, typing a card number into that page would be about as private as shouting it across a crowded room.

Cryptography lets Alice and the shop behave as if they had a private wire between them that nobody can read or tamper with, even though every hop is public. It does this with mathematics: secret keys, and problems that nobody knows how to solve quickly without them. This chapter sets out what that private wire promises, who it is meant to stop, how the two great families of cryptography divide the work, and where real systems fail even when their mathematics is sound.

## A message crosses many hands {#hostile-path}

When Alice's browser sends a request, the request travels from her laptop to the café's access point, from there to the café's internet provider, through one or more backbone networks, into the shop's provider and finally to the shop's server. Each hop is a computer or a cable that someone else operates, and each one is a place where an attacker can sit.

![Six boxes in a column joined by arrows: Alice's laptop, the café Wi-Fi, the café's provider, the internet core, the shop's provider and the shop's server. Beside the link from the laptop to the Wi-Fi, a box says Eve, passive, reads and copies. Beside the internet core, a box says Mallory, active, changes, inserts, drops and replays. A note under the column says every hop is run by someone else.](figures/hostile-path.svg)

*Figure 1. The path from Alice to the shop. Eve only listens; Mallory can change what passes through.*

Security people give the attackers names that describe their power. **Eve** is a passive eavesdropper: she can read and copy everything that passes her point on the path, as anyone with a Wi-Fi card in the café can. **Mallory** is an active attacker: he can also modify messages, inject new ones, delete some and replay old ones, which is what a compromised router or a malicious provider can do. Cryptographic designs assume the stronger attacker, because whoever can listen at a hop can usually interfere there too.

> [!DEFINITION] Adversary
> An adversary is a party who may observe, copy, modify, delete and inject messages at any point on the path between the honest parties. A definition of security says what such a party must be unable to achieve.

The protocol that protects Alice's checkout is TLS, the "S" in HTTPS. When her browser connects, TLS first agrees on fresh keys with the server, then encrypts every byte of the web traffic and attaches an integrity tag to each record. Eve's capture of the café traffic then holds bytes that look random, and if Mallory changes any of them, the receiver's tag check fails and the connection is closed.

Data that travels is only one case. **Data at rest** sits on a disk or in a database: full-disk encryption such as BitLocker on Windows, FileVault on macOS and LUKS on Linux protects a stolen laptop, databases encrypt sensitive fields, and devices refuse firmware updates that lack the vendor's signature. **Data in use** is being computed on. Techniques such as homomorphic encryption, which computes on ciphertexts, and secure multi-party computation, where several parties compute a joint result without revealing their inputs, protect it, but they remain specialised and mostly experimental.

## Four security goals {#four-goals}

"Secure" means different things in different situations. A hospital sending test results cares that nobody else reads them; a software vendor publishing an update cares that nobody changes it; a bank receiving a transfer order cares who sent it, and may later need to prove that to a court. Cryptographers separate four goals.

> [!DEFINITION] The four goals
> - **Confidentiality**: the ciphertext reveals nothing about the message beyond what the adversary already knew.
> - **Integrity**: any change to the data is detected by the recipient.
> - **Authentication**: the recipient can verify who sent the data.
> - **Non-repudiation**: the sender cannot later deny having sent the data, because a third party can check the evidence.

Most people think of confidentiality first when they hear the word cryptography. "Reveals nothing" is a strong demand: an encryption of a salary should not even reveal whether the salary is above or below a thousand. A later chapter turns this into a precise test, in which an adversary who sees either the encryption of a message she picked or an equally long random string must guess which one she got, and may do only negligibly better than a coin toss.

The goals are related, and the relations are a common source of interview questions.

1. **Non-repudiation implies authentication.** If a judge can be convinced that Alice sent a message, Bob can certainly be convinced too. The converse fails: Bob can know a message came from Alice without being able to prove it to anyone else.
2. **Integrity and authentication usually come together.** A message authentication code (MAC) is a short tag computed from the message and a secret key. If the tag checks out, the message has not changed and it came from someone who holds the key.
3. **Confidentiality is independent of integrity.** A message can be secret yet changeable, as the program below shows, or tamper-evident yet public. A software site that publishes its downloads together with their hash values (short fixed-size fingerprints of a file) offers integrity with no secrecy at all, provided the reader gets the hash values from a source they trust.

That a secret message can still be changed surprises many people. The program encrypts the order `PAY 100 TO BOB` with a toy stream cipher, which XORs the message with a keystream made from a key. Mallory does not know the key, but he knows the format of the message. XORing the right three ciphertext bytes with the XOR of "100" and "900" changes the decrypted amount. Every program in this chapter is a toy written for learning; real systems use a vetted library.

```python title="tamper.py"
# Encryption hides a message but does not stop anyone changing it.
# A toy cipher for learning; real systems use a vetted library.
import hashlib
import hmac


def keystream(key, n):                 # SHA-256(key || counter), 32 bytes at a time
    out = b""
    for i in range((n + 31) // 32):
        out += hashlib.sha256(key + i.to_bytes(4, "big")).digest()
    return out[:n]


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


enc_key, mac_key = b"encryption key 1", b"mac key, kept 2!"
msg = b"PAY 100 TO BOB"
c = xor(msg, keystream(enc_key, len(msg)))
tag = hmac.new(mac_key, c, hashlib.sha256).digest()

# Mallory knows the format but not the key. He turns "100" into "900".
c2 = c[:4] + xor(c[4:7], xor(b"100", b"900")) + c[7:]
print("Bob decrypts:", xor(c2, keystream(enc_key, len(c2))).decode())
for name, ct in (("original", c), ("changed", c2)):
    fresh = hmac.new(mac_key, ct, hashlib.sha256).digest()
    good = hmac.compare_digest(tag, fresh)
    print(f"tag on {name} ciphertext:", "accepted" if good else "rejected")
```

```text output-of="tamper"
Bob decrypts: PAY 900 TO BOB
tag on original ciphertext: accepted
tag on changed ciphertext: rejected
```

The decryption raises no error. Without the tag, Bob would pay the larger amount. With an HMAC tag over the ciphertext, the change is caught. Combining the two goals in one construction is called **authenticated encryption**, and every modern protocol uses it.

**Who can make a tag, and who can check it.** A MAC uses one key shared by both parties. When Alice receives a valid tag she knows that Bob made it, because only she and Bob hold the key and she did not make it herself. A judge cannot draw the same conclusion, since Alice could have computed the tag herself. A MAC therefore gives authentication but no non-repudiation. A **digital signature** is produced with a private key that only the signer has and is checked with a public key that anyone can have, so a valid signature is evidence a third party can check.

| Goal | Symmetric | Public-key |
|---|---|---|
| Confidentiality | AES-GCM, ChaCha20-Poly1305 | RSA encryption, ElGamal |
| Integrity | HMAC, CMAC | a hash plus a signature |
| Authentication | a MAC | ECDSA, Ed25519 signatures |
| Non-repudiation | none | a signature |

Authenticated encryption schemes such as AES-GCM cover confidentiality, integrity and authentication at once. TLS uses them for the data and adds a signature from the server during the handshake, so the whole protocol relies on the goals working together.

<Quiz id="q1" />

<Quiz id="q2" />

## Threat models {#threat-models}

A claim that a system is "secure" means nothing until it says against whom. A **threat model** makes that explicit in three parts.

1. **Access**: what the adversary can see and do. Can she only listen, or can she modify traffic? Can she ask the system to encrypt or decrypt things for her?
2. **Computational power**: what she can compute. The usual assumption is any algorithm that runs in time polynomial in the key length; some analyses also allow a quantum computer, and a few allow unlimited computation.
3. **Goal**: what counts as a win. She might want to recover the key, to tell two encryptions apart, or to forge a tag or a signature on a message nobody signed.

Here is the threat model behind HTTPS. The attacker controls the network: every packet between the browser and the server can be read, held back, sent again or altered. She cannot steal the server's private key from the server's memory, and the browser's own machine is assumed to be clean. Under these assumptions, TLS 1.3 gives the connection confidentiality, integrity and authentication of the server. The second assumption matters as much as the first. If key theft were inside the model, no protocol could help, because whoever holds the server's key can impersonate the server. Writing such exclusions down makes it possible to see what a system does not promise.

## A ladder of attacks {#attack-models}

The access part of a threat model is graded into four standard levels. They are listed here from the weakest attacker to the strongest.

- **Ciphertext-only attack (COA).** The attacker sees only ciphertexts. Classical ciphers such as Caesar's and Vigenère's fall even to this, as the [next chapter](/secret-writing-and-the-security-mindset) shows.
- **Known-plaintext attack (KPA).** The attacker also knows some pairs of plaintext and ciphertext. Such pairs are easy to come by, because real messages have fixed formats: email headers, HTTP status lines, the stock greetings that Enigma operators put at the start of their messages.
- **Chosen-plaintext attack (CPA).** The attacker can choose plaintexts and obtain their encryptions. She may send emails that a server encrypts, or trigger a web page that encrypts data she supplied.
- **Chosen-ciphertext attack (CCA).** The attacker can also submit ciphertexts of her choice and learn their decryptions, with one exception: she may not ask for the decryption of the challenge ciphertext she is trying to break.

![Four nested rounded rectangles. The innermost, COA, says sees ciphertexts. Around it KPA adds known plaintext and ciphertext pairs; around that CPA adds encryptions of chosen plaintexts; the outermost, CCA, adds decryptions of chosen ciphertexts other than the challenge. An arrow on the right points upward and is labelled stronger attacker.](figures/attack-models.svg)

*Figure 2. Each attack model gives the attacker everything the inner ones give, and more.*

Because each level includes the powers of the levels inside it, security against a stronger attacker implies security against every weaker one:

$$
\begin{aligned}
\text{CCA-secure} &\Rightarrow \text{CPA-secure}\\
&\Rightarrow \text{KPA-secure}\\
&\Rightarrow \text{COA-secure}.
\end{aligned}
$$

The implications run in that direction only. A scheme can resist known plaintext and still fall to chosen plaintext. Modern schemes are expected to resist chosen-plaintext attacks at the least, and practical encryption aims for security against chosen-ciphertext attacks, which the security-games chapters later in the series define precisely.

A known-plaintext attack can be devastating against a careless design. The toy cipher below encrypts every message with the same keystream. Once the bank publishes a notice that it also sent encrypted, Eve holds one plaintext and its ciphertext, and XORing them gives the keystream itself.

```python title="kpa.py"
# A known-plaintext attack on a toy cipher that reuses one keystream.
# For learning only; real systems use a vetted library and a fresh nonce.
import hashlib

KEY = b"bank master key"
STREAM = hashlib.sha256(KEY).digest()      # 32 bytes, reused for every message


def encrypt(msg):
    return bytes(m ^ s for m, s in zip(msg, STREAM))


notice = b"Branch closed on Monday"         # public later: a known pair
c1 = encrypt(notice)
c2 = encrypt(b"Your new PIN is 7319")       # the secret message

# Eve holds (notice, c1) and c2, but not KEY.
stream = bytes(m ^ c for m, c in zip(notice, c1))
print("keystream bytes recovered:", len(stream))
print("second message reads:", bytes(c ^ s for c, s in zip(c2, stream)).decode())
print("equal to the real keystream:", stream == STREAM[:len(stream)])
```

```text output-of="kpa"
keystream bytes recovered: 23
second message reads: Your new PIN is 7319
equal to the real keystream: True
```

Eve recovers the keystream by XOR alone, and the key stays secret. The fix is to make every encryption different, which is why real stream ciphers take a fresh number, a nonce, for each message.

**A real chosen-ciphertext attack.** Chosen-ciphertext attacks sound far-fetched until one notices that servers decrypt whatever arrives. In a padding-oracle attack, a server decrypts a ciphertext in CBC mode, a common way of encrypting a long message block by block, checks its padding and then its MAC, and replies with a different error for each failure. The attacker sends modified ciphertexts and watches which error comes back. Each reply leaks a little about the plaintext, so the server has become a decryption service that answers one question at a time, which is exactly the power the CCA model grants. Serge Vaudenay described the attack in 2002, and variants of it broke deployed TLS and web frameworks for years afterwards. The lesson for implementers is that error messages are part of the output and must not depend on secret data.

<Quiz id="q3" />

<Quiz id="q4" />

## Kerckhoffs' principle {#kerckhoffs}

In 1883 Auguste Kerckhoffs, a Dutch-born linguist teaching in France, published "La cryptographie militaire" in the *Journal des sciences militaires*. It set out six requirements for military ciphers. The second is the one that shaped modern cryptography: the system must not require secrecy, and it must be able to fall into the hands of the enemy without causing trouble.

> [!DEFINITION] Kerckhoffs' principle
> The security of a cryptosystem must survive the publication of every part of it other than the key $k$: the algorithm, its source code, the hardware it runs on and every ciphertext.

The opposite approach, hoping that attackers never learn how the system works, is called **security through obscurity**. It fails for three reasons.

1. **Keys are cheap to replace and algorithms are not.** If a key leaks, the owner generates a new one in a second. If a secret algorithm leaks, through a reverse-engineered device or a departing employee, every deployed copy must be redesigned and replaced.
2. **Secret designs are reviewed by few people.** The ciphers that protect most traffic today were chosen in the open. AES came out of a public competition run by NIST, SHA-3 out of another, and TLS 1.3 was designed in public by the IETF. Hundreds of cryptographers attacked each of them before it was standardised.
3. **Secret designs have a poor record.** The Content Scramble System on DVDs, the A5/1 cipher of GSM phones and the Crypto-1 cipher of MIFARE Classic transit cards were all kept secret, and all collapsed soon after their designs leaked or were reverse-engineered. Enigma relied partly on obscurity and was broken. AES has been public since its standard appeared in 2001, and no practical attack on it is known.

The principle puts the whole burden on the key, so the key space must be too large to search. A Caesar cipher, which shifts every letter by the same amount, has 26 keys, and a child can try them all. AES-128 has $2^{128}$ keys. An attacker who tests $10^{12}$ keys per second would need

$$
\frac{2^{128}}{10^{12} \times 3.16 \times 10^{7}} \approx 1.1 \times 10^{19}
$$

years to try them all, where $3.16 \times 10^{7}$ is the number of seconds in a year. Bruce Schneier opened his *Applied Cryptography* by distinguishing cryptography that keeps a younger sibling out of your files from cryptography that keeps out governments; a large key space is necessary for the second kind, though far from sufficient. Every scheme in this series is specified completely, and its security rests only on its keys and on mathematical problems believed to be hard.

<Quiz id="q5" />

## Symmetric cryptography {#symmetric}

In **symmetric** cryptography, also called secret-key or shared-key cryptography, both parties hold the same key. One key encrypts and the same key decrypts.

> [!DEFINITION] Symmetric encryption
> A symmetric encryption scheme is three algorithms.
> - $\mathrm{Gen}(1^\lambda) \to k$ picks a key, where $\lambda$ is the security parameter (roughly, the key length in bits).
> - $\mathrm{Enc}_k(m) \to c$ encrypts a message $m$ into a ciphertext $c$.
> - $\mathrm{Dec}_k(c) \to m$ decrypts.
>
> **Correctness** requires $\mathrm{Dec}_k(\mathrm{Enc}_k(m)) = m$ for every message $m$ and every key $k$ that $\mathrm{Gen}$ can output.

The notation $1^\lambda$ is a string of $\lambda$ ones. It is a convention for saying that Gen may run in time polynomial in $\lambda$.

Symmetric algorithms are fast. AES running on the AES instructions of a modern processor encrypts tens of gigabytes per second, and ChaCha20 reaches several gigabytes per second in plain software. That is why symmetric ciphers encrypt disks, VPN tunnels and video streams.

Their weakness is the other side of the same coin. Both parties need the same key, and they need it before they can talk privately, so they must already have some secure way to exchange it. With many people the problem grows quickly. If every pair of $n$ users needs its own key, the number of keys is the number of pairs,

$$
\binom{n}{2} = \frac{n(n-1)}{2}.
$$

The program counts the pairs one at a time and checks them against the formula.

<details><summary>Full program</summary>

```python title="keycount.py"
# How many keys do n people need so that every pair can talk privately?
from itertools import combinations

for n in (2, 3, 10, 100, 1000):
    shared = sum(1 for _ in combinations(range(n), 2))    # count the pairs one by one
    assert shared == n * (n - 1) // 2                      # and check the formula
    print(f"{n:5d} users: {shared:7d} shared keys or {n:5d} key pairs")
```

```text output-of="keycount"
    2 users:       1 shared keys or     2 key pairs
    3 users:       3 shared keys or     3 key pairs
   10 users:      45 shared keys or    10 key pairs
  100 users:    4950 shared keys or   100 key pairs
 1000 users:  499500 shared keys or  1000 key pairs
```

</details>

A company of 1000 employees would need $1000 \times 999 / 2 = 499{,}500$ shared keys, nearly half a million, each delivered securely and each stored by two people. The last column is what public-key cryptography needs instead: one key pair per person.

![A chart of the number of keys against the number of users from 0 to 100. A curve rising ever more steeply shows the shared keys, n(n-1)/2, reaching 4950 at 100 users. A straight line close to the bottom shows the key pairs, n, reaching 100. A dot marks each end value.](figures/key-scaling.svg)

*Figure 3. Shared keys grow with the square of the number of users; key pairs grow in proportion to it.*

<Quiz id="q6" />

## Public-key cryptography {#public-key}

In **public-key** (asymmetric) cryptography, each user has two keys that belong together: a public key $pk$, which may be published to the whole world, and a secret key $sk$, which never leaves its owner.

> [!DEFINITION] Public-key encryption and signatures
> **Encryption.** $\mathrm{KeyGen}(1^\lambda) \to (pk, sk)$; anyone computes $\mathrm{Enc}_{pk}(m) \to c$; only the owner computes $\mathrm{Dec}_{sk}(c) \to m$.
>
> **Signatures.** $\mathrm{KeyGen}(1^\lambda) \to (pk, sk)$; only the owner computes $\mathrm{Sign}_{sk}(m) \to \sigma$; anyone computes $\mathrm{Vrfy}_{pk}(m, \sigma) \to \{0, 1\}$, where 1 means valid.

For encryption the public key encrypts and only the secret key decrypts, so anyone can send Alice a message only she can read. For signatures the direction reverses: the secret key produces and the public key checks. Since only Alice can produce a signature that her public key accepts, anyone can verify it, and that is what gives signatures non-repudiation.

The program below shows both directions with RSA and absurdly small primes. How RSA works and why it is secure is the subject of a later chapter; here only the roles of the two keys matter. The program also checks correctness the hard way, by encrypting and decrypting every possible message.

```python title="toy_rsa.py"
# Textbook RSA with tiny primes, to show which key does which job.
# A toy for learning; real systems use a vetted library, large keys and padding.
p, q = 61, 53
n, phi = p * q, (p - 1) * (q - 1)
e = 17                               # public exponent
d = pow(e, -1, phi)                  # private exponent: e * d = 1 mod phi
print("public key (n, e) =", (n, e), "  private key d =", d)

# Correctness: decryption undoes encryption for every message 0 .. n-1.
assert all(pow(pow(m, e, n), d, n) == m for m in range(n))

m = 65
c = pow(m, e, n)                     # anyone can encrypt with the public key
print("encrypt", m, "->", c, "  decrypt ->", pow(c, d, n))

h = 123                              # stands in for the digest of a document
s = pow(h, d, n)                     # only the private key can sign
print("signature on", h, "is", s)
for claim in (123, 124):
    print("verify against", claim, "->", pow(s, e, n) == claim)
```

```text output-of="toy_rsa"
public key (n, e) = (3233, 17)   private key d = 2753
encrypt 65 -> 2790   decrypt -> 65
signature on 123 is 2746
verify against 123 -> True
verify against 124 -> False
```

The signature 2746 checks out for the value 123 and fails for 124, so anyone holding the public key $(3233, 17)$ can tell an altered document from the signed one.

With $n$ users the public-key world needs only $n$ key pairs, and nobody has to meet anybody in secret beforehand. Two limits remain.

**Speed.** Public-key operations are slow. A server performs only a few thousand RSA-2048 decryptions per second, and one elliptic-curve scalar multiplication costs about a thousand to ten thousand times as much as encrypting one AES block with hardware support. Bulk data is therefore never encrypted with public-key operations directly.

**Key authenticity.** A public key needs no secrecy, but it does need authenticity. Suppose Bob looks up Alice's public key in a directory and Mallory has replaced it with his own. Bob encrypts to Mallory's key, Mallory decrypts, reads and re-encrypts the message to Alice's real key, and neither Alice nor Bob notices anything. This is the **man-in-the-middle attack**. The usual defence is a **public-key certificate**: a statement "this key belongs to Alice", signed by a third party whose own public key Bob already trusts. The system of such authorities is the public-key infrastructure that the last chapters of the series describe.

<Quiz id="q7" />

## Hybrid encryption {#hybrid}

Each family has the strength the other lacks. Symmetric ciphers are fast but need a shared key; public-key methods need no prior secret but are slow. **Hybrid encryption** uses each for what it does well.

1. A public-key step establishes a fresh symmetric key $k$ over the open network, for example by a Diffie-Hellman exchange or by a KEM (key encapsulation mechanism).
2. An authenticated symmetric cipher, called an AEAD (authenticated encryption with associated data), such as AES-GCM or ChaCha20-Poly1305, encrypts all the data under $k$.

![Two lanes between Alice and Bob. In the top lane, labelled once per connection, a public-key exchange box sends small messages both ways over the public network and produces the same symmetric key k on both sides. In the bottom lane, labelled every byte, k feeds an AEAD encryption box on Alice's side and an AEAD decryption box on Bob's side, with a wide arrow of ciphertext between them.](figures/hybrid.svg)

*Figure 4. The slow public-key step handles a few hundred bytes once; the fast symmetric step handles everything else.*

The slow step runs once per connection on a few hundred bytes; the fast step runs on everything else. TLS 1.3 works this way, and so do the Signal messaging protocol, SSH and nearly every other modern protocol. Hybrid designs keep public-key cryptography for the two jobs only it can do, agreeing on keys and signing, and leave bulk data to symmetric ciphers.

## Primitives, protocols and systems {#ecosystem}

A perfect cipher does not by itself make a secure product. Cryptography in practice is built in three layers.

> [!DEFINITION] Three layers
> - A **primitive** is a basic algorithm with a precise security definition: AES, SHA-256, Ed25519, X25519, ML-KEM.
> - A **protocol** is a set of rules that combines primitives to reach a goal: TLS 1.3, Signal, WPA3, SSH.
> - A **system** is a deployment in software and hardware: a browser, a messaging app, a VPN client, a disk-encryption tool.

TLS 1.3 combines a key exchange, an AEAD cipher and a signature scheme. Signal combines the X3DH key agreement with the Double Ratchet, which keeps changing keys so that a stolen key exposes neither past messages (forward secrecy) nor, after a few exchanges, future ones (post-compromise security). A system adds everything the mathematics never sees: correct code, memory safety, a good source of random numbers, safe key storage and a user interface that does not mislead.

![Three stacked bars, primitives at the bottom, protocols in the middle and systems on top, with an arrow on the left saying each layer builds on the one below. Beside each bar are its examples and one way it fails: primitives, a weak algorithm such as DES or MD5; protocols, misuse such as AES in ECB mode; systems, an implementation bug such as Heartbleed or a timing leak.](figures/layers.svg)

*Figure 5. The three layers, and a way each one can fail.*

Each layer has its own way of failing.

- **A weak primitive.** DES has a key so short that a single machine can search it, and MD5 has practical collisions. No protocol built on them can be stronger than they are.
- **A misused primitive.** AES is strong, but using it in ECB mode, which encrypts every 16-byte block independently with the same key, makes equal plaintext blocks give equal ciphertext blocks. The program below shows the leak with a keyed stand-in for a block cipher.
- **A broken implementation.** Heartbleed, disclosed in 2014, was a missing bounds check in OpenSSL's handling of TLS heartbeat messages. A short request made the server send back up to about 64 kilobytes of its memory, sometimes including private keys. TLS and its primitives were sound; the bug was in the C code.
- **A side channel.** Code whose running time or power use depends on secret bits can leak a key to an attacker who only measures. The hardware-security chapters cover this in depth, starting from [AES inside out](/aes-inside-out).

```python title="ecb_leak.py"
# Deterministic block-by-block encryption shows which blocks repeat.
# HMAC truncated to 16 bytes stands in for a block cipher; a toy for learning.
import hashlib
import hmac

KEY = b"demo key"


def E(block, tweak=b""):
    return hmac.new(KEY, tweak + block, hashlib.sha256).digest()[:16]


msg = b"ATTACK AT DAWN!!" * 2 + b"HOLD THE BRIDGE!" + b"ATTACK AT DAWN!!"
blocks = [msg[i:i + 16] for i in range(0, len(msg), 16)]
same = [E(b) for b in blocks]                       # every block treated alike
varied = [E(b, bytes([i])) for i, b in enumerate(blocks)]   # block number mixed in
for b, c1, c2 in zip(blocks, same, varied):
    print(b.decode(), "  alike", c1.hex()[:6], "  numbered", c2.hex()[:6])
print("distinct outputs:", len(set(same)), "alike,", len(set(varied)), "numbered")
```

```text output-of="ecb_leak"
ATTACK AT DAWN!!   alike 7d9a20   numbered 937206
ATTACK AT DAWN!!   alike 7d9a20   numbered 94037b
HOLD THE BRIDGE!   alike c4cd09   numbered 3109e2
ATTACK AT DAWN!!   alike 7d9a20   numbered 1d5ace
distinct outputs: 2 alike, 4 numbered
```

Eve sees that the first, second and fourth blocks are the same order without knowing the key. Mixing in the block number hides repetition inside one message, but two messages would still repeat each other; real modes also mix in a fresh nonce per message, as the chapters on modes of operation explain.

A system is only as strong as its weakest layer, and attackers go for the weakest. In practice that is rarely the primitive. This series teaches the first two layers, primitives and protocols, and points to the hardware-security series for the third where hardware is involved.

<Quiz id="q8" />

## Standards and libraries {#standards}

Nobody should invent their own cipher for a product, and in practice nobody has to. Three kinds of bodies publish the designs that everyone uses.

- **NIST**, the US National Institute of Standards and Technology, runs open competitions. AES was chosen in a five-year public process from 1997 to 2001, starting from fifteen candidates; SHA-3 came out of a competition from 2007 to 2012; and a post-quantum process that began in 2016 produced, in 2024, the standards ML-KEM for key encapsulation and ML-DSA and SLH-DSA for signatures.
- **The IETF**, the Internet Engineering Task Force, writes internet protocols as RFCs: TLS 1.3 is RFC 8446, the ChaCha20-Poly1305 AEAD is RFC 8439 and the HKDF key-derivation function is RFC 5869.
- **The IEEE** writes the Wi-Fi standards, IEEE 802.11. WPA3 uses SAE, a password-authenticated key exchange that resists offline guessing of the Wi-Fi password.

Standards let a browser from one company talk to a server from another, and they concentrate the world's cryptanalysts on a few designs, so weaknesses are found before they are exploited.

The same reasoning applies to code. Programmers use well-reviewed libraries:

- **OpenSSL**, written in C, is the most widely deployed TLS library and sits behind web servers such as Apache and nginx; it is powerful and complex.
- **BoringSSL** began as a Google fork of OpenSSL; Chrome and Android ship it, and Google keeps its interface trimmed and fuzzes it heavily.
- **libsodium** offers a small, opinionated interface that is hard to misuse: it chooses the algorithms and the nonce handling for you.
- The Python package **cryptography** offers safe recipes such as Fernet for everyday tasks and keeps the raw primitives in a separate module named "hazmat" for those who know what they are doing.

Writing a primitive from scratch for production is almost never right. The toy programs in this series exist so that you understand what the libraries do, and the habit worth forming is to reach for a vetted library whenever real data is involved.

## A threat model to write yourself {#exercise}

A note-taking app keeps your notes on its company's servers so that they appear on your phone and your laptop. The company promises "end-to-end encryption". Write a threat model for that promise in the three parts of this chapter, and say which goals it needs and which family of cryptography does each job.

> [!SOLUTION] Show solution
> 1. **Access.** The adversary controls the network, as in the HTTPS model, and also the company's servers: she can read, change, delete and replay everything stored there. She has no access to the user's own phone and laptop; if she did, no encryption could help, so the model says so.
> 2. **Computational power.** Polynomial time in the key length, the standard assumption.
> 3. **Goal.** To learn anything about a note's contents, or to make a device accept a note the user never wrote or an old version in place of the current one.
> 4. **Goals needed.** Confidentiality against the server, plus integrity and authentication of each note. Non-repudiation is not needed, since only the user's own devices check the notes.
> 5. **Mechanism.** The devices share a symmetric key that the server never sees and encrypt every note with authenticated encryption, so a changed note is rejected. Adding a new device needs a public-key step, with the new device's key checked by a device the user already trusts; otherwise the server could slip in its own key, a man-in-the-middle attack. Detecting replayed old versions needs a counter or version number inside the authenticated data.

The rest of the series follows the layers upward. After this chapter and the next, it builds the mathematics that public-key cryptography needs (modular arithmetic, groups, finite fields and probability) and the precise definitions of security. It then treats symmetric cryptography: stream and block ciphers, modes of operation, hash functions and MACs. Public-key cryptography comes last, because it is built from the symmetric primitives and from that mathematics, and it ends with the public-key certificates that make public keys trustworthy.

The [next chapter](/secret-writing-and-the-security-mindset) goes back in time, to the ciphers that people used before any of these ideas were understood and the ways each one was broken, and draws from that history the habits of thought that the rest of the series relies on.

## Sources {#sources}

- Kerckhoffs, "La cryptographie militaire", *Journal des sciences militaires*, 1883.
- Katz and Lindell, *Introduction to Modern Cryptography*, third edition, CRC Press, 2021.
- Rescorla, RFC 8446, the specification of TLS 1.3, 2018.
- Nir and Langley, RFC 8439, "ChaCha20 and Poly1305 for IETF Protocols", 2018.
- Krawczyk and Eronen, RFC 5869, "HMAC-based Extract-and-Expand Key Derivation Function (HKDF)", 2010.
- NIST FIPS 197, "Advanced Encryption Standard (AES)", 2001.
- NIST FIPS 203, 204 and 205 (ML-KEM, ML-DSA, SLH-DSA), 2024.
- Vaudenay, "Security Flaws Induced by CBC Padding: Applications to SSL, IPSEC, WTLS...", EUROCRYPT 2002.
- Durumeric et al., "The Matter of Heartbleed", Internet Measurement Conference, 2014.
- Schneier, *Applied Cryptography*, second edition, Wiley, 1996.
- Ferguson, Schneier and Kohno, *Cryptography Engineering*, Wiley, 2010.
