---
title: "Hybrid Modes, HPKE and Crypto Inventory"
slug: "hybrid-modes-hpke-and-crypto-inventory"
date: "2026-12-24"
updated: "2026-12-24"
description: "How systems move from one generation of cryptography to the next without a gap in protection: hybrid key exchange and the dual-PRF argument behind it, composite and extension hybrid signatures, HPKE as a reusable building block, and the inventory, playbooks and design habits that make a migration finishable."
tags: [cryptography, cryptographic-agility, hybrid-key-exchange, dual-prf, composite-signatures, hpke, crypto-inventory, cbom, key-rotation, migration]
series: "cryptography"
series_order: 75
teaches: [crypto-hybrid-migration-pattern, crypto-x25519mlkem768-layout, crypto-dual-prf, crypto-hybrid-security-theorem, crypto-composite-signatures, crypto-extension-hybrid-certificates, crypto-hpke, crypto-hpke-key-schedule, crypto-hpke-modes, crypto-hpke-applications, crypto-inventory, crypto-cbom, crypto-registry-pattern, crypto-discovery-tools, crypto-migration-shim, crypto-certificate-replacement, crypto-key-rotation, crypto-certificate-lifetimes, crypto-double-encryption, crypto-agility-pitfalls, crypto-exception-process, crypto-agile-protocol-design]
mentions: [ml-kem, ml-dsa, x25519, ecdsa, hkdf, hmac, tls-1-3-key-schedule, aes-gcm, ech, mls, oblivious-http, sbom, rsa-oaep, pkcs1-v1-5, lets-encrypt, tamarin, proverif, cryptoverif]
prerequisites: [cryptographic-agility-and-case-studies, man-in-the-middle-kems-and-forward-secrecy, tls-1-3-handshake, pseudorandomness, elgamal-and-hybrid-encryption]
merged_from: []
---

The [previous chapter](/cryptographic-agility-and-case-studies) showed how protocols name and negotiate their algorithms, and how slowly broken ones leave the systems that use them. This chapter takes the next three questions: how to run old and new cryptography side by side while trust moves from one to the other, how to find every place an algorithm hides, and how to write code that the next migration will not have to tear apart.

The first half covers constructions: hybrid key exchange, hybrid signatures and HPKE. The second covers operations: the crypto inventory, migration playbooks, habits that block agility, and design rules for later migrations.

