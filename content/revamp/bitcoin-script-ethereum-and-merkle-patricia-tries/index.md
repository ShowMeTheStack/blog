---
title: "Bitcoin Script, Ethereum Accounts and Merkle-Patricia Tries"
slug: "bitcoin-script-ethereum-and-merkle-patricia-tries"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Bitcoin decides who may spend a coin, with unspent outputs and a small stack language; how Ethereum keeps accounts and meters general programs with gas; and how the Merkle-Patricia trie lets one hash in a block header commit to every account."
tags: [cryptography, bitcoin, utxo, bitcoin-script, taproot, htlc, ethereum, evm, gas, merkle-patricia-trie]
series: "cryptography"
series_order: 72
teaches: [crypto-utxo-model, crypto-utxo-vs-account-model, crypto-bitcoin-script, crypto-bitcoin-output-types, crypto-segwit-malleability, crypto-taproot-multisig, crypto-timelocks-and-htlcs, crypto-ethereum-accounts, crypto-contract-addresses, crypto-evm, crypto-gas-and-eip-1559, crypto-merkle-patricia-trie, crypto-hex-prefix-encoding, crypto-state-proofs, crypto-stateless-clients-and-verkle]
mentions: [crypto-merkle-trees, crypto-hash-chains, crypto-proof-of-work, crypto-ecdsa, crypto-schnorr-signatures, crypto-musig2, crypto-frost, crypto-keccak, crypto-kzg-commitments, crypto-starks, crypto-point-time-locked-contracts]
prerequisites: [hash-chains-merkle-trees-and-proof-of-work, schnorr-dsa-and-ecdsa, threshold-and-multi-signatures, sha-2-sha-3-and-modern-hashes]
merged_from: []
---

The previous chapter showed how a chain of block headers, each with a Merkle root and a proof of work, gives every node the same ordered history. This chapter asks what that history records. Bitcoin keeps a set of coins, each locked by a small program that a spender must satisfy. Ethereum keeps a table of accounts, runs general programs whose cost is metered in gas, and commits to the whole table in every block with a Merkle-Patricia trie, which lets a phone check one balance against a single 32-byte hash.

