---
title: "TLS 1.3 Records, Cipher Suites, Resumption and 0-RTT"
slug: "tls-1-3-records-suites-and-resumption"
date: "2026-12-24"
updated: "2026-12-24"
description: "What happens after the TLS 1.3 handshake: the rest of the key schedule, how each record is encrypted with a nonce built from a hidden sequence number, KeyUpdate and usage limits, the five cipher suites and the separate negotiation of groups and signatures, session tickets with their PSK binder, and 0-RTT early data with its replay problem."
tags: [cryptography, tls, tls-1-3, record-layer, aead, cipher-suites, session-resumption, psk, zero-rtt, grease]
series: "cryptography"
series_order: 47
teaches: [crypto-tls13-key-schedule, crypto-tls13-record-protection, crypto-tls13-record-nonce, crypto-tls13-record-padding, crypto-tls13-key-update, crypto-tls13-cipher-suites, crypto-tls13-named-groups, crypto-tls13-signature-schemes, crypto-delegated-credentials, crypto-grease, crypto-tls-middlebox-compatibility, crypto-tls13-session-resumption, crypto-tls13-psk-binder, crypto-zero-rtt, crypto-zero-rtt-anti-replay]
mentions: [crypto-hkdf, crypto-aead, crypto-aes-gcm, crypto-chacha20-poly1305, crypto-gcm-nonce-reuse, crypto-forward-secrecy, crypto-x25519, crypto-ml-kem, crypto-hybrid-key-exchange, crypto-tls-downgrade-protection, crypto-tls13-finished]
prerequisites: [tls-1-3-handshake, aes-gcm-and-chacha20-poly1305, macs-and-hmac, man-in-the-middle-kems-and-forward-secrecy]
merged_from: []
---

The handshake of the [previous chapter](/tls-1-3-handshake) ends with two machines that share fresh secrets and trust each other's identity. Everything a user cares about happens afterwards: web pages, API calls and video travel as a stream of encrypted records. This chapter follows the key schedule to the application keys, takes one record apart, looks at what the two sides negotiate (cipher suites, groups and signature schemes), and shows how a returning client skips most of the handshake with a session ticket or even sends data before it finishes.

The programs reproduce the example connections of RFC 8448 byte for byte.

