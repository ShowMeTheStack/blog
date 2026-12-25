---
title: "The Noise Protocol Framework"
slug: "the-noise-protocol-framework"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why channels between parties that already know each other's keys can drop TLS's negotiation, how Noise builds a whole family of handshakes from seven tokens and two letters, the cipher, symmetric and handshake states that give the tokens meaning, and Noise IK worked through byte by byte against a published test vector, with what it does and does not protect."
tags: [cryptography, noise, handshake-patterns, x25519, chacha20-poly1305, blake2s, hkdf, forward-secrecy, identity-hiding, kci]
series: "cryptography"
series_order: 49
teaches: [crypto-acquaintance-channel, crypto-audit-surface, crypto-negotiation-attack-surface, crypto-noise-protocol-name, crypto-noise-tokens, crypto-noise-pre-messages, crypto-noise-handshake-patterns, crypto-noise-pattern-properties, crypto-noise-cipher-state, crypto-noise-symmetric-state, crypto-noise-hkdf, crypto-noise-handshake-state, crypto-noise-split, crypto-noise-ik, crypto-noise-zero-rtt-payload, crypto-noise-security-analysis, crypto-noise-identity-hiding, crypto-noise-explorer]
mentions: [crypto-tls13-handshake, crypto-x25519, crypto-hkdf, crypto-hmac, chacha20-poly1305, blake2, crypto-forward-secrecy, crypto-tofu, crypto-logjam, crypto-mitm-on-diffie-hellman, crypto-zero-rtt, crypto-key-compromise-impersonation, crypto-wireguard]
prerequisites: [tls-1-3-handshake, diffie-hellman-and-ecdh, macs-and-hmac, aes-gcm-and-chacha20-poly1305, man-in-the-middle-kems-and-forward-secrecy, sha-2-sha-3-and-modern-hashes]
merged_from: []
---

> Simplicity is prerequisite for reliability.
>
> E. W. Dijkstra, "How do we tell truths that might hurt?" (EWD498, 1975)

TLS lets a browser that has never seen a server agree on keys with it, check its TLS certificate and protect the data that follows. Many links on the internet are not like that. A backup agent talks to one storage server whose key was installed with it, and a phone talks to its own home router. For these channels a much smaller protocol does the job, and the Noise Protocol Framework, designed by Trevor Perrin, is a widely used way to build one. Its current text is revision 34, dated 11 July 2018. WireGuard, the subject of [the next chapter](/wireguard), is built on it.

This chapter explains why such a framework is worth having, how a Noise handshake is described by a short string of tokens, which internal state turns those tokens into keys, and then runs one complete handshake, Noise IK, against a published test vector. It ends with what an attacker can and cannot learn from it.

