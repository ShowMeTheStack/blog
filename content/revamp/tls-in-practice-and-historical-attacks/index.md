---
title: "TLS in Practice and the Historical Attacks on TLS"
slug: "tls-in-practice-and-historical-attacks"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a browser checks before it trusts a server, Encrypted Client Hello, HSTS, sound server settings, DTLS and QUIC, and the attacks from BEAST to ROBOT that shaped TLS 1.3, with toy programs for CRIME, Heartbleed, BEAST and POODLE."
tags: [cryptography, tls, ech, hsts, dtls, quic, beast, crime, heartbleed, poodle, drown, logjam]
series: "cryptography"
series_order: 48
teaches: [crypto-browser-certificate-checks, crypto-san-hostname-matching, crypto-app-certificate-pinning, crypto-encrypted-client-hello, crypto-tls-fingerprinting, crypto-ssl-stripping, crypto-hsts, crypto-tls-misconfigurations, crypto-tls-deployment-checklist, crypto-tls-inspection-tools, crypto-tls-performance, crypto-dtls, crypto-dtls-replay-window, crypto-quic-tls, crypto-beast, crypto-crime-breach, crypto-heartbleed, crypto-poodle, crypto-drown, crypto-cross-protocol-attack, crypto-renegotiation-attack, crypto-export-grade-cryptography, crypto-freak, crypto-robot, crypto-tls13-attack-mitigations, crypto-protocol-formal-analysis]
mentions: [padding-oracle-attack, cbc-iv-requirements, crypto-bleichenbacher-oracle, crypto-logjam, crypto-hpkp, crypto-ocsp-stapling, crypto-crlite, crypto-certificate-transparency, crypto-signed-certificate-timestamp, crypto-acme, crypto-sni, crypto-zero-rtt, crypto-tls-downgrade-protection, crypto-forward-secrecy, crypto-hpke]
prerequisites: [tls-1-3-handshake, tls-1-3-records-suites-and-resumption, certificates-and-pki, certificate-transparency-and-lets-encrypt, ecb-cbc-and-classical-modes, attacks-on-textbook-rsa-and-oaep, diffie-hellman-and-ecdh]
merged_from: []
---

A connection is only as safe as its deployment. The browser must check the server certificate properly, the server must switch off old versions, and the site must stop attackers from keeping users on plain HTTP. The first half of this chapter covers that practice, and TLS over UDP in DTLS and QUIC. The second half goes through the attacks that broke earlier versions of TLS between 2009 and 2017, which explain many rules of TLS 1.3.

