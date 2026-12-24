---
title: "Certificate Transparency, Other Trust Models and Let's Encrypt"
slug: "certificate-transparency-and-lets-encrypt"
date: "2026-12-24"
updated: "2026-12-24"
description: "How public Merkle-tree logs make every TLS certificate visible, how the Web of Trust, trust on first use, DANE and Key Transparency place trust elsewhere, and how Let's Encrypt and the ACME protocol made certificates free and automatic."
tags: [cryptography, pki, certificate-transparency, merkle-tree, web-of-trust, tofu, dane, key-transparency, acme, lets-encrypt]
series: "cryptography"
series_order: 43
teaches: [crypto-certificate-transparency, crypto-ct-signed-tree-head, crypto-signed-certificate-timestamp, crypto-ct-inclusion-proof, crypto-ct-consistency-proof, crypto-ct-split-view, crypto-ct-monitors-and-auditors, crypto-web-of-trust, crypto-tofu, crypto-dane, crypto-key-transparency, crypto-decentralised-identity, crypto-lets-encrypt, crypto-acme, crypto-acme-challenges, crypto-domain-validation-attacks]
mentions: [crypto-merkle-tree, crypto-merkle-inclusion-proof, crypto-merkle-domain-separation, crypto-x509-certificate, crypto-certificate-authority, crypto-revocation, crypto-ocsp-stapling, crypto-dnssec, crypto-ed25519, crypto-post-quantum-signatures]
prerequisites: [certificates-and-pki, applications-of-hash-functions, digital-signatures-and-rsa-signatures, eddsa-and-ed25519]
merged_from: []
---

The [previous chapter](/certificates-and-pki) ended at the weak point of the web's public-key infrastructure. A browser trusts more than a hundred certificate authorities, and any one of them can issue a TLS certificate for any domain name. In 2011 an intruder inside the Dutch authority DigiNotar issued a certificate for google.com, and it was used to intercept the mail of users in Iran for weeks before anyone noticed. The whole system is only as strong as its weakest authority.

This chapter covers Certificate Transparency, which makes every TLS certificate public so that a wrong one is seen; the trust models that place trust elsewhere; and Let's Encrypt with its protocol ACME, which made certificates free and automatic. The Python programs are small models written for learning; real systems use vetted libraries.

## Making every TLS certificate public {#ct-idea}

Certificate Transparency (CT) was designed at Google by Ben Laurie and Adam Langley after the DigiNotar break-in and published as RFC 6962 in 2013. Its goal is limited and precise. It does not stop a certificate authority from issuing a bad TLS certificate. It makes sure that every certificate a browser accepts has been written into public logs, so a mis-issued one cannot stay hidden.

The owner of example.com can then search the logs and see every TLS certificate any authority has issued for that name. If one appears that the owner never asked for, the owner revokes it and reports it, and the browser makers investigate the authority, which risks removal from the browsers' trust stores. This is the accountability principle behind CT: instead of preventing every mistake, the system guarantees that mistakes are detected and that someone answers for them. The deterrent is the loss of trust.

Browsers enforce the rule. Since 2018 Chrome has refused new TLS certificates that lack evidence of logging in several independent logs, two or three depending on how long the certificate is valid, and Safari applies a similar policy. Figure 1 shows who takes part.

![Six boxes in three rows. Left column, top to bottom: certificate authority, web server, browser (checks SCTs). Right column: CT log (Merkle tree, STH), monitor (watches names), domain owner. Arrows: the authority sends a precertificate to the log and gets an SCT back; the authority gives the server the TLS certificate with its SCTs; the server sends both to the browser in the TLS handshake. The log feeds new entries to the monitor, which alerts the domain owner. A diagonal arrow from the log goes to an auditor box in the middle, which checks proofs.](figures/ct-ecosystem.svg)

*Figure 1. Who takes part in CT. Issuing goes down the left, watching goes down the right.*

The certificate authority sends each new TLS certificate to logs and gets a signed receipt from each, which it puts into the certificate for the browser to check. Monitors read every new entry and warn domain owners, and auditors check that the logs keep their promises.

## How a log is built: Merkle trees, STHs and SCTs {#log-structure}