**Prerequisites:** [hybrid key exchange](/man-in-the-middle-kems-and-forward-secrecy#hybrid) and [KEMs](/man-in-the-middle-kems-and-forward-secrecy#kem-vs-ka), the [TLS 1.3 key schedule](/tls-1-3-handshake#key-schedule), [pseudorandom functions](/pseudorandomness) and [KEM-DEM hybrid encryption](/elgamal-and-hybrid-encryption). ML-KEM is taught in [its own chapter](/ml-kem-fo-transform-and-hybrids); here it is a black box that turns a public key into a ciphertext and a 32-byte shared secret.

## Two key exchanges in one handshake {#hybrid-kex}

A migration has an awkward middle. The new algorithm is believed to resist quantum computers, but it is young and so are its implementations. The old algorithm has decades of analysis behind it and falls to a large quantum computer. The **hybrid** idea is to run both and derive the key from both outputs, so that the key is safe as long as at least one of them holds. It has become the dominant pattern of the post-quantum migration.

The standard key-exchange hybrid pairs X25519 (or ECDH on P-256) with ML-KEM-768. The two run independently in the same messages, and their secrets are concatenated and fed to a key derivation function:

$$
K_{\text{hybrid}} = \mathrm{KDF}\big(K_{\text{ML-KEM}} \,\|\, K_{\text{X25519}}\big).
$$

In TLS 1.3 this is the named group X25519MLKEM768, code point 0x11EC (4588 in decimal). Despite the name, the ML-KEM part comes first everywhere: in both key shares and in the concatenated secret. The specification says the order was reversed from the name for historical reasons, and an implementation that guesses the layout from the name derives a different key and fails the handshake.

The client sends its ML-KEM-768 encapsulation key followed by its X25519 public key. The server encapsulates to the first part, which gives it an ML-KEM secret and a ciphertext, runs X25519 with the second part, and answers with the ciphertext followed by its own X25519 key. The client decapsulates and runs X25519, and both sides hold the same two 32-byte secrets.

![A message ladder between a client and a server. The ClientHello carries a key share of 1216 bytes, the ML-KEM key of 1184 bytes followed by the X25519 key of 32 bytes. The server encapsulates to get secret 1 and runs X25519 to get secret 2. The ServerHello carries a key share of 1120 bytes, the ML-KEM ciphertext of 1088 bytes followed by an X25519 key of 32 bytes. The client decapsulates to get secret 1 and runs X25519 to get secret 2. Both compute the handshake secret as HKDF-Extract of the salt and secret 1 followed by secret 2. Then come the encrypted messages carrying the server's TLS certificate and its proofs, and the client's Finished.](figures/hybrid-handshake.svg)

*Figure 1. X25519MLKEM768 in a TLS 1.3 handshake, with the ML-KEM bytes first in each share.*

ML-KEM-768 has a 1184-byte encapsulation key and a 1088-byte ciphertext, and an X25519 public key is 32 bytes, so

$$
\begin{aligned}
\text{client share} &= 1184 + 32 = 1216 \text{ bytes},\\
\text{server share} &= 1088 + 32 = 1120 \text{ bytes}.
\end{aligned}
$$

Pure X25519 sends 32 bytes each way, so the hybrid shares are $1216/32 = 38$ and $1120/32 = 35$ times larger: about one extra kilobyte in each direction, which the web can afford.

**Where the secret enters the key schedule.** TLS 1.3 computes its handshake secret with HKDF-Extract, whose inputs are a salt and the input keying material (IKM). The salt is the running secret of the key schedule; with no pre-shared key it is a fixed value, derived from the early secret with the label "derived", that RFC 8448 prints in its example trace. The IKM is the shared secret of the key exchange. A hybrid changes only the IKM, which becomes the 64-byte concatenation, and the handshake secret then plays the master-secret role for the rest of the handshake. The program builds both shares, checks the salt against RFC 8448 and extracts a handshake secret. It is a teaching model; real systems use a vetted TLS library.

```python title="hybrid_share.py"
# An X25519MLKEM768 key share and the TLS 1.3 handshake secret it feeds.
# A teaching model: real systems use a vetted TLS library.
import hashlib, hmac

EK, CT, X = 1184, 1088, 32         # ML-KEM-768 key and ciphertext, X25519 key
client, server = EK + X, CT + X    # ML-KEM part first, then X25519
print("client key_share:", client, "bytes,", client // X, "times X25519")
print("server key_share:", server, "bytes,", server // X, "times X25519")


def extract(salt, ikm):            # HKDF-Extract with HMAC-SHA-256
    return hmac.new(salt, ikm, "sha256").digest()


def expand_label(secret, label, ctx, n=32):    # HKDF-Expand-Label, one block
    lab = b"tls13 " + label
    info = n.to_bytes(2, "big") + bytes([len(lab)]) + lab + bytes([len(ctx)]) + ctx
    return hmac.new(secret, info + b"\x01", "sha256").digest()[:n]


early = extract(bytes(32), bytes(32))          # no pre-shared key
salt = expand_label(early, b"derived", hashlib.sha256(b"").digest())
rfc8448 = "6f2615a108c702c5678f54fc9dbab69716c076189c48250cebeac3576c3611ba"
print("derived salt equals RFC 8448:", salt.hex() == rfc8448)
k_mlkem = hashlib.sha256(b"stand-in ML-KEM-768 secret").digest()
k_x25519 = hashlib.sha256(b"stand-in X25519 secret").digest()
hs = extract(salt, k_mlkem + k_x25519)         # IKM: ML-KEM bytes first
print("handshake secret:", hs.hex()[:16], "...")
print("same secret with the halves swapped:", hs == extract(salt, k_x25519 + k_mlkem))
```

```text output-of="hybrid_share"
client key_share: 1216 bytes, 38 times X25519
server key_share: 1120 bytes, 35 times X25519
derived salt equals RFC 8448: True
handshake secret: 2c1862c12e921691 ...
same secret with the halves swapped: False
```

The secrets are stand-ins, hashes of fixed labels, since the point is the layout. The last line shows why order matters: swapped halves give a different handshake secret.

<Quiz id="q1" />

## Why the combination is safe: dual PRFs {#dual-prf}

"Secure if either part holds" is a claim about the KDF. The attacker may know or even choose one of the two secrets, and the output must still look random. The property that captures this is the dual pseudorandom function.

> [!DEFINITION] Dual PRF
> A function $F(K_1, K_2)$ is a **dual PRF** if it is a pseudorandom function when keyed by $K_1$, with $K_2$ supplied by the adversary, and also a pseudorandom function when keyed by $K_2$, with $K_1$ supplied by the adversary.

A dual PRF lets either input of a [PRF](/pseudorandomness) act as the key, which a hybrid needs because nobody knows in advance which scheme will survive.

> [!THEOREM] Hybrid security
> If $F$ is a dual PRF and at least one of $K_1, K_2$ is uniform and hidden from the adversary, then $F(K_1, K_2)$ is indistinguishable from a random string, whatever the other input is.

![A box F takes the ML-KEM secret from the left and the X25519 secret from the right and outputs the handshake secret. Below it, two cases: if the ML-KEM part is secret, the output is random whatever the X25519 input; if the X25519 part is secret, the output is random whatever the ML-KEM input.](figures/dual-prf.svg)

*Figure 2. The dual-PRF property: either secret input alone makes the output look random.*

The consequence is that a hybrid is no weaker than its stronger part: to tell the key from random, the attacker must break both components. In TLS the function is $F(K_1, K_2) = \text{HKDF-Extract}(\text{salt}, K_1 \,\|\, K_2)$, which is HMAC-SHA-256 keyed by the public salt with the two secrets as its message. HKDF-Extract with HMAC-SHA-256 is widely believed to be a dual PRF, and the box below gives the proof sketch and the evidence for HMAC.

> [!DEEPER] Going deeper
> **Proof sketch.** Suppose $K_1$, the ML-KEM secret, is uniform and secret, and the adversary knows or controls $K_2$. Then $F(K_1, \cdot)$ is a PRF keyed by $K_1$ evaluated at an input of the adversary's choosing, so its output is indistinguishable from random by the first half of the definition. If instead the elliptic-curve part survives, the second half gives the same conclusion with the roles swapped. The theorem idealises the surviving secret as uniform; a real X25519 output is only unpredictable, so in practice one also relies on HKDF-Extract acting as a randomness extractor, an assumption beyond the dual-PRF property. Deployments then run HKDF-Expand with distinct labels on the extracted secret, and the PRF security of the expansion carries the randomness to every traffic key.
>
> **Is HMAC a dual PRF?** In TLS the secrets sit in HMAC's message input and the salt is public, so the argument needs HMAC to be a PRF when its secret is in the message. Bellare and Lysyanskaya (2015) proved that HMAC is a dual PRF under assumptions about its compression function, and Backendal, Bellare, Günther and Scarlata (CRYPTO 2023) showed that it holds under conditions on the length and handling of the key. The KEM-combiner papers of Giacon, Heuer and Poettering (PKC 2018) and of Bindel, Brendel, Fischlin, Goncalves and Stebila (PQCrypto 2019) build their hybrid proofs on functions with this property.

Two shortcuts break the argument. The first is skipping extraction. A raw Diffie-Hellman output encodes a curve point's coordinate: it is unpredictable, but its bits are not uniform, so using it directly as a key, or concatenating and truncating, gives no PRF guarantee. The second is XOR. The XOR of a uniform secret with anything independent of it is uniform, which suffices against an eavesdropper, but it does not bind the key to the ciphertexts that produced it. Giacon, Heuer and Poettering showed that the XOR combiner keeps passive (CPA) security yet can lose security against chosen-ciphertext attacks, where the attacker substitutes one component ciphertext. In TLS the transcript hash, mixed into every later derived secret, ties the keys to the exact ciphertexts sent.

<Quiz id="q2" />

## Hybrid signatures {#hybrid-signatures}

A session key lives for minutes and is negotiated afresh each time. A signature is a long-lived public object: a signed X.509 certificate or firmware image must stay verifiable while any component key is trusted, and must not become forgeable when one component breaks. Two designs are in use (Figure 3).

**Composite signatures.** A composite key pairs, for example, an ML-DSA key with an ECDSA key as one key of a new algorithm. The signature is the concatenation of the component signatures,

$$
\sigma = \sigma_{\text{ML-DSA}} \,\|\, \sigma_{\text{ECDSA}},
$$

and a verifier accepts only if every component verifies. The standards are RFC 10073 for X.509 and RFC 10082 for CMS (the Cryptographic Message Syntax) signed messages, Proposed Standards since November 2026. Neither component signs the bare message: both sign a representative $M'$ made of the fixed prefix `CompositeAlgorithmSignatures2025`, a label naming the algorithm pair, a context string and a hash of the message. The label stops an attacker from cutting out one component and presenting it as a standalone signature.

Composites are large. ECDSA on P-256 gives at most 72 bytes in DER form, so the composite sizes are at most:

| Parameter set | ML-DSA signature (bytes) | composite (bytes) |
|---|---|---|
| ML-DSA-44 | 2420 | 2492 |
| ML-DSA-65 | 3309 | 3381 |
| ML-DSA-87 | 4627 | 4699 |

The verification rule matters more than the size. The toy below combines a Schnorr signature in a group of order 1019, small enough for a loop to break (it stands in for elliptic curves facing a quantum computer), with a Lamport one-time signature over SHA-256, a hash-based scheme with no such weakness. It is for learning only; real systems use a vetted library. The attacker recovers the classical key, signs a new message, and copies the Lamport part from an old signature.

```python id="composite-core"
x = 777
y = pow(G, x, P)
lsk, lpk = lamport_keys(b"demo seed")
m1 = b"pay 10 to Bob"
sig1 = (schnorr_sign(x, rep(m1)), lamport_sign(lsk, rep(m1)))


def verify_and(m, sig):            # the composite rule: every part must verify
    return schnorr_ok(y, rep(m), sig[0]) and lamport_ok(lpk, rep(m), sig[1])


def verify_or(m, sig):             # the mistake: accept if any part verifies
    return schnorr_ok(y, rep(m), sig[0]) or lamport_ok(lpk, rep(m), sig[1])


print("honest signature, AND rule:", verify_and(m1, sig1))
# The attacker breaks the tiny group (a stand-in for a quantum computer):
x_found = next(i for i in range(Q) if pow(G, i, P) == y)
m2 = b"pay 1000 to Mallory"
forged = (schnorr_sign(x_found, rep(m2)), sig1[1])   # Lamport part copied
print("recovered classical key:", x_found)
print("forgery, OR rule :", verify_or(m2, forged))
print("forgery, AND rule:", verify_and(m2, forged))
```

```text id="composite-out"
honest signature, AND rule: True
recovered classical key: 777
forgery, OR rule : True
forgery, AND rule: False
```

<details><summary>Full program: a toy composite of Schnorr and Lamport signatures</summary>

```python title="composite.py"
# A toy composite signature: a Schnorr signature in a tiny group (the
# classical part) and a Lamport one-time signature over SHA-256 (the
# hash-based part). For learning only; real systems use a vetted library.
import hashlib

P, Q, G = 2039, 1019, 4            # p = 2q + 1; g = 4 has order q
H = lambda *parts: hashlib.sha256(b"|".join(parts)).digest()
num = lambda b: int.from_bytes(b, "big")


def schnorr_sign(x, m):
    k = num(H(b"nonce", str(x).encode(), m)) % (Q - 1) + 1
    e = num(H(str(pow(G, k, P)).encode(), m)) % Q
    return e, (k + x * e) % Q


def schnorr_ok(y, m, sig):
    e, s = sig
    r = pow(G, s, P) * pow(y, Q - e, P) % P   # g^s * y^(-e)
    return e == num(H(str(r).encode(), m)) % Q


def lamport_keys(seed):
    sk = [[H(seed, bytes([i, b])) for b in (0, 1)] for i in range(256)]
    return sk, [[H(s) for s in pair] for pair in sk]


bits = lambda m: [(num(H(m)) >> (255 - i)) & 1 for i in range(256)]
lamport_sign = lambda sk, m: [sk[i][b] for i, b in enumerate(bits(m))]
lamport_ok = lambda pk, m, sig: all(
    H(s) == pk[i][b] for i, (s, b) in enumerate(zip(sig, bits(m))))
PREFIX, LABEL = b"CompositeAlgorithmSignatures2025", b"TOY-SCHNORR-LAMPORT"


def rep(m, ctx=b""):               # what both parts sign, shaped like the standard's
    return PREFIX + LABEL + bytes([len(ctx)]) + ctx + hashlib.sha256(m).digest()


x = 777
y = pow(G, x, P)
lsk, lpk = lamport_keys(b"demo seed")
m1 = b"pay 10 to Bob"
sig1 = (schnorr_sign(x, rep(m1)), lamport_sign(lsk, rep(m1)))


def verify_and(m, sig):            # the composite rule: every part must verify
    return schnorr_ok(y, rep(m), sig[0]) and lamport_ok(lpk, rep(m), sig[1])


def verify_or(m, sig):             # the mistake: accept if any part verifies
    return schnorr_ok(y, rep(m), sig[0]) or lamport_ok(lpk, rep(m), sig[1])


print("honest signature, AND rule:", verify_and(m1, sig1))
# The attacker breaks the tiny group (a stand-in for a quantum computer):
x_found = next(i for i in range(Q) if pow(G, i, P) == y)
m2 = b"pay 1000 to Mallory"
forged = (schnorr_sign(x_found, rep(m2)), sig1[1])   # Lamport part copied
print("recovered classical key:", x_found)
print("forgery, OR rule :", verify_or(m2, forged))
print("forgery, AND rule:", verify_and(m2, forged))
```

</details>

With the "either" rule, breaking the weaker component is enough to forge. With the "both" rule the forger also needs a Lamport signature on the new representative message, which the copied one is not.

**Extension hybrids.** The second design leaves a classical X.509 certificate alone: its subject key and the issuer's signature stay ECDSA, say, and the post-quantum material goes into non-critical extensions defined in the 2019 edition of ITU-T X.509: an alternative public key (`subjectAltPublicKeyInfo`), the alternative algorithm and an alternative signature value. The issuer's classical signature covers them. A verifier that knows the extensions checks both signatures; an older one skips them and checks ECDSA as before.

![Two X.509 certificate layouts side by side. Left, composite: the subject key is ML-DSA plus ECDSA and the issuer signature is ML-DSA followed by ECDSA; a verifier accepts only if both verify, and an old verifier cannot parse it. Right, extension hybrid: the subject key and the signature are ECDSA, and dashed boxes for an alternative ML-DSA key and an alternative ML-DSA signature sit in non-critical extensions; a new verifier checks both, an old verifier checks ECDSA only.](figures/hybrid-certs.svg)

*Figure 3. A composite X.509 certificate and an extension hybrid. Dashed boxes are skipped by old verifiers.*

Backward compatibility is also the extension design's limit. Once a quantum computer can forge ECDSA, old verifiers accept forgeries, and nothing in the X.509 certificate protects them. Extension hybrids therefore suit the early phase of a migration, when the post-quantum part is defence in depth for verifiers that understand it. Composites suit the later phase, when the classical algorithm is no longer trusted alone. The threat model and the phase of the migration decide.

<Quiz id="q3" />

## HPKE: one framework for public-key encryption {#hpke}

For years, protocols that needed "encrypt this to that public key" each invented their own mix of key exchange, KDF and cipher, and each mix needed its own review. Hybrid Public Key Encryption (HPKE, RFC 9180, 2022) is the [KEM-DEM paradigm](/elgamal-and-hybrid-encryption) written down once with exact byte formats and analysed once, so that other protocols adopt it by reference. Here "hybrid" has its older meaning: public-key plus symmetric encryption.

An HPKE **suite** is a triple of IANA code points: a KEM, a KDF and an AEAD.

| Slot | RFC 9180 options (code point) |
|---|---|
| KEM | DHKEM with P-256 (0x0010), P-384 (0x0011), P-521 (0x0012), X25519 (0x0020) or X448 (0x0021), each with its matching HKDF |
| KDF | HKDF-SHA256 (0x0001), HKDF-SHA384 (0x0002), HKDF-SHA512 (0x0003) |
| AEAD | AES-128-GCM (0x0001), AES-256-GCM (0x0002), ChaCha20-Poly1305 (0x0003), and 0xFFFF for "export only" |

A new KEM needs only a code point and its encapsulation and decapsulation routines; everything else stays. Post-quantum KEMs are arriving this way: the IANA registry already lists the three ML-KEM parameter sets (0x0040 to 0x0042), MLKEM768-P256 (0x0050), MLKEM1024-P384 (0x0051) and X-Wing (0x647A), which combines X25519 with ML-KEM-768. In December 2026 all of them are still specified only in Internet-Drafts.

**The sender's steps**, given the recipient's public key $pk_R$:

1. $(\mathit{shared\_secret}, \mathit{enc}) \leftarrow \mathsf{Encap}(pk_R)$.
2. The key schedule turns the shared secret, an application string $\mathit{info}$ and an optional pre-shared key into an AEAD key, a base nonce and an exporter secret.
3. Each message is sealed under that key with the nonce for its sequence number.
4. The sender transmits $(\mathit{enc}, \mathit{ct})$; the recipient runs $\mathsf{Decap}(\mathit{enc}, sk_R)$ and the same schedule.

Textbooks often sketch the schedule as $\mathsf{Extract}(\mathit{salt}, \mathit{shared\_secret} \,\|\, \mathit{info})$. RFC 9180 hashes the inputs separately, with labels that name the protocol version and the suite:

$$
\begin{aligned}
\mathit{ctx} &= \mathit{mode} \,\|\, H(\mathit{psk\_id}) \,\|\, H(\mathit{info}),\\
\mathit{secret} &= \mathsf{LExtract}(\mathit{ss}, \texttt{"secret"}, \mathit{psk}),\\
\mathit{key} &= \mathsf{LExpand}(\mathit{secret}, \texttt{"key"}, \mathit{ctx}).
\end{aligned}
$$

Here $\mathit{ss}$ is the shared secret, $\mathsf{LExtract}$ and $\mathsf{LExpand}$ are HKDF with a label, and each $H$ is a labelled extract with an empty salt. The base nonce and exporter secret are expanded like the key, with their own labels. The shared secret acts as the salt, and the PSK (empty in base mode) as the keying material. Message number $s$ uses the base nonce XOR $s$, so one key never meets the same nonce twice; reusing the base nonce would break [AES-GCM and ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305) badly.

![A flow diagram. At the top, the suite has three slots: KEM 0x0020 (X25519 DHKEM), KDF 0x0001 (HKDF-SHA256) and AEAD 0x0001 (AES-128-GCM). Below, the recipient public key pkR goes into Encap, which outputs enc, sent directly, and shared_secret. The key schedule takes the shared secret with info and psk and outputs the key, the base nonce and the exporter secret. Seal takes the key and base_nonce XOR seq with aad and m and outputs the ciphertext. The sender transmits enc and the ciphertext.](figures/hpke-flow.svg)

*Figure 4. The HPKE sender for the suite (0x0020, 0x0001, 0x0001).*

The program implements DHKEM(X25519, HKDF-SHA256) and the key schedule for this suite and reproduces the RFC's first test vector. It is for learning; real systems use a vetted HPKE library.

```python id="hpke-core"
def encap(skE, pkR):               # DHKEM; the test vector fixes the ephemeral key
    pkE, dh = x25519(skE, BASE), x25519(skE, pkR)
    prk = labeled_extract(KEM_SID, b"", b"eae_prk", dh)
    return labeled_expand(KEM_SID, prk, b"shared_secret", pkE + pkR, 32), pkE


def key_schedule(shared, info, mode=0x00, psk=b"", psk_id=b""):
    psk_id_hash = labeled_extract(SUITE, b"", b"psk_id_hash", psk_id)
    info_hash = labeled_extract(SUITE, b"", b"info_hash", info)
    context = bytes([mode]) + psk_id_hash + info_hash
    secret = labeled_extract(SUITE, shared, b"secret", psk)
    key = labeled_expand(SUITE, secret, b"key", context, 16)
    base_nonce = labeled_expand(SUITE, secret, b"base_nonce", context, 12)
    return key, base_nonce


def nonce(base_nonce, seq):        # the nonce for message number seq
    return (int.from_bytes(base_nonce, "big") ^ seq).to_bytes(12, "big")


pkR = x25519(VECTOR["skRm"], BASE)
shared, enc = encap(VECTOR["skEm"], pkR)
key, base = key_schedule(shared, b"Ode on a Grecian Urn")
print("enc:", len(enc), "bytes; shared_secret:", len(shared), "bytes")
print("shared_secret matches:", shared.hex() == VECTOR["shared"])
print("key       ", key.hex(), key.hex() == VECTOR["key"])
print("base_nonce", base.hex(), base.hex() == VECTOR["base_nonce"])
for seq in range(3):
    print("nonce for message", seq, nonce(base, seq).hex())
```

```text id="hpke-out"
enc: 32 bytes; shared_secret: 32 bytes
shared_secret matches: True
key        4531685d41d65f03dc48f6b8302c05b0 True
base_nonce 56d890e5accaaf011cff4b7d True
nonce for message 0 56d890e5accaaf011cff4b7d
nonce for message 1 56d890e5accaaf011cff4b7c
nonce for message 2 56d890e5accaaf011cff4b7f
```

<details><summary>Full program: HPKE base mode with X25519, checked against RFC 9180</summary>

```python title="hpke.py"
# HPKE (RFC 9180) in mode_base with the suite DHKEM(X25519, HKDF-SHA256),
# HKDF-SHA256, AES-128-GCM: the KEM and the key schedule, checked against the
# RFC's test vector A.1.1. For learning only; real systems use a vetted library.
import hmac

h = bytes.fromhex
VECTOR = {   # RFC 9180, Appendix A.1.1
    "skEm": h("52c4a758a802cd8b936eceea314432798d5baf2d7e9235dc084ab1b9cfa2f736"),
    "skRm": h("4612c550263fc8ad58375df3f557aac531d26850903e55a9f23f21d8534e8ac8"),
    "shared": "fe0e18c9f024ce43799ae393c7e8fe8fce9d218875e8227b0187c04e7d2ea1fc",
    "key": "4531685d41d65f03dc48f6b8302c05b0",
    "base_nonce": "56d890e5accaaf011cff4b7d",
}
P, BASE = 2**255 - 19, (9).to_bytes(32, "little")


def x25519(k, u):                  # RFC 7748 Montgomery ladder
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    k, u = int.from_bytes(k, "little"), int.from_bytes(u, "little") % (1 << 255)
    x2, z2, x3, z3, swap = 1, 0, u, 1, 0
    for t in reversed(range(255)):
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a, b * b, d * a, c * b
        x3, z3 = (da + cb) ** 2 % P, u * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, (aa - bb) * (aa + 121665 * (aa - bb)) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def extract(salt, ikm):
    return hmac.new(salt, ikm, "sha256").digest()


def expand(prk, info, n):
    out, t, i = b"", b"", 1
    while len(out) < n:
        t = hmac.new(prk, t + info + bytes([i]), "sha256").digest()
        out, i = out + t, i + 1
    return out[:n]


def labeled_extract(sid, salt, label, ikm):
    return extract(salt, b"HPKE-v1" + sid + label + ikm)


def labeled_expand(sid, prk, label, info, n):
    return expand(prk, n.to_bytes(2, "big") + b"HPKE-v1" + sid + label + info, n)


KEM_ID, KDF_ID, AEAD_ID = 0x0020, 0x0001, 0x0001
KEM_SID = b"KEM" + KEM_ID.to_bytes(2, "big")
SUITE = b"HPKE" + b"".join(i.to_bytes(2, "big") for i in (KEM_ID, KDF_ID, AEAD_ID))


def encap(skE, pkR):               # DHKEM; the test vector fixes the ephemeral key
    pkE, dh = x25519(skE, BASE), x25519(skE, pkR)
    prk = labeled_extract(KEM_SID, b"", b"eae_prk", dh)
    return labeled_expand(KEM_SID, prk, b"shared_secret", pkE + pkR, 32), pkE


def key_schedule(shared, info, mode=0x00, psk=b"", psk_id=b""):
    psk_id_hash = labeled_extract(SUITE, b"", b"psk_id_hash", psk_id)
    info_hash = labeled_extract(SUITE, b"", b"info_hash", info)
    context = bytes([mode]) + psk_id_hash + info_hash
    secret = labeled_extract(SUITE, shared, b"secret", psk)
    key = labeled_expand(SUITE, secret, b"key", context, 16)
    base_nonce = labeled_expand(SUITE, secret, b"base_nonce", context, 12)
    return key, base_nonce


def nonce(base_nonce, seq):        # the nonce for message number seq
    return (int.from_bytes(base_nonce, "big") ^ seq).to_bytes(12, "big")


pkR = x25519(VECTOR["skRm"], BASE)
shared, enc = encap(VECTOR["skEm"], pkR)
key, base = key_schedule(shared, b"Ode on a Grecian Urn")
print("enc:", len(enc), "bytes; shared_secret:", len(shared), "bytes")
print("shared_secret matches:", shared.hex() == VECTOR["shared"])
print("key       ", key.hex(), key.hex() == VECTOR["key"])
print("base_nonce", base.hex(), base.hex() == VECTOR["base_nonce"])
for seq in range(3):
    print("nonce for message", seq, nonce(base, seq).hex())
```

</details>

The test vector fixes the ephemeral private key so that the output is reproducible; a real sender draws a fresh one each time. The nonces differ only in their last byte. On the wire, the 32-byte `enc` precedes the AEAD ciphertext, which is the plaintext plus a 16-byte tag, so a 100-byte message travels as $32 + 100 + 16 = 148$ bytes.

<Quiz id="q4" />

## The four HPKE modes and who uses HPKE {#hpke-modes}

The modes differ in what the recipient learns about the sender.

| Mode | Code | Adds | The recipient learns |
|---|---|---|---|
| base | 0x00 | nothing | nothing about the sender |
| psk | 0x01 | a PSK | the sender holds the PSK |
| auth | 0x02 | sender key | the sender holds a known key |
| auth_psk | 0x03 | both | both facts |

Base mode gives confidentiality and no sender authentication: anyone with $pk_R$ can send. The PSK modes add defence in depth: if the KEM broke, an attacker without the PSK would still not get the key. The auth modes use an authenticated KEM (`AuthEncap`, `AuthDecap`) that mixes a Diffie-Hellman value between the two parties' static keys into the shared secret. ML-KEM has no such operation, and the post-quantum HPKE draft supports only the base and PSK modes for ML-KEM and its hybrids, so a design that relies on `mode_auth` needs another way to authenticate senders after the move, such as a signature.

Choosing a registered suite and mode inherits the analysis of Alwen, Blanchet, Hauck, Kiltz, Lipp and Riepel (EUROCRYPT 2021), which covered all four modes. Protocols adopted HPKE quickly:

- **Encrypted Client Hello** (ECH, RFC 9849, March 2026) encrypts the inner ClientHello, including the server name, to an HPKE key the server publishes, typically in DNS. Its mandatory suite is (0x0020, 0x0001, 0x0001): DHKEM(X25519, HKDF-SHA256), HKDF-SHA256 and AES-128-GCM.
- **Messaging Layer Security** (RFC 9420, July 2023) uses HPKE to encrypt path secrets to group members in its key schedule (see [the MLS chapter](/mls-and-open-problems-in-messaging)).
- **Oblivious HTTP** (RFC 9458, January 2024): the client encrypts its request to a gateway and sends it through a relay that sees who is asking but cannot read the request.
- **Oblivious DNS over HTTPS** (RFC 9230, June 2022, Experimental) does the same for DNS queries.

Reuse spreads the cost of review, and it concentrates risk: a flaw in HPKE or a popular HPKE library would reach ECH, MLS and Oblivious HTTP at once, and one fix would repair them all. The concentration is deliberate, putting the risk in one small, heavily studied component.

<Quiz id="q5" />

## Building a crypto inventory {#inventory}

Nobody can replace an algorithm they have not found, so every migration begins with a **crypto inventory**: a catalogue of the algorithms, keys and protocols in use, the data they protect and the systems that depend on them. Each entry has six fields:

1. **Algorithm**, with parameters: RSA-2048, ECDSA P-256, AES-128-CBC.
2. **Purpose**: TLS server authentication, session tokens, password storage.
3. **Location**: the service, library, configuration file or device.
4. **Data scope**: what it protects and how long that data must stay secret.
5. **Owner**: the team that will make the change.
6. **Status**: current, deprecated or end of life.

The secrecy duration sets urgency for confidentiality: records that must stay secret for 30 years are exposed to [harvest now, decrypt later](/harvest-now-decrypt-later) in a way that a one-hour token is not. An entry without an owner gets no upgrade, and a stale inventory hides exactly the systems added since it was made, so the list must be kept current.

**A worked inventory.** A mid-size web company runs its first inventory and finds:

| Area | Finding | Assessment |
|---|---|---|
| TLS server certificates | 17 configured: 12 RSA-2048, 3 ECDSA P-256, 2 expired | remove the 2 expired |
| Key exchange | ECDH P-256, but one internal service accepts DHE with a 1024-bit group | remove |
| Data at rest | AES-256-GCM | fine |
| Session tokens | AES-128-CBC without a MAC | padding-oracle risk |
| Hashing | SHA-256 for integrity, MD5 for cache keys | MD5 blocks clean-up |
| Passwords | 57% Argon2id, 40% bcrypt, 3% unsalted SHA-1 | the 3% is critical |
| Libraries | an OpenSSL 1.1 build; Python's `cryptography` current | OpenSSL line out of support |

The TLS certificates add up as $12 + 3 + 2 = 17$, and the Argon2id share is $100 - 40 - 3 = 57$ percent. The OpenSSL 1.1 line reached end of life on 11 September 2023.

The urgent items are those an attacker can use today. First, the unsalted SHA-1 password hashes fall quickly to precomputed tables and GPU guessing once a database leaks; they should be rehashed with [Argon2id](/password-hashing-and-kdfs) at each user's next login, with forced resets for users who never return. Second, the session tokens need authentication, since unauthenticated CBC is what a [padding-oracle attack](/combining-encryption-and-authentication) needs. Third, the 1024-bit DHE group should go: the [Logjam](/diffie-hellman-and-ecdh#logjam) analysis put groups of that size within reach of a well-funded attacker's precomputation. Fourth, the unsupported OpenSSL build should be upgraded. The MD5 cache keys are no security hole, since nobody gains from a colliding cache key, but they will block the day MD5 is removed from the libraries, so they stay in the inventory.

**From SBOM to CBOM.** A software bill of materials (SBOM) lists every dependency of a software artefact in machine-readable form. A cryptography bill of materials (CBOM) adds the primitives, protocols and key sizes each component uses. CycloneDX added native CBOM support in version 1.6 (April 2024), building on IBM Research work, and the format is also standardised as ECMA-424. IBM's open-source CBOMkit produces CBOMs from code and binaries by analysing calls into cryptographic libraries.

An inventory becomes enforceable when it is also a **registry** that deployment consults: a service may start only if its algorithm is registered for it and the entry's deprecation date has not passed. The registry is then the audit truth, and an unlisted algorithm is an unmanaged risk that cannot reach production. In the program below, a token service that quietly switched to HS256 is refused because HS256 is not registered for it, and a TLS 1.2 suite is refused on the day after its planned retirement.

<details><summary>Full program: a registry consulted before a service starts</summary>

```python title="registry.py"
# A crypto registry as the source of truth, checked before a service starts.
import json
from datetime import date

REGISTRY = json.loads("""[
 {"service": "auth-api", "algorithm": "RS256", "purpose": "JWT signature",
  "key": "auth-2026-q1", "deprecate": "2028-01-01", "owner": "identity-team"},
 {"service": "tls-frontend", "algorithm": "ECDHE-RSA-AES256-GCM-SHA384",
  "purpose": "TLS bulk encryption", "key": "rotated monthly",
  "deprecate": "2027-06-30", "owner": "platform-team"}]""")


def may_start(service, algorithm, today):
    for e in REGISTRY:
        if (e["service"], e["algorithm"]) == (service, algorithm):
            if today >= date.fromisoformat(e["deprecate"]):
                return "refuse: deprecated since " + e["deprecate"]
            return "start (owner: " + e["owner"] + ")"
    return "refuse: not in the registry"


suite = "ECDHE-RSA-AES256-GCM-SHA384"
for svc, alg, day in [("auth-api", "RS256", date(2026, 12, 24)),
                      ("auth-api", "HS256", date(2026, 12, 24)),
                      ("tls-frontend", suite, date(2026, 12, 24)),
                      ("tls-frontend", suite, date(2027, 7, 1))]:
    shown = "the suite" if alg == suite else alg
    print(f"{svc:12} {shown:9} {day}  {may_start(svc, alg, day)}")
```

```text output-of="registry"
auth-api     RS256     2026-12-24  start (owner: identity-team)
auth-api     HS256     2026-12-24  refuse: not in the registry
tls-frontend the suite 2026-12-24  start (owner: platform-team)
tls-frontend the suite 2027-07-01  refuse: deprecated since 2027-06-30
```

</details>

<Quiz id="q6" />

## Finding the cryptography: static, dynamic and network views {#discovery}

Inventories are filled by tools that look from three directions. **Static** tools read source code; semgrep with cryptography rule sets, for example, flags calls such as `hashlib.md5`. **Dynamic** tools watch running processes and record their cryptographic calls and negotiations; SandboxAQ's AQtive Guard, formerly Cryptosense (acquired in 2022), works this way. **Network** tools probe endpoints from outside and list the protocol versions and cipher suites they accept; the testssl script and Qualys SSL Labs are common examples.

A static scan cannot see an algorithm chosen in a configuration file at run time, a dynamic tool sees only the code paths that ran while it watched, and a network probe sees only what an endpoint offers to strangers. A toy pattern scanner shows the first gap: it finds MD5 in a cache-key function and HMAC with SHA-1 in a token function, but for a call to `hashlib.new` with a name read from a settings file it can only say that some hash is computed. Only a dynamic view of the running service, or a review of its deployed configuration, fills that entry. Mature programmes combine all three views and treat disagreements between them as findings.

<details><summary>Full program: a toy static scan</summary>

```python title="scan.py"
# A toy static scan: find cryptographic calls in source text by pattern.
import re

SOURCE = '''import hashlib, hmac, json
cfg = json.load(open("settings.json"))
def cache_key(url):
    return hashlib.md5(url.encode()).hexdigest()
def token_mac(key, data):
    return hmac.new(key, data, "sha1").digest()
def fingerprint(blob):
    return hashlib.new(cfg["fingerprint_hash"], blob).hexdigest()
'''
RULES = [
    (r"hashlib\.(md5|sha1)\(", "weak hash {0}"),
    (r"hmac\.new\([^)]*\"(md5|sha1)\"", "HMAC with {0}"),
    (r"hashlib\.new\((?![\"'])", "algorithm chosen at run time: unknown here"),
]
for n, line in enumerate(SOURCE.splitlines(), start=1):
    for pattern, finding in RULES:
        m = re.search(pattern, line)
        if m:
            print(f"line {n}: " + finding.format(*m.groups()))
```

```text output-of="scan"
line 4: weak hash md5
line 6: HMAC with sha1
line 8: algorithm chosen at run time: unknown here
```

</details>

## Migration playbooks {#playbooks}

Replacing what the inventory finds without breaking clients follows a few playbooks.

**Shims for legacy clients.** Suppose an old application sends RSA ciphertexts with PKCS#1 v1.5 padding and the new key-management service accepts only [RSA-OAEP](/attacks-on-textbook-rsa-and-oaep). A **shim** sits between them: it decrypts the legacy ciphertext, re-encrypts the plaintext under OAEP and forwards it. The plaintext exists in the clear inside the shim, which therefore needs the protection of the key service itself. Shims also tend to become permanent, so each one should get a hard expiry date when it is deployed and monitoring that shows how many clients still use it.

**Replacing a TLS server certificate and its algorithm** takes five steps:

1. **Issue** a key pair in the new algorithm, send a signing request and obtain the new TLS certificate.
2. **Stage** it alongside the old TLS certificate and prefer it for clients that support it.
3. **Monitor** handshake failures and client versions for a window, typically about a week.
4. **Cut over**: remove the old one, fix the failing clients and grant rare, temporary exceptions.
5. **Revoke** the old TLS certificate through OCSP or a CRL, so that a stolen copy of its key is useless.

Across organisations, between a bank and its partners for instance, the slowest partner sets the schedule.

**Key rotation** replaces keys on a schedule whether or not they are known to be compromised. It limits how much data any one key protects, keeps the emergency replacement path exercised and forces automation. Common practice, which no standard requires, rotates TLS server keys every 60 to 90 days (the rhythm of Let's Encrypt's 90-day TLS certificates), identity keys about yearly, and lets the root keys of a certificate authority live up to 25 years.

The public web keeps shortening lifetimes. The CA/Browser Forum capped publicly trusted TLS certificates at 825 days from 1 March 2018 and at 398 days from 1 September 2020, a limit Apple's root program enforced first. Ballot SC-081v3 (April 2025) continues the staircase: 200 days from 15 March 2026, 100 days from 15 March 2027 and 47 days from 15 March 2029, with reuse of domain validation cut to 10 days.

![A bar chart of the maximum lifetime of a public TLS certificate: 825 days from 2018, 398 from 2020, 200 from 2026, 100 from 2027 and 47 from 2029.](figures/lifetimes.svg)

*Figure 5. Maximum validity of a publicly trusted TLS certificate, by the year each limit takes effect.*

At 47 days a TLS server certificate is replaced about $365/47 \approx 7.8$ times a year, so replacement must be fully automated. Automation does not give agility on its own: rotating an RSA-2048 key into a fresh RSA-2048 key every quarter exercises the machinery and leaves the algorithm where it was. A rotation plan should include a periodic review of the algorithm itself, and an upgrade when the review calls for one.

<Quiz id="q7" />

## Double encryption for data that must stay secret {#double-encryption}

Data at rest that must stay secret for decades cannot be renegotiated, and one playbook stores it under two primitives at once.

The simplest version keeps two ciphertexts of the same data, one under the old scheme for legacy readers and one under the new scheme. When the last legacy reader is gone, the old ciphertext is deleted and nothing needs re-encrypting. It costs about twice the storage and encryption time, which is acceptable for backups and escrowed keys. While both copies exist, though, an attacker can attack whichever is weaker, so the data is only as strong as the **weaker** layer.

The stronger design requires both keys. Take medical records that must stay confidential for 50 years. Wrap each record's data key with a hybrid KEM that combines ML-KEM-1024 and X25519, the construction of [the first section](#hybrid-kex), and keep metadata mapping keys to fields. The records are then exposed only if **both** schemes are broken, and a break of one leaves them no worse off than a single-primitive design using the other. Layered encryption, encrypting the old ciphertext again under the new scheme, also needs both keys. The question to ask of any double-encryption plan is whether one key alone decrypts. If it does, the plan is a migration path and adds no protection.

## Pitfalls that make the next migration hard {#pitfalls}

Five patterns, written into code and formats long before a migration, set much of its cost.

**Hard-coded algorithms.** The most common rigidity is code that names an algorithm instead of reading one from configuration: `hashlib.md5(data)` buried in a logger, `rsa.encrypt(plaintext, key)` called without OAEP padding, a cipher built with `modes.CBC(iv)` wired in. Each is a source edit, a review and a release when the algorithm changes. The remedy is the **registry pattern**: one configuration entry names the algorithm and the code looks the implementation up in a table. It costs one indirection and lets a migration proceed without touching callers.

**APIs that fix sizes.** A signing function that returns exactly 64 bytes ties its callers to schemes like Ed25519. Post-quantum signatures run from 2420 bytes (ML-DSA-44) to 4627 bytes (ML-DSA-87), and every caller that allocated 64 bytes breaks; an API that takes a fixed-size IV likewise cannot accept other nonce conventions. The fix is variable-length, length-prefixed outputs and documentation that sizes may grow. A quick test for any interface: if next year's algorithm doubled the key and ciphertext sizes, would any caller have to change? If so, an assumption is hard-coded.

**Missing version fields.** A stored record or message without a version cannot be extended cleanly. When its format changes, readers must guess from context or negotiate out of band, which is fragile and invites downgrade attacks, since an attacker who makes an old format look valid gets the old algorithm back. Durable formats start with a magic byte or a version number. The program compares a fixed 64-byte signature column with a record that begins with a version, an algorithm code and a length.

```python title="record.py"
# Storing a signature: a fixed 64-byte field against a record that starts with
# a version byte, an algorithm code and a 2-byte length.
import struct

SIZES = {1: ("Ed25519", 64), 2: ("ML-DSA-44", 2420), 3: ("ML-DSA-87", 4627)}


def fixed_field(sig):
    if len(sig) != 64:
        raise ValueError(f"needs 64 bytes, got {len(sig)}")
    return sig


def record(alg, sig):              # version 1: version, algorithm, length, bytes
    return struct.pack(">BBH", 1, alg, len(sig)) + sig


def parse(rec):
    version, alg, n = struct.unpack(">BBH", rec[:4])
    if version != 1 or len(rec) != 4 + n:
        raise ValueError("unknown version or bad length")
    return SIZES[alg][0], n


for alg, (name, size) in SIZES.items():
    try:
        fixed = "fits" if fixed_field(bytes(size)) else ""
    except ValueError as err:
        fixed = "error: " + str(err)
    rec = record(alg, bytes(size))
    print(f"{name:9}  fixed field {fixed}")
    print(f"{'':9}  record {len(rec)} bytes, parsed back: {parse(rec) == (name, size)}")
```

```text output-of="record"
Ed25519    fixed field fits
           record 68 bytes, parsed back: True
ML-DSA-44  fixed field error: needs 64 bytes, got 2420
           record 2424 bytes, parsed back: True
ML-DSA-87  fixed field error: needs 64 bytes, got 4627
           record 4631 bytes, parsed back: True
```

The record costs 4 bytes of header and survives the change of algorithm. Its 2-byte length reaches 65535, above the largest ML-DSA signature, and a later version can widen it.

**Legacy defaults.** A library whose default is the legacy algorithm turns every deployment that keeps the default into a future migration target, while a modern default makes most deployments agile by accident. Legacy behind an opt-in switch is also easier to retire, because the systems that need it have identified themselves.

**The long tail.** Every migration meets systems that cannot move: an industrial controller with firmware from 2003, a payment terminal whose vendor went bankrupt, a customs gateway on a poor connection. Enabling the legacy algorithm for everyone to keep one device working is the wrong response. The right one is an **exception process** with three parts: an explicit allowlist of the systems that may use the legacy algorithm, a compensating control for each, such as network isolation or extra monitoring, and a named authority that approves and reviews each exception.

<Quiz id="q8" />

## Designing for the migration after this one {#looking-ahead}

The post-quantum transition is the largest migration under way and will not be the last: threshold cryptography, verifiable computation, fully homomorphic encryption and zero-knowledge proofs are all moving into products. Six design principles keep a new protocol ready:

1. Negotiate primitives instead of fixing them.
2. Bind the negotiation transcript into the derived keys, so that a downgrade changes the keys and is detected.
3. Use registry code points for algorithms instead of ad hoc strings.
4. Include hybrid modes from the first version.
5. Reserve room in the wire format for new modes and primitives.
6. Document the security model and the migration story with the protocol.

None of these is new; most are lessons from the case studies of the previous chapter. Proprietary protocols designed outside standards bodies still violate them regularly, and the cost appears when the migration arrives.

Modularity also makes verification tractable. When negotiation, key schedule and bulk encryption are separate components, each gets its own proof, and replacing one algorithm means re-checking one component. Modular protocols are easier to verify, and verified protocols are easier to extend, because the proof states exactly what a new component must satisfy.

> [!DEEPER] Going deeper
> TLS 1.3 was analysed in the Tamarin prover by Cremers and colleagues (IEEE S&P 2016, ACM CCS 2017) and in ProVerif and CryptoVerif by Bhargavan, Blanchet and Kobeissi (IEEE S&P 2017). HPKE was analysed with CryptoVerif by Alwen and colleagues (EUROCRYPT 2021), and the group-management layer of MLS, TreeSync, was verified in F* by Wallez, Protzenko, Beurdouche and Bhargavan (USENIX Security 2023). Each analysis treats the other layers through interfaces, which is what lets a new KEM or AEAD slot in without redoing the whole proof.

The last habit is organisational: migration as a continuous process instead of a one-off project. Mature teams make one small cryptographic change every quarter, such as rotating a key class, removing a cipher suite or warning a partner about a deadline. With a live inventory, an enforced registry and versioned formats, each change is routine, and the next large migration is more of the same work.

## A last exercise {#exercise}

A logistics firm signs each delivery receipt with Ed25519 and stores the signature in a database column of exactly 64 bytes. Receipts must stay verifiable for ten years. The firm wants to add ML-DSA-65 now while its partners keep verifying Ed25519. Which hybrid design suits the first two years, what must change in storage, and how large is each stored signature once the firm moves to a composite?

> [!SOLUTION] Show solution
> 1. **First phase.** Partners verify Ed25519 today and some will upgrade slowly. The firm keeps the Ed25519 signature unchanged and adds an ML-DSA-65 signature beside it, in the spirit of an extension hybrid: old verifiers check Ed25519 only, new ones check both. Only verifiers that understand ML-DSA get post-quantum assurance, which is acceptable while the classical scheme is still trusted.
> 2. **Storage.** The 64-byte column cannot hold the new signature. It becomes a versioned, length-prefixed record (a version byte, an algorithm code and a 2-byte length, then the signature), so the next change needs no schema migration.
> 3. **The composite.** When the classical scheme is no longer trusted alone, new receipts carry a composite valid only if both parts verify. Its size is
>
>    $$
>    3309 + 64 = 3373 \text{ bytes},
>    $$
>
>    and with the 4-byte header each record is $3373 + 4 = 3377$ bytes, about 53 times the original column.

The [next chapter](/random-numbers-and-crypto-libraries) turns to two things all of these designs rely on: where the random keys come from, and how to choose and call a cryptographic library safely.
