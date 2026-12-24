---
title: "Certificates and Public-Key Infrastructure"
slug: "certificates-and-pki"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why a public key needs a signed statement of whose key it is, how X.509 certificates, DER encoding, extensions and chains carry that statement, and how certificate authorities, revocation, CAA and name constraints hold the web's public-key infrastructure together."
tags: [cryptography, pki, x509, certificates, der, certificate-chains, revocation, ocsp, crlite, caa]
series: "cryptography"
series_order: 42
teaches: [crypto-public-key-distribution-problem, crypto-trusted-third-party, crypto-x509-certificate, crypto-asn1-der-pem, crypto-certificate-extensions, crypto-distinguished-names, crypto-certificate-chain, crypto-path-validation, crypto-cross-signing, crypto-self-signed-certificate, crypto-certificate-fingerprint, crypto-pki, crypto-trust-store, crypto-validation-levels, crypto-registration-authority, crypto-csr, crypto-certificate-revocation, crypto-ocsp-stapling, crypto-crlite, crypto-hpkp, crypto-caa, crypto-name-constraints, crypto-weakest-ca-problem]
mentions: [crypto-man-in-the-middle, crypto-digital-signatures, crypto-rsa-fdh, crypto-sha-256, crypto-ecdsa, crypto-diffie-hellman-protocol, crypto-certificate-transparency, bloom-filter, tls-1-3, ssh]
prerequisites: [man-in-the-middle-kems-and-forward-secrecy, digital-signatures-and-rsa-signatures, diffie-hellman-and-ecdh, hash-functions-and-merkle-damgard]
merged_from: []
---

Public-key cryptography lets two strangers encrypt, sign and agree on keys without meeting first, provided each holds the other's genuine public key. The [previous chapter](/man-in-the-middle-kems-and-forward-secrecy) showed what an attacker in the middle does when that proviso fails. This chapter covers what the internet built to satisfy it: the X.509 certificate, the chains of signatures behind it, and the public-key infrastructure (PKI) of certificate authorities, trust stores and revocation services.

The programs are small models for learning; real systems use a vetted library.

## A public key is only a number {#distribution-problem}

Alice looks up Bob's public key on his web page to send him a private message. Mallory controls the network between Alice and that page, so the key Alice receives is Mallory's key $pk_M$ in place of Bob's $pk_B$. The attack takes four moves.

1. Alice asks for Bob's key and receives $pk_M$.
2. Alice sends $c = \mathrm{Enc}(pk_M, m)$.
3. Mallory computes $m = \mathrm{Dec}(sk_M, c)$ and reads it.
4. Mallory sends $c' = \mathrm{Enc}(pk_B, m)$ to Bob, who decrypts and sees a normal message.

![A sequence diagram with three columns: Alice on the left, Mallory in the middle drawn dashed, Bob on the right. Arrow 1 goes from Alice to Mallory: request Bob's key. Arrow 2 returns from Mallory to Alice carrying pk_M in place of pk_B. Arrow 3 goes from Alice to Mallory: c = Enc(pk_M, m). A note under Mallory says she decrypts m with sk_M and re-encrypts it. Arrow 4 goes from Mallory to Bob: c' = Enc(pk_B, m). A caption line says neither Alice nor Bob detects anything.](figures/mitm.svg)

*Figure 1. Key substitution. Alice encrypts under the key Mallory supplied, so Mallory reads m with her own private key.*

The program below plays the four moves with toy RSA keys built from tiny primes, Bob's modulus being $61 \times 53 = 3233$ and Mallory's $47 \times 59 = 2773$.

```python title="mitm.py"
# Mallory swaps her public key for Bob's. Toy RSA with tiny primes, for
# learning only; real systems use a vetted library and 2048-bit keys.
def keypair(p, q, e=17):
    n, phi = p * q, (p - 1) * (q - 1)
    return (n, e), (n, pow(e, -1, phi))      # (public key, private key)


def apply(key, x):                           # x^e or x^d modulo n
    return pow(x, key[1], key[0])


pk_bob, sk_bob = keypair(61, 53)             # n = 3233
pk_mal, sk_mal = keypair(47, 59)             # n = 2773
directory = {"bob": pk_bob}                  # the page Alice reads
directory["bob"] = pk_mal                    # Mallory edits it

m = 65                                       # Alice's message
c = apply(directory["bob"], m)               # Alice encrypts to "Bob"
read = apply(sk_mal, c)                      # Mallory decrypts ...
c2 = apply(pk_bob, read)                     # ... and re-encrypts for Bob
print("Alice sends c =", c, "under the key", directory["bob"])
print("Mallory reads m =", read)
print("Bob gets c' =", c2, "and decrypts m =", apply(sk_bob, c2))
```

```text id="mitm-out"
Alice sends c = 332 under the key (2773, 17)
Mallory reads m = 65
Bob gets c' = 2790 and decrypts m = 65
```

Every step is correct RSA, and both endpoints behave normally. The trouble is that a public key is a bare number. Nothing in $(2773, 17)$ says whose key it is, so public-key cryptography by itself authenticates keys and says nothing about identities. Alice could protect the lookup with a secure channel, but setting one up needs an authenticated key, which is the thing she was trying to obtain. The field traded the symmetric problem of distributing secret keys for a new one: distributing authentic public keys.

