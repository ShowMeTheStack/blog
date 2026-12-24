---
title: "Man-in-the-Middle, KEMs and Forward Secrecy"
slug: "man-in-the-middle-kems-and-forward-secrecy"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why plain Diffie-Hellman fails against an attacker who can change messages, and how STS, SIGMA, certificates, pre-shared keys and PAKEs tie a key to an identity. Then key encapsulation against key agreement, hybrid post-quantum exchange, and forward secrecy from ephemeral keys, erasure and ratchets."
tags: [cryptography, key-exchange, man-in-the-middle, authenticated-key-exchange, sigma, pake, kem, hybrid-key-exchange, forward-secrecy, double-ratchet, tls]
series: "cryptography"
series_order: 41
teaches: [crypto-active-adversary, crypto-mitm-on-diffie-hellman, crypto-identity-misbinding, crypto-station-to-station, crypto-sigma-protocol, crypto-certificate-authenticated-key-exchange, crypto-psk-authenticated-key-exchange, crypto-ake-security-models, crypto-pake, crypto-balanced-and-augmented-pake, crypto-kem-vs-key-agreement, crypto-contributory-key-agreement, crypto-hybrid-key-exchange, crypto-kem-combiners, crypto-retroactive-decryption, crypto-forward-secrecy, crypto-ephemeral-diffie-hellman, crypto-key-erasure, crypto-tls13-handshake, crypto-tls12-rsa-key-transport, crypto-double-ratchet, crypto-post-compromise-security, crypto-static-semi-static-ephemeral-dh, crypto-zero-rtt]
mentions: [diffie-hellman, ecdh, x25519, ed25519, hkdf, hmac, ml-kem, key-encapsulation-mechanism, ind-cca, shor-algorithm, harvest-now-decrypt-later, certificates, ikev2, wireguard, ssh, x3dh, heartbleed, logjam, oprf]
prerequisites: [diffie-hellman-and-ecdh, eddsa-and-ed25519, elgamal-and-hybrid-encryption, macs-and-hmac]
merged_from: []
---

The [previous chapter](/diffie-hellman-and-ecdh) showed two strangers agreeing on a secret while an eavesdropper copies every byte, and argued that the eavesdropper learns nothing useful as long as the computational Diffie-Hellman problem is hard. That argument assumed an attacker who only listens. This chapter drops the assumption. It shows how an attacker who can change messages defeats plain Diffie-Hellman and how real protocols tie a key to an identity. It then compares key encapsulation with key agreement, which explains why post-quantum key exchange looks the way it does, and ends with forward secrecy: how fresh keys for every connection keep yesterday's traffic safe when a server's long-term key is stolen tomorrow.

The programs use X25519 and Ed25519 written from their RFCs and checked against the test vectors printed there. They are for learning; real systems use a vetted library.

## Passive and active attackers {#active}

A **passive** attacker, usually called Eve, records traffic. An **active** attacker, Mallory, controls the network. She can read every message, hold it back, change it, replay an old one or inject one of her own, and she may also be a registered user of the system with keys of her own. Dolev and Yao made this the standard model for analysing protocols in 1983: the network itself is the adversary, and the honest parties can rely only on their cryptography.

Mallory is a realistic opponent. Whoever runs a Wi-Fi access point, a router, a DNS resolver or a company proxy sits on the path and can rewrite packets. Against Eve, plain Diffie-Hellman is secure. Against Mallory it gives no protection at all, which is why every deployed protocol wraps it in an **authenticated key exchange** (AKE). The first half of this chapter builds one.

## The man-in-the-middle attack {#mitm}

Mallory runs one Diffie-Hellman exchange with Alice and a second one with Bob, and in each she plays the part of the absent party.

> [!DEFINITION] Mallory in the middle
> Mallory picks two private exponents $m_1$ and $m_2$. On its way to Bob she replaces Alice's value $A = g^a$ by $M_1 = g^{m_1}$, and on its way to Alice she replaces Bob's value $B = g^b$ by $M_2 = g^{m_2}$. Alice computes $K_A = M_2^{\,a} = g^{a m_2}$, Bob computes $K_B = M_1^{\,b} = g^{b m_1}$, and Mallory computes both keys as $A^{m_2}$ and $B^{m_1}$.

A small group with $p = 23$ and $g = 5$ shows the whole run.

1. Alice picks $a = 6$ and sends $A = 5^6 \bmod 23 = 8$.
2. Mallory holds it back, picks $m_1 = 3$ and sends Bob $M_1 = 5^3 \bmod 23 = 10$.
3. Bob picks $b = 15$ and sends $B = 5^{15} \bmod 23 = 19$.
4. Mallory holds it back, picks $m_2 = 7$ and sends Alice $M_2 = 5^7 \bmod 23 = 17$.
5. Alice computes $K_A = 17^6 \bmod 23 = 12$. Mallory gets the same number as $8^7 \bmod 23 = 12$.
6. Bob computes $K_B = 10^{15} \bmod 23 = 5$. Mallory gets it as $19^3 \bmod 23 = 5$.

Without Mallory both sides would have computed $19^6 \bmod 23 = 8^{15} \bmod 23 = 2$. Instead Alice holds 12, Bob holds 5, and Mallory holds both.

![Alice, Mallory and Bob stand in a row with time running down. Alice sends A = 8 toward Bob; Mallory keeps it and sends M1 = 10 to Bob instead. Bob sends B = 19; Mallory keeps it and sends M2 = 17 to Alice. Alice ends with K_A = 12, Bob with K_B = 5, and Mallory knows 12 and 5. The group is p = 23 with g = 5.](figures/mitm.svg)

*Figure 1. Two exchanges instead of one: Mallory shares 12 with Alice and 5 with Bob.*

From then on Mallory relays the traffic. She decrypts each message from Alice with $K_A$, reads it, changes it if she likes, encrypts it again under $K_B$ and forwards it to Bob, and does the same in the other direction. Both victims see a run that completed normally and keys that work. Nothing they receive shows that their keys differ.