**Prerequisites:** [the TLS 1.3 handshake](/tls-1-3-handshake), [records and resumption](/tls-1-3-records-suites-and-resumption), [TLS certificate chains](/certificates-and-pki#chains), [Certificate Transparency](/certificate-transparency-and-lets-encrypt), [CBC and the padding oracle](/ecb-cbc-and-classical-modes#padding-oracle), [Bleichenbacher's attack](/attacks-on-textbook-rsa-and-oaep#bleichenbacher) and [Logjam](/diffie-hellman-and-ecdh#logjam).

## What a browser checks before it trusts a server {#browser-checks}

A completed handshake proves only that the server holds the private key for the server certificate it sent. Whether that key belongs to the site the user asked for, the browser decides with five checks.

1. **Chain.** The server certificate leads through intermediates to a trusted root, with a valid signature at every link.
2. **Name.** The host name appears in the Subject Alternative Name (SAN) extension, the list of DNS names and IP addresses the server certificate covers.
3. **Validity.** The current time lies between the notBefore and notAfter dates.
4. **Revocation.** The issuing CA has not revoked it ([revocation](/certificates-and-pki#revocation)).
5. **Transparency.** The server certificate carries signed certificate timestamps (SCTs), promises from Certificate Transparency logs to publish it ([SCTs](/certificate-transparency-and-lets-encrypt#sct-delivery)).

If any check fails, the browser shows a full-page warning or refuses to connect.

![Five numbered boxes stacked from top to bottom, each a check the browser makes on the TLS certificate the server sent: 1 chain ends at a trusted root, 2 host name in the SAN list, 3 now within the validity dates, 4 not revoked, 5 carries SCTs from CT logs. A downward arrow joins each box to the next, and the last leads to a green box reading "trust the server's key". From the right side of every box a red line runs to one red box reading "warning or block"](figures/browser-checks.svg)

*Figure 1. The five checks on a server certificate. All five must pass; one failure is enough for a warning or a block.*

The name check uses the SAN list alone. Older software fell back to the subject's Common Name (CN), but Chrome 58 in 2017 and Firefox 48 stopped, and RFC 9525 (2023) forbids it. A wildcard may only be the whole leftmost label and stands for exactly one label. The program applies these rules. Like every program in this chapter it is a small model for learning, and real clients rely on a vetted TLS library. The last server certificate has the CN www.example.com but no SAN, so it covers nothing.

```python title="san_match.py"
# Does a server certificate cover this host name? The rules of RFC 9525, for learning
# only; real clients rely on the verifier in their TLS library.
def name_matches(pattern, host):
    p, h = pattern.lower().rstrip(".").split("."), host.lower().rstrip(".").split(".")
    if p[0] == "*":                         # a wildcard may only be the whole left label
        p, h = p[1:], h[1:]                 # ... and stands for exactly one label
    if any("*" in label for label in p):    # w*.example.com, *.*.example.com: invalid
        return False
    return p == h


def covers(san, host):                      # the subject's CN is never consulted
    return any(name_matches(name, host) for name in san)


tests = [(["example.com", "www.example.com"], "www.example.com"),
         (["*.example.com"], "shop.example.com"), (["*.example.com"], "a.b.example.com"),
         (["*.example.com"], "example.com"), (["www.example.com"], "WWW.Example.COM"),
         (["w*.example.com"], "www.example.com"), ([], "www.example.com")]
for san, host in tests:
    print(f"{host:17} SAN {', '.join(san) or '(none)':29} ->", "match" if covers(san, host) else "no match")
```

```text output-of="san_match"
www.example.com   SAN example.com, www.example.com  -> match
shop.example.com  SAN *.example.com                 -> match
a.b.example.com   SAN *.example.com                 -> no match
example.com       SAN *.example.com                 -> no match
WWW.Example.COM   SAN www.example.com               -> match
www.example.com   SAN w*.example.com                -> no match
www.example.com   SAN (none)                        -> no match
```

DNS names ignore case, so the fifth line matches. Since a wildcard covers one label, a TLS certificate for `*.example.com` does not cover `example.com`, and sites list both.

<Quiz id="q1" />

## Pinning {#pinning}

A rogue certificate authority can issue a server certificate for any name that passes all five checks. **Pinning** narrows trust: the client accepts a chain only if it contains a particular key, usually given as the SHA-256 hash of its encoded SubjectPublicKeyInfo (SPKI).

The web tried this with a header, HTTP Public Key Pinning (HPKP, RFC 7469), and gave it up ([pinning and CAA](/certificates-and-pki#restricting-cas)). A site that lost its pinned keys, or an attacker who briefly controlled it and set hostile pins, locked visitors out for as long as browsers remembered the pins, which operators called pin suicide. Chrome deprecated HPKP in Chrome 67 (2018) and removed it in Chrome 72 (2019).

Mobile apps still pin in their code, since the vendor ships the client and runs the server. The risk is rotation: when the pinned key changes, installed copies fail until updated. OWASP advises pinning public keys rather than whole TLS certificates and shipping a backup pin for a key kept offline. On the open web, Certificate Transparency now does much of pinning's job by making misissued TLS certificates visible.

## Hiding the server name: Encrypted Client Hello {#ech}

The ClientHello carries the server name in its SNI extension in clear. On an address shared by thousands of sites, the SNI is often the only clue to which one is visited, and network operators and censors read it. **Encrypted Client Hello** (ECH, once called ESNI), published as RFC 9849 in March 2026, encrypts the sensitive part of the ClientHello.

![Three boxes in a row: the browser, a shared front end, and the hidden site behind it. Above them, a DNS resolver reached over an encrypted DoH link returns an HTTPS record holding the ECH public key and the public name cloudflare-ech.com. The browser sends one ClientHello to the front end: its outer part, readable by anyone, names cloudflare-ech.com; its inner part, a shaded box inside the outer panel, names the real site and is encrypted with HPKE. The front end decrypts the inner hello and the handshake continues for the real site.](figures/ech.svg)

*Figure 2. Encrypted Client Hello. The observer reads only the public name; the real name travels in the encrypted inner hello.*

1. The site's DNS zone publishes an **HTTPS resource record** (RFC 9460) holding an ECH configuration: the public key of the client-facing server and a public name, such as cloudflare-ech.com for sites behind Cloudflare.
2. The client writes the real hello, **ClientHelloInner**, with the true SNI. It encrypts it with Hybrid Public Key Encryption ([HPKE](/elgamal-and-hybrid-encryption#protocols), RFC 9180) under that key, and sends it as an extension of **ClientHelloOuter**, whose SNI is the public name.
3. The front end decrypts the inner hello, and the handshake continues for the real site.
4. If decryption fails, typically because the key was rotated after the client cached its DNS answer, the server completes a handshake for the public name and sends **retry configurations**, which the client checks under that name's server certificate before trying again.

ECH has limits. The DNS lookup must itself be encrypted (DNS over HTTPS or TLS), or the name leaks there and a network can delete the record. The IP address stays visible, which identifies a site that shares it with no other, and packet sizes and the ClientHello's fingerprint remain. Chrome 117 (September 2023) and Firefox 119 (October 2023) turned ECH on by default.

<Quiz id="q2" />

## Fingerprinting the ClientHello {#fingerprinting}

The outer ClientHello still reveals which software built it, because each TLS library offers its own versions, suites, extensions and groups in its own order. **JA3** (Salesforce, 2017) joins the decimal codes of the version, cipher suites, extensions, curves and point formats into one string and hashes it with MD5. **JA4** (FoxIO, 2023) sorts suites and extensions before hashing, partly because Chrome 110 began shuffling its extension order in 2023, which gave each Chrome connection a new JA3 value.

Both skip GREASE values (RFC 8701), the reserved codes clients scatter into offers to keep servers tolerant of unknown ones, so GREASE does not hide the client. Defenders use fingerprints to spot malware posing as a browser; censors use them to single out VPN tools.

## SSL stripping and HSTS {#hsts}

Users type `bank.example`, so the first request goes over plain HTTP and the server redirects to HTTPS. In 2009 Moxie Marlinspike showed (Black Hat DC) that an attacker on the path need only withhold that redirect. In **SSL stripping** the attacker talks HTTPS to the bank and HTTP to the victim, rewriting `https://` links into `http://`. No warning appears, since the browser never starts TLS.

![Two rows. In the top row, without HSTS, the browser sends http://bank.example to a man in the middle, who opens HTTPS to the bank and returns the pages to the browser over plain HTTP; the browser shows no padlock but no warning either. In the bottom row, with HSTS remembered or preloaded, the browser rewrites the address to https://bank.example before sending anything, so the attacker in the middle sees only TLS and can only drop the connection.](figures/ssl-strip.svg)

*Figure 3. SSL stripping, and how HSTS removes the plain-HTTP request that the attack needs.*

**HTTP Strict Transport Security** (HSTS, RFC 6797, 2012) is a response header, `Strict-Transport-Security`, sent over HTTPS; a common value is `max-age=31536000; includeSubDomains`. For max-age seconds the browser rewrites every `http://` URL for the host to `https://` before sending it, and makes TLS certificate errors fatal, with no click-through. The value above lasts

$$
\frac{31\,536\,000}{86\,400} = 365 \text{ days}.
$$

The `includeSubDomains` directive extends the rule to every subdomain.

A browser that has never seen the header, or whose entry expired, can still be stripped on that first visit. **Preload lists** close the gap: Chrome, Firefox, Safari and Edge ship a built-in list of HSTS hosts, which a site joins by sending a long max-age with `includeSubDomains` and `preload` and submitting its domain at hstspreload.org.

<Quiz id="q3" />

## Configuring a server {#configuration}

Many TLS failures come from settings rather than from the protocol. The usual mistakes, all covered by the IETF's recommendations for secure TLS (RFC 9325, BCP 195), are:

| Mistake | What it allows |
|---|---|
| An expired server certificate | outages; users learn to click through warnings |
| SSL 3.0, TLS 1.0 or TLS 1.1 still enabled | downgrades, POODLE and BEAST |
| CBC suites left on in TLS 1.2 | padding and timing oracles such as Lucky Thirteen |
| Client validation off, such as `verify=False` in Python's requests | any man in the middle |
| A self-signed TLS certificate in production | users trained to accept warnings |
| No HSTS | SSL stripping |
| Mixed content: scripts loaded over HTTP | rewritten scripts |

Browsers removed TLS 1.0 and 1.1 in 2020 (Chrome 84, Firefox 78, Edge 84), and RFC 8996 deprecated both in March 2021. A sound configuration:

- offer TLS 1.3, allow TLS 1.2, and nothing older;
- in TLS 1.2, only ECDHE with AEAD suites (AES-GCM, ChaCha20-Poly1305), no CBC and no RSA key transport;
- HSTS with a max-age of at least one year, subdomains included, preloaded;
- automatic renewal of TLS certificates with [ACME](/certificate-transparency-and-lets-encrypt#acme), at least 30 days before expiry;
- monitoring of the CT logs for server certificates issued for your names.

Older checklists add OCSP stapling, advice that has aged. The CA/Browser Forum made OCSP optional for public CAs in 2023, effective 2024; Let's Encrypt removed OCSP URLs from its TLS certificates on 7 May 2025, shut its responders on 6 August 2025 and publishes only CRLs. Browsers use compressed revocation lists of their own (CRLSets in Chrome, CRLite in Firefox), so stapling helps only where a CA still runs OCSP. Lifetimes are shrinking as well: ballot SC-081v3 (April 2025) caps public TLS certificates at 200 days from 15 March 2026, 100 days from 15 March 2027 and 47 days from 15 March 2029, which makes manual renewal impractical.

Free services audit a deployment from outside: Qualys SSL Labs grades a server from A+ to F, Mozilla Observatory checks security headers such as HSTS, and the testssl project's command-line scanner lists every version and suite a server accepts. In early 2025 Google's Transparency Report put Chrome page loads over HTTPS at about 95 to 99 percent, by platform, and by early December 2025 Cloudflare saw a post-quantum hybrid key exchange in about 52 percent of the TLS 1.3 requests it served.

## Looking inside a connection {#inspection}

`openssl s_client` opens a TLS connection from the command line and prints what was negotiated. `-connect host:443` names the server and `-tls1_3` insists on TLS 1.3; `-showcerts` prints the chain, `-status` asks for a stapled OCSP response, `-tlsextdebug` lists extensions, and `-keylogfile` saves the connection's secrets.

That key log lets Wireshark decrypt a capture; browsers and curl write the same NSS format when the `SSLKEYLOGFILE` environment variable names a file. For TLS 1.3 each line holds one traffic secret of one connection, labelled by its ClientHello random; for TLS 1.2, the master secret. Whoever has the file can read the traffic, so it belongs only on test machines.

## Where the time goes {#performance}

A full handshake costs each side little public-key work: one ephemeral key pair and shared secret each, one server signature, and the client's checks of that signature and the chain. On a typical server this takes far less time than a round trip across the internet, so round trips set the latency, which is why TLS 1.3 needs only one and offers [0-RTT](/tls-1-3-records-suites-and-resumption). Bulk data uses AES-GCM where processors have AES instructions and ChaCha20-Poly1305, fast in plain software, where they do not. Resumption with a pre-shared key and fresh (EC)DHE skips the server certificate and signature, keeping forward secrecy.

## TLS over datagrams: DTLS {#dtls}

TLS assumes a reliable stream. Over TCP both sides simply count records, so the record number never travels: it enters the integrity check (in TLS 1.3, the AEAD nonce). Over UDP, used by voice, video, games and VPNs, datagrams can be lost, repeated or reordered, and a receiver that missed one record would get every later nonce wrong. **DTLS** adapts TLS to datagrams: DTLS 1.2 is RFC 6347 (2012) and DTLS 1.3 is RFC 9147 (April 2022). WebRTC uses it to key its media and carry its data channels, as do VPNs such as Cisco AnyConnect and the CoAP protocol for small devices. The changes:

- every record carries its **epoch** (which keys) and its **sequence number** explicitly, so each record can be decrypted on its own;
- the handshake has its own **retransmission timers**, backing off after each loss, since UDP resends nothing;
- a cookie exchange proves the client's address before the server does expensive work, so spoofed packets cannot use it to amplify floods;
- a record must fit in one datagram, about 1400 to 1500 bytes, so large handshake messages are fragmented;
- replays are caught with IPsec's **sliding window** of recent sequence numbers: at least 32 records, 64 by default, updated only after a record's tag verifies.

The program keeps a 64-record window as a bitmap.

<details><summary>Full program: a 64-record anti-replay window</summary>

```python title="dtls_window.py"
# The sliding anti-replay window that DTLS receivers keep (RFC 9147, Section 4.5.1,
# which follows IPsec's RFC 4303), for learning only. A record is checked here after
# its tag has verified, so an attacker cannot move the window with forged records.
W = 64                                   # window size in records


class ReplayWindow:
    def __init__(self):
        self.top, self.seen = -1, 0      # highest number accepted; bit i = top - i seen

    def accept(self, seq):
        if seq > self.top:               # newer than anything so far: slide forward
            shift = seq - self.top
            self.seen = ((self.seen << shift) | 1) & ((1 << W) - 1)
            self.top = seq
            return "accept (new highest)"
        age = self.top - seq
        if age >= W:
            return "reject (older than the window)"
        if self.seen >> age & 1:
            return "reject (replay)"
        self.seen |= 1 << age
        return "accept (late but new)"


win = ReplayWindow()
for seq in [0, 1, 2, 5, 3, 3, 100, 30, 40, 99, 100]:
    print(f"record {seq:3d}: {win.accept(seq)}")
```

</details>

```text output-of="dtls_window"
record   0: accept (new highest)
record   1: accept (new highest)
record   2: accept (new highest)
record   5: accept (new highest)
record   3: accept (late but new)
record   3: reject (replay)
record 100: accept (new highest)
record  30: reject (older than the window)
record  40: accept (late but new)
record  99: accept (late but new)
record 100: reject (replay)
```

Record 30 was never seen but is rejected: it is $100 - 30 = 70$ records behind the newest, beyond the 64 the window remembers. A late record inside the window, such as 40, is accepted once.

<Quiz id="q4" />

## QUIC: TLS inside the transport {#quic}

QUIC (RFC 9000, May 2021) is a transport over UDP that replaces TCP and TLS together. It sends no TLS records: it carries the TLS 1.3 handshake messages in its own frames, takes the keys the handshake produces, and protects its packets itself with the negotiated AEAD (RFC 9001). Its first packets use keys derived from a visible connection ID, which hides nothing but stops blind tampering. The gains over TLS on TCP:

- **one combined handshake.** Transport and cryptographic setup share one round trip, and a returning client can send 0-RTT data in its first packet;
- **independent streams.** A lost packet holds up only its own stream, while over TCP one loss stalls every HTTP/2 stream behind it (head-of-line blocking);
- **connection migration.** Connections are named by IDs instead of addresses and ports, so a phone moving from Wi-Fi to mobile data keeps its connection;
- **less metadata in clear.** Packet numbers are encrypted, and the transport parameters travel inside the handshake, where TLS authenticates them.

HTTP/3, which is HTTP over QUIC, carried about 21 percent of Cloudflare's requests in 2025, against about 50 percent for HTTP/2 and 29 percent for HTTP/1.x.

| | TLS over TCP | DTLS 1.3 over UDP | QUIC |
|---|---|---|---|
| Record or packet numbers | implicit | explicit (encrypted in DTLS 1.3) | explicit, encrypted |
| Loss recovery | TCP | DTLS handshake timers only | QUIC, per stream |
| Handshake round trips before data | 2 (TCP, then TLS 1.3) | 1 (2 when the server asks for a cookie) | 1 |

DTLS 1.2 needs two round trips for a full handshake.

## Why the attacks have names {#attack-names}

Between 2009 and 2017 researchers published a run of practical attacks on TLS, each with a memorable name and often a logo, and administrators who ignored CVE numbers patched for Heartbleed. Most exploited an optional, old or rarely used feature, and TLS 1.3 usually answered by deleting it. A table at the end maps each attack to its fix.

## BEAST: a predictable IV {#beast}

In TLS 1.0 the CBC IV of each record is the final ciphertext block sent in the record before it, $IV_{n+1} = C_n[-1]$, so an attacker on the wire knows it in advance, and a [predictable IV](/ecb-cbc-and-classical-modes#predictable-iv) lets a chosen-plaintext attacker test guesses. If an earlier block $C_j = E_k(P_j \oplus C_{j-1})$ hides a secret $P_j$, the attacker tests a guess $G$ by having the browser send, as the first block of the next record,

$$
P = G \oplus IV_{n+1} \oplus C_{j-1} .
$$

The cipher's input is then $G \oplus C_{j-1}$, so the new ciphertext block equals $C_j$ exactly when $G = P_j$.

![A row of CBC blocks for record n, with the cookie block C_j and the last block C_n[-1] highlighted. An arrow carries C_n[-1] forward to be the IV of record n+1. In record n+1, the attacker's chosen block G XOR IV XOR C_(j-1) enters the cipher, and its output is compared with C_j: equal means the guess G was right.](figures/beast-chain.svg)

*Figure 4. BEAST. The last ciphertext block of one record is the IV of the next, so the attacker can build a block that repeats an earlier cipher input.*

A whole block has too many values to guess, so Duong and Rizzo's BEAST (2011) went one byte at a time. Script in the victim's browser chose the URL path length so that the cookie's first byte ended a block, after fifteen known bytes, leaving 256 candidates; a path one byte shorter then brought the next byte into place. Rogaway (2002) and Bard (2004) had described the weakness; BEAST showed that a browser could exploit it. TLS 1.1 (RFC 4346) gave each record an explicit random IV, and TLS 1.3 has no CBC. The program after the [padding-oracle section](#padding-oracles) runs BEAST on an eight-character cookie from a 64-character alphabet.

## CRIME and BREACH: compression leaks length {#crime-breach}

Ciphertext length follows plaintext length. If a secret and attacker-chosen text are compressed together, the length also tells whether they share a substring, which makes a **compression oracle**. In CRIME (Rizzo and Duong, 2012), script in the browser sent requests whose path repeated a guess of the cookie; a guess that extended the true cookie became a DEFLATE back-reference and the record came out shorter.

```python title="crime.py"
# A compression oracle in the style of CRIME, for learning only. The browser compresses
# the attacker's text together with a secret cookie; the attacker sees only lengths.
import zlib

SECRET = "sessionid=k7qz2m"                       # never shown to the attacker
ALPHABET = "abcdefghijklmnopqrstuvwxyz0123456789"


def observed_length(path):                        # all an eavesdropper learns
    req = f"GET /{path} HTTP/1.1\r\nHost: shop.example\r\nCookie: {SECRET}\r\n\r\n"
    return len(zlib.compress(req.encode(), 9))


known, looks = "sessionid=", 0
while len(known) < len(SECRET):
    sizes = {c: observed_length(known + c) for c in ALPHABET}
    looks += len(sizes)
    best = min(sizes, key=sizes.get)
    rest = min(v for c, v in sizes.items() if c != best)
    print(f"after {known!r}: {best!r} gives {sizes[best]} bytes, other guesses {rest} or more")
    known += best
print("recovered", repr(known), "from", looks, "observed lengths:", known == SECRET)
```

```text output-of="crime"
after 'sessionid=': 'k' gives 74 bytes, other guesses 75 or more
after 'sessionid=k': '7' gives 74 bytes, other guesses 75 or more
after 'sessionid=k7': 'q' gives 74 bytes, other guesses 75 or more
after 'sessionid=k7q': 'z' gives 74 bytes, other guesses 75 or more
after 'sessionid=k7qz': '2' gives 74 bytes, other guesses 75 or more
after 'sessionid=k7qz2': 'm' gives 74 bytes, other guesses 75 or more
recovered 'sessionid=k7qz2m' from 216 observed lengths: True
```

Each of the six characters took 36 guesses and showed one byte of difference. Real attacks need tricks against ties, but the principle is the same. Browsers switched TLS compression off, and TLS 1.3 removed it: `legacy_compression_methods` must hold only the null method.

**BREACH** (Gluck, Harris and Prado, Black Hat USA 2013) moved the oracle up to the gzip compression of HTTP responses: a page that reflects a URL parameter and contains a secret, such as an anti-forgery token, leaks it the same way. This happens in HTTP, so TLS 1.3 cannot help. The defences are in the application: mask the secret afresh in every response (XOR it with a random value sent beside it), keep secrets out of responses that reflect input, or do not compress those pages.

<Quiz id="q5" />

## Heartbleed: a missing length check {#heartbleed}

The heartbeat extension (RFC 6520) keeps a connection alive: one side sends a payload, with its length in a 2-byte field, and gets it back. In 2014 Codenomicon and Neel Mehta of Google found that OpenSSL copied as many bytes as the field claimed without comparing the claim with the message size (CVE-2014-0160).

```python title="heartbleed.py"
# Heartbleed in miniature, for learning only: a heartbeat handler that trusts the
# length field of the request. Real servers use a maintained TLS library.
import struct

heap = bytearray(23) + b"user=ana;pw=tulip42;key=9f3a77c2e1d04b58"  # a tiny model of memory


def heartbeat(record, checked):
    heap[:len(record)] = record                       # the request lands in a buffer
    kind, claimed = struct.unpack(">BH", record[:3])  # type 1 = request, then a 2-byte length
    if checked and 3 + claimed + 16 > len(record):    # RFC 6520: discard it silently
        return ""
    return heap[3:3 + claimed].decode()               # echo "the payload" back


honest = struct.pack(">BH", 1, 4) + b"ping" + b"." * 16   # 4-byte payload, 16 bytes of padding
liar = struct.pack(">BH", 1, 60) + b"ping" + b"." * 16    # the same bytes, claiming 60
print("honest:", heartbeat(honest, checked=False))
print("liar  :", heartbeat(liar, checked=False))
print("fixed :", repr(heartbeat(liar, checked=True)))
print(f"largest claim: {0xFFFF} bytes = {0xFFFF / 1024:.3f} KiB per request")
```

```text output-of="heartbleed"
honest: ping
liar  : ping................user=ana;pw=tulip42;key=9f3a77c2e1d04b58
fixed : ''
largest claim: 65535 bytes = 63.999 KiB per request
```

A real attacker claimed the maximum of 65,535 bytes and got up to 64 KiB of server memory per request, as often as it liked and without a trace in the logs: private keys, cookies, passwords. Netcraft found heartbeats enabled on 17.5 percent of SSL sites, about half a million with trusted server certificates, and Durumeric and colleagues estimated that 24 to 55 percent of the HTTPS sites among the million most popular were vulnerable at first. Apache and nginx, which usually link OpenSSL, ran more than 66 percent of active sites.

Heartbleed was a bounds bug in one library; the protocol was sound, and TLS 1.3 still allows the heartbeat extension (RFC 8446). The aftermath was about software. The Linux Foundation's Core Infrastructure Initiative (2014), later folded into the OpenSSF, began funding critical open-source projects, and new libraries appeared: Google's BoringSSL, OpenBSD's LibreSSL and later rustls. Forward secrecy proved its worth: a server using ECDHE that lost its key could be impersonated until it replaced the key, but its recorded past traffic stayed safe, while a server using RSA key transport exposed every recorded connection.

<Quiz id="q6" />

## Padding oracles, POODLE and Lucky Thirteen {#padding-oracles}

TLS up to 1.2 protects CBC records by MAC-then-encrypt, so the receiver removes the padding before it checks the MAC. Vaudenay showed in 2002 that a receiver revealing, by error or timing, whether the padding was valid is a [padding oracle](/ecb-cbc-and-classical-modes#padding-oracle) that decrypts a byte in at most 256 queries.

**POODLE** (Möller, Duong and Kotowicz, 2014; CVE-2014-3566) found SSL 3.0 worse: its padding bytes may hold anything, and only the final length byte is checked. With a 16-byte block cipher, the attacker chooses path and body lengths so that the record ends in a whole block of padding, whose last byte must be 15, and replaces that block with the block $C_j$ that ends in a secret byte. The server decrypts $D_k(C_j) \oplus C_{n-1} = P_j \oplus C_{j-1} \oplus C_{n-1}$ and accepts only if its last byte is 15, once in 256 tries on average. An accepted record reveals

$$
P_j[15] = 15 \oplus C_{n-1}[15] \oplus C_{j-1}[15].
$$

To reach SSL 3.0, the attacker dropped connections until the browser, retrying with ever older versions, offered it. The fixes were to disable SSL 3.0 (RFC 7568, 2015) and a signal that lets servers refuse such fallback retries (RFC 7507, 2015).

<details><summary>Full program: BEAST and POODLE against a toy CBC cipher</summary>

```python title="cbc_attacks.py"
# BEAST and POODLE against toy CBC records, for learning only. The block cipher is a
# four-round Feistel network built on HMAC-SHA-256, standing in for AES; real systems use
# a vetted TLS library, and TLS 1.3 has no CBC mode at all.
import hashlib
import hmac
import random

KEY, MAC_KEY, B = b"toy cipher key", b"toy mac key", 16
COOKIE = b"Q8vX2kTz"                       # the secret both attacks recover
ALPHABET = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def f(r, half):
    return hmac.new(KEY + bytes([r]), half, hashlib.sha256).digest()[:8]


def enc(block):                            # a 16-byte permutation
    left, right = block[:8], block[8:]
    for r in range(4):
        left, right = right, xor(left, f(r, right))
    return left + right


def dec(block):
    left, right = block[:8], block[8:]
    for r in reversed(range(4)):
        left, right = xor(right, f(r, left)), left
    return left + right


def cbc(iv, data):                         # returns the ciphertext blocks
    out = []
    for i in range(0, len(data), B):
        iv = enc(xor(data[i:i + B], iv))
        out.append(iv)
    return out


def request(path_len, body_len=0):
    return b"GET /" + b"A" * path_len + b" HTTP/1.1\r\nCookie: s=" + COOKIE + b"\r\n\r\n" + b"B" * body_len


class Tls10:                               # the IV of each record is the last block sent
    def __init__(self):
        self.iv = bytes(B)

    def send(self, data):
        blocks = cbc(self.iv, data)
        self.iv = blocks[-1]
        return blocks


def beast():
    conn, known, guesses = Tls10(), b"", 0
    start = request(0).index(COOKIE)
    for i in range(len(COOKIE)):
        shift = (B - 1 - (start + i)) % B     # push the next secret byte to a block end
        msg = request(shift)
        pos = start + shift + i               # position of the secret byte
        j = pos // B
        prev = [conn.iv] + conn.send(msg + bytes(-len(msg) % B))  # record padded to whole blocks
        target, before = prev[j + 1], prev[j]
        for g in ALPHABET:
            guess = msg[pos - B + 1:pos] + bytes([g])
            guesses += 1
            if conn.send(xor(xor(guess, conn.iv), before))[0] == target:
                known += bytes([g])
                break
    return known, guesses


def ssl3_seal(rng, data):                  # MAC, then pad (only the last byte is defined), then CBC
    rec = data + hmac.new(MAC_KEY, data, hashlib.sha256).digest()
    n = B - 1 - len(rec) % B
    rec += bytes(rng.randrange(256) for _ in range(n)) + bytes([n])
    iv = bytes(rng.randrange(256) for _ in range(B))
    return [iv] + cbc(iv, rec)


def ssl3_open(blocks):                     # True if the server accepts the record
    plain = b"".join(xor(dec(c), p) for p, c in zip(blocks, blocks[1:]))
    n = plain[-1]
    if n >= B:
        return False
    body = plain[:-(n + 1)]
    data, tag = body[:-32], body[-32:]
    return hmac.compare_digest(tag, hmac.new(MAC_KEY, data, hashlib.sha256).digest())


def poodle():
    rng, known, tries = random.Random(2014), b"", 0
    start = request(0).index(COOKIE)
    for i in range(len(COOKIE)):
        shift = (B - 1 - (start + i)) % B
        base = len(request(shift)) + 32
        body = (-base) % B                    # data + MAC fill whole blocks: a full padding block
        pos = start + shift + i
        j = pos // B + 1                      # index of the block holding the byte (IV is 0)
        while True:
            tries += 1
            blocks = ssl3_seal(rng, request(shift, body))
            if ssl3_open(blocks[:-1] + [blocks[j]]):
                byte = (B - 1) ^ blocks[-2][-1] ^ blocks[j - 1][-1]
                known += bytes([byte])
                break
    return known, tries


if __name__ == "__main__":
    b = [enc(bytes([i]) * B) for i in range(256)]
    print("toy cipher is a permutation:", all(dec(c) == bytes([i]) * B for i, c in enumerate(b)))
    cookie, guesses = beast()
    print(f"BEAST : recovered {cookie.decode()} with {guesses} guessed records ({guesses / len(COOKIE):.1f} per byte)")
    cookie, tries = poodle()
    print(f"POODLE: recovered {cookie.decode()} with {tries} altered records ({tries / len(COOKIE):.1f} per byte)")
```

</details>

```text output-of="cbc_attacks"
toy cipher is a permutation: True
BEAST : recovered Q8vX2kTz with 314 guessed records (39.2 per byte)
POODLE: recovered Q8vX2kTz with 1545 altered records (193.1 per byte)
```

BEAST needs at most 64 guesses per byte here, the size of the cookie's alphabet. POODLE needs about 256 tries per byte whatever the alphabet, since each succeeds with probability 1/256; this run was lucky.

**Lucky Thirteen** (AlFardan and Paterson, 2013) showed that TLS 1.2 stacks sending one alert for every failure still leaked through [timing](/ecb-cbc-and-classical-modes#lucky-thirteen): the MAC took slightly more or less time depending on the padding, enough to recover CBC plaintext from TLS and DTLS. Truly constant-time CBC decryption proved hard to write. In TLS 1.3 an AEAD mode checks the tag before any plaintext is used, so there is no padding step to observe.

## DROWN: one key, two protocols {#drown}

A **cross-protocol attack** uses a weak protocol to break a strong one that shares its key. In DROWN (Decrypting RSA with Obsolete and Weakened eNcryption, Aviram and colleagues, USENIX Security 2016), one RSA key served the web server's TLS certificate and also, say, a mail server or an old appliance. If any of them still accepted SSL 2.0, its export ciphers and RSA decryption made a [Bleichenbacher oracle](/attacks-on-textbook-rsa-and-oaep#bleichenbacher). An attacker who had recorded many TLS 1.2 handshakes with RSA key transport sent SSL 2.0 connection attempts built from their ciphertexts, recovered the premaster secret of one, and decrypted that connection.

![A box labelled one RSA key pair at the top, joined by dashed lines to two servers: a web server speaking TLS 1.2 and 1.3 on the left and a mail server that still accepts SSLv2 on the right, with an attacker box below them. The attacker records a TLS 1.2 handshake on the left, then sends many SSLv2 probes to the right-hand server; the answers act as an oracle.](figures/drown.svg)

*Figure 5. DROWN. The modern server never speaks SSL 2.0; sharing its RSA key with a server that does is enough.*

The researchers found 33 percent of all HTTPS servers vulnerable, and 22 percent of those with browser-trusted server certificates. The weakest protocol that accepts a key sets the key's real strength, so give each protocol its own key or switch the old one off wherever the key lives; an enabled protocol that nobody uses still answers attackers. Shared keys threaten TLS 1.3 too: Jager, Schwenk and Somorovsky showed in 2015 that a Bleichenbacher oracle in a TLS 1.2 server can forge the RSA signatures that TLS 1.3 and QUIC servers make with the same key.

<Quiz id="q7" />

## Renegotiation splicing {#renegotiation}

TLS 1.0 to 1.2 allowed **renegotiation**, a new handshake inside an existing connection, for example to request a client certificate when the user reaches a protected page. In 2009 Marsh Ray and Steve Dispensa showed that the server could not tell whether the new handshake came from the same client. The attacker connects, sends the start of a request (a money transfer followed by an unfinished header line), then relays the victim's handshake, which the server takes as a renegotiation. The victim's request, with the victim's cookie, is appended to the attacker's prefix, and the server runs the combined request as the victim's.

RFC 5746 (February 2010) added the `renegotiation_info` extension, which carries the previous handshake's Finished values into the new one, so a spliced handshake fails. TLS 1.3 has no renegotiation: a server wanting a client certificate later sends a post-handshake CertificateRequest, allowed only if the client offered `post_handshake_auth` and bound to the same connection, and fresh keys come from KeyUpdate.

## Export ciphers return: FREAK, Logjam and ROBOT {#export-grade}

In the 1990s, United States rules limited exported cryptography to **export-grade** strength: 512-bit RSA and Diffie-Hellman, 40-bit symmetric keys. The rules were later relaxed, but many servers and libraries kept the export suites.

**FREAK** (Factoring RSA Export Keys, Beurdouche and colleagues, 2015) was a state-machine bug in clients: OpenSSL (CVE-2015-0204), Microsoft's SChannel (CVE-2015-1637) and others accepted a 512-bit export RSA ServerKeyExchange in a handshake that had not negotiated an export suite. An attacker in the middle rewrote the client's offer to an export suite, and servers that still supported one answered with a temporary 512-bit key, often reused for hours. Factoring it took about 7.5 hours and about 100 dollars of cloud computing, after which the attacker could compute the premaster secret and a correct Finished.

**[Logjam](/diffie-hellman-and-ecdh#logjam)** (Adrian and colleagues, ACM CCS 2015) did the same with 512-bit export Diffie-Hellman. The number field sieve's main work is a precomputation that depends only on the prime, about one week per prime; two primes covered more than 92 percent of vulnerable servers, and each discrete logarithm then took a median of 70 seconds, fast enough to use during a handshake. By the same arithmetic, a well-funded adversary could precompute for the few 1024-bit primes in wide use. TLS 1.3 allows only named groups: the finite-field groups of RFC 7919 start at 2048 bits, and X25519 and P-256 are preferred.

**ROBOT** (Return Of Bleichenbacher's Oracle Threat, Böck, Somorovsky and Young, 2017) found Bleichenbacher's 1998 attack on PKCS #1 v1.5 still working, $2017 - 1998 = 19$ years later, against TLS servers whose errors or timing differed for good and bad padding, including Facebook and PayPal. The countermeasures are intricate, and many implementations had applied them incompletely.

## How TLS 1.3 answered {#tls13-answers}

| Attack | Year | Broken feature | TLS 1.3 |
|---|---|---|---|
| Renegotiation | 2009 | handshake not bound to the previous one | no renegotiation |
| BEAST | 2011 | predictable CBC IV | no CBC |
| CRIME | 2012 | TLS compression | no compression |
| Lucky Thirteen | 2013 | timing of CBC padding and MAC | AEAD only |
| Heartbleed | 2014 | missing bounds check in OpenSSL | an implementation fix; the extension is still allowed |
| POODLE | 2014 | SSL 3.0 padding, fallback | no CBC; downgrade sentinel |
| FREAK | 2015 | export RSA accepted by clients | no export suites, no RSA key transport |
| Logjam | 2015 | 512-bit export DH | named groups of at least 2048 bits |
| DROWN | 2016 | RSA key shared with SSL 2.0 | no RSA key transport |
| ROBOT | 2017 | Bleichenbacher oracle | no RSA key transport |

Downgrades in general are stopped by the signature over the transcript and the [sentinel in the server random](/tls-1-3-handshake#finished). BREACH is absent because it attacks HTTP. Most rows end in a deletion: TLS 1.3 became safer mainly by removing features.

## Proving the protocol: formal analysis {#formal-analysis}

TLS 1.3 was the first TLS version analysed with automated tools during its design, using two kinds of tool.

- **Symbolic** tools treat cryptography as perfect black boxes and search every interleaving of messages a network attacker can produce: **ProVerif** (Blanchet) and **Tamarin** (Meier, Schmidt, Cremers and Basin), which models state and key compromise more finely.
- **Computational** tools prove security with probabilities against attackers of bounded running time, as a cryptographer's proof does: **CryptoVerif** (Blanchet).

**miTLS** (Bhargavan and colleagues) is a TLS implementation in the verification language F*, proved to have stated security properties under stated assumptions.

The analyses found real problems. In draft 10, Cremers, Horvat, Scott and van der Merwe used Tamarin to show that client authentication after a pre-shared-key resumption could be misused: the client's signature covered only the current handshake's hash, so a signature from one connection could be presented in another. The fix bound more context into what the client signs. No IETF-wide rule demands formal analysis; in 2024 the TLS working group set up an advisory triage panel that recommends, document by document, whether one is needed.

<Quiz id="q8" />

## What remains open {#open-problems}

Four concerns remain:

- **0-RTT replay.** Early data can be replayed by an attacker, and only the application can decide which requests are safe to repeat.
- **Traffic analysis.** Sizes and timing of records, the IP address and the ClientHello fingerprint still describe what a user does.
- **Post-quantum migration.** X25519 and P-256 fall to a large quantum computer, so recorded traffic is at risk later. Hybrid key exchange such as X25519MLKEM768 ([hybrids](/ml-kem-fo-transform-and-hybrids), [migration](/post-quantum-migration-in-practice)) is spreading but not yet universal.
- **Implementations.** As Heartbleed and ROBOT showed, most real breaks are bugs in code rather than flaws in the protocol.

## A last exercise: auditing one server {#last-exercise}

A company's web server offers TLS 1.2 and TLS 1.3. In TLS 1.2 it accepts ECDHE with AES-GCM and also RSA key transport with AES-CBC, and it sends `max-age=86400` in its HSTS header. Its mail server uses the same RSA key and still accepts SSL 2.0. Which attacks in this chapter apply, and what should change first?

> [!SOLUTION] Show solution
>
> 1. **DROWN.** The mail server's SSL 2.0 is a Bleichenbacher oracle for the shared key, so a recorded TLS 1.2 connection to the web server that used RSA key transport can be decrypted. This is the most serious finding: switch off SSL 2.0 everywhere and give the web server a new key of its own. A Bleichenbacher oracle on a key also threatens the signatures made with it, which is one more reason for the fresh key.
> 2. **No forward secrecy, and ROBOT.** RSA key transport protects no past traffic once the key leaks, and it is the feature that Bleichenbacher oracles such as ROBOT attack. Remove it.
> 3. **CBC timing.** AES-CBC in TLS 1.2 keeps the door open to timing attacks such as Lucky Thirteen. Remove the CBC suites, leaving ECDHE with AEAD.
> 4. **SSL stripping.** A max-age of 86,400 seconds is
>
>    $$\frac{86\,400}{86\,400} = 1 \text{ day},$$
>
>    so a user who has not visited for a day can be stripped. Raise it to at least one year, add `includeSubDomains`, and apply for the preload list.
>
> BEAST, POODLE and CRIME do not apply, because the server offers neither TLS 1.0 nor SSL 3.0 and TLS compression is off in every modern stack.

The [next chapter](/the-noise-protocol-framework) turns to Noise, a framework that builds handshakes from a small set of patterns and has no legacy features to delete.

