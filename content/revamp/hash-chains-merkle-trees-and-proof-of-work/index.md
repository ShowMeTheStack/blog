---
title: "Hash Chains, Merkle Trees, Proof of Work and Nakamoto Consensus"
slug: "hash-chains-merkle-trees-and-proof-of-work"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a blockchain makes its history tamper-evident with hash chains, Merkle trees and signatures, how Bitcoin's proof of work prices a rewrite of that history, and what the formal analysis of Nakamoto consensus proves about forks, confirmations and selfish mining."
tags: [cryptography, blockchain, bitcoin, ethereum, merkle-tree, proof-of-work, secp256k1, nakamoto-consensus, selfish-mining]
series: "cryptography"
series_order: 71
teaches: [crypto-blockchain-hash-chain, crypto-genesis-block, crypto-trusted-head, crypto-bitcoin-merkle-tree, crypto-merkle-duplicate-transaction-flaw, crypto-sparse-merkle-non-membership, crypto-transaction-signatures, crypto-blockchain-addresses, crypto-keccak-256-vs-sha3-256, crypto-taproot-schnorr, crypto-android-securerandom-incident, crypto-bitcoin-target-and-difficulty, crypto-difficulty-retargeting, crypto-mining-pools, crypto-double-spend, crypto-majority-attack, crypto-bitcoin-vs-ethereum-primitives, crypto-the-merge, crypto-smart-contract-determinism, crypto-dao-reentrancy, crypto-longest-chain-rule, crypto-honest-majority, crypto-pow-sybil-resistance, crypto-bitcoin-backbone, crypto-common-prefix, crypto-chain-quality, crypto-chain-liveness, crypto-probabilistic-finality, crypto-nakamoto-catch-up-probability, crypto-confirmation-depth, crypto-network-delay-models, crypto-selfish-mining, crypto-selfish-mining-threshold, crypto-stubborn-mining, crypto-optimal-selfish-mining]
mentions: [crypto-hash-chain-log, crypto-linked-timestamping, crypto-merkle-tree, crypto-merkle-inclusion-proof, crypto-merkle-domain-separation, crypto-sparse-merkle-tree, crypto-proof-of-work, crypto-memory-hard-pow, crypto-second-preimage-resistance, crypto-collision-resistance, crypto-keccak-f, ecdsa, ecdsa-nonce-reuse, rfc6979-deterministic-nonces, schnorr-signatures, crypto-musig2, crypto-rogue-key-attack, crypto-secp256k1, crypto-nist-prime-curves, crypto-bls12-381, crypto-ethereum-consensus-bls, crypto-certificate-transparency, crypto-ct-consistency-proof, crypto-hash-commitment, crypto-random-oracle-model]
prerequisites: [applications-of-hash-functions, hash-functions-and-merkle-damgard, schnorr-dsa-and-ecdsa, standard-curves-and-key-sizes, probability-for-cryptographers]
merged_from: []
---

In 2008 Satoshi Nakamoto circulated a nine-page paper describing electronic cash that one person could send to another over the internet with no bank in between. Blockchains have been called "trustless" ever since, and the word is misleading. The trust is still there, but it has moved: into the hardness of finding hash collisions and discrete logarithms, into the code that implements an elliptic curve and a signature scheme, and into the assumption that most of the computing power is honest.

This chapter takes those building blocks in turn: the hash chain, the Merkle tree, transaction signatures and proof of work. It then compares the primitives that Bitcoin and Ethereum chose, and ends with what the formal analysis of Nakamoto consensus proves about forks, confirmations and selfish mining. The programs are small models written for learning; real systems use vetted libraries.