The program runs the attack with full-size X25519 keys. Its cipher is a toy XOR with a SHA-256 keystream, enough to show Mallory reading and rewriting a payment.

```python title="mitm.py"
# Mallory sits between Alice and Bob during an unauthenticated X25519 exchange.
import hashlib
from x25519 import x25519, public


def secret(name):                    # fixed private keys, so every run is the same
    return hashlib.sha256(name.encode()).digest()


def toy_cipher(key, data):           # XOR with a SHA-256 keystream (up to 32 bytes)
    stream = hashlib.sha256(b"stream" + key).digest()
    return bytes(x ^ y for x, y in zip(data, stream))


a, b, m1, m2 = secret("a"), secret("b"), secret("m1"), secret("m2")
A, B = public(a), public(b)
M1, M2 = public(m1), public(m2)      # Mallory sends M1 to Bob and M2 to Alice
KA, KB = x25519(a, M2), x25519(b, M1)
print("K_A equals K_B:", KA == KB)
print("Mallory computes K_A:", x25519(m2, A) == KA, "and K_B:", x25519(m1, B) == KB)

wire = toy_cipher(KA, b"pay 100 to Carol")           # Alice to "Bob"
read = toy_cipher(x25519(m2, A), wire)                # Mallory decrypts ...
wire = toy_cipher(x25519(m1, B), read.replace(b"100 to Carol", b"900 to Mallory"))
print("Mallory read:", read.decode())
print("Bob received:", toy_cipher(KB, wire).decode())
```

```text output-of="mitm"
K_A equals K_B: False
Mallory computes K_A: True and K_B: True
Mallory read: pay 100 to Carol
Bob received: pay 900 to Mallory
```

<details><summary>Full program: X25519 from RFC 7748, with the RFC's test vectors</summary>

```python title="x25519.py"
# X25519 as defined in RFC 7748, checked against the RFC's own test vectors.
P = 2**255 - 19
A24 = 121665
BASE = (9).to_bytes(32, "little")


def clamp(k):
    b = bytearray(k)
    b[0] &= 248
    b[31] &= 127
    b[31] |= 64
    return int.from_bytes(b, "little")


def x25519(k, u):
    n = clamp(k)
    x1 = int.from_bytes(u, "little") & ((1 << 255) - 1)
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):           # the Montgomery ladder
        bit = (n >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb = a * a % P, b * b % P
        e = aa - bb
        da, cb = d * a % P, c * b % P
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + A24 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def public(k):
    return x25519(k, BASE)


if __name__ == "__main__":
    h = bytes.fromhex
    a = h("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    b = h("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    A = h("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a")
    B = h("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f")
    K = h("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")
    print("public keys match RFC 7748:", public(a) == A and public(b) == B)
    print("shared secret matches RFC 7748:", x25519(a, B) == K == x25519(b, A))
```

```text id="x25519-out"
public keys match RFC 7748: True
shared secret matches RFC 7748: True
```

</details>

Picture a customer in a café whose laptop joins a Wi-Fi network that Mallory runs, and who then opens a connection to the bank. If the key exchange is unauthenticated, Mallory can read the login, change the amount and payee of a transfer and inject transactions of her own, while the customer and the bank both see a working encrypted session. Stopping exactly this is why HTTPS makes the bank prove its identity with a TLS certificate.

<Quiz id="q1" />

## What a Diffie-Hellman key is bound to {#binding}

The attack works because nothing in plain Diffie-Hellman refers to Alice or to Bob. The protocol gives Alice a key that she shares with whoever sent the value she received. The key is tied to two public values, and nothing ties those values to people. Security against Eve says that an outsider cannot compute the key. It says nothing about who is on the other end.

A protocol that adds authentication must therefore bind each Diffie-Hellman value to the long-term identity of its owner in a way that Mallory cannot copy. Doing this carelessly leaves a subtler failure.

> [!DEFINITION] Identity misbinding (unknown key share)
> A run ends with Alice believing that she shares the key with Bob, while Bob believes that he shares the same key with a third party, Charlie.

Charlie does not need to learn the key for this to hurt. Suppose Bob is a bank and Alice deposits a cheque over the connection. Bob credits whoever he thinks is on the other end, so Alice's money lands in Charlie's account. The attacker here is an insider: Charlie holds a genuine long-term key of his own.

## Signing the exchange: Station-to-Station {#sts}

The natural fix is for each side to sign its Diffie-Hellman value with a long-term signing key, such as an [Ed25519](/eddsa-and-ed25519) key whose public half the other side already trusts. The Station-to-Station protocol (STS) of Diffie, van Oorschot and Wiener, published in 1992, does this and is careful about what is signed.

1. Alice sends $A = g^a$.
2. Bob sends $B = g^b$ and $\sigma_B = \mathrm{Sign}_{sk_B}(A \,\|\, B)$.
3. Alice verifies $\sigma_B$ with Bob's public key and sends $\sigma_A = \mathrm{Sign}_{sk_A}(A \,\|\, B)$.
4. Bob verifies $\sigma_A$, and both use $K = g^{ab}$.

Mallory's swap now fails. Bob signs the pair he saw, $(M_1, B)$, while Alice checks a signature on $(A, M_2)$. To fool Alice, Mallory would need Bob's signature on a pair that contains $M_2$, and she cannot forge one.

Each side signs both values for a reason. A signature on Bob's own $B$ alone means the same thing in every run of the protocol, so Mallory can replay the signed pair $(B, \sigma_B)$ into another run, where it vouches for a value Bob is not using there. Combined with the relay described next, the replay produces a misbinding, and if one old $b$ ever leaks, the old signed pair lets Mallory pose as Bob for good. Including the partner's fresh value makes each signature valid in one run only.

