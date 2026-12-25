---
title: "The TLS 1.3 Handshake"
slug: "tls-1-3-handshake"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a secure channel must withstand on a hostile network, how TLS grew from SSL into the much simpler TLS 1.3, and the TLS 1.3 handshake message by message: the two hellos, ephemeral X25519, the key schedule, CertificateVerify and Finished, checked against the example handshake of RFC 8448."
tags: [cryptography, tls, tls-1-3, handshake, x25519, hkdf, forward-secrecy, certificateverify, finished, mtls]
series: "cryptography"
series_order: 46
teaches: [crypto-dolev-yao-network-attacker, crypto-secure-channel, crypto-tls-placement-and-metadata, crypto-tls-version-history, crypto-tls13-removed-features, crypto-tls13-handshake, crypto-tls13-client-hello, crypto-hello-retry-request, crypto-tls13-key-schedule-handshake, crypto-tls13-certificate-verify, crypto-tls-certificate-compression, crypto-tls13-finished, crypto-tls-downgrade-protection, crypto-mutual-tls]
mentions: [crypto-man-in-the-middle, crypto-forward-secrecy, crypto-x25519, crypto-hkdf, crypto-hmac, crypto-aead, crypto-x509-certificate, crypto-rsa-pss, crypto-ecdsa, crypto-ed25519, crypto-sni, crypto-encrypted-client-hello, crypto-zero-rtt, crypto-ml-kem]
prerequisites: [man-in-the-middle-kems-and-forward-secrecy, diffie-hellman-and-ecdh, macs-and-hmac, certificates-and-pki, aes-gcm-and-chacha20-poly1305]
merged_from: []
---

Almost every connection a browser, a phone app or a cloud service opens today starts with the same few kilobytes: a TLS handshake. In one round trip, two machines that have never met agree on fresh keys, the client checks that the server is who it claims to be, and both sides confirm that nobody altered what they said. This chapter first sets out what such a channel has to withstand and how TLS reached its current form, then follows the TLS 1.3 handshake message by message, with programs that reproduce the published example handshake of RFC 8448 byte for byte.

