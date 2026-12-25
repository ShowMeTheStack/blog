---
title: "Key Management and a Cryptographic Engineering Checklist"
slug: "key-management-and-an-engineering-checklist"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a key is generated, stored, wrapped, derived, rotated and destroyed, how a ciphertext format leaves room for the next algorithm, and a checklist for designing, reviewing, testing and operating cryptographic code, ending with what to do when a key leaks."
tags: [cryptography, key-management, envelope-encryption, cryptoperiods, hkdf, batch-gcd, crypto-agility, code-review, goto-fail, testing, wycheproof, threat-modelling, incident-response]
series: "cryptography"
series_order: 77
teaches: [crypto-key-length-and-entropy, crypto-seeded-prng-keys, crypto-mining-ps-and-qs, crypto-batch-gcd, crypto-key-storage-options, crypto-cloud-kms-protection-levels, crypto-envelope-encryption, crypto-key-lifecycle, crypto-cryptoperiods, crypto-key-hierarchy, crypto-one-key-one-purpose, crypto-versioned-ciphertext, crypto-header-as-aad, crypto-fixed-size-fields, crypto-engineering-do-and-dont, crypto-vulnerability-patterns, crypto-code-review-checklist, crypto-goto-fail, crypto-misuse-static-analysis, crypto-known-answer-tests, crypto-property-based-testing, crypto-fuzzing-parsers, crypto-wycheproof, crypto-threat-model-questions, crypto-defence-in-depth, crypto-security-usability-tradeoff, crypto-incident-response]
mentions: [crypto-csprng, crypto-shared-prime-keys, crypto-grover-key-search, crypto-hsm, crypto-key-wrapping, crypto-sgx-foreshadow, crypto-key-rotation, crypto-hkdf, crypto-hkdf-key-separation, crypto-tls13-key-schedule, crypto-agility, crypto-jwt-alg-none, crypto-tls13-finished, crypto-ml-kem, crypto-ml-dsa, crypto-chacha20-poly1305, crypto-constant-time-compare, crypto-padding-oracle, crypto-bleichenbacher-oracle, crypto-gcm-nonce-reuse, crypto-argon2, crypto-heartbleed, crypto-cold-boot-attack, crypto-certificate-revocation]
prerequisites: [random-numbers-and-crypto-libraries, rsa, macs-and-hmac, aes-gcm-and-chacha20-poly1305, combining-encryption-and-authentication, tls-1-3-records-suites-and-resumption, cryptographic-agility-and-case-studies, hybrid-modes-hpke-and-crypto-inventory]
merged_from: []
---

When deployed cryptography fails, the cause is seldom a new attack on AES or SHA-256. Far more often it is a key: one generated from a guessable seed, stored in a configuration file next to the data it protects, printed in an error message, or used for years after it should have been retired. Key management is the work of handling a key correctly through its whole life, and most real systems are weakest there.

The first half of this chapter follows one key from generation to destruction: how long and how random it must be, where it can be kept, how envelope encryption and key hierarchies keep the number of keys under control, and how a ciphertext format records which key and algorithm produced it. The second half turns the lessons of this series into a checklist for designing, reviewing, testing and operating cryptographic code, and ends with the steps to take when a key leaks. The programs are small models written for learning, among them a ChaCha20-Poly1305 written from scratch that later sections reuse; real systems use a vetted library.

