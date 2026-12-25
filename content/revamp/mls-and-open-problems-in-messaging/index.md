---
title: "Messaging Layer Security and Open Problems in Messaging"
slug: "mls-and-open-problems-in-messaging"
date: "2026-12-24"
updated: "2026-12-24"
description: "How MLS gives large groups end-to-end encryption with a ratchet tree, epochs and a key schedule, and what encrypted messaging still leaves open: metadata, sealed sender, lawful access, backups, disappearing messages and post-quantum keys."
tags: [cryptography, mls, treekem, group-messaging, metadata, sealed-sender, lawful-access, pqxdh, post-quantum]
series: "cryptography"
series_order: 53
teaches: [crypto-mls, crypto-ratchet-tree, crypto-treekem, crypto-mls-epochs-and-commits, crypto-mls-key-schedule, crypto-mls-welcome-and-remove, crypto-mls-fs-and-pcs, crypto-messaging-metadata, crypto-private-contact-discovery, crypto-sealed-sender, crypto-lawful-access-debate, crypto-encrypted-backups, crypto-disappearing-messages, crypto-post-quantum-messaging]
mentions: [crypto-double-ratchet, crypto-x3dh, crypto-pqxdh, crypto-sender-keys, crypto-hkdf, crypto-x25519, crypto-ed25519, crypto-hpke, crypto-ml-kem, crypto-mix-networks, crypto-sgx-enclaves]
prerequisites: [the-signal-protocol, secure-messaging-and-the-double-ratchet, macs-and-hmac, diffie-hellman-and-ecdh, man-in-the-middle-kems-and-forward-secrecy]
merged_from: []
---

A family chat of six people is easy to protect with the tools of the last two chapters: every member keeps a Signal session with every other member and encrypts each message once per recipient. A company channel with 5000 members is a different matter. Each message would leave the sender's phone as 4999 ciphertexts, and every key change would cost as much again. Messaging Layer Security (MLS) is the IETF standard that makes large groups cheap, and the first half of this chapter builds its central idea, the ratchet tree, in a short program.

The second half looks at what end-to-end encryption still leaves open once message content is safe: the metadata a server sees, the argument over lawful access, backups that copy plaintext, disappearing messages, and the move to post-quantum keys.

