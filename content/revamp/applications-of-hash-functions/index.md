---
title: "Applications of Hash Functions: Integrity, Commitments, Merkle Trees, Proof of Work and Key Derivation"
slug: "applications-of-hash-functions"
date: "2026-12-24"
updated: "2026-12-24"
description: "What people build from a hash function: checked downloads and scripts, tamper-evident logs, commitments, Merkle trees and their short proofs, proof of work, key derivation with HKDF, password hashing, and the random oracle model behind Fiat-Shamir."
tags: [cryptography, hash-functions, merkle-tree, commitments, proof-of-work, hkdf, password-hashing, random-oracle-model, fiat-shamir]
series: "cryptography"
series_order: 27
teaches: [crypto-hash-integrity-check, crypto-subresource-integrity, crypto-hash-chain-log, crypto-hash-commitment, crypto-hiding-and-binding, crypto-pedersen-commitment, crypto-merkle-tree, crypto-merkle-inclusion-proof, crypto-merkle-domain-separation, crypto-sparse-merkle-tree, crypto-proof-of-work, crypto-memory-hard-pow, crypto-linked-timestamping, crypto-key-derivation, crypto-password-hashing, crypto-random-oracle-methodology, crypto-fiat-shamir]
mentions: [crypto-hkdf, crypto-hmac, crypto-length-extension-attack, crypto-discrete-log-problem, crypto-birthday-bound, crypto-domain-separation, certificate-transparency, tls-1-3]
prerequisites: [hash-functions-and-merkle-damgard, sha-2-sha-3-and-modern-hashes, groups-for-cryptography, probability-for-cryptographers]
merged_from: []
---

The last two chapters asked what a hash function promises and how [SHA-2 and SHA-3](/sha-2-sha-3-and-modern-hashes) keep those promises. This chapter is about what people build with one: checked downloads, public logs, sealed auctions, blockchains, the key schedule of TLS 1.3 and stored passwords. Each section takes one use, names the property of the hash it relies on, and shows what goes wrong when the use is set up carelessly.

Three properties from [the chapter on hash functions](/hash-functions-and-merkle-damgard) do all the work. **Preimage resistance**: given a digest, nobody can find an input that produces it. **Second-preimage resistance**: given one input, nobody can find a different input with the same digest. **Collision resistance**: nobody can find any two different inputs with the same digest. The Python programs are small models written for learning and checked against published test vectors; real systems should use a vetted cryptographic library.

## Publishing a digest {#integrity}

A Linux distribution releases an installation image of a few gigabytes, and mirrors around the world copy it. A user wants to know that the copy from a mirror holds the bytes the distribution built. So the distribution publishes the SHA-256 digest of the image, and the user hashes the downloaded file and compares the two 64-digit hexadecimal strings. If they match, the file is the original, because a different file with the same digest would be a second preimage.

The argument has a gap. A published digest catches accidents, such as a truncated download or a failing disk on a mirror. It does nothing against an attacker who controls the page, because that attacker replaces the image and the digest together. A digest helps only if it reaches the user over a channel the attacker cannot change. Distributions therefore put the digests of all their images in one small file and sign that file with an OpenPGP key. The user checks the signature with a key obtained in advance, then hashes the image and compares. The hash has reduced the problem of trusting gigabytes to the problem of trusting 32 bytes, and those 32 bytes still need a trusted path.

**Subresource Integrity.** Web pages often load scripts from a content delivery network (CDN) that the site's owner does not control, and a compromised CDN could serve a script that steals what users type. The W3C's Subresource Integrity specification lets the page state the digest it expects in an `integrity` attribute: the name of the hash (`sha256`, `sha384` or `sha512`), a hyphen, and the digest in base64. The browser hashes the script it receives and refuses to run it if the digest differs. Here the HTML page is the trusted channel. It comes from the site's own server, usually over TLS, and it pins the exact bytes of a file fetched from somewhere else. An attacker at the CDN would need a different script with the digest the page already holds, which is again a second preimage. The program below computes the attribute for a one-line script. SHA-384 gives 48 bytes, which base64 writes as 64 characters.

<details><summary>Full program: an integrity attribute and a tampered script</summary>

```python title="sri.py"
# Subresource Integrity: compute the integrity value of a script, then test a tampered copy.
# A learning model; real sites let their build tools write these values.
import base64, hashlib

assert hashlib.sha384(b"abc").hexdigest().startswith("cb00753f45a35e8bb5a03d699ac65007")  # FIPS 180 example


def integrity(body: bytes) -> str:
    return "sha384-" + base64.b64encode(hashlib.sha384(body).digest()).decode()


script = b'console.log("hello");\n'
value = integrity(script)
print('<script src="https://cdn.example/app.js"')
print('        integrity="' + value + '"')
print('        crossorigin="anonymous"></script>')

served = b'console.log("hello"); steal();\n'      # what a compromised CDN sends
print("original matches:", integrity(script) == value)
print("tampered matches:", integrity(served) == value)
print("digest bytes:", hashlib.sha384(script).digest_size, " base64 characters:", len(value) - len("sha384-"))
```

```text id="sri-out"
<script src="https://cdn.example/app.js"
        integrity="sha384-M5mGpKxRozBpvsX+PXs0ssm1NdoBYDPN4gQsyCwq+RTqmuLt5T6LWQKklQd4sArc"
        crossorigin="anonymous"></script>
original matches: True
tampered matches: False
digest bytes: 48  base64 characters: 64
```

</details>

<Quiz id="q1" />

## Hash chains and append-only logs {#hash-chains}

An audit log is only useful if nobody can quietly rewrite its past. A hash chain makes rewriting visible. The log keeps a running value, the **head**, and updates it with every entry $e_i$:

$$
\begin{aligned}
h_i &= H(h_{i-1} \,\|\, e_i),\\
h_0 &= \text{a fixed start value}.
\end{aligned}
$$