The problem reaches every use of public keys. Unauthenticated [Diffie-Hellman](/diffie-hellman-and-ecdh#protocol) falls to the same trick, with Mallory running one exchange with Alice and another with Bob. For [signatures](/digital-signatures-and-rsa-signatures) it is worse: if Mallory can substitute the verification key, Bob's genuine signatures and Mallory's forgeries look the same to the verifier. Boneh and Shoup call key distribution the central practical challenge of public-key cryptography.

<Quiz id="q1" />

## A trusted third party {#trusted-third-party}

The way out is a **trusted third party** (TTP): someone whose public key every participant already holds. On the internet the TTP is called a **certificate authority** (CA). Bob proves his identity to the CA once, and the CA signs a statement, roughly "the key $pk_B$ belongs to Bob". That signed statement is a digital certificate. Alice holds $pk_{CA}$ because it was installed with her operating system or browser, in a list called a **trust store**. When Bob sends his certificate, Alice checks the CA's signature with $pk_{CA}$ and then uses $pk_B$.

The X.509 certificate can travel over the same insecure network that Mallory controls. Mallory can drop it or replace it with her own, but to make Alice accept $pk_M$ under Bob's name she would have to forge the CA's signature, which the [unforgeability](/digital-signatures-and-rsa-signatures#euf-cma) of the signature scheme rules out.

Counting keys shows why this scales. If each of $n$ parties had to authenticate every other party's key directly, $\binom{n}{2}$ pairs would need an authenticated exchange. For 1,000 people that is

$$
\binom{1000}{2} = \frac{1000 \times 999}{2} = 499{,}500
$$

pairs, which grows as $O(n^2)$. With one CA, the only key that needs a trusted path is $pk_{CA}$, delivered to each of the 1,000 parties: $O(n)$ deliveries, made once, at installation. A TTP turns the problem of authenticating millions of keys into the problem of distributing one key well.

<Quiz id="q2" />

## What an X.509 certificate contains {#x509}

The format the internet uses is X.509, defined by the ITU-T and profiled for the internet in RFC 5280 (the PKIX profile). Almost every TLS certificate, and nearly all certificates for signed email (S/MIME) and code signing, is an X.509 version 3 certificate. It has nine fields.

| Field | Holds |
|---|---|
| Version | 3 for current X.509 certificates |
| Serial number | a number unique among those this CA issued |
| Signature algorithm | for example sha256WithRSAEncryption or ecdsa-with-SHA256 |
| Issuer | the name of the CA that signed it |
| Validity | two times, notBefore and notAfter |
| Subject | the name of the key's owner |
| Subject public key info | the algorithm and the public key itself |
| Extensions | extra statements, covered [below](#extensions) |
| Signature | the CA's signature |

The first eight fields of an X.509 certificate form the **to-be-signed** (TBS) part. The CA computes

$$
\text{signature value} = \mathrm{Sign}(sk_{CA}, \text{TBS}),
$$

so a change to any byte of the first eight fields invalidates the signature.

![A vertical stack of eight boxes for an X.509 certificate, from the top: Version 3, then the serial number, the signature algorithm, the issuer's DN, the validity period, the subject's DN, the subject's public key information and the extensions. A brace on the right groups the eight and labels them TBS. Below, a separate hatched box reads Signature value = Sign(sk_CA, TBS), with an arrow from the brace into it.](figures/x509.svg)

*Figure 2. The fields of an X.509 certificate. The CA signs the TBS part; the signature sits outside it.*

Here is what a typical TLS server certificate for a small site contains.

| Field | Value |
|---|---|
| Issuer | the intermediate R3 of Let's Encrypt |
| Subject | common name www.example.com |
| Names covered (SAN) | example.com and www.example.com |
| Valid | from 1 January 2025 until 1 April 2025, which is 90 days |
| Subject key | a P-256 ECDSA key, stored as a 33-byte compressed point |
| Key Usage | digital signatures only |
| Signature | SHA-256 with RSA-2048, made by R3 |
| Extended Key Usage | server authentication for TLS |

The subject's key is an [elliptic-curve key](/standard-curves-and-key-sizes) and the issuer's is RSA; the two are independent choices.

**Distinguished names.** Issuer and subject are distinguished names (DNs), sequences of attributes such as common name (CN), organisation (O), organisational unit (OU), country (C), state (ST) and locality (L). A company's web server might have the country GB, the organisation Example Corp and the common name www.example.com in its DN. The common name once carried the server's hostname. That role has passed to the Subject Alternative Name extension, and CN is no longer authoritative for hostnames. The CA/Browser Forum's Baseline Requirements, the rules publicly trusted CAs must follow, have also deprecated OU since 2022.

## ASN.1, DER and PEM {#encodings}

A signature covers bytes, so an X.509 certificate has to be turned into bytes in a way that the CA and every verifier agree on. Four layers are involved.

- **ASN.1** (Abstract Syntax Notation One) describes the structure: an X.509 certificate is a SEQUENCE of the TBS part, an algorithm and a BIT STRING, and so on.
- **DER** (Distinguished Encoding Rules) turns an ASN.1 value into bytes. Each item is a tag, a length and the contents (TLV). DER is the strict subset of the more permissive BER that allows exactly one encoding per value.
- **PEM** wraps the DER bytes of an X.509 certificate in base64 text between the lines `-----BEGIN CERTIFICATE-----` and `-----END CERTIFICATE-----`, so that they survive text files and email.
- **PKCS #12** (files ending .p12 or .pfx) bundles an X.509 certificate, its private key and its chain into one password-protected binary file.

The uniqueness of DER is what makes signing work. A verifier that re-encodes the fields it parsed must get the bytes the CA signed. If two encodings of the same name were legal, the digests would differ and an honest X.509 certificate could fail to verify, or two parties could disagree about what was signed. The program encodes the name above with a small DER encoder, then writes the length of "GB" in the long form that BER allows and DER forbids.

```python title="der_demo.py"
# Encode a distinguished name in DER and see why one encoding matters.
import hashlib
from der import oid, name

# Published encodings: the X.690 example {2 100 3}, commonName, and
# sha256WithRSAEncryption from the PKCS #1 standard.
assert oid("2.100.3").hex() == "0603813403"
assert oid("2.5.4.3").hex() == "0603550403"
assert oid("1.2.840.113549.1.1.11").hex() == "06092a864886f70d01010b"

dn = name(("C", "GB"), ("O", "Example Corp"), ("CN", "www.example.com"))
print("DER:", len(dn), "bytes")
for i in range(0, len(dn), 16):
    print("  ", dn[i:i + 16].hex(" "))

# The same name with the length of "GB" written in BER's long form.
ber = name(("C", "GB"), ("O", "Example Corp"), ("CN", "www.example.com"),
           ber_long=True)
print("BER:", len(ber), "bytes")
print("same SHA-256 digest?", hashlib.sha256(dn).digest() == hashlib.sha256(ber).digest())
```

```text id="der-out"
DER: 64 bytes
   30 3e 31 0b 30 09 06 03 55 04 06 13 02 47 42 31
   15 30 13 06 03 55 04 0a 0c 0c 45 78 61 6d 70 6c
   65 20 43 6f 72 70 31 18 30 16 06 03 55 04 03 0c
   0f 77 77 77 2e 65 78 61 6d 70 6c 65 2e 63 6f 6d
BER: 65 bytes
same SHA-256 digest? False
```

Read the first line as TLV triples: 0x30 is a SEQUENCE of 0x3e = 62 content bytes, 0x31 opens a SET, 0x06 0x03 introduces the object identifier 55 04 06 (countryName), and 0x13 0x02 is a PrintableString of 2 bytes holding 0x47 0x42, the letters GB. Both versions describe the same name, and their SHA-256 digests differ, so a signature over one does not verify over the other.

<details><summary>Full program: the DER encoder</summary>

```python title="der.py"
# A tiny DER encoder for learning: enough ASN.1 to build a name and a toy
# certificate. Real systems parse and build X.509 with a vetted library.
import base64
import hashlib


def tlv(tag, body):
    n = len(body)
    if n < 128:
        length = bytes([n])                          # short form
    else:
        b = n.to_bytes((n.bit_length() + 7) // 8, "big")
        length = bytes([0x80 | len(b)]) + b          # long form, minimal
    return bytes([tag]) + length + body


def oid(dotted):
    a, b, *rest = map(int, dotted.split("."))
    out = []
    for v in [40 * a + b, *rest]:                    # base 128, top bit = "more"
        chunk = [v & 0x7F]
        while v > 0x7F:
            v >>= 7
            chunk.insert(0, 0x80 | (v & 0x7F))
        out += chunk
    return tlv(0x06, bytes(out))


def integer(v):                                      # shortest two's complement
    return tlv(0x02, v.to_bytes(v.bit_length() // 8 + 1, "big", signed=True))


def seq(*parts):
    return tlv(0x30, b"".join(parts))


def boolean(flag):
    return tlv(0x01, b"\xff" if flag else b"\x00")


def utf8(s):
    return tlv(0x0C, s.encode())


def printable(s, ber_long=False):
    if ber_long:                                     # legal in BER, refused by DER
        return bytes([0x13, 0x81, len(s)]) + s.encode()
    return tlv(0x13, s.encode())


def utctime(s):                                      # "250101000000Z"
    return tlv(0x17, s.encode())


ATTR = {"C": "2.5.4.6", "O": "2.5.4.10", "CN": "2.5.4.3"}


def name(*pairs, ber_long=False):                   # ("C", "GB"), ("O", ...)
    rdns = []
    for key, value in pairs:
        text = printable(value, ber_long) if key == "C" else utf8(value)
        rdns.append(tlv(0x31, seq(oid(ATTR[key]), text)))
    return seq(*rdns)


def pem(der_bytes):
    b64 = base64.b64encode(der_bytes).decode()
    lines = [b64[i:i + 64] for i in range(0, len(b64), 64)]
    return "\n".join(["-----BEGIN CERTIFICATE-----", *lines, "-----END CERTIFICATE-----"])


def fingerprint(der_bytes):
    return hashlib.sha256(der_bytes).hexdigest()
```

</details>

> [!DEEPER] Going deeper: two details of the encoding
> The version field stores the integer 2 for a version 3 X.509 certificate, because the count starts at 0 for version 1; a parser that prints the raw value shows 2. Object identifiers pack their first two arcs into one number, $40 \times 2 + 5 = 85$ (0x55) for the country attribute, whose identifier begins with the arcs 2 and 5, and write every number in base 128 with the top bit of each byte meaning "more bytes follow". That is why the arc 840 of the PKCS #1 identifier becomes the two bytes 0x86 0x48: $840 = 6 \times 128 + 72$.

<Quiz id="q3" />

## Extensions and the critical flag {#extensions}

Version 3 added extensions, and they carry most of what a verifier needs to decide.

- **Subject Alternative Name** (SAN) lists the identities the TLS certificate covers: DNS names, IP addresses or email addresses.
- **Key Usage** limits what the key may do, for example digital signatures only, or signing other X.509 certificates and revocation lists.
- **Extended Key Usage** names purposes such as TLS server authentication or code signing.
- **Basic Constraints** says whether the subject is a CA, and optionally how many CA levels may follow below it.
- **Authority Key Identifier** and **Subject Key Identifier** name the issuer's key and the subject's key, which helps a verifier find the next X.509 certificate up the chain.

Each extension carries a **critical** flag. The rule in RFC 5280 is short: a verifier that meets a critical extension it does not recognise must reject the X.509 certificate, and one that meets an unrecognised non-critical extension may ignore it. Basic Constraints and Key Usage are usually marked critical, because ignoring them would let a key do something its issuer forbade. SAN and Authority Information Access (which says where to find the issuer and revocation services) are usually non-critical. The flag lets new extensions roll out gradually: a CA can mark a new extension non-critical while old software still ignores it, and mark it critical when ignoring it would be unsafe.

<Quiz id="q4" />

## Chains of X.509 certificates {#chains}

Roots rarely sign servers directly. Instead the server presents a chain.

> [!DEFINITION] X.509 certificate chain
> A chain is a sequence of X.509 certificates $(C_0, C_1, \dots, C_n)$ where $C_0$ is the end-entity certificate (the server's), $C_n$ is a root certificate in the verifier's trust store, and for every $i < n$ the issuer named in $C_i$ is the subject named in $C_{i+1}$, and the public key of $C_{i+1}$ verifies the signature on $C_i$.

A typical chain for www.example.com has three levels. The end-entity TLS certificate names www.example.com and was issued by R3, an intermediate run by Let's Encrypt. R3 in turn was issued by ISRG Root X1, the root of the Internet Security Research Group, which signed its own root certificate and sits in the trust store. The server sends the leaf and the intermediate; the client already holds the root.

![Three boxes stacked vertically. At the top, ISRG Root X1, self-signed, inside a dashed region labelled trust store. In the middle, R3, the intermediate. At the bottom, www.example.com, the end-entity. Solid arrows on the left point down, labelled signs. Dashed arrows on the right point up, labelled verify with the key above. A note says the server sends the bottom two and the client holds the root.](figures/chain.svg)

*Figure 3. A three-level chain. Keys sign downwards; the verifier checks upwards until it reaches a root it already trusts.*

For each X.509 certificate in the chain, the verifier checks:

1. **Signature**: it verifies under the public key of the next X.509 certificate up (the root under its own key).
2. **Validity period**: the current time lies between notBefore and notAfter.
3. **Basic Constraints**: every X.509 certificate except the leaf has the CA flag set.
4. **Key Usage**: a CA's X.509 certificate allows signing certificates, and the leaf's usages fit the purpose.
5. **Name**: the leaf's SAN contains the hostname the client asked for.
6. **Revocation**: no X.509 certificate in the chain has been revoked.

The chain is valid only if every check passes for every X.509 certificate and $C_n$ is in the trust store. The toy verifier below works on certificates from a small CA with toy RSA signatures over the DER bytes of the TBS part.

```python id="verify-chain"
def verify_chain(chain, store, host, now, revoked=()):
    if chain[-1].der not in [r.der for r in store]:
        return "no path to a root in the trust store"
    for i, cert in enumerate(chain):
        f = cert.fields
        parent = chain[min(i + 1, len(chain) - 1)]   # the root signs itself
        if f["issuer"] != parent.fields["subject"]:
            return f"cert {i}: issuer is not the next subject"
        if not rsa_verify(parent.fields["key"], cert.tbs, cert.sig):
            return f"cert {i}: bad signature"
        if not f["not_before"] <= now <= f["not_after"]:
            return f"cert {i}: outside its validity period"
        if i > 0 and not (f["ca"] and "keyCertSign" in f["usage"]):
            return f"cert {i}: not allowed to sign certificates"
        if f["serial"] in revoked:
            return f"cert {i}: revoked"
    if host not in chain[0].fields["san"]:
        return f"cert 0: {host} is not in the subject alternative names"
    return "valid"
```

```text id="chain-out"
path: www.example.com <- R3 <- ISRG Root X1
1 good chain     : valid
2 wrong host     : cert 0: mail.example.com is not in the subject alternative names
3 in May 2025    : cert 0: outside its validity period
4 leaf revoked   : cert 0: revoked
5 leaf as a CA   : cert 1: not allowed to sign certificates
6 key swapped    : cert 0: bad signature
7 self-signed    : no path to a root in the trust store
DER sizes        : [554, 525, 504] bytes
PEM first line   : -----BEGIN CERTIFICATE-----
root fingerprint : ba08a92a1891020ada6de0f39c7c8264 ...
```

Case 5 is the attack that Basic Constraints exists to stop. Mallory owns a genuine end-entity TLS certificate for mallory.example and uses its key to sign a certificate for bank.example. Every signature in that chain is valid; only the missing CA flag on her own certificate gives it away. Case 6 is Figure 1 again, with Mallory replacing the key inside Bob's certificate in transit: the CA's signature no longer matches. Skipping any one check reopens the attack it stops. Name matching and Basic Constraints are the two that hand-written verifiers most often forget.

The toy signs the SHA-256 digest with textbook RSA and 1024-bit moduli. Real CAs use [padded RSA](/digital-signatures-and-rsa-signatures#pss) with at least 2048 bits, or [ECDSA](/schnorr-dsa-and-ecdsa).

<details><summary>Full program: the toy CA and the seven cases</summary>

```python title="toyca.py"
# Toy certificate authority for learning: X.509-shaped certificates in DER,
# signed with toy RSA over SHA-256. Real CAs use a vetted library and an HSM.
import hashlib
from der import tlv, seq, integer, oid, boolean, utctime, name

SMALL = [p for p in range(2, 200) if all(p % d for d in range(2, p))]


def is_prime(n):                                     # Miller-Rabin, fixed bases
    if n < 2 or any(n % p == 0 for p in SMALL if p < n):
        return n in SMALL
    d, r = n - 1, 0
    while d % 2 == 0:
        d, r = d // 2, r + 1
    for a in SMALL[:16]:
        x = pow(a, d, n)
        if x in (1, n - 1):
            continue
        for _ in range(r - 1):
            x = pow(x, 2, n)
            if x == n - 1:
                break
        else:
            return False
    return True


def prime_from(label, bits=512):                     # deterministic: no randomness
    n = int.from_bytes(hashlib.sha512(label.encode()).digest(), "big")
    n = (n >> (512 - bits)) | (1 << (bits - 1)) | 1
    while not is_prime(n):
        n += 2
    return n


def keypair(label, e=65537):
    p, q = prime_from(label + "/p"), prime_from(label + "/q")
    n, phi = p * q, (p - 1) * (q - 1)
    return (n, e), (n, pow(e, -1, phi))


def h(data):
    return int.from_bytes(hashlib.sha256(data).digest(), "big")


def rsa_sign(sk, data):                              # textbook hash-then-sign
    return pow(h(data), sk[1], sk[0])


def rsa_verify(pk, data, sig):
    return pow(sig, pk[1], pk[0]) == h(data)


SHA256_RSA = "1.2.840.113549.1.1.11"
KEY_USAGE = {"digitalSignature": 0, "keyCertSign": 5, "cRLSign": 6}


class Cert:
    def __init__(self, fields, tbs, sig):
        self.fields, self.tbs, self.sig = fields, tbs, sig
        self.der = seq(tbs, seq(oid(SHA256_RSA)), integer(sig))


def encode_tbs(f):
    exts = [seq(oid("2.5.29.19"), boolean(True), tlv(0x04, seq(boolean(f["ca"])))),
            seq(oid("2.5.29.15"), boolean(True),          # a bit mask (BIT STRING in X.509)
                tlv(0x04, integer(sum(1 << KEY_USAGE[u] for u in f["usage"])))),
            seq(oid("2.5.29.17"),
                tlv(0x04, seq(*[tlv(0x82, d.encode()) for d in f["san"]])))]
    return seq(tlv(0xA0, integer(2)),                # version 3 is stored as 2
               integer(f["serial"]), seq(oid(SHA256_RSA)),
               name(*f["issuer"]),
               seq(utctime(f["not_before"]), utctime(f["not_after"])),
               name(*f["subject"]),
               seq(integer(f["key"][0]), integer(f["key"][1])),
               tlv(0xA3, seq(*exts)))


def issue(issuer_sk, issuer_name, subject_name, subject_pk, serial,
          ca=False, usage=("digitalSignature",), san=(),
          not_before="250101000000Z", not_after="250401000000Z"):
    f = dict(serial=serial, issuer=issuer_name, subject=subject_name,
             key=subject_pk, ca=ca, usage=set(usage), san=list(san),
             not_before=not_before, not_after=not_after)
    tbs = encode_tbs(f)
    return Cert(f, tbs, rsa_sign(issuer_sk, tbs))
```

```python title="chain.py"
# Build a three-level chain with the toy CA and check it the way a TLS
# client does. For learning only: real clients use a vetted X.509 library.
from toyca import keypair, issue, rsa_verify
from der import fingerprint, pem

ROOT = (("C", "US"), ("O", "Internet Security Research Group"), ("CN", "ISRG Root X1"))
INTER = (("C", "US"), ("O", "Let's Encrypt"), ("CN", "R3"))
SITE = (("CN", "www.example.com"),)
CA = dict(ca=True, usage=("keyCertSign", "cRLSign"))
root_pk, root_sk = keypair("root")
int_pk, int_sk = keypair("intermediate")
site_pk, site_sk = keypair("www.example.com")
root = issue(root_sk, ROOT, ROOT, root_pk, 1, **CA, not_after="350101000000Z")
inter = issue(root_sk, ROOT, INTER, int_pk, 2, **CA, not_after="270101000000Z")
leaf = issue(int_sk, INTER, SITE, site_pk, 1001,
             san=("www.example.com", "example.com"))
store = [root]                                   # pre-installed trust anchors


def build_path(sent, store):                     # append the matching root
    last = sent[-1].fields["issuer"]
    return sent + [r for r in store if r.fields["subject"] == last][:1]


def verify_chain(chain, store, host, now, revoked=()):
    if chain[-1].der not in [r.der for r in store]:
        return "no path to a root in the trust store"
    for i, cert in enumerate(chain):
        f = cert.fields
        parent = chain[min(i + 1, len(chain) - 1)]   # the root signs itself
        if f["issuer"] != parent.fields["subject"]:
            return f"cert {i}: issuer is not the next subject"
        if not rsa_verify(parent.fields["key"], cert.tbs, cert.sig):
            return f"cert {i}: bad signature"
        if not f["not_before"] <= now <= f["not_after"]:
            return f"cert {i}: outside its validity period"
        if i > 0 and not (f["ca"] and "keyCertSign" in f["usage"]):
            return f"cert {i}: not allowed to sign certificates"
        if f["serial"] in revoked:
            return f"cert {i}: revoked"
    if host not in chain[0].fields["san"]:
        return f"cert 0: {host} is not in the subject alternative names"
    return "valid"


NOW = "250315120000Z"
path = build_path([leaf, inter], store)
print("path:", " <- ".join(c.fields["subject"][-1][1] for c in path))
print("1 good chain     :", verify_chain(path, store, "www.example.com", NOW))
print("2 wrong host     :", verify_chain(path, store, "mail.example.com", NOW))
print("3 in May 2025    :", verify_chain(path, store, "example.com", "250501000000Z"))
print("4 leaf revoked   :", verify_chain(path, store, "example.com", NOW, {1001}))

# Mallory owns a genuine leaf for mallory.example and signs a bank's name with it.
mal_pk, mal_sk = keypair("mallory")
mal = issue(int_sk, INTER, (("CN", "mallory.example"),), mal_pk, 1002,
            san=("mallory.example",))
fake = issue(mal_sk, (("CN", "mallory.example"),), (("CN", "bank.example"),),
             mal_pk, 7, san=("bank.example",))
print("5 leaf as a CA   :", verify_chain([fake, mal, inter, root], store, "bank.example", NOW))

# Mallory swaps her key into Bob's genuine leaf while it is in transit.
leaf.fields["key"] = mal_pk
old_tbs = leaf.tbs
leaf.tbs = leaf.tbs.replace(site_pk[0].to_bytes(128, "big"), mal_pk[0].to_bytes(128, "big"))
assert leaf.tbs != old_tbs and len(leaf.tbs) == len(old_tbs)
print("6 key swapped    :", verify_chain(path, store, "www.example.com", NOW))

# A self-signed certificate that no trust store holds.
self_signed = issue(mal_sk, SITE, SITE, mal_pk, 9, san=("www.example.com",))
print("7 self-signed    :", verify_chain([self_signed], store, "www.example.com", NOW))

print("DER sizes        :", [len(c.der) for c in (root, inter, leaf)], "bytes")
print("PEM first line   :", pem(root.der).splitlines()[0])
print("root fingerprint :", fingerprint(root.der)[:32], "...")
```

</details>

<Quiz id="q5" />

## Intermediates, cross-signing and path building {#intermediates}

Why not let the root sign servers directly? Three reasons.

- **Protecting the root key.** A root's private key is hard to replace: a new root must be added to every trust store, which takes years. So root keys live offline in hardware security modules (HSMs) and are brought out only to sign intermediates, while an intermediate's key in an online HSM does the daily issuing.
- **Compartmentalisation.** Separate intermediates can serve separate purposes (TLS, email, code signing) or regions. If one is compromised, it can be revoked without touching the others.
- **Load.** A large certificate authority signs millions of certificates, and several intermediates share that work.

**Cross-signing.** The definition says each X.509 certificate is signed by the next one up, but nothing stops one subject name and key from appearing in two certificates signed by different parents, which gives the verifier two possible chains. A new CA relies on this while its own root is not yet in every trust store. Let's Encrypt did it with its root ISRG Root X1, which was cross-signed by IdenTrust's DST Root CA X3, a root that older devices already trusted. When DST Root CA X3 expired in September 2021, clients that had never received ISRG Root X1 in an update, among them old versions of macOS and iOS, lost their only valid path and began rejecting those sites.

**Path building.** RFC 5280 describes path validation, which checks a chain someone has already assembled. A client must first build the path from what the server sent and what it holds, which can be hard: the server may send extra or missing intermediates, send them in the wrong order, or the client may find several candidate parents because of cross-signing. Mature libraries such as OpenSSL, BoringSSL and Go's crypto/x509 search over candidate paths and try each one. The toy above only appends the one root whose subject matches.

## Self-signed certificates and fingerprints {#self-signed}

Every root is a self-signed certificate: subject and issuer are the same name, and the signature verifies under the key inside it. A root is trusted because a vendor put it in the trust store after vetting the CA; its signature adds nothing to that trust.

Developers make self-signed certificates for local HTTPS testing, and browsers warn about them, because nobody has vouched for the binding. A self-signed certificate proves only that whoever made it holds the matching private key; case 7 above is exactly this. To trust one, you need an out-of-band check: compare its **fingerprint**, the SHA-256 digest of its DER bytes, with a value obtained some other way, for example read over the phone. The toy certificates above take about 500 bytes each and a real TLS certificate a kilobyte or two, but the fingerprint is always 32 bytes. SSH works the same way: on a first connection it prints the server key's fingerprint and asks whether to continue, because the authenticity of the host cannot be established. Key pinning, discussed [below](#restricting-cas), also stores fingerprints.

## The parts of a PKI {#pki}

A **public-key infrastructure** is everything needed to issue, distribute, check and withdraw X.509 certificates: hardware, software, policies and procedures.

**Root programmes and trust stores.** Four trust stores decide most of the web: Mozilla's NSS (Firefox and many Linux systems), Apple's (Safari, iOS, macOS), the Microsoft Root Certificate Program (Windows, Edge) and the Chrome Root Store. Each holds roughly 100 to 200 root certificates. A CA gets in, and stays in, by meeting the programme's policy. Mozilla's, for example, requires an annual audit by WebTrust or ETSI auditors, a public certification practice statement, incident reports within set deadlines, and compliance with the CA/Browser Forum's Baseline Requirements. Programmes do remove CAs that fail: DigiNotar, WoSign and Symantec were all distrusted.

**Validation levels.** A CA can vet a requester at three depths.

- **Domain Validation (DV)** proves only control of the domain, by placing a token on its web server (an HTTP challenge) or in its DNS. It is the cheapest level and the one Let's Encrypt issues.
- **Organisation Validation (OV)** also checks that the organisation legally exists and where it is.
- **Extended Validation (EV)** adds thorough legal, physical and operational checks.

Browsers once showed EV sites with a green bar and the company name; Chrome and Firefox both removed it in 2019, after studies found that it did not change what users did. Cryptographically the three levels are identical: in each, the CA signs a binding between a domain and a key, and EV keys and signatures are no stronger. The levels differ only in how carefully the CA checked who asked.

**Registration authorities.** A registration authority (RA) checks requests on a CA's behalf and forwards the approved ones for signing. Separating the two keeps the signing systems isolated from customer-facing work. At Let's Encrypt the RA role is software that runs the domain challenges.

> [!DEEPER] Going deeper: what the studies of the EV indicator found
> Felt and colleagues (SOUPS 2016) tested connection security indicators with users and found that most people did not notice or understand the EV company-name badge, so its presence or absence rarely changed whether they entered data. Thompson and colleagues (USENIX Security 2019) studied a Chrome experiment that moved the EV information out of the address bar and found no meaningful change in user behaviour. Those results, together with the low cost of registering a company whose name looks like a well-known brand, persuaded both browsers that the badge gave no real protection.

![A tree with two roots at the top, Root CA 1 and Root CA 2, inside a dashed box labelled trust store, both marked offline. Each root has two intermediates below it: A and B under Root CA 1, C and D under Root CA 2. Each intermediate issues two sites: site1 to site8 along the bottom row.](figures/hierarchy.svg)

*Figure 4. A small PKI. A client that trusts both roots accepts all eight sites; a compromise of intermediate C affects only sites 5 and 6.*

## Issuing a TLS certificate {#issuance}

Issuance follows six steps.

1. **Key generation.** The applicant creates its own key pair, and the private key stays with it; a CA that generates keys for customers holds secrets it should not have.
2. **Request.** The applicant builds a certificate signing request (CSR) in the PKCS #10 format of RFC 2986: the subject name it wants, its public key and any extensions it asks for, all signed with the applicant's private key. That signature is proof of possession: it shows the applicant holds the private key that belongs to the public key in the request, before the certificate authority signs anything.
3. **Validation.** The CA or its RA checks control of the domain, and for OV and EV the organisation.
4. **Signing.** The CA builds the TBS part and signs it. It need not copy the CSR: it may override the subject, add or remove extensions and choose the validity period.
5. **Delivery.** The CA returns the X.509 certificate and the intermediates the server should send with it.
6. **Publication.** Since 2018 every publicly trusted TLS certificate must also be logged in Certificate Transparency logs, the subject of [the next chapter](/certificate-transparency-and-lets-encrypt).

## Revocation {#revocation}

A certificate authority sometimes has to withdraw a certificate before notAfter: the private key leaked, the CA issued it by mistake, or the domain changed hands. Every way of telling verifiers trades speed, privacy and safety.

**Certificate revocation lists (CRLs).** The certificate authority periodically publishes a signed list of revoked serial numbers. Large CAs revoke millions of certificates, so the lists get big; they are published on a schedule, often daily, so news arrives late; and a client that cannot fetch the list must choose between failing open (accept anyway) and failing closed (reject everything). Each entry, a serial number and a date, takes about 35 bytes in DER, so a million entries is about 35 MB.

**OCSP.** The Online Certificate Status Protocol asks the certificate authority's responder about one certificate and gets a signed answer: good, revoked or unknown. The answer is fresh, but the responder learns which sites the client visits, every new connection waits for an extra round trip, and the same fail-open or fail-closed dilemma returns when the responder is down. Browsers chose to fail open, so an attacker who blocks the responder makes revocation disappear.

**OCSP stapling.** The server fetches a recent signed OCSP response for its own certificate and sends it during the TLS handshake. The client checks the CA's signature on the staple, so the server cannot forge it. Stapling removes the privacy leak and the extra round trip. A server holding a stolen key, however, can simply leave the staple out, and the client fails open again. The **OCSP Must-Staple** extension (RFC 7633) closes that hole: it tells clients to reject the server certificate when no staple arrives.

**CRLite.** Larisch and colleagues proposed compressing the revocation status of every TLS certificate in the Web PKI into a cascade of Bloom filters, about 1 MB in total, shipped in browser updates. Firefox has used it since version 84. The client answers locally, with no network traffic at all.

A Bloom filter answers "maybe present" or "certainly absent", so a single filter of revoked serials would wrongly flag some good TLS certificates. The cascade fixes them. Level 1 holds the revoked serials. Level 2 holds the good serials that level 1 wrongly accepts, level 3 the revoked serials that level 2 wrongly accepts, and so on until a level makes no mistake. Building it needs the full list of certificates that exist, which Certificate Transparency provides. The program below builds a cascade for 10,000 certificates of which 100 are revoked.

```python id="cascade-core"
def is_revoked(cascade, s):                    # first level that says "absent"
    for depth, f in enumerate(cascade):
        if not member(f, s):
            return depth % 2 == 1
    return len(cascade) % 2 == 1


serials = range(10_000)
revoked = set(sorted(serials, key=lambda s: hashlib.sha256(b"%d" % s).digest())[:100])
cascade, include, exclude = [], revoked, set(serials) - revoked
while include:
    f = bloom(len(cascade) + 1, include, 0.01 if not cascade else 0.05)
    cascade.append(f)
    wrong = {s for s in exclude if member(f, s)}   # false positives
    print(f"level {f[0]}: {len(include):4} entries, {f[1]:4} bits, "
          f"k = {f[2]}, {len(wrong):3} false positives")
    include, exclude = wrong, include
```

```text id="cascade-out"
level 1:  100 entries,  959 bits, k = 7, 102 false positives
level 2:  102 entries,  636 bits, k = 4,   7 false positives
level 3:    7 entries,   44 bits, k = 4,   9 false positives
level 4:    9 entries,   57 bits, k = 4,   0 false positives
total: 1696 bits = 212 bytes
every serial answered correctly: True
one CRL entry: 35 bytes; 100 entries: 3500 bytes
```

Level 1, sized for a 1% false-positive rate, flags 102 of the 9,900 good TLS certificates, and three more levels correct every mistake. The whole cascade takes 212 bytes, where a CRL listing the same 100 serials takes 3,500.

<details><summary>Full program: the Bloom filter cascade</summary>

```python title="cascade.py"
# A Bloom filter cascade, the idea behind CRLite (a toy for learning).
import hashlib
import math
from der import seq, integer, utctime


def positions(level, serial, m, k):
    for i in range(k):
        d = hashlib.sha256(f"{level}/{i}/{serial}".encode()).digest()
        yield int.from_bytes(d[:8], "big") % m


def bloom(level, items, rate):                 # sized for a false-positive rate
    m = math.ceil(-len(items) * math.log(rate) / math.log(2) ** 2)
    k = max(1, round(m / len(items) * math.log(2)))
    return level, m, k, {p for s in items for p in positions(level, s, m, k)}


def member(f, s):
    level, m, k, bits = f
    return all(p in bits for p in positions(level, s, m, k))


def is_revoked(cascade, s):                    # first level that says "absent"
    for depth, f in enumerate(cascade):
        if not member(f, s):
            return depth % 2 == 1
    return len(cascade) % 2 == 1


serials = range(10_000)
revoked = set(sorted(serials, key=lambda s: hashlib.sha256(b"%d" % s).digest())[:100])
cascade, include, exclude = [], revoked, set(serials) - revoked
while include:
    f = bloom(len(cascade) + 1, include, 0.01 if not cascade else 0.05)
    cascade.append(f)
    wrong = {s for s in exclude if member(f, s)}   # false positives
    print(f"level {f[0]}: {len(include):4} entries, {f[1]:4} bits, "
          f"k = {f[2]}, {len(wrong):3} false positives")
    include, exclude = wrong, include

bits = sum(f[1] for f in cascade)
print("total:", bits, "bits =", math.ceil(bits / 8), "bytes")
print("every serial answered correctly:",
      all(is_revoked(cascade, s) == (s in revoked) for s in serials))
entry = seq(integer(2**127 - 1), utctime("250315120000Z"))
print("one CRL entry:", len(entry), "bytes; 100 entries:", 100 * len(entry), "bytes")
```

</details>

| Method | Latency | Privacy | Freshness | When the source is unreachable |
|---|---|---|---|---|
| CRL | high | good | periodic | fail open |
| OCSP | medium | poor | real time | fail open |
| Stapling | low | good | per response | fail open |
| Must-Staple | low | good | per response | fail closed |
| CRLite | none | best | per update | fail closed |

<Quiz id="q6" />

## Pinning, CAA and name constraints {#restricting-cas}

Any trusted certificate authority can issue for any name. Three mechanisms try to narrow that.

**Pinning.** HTTP Public Key Pinning (HPKP, RFC 7469) let a site send a header listing the fingerprints of keys its chain must contain, which browsers remembered for a set time. It worked against rogue CAs, but a site that lost its pinned keys, or an attacker who briefly controlled a site and set hostile pins, could lock visitors out for the whole pin lifetime. Chrome announced its intent to remove HPKP in 2017, deprecated it in Chrome 67 in 2018 and removed it in 2019. Pinning survives inside apps that ship with their own pins and can update them.

**CAA.** A Certification Authority Authorization record (RFC 8659) is a DNS record naming the CAs allowed to issue for a domain. A CAA record at `example.com.` with the value `0 issue "letsencrypt.org"` says that only Let's Encrypt may issue for example.com. The Baseline Requirements oblige every publicly trusted CA to check CAA before issuing and to refuse if it is not listed. It cannot stop a CA that ignores the rule or has been broken into, but it keeps an honest CA from being tricked.

**Name constraints.** The Name Constraints extension in an X.509 certificate for a CA limits the names that CA may vouch for. A company's internal CA constrained to corp.example.com can issue for wiki.corp.example.com, and a certificate it issues for www.google.com fails path validation in every client that enforces the extension. Name constraints would let organisations run their own CAs safely, but they are little used.

<Quiz id="q7" />

## The weakest link {#weakest-link}

The structural weakness of the web PKI is that trust is not scoped. A browser that trusts about 150 roots trusts every one of them, and their intermediates, to issue for every domain. An attacker needs to fool or break only one CA, so the system is as strong as its weakest CA, as Ross Anderson's *Security Engineering* puts it. A rough model shows the effect: if each of 150 independent roots had a 1 in 1,000 chance of a serious failure in a year, the chance that at least one fails is

$$
1 - 0.999^{150} \approx 0.139,
$$

about 14% a year, even though each CA on its own looks very safe.

History supplies the cases.

| Year | CA | What happened | Outcome |
|---|---|---|---|
| 2011 | DigiNotar | attackers broke in and issued over 500 fraudulent TLS certificates, including one for *.google.com, used to intercept the Gmail of about 300,000 users in Iran | removed from trust stores within weeks; the company went bankrupt |
| 2011 | Comodo | an RA was compromised and issued fake TLS certificates for addons.mozilla.org, login.yahoo.com and other sites | caught and revoked quickly |
| 2015 | CNNIC | an intermediate it gave to MCS Holdings in Egypt issued unauthorised TLS certificates for Google domains | Google and Mozilla removed CNNIC; Microsoft and Apple did not |
| 2015 to 2017 | Symantec | over 30,000 mis-issued TLS certificates, including test ones for google.com | Chrome and Firefox distrusted it in stages over about 18 months; the business was sold to DigiCert |

Beyond break-ins and carelessness, a government can compel a certificate authority in its jurisdiction to issue for interception. Certificate Transparency makes such a certificate visible, and **multi-perspective validation**, in which the CA runs the domain challenge from several network locations, defeats an attacker who hijacks routes near a single vantage point.

Market incentives push the wrong way. CAs compete on price and convenience, a strict CA loses customers to a lax one, and the harm from a lax CA falls on everyone. The Baseline Requirements set a floor, and browsers enforce it by removing CAs that fall below it. The defence is layered: Certificate Transparency, CAA, multi-perspective validation, name constraints, short-lived TLS certificates (a stolen key is useful only until notAfter) and audits by the browser vendors' root programmes.

<Quiz id="q8" />

## A last exercise {#last-exercise}

A server for shop.example sends two X.509 certificates. $C_0$ has subject CN=shop.example, SAN shop.example and www.shop.example, validity 1 March 2025 to 30 May 2025, issuer "Inter A", and the CA flag false. $C_1$ has subject "Inter A", issuer "Root Z", the CA flag true with keyCertSign, and validity to 2027. Root Z is in the client's trust store and all signatures verify. Decide each case: (a) www.shop.example on 15 April 2025; (b) shop.example on 2 June 2025; (c) api.shop.example on 15 April 2025; (d) case (a) again, but $C_1$ has the CA flag false. How long is $C_0$ valid?

> [!SOLUTION] Show solution
> 1. The client builds the path $C_0, C_1$, Root Z, since the issuer of $C_0$ is the subject of $C_1$ and the issuer of $C_1$ is the trusted root.
> 2. (a) Every signature verifies, 15 April 2025 lies inside both validity periods, $C_1$ is a CA allowed to sign X.509 certificates, and www.shop.example is in the SAN. The chain is valid.
> 3. (b) 2 June 2025 is after the notAfter of $C_0$, so the validity check fails on $C_0$.
> 4. (c) api.shop.example is not in the SAN, and the SAN holds no wildcard, so the name check fails on $C_0$. The common name does not rescue it.
> 5. (d) The Basic Constraints check fails on $C_1$: an X.509 certificate without the CA flag may not sign others, however valid its signature.
> 6. From 1 March to 30 May 2025 is
>
>    $$
>    31 + 30 + 29 = 90 \text{ days}
>    $$
>
>    counting the rest of March, all of April and May up to the 30th.

The weakest-link problem has a second line of defence that this chapter only touched: making every TLS certificate public so that mis-issuance cannot stay hidden. [Certificate Transparency, other trust models and Let's Encrypt](/certificate-transparency-and-lets-encrypt) builds it from the Merkle trees of the hash chapters.

## Sources {#sources}

- Cooper and colleagues, RFC 5280, "Internet X.509 Public Key Infrastructure Certificate and CRL Profile", 2008, the internet profile of the X.509 certificate.
- ITU-T Recommendation X.690, "ASN.1 encoding rules: Specification of Basic Encoding Rules (BER), Canonical Encoding Rules (CER) and Distinguished Encoding Rules (DER)", 2021.
- Josefsson and Leonard, RFC 7468, "Textual Encodings of PKIX, PKCS, and CMS Structures", 2015.
- Moriarty and colleagues, RFC 7292, "PKCS #12: Personal Information Exchange Syntax", 2014.
- Nystrom and Kaliski, RFC 2986, "PKCS #10: Certification Request Syntax Specification", 2000.
- Moriarty and colleagues, RFC 8017, "PKCS #1: RSA Cryptography Specifications", 2016.
- Santesson and colleagues, RFC 6960, "X.509 Internet Public Key Infrastructure Online Certificate Status Protocol (OCSP)", 2013, for the status of one X.509 certificate.
- Eastlake, RFC 6066, "Transport Layer Security (TLS) Extensions: Extension Definitions", 2011 (section 8).
- Hallam-Baker, RFC 7633, "X.509v3 Transport Layer Security (TLS) Feature Extension", 2015.
- Evans, Palmer and Sleevi, RFC 7469, "Public Key Pinning Extension for HTTP", 2015; Palmer, "Intent to Deprecate and Remove: Public Key Pinning", blink-dev, 2017.
- Hallam-Baker and colleagues, RFC 8659, "DNS Certification Authority Authorization (CAA) Resource Record", 2019.
- CA/Browser Forum, "Baseline Requirements for the Issuance and Management of Publicly-Trusted TLS Server Certificates".
- Mozilla, "Mozilla Root Store Policy".
- Larisch and colleagues, "CRLite: A Scalable System for Pushing All TLS Revocations to All Browsers", IEEE S&P 2017.
- Felt and colleagues, "Rethinking Connection Security Indicators", SOUPS 2016.
- Thompson and colleagues, "The Web's Identity Crisis: Understanding the Effectiveness of Website Identity Indicators", USENIX Security 2019.
- Anderson, *Security Engineering*, 3rd edition, Wiley, 2020.
- Boneh and Shoup, *A Graduate Course in Applied Cryptography*, 2023.
- Fox-IT, "Black Tulip: Report of the investigation into the DigiNotar Certificate Authority breach", 2012.
- Let's Encrypt, "DST Root CA X3 Expiration (September 2021)", 2021.