Signing both values still leaves the insider. Charlie forwards Alice's $A$ to Bob as if it were his own value. Bob replies to Charlie with $B$ and his signature on $(A, B)$, and Charlie passes both to Alice, who accepts them because they really come from Bob. Charlie then signs $(A, B)$ with his own key and sends that to Bob, who accepts it too. Charlie never needed $a$ or $b$. Alice and Bob now share $g^{ab}$, which Charlie does not know, but Bob believes his partner is Charlie. The full STS protocol therefore encrypts each signature under $K$: only a party that holds the session key can produce a valid message, and as a bonus Eve no longer sees who is talking.

```python title="sts.py"
# What a signed Diffie-Hellman exchange must sign, and what SIGMA adds.
import hashlib, hmac
from x25519 import x25519, public
from ed25519 import keypair, sign, verify

def secret(name): return hashlib.sha256(name.encode()).digest()
(skA, pkA), (skB, pkB), (skC, pkC) = (keypair(secret(n)) for n in ("Al", "Bo", "Ch"))
a, b, m1, m2 = secret("a"), secret("b"), secret("m1"), secret("m2")
A, B, M1, M2 = public(a), public(b), public(m1), public(m2)

# 1. Mallory swaps the values. Bob signs what he saw, (M1, B); Alice checks (A, M2).
print("Alice accepts Mallory's M2:", verify(pkB, A + M2, sign(skB, M1 + B)))

# 2. Charlie, a registered user, relays Alice's A to Bob as his own value.
sigB = sign(skB, A + B)         # Bob believes his partner is Charlie
sigC = sign(skC, A + B)         # Charlie signs the pair; he knows neither a nor b
print("Alice accepts Bob:", verify(pkB, A + B, sigB))
print("Bob accepts Charlie:", verify(pkC, A + B, sigC))
print("Alice and Bob share a key:", x25519(a, B) == x25519(b, A))

# 3. SIGMA: each side also MACs its own name under a key derived from g^ab.
def mac_key(shared): return hashlib.sha256(b"mac key" + shared).digest()
macA = hmac.new(mac_key(x25519(a, B)), b"Alice", "sha256").digest()  # sent by Alice
want = hmac.new(mac_key(x25519(b, A)), b"Charlie", "sha256").digest()
print("SIGMA: Bob accepts Charlie:", hmac.compare_digest(macA, want))
```

```text output-of="sts"
Alice accepts Mallory's M2: False
Alice accepts Bob: True
Bob accepts Charlie: True
Alice and Bob share a key: True
SIGMA: Bob accepts Charlie: False
```

The first line is Mallory's swap, caught. The next three lines are the misbinding: two signature checks that pass and a key that Alice and Bob really share. The last line is the repair of the next section.

<details><summary>Full program: Ed25519 from RFC 8032, with the RFC's first test vector</summary>

```python title="ed25519.py"
# Ed25519 as defined in RFC 8032, checked against the RFC's first test vector.
import hashlib

P = 2**255 - 19
L = 2**252 + 27742317777372353535851937790883648493
D = -121665 * pow(121666, P - 2, P) % P
SQRT_M1 = pow(2, (P - 1) // 4, P)


def add(p, q):                               # extended coordinates (X, Y, Z, T)
    a = (p[1] - p[0]) * (q[1] - q[0]) % P
    b = (p[1] + p[0]) * (q[1] + q[0]) % P
    c = 2 * p[3] * q[3] * D % P
    d = 2 * p[2] * q[2] % P
    e, f, g, h = b - a, d - c, d + c, b + a
    return (e * f % P, g * h % P, f * g % P, e * h % P)


def mul(s, p):
    q = (0, 1, 1, 0)
    while s:
        if s & 1:
            q = add(q, p)
        p, s = add(p, p), s >> 1
    return q


def encode(p):
    zi = pow(p[2], P - 2, P)
    x, y = p[0] * zi % P, p[1] * zi % P
    return (y | (x & 1) << 255).to_bytes(32, "little")


def decode(s):
    y = int.from_bytes(s, "little")
    sign, y = y >> 255, y & ((1 << 255) - 1)
    x2 = (y * y - 1) * pow(D * y * y + 1, P - 2, P) % P
    x = pow(x2, (P + 3) // 8, P)
    if (x * x - x2) % P:
        x = x * SQRT_M1 % P
    if y >= P or (x * x - x2) % P:
        return None
    if x & 1 != sign:
        x = P - x
    return (x, y, 1, x * y % P)


G = decode((4 * pow(5, P - 2, P) % P).to_bytes(32, "little"))


def H(*parts):
    return int.from_bytes(hashlib.sha512(b"".join(parts)).digest(), "little")


def keypair(seed):
    h = hashlib.sha512(seed).digest()
    a = int.from_bytes(h[:32], "little") & ((1 << 254) - 8) | (1 << 254)
    return (a, h[32:], encode(mul(a, G))), encode(mul(a, G))


def sign(sk, msg):
    a, prefix, pk = sk
    r = H(prefix, msg) % L
    R = encode(mul(r, G))
    return R + ((r + H(R, pk, msg) * a) % L).to_bytes(32, "little")


def verify(pk, msg, sig):
    A, R, s = decode(pk), decode(sig[:32]), int.from_bytes(sig[32:], "little")
    if A is None or R is None or s >= L:
        return False
    k = H(sig[:32], pk, msg) % L
    return encode(mul(s, G)) == encode(add(R, mul(k, A)))


if __name__ == "__main__":
    seed = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    pk = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
    sig = bytes.fromhex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555"
                        "fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b")
    sk, mine = keypair(seed)
    print("public key matches RFC 8032:", mine == pk)
    print("signature matches RFC 8032:", sign(sk, b"") == sig)
    print("signature verifies:", verify(pk, b"", sig), "| altered message:", verify(pk, b"x", sig))
```

```text id="ed25519-out"
public key matches RFC 8032: True
signature matches RFC 8032: True
signature verifies: True | altered message: False
```

</details>

<Quiz id="q2" />

## SIGMA: sign, then MAC your own identity {#sigma}