**Prerequisites:** [the TLS 1.3 handshake](/tls-1-3-handshake), [X25519](/diffie-hellman-and-ecdh#x25519), [HKDF](/macs-and-hmac#hkdf), [ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305#construction), [BLAKE2](/sha-2-sha-3-and-modern-hashes#blake2) and [forward secrecy](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy).

## Strangers and acquaintances {#why}

A TLS 1.3 ClientHello is a menu. It lists the protocol versions the client speaks, its cipher suites, the groups it supports and a key share for some of them, the signature schemes it accepts, its pre-shared-key modes, the server name, the application protocols and possibly certificate compression, followed by further extensions. The server picks from the menu. On top of that sit X.509 certificates in ASN.1 encoding, a record layer that cuts a byte stream into encrypted records, and a state machine for all the message orders the standard allows. The specification, RFC 8446, is 160 pages long. In July 2026 RFC 9846 replaced it and kept the same protocol.

Every choice that is negotiated on the wire is something an attacker in the middle can try to influence, and the history of TLS ([chapter 48](/tls-in-practice-and-historical-attacks)) shows the result. The attacks fall into three groups.

- **Downgrades.** FREAK and Logjam made peers settle on deliberately weakened "export" RSA keys or Diffie-Hellman groups that had remained available for negotiation.
- **Cross-protocol attacks.** DROWN used a server's old SSLv2 support as an RSA decryption oracle against TLS sessions that shared the same RSA key. Nothing in the TLS handshake was downgraded; the weakness was that the key was reachable from an old protocol.
- **Old constructions kept alive.** CRIME exploited compression, BEAST predictable CBC initialisation vectors, POODLE the padding of SSL 3.0, Lucky Thirteen the timing of MAC-then-encrypt CBC, and ROBOT an RSA PKCS#1 v1.5 padding oracle. Each lived on because some peer could still ask for it.

A browser cannot avoid this generality. It meets a vast number of servers it has never contacted, run by people it has no agreement with, so it must discover what the other side supports and must learn the server's key from a server certificate signed by a certificate authority both trust.

Now think of links where the two endpoints already know each other: two services in one data centre, a thermostat that fetches updates from its vendor, a laptop mounting the company file server. One side, or both, already holds the other's public key, and the software on both ends was built together, so the algorithms can be fixed at build time. Such an **acquaintance channel** needs three things: a short key agreement with forward secrecy, authentication of keys that are already trusted (both or one), and an AEAD cipher for the data. Ideally it does this in one round trip and a few hundred bytes. A compact way to say it: TLS is built for meeting strangers, Noise for talking to acquaintances. They solve different problems and are not rivals.

> [!DEFINITION] Audit surface
> The amount of specification and code a reviewer must read before they can trust a protocol. Fewer options, fewer message types and fewer encodings mean a smaller audit surface.

| | TLS 1.3 | Noise IK | WireGuard |
|---|---|---|---|
| Messages in the handshake | 7 with a server certificate | 2 | 2 (plus an optional cookie reply) |
| Negotiation on the wire | yes | no | no |
| Public-key work | ECDHE and signatures | Diffie-Hellman only | Diffie-Hellman only |
| Identities | X.509 certificates | bare public keys | bare public keys |

The TLS count is ClientHello, ServerHello, EncryptedExtensions, Certificate, CertificateVerify and the two Finished messages; they still fit into one round trip. Code size tells a similar story: the WireGuard paper reports an implementation of under 4,000 lines, not counting the cryptographic primitives, and its specification is a 20-page paper. Such comparisons need care, because a TLS library also contains X.509 certificate parsing, a record layer and many suites that a Noise library simply does not have.

<Quiz id="q1" />

## A framework that produces protocols {#framework}

Noise is a recipe for building protocols, and each concrete protocol has an ASCII name of the form `Noise_<pattern>_<DH>_<cipher>_<hash>`. The name `Noise_IK_25519_ChaChaPoly_BLAKE2s` decodes into four parts: the handshake pattern IK, Diffie-Hellman with X25519, the AEAD cipher ChaCha20-Poly1305, and the hash BLAKE2s. The specification defines 25519 and 448 for DH, ChaChaPoly and AESGCM for the cipher, and SHA256, SHA512, BLAKE2s and BLAKE2b for the hash.

> [!DEFINITION] A Noise instance
> A choice of $(\Pi, \mathcal{D}, \mathcal{C}, \mathcal{H})$: a handshake pattern $\Pi$; a DH function $\mathcal{D}$ with public keys of a fixed length (32 bytes for X25519); an AEAD cipher $\mathcal{C}$ with a 32-byte key and a 64-bit counter $n$ as its nonce; and a hash $\mathcal{H}$ whose output length HASHLEN is 32 or 64 bytes. The protocol name lists the four choices.

Fixing the four parts fixes everything: the wire format, the order of the messages and the key schedule. Nothing is negotiated. If two peers were built with different names, their first authenticated message fails to decrypt, and the handshake stops. An application that really needs to choose between instances must do that itself, before Noise starts.

The name is also the first thing the handshake hashes. Both sides start a running hash $h$ from the name: if the name fits into HASHLEN bytes it is padded with zero bytes, otherwise it is hashed. Since every later key depends on $h$, two instances that differ in any part start from different states, and a message produced by one cannot be accepted by another. This is **domain separation** by name.

```python title="names.py"
# How a protocol name becomes the first handshake hash h (and chaining key ck).
import hashlib

HASHES = {"BLAKE2s": hashlib.blake2s, "BLAKE2b": hashlib.blake2b,
          "SHA256": hashlib.sha256, "SHA512": hashlib.sha512}


def initial_h(name):
    hash_name = name.split("_")[4]
    H = HASHES[hash_name]
    hashlen = H().digest_size                  # 32 or 64 bytes
    raw = name.encode("ascii")
    if len(raw) <= hashlen:
        return raw + bytes(hashlen - len(raw))  # short: pad with zero bytes
    return H(raw).digest()                      # long: hash it


for name in ("Noise_IK_25519_ChaChaPoly_BLAKE2s", "Noise_IX_25519_ChaChaPoly_BLAKE2s",
             "Noise_NN_25519_AESGCM_SHA256"):
    pattern, dh, cipher, hash_name = name.split("_")[1:]
    print(name, "->", pattern, dh, cipher, hash_name, "|", len(name), "bytes")
    print("   h =", initial_h(name).hex())
```

```text id="names-out"
Noise_IK_25519_ChaChaPoly_BLAKE2s -> IK 25519 ChaChaPoly BLAKE2s | 33 bytes
   h = bbea022b948cf3bc5857d70804229179e1116bc40cb8cc074835349c464bca36
Noise_IX_25519_ChaChaPoly_BLAKE2s -> IX 25519 ChaChaPoly BLAKE2s | 33 bytes
   h = 88597368aa9bcfb72eecf42d3cc97e3c65d15b6ffdd94f595b11fc61c9f900c1
Noise_NN_25519_AESGCM_SHA256 -> NN 25519 AESGCM SHA256 | 28 bytes
   h = 4e6f6973655f4e4e5f32353531395f41455347434d5f53484132353600000000
```

The IK name is 33 bytes, one more than the 32 bytes of a BLAKE2s output, so it is hashed. Changing a single letter of the pattern gives an unrelated starting value. The NN name with SHA-256 is 28 bytes, so it is copied into $h$ and padded with four zero bytes: the hex starts with the ASCII codes of `Noise_NN`.

## Seven tokens {#tokens}

A handshake pattern is a short script. Each line is one message, with an arrow for its direction: `->` from the initiator, who speaks first, to the responder, and `<-` back. The line lists tokens, which are processed in order. There are exactly seven.

- `e`: the sender generates a new ephemeral pair and transmits the public half unencrypted.
- `s`: the sender sends its static public key, encrypted if a key has already been established.
- `ee`, `es`, `se`, `ss`: both sides compute a Diffie-Hellman value between the two named keys and mix it into the key material.
- `psk`: both sides mix in a 32-byte pre-shared symmetric key.

The single-letter tokens `e` and `s` put bytes on the wire. The two-letter tokens send nothing; both parties compute the same value locally. Lines before a `...` are **pre-messages**: keys that each side already knows before the first byte is sent.

The notation for keys: $A$ is the initiator and $B$ the responder; $s_A$ and $S_A$ are $A$'s static private and public keys, $e_A$ and $E_A$ its ephemeral ones, and likewise for $B$.

> [!IMPORTANT]
> In a DH token the first letter always names the initiator's key and the second the responder's, whoever is writing. So `es` is $\mathrm{DH}(e_A, S_B)$. The initiator computes it as $\mathrm{DH}(e_A, S_B)$ and the responder as $\mathrm{DH}(s_B, E_A)$; the two are equal. Reading `es` as "the sender's ephemeral with the receiver's static" gives the wrong key as soon as the responder writes it.

The simplest pattern, NN, has two lines, `-> e` and `<- e, ee`. The initiator sends $E_A$. The responder sends $E_B$ and both compute $\mathrm{DH}(e_A, E_B) = \mathrm{DH}(e_B, E_A)$, which becomes the key. This is plain ephemeral Diffie-Hellman: forward secret, because both keys are thrown away afterwards, and with no authentication at all, so an active attacker can sit in the middle exactly as in [the classic attack](/man-in-the-middle-kems-and-forward-secrecy#mitm). NN is useful only when the application authenticates the channel some other way, for example by checking a passphrase or comparing a short code on two screens.

## Twelve patterns from two letters {#patterns}

A pattern's two-letter name says what happens to each party's static key. The first letter is about the initiator's static key, the second about the responder's.

- **N**: no static key.
- **K**: the key is **known** to the other side in advance (a pre-message).
- **X**: the key is transmitted during the handshake.
- **I**: the initiator's key is transmitted **immediately**, in the first message.

I can only be a first letter, because only the party that speaks first can send something in message 1. Four first letters times three second letters gives the twelve interactive patterns of the specification.

![A grid of twelve cells. The rows are the initiator's static key: N (none), K (known already), X (sent later), I (sent at once). The columns are the responder's static key: N, K, X. Each cell holds its pattern name, NN to IX, and its number of messages: 3 for XN, XK and XX, 2 for all others. IK is highlighted.](figures/pattern-grid.svg)

*Figure 1. The twelve interactive patterns, named by what happens to each static key.*

Family by family, their token scripts are:

| Pattern | Pre-messages | Message 1 | Message 2 | Message 3 |
|---|---|---|---|---|
| NN | | `-> e` | `<- e, ee` | |
| NK | `<- s` | `-> e, es` | `<- e, ee` | |
| NX | | `-> e` | `<- e, ee, s, es` | |
| KN | `-> s` | `-> e` | `<- e, ee, se` | |
| KK | `-> s`, `<- s` | `-> e, es, ss` | `<- e, ee, se` | |
| KX | `-> s` | `-> e` | `<- e, ee, se, s, es` | |
| XN | | `-> e` | `<- e, ee` | `-> s, se` |
| XK | `<- s` | `-> e, es` | `<- e, ee` | `-> s, se` |
| XX | | `-> e` | `<- e, ee, s, es` | `-> s, se` |
| IN | | `-> e, s` | `<- e, ee, se` | |
| IK | `<- s` | `-> e, es, s, ss` | `<- e, ee, se` | |
| IX | | `-> e, s` | `<- e, ee, se, s, es` | |

**The N family.** The initiator stays anonymous. In NK it knows the responder's key in advance and mixes `es` into its first message, so only the real responder can answer; this resembles TLS without client certificates, with a pinned server key in place of a certificate. In NX the responder sends its static key, encrypted under the `ee` key, and proves it holds the private half with `es`; the initiator then decides by its own policy whether to trust the key, for example [trust on first use](/certificate-transparency-and-lets-encrypt#tofu).

**The I family.** IN, IK and IX all put $S_A$ into message 1. In IN and IX no key exists yet when `s` is processed, so $S_A$ travels in the clear. In IK the initiator already knows $S_B$, so `es` comes first and $S_A$ is encrypted to the responder. IK and IX authenticate both sides in one round trip; IN authenticates only the initiator.

**The X family.** XN, XK and XX send the initiator's static key in a third message, after `ee` has produced a forward-secret key, which hides it better at the price of an extra half round trip. XX assumes no prior knowledge at all, and TLS 1.3 with client certificates has roughly its shape.

**The K family.** In KN, KK and KX the responder already knows $S_A$, so it never appears on the wire. KK authenticates both sides in one round trip without sending either identity, and its first payload is protected by a key that already mixes in the `ss` value of the two static keys.

The specification also defines three one-way patterns, N, K and X, for a sender that cannot receive a reply (an encrypted file, for example), and deferred variants such as NK1 that postpone a DH by one message.

<Quiz id="q2" />

## What each pattern guarantees {#properties}

Each pattern gives a different mix of authentication, forward secrecy and identity hiding. Once the handshake is complete:

| Pattern | Initiator authenticated | Responder authenticated | Initiator's static key on the wire | Round trips |
|---|---|---|---|---|
| NN | no | no | none exists | 1 |
| NK | no | yes | none exists | 1 |
| NX | no | yes | none exists | 1 |
| KN | yes | no | never sent | 1 |
| KK | yes | yes | never sent | 1 |
| KX | yes | yes | never sent | 1 |
| XN | yes | no | encrypted; an active attacker can learn it | 1.5 |
| XK | yes | yes | hidden, also from a later key thief | 1.5 |
| XX | yes | yes | hidden, also from a later key thief | 1.5 |
| IN | yes | no | in the clear | 1 |
| IK | yes | yes | hidden from eavesdroppers only | 1 |
| IX | yes | yes | in the clear | 1 |

All twelve give forward secrecy for the data sent after the handshake, because every pattern contains `ee`. "Hidden from eavesdroppers only" means that a passive observer cannot read $S_A$, but whoever holds $s_B$, including someone who steals it years later, can decrypt it from a recording. The round-trip column counts how many round trips pass before the initiator's data has the pattern's final guarantees.

The specification grades every message payload on two scales. **Authentication** of the sender runs from 0 (none) through 1 (the sender is authenticated, but an attacker who has stolen the *recipient's* private key can forge such messages, a key-compromise impersonation or KCI) to 2 (authenticated and resistant to KCI). **Confidentiality** runs from 0 (cleartext) to 5 (strong forward secrecy, encrypted to a known recipient). Between them, level 2 describes a payload encrypted to a known recipient but with no forward secrecy if the recipient's static key leaks, and open to replay.

Level 2 is exactly the first payload of IK and KK. Both patterns allow the initiator to send encrypted application data in message 1, before hearing anything from the responder: a zero-round-trip (0-RTT) payload. It is useful and weaker than the rest of the connection, as the [worked example](#ik-example) shows.

<Quiz id="q3" />

## The cipher state {#cipher-state}

Three nested objects give the tokens their meaning. The innermost, the **cipher state**, is a key $k$ that is either 32 bytes or empty, and a counter $n$ that starts at 0 and lives in $\{0, \dots, 2^{64}-1\}$. The operation `EncryptWithAd(ad, p)` computes

$$
\begin{aligned}
c &= \mathcal{C}.\mathrm{Enc}_k(\mathrm{nonce}(n), ad, p),\\
n &\leftarrow n + 1 .
\end{aligned}
$$

Decryption mirrors this and raises an error if the tag is wrong. Three rules matter.

1. **The nonce is the counter.** ChaChaPoly takes a 12-byte nonce, so Noise writes four zero bytes followed by $n$ as a 64-bit little-endian number. For $n = 1$ that is `00 00 00 00 01 00 00 00 00 00 00 00`. AESGCM uses the same four zero bytes but writes $n$ big-endian. Each $(k, n)$ pair is used once, and because both sides count, a message that is replayed, dropped or reordered no longer decrypts. Transport messages therefore need in-order delivery unless the application sends explicit nonces, as WireGuard does.
2. **The last counter value is reserved.** When $n$ reaches $2^{64} - 1$, every further call fails. Reusing a nonce under the same key would break the AEAD, so the implementation stops instead. The reserved value is used only by the optional Rekey function.
3. **No key means no encryption.** Before the first DH token, $k$ is empty and `EncryptWithAd` returns its input unchanged. Early payloads in patterns such as NN's first message travel in the clear; they are still bound into the transcript, as the next section explains, but nobody should treat them as secret.

## The symmetric state {#symmetric-state}

The **symmetric state** contains a cipher state plus two 32-byte values (for a 32-byte hash): the **chaining key** $ck$, which collects all the DH secrets, and the **handshake hash** $h$, which collects everything sent. It starts from the protocol name as in [the name section](#framework), with $ck = h$ and an empty key. Then $\mathtt{MixHash}(\mathit{prologue})$ runs, even if the prologue is empty: the prologue is data that both sides must agree on without sending it, such as a version label, and a mismatch makes the handshake fail. After that, each pre-message public key goes through MixHash, the initiator's first.

$$
\begin{aligned}
&\mathtt{MixHash}(d):\\
&\quad h \leftarrow \mathcal{H}(h \,\|\, d)\\
&\mathtt{MixKey}(m):\\
&\quad (ck, k) \leftarrow \mathrm{HKDF}_2(ck, m),\ n \leftarrow 0\\
&\mathtt{EncryptAndHash}(p):\\
&\quad c \leftarrow \mathtt{EncryptWithAd}(h, p),\\
&\quad \mathtt{MixHash}(c)
\end{aligned}
$$

The `psk` token uses a third operation, $\mathtt{MixKeyAndHash}(m)$, which takes three outputs $(ck, t, k) \leftarrow \mathrm{HKDF}_3(ck, m)$ and also runs $\mathtt{MixHash}(t)$. Noise's HKDF is a chain of HMACs under a temporary key:

$$
\begin{aligned}
t &= \mathrm{HMAC}(ck, m),\\
o_1 &= \mathrm{HMAC}(t, \mathtt{0x01}),\\
o_2 &= \mathrm{HMAC}(t, o_1 \,\|\, \mathtt{0x02}),\\
o_3 &= \mathrm{HMAC}(t, o_2 \,\|\, \mathtt{0x03}).
\end{aligned}
$$

The old $ck$ is the HMAC key of the first step and $m$ is the message. This is HKDF with $ck$ as the salt and an empty info string, so the code below can check it against an RFC 5869 test vector.

![A top-to-bottom flow. The protocol name sets h and ck. MixHash takes the prologue and the pre-message keys. Two lanes follow: the bytes of e, s and the payloads go into h; the outputs of ee, es, se and ss go into ck and produce a new key with counter 0. Split runs HKDF on ck with an empty input and produces two cipher states, one per direction, and the handshake state is erased.](figures/state-flow.svg)

*Figure 2. Wire bytes flow into h, DH secrets into ck, and Split turns ck into the two transport keys.*

Three properties make this design robust.

- **The chaining key only accumulates.** Each MixKey uses the old $ck$ as the HMAC key, so the new $ck$ can never be easier to guess than the previous one. One strong DH secret anywhere in the handshake protects every key derived after it.
- **The hash binds the transcript.** Every encryption uses the current $h$ as associated data, and $h$ has absorbed every byte sent so far. If an attacker flips one bit anywhere, the two sides hold different $h$ values from then on, and the next tag check fails.
- **The AEAD is wrapped once.** All messages go through EncryptAndHash and DecryptAndHash, so a cleartext payload sent before any key exists is still hashed into $h$ and authenticated later. Skipping the MixHash of the ciphertext would remove exactly that binding.

The heart of the toy implementation used in the rest of the chapter is this class:

```python id="noise-core"
class SymmetricState:
    def __init__(self, name):
        if len(name) <= HASHLEN:
            self.h = name + bytes(HASHLEN - len(name))
        else:
            self.h = hashlib.blake2s(name).digest()
        self.ck, self.cs = self.h, CipherState()

    def mix_hash(self, data):
        self.h = hashlib.blake2s(self.h + data).digest()

    def mix_key(self, ikm):
        self.ck, k = hkdf(self.ck, ikm, 2)
        self.cs = CipherState(k)   # new key, counter back to 0

    def mix_key_and_hash(self, ikm):
        self.ck, t, k = hkdf(self.ck, ikm, 3)
        self.mix_hash(t)
        self.cs = CipherState(k)

    def encrypt_and_hash(self, p):
        c = self.cs.encrypt_with_ad(self.h, p)
        self.mix_hash(c)
        return c

    def decrypt_and_hash(self, c):
        p = self.cs.decrypt_with_ad(self.h, c)
        self.mix_hash(c)
        return p
```

It is written for learning; real systems should use a vetted Noise library. A short test program checks the HKDF and the cipher-state rules:

```text id="hkdf-out"
Noise HKDF = RFC 5869 test case 3: True
ChaChaPoly nonce, n = 1: 000000000100000000000000
AESGCM nonce,     n = 1: 000000000000000000000001
no key yet, output = input: True
after one encryption n = 1 | after MixKey n = 0
transcripts differ by one bit: authentication failed
n = 2^64 - 1: nonce space exhausted
```

<details><summary>Full program: the toy Noise module and its test</summary>

```python title="noise.py"
# A toy Noise implementation (revision 34) for patterns without psk, with X25519,
# ChaCha20-Poly1305 and BLAKE2s. For learning; real systems use a vetted library.
import hashlib
import hmac
from chachapoly import encrypt, decrypt
from x25519 import x25519, public_key

HASHLEN, MAX_N = 32, 2**64 - 1
IK = ("IK", [], ["s"], [["e", "es", "s", "ss"], ["e", "ee", "se"]])


def hkdf(ck, ikm, outputs, hash_name="blake2s"):   # an HMAC chain under temp
    temp = hmac.new(ck, ikm, hash_name).digest()
    out, prev = [], b""
    for i in range(1, outputs + 1):
        prev = hmac.new(temp, prev + bytes([i]), hash_name).digest()
        out.append(prev)
    return out


def nonce(n):                      # ChaChaPoly: 4 zero bytes, n little-endian
    return bytes(4) + n.to_bytes(8, "little")


class CipherState:
    def __init__(self, k=None):
        self.k, self.n = k, 0

    def encrypt_with_ad(self, ad, p):
        if self.k is None:         # no key yet: pass the bytes through
            return p
        if self.n == MAX_N:
            raise OverflowError("nonce space exhausted")
        c = encrypt(self.k, nonce(self.n), p, ad)
        self.n += 1
        return c

    def decrypt_with_ad(self, ad, c):
        if self.k is None:
            return c
        if self.n == MAX_N:
            raise OverflowError("nonce space exhausted")
        p = decrypt(self.k, nonce(self.n), c, ad)
        self.n += 1                # only after the tag checked
        return p


class SymmetricState:
    def __init__(self, name):
        if len(name) <= HASHLEN:
            self.h = name + bytes(HASHLEN - len(name))
        else:
            self.h = hashlib.blake2s(name).digest()
        self.ck, self.cs = self.h, CipherState()

    def mix_hash(self, data):
        self.h = hashlib.blake2s(self.h + data).digest()

    def mix_key(self, ikm):
        self.ck, k = hkdf(self.ck, ikm, 2)
        self.cs = CipherState(k)   # new key, counter back to 0

    def mix_key_and_hash(self, ikm):
        self.ck, t, k = hkdf(self.ck, ikm, 3)
        self.mix_hash(t)
        self.cs = CipherState(k)

    def encrypt_and_hash(self, p):
        c = self.cs.encrypt_with_ad(self.h, p)
        self.mix_hash(c)
        return c

    def decrypt_and_hash(self, c):
        p = self.cs.decrypt_with_ad(self.h, c)
        self.mix_hash(c)
        return p

    def split(self):               # initiator-to-responder, responder-to-initiator
        k1, k2 = hkdf(self.ck, b"", 2)
        return CipherState(k1), CipherState(k2)


class Handshake:
    def __init__(self, pattern, initiator, prologue, s, e, rs=None):
        label, pre_i, pre_r, self.msgs = pattern
        self.ss = SymmetricState(b"Noise_" + label.encode() + b"_25519_ChaChaPoly_BLAKE2s")
        self.ss.mix_hash(prologue)
        self.init, self.s, self.e, self.rs, self.re = initiator, s, e, rs, None
        self.i, self.log = 0, []
        for who, keys in (("i", pre_i), ("r", pre_r)):
            for _ in keys:         # pre-message static keys, initiator's first
                mine = (who == "i") == initiator
                self.ss.mix_hash(public_key(s) if mine else rs)

    def dh(self, token):           # first letter: initiator's key, second: responder's
        mine, theirs = token if self.init else token[::-1]
        priv = self.e if mine == "e" else self.s
        return x25519(priv, self.re if theirs == "e" else self.rs)

    def write_message(self, payload=b""):
        out = b""
        for t in self.msgs[self.i]:
            if t == "e":
                out += public_key(self.e)
                self.ss.mix_hash(public_key(self.e))
                self.log.append("e:hash")
            elif t == "s":
                self.log.append("s:n=%d" % self.ss.cs.n)
                out += self.ss.encrypt_and_hash(public_key(self.s))
            else:
                self.ss.mix_key(self.dh(t))
                self.log.append(t + ":rekey")
        self.log.append("payload:n=%d" % self.ss.cs.n)
        self.i += 1
        return out + self.ss.encrypt_and_hash(payload)

    def read_message(self, msg):
        for t in self.msgs[self.i]:
            if t == "e":
                self.re, msg = msg[:32], msg[32:]
                self.ss.mix_hash(self.re)
            elif t == "s":
                n = 48 if self.ss.cs.k else 32     # 32-byte key plus a 16-byte tag
                self.rs, msg = self.ss.decrypt_and_hash(msg[:n]), msg[n:]
            else:
                self.ss.mix_key(self.dh(t))
        self.i += 1
        return self.ss.decrypt_and_hash(msg)
```

```python title="hkdf_check.py"
# Noise's HKDF against RFC 5869, and the rules of the cipher state.
from noise import CipherState, SymmetricState, hkdf, nonce

okm = b"".join(hkdf(b"", bytes([0x0B] * 22), 2, "sha256"))[:42]
print("Noise HKDF = RFC 5869 test case 3:", okm.hex() ==
      "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8")
print("ChaChaPoly nonce, n = 1:", nonce(1).hex())
print("AESGCM nonce,     n = 1:", (bytes(4) + (1).to_bytes(8, "big")).hex())
print("no key yet, output = input:", CipherState().encrypt_with_ad(b"h", b"hello") == b"hello")

alice = SymmetricState(b"Noise_NN_25519_ChaChaPoly_BLAKE2s")
alice.mix_key(bytes(32))
c = alice.encrypt_and_hash(b"hi")
n_after = alice.cs.n
alice.mix_key(b"more key material")
print("after one encryption n =", n_after, "| after MixKey n =", alice.cs.n)

bob = SymmetricState(b"Noise_NN_25519_ChaChaPoly_BLAKE2s")
bob.mix_key(bytes(32))
bob.h = bytes([bob.h[0] ^ 1]) + bob.h[1:]      # one flipped bit in Bob's transcript
try:
    bob.decrypt_and_hash(c)
except ValueError as err:
    print("transcripts differ by one bit:", err)
cs = CipherState(bytes(32))
cs.n = 2**64 - 1
try:
    cs.encrypt_with_ad(b"", b"")
except OverflowError as err:
    print("n = 2^64 - 1:", err)
```

</details>

<Quiz id="q4" />

## The handshake state and Split {#handshake-state}

The outermost object, the **handshake state**, holds the symmetric state, the party's own key pairs $s$ and $e$, and the peer's public keys $rs$ and $re$ once known. Writing and reading a message means running its tokens in order and then handling the payload with EncryptAndHash or DecryptAndHash.

| Token | Writer | Reader |
|---|---|---|
| `e` | make $e$, send its public key, MixHash it | store it as $re$, MixHash it |
| `s` | send EncryptAndHash of its static public key | DecryptAndHash it into $rs$ |
| `ee` | MixKey(DH($e$, $re$)) | the same |
| `es` | initiator: MixKey(DH($e$, $rs$)); responder: MixKey(DH($s$, $re$)) | the same |
| `se` | initiator: MixKey(DH($s$, $re$)); responder: MixKey(DH($e$, $rs$)) | the same |
| `ss` | MixKey(DH($s$, $rs$)) | the same |
| `psk` | MixKeyAndHash(psk) | the same |

The `s` token sends 32 bytes when no key exists and 48 bytes (32 plus a 16-byte tag) once one does. In any handshake that contains `psk`, the `e` token also runs MixKey on the ephemeral public key after its MixHash, so that the ephemeral is mixed into the key material too. Leaving that step out is a classic interoperability bug, and it matters for WireGuard.

After the last message both sides call **Split**: $(k_1, k_2) = \mathrm{HKDF}_2(ck, \text{empty})$. The first key protects data from initiator to responder and the second the other direction, each in its own cipher state with its own counter. The handshake state, including the ephemeral private keys, $ck$ and $h$, is then erased. (An application may keep the final $h$ as a channel identifier.)

Because a pattern is a precise, finite script, it can be compiled. Noise Explorer, by Kobeissi, Nicolas and Bhargavan (IEEE EuroS&P 2019), takes a pattern and writes a formal model of it for the ProVerif protocol verifier together with implementation code in Go and Rust.

> [!DEEPER] Going deeper
> Not every token string is a valid pattern. The specification sets four rules: a party computes DH only with keys it actually has; it sends each of its own public keys at most once; it computes each DH at most once; and after a DH between its own static key and some remote public key, it must not encrypt anything until it has also computed a DH between its own ephemeral key and that same remote key. The last rule makes every key a party encrypts with depend on fresh randomness of its own. Without it, an attacker who replayed the peer's old message could make the party encrypt twice under the same key and nonce.

## Noise IK, step by step {#ik-example}

The pattern for the worked example is IK, the shape of WireGuard's handshake (WireGuard adds a `psk` token, its own prologue and packet framing). The setup: both sides know $S_B$, and Alice also has her static pair $(s_A, S_A)$.

![A ladder diagram. Alice, who has s_A and knows S_B, sends message 1 to Bob with tokens e, es, s, ss: E_A, then her encrypted static key, then an encrypted payload, 32 + 48 + 16 = 96 bytes plus the payload. Bob, who has s_B, replies with message 2, tokens e, ee, se: E_B and an encrypted payload, 32 + 16 = 48 bytes plus the payload. A dashed Split line follows, then data flows each way under its own key.](figures/ik-ladder.svg)

*Figure 3. Noise IK: two messages, then a key in each direction.*

**Initialisation.** The name `Noise_IK_25519_ChaChaPoly_BLAKE2s` is 33 bytes, longer than HASHLEN = 32, so $h$ is its BLAKE2s hash, `bbea022b...` from the earlier program, and $ck = h$. Both sides then run MixHash on the prologue and on $S_B$, the pre-message key. $S_B$ is never sent, but hashing it means that a peer holding a different key ends with a different $h$.

**Message 1, Alice writes `e, es, s, ss`.**

1. `e`: she makes $e_A$, sends $E_A$ (32 bytes) and runs MixHash($E_A$).
2. `es`: MixKey($dh_1$) with $dh_1 = \mathrm{DH}(e_A, S_B)$ gives a key $k_1$ with $n = 0$.
3. `s`: EncryptAndHash($S_A$) under $k_1$ with nonce 0 and $h$ as associated data gives $c_S$, 32 bytes plus a 16-byte tag; $n$ becomes 1.
4. `ss`: MixKey($dh_2$) with $dh_2 = \mathrm{DH}(s_A, S_B)$ gives $k_2$ and resets $n$ to 0.
5. The payload is encrypted under $k_2$ with nonce 0. An empty payload still produces its 16-byte tag.

With an empty payload message 1 is $32 + 48 + 16 = 96$ bytes.

**Bob reads.** He takes $E_A$ and hashes it, computes $dh_1 = \mathrm{DH}(s_B, E_A)$, decrypts $c_S$ to learn $S_A$, computes $dh_2 = \mathrm{DH}(s_B, S_A)$ and decrypts the payload. A valid tag shows that the sender knew $s_A$ (or $s_B$, a caveat for the security section). Bob then checks his own policy: is $S_A$ a key he wants to talk to?

**Message 2, Bob writes `e, ee, se`.** He sends $E_B$, which in IK does not change the key, then mixes $dh_3 = \mathrm{DH}(e_B, E_A)$ for `ee` and $dh_4 = \mathrm{DH}(e_B, S_A)$ for `se`, and encrypts his payload under the result. A common slip is to compute `se` on the responder as $\mathrm{DH}(s_B, E_A)$; the letters say initiator static and responder ephemeral. Message 2 is $32 + 16 = 48$ bytes with an empty payload. Alice mirrors these steps, and both call Split.

The program below runs both sides with the fixed keys and payloads of the test vector published with the cacophony Noise implementation, and compares every message byte for byte.

```python title="ik_handshake.py"
# Noise_IK_25519_ChaChaPoly_BLAKE2s, checked against a published test vector.
from noise import Handshake, IK
import vectors as v

alice = Handshake(IK, True, v.PROLOGUE, v.INIT_STATIC, v.INIT_EPHEMERAL, v.RESP_PUBLIC)
bob = Handshake(IK, False, v.PROLOGUE, v.RESP_STATIC, v.RESP_EPHEMERAL)

m1 = alice.write_message(v.PAYLOADS[0])
print("message 1:", len(m1), "bytes, payload", len(v.PAYLOADS[0]), "| matches:", m1 == v.CIPHERTEXTS[0])
print("  steps:", " ".join(alice.log))
print("bob reads:", bob.read_message(m1).decode(), "| bob knows S_A:", bob.rs is not None)
m2 = bob.write_message(v.PAYLOADS[1])
print("message 2:", len(m2), "bytes, payload", len(v.PAYLOADS[1]), "| matches:", m2 == v.CIPHERTEXTS[1])
print("alice reads:", alice.read_message(m2).decode())
print("handshake hash agrees:", alice.ss.h == bob.ss.h == v.HANDSHAKE_HASH)

a_out, a_in = alice.ss.split()     # Alice sends with the first key
b_in, b_out = bob.ss.split()
ok = True
for i, p in enumerate(v.PAYLOADS[2:], start=2):
    send, recv = (a_out, b_in) if i % 2 == 0 else (b_out, a_in)
    c = send.encrypt_with_ad(b"", p)
    ok = ok and c == v.CIPHERTEXTS[i] and recv.decrypt_with_ad(b"", c) == p
print("transport messages 3 to 6 match:", ok, "| counters now", a_out.n, b_out.n)

replay = Handshake(IK, False, v.PROLOGUE, v.RESP_STATIC, v.RESP_EPHEMERAL)
print("a fresh responder accepts a replay of message 1:", replay.read_message(m1) == v.PAYLOADS[0])
```

```text id="ik-out"
message 1: 112 bytes, payload 16 | matches: True
  steps: e:hash es:rekey s:n=0 ss:rekey payload:n=0
bob reads: Ludwig von Mises | bob knows S_A: True
message 2: 63 bytes, payload 15 | matches: True
alice reads: Murray Rothbard
handshake hash agrees: True
transport messages 3 to 6 match: True | counters now 2 2
a fresh responder accepts a replay of message 1: True
```

The sizes confirm the arithmetic: $112 - 16 = 96$ and $63 - 15 = 48$. The step line is the counter trace from above: nonce 0 under $k_1$ for $S_A$, then nonce 0 again under the new key $k_2$ for the payload. After four transport messages, two each way, both counters stand at 2.

<details><summary>Full program: X25519, ChaCha20-Poly1305 and the test vector</summary>

```python title="x25519.py"
# X25519 (RFC 7748) in pure Python, for learning; real systems use a vetted library.
P = 2**255 - 19
A24 = 121665


def clamp(k):                      # the scalar rules of RFC 7748, section 5
    k = bytearray(k)
    k[0] &= 248
    k[31] &= 127
    k[31] |= 64
    return int.from_bytes(k, "little")


def x25519(k, u):                  # Montgomery ladder on the u-coordinate
    k = clamp(k)
    x1 = int.from_bytes(u, "little") & ((1 << 255) - 1)
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a, b * b, d * a, c * b
        e = aa - bb
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + A24 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def public_key(k):                 # k times the base point u = 9
    return x25519(k, (9).to_bytes(32, "little"))
```

```python title="chachapoly.py"
# ChaCha20-Poly1305 (RFC 8439) in pure Python, for learning; real systems use a vetted library.
import hmac
import struct

M32 = 0xFFFFFFFF


def rotl(v, c):
    return ((v << c) & M32) | (v >> (32 - c))


def quarter(s, a, b, c, d):
    s[a] = (s[a] + s[b]) & M32; s[d] = rotl(s[d] ^ s[a], 16)
    s[c] = (s[c] + s[d]) & M32; s[b] = rotl(s[b] ^ s[c], 12)
    s[a] = (s[a] + s[b]) & M32; s[d] = rotl(s[d] ^ s[a], 8)
    s[c] = (s[c] + s[d]) & M32; s[b] = rotl(s[b] ^ s[c], 7)


def block(key, counter, nonce):    # one 64-byte keystream block
    st = list(struct.unpack("<4I", b"expand 32-byte k"))
    st += list(struct.unpack("<8I", key)) + [counter] + list(struct.unpack("<3I", nonce))
    w = st[:]
    for _ in range(10):
        quarter(w, 0, 4, 8, 12); quarter(w, 1, 5, 9, 13)
        quarter(w, 2, 6, 10, 14); quarter(w, 3, 7, 11, 15)
        quarter(w, 0, 5, 10, 15); quarter(w, 1, 6, 11, 12)
        quarter(w, 2, 7, 8, 13); quarter(w, 3, 4, 9, 14)
    return struct.pack("<16I", *((x + y) & M32 for x, y in zip(w, st)))


def chacha20(key, counter, nonce, data):
    out = bytearray()
    for i in range(0, len(data), 64):
        ks = block(key, counter + i // 64, nonce)
        out += bytes(x ^ y for x, y in zip(data[i:i + 64], ks))
    return bytes(out)


def poly1305(otk, msg):
    r = bytearray(otk[:16])        # clamp r as RFC 8439 says
    for i in (3, 7, 11, 15):
        r[i] &= 15
    for i in (4, 8, 12):
        r[i] &= 252
    r = int.from_bytes(r, "little")
    s = int.from_bytes(otk[16:], "little")
    p, acc = (1 << 130) - 5, 0
    for i in range(0, len(msg), 16):
        acc = (acc + int.from_bytes(msg[i:i + 16] + b"\x01", "little")) * r % p
    return ((acc + s) & ((1 << 128) - 1)).to_bytes(16, "little")


def _tag(key, nonce, ct, ad):
    pad = lambda x: bytes(-len(x) % 16)
    mac_data = ad + pad(ad) + ct + pad(ct) + struct.pack("<QQ", len(ad), len(ct))
    return poly1305(block(key, 0, nonce)[:32], mac_data)


def encrypt(key, nonce, pt, ad):   # ciphertext followed by the 16-byte tag
    ct = chacha20(key, 1, nonce, pt)
    return ct + _tag(key, nonce, ct, ad)


def decrypt(key, nonce, data, ad):
    ct, tag = data[:-16], data[-16:]
    if not hmac.compare_digest(tag, _tag(key, nonce, ct, ad)):
        raise ValueError("authentication failed")
    return chacha20(key, 1, nonce, ct)
```

```python title="primitives_check.py"
# Checks the toy X25519 and ChaCha20-Poly1305 against the RFC test vectors.
from x25519 import x25519, public_key
from chachapoly import encrypt, decrypt

h = bytes.fromhex
alice = h("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
bob = h("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
shared = h("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")
print("RFC 7748 Alice public key:",
      public_key(alice) == h("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a"))
print("RFC 7748 shared secret, both ways:",
      x25519(alice, public_key(bob)) == x25519(bob, public_key(alice)) == shared)

key = bytes(range(0x80, 0xA0))
nonce = h("070000004041424344454647")
ad = h("50515253c0c1c2c3c4c5c6c7")
pt = (b"Ladies and Gentlemen of the class of '99: If I could offer you only one tip "
      b"for the future, sunscreen would be it.")
ct = encrypt(key, nonce, pt, ad)
print("RFC 8439 tag:", ct[-16:].hex() == "1ae10b594f09e26a7e902ecbd0600691")
print("decrypts back:", decrypt(key, nonce, ct, ad) == pt)
```

```text id="primitives-out"
RFC 7748 Alice public key: True
RFC 7748 shared secret, both ways: True
RFC 8439 tag: True
decrypts back: True
```

```python title="vectors.py"
# The cacophony test vector for Noise_IK_25519_ChaChaPoly_BLAKE2s (hex as published).
h = bytes.fromhex

PROLOGUE = h("4a6f686e2047616c74")
INIT_STATIC = h("e61ef9919cde45dd5f82166404bd08e38bceb5dfdfded0a34c8df7ed542214d1")
INIT_EPHEMERAL = h("893e28b9dc6ca8d611ab664754b8ceb7bac5117349a4439a6b0569da977c464a")
RESP_PUBLIC = h("31e0303fd6418d2f8c0e78b91f22e8caed0fbe48656dcf4767e4834f701b8f62")
RESP_STATIC = h("4a3acbfdb163dec651dfa3194dece676d437029c62a408b4c5ea9114246e4893")
RESP_EPHEMERAL = h("bbdb4cdbd309f1a1f2e1456967fe288cadd6f712d65dc7b7793d5e63da6b375b")
HANDSHAKE_HASH = h("48f3cb8bc9319da4ba1e9933991b1c4ed4034f1f126a76d3a1fbcfd7f94248d4")
PAYLOADS = [h(x) for x in (
    "4c756477696720766f6e204d69736573",
    "4d757272617920526f746862617264",
    "462e20412e20486179656b",
    "4361726c204d656e676572",
    "4a65616e2d426170746973746520536179",
    "457567656e2042f6686d20766f6e2042617765726b",
)]
CIPHERTEXTS = [h(x) for x in (
    "ca35def5ae56cec33dc2036731ab14896bc4c75dbb07a61f879f8e3afa4c79440b03ddc7aac5123d06a1b23b71670e32"
    "e76c28239a7ca4ac8f784de7e44c1adbfc6e83fef7352a58d9d56157400c0a737b1d171ce368229c7b752ac25b8faf4e"
    "ca690f6d896f543be02c996ab2b86b76",
    "95ebc60d2b1fa672c1f46a8aa265ef51bfe38e7ccb39ec5be34069f144808843d9b5a8927f0ac9655ef76833bc7e5561"
    "f42e691ac8404efd6fbd6308b6a27c",
    "2c256ed08fcd08c2980f954ee4beaccb61c9581340f5dd2fd1cf3b",
    "d6033f70eee20945c7c9dba304e397ee3b284ff5e00fd9efb095d3",
    "a9c068ca5d8babf72560652d8e851adbfac35c8a66e810d560863173e96adf4cfe",
    "2a09d8f459e5927e40fdd2eddc99bdafb04e13a26f145cb5cfe9e6ba34c94331ebc17d5156",
)]
```

</details>

**The 0-RTT payload.** Message 1's payload is protected only by keys from $dh_1$ and $dh_2$, both of which Bob can compute with $s_B$ alone. So anyone who later steals $s_B$ can decrypt it from a recording: it has no forward secrecy against that key. It also comes before any randomness from Bob, which is why the last line of the output shows a fresh responder accepting the same message 1 again: it is replayable. WireGuard puts an encrypted timestamp in exactly this slot so that its responder can reject replays.

**Counting the work.** Each party computes four X25519 operations: `es`, `ss`, `ee` and `se`. The two that involve Alice's static key, `ss` and `se`, authenticate her; the two that involve her ephemeral key, `es` and `ee`, give forward secrecy. A TLS 1.3 client does one ECDHE, but it also parses a chain of X.509 certificates and verifies several signatures (for the chain and for CertificateVerify). The cryptographic cost is similar; the amount of code is not.

<Quiz id="q5" />

## What an attacker learns from IK {#security}

After message 2 the chaining key is a hash chain over the four DH values,

$$
\begin{aligned}
ck_i &= \mathrm{KDF}(ck_{i-1}, dh_i) \quad (i = 1, \dots, 4),\\
ck &= ck_4,
\end{aligned}
$$

where each KDF keeps only the first HKDF output. An attacker who misses any one of the four values cannot compute $ck$ or the transport keys, as long as HKDF, keyed by the current chaining value, is a good pseudorandom function. The question for each attack is therefore which of the four values it can compute.

![A table with one row per DH value and the private keys each party uses: dh1 (es): Alice uses e_A and S_B, Bob s_B and E_A. dh2 (ss): s_A and S_B, or s_B and S_A. dh3 (ee): e_A and E_B, or e_B and E_A. dh4 (se): s_A and E_B, or e_B and S_A. The last column says whether a thief with both static private keys can compute the value: yes, yes, no, yes. The dh3 row is shaded.](figures/dh-table.svg)

*Figure 4. Each DH value can be computed in two ways; only dh3 needs an ephemeral private key on both routes.*

**Authentication.** Stated informally, and modelling the hash as a random oracle and X25519 as a sound key exchange: any key derived after `ss` needs $s_A$ or $s_B$, and any key after `es` needs $s_B$ or $e_A$. When Alice decrypts Bob's reply, she knows it came from a holder of $s_B$, since her own ephemeral never left her machine. When Bob decrypts the message-1 payload, he knows the sender held $s_A$, or held $s_B$ itself. That second case is **key-compromise impersonation**: someone who has stolen Bob's private key can compute $dh_1 = \mathrm{DH}(s_B, E)$ for an ephemeral of their own and $dh_2 = \mathrm{DH}(s_B, S_A)$, and so forge a message 1 that Bob accepts as Alice's. Bob gets KCI-resistant proof that the peer holds $s_A$ only from the first message Alice sends after message 2, because its key depends on $dh_4 = \mathrm{DH}(e_B, S_A)$, which needs $s_A$ or Bob's fresh ephemeral $e_B$ and so cannot be computed with $s_B$ alone.

A full proof has to show more: that the associated data $h$ really binds the whole transcript, that the chaining key never collapses to something an attacker controls, and that an attacker who picks ephemeral keys cannot swap the roles of the static DH values. Such proofs exist. Noise Explorer's ProVerif models cover 57 patterns and confirm the stated goals of the twelve fundamental ones in the symbolic model, and Lipp, Blanchet and Bhargavan proved WireGuard's protocol in the computational model with CryptoVerif (IEEE EuroS&P 2019). Noise Explorer does not model compromised ephemeral keys; a later Tamarin study by Girol and colleagues (USENIX Security 2020) does.

**Forward secrecy.** Suppose an attacker records the whole handshake and later steals both $s_A$ and $s_B$. From the recording she has $E_A$ and $E_B$. She can compute $dh_1$ from $s_B$ and $E_A$, $dh_2$ from the two static keys, and $dh_4$ from $s_A$ and $E_B$. For $dh_3 = \mathrm{DH}(e_A, E_B)$ she needs $e_A$ or $e_B$, and both were erased after Split; computing it from $E_A$ and $E_B$ alone is the computational Diffie-Hellman problem on Curve25519. So the transport keys stay pseudorandom to her, and the erasure is part of the argument: an implementation that keeps ephemeral keys in memory or in a swap file loses the guarantee. The program below plays this attacker.

```python title="fs_walk.py"
# Eve recorded the IK handshake. Later she steals BOTH static private keys.
import copy
from noise import Handshake, IK
from x25519 import x25519, public_key
import vectors as v

m1, m2 = v.CIPHERTEXTS[0], v.CIPHERTEXTS[1]          # the recording
E_A, E_B, S_B = m1[:32], m2[:32], v.RESP_PUBLIC
s_A, s_B = v.INIT_STATIC, v.RESP_STATIC               # stolen later

eve = Handshake(IK, False, v.PROLOGUE, s_B, e=None)   # play Bob with s_B only
print("message 1 payload:", eve.read_message(m1).decode())
print("Alice's identity S_A:", eve.rs == public_key(s_A))

dh = {"dh1": x25519(s_B, E_A), "dh2": x25519(s_A, S_B), "dh4": x25519(s_A, E_B)}
guesses = dict(dh, zeros=bytes(32))
guesses["dh3"] = x25519(v.INIT_EPHEMERAL, E_B)       # needs the erased e_A: Eve cannot
for name, guess in guesses.items():                  # try each as the ee input
    ss = copy.deepcopy(eve.ss)
    ss.mix_hash(E_B)
    ss.mix_key(guess)
    ss.mix_key(dh["dh4"])                             # se
    try:
        print("message 2 with", name, "as ee:", ss.decrypt_and_hash(m2[32:]).decode())
    except ValueError:
        print("message 2 with", name, "as ee: authentication failed")
```

```text id="fs-out"
message 1 payload: Ludwig von Mises
Alice's identity S_A: True
message 2 with dh1 as ee: authentication failed
message 2 with dh2 as ee: authentication failed
message 2 with dh4 as ee: authentication failed
message 2 with zeros as ee: authentication failed
message 2 with dh3 as ee: Murray Rothbard
```

The output shows the whole security profile at once. With $s_B$ alone Eve reads the 0-RTT payload and learns who Alice is. Every substitute for $dh_3$ fails the tag check, and only the true value, which needs an erased ephemeral key, opens message 2 and everything after it.

**Identity hiding.** In IK, $S_A$ is encrypted under $k_1$, which comes from $dh_1 = \mathrm{DH}(e_A, S_B)$. A passive observer without $s_B$ cannot read it. Anyone with $s_B$, including a thief years later, can, as the first lines of the output show; the hiding is not forward secret. XK and XX send $S_A$ only in message 3, after `ee`, so a later theft of $s_B$ no longer reveals it. No pattern can protect the initiator against an active attacker who already holds $s_B$ during the handshake: that attacker can play the responder, and the initiator will authenticate to it, in XK as much as in IK. An application whose users must not be identifiable, such as a tool against censorship, should therefore pay the extra half round trip of XK or XX.

Each pattern is a different trade between round trips, what must be known in advance and what an attacker learns. Noise makes the trade explicit in two letters, and an application picks the profile it needs.

<Quiz id="q6" />

<Quiz id="q7" />

## A last exercise {#exercise}

A team needs mutual authentication and identity hiding that survives a later key theft, and the client knows nothing about the server in advance, so they choose Noise XX with X25519, ChaChaPoly and BLAKE2s. How many bytes does each handshake message take with empty payloads, and how does the total compare with IK?

> [!SOLUTION] Show solution
> 1. Message 1 is `-> e`: only $E_A$, 32 bytes. No key exists yet, so the empty payload adds no tag.
> 2. Message 2 is `<- e, ee, s, es`: $E_B$ (32 bytes); `ee` sets a key, so $S_B$ is sent encrypted ($32 + 16 = 48$ bytes); `es` rekeys; the empty payload carries a 16-byte tag. Total $32 + 48 + 16 = 96$ bytes.
> 3. Message 3 is `-> s, se`: $S_A$ encrypted (48 bytes) and the payload tag (16 bytes), 64 bytes.
> 4. The handshake takes $32 + 96 + 64 = 192$ bytes in three messages, against $96 + 48 = 144$ bytes in two for IK. The extra 48 bytes and half round trip buy forward-secret hiding of $S_A$ and remove the need to know $S_B$ in advance.

[WireGuard](/wireguard) takes the IK handshake from this chapter, adds a pre-shared key and the timestamp in message 1, and wraps it in a protocol for an operating-system kernel.