Each head depends on its own entry and, through $h_{i-1}$, on every entry before it. If someone edits entry $e_j$, then $h_j$ changes, so $h_{j+1}$ changes, and so on to the end. An auditor who kept a copy of a later head only has to recompute the chain and compare one value. The log is **tamper-evident**: an edit is still possible, but it cannot be hidden from anyone who holds a later head. The chain is also naturally **append-only**, because a new entry needs only the current head.

![Five head boxes h0 to h4 stacked from top to bottom, joined by four hash boxes H. Entry boxes e1 to e4 sit to the left of the hash boxes and feed into them, and each hash box also takes the head above it and outputs the head below it. Entry e2 and the heads h2, h3 and h4 are shaded red to show that editing e2 changes those three heads. A note at the bottom says that anyone holding the old h4 detects the edit.](figures/hash-chain.svg)

*Figure 1. A hash-chained log. Editing one entry changes its head and every head after it.*

The program builds the chain for four payments, edits the second one, and prints the first 8 hexadecimal digits of each head.

```python title="hashlog.py"
# A hash-chained log: each head covers its entry and every entry before it.
# A learning model; a real log uses a vetted library and signs its heads.
import hashlib


def heads(entries):
    h = bytes(32)                          # h0 is 32 zero bytes
    out = []
    for e in entries:
        h = hashlib.sha256(h + e.encode()).digest()
        out.append(h.hex()[:8])            # first 8 hex digits, enough to compare
    return out


log = ["alice pays bob 10", "bob pays carol 4", "carol pays dave 7", "dave pays alice 2"]
good = heads(log)
print("heads h1..h4: ", " ".join(good))

log[1] = "bob pays carol 40"               # someone quietly edits entry 2
bad = heads(log)
print("after the edit:", " ".join(bad))
changed = [i + 1 for i in range(len(log)) if good[i] != bad[i]]
print("changed heads:", changed)
```

```text id="hashlog-out"
heads h1..h4:  1ed5afed 79cf07d0 abb8ad86 ac891312
after the edit: 1ed5afed 2438bd33 350ccf24 a8e72547
changed heads: [2, 3, 4]
```

The edit leaves head 1 unchanged and changes heads 2, 3 and 4, as the figure predicts.