Hugo Krawczyk's SIGMA ("SIGn-and-MAc"), presented at CRYPTO 2003, gives the cleanest repair. Each party signs the Diffie-Hellman values and also attaches a MAC over the sender's **own identity**, computed with a key $K_m$ that comes from $g^{ab}$.

- Bob sends $B$, his identity $\mathrm{ID}_B$, $\mathrm{Sign}_{sk_B}(A, B)$ and $\mathrm{MAC}_{K_m}(\mathrm{ID}_B)$.
- Alice replies with $\mathrm{ID}_A$, $\mathrm{Sign}_{sk_A}(B, A)$ and $\mathrm{MAC}_{K_m}(\mathrm{ID}_A)$.

The signature shows who is speaking, and the MAC shows that the speaker knows the key of this particular session. Charlie can sign $(A, B)$ under his own name, but he cannot compute $\mathrm{MAC}_{K_m}(\mathrm{Charlie})$ without $g^{ab}$. Forwarding Alice's MAC of "Alice" does not help him, so Bob rejects the run, as the last line of the program shows. In practice each signature covers the whole transcript of the handshake so far. A variant encrypts the identities, signatures and MACs under another key derived from $g^{ab}$, which hides who is talking from a passive eavesdropper.

SIGMA is the basis of the signature-authenticated key exchange in IKEv2, the handshake of IPsec, and it shaped the design of the TLS 1.3 handshake.

## Server certificates, pre-shared keys and security models {#ake}

A signature authenticates Bob only if Alice holds Bob's genuine public key. Deployed protocols get there in one of two ways.

**Server certificates.** In TLS 1.3 the server sends a certificate, a statement signed by a certificate authority that binds the server's name to its public key. The server then signs the transcript of the handshake, which contains both Diffie-Hellman values, in a message called CertificateVerify. The client checks the certificate chain, the name and the signature. Client certificates (mutual TLS) are optional, and most websites authenticate their users later, inside the encrypted channel, with a password or a token. The [next chapter](/certificates-and-pki) explains how certificates are issued and checked.

**Pre-shared keys.** Parties that already share a secret can mix it into the key derivation. A Mallory who does not know the secret ends up with keys that match neither side. TLS 1.3 has a PSK mode, used to resume earlier TLS sessions and by devices provisioned in a factory, and WireGuard lets two peers add a pre-shared key on top of their static Curve25519 keys. No certificate authority is needed, but the trust has to be set up in advance.

How does one know that such a protocol is secure? Intuition has a poor record here, so protocols are proved secure in formal **AKE models**. The adversary runs the whole network: it starts sessions, delivers, reorders, modifies or injects messages, **corrupts** parties to learn their long-term keys and **reveals** the keys of sessions it chooses. At the end it picks a fresh *test* session and receives either its real session key or a random string. The protocol counts as secure when no efficient adversary can tell which of the two it received. The models of Bellare and Rogaway (1993) and of Canetti and Krawczyk (2001) are the standard ones, and TLS 1.3 was analysed in both before it was published.

> [!DEEPER] Going deeper: what makes a test session fresh
>
> The adversary must not win trivially. A test session is fresh if its key was not revealed, the key of its partner session (the run on the other side with the matching transcript) was not revealed either, and neither party was corrupted before the run completed. Corruption after completion is allowed in the stronger models. A protocol that stays secure under that rule has forward secrecy, the property of the second half of this chapter. The misbinding attack fails the partner condition: Alice's session and Bob's session hold the same key but name different partners, so the model counts it as a break. Some models also let the adversary learn the ephemeral secrets of a run (a state reveal); the Canetti-Krawczyk model was built so that a proof in it also gives a secure channel when the key is used with authenticated encryption.

## Password-authenticated key exchange {#pake}

Sometimes the only shared secret is a password, or a four-digit PIN when a phone pairs with a car. A PIN has far too little entropy to serve as a key. The tempting design hashes it into a key and uses that key to authenticate a Diffie-Hellman exchange. This design fails against Eve alone. Everything she needs to test a guess travels on the wire, so she can try every candidate on her own computer, an **offline dictionary attack**.

```python title="pin.py"
# A PIN "protected" handshake that an eavesdropper breaks offline.
import hashlib, hmac
from x25519 import public


def proof(pin, transcript):          # key = SHA-256(PIN), tag = HMAC over the DH values
    return hmac.new(hashlib.sha256(pin.encode()).digest(), transcript, "sha256").digest()


A = public(hashlib.sha256(b"phone").digest())    # the DH values travel in the clear
B = public(hashlib.sha256(b"car").digest())
tag = proof("4071", A + B)                       # the phone proves it knows the PIN

# Eve recorded A, B and tag. She tries every PIN on her own computer.
for guess in range(10000):
    pin = f"{guess:04d}"
    if hmac.compare_digest(proof(pin, A + B), tag):
        print("PIN recovered offline:", pin, "after", guess + 1, "guesses")
        break
```

```text output-of="pin"
PIN recovered offline: 4071 after 4072 guesses
```

All 10,000 PINs take well under a second to try, and a slow password hash would only raise the cost of each guess. A **password-authenticated key exchange** (PAKE) turns a low-entropy password into a high-entropy key while giving an eavesdropper nothing to test. The only way to check a guess is to run the protocol with the real party, so each guess costs one online attempt, which the server or the car can count and limit. With 10 attempts allowed, an attacker hits a random PIN with probability $10/10\,000 = 0.1\%$.

PAKEs come in two kinds.

- **Balanced** PAKEs, such as CPace and SPAKE2, have both parties hold the same password. They suit symmetric settings such as pairing two devices.
- **Augmented** (or asymmetric) PAKEs, such as SRP and OPAQUE, are for a client and a server. The server stores only a verifier derived from the password. A thief who copies the server's database still has to run a dictionary attack against each verifier before logging in. OPAQUE, which the IETF has standardised, combines an oblivious pseudorandom function with an authenticated key exchange, so the server never sees the password at any point, including registration.

<Quiz id="q3" />

## Key encapsulation and key agreement {#kem-vs-ka}

