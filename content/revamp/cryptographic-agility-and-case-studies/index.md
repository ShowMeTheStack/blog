---
title: "Cryptographic Agility: Case Studies, Identifiers and Negotiation"
slug: "cryptographic-agility-and-case-studies"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why every cryptographic algorithm eventually has to be replaced, what the retirements of DES, MD5, SHA-1, RC4 and early TLS teach about doing it, and how algorithm identifiers and authenticated negotiation make a replacement possible without opening the door to JWT confusion and downgrade attacks."
tags: [cryptography, crypto-agility, des, aes, md5, sha-1, rc4, tls, oid, jwt, downgrade-attacks]
series: "cryptography"
series_order: 74
teaches: [crypto-agility, crypto-primitive-lifetimes, crypto-migration-obstacles, crypto-des-to-aes-transition, crypto-rogue-ca-certificate, crypto-flame-forgery, crypto-sha1-retirement, crypto-tls10-prf, crypto-tls-version-sunset, crypto-rc4-retirement, crypto-deprecation-gap, crypto-object-identifiers, crypto-iana-code-points, crypto-stored-algorithm-identifiers, crypto-jwt-alg-none, crypto-jwt-algorithm-confusion, crypto-algorithm-allowlist, crypto-tls-negotiation-unbundling, crypto-authenticated-negotiation]
mentions: [triple-des, meet-in-the-middle, des-key-search, block-size-birthday-bound, chosen-prefix-collision, md5-sha1-breaks, crypto-birthday-attack, crypto-rc4-biases, crypto-hmac, crypto-asn1-der-pem, crypto-x509-certificate, crypto-heartbleed, crypto-beast, crypto-crime-breach, crypto-poodle, crypto-freak, crypto-logjam, crypto-tls13-cipher-suites, crypto-tls13-named-groups, crypto-tls13-signature-schemes, crypto-tls13-finished, crypto-tls13-certificate-verify, crypto-tls-downgrade-protection, crypto-hybrid-key-exchange, crypto-ml-kem, crypto-ml-dsa]
prerequisites: [feistel-networks-and-des, block-ciphers-and-spn, sha-2-sha-3-and-modern-hashes, certificates-and-pki, tls-1-3-handshake, tls-1-3-records-suites-and-resumption, tls-in-practice-and-historical-attacks]
merged_from: []
---

In RFC 7696, the IETF's guidance on algorithm agility, Russ Housley starts from a plain observation: cryptographic algorithms age and weaken over time. Every algorithm deployed today will have to be replaced one day, and the replacement is usually harder than the original deployment was. This chapter looks at how earlier replacements went, for DES, MD5, SHA-1, RC4 and the old versions of TLS. It then turns to the two mechanisms that make a replacement possible at all, algorithm identifiers and negotiation, and to the attacks that appear when either one is built carelessly.

## Algorithms wear out {#lifetimes}

A block cipher or a hash function sits underneath everything else: digital certificates, disk encryption, software updates, payment cards. It behaves like infrastructure, with one dangerous difference. A cracked bridge sags and a failing disk reports errors, but a broken cipher keeps producing ciphertext that looks exactly as before. The system silently stops protecting anything, and nobody notices unless someone publishes the break.

Three primitives show how long a useful life lasts.

- **DES** was published by the National Bureau of Standards, NIST's predecessor, as FIPS 46 in 1977. A purpose-built machine recovered a DES key in 1998, and NIST withdrew the standard in 2005, $2005 - 1977 = 28$ years after it appeared.
- **MD5** was published as RFC 1321 in 1992. Collisions were announced in 2004, and in 2008 researchers used them to forge a certificate authority, $2008 - 1992 = 16$ years after publication.
- **SHA-1** was published in 1995. Its first public collision came in 2017, the same year the browsers finished rejecting SHA-1 in TLS certificates, $2017 - 1995 = 22$ years after publication.

![Three horizontal timeline bars on a common time axis from the mid-1970s to the mid-2020s. DES is dark from 1977 to 1998 and light from 1998 to 2005. MD5 is dark from 1992 to 2008, with a diamond at 2004 for the first collisions, and light from 2008 to 2012. SHA-1 is dark from 1995 to 2017, with a diamond at 2005 for the first attack on paper, and light from 2017 onwards, labelled still in Git. A legend explains dark as in service, light as broken but lingering, and the diamond as the first published attack.](figures/lifetimes.svg)

*Figure 1. Three lifetimes. The light part of each bar is the time an algorithm stayed in use after its practical break.*