A CT log stores its entries as the leaves of a Merkle tree, the structure from [the chapter on hash functions in practice](/applications-of-hash-functions#merkle-trees). Each submitted TLS certificate becomes a new leaf at the right-hand end. RFC 6962 uses SHA-256 and hashes leaves and internal nodes with different one-byte prefixes, so that an internal node can never pass for a leaf:

$$
\begin{aligned}
h_i &= H(\texttt{0x00} \,\|\, c_i),\\
\text{node} &= H(\texttt{0x01} \,\|\, \text{left} \,\|\, \text{right}).
\end{aligned}
$$

Here $c_i$ is entry $i$ and $h_i$ its leaf hash. The root depends on every entry and on their order, so whoever signs a root commits to the whole log.

> [!DEFINITION] Signed tree head (STH)
> The log's digital signature over the tree size, a timestamp and the root hash. An STH fixes the exact contents and order of every entry up to that size.

> [!DEFINITION] SCT, the signed timestamp of a TLS certificate
> A signed certificate timestamp is the log's signed promise that it has received a given TLS certificate and will add it to the tree within a fixed time, the **maximum merge delay** (MMD). The MMD is typically 24 hours.

A promise is used because rebuilding the tree and signing a new head for every submission would make each certificate authority wait. The log answers at once with an SCT and merges submissions in batches. The SCT is also evidence: if the entry is missing after the MMD, the signed SCT proves that the log broke its word.

## Inclusion proofs {#inclusion-proofs}

An SCT says that a TLS certificate will be in the log. An inclusion proof shows that it is there. Take a small log of eight certificates $c_0, \dots, c_7$ (Figure 2). Their leaf hashes $h_0, \dots, h_7$ are paired into $H_{01}, H_{23}, H_{45}, H_{67}$, those into $H_{0\text{-}3}$ and $H_{4\text{-}7}$, and those into the root that the STH signs.

![A binary tree drawn top to bottom. At the top the root, labelled STH root. Below it H0-3 and H4-7, then H01, H23, H45, H67, then the eight leaves h0 to h7, and under each leaf its entry, cert 0 to cert 7. The path from cert 5 through h5, H45, H4-7 to the root is blue. The three siblings h4, H67 and H0-3 are orange. A legend says orange nodes are sent in the proof and blue nodes are computed by the browser.](figures/ct-inclusion.svg)

*Figure 2. The inclusion proof for entry 5 of an eight-entry log: the three orange hashes.*

A browser holding $c_5$ and a signed STH asks the log for a proof, and the log sends three hashes: $h_4$, $H_{67}$ and $H_{0\text{-}3}$, one sibling for each level of the tree. The browser then computes

$$
\begin{aligned}
h_5 &= H(\texttt{0x00} \,\|\, c_5),\\
H_{45} &= H(\texttt{0x01} \,\|\, h_4 \,\|\, h_5),\\
H_{4\text{-}7} &= H(\texttt{0x01} \,\|\, H_{45} \,\|\, H_{67}),\\
\text{root} &= H(\texttt{0x01} \,\|\, H_{0\text{-}3} \,\|\, H_{4\text{-}7}),
\end{aligned}
$$

and compares the result with the root in the STH. If they match, $c_5$ is in the log: to make the check pass for an entry that is absent, the log would have to find a collision of SHA-256. For $c_2$ the proof is $h_3$, $H_{01}$ and $H_{4\text{-}7}$, again three hashes out of eight.

A tree of $n$ entries has $\lceil \log_2 n \rceil$ levels below the root, so a proof has at most that many hashes. A log of a billion entries needs at most 30, which with 32-byte SHA-256 hashes is 960 bytes. Anyone can check a proof, because it needs only the entry, the STH and the log's public key.

When $n$ is not a power of 2, RFC 6962 splits the entries at the largest power of 2 below $n$, and some nodes on the right edge have no sibling. The verifier below follows RFC 9162 (version 2.0 of CT) and handles any size. It tracks `fn`, the position of the current node in its level, and `sn`, that of the last node. If `fn` is odd or the last node, the sibling lies to the left; a last node at an even position has no sibling, and the loop moves up without hashing.

```python id="ct-verify"
def H(b): return hashlib.sha256(b).digest()
def leaf(e): return H(b"\x00" + e)
def node(l, r): return H(b"\x01" + l + r)


def verify(m, n, entry, proof, root):          # RFC 9162, section 2.1.3.2
    fn, sn, r = m, n - 1, leaf(entry)
    for p in proof:
        if sn == 0:
            return False
        if fn & 1 or fn == sn:                 # the sibling sits on the left
            r = node(p, r)
            while fn and not fn & 1:           # skip levels where we have no sibling
                fn, sn = fn >> 1, sn >> 1
        else:                                  # the sibling sits on the right
            r = node(r, p)
        fn, sn = fn >> 1, sn >> 1
    return sn == 0 and r == root
```

The full program builds the log from the eight inputs of RFC 6962's test trees, which stand in for TLS certificates, and checks that its roots equal the published ones.

```text id="ct-log-out"
root of the 8-entry log: 5dc9da79a70659a9 (RFC 6962 test tree)
proof for entry 5: ['h4', 'H67', 'H0-3'] -> True
entry 5 altered:  False
proof for entry 2: ['h3', 'H01', 'H4-7']
all 36 proofs in the trees of 1 to 8 entries verify: True
log of          8 entries: at most  3 hashes,  96 bytes
log of       1000 entries: at most 10 hashes, 320 bytes
log of 1000000000 entries: at most 30 hashes, 960 bytes
```

<details><summary>Full program: a toy log with inclusion proofs</summary>

```python title="ct_log.py"
# A toy Certificate Transparency log: RFC 6962 tree hashing, an inclusion proof
# for entry 5 of 8, and the general verifier of RFC 9162 for a tree of any size.
# A learning model; real logs, monitors and browsers use vetted libraries.
import hashlib
import math


def H(b): return hashlib.sha256(b).digest()
def leaf(e): return H(b"\x00" + e)
def node(l, r): return H(b"\x01" + l + r)
def split(n): return 1 << ((n - 1).bit_length() - 1)   # largest power of 2 below n


def mth(es):                                   # the tree hash (root) of a list of entries
    if len(es) == 1:
        return leaf(es[0])
    k = split(len(es))
    return node(mth(es[:k]), mth(es[k:]))


def path(m, es):                               # audit path of entry m, bottom level first
    if len(es) == 1:
        return []
    k = split(len(es))
    if m < k:
        return path(m, es[:k]) + [mth(es[k:])]
    return path(m - k, es[k:]) + [mth(es[:k])]


def verify(m, n, entry, proof, root):          # RFC 9162, section 2.1.3.2
    fn, sn, r = m, n - 1, leaf(entry)
    for p in proof:
        if sn == 0:
            return False
        if fn & 1 or fn == sn:                 # the sibling sits on the left
            r = node(p, r)
            while fn and not fn & 1:           # skip levels where we have no sibling
                fn, sn = fn >> 1, sn >> 1
        else:                                  # the sibling sits on the right
            r = node(r, p)
        fn, sn = fn >> 1, sn >> 1
    return sn == 0 and r == root


# the eight inputs of the RFC 6962 test trees stand in for eight certificates
log = [b"", b"\x00", b"\x10", b"\x20\x21", b"\x30\x31", b"\x40\x41\x42\x43",
       bytes(range(0x50, 0x58)), bytes(range(0x60, 0x70))]
want = ["6e340b9cffb37a98", "fac54203e7cc696c", "aeb6bcfe274b70a1", "d37ee418976dd957",
        "4e3bbb1f7b478dcf", "76e67dadbcdf1e10", "ddb89be403809e32", "5dc9da79a70659a9"]
assert [mth(log[:n]).hex()[:16] for n in range(1, 9)] == want

if __name__ == "__main__":
    sth = mth(log)
    print("root of the 8-entry log:", sth.hex()[:16], "(RFC 6962 test tree)")

    p5 = path(5, log)
    named = {leaf(log[4]): "h4", mth(log[6:8]): "H67", mth(log[0:4]): "H0-3"}
    print("proof for entry 5:", [named[x] for x in p5], "->", verify(5, 8, log[5], p5, sth))
    print("entry 5 altered: ", verify(5, 8, b"forged", p5, sth))
    p2 = path(2, log)
    named = {leaf(log[3]): "h3", mth(log[0:2]): "H01", mth(log[4:8]): "H4-7"}
    print("proof for entry 2:", [named[x] for x in p2])

    ok = all(verify(m, n, log[m], path(m, log[:n]), mth(log[:n]))
             for n in range(1, 9) for m in range(n))
    print("all 36 proofs in the trees of 1 to 8 entries verify:", ok)
    for n in (8, 1000, 10**9):
        h = math.ceil(math.log2(n))
        print(f"log of {n:>10} entries: at most {h:2d} hashes, {32 * h:3d} bytes")
```

</details>

<Quiz id="q1" />

<Quiz id="q2" />

## Consistency proofs and split views {#consistency-proofs}

An inclusion proof ties one entry to one STH and says nothing about the log's behaviour over time. A log could sign a head on Monday, then on Tuesday change an old entry, rebuild the tree and sign a new head, each a valid signature over a valid tree.

A **consistency proof** closes that gap. Given an old STH of size $m$ and a new one of size $n$, the log sends a few hashes from which anyone can compute both roots. Both come out right only if the first $m$ entries of the new tree are exactly the old tree: nothing was removed, reordered or altered.

![The eight-entry tree again, with the leaves in grey. A dashed outline surrounds leaves 0 to 5, labelled old tree, 6 entries. Above the tree on the left a dashed box labelled old root has dashed edges to H0-3 and to H45. The new root at the top has edges to H0-3 and H4-7, and H4-7 has edges to H45 and H67. H45, H67 and H0-3 are orange. A note says the proof is H45, H67, H0-3.](figures/ct-consistency.svg)

*Figure 3. A consistency proof from 6 entries to 8. The same two hashes, $H_{0\text{-}3}$ and $H_{45}$, build the old root and part of the new one.*

In Figure 3 the log grew from 6 entries to 8. RFC 6962 builds the root of a six-entry tree as $H(\texttt{0x01} \,\|\, H_{0\text{-}3} \,\|\, H_{45})$, because it splits six entries into four and two. The proof is $H_{45}$, $H_{67}$, $H_{0\text{-}3}$, and the auditor computes

$$
\begin{aligned}
\text{old root} &= H(\texttt{0x01} \,\|\, H_{0\text{-}3} \,\|\, H_{45}),\\
H_{4\text{-}7} &= H(\texttt{0x01} \,\|\, H_{45} \,\|\, H_{67}),\\
\text{new root} &= H(\texttt{0x01} \,\|\, H_{0\text{-}3} \,\|\, H_{4\text{-}7}).
\end{aligned}
$$

It compares the first value with Monday's STH and the last with Tuesday's. The old tree is rebuilt from pieces that also make the new one, so a log that changed an old entry would need a hash collision to pass. When $m$ is a power of 2 the old root is itself a node of the new tree, and the proof omits it. A consistency proof has $O(\log n)$ hashes.

In the auditor's code from RFC 9162, `fr` rebuilds the old root and `sr` the new one, and a hash to the right of the old tree goes into `sr` only.

```python id="ct-consistent"
def consistent(m, n, old, new, proof):         # what an auditor checks (section 2.1.4.2)
    if m == n:
        return old == new and proof == []
    if m & (m - 1) == 0:                       # the old tree is a complete subtree
        proof = [old] + proof
    fn, sn = m - 1, n - 1
    while fn & 1:
        fn, sn = fn >> 1, sn >> 1
    fr = sr = proof[0]
    for c in proof[1:]:
        if sn == 0:
            return False
        if fn & 1 or fn == sn:
            fr, sr = node(c, fr), node(c, sr)
            while fn and not fn & 1:
                fn, sn = fn >> 1, sn >> 1
        else:
            sr = node(sr, c)
        fn, sn = fn >> 1, sn >> 1
    return sn == 0 and fr == old and sr == new
```

```text id="ct-consistency-out"
proof that size 6 grew into size 8: ['H45', 'H67', 'H0-3']
auditor accepts: True
all 36 pairs of sizes 1 <= m <= n <= 8 check out: True
every proof with one altered hash is refused: True
log rewrote entry 3, auditor accepts: False
two size-8 heads with different roots: True -> evidence of a split view
```

<details><summary>Full program: making and checking consistency proofs</summary>

```python title="ct_consistency.py"
# Consistency proofs for the toy log (RFC 9162, sections 2.1.4.1 and 2.1.4.2):
# the log proves that its tree of 8 entries extends its earlier tree of 6.
# A learning model; real auditors use vetted libraries.
from ct_log import leaf, node, split, mth, log


def subproof(m, es, whole):                    # what the log sends (section 2.1.4.1)
    n = len(es)
    if m == n:
        return [] if whole else [mth(es)]
    k = split(n)
    if m <= k:
        return subproof(m, es[:k], whole) + [mth(es[k:])]
    return subproof(m - k, es[k:], False) + [mth(es[:k])]


def consistent(m, n, old, new, proof):         # what an auditor checks (section 2.1.4.2)
    if m == n:
        return old == new and proof == []
    if m & (m - 1) == 0:                       # the old tree is a complete subtree
        proof = [old] + proof
    fn, sn = m - 1, n - 1
    while fn & 1:
        fn, sn = fn >> 1, sn >> 1
    fr = sr = proof[0]
    for c in proof[1:]:
        if sn == 0:
            return False
        if fn & 1 or fn == sn:
            fr, sr = node(c, fr), node(c, sr)
            while fn and not fn & 1:
                fn, sn = fn >> 1, sn >> 1
        else:
            sr = node(sr, c)
        fn, sn = fn >> 1, sn >> 1
    return sn == 0 and fr == old and sr == new


old, new = mth(log[:6]), mth(log)
p = subproof(6, log, True)
names = {mth(log[4:6]): "H45", mth(log[6:8]): "H67", mth(log[0:4]): "H0-3"}
print("proof that size 6 grew into size 8:", [names[x] for x in p])
print("auditor accepts:", consistent(6, 8, old, new, p))

ok = all(consistent(m, n, mth(log[:m]), mth(log[:n]), subproof(m, log[:n], True))
         for n in range(1, 9) for m in range(1, n + 1))
print("all 36 pairs of sizes 1 <= m <= n <= 8 check out:", ok)
flip = lambda h: bytes([h[0] ^ 1]) + h[1:]
caught = all(not consistent(m, n, mth(log[:m]), mth(log[:n]), q[:i] + [flip(q[i])] + q[i + 1:])
             for n in range(1, 9) for m in range(1, n) for q in [subproof(m, log[:n], True)]
             for i in range(len(q)))
print("every proof with one altered hash is refused:", caught)

rewritten = log[:3] + [b"a quietly replaced entry"] + log[4:]
bad = mth(rewritten)
print("log rewrote entry 3, auditor accepts:", consistent(6, 8, old, bad, subproof(6, rewritten, True)))
print("two size-8 heads with different roots:", new != bad, "-> evidence of a split view")
```

</details>

**Split views.** A dishonest log can show one tree to the world and a different tree, containing a mis-issued TLS certificate, to a single victim. Each tree is consistent with itself, so neither party sees a problem alone. The defence is to compare notes. Two signed heads of the same size with different roots, or two heads that no consistency proof can join, prove that the log cheated, since only the log holds its signing key. Auditors and browsers therefore exchange the heads they have seen, a practice called gossip.

<Quiz id="q3" />

## How SCTs reach the browser {#sct-delivery}

The browser must receive the SCTs with the TLS certificate during the handshake. RFC 6962 offers three ways to carry them.

1. **Inside the TLS certificate**, in an X.509 extension. This is the most common way, used by Let's Encrypt and most authorities, and it needs no change on the server. The SCT must be inside the certificate, yet the log must see the certificate to sign it. The authority therefore first submits a **precertificate**, a copy carrying a critical "poison" extension that no client accepts, then puts the returned SCTs into the real certificate and signs that.
2. **In a TLS extension** named `signed_certificate_timestamp`. The server sends SCTs it obtained itself, so they can be replaced, for example when a log is retired, without a new TLS certificate. The server software must support it.
3. **In a stapled OCSP response**, the authority's signed revocation status that the server attaches to the handshake.

The browser checks each SCT's signature against its list of known logs. A TLS certificate with SCTs from enough independent logs, two or three depending on its lifetime, is called CT-qualified.

<Quiz id="q4" />

## Monitors, auditors and the life of a log {#monitors-auditors}

A log by itself detects nothing. Somebody has to read it, and that work is split into two roles.

A **monitor** downloads every new log entry and looks for TLS certificates of interest, usually those for the domains it protects. Large companies run their own, and public search services let anyone look up a domain. Because the MMD bounds how long a log may sit on an entry, a monitor typically sees a new certificate within hours.

An **auditor** checks that the logs behave: it asks for consistency proofs between the STHs it sees, asks for inclusion proofs for the SCTs it meets, and compares heads with other parties to catch split views. Browsers do part of this themselves.

Logs are not permanent. Chrome keeps a list of qualified logs, which must meet requirements for uptime and response time. Most logs accept only TLS certificates expiring within a given period, often one calendar year, and are frozen when it ends: they take no new entries but still answer proofs. A log that fails its duties is retired. Its SCTs are refused on new certificates, while certificates that already carry them stay valid until they expire.

CT has clear limits, and interviewers like to ask about them.

- It detects mis-issuance and does not prevent it. A fraudulent TLS certificate works until someone notices and it is revoked.
- It helps only domain owners who monitor the logs or pay someone to.
- It does nothing against a stolen private key. A thief who copies the key of the real TLS certificate creates no new entry.
- For up to one MMD an attacker can use a TLS certificate that carries a valid SCT but is not yet in the tree.

<Quiz id="q5" />

## The Web of Trust {#web-of-trust}

PGP and its free successor GnuPG use no certificate authority at all. Each user **signs the keys of people whose identity they have checked**, often in person at a key-signing party. The signatures form a directed graph, and trust travels along its paths: if I trust Bob and Bob signed Carol's key, I can believe that key without meeting Carol.

Following a signature is not automatic, because Bob may check identities carelessly. Each user therefore says how far they trust every other owner *as an introducer*: full, marginal or none. GnuPG accepts a key as valid if it carries a signature from one fully trusted valid key or from three marginally trusted ones, and it follows chains at most five steps deep.

![Six circles labelled A to F with seven arrows: A to B, A to D, B to C, B to E, C to E, D to E and E to F. A is on the left, F on the right, B and C above the middle, D below. A note under the graph says A trusts B fully and C, D and E marginally.](figures/wot.svg)

*Figure 4. Six users and seven signatures. Three routes lead from A to F, and all of them end with E's signature.*

In Figure 4, six users have made 7 signatures, and A reaches F along three routes: through B, C and E, through B and E, and through D and E. More routes give A more confidence that E's key is genuine. Yet E alone signed F, so under GnuPG's rule F's key is valid for A only if A trusts E enough as an introducer. The program counts the routes and applies the rule.

```python title="wot.py"
# A toy Web of Trust: who signed whose key, the routes from A to F, and GnuPG's
# default rule (a key is valid if one full or three marginal valid signers sign it).
# A learning model; real users run GnuPG.
signed = {"A": "BD", "B": "CE", "C": "E", "D": "E", "E": "F"}   # signer -> keys signed
print("signatures:", sum(len(v) for v in signed.values()))


def routes(x, goal, seen):
    if x == goal:
        return [seen]
    return [r for y in signed.get(x, "") if y not in seen for r in routes(y, goal, seen + y)]


def valid_keys(trust):                       # trust: how far A trusts each owner as an introducer
    valid = {"A"}
    for _ in range(5):                       # GnuPG follows signatures at most 5 steps deep
        for key in "BCDEF":
            by = [s for s in valid if key in signed.get(s, "")]
            full = sum(trust[s] in ("ultimate", "full") for s in by)
            if full >= 1 or sum(trust[s] == "marginal" for s in by) >= 3:
                valid.add(key)
    return "".join(sorted(valid))


print("routes from A to F:", routes("A", "F", "A"))
trust = {"A": "ultimate", "B": "full", "C": "marginal", "D": "marginal", "E": "marginal"}
print("valid keys:", valid_keys(trust))
trust["E"] = "full"
print("after A trusts E fully:", valid_keys(trust))
```

```text id="wot-out"
signatures: 7
routes from A to F: ['ABCEF', 'ABEF', 'ADEF']
valid keys: ABCDE
after A trusts E fully: ABCDEF
```

E's key is valid because B, whom A trusts fully, signed it. F's key stays invalid while A trusts E only marginally, since one marginal signature is short of three. Trust in a key and trust in its owner's judgment are different things, and the Web of Trust needs both.

The model never spread beyond enthusiasts. Managing keys and trust levels confuses most people, key-signing parties do not scale to millions, the public graph reveals who knows whom, and two groups with no signatures between them have no path at all. Keybase, which ran from 2014 to 2020, tried to lower the effort by tying keys to proofs posted on social-media accounts.

## Trust on first use {#tofu}

SSH uses **trust on first use** (TOFU). On the first connection to a server the client shows the fingerprint of the server's public key and asks whether to continue. If you accept, it stores the key in a file of known hosts, and on every later connection it compares the server's key with the stored one. If they differ it stops with a stern warning that someone may be intercepting the connection; the change may also be harmless, such as a reinstalled server, and the user must find out which.

TOFU needs no infrastructure and defeats an attacker who arrives after the first connection, which covers the many opportunistic attacks. If the attacker is already in the middle at the first connection, the client stores the attacker's key. TOFU therefore gives **key continuity** without **key authentication**: the key has not changed, but nothing says the first key was right. Signal works the same way, warning when a contact's key changes and letting two people compare a "safety number" in person to turn continuity into authentication.

## DANE: TLS keys in signed DNS {#dane}

DANE, defined in RFC 6698, publishes the key or TLS certificate of a service in the DNS itself, in a **TLSA record**. The name of the record says which port and protocol it covers, so the record for HTTPS on example.com lives at `_443._tcp.example.com`. Three small numbers say how to match: the usage (3 means "this exact server key, no certificate authority needed"), the selector (1 means the public key alone) and the matching type (1 means SHA-256). DNSSEC (the DNS Security Extensions) adds digital signatures to DNS answers: the root zone signs the key of .com, .com signs the key of example.com, and example.com signs its own records, so a client that validates this chain knows that the TLSA record came from the zone's owner.

DANE bypasses the authorities. Its only trust anchor is the DNSSEC root key, run by ICANN and IANA, and only the zones above your name, here `.com`, can vouch for it, which removes the weakest-link problem. The cost is complete dependence on DNSSEC: a TLSA record received without DNSSEC validation can be forged by anyone who can forge DNS answers. Measurements in 2024 found roughly 30% of users behind resolvers that validate DNSSEC, and the major browsers do not support DANE for HTTPS. It is used for mail between servers (SMTP), alongside MTA-STS, which publishes mail servers' TLS policy over HTTPS.

The program below models TOFU and DANE, with the public keys of RFC 8032's Ed25519 test vectors as two server keys.

<details><summary>Full program: a known-hosts store and a TLSA record</summary>

```python title="tofu_dane.py"
# Two ways to pin a server key without a certificate authority: an SSH-style
# trust-on-first-use store, and a DANE TLSA record (usage 3, selector 1, SHA-256).
# A learning model; real clients use OpenSSH and a DNSSEC-validating resolver.
import base64
import hashlib
import struct

KEY1 = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
KEY2 = bytes.fromhex("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c")
# (the public keys of test vectors 1 and 2 of RFC 8032, used here as two server keys)


def ssh_string(b): return struct.pack(">I", len(b)) + b


def fingerprint(pub):                        # what OpenSSH shows: SHA256: + unpadded base64
    blob = ssh_string(b"ssh-ed25519") + ssh_string(pub)
    return "SHA256:" + base64.b64encode(hashlib.sha256(blob).digest()).decode().rstrip("=")


known_hosts = {}


def connect(host, pub):
    if host not in known_hosts:
        known_hosts[host] = pub
        return "first contact, key stored: " + fingerprint(pub)
    if known_hosts[host] == pub:
        return "key matches the stored one"
    return "WARNING: HOST KEY CHANGED, now " + fingerprint(pub)


for pub in (KEY1, KEY1, KEY2):
    print("ssh example.com:", connect("example.com", pub))

# DANE: the TLSA record holds SHA-256 of the server's SubjectPublicKeyInfo (RFC 8410 form)
SPKI_PREFIX = bytes.fromhex("302a300506032b6570032100")
rfc8410 = base64.b64decode("MCowBQYDK2VwAyEAGb9ECWmEzf6FQbrBZ9w7lshQhqowtrbLDFw4rXAxZuE=")
assert rfc8410[:12] == SPKI_PREFIX and len(rfc8410) == 44   # the example key of RFC 8410
tlsa = hashlib.sha256(SPKI_PREFIX + KEY1).hexdigest()
print("_443._tcp.example.com. IN TLSA 3 1 1 (")
print("    " + tlsa[:32] + "\n    " + tlsa[32:] + " )")
for name, pub in (("KEY1", KEY1), ("KEY2", KEY2)):
    match = hashlib.sha256(SPKI_PREFIX + pub).hexdigest() == tlsa
    print(f"server presents {name}: record matches = {match}")
```

```text id="tofu-dane-out"
ssh example.com: first contact, key stored: SHA256:bbXpuKG6zhzdmnxq256TlqzFBzRl2f6OOg722cYNbU8
ssh example.com: key matches the stored one
ssh example.com: WARNING: HOST KEY CHANGED, now SHA256:F34nin7tcaYH6WR5LSWSfj6weFBPfBpuyUUoPFP9YjA
_443._tcp.example.com. IN TLSA 3 1 1 (
    06e3fd8fda29bb60ab59557de61edb0a
    ecdb231134be30e75b455f8e1b792fa9 )
server presents KEY1: record matches = True
server presents KEY2: record matches = False
```

</details>

The SSH fingerprint hashes the key in SSH's wire format, and the TLSA record hashes it in X.509's public-key encoding. The second key fails both checks for different reasons: SSH notices a change, DANE a mismatch with a record the zone owner signed.

<Quiz id="q6" />

## Key Transparency and decentralised identity {#kt-and-did}

An end-to-end encrypted messenger's server tells Alice which public key belongs to Bob, and a compromised server could hand her a key of its own. **Key Transparency** applies the idea of CT to this directory. It grew out of CONIKS, published at USENIX Security in 2015, and Google developed it further. The server keeps a verifiable, append-only log of every account's key changes. A lookup returns Bob's key with a proof that it is the latest entry for Bob and that the log is consistent with what other clients have seen, and Bob's own app notices a key he did not register. Silent substitution becomes detectable. WhatsApp deployed such a design, its Auditable Key Directory, in 2023.

**Decentralised identity** removes the central directory. A decentralised identifier (DID) is a global name that its owner creates and controls with a key pair, anchored on a ledger or similar registry. A **verifiable credential** is a signed statement about the holder, such as "holds a driving licence", issued by a trusted party, kept by the holder and shown when needed. **Selective disclosure** lets the holder prove one fact, such as being an adult, without revealing the date of birth. The costs: ledgers have limits of scale and sometimes energy, a lost key cannot be recovered, and issuers, holders and verifiers must all adopt the same standards.

## Comparing the trust models {#comparison}

| Model | Trust anchor | Scale | User effort | Where used |
|---|---|---|---|---|
| Hierarchical PKI with CT | Trust store of authorities | Excellent | Minimal | Everywhere on the web |
| Web of Trust | Signatures of peers | Poor | High | PGP |
| TOFU | The first contact | Good | Minimal | SSH, messaging apps |
| DANE | DNSSEC root | Good | Low | Mail between servers |
| Key Transparency | Append-only public log of keys | Good | Low | Messengers such as WhatsApp |
| Decentralised identity | Ledger | Moderate | Moderate | Experimental |

No model wins everywhere. The web runs on hierarchical PKI watched by CT, SSH and personal messaging run on TOFU, and Key Transparency is spreading through messengers. DANE could take over parts of the web if DNSSEC validation became universal.

## Let's Encrypt {#lets-encrypt}

Before 2015 a TLS certificate usually cost about 10 to 100 US dollars a year, and getting one meant proving domain ownership by hand, by answering an email or uploading a file. Renewal came a year later, when the person who knew how had often moved on, and expired certificates took sites offline. Many sites stayed on plain HTTP.

**Let's Encrypt**, launched in 2015 by the non-profit Internet Security Research Group (ISRG), changed three things. It issues domain-validated TLS certificates for free. It does so automatically, through client software such as certbot running on the server. And its protocol, ACME, is an open IETF standard, so other authorities, among them ZeroSSL, Google Trust Services and SSL.com, offer the same automation.

The share of Firefox page loads over HTTPS rose from about 40% in 2015 to above 80% by 2023, and Chrome's worldwide figures are above 90%. By its own count, the total of TLS certificates from Let's Encrypt has passed four billion, and it keeps several hundred million valid at once, more than any commercial authority. That scale is a concentration risk, which it meets with openness: it logs everything in CT, validates from several network locations, and uses its signing keys only in documented key ceremonies.

Its TLS certificates are valid for 90 days, on purpose. A short lifetime limits the damage from a stolen key or a wrong certificate, and it makes manual renewal so tedious that operators automate it, after which renewal stops causing outages. Clients renew after about 60 days, leaving a month to fix problems. The industry is moving the same way: in 2025 Let's Encrypt began offering six-day certificates, and the CA/Browser Forum, where authorities and browser makers set the rules, voted to cut the longest allowed lifetime of a certificate in steps to 47 days by 2029.

## The ACME protocol {#acme}

ACME (Automatic Certificate Management Environment) is specified in RFC 8555 of 2019. The client first creates an **account key pair**, and signs every later request with it, so the certificate authority always knows which account is speaking. Figure 5 shows one issuance.

![A sequence diagram with two vertical lifelines, ACME client on the left and ACME server (CA) on the right. Arrows from top to bottom: new account plus public key, client to server; account created, back; new order for example.com, client to server; challenges plus token, back; ready, please validate, client to server; a dashed arrow from server to client labelled CA fetches the answer; authorisation valid, back; finalise with CSR, client to server; TLS certificate plus chain, back. A note at the bottom says renew at about day 60 of 90.](figures/acme.svg)

*Figure 5. One ACME issuance. Renewal repeats everything from the new order onwards.*

The client registers its account key, orders a TLS certificate for one or more names, and receives for each name an authorisation listing challenges, each with a random **token**. It places the answer to one challenge where the authority can find it and says it is ready. The authority fetches the answer and, if it is right, marks the authorisation valid. The client then sends a certificate signing request (CSR) with the new TLS key and receives the certificate and its chain. After about 60 days it starts again with a new order.

The answer to a challenge is the **key authorisation**: the token, a dot, and the account key's thumbprint, the base64url SHA-256 digest of the public key in a fixed JSON form (RFC 7638). Someone who sees the token cannot answer for their own account, because the thumbprint would differ. The program computes the answers for an Ed25519 account key and checks the thumbprint against the example in RFC 8037.

```python title="acme.py"
# ACME challenge answers (RFC 8555, RFC 8737) for an Ed25519 account key,
# checked against the JWK thumbprint example of RFC 8037, appendix A.3.
# A learning model; real clients such as certbot use vetted libraries.
import base64, hashlib, json


def b64u(b): return base64.urlsafe_b64encode(b).decode().rstrip("=")


account = bytes.fromhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
jwk = {"kty": "OKP", "crv": "Ed25519", "x": b64u(account)}
canon = json.dumps(jwk, sort_keys=True, separators=(",", ":"))   # RFC 7638 form
thumb = b64u(hashlib.sha256(canon.encode()).digest())
assert thumb == "kPrK_qmxVWaYVA9wwBF6Iuo3vVzz7TxHCTwXBygrS4k"     # RFC 8037 A.3
token = b64u(hashlib.sha256(b"stand-in for 32 random bytes from the CA").digest())
key_auth = token + "." + thumb
print("token     ", token, f"({len(token)} characters)")
print("thumbprint", thumb)

print("HTTP-01   GET http://example.com/.well-known/acme-challenge/" + token[:8] + "...")
print("          body = key authorisation,", len(key_auth), "characters")
print("DNS-01    _acme-challenge.example.com. TXT", b64u(hashlib.sha256(key_auth.encode()).digest()))
print("TLS-ALPN  ALPN acme-tls/1, acmeIdentifier =", hashlib.sha256(key_auth.encode()).hexdigest()[:16] + "...")
other = b64u(hashlib.sha256(b"someone else's account key").digest())
print("an answer made with another account key matches:", token + "." + other == key_auth)
```

```text id="acme-out"
token      yXdTFOJ3X0qe_T7ChRrT59N2RJmqhctGVrbD3zhjGhg (43 characters)
thumbprint kPrK_qmxVWaYVA9wwBF6Iuo3vVzz7TxHCTwXBygrS4k
HTTP-01   GET http://example.com/.well-known/acme-challenge/yXdTFOJ3...
          body = key authorisation, 87 characters
DNS-01    _acme-challenge.example.com. TXT aJFuJfYEgytjPELW_pUc5a-IjVf2OstcYed4anQ0Etg
TLS-ALPN  ALPN acme-tls/1, acmeIdentifier = 68916e25f604832b...
an answer made with another account key matches: False
```

A token of 32 random bytes is 43 base64url characters, and the key authorisation adds a dot and a 43-character thumbprint, 87 characters in all.

## Three ways to prove control of a domain {#challenges}

The three challenge types put the same key authorisation in different places.

- **HTTP-01.** The client serves the key authorisation as a file at `/.well-known/acme-challenge/` followed by the token, on port 80, and the authority fetches it over plain HTTP. It is the easiest on an ordinary web server.
- **DNS-01.** The client publishes the base64url SHA-256 digest of the key authorisation as a TXT record at `_acme-challenge.example.com`. Only someone who controls the domain's DNS can do this, so DNS-01 is the one challenge allowed for wildcard TLS certificates such as `*.example.com`. Serving a file on one host says nothing about the other names under the domain.
- **TLS-ALPN-01** (RFC 8737). On port 443 the server answers a handshake asking for the protocol name `acme-tls/1` with a self-signed certificate whose critical acmeIdentifier extension holds the SHA-256 digest of the key authorisation. It suits servers that terminate TLS themselves, or setups where port 80 is closed or redirects interfere.

| Challenge | Where the answer goes | Port | Wildcards |
|---|---|---|---|
| HTTP-01 | A file under `/.well-known/acme-challenge/` | 80 | No |
| DNS-01 | A TXT record at `_acme-challenge` | none (DNS) | Yes |
| TLS-ALPN-01 | A self-signed certificate in a TLS handshake | 443 | No |

<Quiz id="q7" />

## Attacks on domain validation {#dv-attacks}

Domain validation proves control of a name only at the moment the authority checks, and only from where it checks. An attacker who changes what the authority sees at that moment passes the challenge. DNS cache poisoning feeds the authority's resolver a false address or TXT record, and a BGP hijack announces a more attractive route to the victim's addresses so that the authority's request reaches the attacker's server. Researchers demonstrated BGP attacks on real authorities' validation in 2018.

The defences come in layers.

- **Multi-perspective validation.** The authority repeats each check from several networks on different continents and issues only if they agree, and a hijack that fools one vantage point rarely fools all. The CA/Browser Forum now requires it of every public authority.
- **DNSSEC.** Signed DNS answers stop poisoning of the records the authority looks up.
- **CAA records.** A DNS record of type CAA (RFC 8659) names the authorities allowed to issue for the domain, for example `CAA 0 issue "letsencrypt.org"`, and every other authority must refuse.

Behind all of this, CT: if an attacker does obtain a TLS certificate, the domain owner's monitor sees it within hours.

<Quiz id="q8" />

## Running TLS certificates without mistakes {#operations}

Let's Encrypt's ACME server, Boulder, is open-source Go. Its signing keys live in hardware security modules validated to FIPS 140-2 Level 3, and rate limits, such as 50 TLS certificates per registered domain per week, protect it from abuse.

On the server the life of a TLS certificate is a loop: generate a key, validate the domain, obtain the certificate, deploy it, and when renewal is due, validate again. Clients such as certbot run the loop from a scheduled job, and the Caddy web server has it built in.

The mistakes behind real incidents are seldom in the cryptography. Four recur:

- turning off TLS certificate validation in development and shipping that code to production;
- checking that a TLS certificate is correctly signed but ignoring whether its name matches the host, so any valid certificate can impersonate any site;
- ignoring revocation;
- hard-coding a trust anchor instead of using the system trust store, which breaks when the authority rotates keys and keeps trusting a withdrawn root.

> [!DEEPER] Going deeper: post-quantum TLS certificates
> A quantum computer large enough to run Shor's algorithm would forge RSA and elliptic-curve signatures, so the web PKI will move to post-quantum signatures, and they are much larger. NIST's ML-DSA-44 (FIPS 204), a lattice signature, has a 1312-byte public key and a 2420-byte signature, against 32 and 64 bytes for Ed25519. A handshake with a leaf and an intermediate TLS certificate carries two public keys, two signatures by authorities, the server's handshake signature and two SCT signatures. With ML-DSA-44 everywhere that is $2 \times 1312 + 5 \times 2420 = 14\,724$ bytes, compared with $2 \times 32 + 5 \times 64 = 384$ bytes with Ed25519. Hash-based signatures such as SLH-DSA (FIPS 205) are larger still. The extra kilobytes cost round trips on slow links, and proposals such as Merkle Tree Certificates aim to replace most of those signatures with short inclusion proofs into a tree like the ones in this chapter.

## A last exercise: TLS certificates for a shop {#last-exercise}

A company runs `shop.example` behind a load balancer that terminates TLS, with port 80 closed. It wants one TLS certificate covering `shop.example` and subdomains such as `api.shop.example`, wants other certificate authorities to refuse its names, and wants to learn quickly if anyone obtains a certificate for them anyway. Which challenge must it use, which DNS records should it publish, and how should it keep watch?

> [!SOLUTION] Show solution
>
> 1. Every subdomain is covered by a wildcard name, `*.shop.example`, and only DNS-01 may issue wildcards. The order therefore lists `shop.example` and `*.shop.example`. A wildcard covers one level only, so `api.shop.example` is covered and a deeper name such as `a.b.shop.example` is not.
> 2. For each name the client publishes a TXT record at `_acme-challenge.shop.example` holding the base64url SHA-256 digest of that name's key authorisation. The two values sit at the same name as two TXT records. HTTP-01 would be impossible anyway with port 80 closed, and TLS-ALPN-01 cannot issue wildcards.
> 3. To restrict issuance it publishes two CAA records at `shop.example`, `CAA 0 issue "letsencrypt.org"` and `CAA 0 issuewild "letsencrypt.org"`, so that only its chosen authority may issue ordinary and wildcard TLS certificates. Signing the zone with DNSSEC protects the TXT and CAA records from forgery.
> 4. Because the DNS-01 answer needs write access to the zone, the renewal job should use a DNS provider key limited to TXT records at `_acme-challenge`, so a stolen key cannot change the rest of the zone.
> 5. For detection it subscribes to a CT monitor for `shop.example`. Any TLS certificate from any authority appears in the logs within the MMD, typically 24 hours, and the monitor alerts the company, which can then revoke it and report the authority.
> 6. Renewal runs automatically about 60 days into each 90-day lifetime, which leaves a month to notice and fix a failed renewal.

## Sources {#sources}

- B. Laurie, A. Langley and E. Kasper, RFC 6962, "Certificate Transparency", 2013 (public logs of TLS certificates).
- B. Laurie, E. Messeri and R. Stradling, RFC 9162, "Certificate Transparency Version 2.0", 2021 (the second version of CT for TLS certificates).
- B. Laurie, "Certificate Transparency", *Communications of the ACM* 57(10), 2014 (why TLS certificates should be logged).
- Google Chrome, "Certificate Transparency Policy" and "CT Log Policy"; Apple, "Apple's Certificate Transparency policy" (browser rules for logged TLS certificates).
- The GNU Privacy Guard manual, options `--completes-needed`, `--marginals-needed` and `--max-cert-depth`.
- P. Hoffman and J. Schlyter, RFC 6698, "The DNS-Based Authentication of Named Entities (DANE) Transport Layer Security (TLS) Protocol: TLSA", 2012.
- M. Melara, A. Blankstein, J. Bonneau, E. Felten and M. Freedman, "CONIKS: Bringing Key Transparency to End Users", USENIX Security 2015.
- J. Aas et al., "Let's Encrypt: An Automated Certificate Authority to Encrypt the Entire Web", ACM CCS 2019.
- R. Barnes, J. Hoffman-Andrews, D. McCarney and J. Kasten, RFC 8555, "Automatic Certificate Management Environment (ACME)", 2019 (issuing TLS certificates automatically).
- R. B. Shoemaker, RFC 8737, "ACME TLS Application-Layer Protocol Negotiation (ALPN) Challenge Extension", 2020.
- M. Jones and N. Sakimura, RFC 7638, "JSON Web Key (JWK) Thumbprint", 2015; I. Liusvaara, RFC 8037, "CFRG Elliptic Curve Diffie-Hellman (ECDH) and Signatures in JSON Object Signing and Encryption (JOSE)", 2017.
- P. Hallam-Baker, R. Stradling and J. Hoffman-Andrews, RFC 8659, "DNS Certification Authority Authorization (CAA) Resource Record", 2019.
- H. Birge-Lee, Y. Sun, A. Edmundson, J. Rexford and P. Mittal, "Bamboozling Certificate Authorities with BGP", USENIX Security 2018.
- NIST FIPS 204, "Module-Lattice-Based Digital Signature Standard", 2024.