There are two ways for two parties to end up with a shared key. In **key agreement**, which is what Diffie-Hellman does, both contribute randomness, $a$ and $b$, and the key $g^{ab}$ depends on both. In **key encapsulation**, using a KEM as defined in the [chapter on hybrid encryption](/elgamal-and-hybrid-encryption#kem), Bob publishes a public key $pk$. Alice runs $\mathrm{Encaps}(pk) \to (c, K)$ and sends $c$, and Bob runs $\mathrm{Decaps}(sk, c) \to K$. Only Alice's randomness goes into $K$. Bob takes no part in choosing it: the key is whatever Encaps produced.

![Two panels. Top, key encapsulation: Bob sends pk to Alice; Alice runs Encaps(pk), which gives a ciphertext c and a key K; she sends c; Bob runs Decaps and gets K. Only Alice's randomness is in K. Bottom, Diffie-Hellman key agreement: Alice sends g^a, Bob sends g^b, Alice computes K = (g^b)^a and Bob K = (g^a)^b; both secrets shape the key, so neither side can choose it.](figures/kem-vs-ka.svg)

*Figure 2. A KEM is one-sided; Diffie-Hellman is a joint computation.*

KEMs have three practical advantages. They need only one message from the sender once the public key is known, which suits email and offline messaging, where Bob is not there to reply. Their security is captured by one clean game, IND-CCA for KEMs, which keeps proofs simple. And they fit the post-quantum constructions from lattices and codes naturally.

Key agreement has an advantage of its own, the **contributory** property: neither party can force the key to a value of its choosing. In a KEM the encapsulator sees the key first and could choose a weak one or one that a third party knows. In Diffie-Hellman a party whose random number generator is broken still ends up with a key that carries the other side's entropy. The property matters when the parties distrust each other and in group protocols with many contributors.

| | KEM | Diffie-Hellman key agreement |
|---|---|---|
| Randomness comes from | the encapsulator only | both parties |
| Messages | can be a single message | one round trip |
| Forward secrecy | only if the key pair is ephemeral | follows from ephemeral exchange |
| Post-quantum options | ML-KEM (Kyber), BIKE and others | none standardised |
| Where you meet it | RSA key transport in TLS 1.2 | ECDHE in TLS 1.3 |

Shor's algorithm breaks Diffie-Hellman and ECDH as it breaks RSA, and the post-quantum replacements that NIST has standardised are KEMs. No practical post-quantum scheme has Diffie-Hellman's symmetric shape, in which both sides publish a value and combine. Isogeny-based proposals of that shape exist in research, but they are slow and not standardised. TLS 1.3 copes because it treats key exchange abstractly: the client's key share plays the role of a public key, the server's reply plays the role of an encapsulation, and so the server is the encapsulator and ML-KEM fits the same two messages.

<Quiz id="q4" />

## Hybrid post-quantum key exchange {#hybrid}

ML-KEM is young compared with elliptic curves, and a flaw in the scheme or in an implementation cannot be ruled out. Deployments therefore run X25519 and ML-KEM-768 side by side in the same handshake and derive the key from both shared secrets,

$$
K = \mathrm{HKDF}\big(K_{\mathrm{X25519}} \,\|\, K_{\mathrm{ML\text{-}KEM}},\ \text{context}\big).
$$

The result is secure if either problem stays hard: the elliptic-curve discrete logarithm problem behind X25519 or the Module-LWE problem behind ML-KEM. Browsers began enabling this combination by default in 2024. Chrome, Firefox and Cloudflare deploy it, and it is on its way to becoming a TLS standard.

Sizes are in bytes.

| Scheme | Public key | Ciphertext | Secret | Hard problem |
|---|---|---|---|---|
| X25519 | 32 | 32 | 32 | ECDLP |
| ML-KEM-768 | 1184 | 1088 | 32 | Module-LWE |
| Hybrid | 1216 | 1120 | 32 | ECDLP or Module-LWE |

The client's key share grows from 32 to $32 + 1184 = 1216$ bytes and the server's from 32 to $32 + 1088 = 1120$ bytes, so each connection carries about 2 KB more. On the web this hardly matters. On constrained IoT radios and satellite links it costs real airtime, as the last exercise shows.

The combiner must keep the promise "secure if either part holds". Concatenating the two secrets and applying HKDF achieves it when HKDF is modelled as a random oracle: if one input is uniformly random and unknown to the attacker, so is the output, whatever the other input is. Combiners built from dual pseudorandom functions reach the same guarantee without the random-oracle assumption, but they are more complicated. The order of the two secrets and the context string are fixed by the specification, so that both sides compute the same key.

<details><summary>Full program: an HKDF combiner, checked against RFC 5869</summary>

```python title="hybrid.py"
# A hybrid X25519 + ML-KEM-768 key combiner built on HKDF (RFC 5869).
import hashlib, hmac
from x25519 import x25519, public


def hkdf(salt, ikm, info, length):
    prk = hmac.new(salt, ikm, "sha256").digest()           # extract
    out, t, i = b"", b"", 1
    while len(out) < length:                                # expand
        t = hmac.new(prk, t + info + bytes([i]), "sha256").digest()
        out, i = out + t, i + 1
    return out[:length]


h = bytes.fromhex
okm = h("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")
print("HKDF matches RFC 5869 test case 1:",
      hkdf(h("000102030405060708090a0b0c"), b"\x0b" * 22, h("f0f1f2f3f4f5f6f7f8f9"), 42) == okm)

X25519_SIZES, MLKEM768_SIZES = (32, 32, 32), (1184, 1088, 32)   # public key, ciphertext, secret
pk, ct = X25519_SIZES[0] + MLKEM768_SIZES[0], X25519_SIZES[1] + MLKEM768_SIZES[1]
print("hybrid public key:", pk, "bytes; ciphertext:", ct, "bytes")

secret = lambda s: hashlib.sha256(s).digest()
k_ec = x25519(secret(b"client"), public(secret(b"server")))      # a real X25519 secret
k_pq = secret(b"stand-in for the 32-byte ML-KEM-768 shared secret")
ctx = b"hybrid demo transcript"
key = hkdf(b"\x00" * 32, k_ec + k_pq, ctx, 32)
print("combined key:", len(key), "bytes")
flip = lambda s: bytes([s[0] ^ 1]) + s[1:]
print("changes with either part:",
      key != hkdf(b"\x00" * 32, flip(k_ec) + k_pq, ctx, 32)
      and key != hkdf(b"\x00" * 32, k_ec + flip(k_pq), ctx, 32))
```

```text id="hybrid-out"
HKDF matches RFC 5869 test case 1: True
hybrid public key: 1216 bytes; ciphertext: 1120 bytes
combined key: 32 bytes
changes with either part: True
```

The program does not implement ML-KEM; a fixed 32-byte string stands in for its shared secret.

</details>

<Quiz id="q5" />

## Static keys and retroactive decryption {#retroactive}

The second half of the chapter is about a patient attacker. Mallory need not break anything today; she can simply record. In TLS 1.2 with RSA key transport, the client chooses a pre-master secret at random and encrypts it with the server's long-term RSA public key, and both sides derive the session keys from it. The same RSA key protects every session for the life of the server certificate. If its private key leaks years later, through a breach, a software bug, an insider or a court order, all the traffic recorded under it can be decrypted after the fact. This is **retroactive decryption**.

Intelligence agencies record traffic in bulk, and the Snowden documents of 2013 made that widely known and pushed the industry toward ephemeral key exchange. Recording now to decrypt later, the [harvest-now, decrypt-later](/standard-curves-and-key-sizes#quantum) threat, also has a quantum form. A future quantum computer running Shor's algorithm would recover static RSA and Diffie-Hellman keys from their public halves, so traffic recorded today would become readable then. Government, financial and medical data that must stay secret for decades are already exposed.

![A time line with two rows. In both, sessions on Monday, Tuesday and Wednesday are recorded. A dashed line marks the moment, years later, when the server's long-term key leaks. Top row, TLS 1.2 with a static RSA key: every recording becomes readable. Bottom row, TLS 1.3 with ephemeral ECDHE: the recordings stay secret.](figures/fs-timeline.svg)

*Figure 3. The same recordings and the same leak, with and without forward secrecy.*

## Forward secrecy from ephemeral keys {#forward-secrecy}

> [!DEFINITION] Forward secrecy
> A key exchange has forward secrecy (often called perfect forward secrecy, PFS) if compromising the long-term keys of the parties does not reveal the keys of sessions that were completed before the compromise.

Ephemeral Diffie-Hellman gives forward secrecy directly.

1. For each handshake, each side generates a fresh pair, $a$ and $g^a$ on one side and $b$ and $g^b$ on the other.
2. They exchange the public values, compute $g^{ab}$ and derive the session keys.
3. They erase $a$, $b$ and $g^{ab}$ as soon as the session keys exist.

Someone who later steals every long-term key finds nothing that recreates $a$ or $b$. Authentication still uses long-term keys: Bob signs his ephemeral value with Ed25519 or ECDSA. If that signing key is stolen, Mallory can impersonate Bob in future sessions, but a signing key never encrypted anything, so past sessions stay closed. With forward secrecy a recording is worth nothing to an attacker who cannot solve the computational Diffie-Hellman problem for each handshake.

The program records three sessions of each kind. Then the server's long-term secrets leak: its toy RSA private key and its signing key.

```python title="fs.py"
# Three recorded sessions, then the server's long-term secrets leak.
import hashlib
from x25519 import x25519, public

p, q, e = 2**61 - 1, 2**89 - 1, 65537            # toy RSA key from two Mersenne primes
n, d = p * q, pow(e, -1, (p - 1) * (q - 1))
sign_key = hashlib.sha256(b"server signing key").digest()
def rand(label, i): return hashlib.sha256(b"%b %d" % (label, i)).digest()
def kdf(secret): return hashlib.sha256(b"session key" + secret).digest()

rsa_log, dh_log, rsa_keys, dh_keys = [], [], [], []
for i in range(3):
    pms = rand(b"pre-master", i)[:16]
    rsa_log.append(pow(int.from_bytes(pms, "big"), e, n))   # TLS 1.2 RSA transport
    rsa_keys.append(kdf(pms))
    a, b = rand(b"client", i), rand(b"server", i)
    dh_log.append((public(a), public(b)))        # ECDHE: only public values travel
    dh_keys.append(kdf(x25519(a, public(b))))
    del a, b                                     # the ephemeral secrets are erased

# Years later the attacker obtains d and sign_key and replays the recordings.
rsa_hits = sum(kdf(pow(c, d, n).to_bytes(16, "big")) == k
               for c, k in zip(rsa_log, rsa_keys))
dh_hits = sum(kdf(x25519(sign_key, A)) == k for (A, B), k in zip(dh_log, dh_keys))
print("RSA sessions decrypted:", rsa_hits, "of 3")
print("ECDHE sessions decrypted:", dh_hits, "of 3")
```

```text output-of="fs"
RSA sessions decrypted: 3 of 3
ECDHE sessions decrypted: 0 of 3
```

For the ECDHE sessions the attacker's best move is to use the stolen long-term key in place of the erased ephemeral one, and it gives the wrong key every time.

### Erasing ephemeral secrets {#erasure}

Forward secrecy holds only if the ephemeral secrets are really gone. C libraries overwrite them with functions that the compiler may not optimise away, such as `OPENSSL_cleanse` in OpenSSL and `sodium_memzero` in libsodium, and they also erase the shared value $g^{ab}$ and every intermediate key. Garbage-collected languages such as Python, Java and Go make this hard. The runtime may have copied the bytes while moving objects, and an immutable Python `bytes` object cannot be overwritten at all; the `del` in the program removes a name, and the bytes stay in memory until they are reused. Memory that the operating system swaps to disk leaves a copy there, which encrypted swap, or locking the pages in memory with `mlock`, prevents. This is one more reason key handling belongs in a vetted library.

<Quiz id="q6" />

## Forward secrecy in TLS 1.3 {#tls13}

Every TLS 1.3 handshake runs a fresh ephemeral exchange, usually over X25519.

1. ClientHello lists the groups the client supports and carries a key share $g^a$ for its first choice.
2. ServerHello picks the group and returns $g^b$.
3. Both sides feed $g^{ab}$ into HKDF to derive the handshake secrets, and everything after this point is encrypted.
4. The server sends its server certificate and CertificateVerify, a signature over the transcript, and then Finished, a MAC over the transcript under a key derived from $g^{ab}$. This is the SIGMA pattern.
5. Both sides derive the application traffic secrets, and $a$ and $b$ are erased once HKDF has run.

TLS 1.2 also offered ephemeral suites (DHE and ECDHE), but its RSA key-transport mode stayed popular for years. TLS 1.3 removed static RSA and static Diffie-Hellman altogether, precisely because they lack forward secrecy, so every key exchange in TLS 1.3 is forward secret.

Heartbleed (CVE-2014-0160) showed the difference in practice. The bug let anyone read chunks of a TLS server's memory remotely, and researchers extracted RSA private keys with it. For a server that used static RSA, an attacker with the key could decrypt all of its recorded traffic. For a server that used ECDHE the exposure was limited to the current TLS session: the ephemeral key in memory belonged to a live connection and was usually erased soon after. Within a couple of years most of the industry had moved to forward-secret cipher suites.

## Ratchets and post-compromise security {#ratchet}

Forward secrecy per TLS session is coarse for a chat that lasts for months. Signal's **Double Ratchet** works per message, with two mechanisms.

- The **symmetric ratchet** is a KDF chain. Each step turns the chain key into two outputs, the key for one message and a new chain key: $(ck_{i+1}, mk_i) = \mathrm{KDF}(ck_i)$. Going backwards would mean inverting HMAC, so a stolen current state reveals no earlier message key.
- The **DH ratchet** mixes a fresh Diffie-Hellman output into a root key whenever the conversation changes direction, and new chains start from the new root.

![Two rows. In the first row a DH ratchet step, fed by a fresh DH output, starts a chain; KDF steps give message keys k1, k2 and k3 in turn. A root key passes down to a second DH ratchet step, fed by a fresh DH output from a reply, which starts a new chain with keys k4 and k5. A note says that the arrows between keys are KDF steps that cannot be run backwards and that a fresh DH output starts a new chain.](figures/ratchet.svg)

*Figure 4. The symmetric ratchet moves along a row; the DH ratchet starts each new row.*

The DH ratchet also provides the opposite guarantee. **Post-compromise security** (also called future or backward secrecy) means that the protocol heals after an attacker has copied a party's whole state: as soon as a Diffie-Hellman value that the attacker does not know enters the root key, the attacker is locked out again. In Signal this happens with the replies of a conversation. A compromise therefore exposes only a bounded window of messages, and the scheme works even when the two phones are never online at the same time. A protocol built on static keys has no way to heal.

In the program below, the attacker copies Alice's whole state after her third message. The symmetric ratchet alone cannot stop the attacker from computing the key of message 4. Once Bob replies with a fresh value and Alice answers with a fresh private value of her own, the attacker's best guess at the next key is wrong.

<details><summary>Full program: the two ratchets in miniature</summary>

```python title="ratchet.py"
# The two ratchets of the Double Ratchet, in miniature.
import hashlib, hmac
from x25519 import x25519, public


def chain_step(ck):                  # symmetric ratchet: one HMAC step per message
    mk = hmac.new(ck, b"\x01", "sha256").digest()     # this message's key
    return hmac.new(ck, b"\x02", "sha256").digest(), mk


def dh_step(root, own, peer_pub):    # DH ratchet: mix a fresh DH output into the root key
    out = hmac.new(root, x25519(own, peer_pub), "sha512").digest()
    return out[:32], out[32:]        # new root key, new chain key


def secret(label): return hashlib.sha256(label).digest()


a1, B1 = secret(b"alice 1"), public(secret(b"bob 1"))
root, ck = dh_step(secret(b"root key from the first handshake"), a1, B1)
keys = []
for _ in range(3):                   # Alice sends messages 1, 2 and 3
    ck, mk = chain_step(ck)
    keys.append(mk)
stolen = (root, ck, a1)              # the attacker copies Alice's whole state

ck, mk4 = chain_step(ck)
print("attacker derives key 4:", chain_step(stolen[1])[1] == mk4)
print("key 4 differs from keys 1-3:", mk4 not in keys)

# Bob replies with a fresh value B2; Alice answers with a fresh private a2.
B2, a2 = public(secret(b"bob 2")), secret(b"alice 2")
root, ck = dh_step(root, a2, B2)
ck, mk5 = chain_step(ck)
guess_root, guess_ck = dh_step(stolen[0], stolen[2], B2)   # the best the attacker can do
print("attacker derives key 5:", chain_step(guess_ck)[1] == mk5)
```

```text id="ratchet-out"
attacker derives key 4: True
key 4 differs from keys 1-3: True
attacker derives key 5: False
```

As the Double Ratchet specification recommends, the program keys HMAC with the chain key and feeds it the byte 0x01 to get the message key, or 0x02 to get the following chain key. The real root-key step uses HKDF, and a conversation starts from an X3DH handshake.

</details>

<Quiz id="q7" />

## Static, semi-static and ephemeral Diffie-Hellman {#lifetimes}

A Diffie-Hellman key pair can be long-lived on both sides, on one side or on neither.

- **Static** DH: both parties keep fixed key pairs. Every connection between Alice and Bob starts from the same $g^{ab}$, varied only by fresh nonces in the key derivation, so stealing Alice's $a$ reveals all of those connections, past and future. Static keys do give implicit authentication, since only the holders of $a$ and $b$ can compute the key.
- **Semi-static** DH: one side is ephemeral and the other static, as in ElGamal or a server with a fixed DH key. It gives partial forward secrecy. Stealing the static key breaks every past session, while stealing one ephemeral key reveals nothing about the static key.
- **Ephemeral** DH: fresh pairs on both sides. It is forward secret but needs explicit authentication, as in STS, SIGMA and TLS 1.3.

| | Static DH | Ephemeral DH | Double Ratchet |
|---|---|---|---|
| Secrecy against Eve | yes | yes | yes |
| Against Mallory | implicit authentication | needs signatures or a PSK | from its X3DH start |
| Post-compromise security | none | none | yes, after each reply |
| Forward secrecy | none | for each handshake | for each message |

Deployed protocols line up as follows.

| Protocol | Forward secrecy |
|---|---|
| TLS 1.2 with RSA key transport | none |
| TLS 1.2 with DHE or ECDHE | yes |
| TLS 1.3 | yes, mandatory |
| Signal | per message, through the Double Ratchet |
| WireGuard and SSH | yes, through ephemeral ECDH |

> [!DEEPER] Going deeper: a short history of the ideas
>
> | Year | Event |
> |---|---|
> | 1976 | Diffie and Hellman publish key agreement |
> | 1985 | ElGamal encryption |
> | 1992 | Station-to-Station protocol |
> | 1996 | SSL 3.0 |
> | 2003 | SIGMA, later the basis of IKEv2 (2005) |
> | 2006 | Curve25519 |
> | 2013 | TextSecure, later Signal, adds the ratchet |
> | 2015 | Logjam shows weak, shared DH groups in TLS |
> | 2016 | X3DH specification by Marlinspike and Perrin |
> | 2017 | WireGuard presented at NDSS |
> | 2018 | TLS 1.3 published |
> | 2024 | Hybrid X25519 + ML-KEM enabled in browsers |
>
> Logjam is a reminder that ephemeral exchange alone is not enough: servers that accepted export-grade 512-bit groups, or that shared one common 1024-bit prime, could be attacked with precomputation on that prime, and one precomputation then served for every TLS session that used the prime.

## 0-RTT data {#zero-rtt}

TLS 1.3 lets a returning client put application data, already encrypted, into the first flight of the handshake, before any round trip. The feature is called 0-RTT. Its key comes from a pre-shared key that the server handed out during an earlier TLS session. Two caveats come with it. First, early data loses its secrecy if that PSK leaks: whoever later obtains the PSK, or the server key that protects its session tickets, can decrypt it. Second, Mallory can replay the first flight, so the server may process the same request twice. 0-RTT is fine for an idempotent request, such as fetching a public page with GET, and dangerous for any request that changes state, such as a payment.

<Quiz id="q8" />

## A last exercise: a hybrid handshake over a narrow radio {#exercise}

A sensor talks to its gateway over a radio that carries 64 bytes of payload per frame. How many frames do the two key shares of an X25519 handshake need? How many does a hybrid X25519 + ML-KEM-768 handshake need, and what does the difference suggest for such links?

> [!SOLUTION] Show solution
>
> 1. With X25519, each share is 32 bytes and fits in one frame, so the two shares take 2 frames.
> 2. With the hybrid, the client's share is 1216 bytes and needs $1216/64 = 19$ frames. The server's share is 1120 bytes, and $1120/64 = 17.5$, so it needs 18 frames.
> 3. The hybrid handshake therefore needs $19 + 18 = 37$ frames instead of 2. The key shares grow from 64 to 2336 bytes, 2272 bytes more.
> 4. On a link whose airtime is scarce, such a device should run the hybrid handshake rarely and keep its keys in use for long, or rely on a pre-shared key between full handshakes, accepting the weaker forward secrecy of PSK resumption for that period.

The next chapter, [public-key certificates and PKI](/certificates-and-pki), answers the question this chapter kept putting off: how Alice comes to trust Bob's public key in the first place.

## Sources {#sources}

- Diffie and Hellman, "New Directions in Cryptography", *IEEE Transactions on Information Theory*, 1976.
- Dolev and Yao, "On the Security of Public Key Protocols", *IEEE Transactions on Information Theory*, 1983.
- Diffie, van Oorschot and Wiener, "Authentication and Authenticated Key Exchanges", *Designs, Codes and Cryptography*, 1992.
- Bellare and Rogaway, "Entity Authentication and Key Distribution", CRYPTO 1993.
- Canetti and Krawczyk, "Analysis of Key-Exchange Protocols and Their Use for Building Secure Channels", EUROCRYPT 2001.
- Krawczyk, "SIGMA: The SIGn-and-MAc Approach to Authenticated Diffie-Hellman and Its Use in the IKE Protocols", CRYPTO 2003.
- Jarecki, Krawczyk and Xu, "OPAQUE: An Asymmetric PAKE Protocol Secure Against Pre-Computation Attacks", EUROCRYPT 2018.
- Rescorla, RFC 8446, "The Transport Layer Security (TLS) Protocol Version 1.3", 2018.
- Dierks and Rescorla, RFC 5246, "The Transport Layer Security (TLS) Protocol Version 1.2", 2008.
- Langley, Hamburg and Turner, RFC 7748, "Elliptic Curves for Security", 2016.
- Josefsson and Liusvaara, RFC 8032, "Edwards-Curve Digital Signature Algorithm (EdDSA)", 2017.
- Krawczyk and Eronen, RFC 5869, "HMAC-based Extract-and-Expand Key Derivation Function (HKDF)", 2010.
- NIST FIPS 203, "Module-Lattice-Based Key-Encapsulation Mechanism Standard", 2024.
- Perrin and Marlinspike, "The Double Ratchet Algorithm", Signal specification, 2016.
- Donenfeld, "WireGuard: Next Generation Kernel Network Tunnel", NDSS 2017.
- Adrian et al., "Imperfect Forward Secrecy: How Diffie-Hellman Fails in Practice", ACM CCS 2015.