**Prerequisites:** [the Double Ratchet, forward secrecy and post-compromise security](/secure-messaging-and-the-double-ratchet), [X3DH and the Signal protocol](/the-signal-protocol), [HKDF](/macs-and-hmac#hkdf), [X25519](/diffie-hellman-and-ecdh#x25519), and [KEMs](/man-in-the-middle-kems-and-forward-secrecy#kem-vs-ka) with [hybrid key exchange](/man-in-the-middle-kems-and-forward-secrecy#hybrid).

## The cost of a group built from pairs {#group-cost}

The simplest group protocol reuses one-to-one sessions. In a group of $n$ members, a sender encrypts each message separately for the other $n - 1$, and the server delivers each copy. Healing after a compromise is just as expensive. In the Double Ratchet a member heals by sending a fresh Diffie-Hellman key, and in a group built from pairs it must do so in all $n - 1$ sessions. In a group of 8 that is 7 messages; in a group of 1000 it is 999.

The Sender Keys scheme that WhatsApp uses for groups, covered in [the previous chapter](/the-signal-protocol), makes sending cheap: each member distributes one symmetric sender key over the pairwise sessions and then encrypts every message once. Changing keys, for instance after someone leaves, still means a new round of pairwise distribution by every member.

MLS removes the linear cost. It was published by the IETF as RFC 9420 in July 2023, on the Standards Track, by Richard Barnes, Benjamin Beurdouche, Raphael Robert, Jon Millican, Emad Omara and Katriel Cohn-Gordon. In MLS a message costs one ciphertext that every member can decrypt, and a key change costs about $\log_2 n$ ciphertexts. For 1024 members that is 10 ciphertexts instead of 1023.

The companion architecture document, RFC 9750 (April 2025), names two services that every deployment has. The **Delivery Service** stores and forwards messages and puts the group's control messages in order. The **Authentication Service** vouches for the binding between a person and their keys. Neither service can read messages; the Delivery Service is trusted only to deliver and to order.

## The ratchet tree {#ratchet-tree}

MLS replaces the complete graph of pairwise sessions with a binary tree. The idea is that a key pair can stand for a whole subtree: if every member under a node knows that node's private key, then one public-key encryption to the node reaches all of them at once.

> [!DEFINITION] Ratchet tree
> A binary tree whose leaves are the group's members. Every node that is not **blank** holds a key pair for HPKE, the standard hybrid public-key encryption of RFC 9180, which a later chapter covers. Every member knows all public keys, and a node's private key is known exactly to the members in its subtree. The **direct path** of a leaf is the list of nodes from its parent up to the root. Its **co-path** is the list of siblings of the leaf and of each node on the direct path except the root. The **resolution** of a node is the node itself if it is not blank, and otherwise the resolutions of its two children put together: the smallest set of non-blank nodes that covers its subtree.

In this chapter internal nodes are named after the members below them, so M5-M8 is the parent of M5-M6 and M7-M8. Figure 1 shows a group of eight. M3's direct path is M3-M4, M1-M4 and the root M1-M8, and its co-path is M4, M1-M2 and M5-M8. The co-path nodes split the rest of the group into disjoint pieces: M4 alone, the pair M1 and M2, and the four members M5 to M8. Every other member lies under exactly one of them.

![A binary tree with members M1 to M8 at the leaves and internal nodes M1-M2, M3-M4, M5-M6, M7-M8, M1-M4, M5-M8 and the root M1-M8. M3's direct path to the root is orange, labelled with path secrets ps0, ps1 and ps2. The co-path nodes M4, M1-M2 and M5-M8 are blue.](figures/tree-update.svg)

*Figure 1. M3's direct path (orange) and its co-path (blue). Each co-path node receives one ciphertext.*

The group keeps one invariant: each member knows the private keys of its own leaf and of every node on its direct path, and no others. The root's private key is therefore known to everyone, and the protocol derives the group's next secret from the root.

> [!DEEPER] Going deeper
> RFC 9420 stores the tree as an array. For eight leaves the nodes are numbered 0 to 14 from left to right; leaves take the even numbers, so member $i$ (counting from 1) sits at node $2(i - 1)$. A node's level is the number of 1 bits at the low end of its index, and the root of an eight-leaf tree has the number 7. The tree always has a power of two leaves: unused leaves on the right are blank, and when the rightmost leaves become blank after a removal the tree is truncated to the smallest power of two that still holds every member.

## An update costs three ciphertexts {#update}

Suppose M3 wants fresh keys, either because its phone may have been compromised or simply as routine. It replaces its own leaf key pair with a new one and then works up its direct path with a chain of **path secrets**. The first, $ps_0$, is random. Each later one is derived from the one below it, and one more step past the root gives the **commit secret**:

$$
\begin{aligned}
ps_{i+1} &= \mathrm{DS}(ps_i, \texttt{"path"}),\\
\mathit{commit\_secret} &= \mathrm{DS}(ps_2, \texttt{"path"}).
\end{aligned}
$$

Here $\mathrm{DS}$ stands for DeriveSecret, which is HKDF-Expand with a label. Path secret $ps_0$ belongs to M3-M4, $ps_1$ to M1-M4 and $ps_2$ to the root. M3 publishes each node's new public key with the update, and anyone who learns a node's path secret can recompute the matching private key.

M3 now encrypts each path secret to the co-path node beside it: $ps_0$ to M4, $ps_1$ to M1-M2 and $ps_2$ to M5-M8. That is three ciphertexts, where pairwise sessions would need seven, and $\log_2 8 = 3$.

Each receiver decrypts exactly one ciphertext: the one carrying the path secret of its **lowest common ancestor** with M3, which is addressed to a node the receiver holds. From there it hashes upward. M4 decrypts $ps_0$ and computes $ps_1$, $ps_2$ and the commit secret. M1 and M2 decrypt $ps_1$ with the private key of M1-M2 and compute the rest. M5 to M8 decrypt $ps_2$ with the key of M5-M8. Each receiver also checks that the public keys it derives match the ones M3 published. Because the derivation runs only upward and cannot be reversed, every member ends up knowing the private keys on its own direct path, and the invariant holds again.

An internal node's key is thus never a combination of its two children's keys. It comes from the path-secret chain of whichever member last updated through that node. The program below is a toy for learning, and real systems use a vetted MLS library. In it, HPKE is replaced by an ephemeral X25519 exchange and a small HMAC-based cipher.

```python id="treekem-core"
def commit(t, s):                     # member at leaf s sends a fresh path
    t.sk[s], ps, cts = fresh(), fresh(), []
    for node, cop in t.filtered_path(s):
        t.set_path_secret(node, ps)   # new key pair for this node
        cts += [(node, r, seal(t.pk(r), ps)) for r in t.resolution(cop)]
        ps = derive_secret(ps, "path")
    return cts, ps                    # one step past the root: commit secret


def receive(t, m, cts, s):            # member m opens the one ciphertext for it
    path = [p for p, _ in t.filtered_path(s)]
    for node, r, ct in cts:
        if r in [m] + t.dirpath(m):
            ps = unseal(t.sk[r], ct)
            for p in path[path.index(node):]:
                assert pub(derive_secret(ps, "node")) == t.pk(p)
                ps = derive_secret(ps, "path")
            return r, ps
```

The full program builds the tree of Figure 1, lets M3 commit, and has every other member receive:

```text output-of="treekem"
X25519, Ed25519 and HKDF match RFC 7748, 8032 and 5869
path secret of M3-M4 sealed to M4
path secret of M1-M4 sealed to M1-M2
path secret of M1-M8 sealed to M5-M8
ciphertexts: 3, pairwise would need 7
M1 opens M1-M2: same secret True
M2 opens M1-M2: same secret True
M4 opens M4: same secret True
M5 opens M5-M8: same secret True
M6 opens M5-M8: same secret True
M7 opens M5-M8: same secret True
M8 opens M5-M8: same secret True
```

<details><summary>Full program: the TreeKEM toy and its small library of primitives</summary>

```python title="treekem.py"
# TreeKEM, the group key agreement inside MLS, as a toy for learning.
from mlstoy import Tree, fresh, seal, unseal, derive_secret, pub, selftest


def commit(t, s):                     # member at leaf s sends a fresh path
    t.sk[s], ps, cts = fresh(), fresh(), []
    for node, cop in t.filtered_path(s):
        t.set_path_secret(node, ps)   # new key pair for this node
        cts += [(node, r, seal(t.pk(r), ps)) for r in t.resolution(cop)]
        ps = derive_secret(ps, "path")
    return cts, ps                    # one step past the root: commit secret


def receive(t, m, cts, s):            # member m opens the one ciphertext for it
    path = [p for p, _ in t.filtered_path(s)]
    for node, r, ct in cts:
        if r in [m] + t.dirpath(m):
            ps = unseal(t.sk[r], ct)
            for p in path[path.index(node):]:
                assert pub(derive_secret(ps, "node")) == t.pk(p)
                ps = derive_secret(ps, "path")
            return r, ps


if __name__ == "__main__":
    print(selftest())
    t = Tree(8)
    cts, secret = commit(t, t.leaf(3))                # M3 updates
    for node, r, _ in cts:
        print(f"path secret of {t.name(node)} sealed to {t.name(r)}")
    print(f"ciphertexts: {len(cts)}, pairwise would need {len(t.members()) - 1}")
    for m in t.members():
        if m != t.leaf(3):
            r, ps = receive(t, m, cts, t.leaf(3))
            print(f"{t.name(m)} opens {t.name(r)}: same secret {ps == secret}")
```

```python title="mlstoy.py"
# Toy building blocks for the MLS chapter, written for learning only;
# real systems use a vetted MLS or Signal library.
# X25519 (RFC 7748), Ed25519 (RFC 8032) and HKDF-SHA256 (RFC 5869) are
# checked against published test vectors by selftest(). Public-key
# encryption to a tree node is a small stand-in for HPKE (RFC 9180).
import hashlib
import hmac

P = 2**255 - 19
_seed = [0]


def fresh():                          # seeded randomness, so runs repeat
    _seed[0] += 1
    return hashlib.sha256(b"toy seed %d" % _seed[0]).digest()


# ---------------------------------------------------------------- X25519
def x25519(k, u):
    k = int.from_bytes(k, "little") & ((1 << 254) - 8) | (1 << 254)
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
        x2, z2 = aa * bb % P, e * (aa + 121665 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def pub(sk):
    return x25519(sk, (9).to_bytes(32, "little"))


def dh(sk, pk):
    return x25519(sk, pk)


# ---------------------------------------------------------------- Ed25519
L = 2**252 + 27742317777372353535851937790883648493
D = -121665 * pow(121666, P - 2, P) % P
SQRT_M1 = pow(2, (P - 1) // 4, P)


def _xrecover(y, sign):
    xx = (y * y - 1) * pow(D * y * y + 1, P - 2, P) % P
    x = pow(xx, (P + 3) // 8, P)
    if (x * x - xx) % P:
        x = x * SQRT_M1 % P
    return P - x if x & 1 != sign else x


def _add(p1, p2):
    (x1, y1), (x2, y2) = p1, p2
    t = D * x1 * x2 * y1 * y2 % P
    return ((x1 * y2 + x2 * y1) * pow(1 + t, P - 2, P) % P,
            (y1 * y2 + x1 * x2) * pow(1 - t, P - 2, P) % P)


def _mul(s, pt):
    acc = (0, 1)
    while s:
        if s & 1:
            acc = _add(acc, pt)
        pt, s = _add(pt, pt), s >> 1
    return acc


BY = 4 * pow(5, P - 2, P) % P
BASE = (_xrecover(BY, 0), BY)


def _enc(pt):
    return (pt[1] | (pt[0] & 1) << 255).to_bytes(32, "little")


def _dec(b):
    y = int.from_bytes(b, "little")
    return (_xrecover(y & ((1 << 255) - 1), y >> 255), y & ((1 << 255) - 1))


def _h(m):
    return int.from_bytes(hashlib.sha512(m).digest(), "little")


def _scalar(sk):
    h = hashlib.sha512(sk).digest()
    return int.from_bytes(h[:32], "little") & ((1 << 254) - 8) | (1 << 254), h[32:]


def ed_pub(sk):
    return _enc(_mul(_scalar(sk)[0], BASE))


def ed_sign(sk, m):
    a, prefix = _scalar(sk)
    r = _h(prefix + m) % L
    big_r, big_a = _enc(_mul(r, BASE)), _enc(_mul(a, BASE))
    s = (r + _h(big_r + big_a + m) * a) % L
    return big_r + s.to_bytes(32, "little")


def ed_verify(pk, m, sig):
    s = int.from_bytes(sig[32:], "little")
    if s >= L:
        return False
    k = _h(sig[:32] + pk + m) % L
    return _mul(s, BASE) == _add(_dec(sig[:32]), _mul(k, _dec(pk)))


# ---------------------------------------------------------------- HKDF and MLS labels
def extract(salt, ikm):
    return hmac.new(salt, ikm, hashlib.sha256).digest()


def expand(prk, info, n):
    out, t, i = b"", b"", 1
    while len(out) < n:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        out, i = out + t, i + 1
    return out[:n]


def _vec(b):                          # MLS variable-length vector, short form
    return (bytes([len(b)]) if len(b) < 64 else (0x4000 | len(b)).to_bytes(2, "big")) + b


def expand_with_label(secret, label, context, n=32):
    info = n.to_bytes(2, "big") + _vec(b"MLS 1.0 " + label.encode()) + _vec(context)
    return expand(secret, info, n)


def derive_secret(secret, label):
    return expand_with_label(secret, label, b"", 32)


# ---------------------------------------------------------------- a small AEAD and "seal to a public key"
def enc(key, pt):                     # HMAC-SHA256 keystream plus a 16-byte tag
    ks = expand(extract(b"", key), b"stream", len(pt))
    ct = bytes(a ^ b for a, b in zip(pt, ks))
    return ct + hmac.new(key, ct, hashlib.sha256).digest()[:16]


def dec(key, blob):
    ct, tag = blob[:-16], blob[-16:]
    if not hmac.compare_digest(tag, hmac.new(key, ct, hashlib.sha256).digest()[:16]):
        raise ValueError("bad tag")
    ks = expand(extract(b"", key), b"stream", len(ct))
    return bytes(a ^ b for a, b in zip(ct, ks))


def kdf2(salt, ikm):                  # two 32-byte outputs: a chain value and a key
    out = expand(extract(salt, ikm), b"toy kdf", 64)
    return out[:32], out[32:]


def seal(pk, pt):                     # stand-in for HPKE: ephemeral DH to pk
    e = fresh()
    _, key = kdf2(pub(e) + pk, dh(e, pk))
    return pub(e) + enc(key, pt)


def unseal(sk, blob):
    _, key = kdf2(blob[:32] + pub(sk), dh(sk, blob[:32]))
    return dec(key, blob[32:])


# ---------------------------------------------------------------- the ratchet tree (RFC 9420 array layout)
def level(x):                         # leaves are even nodes, level 0
    k = 0
    while (x >> k) & 1:
        k += 1
    return k


class Tree:
    def __init__(self, n):            # n members, n a power of two
        self.n, self.root = n, n - 1
        self.sk = {x: fresh() for x in range(2 * n - 1)}   # every node keyed

    def leaf(self, i):                # member Mi sits at node 2(i - 1)
        return 2 * (i - 1)

    def name(self, x):
        k = level(x)
        lo, hi = (x - (1 << k) + 1) // 2 + 1, (x + (1 << k) - 1) // 2 + 1
        return f"M{lo}" if k == 0 else f"M{lo}-M{hi}"

    def parent(self, x):
        k = level(x)
        return (x | (1 << k)) ^ (((x >> (k + 1)) & 1) << (k + 1))

    def sibling(self, x):
        p = self.parent(x)
        return p ^ (3 << (level(p) - 1)) if x < p else p ^ (1 << (level(p) - 1))

    def dirpath(self, x):
        path = []
        while x != self.root:
            x = self.parent(x)
            path.append(x)
        return path

    def copath(self, x):
        return [self.sibling(y) for y in [x] + self.dirpath(x)[:-1]]

    def resolution(self, x):          # the non-blank nodes that cover x's subtree
        if self.sk[x] is not None:
            return [x]
        if level(x) == 0:
            return []
        h = 1 << (level(x) - 1)
        return self.resolution(x - h) + self.resolution(x + h)

    def filtered_path(self, x):       # path nodes whose other side has someone
        return [(p, c) for p, c in zip(self.dirpath(x), self.copath(x)) if self.resolution(c)]

    def set_path_secret(self, x, ps):
        self.sk[x] = derive_secret(ps, "node")

    def pk(self, x):
        return pub(self.sk[x])

    def remove(self, x):              # blank the leaf and its direct path
        for y in [x] + self.dirpath(x):
            self.sk[y] = None

    def members(self):
        return [x for x in range(0, 2 * self.n - 1, 2) if self.sk[x] is not None]

    def blanks(self):
        return [x for x in sorted(self.sk, key=lambda y: (-level(y), y)) if self.sk[x] is None]


# ---------------------------------------------------------------- published test vectors
def selftest():
    a = bytes.fromhex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    b = bytes.fromhex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    shared = "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742"
    assert dh(a, pub(b)).hex() == dh(b, pub(a)).hex() == shared               # RFC 7748, 6.1
    sk = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    sig = ed_sign(sk, b"")
    assert ed_pub(sk).hex() == "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"
    assert sig.hex().startswith("e5564300c360ac729086e2cc806e828a")              # RFC 8032, 7.1
    assert sig.hex().endswith("5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b")
    assert ed_verify(ed_pub(sk), b"", sig) and not ed_verify(ed_pub(sk), b"x", sig)
    prk = extract(bytes(range(13)), bytes([0x0b]) * 22)
    okm = expand(prk, bytes(range(0xf0, 0xfa)), 42)                            # RFC 5869, A.1
    assert prk.hex() == "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5"
    assert okm.hex() == ("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c"
                         "5db02d56ecc4c5bf34007208d5b887185865")
    assert unseal(b, seal(pub(b), b"hi")) == b"hi"
    return "X25519, Ed25519 and HKDF match RFC 7748, 8032 and 5869"
```

</details>

In a full tree with no blank nodes an update costs $\log_2 n$ ciphertexts, one per level. The sender of an ordinary message pays even less: one ciphertext, as the section on [message keys](#fs-pcs) shows.

<Quiz id="q1" />

<Quiz id="q2" />

## Epochs, proposals and commits {#epochs}

An MLS group moves through numbered **epochs**. Within an epoch the membership and the tree are fixed, and every member holds the same secrets. Changes happen in two steps.

A **Proposal** asks for one change: Add a member, Remove a member, or Update the sender's own leaf key (RFC 9420 also defines proposals for pre-shared keys, reinitialisation, external joins and group extensions). A proposal changes nothing by itself, and several can wait to be applied together. A **Commit** names a set of proposals, applies them, normally carries a fresh direct path like the one in the previous section, and moves the group to the next epoch. A Commit must carry a path when it applies a Remove or an Update, when it applies no proposals at all, and in a few rarer cases. Proposals can come from members or, with the external senders extension, from the server or an administration service.

Two members might commit at the same moment in epoch 5, but only one Commit can become epoch 6. The Delivery Service puts Commits in order, members accept the first valid one for each epoch, and the other committer starts again from the new state.

Each leaf also carries a **credential** that binds an identity to the leaf's signature key, and members sign what they send with that key. RFC 9420 defines a basic credential (an identity whose binding the application checks by its own means) and X.509 certificates; other types can be registered with IANA. Which kind to use, and how to verify it, is left to the application and its Authentication Service.

**The key schedule.** At each Commit the group mixes the new commit secret into a chain of HKDF steps (Figure 2). The salt of the first Extract is the previous epoch's init secret and its input is the commit secret. Expanding the result with the label `"joiner"` and the GroupContext gives the **joiner secret**. A second Extract mixes in a pre-shared key if there is one (32 zero bytes otherwise). From that value two secrets branch off: the **welcome secret**, used to encrypt the group information for new members, and the **epoch secret**. All further secrets of the epoch come from the epoch secret, including the init secret that starts the next epoch.

![A vertical chain of boxes: init_secret of the last epoch and commit_secret enter Extract; with the label joiner and the context this gives joiner_secret; a second Extract adds psk_secret; from it a branch gives welcome_secret and the label epoch gives epoch_secret; epoch_secret gives init_secret for the next epoch and eight derived secrets listed in a box.](figures/key-schedule.svg)

*Figure 2. One epoch of the key schedule. The welcome secret branches off before the epoch secret.*

The **GroupContext** that enters the expansions records the group's identifier, the epoch number, a hash of the whole tree, a hash of the transcript of Commits so far, the cipher suite and the group's extensions. Every key of the epoch is therefore tied to one exact group state, and a member whose view of the tree differs from the others derives different keys. Each Commit carries a **confirmation tag**, a MAC under the new epoch's confirmation key, so such a mismatch shows at once. The labels themselves are prefixed with `"MLS 1.0 "` before HKDF-Expand sees them.

| Secret | Used for |
|---|---|
| sender_data_secret | hiding which member sent a message |
| encryption_secret | the root of the per-member message keys |
| exporter_secret | keys exported to the application |
| external_secret | letting an outsider join by itself |
| confirmation_key | the confirmation tag on each Commit |
| membership_key | tagging messages sent unencrypted to the group |
| resumption_psk | a pre-shared key for a later or child group |
| epoch_authenticator | a value members can compare out of band |

A common misreading is that the welcome secret is derived from the epoch secret. It is derived from the joiner secret, after the pre-shared key is mixed in, which is why a new member who receives the joiner secret can compute both.

<Quiz id="q3" />

## Adding and removing members {#add-remove}

**Adding.** Anyone who wants to be added publishes a **KeyPackage** in advance, much like a Signal prekey: an HPKE public key for joining, the leaf it will occupy with its credential, all signed. A member commits an Add proposal that carries the KeyPackage, puts the newcomer in the leftmost blank leaf (or grows the tree), and sends the newcomer a **Welcome** message. The Welcome holds the joiner secret and the path secret the newcomer needs for the nodes above it, encrypted with HPKE to the KeyPackage's public key, and the group information (the GroupContext and the tree, or a way to fetch it), encrypted under a key from the welcome secret. The newcomer starts in the new epoch and learns nothing about earlier ones.

**Removing.** A Remove proposal blanks the removed member's leaf and every node on its direct path, and the Commit that applies it carries a fresh path from the committer. The removed member knew exactly those private keys, so after the Commit nothing it holds opens anything new.

Take the group of eight and let M1 remove M6. M6, M5-M6, M5-M8 and the root become blank. M1's fresh path fills its own direct path, M1-M2, M1-M4 and the root. The root's co-path node, M5-M8, is now blank, so M1 encrypts the root's path secret to its resolution: M5, whose parent M5-M6 is also blank, and M7-M8. The Commit costs four ciphertexts instead of three (Figure 3).

![The eight-leaf tree after M6's removal. M6, M5-M6 and M5-M8 are dashed grey blanks. M1's path to the root is orange. The ciphertexts go to M2, M3-M4, M5 and M7-M8, shown in blue.](figures/tree-remove.svg)

*Figure 3. M1's Commit after removing M6. A blank co-path node is replaced by its resolution.*

The program removes M6, lets M1 commit, then lets M7 and M1 update. It also counts the ciphertexts sealed to any public key that M6 knew.

```python title="remove.py"
# Removing M6 from the 8-member toy group, then letting commits heal the tree.
from mlstoy import Tree
from treekem import commit, receive

t = Tree(8)
m6 = t.leaf(6)
old = {t.pk(x) for x in [m6] + t.dirpath(m6)}   # keys M6 holds
t.remove(m6)                              # blank M6's leaf and its direct path
print("blank after the removal:", *map(t.name, t.blanks()))
for who in (1, 7, 1):                     # M1 commits the removal, then updates
    s = t.leaf(who)
    cts, secret = commit(t, s)
    agree = all(receive(t, m, cts, s)[1] == secret for m in t.members() if m != s)
    print(f"M{who} commits {len(cts)} ciphertexts to", *[t.name(r) for _, r, _ in cts])
    print("   all members agree:", agree,
          "| sealed to a key M6 knows:", sum(t.pk(r) in old for _, r, _ in cts),
          "| blank:", *map(t.name, t.blanks()))
```

```text output-of="remove"
blank after the removal: M1-M8 M5-M8 M5-M6 M6
M1 commits 4 ciphertexts to M2 M3-M4 M5 M7-M8
   all members agree: True | sealed to a key M6 knows: 0 | blank: M5-M8 M5-M6 M6
M7 commits 3 ciphertexts to M8 M5 M1-M4
   all members agree: True | sealed to a key M6 knows: 0 | blank: M5-M6 M6
M1 commits 3 ciphertexts to M2 M3-M4 M5-M8
   all members agree: True | sealed to a key M6 knows: 0 | blank: M5-M6 M6
```

Blank nodes heal lazily. M7's update refills M5-M8, which lies on its path, and after that M1's next update costs three ciphertexts again. Until a member on the far side commits, blanks make every Commit larger, and a tree with many removals and few updates drifts towards the linear cost of pairwise sessions. The $\log_2 n$ figure holds for a full tree.

> [!DEEPER] Going deeper
> Two details keep the toy honest. First, RFC 9420 skips any node on the committer's path whose co-path child has an empty resolution, because no one would receive its secret; this shortened list is the **filtered direct path**. Second, a newly added member does not yet know the private keys above its leaf. Until someone's path covers it, its leaf is listed as an **unmerged leaf** of each node above it, and the resolution of those nodes includes it, so the next Commit encrypts to the newcomer directly.

<Quiz id="q4" />

## Message keys, forward secrecy and healing {#fs-pcs}

Ordinary messages do not touch the ratchet tree. From the epoch's encryption secret MLS builds a **secret tree** with the same shape as the ratchet tree. Each node's secret yields its children's secrets through HKDF with the label `"tree"` and the context `"left"` or `"right"`, and each leaf yields two hash ratchets for its member, one for handshake messages and one for application messages. Generation $j$ of a ratchet gives a key, a nonce and the next ratchet secret, just like the symmetric chain of the Double Ratchet. A message is encrypted once under the sender's current key, and every member can derive that key. Each member then deletes keys and secrets it has used, which gives forward secrecy inside an epoch.

The sender's leaf index and generation number are encrypted too, under a key from the sender data secret, so the Delivery Service does not learn which member wrote a message. The program computes one epoch of the schedule in Figure 2 and walks the secret tree down to M3's leaf (through the nodes numbered 7, 3, 5 and 4 in the array layout) to produce M3's first message keys.

```python title="keyschedule.py"
# One epoch of the MLS key schedule with HKDF-SHA256, as a toy for learning.
from mlstoy import extract, expand_with_label as ewl, derive_secret, fresh, selftest

print(selftest())

init_prev, commit_secret = fresh(), fresh()   # from last epoch and from TreeKEM
ctx = b"group=demo epoch=1"                   # stands in for the GroupContext
joiner = ewl(extract(init_prev, commit_secret), "joiner", ctx)
mixed = extract(joiner, bytes(32))            # no PSK: 32 zero bytes
s = {"welcome": derive_secret(mixed, "welcome")}
epoch = ewl(mixed, "epoch", ctx)
for label in ("sender data", "encryption", "exporter", "external", "confirm",
              "membership", "resumption", "authentication", "init"):
    s[label] = derive_secret(epoch, label)
for label, value in s.items():
    print(f"{label:>14}: {value[:3].hex()}...")

node = s["encryption"]                        # root of the secret tree
for side in (b"left", b"right", b"left"):     # down to M3's leaf
    node = ewl(node, "tree", side)
ratchet = ewl(node, "application", b"")
for gen in range(3):                          # M3's first three message keys
    g = gen.to_bytes(4, "big")
    key, nonce = ewl(ratchet, "key", g, 16), ewl(ratchet, "nonce", g, 12)
    ratchet = ewl(ratchet, "secret", g)       # the old ratchet secret is deleted
    print(f"M3 generation {gen}: key {key[:3].hex()}..., nonce {nonce[:3].hex()}...")
```

```text output-of="keyschedule"
X25519, Ed25519 and HKDF match RFC 7748, 8032 and 5869
       welcome: 94e96d...
   sender data: 39be26...
    encryption: 646853...
      exporter: 796425...
      external: 0e8c6c...
       confirm: 41438b...
    membership: 710e92...
    resumption: 8bbc09...
authentication: 28b82a...
          init: 124381...
M3 generation 0: key 52894f..., nonce 5806b4...
M3 generation 1: key a1095e..., nonce d6f737...
M3 generation 2: key c8a3d5..., nonce cc9a26...
```

**Forward secrecy.** When a Commit starts a new epoch, members delete the previous init secret, the private keys of the nodes that were replaced, and the old epoch's message secrets. A device stolen later yields no earlier epoch's messages. The tree secrets change only once per epoch, which is coarser than the Double Ratchet, where every turn of the conversation brings a fresh Diffie-Hellman key; frequent Commits shrink that granularity, and deleting used message keys covers the messages within an epoch.

**Post-compromise security.** An attacker who copied M3's state can follow the group until M3's own leaf and path are replaced. RFC 9420 therefore recommends that members update their leaf keys regularly. An Update proposal by itself heals nothing: the attacker still holds valid keys until a Commit applies the proposal or M3 commits a path of its own. A member who stays offline for months holds old secrets that anyone holding the device could use, and the RFC says that applications should remove members who have been inactive too long.

<Quiz id="q5" />

## MLS next to pairwise sessions {#comparison}

The table compares a group built from pairwise Double Ratchet sessions with MLS for $n$ members, assuming a full tree.

| | Pairwise sessions | MLS |
|---|---|---|
| Send one message | $n - 1$ ciphertexts | 1 ciphertext |
| One member refreshes keys | $n - 1$ messages | $\log_2 n$ ciphertexts |
| Add or remove a member | sessions with everyone | about $\log_2 n$, plus a Welcome |
| Forward secrecy | every message | per epoch, and per message by deletion |
| Healing | the member's next ratchet turn | the next Commit covering that member |
| Ordering | not needed | the Delivery Service orders Commits |

Pairwise sessions are simpler, need no ordering server, and give the finest forward secrecy, so they remain a sound choice for small groups that change rarely. Large groups, groups with frequent joins and leaves, and groups where many devices belong to one person are where MLS pays off. Both designs have been analysed formally: the Signal protocol by Cohn-Gordon and colleagues in 2017, and MLS, among others, by Alwen, Coretti, Dodis and Tselekounis at CRYPTO 2020 and in the verified TreeSync model of Wallez, Protzenko, Beurdouche and Bhargavan (USENIX Security 2023).

MLS runs in Cisco Webex end-to-end encrypted meetings, in Wire, and in Discord's DAVE protocol for audio and video calls (2024). The GSMA's RCS Universal Profile 3.0, announced in March 2025 with support from Google and Apple, bases end-to-end encryption for RCS messaging on MLS. The cipher suite every implementation must support is MLS_128_DHKEMX25519_AES128GCM_SHA256_Ed25519, number 0x0001 in the registry: X25519 for HPKE, AES-128-GCM, SHA-256 and Ed25519 signatures.

## What the server still sees {#metadata}

With the Double Ratchet, X3DH and MLS the content of messages is in good shape. What remains is everything around it. A server has to know the recipient to deliver a message, and it sees when the message was sent, how large it was, how often two accounts talk and which IP address connected. This is **metadata**: who talks to whom, when, how often and how much.

Michael Hayden, a former director of the NSA and the CIA, put its value bluntly in a 2014 debate at Johns Hopkins University: "We kill people based on metadata." From metadata alone an observer can draw a social graph, profile a person's routine from the hours they are active, and correlate an account with activity elsewhere by timing. The general defences send traffic through **mix networks**, relays that batch and delay messages so inputs cannot be matched to outputs, or fetch data with **private information retrieval**, which reads one item from a server without revealing which, or **oblivious transfer**, in which a receiver gets one of several items and the sender does not learn which one. All of them cost extra hops, latency or bandwidth, and [the next chapter](/metadata-privacy-and-mix-networks) studies them.

**Private contact discovery** is a metadata problem every messenger meets on first launch: which of my contacts use this service? Uploading the address book reveals it to the server, and hashing phone numbers does not help, because there are so few possible numbers that every hash can be reversed by trying them all. Signal's answer in September 2017 was to compute the intersection inside an Intel SGX enclave, so that the address book is decrypted only in protected enclave memory, which the client checks by remote attestation before uploading. The service in use today, called CDSI, still relies on SGX. The weak point is the trust in the hardware: SGX has suffered [side-channel breaks](/side-channel-fundamentals), as the hardware-security series explains in its chapter on [enclaves](/intel-sgx-enclaves-and-measurement). Private set intersection built from oblivious pseudorandom functions, demonstrated at scale by Kales and colleagues at USENIX Security 2019, needs no trusted hardware but costs more computation and bandwidth.

## Sealed sender {#sealed-sender}

In October 2018 Signal introduced **sealed sender**, which hides the sender of a message from the Signal server. The server sees only the recipient.

The sender first obtains a short-lived digital certificate from the server: the sender's identity (a phone number in 2018), its identity public key and an expiry time, all signed by the server. The envelope then has two layers (Figure 4). The outer layer uses a fresh ephemeral X25519 key and the recipient's identity key; it encrypts the sender's identity public key. The inner layer uses keys from a Diffie-Hellman between the sender's and the recipient's identity keys, chained with the outer layer; it encrypts the signed sender record and the ordinary Double Ratchet ciphertext. Signal encrypts each layer with AES-CTR and HMAC-SHA256. The recipient opens the outer layer, learns who claims to be sending, opens the inner layer with that identity key, and checks that the server signed the record and that its key matches.

![Alice sends an envelope to Bob through the server, which sees only the recipient, time, size and IP address. The envelope's outer layer, keyed by an ephemeral key and Bob's identity key, contains Alice's encrypted identity key and the inner layer. The inner layer, keyed by both identity keys, contains the server-signed sender record and the Double Ratchet ciphertext.](figures/sealed-sender.svg)

*Figure 4. A sealed-sender envelope. Only the recipient can learn the sender.*

Without a sender identity the server cannot rate-limit abusers by account, so by default Signal admits a sealed message only with a 96-bit delivery token derived from the recipient's profile key, which only the recipient's contacts have. The toy below follows the two layers; it uses the toy library's X25519, HMAC-based cipher and Ed25519 signature for the server.

```python title="sealed.py"
# Sealed sender in two layers, as a toy for learning.
from mlstoy import fresh, pub, dh, kdf2, enc, dec, ed_pub, ed_sign, ed_verify

server, alice, bob = fresh(), fresh(), fresh()       # Alice and Bob: identity keys
cert = b"alice;expires=2026-12-31;" + pub(alice)     # sender record, signed below
cert += ed_sign(server, cert)                        # signed by the server
body = b"(Double Ratchet ciphertext of 'see you at six')"

e = fresh()                                          # Alice seals the envelope
chain, k1 = kdf2(pub(bob) + pub(e), dh(e, pub(bob)))
outer = enc(k1, pub(alice))                          # hides who is sending
_, k2 = kdf2(chain + outer, dh(alice, pub(bob)))     # static-static layer
envelope = pub(e) + outer + enc(k2, cert + body)
print("server sees: to bob,", len(envelope), "bytes, sender unknown")

epk, outer, inner = envelope[:32], envelope[32:80], envelope[80:]
chain, k1 = kdf2(pub(bob) + epk, dh(bob, epk))       # Bob opens both layers
sender_key = dec(k1, outer)
_, k2 = kdf2(chain + outer, dh(bob, sender_key))
plain = dec(k2, inner)
got, sig, rest = plain[:57], plain[57:121], plain[121:]   # 25 + 32, then 64
print("Bob reads sender:", got[:5].decode(), "| record signed by server:",
      ed_verify(ed_pub(server), got, sig), "| key matches:", got[25:] == sender_key)
print("message:", rest.decode())
```

```text output-of="sealed"
server sees: to bob, 264 bytes, sender unknown
Bob reads sender: alice | record signed by server: True | key matches: True
message: (Double Ratchet ciphertext of 'see you at six')
```

Sealed sender protects against a curious server reading its own records, and much less against an observer of the network. The server still sees the connecting IP address and the timing. Martiny and colleagues showed at NDSS 2021 that a server can link senders to recipients by a statistical disclosure attack, because a message is often followed quickly by a reply or a delivery receipt in the other direction. Hiding the network side needs Tor or mix networks.

<Quiz id="q6" />

## Lawful access and the ghost proposal {#lawful-access}

Governments argue that end-to-end encryption shuts out legitimate investigations, and three kinds of exceptional access have been proposed. **Key escrow** deposits copies of keys with a third party. **Client-side scanning** checks content on the device, against a list or a classifier, before it is encrypted. A **ghost participant** is an extra member that the provider silently adds to a conversation.

In November 2018 Ian Levy, technical director of the UK's National Cyber Security Centre, and Crispin Robinson of GCHQ described the ghost on Lawfare: the provider would add a government participant to a chat or call and suppress the notification that clients normally show. In May 2019 an open letter, coordinated by New America's Open Technology Institute, asked GCHQ to abandon the idea. It had 47 signatories: 23 civil-society groups, 7 technology companies and trade associations (among them Apple, Google, Microsoft and WhatsApp) and 17 individual experts. It was sent on 22 May and published on 30 May. Its main points were that a ghost undermines the authentication users rely on, adds new vulnerabilities, and invites abuse.

MLS makes the authentication argument concrete. A ghost is a leaf in the tree, and every member's client holds the tree and hashes it into the GroupContext. Hiding the extra member means the client software must show the user a membership list that differs from the one it actually encrypts to. The objections to the other two proposals are similar: escrowed keys become a single high-value target, as the 2015 report "Keys Under Doormats" argued, and the 2021 report "Bugs in our Pockets" argued that scanning on the device undermines end-to-end encryption and could be repurposed, for example for censorship.

The ghost proposal was not adopted, but the debate continues. Australia's Telecommunications and Other Legislation Amendment (Assistance and Access) Act 2018 lets agencies require technical help from providers. In the European Union, the Commission's proposed regulation against child sexual abuse, COM(2022) 209 of May 2022 and known to its critics as "chat control", raised the question of scanning encrypted messages; at the end of 2026 the institutions had still not agreed on a final text.

<Quiz id="q7" />

## Backups and disappearing messages {#backups}

Forward secrecy deletes keys, and a backup can undo that by copying the plaintext somewhere else. A chat history saved unencrypted in iCloud or Google Drive is readable by the provider and by anyone with legal power over the provider. Apple's Advanced Data Protection (December 2022) is the opt-in fix for iCloud.

WhatsApp added end-to-end encrypted backups in September 2021. Each backup is encrypted under a random key. The user either keeps that key as a 64-digit number or chooses a password, which releases the key stored in a Backup Key Vault built on hardware security modules. The password is checked with OPAQUE, a [password-authenticated protocol](/pake-and-multi-factor-authentication), and the modules lock the key after a limited number of wrong guesses, so the password does not have to resist offline guessing. Signal long allowed only local encrypted backups. In September 2025 it announced optional secure cloud backups, end-to-end encrypted under a 64-character recovery key that only the user holds: free for all text and the last 45 days of media, and 1.99 US dollars a month for up to 100 GB. They reached Android in September 2025 and iOS in November 2025.

**Disappearing messages** delete a message on both devices after a timer. They complement forward secrecy: forward secrecy destroys the keys, the timer destroys the plaintext. They cannot stop the recipient: a screenshot, a photograph of the screen, a copy, a backup made before the timer ran out, or forensic recovery from the phone's storage all survive, and Signal's own documentation says screenshots cannot be prevented. They are best understood as an agreement between people who trust each other to keep less, and they give no cryptographic deniability.

## Post-quantum messaging {#post-quantum}

An adversary can record encrypted traffic today and decrypt it once a large quantum computer exists, an attack called **harvest now, decrypt later**. Messages that must stay secret for decades are already exposed to it, which is why messengers moved first among consumer services.

Signal's **PQXDH** (September 2023) adds a key encapsulation mechanism to X3DH. Bob's prekey bundle gains a post-quantum prekey signed by his identity key: a one-time KEM prekey if one is left, otherwise a last-resort one. Alice encapsulates to it, $(CT, SS) = \mathrm{PQKEM\text{-}ENC}(PQPK_B)$, sends $CT$ with her first message, and mixes the shared secret into the key derivation next to the four X3DH Diffie-Hellman values:

$$
SK = \mathrm{KDF}(DH_1 \| DH_2 \| DH_3 \| DH_4 \| SS)
$$

The result is a hybrid, secure if either the elliptic-curve part or the KEM holds. The specification names CRYSTALS-Kyber-1024, the version of the algorithm from before NIST standardised it as ML-KEM in FIPS 203 (August 2024); the sizes are the same. Bhargavan, Jacomme, Kiefer and Schmidt verified the protocol formally at USENIX Security 2024.

PQXDH protects only the initial agreement. The Double Ratchet's later Diffie-Hellman steps, which give post-compromise healing, are still classical. Apple's **PQ3** for iMessage (February 2024) uses Kyber-1024 for the initial keys and adds a post-quantum ratchet with Kyber-768, rekeying about every 50 messages and at least every 7 days. Signal's **Sparse Post-Quantum Ratchet** (SPQR, October 2025) runs an ML-KEM-768 ratchet beside the Diffie-Hellman ratchet and mixes both into the message keys, a combination Signal calls the Triple Ratchet; revision 4 of the Double Ratchet specification (November 2025) describes it. Signal modelled it in ProVerif and in hax with F\*.

Running a KEM at every turn of the conversation would be expensive. The sizes, from FIPS 203 and RFC 7748, show why:

| Algorithm | Public key | Ciphertext |
|---|---|---|
| X25519 | 32 bytes | 32 bytes (ephemeral key) |
| ML-KEM-768 | 1184 bytes | 1088 bytes |
| ML-KEM-1024 | 1568 bytes | 1568 bytes |

An ML-KEM-768 public key and ciphertext together take 2272 bytes, 71 times the 32 bytes of an X25519 key. Both designs therefore keep X25519 at every turn and run the post-quantum part less often. SPQR also spreads its keys thinly: it erasure-codes the 1184-byte public key into 37 chunks and the 1088-byte ciphertext into 34, so each message carries a chunk of only 32 bytes. On 21 December 2026 Meta announced that WhatsApp had begun rolling out hybrid post-quantum encryption for one-to-one chats. The quantum series covers [ML-KEM's parameters](/ml-kem-fo-transform-and-hybrids#parameters) and [where each protocol stands](/post-quantum-migration-in-practice#protocols).

<Quiz id="q8" />

## A last exercise {#exercise}

A team uses an MLS group of 16 members in a full tree with no blank nodes. (a) How many ciphertexts does an Update Commit by M1 cost, and how many messages would pairwise sessions need? (b) M1 removes M11. How many ciphertexts does M1's Commit cost? (c) M12 then commits an update, and after it M1 commits another update. How many ciphertexts does each cost?

> [!SOLUTION] Show solution
> 1. A full tree of 16 leaves has $\log_2 16 = 4$ levels above the leaves, so an update costs 4 ciphertexts, one per co-path node (M2, M3-M4, M5-M8 and M9-M16). Pairwise sessions need 15.
> 2. Removing M11 blanks M11, M11-M12, M9-M12, M9-M16 and the root M1-M16. M1's path still has four nodes and refills M1-M16. The first three co-path nodes are unchanged; the root's co-path node M9-M16 is blank, and its resolution is M9-M10, M12 (because M11-M12 is blank) and M13-M16. The Commit costs $1 + 1 + 1 + 3 = 6$ ciphertexts.
> 3. M12's direct path is M11-M12, M9-M12, M9-M16 and the root. The co-path child of M11-M12 is the blank leaf M11, which has an empty resolution, so M11-M12 is left off the filtered direct path. The other three nodes send one ciphertext each, to M9-M10, M13-M16 and M1-M8: 3 ciphertexts. M9-M16 is now filled, so M1's next update costs 4 again.
