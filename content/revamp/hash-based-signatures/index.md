---
title: "Hash-Based Signatures from Lamport to SLH-DSA"
slug: "hash-based-signatures"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a signature can rest on nothing but a hash function: Lamport and Winternitz one-time keys, Merkle trees that turn them into many-time keys, the stateful standards XMSS and LMS, and the stateless SLH-DSA of FIPS 205 with its sizes, speed and security."
tags: [quantum-computing, post-quantum, signatures, hash-based-signatures, lamport, winternitz, merkle-tree, xmss, lms, slh-dsa, sphincs-plus]
series: "quantum-computing"
series_order: 37
teaches: [qc-hash-based-signatures, qc-lamport-ots, qc-winternitz-ots, qc-merkle-signature-tree, qc-stateful-hash-signatures, qc-hypertree, qc-fors, qc-slh-dsa]
mentions: [qc-euf-cma, qc-grover-preimage-search, qc-ml-dsa, qc-cnsa-2]
prerequisites: [ml-dsa-and-falcon, symmetric-cryptography-under-grover]
merged_from: []
---

Every signature scheme met so far in this series stands on a structured mathematical problem: factoring, discrete logarithms, or short vectors in a lattice. This chapter builds signatures from a hash function and nothing else. The ideas run from 1979 to 2024: Lamport's one-time signature, Winternitz's hash chains, Merkle's tree, the stateful standards XMSS and LMS, and finally SLH-DSA, the stateless scheme of FIPS 205.