A chain is tamper-evident only if the heads are hard to replace as well. The operator of a log could rebuild the whole chain after an edit and show the new head to everyone who asks. The defence is to sign heads and spread them widely, so that two different heads for the same position are evidence of cheating. Certificate Transparency, specified in RFC 6962, works this way for TLS certificates. Public logs record every TLS certificate that the participating certificate authorities issue. A log that accepts a TLS certificate hands back a signed certificate timestamp (SCT), which promises that the TLS certificate will appear in the log within a fixed delay, and browsers can refuse TLS certificates that arrive without SCTs. Monitors watch the logs for TLS certificates issued for domains they protect. The logs use the tree structure of the [Merkle tree section](#merkle-trees) instead of a plain chain, so that proofs stay short.

## Commitments {#commitments}

In a sealed-bid auction on a public bulletin board, whoever posts last could bid one unit above the best bid so far. Each bidder needs a way to fix a bid now and reveal it later. Each bidder $i$ picks a random 256-bit string $r_i$ and posts

$$
c_i = H(\mathrm{bid}_i \,\|\, r_i).
$$

When bidding closes, every bidder reveals $\mathrm{bid}_i$ and $r_i$, and anyone can recompute $c_i$ and compare.

> [!DEFINITION] Commitment scheme
> In the **commit** phase the committer publishes $c = \mathrm{Commit}(v, r)$ for a value $v$ and fresh randomness $r$. In the **open** phase the committer reveals $v$ and $r$, and anyone checks that they give $c$. The scheme is **hiding** if $c$ reveals nothing about $v$, and **binding** if the committer cannot open $c$ to a different value $v' \ne v$.

For the hash commitment, binding follows from collision resistance: two valid openings $(v, r)$ and $(v', r')$ with $v \ne v'$ would be two different inputs with the same digest. Hiding comes from preimage resistance together with the randomness of $r$. The randomness is essential. Bids are small numbers, so without $r$ anyone can hash every possible bid and see which digest matches. The program below does exactly that for a bid of 730, trying every bid from 1 to 10000, and finds it at once. With a 256-bit $r$ the search would have to cover $2^{256}$ values of $r$ for each bid.

No commitment can be both perfectly hiding and perfectly binding. If only one value $v$ is consistent with $c$, an attacker with unlimited time could try every $(v, r)$ and find it, so hiding holds only against bounded attackers. If every value has some opening of $c$, a committer with unlimited time could find an opening for a value other than the one committed, so binding holds only against bounded committers. Hash commitments are computationally hiding and computationally binding.

**Pedersen commitments** sit at one end of this trade. Take a group of prime order $q$ with generator $g$ and a second element $h$ whose discrete logarithm $x = \log_g h$ nobody knows (the [discrete logarithm problem](/groups-for-cryptography#dlp)). The commitment is

$$
C = g^v h^r .
$$

For every value $v$ there is exactly one $r$ that gives $C$, so $C$ says nothing at all about $v$: the scheme is perfectly hiding. Binding is computational. Two openings $(v, r)$ and $(v', r')$ of the same $C$ give $g^{v - v'} = h^{r' - r}$, so $x = (v - v')/(r' - r) \bmod q$, and a committer who can cheat can compute discrete logarithms.

> [!EXAMPLE] A Pedersen commitment by hand
> Work modulo $p = 23$, where $g = 2$ has order $q = 11$. Let $h = 2^7 \bmod 23 = 13$. To commit to $v = 5$ with $r = 3$:
>
> $$
> \begin{aligned}
> C &= 2^5 \cdot 13^3 = 9 \cdot 12\\
> &= 108 \equiv 16 \pmod{23}.
> \end{aligned}
> $$
>
> Someone who knows $x = 7$ can open the same $C$ as $v' = 1$ with $r' = 2$, because $2^1 \cdot 13^2 = 2 \cdot 8 = 16$. Conversely, the two openings give $x = (5 - 1)/(2 - 3) = -4 \equiv 7 \pmod{11}$.

The program in the box checks these numbers, confirms that each of the 11 possible values has exactly one opening of $C$, and runs the brute-force search on a hash commitment without $r$. The algebra of Pedersen commitments is what makes them useful: multiplying two commitments gives a commitment to the sum of the two committed values.

<details><summary>Full program: hash and Pedersen commitments</summary>

```python title="commit.py"
# Hash commitments for a sealed-bid auction, then Pedersen's commitment in a toy group.
# A learning model: real code draws r with secrets.token_bytes(32) and uses a vetted library.
import hashlib


def commit(bid: int, r: bytes) -> str:
    return hashlib.sha256(bid.to_bytes(4, "big") + r).hexdigest()


r = hashlib.sha256(b"fixed seed so that the run repeats").digest()   # 32 bytes = 256 bits
c = commit(730, r)
print("commitment:", c[:16] + "...")
print("opens as 730:", commit(730, r) == c, " opens as 731:", commit(731, r) == c)

bare = hashlib.sha256((730).to_bytes(4, "big")).hexdigest()           # no r at all
found = next(b for b in range(1, 10001) if hashlib.sha256(b.to_bytes(4, "big")).hexdigest() == bare)
print("bid found from H(bid) by trying 1..10000:", found)

p, q, g, x = 23, 11, 2, 7                  # g has order q mod p; h = g^x, x unknown to the committer
h = pow(g, x, p)
C = pow(g, 5, p) * pow(h, 3, p) % p        # commit to v = 5 with r = 3
print("h =", h, " C =", C)
hits = [sum(pow(g, v, p) * pow(h, t, p) % p == C for t in range(q)) for v in range(q)]
print("openings of C per value v = 0..10:", hits)
v2 = 1                                     # with x, open the same C as v2 instead
r2 = (5 + x * 3 - v2) * pow(x, -1, q) % q
print("second opening (v, r) =", (v2, r2), pow(g, v2, p) * pow(h, r2, p) % p == C)
print("x recovered from the two openings:", (5 - v2) * pow(r2 - 3, -1, q) % q)
```

```text id="commit-out"
commitment: 6e235b92cb6209cd...
opens as 730: True  opens as 731: False
bid found from H(bid) by trying 1..10000: 730
h = 13  C = 16
openings of C per value v = 0..10: [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1]
second opening (v, r) = (1, 2) True
x recovered from the two openings: 7
```

</details>

<Quiz id="q2" />

## Merkle trees {#merkle-trees}

A transparency log or a block of transactions may hold millions of items. A client should be able to check one item without downloading them all. Ralph Merkle's answer, from 1979, is a binary tree of hashes. The leaves are the hashes $\ell_i = H(d_i)$ of the data items, each internal node is the hash of its two children, and the single hash at the top, the **root**, depends on every item. Whoever holds a trusted root, for example one that the log has signed, can check any item against it.

To prove that $d_i$ is in the tree, the server sends the **authentication path**: the sibling of each node on the way from the leaf to the root. The client hashes $d_i$, combines the result with the first sibling, combines that with the next sibling, and so on, and compares the final value with the root. There is one sibling per level, so a tree with $n$ leaves needs $\log_2 n$ hashes.

![A binary tree with eight data items d0 to d7 at the bottom, their leaf hashes l0 to l7 above them, then nodes h01, h23, h45 and h67, then h0-3 and h4-7, then the root. The path from d2 through l2, h23 and h0-3 to the root is drawn in blue. The three siblings l3, h01 and h4-7 are shaded orange and labelled as the proof.](figures/merkle-proof.svg)

*Figure 2. The inclusion proof for $d_2$ in a tree of 8 items: the three orange siblings.*

In Figure 2 the client proves $d_2$ with three hashes. It computes $\ell_2 = H(d_2)$, then $h_{23}$ from $\ell_2$ and $\ell_3$, then $h_{0\text{-}3}$ from $h_{01}$ and $h_{23}$, then the root from $h_{0\text{-}3}$ and $h_{4\text{-}7}$. The sizes stay small as the tree grows. With SHA-256 and $2^{20}$ items, about a million, a proof is $20 \times 32 = 640$ bytes. With $2^{30}$ items, about a billion, it is $30 \times 32 = 960$ bytes. When $n$ is not a power of 2 a path has at most $\lceil \log_2 n \rceil$ hashes, so a Bitcoin block of 1000 transactions needs 10 hashes, or 320 bytes.

**Domain separation.** A plain tree has a weakness: a client can be tricked into treating an internal node as a leaf. The node $h_{01}$ is $H(\ell_0 \,\|\, \ell_1)$. If an attacker claims that the 64-byte string $\ell_0 \,\|\, \ell_1$ is a data item, its leaf hash is $H(\ell_0 \,\|\, \ell_1) = h_{01}$, and the sibling $h_{23}$ carries it to the genuine root. The client accepts an item that was never in the tree. The fix is to hash leaves and nodes differently. RFC 6962 puts the byte 0x00 in front of every leaf and 0x01 in front of every internal node:

$$
\begin{aligned}
\ell_i &= H(\texttt{0x00} \,\|\, d_i),\\
\mathrm{node} &= H(\texttt{0x01} \,\|\, \mathrm{left} \,\|\, \mathrm{right}).
\end{aligned}
$$

A leaf hash and a node hash now come from inputs that differ in their first byte, so one cannot stand in for the other unless the attacker finds a collision. The program builds trees the way RFC 6962 does and reproduces the roots of its published test trees with 1 to 8 leaves. The core is short:

```python id="merkle-core"
def H(b): return hashlib.sha256(b).digest()
def leaf(d): return H(b"\x00" + d)
def node(a, b): return H(b"\x01" + a + b)


def split(n): return 1 << ((n - 1).bit_length() - 1)   # largest power of 2 below n


def root(ds):
    if len(ds) == 1:
        return leaf(ds[0])
    k = split(len(ds))
    return node(root(ds[:k]), root(ds[k:]))


def proof(ds, m):                          # the sibling of every node on the path, leaf level first
    if len(ds) == 1:
        return []
    k = split(len(ds))
    if m < k:
        return proof(ds[:k], m) + [root(ds[k:])]
    return proof(ds[k:], m - k) + [root(ds[:k])]


def verify(d, m, path, r):                 # for a tree whose size is a power of 2
    h = leaf(d)
    for sib in path:
        h = node(h, sib) if m % 2 == 0 else node(sib, h)
        m //= 2
    return h == r
```

```text id="merkle-out"
roots of the RFC 6962 test trees with 1 to 8 leaves: match
proof for d2: 3 hashes, 96 bytes
d2 verifies: True  altered d2 verifies: False
no prefixes, fake 64-byte leaf accepted: True
with prefixes, fake leaf accepted: False
```

The last two lines are the forgery: without prefixes the fake 64-byte leaf is accepted, and with them it is rejected.

<details><summary>Full program: RFC 6962 trees, an inclusion proof and the forgery</summary>

```python title="merkle.py"
# Merkle trees as Certificate Transparency builds them (RFC 6962), checked against published test vectors,
# then an inclusion proof, and the forgery that the 0x00 and 0x01 prefixes prevent.
# A learning model; real logs use a vetted library.
import hashlib


def H(b): return hashlib.sha256(b).digest()
def leaf(d): return H(b"\x00" + d)
def node(a, b): return H(b"\x01" + a + b)


def split(n): return 1 << ((n - 1).bit_length() - 1)   # largest power of 2 below n


def root(ds):
    if len(ds) == 1:
        return leaf(ds[0])
    k = split(len(ds))
    return node(root(ds[:k]), root(ds[k:]))


def proof(ds, m):                          # the sibling of every node on the path, leaf level first
    if len(ds) == 1:
        return []
    k = split(len(ds))
    if m < k:
        return proof(ds[:k], m) + [root(ds[k:])]
    return proof(ds[k:], m - k) + [root(ds[:k])]


def verify(d, m, path, r):                 # for a tree whose size is a power of 2
    h = leaf(d)
    for sib in path:
        h = node(h, sib) if m % 2 == 0 else node(sib, h)
        m //= 2
    return h == r


ds = [b"", b"\x00", b"\x10", b"\x20\x21", b"\x30\x31", b"\x40\x41\x42\x43",
      bytes(range(0x50, 0x58)), bytes(range(0x60, 0x70))]
want = ["6e340b9cffb37a98", "fac54203e7cc696c", "aeb6bcfe274b70a1", "d37ee418976dd957",
        "4e3bbb1f7b478dcf", "76e67dadbcdf1e10", "ddb89be403809e32", "5dc9da79a70659a9"]
assert [root(ds[:n]).hex()[:16] for n in range(1, 9)] == want
print("roots of the RFC 6962 test trees with 1 to 8 leaves: match")

r, path = root(ds), proof(ds, 2)
print("proof for d2:", len(path), "hashes,", 32 * len(path), "bytes")
print("d2 verifies:", verify(ds[2], 2, path, r), " altered d2 verifies:", verify(b"\x11", 2, path, r))

# Without prefixes a node can pose as a leaf: the 64 bytes l0 || l1 "hash to" the node above them.
l = [H(d) for d in ds[:4]]
n01, n23 = H(l[0] + l[1]), H(l[2] + l[3])
fake = l[0] + l[1]
print("no prefixes, fake 64-byte leaf accepted:", H(H(fake) + n23) == H(n01 + n23))
L = [leaf(d) for d in ds[:4]]
fake = L[0] + L[1]
print("with prefixes, fake leaf accepted:", node(leaf(fake), node(L[2], L[3])) == root(ds[:4]))
```

</details>

The costs, for a tree of $n$ leaves stored in full:

| Operation | Time | Space |
|---|---|---|
| Build the tree | $O(n)$ | $O(n)$ |
| Produce an inclusion proof | $O(\log n)$ | $O(\log n)$ |
| Verify a proof | $O(\log n)$ | $O(\log n)$ |
| Change one leaf and update the root | $O(\log n)$ | $O(1)$ extra |
| Append a leaf | $O(\log n)$ | $O(\log n)$ |

Merkle trees are everywhere integrity has to scale. A Bitcoin block header stores the root of the block's transactions, so a light client that keeps only headers can check a payment with a short proof from a full node. The logs of TLS certificates in Certificate Transparency give inclusion proofs and also **consistency proofs**, which show that an older root describes a prefix of the current tree, so a log cannot rewrite history between two signed roots. The file systems ZFS and Btrfs keep a checksum of each block in the pointer to it, a hash tree that catches silent corruption on disk. Git names every file, directory and commit by its hash, which makes a hash tree with many children per node. Package managers such as APT and Homebrew follow the same pattern: one signed or trusted record lists the hashes of the indexes or archives below it.

**Sparse Merkle trees.** Some applications need a tree indexed by key, such as a map from 256-bit account identifiers to balances. A sparse Merkle tree has one leaf position for every possible key, $2^{256}$ of them, almost all empty. It is still practical because all empty subtrees of the same height have the same hash, so the 256 default hashes are computed once, and a proof replaces each default sibling with a single bit. The structure also proves **non-membership**: the path to an empty position shows that a key is absent. Sparse trees serve as authenticated dictionaries, whose answers a client can check against a root, and Ethereum keeps its state in a related structure, a modified Merkle Patricia trie.

<Quiz id="q3" />

<Quiz id="q4" />

## Proof of work {#proof-of-work}

Some systems want an action to cost the person performing it real effort while costing the verifier almost nothing: sending bulk email, creating many fake identities, or choosing who may add the next block to a public ledger. A hash gives such a puzzle. Given a challenge, find a nonce such that

$$
H(\text{challenge} \,\|\, \text{nonce}) < 2^{n-d},
$$

where $n$ is the length of the digest in bits. A number below $2^{n-d}$ has its first $d$ bits equal to zero. Because the output of a good hash behaves like a uniform random number, each try succeeds with probability $2^{-d}$, and the number of tries until the first success is geometric, with [expected value](/probability-for-cryptographers#expectation) $2^d$. The verifier needs one hash to check a claimed nonce.

![A flowchart. A start box sets nonce to 0. An arrow leads to a box that computes h as the hash of the challenge and the nonce. A diamond asks whether h is below 2 to the power n minus d. The yes arrow leads to a box that publishes the nonce. The no arrow leads to a box that adds 1 to the nonce, and an arrow returns from it to the hash box.](figures/pow-loop.svg)

*Figure 3. The mining loop. Each pass is an independent try with success probability $2^{-d}$.*

The puzzle has three properties that matter. It is **hard to compute**, with $2^d$ hashes expected. It is **easy to verify**, with one hash. And it is **progress-free**: tries are independent, so a miner who has failed a million times is no closer to success than one who just started. A miner's chance of finding the next solution is proportional to its share of the total hashing rate, which is what makes the puzzle a fair lottery.

```python title="pow.py"
# Proof of work: find a nonce whose SHA-256 hash starts with d zero bits.
# A learning model; Bitcoin hashes an 80-byte block header twice with SHA-256.
import hashlib


def work(challenge: bytes, d: int):
    target = 1 << (256 - d)                  # h < 2^(256-d) means d leading zero bits
    nonce = 0
    while True:
        h = hashlib.sha256(challenge + nonce.to_bytes(8, "big")).digest()
        if int.from_bytes(h, "big") < target:
            return nonce, h
        nonce += 1


nonce, h = work(b"block 42", 16)
print("d = 16: success on try", nonce + 1, " hash", h.hex()[:16] + "...")
check = hashlib.sha256(b"block 42" + nonce.to_bytes(8, "big")).digest()
print("the verifier's one hash agrees:", check == h)

trials = [work(b"challenge %d" % i, 8)[0] + 1 for i in range(200)]
print("d = 8: mean trials over 200 challenges %.1f (expected %d)" % (sum(trials) / 200, 2 ** 8))
```

```text id="pow-out"
d = 16: success on try 61162  hash 0000537e6fb1d84d...
the verifier's one hash agrees: True
d = 8: mean trials over 200 challenges 235.9 (expected 256)
```

The 16-bit puzzle took 61162 tries, close to the expected $2^{16} = 65536$. At $d = 8$ the average over 200 challenges is near the expected 256.

**Bitcoin** applies SHA-256 twice to an 80-byte block header that contains the hash of the previous header, the root of the block's transactions and the nonce. The network adjusts the target every 2016 blocks so that blocks arrive about every 10 minutes on average, which makes each adjustment period about two weeks. In 2024 the target required on the order of $2^{80}$ hash evaluations per block, summed over all miners.

**Memory-hard proof of work.** SHA-256 runs most efficiently on dedicated chips (ASICs), which concentrates mining in few hands. Several designs tried to make memory the bottleneck instead, since ASICs cannot make fast memory much cheaper. Ethash, which Ethereum used until it moved to proof of stake, made every try read pseudorandom pages from a dataset of several gigabytes. Equihash, used by Zcash, asks for a solution of the generalised birthday problem, which Wagner's algorithm solves with a large table in memory. Both aimed at ASIC resistance. ASICs appeared for both eventually, but they cost more to build and gained less over ordinary hardware.

## Timestamping with hash chains {#timestamping}

A chain of hashes can also fix the order of events in time. In 1991 Stuart Haber and W. Scott Stornetta proposed a time-stamping service that links each stamp to the one before it: the stamp for a document includes the hash of the previous stamp, and the latest hash is published where many people can see it. To backdate a document, the service would have to change every stamp after it, including the published ones. Their linked timestamps are the direct ancestor of the blockchain, where each block header contains the hash of the previous one.

A simpler chain repeats the hash on its own output, $h_{i+1} = H(h_i)$, starting from a secret random $h_0$. Computing forward is easy, but preimage resistance means that someone who sees $h_5$ cannot compute $h_4$. Publishing the last value of such a chain commits to all earlier ones, which can then be revealed one at a time in reverse order, each checkable with one hash. One-time password schemes and some lightweight broadcast authentication protocols use exactly this.

<Quiz id="q5" />

## Deriving keys {#kdf}

A key exchange or a password leaves two parties with a shared secret, but a cipher wants keys that are uniformly random and of a fixed length. A protocol usually wants several of them: one per direction, and separate keys for encryption and for authentication. The tempting shortcut is $K = H(\text{secret} \,\|\, \text{label})$, and it has three problems.

1. **Length extension.** With SHA-256 or any other Merkle-Damgård hash, $H(s \,\|\, \text{label})$ lets anyone compute $H(s \,\|\, \text{label} \,\|\, \text{padding} \,\|\, \text{more})$ without knowing $s$ ([length extension](/hash-functions-and-merkle-damgard)). If one derived value ever leaks, related values follow.
2. **Non-uniform secrets.** A Diffie-Hellman shared secret is a group element, such as the $x$-coordinate of an elliptic-curve point, and its bits are far from uniform. Collision resistance and preimage resistance say nothing about turning such an input into uniform output.
3. **No domain separation.** Two uses that hash the same secret with labels that run together, such as `"key" || "1"` and `"key1"`, get the same key.

**HKDF**, designed by Hugo Krawczyk and specified in RFC 5869, answers all three with two steps built on HMAC, the keyed hash of [the next chapter](/macs-and-hmac):

> [!DEFINITION] HKDF
> - **Extract**: $\mathrm{PRK} = \mathrm{HMAC}_{\text{salt}}(\mathrm{IKM})$. The input keying material IKM may be non-uniform; extraction concentrates its entropy into a pseudorandom key PRK as long as one hash output. The salt is optional, and a random one is used where available.
> - **Expand**: $T_0$ is empty, $T_i = \mathrm{HMAC}_{\mathrm{PRK}}(T_{i-1} \,\|\, \text{info} \,\|\, i)$ with $i$ as one byte, and the output keying material OKM is $T_1 \,\|\, T_2 \,\|\, \cdots$ cut to the length wanted.

![HKDF in two stages. In the extract stage the salt and the input keying material enter an HMAC box, which outputs the pseudorandom key PRK. In the expand stage PRK feeds three HMAC boxes in a row. The first takes info and the counter 1 and outputs T1; the second takes T1, info and 2 and outputs T2; the third takes T2, info and 3 and outputs T3. T1, T2 and T3 are joined and cut to length to give the output keying material.](figures/hkdf.svg)

*Figure 4. HKDF. Extract makes one pseudorandom key; expand stretches it into as many labelled keys as the protocol needs.*

The `info` string names what a key is for, and different labels give independent keys from the same PRK. TLS 1.3 derives every secret of its key schedule this way. Its labels are strings such as "tls13 derived" and "tls13 key", combined with the desired length and a hash of the handshake messages so far. The program in the box reproduces test case 3 of RFC 5869, which uses no salt and no info, and the first two secrets of the TLS 1.3 key schedule from the example handshakes of RFC 8448.

<details><summary>Full program: HKDF and the start of the TLS 1.3 key schedule</summary>

```python title="hkdf_tls.py"
# HKDF-SHA256 (RFC 5869) built on HMAC and checked against the RFC's test case 3,
# then the first two secrets of the TLS 1.3 key schedule, checked against RFC 8448.
# A learning model; real code calls a vetted library.
import hashlib, hmac


def extract(salt, ikm):                    # an empty salt means HashLen zero bytes
    return hmac.new(salt or bytes(32), ikm, hashlib.sha256).digest()


def expand(prk, info, length):
    t, okm, i = b"", b"", 1
    while len(okm) < length:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        okm, i = okm + t, i + 1
    return okm[:length]


prk = extract(b"", bytes([0x0b]) * 22)
okm = expand(prk, b"", 42)
assert prk.hex() == "19ef24a32c717b167f33a91d6f648bdf96596776afdb6377ac434c1c293ccb04"
assert okm.hex() == ("8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879e"
                     "c3454e5f3c738d2d9d201395faa4b61a96c8")
print("RFC 5869 test case 3: PRK and the 42-byte OKM match")


def expand_label(secret, label, context, length):     # HKDF-Expand-Label of RFC 8446
    full = b"tls13 " + label
    info = length.to_bytes(2, "big") + bytes([len(full)]) + full + bytes([len(context)]) + context
    return expand(secret, info, length)


early = extract(b"", bytes(32))            # no pre-shared key: the IKM is 32 zero bytes
derived = expand_label(early, b"derived", hashlib.sha256(b"").digest(), 32)
assert early.hex() == "33ad0a1c607ec03b09e6cd9893680ce210adf300aa1f2660e1b22e10f170f92a"
assert derived.hex() == "6f2615a108c702c5678f54fc9dbab69716c076189c48250cebeac3576c3611ba"
print("TLS 1.3 early secret  ", early.hex()[:16] + "...  (RFC 8448)")
print("TLS 1.3 derived secret", derived.hex()[:16] + "...  (RFC 8448)")
```

```text id="hkdf-tls-out"
RFC 5869 test case 3: PRK and the 42-byte OKM match
TLS 1.3 early secret   33ad0a1c607ec03b...  (RFC 8448)
TLS 1.3 derived secret 6f2615a108c702c5...  (RFC 8448)
```

</details>

## Storing passwords {#passwords}

A server checks passwords without keeping them. It stores a hash, and when a user logs in it hashes the typed password and compares. If the database leaks, the attacker has only hashes and must guess passwords and hash each guess. A hash function used this way should be slow, and SHA-256 was designed to be fast. Suppose an attacker with GPUs tries a list of $10^{10}$ likely passwords at the round rates below. The last column is the time to try all $10^{10}$ guesses, and the Argon2id row uses 64 MiB of memory and 3 passes. The rates are assumptions, and current GPUs are faster still at MD5 and SHA-256, which only strengthens the point.

| Function | Guesses/s | Time |
|---|---|---|
| MD5 | $2 \times 10^{10}$ | 0.5 seconds |
| SHA-256 | $10^{10}$ | 1 second |
| bcrypt (cost 12) | $2 \times 10^{3}$ | about 58 days |
| Argon2id (64 MiB) | $10^{3}$ | about 116 days |

A password-hashing function stretches a one-second search to months. It is slow on purpose, with a cost the server can raise as hardware improves.

- **bcrypt**, by Niels Provos and David Mazières, repeats the expensive key setup of the Blowfish cipher $2^{\text{cost}}$ times. The cost of 12 in the table means $2^{12} = 4096$ iterations, and each step up doubles the work.
- **scrypt**, by Colin Percival, is **memory-hard**: it fills a table of pseudorandom blocks and then reads it in a data-dependent order, so each guess needs $128 \cdot r \cdot N$ bytes of memory. With $N = 2^{14}$ and $r = 8$ that is 16 MiB per guess, which limits how many guesses a GPU or ASIC can run in parallel.
- **Argon2** won the Password Hashing Competition in 2015 and is specified in RFC 9106. The recommended variant, Argon2id, is memory-hard, and the first half of its first pass reads memory in an order that does not depend on the password, which resists cache-timing side channels.

Every password also gets its own random **salt**, about 128 bits, stored next to the hash and fed into it. Without salts, two users with the same password have the same hash, and an attacker can precompute a table of hashes of common passwords (a rainbow table is a compact form of such a table) and apply it to every leaked database at once. A single salt shared by the whole site stops tables computed in advance, but the attacker then builds one table for that site. A unique salt per password forces a separate search for every user. The program in the box checks scrypt against RFC 7914 and shows the same password stored for two users: equal under plain SHA-256, different under salted scrypt.

<details><summary>Full program: salted scrypt</summary>

```python title="passwords.py"
# Salted, memory-hard password hashing with scrypt, checked against two test vectors of RFC 7914.
# A learning model; real systems use a vetted password-hashing library (Argon2id where available).
import hashlib

v1 = hashlib.scrypt(b"", salt=b"", n=16, r=1, p=1, dklen=64)
v2 = hashlib.scrypt(b"password", salt=b"NaCl", n=1024, r=8, p=16, dklen=64)
assert v1.hex() == ("77d6576238657b203b19ca42c18a0497f16b4844e3074ae8dfdffa3fede21442"
                    "fcd0069ded0948f8326a753a0fc81f17e8d3e0fb2e0d3628cf35e20c38d18906")
assert v2.hex() == ("fdbabe1c9d3472007856e7190d01e9fe7c6ad7cbc8237830e77376634b373162"
                    "2eaf30d92e22a3886ff109279d9830dac727afb94a83ee6d8360cbdfa2cc0640")
print("RFC 7914 test vectors: match")

pw = b"letmein"                            # two users choose the same password
print("sha256, alice:", hashlib.sha256(pw).hexdigest()[:16], " bob:", hashlib.sha256(pw).hexdigest()[:16])
salts = {"alice": hashlib.sha256(b"salt for alice").digest()[:16],   # 16 bytes = 128 bits; fixed so the
         "bob": hashlib.sha256(b"salt for bob").digest()[:16]}       # run repeats (use os.urandom(16))
n, r = 2 ** 14, 8
for user, salt in salts.items():
    tag = hashlib.scrypt(pw, salt=salt, n=n, r=r, p=1, dklen=32, maxmem=64 * 2 ** 20)
    print("scrypt, %-5s:" % user, tag.hex()[:16])
print("memory per guess: %d MiB" % (128 * r * n // 2 ** 20))
```

```text id="passwords-out"
RFC 7914 test vectors: match
sha256, alice: 1c8bfe8f801d7974  bob: 1c8bfe8f801d7974
scrypt, alice: 317db1f00e24b50d
scrypt, bob  : 260070da8ccf26a0
memory per guess: 16 MiB
```

</details>

<Quiz id="q6" />

## The random oracle model {#random-oracle}

Many security proofs for hash-based schemes need the hash to behave like a random function in ways no standard property captures, for example that its output on a new input is unpredictable to someone who knows many other outputs. The **random oracle model** (ROM), introduced by Mihir Bellare and Phillip Rogaway in 1993, makes this an assumption: in the proof, $H$ is replaced by a uniformly random function $\{0,1\}^* \to \{0,1\}^n$ that every party, honest or not, can query only as a black box.

Nobody can store a random function on all inputs, but a proof does not need to. The oracle keeps a table and answers lazily: a new query gets a fresh random $n$-bit answer, which is recorded, and a repeated query gets the recorded answer. Because the reduction in a [security proof](/reduction-proofs) plays the oracle, it gains two powers. Every query of the adversary passes through it, so it can extract information from the queries, and it chooses the answers, so it can **program** the oracle with values that suit the proof, as long as they still look random.

RSA-OAEP, Schnorr signatures and the Fiat-Shamir proofs of the next section have security proofs only in this model. The model has a known limit. In 1998 Ran Canetti, Oded Goldreich and Shai Halevi constructed schemes that are secure in the random oracle model but insecure with every concrete hash function. Their schemes are artificial: they are built to misbehave when given a description of the very hash they use, which no real protocol does.

> [!DEEPER] Going deeper: how the separation works
> The scheme of Canetti, Goldreich and Halevi checks whether its input is the code of a program that predicts the hash, that is, a program whose outputs agree with $H$ on many points. With a random oracle no short program predicts $H$, so this test essentially never passes and the scheme behaves like a secure one. With a concrete hash such as SHA-256, the code of SHA-256 itself passes the test, and the scheme then hands over its secret key. The lesson is narrow: a proof in the random oracle model is not a proof for every instantiation.

Standard-model proofs, which assume only concrete properties of the hash, are preferred, but the schemes that have them are often slower or larger. ROM schemes are deployed everywhere, and no practical attack on a deployed scheme has been traced to the gap between the model and a real hash. In practice a ROM proof means the scheme is secure unless the attacker exploits some non-random structure of the particular hash. Length extension is such a structure: plain SHA-256 is easy to tell apart from a random oracle, so designs that need random-oracle behaviour on secret inputs tend to use SHA-3, a truncated SHA-2 variant or HMAC. Treating a ROM proof as a standard-model proof is the pitfall to avoid.

<Quiz id="q7" />

## The Fiat-Shamir transform {#fiat-shamir}

Schnorr's identification protocol lets a prover show that she knows the discrete logarithm $x$ of a public key $y = g^x$ in a group of prime order $q$, without revealing it.

1. The prover picks a random $k$ and sends the commitment $R = g^k$.
2. The verifier sends a random challenge $e$.
3. The prover answers $s = k - e x \bmod q$.
4. The verifier accepts if $g^s y^e = R$, which holds because $g^{k - ex} g^{xe} = g^k$.

The order matters. A cheating prover who knew $e$ in advance could pick any $s$ and send $R = g^s y^e$, which passes the check without $x$. The protocol is sound because $e$ arrives after $R$ is fixed.

Amos Fiat and Adi Shamir observed in 1986 that a hash can play the verifier. The prover computes the challenge herself as

$$
e = H(R \,\|\, m),
$$

which she cannot predict before fixing $R$ because $H$ behaves like a random oracle. Including a message $m$ turns the proof into a **Schnorr signature** $(R, s)$ on $m$. The program uses the toy group from the Pedersen example, with $x = 7$, so $y = 13$, and the nonce $k = 4$.

```python title="fiat_shamir.py"
# Schnorr signatures from Fiat-Shamir in a toy group, and why the hash must cover R.
# A learning model: real groups have 256-bit order, and k must be secret and fresh.
import hashlib

p, q, g = 23, 11, 2                        # g has order q = 11 modulo p = 23
x = 7                                      # secret key
y = pow(g, x, p)                           # public key y = g^x


def H(*parts):                             # hash to a challenge in Z_q
    return int.from_bytes(hashlib.sha256(b"|".join(parts)).digest(), "big") % q


def sign(m, k):
    R = pow(g, k, p)
    e = H(str(R).encode(), m)
    return R, (k - e * x) % q


def verify(m, R, s):                       # g^s * y^e = g^(k - e x) * g^(x e) = g^k = R
    return pow(g, s, p) * pow(y, H(str(R).encode(), m), p) % p == R


R, s = sign(b"pay 5", k=4)
print("y =", y, " R =", R, " e =", H(str(R).encode(), b"pay 5"), " s =", s, " valid:", verify(b"pay 5", R, s))

e = H(b"pay 500")                          # a broken variant: the challenge hashes only m
s_f = 3                                    # the forger picks s first ...
R_f = pow(g, s_f, p) * pow(y, e, p) % p    # ... then solves for R, with no secret key
print("forgery against e = H(m):", pow(g, s_f, p) * pow(y, H(b"pay 500"), p) % p == R_f)
print("same pair against e = H(R | m):", verify(b"pay 500", R_f, s_f))
```

```text id="fiat-shamir-out"
y = 13  R = 16  e = 5  s = 2  valid: True
forgery against e = H(m): True
same pair against e = H(R | m): False
```

The signature is $R = 16$ and $s = 2$, and the check holds: $2^2 \cdot 13^5 \equiv 4 \cdot 4 = 16 \pmod{23}$. The last two lines show what goes wrong when the hash covers too little. If the challenge is $H(m)$ alone, it is known before $R$ is chosen, and the forger runs the cheating strategy above. Hashing too little in the Fiat-Shamir step has broken real implementations of zero-knowledge proof systems, so the rule is to hash the commitment, the message and the public parameters together.

Fiat-Shamir is behind Schnorr signatures and EdDSA, the non-interactive zero-knowledge proofs called zk-SNARKs, and ML-DSA (Dilithium), the post-quantum signature standard FIPS 204, which applies it to a lattice-based identification protocol.

<Quiz id="q8" />

## A last exercise {#last-exercise}

A transparency log holds $2^{24}$ entries, about 16.8 million, in an RFC 6962 Merkle tree with SHA-256. A client holds a signed root. How many bytes is an inclusion proof, and how many SHA-256 computations does the client perform to check one entry? If the log grows to $2^{25}$ entries, by how much does the proof grow?

> [!SOLUTION] Show solution
> 1. The tree has $\log_2 2^{24} = 24$ levels below the root, so the proof holds 24 sibling hashes.
> 2. Each SHA-256 hash is 32 bytes, so the proof is $24 \times 32 = 768$ bytes.
> 3. The client hashes the entry once to get its leaf, then combines with each of the 24 siblings, so it computes $1 + 24 = 25$ hashes.
> 4. Doubling the log to $2^{25}$ entries adds one level, so the proof gains one hash, 32 bytes, and becomes $25 \times 32 = 800$ bytes.

## Sources {#sources}

- W3C, "Subresource Integrity", W3C Recommendation, June 2016.
- B. Laurie, A. Langley and E. Kasper, RFC 6962, "Certificate Transparency", June 2013 (public logs of TLS certificates).
- R. C. Merkle, "Secrecy, Authentication, and Public Key Systems", PhD thesis, Stanford University, 1979.
- T. P. Pedersen, "Non-Interactive and Information-Theoretic Secure Verifiable Secret Sharing", CRYPTO 1991.
- S. Nakamoto, "Bitcoin: A Peer-to-Peer Electronic Cash System", 2008.
- A. Biryukov and D. Khovratovich, "Equihash: Asymmetric Proof-of-Work Based on the Generalized Birthday Problem", NDSS 2016.
- D. Wagner, "A Generalized Birthday Problem", CRYPTO 2002.
- S. Haber and W. S. Stornetta, "How to Time-Stamp a Digital Document", Journal of Cryptology, 1991.
- H. Krawczyk, "Cryptographic Extraction and Key Derivation: The HKDF Scheme", CRYPTO 2010.
- H. Krawczyk and P. Eronen, RFC 5869, "HMAC-based Extract-and-Expand Key Derivation Function (HKDF)", May 2010.
- E. Rescorla, RFC 8446, the specification of TLS 1.3, August 2018; M. Thomson, RFC 8448, "Example Handshake Traces for TLS 1.3", January 2019.
- N. Provos and D. Mazières, "A Future-Adaptable Password Scheme", USENIX Annual Technical Conference 1999.
- C. Percival and S. Josefsson, RFC 7914, "The scrypt Password-Based Key Derivation Function", August 2016.
- A. Biryukov, D. Dinu, D. Khovratovich and S. Josefsson, RFC 9106, "Argon2 Memory-Hard Function for Password Hashing and Proof-of-Work Applications", September 2021.
- M. Bellare and P. Rogaway, "Random Oracles are Practical: A Paradigm for Designing Efficient Protocols", ACM CCS 1993.
- R. Canetti, O. Goldreich and S. Halevi, "The Random Oracle Methodology, Revisited", STOC 1998; Journal of the ACM, 2004.
- A. Fiat and A. Shamir, "How to Prove Yourself: Practical Solutions to Identification and Signature Problems", CRYPTO 1986.
- C. P. Schnorr, "Efficient Signature Generation by Smart Cards", Journal of Cryptology, 1991.
- Q. Dao, J. Miller, O. Wright and P. Grubbs, "Weak Fiat-Shamir Attacks on Modern Proof Systems", IEEE Symposium on Security and Privacy 2023.
- NIST, FIPS 204, "Module-Lattice-Based Digital Signature Standard", August 2024.