**Prerequisites:** [the operating system's random generator](/random-numbers-and-crypto-libraries), [shared RSA primes](/rsa#shared-primes), [HKDF](/macs-and-hmac#hkdf), [ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305#construction) and [algorithm identifiers](/cryptographic-agility-and-case-studies#identifiers).

## How long and how random a key must be {#generation}

A new key has to get two things right: its length and the randomness behind it.

**Length.** For a symmetric key, 128 bits put exhaustive search out of reach of any classical computer. A quantum computer running Grover's algorithm finds a $k$-bit key with about $2^{k/2}$ evaluations of the cipher, so a 256-bit key keeps a bound of $2^{128}$ evaluations ([Grover against a key](/symmetric-cryptography-under-grover#key-search)). That halving counts queries. Grover's evaluations must run one after another and each is a deep quantum circuit, so it does not make AES-128 a practical 64-bit problem; 256-bit keys are still the usual choice for data that must stay secret for decades. Public-key sizes come from the tables of NIST or Germany's BSI, compared in [equal security across families](/standard-curves-and-key-sizes#key-sizes).

**Randomness.** The strength of a key is capped by the number of values it could have taken. If its generator can be in $S$ states, an attacker tries all $S$ of them and the key's length stops mattering. In the program below a device makes a 256-bit key with Python's `random` module, seeded with its boot time in seconds since midnight. There are $24 \cdot 60 \cdot 60 = 86\,400$ possible seeds. The attacker has seen one message tagged with the key and simply tries them all.

```python title="seeded_key.py"
# A 256-bit key drawn from a seeded, non-cryptographic generator is only as
# hard to guess as its seed. Real code takes keys from os.urandom or secrets.
import hashlib, hmac, math, random, secrets

DAY = 24 * 60 * 60                    # the seed is the boot time in seconds since midnight

def weak_key(seed):
    return random.Random(seed).randbytes(32)

def tag(key):
    return hmac.new(key, b"status=ok", hashlib.sha256).digest()

key = weak_key(51437)                 # the device booted at 14:17:17
seen = tag(key)                       # the attacker sees one tagged status message

for guesses, seed in enumerate(range(DAY), start=1):
    if hmac.compare_digest(tag(weak_key(seed)), seen):
        break
print(f"found seed {seed} after {guesses} guesses; same key: {weak_key(seed) == key}")
print(f"seed space: {DAY} values, about {math.log2(DAY):.1f} bits")
print(f"secrets.token_bytes(32): {len(secrets.token_bytes(32)) * 8} bits from the OS")
```

```text output-of="seeded_key"
found seed 51437 after 51438 guesses; same key: True
seed space: 86400 values, about 16.4 bits
secrets.token_bytes(32): 256 bits from the OS
```

The search took 51,438 guesses, well under a second of work, against a key whose length promises $2^{256}$. A 256-bit key from a 16.4-bit seed has 16.4 bits of security. Writing `random.seed(42)` before drawing key bytes is the same mistake with a seed space of one. Keys come from the operating system's generator, through `os.urandom(32)` or `secrets.token_bytes(32)` in Python, or from a library's key-generation call that uses it.

<Quiz id="q1" />

## Shared primes on the internet {#ps-and-qs}

Weak randomness is easiest to measure in RSA keys, because two keys made from the same random state can share a prime. If $N_1 = p q_1$ and $N_2 = p q_2$, then $\gcd(N_1, N_2) = p$ and division gives $q_1$ and $q_2$: one run of Euclid's algorithm breaks both keys without any factoring. With small numbers, $N_1 = 61 \cdot 53 = 3233$ and $N_2 = 61 \cdot 59 = 3599$ give $\gcd(3233, 3599) = 61$, and then $3233 / 61 = 53$ and $3599 / 61 = 59$.

In 2012 Nadia Heninger, Zakir Durumeric, Eric Wustrow and J. Alex Halderman scanned the IPv4 address space and published the results as "Mining Your Ps and Qs". They collected 5.8 million unique TLS certificates from 12.8 million hosts and computed gcds across 11,170,883 distinct RSA moduli from their TLS and SSH data. They recovered the private keys of 23,576 TLS certificates (0.40%), served by 64,081 TLS hosts (0.50%). Among SSH hosts they compromised the RSA keys of 0.03% and the DSA keys of 1.03%. Arjen Lenstra and colleagues, working at the same time on 6.4 million distinct moduli, reported a similar fraction of shared factors, about 0.2%.

The cause was low entropy at the moment of key generation. Almost all of the weak keys belonged to headless or embedded devices, such as routers, firewalls and server management cards, that created their keys right after first boot, when the Linux generator had gathered almost no entropy; the paper calls this a boot-time entropy hole. Many devices of one model started from the same state and drew the same first prime.

Testing every pair of 11,170,883 moduli would take about $6.2 \times 10^{13}$ gcds. **Batch GCD** finds, for every modulus at once,

$$
g_i = \gcd\Bigl(N_i,\ \prod_{j \ne i} N_j\Bigr)
$$

with two trees. A **product tree** multiplies neighbours level by level until its root holds $P = \prod_j N_j$. A **remainder tree** then walks back down, reducing the parent's value modulo the square of each node, so the leaf for $N_i$ receives $z_i = P \bmod N_i^2$. Writing $P = N_i Q_i$ with $Q_i = \prod_{j \ne i} N_j$,

$$
\begin{aligned}
z_i &= N_i Q_i \bmod N_i^2 = N_i\,(Q_i \bmod N_i),\\
g_i &= \gcd(N_i,\ z_i / N_i) = \gcd(N_i, Q_i).
\end{aligned}
$$

The program runs both trees on eight small moduli, two pairs of which share a prime, and compares the answer with a direct gcd for each modulus.

```python title="batch_gcd.py"
# Batch GCD: one product tree and one remainder tree find every modulus that
# shares a prime with another. Tiny moduli here; the 2012 scans used millions.
from math import gcd, prod

def batch_gcd(moduli):
    tree = [moduli]
    while len(tree[-1]) > 1:          # product tree: multiply neighbours, level by level
        level = tree[-1]
        tree.append([prod(level[i:i + 2]) for i in range(0, len(level), 2)])
    rems = tree.pop()                 # the root holds P, the product of all moduli
    while tree:                       # remainder tree: P mod n^2 for every node n
        level = tree.pop()
        rems = [rems[i // 2] % (n * n) for i, n in enumerate(level)]
    return [gcd(n, r // n) for n, r in zip(moduli, rems)]

N = [3233, 3599, 4757, 5767, 7387, 9797, 11021, 9701]
found = batch_gcd(N)
pairwise = [gcd(n, prod(N) // n) for n in N]
for n, g in zip(N, found):
    print(f"{n:6}: " + (f"shares {g}, so {n} = {g} x {n // g}" if g > 1 else "no shared prime"))
print("agrees with direct gcds:", found == pairwise)
```

```text output-of="batch_gcd"
  3233: shares 61, so 3233 = 61 x 53
  3599: shares 61, so 3599 = 61 x 59
  4757: no shared prime
  5767: no shared prime
  7387: shares 89, so 7387 = 89 x 83
  9797: no shared prime
 11021: no shared prime
  9701: shares 89, so 9701 = 89 x 109
agrees with direct gcds: True
```

With fast multiplication the trees cost nearly linear time in the total size of the moduli. A result equal to $N_i$ itself means both of its primes appear elsewhere; the scan then falls back to pairwise gcds inside that small group.

<Quiz id="q2" />

## Where keys are kept {#storage}

A key that was generated well can still be lost through where it is kept. The usual options, from strongest to weakest:

- **Hardware security modules (HSMs).** Keys are generated inside a tamper-resistant device and never leave it in the clear; applications send data in and get results back. Certificate authorities and payment networks depend on them. HSMs are validated under FIPS 140-3 and evaluated under Common Criteria, whose current version is CC:2022. The [next chapter](/hsms-tpms-and-secure-elements) covers them in depth.
- **Secure enclaves.** Arm TrustZone, Apple's Secure Enclave and Intel SGX on servers keep sealed keys out of the operating system's reach. They narrow the attack surface without closing it: in 2018 the Foreshadow attack of Van Bulck and colleagues used transient execution to extract SGX sealing and attestation keys ([SGX enclaves](/intel-sgx-enclaves-and-measurement), [TrustZone](/trustzone-for-application-processors)).
- **Cloud key management services.** AWS KMS, Azure Key Vault and Google Cloud KMS put keys behind an API with access control and an audit log of every use. The protection level is a setting to check rather than assume: Azure Key Vault's Standard tier protects keys in software (FIPS 140 Level 1), with HSM-backed keys in the Premium tier or Managed HSM, and Google Cloud KMS creates keys at the SOFTWARE protection level unless HSM is chosen for that key.
- **Software keystores.** A PKCS#12 file or an encrypted PEM file is protected only by a passphrase, which an attacker who copies the file can guess offline as fast as the [password hash](/password-hashing-and-kdfs#weak-keys) allows. It is the weakest option and sometimes the only one available.

Whichever is chosen, a key never belongs in source code, in a configuration file under version control, in a log or in an error message.

## Envelope encryption {#envelope}

An HSM or a cloud KMS is slow, metered and reached over a network, so nobody sends it gigabytes of data. **Envelope encryption** splits the work between two keys. Each file or record is encrypted locally under its own fresh, random **data encryption key** (DEK). The DEK is then encrypted, or *wrapped*, under a **key encryption key** (KEK) that stays inside the HSM or KMS. The ciphertext and the wrapped DEK are stored together; to read the data, the application sends the wrapped DEK to the KMS, receives the DEK, and decrypts locally.

![Plaintext data and a fresh random DEK go into a local encryption step. The DEK also goes into an HSM or KMS, where it is wrapped with the KEK. The encrypted data and the wrapped DEK are stored together as one record.](figures/envelope.svg)

*Figure 1. Envelope encryption. Only the small DEK crosses into the HSM or KMS, and the KEK never comes out.*

A thief who copies the storage gets ciphertext and wrapped keys, neither of which is useful without the KMS. Rotating the KEK means unwrapping and rewrapping DEKs, while the bulk data stays as it is. The program uses the chapter's ChaCha20-Poly1305 module for both layers and passes the label `dek` as associated data when wrapping, so a wrapped key cannot be mistaken for any other ciphertext under the KEK.

```python title="envelope.py"
# Envelope encryption with the toy AEAD: the data under a fresh DEK, the DEK
# wrapped by a KEK. In a real system the KEK stays inside an HSM or a KMS.
import os
from aead import seal, unseal

def wrap(kek, dek):
    nonce = os.urandom(12)
    return nonce + seal(kek, nonce, dek, b"dek")

def unwrap(kek, wrapped):
    return unseal(kek, wrapped[:12], wrapped[12:], b"dek")

data, old_kek, new_kek = bytes(100_000), os.urandom(32), os.urandom(32)
dek, nonce = os.urandom(32), os.urandom(12)
record = {"wrapped": wrap(old_kek, dek), "nonce": nonce, "ct": seal(dek, nonce, data)}
print("ciphertext:", len(record["ct"]), "bytes; wrapped DEK:", len(record["wrapped"]), "bytes")

record["wrapped"] = wrap(new_kek, unwrap(old_kek, record["wrapped"]))   # rotate the KEK
dek = unwrap(new_kek, record["wrapped"])
print("new KEK opens the file:", unseal(dek, record["nonce"], record["ct"]) == data)
try:
    unwrap(old_kek, record["wrapped"])
except ValueError as err:
    print("old KEK:", err)
```

```text output-of="envelope"
ciphertext: 100016 bytes; wrapped DEK: 60 bytes
new KEK opens the file: True
old KEK: authentication failed
```

The wrapped DEK is $12 + 32 + 16 = 60$ bytes: a nonce, the key and a tag. For a store of 1000 files of 1 GB each, rotating the KEK rewrites $1000 \cdot 60 = 60\,000$ bytes of wrapped keys where re-encrypting everything would rewrite a terabyte.

<details><summary>Full program</summary>

```python title="aead.py"
# ChaCha20-Poly1305 (RFC 8439) in plain Python, written for learning.
# Real systems use a vetted library. Running this file checks it against
# the RFC's own AEAD test vector (Section 2.8.2).
import hmac
import struct

MASK = 0xFFFFFFFF
ROUNDS = [(0, 4, 8, 12), (1, 5, 9, 13), (2, 6, 10, 14), (3, 7, 11, 15),
          (0, 5, 10, 15), (1, 6, 11, 12), (2, 7, 8, 13), (3, 4, 9, 14)]
CLAMP = int("0ffffffc0ffffffc0ffffffc0fffffff", 16)   # Poly1305 clears 22 bits of r


def rotl(x, n):
    return ((x << n) & MASK) | (x >> (32 - n))


def quarter(s, a, b, c, d):
    s[a] = (s[a] + s[b]) & MASK
    s[d] = rotl(s[d] ^ s[a], 16)
    s[c] = (s[c] + s[d]) & MASK
    s[b] = rotl(s[b] ^ s[c], 12)
    s[a] = (s[a] + s[b]) & MASK
    s[d] = rotl(s[d] ^ s[a], 8)
    s[c] = (s[c] + s[d]) & MASK
    s[b] = rotl(s[b] ^ s[c], 7)


def block(key, counter, nonce):
    init = [*struct.unpack("<4I", b"expand 32-byte k"), *struct.unpack("<8I", key),
            counter, *struct.unpack("<3I", nonce)]
    s = init[:]
    for _ in range(10):                       # 20 rounds: a column round, then a diagonal round
        for a, b, c, d in ROUNDS:
            quarter(s, a, b, c, d)
    return struct.pack("<16I", *[(x + y) & MASK for x, y in zip(s, init)])


def chacha20(key, counter, nonce, data):
    out = bytearray()
    for i in range(0, len(data), 64):
        stream = block(key, counter + i // 64, nonce)
        out += bytes(x ^ y for x, y in zip(data[i:i + 64], stream))
    return bytes(out)


def poly1305(otk, msg):
    r = int.from_bytes(otk[:16], "little") & CLAMP
    s = int.from_bytes(otk[16:], "little")
    p, acc = (1 << 130) - 5, 0
    for i in range(0, len(msg), 16):
        acc = (acc + int.from_bytes(msg[i:i + 16] + b"\x01", "little")) * r % p
    return ((acc + s) % (1 << 128)).to_bytes(16, "little")


def mac_input(aad, ct):
    pad = lambda b: b"\x00" * (-len(b) % 16)
    return aad + pad(aad) + ct + pad(ct) + struct.pack("<QQ", len(aad), len(ct))


def seal(key, nonce, plaintext, aad=b""):
    ct = chacha20(key, 1, nonce, plaintext)
    return ct + poly1305(block(key, 0, nonce)[:32], mac_input(aad, ct))


def unseal(key, nonce, sealed, aad=b""):
    ct, tag = sealed[:-16], sealed[-16:]
    if not hmac.compare_digest(poly1305(block(key, 0, nonce)[:32], mac_input(aad, ct)), tag):
        raise ValueError("authentication failed")
    return chacha20(key, 1, nonce, ct)


if __name__ == "__main__":
    key = bytes(range(0x80, 0xA0))
    nonce = bytes.fromhex("070000004041424344454647")
    aad = bytes.fromhex("50515253c0c1c2c3c4c5c6c7")
    text = (b"Ladies and Gentlemen of the class of '99: If I could offer you "
            b"only one tip for the future, sunscreen would be it.")
    sealed = seal(key, nonce, text, aad)
    print("tag:", sealed[-16:].hex())
    print("matches RFC 8439:", sealed[-16:].hex() == "1ae10b594f09e26a7e902ecbd0600691")
    print("round trip:", unseal(key, nonce, sealed, aad) == text)
```

```text output-of="aead"
tag: 1ae10b594f09e26a7e902ecbd0600691
matches RFC 8439: True
round trip: True
```

</details>

<Quiz id="q3" />

## The lifecycle of a key {#lifecycle}

Every key passes through the same stages, and NIST SP 800-57, the main reference on key management, organises its advice around them.

![Six stages in two rows. Top row: generate (CSPRNG), distribute (KEM or TLS), active use (encrypt, sign). An arrow goes down to rotate (retire old key). Bottom row, right to left: rotate, archive (decrypt only), destroy (zeroise, erase). A dashed line from rotate back to generate is labelled new key.](figures/lifecycle.svg)

*Figure 2. The lifecycle of a key. Rotation starts a new key's life and sends the old key towards archive and destruction.*

1. **Generation** uses the system CSPRNG and the right length, inside the HSM when there is one.
2. **Distribution** moves the key to where it is needed: over an authenticated channel such as TLS, inside a KEM ciphertext, or out of band, for example on a smart card handed over in person.
3. **Active use** is the period in which the key protects new data. Each algorithm limits how much data one key may safely protect, as the [GCM bounds](/aes-gcm-and-chacha20-poly1305#gcm-bounds) showed, and the system should stay well inside the limit.
4. **Rotation** brings in a new key. It limits the damage a compromise does (the blast radius) and the amount of data under any one key; the [migration playbooks](/hybrid-modes-hpke-and-crypto-inventory#playbooks) discuss how often.
5. **Archival** keeps the old key only to decrypt or verify what it already protected. An archived key must never encrypt new data.
6. **Destruction** zeroises the key in memory, securely erases stored copies and destroys backup tokens, so that nothing it protected can be read again by someone who finds it later.

Each of these events, with the key's identifier and never the key itself, belongs in an audit log.

> [!DEEPER] Going deeper
> Wiping a key is harder than it sounds in a high-level language. Python's `bytes` are immutable, the garbage collector may have copied a buffer before it is freed, and slicing makes new copies. A `bytearray` that is overwritten in place reduces the copies but cannot promise there are none. C code uses a wipe the compiler may not optimise away (`explicit_bzero` or `memset_s`), because a plain `memset` on a buffer that is never read again can be removed. Keys can also linger in swap space, core dumps and crash reports, which is one reason to keep long-term keys inside an HSM, where they are never in the application's memory at all.

## How long a key may be used {#cryptoperiods}

> [!DEFINITION] Cryptoperiod
> The time span during which a key may be used. SP 800-57 splits it into an **originator-usage period**, in which the key applies protection (encrypts or signs), and a **recipient-usage period**, in which data it protected may still be processed (decrypted or verified).

SP 800-57 Part 1 Revision 5 (May 2020) recommends, for a symmetric data-encryption key, an originator-usage period of up to about two years for smaller volumes of data, and as short as a day or a week for bulk link encryption. The recipient-usage period may run up to three years beyond the end of originator use. For a private signature key it recommends about one to three years, ending when the last public-key certificate for it expires. A draft of Revision 6 appeared in December 2025; Revision 5 is still the current version.

As an example, a DEK that starts encrypting on 1 March 2027 with a two-year originator period stops encrypting on 1 March 2029. Data it protected may still be decrypted until 1 March 2032, and after that the key is destroyed or the data re-encrypted under a newer key.

<Quiz id="q4" />

## Key hierarchies with HKDF {#key-tree}

A system needs many keys, but it is easier to protect one secret well than many. A **key hierarchy** derives the others from a single secret with HKDF, the key derivation function built [from HMAC](/macs-and-hmac#hkdf), which works in two steps:

$$
\begin{aligned}
\mathit{PRK} &= \mathrm{HKDF\text{-}Extract}(\mathit{salt}, \mathit{IKM}),\\
\mathit{OKM} &= \mathrm{HKDF\text{-}Expand}(\mathit{PRK}, \mathit{info}, L).
\end{aligned}
$$

Extract concentrates the entropy of the input keying material into a uniform pseudorandom key; Expand stretches it into $L$ bytes bound to the label $\mathit{info}$. Different labels give keys that are independent for all practical purposes, so a label names a purpose.

![A master secret goes through Extract with a salt to give a PRK. Four expand calls with the labels enc, auth, sess and backup give four keys. The sess key is expanded again with c2s and s2c, one key for each direction.](figures/key-tree.svg)

*Figure 3. A key tree. Each edge is an HKDF-Expand call whose label is the name in the child box.*

The program in the box below builds HKDF from HMAC-SHA-256, checks all 42 output bytes against test case 1 of RFC 5869, and grows the tree of Figure 3 from a stand-in master secret. The whole test vector matches, and all 6 keys of the tree come out different, each from a single HMAC call on its parent.

<details><summary>Full program</summary>

```python title="hkdf_tree.py"
# HKDF (RFC 5869) built from HMAC-SHA-256 and checked against the RFC's test
# case 1, then used to grow a small key tree from one master secret.
import hashlib, hmac

def extract(salt, ikm):
    return hmac.new(salt, ikm, hashlib.sha256).digest()

def expand(prk, info, length=32):
    okm, t, i = b"", b"", 1
    while len(okm) < length:              # T(i) = HMAC(PRK, T(i-1) | info | i)
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        okm, i = okm + t, i + 1
    return okm[:length]

okm = expand(extract(bytes(range(13)), b"\x0b" * 22), bytes(range(0xF0, 0xFA)), 42)
print("RFC 5869 test case 1:", okm.hex() == "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")
prk = extract(b"app v1 salt", hashlib.sha256(b"stand-in master secret").digest())
keys = {label: expand(prk, label.encode()) for label in ("enc", "auth", "sess", "backup")}
keys["c2s"] = expand(keys["sess"], b"c2s")
keys["s2c"] = expand(keys["sess"], b"s2c")
for label, key in keys.items():
    print(f"{label:>6}: {key.hex()[:16]}...")
print("all", len(keys), "keys distinct:", len(set(keys.values())) == len(keys))
```

```text output-of="hkdf_tree"
RFC 5869 test case 1: True
   enc: 915e3edb336d070b...
  auth: cd6b4f4b3129cb1a...
  sess: 326c9e298452746d...
backup: 0004060cd85a7f23...
   c2s: 277f3293a4ede819...
   s2c: 04dc6e01f0b260b7...
all 6 keys distinct: True
```

</details>

The rule behind the tree is one key, one purpose. Using one derived key both to encrypt and to authenticate, or in two protocols, lets a weakness in one use leak into the other ([two jobs need two keys](/combining-encryption-and-authentication#independent-keys)); a separate label costs one HMAC call. Separate directional keys (`c2s`, `s2c`) also stop an attacker from reflecting a client's message back to it as if the server had sent it.

TLS 1.3 is the best-known hierarchy ([its key schedule](/tls-1-3-records-suites-and-resumption#key-schedule)). The early secret is extracted from an optional pre-shared key and gives the keys for 0-RTT data. The (EC)DHE shared secret is extracted next to give the handshake secret, from which the handshake traffic secrets come. A final extraction gives the master secret, which yields the application traffic secrets and the resumption secret. Every step is an HKDF-Extract or an HKDF-Expand-Label with its own label, such as `c hs traffic` or `s ap traffic`. TLS 1.3 is now specified in RFC 9846 (July 2026), which replaced RFC 8446 without changing the key schedule.

<Quiz id="q5" />

## A ciphertext format that can change {#versioned-format}

Algorithms retire: DES, MD5, RC4 and SHA-1 already have, and RSA and ECDSA face quantum computers ([how retirements went](/cryptographic-agility-and-case-studies#lifetimes)). **Crypto agility** is the ability to swap an algorithm without redesigning formats or business logic. Hard-coded algorithms and fixed-size fields make each swap expensive. The remedies are an algorithm identifier on every message, signature and X.509 certificate, with negotiation of the strongest common choice; variable-length fields; and cryptography behind a clean interface so that a swap leaves the business logic alone.

For stored data, a versioned ciphertext puts that information in a short header (Figure 4).

![A strip of five fields: version 1 byte, algorithm ID 2 bytes, key ID 4 bytes, nonce 12 bytes, ciphertext and tag of any length. A bracket under the first four fields reads: header, 19 bytes, authenticated as associated data.](figures/header-strip.svg)

*Figure 4. A versioned ciphertext. The fixed header is $1 + 2 + 4 + 12 = 19$ bytes.*

The layout has four properties. It is **self-describing**: everything needed to decrypt except the key is in the message. It is **extensible**, because a new version number or algorithm ID can change everything after it. The **key ID** lets the receiver pick the right key after a rotation without trying each one. And the header is **authenticated**, passed to the AEAD as associated data. That last property is easy to forget. If the header is outside the tag, an attacker can rewrite "ChaCha20-Poly1305" into the ID of a weak legacy mode and the receiver will act on it. The program flips the algorithm byte of a ciphertext made each way.

```python title="header_aad.py"
# Versioned ciphertext: version (1 byte) | algorithm (2) | key ID (4) | nonce (12) | ct+tag
import os, struct
from aead import seal, unseal

ALGS = {1: "ChaCha20-Poly1305", 2: "legacy-weak-mode"}
KEYS = {7: os.urandom(32)}

def encrypt(key_id, msg, bind=True):
    nonce = os.urandom(12)
    header = struct.pack(">BHI", 1, 1, key_id) + nonce
    return header + seal(KEYS[key_id], nonce, msg, header if bind else b"")

def decrypt(blob, bind=True):
    version, alg, key_id = struct.unpack(">BHI", blob[:7])
    aad = blob[:19] if bind else b""
    return ALGS[alg], unseal(KEYS[key_id], blob[7:19], blob[19:], aad)

for bind in (True, False):
    blob = bytearray(encrypt(7, b"transfer 500 to Bob", bind))
    blob[2] = 2                              # the attacker rewrites the algorithm ID
    try:
        print(f"header bound={bind}: accepted, receiver now uses", decrypt(bytes(blob), bind)[0])
    except ValueError as err:
        print(f"header bound={bind}: rejected,", err)
print("header size:", struct.calcsize(">BHI") + 12, "bytes")
```

```text output-of="header_aad"
header bound=True: rejected, authentication failed
header bound=False: accepted, receiver now uses legacy-weak-mode
header size: 19 bytes
```

This downgrade is a cousin of the [JWT `alg: none` attack](/cryptographic-agility-and-case-studies#jwt), and it is prevented by the same idea that makes the TLS 1.3 Finished message cover the whole transcript, including the negotiated suite ([authenticating the negotiation](/cryptographic-agility-and-case-studies#downgrade)). Agility also needs pruning: a weak algorithm left negotiable is an invitation to downgrade.

Fixed sizes are the other trap. A 64-byte signature field fits an ECDSA P-256 signature stored as raw $r \| s$, but an ML-DSA-65 signature is 3309 bytes. A 32-byte key-exchange field fits an X25519 public key, but an ML-KEM-768 encapsulation key is 1184 bytes ([post-quantum migration in practice](/post-quantum-migration-in-practice)). Agility has to be designed in from the start, since a format without a version field has no clean way to announce a new one.

<Quiz id="q6" />

## What to do and what to avoid {#do-dont}

The rest of this chapter collects the series' engineering lessons into lists that a team can work through in an afternoon of design review.

**Do:**

1. Use an audited library and no home-made primitives.
2. Use AEAD for all symmetric encryption.
3. Take keys and nonces from the operating system's CSPRNG.
4. Compare tags, MACs and password hashes in constant time.
5. Wipe keys from memory when they are no longer needed.
6. Put an algorithm identifier in every ciphertext, signature and stored hash.
7. Log key lifecycle events (creation, rotation, destruction), with key IDs only.
8. Derive keys with HKDF from secrets and with Argon2 from passwords, never with a bare hash.

**Avoid:**

1. ECB, unauthenticated CBC, and other modes without authentication.
2. Reusing a nonce or IV with the same key.
3. `random.random()` or any other non-cryptographic generator for secrets.
4. Keys or security parameters hard-coded in source.
5. Ignoring a failed authentication check, or logging it and carrying on.
6. Home-made protocols.
7. MD5, SHA-1, DES, RC4 or 3DES for anything that needs security.
8. Treating encryption as if it provided integrity.

## Vulnerability patterns and their fixes {#patterns}

Most published breaks of deployed cryptography fall into a short list of patterns, each taught earlier in the series.

| Vulnerability | Impact | Fix |
|---|---|---|
| Tag compared with an early-exit `==` | Forged MACs, byte by byte ([timing](/combining-encryption-and-authentication#timing-compare)) | Constant-time comparison |
| GCM nonce reused | Plaintext XOR and the authentication key ([GCM](/aes-gcm-and-chacha20-poly1305#gcm-nonce-reuse)) | Random or counter nonces that never repeat |
| CBC padding oracle | Plaintext recovery ([padding oracle](/ecb-cbc-and-classical-modes#padding-oracle)) | AEAD |
| Fast hash as password KDF | Password brute force | Argon2id |
| ECB mode | Repeated blocks show patterns | AES-GCM or ChaCha20-Poly1305 |
| Non-cryptographic PRNG | Key recovery | `os.urandom()` or `secrets` |
| Encryption with no authentication | Ciphertext tampering | AEAD or encrypt-then-MAC |
| RSA PKCS#1 v1.5 encryption | Bleichenbacher's attack ([padding oracle](/attacks-on-textbook-rsa-and-oaep#bleichenbacher)) | RSA-OAEP, or a KEM |

## Reviewing code, and what goto fail skipped {#goto-fail}

A reviewer of cryptographic code checks eight things:

1. Modern algorithms: AES-256-GCM or ChaCha20-Poly1305, SHA-256 or SHA-3, Ed25519 or ECDSA, X25519.
2. Randomness only from `os.urandom()` or `secrets` (or the language's equivalent).
3. Nonces that stay unique across restarts, VM snapshot rollbacks and concurrent writers.
4. The tag verified before any plaintext is used.
5. How keys are stored, kept out of logs, and erased.
6. Constant-time comparisons for MACs, passwords and padding.
7. Uniform error messages, so that a failure does not reveal which step failed.
8. Dependencies that are up to date.

The cost of missing one line showed in February 2014, when Apple fixed CVE-2014-1266, known as goto fail. In the function `SSLVerifySignedServerKeyExchange` of Apple's TLS code, a `goto fail;` line had been duplicated (Figure 5).

![Ten lines of C. Two hash updates, each followed by goto fail on error. A duplicated goto fail after the second runs every time and jumps to the fail label, skipping the final hash and sslRawVerify, which are greyed out as never reached. At the fail label the function returns err, which is 0, meaning success.](figures/goto-fail.svg)

*Figure 5. goto fail. The duplicated line is not inside the `if`, so it always jumps, with `err` still 0.*

The second `goto fail;` belongs to no `if`, so it always runs. Control jumps past the final hash and the signature check, and the function returns `err`, which still holds 0 from the last successful call, meaning success. What it skipped was the check of the server's signature over the (EC)DHE parameters in the ServerKeyExchange message. The X.509 certificate chain was still validated, so an attacker on the network presented the genuine server certificate, which is public and needs no private key to send, and then sent key-exchange parameters of its own that went unchecked. TLS 1.2 used a different function and was unaffected, which helped little, because the attacker plays the server and can pick TLS 1.0 or 1.1 instead. The bug affected iOS 6 and 7 and OS X 10.9 (Mavericks) until Apple's updates of February 2014; earlier OS X releases were not affected. A compiler warning for unreachable code, a test with a bad signature, or a rule requiring braces would each have caught it.

<Quiz id="q7" />

## Testing cryptographic code {#testing}

Hand-written unit tests check the cases the author thought of. Cryptographic code needs five further kinds of test.

1. **Known-answer tests (KATs)** compare outputs with published vectors, such as those of NIST's CAVP or the RFCs. A failed KAT means the code does not implement the standard. The ChaCha20-Poly1305 and HKDF programs above each check one.
2. **Property-based tests** generate random inputs and check invariants: $\mathrm{Dec}_k(\mathrm{Enc}_k(m)) = m$, $\mathrm{Vrfy}_{pk}(m, \mathrm{Sign}_{sk}(m)) = 1$, both sides of a key exchange obtaining the same secret. Hypothesis (Python), QuickCheck (Haskell) and Rapid (Go) generate the inputs and shrink a failing case to a small one.
3. **Fuzzing** feeds malformed input to parsers, where most memory bugs live: ASN.1 and X.509, TLS handshake messages, key file formats. AFL and libFuzzer are the common tools, and Google's OSS-Fuzz runs them continuously for open-source projects.
4. **Side-channel checks** look for secret-dependent branches and memory accesses. ct-verif proves constant-time behaviour, ct-wasm is a type system for constant-time WebAssembly, and timecop runs Valgrind's memcheck with secret bytes marked uninitialised, so that any branch on a secret is reported ([constant-time programming](/constant-time-programming)).
5. **Interoperability tests** run the code against other implementations such as OpenSSL, BoringSSL and Go's crypto packages.

Google's Project Wycheproof, announced in December 2016 and now maintained by C2SP, adds test vectors for known attacks: invalid curve points, malleable signatures, bad paddings. Its authors point out that passing it shows only that known attacks fail. Static analysers catch misuse before any test runs: CryptoGuard looks for ECB mode, hard-coded keys and weak randomness in Java code, and Semgrep has rule sets for the same patterns in Python, Java, Go and JavaScript.

The program in the box below applies property-based testing to the chapter's ChaCha20-Poly1305 with four properties: decryption inverts encryption, any flipped bit is rejected, a new nonce changes the output, and the wrong key is rejected. Each property is checked on 200 random cases, with messages of up to 99 bytes and associated data of up to 19 bytes, and all four pass 200 out of 200.

<details><summary>Full program</summary>

```python title="aead_props.py"
# Property-based tests of the toy AEAD: 200 random cases for each property.
import random
from collections import Counter
from aead import seal, unseal
rng = random.Random(2026)        # test inputs must be reproducible, not secret

def rejected(key, nonce, sealed, aad):
    try:
        unseal(key, nonce, sealed, aad)
        return False
    except ValueError:
        return True

passed = Counter()
for _ in range(200):
    k, k2, n, n2 = rng.randbytes(32), rng.randbytes(32), rng.randbytes(12), rng.randbytes(12)
    m, a = rng.randbytes(rng.randrange(1, 100)), rng.randbytes(rng.randrange(20))
    c = bytearray(seal(k, n, m, a))
    passed["round trip"] += unseal(k, n, bytes(c), a) == m
    passed["new nonce, new output"] += seal(k, n2, m, a) != c
    passed["wrong key rejected"] += rejected(k2, n, bytes(c), a)
    c[rng.randrange(len(c))] ^= 1 << rng.randrange(8)
    passed["bit flip rejected"] += rejected(k, n, bytes(c), a)
for name, count in passed.items():
    print(f"{name:>22}: {count}/200")
```

```text output-of="aead_props"
            round trip: 200/200
 new nonce, new output: 200/200
    wrong key rejected: 200/200
     bit flip rejected: 200/200
```

</details>

Here a seeded `random` generator is the right tool: test inputs must be reproducible so that a failure can be replayed, and they protect nothing.

## Threat models and defence in depth {#threat-model}

A **threat model** states what the adversary can do, what it wants, and how it could get there. For cryptography it comes down to four questions.

1. **Which secrets matter?** Signing keys, session keys, passwords, API tokens.
2. **Where do they live?** In memory (exposed to core dumps and to the [cold boot attack](/physical-attacks-on-memory#cold-boot), in which chilled DRAM is read after power is cut), on disk (theft), in transit (interception), in hardware (an HSM or enclave).
3. **Who attacks?** A passive observer, an active man in the middle, an insider who has the source code, a state with physical access to hardware, or a future adversary with a quantum computer.
4. **What is the attack surface?** The network, the APIs, configuration, logs, error messages, and physical leaks such as timing, power and sound.

The answers decide how many layers of defence are worth their cost. From the outside in, the layers are physical (HSMs and tamper resistance), the platform (secure boot and memory protection), the library (validated, constant-time code), and the protocol (TLS and AEAD), around the secret data at the centre. An attacker must get through every layer.

Each layer has a price. Constant-time code is slower, HSMs cost money, rotation adds moving parts, and strict APIs limit what developers can do. A bank needs HSMs and attestation. A personal note-taking app may be well served by libsodium's `crypto_secretbox()` under a key derived from the user's password with Argon2. Under-engineering leaves secrets exposed, and over-engineering produces systems too complex to operate correctly; the threat model is what tells the two apart.

## When a key leaks {#incident}

Decisions made in the middle of a compromise, under time pressure, tend to be poor, so the plan is written beforehand. An incident response plan for cryptographic material has six steps:

1. **Scope:** which keys, which systems, which data, and since when.
2. **Revoke and rotate:** revoke the affected public-key certificates, issue new keys, and end every TLS session or login that used the old ones.
3. **Re-encrypt and re-sign** the data and artefacts the old keys protected.
4. **Notify** users and regulators as the law requires (GDPR in Europe, CCPA in California).
5. **Find the root cause:** a software bug, an operational mistake, an insider, or the supply chain.
6. **Update the threat model** so the same path is closed.

Revocation itself has changed. In 2023 the CA/Browser Forum made CRLs mandatory and OCSP optional for publicly trusted TLS certificates, and Let's Encrypt switched off its OCSP service on 6 August 2025, so CRLs are now the main revocation path on the web.

[Heartbleed](/tls-in-practice-and-historical-attacks#heartbleed) in 2014 tested these plans on a large scale. Patching OpenSSL stopped new leaks, but any server's private key might already have been read from its memory, so server certificates had to be revoked and reissued with new keys, sessions dropped and users told to change their passwords. Some operators finished in days, others took weeks or months while exploits were public. Durumeric and colleagues found 11.5% of the HTTPS sites among the million most popular still vulnerable 48 hours after disclosure and 3% two months later, and only about 4% had revoked their server certificates by 30 April.

<Quiz id="q8" />

## A last exercise {#last-exercise}

A small company stores customer documents with this design. The key is `SHA-256("Spring2024!")`, written into the application's configuration file. Each document is encrypted with AES-CBC under that key with an all-zero IV, and no MAC. When decryption fails, the API answers either "bad padding" or "bad data". Every document ever stored uses the same key, and the format has no header. List the problems and propose a design that fixes them.

> [!SOLUTION] Show solution
> 1. The key is a fast hash of a guessable password, so its strength is that of the password. Generate a random 256-bit KEK in a KMS or HSM instead, and never derive keys from passwords with a bare hash (Argon2 is the tool when a password must be the root).
> 2. The key sits in a configuration file, so anyone with the file or the repository has it. With envelope encryption the KEK stays in the KMS and only wrapped DEKs are stored.
> 3. CBC without a MAC allows tampering, and the two error messages form a padding oracle that recovers plaintext. Switch to an AEAD (AES-256-GCM or ChaCha20-Poly1305) and return one uniform error.
> 4. A fixed IV makes equal documents, and equal first blocks, encrypt identically. Under the AEAD, use a fresh random 96-bit nonce for every encryption and a fresh DEK for every new version of a document, so that no key and nonce pair repeats.
> 5. One key for everything means one leak exposes every document and rotation means re-encrypting all of them. Per-document DEKs under a rotated KEK fix both: rotation rewraps 60-byte keys.
> 6. With no header, a future change of algorithm or key cannot be detected. Prefix each ciphertext with version, algorithm ID and key ID, and pass that header to the AEAD as associated data.
> 7. Finally, add a known-answer test, property tests like the four above, log key events by key ID, and write the incident plan before it is needed.

The [next chapter](/hsms-tpms-and-secure-elements) opens the boxes this chapter treated as trusted: HSMs, TPMs, smart cards and secure enclaves.
