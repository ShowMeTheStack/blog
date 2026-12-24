---
title: "Post-Quantum Migration in Practice"
slug: "post-quantum-migration-in-practice"
date: "2026-12-24"
updated: "2026-12-24"
description: "How an organisation actually moves to post-quantum cryptography: finding every use of RSA and elliptic curves, ranking what to fix first, combining classical and post-quantum key exchange safely, why certificates and signatures are the hard part, and the deadlines and mistakes that shape a migration plan in December 2026."
tags: [quantum-computing, post-quantum, pqc-migration, cbom, hybrid-key-exchange, kem-combiner, pki, crypto-agility, cnsa-2, ml-kem, ml-dsa]
series: "quantum-computing"
series_order: 41
teaches: [qc-inventory-sources, qc-cbom, qc-migration-tiers, qc-kem-combiners, qc-hybrid-security-argument, qc-pq-protocol-status, qc-pq-pki-size-problem, qc-merkle-tree-certificates, qc-pqc-performance-profile, qc-crypto-agility-rules, qc-downgrade-protection, qc-pqc-migration-timelines, qc-pqc-migration-mistakes, qc-qkd-versus-pqc, qc-pqc-migration-checklist]
mentions: [qc-cryptographic-inventory, qc-crypto-agility, qc-hybrid-key-exchange, qc-mosca-inequality, qc-harvest-now-decrypt-later, qc-crqc, qc-ml-kem, qc-kyberslash, qc-cnsa-2, qc-stateful-hash-signatures, qc-nist-security-categories, qc-slh-dsa, qc-rejection-sampling]
prerequisites: [harvest-now-decrypt-later, ml-kem-fo-transform-and-hybrids, ml-dsa-and-falcon, hash-based-signatures, reading-a-pqc-paper-oracles-and-parameters]
merged_from: []
---

ML-KEM, ML-DSA and SLH-DSA were published as standards in 2024, and the earlier chapters of this series built each of them from the mathematics up. What remains is engineering: a company with thousands of systems, a few of which matter enormously, and no list of where RSA and elliptic curves are used. This chapter follows that work from the first inventory, through hybrid key exchange and the harder problem of X.509 certificates, to deadlines, common mistakes and a one-year plan.