**Prerequisites:** [the man-in-the-middle attack and forward secrecy](/man-in-the-middle-kems-and-forward-secrecy), [X25519](/diffie-hellman-and-ecdh#x25519), [HMAC and HKDF](/macs-and-hmac#hkdf), [TLS certificate chains](/certificates-and-pki#chains) and [AEAD ciphers](/aes-gcm-and-chacha20-poly1305).

## The network attacker {#attacker}

Cryptographers design protocols against the strongest attacker they can describe, because a protocol that survives that attacker survives every weaker one. For network protocols the standard model comes from Danny Dolev and Andrew Yao, who published it in 1983.

> [!DEFINITION] Dolev-Yao adversary
> The attacker controls every message on the network. It can read any message, forge new ones, change messages in transit, replay old ones, reorder them and delete them. It cannot break the cryptographic primitives: it cannot invert a hash, forge a signature without the key or solve a discrete logarithm.

Each of the powers defeats some naive protocol.

1. **Eavesdrop.** Read every byte, in both directions.
2. **Inject.** Send messages of its own, with any source address it likes.
3. **Modify.** Change a message in flight, for example a version number or an amount.
4. **Replay.** Send an old message again, perhaps on a different connection.
5. **Drop or reorder.** Delete messages or deliver them out of order.
6. **Impersonate.** Pose as the server to the client and as the client to the server at the same time, which is a **man in the middle** (MITM), as in [the earlier chapter](/man-in-the-middle-kems-and-forward-secrecy#mitm).

![The client on the left and the server on the right. Every arrow between them passes through a box in the middle labelled "network attacker", so there is no direct line between the two ends. Under the box six powers are listed: read, inject, modify, replay, drop or reorder, impersonate. A note says the attacker cannot break the primitives.](figures/network-attacker.svg)

*Figure 1. In the Dolev-Yao model every message passes through the attacker.*

The model describes real networks. The person at the next table in a café may run the open Wi-Fi access point everyone joined, and a home router with old firmware can be taken over to redirect traffic. On the internet's backbone, a network can announce routes for address blocks it does not own (a BGP hijack) and draw other people's traffic through itself. Governments tap the cables and exchange points where traffic concentrates. In each case someone other than the two endpoints holds the wire.

## Where TLS sits and what it leaves visible {#placement}

TLS runs on top of TCP and below the application. An application such as a web browser hands bytes to TLS, TLS encrypts and authenticates them into records, and TCP carries the records. HTTPS is HTTP over TLS over TCP, and mail protocols such as SMTP and IMAP use TLS the same way.

That placement decides what TLS can hide. Everything TLS produces travels inside TCP segments and IP packets, whose headers must stay readable for routers to deliver them. An observer therefore still sees:

- the IP addresses and ports of both ends;
- the size and timing of every packet;
- the server name, because the ClientHello, the first message of the handshake, carries it in clear in the **server name indication** (SNI) extension.

The server name deserves a remark. Many websites can share one IP address, so the address alone often does not say which site a user visits, but SNI does. The extension called Encrypted Client Hello (ECH), standardised in RFC 9849, encrypts the sensitive parts of the ClientHello under a key that the server publishes in the DNS.

Sizes leak more than people expect. Suppose a news site has one page of 41,000 bytes and another of 230,000 bytes, and an observer has fetched both. A connection that downloads about 230,000 bytes of encrypted records is very likely the second page, and researchers have identified pages this way across whole sites. TLS 1.3 allows a sender to pad its records, but few applications use it.

![A stack of four layers: the application (HTTP, SMTP, IMAP) on top, then TLS, then TCP, then IP. On the right of the stack, a column lists what an observer on the network still sees: IP addresses at the IP layer, ports at the TCP layer, sizes and timing of packets across all layers, and the server name from SNI in the ClientHello at the TLS layer. On the left, a column lists what TLS hides: the URL path, headers, cookies and the page content.](figures/tls-stack.svg)

*Figure 2. TLS protects the application's bytes; the layers below it stay readable.*

<Quiz id="q1" />

## What a secure channel promises {#goals}

> [!DEFINITION] Secure channel
> A channel between two parties that provides **confidentiality** (an observer learns nothing about the data except roughly its length and timing), **integrity** (any change, deletion, insertion or reordering is detected) and **authentication** (each party knows who is at the other end, or at least the client knows the server).

TLS reaches these goals with three tools, one for each job.

| Goal | Tool in TLS 1.3 |
|---|---|
| Fresh shared keys, forward secrecy | ephemeral authenticated key exchange, usually X25519 |
| Confidentiality and integrity of data | an AEAD cipher such as AES-GCM or ChaCha20-Poly1305 |
| Authentication | signatures, with the server's key vouched for by a TLS certificate chain |

Server authentication is the normal case. Client authentication is optional, and most websites authenticate their users later with passwords or other factors inside the protected channel.

**Forward secrecy** means that if the server's long-term signing key leaks next year, the attacker still cannot decrypt the traffic it recorded today, because the keys that protected that traffic were derived from ephemeral secrets that no longer exist. TLS 1.3 makes it mandatory for every full handshake. The [earlier chapter](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy) gives the argument in general.

TLS also has a list of things it does not try to do, and confusing them with its goals is a common mistake.

- **Anonymity.** The two endpoints know each other's IP addresses, and so does the network.
- **Traffic analysis.** Sizes and timing leak, as the previous section showed.
- **Endpoint security.** Data is protected while it travels. Once it arrives it sits in plaintext in the server's memory and database, and a compromised server leaks it regardless of the cipher.
- **Availability.** An attacker who can drop packets can always stop the connection. TLS detects the attack and aborts, which keeps the data safe but does not keep the service up.

## From SSL to TLS 1.3 {#history}

TLS began as Netscape's Secure Sockets Layer (SSL), and each later version repaired the weaknesses found in the one before.

| Version | Year | Specification | Notes |
|---|---|---|---|
| SSL 1.0 | 1994 | Netscape | never publicly released |
| SSL 2.0 | 1995 | Netscape | serious design flaws; prohibited by RFC 6176 in 2011 |
| SSL 3.0 | 1996 | Netscape | a full redesign; deprecated by RFC 7568 in 2015, after the POODLE attack |
| TLS 1.0 | 1999 | RFC 2246 | a small revision of SSL 3.0 under a new name |
| TLS 1.1 | 2006 | RFC 4346 | explicit initialisation vectors for CBC, fixing predictable IVs |
| TLS 1.2 | 2008 | RFC 5246 | SHA-256 in the pseudorandom function, and AEAD cipher suites |
| TLS 1.3 | 2018 | RFC 8446 | a clean-slate redesign that removed legacy cryptography |

RFC 8996 deprecated TLS 1.0 and TLS 1.1 in 2021. In July 2026 RFC 9846 replaced RFC 8446 as the specification of TLS 1.3. It keeps the version number and stays compatible with RFC 8446, so implementations of either interoperate, and the chapter cites RFC 8446 for details that both documents share.

The number of cipher suites shows how the protocol swelled and then shrank. SSL 2.0 had 7 cipher kinds. By the time of TLS 1.2, more than 300 suites had been registered, each fixing a key exchange, an authentication method, a cipher and a MAC. TLS 1.3 defines 5, and a suite there names only the AEAD cipher and the hash, because key exchange and signatures are negotiated separately.

## What TLS 1.3 removed, and why {#removed}

The working group designed TLS 1.3 between 2014 and 2018, through the drafts numbered 0 to 28, and treated deletion as a design goal. Gone are:

- **RSA key transport**, in which the client encrypts the connection's secret to the server's long-term RSA key;
- **static Diffie-Hellman**, in which the server's DH share is fixed in its server certificate;
- **CBC-mode and RC4 cipher suites**, and every other cipher that is not an AEAD;
- **compression** at the TLS layer;
- **renegotiation**, which let a connection run a second handshake in the middle.

Each of these had been at the centre of practical attacks. Compressing secret cookies together with attacker-chosen text let the CRIME attack recover the cookies from the compressed lengths. Error behaviour during RSA decryption gave Bleichenbacher's [padding oracle](/attacks-on-textbook-rsa-and-oaep#bleichenbacher), which kept returning in new variants for two decades. CBC padding checks led to padding-oracle and timing attacks, and renegotiation let an attacker splice its own request in front of a victim's. Several of these attacks needed two features at once, which is a strong argument for having fewer features. A later chapter of this series goes through them in detail.

Two deletions were argued over. Some enterprises, banks prominent among them, monitored their own traffic passively by giving a monitoring box the server's RSA private key, which works only with RSA key transport or static DH. Restoring that ability would have meant giving up forward secrecy, and the working group kept forward secrecy. The other debate went the opposite way: 0-RTT data, which a returning client sends before the handshake completes, can be replayed by an attacker, and it was kept for its speed with warnings that the application must handle replays. The [next chapter](/tls-1-3-records-suites-and-resumption) covers it.

TLS 1.3 was also analysed with formal tools while it was being designed, rather than years afterwards: symbolic models in Tamarin and ProVerif, and computational proofs in CryptoVerif, found problems in drafts and fed fixes back into the standard.

| | TLS 1.2 | TLS 1.3 |
|---|---|---|
| Round trips, full handshake | 2 | 1 (0 when resuming with a pre-shared key) |
| Key exchange | RSA transport, static DH, DHE, ECDHE | ephemeral DH or ECDH only |
| Bulk ciphers | CBC, RC4, AEAD | AEAD only |
| Compression and renegotiation | yes | removed |
| Cipher suites | more than 300 registered | 5 |
| Handshake encryption | none | everything after ServerHello |
| Server certificate | sent in clear | encrypted |
| Forward secrecy | optional | always, except resumption with a pre-shared key alone |
| Formal analysis | after publication | during the design |

The two round trips of TLS 1.2 are for a full handshake; its session resumption and an optimisation called False Start also reach one. The forward-secrecy row is the largest security gain.

<Quiz id="q2" />

## The handshake at a glance {#one-rtt}

The handshake has two phases. In the **key exchange** phase the client and the server each send a hello in plaintext, carrying an ephemeral public key. As soon as the server has the client's key share it can compute the shared secret, and from that point on everything is encrypted. In the **authentication** phase the server proves its identity with a server certificate and a signature, and both sides confirm the whole conversation with a MAC.

| Step | Sender | Message | Protection |
|---|---|---|---|
| 1 | client | ClientHello, with a key share | plaintext |
| 2 | server | ServerHello, with a key share | plaintext |
| 3 | server | EncryptedExtensions | handshake keys |
| 4 | server | Certificate (the server certificate chain) | handshake keys |
| 5 | server | CertificateVerify | handshake keys |
| 6 | server | Finished | handshake keys |
| 7 | client | Finished | handshake keys |
| 8 | both | application data | application keys |

After step 2 both sides derive the handshake keys. The server sends steps 2 to 6 together as one flight, so the client receives everything it needs one round trip after it sent the ClientHello. It checks the server certificate chain, the signature and the server's Finished, sends its own Finished and can send its first request right behind it.

![A swimlane diagram with the client on the left and the server on the right. The client sends ClientHello with key_share; the server answers ServerHello with key_share. Both derive handshake keys, and a dashed line marks the start of encryption under handshake keys. The server then sends EncryptedExtensions, Certificate with the server certificate chain, CertificateVerify and Finished. The client checks the chain, the signature and Finished, and sends its own Finished. A second dashed line marks application keys, and application data flows both ways. A bracket on the left spans from ClientHello to the server's Finished and is labelled 1 RTT.](figures/handshake.svg)

*Figure 3. The TLS 1.3 full handshake. The client can send data after one round trip.*

With friendly numbers: on a path with a round-trip time of 100 ms, a TLS 1.2 client waits 200 ms after the TCP handshake before it can send its request, and a TLS 1.3 client waits 100 ms. Adding the TCP handshake, which costs one more round trip in both cases, the totals are 300 ms and 200 ms.

> [!DEEPER] Going deeper
> The server does not have to wait for the client's Finished. Right after its own Finished it already holds the application keys and may send data, which the specification calls 0.5-RTT data. That data goes to a client the server has not yet authenticated, which is harmless for a public web page and wrong for anything personalised to a client certificate that has not been checked yet.

## The two hellos {#hellos}

The **ClientHello** carries a 32-byte random value, a list of cipher suites in order of preference (such as TLS_AES_128_GCM_SHA256), and a list of extensions. The extensions do most of the negotiation:

- **supported_versions** lists the versions the client speaks. The old version field in the header is frozen at 0x0303, the code for TLS 1.2, and a TLS 1.3 server looks only at this extension.
- **server_name** (SNI, RFC 6066) names the site, so that one server can host many sites.
- **supported_groups** lists the key-exchange groups the client accepts, such as X25519 and P-256.
- **key_share** carries the client's ephemeral public keys for one or more of those groups.
- **signature_algorithms** lists the signature schemes the client accepts in CertificateVerify.
- **psk_key_exchange_modes** says whether a resumed connection may use the pre-shared key alone (psk_ke) or must combine it with a fresh (EC)DH exchange (psk_dhe_ke).
- **early_data** announces that 0-RTT data follows, on resumed connections only.

The program walks through the ClientHello of RFC 8448, the document of example TLS 1.3 handshakes, and prints each extension's size and first bytes. It imports the published values and the helper functions from the modules in the box at the end of this section.

```python title="client_hello.py"
# Walk through the extensions of the ClientHello in RFC 8448's example handshake.
from rfc8448 import CLIENT_HELLO as ch

NAMES = {0x0000: "server_name", 0x000a: "supported_groups", 0x000d: "signature_algorithms",
         0x001c: "record_size_limit", 0x0023: "session_ticket", 0x002b: "supported_versions",
         0x002d: "psk_key_exchange_modes", 0x0033: "key_share", 0xff01: "renegotiation_info"}


def u16(i):
    return int.from_bytes(ch[i:i + 2], "big")


assert ch[0] == 1 and int.from_bytes(ch[1:4], "big") == len(ch) - 4
print("legacy_version", ch[4:6].hex(), "| random", len(ch[6:38]), "bytes")
i = 39 + ch[38]                                   # skip the legacy session id
print("cipher suites ", ch[i + 2:i + 2 + u16(i)].hex(" ", 2))
i += 2 + u16(i)
i += 1 + ch[i]                                    # skip legacy compression methods
end, i = i + 2 + u16(i), i + 2
while i < end:
    kind, size = u16(i), u16(i + 2)
    body = ch[i + 4:i + 4 + size]
    print(f"{NAMES[kind]:23}{size:3} bytes  {body[:6].hex(' ')}".rstrip())
    i += 4 + size
```

```text id="client-hello-out"
legacy_version 0303 | random 32 bytes
cipher suites  1301 1303 1302
server_name             11 bytes  00 09 00 00 06 73
renegotiation_info       1 bytes  00
supported_groups        20 bytes  00 12 00 1d 00 17
session_ticket           0 bytes
key_share               38 bytes  00 24 00 1d 00 20
supported_versions       3 bytes  02 03 04
signature_algorithms    32 bytes  00 1e 04 03 05 03
psk_key_exchange_modes   2 bytes  01 01
record_size_limit        2 bytes  40 01
```

The bytes read like this. The client offers three suites: 0x1301 is TLS_AES_128_GCM_SHA256, 0x1303 is TLS_CHACHA20_POLY1305_SHA256 and 0x1302 is TLS_AES_256_GCM_SHA384. The server name is the six letters of "server" (0x73 is "s"). The group list starts with 0x001d, which is X25519, followed by 0x0017, which is P-256. The key share holds one entry, for group 0x001d, with a key of 0x20 = 32 bytes. supported_versions offers only 0x0304, TLS 1.3, and psk_key_exchange_modes allows only psk_dhe_ke.

The **ServerHello** answers with its own 32-byte random value, the one cipher suite it chose, its key share for one group the client offered a share for, and supported_versions set to 0x0304 (TLS 1.3). In RFC 8448 the server picks TLS_AES_128_GCM_SHA256 and X25519.

> [!DEEPER] Going deeper
> The frozen 0x0303 is a scar from deployment. Early TLS 1.3 tests showed that many servers and middleboxes broke the connection when they saw a version number they did not know, so the real version moved into an extension that old software ignores. For the same reason a TLS 1.3 ClientHello still carries the empty legacy compression list and, in most clients, a legacy session id, and a TLS 1.3 connection can be made to look like a resumed TLS 1.2 session to boxes that inspect it.

<details><summary>Full program: the helper module and the RFC 8448 values</summary>

```python title="tls13.py"
# Toy TLS 1.3 building blocks, written for learning: X25519 (RFC 7748) and
# HKDF with the TLS 1.3 labels (RFC 5869, RFC 8446). Real systems use a vetted library.
import hashlib
import hmac

P = 2**255 - 19


def x25519(scalar, u_bytes):           # Montgomery ladder; returns the u-coordinate
    k = bytearray(scalar)
    k[0] &= 248                         # clamp: a multiple of 8 ...
    k[31] = (k[31] & 127) | 64          # ... with bit 254 set and bit 255 clear
    k = int.from_bytes(k, "little")
    x1 = int.from_bytes(u_bytes, "little") & ((1 << 255) - 1)
    x2, z2, x3, z3 = 1, 0, x1, 1
    for t in reversed(range(255)):
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a, b * b, d * a, c * b
        e = aa - bb
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + 121665 * e) % P
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def extract(salt, ikm):                 # HKDF-Extract with SHA-256
    return hmac.new(salt, ikm, hashlib.sha256).digest()


def expand(prk, info, length):          # HKDF-Expand with SHA-256
    t, okm, i = b"", b"", 1
    while len(okm) < length:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        okm, i = okm + t, i + 1
    return okm[:length]


def expand_label(secret, label, context, length):
    full = b"tls13 " + label
    info = (length.to_bytes(2, "big") + bytes([len(full)]) + full
            + bytes([len(context)]) + context)
    return expand(secret, info, length)


def derive_secret(secret, label, messages):
    return expand_label(secret, label, hashlib.sha256(messages).digest(), 32)
```

```python title="rfc8448.py"
# Values from RFC 8448, section 3 ("Simple 1-RTT Handshake"), an example
# TLS 1.3 handshake with X25519 and TLS_AES_128_GCM_SHA256.
h = bytes.fromhex

CLIENT_PRIVATE = h("49af42ba7f7994852d713ef2784bcbcaa7911de26adc5642cb634540e7ea5005")
CLIENT_PUBLIC = h("99381de560e4bd43d23d8e435a7dbafeb3c06e51c13cae4d5413691e529aaf2c")
SERVER_PRIVATE = h("b1580eeadf6dd589b8ef4f2d5652578cc810e9980191ec8d058308cea216a21e")
SERVER_PUBLIC = h("c9828876112095fe66762bdbf7c672e156d6cc253b833df1dd69b1b04e751f0f")
SHARED = h("8bd4054fb55b9d63fdfbacf9f04b9f0d35e6d63f537563efd46272900f89492d")

CLIENT_HELLO = h(
    "010000c00303cb34ecb1e78163ba1c38c6dacb196a6dffa21a8d9912ec18a2ef6283024dece7"
    "000006130113031302010000910000000b0009000006736572766572ff01000100000a001400"
    "12001d0017001800190100010101020103010400230000003300260024001d002099381de560"
    "e4bd43d23d8e435a7dbafeb3c06e51c13cae4d5413691e529aaf2c002b0003020304000d0020"
    "001e040305030603020308040805080604010501060102010402050206020202002d00020101"
    "001c00024001")

SERVER_HELLO = h(
    "020000560303a6af06a4121860dc5e6e60249cd34c95930c8ac5cb1434dac155772ed3e26928"
    "00130100002e00330024001d0020c9828876112095fe66762bdbf7c672e156d6cc253b833df1"
    "dd69b1b04e751f0f002b00020304")

EARLY_SECRET = h("33ad0a1c607ec03b09e6cd9893680ce210adf300aa1f2660e1b22e10f170f92a")
DERIVED = h("6f2615a108c702c5678f54fc9dbab69716c076189c48250cebeac3576c3611ba")
HANDSHAKE_SECRET = h("1dc826e93606aa6fdc0aadc12f741b01046aa6b99f691ed221a9f0ca043fbeac")
CLIENT_HS_TRAFFIC = h("b3eddb126e067f35a780b3abf45e2d8f3b1a950738f52e9600746a0e27a55a21")
SERVER_HS_TRAFFIC = h("b67b7d690cc16c4e75e54213cb2d37b4e9c912bcded9105d42befd59d391ad38")
SERVER_HS_KEY = h("3fce516009c21727d0f2e4e86ee403bc")
SERVER_HS_IV = h("5d313eb2671276ee13000b30")
SERVER_FINISHED_KEY = h("008d3b66f816ea559f96b537e885c31fc068bf492c652f01f288a1d8cdc19fc8")
CLIENT_FINISHED_KEY = h("b80ad01015fb2f0bd65ff7d4da5d6bf83f84821d1f87fdc7d3c75b5a7b42d9c4")
```

</details>

## Guessing the key share, and HelloRetryRequest {#hrr}

In TLS 1.2 the client first listed what it supported and the server chose. Only then did the server send its Diffie-Hellman share and the client its own, so key exchange alone took a round trip after the hellos. A TLS 1.3 client guesses. It sends a key share for the group it thinks the server most likely accepts, sometimes for two groups, and a server that accepts one of them can compute the shared secret as soon as the ClientHello arrives.

When the guess is wrong, the server replies with a **HelloRetryRequest** (HRR) instead of a ServerHello. It names one group from the client's supported_groups list that the server accepts, and the client sends a second ClientHello with a share for that group. The handshake then continues as usual:

$$
\begin{aligned}
&\text{ClientHello}_1 \to \text{HRR} \\
&\to \text{ClientHello}_2 \to \text{ServerHello}, \dots
\end{aligned}
$$

The retry costs one extra round trip, so a handshake that needs it takes two, the same as TLS 1.2. On the 100 ms path of the previous section that is 100 ms more before the first request.

Guessing matters more now because of post-quantum key exchange. An X25519 key share is 32 bytes. The hybrid group X25519MLKEM768, standardised in RFC 10024, sends an ML-KEM-768 encapsulation key of 1184 bytes together with an X25519 share, 1216 bytes in all. A client cannot afford to send several shares of that size in every ClientHello, so it sends fewer guesses, and more servers answer with HRR. The quantum-computing series explains [the hybrid groups](/ml-kem-fo-transform-and-hybrids#hybrid) themselves.

> [!DEEPER] Going deeper
> HRR has two details that matter for implementers. The server can put a cookie extension into the HRR, which the client must echo in its second ClientHello; a stateless server uses it to remember the first exchange. And the transcript hash does not include the first ClientHello itself: the server replaces it by a special handshake message that contains only the hash of ClientHello₁, so a stateless server can rebuild the transcript from the cookie.

<Quiz id="q3" />

## Ephemeral X25519 and forward secrecy {#ecdhe}

TLS 1.3 negotiates ephemeral Diffie-Hellman, in practice almost always X25519, with P-256 and a few other groups as alternatives. The client picks a fresh random 32-byte scalar $a$ and sends $A = a \cdot G$; the server picks $b$ and sends $B = b \cdot G$. Both compute

$$
a \cdot B \;=\; b \cdot A \;=\; ab \cdot G,
$$

and the X25519 output is the 32-byte $u$-coordinate of that point on the Montgomery curve, which some sources loosely call an $x$-coordinate. The program in the box computes the RFC 8448 key shares from the published private scalars and gets the published shared secret on both sides.

<details><summary>Full program: the X25519 shared secret of RFC 8448</summary>

```python title="shared_secret.py"
# X25519 with the ephemeral keys of RFC 8448: both sides reach the same 32 bytes.
import secrets
import rfc8448 as rfc
from tls13 import x25519

BASE = bytes([9]) + bytes(31)                   # the base point has u = 9
a, b = rfc.CLIENT_PRIVATE, rfc.SERVER_PRIVATE
A, B = x25519(a, BASE), x25519(b, BASE)         # the two key_share values
assert A == rfc.CLIENT_PUBLIC and B == rfc.SERVER_PUBLIC
client_side, server_side = x25519(a, B), x25519(b, A)
assert client_side == server_side == rfc.SHARED
print("A =", A.hex()[:16] + "...", len(A), "bytes")
print("B =", B.hex()[:16] + "...", len(B), "bytes")
print("shared secret", client_side.hex()[:16] + "...  equal on both sides:",
      client_side == server_side)

# the next connection: fresh scalars, an unrelated shared secret
a2, b2 = secrets.token_bytes(32), secrets.token_bytes(32)
fresh = x25519(a2, x25519(b2, BASE))
print("next connection gets a different secret:", fresh != client_side)
```

```text id="shared-secret-out"
A = 99381de560e4bd43... 32 bytes
B = c9828876112095fe... 32 bytes
shared secret 8bd4054fb55b9d63...  equal on both sides: True
next connection gets a different secret: True
```

</details>

Each side deletes its scalar as soon as the keys are derived. The server's long-term key only signs; it never encrypts or derives anything. An attacker who records the connection and steals the signing key a year later holds a key that can impersonate the server in future handshakes, but the secrets $a$ and $b$ of the recorded one are gone, and without one of them $ab \cdot G$ is a discrete-logarithm problem.

Contrast this with the RSA key transport of TLS 1.2, where the client chose a 48-byte pre-master secret, encrypted it under the server's long-term RSA public key and sent it. The server's private key was enough to recover the pre-master secret, and from it every key of the connection. One leaked key therefore opened every connection the attacker had ever recorded with that server, which is why TLS 1.3 removed the mode.

## From the shared secret to handshake keys {#key-schedule}

A Diffie-Hellman output is not a key. TLS 1.3 turns it into keys with HKDF, whose extract step concentrates the entropy of an input into a pseudorandom key and whose expand step derives labelled outputs from it, as in [the chapter on HMAC](/macs-and-hmac#hkdf). TLS adds two wrappers.

> [!DEFINITION] Expand-Label and Derive-Secret
> $\text{HKDF-Expand-Label}(S, \ell, c, n)$ is HKDF-Expand of the secret $S$ with an info string that encodes the output length $n$, the label "tls13 " followed by $\ell$, and the context $c$. $\text{Derive-Secret}(S, \ell, M) = \text{HKDF-Expand-Label}(S, \ell, H(M), H_{len})$, where $H(M)$ is the **transcript hash** of the handshake messages $M$ so far and $H_{len}$ is the hash length, 32 bytes for SHA-256.

Without a pre-shared key, the schedule up to the handshake keys runs:

1. **Early secret** = HKDF-Extract with a salt of zeros and an input of 32 zero bytes. With no pre-shared key it is the same constant in every handshake.
2. **Derived** = Derive-Secret(early secret, "derived", empty transcript).
3. **Handshake secret** = HKDF-Extract with the derived value as the salt and the X25519 shared secret as the input.
4. **Client and server handshake traffic secrets** = Derive-Secret(handshake secret, "c hs traffic" or "s hs traffic", ClientHello ‖ ServerHello).
5. From each traffic secret, Expand-Label with the label "key" gives a 16-byte AES-128-GCM key, the label "iv" gives a 12-byte nonce base and the label "finished" gives a 32-byte finished key.

Later, a second "derived" step and one more extract, with 32 zero bytes as input, turn the handshake secret into the **master secret**, from which the application traffic secrets are derived over the transcript up to the server's Finished. The [next chapter](/tls-1-3-records-suites-and-resumption) follows that part, and the pre-shared-key branch, into the record layer.

![The key schedule drawn top to bottom. A zero input enters HKDF-Extract and gives the early secret. Derive-Secret with the label derived gives a salt for the next extract. The X25519 shared secret enters HKDF-Extract and gives the handshake secret. Two arrows labelled c hs traffic and s hs traffic, each with the hash of ClientHello and ServerHello, give the client and server handshake traffic secrets. Each splits into a key, an iv and a finished key. Below, the handshake secret leads through derived and another extract to the master secret, which gives the application traffic secrets over the transcript up to the server's Finished.](figures/key-schedule.svg)

*Figure 4. The TLS 1.3 key schedule without a pre-shared key. Every secret below the handshake secret depends on the hellos through the transcript hash.*

The program runs these steps on the RFC 8448 values and checks every result against the document.

```python title="key_schedule.py"
# The TLS 1.3 key schedule up to the handshake keys, checked against RFC 8448.
import hashlib
import rfc8448 as rfc
from tls13 import extract, expand_label, derive_secret

hello = rfc.CLIENT_HELLO + rfc.SERVER_HELLO      # the transcript so far
early = extract(bytes(32), bytes(32))            # no pre-shared key: zeros
derived = derive_secret(early, b"derived", b"")
hs = extract(derived, rfc.SHARED)                # mix in the X25519 secret
c_hs = derive_secret(hs, b"c hs traffic", hello)
s_hs = derive_secret(hs, b"s hs traffic", hello)
key = expand_label(s_hs, b"key", b"", 16)        # AES-128-GCM key and nonce base
iv = expand_label(s_hs, b"iv", b"", 12)
s_fin = expand_label(s_hs, b"finished", b"", 32)
c_fin = expand_label(c_hs, b"finished", b"", 32)

assert (early, derived, hs) == (rfc.EARLY_SECRET, rfc.DERIVED, rfc.HANDSHAKE_SECRET)
assert (c_hs, s_hs) == (rfc.CLIENT_HS_TRAFFIC, rfc.SERVER_HS_TRAFFIC)
assert (key, iv) == (rfc.SERVER_HS_KEY, rfc.SERVER_HS_IV)
assert (s_fin, c_fin) == (rfc.SERVER_FINISHED_KEY, rfc.CLIENT_FINISHED_KEY)
print("transcript hash", hashlib.sha256(hello).hexdigest()[:16] + "...")
for name, v in [("handshake secret", hs), ("server hs traffic", s_hs),
                ("server write key", key), ("server write iv", iv)]:
    print(f"{name:18}{v.hex()[:16]}...  {len(v)} bytes")
print("all values match RFC 8448")
```

```text id="key-schedule-out"
transcript hash 860c06edc07858ee...
handshake secret  1dc826e93606aa6f...  32 bytes
server hs traffic b67b7d690cc16c4e...  32 bytes
server write key  3fce516009c21727...  16 bytes
server write iv   5d313eb2671276ee...  12 bytes
all values match RFC 8448
```

Because the traffic secrets take the hash of both hellos as context, an attacker who changes any byte of either hello leaves the two sides with different handshake keys, and the first encrypted message fails to decrypt. Once the application secrets exist, both sides erase $a$, $b$ and the shared secret.

## The server's encrypted flight {#server-flight}

Under the server handshake key the server sends three messages before its Finished.

- **EncryptedExtensions** carries the extensions that are not needed to set up the keys, such as the application protocol the server selected (for example HTTP/2). Moving them behind encryption hides them from observers.
- **Certificate** carries the server certificate chain, the leaf first. In TLS 1.2 the chain crossed the network in clear, so an observer learned exactly which site was contacted; in TLS 1.3 it is encrypted.
- **CertificateVerify** carries a signature, made with the private key of the leaf server certificate, over the transcript hash of ClientHello, ServerHello, EncryptedExtensions and Certificate. It proves that the holder of the key named in the server certificate took part in this particular handshake, with these key shares.

The server must sign with a scheme the client listed in signature_algorithms: [RSA-PSS](/digital-signatures-and-rsa-signatures#pss), [ECDSA](/schnorr-dsa-and-ecdsa), or [Ed25519 or Ed448](/eddsa-and-ed25519). The older RSA PKCS #1 v1.5 signatures may still appear inside TLS certificates but are not allowed in CertificateVerify.

**Certificate compression.** A server certificate chain is often the largest message of the handshake, a few kilobytes for a leaf and one or two intermediates, and post-quantum signatures and keys will make it much larger. RFC 8879 lets the client advertise compression algorithms, with code points 1 for zlib, 2 for brotli and 3 for zstd, and the server then sends its Certificate message compressed. Measurements on about 30,000 real chains, compressed with brotli, found a saving of about 30% at the median and about 48% at the 95th percentile.

Compression inside TLS was removed because of CRIME, so it is fair to ask why this is safe. CRIME worked because a secret (a cookie) and attacker-chosen text were compressed together, and the compressed length revealed how much of the attacker's guess matched the secret. A server certificate chain is public and contains no attacker-supplied input, so its compressed length reveals nothing that was not public already.

<Quiz id="q4" />

## Inside CertificateVerify {#certificate-verify}

The server does not sign the transcript hash directly. It signs a longer string:

$$
\begin{aligned}
&\texttt{0x20} \times 64 \\
&\|\; \text{"TLS 1.3, server CertificateVerify"} \\
&\|\; \texttt{0x00} \;\|\; H(\text{ClientHello} \ldots \text{Certificate})
\end{aligned}
$$

that is, 64 space characters, a context string, a zero byte and the transcript hash. The context string has 33 characters, so with SHA-256 the signed content is $64 + 33 + 1 + 32 = 130$ bytes, and with the 48-byte SHA-384 hash it is $64 + 33 + 1 + 48 = 146$ bytes. A client that authenticates itself uses the string "TLS 1.3, client CertificateVerify", which has the same length.

Each part blocks a misuse of the signing key.

- **The context string** separates domains. A signature made for this purpose cannot be presented as a signature on a different kind of message, from another protocol or from the other side of the same handshake.
- **The 64 spaces** protect against TLS 1.2, which often runs on the same server with the same key. In a TLS 1.2 ServerKeyExchange, the server signs the client's 32-byte random, then its own 32-byte random, then its DH parameters, and the client's random is chosen by whoever sends the ClientHello, which may be an attacker. So a TLS 1.2 server will sign data whose first 32 bytes an attacker picks. For such a signature to pass as a TLS 1.3 CertificateVerify, its next 32 bytes, the server's own random, would also have to be spaces, and the chance of that is $2^{-256}$.

A common misconception is that CertificateVerify signs the server certificate. It signs the transcript, which contains the server certificate together with both key shares and both randoms, and that is what ties the server's identity to this key exchange. The program builds the content for the RFC 8448 hellos with stand-ins for the two later messages.

<details><summary>Full program: the CertificateVerify content</summary>

```python title="cert_verify.py"
# The bytes a TLS 1.3 server signs in CertificateVerify (RFC 8446, section 4.4.3).
import hashlib
import rfc8448 as rfc


def signed_content(transcript_hash, side):
    context = b"TLS 1.3, " + side + b" CertificateVerify"
    return b" " * 64 + context + b"\x00" + transcript_hash


# RFC 8448's two hellos, then stand-ins for EncryptedExtensions and Certificate
transcript = rfc.CLIENT_HELLO + rfc.SERVER_HELLO + b"<EE>" + b"<Certificate>"
server = signed_content(hashlib.sha256(transcript).digest(), b"server")
client = signed_content(hashlib.sha256(transcript).digest(), b"client")
print("server content:", len(server), "bytes; bytes 64-97:", server[64:98])
print("with SHA-384:  ", len(signed_content(hashlib.sha384(transcript).digest(), b"server")))
print("client and server contents differ:", client != server)

# TLS 1.2 ServerKeyExchange signed client_random || server_random || params.
# The attacker picks client_random; the server picks server_random.
chosen = b" " * 32
blob12 = chosen + rfc.SERVER_HELLO[6:38] + b"<ECDHE params>"
print("TLS 1.2 blob starts like TLS 1.3 content:", blob12[:64] == server[:64])
```

</details>

```text id="cert-verify-out"
server content: 130 bytes; bytes 64-97: b'TLS 1.3, server CertificateVerify\x00'
with SHA-384:   146
client and server contents differ: True
TLS 1.2 blob starts like TLS 1.3 content: False
```

<Quiz id="q5" />

## Finished: key confirmation and transcript integrity {#finished}

The last message of each side's flight is Finished.

> [!DEFINITION] Finished
> $$\begin{aligned} \text{verify\_data} &= \mathrm{HMAC}\bigl(\text{finished\_key},\\ &\qquad H(\text{transcript})\bigr),\\ \text{finished\_key} &= \text{HKDF-Expand-Label}\bigl(\\ &\qquad \text{BaseKey},\ \text{"finished"},\\ &\qquad \text{""},\ H_{len}\bigr), \end{aligned}$$
>
> BaseKey is the sender's own handshake traffic secret. The server's transcript runs from ClientHello to CertificateVerify; the client's also includes the server's Finished and, with client authentication, the client's own two messages before its Finished.

Finished does two jobs. It is **key confirmation**: only a party that derived the same handshake secret can compute it, so a correct Finished proves that the peer holds the same keys. And it gives **transcript integrity**: the MAC covers every handshake message, including the two hellos that crossed the network in plaintext, so a change to any of them makes the two transcripts differ and the check fail.

The two directions use different finished keys, because each comes from the sender's traffic secret. With a single shared key, an attacker could take the server's Finished and send it back to the server as if it were the client's, a **reflection attack**. The program computes the server's Finished with the RFC 8448 finished key, lets an attacker edit supported_versions in the ClientHello, and tries a reflection. It gives both computations the same key, which is more than a real attacker gets.

```python title="finished.py"
# Finished = HMAC(finished_key, transcript hash), with the finished keys of
# RFC 8448. The server's encrypted messages are stand-ins.
import hashlib, hmac
import rfc8448 as rfc

def finished(key, transcript):
    return hmac.new(key, hashlib.sha256(transcript).digest(), hashlib.sha256).digest()

flight = b"<EncryptedExtensions><Certificate><CertificateVerify>"
sent = rfc.CLIENT_HELLO + rfc.SERVER_HELLO + flight           # what the client sent and saw
offer = bytes.fromhex("002b0003020304")                      # supported_versions: TLS 1.3
edited = rfc.CLIENT_HELLO.replace(offer, bytes.fromhex("002b0003020303"))
seen = edited + rfc.SERVER_HELLO + flight                    # what the server saw

# Both sides get the same finished key here: the attacker's best case.
expected = finished(rfc.SERVER_FINISHED_KEY, sent)           # the client's computation
honest = finished(rfc.SERVER_FINISHED_KEY, sent)             # server, nothing edited
tampered = finished(rfc.SERVER_FINISHED_KEY, seen)           # server, after the edit
print("honest server Finished accepted:  ", hmac.compare_digest(honest, expected))
print("tampered server Finished accepted:", hmac.compare_digest(tampered, expected))

# reflection: send the server's own Finished back as if it were the client's
client_expected = finished(rfc.CLIENT_FINISHED_KEY, sent + honest)
print("reflected Finished accepted:      ", hmac.compare_digest(honest, client_expected))
print("verify_data length:", len(honest), "bytes")
```

```text id="finished-out"
honest server Finished accepted:   True
tampered server Finished accepted: False
reflected Finished accepted:       False
verify_data length: 32 bytes
```

**Downgrade attacks.** The edit in the program replaces the offer of TLS 1.3 by TLS 1.2, the first step of a version downgrade. A Finished over the whole transcript is older than TLS 1.3, though: the Finished of TLS 1.2 and earlier also covered every handshake message. Downgrades against those versions succeeded for two other reasons.

1. **The negotiated cryptography was weak enough to break during the handshake.** In FREAK and [Logjam](/diffie-hellman-and-ecdh#logjam), both published in 2015, an attacker steered the connection into 512-bit export-grade RSA or Diffie-Hellman, broke it fast enough (with precomputation, or because servers kept one export key for hours), and then computed a correct Finished itself, because the Finished key came from the broken exchange.
2. **Clients fell back on their own.** When a connection failed, many browsers retried with a lower version, so an attacker only had to drop the first attempt. POODLE used this fallback to push connections down to SSL 3.0.

TLS 1.3 closes both. The server's CertificateVerify signs the transcript with its long-term key, so even an attacker who could break the key exchange could not produce that signature. And a TLS 1.3 server that ends up negotiating TLS 1.2 writes a fixed sentinel into the last 8 bytes of its ServerHello random: the ASCII letters DOWNGRD followed by the byte 0x01 (or 0x00 for TLS 1.1 and below). A TLS 1.3 client that sees the sentinel aborts. In the (EC)DHE suites of TLS 1.2 the server random is covered by the ServerKeyExchange signature, so the attacker cannot remove the sentinel.

<Quiz id="q6" />

## Encryption boundaries and client authentication {#mtls}

The keys change twice. ClientHello and ServerHello travel in plaintext. Steps 3 to 7 of the table, from EncryptedExtensions to the client's Finished, are encrypted under the handshake keys. Application data uses the application traffic keys, which are derived from the master secret over the transcript up to the server's Finished. Because that transcript ends before the client's Finished, the client can derive the application keys as soon as it has checked the server's flight, and send its Finished and its first request in the same flight.

Some deployments want the client authenticated too, which is called **mutual TLS** (mTLS). The server adds a **CertificateRequest** to its flight, after EncryptedExtensions. The client then sends a Certificate with its client certificate chain, a CertificateVerify made with its own key over the transcript and the client context string, and its Finished. The client certificate is encrypted under the handshake keys, so unlike in TLS 1.2 an observer cannot read which user or device connected. Mutual TLS is common inside companies, between services in a service mesh (for example pod to pod in Kubernetes), and for business APIs, where every caller is a machine with its own certificate issued by the operator.

<Quiz id="q7" />

## A last exercise {#exercise}

A phone sits on a mobile network with a round-trip time of 60 ms to a server. The phone's TLS 1.3 client sends a key share for X25519 only; the server accepts only P-256 and X25519MLKEM768. Counting from the moment the phone sends its TCP SYN, how long does it take before the phone can send its first encrypted request, (a) with this server, (b) with a server that accepts X25519, and (c) with a TLS 1.2 server that uses a full ECDHE handshake? Ignore processing time and transmission delays.

> [!SOLUTION] Show solution
> 1. The TCP handshake costs one round trip in every case: 60 ms.
> 2. (a) The server has no use for the X25519 share, so it sends a HelloRetryRequest naming P-256 (or the hybrid group). The second ClientHello and the server's flight cost one more round trip each, so TLS takes two round trips:
>
>    $$60 + 2 \times 60 = 180 \text{ ms}.$$
>
> 3. (b) The guess is right and TLS takes one round trip:
>
>    $$60 + 60 = 120 \text{ ms}.$$
>
> 4. (c) A full TLS 1.2 handshake takes two round trips:
>
>    $$60 + 2 \times 60 = 180 \text{ ms}.$$
>
> 5. A wrong guess therefore costs TLS 1.3 its whole latency advantage over TLS 1.2. Clients reduce the risk by remembering which group each server chose last time and sending that share first.