**Prerequisites:** [unforgeability games](/indistinguishability-and-unforgeability), the [properties of hash functions](/hash-functions-and-merkle-damgard), [Grover's cost for preimage search](/symmetric-cryptography-under-grover), and the lattice signatures of the [previous chapter](/ml-dsa-and-falcon).

## Why build signatures from hashes {#why-hashes}

A signature scheme is three algorithms. KeyGen outputs a secret key $\mathrm{sk}$ and a public key $\mathrm{pk}$. Sign takes $\mathrm{sk}$ and a message $M$ and returns a signature $\sigma$. Verify takes $\mathrm{pk}$, $M$ and $\sigma$ and accepts or rejects. The security goal comes from the [cryptography series](/indistinguishability-and-unforgeability).

> [!DEFINITION] EUF-CMA security
> The attacker is given $\mathrm{pk}$ and a signing oracle, which signs any message the attacker submits. It succeeds when it produces a message it never submitted together with a signature that verifies. The scheme is secure when every efficient attacker succeeds with negligible probability. The letters stand for existential unforgeability under chosen-message attack.

RSA, ECDSA, ML-DSA and Falcon are **trapdoor** schemes. The signer holds a secret that makes a hard problem easy: the factors of $n$ for RSA, a discrete logarithm for ECDSA and Schnorr, short lattice vectors for ML-DSA and Falcon. Whoever solves the problem can sign as anyone. Shor's algorithm solves the first two ([what Shor breaks](/what-shor-breaks)), and the lattice problems are younger assumptions.

A hash-based scheme uses a plainer asymmetry. The signer knows a random string $x$; the verifier holds only $y = H(x)$. Revealing $x$ proves that the key owner spoke, because nobody else can find a preimage of $y$. The security of the whole scheme then reduces to the one-wayness of a standard hash such as SHA-256 or SHAKE. There is no factoring problem for Shor's algorithm and no lattice to reduce. The only quantum attack is Grover's preimage search, whose cost the [Grover chapter](/symmetric-cryptography-under-grover) already bounded. This is why hash-based signatures are called the conservative choice: they are the fallback if every structured problem falls. The price is paid in signature size and signing time.

<Quiz id="q1" />

## Lamport's one-time signature {#lamport}

Leslie Lamport described the first hash-based signature in a 1979 SRI technical report. It signs a single $m$-bit message with an $n$-bit hash $H$.

> [!DEFINITION] Lamport signature
> - **KeyGen.** Choose $2m$ random $n$-bit strings $x_{i,b}$ for positions $i = 1, \dots, m$ and bits $b \in \{0, 1\}$. The secret key is all of them; the public key is $\mathrm{pk}_{i,b} = H(x_{i,b})$.
> - **Sign** $\mu = \mu_1 \mu_2 \dots \mu_m$: reveal one secret per bit, $\sigma = (x_{1,\mu_1}, \dots, x_{m,\mu_m})$.
> - **Verify:** accept if $H(\sigma_i) = \mathrm{pk}_{i,\mu_i}$ for every $i$.

Think of the secret key as a table with two rows and $m$ columns. The message bit in column $i$ says which row's secret to publish. A long message is first hashed to $m = n$ bits, so with SHA-256 the scheme signs 256-bit digests.

**A toy example.** Take 4-bit messages and an 8-bit toy hash, the first byte of SHA-256. Row 0 of the secret key holds the bytes `3A 7F C2 19` and row 1 holds `E4 0B 55 9D`. To sign $\mu = 1011$ the signer reveals `E4` (column 1, row 1), `7F` (column 2, row 0), `55` (column 3, row 1) and `9D` (column 4, row 1). The verifier hashes each revealed byte and compares it with rows 1, 0, 1, 1 of the public key.

![A Lamport key for 4-bit messages drawn as a table with four columns. The top two rows are the secret bytes, row 0 holding 3A, 7F, C2, 19 and row 1 holding E4, 0B, 55, 9D. An arrow labelled "apply H" leads to the two public rows, each entry the hash of the secret above it. The message bits 1, 0, 1, 1 are written under the columns, and the four secrets they select, E4, 7F, 55 and 9D, are highlighted as the signature.](figures/lamport.svg)

*Figure 1. A Lamport key for 4-bit messages. The message 1011 selects one secret per column, and the four selected secrets are the signature.*

The programs in this chapter are small models written for learning; real systems use a vetted library.

```python title="lamport_toy.py"
# Lamport's one-time signature on 4-bit messages with a toy 8-bit hash.
# A model for learning; real systems use a vetted library and a full-size hash.
import hashlib


def H(x):                          # toy 8-bit hash: the first byte of SHA-256
    return hashlib.sha256(bytes([x])).digest()[0]


sk = [[0x3A, 0x7F, 0xC2, 0x19],    # row 0: x(i,0) for columns i = 1..4
      [0xE4, 0x0B, 0x55, 0x9D]]    # row 1: x(i,1)
pk = [[H(x) for x in row] for row in sk]


def sign(msg):                     # msg is a bit string such as "1011"
    return [sk[int(b)][i] for i, b in enumerate(msg)]


def verify(msg, sig):
    return all(H(s) == pk[int(b)][i] for i, (b, s) in enumerate(zip(msg, sig)))


show = lambda v: " ".join(f"{x:02X}" for x in v)
print("pk row 0 :", show(pk[0]))
print("pk row 1 :", show(pk[1]))
sig = sign("1011")
print("sig(1011):", show(sig), " valid:", verify("1011", sig))
print("same signature on 1010 valid:", verify("1010", sig))
g = next(g for g in range(256) if H(g) == pk[0][2])     # invert pk(3,0)
print(f"preimage of pk(3,0) found: {g:02X} after {g + 1} guesses")
```

```text id="lamport-toy-out"
pk row 0 : E7 62 C5 68
pk row 1 : 5E E7 A2 9D
sig(1011): E4 7F 55 9D  valid: True
same signature on 1010 valid: False
preimage of pk(3,0) found: 10 after 17 guesses
```

The signature on 1011 does not verify for 1010, because column 4 of 1010 asks for the secret in row 0, which was never published. The last line shows why the toy is insecure. An 8-bit hash has only 256 outputs, so a forger simply tries inputs until one hashes to the target. It found the byte `10`, which differs from the true secret `C2`; any preimage passes verification. The toy even repeats itself: `3A` and `0B` both hash to `E7`. A real key uses SHA-256, and a preimage search then costs about $2^{256}$ hashes.

**Sizes.** With $n = 256$ there are $2 \cdot 256 = 512$ secrets of 32 bytes each, so

$$
\begin{aligned}
|\mathrm{sk}| = |\mathrm{pk}| &= 2 \cdot 256 \cdot 32 = 16384 \text{ bytes},\\
|\sigma| &= 256 \cdot 32 = 8192 \text{ bytes}.
\end{aligned}
$$

[ECDSA on P-256](/schnorr-dsa-and-ecdsa) needs a 32-byte secret key, a 64-byte public key and a 64-byte signature. Against these, Lamport costs 128 times more for the signature, 256 times more for the public key and 512 times more for the secret key.

<details><summary>Full program: Lamport over SHA-256</summary>

```python title="lamport_sha256.py"
# Lamport's one-time signature over SHA-256: keys, signing, verifying, sizes.
# For learning only; real systems use a vetted library and truly random secrets.
import hashlib

H = lambda b: hashlib.sha256(b).digest()
n = 256                                        # digest bits = bits that are signed
seed = b"fixed demo seed"                      # a real key uses secrets.token_bytes
sk = [[H(seed + bytes([b]) + i.to_bytes(2, "big")) for i in range(n)]
      for b in (0, 1)]
pk = [[H(x) for x in row] for row in sk]


def bits(msg):                                 # hash first, then sign the 256 bits
    d = int.from_bytes(H(msg), "big")
    return [(d >> (n - 1 - i)) & 1 for i in range(n)]


def sign(msg):
    return [sk[b][i] for i, b in enumerate(bits(msg))]


def verify(msg, sig):
    return all(H(s) == pk[b][i] for i, (b, s) in enumerate(zip(bits(msg), sig)))


sig = sign(b"firmware 2.1")
size = lambda rows: sum(len(x) for row in rows for x in row)
print("secrets:", 2 * n, " sk bytes:", size(sk), " pk bytes:", size(pk))
print("signature bytes:", sum(len(s) for s in sig))
print("verify firmware 2.1:", verify(b"firmware 2.1", sig))
print("verify firmware 2.2:", verify(b"firmware 2.2", sig))
```

```text id="lamport-sha256-out"
secrets: 512  sk bytes: 16384  pk bytes: 16384
signature bytes: 8192
verify firmware 2.1: True
verify firmware 2.2: False
```

</details>

### One key, one message {#reuse}

Each signature publishes half of the secret key. A second signature under the same key publishes more, and the attacker can mix the pieces. After $k$ signatures under one key, a forgery is possible for every message whose bits, column by column, each agree with some message that was signed.

Follow the toy key. Signing 1011 and then 0011 reveals both secrets of column 1, together with $x_{2,0}$, $x_{3,1}$ and $x_{4,1}$. Every message the attacker can assemble has the form ?011, and both such messages are already signed, so nothing new is forgeable yet. A third signature on 1111 adds $x_{2,1}$, so columns 1 and 2 are both fully known and the attacker can sign 0111, a message the key owner never signed.

Real digests leak far more. Two 256-bit digests of different messages differ in about half of their bits, and in each such column both secrets are public. The program below found 137 differing bits for two payment messages, which makes $2^{137}$ digests forgeable. A Lamport key must therefore sign only one message.

<details><summary>Full program: what reuse gives away</summary>

```python title="lamport_reuse.py"
# What signatures on several messages give away when one Lamport key is reused.
import hashlib
from itertools import product

signed = ["1011", "0011", "1111"]
known = set()                      # (column, bit) pairs whose secret is now public
for count, msg in enumerate(signed, 1):
    known |= set(enumerate(msg))
    forge = ["".join(m) for m in product("01", repeat=4)
             if set(enumerate(m)) <= known and "".join(m) not in signed[:count]]
    print(f"after {count} signature(s): new messages forgeable: {forge or 'none'}")

# Two signatures on 256-bit digests: count the columns where both secrets leak.
d1, d2 = (int.from_bytes(hashlib.sha256(m).digest(), "big")
          for m in (b"pay Alice 10 euro", b"pay Bob 20 euro"))
both = (d1 ^ d2).bit_count()
print(f"digests differ in {both} of 256 bits, so 2^{both} digests are forgeable")
```

```text id="lamport-reuse-out"
after 1 signature(s): new messages forgeable: none
after 2 signature(s): new messages forgeable: none
after 3 signature(s): new messages forgeable: ['0111']
digests differ in 137 of 256 bits, so 2^137 digests are forgeable
```

</details>

**Why one signature is safe.** Suppose a forger, having seen a signature on $\mu$, outputs a valid signature on $\mu' \ne \mu$. Some bit $i$ differs, so the forgery contains a preimage of $\mathrm{pk}_{i,\mu'_i}$, a public value whose secret was never shown. A forger is therefore a preimage finder.