It builds on [harvest-now-decrypt-later](/harvest-now-decrypt-later), the [hybrid exchange in TLS 1.3](/ml-kem-fo-transform-and-hybrids#hybrid), the [ML-DSA and FN-DSA parameter sets](/ml-dsa-and-falcon#parameters), [stateful hash-based signatures](/hash-based-signatures#stateful) and the [random-oracle reductions](/reading-a-pqc-paper-oracles-and-parameters) of the previous chapter.

## Finding the cryptography you have {#inventory}

Most large organisations could not produce a list of the systems that depend on RSA. Cryptography hides in libraries pulled in by other libraries, in old appliances, in TLS certificates nobody remembers issuing, and in file formats that wrap a symmetric key under a public key. A migration therefore starts with a list.

> [!DEFINITION] Cryptographic inventory and CBOM
>
> A **cryptographic inventory** records where cryptography is used: which algorithm, with which key size, protecting what, owned by whom. A **cryptographic bill of materials** (CBOM) is the machine-readable form. It extends a software bill of materials (SBOM), which lists the components inside a product, by adding for each component the algorithms, key sizes, protocols, X.509 certificates and the places in the code where they are used.

Where an SBOM says a firmware image contains a TLS library, the CBOM adds that the image verifies updates with RSA-2048 and talks to its cloud with ECDHE (elliptic-curve Diffie-Hellman with a fresh key for each connection) on P-256.

Three kinds of evidence feed the inventory.

1. **Static analysis** searches code and compiled programs for uses of crypto libraries, hard-coded names such as `RSA`, `secp256r1` or a cipher suite beginning `TLS_ECDHE_`, and embedded X.509 certificates and keys.
2. **Dynamic observation** watches the network. A TLS 1.3 handshake reveals, unencrypted, which group and which signature scheme were negotiated, so a passive tap shows what connections actually use, which can differ from what is configured.
3. **Documentary evidence** covers what no scan sees: vendor statements, databases of issued X.509 certificates, the configuration of each hardware security module (HSM, a tamper-resistant device that holds keys and computes with them), and key-management records.

No single source is enough: a binary scan cannot see a key fused into a chip, and a network tap sees nothing of a backup tape. The program runs the first two sources over a toy estate.

```python title="inventory.py"
# Two inventory sources on a toy estate: a static scan of three files and a passive tap.
# For learning only; real inventories use dedicated scanners and a standard CBOM format.
import re

FILES = {
    "billing/api.py": 'ctx.set_ciphers("ECDHE-RSA-AES128-GCM-SHA256")',
    "device/boot.c": "verify(img, ROOT_KEY_RSA2048); /* secp256r1 on rev B */",
    "web/nginx.conf": "ssl_ecdh_curve X25519MLKEM768:X25519;",
}
PATTERNS = {"RSA": r"RSA", "ECDHE": r"ECDHE", "P-256": r"secp256r1|prime256v1",
            "X25519MLKEM768": r"X25519MLKEM768", "X25519": r"X25519(?!MLKEM)"}
for path, text in FILES.items():
    found = [name for name, rx in PATTERNS.items() if re.search(rx, text)]
    print(f"static   {path:15} {', '.join(found)}")

# TLS 1.3 sends the chosen group in the clear, so a tap on the web server's link sees it
seen = ["X25519", "X25519MLKEM768", "X25519", "X25519", "X25519MLKEM768",
        "X25519", "X25519MLKEM768", "X25519"]
for group in sorted(set(seen), key=seen.count, reverse=True):
    print(f"tap      web/nginx.conf  {group:15} {seen.count(group)} of {len(seen)} handshakes")
```

```text output-of="inventory"
static   billing/api.py  RSA, ECDHE
static   device/boot.c   RSA, P-256
static   web/nginx.conf  X25519MLKEM768, X25519
tap      web/nginx.conf  X25519          5 of 8 handshakes
tap      web/nginx.conf  X25519MLKEM768  3 of 8 handshakes
```

The configuration says the web server is post-quantum, yet 5 of the 8 observed connections used plain X25519, because those clients did not offer the hybrid. The scan of `boot.c` finds RSA but cannot say whether the root key can ever change; only the documents can.

Each finding becomes a row of the inventory: the system and its job, the algorithm and key size, how long the key is used and the data must stay secret, who owns it, and what can replace the algorithm.

| Where | Job | Scheme and key | Key used for | Secret for | Who owns it | Way out |
|---|---|---|---|---|---|---|
| Web front end | TLS key exchange | X25519, 32 bytes | one connection | 5 years | web team | hybrid with ML-KEM-768 (configuration) |
| Sensor boot ROM | firmware signature | RSA, 2048 bits | device lifetime | not secret | hardware team | none: key in mask ROM |
| Mail archive | key wrapping | RSA-OAEP, 3072 bits | 10 years | 25 years | records office | re-wrap under ML-KEM |

The way-out column is the hard one: it requires knowing whether the code, hardware and vendor can change at all. A common belief is that a team using a standard library is safe, since the library will gain ML-KEM in a future release. It may, and many call sites will still need changes. Plenty of keys have no library to update: firmware keys baked into chips, RSA keys on deployed smart cards, ECDSA keys that identify accounts on a blockchain, and server certificates pinned inside mobile apps. Each needs its own plan, and some cannot be updated at all.

<Quiz id="q1" />

## Deciding what to fix first {#priorities}

An inventory with thousands of rows needs an order. Recall [Mosca's inequality](/harvest-now-decrypt-later#mosca): if data must stay secret for $x$ years, migration takes $y$ years, and a cryptographically relevant quantum computer (CRQC) arrives in $z$ years, the data is already at risk when

$$
x + y > z .
$$

The reason is **harvest now, decrypt later**: traffic recorded today is decrypted once the machine exists. A design archive that must stay secret for $x = 10$ years, behind a system that takes $y = 5$ years to migrate, is at risk under any planning assumption below $15$ years for $z$.

Applying the inequality row by row sorts the inventory into four tiers, from most to least urgent.

1. **Key exchange that guards long-lived secrets**: TLS, VPNs and messaging. A recording made today falls to a future CRQC. The fix, hybrid key exchange, is available now, which is why key exchange moved years before signatures did.
2. **Roots of trust still in service once a CRQC is built**: the keys that sign firmware or anchor secure boot, code-signing X.509 certificates for devices that stay in service 10 to 20 years, and the root keys of certificate authorities. One forged signature can leave a device trusting malicious firmware for the rest of its life. The remedy is a hash-based scheme or ML-DSA, and the NSA's CNSA 2.0 suite sets its earliest deadlines here.
3. **Data at rest under public-key wrapping**: backups and encrypted email in which a symmetric key is wrapped under RSA. The fix is to re-wrap the symmetric key under a post-quantum KEM. The bulk data stays as it is, because AES with a 256-bit key is untouched by Shor's algorithm and keeps ample strength against [Grover's search](/symmetric-cryptography-under-grover#key-search).
4. **Routine authentication**, such as TLS server certificates, the host keys of SSH servers and the signatures users make. Forging one needs a working CRQC at the time of use, and such keys can be swapped quickly when that day nears. This tier is the least urgent and the hardest to engineer.

The order reflects an asymmetry. An adversary holding old traffic and a quantum computer built later reads the old key exchange, but cannot forge a signature in a TLS session that ended years ago: the peer checked it at the time, against keys that were sound then. Confidentiality therefore comes before authenticity, with one exception. A signature verified in the future is exposed like a recorded secret. Firmware images, long-lived root certificates, signed archives and legal documents are checked years after signing, so they belong high on the list.

<Quiz id="q2" />

## Hybrid key exchange and its combiner {#hybrid}

The [hybrid exchange](/ml-kem-fo-transform-and-hybrids#hybrid) runs a classical and a post-quantum key exchange side by side and derives the session key from both. In the TLS 1.3 group X25519MLKEM768 the client's single key share is an ML-KEM-768 encapsulation key of 1184 bytes followed by an X25519 point of 32 bytes, $1184 + 32 = 1216$ bytes in all. The server answers with an ML-KEM ciphertext of 1088 bytes followed by its own X25519 point, $1088 + 32 = 1120$ bytes. Each side ends up with two 32-byte secrets, $ss_1$ from ML-KEM and $ss_2$ from X25519, and the key schedule applies a key derivation function (KDF), HKDF in TLS 1.3, and takes

$$
K = \mathrm{KDF}(ss_1 \,\|\, ss_2)
$$

in the place where the single X25519 secret used to go. Nothing else in TLS changes. Note the order: the ML-KEM part comes first in each message and in the secret, although its name is written second.

![Two columns, ML-KEM-768 on the left and X25519 on the right. On the left the client's 1184-byte encapsulation key and the server's 1088-byte ciphertext produce a 32-byte secret ss1. On the right the two 32-byte points aG and bG produce a 32-byte secret ss2. Both secrets go into one 64-byte string drawn as two equal halves with the boundary fixed at byte 32. That string and the transcript hash, which covers both key shares, go into HKDF, which outputs the handshake and traffic keys. A note at the bottom says the keys are secure if either component is unbroken.](figures/hybrid-combiner.svg)

*Figure 1. The X25519MLKEM768 combiner. The two secrets have fixed lengths, and the key shares reach the key schedule through the transcript.*

**Three reasons for hybrid.** The first is a hedge against the new scheme. ML-KEM has had about a decade of public analysis and elliptic curves about four, and SIKE, an isogeny scheme, was broken by a classical attack in 2022 after nearly five years in the NIST process. Should someone find a non-quantum way to solve Module-LWE, X25519 would still protect each TLS session against everyone without a quantum computer. The second is a hedge against the old scheme: if a CRQC arrives, ML-KEM still protects the traffic, so hybrid loses nothing compared with ML-KEM alone. The third is compliance: validation regimes such as FIPS 140 still expect an approved classical component, and a hybrid deploys post-quantum protection today without waiting for the rules to change.

**Cost.** The hybrid adds about 2 KB to the handshake and tens of microseconds of computation. On web traffic that is nearly invisible, which is why browsers and content networks shipped it as a default.

**Why the combined key is secure.** $K$ is secure if either component is. With the KDF modelled as a random oracle and $q$ the number of oracle queries the adversary makes, the bound is

$$
\begin{aligned}
\mathrm{Adv}_{\mathrm{hybrid}} \le{}& q \cdot \min\bigl(\mathrm{Adv}_{\mathrm{X25519}},\\
&\quad \mathrm{Adv}_{\mathrm{ML\text{-}KEM}}\bigr) + \mathrm{negl}.
\end{aligned}
$$

It is a minimum because there are two reductions, one to each component, and each assumes nothing about the other, so whichever bound is smaller applies.

> [!DEEPER] Going deeper
>
> The proof is a short random-oracle argument. An adversary who learns anything about $K$ must have asked the oracle about the exact string $ss_1 \| ss_2$. To reduce to X25519, a reduction $B$ plays the hybrid game for the adversary, generates the ML-KEM keys itself (so it knows $ss_1$), and embeds a Diffie-Hellman challenge in the X25519 half. When the adversary finishes, $B$ looks through the oracle queries for a string that starts with $ss_1$. The rest of that string is the X25519 secret, which solves the computational Diffie-Hellman (CDH) problem. $B$ cannot tell which query is the right one, so it picks one at random, which costs the factor $q$. Swapping the roles, with $B$ generating the X25519 keys and embedding an ML-KEM challenge, gives the reduction to ML-KEM.

**Combiner details.** A function that merges two shared secrets is a **KEM combiner**, and two of its details matter.

- *Fixed lengths.* Both TLS secrets are exactly 32 bytes, so the boundary in $ss_1 \| ss_2$ is fixed. With variable lengths and no length fields, two different pairs can give the same input: `ab` followed by `c` and `a` followed by `bc` both become `abc`.
- *Binding the ciphertexts.* A combined KEM should be IND-CCA secure when either component is, which is not automatic. XOR of the two secrets fails when the broken KEM lets the adversary change its secret in a known way. Hashing the secrets alone fails when the broken KEM lets the adversary find a second ciphertext with the same secret. Hashing the secrets together with the ciphertexts survives both. TLS can use plain concatenation because its key schedule already hashes the transcript, which contains both key shares. Papers on combiners assume one of the two: ciphertexts in the hash, or a protocol that binds them.

The program attacks three combiners through a decapsulation oracle that answers every query except the challenge. One toy KEM is sound; the other is malleable and ignores the last byte of its ciphertext. HKDF is first checked against its RFC test vector.

```python title="combiner.py"
# Three ways to combine two KEM secrets, attacked through a decapsulation oracle.
# Toy KEMs for learning only; real systems use a vetted library.
import hashlib, hmac

def hkdf(salt, ikm, info, n):                     # RFC 5869, with SHA-256
    prk, t, out = hmac.new(salt, ikm, hashlib.sha256).digest(), b"", b""
    for i in range((n + 31) // 32):
        t = hmac.new(prk, t + info + bytes([i + 1]), hashlib.sha256).digest()
        out += t
    return out[:n]

okm = hkdf(bytes(range(13)), bytes([11]) * 22, bytes(range(240, 250)), 42)
print("HKDF passes RFC 5869 test case 1:", okm.hex() == "3cb25f25faacd57a90434f64d0362f2a"
      "2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")
xor = lambda a, b: bytes(p ^ q for p, q in zip(a, b))
ss1 = lambda c1: hmac.new(b"sound", c1, hashlib.sha256).digest()  # unbroken KEM
ss2 = lambda c2: xor(c2, hashlib.sha256(b"mask").digest())  # broken: uses 32 of 33 bytes
COMBINE = {"XOR of secrets": lambda c1, c2: xor(ss1(c1), ss2(c2)),
           "hash of secrets": lambda c1, c2: hkdf(b"", ss1(c1) + ss2(c2), b"", 32),
           "hash with ciphertexts":
               lambda c1, c2: hkdf(b"", ss1(c1) + ss2(c2) + c1 + c2, b"", 32)}
c1, c2, d = bytes(32), bytes(33), bytes([1]) + bytes(32)   # challenge; a one-bit change
for name, K in COMBINE.items():
    guesses = (xor(K(c1, xor(c2, d)), d),         # query 1: one bit of c2 flipped
               K(c1, c2[:32] + b"\x07"))          # query 2: the unused byte changed
    print(f"{name:22} challenge key recovered: {K(c1, c2) in guesses}")
```

```text output-of="combiner"
HKDF passes RFC 5869 test case 1: True
XOR of secrets         challenge key recovered: True
hash of secrets        challenge key recovered: True
hash with ciphertexts  challenge key recovered: False
```

A colleague may object that a hybrid doubles the attack surface for bugs. For the cryptography the reverse holds: with a good combiner, a bug that leaks one secret leaves the other protecting the key. The objection is right about implementations, though. Both components run in one process, so a memory-safety bug can expose both secrets at once.

<Quiz id="q3" />

## Where each protocol stands in December 2026 {#protocols}

Every protocol follows one pattern: key exchange first, signatures later.

**TLS 1.3.** The hybrid went from experiment to default in about five years. Cloudflare and Google ran large trials in 2019 with earlier schemes. After FIPS 203 was published, X25519MLKEM768 became the default in Firefox 132 (October 2024), Chrome 131 (November 2024) and Safari 26 (September 2025), and at the major content networks. At the end of 2026 about 73 percent of human HTTPS connections to Cloudflare used it, and a server without support falls back to plain X25519 unnoticed. The IETF published the group as RFC 10024 in August 2026, after the hybrid framework in RFC 9954 the month before. TLS certificates and handshake signatures remain classical almost everywhere, so post-quantum TLS today means post-quantum key exchange only.

**SSH.** OpenSSH 9.0 made the hybrid sntrup761x25519, built on NTRU Prime, its default in 2022, and in 2025 the default changed to mlkem768x25519-sha256. Both ends of an SSH connection usually belong to the same organisation, so migration is mostly a software update. Host and user keys are still Ed25519 or RSA. OpenSSH offers a hybrid ML-DSA-44 plus Ed25519 key type, but there is no IETF standard for post-quantum SSH signatures.

**Messaging.** Signal's PQXDH (2023) adds Kyber-1024, the pre-standard form of ML-KEM, to its X3DH handshake to protect the initial key agreement; since 2025 a post-quantum ratchet also mixes fresh ML-KEM secrets into later keys. Apple's PQ3 for iMessage (2024) does the same with periodic post-quantum re-keying. Messaging moved early because recorded conversations are the long-lived secrets that harvest-now-decrypt-later targets.

**IPsec and VPNs.** RFC 9370 lets IKEv2 combine several key exchanges, classical and post-quantum. VPN products shipped ML-KEM options in 2024 and 2025, pushed by the CNSA 2.0 requirements for government networks.

**DNSSEC.** There is no post-quantum DNSSEC algorithm standard. DNS answers travel in small UDP packets, and ML-DSA and SLH-DSA signatures do not fit. Internet-Drafts propose ML-DSA-44, and a mode that signs a Merkle tree over many records so that each record carries only a short inclusion proof; one public resolver has begun validating ML-DSA-44. Packet size and the deployed base are the obstacles.

**Everything else.** S/MIME, OpenPGP, code signing (Windows, Apple, Android, Linux distributions), JWT and OAuth tokens, blockchains, smart cards, payment terminals, 5G authentication and Bluetooth pairing are mostly years behind TLS.

<Quiz id="q4" />

## Why signatures and PKI are the hard part {#pki}

Changing key exchange touches two messages between two parties. Changing signatures touches the whole web of trust: every certificate authority, intermediate and leaf X.509 certificate, Certificate Transparency (CT) log, OCSP responder vouching for a certificate's status, and validating client. The new objects are also much bigger.

| Scheme | Public key (B) | Signature or ciphertext (B) | Rests on |
|---|---|---|---|
| RSA-2048 | 256 | 256 | factoring (112-bit) |
| ECDSA P-256 | 64 | 64 | ECDLP (128-bit) |
| Ed25519 | 32 | 64 | ECDLP (128-bit) |
| ML-DSA-44 (category 2) | 1312 | 2420 | MLWE and MSIS |
| ML-DSA-65 (category 3) | 1952 | 3309 | MLWE and MSIS |
| ML-DSA-87 (category 5) | 2592 | 4627 | MLWE and MSIS |
| FN-DSA-512 (category 1) | 897 | 666 | NTRU lattices |
| FN-DSA-1024 (category 5) | 1793 | 1280 | NTRU lattices |
| SLH-DSA-SHA2-128s (category 1) | 32 | 7856 | hash functions only |
| SLH-DSA-SHA2-128f (category 1) | 32 | 17088 | hash functions only |
| SLH-DSA-SHA2-256s (category 5) | 64 | 29792 | hash functions only |
| X25519 | 32 | 32 | ECDLP (128-bit) |
| ML-KEM-512 | 800 | 768 | MLWE |
| ML-KEM-768 | 1184 | 1088 | MLWE |
| ML-KEM-1024 | 1568 | 1568 | MLWE |

The classical sizes are raw values without encoding overhead, and the FN-DSA sizes are those of the Falcon submission, because FIPS 206 has not been published yet. A lattice signature is 10 to 70 times the size of an ECDSA signature, and an SLH-DSA signature 120 to 470 times.

A TLS handshake carries many signatures. The server sends two or three X.509 certificates, each signed by the one above it; one or two CT timestamps that prove the certificate was logged; often an OCSP staple, the responder's signed status reply that the server attaches; and the handshake signature over the transcript.

![A column of boxes for what a TLS server sends. The leaf certificate holds the server's public key and the intermediate's signature on it. The intermediate certificate holds its own public key and the root's signature. Two CT timestamps each carry a log's signature, an OCSP staple carries the responder's signature, and the CertificateVerify message carries the server's signature over the handshake. The root certificate is drawn dashed and apart, because the client already has it. A tally underneath counts 6 signatures and 2 public keys.](figures/handshake-signatures.svg)

*Figure 2. The signatures and public keys in one handshake. The root stays on the client, so only two public keys travel.*

Add up six signatures and two public keys from one scheme. The **initial congestion window**, what a server may send before the client's first acknowledgement, is about 10 packets of about 1.46 KB, so about 14.6 KB. The program counts bytes and extra round trips, with the window doubling each round trip as in TCP slow start.

```python title="handshake.py"
# Authentication bytes in one TLS handshake, against the initial congestion window.
SIZES = {"ECDSA P-256": (64, 64),          # (public key, signature) in bytes
         "FN-DSA-512": (897, 666),
         "ML-DSA-44": (1312, 2420),
         "ML-DSA-65": (1952, 3309),
         "SLH-DSA-128s": (32, 7856)}
SIGS = 6        # 2 in certificates, 2 CT timestamps, 1 OCSP staple, 1 handshake signature
KEYS = 2        # the leaf's and the intermediate's public keys
WINDOW = 10 * 1460                         # 10 packets of 1460 bytes before the first ACK

def round_trips(nbytes, window=WINDOW):    # slow start: the window doubles each round trip
    trips = 0
    while nbytes > 0:
        nbytes, window, trips = nbytes - window, 2 * window, trips + 1
    return trips

for name, (pk, sig) in SIZES.items():
    total = SIGS * sig + KEYS * pk
    print(f"{name:13} {total:6} bytes = {total / 1000:4.1f} KB, "
          f"extra round trips: {round_trips(total) - 1}")
```

```text output-of="handshake"
ECDSA P-256      512 bytes =  0.5 KB, extra round trips: 0
FN-DSA-512      5790 bytes =  5.8 KB, extra round trips: 0
ML-DSA-44      17144 bytes = 17.1 KB, extra round trips: 1
ML-DSA-65      23758 bytes = 23.8 KB, extra round trips: 1
SLH-DSA-128s   47200 bytes = 47.2 KB, extra round trips: 2
```

For ML-DSA-44 the sum is $6 \times 2420 + 2 \times 1312 = 14520 + 2624 = 17144$ bytes, over the window; for FN-DSA-512 it is $6 \times 666 + 2 \times 897 = 3996 + 1794 = 5790$ bytes, well under it.

![A horizontal bar chart of the five totals the program printed, one bar per scheme, with a dashed vertical line at the 14.6 KB initial congestion window. The bars for ECDSA P-256 and FN-DSA-512 stay left of the line; the three bars that cross it, for ML-DSA-44, ML-DSA-65 and SLH-DSA-128s, are drawn in orange.](figures/auth-bytes.svg)

*Figure 3. Six signatures and two public keys per handshake against a 14.6 KB initial window.*

An extra round trip costs tens to hundreds of milliseconds on mobile networks. Cloudflare and others measured slower setup with post-quantum chains, and some middleboxes fail when a handshake message exceeds the sizes they were built for. Four responses are being pursued.

1. **Fewer signatures.** Redesign how CT timestamps and OCSP staples are delivered, and let clients that already hold an intermediate tell the server not to send it.
2. **Smaller signatures.** FN-DSA's 666-byte signature fits comfortably, but FN-DSA is harder to implement safely. One proposal splits the roles: ML-DSA for the handshake signature, made fresh for every connection, and FN-DSA inside X.509 certificates, which are signed once and verified many times.
3. **Merkle Tree Certificates.** The certificate authority adds certificates to a Merkle tree, the log republishes the tree on a schedule, and only the tree head is signed. A browser that already holds the current tree head needs only one hash path, under 1 KB. Chrome and Cloudflare experimented with this in 2025 and 2026; in December 2026 it is an IETF working-group draft, and no public certificate authority issues them.
4. **Accept the cost** where it matters less, on internal and machine-to-machine links.

**Hardware.** An HSM is a validated product with slow firmware updates, and an older model may lack the memory or constant-time arithmetic a lattice scheme requires. HSM makers released ML-KEM and ML-DSA support in 2024 and 2025, with FIPS 140-3 validations after that. Smart cards already issued, old HSMs and industrial controllers that accept no updates must be replaced, which needs a budget line.

**Embedded devices.** A Cortex-M4 microcontroller handles ML-KEM-768 easily, using a few kilobytes of memory. A straightforward ML-DSA-44 implementation uses about 50 KB of stack (more for the larger sets, far less with care). SLH-DSA verifies cheaply and signs slowly. The tightest limit is usually code flash, then the boot-time budget. Secure boot usually uses hash-based signatures, and the stateful schemes LMS and XMSS are permitted by NIST SP 800-208 and by CNSA 2.0.

<Quiz id="q5" />

## What it costs in cycles {#performance}

The table gives thousands of cycles for optimised code on an x86-64 processor with vector extensions. Each entry is an order of magnitude; on other processors a figure may be off by 3 times or more.

| Scheme | KeyGen | Encaps or Sign | Decaps or Verify |
|---|---|---|---|
| ML-KEM-768 | 30 | 40 | 35 |
| X25519 | 50 | 100 | 100 |
| ML-DSA-65 | 150 | 400 (average) | 150 |
| Ed25519 | 30 | 40 | 100 |
| ECDSA P-256 | 50 | 60 | 150 |
| RSA-2048 | 200000 | 1500 | 30 |
| FN-DSA-512 | 20000 | 500 | 50 |
| SLH-DSA-128f | 1000 | 80000 | 5000 |
| SLH-DSA-128s | 30000 | 1500000 | 1500 |

Dividing by the clock rate gives time. At 3 GHz, ML-KEM-768 key generation takes $30\,000 / (3 \times 10^9)$ seconds, which is 10 microseconds; an SLH-DSA-128s signature takes 0.5 seconds. Implementation quality, vectorisation and the CPU move these numbers by a factor of 2 to 3, and hardware hash instructions speed SLH-DSA up several-fold.

Four conclusions survive those caveats.

- ML-KEM is as fast as an elliptic-curve exchange or faster, so the cost of a hybrid is bandwidth rather than computation.
- ML-DSA costs about what the classical signatures cost. It makes keys and signs far more quickly than RSA, verifies about 5 times more slowly than RSA, and stays within ten times of ECDSA everywhere. Because of [rejection sampling](/lattice-signatures-from-schnorr) a signature can take several attempts, so plan capacity with the mean and hard deadlines with the slowest case.
- FN-DSA makes keys slowly and relies on floating-point arithmetic. That suits X.509 certificates, where a key is made once and checked many times, and rules it out for short-lived keys.
- SLH-DSA-128s signs about a thousand times slower than RSA and several thousand times slower than ML-DSA, has huge signatures and tiny keys, verifies acceptably fast, and generates keys slowly because it builds the top tree of its hypertree. It suits keys that sign rarely and whose loss to a lattice break would be catastrophic: root keys and firmware.

## Crypto-agility as a design discipline {#agility}

**Crypto-agility** is the ability to replace an algorithm without redesigning the system. It is a discipline applied while designing, and it cannot be bought as a product. Seven rules carry it.

1. **Negotiate instead of hard-coding.** Messages carry algorithm identifiers and each side advertises a list, as the TLS extensions supported_groups and signature_algorithms do. A design document that says "the key is always RSA-2048" fails this rule.
2. **Size nothing by algorithm.** Database columns sized for a 256-byte signature, 64-byte key fields in a protocol and fixed-width fingerprint boxes in a user interface all block migration. Encode lengths explicitly.
3. **Separate the interface from the implementation.** Code calls a generic sign and verify, configuration picks the algorithm, and one audited cryptographic layer sits underneath.
4. **Bind the algorithm choice into the transcript.** If the negotiation is not authenticated, an attacker on the path can delete the strong options and both sides settle on a weak one. TLS 1.3 prevents this by signing and MACing a hash of the whole transcript, including the lists that were offered.
5. **Plan for two at once.** A transition runs dual X.509 certificates, dual signatures and hybrid exchanges, so storage must hold several keys and signatures per identity.
6. **Rotate.** Keys, TLS certificates and algorithms all expire. If a team has never changed a key on schedule, it will not manage to do it in an emergency.
7. **Test the switch.** Rehearse it in staging with real traffic and middleboxes. A system that is configurable but has never been switched is not really agile.

The program shows rule 4: an attacker strips the hybrid group from the client's offer. The finishing MAC is keyed by the TLS session secret, so the attacker cannot repair it after tampering.

```python title="downgrade.py"
# A downgrade attack: someone on the path deletes the hybrid group from the client's offer.
# Toy handshake for learning only; real systems use a vetted TLS library.
import hashlib, hmac

SERVER = ["X25519MLKEM768", "X25519"]               # the server's preference order
OFFER = ["X25519MLKEM768", "X25519"]                # what the client sends

def handshake(attacker, bound):
    received = OFFER[1:] if attacker else OFFER      # the attacker strips the first entry
    group = next(g for g in SERVER if g in received)
    key = hashlib.sha256(b"secret from " + group.encode()).digest()

    def finished(transcript):                       # a MAC over the handshake, as in TLS 1.3
        data = ",".join(transcript).encode() if bound else b"(group only)"
        return hmac.new(key, data, hashlib.sha256).digest()

    server_tag = finished(received + [group])        # the server MACs what it received
    ok = hmac.compare_digest(server_tag, finished(OFFER + [group]))  # client: what it sent
    return group, "accepted" if ok else "aborted"

for bound in (False, True):
    for attacker in (False, True):
        group, result = handshake(attacker, bound)
        print(f"transcript bound: {bound!s:5}  attacker: {attacker!s:5}  {group:15} {result}")
```

```text output-of="downgrade"
transcript bound: False  attacker: False  X25519MLKEM768  accepted
transcript bound: False  attacker: True   X25519          accepted
transcript bound: True   attacker: False  X25519MLKEM768  accepted
transcript bound: True   attacker: True   X25519          aborted
```

Without binding, the tampered connection runs plain X25519, and its recording is open to a future quantum computer. With binding, the two transcripts differ and the handshake aborts.

<Quiz id="q6" />

## Deadlines and who sets them {#timelines}

Three documents supply most of the dates: NIST's transition guidance, NIST IR 8547; the NSA's CNSA 2.0 suite, which governs national security systems; and the coordinated roadmap of the European Union. Other governments have aligned with them.

![A Gantt-style timeline of the milestones and deadlines listed below. Diamonds mark the publications at the top; green bars show the CNSA 2.0 categories, amber bars the EU roadmap and a red bar the NIST deprecation period; a dashed vertical line marks the end of 2026.](figures/pqc-timeline.svg)

*Figure 4. Policy milestones for the migration. Bars run from "support and prefer" to "required" (CNSA 2.0), from start to completion (EU), and from deprecated to disallowed (NIST).*

- **Standards.** FIPS 203, 204 and 205 were published in August 2024. The draft of IR 8547 appeared in November 2024, and its final version in 2026. NIST selected HQC as a backup KEM in March 2025.
- **CNSA 2.0.** Each category has a year from which post-quantum algorithms should be supported and preferred, and a year from which they are required exclusively: software and firmware signing 2025 and 2030; web browsers, servers and cloud services 2025 and 2033; networking equipment 2026 and 2030; operating systems 2027 and 2033.
- **EU.** Member states start by the end of 2026, finish high-risk systems by 2030 and medium-risk systems by 2035, and the rest where feasible.
- **NIST IR 8547.** RSA and elliptic-curve algorithms are deprecated from 2030 and disallowed after 2035.

Taken together: new deployments post-quantum from about 2030, everything by 2035, roots of trust and signing first. These are policy dates for planning and do not predict when a CRQC will exist, which nobody can say (the [limits chapter](/what-quantum-computers-cannot-do#crqc) explains why). Plug a shelf life of 5 to 10 years and a migration of about a decade into Mosca's inequality and these dates follow. Regulated sectors (finance, health, the defence supply chain, critical infrastructure) meet these dates early through audit rules.

<Quiz id="q7" />

## Eight common mistakes {#mistakes}

1. **Implementing the schemes yourself.** Constant-time rejection sampling, an NTT without branches on secret data, and a decapsulation that behaves identically when it rejects a ciphertext are all subtle. [KyberSlash](/ml-kem-fo-transform-and-hybrids#silicon), a set of timing leaks disclosed at the end of 2023, was found in the reference code itself. Use audited libraries and follow their security advisories.
2. **Ignoring signatures because key exchange is done.** A root key shipped in 2027 with only ECDSA is still trusted, and still a problem, in 2037.
3. **Fixed-size fields.** Database columns, protocol fields, HSM key slots and X.509 certificate parsers that assume classical sizes. Testing with real post-quantum objects finds them.
4. **Equating post-quantum with secure.** SIKE and Rainbow were post-quantum candidates and both were broken by classical attacks. That is the reason for hybrids and for standardising several families.
5. **Choosing quantum key distribution instead.** QKD needs a dedicated optical link and special hardware, does not cross the internet, needs classical or post-quantum signatures to authenticate its endpoints, and does nothing for signatures, stored data or software. The NSA, the UK's NCSC, France's ANSSI and Germany's BSI all advise post-quantum algorithms for ordinary systems and see QKD at most as a niche for some dedicated fibre links.
6. **Reusing state in stateful signatures.** An LMS or XMSS key is many one-time keys, each allowed to sign once. A signer restored from a backup, or cloned onto a second machine, signs again with one-time keys already used, which is a total break. Follow the rules of NIST SP 800-208 for state, or use stateless SLH-DSA.
7. **Choosing parameters by category alone.** Category 3 (ML-KEM-768, ML-DSA-65) is the sensible default, but a tiny device may only manage category 1, and a root key meant to last decades can justify category 5.
8. **Not testing on a real network.** Middleboxes, load balancers and old clients choke on large handshakes; only real traffic shows which.

Mistake 6 is easy to make, because restoring a backup is normally the responsible thing to do. The program signs two firmware versions with the same [Lamport](/hash-based-signatures#reuse) one-time key, as a restored signer would, and then forges a third message from what the two signatures revealed.

<details><summary>Full program: one-time key reuse after a restore</summary>

```python title="reuse.py"
# A restored backup signs twice with one one-time key; then anyone can forge a third message.
# Lamport on a toy 16-bit digest, for learning only; real systems use a vetted library.
import hashlib

H = lambda b: hashlib.sha256(b).digest()
BITS = 16
bits = lambda m: [(int.from_bytes(H(m)[:2], "big") >> (BITS - 1 - i)) & 1 for i in range(BITS)]
sk = [[H(b"seed %d %d" % (i, b)) for b in (0, 1)] for i in range(BITS)]
pk = [[H(s) for s in pair] for pair in sk]
sign = lambda m: [sk[i][b] for i, b in enumerate(bits(m))]
verify = lambda m, sig: all(H(s) == pk[i][b] for i, (s, b) in enumerate(zip(sig, bits(m))))

known = {}                                         # what an observer collects from signatures
for m in (b"firmware 1.0", b"firmware 1.1"):       # the second is signed after the restore
    for i, (s, b) in enumerate(zip(sign(m), bits(m))):
        known[(i, b)] = s
both = sum((i, 0) in known and (i, 1) in known for i in range(BITS))
print(f"digest positions with both secrets revealed: {both} of {BITS}")

tries = 1
while not all((i, b) in known for i, b in enumerate(bits(b"malware %d" % tries))):
    tries += 1
forged = b"malware %d" % tries
fake = [known[(i, b)] for i, b in enumerate(bits(forged))]
print(f"forged {forged.decode()!r} after {tries} tries; signature verifies: {verify(forged, fake)}")
```

```text output-of="reuse"
digest positions with both secrets revealed: 9 of 16
forged 'malware 241' after 241 tries; signature verifies: True
```

</details>

The two digests differ in 9 of their 16 bits, and at those positions the observer holds both secret values. A forger needs a message whose digest matches the signed ones at the other 7 positions, which a random message does with probability $2^{-7}$, so about 128 tries are expected; this run needed 241. With a real 256-bit digest, about half the positions become free, which is far more than a one-time key can survive.

<Quiz id="q8" />

## A plan for the next twelve months {#checklist}

A migration without a named owner stalls, so the plan starts with a person. The twelve steps fit into one year for most organisations.

1. Name an accountable owner and give that person a budget.
2. Build the inventory and the CBOM from a static scan, network observation and a questionnaire to vendors.
3. Classify every entry by the lifetime of its data and by whether it protects confidentiality or authenticity.
4. Turn on hybrid key exchange wherever it is supported (TLS termination, VPN concentrators, SSH, messaging). Usually a settings change, it ends the harvest-now-decrypt-later exposure.
5. Ask vendors in writing for dated post-quantum roadmaps, and make post-quantum support a procurement requirement.
6. Find the roots of trust that will still be verified after 2035 (firmware, secure boot, CA roots, code signing) and migrate them first, preferring hash-based signatures where signing is rare.
7. Fix the agility problems the inventory found: fixed-size fields, hard-coded algorithms, keys that have never been rotated.
8. Build a test environment with post-quantum X.509 certificates from a test certificate authority and post-quantum libraries, run the real applications, and log what breaks.
9. Adopt defaults and write down the reason for any deviation: X25519 paired with ML-KEM-768 for key exchange, ML-DSA-65 for signatures, SLH-DSA-128s for firmware.
10. Train developers, operations staff, procurement and auditors.
11. Re-check the inventory every quarter.
12. Report to executives the percentage of key exchanges that are hybrid, the percentage of roots of trust migrated, and every blocker with its owner and date.

A last exercise ties the chapter together. A company makes smart electricity meters that stay in the field for 15 years. Each meter verifies firmware with an ECDSA P-256 key in ROM and reports readings over TLS 1.3 with X25519 to a cloud service. A new model ships in 2027. What should change before it ships, and what can wait?

> [!SOLUTION] Show solution
>
> 1. **The firmware key is tier 2.** A meter shipped in 2027 is still verifying firmware in $2027 + 15 = 2042$, well after NIST disallows ECDSA in 2035. A forged signature then would install malicious firmware on every meter in the field, so the ROM key must be post-quantum before the model ships. Signing is rare and happens in the factory, so a hash-based scheme fits: LMS under the state rules of NIST SP 800-208, or SLH-DSA-128s if the team wants no state. Verification is cheap for both.
> 2. **The readings are tier 1 if they stay sensitive.** Consumption data reveals when a household is at home; if it must stay private for years, a recording is a harvest-now-decrypt-later target. The cloud side can enable X25519MLKEM768 with a configuration change, and the meter's TLS library must support it; ML-KEM-768 needs only a few kilobytes of RAM.
> 3. **The TLS certificates can wait.** A forged server certificate matters only once a CRQC exists, and the cloud's certificates can be rotated then. The meter must still be agile enough to accept a much larger chain later: no fixed-size certificate buffers, and enough flash for an ML-DSA verifier.
> 4. **CNSA 2.0 agrees** if the company sells to government customers: software and firmware signing is the category with the earliest requirement, exclusive post-quantum use by 2030.