**Prerequisites:** [the TLS 1.3 handshake](/tls-1-3-handshake) and its [key schedule](/tls-1-3-handshake#key-schedule), [HKDF](/macs-and-hmac#hkdf), [AES-GCM and ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305) and [forward secrecy](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy).

## The rest of the key schedule {#key-schedule}

Every key TLS 1.3 uses comes from HKDF, the extract-then-expand key derivation function of RFC 5869. HKDF-Extract$(salt, IKM) = \mathrm{HMAC}(salt, IKM)$ condenses an input into a pseudorandom key, and HKDF-Expand stretches a pseudorandom key into labelled outputs. TLS wraps Expand in a function that fixes the format of the label.

> [!DEFINITION] HKDF-Expand-Label and Derive-Secret
> $\text{HKDF-Expand-Label}(S, \ell, c, L)$ is HKDF-Expand of the secret $S$ with an info string made of three fields: the output length $L$ as a 2-byte number, the label "tls13 " followed by $\ell$ (together 7 to 255 bytes, after a 1-byte length), and the context $c$ (0 to 255 bytes, after a 1-byte length). $\text{Derive-Secret}(S, \ell, M) = \text{HKDF-Expand-Label}(S, \ell, H(M), H_{len})$, where $H(M)$ is the transcript hash of the messages $M$ and $H_{len}$ is the hash length. Write $\text{Derive}(S)$ for $\text{Derive-Secret}(S, \text{"derived"}, \text{""})$.

The "tls13 " prefix separates TLS 1.3 derivations from any other protocol that might apply HKDF to the same secret. Forgetting it is a classic bug: every key comes out wrong, and the first encrypted message fails to decrypt.

The schedule has three extract stages. Each one feeds a new input into the chain, and each resulting secret produces its own set of outputs:

$$
\begin{aligned}
\text{early} &= \text{Extract}(0, \text{PSK})\\
\text{hs} &= \text{Extract}(\text{Derive}(\text{early}), \text{DH})\\
\text{master} &= \text{Extract}(\text{Derive}(\text{hs}), 0^{H_{len}})
\end{aligned}
$$

Here DH is the (EC)DHE shared secret. An input that is absent is replaced by $H_{len}$ zero bytes, 32 for SHA-256: a full handshake has no pre-shared key (PSK), so its first stage extracts from zeros, and the third stage has no new input at all.

| Secret | Label | Output | Protects |
|---|---|---|---|
| early | "res binder", "ext binder" | binder key | the [PSK binder](#binder) |
| early | "c e traffic", "e exp master" | early traffic and exporter secrets | [0-RTT data](#zero-rtt) |
| handshake | "c hs traffic", "s hs traffic" | handshake traffic secrets | EncryptedExtensions to Finished |
| master | "c ap traffic", "s ap traffic" | application traffic secrets | application data |
| master | "exp master" | exporter master secret | keys for other protocols |
| master | "res master" | resumption master secret | [session tickets](#resumption) |

Each traffic secret then gives the two values a record needs:

$$
\begin{aligned}
key &= \text{HKDF-Expand-Label}\bigl(secret,\\
&\qquad \text{"key"}, \text{""}, key\_len\bigr)\\
iv &= \text{HKDF-Expand-Label}\bigl(secret,\\
&\qquad \text{"iv"}, \text{""}, iv\_len\bigr)
\end{aligned}
$$

The labels "finished" and "traffic upd" derive the Finished key and the [next generation](#key-update) of the secret. Client and server have separate traffic secrets, so each direction has its own key and IV.

![The key schedule drawn as three rows. On the left, three inputs: a PSK or zeros, the (EC)DHE shared secret, and 32 zero bytes. Each enters, by HKDF-Extract, one of three secrets drawn in the middle: early, handshake and master. Arrows labelled derived lead from each secret down to the next. On the right, each secret gives its outputs: the early secret a binder key, the client early traffic secret and the early exporter secret; the handshake secret the client and server handshake traffic secrets; the master secret the client and server application traffic secrets, the exporter secret and the resumption master secret. A dashed arrow runs from the resumption master secret around the bottom back to the PSK input, marked as the ticket PSK for the next connection.](figures/key-schedule.svg)

*Figure 1. The full TLS 1.3 key schedule. The resumption secret of one connection becomes the PSK input of the next.*

**Why stages.** The staging gives key separation. Every output comes from a different secret, label or transcript, and HKDF is one-way, so an attacker who learns the handshake keys cannot compute the application keys, and a weakness in one stage need not spread to the others. Each secret also has one clear job, which made the protocol easier to analyse formally, as Cremers and colleagues did with automated tools in 2016.

The program continues the previous chapter's computation from the handshake secret of RFC 8448 to the master secret and the four application values. The transcript hash covers ClientHello through the server's Finished; the program takes it from the RFC.

```python title="key_schedule.py"
# The second half of the TLS 1.3 key schedule: master secret and application
# keys, checked against RFC 8448. For learning only; real systems use a vetted library.
import hashlib
import rfc8448 as rfc
from tls13 import extract, expand_label, derive_secret

empty = hashlib.sha256(b"").digest()
salt = derive_secret(rfc.HANDSHAKE_SECRET, b"derived", empty)
master = extract(salt, bytes(32))           # nothing new to add: 32 zero bytes
th = rfc.AP_TRANSCRIPT_HASH                 # hash of ClientHello .. server Finished
c_ap = derive_secret(master, b"c ap traffic", th)
s_ap = derive_secret(master, b"s ap traffic", th)
keys = {who: (expand_label(sec, b"key", b"", 16), expand_label(sec, b"iv", b"", 12))
        for who, sec in [("client", c_ap), ("server", s_ap)]}

assert master == rfc.MASTER_SECRET
assert (c_ap, s_ap) == (rfc.CLIENT_AP_TRAFFIC, rfc.SERVER_AP_TRAFFIC)
assert keys["client"] == (rfc.CLIENT_AP_KEY, rfc.CLIENT_AP_IV)
assert keys["server"] == (rfc.SERVER_AP_KEY, rfc.SERVER_AP_IV)
print("master secret   ", master.hex()[:16] + "...")
for who, (key, iv) in keys.items():
    print(f"{who} write key {key.hex()}  iv {iv.hex()}")
print("all values match RFC 8448")
```

```text id="key-schedule-out"
master secret    18df06843d13a08b...
client write key 17422dda596ed5d9acd890e3c63f5051  iv 5b78923dee08579033e523d9
server write key 9f02283b6c9c07efc26bb9f2ac92e356  iv cf782b88dd83549aadf1e984
all values match RFC 8448
```

<details><summary>Helper modules: HKDF with TLS labels, AES-128-GCM, and the RFC 8448 values</summary>

```python title="tls13.py"
# Toy TLS 1.3 building blocks, written for learning: HKDF with the TLS 1.3
# labels (RFC 5869, RFC 8446) and AES-128-GCM (FIPS 197, NIST SP 800-38D).
# Real systems use a vetted library.
import hashlib
import hmac


def extract(salt, ikm):                  # HKDF-Extract with SHA-256
    return hmac.new(salt, ikm, hashlib.sha256).digest()


def expand(prk, info, length):           # HKDF-Expand with SHA-256
    t, okm, i = b"", b"", 1
    while len(okm) < length:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        okm, i = okm + t, i + 1
    return okm[:length]


def expand_label(secret, label, context, length):
    full = b"tls13 " + label             # the prefix keeps TLS 1.3 apart
    info = (length.to_bytes(2, "big") + bytes([len(full)]) + full
            + bytes([len(context)]) + context)
    return expand(secret, info, length)


def derive_secret(secret, label, transcript_hash):
    return expand_label(secret, label, transcript_hash, 32)


# ---- AES-128: the S-box is built from inverses in GF(2^8)
def _mul(a, b):                          # multiply in GF(2^8) mod x^8+x^4+x^3+x+1
    r = 0
    while b:
        if b & 1:
            r ^= a
        a = ((a << 1) ^ 0x11B) if a & 0x80 else a << 1
        b >>= 1
    return r


def _sbox(x):
    inv = next((y for y in range(1, 256) if _mul(x, y) == 1), 0)
    s = inv
    for k in range(1, 5):                # affine map: XOR of four rotations
        s ^= ((inv << k) | (inv >> (8 - k))) & 0xFF
    return s ^ 0x63


SBOX = [_sbox(x) for x in range(256)]


def _expand_key(key):                    # 11 round keys of 16 bytes
    w, rcon = [list(key[i:i + 4]) for i in range(0, 16, 4)], 1
    for i in range(4, 44):
        t = list(w[i - 1])
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = _mul(rcon, 2)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def aes128(key, block):                  # encrypt one 16-byte block
    rk = _expand_key(key)
    s = [b ^ k for b, k in zip(block, rk[0])]
    for r in range(1, 11):
        s = [SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]      # ShiftRows
        if r < 10:                                               # MixColumns
            s = sum(([_mul(c[0], 2) ^ _mul(c[1], 3) ^ c[2] ^ c[3],
                      c[0] ^ _mul(c[1], 2) ^ _mul(c[2], 3) ^ c[3],
                      c[0] ^ c[1] ^ _mul(c[2], 2) ^ _mul(c[3], 3),
                      _mul(c[0], 3) ^ c[1] ^ c[2] ^ _mul(c[3], 2)]
                     for c in (s[j:j + 4] for j in range(0, 16, 4))), [])
        s = [b ^ k for b, k in zip(s, rk[r])]
    return bytes(s)


# ---- GCM: counter mode plus GHASH, a polynomial MAC over GF(2^128)
def _gf128(x, y):
    z, R = 0, 0xE1 << 120
    for i in range(127, -1, -1):
        if (y >> i) & 1:
            z ^= x
        x = (x >> 1) ^ R if x & 1 else x >> 1
    return z


def _ghash(h, aad, ct):
    def blocks(b):
        b += bytes(-len(b) % 16)
        return [b[i:i + 16] for i in range(0, len(b), 16)]
    y = 0
    lens = (8 * len(aad)).to_bytes(8, "big") + (8 * len(ct)).to_bytes(8, "big")
    for blk in blocks(aad) + blocks(ct) + [lens]:
        y = _gf128(y ^ int.from_bytes(blk, "big"), h)
    return y.to_bytes(16, "big")


def _ctr(key, nonce, data, start):
    out = bytearray()
    for i in range(0, len(data), 16):
        pad = aes128(key, nonce + (start + i // 16).to_bytes(4, "big"))
        out += bytes(a ^ b for a, b in zip(data[i:i + 16], pad))
    return bytes(out)


def gcm_seal(key, nonce, plaintext, aad):          # ciphertext || 16-byte tag
    h = int.from_bytes(aes128(key, bytes(16)), "big")
    ct = _ctr(key, nonce, plaintext, 2)
    s = _ghash(h, aad, ct)
    tag = bytes(a ^ b for a, b in zip(s, aes128(key, nonce + b"\x00\x00\x00\x01")))
    return ct + tag


def gcm_open(key, nonce, sealed, aad):             # plaintext, or None
    ct, tag = sealed[:-16], sealed[-16:]
    h = int.from_bytes(aes128(key, bytes(16)), "big")
    s = _ghash(h, aad, ct)
    want = bytes(a ^ b for a, b in zip(s, aes128(key, nonce + b"\x00\x00\x00\x01")))
    return _ctr(key, nonce, ct, 2) if hmac.compare_digest(tag, want) else None
```

```python title="rfc8448.py"
# Values from RFC 8448 (example TLS 1.3 traces), sections 3 and 4, as hex.
# Section 3 is a full handshake; section 4 resumes it with 0-RTT data.
h = bytes.fromhex

HANDSHAKE_SECRET = h("1dc826e93606aa6fdc0aadc12f741b01046aa6b99f691ed221a9f0ca043fbeac")
MASTER_SECRET = h("18df06843d13a08bf2a449844c5f8a478001bc4d4c627984d5a41da8d0402919")
AP_TRANSCRIPT_HASH = h("9608102a0f1ccc6db6250b7b7e417b1a000eaada3daae4777a7686c9ff83df13")
CLIENT_AP_TRAFFIC = h("9e40646ce79a7f9dc05af8889bce6552875afa0b06df0087f792ebb7c17504a5")
SERVER_AP_TRAFFIC = h("a11af9f05531f856ad47116b45a950328204b4f44bfb6b3a4b4f1f3fcb631643")
CLIENT_AP_KEY = h("17422dda596ed5d9acd890e3c63f5051")
CLIENT_AP_IV = h("5b78923dee08579033e523d9")
SERVER_AP_KEY = h("9f02283b6c9c07efc26bb9f2ac92e356")
SERVER_AP_IV = h("cf782b88dd83549aadf1e984")
PAYLOAD = h(
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
    "202122232425262728292a2b2c2d2e2f3031"
)
CLIENT_RECORD = h(
    "1703030043a23f7054b62c94d0affafe8228ba55cbefacea42f914aa66bcab3f"
    "2b9819a8a5b46b395bd54a9a20441e2b62974e1f5a6292a2977014bd1e3deae6"
    "3aeebb21694915e4"
)
SERVER_RECORD = h(
    "17030300432e937e11ef4ac740e538ad36005fc4a46932fc3225d05f82aa1b36"
    "e30efaf97d90e6dffc602dcb501a59a8fcc49c4bf2e5f0a21c0047c2abf33254"
    "0dd032e167c2955d"
)
RES_TRANSCRIPT_HASH = h("209145a96ee8e2a122ff810047cc952684658d6049e86429426db87c54ad143d")
RES_MASTER = h("7df235f2031d2a051287d02b0241b0bfdaf86cc856231f2d5aba46c434ec196c")
PSK = h("4ecd0eb6ec3b4d87f5d6028f922ca4c5851a277fd41311c9e62d2c9492e1c4f3")
EARLY_SECRET_PSK = h("9b2188e9b2fc6d64d71dc329900e20bb41915000f678aa839cbb797cb7d8332c")
BINDER_KEY = h("69fe131a3bbad5d63c64eebcc30e395b9d8107726a13d074e389dbc8a4e47256")
BINDER = h("3add4fb2d8fdf822a0ca3cf7678ef5e88dae990141c5924d57bb6fa31b9e5f9d")
CLIENT_EARLY_TRAFFIC = h("3fbbe6a60deb66c30a32795aba0eff7eaa10105586e7be5c09678d63b6caab62")
EARLY_KEY = h("920205a5b7bf2115e6fc5c2942834f54")
EARLY_IV = h("6d475f0993c8e564610db2b9")
EARLY_RECORD = h("1703030017ab1df420e75c457a7cc5d2844f76d5aee4b4edbf049be0")
CH_PREFIX = h(
    "010001fc03031bc3ceb6bbe39cff938355b5a50adb6db21b7a6af649d7b4bc41"
    "9d7876487d95000006130113031302010001cd0000000b000900000673657276"
    "6572ff01000100000a00140012001d0017001800190100010101020103010400"
    "3300260024001d0020e4ffb68ac05f8d96c99da26698346c6be16482badddafe"
    "051a66b4f18d668f0b002a0000002b0003020304000d0020001e040305030603"
    "020308040805080604010501060102010402050206020202002d00020101001c"
    "0002400100150057000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "2900dd00b800b22c035d829359ee5ff7af4ec900000000262a6494dc486d2c8a"
    "34cb33fa90bf1b0070ad3c498883c9367c09a2be785abc55cd226097a3a98211"
    "7283f82a03a143efd3ff5dd36d64e861be7fd61d2827db279cce145077d454a3"
    "664d4e6da4d29ee03725a6a4dafcd0fc67d2aea70529513e3da2677fa5906c5b"
    "3f7d8f92f228bda40dda721470f9fbf297b5aea617646fac5c03272e970727c6"
    "21a79141ef5f7de6505e5bfbc388e93343694093934ae4d357fad6aacb"
)
```

</details>

<Quiz id="q1" />

## Inside a protected record {#record}

TLS 1.3 encrypts every record after the hellos with an AEAD cipher, which encrypts and authenticates in one operation. The sender first builds the **inner plaintext**:

$$
\text{inner} = \text{content} \;\|\; \text{type} \;\|\; \text{zero padding},
$$

where the 1-byte type says what the content really is: 23 for application data, 22 for a handshake message, 21 for an alert. The record that goes on the wire is a 5-byte header followed by the AEAD output:

1. **Header**, sent in the clear: the outer type 23 (0x17, application data), the legacy version 0x0303, and a 2-byte length of what follows.
2. **Encrypted record**: $\mathrm{AEAD}(K, N, \text{inner}, \text{header})$, the ciphertext of the inner plaintext followed by the authentication tag, 16 bytes for AES-GCM.

The header is the associated data: anyone can read it, but changing it breaks the tag.

![A TLS 1.3 record drawn as a row of fields. The first three, in a light box marked clear and authenticated as associated data, are the type byte 17, the version bytes 03 03 and the length 00 75, together 5 bytes. Then a darker box marked encrypted holds 100 bytes of content, the real content type byte 17 and optional zero padding, 101 bytes without padding. Last comes the 16-byte tag. A brace under the whole record reads 5 plus 101 plus 16 equals 122 bytes on the wire.](figures/record.svg)

*Figure 2. A 100-byte application record protected with AES-128-GCM. Only the header travels in the clear.*

**A 100-byte record, counted.** The inner plaintext is the 100 bytes of data plus the type byte, 101 bytes. AES-128-GCM produces 101 bytes of ciphertext and a 16-byte tag, so the length field says 117 (0x0075), and the record occupies $5 + 101 + 16 = 122$ bytes on the wire. The overhead is $5 + 1 + 16 = 22$ bytes per record.

The outer type is always 23, even for a handshake message or an alert, and the real type travels encrypted. An observer therefore cannot pick out a NewSessionTicket, a KeyUpdate or a closing alert by its type; it sees only lengths and timing.

Because one AEAD operation covers both secrecy and integrity, TLS 1.3 has no MAC-then-encrypt ordering to get wrong, the design choice behind the CBC padding attacks on earlier versions that the [next chapter](/tls-in-practice-and-historical-attacks) describes. Three AEAD families appear in the cipher suites: AES-GCM with 128- or 256-bit keys, ChaCha20-Poly1305, and AES-CCM, whose CCM_8 variant has an 8-byte tag. Implementations prefer AES-GCM on processors with AES instructions and ChaCha20-Poly1305 on those without, where it is faster in software and easier to make constant-time, as the [AEAD chapter](/aes-gcm-and-chacha20-poly1305#choosing) explains.

## Sequence numbers and nonces {#nonce}

An AEAD key must never see the same nonce twice. TLS 1.3 rules repetition out by construction, and the same mechanism catches replayed, reordered and deleted records.

Each side keeps a 64-bit **sequence number** for each key it uses to send and to receive. It starts at 0 when the key is installed and goes up by one with every record. It is never sent: both ends count. The per-record nonce is

$$
N = iv \oplus \mathrm{pad}_{12}(seq),
$$

the sequence number written as a big-endian number, padded on the left with zeros to the 12 bytes of the IV, and XORed into the IV that the key schedule produced. Record 0 uses the IV itself, and record 1 flips its last bit.

The program builds the client's first application record of RFC 8448, a 50-byte payload, and the server's record carrying the same payload. The server had already sent a session ticket under its key, so its record has sequence number 1. Both match the RFC byte for byte. The program then tries to open the client's record under two sequence numbers.

```python title="record.py"
# Protect TLS 1.3 application records with AES-128-GCM and compare them
# with RFC 8448. For learning only; real systems use a vetted library.
import rfc8448 as rfc
from tls13 import gcm_seal, gcm_open


def nonce(iv, seq):                      # iv XOR the 64-bit seq, padded to 12 bytes
    return bytes(a ^ b for a, b in zip(iv, seq.to_bytes(12, "big")))


def protect(key, iv, seq, data, ctype=23):
    inner = data + bytes([ctype])        # the real content type goes inside
    header = bytes([23, 3, 3]) + (len(inner) + 16).to_bytes(2, "big")
    return header + gcm_seal(key, nonce(iv, seq), inner, header)


k, iv = rfc.CLIENT_AP_KEY, rfc.CLIENT_AP_IV
rec = protect(k, iv, 0, rfc.PAYLOAD)
assert rec == rfc.CLIENT_RECORD          # the client's first record
assert protect(rfc.SERVER_AP_KEY, rfc.SERVER_AP_IV, 1, rfc.PAYLOAD) == rfc.SERVER_RECORD
print("payload", len(rfc.PAYLOAD), "bytes, record", len(rec), "bytes, header", rec[:5].hex(" "))
for seq in (0, 1):
    print(f"seq {seq}: nonce {nonce(iv, seq).hex()}, record opens:",
          gcm_open(k, nonce(iv, seq), rec[5:], rec[:5]) is not None)
```

```text id="record-out"
payload 50 bytes, record 72 bytes, header 17 03 03 00 43
seq 0: nonce 5b78923dee08579033e523d9, record opens: True
seq 1: nonce 5b78923dee08579033e523d8, record opens: False
```

The 50-byte payload becomes a 72-byte record, again 22 bytes of overhead. The last line is the replay defence. If an attacker resends record 0 when the receiver expects record 1, or deletes a record, or swaps two, the receiver decrypts with a nonce the sender did not use, the tag check fails, and the connection closes with a bad_record_mac alert. Replay protection therefore costs nothing extra.

TLS needs this counter to be reliable: if a sequence number would wrap past $2^{64} - 1$, the sender must switch to a new key or close the connection. Datagram TLS (DTLS) runs over UDP, where packets are lost and reordered, so it carries an explicit sequence number in each record instead.

**When a nonce repeats.** Anything that makes two records use the same key and sequence number, such as a bug that resets the counter, breaks the AEAD. With AES-GCM the two ciphertexts reveal the XOR of the plaintexts, and the attacker can solve for the GHASH key $H$ and forge tags for any message under that key, Joux's "forbidden attack" described in the [AEAD chapter](/aes-gcm-and-chacha20-poly1305#gcm-nonce-reuse). With ChaCha20-Poly1305 the plaintext XOR leaks too, and the one-time Poly1305 key repeats, which also allows forgeries.

> [!DEEPER] Going deeper: why XOR with a secret IV
> The nonce could have been the bare counter 0, 1, 2, and so on. TLS 1.3 masks it with a per-connection IV that comes from the key schedule and is never sent. The specification gives no reason for the choice. The analysis usually cited is by Bellare and Tackmann (CRYPTO 2016), who studied many users at once: if millions of connections all used nonce 0 for a first record whose content is predictable, an attacker could attack all of those keys together, and a secret mask removes the common nonce sequence that such an attack needs. Their bounds for the masked nonce are better than for the bare counter.

<Quiz id="q2" />

<Quiz id="q3" />

## Size limits and padding {#limits}

The plaintext in one record is at most $2^{14} = 16384$ bytes. A larger message is split across several records. One consequence is that a receiver never has to buffer more than about 16 KB before it can check a tag and release the data. A protected record may be at most $2^{14} + 256 = 16640$ bytes long: 16384 bytes of content, 1 byte for the type and at most 255 bytes of expansion, the most any TLS 1.3 AEAD may add. A record above either limit gets a record_overflow alert, and the connection ends. DTLS has a further constraint: each record must fit in one datagram, so its size is limited by the path's maximum transmission unit.

Padding hides lengths. The sender may append any number of zero bytes after the type byte, provided the whole inner plaintext stays within $2^{14} + 1$ bytes. After decrypting, the receiver scans back from the end, skips the zeros, and takes the last non-zero byte as the type; everything before it is content. The type byte is never 0, so the boundary is unambiguous even when the content itself ends with zero bytes. An inner plaintext that is all zeros has no type byte, and the receiver answers with an unexpected_message alert. Padding is optional and rarely used, and TLS does not say how much to pad: that policy is left to implementations and applications.

## KeyUpdate and how long a key may live {#key-update}

AEAD keys have usage limits, and a long connection sends many records. Either side can refresh its sending key at any time by sending a **KeyUpdate** message, encrypted under the current key. From then on it uses the next generation of its traffic secret,

$$
\begin{aligned}
&secret_{n+1} =\\
&\quad \text{HKDF-Expand-Label}\bigl(secret_n,\\
&\qquad \text{"traffic upd"},\ \text{""},\ H_{len}\bigr),
\end{aligned}
$$

with a new key and IV derived from it and the sequence number back at 0. A flag in the message asks the peer to update its own sending key too.

The step is a **ratchet**. Once both sides delete $secret_n$, an attacker who later steals $secret_{n+1}$ cannot run HKDF backwards to recover the old keys, so records sent before the update stay secret. The ratchet does not help in the other direction: whoever holds $secret_n$ can compute every later generation, so recovering from a stolen key needs a fresh Diffie-Hellman exchange, which means a new handshake.

**Usage limits.** The specification gives AES-GCM a limit of $2^{24.5}$ full-size records per key, about 23.7 million, which keeps the attacker's advantage against the authenticated encryption below about $2^{-57}$. For ChaCha20-Poly1305 the 64-bit sequence number would wrap first. Implementations should send a KeyUpdate before the limit; the [AEAD chapter](/aes-gcm-and-chacha20-poly1305#gcm-bounds) derives such bounds.

<details><summary>Full program: padding, the backward scan, KeyUpdate and the limits</summary>

```python title="record_extras.py"
# Record padding and the receiver's backward scan, KeyUpdate, and the size
# and usage limits of a TLS 1.3 record layer. For learning only.
import rfc8448 as rfc
from tls13 import expand_label


def inner(data, ctype, pad):             # TLSInnerPlaintext
    return data + bytes([ctype]) + bytes(pad)


def parse(pt):                           # strip zeros; the last non-zero byte is the type
    end = len(pt.rstrip(b"\x00"))
    if end == 0:
        raise ValueError("unexpected_message alert: no content type")
    return pt[:end - 1], pt[end - 1]


for pad in (0, 10, 250):
    pt = inner(b"OK\x00\x00", 23, pad)   # the data may itself end in zeros
    print(f"padding {pad:3}: inner {len(pt):3} bytes -> {parse(pt)}")

secret = rfc.CLIENT_AP_TRAFFIC
for gen in range(3):                     # KeyUpdate: each secret replaces the last
    print(f"generation {gen}: key {expand_label(secret, b'key', b'', 16).hex()}")
    secret = expand_label(secret, b"traffic upd", b"", 32)

print("max plaintext", 2**14, "bytes, max protected", 2**14 + 256, "bytes")
print(f"AES-GCM records per key: 2^24.5 = {2**24.5:,.0f}")
print(f"64-bit sequence numbers: {2**64:,}")
```

```text id="record-extras-out"
padding   0: inner   5 bytes -> (b'OK\x00\x00', 23)
padding  10: inner  15 bytes -> (b'OK\x00\x00', 23)
padding 250: inner 255 bytes -> (b'OK\x00\x00', 23)
generation 0: key 17422dda596ed5d9acd890e3c63f5051
generation 1: key 3879d82f5f14056e623f2ce5bfc66fce
generation 2: key 215f086ece93c88043a7d492b236c774
max plaintext 16384 bytes, max protected 16640 bytes
AES-GCM records per key: 2^24.5 = 23,726,566
64-bit sequence numbers: 18,446,744,073,709,551,616
```

</details>

Generation 0 is the client application key of RFC 8448; later generations have no published values.

<Quiz id="q4" />

## Five cipher suites {#suites}

In TLS 1.3 a cipher suite names only two things: the AEAD algorithm for the records and the hash used by HKDF and the transcript. The key exchange and the signature algorithm are negotiated separately, in extensions. The specification defines five suites.

| Code | Suite | Tag | Hash | Typical use |
|---|---|---|---|---|
| 0x1301 | TLS_AES_128_GCM_SHA256 | 16 bytes | SHA-256 | the default; mandatory |
| 0x1302 | TLS_AES_256_GCM_SHA384 | 16 bytes | SHA-384 | larger security margin |
| 0x1303 | TLS_CHACHA20_POLY1305_SHA256 | 16 bytes | SHA-256 | processors without AES instructions |
| 0x1304 | TLS_AES_128_CCM_SHA256 | 16 bytes | SHA-256 | constrained devices |
| 0x1305 | TLS_AES_128_CCM_8_SHA256 | 8 bytes | SHA-256 | constrained devices, short tag |

Every implementation must support TLS_AES_128_GCM_SHA256 and should support the AES-256-GCM and ChaCha20-Poly1305 suites. The CCM suites serve constrained devices and are rare on the web. (IANA also lists two integrity-only suites from RFC 9150, which are not recommended for general use.)

TLS 1.2 worked differently. A name such as TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384 fixed the key exchange (ECDHE), the server's signature algorithm (RSA), the cipher and the hash in one code, and every useful combination needed its own entry. The registry grew past 300 suites, among them RC4, 3DES, MD5 and the deliberately weakened 40-bit export ciphers, and a misconfigured server could pick a bad combination. With the parts negotiated separately, TLS 1.3 needs only a handful of suites, and each of them is safe.

**Choosing in practice.** AES-128-GCM is the usual default. AES-256 buys less than it seems to: X25519 and P-256 give about 128-bit security, so against a classical attacker the key exchange, the weakest link, sets the strength of the connection whichever AES key size the records use.

<Quiz id="q5" />

## Key exchange groups and hybrid shares {#groups}

The client lists the groups it accepts in supported_groups and sends shares for its favourites in key_share, as the [handshake chapter](/tls-1-3-handshake#hrr) showed. TLS 1.3 defines X25519 (about 128-bit security), X448 (about 224-bit), the NIST curves secp256r1, secp384r1 and secp521r1, and five finite-field groups, ffdhe2048 to ffdhe8192. Implementations must support secp256r1 and should support X25519.

A new kind of group is now widespread: **hybrid** post-quantum key exchange. X25519MLKEM768 (codepoint 0x11EC) runs an ML-KEM-768 encapsulation and an X25519 exchange in the same two messages and feeds both shared secrets into the key schedule, so the connection stays secret as long as either component is unbroken; the [ML-KEM chapter](/ml-kem-fo-transform-and-hybrids#hybrid) shows how the secrets are combined. The cost is size. The client's share is the ML-KEM encapsulation key followed by its X25519 key, $1184 + 32 = 1216$ bytes, and the server's is the ML-KEM ciphertext followed by its X25519 key, $1088 + 32 = 1120$ bytes. That is 38 and 35 times the 32 bytes of plain X25519.

![A horizontal bar chart of key share sizes in bytes. Plain X25519 shares are 32 bytes for client and server, drawn as thin bars. The X25519MLKEM768 client share is 1216 bytes, a long bar split into an ML-KEM encapsulation key of 1184 bytes followed by 32 bytes of X25519. The server share is 1120 bytes, split into an ML-KEM ciphertext of 1088 bytes and 32 bytes of X25519.](figures/hybrid-shares.svg)

*Figure 3. Key share sizes for plain X25519 and for the hybrid X25519MLKEM768. The ML-KEM part comes first on the wire.*

Chrome 124 (April 2024) turned on a hybrid with the draft Kyber by default under codepoint 0x6399, and Chrome 131 switched to X25519MLKEM768; Google and Cloudflare deployed the hybrid on their servers. The IETF published the general hybrid design as RFC 9954 and the X25519MLKEM768 group itself as RFC 10024 (a Proposed Standard) in 2026.

## Signature schemes and delegated credentials {#signatures}

The signature_algorithms extension lists the schemes the client accepts in CertificateVerify. TLS 1.3 defines RSA-PSS (hashed with any of SHA-256, SHA-384 and SHA-512); ECDSA on each NIST curve with its matching hash (secp256r1 with SHA-256, secp384r1 with SHA-384, secp521r1 with SHA-512); and Ed25519 and Ed448. RSA with PKCS#1 v1.5 padding and DSA are banned in CertificateVerify, but PKCS#1 v1.5 may still appear in signatures on certificates. The handshake signature is made fresh by the server on every connection, so the protocol could insist on the better-analysed PSS padding at once, while certificate signatures are made by certificate authorities and live in deployed chains that take years to replace. The mandatory schemes are rsa_pkcs1_sha256 for certificates, rsa_pss_rsae_sha256 for CertificateVerify and certificates, and ecdsa_secp256r1_sha256.

Separating the signature from the suite gives **agility**. In TLS 1.2 a server that moved from an RSA key to an ECDSA key had to enable different cipher suites, because the suite name contained RSA or ECDSA. In TLS 1.3 the suite stays the same, and the server picks a scheme from the client's list that matches its new key.

**Delegated credentials** (RFC 9345) go one step further. The private key of the server certificate signs a short-lived credential, a fresh public key with a validity of at most 7 days, and the server signs CertificateVerify with the credential's key. The long-term key can then stay in a hardware module while edge servers hold only keys that expire within days. A client that accepts them says so with the delegated_credential extension. Cloudflare and Facebook have deployed them.

## Keeping the protocol extensible {#extensibility}

A protocol that lasts decades must add versions, suites and extensions without breaking old deployments, and without letting attackers force an old version.

**Downgrade.** The Finished messages cover the whole transcript, including the version negotiation, so tampering inside one handshake is detected. They cannot catch a *fallback*: the attacker makes the TLS 1.3 attempt fail, a client that retries offers only TLS 1.2, and that second handshake is genuine and consistent at both ends, so its Finished values match. The [sentinel](/tls-1-3-handshake#finished) closes the gap: a TLS 1.3 server that negotiates TLS 1.2 puts the bytes 44 4F 57 4E 47 52 44 01, ASCII "DOWNGRD" followed by 0x01, in the last 8 bytes of its ServerHello random (0x00 instead of 0x01 for TLS 1.1 or below). In the (EC)DHE key exchanges of TLS 1.2 the server's signature covers that random, and a TLS 1.3 client that sees the sentinel aborts.

**GREASE** (RFC 8701, "Generate Random Extensions And Sustain Extensibility") reserves the values 0x0A0A, 0x1A1A and so on up to 0xFAFA, 16 in all. Clients mix randomly chosen reserved values into their lists of cipher suites, extensions, groups and signature schemes. A correct server ignores values it does not know. A server that rejects them fails at once, while its vendor can still fix it, long before a real new codepoint arrives.

The danger GREASE fights is **ossification**: a feature that is never exercised stops working, because software along the path comes to assume it never changes. TLS 1.3 met it in **middleboxes**, the firewalls and inspection devices that parse TLS traffic they do not terminate. Early drafts that sent a new version number and a new handshake shape broke connections through such boxes: Chrome measured about 3.4% extra failures and Firefox about 1.5%. The final protocol therefore disguises itself. The ClientHello keeps the legacy version 0x0303 and announces TLS 1.3 only in supported_versions; records carry version 0x0303 (0x0301 on the first ClientHello); and in **compatibility mode** the client sends a non-empty legacy session id and both sides send dummy ChangeCipherSpec records, so the handshake looks like a resumed TLS 1.2 session to a box that only reads the old format.

<details><summary>Full program: suites, GREASE values, the sentinel and the hybrid share sizes</summary>

```python title="codepoints.py"
# TLS 1.3 codepoints: the five cipher suites, the GREASE values, the
# downgrade sentinel and the hybrid key share sizes. For learning only.
SUITES = {0x1301: "TLS_AES_128_GCM_SHA256", 0x1302: "TLS_AES_256_GCM_SHA384",
          0x1303: "TLS_CHACHA20_POLY1305_SHA256", 0x1304: "TLS_AES_128_CCM_SHA256",
          0x1305: "TLS_AES_128_CCM_8_SHA256"}
for code, name in SUITES.items():
    aead, _, hash_name = name[4:].rpartition("_")
    print(f"0x{code:04X}  AEAD {aead:22} hash {hash_name}")

grease = [0x0A0A + 0x1010 * i for i in range(16)]       # RFC 8701
assert all(g >> 8 == g & 0xFF and g & 0x0F == 0x0A for g in grease)
print("GREASE:", " ".join(f"{g:04X}" for g in grease))

for tail in ("444F574E47524401", "444F574E47524400"):    # last 8 bytes of ServerHello.random
    b = bytes.fromhex(tail)
    print("sentinel", tail, "=", b[:7].decode(), "+", b[7])

x25519, ek, ct = 32, 1184, 1088                          # bytes; ML-KEM-768 sizes
client, server = ek + x25519, ct + x25519
print(f"X25519MLKEM768 shares: client {client}, server {server} bytes;"
      f" {client / x25519:.0f}x and {server / x25519:.0f}x X25519")
```

```text id="codepoints-out"
0x1301  AEAD AES_128_GCM            hash SHA256
0x1302  AEAD AES_256_GCM            hash SHA384
0x1303  AEAD CHACHA20_POLY1305      hash SHA256
0x1304  AEAD AES_128_CCM            hash SHA256
0x1305  AEAD AES_128_CCM_8          hash SHA256
GREASE: 0A0A 1A1A 2A2A 3A3A 4A4A 5A5A 6A6A 7A7A 8A8A 9A9A AAAA BABA CACA DADA EAEA FAFA
sentinel 444F574E47524401 = DOWNGRD + 1
sentinel 444F574E47524400 = DOWNGRD + 0
X25519MLKEM768 shares: client 1216, server 1120 bytes; 38x and 35x X25519
```

</details>

<Quiz id="q6" />

## Session tickets and resumption {#resumption}

A full handshake costs public-key work: an ephemeral key exchange, a signature, and the client's check of the server certificate chain. A returning client can skip the signature and the chain by reusing a secret from the earlier connection.

Once the handshake is over, the server can issue **NewSessionTicket** messages, one or several, encrypted like any other record. Each carries a lifetime, a random value called ticket_age_add, a ticket nonce, the ticket itself (an opaque label), and optionally an early_data extension saying how many bytes of [0-RTT data](#zero-rtt) the server will accept. Both sides derive the ticket's pre-shared key from the resumption master secret:

$$
\begin{aligned}
rms &= \text{Derive-Secret}(\text{master},\\
&\qquad \text{"res master"}, \text{CH}\ldots\text{client Fin})\\
PSK &= \text{HKDF-Expand-Label}(rms,\\
&\qquad \text{"resumption"}, nonce, H_{len})
\end{aligned}
$$

Different ticket nonces give unrelated PSKs, so one connection can hand out several tickets. That matters because clients should use each ticket only once: a ticket sent twice lets an observer link the two connections. The ticket in RFC 8448 has the nonce 00 00, a lifetime of 30 seconds, and allows 1024 bytes of early data. The lifetime may be at most 604800 seconds, which is $604800 / 86400 = 7$ days.

TLS 1.2 had two resumption mechanisms: session IDs, for which the server stored the session state under an ID, and session tickets (RFC 5077), for which the server encrypted the state under a key of its own and gave the result to the client to hold. TLS 1.3 merges both into PSKs. The ticket can be a database key, or the state itself encrypted under a server-wide **ticket key**.

On the next connection the client puts the ticket in the pre_shared_key extension of its ClientHello, and the PSK becomes the input of the first extract stage. The psk_key_exchange_modes extension says how it is used:

- **psk_ke**: the PSK alone. The schedule gets no fresh Diffie-Hellman input, so the resumed session has no forward secrecy: whoever later learns the PSK can decrypt it.
- **psk_dhe_ke**: the PSK together with a fresh (EC)DHE exchange in the key shares. The handshake secret then depends on new ephemeral keys, so the resumed connection keeps forward secrecy. This is the recommended mode.

**Ticket keys are high-value secrets.** If tickets are encrypted under one server-wide key, an attacker who steals that key can decrypt every recorded ticket, read the PSKs inside, and decrypt every psk_ke session that was resumed with them. For this reason servers keep ticket lifetimes short and rotate ticket keys often; Cloudflare, for example, described in 2015 rotating its ticket keys every hour, with tickets valid for 18 hours.

## The PSK binder {#binder}

A ticket travels in the clear, so anyone on the path can copy it from a ClientHello. The **binder** stops a copied ticket from being useful. It is an HMAC that only the holder of the PSK can compute, placed at the end of the pre_shared_key extension:

1. binder_key = Derive-Secret(early, "res binder", "") for a resumption PSK, or "ext binder" for a PSK provisioned outside TLS. The two labels keep the two kinds of PSK from being confused.
2. finished_key = HKDF-Expand-Label(binder_key, "finished", "", $H_{len}$), as for Finished.
3. binder = HMAC(finished_key, H(truncated ClientHello)), where the truncated ClientHello is everything up to, but not including, the list of binders.

The binder proves that the client knows the PSK, and it binds the PSK to this ClientHello, including the key share and the early data request: an attacker cannot reuse a copied ticket with a key share of its own. The server checks the binder before it accepts the PSK and aborts the handshake if it is wrong.

The program goes from the master secret of the first RFC 8448 connection to the PSK, the second connection's early secret and its binder.

```python title="resumption.py"
# From the first connection's master secret to a resumption PSK and its
# binder, checked against RFC 8448. For learning only; use a vetted library.
import hashlib
import hmac
import rfc8448 as rfc
from tls13 import extract, expand_label, derive_secret

sha = lambda m: hashlib.sha256(m).digest()
res_master = derive_secret(rfc.MASTER_SECRET, b"res master", rfc.RES_TRANSCRIPT_HASH)
psk = expand_label(res_master, b"resumption", b"\x00\x00", 32)   # ticket_nonce 0
psk2 = expand_label(res_master, b"resumption", b"\x00\x01", 32)  # a second ticket
early = extract(bytes(32), psk)          # the next connection starts here
binder_key = derive_secret(early, b"res binder", sha(b""))
finished_key = expand_label(binder_key, b"finished", b"", 32)
binder = hmac.new(finished_key, sha(rfc.CH_PREFIX), hashlib.sha256).digest()

assert (res_master, psk, early) == (rfc.RES_MASTER, rfc.PSK, rfc.EARLY_SECRET_PSK)
assert (binder_key, binder) == (rfc.BINDER_KEY, rfc.BINDER)
print("resumption master", res_master.hex()[:16] + "...")
print("PSK, nonce 00 00 ", psk.hex()[:16] + "...")
print("PSK, nonce 00 01 ", psk2.hex()[:16] + "...")
print("early secret     ", early.hex()[:16] + "...")
print("binder           ", binder.hex()[:16] + "...")
print("ClientHello bytes under the binder:", len(rfc.CH_PREFIX))
print("all values match RFC 8448")
```

```text id="resumption-out"
resumption master 7df235f2031d2a05...
PSK, nonce 00 00  4ecd0eb6ec3b4d87...
PSK, nonce 00 01  87972546ecafeb08...
early secret      9b2188e9b2fc6d64...
binder            3add4fb2d8fdf822...
ClientHello bytes under the binder: 477
all values match RFC 8448
```

The second PSK, for a ticket nonce of 00 01, has no published value; each ticket gets its own key. The binder covers 477 of the ClientHello's 512 bytes; the remaining 35 are the binders list itself, a 2-byte list length, a 1-byte binder length and the 32-byte binder.

<Quiz id="q7" />

## 0-RTT early data {#zero-rtt}

A resumed handshake still costs one round trip before the client can send a request. With a ticket that allows early data, the client can send application data in its very first flight, encrypted under the **client early traffic secret**

$$
\begin{aligned}
&\text{Derive-Secret}(\text{early},\\
&\qquad \text{"c e traffic"}, \text{ClientHello}),
\end{aligned}
$$

which depends only on the PSK and the ClientHello. This is 0-RTT. On a path with a round-trip time of 100 ms, a returning client's request reaches the server 100 ms sooner.

![A message sequence between a client on the left and a server on the right. The client sends ClientHello with key_share, pre_shared_key and early_data, and immediately afterwards application data protected with the early traffic key; a bracket on the left marks these as the 0-RTT data. The server answers with ServerHello carrying key_share and pre_shared_key, then EncryptedExtensions and Finished under handshake keys. The client sends EndOfEarlyData under the early key, then its Finished under its handshake key. Finally application data flows both ways under the application keys.](figures/zero-rtt.svg)

*Figure 4. A resumed handshake with 0-RTT data. EndOfEarlyData marks the switch from the early key to the handshake key.*

The server accepts the early data by echoing the early_data extension in EncryptedExtensions, or ignores it, and then the client resends the data after the handshake. A client whose early data was accepted ends it with an EndOfEarlyData message, still under the early key, after it receives the server's Finished. Its own Finished follows under the handshake key, and from then on both sides use the application keys.

The program derives the early key of RFC 8448's resumed connection, protects the 6-byte request ABCDEF exactly as the RFC does, and then plays a server that receives the same bytes twice.

```python title="zero_rtt.py"
# 0-RTT: the early data key comes from the PSK and the ClientHello alone,
# checked against RFC 8448. For learning only; real systems use a vetted library.
import hashlib
import rfc8448 as rfc
from tls13 import extract, expand_label, derive_secret, gcm_seal, gcm_open


def early_keys(hello):                   # the client, and any server holding the PSK
    early = extract(bytes(32), rfc.PSK)
    c_e = derive_secret(early, b"c e traffic", hashlib.sha256(hello).digest())
    return c_e, expand_label(c_e, b"key", b"", 16), expand_label(c_e, b"iv", b"", 12)


hello = rfc.CH_PREFIX + bytes([0, 33, 32]) + rfc.BINDER   # append the binders list
c_e, key, iv = early_keys(hello)
inner = b"ABCDEF" + bytes([23])
header = bytes([23, 3, 3]) + (len(inner) + 16).to_bytes(2, "big")
record = header + gcm_seal(key, iv, inner, header)        # seq 0: the nonce is the iv
assert (c_e, key, iv) == (rfc.CLIENT_EARLY_TRAFFIC, rfc.EARLY_KEY, rfc.EARLY_IV)
assert record == rfc.EARLY_RECORD
print("ClientHello", len(hello), "bytes, early record", len(record), "bytes")
for attempt in ("first delivery", "replayed copy "):
    _, k, n = early_keys(hello)          # the server derives the same key again
    print(attempt, gcm_open(k, n, record[5:], record[:5]))
```

```text id="zero-rtt-out"
ClientHello 512 bytes, early record 28 bytes
first delivery b'ABCDEF\x17'
replayed copy  b'ABCDEF\x17'
```

The replayed copy opens as well as the original. Two weaknesses follow from the formula for the early key.

1. **No forward secrecy.** The early key comes from the PSK alone, even in psk_dhe_ke mode, because the server's key share arrives too late to protect data sent before it. Whoever later learns the PSK, or the ticket key that protects it, can decrypt recorded early data.
2. **Replay.** The server contributes nothing fresh to the early key. An attacker who copies the ClientHello and its early data can send them again, and the server derives the same key and accepts the same request. The replayed handshake never completes, because the attacker cannot produce the client's Finished, but by then the server may already have acted on the request. Data sent after the handshake is protected by the server's fresh random and key share and by the sequence numbers; early data has none of these.

## Defending 0-RTT against replay {#replay}

TLS cannot make early data replay-proof on its own. The specification offers three server-side techniques:

- **Single-use tickets.** The server deletes each PSK the first time it is used, so a second ClientHello with the same ticket falls back to a full handshake. Across many servers this needs a shared, consistent store.
- **ClientHello recording.** The server records a unique value from each ClientHello, usually its random or its binder, and rejects duplicates. To keep the record bounded it remembers only a recent time window.
- **Freshness checks.** The client reports the ticket's age, disguised by adding ticket_age_add, and the server rejects early data whose ticket age does not fit its expected arrival time, which limits replays to a short window.

Servers should implement one of these. Every server instance must accept a given 0-RTT handshake at most once, which limits the number of replays to the number of server instances. The max_early_data_size field caps how much early data a ticket may carry. None of this is complete across a distributed service. Suppose tickets from zone A are not accepted in zone B. An attacker sends a copy of the client's first flight to both, and blocks zone A's reply. Zone A has already processed the early request; zone B rejects the early data and finishes a full handshake with the client, which then sends the request again. The request has been executed twice, and each server behaved correctly.

The final defence lies in the application. Clients must send in 0-RTT only data that is safe to replay, which in practice means **idempotent** requests, those that have no further effect when repeated: fetching a page with GET is idempotent, a payment sent with POST is not. An application protocol that wants 0-RTT must first define a profile for it. HTTP's profile is RFC 8470: a proxy that forwards early data adds the header Early-Data: 1, and a server that will not risk a replay answers with status 425 (Too Early), asking the client to retry after the handshake.

<Quiz id="q8" />

## A last exercise {#exercise}

A phone resumes a TLS 1.3 connection to a server 100 ms away (round-trip time) over an existing TCP connection. It holds a ticket that allows 1024 bytes of early data. Ignoring processing and transmission time, when does the response to its first request arrive, counted from the moment the phone sends its ClientHello, if the request is (a) a 600-byte GET sent as 0-RTT data that the server accepts, (b) the same GET when the server rejects the early data, and (c) a 1500-byte POST that changes an account?

> [!SOLUTION] Show solution
> 1. Without early data, the ClientHello and the server's flight take one round trip, 100 ms. The request then leaves with the client's Finished and its response takes a second round trip, so the response arrives at $2 \times 100 = 200$ ms.
> 2. (a) The 600-byte GET fits within the 1024-byte limit and travels with the ClientHello. The server answers it straight after its own flight, so the response arrives after one round trip, at 100 ms.
> 3. (b) The server ignores the early data. The client learns this from the EncryptedExtensions after 100 ms and resends the GET after the handshake, so the response arrives at 200 ms, the same as without 0-RTT.
> 4. (c) The POST is not idempotent, so it must not go in 0-RTT at all, whatever its size (at 1500 bytes it would also exceed the 1024-byte limit). It is sent after the handshake, and the response arrives at 200 ms.
> 5. 0-RTT therefore saves 100 ms only for the safe request the server accepts. The next chapter turns from the protocol to [TLS in practice](/tls-in-practice-and-historical-attacks) and to the attacks that shaped it.

## Sources {#sources}

- E. Rescorla, RFC 8446, the specification of TLS 1.3, August 2018, and its successor RFC 9846, July 2026.
- M. Thomson, RFC 8448, "Example Handshake Traces for TLS 1.3", January 2019.
- H. Krawczyk and P. Eronen, RFC 5869, "HMAC-based Extract-and-Expand Key Derivation Function (HKDF)", May 2010.
- M. Bellare and B. Tackmann, "The Multi-User Security of Authenticated Encryption: AES-GCM in TLS 1.3", CRYPTO 2016.
- C. Cremers, M. Horvat, S. Scott and T. van der Merwe, "Automated Analysis and Verification of TLS 1.3: 0-RTT, Resumption and Delayed Authentication", IEEE S&P 2016.
- E. Rescorla, H. Tschofenig and N. Modadugu, RFC 9147, the specification of DTLS 1.3, April 2022.
- D. Benjamin, RFC 8701, "Applying Generate Random Extensions And Sustain Extensibility (GREASE) to TLS Extensibility", January 2020.
- R. Barnes, S. Iyengar, N. Sullivan and E. Rescorla, RFC 9345, "Delegated Credentials for TLS and DTLS", July 2023.
- D. Stebila, S. Fluhrer and S. Gueron, RFC 9954, "Hybrid Key Exchange in TLS 1.3", 2026; K. Kwiatkowski, P. Kampanakis, B. E. Westerbaan and D. Stebila, RFC 10024, "Post-Quantum Traditional (PQ/T) Hybrid Key Agreement Mechanisms for TLS 1.3", August 2026.
- M. Thomson, M. Nottingham and W. Tarreau, RFC 8470, "Using Early Data in HTTP", September 2018.