The **lifetime** of a primitive runs from its publication until it is broken in practice and removed everywhere. The two events at the end are years apart. A practical break starts the migration, and removal from the last system that uses the algorithm ends it. Measuring a lifetime to the first theoretical attack, or even to the practical break, makes migrations look shorter than they are. A Microsoft certificate authority was still signing with MD5 in 2012, as the [MD5 story](#md5) shows, and SHA-1 still names every object in most Git repositories.

**Public keys age by size.** The life of RSA, Diffie-Hellman and DSA keys is set by progress on factoring and discrete logarithms, so the key length that counts as safe keeps rising. A 512-bit RSA modulus, RSA-155, was factored in 1999, and a 768-bit one in 2009. No 1024-bit modulus has been factored in public, but the margin is shrinking: the 862-bit RSA-260 fell in September 2026. NIST stopped allowing 1024-bit RSA signatures after 2013, because such keys give only about 80 bits of security. Beyond factoring lies a larger threat. A large quantum computer running Shor's algorithm would break RSA and elliptic-curve keys of every size, which is why the migration described in [post-quantum migration in practice](/post-quantum-migration-in-practice) has already begun.

## Why migrations take years {#slow-migrations}

Five structural problems make replacing an algorithm slow.

1. **The long tail.** Firmware, smart cards, hardware tokens, payment terminals, industrial controllers and air-gapped networks are updated only every several years, and some are never updated.
2. **Both ends must move.** In a two-party protocol a server can drop an old algorithm only when every client it serves supports a new one. One laggard blocks enforcement for everyone.
3. **Hidden dependencies.** Algorithms are buried in libraries, network stacks, hardware security modules and cloud key services. Someone has to find them before anyone can replace them, so the first phase of every migration is discovery.
4. **Trust anchors.** Root certificates are built into operating systems and browsers, and a root cannot be rotated quietly: the vendor must ship the new root to every device before the old one expires. When a CA is compromised, as DigiNotar was in 2011, vendors have had to push emergency updates to their trust stores.
5. **Performance.** Replacements can be larger or slower. A post-quantum ML-DSA-44 signature takes 2420 bytes, 34 to 38 times the 64 to 72 bytes of an ECDSA signature on P-256, and a post-quantum ML-KEM-768 key-exchange value takes 1184 bytes against 32 for X25519. Protocols designed around small values may lack room.

**What a forced rotation costs.** In April 2014 the [Heartbleed bug](/tls-in-practice-and-historical-attacks#heartbleed) in OpenSSL let anyone read server memory, possibly including private keys. Operators had to patch their servers, then revoke and reissue their TLS certificates, within weeks. That was an implementation bug with a simple fix. A broken primitive would need the same rotation and also a new algorithm in every implementation, every protocol and every stored ciphertext or signature, spread over years, with no single patch to apply. Agility is best understood as insurance: a small, steady premium (an abstraction layer, configuration options, tests of the alternative code paths) paid against a rare but very large loss.

> [!DEFINITION] Cryptographic agility
> A system is **cryptographically agile** if its security-critical algorithms can be replaced without changing the application logic, the wire protocol or the interfaces its users see. In operation this takes four things:
> 1. explicit **algorithm identifiers** in every stored object and every message;
> 2. **negotiation**, so that two peers can agree on an algorithm both of them support;
> 3. an **inventory** of where each algorithm runs;
> 4. a **migration plan** that covers both endpoints and the data already produced under the old algorithm.

Identifiers and negotiation are the subject of the second half of this chapter; inventories and migration plans are covered in the [next one](/hybrid-modes-hpke-and-crypto-inventory).

<Quiz id="q1" />

## DES to AES: a migration that worked {#des-to-aes}

DES had a 56-bit key from the start, and by the late 1990s that key was within reach of [exhaustive search](/feistel-networks-and-des#key-search). Two public demonstrations settled the question. In 1997 the DESCHALL project, thousands of volunteers' computers coordinated over the internet, solved the RSA DES Challenge. The challenge opened on 28 January and the key was found on 17 June, 140 days or about 4.6 months later (DESCHALL's own search ran for about 96 of those days). In July 1998 the Electronic Frontier Foundation's Deep Crack, a machine of custom chips built for under 250,000 US dollars, recovered a DES key in 56 hours.

NIST had already started looking for a successor. It announced the Advanced Encryption Standard effort in January 1997 and issued the formal call that September. Fifteen candidates were accepted in August 1998, and for the next three years they were analysed in public, in open papers and at three AES candidate conferences. On 2 October 2000 NIST chose Rijndael, designed by the Belgian cryptographers Joan Daemen and Vincent Rijmen, and published it as FIPS 197 on 26 November 2001. Every specification, implementation and analysis was public, and the process became the model for later standards competitions.

**Triple DES as a bridge.** AES took years to reach products, and meanwhile many systems moved to [Triple DES](/feistel-networks-and-des#triple-des), which runs DES three times, encrypting, then decrypting, then encrypting again:

$$
C = E_{K_3}\bigl(D_{K_2}(E_{K_1}(P))\bigr).
$$

With two independent keys ($K_3 = K_1$) the key has $2 \times 56 = 112$ bits, and with three it has $3 \times 56 = 168$ bits, but the [meet-in-the-middle attack](/feistel-networks-and-des#double-des) holds the three-key version to about 112 bits of security. The middle decryption is what made the bridge cheap. With $K_1 = K_2 = K_3 = K$,

$$
E_K\bigl(D_K(E_K(P))\bigr) = E_K(P),
$$

which is single DES, so a Triple DES device could still talk to a DES device through the same hardware and the same interfaces. Triple DES runs about three times slower than DES, and it carried the payment industry for about a decade. What finally retired it was its 64-bit block. In 2016 the [Sweet32 attack](/block-ciphers-and-spn#birthday) collected the ciphertext collisions that a 64-bit block makes likely after about $2^{32}$ blocks and recovered secret cookies from long TLS connections. That pushed Triple DES out of TLS, and NIST disallows it for encryption after 2023.

> [!NOTE] Why this migration succeeded
> Three things carried the move from DES to AES: an open competition whose result everyone could trust, a backward-compatible bridge in Triple DES, and high economic stakes, since banks and governments could not keep running on a cipher anyone could break. Today's post-quantum plans follow the same template: an open NIST competition, hybrid schemes as the bridge, and the urgency that comes from data recorded today being decrypted later.

<Quiz id="q2" />

## MD5 and the rogue certificate authority {#md5}

The [hash chapter](/sha-2-sha-3-and-modern-hashes#md5-sha1) covered how MD5 collisions are found; the interest here is how long MD5 stayed in service afterwards. In 2004 Xiaoyun Wang, Dengguo Feng, Xuejia Lai and Hongbo Yu announced collisions for MD4, MD5, HAVAL-128 and RIPEMD. Their first MD5 collision needed roughly one hour on a cluster of IBM p690 machines, and within two years Vlastimil Klíma's refinements found one in under a minute on a notebook. These were identical-prefix collisions: two messages that start the same way and differ only in a few blocks the attacker computes. In 2007 Marc Stevens, Arjen Lenstra and Benne de Weger made **chosen-prefix** collisions practical. The attacker picks two different starts $P \ne P'$ and computes suffixes $S$ and $S'$ with $H(P \,\|\, S) = H(P' \,\|\, S')$.

A chosen prefix is exactly what a forger of X.509 certificates needs, because a signature covers only the digest of what is signed. In December 2008 a team from CWI Amsterdam, EPFL and TU Eindhoven, together with Alexander Sotirov and Jacob Appelbaum, used one against RapidSSL, a commercial certificate authority that still signed with MD5.

1. They prepared two to-be-signed bodies: one for an ordinary server certificate, and one for a certificate authority in a name of their choice. The collision blocks sat inside the RSA modulus of the server's public key, where random-looking bytes raise no suspicion.
2. RapidSSL filled in the serial number and the validity period itself, and both lie in the part that must collide, so the team had to predict the values RapidSSL would use at the moment of issue.
3. They submitted one ordinary signing request. RapidSSL signed the server's body, and since both bodies had the same MD5 digest, the signature was valid on the rogue certificate authority's body as well.

The collision search ran on about 200 PlayStation 3 consoles. The result was a rogue certificate authority that every browser trusted and that could vouch for any domain.

![Two to-be-signed bodies side by side. The left one, for a server certificate, holds the serial and validity chosen by the CA, the name shop.example, CA set to no, and a public key containing the collision blocks. The right one, for the rogue certificate authority, holds the same serial and validity, the name Rogue CA, CA set to yes, and its own collision blocks. An arrow from each goes down into an MD5 box, and both MD5 boxes point to a single box reading same digest. From there one arrow leads to the signature over that digest, which is valid on both bodies.](figures/rogue-ca.svg)

*Figure 2. The rogue CA. The CA signs a digest, so one signature serves both bodies once their digests collide.*

The program below plays the same game with MD5 cut to 24 bits, so that a generic [birthday search](/hash-functions-and-merkle-damgard#birthday-attack) finds a chosen-prefix collision quickly. The CA's toy RSA key signs the digest of the harmless body, and the same signature verifies on the rogue one. It is a toy for learning; real certificate authorities use SHA-256 through vetted libraries.

```python title="rogue_ca_toy.py"
# A rogue CA in miniature: a chosen-prefix collision of a 24-bit hash lets one
# CA signature cover two certificates. For learning only; real CAs use SHA-256.
import hashlib

assert hashlib.md5(b"abc").hexdigest() == "900150983cd24fb0d6963f7d28e17f72"  # RFC 1321
def h24(data):                            # MD5 cut to 24 bits, so collisions are cheap
    return int.from_bytes(hashlib.md5(data).digest()[:3], "big")

site = b"CN=shop.example CA=no serial="   # the request the CA will sign
rogue = b"CN=Rogue CA CA=yes serial="     # the certificate the attacker wants
seen_site, seen_rogue, i = {}, {}, 0
while True:                               # birthday search across the two prefixes
    a, b = site + b"%d" % i, rogue + b"%d" % i
    seen_site[h24(a)], seen_rogue[h24(b)] = a, b
    i += 1
    if h24(a) in seen_rogue or h24(b) in seen_site:
        break
x = h24(a) if h24(a) in seen_rogue else h24(b)
good, bad = seen_site[x], seen_rogue[x]
p, q, e = 2**127 - 1, 2**89 - 1, 65537    # the CA's toy RSA key (two Mersenne primes)
n, d = p * q, pow(e, -1, (p - 1) * (q - 1))
sig = pow(h24(good), d, n)                # the CA signs only the harmless body
print("tries per prefix:", i, " shared digest:", hex(x))
print(good.decode(), "|", bad.decode())
print("CA signature verifies on the rogue body:", pow(sig, e, n) == h24(bad))
```

```text id="rogue-out"
tries per prefix: 4429  shared digest: 0x706792
CN=shop.example CA=no serial=721 | CN=Rogue CA CA=yes serial=4428
CA signature verifies on the rogue body: True
```

With $k$ tries per prefix there are $k^2$ pairs to compare, so a 24-bit digest needs about $k = \sqrt{2^{24}} = 2^{12} = 4096$ tries, close to the 4429 this run used. For the full 128-bit MD5 digest the same generic search would cost about $2^{64}$ tries per prefix, which is why the real attack needed Stevens's differential methods rather than brute force.

**Flame.** After the rogue CA the public web CAs abandoned MD5, but MD5 signing survived elsewhere. In 2012 the Flame espionage malware carried a code-signing credential that chained to Microsoft's root. It came from a Microsoft certificate authority for Terminal Server licensing that still signed with MD5, and the attackers had forged it with a new chosen-prefix collision attack that no one had published, as Stevens later showed by analysing the forged X.509 certificate alone. Flame used the forgery to impersonate Windows Update on local networks: an infected machine posed as the network's web proxy (through WPAD) and served signed malware to its neighbours as if it were an update. Microsoft's own update servers were never compromised. An algorithm is retired only when the last signer stops using it, and one forgotten CA was enough.

**HMAC-MD5 is a different case.** [HMAC](/macs-and-hmac#hmac) does not rely on collision resistance, and no attack on HMAC-MD5 comes close to being practical, so RFC 6151 (2011) did not call for its urgent removal. New designs should still avoid it, but an inventory that ranks HMAC-MD5 alongside MD5 signatures on digital certificates gets its priorities wrong.

<Quiz id="q3" />

## SHA-1 and SHAttered {#sha1}

SHA-1 had the longest warning of any hash. In 2005 Wang, Yiqun Lisa Yin and Hongbo Yu published a collision attack costing about $2^{69}$ SHA-1 computations, far below the $2^{80}$ of a generic birthday search, and later that year Wang, Andrew Yao and Frances Yao announced an improvement to about $2^{63}$. Neither attack was run. The first actual collision, SHAttered, was announced by Google and CWI Amsterdam in February 2017: two PDF files with the same SHA-1 digest that display different content. It took about $2^{63.1} \approx 9.885 \times 10^{18}$ SHA-1 compressions, run as about 6,500 CPU-years for the first phase and 100 GPU-years for the second.

The often-quoted price of 110,000 US dollars is the paper's estimate for the GPU phase alone, on rented cloud machines with 4 GPUs each at a spot price of 0.5 dollars per machine-hour. With 8766 hours in a year,

$$
\frac{100 \times 8766 \times 0.5}{4} = 109{,}575 \text{ dollars}.
$$

The browsers moved before the collision existed. Microsoft, Google, Mozilla and Apple phased out SHA-1 in TLS certificates step by step, finishing in 2017, when Chrome 56 (January 2017) and Firefox 52 stopped accepting them. SHA-1 lingered for years in code signing, corporate applications and version control. Git names every object by its SHA-1 digest. Git 2.29 (October 2020) added experimental SHA-256 repositories, Git 2.42 (2023) removed the experimental label, and SHA-256 is planned as the default for new repositories in Git 3.0, which has not been released as of December 2026. Six years after SHA-256 support appeared, almost every repository still uses SHA-1, because every existing object, tool and hosting service has to follow.

<Quiz id="q4" />

## Retiring TLS 1.0, TLS 1.1 and RC4 {#protocol-sunsets}

**TLS 1.0 and 1.1.** TLS 1.0 (RFC 2246, January 1999) was a modest revision of SSL 3.0, and TLS 1.1 (RFC 4346, April 2006) repaired only part of what was wrong. TLS 1.0 kept the predictable CBC initialisation vectors that [BEAST](/tls-in-practice-and-historical-attacks#beast) exploited in 2011, which TLS 1.1 fixed. Both still use MAC-then-encrypt CBC, the construction behind [padding-oracle attacks](/tls-in-practice-and-historical-attacks#padding-oracles) such as POODLE (2014, against SSL 3.0), and their optional compression enabled [CRIME](/tls-in-practice-and-historical-attacks#crime-breach) (2012). Neither supports AEAD ciphers, which arrived only with TLS 1.2 (RFC 5246). Their key derivation contains an early hedge between two hash functions. The pseudorandom function cuts the secret $S$ into two halves $S_1$ and $S_2$ (sharing the middle byte when the length is odd) and XORs two output streams:

$$
\begin{aligned}
\mathrm{PRF}(S, \ell, s) = {}&\mathrm{P\_MD5}(S_1, \ell \,\|\, s)\\
&\oplus \mathrm{P\_SHA1}(S_2, \ell \,\|\, s).
\end{aligned}
$$

Here $\ell$ is a label such as "master secret", $s$ is a seed built from the two hello randoms, and each $\mathrm{P\_hash}$ is a chain of HMAC calls with that hash. The intent was that the output stays unpredictable as long as either stream does, so that a weakness in MD5 alone would not expose the keys.

The retirement was coordinated. On 15 October 2018 Apple, Google, Microsoft and Mozilla announced together that they would remove TLS 1.0 and 1.1, with Firefox's removal planned for March 2020, about 17 months later. Google reported that 0.5% of Chrome's HTTPS connections used one of the two versions, and Mozilla counted 0.1% for TLS 1.1. The pandemic delayed the change by a few months, and Firefox 78 (June 2020) and Chrome 84 (July 2020) completed it, with Safari and Edge following the same year. The IETF then published RFC 8996 in March 2021, which moved both versions to Historic status and deprecated DTLS 1.0 as well.

Three things made this sunset work. The version is negotiated, so a client without TLS 1.0 falls back cleanly to TLS 1.2 with any server that supports it. The legacy share was small, and it had been measured. And the four browser vendors shared the incentive and published one timeline long in advance. Retiring something this widely used takes exactly that: a coalition of the large implementers and a long, public schedule.

**RC4.** Ron Rivest designed RC4 in 1987, its source was leaked anonymously to a mailing list in September 1994, and for two decades it was the workhorse stream cipher of SSL and TLS, valued for its speed and tiny code. Its keystream is biased, as the [stream cipher chapter](/lfsrs-rc4-and-stream-cipher-security#rc4-attacks) showed. In 2001 Mantin and Shamir found that the second output byte is zero with probability about $2/256$, twice the $1/256$ of a random byte. In 2013 AlFardan, Bernstein, Paterson, Poettering and Schuldt mapped the biases across the first 256 keystream bytes and recovered a cookie that TLS had encrypted in about $2^{28}$ to $2^{32}$ separate connections. The Bar Mitzvah attack of 2015 lowered the cost again. RFC 7465 prohibited RC4 in TLS in February 2015, and the major browsers removed it in early 2016. No single dramatic break ended RC4; the biases added up, and speed gives no protection against statistics gathered at scale.

**The pattern.** The table lists when each algorithm or protocol entered use, when it was formally retired, and what triggered the move.

| Algorithm | In use from | Retired | Trigger |
|---|---|---|---|
| DES | 1977 | 2005 (FIPS withdrawn) | Deep Crack, 1998 |
| Triple DES in TLS | 1995 | 2016 to 2023 | Sweet32, 2016 |
| RC4 in TLS | 1995 | 2015 (RFC 7465) | AlFardan et al., 2013 |
| MD5 signatures | 1992 | 2008 to 2012 | collisions 2004, rogue CA 2008 |
| HMAC-MD5 | 1992 | still in use | no practical attack |
| SHA-1 signatures | 1995 | 2017 (browsers) | SHAttered, 2017 |
| SSL 3.0 | 1996 | 2015 (RFC 7568) | POODLE, 2014 |
| TLS 1.0 | 1999 | 2020 to 2021 | browser sunset, RFC 8996 |
| TLS 1.1 | 2006 | 2020 to 2021 | browser sunset, RFC 8996 |
| RSA-1024 | 1990s | 2013 (SP 800-131A) | estimated factoring cost |
| NIST P-192 | 1999 | 2013 (SP 800-131A) | about 96-bit security, below the 112-bit floor |

Once a practical attack was public, formal retirement followed within a few years: 1 year for SSL 3.0, 2 for RC4, 7 for DES. Measured from the first published weakness, the gaps grow: MD5 was still signing for a Microsoft certificate authority 8 years after the collisions of 2004, and SHA-1 stayed in service for 12 years between its first attack on paper and SHAttered. Agility exists to shrink both gaps.

<Quiz id="q5" />

## Naming the algorithm: OIDs and registries {#identifiers}

A receiver can process a signature, a ciphertext or a key only if it knows which algorithm produced it. Labels also answer the question asked when an algorithm breaks: which of our data and messages use it? Two numbering systems supply them.

**Object identifiers.** ASN.1 and X.509 name algorithms by object identifiers (OIDs), sequences of integers in a global tree. Each arc is assigned by the authority that owns the node above it, so every OID is unique, and each one is recorded in a registry. The [chapter on X.509 certificates](/certificates-and-pki#encodings) showed how DER encodes an OID; what matters here is reading one. Figure 3 shows two of them, written as usual with the arcs joined by dots. Most RSA-signed X.509 certificates use the left one, sha256WithRSAEncryption. Read from the top: 1 is ISO, 2 its member bodies, 840 the United States and 113549 RSA Data Security, then 1 for PKCS, 1 more for PKCS #1, and finally 11 for this signature algorithm. NIST keeps its algorithms under the node reached by 2, 16, 840, 1, 101, 3, 4, and AES-256 in GCM mode adds two more arcs below it: 1 for AES and 46 for aes256-GCM.

![Two chains of boxes, read from top to bottom, each headed by its OID in dotted form. The left chain is 1 iso, 2 member-body, 840 us, 113549 rsadsi, 1 pkcs, 1 pkcs-1 and 11 sha256WithRSAEncryption. The right chain is 2 joint-iso-itu-t, 16 country, 840 us, 1 organization, 101 gov, 3 csor, 4 nistAlgorithms, 1 aes and 46 aes256-GCM. Lines join each box to the next one.](figures/oid-tree.svg)

*Figure 3. Two paths through the OID tree. Each box shows the arc number and its name.*

**Code points.** Internet protocols use short numbers kept in IANA registries: TLS cipher suites, groups and signature schemes, JOSE algorithm names, COSE algorithm numbers and IPsec transforms. A new value is added through an RFC or through review by a designated expert, depending on the registry's policy. Open registries are themselves a form of agility, because a new algorithm is deployed by adding a table entry, and code that dispatches through the table needs no change. In TLS 1.3, TLS_AES_128_GCM_SHA256 travels as the two bytes 0x1301, which is 4865 in decimal. A client that offers it agrees to protect records with AES-128-GCM and to run the key schedule with SHA-256, and a server that chooses it commits to the same. The field is 16 bits wide, so there is room for $2^{16} = 65{,}536$ values.

The same discipline works inside one application. The program below stores each digest with the name of its hash, checks the name against an allowlist, and rewrites SHA-1 records as SHA-256 whenever it reads one, which handles requirement 4 of the [definition](#slow-migrations) for data already on disk. Changing the policy means editing two sets. It is a sketch for learning.

```python title="agile_store.py"
# Stored digests that name their algorithm, checked against an allowlist and
# upgraded when read. A sketch for learning; real systems use a vetted library.
import hashlib, hmac

assert hashlib.sha256(b"abc").hexdigest().startswith("ba7816bf")   # FIPS 180-4 example
ALLOWED = {"sha256", "sha3_256"}          # policy lives in one table
LEGACY = {"sha1"}                         # still readable, rewritten on use
PREFERRED = "sha256"

def tag(alg, data):
    return alg + ":" + hashlib.new(alg, data).hexdigest()

def check(record, data):
    alg, _, digest = record.partition(":")
    if alg not in ALLOWED | LEGACY:
        return "rejected", record
    ok = hmac.compare_digest(digest, hashlib.new(alg, data).hexdigest())
    if ok and alg in LEGACY:
        return "upgraded", tag(PREFERRED, data)
    return ("valid" if ok else "corrupt"), record

firmware = b"firmware v1.0"
for record in [tag("md5", firmware), tag("sha1", firmware), tag("sha256", firmware),
               tag("sha3_256", b"other image")]:
    verdict, stored = check(record, firmware)
    print(f"{record[:14]}...  {verdict:8s} -> {stored[:14]}...")
```

```text id="store-out"
md5:79279d0df8...  rejected -> md5:79279d0df8...
sha1:b91968cc0...  upgraded -> sha256:478a38a...
sha256:478a38a...  valid    -> sha256:478a38a...
sha3_256:fdebf...  corrupt  -> sha3_256:fdebf...
```

The MD5 record is refused although its digest is correct, the SHA-1 record is accepted once and replaced, and the record whose digest does not match is reported as corrupt whatever its algorithm.

<Quiz id="q6" />

## JWT: when the attacker writes the label {#jwt}

An identifier is safe only if the receiver treats it as a claim to check. JSON Web Tokens show what happens otherwise. A JWT (RFC 7519, using the signature format of RFC 7515) is three base64url strings joined by dots: a header, a payload and a signature. The header names the algorithm in its `alg` field. The JSON Web Algorithms specification, RFC 7518, defines `HS256` as HMAC-SHA-256 and `RS256` as RSASSA-PKCS1-v1_5 with SHA-256, and it also defines `none` for tokens that carry no protection at all.

**alg none.** In March 2015 Tim McLean reported that several JWT libraries took the algorithm from the token itself. An attacker could take any token, change the payload, set `alg` to `none` and delete the signature, and the library accepted the result. The token decided how it would be checked.

**Algorithm confusion.** The same libraries had a subtler flaw. A server that issues RS256 tokens verifies them with its RSA public key, which anyone can download. If the verifier dispatches on the token's `alg`, an attacker writes `HS256` in the header and computes an HMAC-SHA-256 tag using the bytes of that public key as the secret. The verifier, handed the same public key bytes as its key, computes the same tag and accepts. Nothing tied the key's type to one algorithm.

RFC 8725, the JWT best-practice document of February 2020, gives one fix for both flaws. The verifier fixes its allowlist of algorithms before it reads the token, binds each key to exactly one algorithm, and rejects `none` unless the application really expects unprotected tokens. The two verifiers below differ only in who picks the algorithm.

```python title="jwt_verifiers.py"
def verify_naive(token, key):             # lets the token choose the algorithm
    signed, _, sig = token.rpartition(b".")
    alg = json.loads(unb64(signed.split(b".")[0]))["alg"]
    if alg == "none":
        return True
    if alg == "HS256":
        mac = hmac.new(key, signed, hashlib.sha256).digest()
        return hmac.compare_digest(unb64(sig), mac)
    return alg == "RS256" and rsa_ok(key, signed, sig)

def verify_pinned(token, key):            # the server fixed RS256 in advance
    signed, _, sig = token.rpartition(b".")
    alg = json.loads(unb64(signed.split(b".")[0]))["alg"]
    return alg == "RS256" and rsa_ok(key, signed, sig)
```

<details><summary>Full program: three tokens against both verifiers</summary>

```python title="jwt_confusion.py"
# alg "none" and RS256/HS256 confusion against a naive JWT verifier, and the fix.
# A toy for learning; real services use a vetted JWT library with a fixed algorithm.
import base64, hashlib, hmac, json

def b64(raw):
    return base64.urlsafe_b64encode(raw).rstrip(b"=")

def unb64(text):
    return base64.urlsafe_b64decode(text + b"=" * (-len(text) % 4))

# RFC 7515, Appendix A.1: our HS256 reproduces the published signature.
RFC_KEY = unb64(b"AyM1SysPpbyDfgZld3umj1qzKObwVMkoqQ-EstJQLr_T-"
                b"1qS0gZH75aKtMN3Yj0iPS4hcgUuTwjAzZr1Z9CAow")
RFC_INPUT = (b"eyJ0eXAiOiJKV1QiLA0KICJhbGciOiJIUzI1NiJ9."
             b"eyJpc3MiOiJqb2UiLA0KICJleHAiOjEzMDA4MTkzODAsDQog"
             b"Imh0dHA6Ly9leGFtcGxlLmNvbS9pc19yb290Ijp0cnVlfQ")
RFC_SIG = b"dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"
assert b64(hmac.new(RFC_KEY, RFC_INPUT, hashlib.sha256).digest()) == RFC_SIG

P, Q, E = 2**521 - 1, 2**607 - 1, 65537   # the server's toy RSA key (Mersenne primes)
N = P * Q
D, SIZE = pow(E, -1, (P - 1) * (Q - 1)), (N.bit_length() + 7) // 8
PUBLIC = b64(N.to_bytes(SIZE, "big"))     # anyone may download the public key
SHA256_INFO = bytes.fromhex("3031300d060960864801650304020105000420")

def pkcs1(msg):                           # RSASSA-PKCS1-v1_5 encoding, RFC 8017
    t = SHA256_INFO + hashlib.sha256(msg).digest()
    pad = b"\x00\x01" + b"\xff" * (SIZE - len(t) - 3) + b"\x00"
    return int.from_bytes(pad + t, "big")

def rsa_ok(key, signed, sig):
    n = int.from_bytes(unb64(key), "big")
    return pow(int.from_bytes(unb64(sig), "big"), E, n) == pkcs1(signed)

def verify_naive(token, key):             # lets the token choose the algorithm
    signed, _, sig = token.rpartition(b".")
    alg = json.loads(unb64(signed.split(b".")[0]))["alg"]
    if alg == "none":
        return True
    if alg == "HS256":
        mac = hmac.new(key, signed, hashlib.sha256).digest()
        return hmac.compare_digest(unb64(sig), mac)
    return alg == "RS256" and rsa_ok(key, signed, sig)

def verify_pinned(token, key):            # the server fixed RS256 in advance
    signed, _, sig = token.rpartition(b".")
    alg = json.loads(unb64(signed.split(b".")[0]))["alg"]
    return alg == "RS256" and rsa_ok(key, signed, sig)

def token(alg, claims, sign):
    head = b64(json.dumps({"alg": alg, "typ": "JWT"}).encode())
    signed = head + b"." + b64(json.dumps(claims).encode())
    return signed + b"." + b64(sign(signed))

def rsa_sign(signed):
    return pow(pkcs1(signed), D, N).to_bytes(SIZE, "big")

def hs_forge(signed):                     # the attacker keys HMAC with the public key
    return hmac.new(PUBLIC, signed, hashlib.sha256).digest()

evil = {"sub": "mallory", "admin": True}
tokens = [("RS256 from server", token("RS256", {"sub": "alice"}, rsa_sign)),
          ("alg none", token("none", evil, lambda s: b"")),
          ("HS256, public key", token("HS256", evil, hs_forge))]
for name, t in tokens:
    naive, pinned = verify_naive(t, PUBLIC), verify_pinned(t, PUBLIC)
    print(f"{name:18s} naive: {naive!s:5s}  pinned: {pinned}")
```

</details>

```text id="jwt-out"
RS256 from server  naive: True   pinned: True
alg none           naive: True   pinned: False
HS256, public key  naive: True   pinned: False
```

The naive verifier accepts all three tokens, and the pinned one accepts only the genuine RS256 token. The full program first checks its HMAC against the HS256 example in Appendix A.1 of RFC 7515, and its RSA key is a toy built from two Mersenne primes; real services use a vetted JWT library. Letting a token choose its `alg` is like letting a client choose how the server will authenticate it.

<Quiz id="q7" />

## How TLS negotiates algorithms {#negotiation}

Negotiation is the second requirement of agility, and TLS shows two ways to organise it. Up to TLS 1.2 a single 16-bit cipher suite fixed four choices together: the key exchange, the server's signature algorithm, the bulk cipher, and the hash for the PRF and the MAC. TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, code 0xC02F, means ECDHE key exchange, an RSA signature, AES-128-GCM and SHA-256. Every useful combination needed its own code point, and the registry grew past 300 entries. With small numbers: 4 key exchanges, 3 signature types, 5 ciphers and 2 hashes make $4 \times 3 \times 5 \times 2 = 120$ bundles, while four separate lists need only $4 + 3 + 5 + 2 = 14$ entries.

TLS 1.3 splits the bundle into four independent negotiations, each in its own field or extension of the ClientHello (the [records chapter](/tls-1-3-records-suites-and-resumption#suites) lists the values):

1. the **cipher suite**, which now names only an AEAD and a hash, such as TLS_AES_128_GCM_SHA256;
2. the **key exchange group**, offered in `supported_groups` with key shares in `key_share`: X25519, secp256r1, or the hybrid X25519MLKEM768;
3. the **signature scheme** for CertificateVerify, in `signature_algorithms`, with an optional second list, `signature_algorithms_cert`, for the signatures inside the chain of X.509 certificates (without it, the first list covers both);
4. the **version**, in `supported_versions`. The old version field of the hello is frozen at 0x0303, the value for TLS 1.2, because some middleboxes broke connections that carried a version number they did not recognise.

![Two panels. The upper panel, labelled TLS 1.2, shows one wide box for the suite 0xC02F, TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, with four arrows down to small boxes for key exchange ECDHE, signature RSA, cipher AES-128-GCM and hash SHA-256, all fixed by the one code. The lower panel, labelled TLS 1.3, shows four separate boxes side by side, each with its own list: cipher suite 0x1301 for AES-128-GCM with SHA-256, supported_groups with X25519 and X25519MLKEM768, signature_algorithms with ecdsa_secp256r1_sha256, and supported_versions with TLS 1.3.](figures/suites.svg)

*Figure 4. One bundled code in TLS 1.2 against four independent choices in TLS 1.3.*

The payoff is that a new primitive needs one new code point. Adding the post-quantum ML-KEM to TLS meant registering new key exchange groups, among them X25519MLKEM768 in RFC 10024, without touching the cipher suite or signature registries, and a post-quantum signature needs only a new signature scheme.

## Authenticating the negotiation {#downgrade}

Negotiation happens in the first messages, before any key exists, so a man in the middle can edit the lists. In a **downgrade attack** the attacker deletes the strong options from the client's offer, or alters the server's answer, so that two capable peers settle on something weak. [POODLE](/tls-in-practice-and-historical-attacks#padding-oracles) forced browsers back to SSL 3.0, and [FREAK and Logjam](/tls-in-practice-and-historical-attacks#export-grade) (both 2015) pushed connections onto deliberately weakened export-grade RSA and Diffie-Hellman. TLS 1.3 stacks three defences, which the [handshake chapter](/tls-1-3-handshake#finished) covers in detail.

1. **Finished.** Each side sends a MAC over the hash of the whole transcript, keyed from the key exchange. If anyone changed an offered version, group or suite, the two transcripts differ and the MACs fail. To hide the edit the attacker would have to break the key exchange itself.
2. **The downgrade sentinel.** A TLS 1.3 server that ends up negotiating TLS 1.2 sets the last 8 bytes of its 32-byte ServerHello random, bytes 24 to 31, to `44 4F 57 4E 47 52 44 01`: the ASCII letters DOWNGRD followed by the byte 0x01 (0x00 when it negotiates TLS 1.1 or lower). A TLS 1.3 client that sees these bytes aborts the handshake with an illegal_parameter alert. This stops an attacker who strips `supported_versions` even if that attacker can break a weak TLS 1.2 key exchange, because in the ephemeral TLS 1.2 key exchanges the server signs both randoms (static RSA key exchange gets no such protection).
3. **CertificateVerify.** The server signs the transcript hash with the private key of its server certificate, so rewriting the handshake also requires that private key.

A successful downgrade must therefore break the negotiated key exchange or steal the server's signing key, and an attacker who can do either has no need for a downgrade. The toy handshake below, a model for learning, removes TLS 1.3 from the client's offer. Both checks fire, and either one alone would stop the connection.

```python title="downgrade_toy.py"
# A version downgrade against a toy handshake. The Finished MAC over the transcript
# and the DOWNGRD sentinel in the server random each catch it. For learning only.
import hashlib, hmac

SENTINEL = b"DOWNGRD\x01"                 # RFC 8446, Section 4.1.3
assert SENTINEL.hex() == "444f574e47524401"

def server(hello):                        # a TLS 1.3 server that also speaks 1.2
    version = "1.3" if b"1.3" in hello else "1.2"
    rand = hashlib.sha256(b"server random").digest()[:24]
    rand += SENTINEL if version == "1.2" else bytes(8)
    return version, rand

def finished(key, transcript):            # HMAC over the hash of every message
    return hmac.new(key, hashlib.sha256(transcript).digest(), hashlib.sha256).digest()

key = hashlib.sha256(b"secret from the key exchange").digest()
sent = b"ClientHello versions=1.3,1.2"
for attack in (False, True):
    received = sent.replace(b"1.3,", b"") if attack else sent   # the MITM strips 1.3
    version, rand = server(received)
    same = hmac.compare_digest(finished(key, sent), finished(key, received))
    print(f"attack={attack!s:5} version {version}  sentinel seen: {rand[24:] == SENTINEL!s:5}"
          f"  Finished matches: {same}")
print("sentinel bytes:", SENTINEL.hex(" ").upper())
```

```text id="downgrade-out"
attack=False version 1.3  sentinel seen: False  Finished matches: True
attack=True  version 1.2  sentinel seen: True   Finished matches: False
sentinel bytes: 44 4F 57 4E 47 52 44 01
```

The rule behind all three defences applies to any protocol: every negotiated choice must end up inside the keys or inside an authenticated transcript.

<Quiz id="q8" />

## A last exercise {#last-exercise}

A company's firmware update format, designed in 2015, is a 32-byte SHA-256 digest of the image followed by a 64-byte ECDSA P-256 signature over the digest. Each device checks the signature with a public key stored in its boot ROM. Measure the format against the four requirements of agility, and sketch a version 2 that could later move to the post-quantum signature ML-DSA-44, whose signatures take 2420 bytes.

> [!SOLUTION] Show solution
> 1. **Identifiers.** The format has none: the device assumes SHA-256 and ECDSA because the lengths happen to fit. Version 2 starts with a format version number and gives each signature an algorithm code (from a registry the company controls, or a standard OID) and a length field, so a 2420-byte signature fits as easily as a 64-byte one.
> 2. **Negotiation.** An update is a stored object with no live conversation, so nothing is negotiated on the wire. Its counterpart is an allowlist in the device: the boot code accepts only the algorithm codes it was built to trust. During the transition an image carries two signatures, one ECDSA and one ML-DSA, and each device checks the ones on its list.
> 3. **Inventory.** The company must know which device models, boot ROM revisions and signing services handle the format, including the hardware security module that holds the signing key.
> 4. **Migration.** A key burned into ROM cannot change, so the plan needs a second trust anchor, an ML-DSA public key, shipped in a new ROM revision or a protected updatable key slot long before ECDSA is retired. Images signed only with ECDSA also need a cut-off date after which updated devices refuse them, or an attacker could keep serving them.
