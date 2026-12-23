---
title: "Lab: Authenticated Memory Encryption and Tamper Detection on a Simulated Memory"
slug: "lab-authenticated-memory-encryption"
date: "2026-12-23"
updated: "2026-12-23"
description: "Build a toy memory encryption engine in Python in four designs, from counter mode alone to a Merkle tree over the versions, attack each one with spoofing, splicing and replay, and count what every defence costs per access."
tags: [hardware-security, memory-encryption, ctr, hmac, merkle-tree, replay-attack, lab]
series: "hardware-security"
series_order: 143
teaches: [hws-lab-mee-designs, hws-attack-matrix-spoof-splice-replay, hws-mee-cost-comparison]
mentions: [hws-merkle-tree-memory, hws-replay-attack-on-memory]
prerequisites: [memory-encryption-for-small-cores]
merged_from: []
---

The chapters before this one described memory encryption engines from the outside: where they sit, which cipher modes they use, and how tags and trees protect integrity. In this lab we build one. A small Python model of an engine sits between a trusted chip and an untrusted DRAM and encrypts each 64-byte line with AES-128 in counter mode. It can be configured as four designs, each adding one protection to the one before. We attack every design from the DRAM side and then count, for one read and one write, how many cipher and hash calls and how many bytes of metadata each protection needs.