> [!PROOF]
> The reduction receives a target $y$ and must find $x$ with $H(x) = y$. It builds a Lamport key itself, then replaces one of the $2m$ public values, chosen at random, by $y$. Since $y$ is the hash of a random string, the forger cannot tell which slot was changed. If the signing query asks for the planted slot, the reduction gives up. Otherwise it answers with its own secrets, and the forgery reveals a preimage for at least one slot that was never shown; that slot is the planted one with probability at least $1/(2m)$. The reduction thus inverts $H$ with at least $1/(2m)$ of the forger's success. If the reduction may instead invert any one of $2m$ given values, it plants all of them and the loss disappears.

Signing a digest $H(M)$ adds one more requirement. Two messages with equal digests share every signature, so an attacker who finds a collision $H(M) = H(M')$ asks for a signature on $M$ and receives one on $M'$. The pre-hash must therefore be collision resistant as well as one-way.

<Quiz id="q2" />

<Quiz id="q3" />

## Trading hashes for bytes with Winternitz {#winternitz}

Lamport spends one secret per message bit. Robert Winternitz suggested in 1979 that one secret could sign several bits at once by walking along a chain of hashes.

Fix the **Winternitz parameter** $w$, usually 16, and write the message digest in base $w$ as digits $d_1, \dots, d_{\ell_1}$, each between 0 and $w - 1$. Each digit gets a random secret $x_i$ and a chain of hashes starting there.

- The public value is the end of the chain, $y_i = H^{w-1}(x_i)$, the result of hashing $w - 1$ times.
- The signature on digit $d_i$ is the point $\sigma_i = H^{d_i}(x_i)$ part way along.
- The verifier hashes $\sigma_i$ another $w - 1 - d_i$ times and checks that it lands on $y_i$.

**An example with $w = 8$.** To sign the digit 3 the signer reveals $H^3(x)$. The verifier hashes it $8 - 1 - 3 = 4$ more times and reaches $H^7(x) = y$.

![A hash chain of eight nodes for w = 8, running from the secret x on the left through H1 to H6 and ending at the public value H7 = y on the right. Node H3 is highlighted as the signature on digit 3. A brace under the nodes H4 to H7 says "verifier: 4 more hashes". An arrow above from H3 to H4 says "anyone can take this step".](figures/wots-chain.svg)

*Figure 2. One Winternitz chain with $w = 8$. Signing digit 3 reveals $H^3(x)$; the verifier finishes the chain.*

The picture also shows the weakness. Anyone holding $H^3(x)$ can compute $H^4(x)$, which is a valid signature on the digit 4. Moving forward along a chain is free; moving backward needs a preimage. Without a fix, a forger can raise any digit of a signed message.

**The checksum.** The fix signs a second number along with the message,

$$
C = \sum_{i=1}^{\ell_1} (w - 1 - d_i),
$$

written in base $w$ with $\ell_2$ digits and signed by $\ell_2$ extra chains. Raising any message digit lowers $C$, so at least one checksum digit must go down, and that step needs a preimage. The forger can only raise digits, and the checksum turns every raise into a lowering elsewhere. $C$ is at most $\ell_1(w - 1)$, so the number of checksum digits is

$$
\begin{aligned}
\ell_2 &= \left\lfloor \frac{\log_2\bigl(\ell_1 (w-1)\bigr)}{\log_2 w} \right\rfloor + 1,\\
\ell &= \ell_1 + \ell_2 .
\end{aligned}
$$

With a 256-bit hash and $w = 16$, each digit carries 4 bits, so $\ell_1 = 64$. The checksum is at most $64 \cdot 15 = 960$, which is below $16^3 = 4096$, so $\ell_2 = 3$ and $\ell = 67$ chains. For the 128-bit hash of SLH-DSA-128 ($n = 16$ bytes), $\ell_1 = 32$, $C \le 480 < 16^3$, $\ell_2 = 3$ and $\ell = 35$.

The program signs a digit list, raises the first digit by hashing its chain one step further, and asks whether the forgery verifies with and without the checksum.

```python title="wots.py"
# Winternitz signature on digit lists, w = 16, SHA-256; for learning, not for use.
import hashlib, math

n, w = 32, 16
l1 = 8 * n // 4                                     # 4 bits per base-16 digit
l2 = math.floor(math.log2(l1 * (w - 1)) / math.log2(w)) + 1
H = lambda x: hashlib.sha256(x).digest()


def chain(x, steps):
    for _ in range(steps):
        x = H(x)
    return x


def checksummed(d):
    c = sum(w - 1 - di for di in d)
    return d + [(c >> 4 * j) % w for j in reversed(range(l2))]


sk = [H(b"fixed demo seed" + bytes([i])) for i in range(l1 + l2)]
pk = [chain(x, w - 1) for x in sk]
sign = lambda d: [chain(x, di) for x, di in zip(sk, d)]
verify = lambda d, s: all(chain(si, w - 1 - di) == y for si, di, y in zip(s, d, pk))

d = [b >> s & 15 for b in H(b"release 7") for s in (4, 0)]   # 64 digits, d[0] = 0
D, D2 = checksummed(d), checksummed([d[0] + 1] + d[1:])       # raise the first digit
S = sign(D)                                                  # forger: hash forward only
S2 = [chain(S[j], D2[j] - D[j]) if D2[j] >= D[j] else S[j] for j in range(len(D))]
print("l1, l2, l =", l1, l2, l1 + l2, "  keygen hashes:", (l1 + l2) * (w - 1))
print("first digit", D[0], "->", D2[0], "  checksum", D[l1:], "->", D2[l1:])
print("forgery valid without checksum:", verify(D2[:l1], S2[:l1]))
print("forgery valid with checksum   :", verify(D2, S2))
```

```text id="wots-out"
l1, l2, l = 64 3 67   keygen hashes: 1005
first digit 0 -> 1   checksum [1, 13, 12] -> [1, 13, 11]
forgery valid without checksum: True
forgery valid with checksum   : False
```

The checksum of this message was 476, written as the digits 1, 13, 12. Raising the first digit made it 475, and its last digit fell from 12 to 11. The forger would have to step that chain backward, and it cannot.

**What Winternitz buys.** Lamport reveals 256 secrets for a 256-bit digest; Winternitz with $w = 16$ reveals 67 chain values, so the signature becomes almost 4 times shorter, and the public key, 67 values instead of 512, more than 7 times shorter. The cost is hashing: key generation walks every chain to its end, $67 \cdot 15 = 1005$ hashes, and signing and verifying together walk each chain once. A larger $w$ gives fewer, longer chains. With $w = 256$ a 256-bit digest needs $\ell_1 = 32$ digits and $\ell_2 = 2$, so 34 chains, but key generation costs $34 \cdot 255 = 8670$ hashes, about 9 times more for half the size. The value $w = 16$ is the usual compromise.

> [!DEEPER] Going deeper: WOTS+ and distinct chain steps
>
> In plain Winternitz every step of every chain is the same function $H$, and the security proof needs collision resistance. WOTS+ and its relatives make every step a different function. The original WOTS+, used in XMSS, XORs the input of each step with a public random mask; SLH-DSA and LMS hash a step address (which key, which chain, which position) together with the input. The proof then needs only second-preimage resistance, and a hash of half the length provides that at the same security level, because a collision can be found with about the square root of the work that a second preimage needs. In SLH-DSA the WOTS+ public key is a single hash of the $\ell$ chain ends joined together.

<Quiz id="q4" />

## Many signatures from one Merkle tree {#merkle}

A one-time key is of little use on its own. Ralph Merkle showed how to combine many of them under one short public key in a construction published at CRYPTO 1989, from his 1979 thesis.

1. Generate $2^h$ one-time key pairs $(\mathrm{sk}_j, \mathrm{pk}_j)$.
2. Hash each public key to a leaf, $L_j = H(\mathrm{pk}_j)$.
3. Hash pairs of nodes upward, each parent being $H(\text{left} \,\|\, \text{right})$, until one node remains. This root is the public key: $n$ bits for all $2^h$ one-time keys.

To sign the $j$-th message, the signer sends the index $j$, a one-time signature under $\mathrm{sk}_j$, the one-time public key $\mathrm{pk}_j$, and an **authentication path**. For each level between leaf $j$ and the root, the path lists the node that sits beside the route, so it holds $h$ nodes. The verifier checks the one-time signature, hashes $\mathrm{pk}_j$ to a leaf, combines it with the path nodes one level at a time, and compares the result with the root. With Winternitz leaves the one-time public key need not be sent, because verification recomputes the chain ends.

**A four-leaf example.** The inner nodes are $N_{1,0} = H(L_0 \,\|\, L_1)$ and $N_{1,1} = H(L_2 \,\|\, L_3)$, and the root is $H(N_{1,0} \,\|\, N_{1,1})$. A signature with key 1 carries the index 1, the one-time signature, $\mathrm{pk}_1$ and the path $(L_0, N_{1,1})$. The verifier computes $L_1 = H(\mathrm{pk}_1)$, then $N_{1,0} = H(L_0 \,\|\, L_1)$, then $H(N_{1,0} \,\|\, N_{1,1})$, and accepts if that equals the root.

The index also tells the verifier the order of each concatenation. Its bits, lowest first, say whether the current node is a left child (0) or a right child (1). Index 1 is $01$ in binary: the low bit 1 puts $L_1$ on the right of $L_0$, and the next bit 0 puts $N_{1,0}$ on the left of $N_{1,1}$.

![A binary tree with four leaves L0 to L3 above four one-time public keys pk0 to pk3. Inner nodes N1,0 = H(L0 || L1) and N1,1 = H(L2 || L3) sit below the root = H(N1,0 || N1,1). Leaf L1, node N1,0 and the root are drawn in blue as the nodes the verifier recomputes; L0 and N1,1 are drawn in orange as the authentication path sent with the signature.](figures/merkle.svg)

*Figure 3. Signing with key 1. The verifier recomputes the blue nodes from $\mathrm{pk}_1$ and the orange path.*

```python title="merkle.py"
# A Merkle tree over one-time public keys: root, authentication path, verification.
import hashlib

H = lambda *parts: hashlib.sha256(b"".join(parts)).digest()


def build(leaves):                     # levels[0] = leaves, levels[-1] = [root]
    levels = [leaves]
    while len(levels[-1]) > 1:
        lv = levels[-1]
        levels.append([H(lv[i], lv[i + 1]) for i in range(0, len(lv), 2)])
    return levels


def auth_path(levels, j):              # the sibling on every level, bottom up
    return [lv[(j >> t) ^ 1] for t, lv in enumerate(levels[:-1])]


def root_from(leaf, j, path):          # bit t of j is 1: our node is a right child
    for t, sib in enumerate(path):
        leaf = H(sib, leaf) if (j >> t) & 1 else H(leaf, sib)
    return leaf


T = build([H(b"one-time public key %d" % i) for i in range(4)])
path = auth_path(T, 1)
print("path for leaf 1 is (L0, N11):", path == [T[0][0], T[1][1]])
print("root from leaf 1, index 1   :", root_from(T[0][1], 1, path) == T[2][0])
print("root from leaf 1, index 2   :", root_from(T[0][1], 2, path) == T[2][0])
B = build([H(b"leaf %d" % i) for i in range(2 ** 10)])          # height 10
print("all", len(B[0]), "leaves verify:",
      all(root_from(B[0][j], j, auth_path(B, j)) == B[-1][0] for j in range(len(B[0]))))
print("path bytes at height 10:", sum(map(len, auth_path(B, 0))))
```

```text id="merkle-out"
path for leaf 1 is (L0, N11): True
root from leaf 1, index 1   : True
root from leaf 1, index 2   : False
all 1024 leaves verify: True
path bytes at height 10: 320
```

The same leaf and path with the wrong index put the nodes in the wrong order and miss the root, so the index is part of what the signature proves.

**Costs.** The path adds $h \cdot n$ bits. With $h = 20$ and $n = 256$ that is $20 \cdot 32 = 640$ bytes for about a million signatures ($2^{20} = 1048576$). Key generation is the bottleneck: the root depends on every leaf, so the signer must compute all $2^h$ one-time keys and $2^h - 1$ inner nodes before the first signature. One Winternitz key ($\ell = 67$, 15 hashes per chain) needs about 1000 hash calls, so a tree of height 20 needs about $2^{20} \cdot 2^{10} = 2^{30}$ hashes. Afterwards the signer either stores the tree or recomputes each path when it is needed.

<Quiz id="q5" />

## XMSS and LMS: standards that keep state {#stateful}

Because each leaf may sign only once, a Merkle signer has to keep a record of the leaves it has spent. The scheme is **stateful**: the secret key changes with every signature, and losing track of it is as bad as reusing a Lamport key.

Two standards follow this design.

- **XMSS**, the eXtended Merkle Signature Scheme, is RFC 8391 (May 2018). It uses WOTS+ leaves and masks the node hashes. Its multi-tree form XMSS^MT reaches up to $2^{60}$ signatures.
- **LMS**, the Leighton-Micali scheme, is RFC 8554 (April 2019). Its hashing is simpler, and its multi-tree form is called HSS.

NIST approved both in SP 800-208 (October 2020) for uses in which few signatures are needed, their number is known in advance, and the signer runs on tightly managed hardware; firmware signing is the typical case. The recommendation requires the signer to write the updated state to non-volatile storage before releasing a signature, and it forbids copying private keys. The NSA's CNSA 2.0 suite names LMS and XMSS for software and firmware signing, alongside ML-DSA-87, and expects that signing to use CNSA 2.0 algorithms exclusively by 2030.

**Trees of trees.** A single tree with $2^{60}$ leaves would need about $2^{60} \cdot 2^{10} = 2^{70}$ hashes at key generation, about 37 thousand years at a billion hashes per second. A **hypertree** avoids this. It stacks $d$ layers of trees of height $h'$, for a total height $h = d h'$. The leaves of the top tree sign the roots of the trees one layer down, and only the bottom layer signs messages. Key generation builds only the top tree, and lower trees are generated when they are first needed. With $h = 60$ and $d = 3$ each tree has height 20, so key generation costs about $2^{30}$ hashes, about a second at the same rate. The price is a longer signature, which carries $d$ one-time signatures and $d$ authentication paths.

**How state goes wrong.** Picture a signing service hosted on a virtual machine that is snapshotted each night. In the snapshot the counter says the next leaf is 1200. During the day the service signs 500 messages with leaves 1200 to 1699. Then it fails and comes back from the snapshot, whose counter still says 1200, so the next 500 messages reuse leaves 1200 to 1699. Each of those leaves has signed two different messages, and each pair allows forgeries in the way shown for Lamport. Backups, virtual-machine snapshots, load-balanced servers sharing one key and cloned devices all cause the same failure.

A common mitigation reserves leaves in blocks. Before using a block of, say, 1024 leaves, the signer writes the block's end to non-volatile memory; after a restart it skips to the next block boundary. At most one block is wasted, and hardware security modules use this scheme for LMS. It survives crashes but cannot help against cloning, since two clones reserve the same block. This fragility kept stateful schemes in tightly controlled settings and motivated a stateless design, even at the cost of larger signatures.

<Quiz id="q6" />

## Removing the state {#stateless}

Oded Goldreich pointed out in 1986 that a signer with an enormous tree needs no counter at all: it can pick each leaf at random. With $2^{256}$ leaves, two random picks almost never land on the same leaf. Nobody stores such a tree: the secrets of any leaf are generated on demand from a master seed and the leaf's index with a pseudorandom function, and the trees on the path are built from the same seed. The trouble is size. A hypertree of height 256 needs so many layers that the signature becomes enormous.

SPHINCS (Bernstein and others, EUROCRYPT 2015) and its successor SPHINCS+ (ACM CCS 2019) made the idea practical, and SPHINCS+ became the basis of FIPS 205. They add two ideas.

**Few-time signatures at the leaves.** If a leaf may safely sign a few messages, an occasional collision of random leaf choices is harmless, and the tree can be much lower.

> [!DEFINITION] FORS
> FORS stands for forest of random subsets. Its key is a set of $k$ separate Merkle trees, each of height $a$ with $2^a$ secret leaves. To sign, cut the digest into $k$ pieces of $a$ bits; piece $i$ names a leaf of tree $i$. The signature opens those $k$ leaves and adds an authentication path for each. One hash over the $k$ roots gives the FORS public key.

A single signature opens $k$ out of the $k \cdot 2^a$ leaves. After $r$ signatures with the same FORS key, a forger needs a digest whose chunk in every tree lands on an already revealed leaf. For a random digest this happens with probability about

$$
\left(\frac{r}{2^a}\right)^{k}.
$$

SLH-DSA-128s uses $a = 12$ and $k = 14$. After one signature the chance is $(2^{-12})^{14} = 2^{-168}$, after two it is $2^{-154}$, and after eight it has risen to $2^{-126}$. Overuse is tolerable only if no FORS key is hit too many times, and with leaves that can absorb a few hits the hypertree height drops from 256 to about 64.

**A leaf chosen by the message.** The leaf index is computed as a hash of the message, a secret key and a randomiser $R$, and $R$ is sent in the signature. The signer needs no counter, so the scheme is stateless. An attacker without the secret key cannot predict which leaf a message will use, so it cannot steer many messages onto one leaf.

![The structure of SLH-DSA. At the top, the tree of layer d − 1, with the public key as its root. Below it, a tree of layer 1, and at the bottom a tree of layer 0; other trees in each layer are drawn grey because the signature never touches them. In every tree one leaf is highlighted; its WOTS+ key signs the root of the tree below, shown by an arrow labelled "WOTS+ signs this root". Under the bottom tree lies a FORS key of k small trees of height a, which signs the message digest. A box on the right lists the signature: R, the FORS signature, and d pairs of a WOTS+ signature and an authentication path.](figures/slh-dsa.svg)

*Figure 4. SLH-DSA: a FORS key signs the digest, and a hypertree of $d$ layers links its public key to the root.*

## SLH-DSA, the stateless standard {#slh-dsa}

NIST published FIPS 205, the Stateless Hash-Based Digital Signature Standard, on 13 August 2024. SLH-DSA is its name for SPHINCS+. A parameter set fixes seven numbers.

- $n$: the length in bytes of every hash output, secret and tree node (16, 24 or 32).
- $h$, $d$ and $h' = h/d$: the total hypertree height, the number of layers and the height of each tree.
- $a$ and $k$: the height and the number of FORS trees.
- $w = 16$, so a WOTS+ key has $\ell_1 = 2n$ message chains, $\ell_2 = 3$ checksum chains and $\ell = 2n + 3$ chains: 35, 51 or 67.

Every hash call is a **tweakable hash**: it takes a public seed and an address naming the layer, the tree, the leaf, the chain and the position in the chain, so no two calls in the whole structure compute the same function.

**Signing.**

1. Derive the randomiser $R$ with a keyed PRF, using the secret PRF key, the message and, if the signer has them, fresh random bytes.
2. Compute the message digest from $R$, the public key and the message. Split it into the FORS message, the index of a tree in layer 0, and the index of a leaf in that tree.
3. Sign the FORS message with the FORS key under that leaf, and compute the FORS public key.
4. Sign the FORS public key with the leaf's WOTS+ key, and attach the path to the root of that tree.
5. Sign that root in layer 1 the same way, and repeat layer by layer until the top tree has signed.

The verifier receives $R$, then the FORS signature, then $d$ pairs, each a WOTS+ signature with its authentication path. It rebuilds the FORS public key, then one root per layer, and accepts if the top root equals the public key.

| Set | Category | sig (B) | pk (B) | $n$ | $d$ | $h'$ | $h$ | $k$ | $a$ |
|---|---|---|---|---|---|---|---|---|---|
| 128s | 1 | 7856 | 32 | 16 | 7 | 9 | 63 | 14 | 12 |
| 128f | 1 | 17088 | 32 | 16 | 22 | 3 | 66 | 33 | 6 |
| 192s | 3 | 16224 | 48 | 24 | 7 | 9 | 63 | 17 | 14 |
| 192f | 3 | 35664 | 48 | 24 | 22 | 3 | 66 | 33 | 8 |
| 256s | 5 | 29792 | 64 | 32 | 8 | 8 | 64 | 22 | 14 |
| 256f | 5 | 49856 | 64 | 32 | 17 | 4 | 68 | 35 | 9 |

Each set exists with SHA-2 and with SHAKE, with the same sizes. The secret key is $4n$ bytes (a secret seed, a PRF key and a copy of the public key) and the public key $2n$ bytes (the public seed and the root).

**Where the bytes go.** Take SLH-DSA-128s. $R$ is 16 bytes. Each of the 14 FORS trees contributes a secret and 12 path nodes, so FORS takes $k(1 + a)n = 14 \cdot 13 \cdot 16 = 2912$ bytes. Each layer contributes a WOTS+ signature of $\ell n = 35 \cdot 16 = 560$ bytes and a path of $h' n = 9 \cdot 16 = 144$ bytes, so the seven layers take $7 \cdot 704 = 4928$ bytes. The total is

$$
16 + 2912 + 4928 = 7856 \text{ bytes}.
$$

SLH-DSA-128f gives $16 + 33 \cdot 7 \cdot 16 + 22 \cdot (560 + 48) = 16 + 3696 + 13376 = 17088$ bytes. Its trees of height 3 have only 8 leaves and are cheap to build, but 22 layers and a larger FORS cost bytes. The program repeats the count for all six sets, checks each against the standard's table, and counts the chain hashes that signing needs.

```python title="slh_sizes.py"
# SLH-DSA sizes from the FIPS 205 parameters, checked against the standard's table.
P = {  # name: n, h, d, h', a, k, signature bytes printed in FIPS 205
    "128s": (16, 63, 7, 9, 12, 14, 7856), "128f": (16, 66, 22, 3, 6, 33, 17088),
    "192s": (24, 63, 7, 9, 14, 17, 16224), "192f": (24, 66, 22, 3, 8, 33, 35664),
    "256s": (32, 64, 8, 8, 14, 22, 29792), "256f": (32, 68, 17, 4, 9, 35, 49856),
}
w = 16
print("set    l   n   FORS  layers  signature  matches  chain hashes to sign")
for name, (n, h, d, hp, a, k, table) in P.items():
    assert h == d * hp
    l = 2 * n + 3                          # 2n message digits + 3 checksum digits
    fors = k * (1 + a) * n                 # k revealed secrets, each with a path
    layers = d * (l + hp) * n              # d WOTS+ signatures and d paths
    sig = n + fors + layers                # R comes first
    work = d * 2 ** hp * l * (w - 1)       # every WOTS+ key of every tree on the path
    print(f"{name}  {l:3}  {n:2}  {fors:5}  {layers:6}  {sig:9}  {str(sig == table):7}  {work:9,}")
```

```text id="slh-sizes-out"
set    l   n   FORS  layers  signature  matches  chain hashes to sign
128s   35  16   2912    4928       7856  True     1,881,600
128f   35  16   3696   13376      17088  True        92,400
192s   51  24   6120   10080      16224  True     2,741,760
192f   51  24   7128   28512      35664  True       134,640
256s   67  32  10560   19200      29792  True     2,058,240
256f   67  32  11200   38624      49856  True       273,360
```

**Speed.** The "s" sets keep the signature small at the expense of signing time. The "f" sets sign about 10 to 20 times faster and pay with signatures roughly double in size. To sign with SLH-DSA-128s, the signer builds 7 trees of height 9, which means $7 \cdot 512 = 3584$ WOTS+ public keys at $35 \cdot 15 = 525$ chain hashes each: 1,881,600 hashes, close to 2 million. That takes a few hundred milliseconds on a laptop, thousands of times slower than ECDSA. The 128f set needs 92,400, about 20 times fewer. Verification only finishes the chains and walks the paths of one signature, a few thousand hashes for SLH-DSA-128s, so it stays fast.

In April 2026 NIST published draft SP 800-230. It adds six SLH-DSA parameter sets meant for keys limited to $2^{24}$ signatures, and in return for that limit their signatures are smaller and verify more quickly. The draft was still not final in December 2026.

> [!DEEPER] Going deeper: how papers state the security of SLH-DSA
>
> The security theorem for SPHINCS+ bounds the EUF-CMA advantage of any attacker by a sum of terms, one per property of the tweakable hash and the PRFs: preimage resistance and second-preimage resistance in multi-target forms (named PRE, SM-TCR and SM-DSPR in the papers), plus PRF indistinguishability, plus a term of the form $q_s^{\,r}/2^{\dots}$ for the chance that some FORS key is used often enough to be forged. The parameters are chosen so that this last term stays small. For category 1 the claim is that the sum stays below $2^{-128}$ for up to $2^{64}$ signatures. The address in every call matters here: a signer publishes millions of hash values, and without distinct addresses an attacker could attack all of them at once and win as soon as any one gives way. With addresses, every target is a different function.

<Quiz id="q7" />

## What the security rests on {#security}

Each component needs only simple properties of the hash.

| Component | What its security needs |
|---|---|
| Lamport | preimage resistance |
| Winternitz | preimage resistance, with the checksum blocking forward steps |
| Merkle tree | collision resistance, or second-preimage resistance with masks or addresses |
| FORS | preimage resistance plus the counting bound above |

The whole structure rests on a standard hash function with no algebraic structure to exploit. A quantum attacker has Grover's search, which finds a preimage of an $8n$-bit output in about $2^{4n}$ sequential evaluations instead of $2^{8n}$. For $n = 16$ that is $2^{64}$, the same as Grover against an AES-128 key, which defines category 1; $n = 24$ and $n = 32$ give categories 3 and 5. The [depth limit on Grover](/symmetric-cryptography-under-grover) makes the gain even smaller in practice.

Collisions do not enter. A 16-byte output has only 64-bit collision resistance, which looks too weak, but every SLH-DSA call carries its own address and the public seed, so a collision between two unrelated inputs helps nobody. Only preimages and second preimages of specific values would break the scheme, and FIPS 205 itself says it does not expect hash collisions to weaken SLH-DSA.

<Quiz id="q8" />

## Where hash-based signatures are used {#deployment}

Hash-based signatures are not the default for interactive protocols such as TLS, where every handshake carries several signatures. ML-DSA signatures are about 3 to 10 times smaller: 2420 bytes for ML-DSA-44 against 7856 for SLH-DSA-128s. They fit where few signatures are made, the verifier is a capable device, and a failure would be expensive.

- **Firmware and secure boot.** A vendor signs once per update, and a boot ROM verifies. CNSA 2.0 approves LMS and XMSS for this, and a boot ROM key made in 2026 may still be trusted in 2046, which favours the most conservative assumption.
- **Software and package signing.** Signing is rare and verification frequent, and verification is the cheap part.
- **Root keys and timestamping.** A root certificate authority signs a few thousand X.509 certificates over decades, so signature size hardly matters. The stateless SLH-DSA suits a root key that is replicated across sites, where LMS could not be used safely.

NIST standardised SLH-DSA as a backup in case structured lattices break, and an agile deployment should be able to swap it in. The table sets the two standards side by side.

| | ML-DSA | SLH-DSA |
|---|---|---|
| Size | compact | large |
| Speed | fast | slow to sign |
| Assumption | structured lattices, a younger assumption | the hash function alone |

The one deployment to avoid is a stateful LMS or XMSS key on replicated or load-balanced infrastructure, where two machines will sooner or later sign with the same leaf.

## A last exercise: a firmware key {#last-exercise}

A vendor will release at most one firmware update per week for 20 years and signs each release with a single-tree Merkle key over SHA-256 ($n = 32$ bytes) with Winternitz leaves ($w = 16$, $\ell = 67$). What tree height does it need, how long is the authentication path, how much hashing does key generation cost, and how large is the signature (one-time signature plus path) compared with SLH-DSA-256s?

> [!SOLUTION] Show solution
>
> 1. The key must cover $52 \cdot 20 = 1040$ signatures. Since $2^{10} = 1024 < 1040 \le 2^{11} = 2048$, the height is $h = 11$.
> 2. The path holds 11 nodes of 32 bytes, $11 \cdot 32 = 352$ bytes.
> 3. Key generation builds 2048 Winternitz keys at $67 \cdot 15 = 1005$ chain hashes each, about 2.06 million hashes, plus 2047 inner nodes. At a billion hashes per second this takes about 2 milliseconds.
> 4. The one-time signature has $67 \cdot 32 = 2144$ bytes, so a signature is $2144 + 352 = 2496$ bytes, about one twelfth of the 29792 bytes of SLH-DSA-256s.
> 5. The saving depends on the vendor keeping the state on a single controlled signer. If releases are signed from several build servers, the stateless scheme is the safe choice.

The next chapter, [code-based cryptography and isogenies](/code-based-crypto-and-isogenies), looks at the other families that entered the post-quantum competition, and at what the sudden break of SIKE teaches about young assumptions.

## Sources {#sources}

- Lamport, "Constructing Digital Signatures from a One Way Function", SRI technical report CSL-98, 1979.
- Merkle, the tree-signature paper of CRYPTO 1989 (LNCS 435), from his 1979 thesis; it also credits Winternitz's chains.
- Goldreich, "Two Remarks Concerning the Goldwasser-Micali-Rivest Signature Scheme", CRYPTO 1986.
- Hülsing, Butin, Gazdag, Rijneveld and Mohaisen, RFC 8391, "XMSS: eXtended Merkle Signature Scheme", 2018.
- McGrew, Curcio and Fluhrer, RFC 8554, "Leighton-Micali Hash-Based Signatures", 2019.
- Cooper and others, NIST SP 800-208, "Recommendation for Stateful Hash-Based Signature Schemes", 2020.
- Bernstein and others, "SPHINCS: Practical Stateless Hash-Based Signatures", EUROCRYPT 2015.
- Bernstein, Hülsing, Kölbl, Niederhagen, Rijneveld and Schwabe, "The SPHINCS+ Signature Framework", ACM CCS 2019.
- NIST FIPS 205, "Stateless Hash-Based Digital Signature Standard", 2024.
- NSA, "Commercial National Security Algorithm Suite 2.0", 2022.