**Prerequisites:** [hash chains, Merkle trees and proof of work](/hash-chains-merkle-trees-and-proof-of-work), [ECDSA](/schnorr-dsa-and-ecdsa#ecdsa) and [Schnorr signatures](/schnorr-dsa-and-ecdsa#fiat-shamir), [MuSig2](/threshold-and-multi-signatures#musig2) and [FROST](/threshold-and-multi-signatures#frost), and the [Keccak sponge](/sha-2-sha-3-and-modern-hashes#sponge).

## Coins with conditions: the UTXO model {#utxo}

Bitcoin has no table of balances. Its state is the set of unspent transaction outputs, or UTXOs: coins that some transaction created and none has spent yet. Each transaction consumes some coins, called its inputs, and mints fresh ones, called its outputs.

> [!DEFINITION] Unspent transaction output
> A UTXO is a tuple $(\mathit{txid}, \mathit{vout}, \mathit{value}, \mathit{scriptPubKey})$: the hash identifying the transaction that made it, its index among that transaction's outputs, its amount in satoshis (one bitcoin is $10^8$ satoshis), and its spending condition. A transaction spends it by naming the pair $(\mathit{txid}, \mathit{vout})$ and supplying a witness, usually a signature, that satisfies $\mathit{scriptPubKey}$.

A wallet's balance is derived: the sum of the UTXOs whose conditions it can satisfy. To pay part of a coin you spend all of it and send the remainder back to yourself in a new output, called change.

Alice owns two coins worth 50,000 and 30,000 satoshis and wants to pay Bob 60,000. Neither coin is enough on its own, so her transaction spends both and creates two outputs: 60,000 for Bob and 19,000 back to herself.

![Two coins owned by Alice, 50,000 and 30,000 satoshis, feed one transaction that takes in 80,000 and pays out 79,000: 60,000 to Bob, 19,000 of change to Alice, and 1,000 left over, drawn dashed, as the miner's fee.](figures/utxo-tx.svg)

*Figure 1. Alice's payment consumes two coins and creates two new ones; what is left over is the fee.*

80,000 satoshis went in and 79,000 came out, and the missing 1,000 is the fee. A Bitcoin transaction has no fee field. The fee is implicit,

$$
\text{fee} = \sum \text{inputs} - \sum \text{outputs},
$$

and the miner whose block includes the transaction collects it. This makes one mistake expensive. A wallet that forgets the change output builds a valid transaction with a very large fee.

The programs in this chapter are small models written for learning; real wallets and nodes use audited software such as Bitcoin Core and libsecp256k1. The first applies Alice's payment to a toy UTXO set, tries to apply it again, and lets Bob pay Carol 10,000 satoshis from his new coin without a change output.

```python title="utxo.py"
# A toy UTXO set for learning: (txid, vout) -> (value in satoshis, owner).
# The owner name stands in for the spending condition that Script checks.
utxo = {("a1", 0): (50_000, "alice"), ("b7", 1): (30_000, "alice"),
        ("c3", 0): (20_000, "bob")}


def apply(tx):
    coins = [utxo.get(ref) for ref in tx["inputs"]]
    if None in coins:
        return "rejected: an input is unknown or already spent"
    fee = sum(v for v, _ in coins) - sum(v for v, _ in tx["outputs"])
    if fee < 0:
        return "rejected: outputs exceed inputs"
    for ref in tx["inputs"]:
        del utxo[ref]
    for vout, out in enumerate(tx["outputs"]):
        utxo[(tx["id"], vout)] = out
    return f"accepted, fee {fee} sat"


pay = {"id": "d9", "inputs": [("a1", 0), ("b7", 1)],
       "outputs": [(60_000, "bob"), (19_000, "alice")]}
print("pay   :", apply(pay))
print("replay:", apply(pay))
oops = {"id": "e2", "inputs": [("d9", 0)], "outputs": [(10_000, "carol")]}
print("oops  :", apply(oops))              # Bob forgot his change output
for who in ("alice", "bob", "carol"):
    print(f"{who:5} owns", sum(v for v, o in utxo.values() if o == who), "sat")
```

```text output-of="utxo"
pay   : accepted, fee 1000 sat
replay: rejected: an input is unknown or already spent
oops  : accepted, fee 50000 sat
alice owns 19000 sat
bob   owns 20000 sat
carol owns 10000 sat
```

The replay is refused because Alice's coins stopped existing when the first copy was applied. Bob's careless payment is valid, and the miner keeps 50,000 satoshis of it.

<Quiz id="q1" />

## Coins or accounts {#utxo-vs-accounts}

Ethereum stores accounts instead: a map from each address to a record holding a balance, a counter called the nonce and, for contracts, code and storage. The two models trade off in five ways.

- **Parallelism.** Transactions that spend different UTXOs touch different parts of the state, so a node can check them in parallel. Two transactions from one account both change its balance and must be applied in order.
- **Replay.** A UTXO can be spent once by construction, so a copy of a transaction is invalid. An account transfer uses nothing up, so each account carries a nonce that every transaction must state and that grows by one each time.
- **Ergonomics.** A balance is easier to program against than a bag of coins that must be chosen and changed.
- **Privacy.** A UTXO wallet can lock every output to a fresh key, as the Bitcoin white paper recommends, so coins are not trivially tied to one owner. Account addresses tend to be reused for years. The protection is weak in both models, because spending several coins in one transaction links them.
- **Contracts.** A program that keeps state between calls, such as an exchange or a token, fits the account model naturally. In the UTXO model that state has to be passed along a chain of outputs.

## Bitcoin Script {#script}

The spending condition of a UTXO is a program in Bitcoin Script, a small stack language. A script is a list of items. A data item is pushed onto a stack; an opcode pops its operands and pushes its result. There are about 100 opcodes, among them hash functions (`OP_SHA256`, `OP_HASH160`), comparisons and signature checks (`OP_CHECKSIG`, `OP_CHECKMULTISIG`).

To check a spend, a node runs the spender's script (the scriptSig, or the witness in newer output types) and then the coin's locking script, the scriptPubKey, on the same stack. The spend is valid if no opcode fails and the item left on top of the stack is true, meaning nonzero.

Script is weak on purpose. It has one stack, no loops and no backward jumps, and it cannot read anything outside the transaction being checked. Every script stops within as many steps as it has items, so its cost is bounded by its length, and Bitcoin needs no metering of computation. The price is that Script cannot compute arbitrary functions, and Ethereum makes the opposite choice.

For many years the most common locking script was pay-to-public-key-hash (P2PKH), the five items `OP_DUP`, `OP_HASH160`, `<pubKeyHash>`, `OP_EQUALVERIFY` and `OP_CHECKSIG`. The pubKeyHash is the 20-byte value

$$
\begin{aligned}
\mathrm{HASH160}(\mathit{pk}) &= \mathrm{RIPEMD160}(h),\\
h &= \mathrm{SHA256}(\mathit{pk})
\end{aligned}
$$

of the owner's public key. The spender supplies two items, a signature and the public key itself. Figure 2 follows the stack.

![Seven rows, one per script item. The signature and public key are pushed; OP_DUP copies the key; OP_HASH160 replaces the copy with h(pk); the coin's pkh is pushed; OP_EQUALVERIFY checks the two hashes are equal and removes them; OP_CHECKSIG removes the key and signature and leaves true.](figures/p2pkh-stack.svg)

*Figure 2. The stack after each item of a P2PKH spend. The item on top of the stack is drawn in orange.*

`OP_DUP` copies the public key, and `OP_HASH160` replaces the copy with its hash. The push adds the hash that the coin expects. `OP_EQUALVERIFY` pops both hashes and fails the whole script unless they are equal. `OP_CHECKSIG` pops the key and the signature and pushes true if the signature on this transaction verifies. The owner reveals her key only when she spends the coin.

The interpreter below knows just these opcodes. Its signatures are ECDSA over secp256k1, from a short helper module shown with the full program, and the signed message stands in for the digest of the transaction that real Bitcoin computes.

```python id="script-core"
def run(script, stack, z, trace):
    for op in script:
        if isinstance(op, bytes):
            stack.append(op)                       # push data
        elif op == "OP_DUP":
            stack.append(stack[-1])
        elif op == "OP_HASH160":
            stack.append(hash160(stack.pop()))
        elif op == "OP_EQUALVERIFY":
            if stack.pop() != stack.pop():
                return False                       # the whole spend fails here
        elif op == "OP_CHECKSIG":
            pub, sig = stack.pop(), stack.pop()
            stack.append(b"\x01" if verify(pub, z, sig) else b"")
        trace.append((op if isinstance(op, str) else f"push {len(op)} bytes", len(stack)))
    return True


def spend(script_sig, script_pubkey, z):
    stack, trace = [], []
    ok = run(script_sig, stack, z, trace) and run(script_pubkey, stack, z, trace)
    return ok and bool(stack) and stack[-1] != b"", trace
```

```text output-of="script"
  push 64 bytes   -> 1 item(s) on the stack
  push 33 bytes   -> 2 item(s) on the stack
  OP_DUP          -> 3 item(s) on the stack
  OP_HASH160      -> 3 item(s) on the stack
  push 20 bytes   -> 4 item(s) on the stack
  OP_EQUALVERIFY  -> 2 item(s) on the stack
  OP_CHECKSIG     -> 1 item(s) on the stack
pubKeyHash        : 751e76e8199196d454941c45d1b3a323f1433bd6
Alice signs       : True
Eve, her own key  : False
Alice, other tx   : False
```

The depths match Figure 2. Eve's key hashes to a different value, so her spend stops at `OP_EQUALVERIFY`. Alice's signature on another transaction passes the hash check and fails at `OP_CHECKSIG`. Alice's private key is 1, a published test key whose public key is the curve's generator, so the next section can compare its hash with published examples.

<details><summary>Full program and its helper modules</summary>

```python title="script.py"
# A toy Bitcoin Script interpreter with just the opcodes P2PKH needs. For learning
# only: real nodes use Bitcoin Core's interpreter and a vetted secp256k1 library.
import hashlib
from ripemd160 import ripemd160
from ecc import compressed, mul, sign, verify


def hash160(b):
    return ripemd160(hashlib.sha256(b).digest())


def run(script, stack, z, trace):
    for op in script:
        if isinstance(op, bytes):
            stack.append(op)                       # push data
        elif op == "OP_DUP":
            stack.append(stack[-1])
        elif op == "OP_HASH160":
            stack.append(hash160(stack.pop()))
        elif op == "OP_EQUALVERIFY":
            if stack.pop() != stack.pop():
                return False                       # the whole spend fails here
        elif op == "OP_CHECKSIG":
            pub, sig = stack.pop(), stack.pop()
            stack.append(b"\x01" if verify(pub, z, sig) else b"")
        trace.append((op if isinstance(op, str) else f"push {len(op)} bytes", len(stack)))
    return True


def spend(script_sig, script_pubkey, z):
    stack, trace = [], []
    ok = run(script_sig, stack, z, trace) and run(script_pubkey, stack, z, trace)
    return ok and bool(stack) and stack[-1] != b"", trace


d_alice, d_eve = 1, 0xE7E                  # toy private keys (1 is a published test key)
pk = compressed(mul(d_alice))
lock = ["OP_DUP", "OP_HASH160", hash160(pk), "OP_EQUALVERIFY", "OP_CHECKSIG"]
z = hashlib.sha256(b"tx d9: pay bob 60000 sat").digest()    # stands in for the sighash
ok, trace = spend([sign(d_alice, z), pk], lock, z)
for op, depth in trace:
    print(f"  {op:15} -> {depth} item(s) on the stack")
print("pubKeyHash        :", hash160(pk).hex())
print("Alice signs       :", ok)
eve = compressed(mul(d_eve))
print("Eve, her own key  :", spend([sign(d_eve, z), eve], lock, z)[0])
other = hashlib.sha256(b"tx e2: pay eve 60000 sat").digest()
print("Alice, other tx   :", spend([sign(d_alice, other), pk], lock, z)[0])
```

```python title="ecc.py"
# secp256k1 and ECDSA in pure Python, for learning only: slow, not constant time,
# and with a simplified deterministic nonce (real wallets use RFC 6979 and a vetted library).
import hashlib

P = 2**256 - 2**32 - 977                    # the curve y^2 = x^3 + 7 over the integers mod P
N = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141   # order of G


def decompress(b):                          # 33 bytes: 02 or 03 (parity of y), then x
    x = int.from_bytes(b[1:], "big")
    y = pow((x**3 + 7) % P, (P + 1) // 4, P)
    return x, (y if y % 2 == b[0] - 2 else P - y)


def compressed(pt):
    return bytes([2 + (pt[1] & 1)]) + pt[0].to_bytes(32, "big")


G = decompress(bytes.fromhex("0279BE667EF9DCBBAC55A06295CE870B07029BFCDB2DCE28D959F2815B16F81798"))


def add(p1, p2):                            # None is the point at infinity
    if p1 is None or p2 is None:
        return p1 or p2
    (x1, y1), (x2, y2) = p1, p2
    if x1 == x2 and (y1 + y2) % P == 0:
        return None
    if p1 == p2:
        lam = 3 * x1 * x1 * pow(2 * y1, -1, P) % P
    else:
        lam = (y2 - y1) * pow(x2 - x1, -1, P) % P
    x3 = (lam * lam - x1 - x2) % P
    return x3, (lam * (x1 - x3) - y1) % P


def mul(k, pt=G):
    out = None
    while k:
        if k & 1:
            out = add(out, pt)
        pt, k = add(pt, pt), k >> 1
    return out


def sign(d, z):                             # z: the 32-byte digest of what is signed
    e = int.from_bytes(z, "big")
    k = int.from_bytes(hashlib.sha256(d.to_bytes(32, "big") + z).digest(), "big") % N
    r = mul(k)[0] % N
    s = pow(k, -1, N) * (e + r * d) % N
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


def verify(pub, z, sig):
    r, s = int.from_bytes(sig[:32], "big"), int.from_bytes(sig[32:], "big")
    if not (0 < r < N and 0 < s < N):
        return False
    w = pow(s, -1, N)
    pt = add(mul(int.from_bytes(z, "big") * w % N), mul(r * w % N, decompress(pub)))
    return pt is not None and pt[0] % N == r


# self-checks: G has order N, and 2G is the widely published public key of private key 2
assert mul(N) is None
assert compressed(mul(2)).hex() == "02c6047f9441ed7d6d3045406e95c07cd85c778e4b8cef3ca7abac09b95c709ee5"
```

```python title="ripemd160.py"
# RIPEMD-160 in pure Python, for learning (Dobbertin, Bosselaers, Preneel 1996).
# Bitcoin's OP_HASH160 is RIPEMD-160 of SHA-256. Real systems use a vetted library.
import struct

R1 = [*range(16), 7, 4, 13, 1, 10, 6, 15, 3, 12, 0, 9, 5, 2, 14, 11, 8,
      3, 10, 14, 4, 9, 15, 8, 1, 2, 7, 0, 6, 13, 11, 5, 12,
      1, 9, 11, 10, 0, 8, 12, 4, 13, 3, 7, 15, 14, 5, 6, 2,
      4, 0, 5, 9, 7, 12, 2, 10, 14, 1, 3, 8, 11, 6, 15, 13]
R2 = [5, 14, 7, 0, 9, 2, 11, 4, 13, 6, 15, 8, 1, 10, 3, 12,
      6, 11, 3, 7, 0, 13, 5, 10, 14, 15, 8, 12, 4, 9, 1, 2,
      15, 5, 1, 3, 7, 14, 6, 9, 11, 8, 12, 2, 10, 0, 4, 13,
      8, 6, 4, 1, 3, 11, 15, 0, 5, 12, 2, 13, 9, 7, 10, 14,
      12, 15, 10, 4, 1, 5, 8, 7, 6, 2, 13, 14, 0, 3, 9, 11]
S1 = [11, 14, 15, 12, 5, 8, 7, 9, 11, 13, 14, 15, 6, 7, 9, 8,
      7, 6, 8, 13, 11, 9, 7, 15, 7, 12, 15, 9, 11, 7, 13, 12,
      11, 13, 6, 7, 14, 9, 13, 15, 14, 8, 13, 6, 5, 12, 7, 5,
      11, 12, 14, 15, 14, 15, 9, 8, 9, 14, 5, 6, 8, 6, 5, 12,
      9, 15, 5, 11, 6, 8, 13, 12, 5, 12, 13, 14, 11, 8, 5, 6]
S2 = [8, 9, 9, 11, 13, 15, 15, 5, 7, 7, 8, 11, 14, 14, 12, 6,
      9, 13, 15, 7, 12, 8, 9, 11, 7, 7, 12, 7, 6, 15, 13, 11,
      9, 7, 15, 11, 8, 6, 6, 14, 12, 13, 5, 14, 13, 13, 7, 5,
      15, 5, 8, 11, 14, 14, 6, 14, 6, 9, 12, 9, 12, 5, 15, 8,
      8, 5, 12, 9, 12, 5, 14, 6, 8, 13, 6, 5, 15, 13, 11, 11]
M = 0xFFFFFFFF


def iroot(n, k):                     # floor of the k-th root of n
    x = 1 << (n.bit_length() // k + 1)
    while True:
        y = ((k - 1) * x + n // x ** (k - 1)) // k
        if y >= x:
            return x
        x = y


# round constants: 2^30 times the square roots (left line) and cube roots (right line) of 2, 3, 5, 7
K1 = [0] + [iroot(q << 60, 2) for q in (2, 3, 5, 7)]
K2 = [iroot(q << 90, 3) for q in (2, 3, 5, 7)] + [0]
IV = struct.unpack("<5I", bytes.fromhex("0123456789abcdeffedcba9876543210f0e1d2c3"))


def rol(x, n):
    return ((x << n) | (x >> (32 - n))) & M


def f(j, x, y, z):
    if j < 16:
        return x ^ y ^ z
    if j < 32:
        return (x & y) | (~x & z)
    if j < 48:
        return (x | (~y & M)) ^ z
    if j < 64:
        return (x & z) | (y & ~z)
    return x ^ (y | (~z & M))


def ripemd160(msg):
    h = list(IV)
    n = len(msg)
    msg = msg + b"\x80" + b"\x00" * ((55 - n) % 64) + struct.pack("<Q", 8 * n)
    for off in range(0, len(msg), 64):
        X = struct.unpack("<16I", msg[off:off + 64])
        a1, b1, c1, d1, e1 = h
        a2, b2, c2, d2, e2 = h
        for j in range(80):
            t = rol((a1 + f(j, b1, c1, d1) + X[R1[j]] + K1[j // 16]) & M, S1[j]) + e1
            a1, e1, d1, c1, b1 = e1, d1, rol(c1, 10), b1, t & M
            t = rol((a2 + f(79 - j, b2, c2, d2) + X[R2[j]] + K2[j // 16]) & M, S2[j]) + e2
            a2, e2, d2, c2, b2 = e2, d2, rol(c2, 10), b2, t & M
        h = [(h[1] + c1 + d2) & M, (h[2] + d1 + e2) & M, (h[3] + e1 + a2) & M,
             (h[4] + a1 + b2) & M, (h[0] + b1 + c2) & M]
    return struct.pack("<5I", *h)
```

</details>

<Quiz id="q2" />

## Output types and address prefixes {#output-types}

Bitcoin added standard forms of locking script over the years, and an address's first characters say which form a payment creates.

**P2SH**, pay to script hash (BIP 16, 2012), locks a coin to the hash of a script with `OP_HASH160 <scriptHash> OP_EQUAL`. The spender reveals the full script, called the redeem script, along with the data that satisfies it. The payer handles a short hash whatever the script is, so multisig wallets and timelocked contracts can receive payments at ordinary addresses.

**SegWit**, segregated witness (BIP 141), activated on 24 August 2017 at block 481,824. It moves signatures and keys out of the part of a transaction that is hashed into its txid and into a separate witness. This fixed third-party malleability. Anyone relaying a transaction could re-encode its ECDSA signature, for example by replacing $s$ with $n - s$ as [the low-s rule](/schnorr-dsa-and-ecdsa#malleability) explains, and before SegWit that changed the txid of a transaction still waiting to be mined. A protocol that had already signed a child transaction spending the parent's outputs by txid was then stuck, and payment channels rely on exactly such pre-signed children. SegWit also counts witness bytes at a discount, measuring blocks in weight units. Its pay-to-witness-public-key-hash outputs (P2WPKH) use the bech32 encoding of BIP 173.

**Taproot**, pay to Taproot (P2TR, BIPs 340 to 342), activated in November 2021. It locks a coin to one Schnorr public key $Q$, which can be spent in two ways. On the key path the owner, who may be a group that combined its keys with MuSig2, signs for $Q$ and publishes one signature. On the script path the spender shows that $Q$ is an internal key tweaked with the root of a Merkle tree of alternative scripts, a MAST, and reveals one script, its Merkle path and data that satisfies it. Until a script path is used, a Taproot output looks the same whether or not it hides scripts. Taproot addresses use bech32m (BIP 350).

| Output type | Locked to | Address begins |
|---|---|---|
| P2PKH | hash of a public key | `1` |
| P2SH | hash of a redeem script | `3` |
| P2WPKH | hash of a public key, witness version 0 | `bc1q` |
| P2TR | one Schnorr key, possibly committing to scripts | `bc1p` |

P2PKH and P2SH use Base58Check with version bytes 0x00 and 0x05, which come out as a leading 1 and 3. SegWit addresses write the witness version after `bc1`, and in bech32's alphabet q is 0 and p is 1. The program in the box builds one address of each type from the test key; its P2SH address wraps a 2-of-3 script over keys 1, 2 and 3, and the P2TR address is the BIP 350 test vector. Three of the four results are checked against published values.

<details><summary>Program: the four address types</summary>

```python title="addresses_btc.py"
# Bitcoin address encodings, for learning: Base58Check for P2PKH ('1') and P2SH ('3'),
# bech32 for SegWit version 0 ('bc1q') and bech32m for Taproot, version 1 ('bc1p').
import hashlib
from ripemd160 import ripemd160
from ecc import G, compressed, mul

B58 = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz"
B32 = "qpzry9x8gf2tvdw0s3jn54khce6mua7l"


def hash160(b):
    return ripemd160(hashlib.sha256(b).digest())


def base58check(version, payload):
    data = bytes([version]) + payload
    data += hashlib.sha256(hashlib.sha256(data).digest()).digest()[:4]
    n, out = int.from_bytes(data, "big"), ""
    while n:
        n, r = divmod(n, 58)
        out = B58[r] + out
    return "1" * (len(data) - len(data.lstrip(b"\0"))) + out


def polymod(values):                       # the BCH checksum of BIP 173
    gen = [int(g, 16) for g in "3b6a57b2 26508e6d 1ea119fa 3d4233dd 2a1462b3".split()]
    chk = 1
    for v in values:
        top, chk = chk >> 25, (chk & 0x1FFFFFF) << 5 ^ v
        for i in range(5):
            chk ^= gen[i] if (top >> i) & 1 else 0
    return chk


def segwit(version, program, hrp="bc"):
    acc, bits, data = 0, 0, [version]
    for byte in program:                   # regroup 8-bit bytes into 5-bit symbols
        acc, bits = acc << 8 | byte, bits + 8
        while bits >= 5:
            bits -= 5
            data.append(acc >> bits & 31)
    if bits:
        data.append(acc << (5 - bits) & 31)
    const = 1 if version == 0 else int("2bc830a3", 16)   # bech32, or bech32m (BIP 350)
    exp = [ord(c) >> 5 for c in hrp] + [0] + [ord(c) & 31 for c in hrp]
    pm = polymod(exp + data + [0] * 6) ^ const
    return hrp + "1" + "".join(B32[d] for d in data + [pm >> 5 * (5 - i) & 31 for i in range(6)])


pk = compressed(G)                         # the published test key: private key 1
pkh = hash160(pk)
redeem = bytes([0x52]) + b"".join(b"\x21" + compressed(mul(d)) for d in (1, 2, 3)) + bytes([0x53, 0xAE])
rows = [("P2PKH", base58check(0x00, pkh), "1BgGZ9tcN4rm9KBzDn7KprQz87SZ26SAMH"),
        ("P2SH ", base58check(0x05, hash160(redeem)), None),
        ("P2WPKH", segwit(0, pkh), "bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t4"),
        ("P2TR ", segwit(1, G[0].to_bytes(32, "big")),
         "bc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqzk5jj0")]
for name, addr, published in rows:
    note = "" if published is None else ("  (published value)" if addr == published else "  MISMATCH")
    print(f"{name:6} {addr}{note}")
print("2-of-3 redeem script:", len(redeem), "bytes")
```

```text output-of="addresses_btc"
P2PKH  1BgGZ9tcN4rm9KBzDn7KprQz87SZ26SAMH  (published value)
P2SH   33hG2q39jRi2NqicRJB4ggY1J8EJm97Szz
P2WPKH bc1qw508d6qejxtdg4y5r3zarvary0c5xw7kv8f3t4  (published value)
P2TR   bc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqzk5jj0  (published value)
2-of-3 redeem script: 105 bytes
```

</details>

<Quiz id="q3" />

## Multisig before and after Taproot {#multisig}

A $k$-of-$n$ multisig coin can be spent with signatures from any $k$ of $n$ named keys. Before Taproot it was written with `OP_CHECKMULTISIG`; a 2-of-3 redeem script is `OP_2`, three public keys, `OP_3` and `OP_CHECKMULTISIG`, which with 33-byte compressed keys is $1 + 3 \times 34 + 1 + 1 = 105$ bytes. The spend reveals all $n$ keys and $k$ signatures, so it grows with $n$ and shows everyone that the coin was a multisig and what its policy was.

Taproot improves both points. An $n$-of-$n$ policy becomes one aggregate key made with MuSig2 (BIP 327), and the spend is one 64-byte Schnorr signature indistinguishable from a single-signer spend. A $k$-of-$n$ policy can use FROST threshold signatures (RFC 9591), which also end in one ordinary Schnorr signature, or a script tree with one leaf for each set of $k$ signers, each leaf locked to the MuSig2 key of that set. A 2-of-3 policy has $\binom{3}{2} = 3$ such sets; the pair expected to sign most often can take the key path and the others become leaves.

## Timelocks and hash-time-locked contracts {#htlc}

Two opcodes make a script depend on time. `OP_CHECKLOCKTIMEVERIFY` (CLTV, BIP 65) fails unless the spending transaction is locked to an absolute block height or time of at least some $T$. `OP_CHECKSEQUENCEVERIFY` (CSV, BIP 112, built on the relative lock times of BIP 68) demands a minimum number of blocks, or amount of time, since the coin being spent was confirmed.

A timelock combined with a hash lock is a hash-time-locked contract, or HTLC. Its condition is

$$
(\mathrm{sig}_B \wedge H(x) = y) \;\vee\; (\mathrm{sig}_A \wedge \text{time} > T).
$$

Bob can take Alice's payment by signing and showing a preimage $x$ of a public hash $y$; if he never does, Alice takes it back after time $T$, say 24 hours.

HTLCs can be chained. Suppose Alice has a payment channel to Bob and Bob has one to Carol, and Alice wants to pay Carol. Carol picks a secret $x$ and gives Alice $y = H(x)$. Alice locks a payment to Bob under $y$, and Bob locks the same amount, less his fee, to Carol under the same $y$. To claim from Bob, Carol must publish $x$, and Bob then uses that $x$ to claim from Alice. Either every hop is paid or, if Carol never reveals $x$, every hop is refunded. This all-or-nothing routing is the basis of payment-channel networks such as Lightning, described by Poon and Dryja in 2016.

The timeouts must shrink along the route. Bob learns $x$ only when Carol uses it, so her deadline must fall well before Alice's refund opens. If both were 24 hours, Carol could claim at hour 23, and Bob, who needs some hours to get his own claim confirmed, would find that Alice had already taken her refund.

![Alice, Bob and Carol from top to bottom. Alice's HTLC to Bob refunds after 48 hours, Bob's HTLC to Carol after 24 hours. Carol claims at hour 23, making x public, and Bob uses x to claim from Alice at hour 29.](figures/htlc-route.svg)

*Figure 3. A route with staggered timeouts. The secret travels back up the route (dashed) in time for each hop to claim.*

The model in the box gives each hop 6 hours to get a claim confirmed. With timeouts of 48 and 24 hours Bob claims at hour 29 and is repaid; with 24 hours on both hops he is left out of pocket. Using one $y$ on every hop also lets an observer link the hops of a payment, and [point time-locked contracts](/blind-ring-group-and-adaptor-signatures#ptlc) replace the hash lock with adaptor signatures to fix that.

<details><summary>Program: a two-hop route</summary>

```python title="htlc.py"
# A toy hash-time-locked payment route Alice -> Bob -> Carol, for learning.
# Each HTLC pays its payee for the preimage x of y, or refunds its payer after hour T.
import hashlib

x = b"carol's secret 42"                    # chosen by Carol, the final payee
y = hashlib.sha256(x).digest()              # Carol gives y to Alice in the invoice
DELAY = 6                                   # hours a hop needs to get its claim confirmed


def htlc_pays(htlc, who, preimage, hour):
    if who == htlc["payee"] and preimage is not None and hashlib.sha256(preimage).digest() == y:
        return hour <= htlc["T"]            # the claim must confirm before the refund opens
    return who == htlc["payer"] and hour > htlc["T"]


def route(t_ab, t_bc):
    ab = {"payer": "alice", "payee": "bob", "T": t_ab}
    bc = {"payer": "bob", "payee": "carol", "T": t_bc}
    carol_claims = t_bc - 1                 # Carol reveals x as late as she can
    carol_paid = htlc_pays(bc, "carol", x, carol_claims)
    bob_paid = htlc_pays(ab, "bob", x, carol_claims + DELAY)  # Bob learns x from Carol's claim
    return carol_paid, bob_paid


for t_ab, t_bc in [(48, 24), (24, 24)]:
    carol, bob = route(t_ab, t_bc)
    print(f"timeouts A->B {t_ab} h, B->C {t_bc} h: Carol paid {carol}, Bob repaid {bob}")
```

```text output-of="htlc"
timeouts A->B 48 h, B->C 24 h: Carol paid True, Bob repaid True
timeouts A->B 24 h, B->C 24 h: Carol paid True, Bob repaid False
```

</details>

<Quiz id="q4" />

## Ethereum accounts {#accounts}

Ethereum runs general programs whose state persists between transactions, and every full node executes every program. Its state maps 20-byte addresses to accounts.

> [!DEFINITION] Ethereum account
> An account is a record $(\text{nonce}, \text{balance}, \text{storageRoot}, \text{codeHash})$. The nonce counts the transactions the account has sent (for a contract, the contracts it has created) and protects against replay. The balance is in wei, where one ether is $10^{18}$ wei. The storageRoot is the root hash of the account's storage trie, and the codeHash is the Keccak-256 hash of its code.

There are two kinds of account. An externally owned account (EOA) is controlled by a private key; it signs transactions and starts all activity. A contract account has code and no private key, and it acts only when a transaction or another contract calls it. An EOA has no code and no storage, so its codeHash is the hash of the empty string and its storageRoot is the root of the empty trie.

Addresses come from Keccak-256, the original Keccak design that Ethereum adopted before NIST finalised SHA-3; the two use the same permutation with different padding bytes. An EOA's address is the last 20 bytes of the hash of its 64-byte public key $(x, y)$, and a contract made by the CREATE instruction takes its address from the creator's address and nonce. With $K$ standing for Keccak-256 and $[12{:}32]$ selecting the last 20 bytes of a hash,

$$
\begin{aligned}
\mathrm{addr}_{\mathrm{EOA}} &= K(x \,\|\, y)[12{:}32],\\
\mathrm{addr}_{\mathrm{CREATE}} &= K(\mathrm{RLP}(\mathit{sender},\\
&\qquad\quad \mathit{nonce}))[12{:}32].
\end{aligned}
$$

RLP, recursive length prefix, is Ethereum's encoding of byte strings and nested lists. Because the creator's nonce grows with every creation, each new contract gets a fresh address. CREATE2 (EIP-1014) replaces the nonce with a salt that the deployer chooses and a hash of the contract's initialisation code:

$$
\begin{aligned}
\mathrm{addr}_{\mathrm{CREATE2}} &= K(\mathtt{0xff} \,\|\, \mathit{sender} \,\|\, \mathit{salt}\\
&\quad \|\, K(\mathit{init\_code}))[12{:}32].
\end{aligned}
$$

The address is then known before the contract exists. The deployer's address is part of the input, so two deployers using the same salt and code get different addresses.

```python title="addresses_eth.py"
# Ethereum addresses from Keccak-256, for learning: an externally owned account (EOA)
# from its public key, and contracts from CREATE and CREATE2 (EIP-1014).
import rlp
from keccak import keccak256
from ecc import mul


def eoa(d):                                  # last 20 bytes of Keccak-256(x || y)
    x, y = mul(d)
    return keccak256(x.to_bytes(32, "big") + y.to_bytes(32, "big"))[12:]


def create(sender, nonce):
    return keccak256(rlp.encode([sender, nonce]))[12:]


def create2(sender, salt, init_code):
    return keccak256(b"\xff" + sender + salt + keccak256(init_code))[12:]


alice = eoa(1)                               # the published test key 1 again
print("EOA of key 1   :", alice.hex(), alice.hex() == "7e5f4552091a69125d5dfcb7b8c2659029395bdf")
for n in (0, 1, 2):
    print(f"CREATE nonce {n} :", create(alice, n).hex())
c2 = create2(bytes(20), bytes(32), b"\x00")       # EIP-1014's first example
print("CREATE2 example:", c2.hex(), c2.hex() == "4d1a2e2bb4f88f0250f26ffff098b0b30b26bf38")
print("codeHash of EOA:", keccak256(b"").hex())
print("empty trie root:", keccak256(rlp.encode(b"")).hex())
```

```text output-of="addresses_eth"
EOA of key 1   : 7e5f4552091a69125d5dfcb7b8c2659029395bdf True
CREATE nonce 0 : f2e246bb76df876cef8b38ae84130f4f55de395b
CREATE nonce 1 : 2946259e0334f33a064106302415ad3391bed384
CREATE nonce 2 : de09e74d4888bc4e65f589e8c13bce9f71ddf4c7
CREATE2 example: 4d1a2e2bb4f88f0250f26ffff098b0b30b26bf38 True
codeHash of EOA: c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470
empty trie root: 56e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421
```

The addresses are printed without the usual 0x prefix. Key 1's address and the first CREATE2 example of EIP-1014 match their published values, the CREATE addresses change completely with the nonce, and the last two lines are the two hashes every EOA stores.

> [!DEEPER] Going deeper
> The leading byte 0xff in CREATE2 is domain separation. CREATE hashes an RLP list, and an RLP list as short as a 20-byte address and a nonce always starts with a byte between 0xc0 and 0xf7, so no CREATE input can equal a CREATE2 input and the two rules cannot be made to produce the same address. The [hex-prefix flag](#hex-prefix) of the trie applies the same idea to node types.

<details><summary>The Keccak-256 and RLP helper modules</summary>

```python title="keccak.py"
# Keccak-256 in pure Python, for learning. Ethereum's hash is the original Keccak
# submission: the same permutation as SHA3-256 with padding byte 0x01 instead of 0x06.
# The round constants and rotation offsets are computed from their definitions.
import hashlib

MASK = (1 << 64) - 1


def _rc_bit(t):                      # the LFSR x^8 + x^6 + x^5 + x^4 + 1
    r = 1
    for _ in range(t % 255):
        r <<= 1
        if r & 0x100:
            r ^= 0x171
    return r & 1


RC = [sum(_rc_bit(j + 7 * i) << ((1 << j) - 1) for j in range(7)) for i in range(24)]
ROT = [[0] * 5 for _ in range(5)]
_x, _y = 1, 0
for _t in range(24):
    ROT[_x][_y] = ((_t + 1) * (_t + 2) // 2) % 64
    _x, _y = _y, (2 * _x + 3 * _y) % 5


def _rotl(v, n):
    return ((v << n) | (v >> (64 - n))) & MASK if n else v


def keccak_f(A):                     # A[x][y], 25 lanes of 64 bits, 24 rounds
    for rc in RC:
        C = [A[x][0] ^ A[x][1] ^ A[x][2] ^ A[x][3] ^ A[x][4] for x in range(5)]
        D = [C[(x - 1) % 5] ^ _rotl(C[(x + 1) % 5], 1) for x in range(5)]
        A = [[A[x][y] ^ D[x] for y in range(5)] for x in range(5)]
        B = [[0] * 5 for _ in range(5)]
        for x in range(5):
            for y in range(5):
                B[y][(2 * x + 3 * y) % 5] = _rotl(A[x][y], ROT[x][y])
        A = [[B[x][y] ^ (~B[(x + 1) % 5][y] & B[(x + 2) % 5][y]) for y in range(5)] for x in range(5)]
        A[0][0] ^= rc
    return A


def _sponge256(data, pad):
    rate = 136                       # 1600 - 2*256 bits = 136 bytes
    data = bytearray(data) + bytes([pad]) + bytes((-len(data) - 1) % rate)
    data[-1] |= 0x80
    A = [[0] * 5 for _ in range(5)]
    for off in range(0, len(data), rate):
        for i in range(rate // 8):
            A[i % 5][i // 5] ^= int.from_bytes(data[off + 8 * i:off + 8 * i + 8], "little")
        A = keccak_f(A)
    return b"".join(A[i % 5][i // 5].to_bytes(8, "little") for i in range(4))


def keccak256(data):
    return _sponge256(data, 0x01)


def sha3_256(data):
    return _sponge256(data, 0x06)


# the permutation is checked against hashlib's SHA3-256 on import
assert all(sha3_256(bytes(n)) == hashlib.sha3_256(bytes(n)).digest() for n in (0, 1, 135, 136, 300))
```

```python title="rlp.py"
# Recursive Length Prefix (RLP), Ethereum's serialisation, for learning.
# An item is a byte string or a list of items; integers are big-endian with no leading zeros.


class Raw(bytes):
    """Bytes that are already RLP-encoded (a short trie node embedded in its parent)."""


def _head(n, offset):
    if n < 56:
        return bytes([offset + n])
    ln = n.to_bytes((n.bit_length() + 7) // 8, "big")
    return bytes([offset + 55 + len(ln)]) + ln


def encode(item):
    if isinstance(item, Raw):
        return bytes(item)
    if isinstance(item, int):
        item = item.to_bytes((item.bit_length() + 7) // 8, "big")
    if isinstance(item, bytes):
        if len(item) == 1 and item[0] < 0x80:
            return item
        return _head(len(item), 0x80) + item
    payload = b"".join(encode(i) for i in item)
    return _head(len(payload), 0xC0) + payload


def decode(b):
    item, rest = _decode(b)
    assert rest == b""
    return item


def _decode(b):
    p = b[0]
    if p < 0x80:
        return b[:1], b[1:]
    off = 0x80 if p < 0xC0 else 0xC0
    if p - off < 56:
        n, start = p - off, 1
    else:
        k = p - off - 55
        n, start = int.from_bytes(b[1:1 + k], "big"), 1 + k
    body, rest = b[start:start + n], b[start + n:]
    if off == 0x80:
        return body, rest
    items = []
    while body:
        it, body = _decode(body)
        items.append(it)
    return items, rest
```

</details>

## The EVM and gas {#evm}

Contract code runs on the Ethereum Virtual Machine (EVM), a stack machine like Script's with the restrictions removed. It has loops and conditional jumps, so it is Turing complete. Each contract also has persistent storage, a map from 32-byte keys to 32-byte values, and each call gets fresh byte-addressed memory. Code can call other contracts, read its environment (the caller, the block number) and emit logs, which applications watch as events. Signature checks are done by ecrecover, a precompiled contract at address 0x01 that recovers the signer's address from an ECDSA signature.

A word is 256 bits, so that a Keccak-256 hash or a secp256k1 field element fits in one word. Arithmetic is modulo $2^{256}$: adding 2 to $2^{256} - 1$ gives 1 without any error. The stack holds at most 1024 words, and the program counter is a byte offset into the code.

**Gas.** A Turing-complete machine brings back the problem Script avoided: a program might never stop, and no node can decide in advance whether it will. Ethereum charges for every step instead. Each opcode has a cost in gas, a transaction states a gas limit and a price per unit of gas, and execution stops when the gas runs out. Some costs:

| Operation | Gas |
|---|---|
| any transaction, before its code runs | 21,000 |
| PUSH, ADD and other simple opcodes | 3 |
| Keccak-256 of $\ell$ bytes | $30 + 6 \lceil \ell / 32 \rceil$ |
| SSTORE into a slot holding zero | 20,000 |
| SSTORE into a slot holding a nonzero value | 5,000 |

Storage writes dominate because every full node must keep the slot indefinitely. When a transaction runs out of gas, every state change it made is reverted, but the gas is still consumed, since the nodes did the work. Under the original fee rule the sender pays $\mathit{gasUsed} \times \mathit{gasPrice}$. The block gas limit caps the work in a block, and an underpriced opcode is a denial-of-service risk: after attacks in 2016 that used cheap state-reading opcodes, EIP-150 raised their prices.

The model in the box charges these costs. Writing three empty slots uses $21{,}000 + 3 \times 20{,}000 + 8 \times 3 = 81{,}024$ gas. Overwriting three used slots uses $21{,}000 + 3 \times 5{,}000 + 8 \times 3 = 36{,}024$. With a limit of 60,000 the second write runs out of gas, storage is left empty, and the sender still pays for all 60,000.

<details><summary>Program: a toy gas meter</summary>

```python title="gas.py"
# A toy gas meter in the style of the EVM, for learning. Costs: 21,000 per transaction,
# PUSH and ADD 3 each, SSTORE 20,000 to a zero slot and 5,000 to a nonzero one.
BASE, COST, WORD = 21_000, {"PUSH": 3, "ADD": 3}, 2**256


def execute(code, storage, gas_limit):
    gas, saved, stack = gas_limit - BASE, dict(storage), []
    for op, *arg in code:
        if op == "SSTORE":
            cost = 20_000 if storage.get(stack[-1], 0) == 0 else 5_000
        else:
            cost = COST[op]
        if cost > gas:                       # out of gas: undo every write, keep all the gas
            storage.clear()
            storage.update(saved)
            return "out of gas", gas_limit
        gas -= cost
        if op == "PUSH":
            stack.append(arg[0] % WORD)
        elif op == "ADD":
            stack.append((stack.pop() + stack.pop()) % WORD)
        else:
            key = stack.pop()
            storage[key] = stack.pop()
    return "success", gas_limit - gas


code = [("PUSH", 7), ("PUSH", 0), ("SSTORE",),                    # slot 0 = 7
        ("PUSH", WORD - 1), ("PUSH", 2), ("ADD",), ("PUSH", 1), ("SSTORE",),   # slot 1 = 1
        ("PUSH", 9), ("PUSH", 2), ("SSTORE",)]                     # slot 2 = 9
for label, limit, storage in [("zero slots, 100000 gas", 100_000, {}),
                              ("used slots, 100000 gas", 100_000, {0: 1, 1: 2, 2: 3}),
                              ("zero slots,  60000 gas", 60_000, {})]:
    status, used = execute(code, storage, limit)
    fee = used * 20e-9                       # at 20 gwei per gas, in ETH
    print(f"{label}: {status:10} used {used:6}, {fee:.5f} ETH, {storage}")
```

```text output-of="gas"
zero slots, 100000 gas: success    used  81024, 0.00162 ETH, {0: 7, 1: 1, 2: 9}
used slots, 100000 gas: success    used  36024, 0.00072 ETH, {0: 7, 1: 1, 2: 9}
zero slots,  60000 gas: out of gas used  60000, 0.00120 ETH, {}
```

</details>

**A token transfer.** An ERC-20 token keeps balances in its contract's storage, so a transfer to an existing holder updates two nonzero slots for $2 \times 5{,}000 = 10{,}000$ gas, on top of the 21,000 for the transaction and the contract's other work: reading slots, checks and the event log. Measured transfers of this kind use roughly 45,000 to 65,000 gas in total. At 65,000 gas and a price of 20 gwei, where one gwei is $10^{-9}$ ether, the fee is

$$
65{,}000 \times 20 \times 10^{-9} = 1.3 \times 10^{-3} \text{ ether.}
$$

**EIP-1559.** Since the London upgrade of 5 August 2021, every block has a protocol-set base fee per unit of gas. It rises after a block that used more than half of the gas limit and falls after one that used less, so blocks are on average 50% full. Every transaction pays the base fee, which is burned: no one receives it. The sender adds a priority tip per unit of gas, and only the tip goes to the validator that proposes the block. With a base fee of 18 gwei and a tip of 2 gwei, the same 65,000-gas transfer burns $1.17 \times 10^{-3}$ ether and pays that validator $1.3 \times 10^{-4}$ ether.

> [!DEEPER] Going deeper
> Since the Berlin upgrade (EIP-2929) the first access to a storage slot within a transaction costs an extra 2,100 gas as a "cold" access, and the price of updating a nonzero slot was lowered to 2,900, so a first update still totals $2{,}900 + 2{,}100 = 5{,}000$. A first write into an empty slot now costs $20{,}000 + 2{,}100 = 22{,}100$. The toy meter leaves these warm and cold rules out, along with the refunds the EVM pays for clearing a slot back to zero.

<Quiz id="q5" />

<Quiz id="q6" />

## Why Ethereum's state needs a different tree {#why-trie}

Every Ethereum block header commits to the entire state with one hash, so that anyone holding the header, such as a phone wallet that stores headers but not the state (a light client), can check any account against it. The state is large, with hundreds of millions of accounts and contracts that hold thousands of storage slots or more. It is sparse, because addresses are 160-bit numbers and almost all of them are unused. And it changes in every block.

A Merkle tree over a sorted list of accounts commits to one snapshot, but inserting an account shifts every account after it and much of the tree must be rehashed. The state needs a tree in which a key's place depends only on the key, so that an update rehashes one path from the root.

## The Merkle-Patricia trie {#mpt}

Ethereum's answer is the modified Merkle-Patricia trie, a radix trie, which branches on successive digits of the key, combined with Merkle hashing. Keys are read as strings of nibbles, 4-bit digits written in hex. In the state trie and in each storage trie the key is hashed first, $\mathrm{Keccak256}(\mathit{address})$ or $\mathrm{Keccak256}(\mathit{slot})$, so every path is 64 nibbles long and keys spread evenly, which keeps the trie shallow however the addresses were chosen. The transaction and receipt tries of a block are keyed by the RLP encoding of each item's index and are not hashed.

> [!DEFINITION] Nodes of the trie
> - A **branch** node has 17 items: one child reference for each of the 16 nibble values and a value slot for a key that ends at that node.
> - An **extension** node is a pair (shared path, child reference). It stands in for a run of branch nodes that each have a single child.
> - A **leaf** node is a pair (remaining path, value).
>
> A node is serialised with RLP and referred to by the Keccak-256 hash of its encoding, and the database stores each node under that hash. The root hash is the hash of the top node. A node whose encoding is shorter than 32 bytes is embedded directly in its parent, since its hash would be longer than the node.

Figure 4 shows a trie with three short keys, 0a71d, 0a782 and bf3, kept short so the picture stays readable. The root is a branch. Its slot 0 leads to an extension with path a7, because both keys that start with 0 continue with a7. The extension leads to a second branch, whose slot 1 holds a leaf with remaining path d and whose slot 8 holds a leaf with path 2. The root's slot b holds a leaf with path f3. Reading down each path rebuilds its key: $0 + \mathrm{a7} + 1 + \mathrm{d}$ gives 0a71d, $0 + \mathrm{a7} + 8 + 2$ gives 0a782, and $\mathrm{b} + \mathrm{f3}$ gives bf3.

![A root branch drawn as 17 cells, 0 to f and v, with cells 0 and b in use. Cell 0 leads to an extension with path a7, then to a branch whose cells 1 and 8 lead to leaves with paths d and 2 and values v1 and v2. Root cell b leads to a leaf with path f3 and value v3.](figures/mpt-example.svg)

*Figure 4. A Merkle-Patricia trie for three keys: one extension, two branches and three leaves.*

The heart of a trie builder is short. It takes a list of (path, value) pairs, makes a leaf when one pair is left, an extension when every path shares a prefix, and a branch otherwise. A helper `ref` turns each child into the reference its parent stores, the encoding itself when it is short and its Keccak-256 hash otherwise.

```python id="mpt-core"
def hex_prefix(nibbles, leaf):           # flag nibble: 2 for a leaf, +1 for an odd length
    flag = 2 * leaf + len(nibbles) % 2
    nib = [flag] + ([] if len(nibbles) % 2 else [0]) + list(nibbles)
    return bytes(16 * nib[i] + nib[i + 1] for i in range(0, len(nib), 2))


def build(items, db):                    # items: (nibble tuple, value) pairs; returns a node
    if len(items) == 1:
        (path, value), = items
        return [hex_prefix(path, True), value]                       # leaf
    common = items[0][0]
    for p, _ in items:
        while p[:len(common)] != common:
            common = common[:-1]
    if common:
        rest = [(p[len(common):], v) for p, v in items]
        return [hex_prefix(common, False), ref(build(rest, db), db)]  # extension
    slots = [b""] * 17                                               # branch
    for nib in range(16):
        sub = [(p[1:], v) for p, v in items if p and p[0] == nib]
        if sub:
            slots[nib] = ref(build(sub, db), db)
    slots[16] = next((v for p, v in items if not p), b"")
    return slots
```

```text output-of="mpt"
empty trie root: 56e81f171bcc55a6 True
puppy trie root: 5991bb8c6514148a True
stored nodes: 1 | root node 53 bytes | extension a7: 00a7 | leaf f3: 20f3 | leaf d: 3d | leaf 2: 32
4096 accounts: root branch 532 bytes; proofs have 4 to 7 nodes,
  mean 4.74 nodes and 1608 bytes
forged proof: rejected
```

The program checks itself first. The empty trie has the root that every EOA stores, and a four-key trie from Ethereum's own test suite has its published root. In the example of Figure 4 every node is shorter than 32 bytes, so the database holds only the 53-byte root node, with the rest of the trie embedded in it. The last three lines come from a trie of 4,096 accounts and are explained in the [section on proofs](#proofs).

<details><summary>Full program</summary>

```python title="mpt.py"
# A modified Merkle-Patricia trie as in the Ethereum Yellow Paper (appendices C and D),
# for learning. Real clients use a tested library; this one only builds, proves and verifies.
import rlp
from keccak import keccak256


def hex_prefix(nibbles, leaf):           # flag nibble: 2 for a leaf, +1 for an odd length
    flag = 2 * leaf + len(nibbles) % 2
    nib = [flag] + ([] if len(nibbles) % 2 else [0]) + list(nibbles)
    return bytes(16 * nib[i] + nib[i + 1] for i in range(0, len(nib), 2))


def build(items, db):                    # items: (nibble tuple, value) pairs; returns a node
    if len(items) == 1:
        (path, value), = items
        return [hex_prefix(path, True), value]                       # leaf
    common = items[0][0]
    for p, _ in items:
        while p[:len(common)] != common:
            common = common[:-1]
    if common:
        rest = [(p[len(common):], v) for p, v in items]
        return [hex_prefix(common, False), ref(build(rest, db), db)]  # extension
    slots = [b""] * 17                                               # branch
    for nib in range(16):
        sub = [(p[1:], v) for p, v in items if p and p[0] == nib]
        if sub:
            slots[nib] = ref(build(sub, db), db)
    slots[16] = next((v for p, v in items if not p), b"")
    return slots


def ref(node, db):                       # short nodes are embedded, others named by hash
    enc = rlp.encode(node)
    if len(enc) < 32:
        return rlp.Raw(enc)
    db[keccak256(enc)] = enc
    return keccak256(enc)


def trie(items):                         # returns (root hash, database of hashed nodes)
    db = {}
    enc = rlp.encode(build(items, db) if items else b"")
    db[keccak256(enc)] = enc
    return keccak256(enc), db


def unhex_prefix(b):
    nib = [n for byte in b for n in (byte >> 4, byte & 15)]
    return nib[1 if nib[0] & 1 else 2:], nib[0] >= 2


def lookup(db, root, key, seen):         # walk from the root; record every node fetched
    seen.append(db[root])
    node, path = rlp.decode(db[root]), list(key)
    while True:
        if len(node) == 17:
            if not path:
                return node[16]
            child, path = node[path[0]], path[1:]
        else:
            nibs, leaf = unhex_prefix(node[0])
            if leaf:
                return node[1] if nibs == path else None
            if path[:len(nibs)] != nibs:
                return None
            child, path = node[1], path[len(nibs):]
        if child == b"":
            return None
        if isinstance(child, bytes):
            seen.append(db[child])
            child = rlp.decode(db[child])
        node = child


def verify(root, key, proof):            # a light client: only the root and the proof
    try:
        return lookup({keccak256(n): n for n in proof}, root, key, [])
    except KeyError:
        return "rejected"


def nibbles(b):
    return tuple(n for byte in b for n in (byte >> 4, byte & 15))


EMPTY_ROOT = keccak256(rlp.encode(b""))
EMPTY_CODE = keccak256(b"")
print("empty trie root:", EMPTY_ROOT.hex()[:16], EMPTY_ROOT.hex().startswith("56e81f171bcc55a6"))
puppy = [(nibbles(k.encode()), v.encode()) for k, v in
         [("do", "verb"), ("dog", "puppy"), ("doge", "coin"), ("horse", "stallion")]]
r, _ = trie(puppy)                       # a published test trie of the Ethereum test suite
print("puppy trie root:", r.hex()[:16], r.hex().startswith("5991bb8c6514148a"))

ex = [((0, 10, 7, 1, 13), b"v1"), ((0, 10, 7, 8, 2), b"v2"), ((11, 15, 3), b"v3")]
r, db = trie(ex)
top = rlp.decode(db[r])                  # one stored node: every child is short and embedded
ext, low = top[0], top[0][1]
print("stored nodes:", len(db), "| root node", len(db[r]), "bytes | extension a7:", ext[0].hex(),
      "| leaf f3:", top[11][0].hex(), "| leaf d:", low[1][0].hex(), "| leaf 2:", low[8][0].hex())

N = 4096                                 # accounts in a secure trie: key = Keccak-256(address)
accounts = [(nibbles(keccak256(i.to_bytes(20, "big"))),
             rlp.encode([i % 7, 10**18 + i, EMPTY_ROOT, EMPTY_CODE])) for i in range(N)]
root, db = trie(accounts)
sizes, depths = [], []
for i in range(0, N, 16):
    seen = []
    assert lookup(db, root, accounts[i][0], seen) == accounts[i][1] == verify(root, accounts[i][0], seen)
    sizes.append(sum(map(len, seen)))
    depths.append(len(seen))
print(f"{N} accounts: root branch {len(db[root])} bytes; proofs have {min(depths)} to {max(depths)} nodes,")
print(f"  mean {sum(depths) / len(depths):.2f} nodes and {sum(sizes) / len(sizes):.0f} bytes")
seen = []
lookup(db, root, accounts[5][0], seen)
forged = seen[-1].replace(b"\x0d\xe0\xb6\xb3", b"\x0d\xe0\xb6\xb4")   # raise the balance
assert forged != seen[-1]
seen[-1] = forged
print("forged proof:", verify(root, accounts[5][0], seen))
```

</details>

## Hex-prefix encoding {#hex-prefix}

A leaf and an extension are both two-item lists whose first item is a path. Stored as plain nibbles, a leaf and an extension with the same path would serialise to the same bytes, and a path with an odd number of nibbles would not fill whole bytes. Hex-prefix encoding solves both problems with one flag nibble in front of the path:

| Flag nibble | Node | Path length |
|---|---|---|
| 0 | extension | even |
| 1 | extension | odd |
| 2 | leaf | even |
| 3 | leaf | odd |

So the flag is 2 for a leaf plus 1 for an odd length. An odd path becomes a whole number of bytes with the flag in front, and an even path gets a zero nibble of padding after the flag. In Figure 4 the extension path a7 is even and becomes the bytes 00 a7, the leaf path f3 becomes 20 f3, the odd leaf path d becomes 3d, and the leaf path 2 becomes 32. These are the bytes the program printed.

The flag is domain separation. A leaf and an extension with the same path now encode differently and so hash differently. Without it, a dishonest server could present a leaf's encoding to a light client as an extension, claiming that the path continues to some further node of its choosing, and the hashes would still check. With the flag, such a proof needs a Keccak-256 collision.

<Quiz id="q7" />

## Roots, proofs and light clients {#proofs}

A block header carries three trie roots. The stateRoot belongs to the account trie, which persists and changes a little in every block. The transactionsRoot and receiptsRoot belong to tries of the block's own transactions and their receipts, built afresh for each block. Later upgrades added other commitments to the header, the withdrawalsRoot of EIP-4895 (the Shanghai upgrade of April 2023) and the requestsHash of EIP-7685, but the three Merkle-Patricia roots remain. Each account's storageRoot is in turn the root of its own storage trie.

To prove an account's contents, a server sends the nodes on the path from the state root down to that account's leaf. A light client that trusts only a header checks that the first node hashes to the stateRoot, finds the next node's hash at the position of the key's next nibble, checks that node, and so on down to the leaf, which holds the RLP-encoded account. Ethereum nodes return such proofs through the `eth_getProof` call of EIP-1186, together with storage proofs for chosen slots of the account.

With $10^8$ accounts spread evenly the trie is about

$$
\log_{16} 10^8 = \frac{8}{\log_{10} 16} \approx 6.64
$$

levels deep, so a proof crosses about seven nodes. A full branch holds 16 hashes of 32 bytes, each RLP-encoded in 33 bytes, plus one byte for the empty value slot and a 3-byte list header, $16 \times 33 + 1 + 3 = 532$ bytes. Seven full branches would take $7 \times 532 = 3{,}724$ bytes, so an account proof runs to a few kilobytes, and a storage proof adds a second walk through the contract's storage trie. A binary Merkle proof over $10^8$ items would carry one 32-byte sibling for each of about 27 levels, 864 bytes. The trie's 16-way branching makes it shallow, but every level of a proof carries up to 15 sibling hashes.

The program measured this on 4,096 accounts, where $\log_{16} 4096 = 3$. The root branch is the full 532 bytes, the proofs it checked had 4 to 7 nodes, 4.74 on average, and they averaged 1,608 bytes. Raising one balance inside a proof makes verification fail, because the altered leaf no longer hashes to the value its parent holds.

<Quiz id="q8" />

## Stateless clients and Verkle trees {#stateless}

To check a block today a validator must hold the whole state. Statelessness moves that burden to the block builder, who has the state anyway: the builder attaches a witness, the nodes the block touches together with their proofs against the previous state root, and a stateless client executes the block using only the witness. Ethereum's roadmap treats this as a precondition for validators on ordinary hardware.

Merkle-Patricia witnesses are large. At about 3 KB per touched account, a block that touches 1,000 accounts needs a witness of about 3 MB, even though accounts whose paths share upper nodes need each shared node only once.

A Verkle tree, a name Kuszmaul coined in 2018 from "vector commitment" and "Merkle", replaces the hash in each inner node with a vector commitment to its children: a short value that can be opened at one position with a short proof, without sending the siblings. EIP-6800 proposed a Verkle tree of width 256 with Pedersen commitments and inner-product openings over the Bandersnatch curve; [KZG commitments](/snarks-plonk-and-starks#kzg) are the other common choice. A proof carries one commitment per level, and the openings for many positions can be merged into one, so witnesses shrink by a large factor. A newer proposal, EIP-7864, keeps a binary hash tree and proves its openings with [STARKs](/snarks-plonk-and-starks#starks). As of December 2026 neither design is live on mainnet, and the roadmap has moved from Verkle toward the binary tree.

## A last exercise: checking a proof by hand {#exercise}

A light client holds a header with state root $r$. A server sends a proof of four nodes for an account whose hashed key begins with the nibbles 3, a, 7, c, 5: a branch, an extension whose encoded path is the two bytes 1a 7c, another branch, and a leaf. Which nibbles of the key does each node consume, how many nibbles does the leaf's path hold, and what must the client check at each step?

> [!SOLUTION] Show solution
> 1. The root branch consumes nibble 3. The client checks that the Keccak-256 hash of the first node is $r$ and reads the hash $h_2$ stored in slot 3.
> 2. The extension's first nibble is the flag 1, an extension with an odd path, so its path is a, 7, c with no padding. The client checks that the second node hashes to $h_2$ and that the key's next three nibbles are a, 7, c, then takes the child hash $h_3$.
> 3. The second branch consumes nibble 5. The client checks that the third node hashes to $h_3$ and reads $h_4$ from slot 5.
> 4. The leaf holds the rest of the 64-nibble key,
>
>    $$
>    64 - 1 - 3 - 1 = 59
>    $$
>
>    nibbles, an odd number, so its encoded path starts with flag 3 and fills $(1 + 59)/2 = 30$ bytes. The client checks that the leaf hashes to $h_4$ and that its path equals the remaining 59 nibbles, then decodes the account from the leaf's value.
>
> Any failed check means the proof is rejected; a server cannot pass one without a Keccak-256 collision.

The next chapter, [proof of stake, VRFs, rollups and MEV](/proof-of-stake-rollups-and-mev), replaces proof of work with votes from staked validators and uses these state roots to move execution off the main chain.