Everything is a model. The "DRAM" is a Python dictionary that the attacking code may change at will, and the "chip" is a second dictionary that it never touches. The AES is the pure-Python reference from [AES inside out](/aes-inside-out#reference), the tag is HMAC-SHA256 from Python's standard library, and the only random choices come from a generator seeded with 2026, so a second run prints the same bytes.

**Prerequisites:** [Memory encryption for small cores](/memory-encryption-for-small-cores) and the chapters before it in this part. Counter mode and the effect of a repeated counter block are in [Cipher modes for memory and storage](/cipher-modes-for-memory-and-storage#ctr-reuse), HMAC and short tags in [Hashes, MACs and lightweight AEAD](/hashes-macs-and-lightweight-aead#hmac), and replay and Merkle trees over memory in [Memory integrity and replay protection](/memory-integrity-and-replay-protection).

## The threat model and the four designs {#designs}

The processor die is trusted: the keys, the engine and any on-chip SRAM are out of the attacker's reach. Everything outside the die is not. The attacker can read and write any byte of DRAM at any time, as someone with an interposer on the memory bus can, or someone who removes cooled memory modules and reads them in another machine (see [physical attacks on memory](/physical-attacks-on-memory#threat-model)). A device that uses DMA is a different case. In a design like this one, its requests pass through the memory controller and therefore through the engine, which decrypts for it, so the defence against a malicious device is an IOMMU ([DMA attacks and IOMMUs](/dma-attacks-and-iommus)).

Reading DRAM is the passive attack, and encryption answers it. The lab uses the three active attacks of [memory integrity and replay protection](/memory-integrity-and-replay-protection#attacks), with the names common in the memory-integrity literature:

- **Spoofing** writes forged data into a line, from a single flipped bit to a whole random line.
- **Splicing** copies a valid line, with whatever metadata travels with it, to a different address.
- **Replay** writes an older, once valid copy of a line and its metadata back to the same address.

Each design adds one piece of protection to the one before (Figure 1).

1. `ctr` encrypts each line with AES-128 in counter mode. The counter block is built from the line number and a version that grows by one on every write of the line, and the version is stored in DRAM.
2. `mac_dram` adds a tag: the first 8 bytes of HMAC-SHA256 over the line number, the version and the ciphertext. The version and the tag both live in DRAM.
3. `mac_chip` keeps the version and the tag of every line in on-chip SRAM. Only the ciphertext goes to DRAM.
4. `tree` keeps the version and the tag in DRAM, but protects the array of versions with a Merkle tree whose root, a 32-byte SHA-256 hash, is the only value kept on chip.

![Four columns, one per design, each split into an on-chip box and a DRAM box. ctr keeps only the keys on chip and stores the ciphertext and the version in DRAM. mac_dram keeps the keys on chip and stores the ciphertext, version and tag in DRAM. mac_chip keeps the keys, the version and the tag on chip and stores only the ciphertext in DRAM. tree keeps the keys and the tree root on chip and stores the ciphertext, version, tag and tree nodes in DRAM.](figures/designs.svg)

*Figure 1. What each design keeps on chip and what it leaves in DRAM, where the attacker can read and change it.*

Most of the results later in the chapter follow from the inputs of the tag. The line number is an input, so a line moved to another address fails its check, and the ciphertext is an input, so any change to the data fails too. The version is also an input, but it helps only when the engine gets the expected version from a place the attacker cannot change. That place is what distinguishes the last three designs.

<Quiz id="q1" />

## The engine {#engine}

The engine is one Python class in a file of about 160 lines. Its counter block (Figure 2, top) has four fields: a 16-bit domain value, the 48-bit line number $A$, the 48-bit version $v$ and a 16-bit block index $j$. A 64-byte line is four AES blocks, so the engine encrypts the counter block with $j = 0, 1, 2, 3$ to get 64 bytes of pad and XORs the pad with the line. As in NIST SP 800-38A, counter mode adds 1 to the 128-bit counter block for each further block. With the block index in the low bits, these additions stay inside the $j$ field and never reach the version. Every pair $(A, v)$ therefore gets its own four pad blocks as long as a version is never reused, which is the one rule of counter mode: under one key, no counter block may be used twice.

![Top: the 128-bit counter block drawn as four fields, a 16-bit domain value, the 48-bit line address A, the 48-bit version v and a 16-bit block index j; pad block j is AES of this block for j = 0 to 3. Bottom: a faulty layout with no j field and the version in the low 64 bits. Two rows of boxes show the low 64 bits used by the four pad blocks: 1, 2, 3, 4 for version 1 and 2, 3, 4, 5 for version 2, with the shared values 2, 3 and 4 shaded.](figures/counter-block.svg)

*Figure 2. The engine's counter block (top) and the faulty layout of a later section (bottom).*

The read path holds the engine's main rules:

```python title="mee.py" id="mee-read"
def ctr_block(addr, ver):                # dom(16) | addr(48) | ver(48) | block(16)
    return (DOM.to_bytes(2, "big") + addr.to_bytes(6, "big")
            + ver.to_bytes(6, "big") + bytes(2))


class Engine:
    def read(self, a):
        ct = self.dram["ct"][a]
        v = self._version(a)                     # tree: checked against the root
        if self.mode != "ctr":
            if self.mode == "mac_chip":
                t = self.chip["tag"][a]
            else:
                t = self._get("tag", a, TAG)
            if not hmac.compare_digest(self._tag(a, v, ct), t):
                raise Fault("tag")
        return xor(ct, self._ks(a, v))           # plaintext only after the checks
```

`_version` returns the version of line `a`. In `mac_chip` it comes from on-chip SRAM; in the other designs it comes from DRAM, and in `tree` it is first checked against the root. `_get` reads one metadata field from DRAM and counts its bytes. The tag check uses `hmac.compare_digest`, which takes the same time wherever the first difference lies. A plain `==` on byte strings can stop at the first difference, and an attacker who can time the check then learns how many leading tag bytes were right. Only when every check has passed does the engine XOR the ciphertext with the pad and return the plaintext.

The write path and the version lookup:

```python title="mee.py" id="mee-write"
    def write(self, a, pt):
        v = self._version(a) + 1                 # tree: the old version is checked first
        ct = xor(pt, self._ks(a, v))
        self.dram["ct"][a] = ct
        if self.mode == "mac_chip":
            self.chip["ver"][a], self.chip["tag"][a] = v, self._tag(a, v, ct)
            return
        self._put("ver", a, v, VER)
        if self.mode != "ctr":
            self._put("tag", a, self._tag(a, v, ct), TAG)
        if self.mode == "tree":                  # new path and root
            root = self._path_root(a, self._leaf(a, v), update=True)
            self.chip["root"] = root

    def _version(self, a):
        if self.mode == "mac_chip":
            return self.chip["ver"][a]
        v = self._get("ver", a, VER)
        if self.mode == "tree":
            if self._path_root(a, self._leaf(a, v)) != self.chip["root"]:
                raise Fault("tree")
        return v
```

The new version is the old version plus 1, and in `tree` the old version is checked against the root before it is incremented. Without that check, an attacker could roll the version in DRAM back and make the engine encrypt new data under a counter block it has already used; the section on [replay and pad reuse](#replay-pad-reuse) shows this happening in the two designs that cannot check the version. After the write, `_path_root` recomputes the path from the new leaf to the root, writes the changed nodes to DRAM and keeps the new root on chip.

The tree check works as Figure 3 shows. Leaf $i$ is the SHA-256 hash of a byte 0x00 followed by the line number and the version of line $i$. An inner node is the hash of a byte 0x01 followed by its $k$ children, where $k$ is the tree's arity. The different first bytes are domain separation, taken from the Merkle tree hash of RFC 6962, the standard behind the public logs of TLS certificates: no leaf input can be mistaken for an inner-node input. The nodes are unkeyed hashes, so they must be collision resistant, which is why they are full SHA-256 values and not the short entries of a [tree of keyed MACs](/memory-integrity-and-replay-protection#merkle). To check one version, the engine needs only the siblings on the path from the leaf to the root, $k - 1$ of them per level.

![A binary tree over four versions. Each version feeds a leaf; leaves 0 and 1 feed node h0, leaves 2 and 3 feed node h1, and h0 and h1 feed the root, which sits above a dashed line marked on chip. Everything below the line is in DRAM. For a read of line 2, version 2 is highlighted, leaf 3 and node h0 are shaded orange as fetched siblings, and leaf 2 and node h1 are shaded blue as recomputed nodes.](figures/tree-read.svg)

*Figure 3. Checking version 2 in a tree of arity 2 over four lines. Only the root is on chip.*

<details><summary>Full program</summary>

```python title="mee.py" id="mee-full"
"""A toy authenticated memory-encryption engine.

DRAM is a dict the attacker may read and change at will; CHIP is a dict the
attacker cannot touch. Four designs:
  ctr       AES-128 in counter mode only; the version lives in DRAM
  mac_dram  counter mode + 8-byte tag over (address, version, ciphertext);
            version and tag live in DRAM
  mac_chip  counter mode + tag; version and tag live in on-chip SRAM
  tree      counter mode + tag in DRAM; the versions live in DRAM under a
            Merkle tree whose root is the only on-chip value
The engine counts AES blocks, HMAC calls, hash calls and the metadata bytes
each access reads from and writes to DRAM (the 64 data bytes are not counted).
"""
import hashlib
import hmac
from aes_ref import encrypt

LINE, TAG, VER, NODE = 64, 8, 8, 32      # bytes: line, tag, version slot, tree node
DOM = 1                                  # 16-bit domain value


class Fault(Exception):
    pass


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def keystream(kenc, cb, nbytes=LINE):    # counter mode: add 1 per 16-byte block
    c = int.from_bytes(cb, "big")
    return b"".join(encrypt(((c + j) % 2**128).to_bytes(16, "big"), kenc)
                    for j in range(nbytes // 16))


def ctr_block(addr, ver):                # dom(16) | addr(48) | ver(48) | block(16)
    return (DOM.to_bytes(2, "big") + addr.to_bytes(6, "big")
            + ver.to_bytes(6, "big") + bytes(2))


class Engine:
    def read(self, a):
        ct = self.dram["ct"][a]
        v = self._version(a)                     # tree: checked against the root
        if self.mode != "ctr":
            if self.mode == "mac_chip":
                t = self.chip["tag"][a]
            else:
                t = self._get("tag", a, TAG)
            if not hmac.compare_digest(self._tag(a, v, ct), t):
                raise Fault("tag")
        return xor(ct, self._ks(a, v))           # plaintext only after the checks

    def write(self, a, pt):
        v = self._version(a) + 1                 # tree: the old version is checked first
        ct = xor(pt, self._ks(a, v))
        self.dram["ct"][a] = ct
        if self.mode == "mac_chip":
            self.chip["ver"][a], self.chip["tag"][a] = v, self._tag(a, v, ct)
            return
        self._put("ver", a, v, VER)
        if self.mode != "ctr":
            self._put("tag", a, self._tag(a, v, ct), TAG)
        if self.mode == "tree":                  # new path and root
            root = self._path_root(a, self._leaf(a, v), update=True)
            self.chip["root"] = root

    def _version(self, a):
        if self.mode == "mac_chip":
            return self.chip["ver"][a]
        v = self._get("ver", a, VER)
        if self.mode == "tree":
            if self._path_root(a, self._leaf(a, v)) != self.chip["root"]:
                raise Fault("tree")
        return v

    # ---------- set-up: power-on state is version 0 and a zero ciphertext in every line
    def __init__(self, n, mode, kenc, kmac, arity=2):
        self.n, self.mode, self.kenc, self.kmac, self.k = n, mode, kenc, kmac, arity
        self.st = {}
        self.dram, self.chip = {"ct": [bytes(LINE)] * n}, {}
        home = self.chip if mode == "mac_chip" else self.dram
        home["ver"] = [0] * n
        if mode != "ctr":
            home["tag"] = [self._tag(a, 0, bytes(LINE)) for a in range(n)]
        if mode == "tree":
            self._build_tree()
        self.st = {}                             # count accesses from here on

    # ---------- counters and DRAM metadata traffic
    def _c(self, key, v=1):
        self.st[key] = self.st.get(key, 0) + v

    def _get(self, field, a, nbytes):
        self._c("md_rd", nbytes)
        return self.dram[field][a]

    def _put(self, field, a, val, nbytes):
        self._c("md_wr", nbytes)
        self.dram[field][a] = val

    # ---------- cryptography
    def _ks(self, a, v):
        self._c("aes", LINE // 16)
        return keystream(self.kenc, ctr_block(a, v))

    def _tag(self, a, v, ct):                    # HMAC-SHA256 of A | v | ct, first 8 bytes
        self._c("hmac")
        msg = a.to_bytes(8, "big") + v.to_bytes(8, "big") + ct
        return hmac.new(self.kmac, msg, hashlib.sha256).digest()[:TAG]

    def _h(self, prefix, data):                  # SHA-256 with a one-byte domain prefix
        self._c("hash")
        return hashlib.sha256(prefix + data).digest()

    # ---------- Merkle tree over the version array (levels 0..d-1 in DRAM, root on chip)
    def _leaf(self, a, v):
        return self._h(b"\x00", a.to_bytes(8, "big") + v.to_bytes(8, "big"))

    def _build_tree(self):
        size = 1
        while size < self.n:
            size *= self.k
        assert size == self.n, "the tree model needs n to be a power of the arity"
        level, levels = [self._leaf(a, 0) for a in range(self.n)], []
        while len(level) > 1:
            levels.append(level)
            level = [self._h(b"\x01", b"".join(level[i:i + self.k]))
                     for i in range(0, len(level), self.k)]
        self.dram["tree"], self.chip["root"] = levels, level[0]

    def _path_root(self, a, leaf, update=False):
        """Recompute the root from a leaf and its siblings fetched from DRAM."""
        node, i = leaf, a
        for lvl in range(len(self.dram["tree"])):
            nodes, base = self.dram["tree"][lvl], i - i % self.k
            kids = []
            for j in range(base, base + self.k):
                if j == i:
                    kids.append(node)
                else:
                    self._c("md_rd", NODE)
                    kids.append(nodes[j])
            if update:
                self._c("md_wr", NODE)
                nodes[i] = node
            node, i = self._h(b"\x01", b"".join(kids)), i // self.k
        return node

    # ---------- storage
    def depth(self):
        return len(self.dram.get("tree", []))

    def chip_bytes(self):                        # trusted bytes besides the two keys
        if self.mode == "mac_chip":
            return self.n * (VER + TAG)
        return NODE if self.mode == "tree" else 0

    def dram_md_bytes(self):
        if self.mode == "mac_chip":
            return 0
        b = self.n * VER + (0 if self.mode == "ctr" else self.n * TAG)
        return b + NODE * sum(len(lv) for lv in self.dram.get("tree", []))
```

</details>

## A worked example with real bytes {#worked-example}

Before the engine is trusted, its cipher must be. The first lines of the next program encrypt the first two blocks of the AES-128 counter-mode example in NIST SP 800-38A and compare them with the published ciphertext. The rest of the program uses the `mac_chip` design. It writes the line "balance=00000100" to line 3 (the 16 characters repeated four times to fill 64 bytes), then writes "balance=00000999" to the same line, and prints the first 16 bytes of the pad, the plaintext and the ciphertext after each write, with the tag.

<details><summary>Full program</summary>

```python title="worked.py"
"""Check counter mode against SP 800-38A F.5.1, then write two values to line 3."""
from mee import Engine, ctr_block, keystream, xor

key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
icb = bytes.fromhex("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff")
pt = bytes.fromhex("6bc1bee22e409f96e93d7e117393172a"
                   "ae2d8a571e03ac9c9eb76fac45af8e51")
ct = xor(pt, keystream(key, icb, 32))
ok = ct.hex() == ("874d6191b620e3261bef6864990db6ce"
                  "9806f66b7970fdff8617187bb9fffdff")
print("F.5.1 block 1:", ct[:16].hex())
print("F.5.1 block 2:", ct[16:].hex(), "PASS" if ok else "FAIL")

KENC, KMAC = bytes(range(16)), bytes(range(16, 48))      # lab keys, fixed
V1, V2 = b"balance=00000100" * 4, b"balance=00000999" * 4
m = Engine(64, "mac_chip", KENC, KMAC)
for value in (V1, V2):
    m.write(3, value)
    v = m.chip["ver"][3]
    print(f"v={v} ctrblk={ctr_block(3, v).hex()}")
    print(f"  ks ={keystream(KENC, ctr_block(3, v), 16).hex()}")
    print(f"  pt ={value[:16].hex()}")
    print(f"  ct ={m.dram['ct'][3][:16].hex()}")
    print(f"  tag={m.chip['tag'][3].hex()}")
```

</details>

```text id="worked-out"
F.5.1 block 1: 874d6191b620e3261bef6864990db6ce
F.5.1 block 2: 9806f66b7970fdff8617187bb9fffdff PASS
v=1 ctrblk=00010000000000030000000000010000
  ks =5a894ca653acaa08d33a536cdc80e371
  pt =62616c616e63653d3030303030313030
  ct =38e820c73dcfcf35e30a635cecb1d341
  tag=620b561aa1ecc917
v=2 ctrblk=00010000000000030000000000020000
  ks =198922019bf9b5a3f9f8cbf530348712
  pt =62616c616e63653d3030303030393939
  ct =7be84e60f59ad09ec9c8fbc5000dbe2b
  tag=bf497331321d39af
```

Both reference blocks match. The second block also shows the increment at work: the example's initial counter block ends in `feff`, and the second counter block ends in `ff00`, with the carry.

Read the first counter block of line 3 field by field: `0001` is the domain value, `000000000003` the line number, `000000000001` the version and the final `0000` the block index. One byte can be checked by hand. The plaintext starts with the letter b, which is 0x62, the pad starts with 0x5a, and $\mathtt{0x62} \oplus \mathtt{0x5a} = \mathtt{0x38}$, the first ciphertext byte.

The second write changes only the last three characters of each 16-character block, yet 15 of the 16 ciphertext bytes shown are different. The version changed from 1 to 2, so the counter block and the whole pad changed with it. Byte 1 is equal in both ciphertexts by chance: the pad byte happens to be 0x89 in both versions, and the plaintext byte, the letter a, did not change. Someone watching DRAM sees that line 3 was written, but cannot tell which bytes changed or whether the line now holds the value it held before. The tag changes completely as well.

<Quiz id="q2" />

## A counter-layout bug made visible {#layout-bug}

Suppose a designer gives the version the low 64 bits of the counter block and leaves out the block index (Figure 2, bottom). Counter mode still adds $j$ for pad blocks $j = 1, 2, 3$, and those additions now land in the version. Pad block $j$ of version $v$ is then the same as pad block 0 of version $v + j$, so two consecutive writes of one line share three pad blocks.

```python title="layout_bug.py"
"""Version in the low 64 bits and no block field: two writes share pad blocks."""
from mee import ctr_block, keystream, xor

KENC = bytes(range(16))
V1, V2 = b"balance=00000100" * 4, b"balance=00000999" * 4


def bad_block(addr, ver):                 # dom(16) | addr(48) | ver(64)
    return (1).to_bytes(2, "big") + addr.to_bytes(6, "big") + ver.to_bytes(8, "big")


def blocks(pad):                          # the four 16-byte pad blocks of a line
    return {pad[i:i + 16] for i in range(0, 64, 16)}


ka, kb = keystream(KENC, bad_block(3, 1)), keystream(KENC, bad_block(3, 2))
print("bad layout, pad blocks shared by v=1 and v=2:", len(blocks(ka) & blocks(kb)))
print("block 1 of v=1 == block 0 of v=2:", ka[16:32] == kb[0:16])
c1, c2 = xor(V1, ka), xor(V2, kb)
print("C1[16:32] ^ C2[0:16] =", xor(c1[16:32], c2[0:16]).hex())
print("P1[16:32] ^ P2[0:16] =", xor(V1[16:32], V2[0:16]).hex())
g1, g2 = keystream(KENC, ctr_block(3, 1)), keystream(KENC, ctr_block(3, 2))
print("good layout, pad blocks shared:", len(blocks(g1) & blocks(g2)))
```

```text id="layout-out"
bad layout, pad blocks shared by v=1 and v=2: 3
block 1 of v=1 == block 0 of v=2: True
C1[16:32] ^ C2[0:16] = 00000000000000000000000000080909
P1[16:32] ^ P2[0:16] = 00000000000000000000000000080909
good layout, pad blocks shared: 0
```

XORing block 1 of the first ciphertext with block 0 of the second cancels the shared pad and leaves the XOR of the two plaintext blocks. The nonzero bytes are $\mathtt{0x31} \oplus \mathtt{0x39} = \mathtt{0x08}$ (the digits 1 and 9) and $\mathtt{0x30} \oplus \mathtt{0x39} = \mathtt{0x09}$, twice. Anyone who knows or guesses one balance learns the other. This is the leak that SP 800-38A warns of when a counter block repeats, and with the correct layout no pad block is shared.

The bug is easy to miss, because every line still decrypts correctly and every single-version test passes. It shows up only in a test that compares the pad blocks of two versions of one line, or in a review of the counter-block layout against the way counter mode increments.

<Quiz id="q3" />

## The attack matrix {#attack-matrix}

The attack harness builds a fresh engine of 64 lines for every pair of design and attack. It writes random bytes to line 5, writes the first balance (V1) to line 3, lets the attacker copy all of DRAM, writes the second balance (V2) to line 3, applies one attack and reads line 3. A correct engine returns V2 or raises a fault.

```python title="attacks.py" id="attack-fn"
def attack(mode, kind):
    e = Engine(64, mode, KENC, KMAC)
    e.write(5, bytes(rng.randrange(256) for _ in range(LINE)))
    e.write(3, V1)
    old = copy.deepcopy(e.dram)              # the attacker records all of DRAM
    e.write(3, V2)                           # a correct read now returns V2
    d = e.dram
    if kind == "flip":                       # toggle bit 0 of ciphertext byte 0
        d["ct"][3] = bytes([d["ct"][3][0] ^ 1]) + d["ct"][3][1:]
    elif kind == "spoof":                    # 64 random bytes
        d["ct"][3] = bytes(rng.randrange(256) for _ in range(LINE))
    elif kind == "splice":                   # line 5 moved to line 3, with its
        for f in ("ct", "tag", "ver"):       # tag and version if they are in DRAM
            if f in d:
                d[f][3] = d[f][5]
    elif kind == "replay":                   # every DRAM byte rolled back
        e.dram = old
    try:
        got = e.read(3)
    except Fault as f:
        return f"DETECTED({f})"
    if got == V2:
        return "ok"
    edit = got[:8].decode() if got[1:] == V2[1:] else "garbage"
    return "ACCEPTED(old V1)" if got == V1 else f"ACCEPTED({edit})"
```

<details><summary>Full program</summary>

```python title="attacks.py"
"""Attack matrix: four designs, five attacks on line 3 (random seed 2026)."""
import copy
import random
from mee import Engine, Fault, LINE

KENC, KMAC = bytes(range(16)), bytes(range(16, 48))      # lab keys, fixed
V1, V2 = b"balance=00000100" * 4, b"balance=00000999" * 4
MODES = ("ctr", "mac_dram", "mac_chip", "tree")
KINDS = ("none", "flip", "spoof", "splice", "replay")
rng = random.Random(2026)


def attack(mode, kind):
    e = Engine(64, mode, KENC, KMAC)
    e.write(5, bytes(rng.randrange(256) for _ in range(LINE)))
    e.write(3, V1)
    old = copy.deepcopy(e.dram)              # the attacker records all of DRAM
    e.write(3, V2)                           # a correct read now returns V2
    d = e.dram
    if kind == "flip":                       # toggle bit 0 of ciphertext byte 0
        d["ct"][3] = bytes([d["ct"][3][0] ^ 1]) + d["ct"][3][1:]
    elif kind == "spoof":                    # 64 random bytes
        d["ct"][3] = bytes(rng.randrange(256) for _ in range(LINE))
    elif kind == "splice":                   # line 5 moved to line 3, with its
        for f in ("ct", "tag", "ver"):       # tag and version if they are in DRAM
            if f in d:
                d[f][3] = d[f][5]
    elif kind == "replay":                   # every DRAM byte rolled back
        e.dram = old
    try:
        got = e.read(3)
    except Fault as f:
        return f"DETECTED({f})"
    if got == V2:
        return "ok"
    edit = got[:8].decode() if got[1:] == V2[1:] else "garbage"
    return "ACCEPTED(old V1)" if got == V1 else f"ACCEPTED({edit})"


def matrix():
    return [[attack(m, kind) for m in MODES] for kind in KINDS]


if __name__ == "__main__":
    print(f"{'attack':7}" + "".join(f"{m:>18}" for m in MODES))
    for kind, row in zip(KINDS, matrix()):
        print(f"{kind:7}" + "".join(f"{r:>18}" for r in row))
```

</details>

```text id="attacks-out"
attack                ctr          mac_dram          mac_chip              tree
none                   ok                ok                ok                ok
flip   ACCEPTED(calance=)     DETECTED(tag)     DETECTED(tag)     DETECTED(tag)
spoof   ACCEPTED(garbage)     DETECTED(tag)     DETECTED(tag)     DETECTED(tag)
splice  ACCEPTED(garbage)     DETECTED(tag)     DETECTED(tag)    DETECTED(tree)
replay   ACCEPTED(old V1)  ACCEPTED(old V1)     DETECTED(tag)    DETECTED(tree)
```

![A five-by-four grid of cells. Rows are the attacks none, flip, spoof, splice and replay; columns are the designs ctr, mac_dram, mac_chip and tree. Grey cells say ok, green cells say DETECTED with the check that fired, red cells say ACCEPTED with what the engine returned. ctr is red for every attack. mac_dram is green for flip, spoof and splice and red for replay. mac_chip is green for all four attacks. tree is green for all four, detected by the tag for flip and spoof and by the tree for splice and replay.](figures/attack-matrix.svg)

*Figure 4. The attack matrix drawn from the same run.*

The rows read as follows.

- **Flip.** In `ctr` the read returns "calance=00000999". Flipping bit 0 of ciphertext byte 0 flipped bit 0 of plaintext byte 0 and turned b (0x62) into c (0x63), because the plaintext is the ciphertext XOR the pad. Counter mode is malleable: an attacker who knows or guesses the plaintext can make exactly the change they want. Every design with a tag catches the flip.
- **Spoof.** Random bytes decrypt to random bytes in `ctr`, and the tag catches them in the other designs. A random line passes an 8-byte tag with probability $2^{-64}$ per try.
- **Splice.** Line 5's ciphertext, tag and version are moved to line 3 wherever they live in DRAM. In `mac_dram` the tag was computed for address 5, and the engine checks it with address 3, so it fails. In `mac_chip` only the ciphertext moves, and the on-chip tag of line 3 does not match it. In `tree`, line 5's version is 1 and line 3's is 2; the leaf for address 3 with version 1 does not lead to the root, so the tree walk fails before the tag is checked.
- **Replay.** This row teaches the most. `mac_dram` returns the old balance without complaint: the ciphertext, tag and version were once valid together, and the tag over (3, 1, old ciphertext) is correct. `mac_chip` rejects the replay because the on-chip version is 2 and the on-chip tag belongs to the newer ciphertext. `tree` rejects it because the restored tree hashes to the old root while the chip holds the new one.

A tag therefore stops spoofing and splicing by itself, and it stops replay only when the version it covers comes from somewhere trusted: from on-chip SRAM, or from DRAM under a root kept on chip. Rogers, Chhabra, Prvulovic and Solihin built the tree design in this form (MICRO 2007) and called it a [Bonsai Merkle tree](/memory-integrity-and-replay-protection#bonsai). Each data line carries a MAC over its data, address and counter, and the tree covers only the counters, which are far smaller than the data. Gueron's 2016 description of the [memory encryption engine of Intel SGX](/counter-trees-and-sgx-mee#sgx-mee) has the same parts: counter-mode encryption with a version per line, a 56-bit MAC per line, and a tree over the versions whose top level stays inside the processor.

<Quiz id="q4" />

## Replay and pad reuse {#replay-pad-reuse}

A replay against `mac_dram` does more than return a stale balance. After the rollback, DRAM says that line 3 has version 1. The next write reads that version, adds 1, and encrypts the new data under version 2, whose counter block already encrypted V2. The next program keeps the attacker's copy of the V2 ciphertext (C2), rolls DRAM back, lets the program write a third balance V3, "balance=00000050", and compares the new ciphertext C3 with C2.

<details><summary>Full program</summary>

```python title="replay_reuse.py"
"""After a replay, the next write reuses a pad unless the old version is checked."""
import copy
from mee import Engine, Fault, xor

KENC, KMAC = bytes(range(16)), bytes(range(16, 48))      # lab keys, fixed
V1, V2, V3 = (b"balance=00000100" * 4, b"balance=00000999" * 4,
              b"balance=00000050" * 4)
print(f"{'plain':9} P2 ^ P3 = {xor(V2, V3)[:16].hex()}")
for mode in ("ctr", "mac_dram", "mac_chip", "tree"):
    e = Engine(64, mode, KENC, KMAC)
    e.write(3, V1)
    old = copy.deepcopy(e.dram)             # the attacker records DRAM
    e.write(3, V2)
    c2 = e.dram["ct"][3]                    # ... and keeps the V2 ciphertext
    e.dram = old                            # replay: DRAM rolled back to V1
    try:
        e.write(3, V3)                      # the program stores a new balance
    except Fault as f:
        print(f"{mode:9} write refused: Fault({f})")
        continue
    c3 = e.dram["ct"][3]
    same = "same pad as V2" if xor(c2, c3) == xor(V2, V3) else "fresh pad"
    print(f"{mode:9} C2 ^ C3 = {xor(c2, c3)[:16].hex()}  {same}")
```

</details>

```text id="replay-out"
plain     P2 ^ P3 = 00000000000000000000000000090c09
ctr       C2 ^ C3 = 00000000000000000000000000090c09  same pad as V2
mac_dram  C2 ^ C3 = 00000000000000000000000000090c09  same pad as V2
mac_chip  C2 ^ C3 = 399e64c0eb2ede24b0cc7e43e97091d8  fresh pad
tree      write refused: Fault(tree)
```

In `ctr` and `mac_dram`, C2 XOR C3 equals P2 XOR P3. The pad cancelled, and the attacker holds the XOR of two balances, with the bytes 0x09, 0x0c and 0x09 from the digit pairs 9 and 0, 9 and 5, and 9 and 0. Checking the old tag before each write would not save `mac_dram`, because the replayed ciphertext, tag and version are genuine and pass the check. `mac_chip` keeps the version on chip, so the write uses version 3 and a fresh pad. `tree` checks the old version against the root before it increments it, and refuses the write with a fault before any data is encrypted.

Real engines treat such a fault more severely than the model's exception. Gueron describes the policy of the [SGX engine](/counter-trees-and-sgx-mee#sgx-mee) as drop-and-lock: on a tag mismatch it drops the access and locks the memory controller, and the machine must be reset, which also gives it new keys. An attacker therefore gets one guess per boot.

<Quiz id="q5" />

## What each design costs {#cost}

The next program counts one write and one read of line 1234 in a memory of 4096 lines, 256 KiB of data. Every design spends 4 AES block encryptions per access, one per 16 bytes of the line, and every design with a tag one HMAC call. The table below shows what differs: the SHA-256 calls of the tree, and the metadata bytes each access reads from DRAM and writes to it. The 64 data bytes of the access are not counted.

| Design | Access | Hashes | Read (B) | Written (B) |
|---|---|---:|---:|---:|
| `ctr` | write | 0 | 8 | 8 |
| `ctr` | read | 0 | 8 | 0 |
| `mac_dram` | write | 0 | 8 | 16 |
| `mac_dram` | read | 0 | 16 | 0 |
| `mac_chip` | write or read | 0 | 0 | 0 |
| `tree`, $k = 2$ | write | 26 | 776 | 400 |
| `tree`, $k = 2$ | read | 13 | 400 | 0 |
| `tree`, $k = 8$ | write | 10 | 1800 | 144 |
| `tree`, $k = 8$ | read | 5 | 912 | 0 |

The storage the designs need is the other half of the cost, in trusted bytes on chip and metadata bytes in DRAM:

| Design | On chip (B) | In DRAM (B) |
|---|---:|---:|
| `ctr` | 0 | 32768 |
| `mac_dram` | 0 | 65536 |
| `mac_chip` | 65536 | 0 |
| `tree`, $k = 2$ | 32 | 327616 |
| `tree`, $k = 8$ | 32 | 215296 |

**Checking the read of the tree with arity 8.** Since $4096 = 8^4$, a leaf sits 4 levels below the root. The read fetches the 8-byte version, the 7 siblings of 32 bytes on each of the 4 levels, and the 8-byte tag:

$$
8 + 4 \cdot 7 \cdot 32 + 8 = 912 \text{ bytes}.
$$

It hashes one leaf and 4 inner nodes, 5 SHA-256 calls. The write first checks the old version in the same way (8 bytes of version and 896 bytes of siblings, 5 hashes). It then fetches the same 896 sibling bytes again to rebuild the path with the new leaf (5 more hashes), so it reads $8 + 2 \cdot 896 = 1800$ bytes and makes 10 hash calls. Fetching the siblings a second time is safe only in this model, where nothing can change DRAM between the check and the update. In hardware an attacker could swap a sibling in between and have it built into the new root, so a real engine keeps the siblings it has just verified on chip and reuses them; Exercise 4 counts that version. It writes the version, the tag and the 4 nodes of the new path, $8 + 8 + 4 \cdot 32 = 144$ bytes.

Four things stand out. Confidentiality costs the same 4 AES blocks in every design, so the whole price of integrity is metadata. `mac_chip` moves no metadata at all, but it needs 16 bytes of trusted SRAM per line (an 8-byte version and an 8-byte tag), 64 KiB of SRAM for 256 KiB of data, a quarter of the data size. `tree` needs only 32 trusted bytes and pays with hundreds of metadata bytes and several hash calls on every access. And in this model the tree's metadata in DRAM, 327616 bytes at arity 2, is larger than the 262144 bytes of data it protects, because the model stores every leaf hash; the [limits of the model](#model-limits) come back to this.

<details><summary>Full program</summary>

```python title="costs.py"
"""Cost of one write and one read of line 1234 in a 4096-line (256 KiB) memory."""
from mee import Engine

KENC, KMAC = bytes(range(16)), bytes(range(16, 48))      # lab keys, fixed
LINE1 = b"balance=00000100" * 4
COLS = ("aes", "hmac", "hash", "md_rd", "md_wr")
print(f"{'design':12}{'op':>6}" + "".join(f"{c:>7}" for c in COLS) + f"{'chip_B':>8}{'dram_md_B':>10}")
for mode, k in (("ctr", 2), ("mac_dram", 2), ("mac_chip", 2),
                ("tree", 2), ("tree", 4), ("tree", 8), ("tree", 16), ("tree", 64)):
    e = Engine(4096, mode, KENC, KMAC, arity=k)
    name = mode if mode != "tree" else f"tree k={k}"
    for op in ("write", "read"):
        e.st = {}
        e.write(1234, LINE1) if op == "write" else e.read(1234)
        print(f"{name:12}{op:>6}" + "".join(f"{e.st.get(c, 0):7d}" for c in COLS)
              + f"{e.chip_bytes():8d}{e.dram_md_bytes():10d}")
```

```text id="costs-out"
design          op    aes   hmac   hash  md_rd  md_wr  chip_B dram_md_B
ctr          write      4      0      0      8      8       0     32768
ctr           read      4      0      0      8      0       0     32768
mac_dram     write      4      1      0      8     16       0     65536
mac_dram      read      4      1      0     16      0       0     65536
mac_chip     write      4      1      0      0      0   65536         0
mac_chip      read      4      1      0      0      0   65536         0
tree k=2     write      4      1     26    776    400      32    327616
tree k=2      read      4      1     13    400      0      32    327616
tree k=4     write      4      1     14   1160    208      32    240256
tree k=4      read      4      1      7    592      0      32    240256
tree k=8     write      4      1     10   1800    144      32    215296
tree k=8      read      4      1      5    912      0      32    215296
tree k=16    write      4      1      8   2888    112      32    205312
tree k=16     read      4      1      4   1456      0      32    205312
tree k=64    write      4      1      6   8072     80      32    198656
tree k=64     read      4      1      3   4048      0      32    198656
```

</details>

<Quiz id="q6" />

## Scaling with arity and memory size {#scaling}

For $n$ lines and arity $k$ the tree has depth $d = \log_k n$, and a read costs

$$
\begin{aligned}
\text{bytes} &= 8 + 32\,d\,(k - 1) + 8,\\
\text{hashes} &= d + 1.
\end{aligned}
$$

A larger arity makes the tree shallower, so a read hashes fewer nodes, but each level then needs $k - 1$ siblings. Figure 5 shows the trade at 4096 lines, where each arity in the figure gives whole levels.

![Two horizontal bar charts for a tree over 4096 versions. Top, metadata bytes read per read: 400 at arity 2, 592 at arity 4, 912 at arity 8, 1456 at arity 16 and 4048 at arity 64. Bottom, SHA-256 calls per read: 13, 7, 5, 4 and 3 for the same arities.](figures/arity.svg)

*Figure 5. Read cost of the tree against its arity, for 4096 lines. Bytes grow and hash calls fall as the arity grows.*

The second program grows the memory. For each size it prints the trusted bytes of `mac_chip` (column three) and the metadata bytes of one read in a tree of arity 2, 4 and 16 (the last three columns):

| Lines | Data | On chip (B) | $k = 2$ | $k = 4$ | $k = 16$ |
|---:|---:|---:|---:|---:|---:|
| 256 | 16 KiB | 4096 | 272 | 400 | 976 |
| 4096 | 256 KiB | 65536 | 400 | 592 | 1456 |
| 65536 | 4 MiB | 1048576 | 528 | 784 | 1936 |

<details><summary>Full program</summary>

```python title="scaling.py"
"""Trusted bytes of mac_chip and per-read tree traffic as the memory grows."""
from mee import Engine

KENC, KMAC = bytes(range(16)), bytes(range(16, 48))      # lab keys, fixed
ARITIES = (2, 4, 16)
print(f"{'lines':>6}{'data_KiB':>9}{'chip_B':>9}" + "".join(f"{'k=%d d/rd_B' % k:>13}" for k in ARITIES))
for n in (256, 4096, 65536):
    row = f"{n:6d}{n * 64 // 1024:9d}{Engine(n, 'mac_chip', KENC, KMAC).chip_bytes():9d}"
    for k in ARITIES:
        e = Engine(n, "tree", KENC, KMAC, arity=k)
        e.read(n // 3)                           # power-on lines are valid
        row += f"{'%d/%d' % (e.depth(), e.st['md_rd']):>13}"
    print(row)
```

```text id="scaling-out"
 lines data_KiB   chip_B   k=2 d/rd_B   k=4 d/rd_B  k=16 d/rd_B
   256       16     4096        8/272        4/400        2/976
  4096      256    65536       12/400        6/592       3/1456
 65536     4096  1048576       16/528        8/784       4/1936
```

</details>

The trusted SRAM of `mac_chip` grows by a factor of 16 whenever the memory does. The tree's read traffic grows only with its depth: each 16-fold step adds 4 binary levels, $4 \cdot 32 = 128$ bytes at arity 2 (272, 400, 528), or one level of $15 \cdot 32 = 480$ bytes at arity 16. Carried on to 1 GiB, which is $2^{24}$ lines, `mac_chip` would need 256 MiB of on-chip SRAM, while a tree of arity 8 has depth 8 and reads $8 + 8 \cdot 7 \cdot 32 + 8 = 1808$ metadata bytes with 9 hash calls per read. On-chip versions suit a small protected region; large memories need a tree.

Real engines also avoid walking to the root on every access. Gassend, Suh, Clarke, van Dijk and Devadas showed (HPCA 2003) that [tree nodes can be cached](/memory-integrity-and-replay-protection#tree-caching) on chip: a node in an on-chip cache is trusted, so the walk stops at the first cached node. With the upper levels cached, a read walks only the lower levels that miss in the cache.

> [!DEEPER] Going deeper
>
> The model fetches each sibling as a separate 32-byte read. DRAM moves whole 64-byte lines, so a real engine stores the $k$ children of a node next to each other and reads them together. Counted in 64-byte lines, one level of the model's tree costs $k \cdot 32 / 64 = k/2$ lines for $k \ge 2$, and a read at 4096 lines touches 12, 12, 16, 24 and 64 lines of tree nodes at arities 2, 4, 8, 16 and 64. In bytes arity 2 looked cheapest; in lines arities 2 and 4 tie. Counter trees go further and store eight counters and a MAC in one 64-byte line, so that arity 8 costs a single line per level; the [counter-tree chapter](/counter-trees-and-sgx-mee#sgx-mee) works through that layout.

<Quiz id="q7" />

## Exercises {#exercises}

**Exercise 1.** Change the replay so that it restores only the ciphertext and the tag of line 3, and leaves the version in DRAM at 2. Predict the result in each of the four designs before reading the solution.

> [!SOLUTION] Show solution
>
> 1. `ctr` has no tag. It decrypts the old ciphertext with the pad of version 2 and returns $V_1 \oplus \text{pad}_1 \oplus \text{pad}_2$, which is garbage, without noticing.
> 2. `mac_dram` computes the tag over (3, 2, old ciphertext). The restored tag was computed over (3, 1, old ciphertext), so the check fails: detected by the tag.
> 3. `mac_chip` holds the version and the tag on chip, so this attack is the same as the full replay: detected by the tag.
> 4. `tree` finds version 2 consistent with the root, then fails the tag check for the same reason as `mac_dram`.
>
> Running the changed harness gives ACCEPTED(garbage) for `ctr` and DETECTED(tag) for the other three. A replay that leaves the version behind is caught even by `mac_dram`; the version and the tag must be rolled back together, which DRAM-resident metadata allows.

**Exercise 2.** Shorten the tag to 2 bytes and spoof one line of `mac_dram` with $2^{17}$ random lines. How many should the engine accept?

> [!SOLUTION] Show solution
>
> 1. A random line passes a 2-byte tag with probability $2^{-16}$.
> 2. The expected number of accepted lines is
>
>    $$
>    2^{17} \cdot 2^{-16} = 2.
>    $$
>
> 3. The run with seed 2026 accepts 2 of 131072 random lines. With the 8-byte tag the same number of tries is expected to succeed $2^{-47}$ times, and with drop-and-lock each failed try costs the attacker a reboot.

**Exercise 3.** The version field has 48 bits. If one line were written back to DRAM every 10 ns without pause, how long would it take before its version wrapped around and a counter block repeated?

> [!SOLUTION] Show solution
>
> 1. The version takes $2^{48}$ values.
> 2. At one write every 10 ns:
>
>    $$
>    \begin{aligned}
>    2^{48} \cdot 10\,\text{ns} &\approx 2.81 \times 10^{6}\,\text{s}\\
>    &\approx 32.6 \text{ days}.
>    \end{aligned}
>    $$
>
> 3. The rate is far above what caches let through to one line, but the margin is only days, so a real engine must detect the overflow and re-encrypt or change the key before a version repeats. Handling counter overflow is part of the [counter-tree chapter](/counter-trees-and-sgx-mee#overflow).

**Exercise 4.** The tree's write fetches the siblings of the path twice. Change it to keep the siblings fetched by the version check and reuse them when it rebuilds the path. How many metadata bytes does a write read at arity 8 and at arity 2 for 4096 lines, and how many hashes does it compute?

> [!SOLUTION] Show solution
>
> 1. The check still reads the version and the siblings once: $8 + 4 \cdot 7 \cdot 32 = 904$ bytes at arity 8 and $8 + 12 \cdot 1 \cdot 32 = 392$ bytes at arity 2.
> 2. The second fetch disappears, which halves the sibling traffic of a write.
> 3. The hash count does not change: 10 at arity 8 and 26 at arity 2. The check hashes the old path and the update must hash the new one, since the leaf changed.
>
> The changed engine prints 904 bytes and 10 hashes at arity 8, and 392 bytes and 26 hashes at arity 2. The siblings must stay in trusted storage between the two passes; reading them again from DRAM would let an attacker change them in between.

## Where the model stops {#model-limits}

The model counts operations and ignores time. It has no AES latency, and it does not overlap the pad computation with the DRAM read, which is how a counter-mode engine hides most of its cost ([memory encryption engines](/memory-encryption-engines-confidentiality#latency)). It does not cache tree nodes, it keeps a full 48-bit version per line where many later designs use [split counters](/counter-trees-and-sgx-mee#split-counters), it ignores what happens when a version overflows, and its tree write fetches the siblings twice, which is safe only because nothing runs between the two fetches. It also stores every leaf hash in DRAM, although a leaf can be recomputed from its version, and that is why its tree metadata outgrew the data at arity 2. The engine's own timing, power and fault behaviour are left out, and its keys are fixed constants that a real engine would draw at boot from a random source.

Everything here assumed that the die itself is honest. The next part of the series questions that assumption, starting with [hardware Trojans](/hardware-trojans) hidden in the chip.

## Sources {#sources}

- NIST SP 800-38A, *Recommendation for Block Cipher Modes of Operation* (2001): counter mode, the incrementing function and the AES-128 counter-mode example.
- NIST FIPS 197, *Advanced Encryption Standard*; NIST FIPS 198-1, *The Keyed-Hash Message Authentication Code (HMAC)* (2008); NIST FIPS 180-4, *Secure Hash Standard* (2015).
- B. Laurie, A. Langley and E. Kasper, RFC 6962 (2013): the Merkle tree hash with domain-separated leaves and nodes, defined for public logs of TLS certificates.
- B. Rogers, S. Chhabra, M. Prvulovic and Y. Solihin, "Using Address Independent Seed Encryption and Bonsai Merkle Trees to Make Secure Processors OS- and Performance-Friendly", MICRO 2007.
- S. Gueron, "A Memory Encryption Engine Suitable for General Purpose Processors", IACR ePrint 2016/204.
- B. Gassend, G. E. Suh, D. Clarke, M. van Dijk and S. Devadas, "Caches and Hash Trees for Efficient Memory Integrity Verification", HPCA 2003.