**Prerequisites:** [hash chains, Merkle trees and proof of work](/applications-of-hash-functions#hash-chains) as general tools, [collision resistance](/hash-functions-and-merkle-damgard#collision-resistance) and [second preimages](/hash-functions-and-merkle-damgard#preimages), [ECDSA](/schnorr-dsa-and-ecdsa#ecdsa) and [Schnorr signatures](/schnorr-dsa-and-ecdsa#fiat-shamir), and [expectation](/probability-for-cryptographers#expectation).

## A chain of blocks {#hash-chain}

A ledger shared by strangers must first show that a payment, once written down, has not been changed. Blockchains do this with a structure that is older than Bitcoin by decades. Lamport used a chain of hashes for one-time passwords in 1981, and Haber and Stornetta chained time-stamped documents together in 1991 ([timestamping with hash chains](/applications-of-hash-functions#timestamping) shows how).

Each block stores its own data and the hash of the block before it:

$$
B_i = \bigl(\mathrm{data}_i,\; H(B_{i-1})\bigr), \qquad i \ge 1 .
$$

The first block, $B_0$, is the **genesis block**. It has no predecessor, and its contents are written into the software of every node, so it anchors the chain. The hash of the newest block is called the **head**.

![Four blocks stacked from top to bottom: the genesis block B0, then B1, B2 and B3, each later block storing its data and the hash of the block above it, drawn as an arrow pointing up. B1 is red because its data was edited from 5 to 50. B2 and B3 are orange with dashed borders: the hash stored in B2 no longer matches, and repairing it changes the hash of B2, so B3 and the head must change too. At the bottom the head, the hash of B3, points up to B3.](figures/chain-tamper.svg)

*Figure 1. Editing one block. Every later block, and finally the head, must change to hide the edit.*

Suppose someone edits the data of $B_1$. Then $H(B_1)$ changes, and the copy of it stored in $B_2$ no longer matches. To hide the edit the forger must also replace the pointer stored in $B_2$, which changes $H(B_2)$ and breaks the pointer in $B_3$, and so on up to the head. One edit forces a change in every later block. The forger cannot escape by finding a different $B_1'$ with the same hash as $B_1$, because that is a second preimage. Collision resistance is the property usually quoted, since it implies second-preimage resistance, but for a block that already exists, second-preimage resistance is what the argument needs.

The chain is **append-only** in a precise sense: anyone may add a block $B_{n+1}$ after the head, and a change to any existing block $B_k$ with $k \le n$ is detected by everyone who knows the head. The program builds a four-block chain, edits block 1, and then plays a forger who recomputes every later pointer.

```python title="chain.py"
# A toy blockchain: each block holds its data and the hash of the block before it.
# A learning model; real systems use a vetted library.
import hashlib


def H(block):
    return hashlib.sha256((block["prev"] + block["data"]).encode()).hexdigest()


def build(datas):
    chain, prev = [], "0" * 64                 # the genesis block points at 64 zero digits
    for d in datas:
        chain.append({"data": d, "prev": prev})
        prev = H(chain[-1])
    return chain, prev                         # prev is now the hash of the head


def broken(chain):                             # blocks whose stored pointer is wrong
    return [i for i in range(1, len(chain)) if chain[i]["prev"] != H(chain[i - 1])]


chain, head = build(["genesis", "alice pays bob 5", "bob pays carol 2", "carol pays dave 1"])
print("head", head[:16], "broken links:", broken(chain))
chain[1]["data"] = "alice pays bob 50"         # tamper with block 1
print("after the edit, broken links:", broken(chain))
forged, new_head = build([b["data"] for b in chain])      # recompute every later hash
print("forged chain, broken links:", broken(forged), " same head:", new_head == head)
```

```text id="chain-out"
head dee4887abddfd56f broken links: []
after the edit, broken links: [2]
forged chain, broken links: []  same head: False
```

The edit breaks exactly one link, the pointer stored in block 2. The forger then rebuilds blocks 2 and 3 and obtains a chain with no broken links at all, whose head differs from the old one.

That last line marks the limit of a hash chain. Tamper evidence is relative to a head that the verifier already trusts; without one, a completely substituted chain is as self-consistent as the real one, and recomputing it is cheap. A blockchain therefore needs one more ingredient, which either makes rebuilding the chain expensive (proof of work, later in this chapter) or makes every block attributable to a known party who can be punished for signing two histories (proof of stake).

<Quiz id="q1" />

## Merkle trees in a block {#merkle}

A phone wallet that wants to check that its payment is in a block should not have to download the block's few thousand transactions. Every block header therefore carries the root of a [Merkle tree](/applications-of-hash-functions#merkle-trees) over the block's transactions. Each leaf is the hash of one transaction, $h_i = H(T_i)$, each internal node is the hash of its two children, $H(\text{left} \,\|\, \text{right})$, and the root $R$ depends on every transaction.

**A four-transaction block.** With transactions $T_1, \dots, T_4$ the tree has two levels above the leaves:

$$
\begin{aligned}
H_{12} &= H(h_1 \,\|\, h_2),\\
H_{34} &= H(h_3 \,\|\, h_4),\\
R &= H(H_{12} \,\|\, H_{34}).
\end{aligned}
$$

To prove that $T_3$ is in the block, a full node sends the **authentication path** $(h_4, H_{12})$, the sibling of each node on the way from $T_3$ to the root. The verifier, who holds the header and therefore $R$,

1. computes $h_3 = H(T_3)$,
2. computes $H_{34} = H(h_3 \,\|\, h_4)$,
3. computes $R' = H(H_{12} \,\|\, H_{34})$,
4. accepts if and only if $R' = R$.

The proof is 2 hashes, one per level. In general a tree of $n$ leaves needs $\lceil \log_2 n \rceil$ sibling hashes, against all $n$ transactions for the naive check. For a block of about 2000 transactions, $\lceil \log_2 2000 \rceil = 11$, so with 32-byte hashes the proof is $11 \times 32 = 352$ bytes.

Two details matter. At each level the verifier must know whether the sibling sits on the left or the right, because $H(a \,\|\, b) \ne H(b \,\|\, a)$; the bits of the leaf's position supply the sides. And the proof shows membership only under a trusted root, which for a light client means a header on the chain it believes is the real one.

**Bitcoin's tree.** In Bitcoin $H$ is SHA-256 applied twice, written SHA-256d. When a level has an odd number of nodes, its last node is paired with a copy of itself. Figure 2 shows a block of five transactions, where this happens on two levels.

![Bitcoin's Merkle tree over transactions T1 to T5. Above them are leaf hashes h1 to h5, then H12, H34 and H55, where H55 is h5 hashed with itself, drawn with a double edge, then H1234 and H5555, where H5555 is H55 hashed with itself, again a double edge, then the root. The verifier's path h3, H34, H1234 and the root is blue; the proof h4, H12 and H5555 is orange.](figures/btc-merkle.svg)

*Figure 2. A block of five transactions. The proof for T3 has three hashes.*

The program builds the tree for block 100000 of the Bitcoin chain, whose four transaction identifiers and Merkle root are public, and checks a proof for $T_3$. The core is four short functions.

```python id="merkle-core"
def H(b): return hashlib.sha256(hashlib.sha256(b).digest()).digest()


def levels(leaves):                            # every level of the tree, leaves first
    out = [leaves]
    while len(out[-1]) > 1:
        lv = out[-1] + out[-1][-1:] * (len(out[-1]) % 2)    # repeat the last hash if odd
        out.append([H(lv[i] + lv[i + 1]) for i in range(0, len(lv), 2)])
    return out


def proof(leaves, i):                          # (sibling, is the sibling on the right?) per level
    path = []
    for lv in levels(leaves)[:-1]:
        lv = lv + lv[-1:] * (len(lv) % 2)
        path.append((lv[i ^ 1], i % 2 == 0))
        i //= 2
    return path


def verify(h, path, root):
    for sib, right in path:
        h = H(h + sib) if right else H(sib + h)
    return h == root
```

```text id="merkle-out"
root equals block 100000's: True
proof for T3: 2 hashes, verifies: True
same proof, sides swapped: False
[T1,T2,T3] and [T1,T2,T3,T3] share a root: True
```

<details><summary>Full program: block 100000 and the repeated transaction</summary>

```python title="btc_merkle.py"
# Bitcoin's Merkle tree: double SHA-256, and an odd level repeats its last hash.
# Checked against block 100000, whose four transactions and Merkle root are public.
# A learning model; real nodes use a vetted library.
import hashlib


def H(b): return hashlib.sha256(hashlib.sha256(b).digest()).digest()


def levels(leaves):                            # every level of the tree, leaves first
    out = [leaves]
    while len(out[-1]) > 1:
        lv = out[-1] + out[-1][-1:] * (len(out[-1]) % 2)    # repeat the last hash if odd
        out.append([H(lv[i] + lv[i + 1]) for i in range(0, len(lv), 2)])
    return out


def proof(leaves, i):                          # (sibling, is the sibling on the right?) per level
    path = []
    for lv in levels(leaves)[:-1]:
        lv = lv + lv[-1:] * (len(lv) % 2)
        path.append((lv[i ^ 1], i % 2 == 0))
        i //= 2
    return path


def verify(h, path, root):
    for sib, right in path:
        h = H(h + sib) if right else H(sib + h)
    return h == root


TX = ["8c14f0db3df150123e6f3dbbf30f8b955a8249b62ac1d1ff16284aefa3d06d87",
      "fff2525b8931402dd09222c50775608f75787bd2b87e56995a7bdd30f79702c4",
      "6359f0868171b1d194cbee1af2f16ea598ae8fad666d9b012c8ed2b79a236ec4",
      "e9a66845e05d5abc0ad04ec80f774a7e585c6e8db975962d069a522137b80c1d"]
ROOT = "f3e94742aca4b5ef85488dc37c06c3282295ffec960994b2c0d5ac2a25a95766"
leaves = [bytes.fromhex(t)[::-1] for t in TX]  # hashes are displayed byte-reversed
root = levels(leaves)[-1][0]
print("root equals block 100000's:", root[::-1].hex() == ROOT)
p = proof(leaves, 2)                           # prove T3, at index 2
print("proof for T3:", len(p), "hashes, verifies:", verify(leaves[2], p, root))
print("same proof, sides swapped:", verify(leaves[2], [(s, not r) for s, r in p], root))
odd, padded = leaves[:3], leaves[:3] + leaves[2:3]
print("[T1,T2,T3] and [T1,T2,T3,T3] share a root:", levels(odd)[-1] == levels(padded)[-1])
```

</details>

The swapped proof fails because concatenation is not commutative. The last line shows a real flaw. Because the last hash is repeated, the transaction lists $[T_1, T_2, T_3]$ and $[T_1, T_2, T_3, T_3]$ have the same root, so a header does not pin down a unique list. In 2012 this became a denial-of-service bug (CVE-2012-2459): an attacker sent a node an invalid copy of a genuine block with a transaction repeated, the node recorded the shared block hash as invalid, and it then refused the genuine block. Bitcoin Core now detects the repetition. Bitcoin's tree also has no domain separation between leaves and internal nodes. The trees of Certificate Transparency in RFC 6962, which log TLS certificates, prefix every leaf with the byte 0x00 and every node with 0x01, for the reason given in [domain separation](/applications-of-hash-functions#merkle-trees).

### Sparse trees and append-only logs {#sparse}

The trees above prove that an item is present. Some systems must also prove that an item is absent, for example that a key-transparency directory holds no second public key for a user. A **sparse Merkle tree** gives every possible 256-bit key its own leaf position, $2^{256}$ positions in all. Almost every leaf is empty and holds a fixed default value, so all empty subtrees of the same height have the same hash, and the 256 default hashes are computed once. 
To prove that a key is absent, the server sends the authentication path to that key's leaf, showing that the leaf holds the default value. Each key has exactly one possible position, so there is nowhere else it could be. CONIKS, a key-transparency design from 2015, and the verifiable-map mode of Google's Trillian used sparse trees (Trillian's map mode is no longer maintained), and some layer-2 systems keep their state in one.

Certificate Transparency makes the other choice for TLS certificates. Its logs are append-only Merkle trees in the order entries arrive, and besides inclusion proofs they give [consistency proofs](/certificate-transparency-and-lets-encrypt#consistency-proofs), which show that an older root describes a prefix of the current tree. A sparse tree answers the question of what value a key has now; an append-only tree answers the question of whether the history has been kept intact.

<Quiz id="q2" />

## Signing transactions {#signatures}

A hash chain fixes the history; signatures decide who may spend what. A coin is locked to a public key, and spending it requires a signature over the spending transaction made with the matching private key. Miners and validators verify the signature before they include the transaction in a block.

**Addresses.** Users publish an address instead of a public key. In Bitcoin's original pay-to-public-key-hash format the address encodes $\mathrm{HASH160}(pk) = \mathrm{RIPEMD160}(\mathrm{SHA256}(pk))$, a 20-byte hash, so the key itself stays hidden until its owner spends the coin. An Ethereum address is bytes 12 to 31, the final 20, of the 32-byte Keccak-256 digest of the 64-byte uncompressed public key.

Keccak-256 is the hash that won the SHA-3 competition, in its submitted form. NIST's SHA3-256 uses the same [Keccak-f permutation](/sha-2-sha-3-and-modern-hashes#keccak-f) and the same sponge with a different padding rule, so the two give different digests for every input. Ethereum fixed its hash before the standard was final and kept the original. The program in the box builds both from one permutation, checks SHA3-256 against Python's hashlib, and derives the address of the private key $d = 1$, whose public key is the generator $G$.

<details><summary>Full program: Keccak-256 and an Ethereum address</summary>

```python title="address.py"
# Ethereum address of private key 1: the last 20 bytes of Keccak-256 of the public key.
# A learning model; real wallets use a vetted library.
import hashlib
from keccak import keccak256, sha3_256
from secp256k1 import G, N, P, mul

EMPTY = "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470"
tests = [b"", b"abc", bytes(range(200))]
print("same permutation as hashlib's SHA3-256:",
      all(sha3_256(m) == hashlib.sha3_256(m).digest() for m in tests))
print("Keccak-256 of empty input is the known value:", keccak256(b"").hex() == EMPTY)
print("and differs from SHA3-256 of empty input:", keccak256(b"") != sha3_256(b""))
print("G on the curve:", (G[1] ** 2 - G[0] ** 3 - 7) % P == 0, " N*G is infinity:", mul(N) is None)

d = 1                                          # a private key that nobody should use
X, Y = mul(d)
pub = X.to_bytes(32, "big") + Y.to_bytes(32, "big")           # 64 bytes, no 0x04 prefix
print("public key bytes:", len(pub))
print("address:", keccak256(pub)[12:].hex())
```

```python title="keccak.py"
# Keccak-f[1600] and the sponge, from FIPS 202, for learning. One permutation serves
# SHA3-256 (padding byte 0x06) and Ethereum's Keccak-256 (the original padding, 0x01).
M = (1 << 64) - 1
ROT, RC = [0] * 25, []
x, y = 1, 0
for t in range(24):                            # rotation offsets of the rho step
    ROT[x + 5 * y] = (t + 1) * (t + 2) // 2 % 64
    x, y = y, (2 * x + 3 * y) % 5
r = 1
for _ in range(24):                            # round constants from the standard's LFSR
    c = 0
    for j in range(7):
        r = ((r << 1) ^ ((r >> 7) * 0x71)) & 0xFF
        if r & 2:
            c |= 1 << ((1 << j) - 1)
    RC.append(c)


def rol(v, n):
    return ((v << n) | (v >> (64 - n))) & M if n else v


def keccak_f(A):                               # 25 lanes of 64 bits, lane (x, y) at A[x + 5y]
    for rc in RC:
        C = [A[i] ^ A[i + 5] ^ A[i + 10] ^ A[i + 15] ^ A[i + 20] for i in range(5)]
        A = [A[i] ^ C[(i - 1) % 5] ^ rol(C[(i + 1) % 5], 1) for i in range(25)]      # theta
        B = [0] * 25
        for i in range(25):                                                         # rho, pi
            B[i // 5 + 5 * ((2 * (i % 5) + 3 * (i // 5)) % 5)] = rol(A[i], ROT[i])
        A = [B[i] ^ (~B[(i + 1) % 5 + i // 5 * 5] & B[(i + 2) % 5 + i // 5 * 5])   # chi
             for i in range(25)]
        A[0] ^= rc                                                                  # iota
    return A


def sponge256(msg, pad, rate=136):             # 256-bit output, capacity 512 bits
    p = bytearray(msg + bytes([pad]) + bytes((-len(msg) - 1) % rate))
    p[-1] |= 0x80
    A = [0] * 25
    for o in range(0, len(p), rate):
        for i in range(rate // 8):
            A[i] ^= int.from_bytes(p[o + 8 * i:o + 8 * i + 8], "little")
        A = keccak_f(A)
    return b"".join(a.to_bytes(8, "little") for a in A[:4])


def keccak256(msg):
    return sponge256(msg, 0x01)


def sha3_256(msg):
    return sponge256(msg, 0x06)
```

```python title="secp256k1.py"
# The curve y^2 = x^3 + 7 over the prime field of SEC 2, in affine coordinates, for learning.
P = 2**256 - 2**32 - 977
N = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141     # order of G
G = (int("79BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798", 16),
     int("483ADA7726A3C4655DA4FBFC0E1108A8FD17B448A68554199C47D08FFB10D4B8", 16))


def add(p, q):                                 # None is the point at infinity
    if p is None or q is None:
        return p or q
    if p[0] == q[0] and (p[1] + q[1]) % P == 0:
        return None
    if p == q:
        lam = 3 * p[0] * p[0] * pow(2 * p[1], -1, P)
    else:
        lam = (q[1] - p[1]) * pow(q[0] - p[0], -1, P)
    x = (lam * lam - p[0] - q[0]) % P
    return x, (lam * (p[0] - x) - p[1]) % P


def mul(k, p=G):                               # double and add
    r = None
    while k:
        if k & 1:
            r = add(r, p)
        p, k = add(p, p), k >> 1
    return r
```

```text id="address-out"
same permutation as hashlib's SHA3-256: True
Keccak-256 of empty input is the known value: True
and differs from SHA3-256 of empty input: True
G on the curve: True  N*G is infinity: True
public key bytes: 64
address: 7e5f4552091a69125d5dfcb7b8c2659029395bdf
```

</details>

The digest of the empty input is a constant every Ethereum client knows, since it is the code hash of every account that has no code, and the program reproduces it before it computes the address.

**ECDSA on secp256k1.** Bitcoin has signed with ECDSA over the curve secp256k1 since its first release, and Ethereum accounts do the same. [ECDSA](/schnorr-dsa-and-ecdsa#ecdsa) signs a message hash $z$ with the private key $d$ and a fresh nonce $k$:

$$
\begin{aligned}
r &= x(kG) \bmod n,\\
s &= k^{-1}(z + r d) \bmod n .
\end{aligned}
$$

The nonce must never repeat. If two different hashes $z_1$ and $z_2$ are signed with the same $k$, both signatures carry the same $r$, and subtracting the two equations for $s$ gives

$$
\begin{aligned}
k &= \frac{z_1 - z_2}{s_1 - s_2} \bmod n,\\
d &= \frac{s_1 k - z_1}{r} \bmod n .
\end{aligned}
$$

Anyone who sees the two valid signatures on the chain can do this, and then take every coin locked to that key. [Nonce reuse](/schnorr-dsa-and-ecdsa#nonce-reuse) treats the attack fully, including what happens when only a few bits of each nonce leak.

<details><summary>Full program: recovering a key from a repeated nonce</summary>

```python title="nonce_reuse.py"
# ECDSA on secp256k1 with one nonce used twice: anyone can solve for the private key.
# A learning model; real wallets use a vetted library with RFC 6979 nonces.
import hashlib
from secp256k1 import N, mul


def z(msg):
    return int.from_bytes(hashlib.sha256(msg).digest(), "big") % N


def sign(d, k, msg):
    r = mul(k)[0] % N
    return r, pow(k, -1, N) * (z(msg) + r * d) % N


d = int.from_bytes(hashlib.sha256(b"a wallet's private key").digest(), "big") % N
k = 2010                                       # the same nonce for every signature
m1, m2 = b"pay alice 1 coin", b"pay bob 2 coins"
(r1, s1), (r2, s2) = sign(d, k, m1), sign(d, k, m2)
print("same r in both signatures:", r1 == r2)
k_found = (z(m1) - z(m2)) * pow(s1 - s2, -1, N) % N
d_found = (s1 * k_found - z(m1)) * pow(r1, -1, N) % N
print("recovered nonce:", k_found, " recovered key correct:", d_found == d)
```

```text id="nonce-out"
same r in both signatures: True
recovered nonce: 2010  recovered key correct: True
```

</details>

This is what happened in August 2013. Android's Java SecureRandom class could fail to seed itself properly, several Bitcoin wallet apps produced signatures with repeated nonces, and thieves who scanned the chain extracted the private keys and took the coins. The PlayStation 3 code-signing key had fallen in 2010 to the same algebra through a different mistake: Sony used one fixed value of $k$ for every signature, a programming error rather than a broken random generator. RFC 6979, by Thomas Pornin, was published the same August. It derives $k$ deterministically from the private key and the message hash with HMAC-DRBG, so a signature no longer depends on the system's random generator ([deterministic nonces](/schnorr-dsa-and-ecdsa#nonce-generation)). Deterministic nonces cure the random-generator failure; they do nothing against side channels that leak bits of $k$.

**Schnorr and Taproot.** The Taproot upgrade, activated in November 2021 at block 709632, added Schnorr signatures on the same curve, specified in BIP 340. A Schnorr signature is linear in the key and the nonce, which has three consequences. Several signers can jointly produce one signature that looks like a single-signer one, which saves space and hides the fact that a multi-party policy exists; this needs an interactive protocol such as [MuSig2](/threshold-and-multi-signatures#musig2) (BIP 327), because simply adding public keys invites a [rogue-key attack](/pairings-and-bls-signatures#rogue-key). Many signatures can be verified together in a batch faster than one at a time, which ECDSA does not support efficiently. And Schnorr signatures have a security proof from the discrete-logarithm assumption in the random-oracle model, whereas the known proofs for ECDSA need further idealised assumptions.

<Quiz id="q3" />

## Proof of work in Bitcoin {#pow}

Nakamoto's paper made a [hash puzzle](/applications-of-hash-functions#proof-of-work) the price of writing a block. For a block header $\mathit{hdr}$ and a target $D$, a miner must find a nonce $n$ with

$$
H(\mathit{hdr} \,\|\, n) < D ,
$$

where in Bitcoin $H$ is SHA-256d of the 80-byte header and the nonce is a 4-byte field inside it. Each try succeeds with probability $D/2^{256}$, so the expected number of tries is $2^{256}/D$, and a lower target is harder. Three properties make the puzzle suitable.

- **Adjustable.** The network can move $D$ to keep the block rate steady as the total hash power changes.
- **Progress-free.** Every try is independent, so a miner who has failed for an hour is no closer to success than one who has just started. Blocks are therefore found approximately as a Poisson process, the time between blocks is exponentially distributed, and a miner's chance of finding the next block equals its share of the total hash rate.
- **Cheap to verify.** Checking the work in a block costs one hash evaluation.

The header stores the target compactly in a 4-byte field called bits: one byte of exponent $e$ and three bytes of mantissa $m$, with $D = m \cdot 256^{e-3}$. The first block, mined on 3 January 2009, has the easiest target Bitcoin allows, $D_1 = \texttt{0xffff} \cdot 2^{208}$, and it defines **difficulty 1**. The **difficulty** $d$ that block explorers report is $D_1 / D$, the factor by which the current puzzle is harder than the first, so a block at difficulty $d$ needs about

$$
\frac{2^{256}}{D_1}\, d = \frac{2^{48}}{65535}\, d \approx d \cdot 2^{32}
$$

hashes. Difficulty and target move in opposite directions: a harder puzzle has a larger $d$ and a smaller $D$. The program checks the work in that first block.

```python title="genesis.py"
# Bitcoin's proof of work on its first block: double SHA-256 of the 80-byte header
# must be below the target encoded in the header's "bits" field.
import hashlib

HDR = bytes.fromhex(
    "01000000" + "00" * 32                                      # version, previous hash
    + "3ba3edfd7a7b12b27ac72c3e67768f617fc81bc3888a51323a9fb8aa4b1e5e4a"   # Merkle root
    + "29ab5f49" + "ffff001d" + "1dac2b7c")                     # time, bits, nonce
PUBLISHED = "000000000019d6689c085ae165831e934ff763ae46a2a6c172b3f1b60a8ce26f"

h = hashlib.sha256(hashlib.sha256(HDR).digest()).digest()[::-1]   # shown byte-reversed
bits = int.from_bytes(HDR[72:76], "little")
target = (bits & 0xFFFFFF) << (8 * ((bits >> 24) - 3))       # mantissa * 256^(exponent-3)
value = int.from_bytes(h, "big")
print("header bytes:", len(HDR), " hash equals the published one:", h.hex() == PUBLISHED)
print("bits = %08x, target = %#x * 2^%d" % (bits, bits & 0xFFFFFF, 8 * ((bits >> 24) - 3)))
print("hash below target:", value < target, " leading zero bits:", 256 - value.bit_length())
print("expected hashes at this target: %.0f (2^32 = %d)" % (2**256 / target, 2**32))
nonce = int.from_bytes(HDR[76:], "little")
bad = HDR[:76] + (nonce + 1).to_bytes(4, "little")
print("nonce", nonce, "+ 1 is below target:",
      int.from_bytes(hashlib.sha256(hashlib.sha256(bad).digest()).digest()[::-1], "big") < target)
```

```text id="genesis-out"
header bytes: 80  hash equals the published one: True
bits = 1d00ffff, target = 0xffff * 2^208
hash below target: True  leading zero bits: 43
expected hashes at this target: 4295032833 (2^32 = 4294967296)
nonce 2083236893 + 1 is below target: False
```

The target demands 32 leading zero bits; this hash happens to have 43, and any value below the target is a solution. The neighbouring nonce fails, as almost every nonce does.

**Retargeting.** Every 2016 blocks each node recomputes the target from the time those blocks took, aiming at one block per 10 minutes, so a period is meant to last two weeks:

$$
D_{\text{new}} = D_{\text{old}} \cdot \frac{t_{\text{actual}}}{14 \text{ days}} .
$$

Blocks that came too fast lower $D$ (a harder puzzle) and blocks that came too slowly raise it. Bitcoin Core limits each step to a factor of 4 in either direction. If a period took 12 days, the new target is $12/14$ of the old one and the difficulty rises by a factor of $14/12 \approx 1.17$.

**January 2024.** Early in January 2024 the difficulty was about $d = 7 \times 10^{13}$ (73.20 T after the adjustment of 5 January, 70.34 T after the next one), and the network hashed at about 500 EH/s, that is $5 \times 10^{20}$ hashes per second. A block then needed

$$
\begin{aligned}
d \cdot 2^{32} &= 7 \times 10^{13} \times 4.295 \times 10^{9}\\
&\approx 3.0 \times 10^{23}
\end{aligned}
$$

hashes, and the whole network found one about every

$$
\frac{3.006 \times 10^{23}}{5 \times 10^{20}} \approx 601 \text{ s},
$$

which is 10 minutes, as retargeting intends. At $d = 73.2$ T the work is $3.144 \times 10^{23}$ hashes, or 629 s at the same rate, a little slow; the next adjustment did lower the difficulty.

A solo miner with $10^{17}$ hashes per second (100 PH/s, a large private farm) expects to wait

$$
\frac{3.0 \times 10^{23}}{10^{17}} = 3.0 \times 10^{6} \text{ s} \approx 34.8 \text{ days}
$$

between blocks. The wait is exponential, so it has a 14 percent chance of waiting more than twice as long. Its expected income is fair but arrives in rare lumps. Miners therefore join **pools**: the members work on the pool's block, prove their effort with solutions to a much easier target, and are paid in proportion, which gives a steady income with the same expectation.

### Rewriting history: the majority attack {#majority-attack}

Hash power decides who writes the chain, so an attacker with more hash power than everybody else together can write a different one. A **double spend** works like this. The attacker pays a merchant on the public chain and at the same time mines a private chain in which the same coins go back to itself. Once the merchant has seen enough confirmations and handed over the goods, the attacker publishes its private chain. If that chain has more total work, every honest node switches to it and the payment disappears. An attacker with a majority eventually wins this race whatever the number of confirmations; a minority attacker's chance falls exponentially with it, as the section on [confirmations](#confirmations) computes. What counts is hash power; the number of nodes is irrelevant, because extra nodes cost almost nothing.

Bitcoin's honest hash rate is enormous, but a small chain that shares its mining algorithm with a larger one can be overwhelmed with hash power rented by the hour from marketplaces such as NiceHash. Bitcoin Gold lost about USD 18 million in May 2018 when attackers double-spent about 388,000 BTG, and Ethereum Classic suffered repeated reorganisations in August 2020 that replaced between about 3,600 and 7,000 blocks.

The majority threshold also assumes that every miner publishes its blocks at once. The section on [selfish mining](#selfish) shows that a miner who withholds blocks can profit with about a quarter of the hash power. Proof of stake, two chapters later, replaces hash power with locked collateral that a validator loses if it provably cheats, replaces the hash lottery with verifiable random functions, and replaces many individual signatures with aggregate ones.

<Quiz id="q4" />

## Bitcoin and Ethereum side by side {#bitcoin-ethereum}

The two largest chains share some primitives and differ in others.

| Primitive | Bitcoin | Ethereum |
|---|---|---|
| Proof of work | SHA-256d of the header | Ethash, Keccak-based, until September 2022 |
| Address | HASH160 of the public key | last 20 bytes of Keccak-256 of the key |
| Signatures | ECDSA, and Schnorr since Taproot, on secp256k1 | ECDSA on secp256k1 for accounts, BLS for validators |
| Merkle structure | binary tree with SHA-256d | modified Merkle-Patricia trie with Keccak-256 |
| Programs | Script, a small stack language | the EVM, Turing-complete, bounded by gas |

**secp256k1.** Both chains use the curve $y^2 = x^3 + 7$ over a 256-bit prime field, defined in the SEC 2 standard from Certicom. It is a Koblitz curve: $a = 0$, and the curve has an efficiently computable endomorphism that the GLV method uses to speed up scalar multiplication. It is not a NIST curve; NIST SP 800-186 specifies P-224, P-256, P-384 and P-521, and keeps P-192 only as deprecated. Satoshi never documented the reasons for the choice, which was made in 2008 or 2009, several years before the 2013 reports about Dual_EC_DRBG made many people suspicious of NIST's constants. The curve itself is covered in [secp256k1 and pairing-friendly curves](/standard-curves-and-key-sizes#secp256k1).

**The Merge.** On 15 September 2022 Ethereum switched from proof of work to proof of stake, so Ethash is now history. A validator locks at least 32 ETH (since the Pectra upgrade of 7 May 2025 one validator may have an effective balance of up to 2048 ETH), block proposers are chosen at random with probability proportional to effective balance, and validators vote with [BLS signatures on BLS12-381](/pairings-and-bls-signatures#ethereum), which aggregate so that thousands of votes are checked as one.

**Contracts are public.** An Ethereum smart contract is a program stored on the chain that runs when a transaction calls it. Every node re-executes it and must get the same result, so execution is deterministic and the code and its inputs are public. Two limits follow. A contract cannot keep a secret, since any key it stores can be read by all. And it has no trustworthy source of randomness: values such as the block hash are chosen by the block producer, who can bias them, for instance by withholding a block whose hash it dislikes. Contracts work around this with [commit-reveal schemes](/commitments-and-zero-knowledge-proofs#applications), with verifiable delay functions (functions that need a fixed amount of sequential time to evaluate but are quick to verify), or by doing the work off the chain and posting a succinct proof of it, which is the idea behind rollups.

Public code also means public bugs. In 2016 The DAO, an investment contract, raised about 12.7 million ETH, worth about USD 150 million at the time. A **reentrancy** bug let an attacker call the withdrawal function again before the contract had updated its balance, and drain about 3.6 million ETH, a little under a third of the fund. The community answered with a hard fork that moved the funds to a recovery contract; those who rejected the fork kept the original chain, which continues as Ethereum Classic.

<Quiz id="q5" />

## Nakamoto consensus, formally {#consensus}

Every miner decides locally which chain to extend, with no coordinator and no vote, yet the network agrees on one history. Garay, Kiayias and Leonardos gave the first rigorous explanation in their paper on the Bitcoin backbone protocol (EUROCRYPT 2015), which isolates the assumptions under which the protocol is safe and live.

**The longest-chain rule.** Each honest party keeps the tree $\mathcal{T}$ of all valid blocks it has seen, rooted at genesis. It adopts a longest path from genesis to a leaf, breaks ties deterministically (in practice it keeps the branch it received first), and mines on the head of that path. Real Bitcoin compares total work instead of block count, which matters when the difficulty changes; at constant difficulty the two rules agree.

![A chain of blocks from left to right: G, then A, B and C, shared by both honest nodes. After C the chain forks. The upper branch D, E, F is the chain node P1 holds at time t1; the lower branch D prime, E prime is the chain node P2 holds at time t2. A dashed box covers the last three blocks of P1's chain, labelled k = 3 blocks removed. A bracket under G, A, B and C marks the common prefix.](figures/fork-prefix.svg)

*Figure 3. A fork. Removing P1's last three blocks leaves a prefix of P2's chain.*

Write $\alpha$ for the honest miners' share of the hash power and $\beta = 1 - \alpha$ for the adversary's. The basic requirement is an honest majority, $\alpha > 1/2$, and in a synchronous network it is tight: an adversary with $\beta \ge 1/2$ produces blocks at least as fast as everyone else and breaks safety with probability tending to 1. With network delay, some honest work is wasted on blocks found nearly at the same time, which then compete, so the condition needs slack. In the form the backbone paper uses, the adversary must satisfy $\beta \le (1 - \delta)\,\alpha$ for a constant $\delta > 0$ that grows with the delay.

Proof of work is also what lets anyone join. Classical Byzantine fault-tolerant protocols count votes from known identities, but in an open network an attacker could create millions of identities for free (a Sybil attack). Counting hash power removes that option, since computation cannot be faked.

> [!DEFINITION] Common prefix, chain quality and liveness
> The backbone analysis models the hash as a random oracle and the network as synchronous, and proves three properties of the chains that honest parties hold.
>
> - **Common prefix.** For honest parties $P_1, P_2$ and times $t_1 \le t_2$, the chain of $P_1$ at $t_1$ with its last $k$ blocks removed is a prefix of the chain of $P_2$ at $t_2$, except with probability at most $c_1 e^{-c_2 k}$, where $c_1, c_2 > 0$ depend on $\alpha$, $\delta$ and the delay bound.
> - **Chain quality.** Among any $\ell$ consecutive blocks of an honest party's chain, at least a fraction $\mu > 0$ were mined by honest parties, and $\mu$ shrinks as the adversary's share grows.
> - **Liveness.** A transaction given to every honest party enters the stable part of every honest chain within $O(\ell)$ blocks, except with probability negligible in $\ell$.

Common prefix is safety: a block more than $k$ deep stays in every honest chain, except with a probability that falls exponentially in $k$. Chain quality limits how much of the chain the adversary can fill with its own blocks, and liveness says that honest transactions get in. Together, common prefix and liveness make the chain a ledger on which all honest parties eventually agree. Finality is probabilistic: no depth is final with certainty, but each further block shrinks the risk by a constant factor.

> [!DEEPER] Going deeper: how much synchrony the protocol needs
>
> The conference version of the backbone paper models the network as synchronous rounds; the full version allows messages to be delayed by a bounded number of rounds. Pass, Seeman and Shelat (EUROCRYPT 2017) let the adversary delay every message by any amount up to a bound $\Delta$. They proved consistency provided that the puzzle hardness is set as a function of $\Delta$, so that the expected time between blocks is long compared with the delay; the designer therefore has to know $\Delta$. Bitcoin's 10 minutes is long compared with the seconds a block takes to cross the network. With no bound on delay at all, they give an attack under which the longest-chain rule loses consistency. This is often compared with the theorem of Fischer, Lynch and Paterson (1985) that no deterministic protocol can reach consensus in an asynchronous network if even one process may crash. The comparison is an analogy, since Nakamoto's protocol is randomised.

<Quiz id="q6" />

### How many confirmations {#confirmations}

A transaction in block $B$ is **$k$-confirmed** when $B$ is on the current longest chain and $k - 1$ blocks follow it, so $B$ itself is the first confirmation. Merchants conventionally wait for six.

Nakamoto's paper computes the risk directly. Let the attacker hold a share $q$ of the hash power and the honest miners $p = 1 - q$. While the honest network adds $z$ blocks after the transaction's block, the attacker's progress is approximately Poisson with mean $\lambda = zq/p$. From $m$ blocks behind, an attacker eventually catches up with probability $(q/p)^m$, a gambler's-ruin result. Combining the two gives

$$
\begin{aligned}
P(z) = 1 - \sum_{k=0}^{z} &\frac{\lambda^k e^{-\lambda}}{k!}\\
&\times\Bigl(1 - (q/p)^{z-k}\Bigr).
\end{aligned}
$$

The program in the box evaluates it the way the paper does. Against an attacker with 10 percent of the hash power:

| $z$ | $P(z)$ |
|---|---|
| 0 | 1.0000000 |
| 1 | 0.2045873 |
| 2 | 0.0509779 |
| 3 | 0.0131722 |
| 4 | 0.0034552 |
| 5 | 0.0009137 |
| 6 | 0.0002428 |
| 7 | 0.0000647 |

The risk falls by roughly a factor of 4 per block. The smallest $z$ that brings it below 0.1 percent grows quickly as the attacker approaches half:

| $q$ | smallest $z$ |
|---|---|
| 0.10 | 5 |
| 0.20 | 11 |
| 0.30 | 24 |
| 0.40 | 89 |
| 0.45 | 340 |

<details><summary>Full program: the attacker's chance of catching up</summary>

```python title="nakamoto.py"
# Nakamoto's calculation (whitepaper, section 11): the chance that an attacker with a
# share q of the hash power ever catches up from z blocks behind.
from math import exp


def catch_up(q, z):
    p, lam = 1 - q, z * q / (1 - q)            # lam: attacker blocks expected meanwhile
    total, poisson = 1.0, exp(-lam)
    for k in range(z + 1):
        if k:
            poisson *= lam / k                 # Poisson probability of exactly k blocks
        total -= poisson * (1 - (q / p) ** (z - k))
    return total


print("q = 0.1")
for z in range(8):
    print(f"  z = {z}  P = {catch_up(0.1, z):.7f}")
print("smallest z with P < 0.1%")
for q in (0.10, 0.15, 0.20, 0.25, 0.30, 0.35, 0.40, 0.45):
    z = next(z for z in range(1000) if catch_up(q, z) < 0.001)
    print(f"  q = {q:.2f}  z = {z}")
```

```text id="nakamoto-out"
q = 0.1
  z = 0  P = 1.0000000
  z = 1  P = 0.2045873
  z = 2  P = 0.0509779
  z = 3  P = 0.0131722
  z = 4  P = 0.0034552
  z = 5  P = 0.0009137
  z = 6  P = 0.0002428
  z = 7  P = 0.0000647
smallest z with P < 0.1%
  q = 0.10  z = 5
  q = 0.15  z = 8
  q = 0.20  z = 11
  q = 0.25  z = 15
  q = 0.30  z = 24
  q = 0.35  z = 41
  q = 0.40  z = 89
  q = 0.45  z = 340
```

</details>

Mind the off-by-one. Nakamoto's $z$ counts the blocks after the transaction's block, so six confirmations mean $z = 5$, and against a 10 percent attacker the risk is 0.0009137, about 1 in 1094. The value $2.4 \times 10^{-4}$ that is often quoted for six confirmations belongs to $z = 6$, which is seven confirmations.

### Selfish mining {#selfish}

In this subsection $\alpha$ denotes the attacking pool's share of the hash power, as in the original paper, so the honest share is $1 - \alpha$.

Eyal and Sirer (Financial Cryptography 2014) showed that an honest majority does not make honest mining the most profitable strategy. A **selfish** pool withholds the blocks it finds and publishes them strategically, so that honest miners waste work on blocks that end up orphaned. The pool loses some blocks too, but the honest miners lose more, so the pool's share of the main chain, and of the rewards, rises above its share of the hash power.

The strategy depends on the pool's lead, the length of its private branch minus that of the public one, and on $\gamma$, the fraction of honest miners who build on the pool's block when two blocks of the same height compete.

1. With lead 0 the pool mines on the public head. When it finds a block, it keeps it secret (lead 1).
2. With lead 1, if the honest miners find a block, the pool publishes its own at once and the two race (state 0′). If the pool finds a second block first, its lead becomes 2.
3. In the race, the next block decides. A pool block (probability $\alpha$) gives both blocks to the pool. An honest block on the pool's branch (probability $\gamma(1-\alpha)$) gives one block to each side. An honest block on the honest branch (probability $(1-\gamma)(1-\alpha)$) gives both to the honest miners.
4. With lead 2, if the honest miners find a block, the pool publishes both of its blocks. Its branch is longer, and the single honest block is orphaned.
5. With a lead above 2, the pool answers each honest block by revealing one private block, which keeps it ahead, until the lead is back to 2.

![The selfish-mining state machine. States 0, 1, 2 and 3 along a row, with arrows labelled alpha to the next state. From 0 a loop labelled 1 minus alpha gives one block to the honest miners. From 1 an honest block leads down to the race state 0 prime, and the race always returns to 0. From 2 an honest block returns to 0 with two blocks for the pool. From 3 an honest block returns to 2 with one block for the pool. A box lists the three outcomes of the race.](figures/selfish-states.svg)

*Figure 4. The pool's lead as a Markov chain. Each arrow is one block found by somebody.*

Solving this Markov chain gives the pool's share of the blocks on the main chain,

$$
\begin{aligned}
R(\alpha,\gamma) &= \frac{N}{1 - \alpha\bigl(1 + (2-\alpha)\alpha\bigr)},\\
N &= \alpha(1-\alpha)^2\bigl(4\alpha + \gamma(1-2\alpha)\bigr) - \alpha^3 .
\end{aligned}
$$

Selfish mining pays when $R > \alpha$, which happens exactly when

$$
\alpha > \frac{1 - \gamma}{3 - 2\gamma} .
$$

At $\gamma = 0$ the threshold is $1/3$; at $\gamma = 1/2$ it is $1/4$; at $\gamma = 1$, a pool that wins every race, it is 0. For a pool with $\alpha = 0.3$ and $\gamma = 0.5$, $R = 0.327$, about 9 percent more than its fair share. The same pool with $\gamma = 0$ gets only $R = 0.2731$ and loses, and a pool with $\alpha = 0.25$ and $\gamma = 0.5$ breaks even. The program checks these values by playing the five rules a few million times.

```python title="selfish.py"
# Selfish mining (Eyal and Sirer): simulate the strategy as a random walk on the
# pool's lead and compare its share of the main chain with their closed form.
import random


def closed_form(a, g):
    return (a * (1 - a)**2 * (4 * a + g * (1 - 2 * a)) - a**3) / (1 - a * (1 + (2 - a) * a))


def simulate(a, g, steps, seed=2026):
    rng, lead, tie, pool, honest = random.Random(seed), 0, False, 0, 0
    for _ in range(steps):
        mine = rng.random() < a                # who finds the next block
        if tie:                                # two branches of length 1 race
            if mine: pool += 2
            elif rng.random() < g: pool, honest = pool + 1, honest + 1
            else: honest += 2
            tie = False
        elif mine: lead += 1                   # keep the new block private
        elif lead == 0: honest += 1
        elif lead == 1: lead, tie = 0, True    # publish and race
        elif lead == 2: lead, pool = 0, pool + 2       # publish both, win
        else: lead, pool = lead - 1, pool + 1  # reveal one block, stay ahead
    return pool / (pool + honest)


for a, g in ((0.3, 0.5), (0.3, 0.0), (0.25, 0.5)):
    print(f"alpha={a} gamma={g}: formula {closed_form(a, g):.4f}, "
          f"simulation {simulate(a, g, 4 * 10**6):.3f}")
for g in (0.0, 0.5, 1.0):
    print(f"threshold at gamma={g}: {(1 - g) / (3 - 2 * g):.4f}")
```

```text id="selfish-out"
alpha=0.3 gamma=0.5: formula 0.3269, simulation 0.328
alpha=0.3 gamma=0.0: formula 0.2731, simulation 0.274
alpha=0.25 gamma=0.5: formula 0.2500, simulation 0.251
threshold at gamma=0.0: 0.3333
threshold at gamma=0.5: 0.2500
threshold at gamma=1.0: 0.0000
```

The simulation agrees with the closed form to within about 0.001, the size of its random error at this number of steps.

> [!DEEPER] Going deeper: stubborn and optimal strategies
>
> Selfish mining is one point in a larger space of withholding strategies. Nayak, Kumar, Miller and Shi (IEEE EuroS&P 2016) defined **stubborn mining**, a family of strategies that differ in how the pool behaves in a tie and how long it keeps a private branch alive when it falls behind. Some of them beat selfish mining for some values of $\alpha$ and $\gamma$, and they showed that combining these strategies with an eclipse attack, in which the attacker controls all the network connections of some honest miners, can raise the attacker's gain further. Sapirshtein, Sompolinsky and Zohar (FC 2016) treated the pool's choices as a Markov decision process and computed optimal strategies. They found profitable withholding below 25 percent of the hash power; their computations put the threshold at about 0.232 for $\gamma = 0$, against $1/3$ for the strategy above.

An honest majority is therefore necessary but not sufficient once miners may withhold blocks.

<Quiz id="q7" />

## A last exercise: a deposit at an exchange {#exercise}

An exchange credits deposits after checking two things: a Merkle proof that the deposit is in a block, and enough confirmations on top of that block. Its block holds 3000 transactions, and the exchange wants the double-spend risk below 0.1 percent against an attacker with 20 percent of the hash power. How many bytes is the Merkle proof, how many confirmations should the exchange require, and how long does a customer wait on average after the deposit first appears in a block?

> [!SOLUTION] Show solution
> 1. The proof has $\lceil \log_2 3000 \rceil = 12$ sibling hashes, since $2^{11} = 2048 < 3000 \le 4096 = 2^{12}$. At 32 bytes each it is $12 \times 32 = 384$ bytes.
> 2. The table gives $z = 11$ for $q = 0.20$: the attacker's chance is below 0.1 percent once 11 blocks follow the deposit's block.
> 3. Counting the deposit's own block, that is $11 + 1 = 12$ confirmations.
> 4. The deposit's block is already there, so the customer waits for 11 more blocks, $11 \times 10 = 110$ minutes on average.

The next chapter opens the transactions themselves: [Bitcoin Script, Ethereum accounts and Merkle-Patricia tries](/bitcoin-script-ethereum-and-merkle-patricia-tries).
