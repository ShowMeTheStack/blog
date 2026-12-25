---
title: "Proof of Stake, VRFs, Rollups and MEV"
slug: "proof-of-stake-rollups-and-mev"
date: "2026-12-24"
updated: "2026-12-24"
description: "How proof-of-stake chains finalise blocks and catch cheating validators, how verifiable random functions pick leaders, how aggregation, rollups and data availability scale a chain, and what account abstraction, on-chain privacy and maximal extractable value add."
tags: [cryptography, blockchain, proof-of-stake, casper-ffg, tendermint, slashing, vrf, ecvrf, bls-aggregation, rollups, data-availability, account-abstraction, privacy, mev]
series: "cryptography"
series_order: 73
teaches: [crypto-proof-of-stake, crypto-casper-ffg, crypto-slashing-conditions, crypto-accountable-safety, crypto-tendermint, crypto-gasper, crypto-long-range-attack, crypto-weak-subjectivity, crypto-vrf, crypto-ecvrf, crypto-vrf-leader-election, crypto-randao, crypto-attestation-aggregation, crypto-optimistic-rollups, crypto-fraud-proof-bisection, crypto-zk-rollups, crypto-data-availability, crypto-blobs, crypto-validium-and-volition, crypto-account-abstraction, crypto-erc-4337, crypto-confidential-transactions-on-chain, crypto-mimblewimble, crypto-mixers-and-nullifiers, crypto-shielded-pools, crypto-mev, crypto-sandwich-attack, crypto-proposer-builder-separation, crypto-encrypted-mempools]
mentions: [crypto-pedersen-commitment, crypto-range-proofs, crypto-bulletproofs, bls-signatures, crypto-bls-aggregation, crypto-rogue-key-attack, crypto-proof-of-possession, crypto-chaum-pedersen, crypto-fiat-shamir, crypto-hash-to-curve, crypto-snarks, crypto-starks, crypto-kzg-commitments, crypto-time-lock-puzzles, crypto-merkle-trees, crypto-prf, hash-based-signatures]
prerequisites: [pseudorandomness, commitments-and-zero-knowledge-proofs, sigma-protocols-and-bulletproofs, snarks-plonk-and-starks, pairings-and-bls-signatures, hash-chains-merkle-trees-and-proof-of-work, bitcoin-script-ethereum-and-merkle-patricia-tries]
merged_from: []
---

Bitcoin chooses who writes the next block by a hashing lottery and pays for it in electricity. Proof of stake runs the lottery on locked-up coins instead, and the cryptography underneath changes with it: signed votes become evidence against their signers, verifiable random functions pick leaders nobody can predict, and aggregate signatures fit hundreds of thousands of votes into the chain. After Casper FFG, Gasper and Tendermint, the chapter turns to what is built on top: rollups and their data, programmable accounts, private payments, and the value that whoever orders transactions can extract.

**Prerequisites:** [proof of work](/hash-chains-merkle-trees-and-proof-of-work), [Ethereum accounts](/bitcoin-script-ethereum-and-merkle-patricia-tries), [BLS signatures](/pairings-and-bls-signatures), [Pedersen commitments](/commitments-and-zero-knowledge-proofs#pedersen), [range proofs](/sigma-protocols-and-bulletproofs#why-range) and [SNARKs](/snarks-plonk-and-starks).

## Staking instead of hashing {#stake}

Proof of work makes rewriting history expensive by tying every block to computation, and the bill is large: at its peak Bitcoin mining used about as much electricity a year as a mid-sized country such as the Netherlands or Argentina, roughly 100 to 200 terawatt-hours by the Cambridge Bitcoin Electricity Consumption Index. An attacker has to overcome the cost of acquiring most of the hash power, hardware and energy together.

In **proof of stake**, the right to propose and vote on blocks comes from coins that a **validator** locks in a deposit. Twice the stake means twice the chance of being chosen and twice the rewards. Misbehaviour provable from signed messages, such as signing two conflicting blocks, is punished by **slashing**: the protocol burns part of the deposit and removes the validator from the active set. The deterrent becomes the stake an attacker would forfeit.

Three primitives take over from hash puzzles: signatures, since two conflicting signed votes prove guilt; verifiable random functions, which pick unpredictable proposers; and aggregate signatures, which compress a committee's votes into one.

## Casper FFG: justified and finalised checkpoints {#casper}

Casper the Friendly Finality Gadget (FFG), by Vitalik Buterin and Virgil Griffith (2017), adds explicit finality on top of any rule for growing the chain. That rule, the **fork choice**, can stay a heuristic such as the longest chain, while Casper decides by signed agreement which blocks can no longer be reverted.

Time is divided into **epochs**, and the block at the start of an epoch is a **checkpoint**. Each validator votes for a **link** $s \to t$ from a source checkpoint $s$ to a later target checkpoint $t$ that descends from it. A **supermajority link** is one voted for by validators holding at least two-thirds of the total stake.

> [!DEFINITION] Justified and finalised
> - The genesis checkpoint is justified and finalised. A checkpoint $t$ becomes **justified** when a supermajority link $s \to t$ leaves a justified checkpoint $s$.
> - A justified checkpoint $s$ becomes **finalised** when a supermajority link goes from $s$ to its direct child checkpoint, the next checkpoint on the same branch.

Justification moves to the target of a link; the source must already be justified. Finality needs two consecutive justified checkpoints joined by a supermajority link.

The program applies these rules to nine validators, A to I, with one unit of stake each, so a supermajority is 6 votes. All nine vote g → b1. A to F then extend one branch through b2 and b3, and D to I a rival branch through c2 and c3, so D, E and F vote on both branches.

```python title="ffg.py"
# Casper FFG on a toy checkpoint tree (for learning; real clients follow the consensus specs).
parent = {"b1": "g", "b2": "b1", "b3": "b2", "c2": "b1", "c3": "c2"}
epoch = {"g": 0, "b1": 1, "b2": 2, "b3": 3, "c2": 2, "c3": 3, "e1": 1, "e2": 2, "e4": 4, "e5": 5}
N = 9                                        # validators A to I, one unit of stake each
votes = {v: [("g", "b1")] for v in "ABCDEFGHI"}
for v in "ABCDEF":
    votes[v] += [("b1", "b2"), ("b2", "b3")]
for v in "DEFGHI":
    votes[v] += [("b1", "c2"), ("c2", "c3")]


def link(s, t):                              # do at least 2/3 of the stake vote s -> t?
    return 3 * sum((s, t) in vs for vs in votes.values()) >= 2 * N


order = sorted(epoch, key=lambda c: (epoch[c], c))
justified = {"g"}
for t in order:                              # checkpoints in epoch order
    justified |= {t} if any(link(s, t) for s in justified) else set()
finalised = {s for t, s in parent.items() if s in justified and link(s, t)}
print("justified:", *[c for c in order if c in justified])
print("finalised:", *[c for c in order if c in finalised])


def slashable(a, b):                         # two votes (source, target) by one validator
    (s1, t1), (s2, t2) = [(epoch[s], epoch[t]) for s, t in (a, b)]
    return (a != b and t1 == t2) or (s1 < s2 and t2 < t1) or (s2 < s1 and t1 < t2)


guilty = [v for v, vs in votes.items() if any(slashable(a, b) for a in vs for b in vs)]
print(f"slashable: {' '.join(guilty)} ({len(guilty)} of {N})")
print("surround, votes (1,5) and (2,4):", slashable(("e1", "e5"), ("e2", "e4")))
print("chain, votes (1,2) and (2,3):", slashable(("b1", "b2"), ("b2", "b3")))
```

```text id="ffg-out"
justified: g b1 b2 c2 b3 c3
finalised: g b1 b2 c2
slashable: D E F (3 of 9)
surround, votes (1,5) and (2,4): True
chain, votes (1,2) and (2,3): False
```

Each branch has a supermajority at every step, so the conflicting checkpoints b2 and c2 are both finalised. Casper cannot stop this when a third of the stake misbehaves; it guarantees that the misbehaviour shows in signed messages, which the last three lines check.

![Checkpoints g, b1, b2, b3 over epochs 0 to 3, and a rival branch c2, c3 from b1. The link g to b1 has 9 of 9 votes; every later link has 6 of 9, from A to F above and D to I below. g, b1, b2 and c2 are finalised; b3 and c3 are justified only.](figures/ffg-checkpoints.svg)

*Figure 1. The program's checkpoint tree, with b2 and c2 both finalised.*

<Quiz id="q1" />

## Slashing and accountable safety {#slashing}

Casper names two pairs of votes that no honest validator signs. Write a vote as the epochs $(s, t)$ of its source and target.

> [!DEFINITION] Slashing conditions
> - **Double vote:** two different votes with the same target epoch.
> - **Surround vote:** votes $(s_1, t_1)$ and $(s_2, t_2)$ with $s_1 < s_2$ and $t_2 < t_1$, so that one vote's span lies inside the other's.

D, E and F each voted (1, 2) for b2 and (1, 2) for c2, a double vote. The votes (1, 5) and (2, 4) form a surround, while (1, 2) followed by (2, 3) is the honest pattern. On Ethereum a vote travels in an attestation (defined with Gasper below), and the double-vote rule compares attestations by target epoch; a proposer is slashed for two different blocks in one slot, a 12-second window.

![Votes drawn as spans on an epoch axis from 0 to 6: (1,5) around (2,4) is a surround vote; two (1,2) votes for b2 and c2 are a double vote; (1,2) then (2,3) is allowed.](figures/surround.svg)

*Figure 2. The two slashing conditions and the honest pattern.*

Anyone holding two such signed votes can submit them; the validator is forced out and part of its stake is burned. The first penalty is small, 1/4096 of the effective balance (the stake the protocol counts for the validator) since the Pectra upgrade of 7 May 2025. A **correlation penalty** follows, three times the fraction of all stake slashed within roughly 18 days on either side, capped at the whole balance. An isolated mistake costs little, and an attack by a third of the stake loses everything.

> [!THEOREM] Accountable safety
> If two conflicting checkpoints are both finalised, then validators holding at least one-third of the total stake have violated a slashing condition.

Each finalisation rests on supermajority links, each signed by at least $2/3$ of the stake, and two such sets share at least

$$
\tfrac{2}{3} + \tfrac{2}{3} - 1 = \tfrac{1}{3}
$$

of it. The case analysis below shows that each validator in the shared part signed a double or surround vote. In the program the shared part is D, E and F, 3 of 9.

> [!DEEPER] Going deeper
> **The case analysis.** Let $a$ be finalised in epoch $h$, with its supermajority link $a \to a'$ into epoch $h + 1$, and let $b$ be a conflicting finalised checkpoint at a later epoch. Follow the justified checkpoints on $b$'s branch from genesis and take the first one, $b_i$, whose epoch is above $h$, justified by a link $b_{i-1} \to b_i$. If $b_i$ is in epoch $h + 1$, that link and $a \to a'$ have the same target epoch: a double vote. If $b_{i-1}$ is in epoch $h$, the links that justify $b_{i-1}$ and $a$ share a target epoch: again a double vote. Otherwise $b_{i-1}$ lies below $h$ and $b_i$ above $h + 1$, so $b_{i-1} \to b_i$ surrounds $a \to a'$. In each case two supermajority links conflict, and their signers overlap in a third of the stake.
>
> **Penalty history.** The initial penalty was 1/128 of the effective balance at the launch of the beacon chain, Ethereum's proof-of-stake consensus layer, 1/64 after the Altair upgrade, 1/32 after Bellatrix and 1/4096 since Electra, the consensus half of Pectra. The correlation multiplier rose from 1 to 2 with Altair and to 3 with Bellatrix. The specification records each slashed balance for 8192 epochs and applies the correlation penalty halfway through, which is where the 18 days on either side come from. Penalties for duties missed while a slashed validator waits to exit come on top.

<Quiz id="q2" />

## Tendermint and Gasper {#tendermint-gasper}

**Tendermint**, by Ethan Buchman, Jae Kwon and Zarko Milosevic (2018), is a classical Byzantine fault tolerant protocol in which a block is final the moment it is committed. Stake sets each validator's voting power, which is how it resists fake identities.

Each block height runs in rounds. A proposer, chosen in turn by voting power, broadcasts a block, and validators broadcast signed **prevotes** for it. A validator that sees prevotes from more than two-thirds of the voting power broadcasts a signed **precommit**, and a block with precommits from more than two-thirds is committed. Reverting it would need at least a third of the stake to sign conflicting precommits, which is slashable. If a round fails, say because the proposer is offline, the next round has the next proposer.

When the network splits so that no side holds more than two-thirds, Tendermint halts instead of producing two histories, choosing safety over liveness. Tendermint and its successor CometBFT run the Cosmos ecosystem, and they ran the BNB Beacon Chain until its retirement in 2024.

Ethereum chose the opposite trade-off with **Gasper** (Buterin and others, 2020), which combines Casper FFG with the fork choice rule LMD GHOST (latest message driven, greedy heaviest observed subtree): at every fork, follow the subtree carrying the most stake in validators' latest votes. One message, the **attestation**, serves both, naming a head block for LMD GHOST and a source and target checkpoint for FFG.

In the consensus specification a slot lasts 12 seconds and an epoch has 32 slots:

$$
32 \times 12\ \text{s} = 384\ \text{s} = 6.4\ \text{minutes}.
$$

Finality typically takes two epochs, $2 \times 6.4 = 12.8$ minutes. If more than a third of the stake goes offline, Ethereum keeps producing blocks through LMD GHOST while finality stalls, and an **inactivity leak** drains the absent validators' stake until the rest again hold two-thirds. Tendermint in the same situation halts.

<Quiz id="q3" />

## Long-range attacks and weak subjectivity {#weak-subjectivity}

Slashing works only while the guilty stake is deposited, but validators can withdraw and their old keys still sign. A group that once held most of the stake can sign an alternative history branching off far in the past. A new node, or one offline since before the branch point, sees two validly signed chains and cannot tell which is real. The attack is free, since no deposit is left to slash; in proof of work it would mean redoing all the work since the branch point.

Proof of stake answers with **weak subjectivity**: a joining node obtains a recent checkpoint from a source it trusts outside the protocol, such as a friend, a block explorer or its client software, and rejects any chain without it. The checkpoint must be recent enough that anyone able to sign a rival history is still slashable. Exits are rate-limited, so the window is chosen such that at most a small fraction of the stake, 10% in the specification's analysis, can leave within it, currently about 3,533 epochs:

$$
3533 \times 384\ \text{s} \approx 15.7\ \text{days}.
$$

This is a trust assumption that proof of work does not need: a node away longer than the window must be told where the real chain is.

<Quiz id="q4" />

## Verifiable random functions {#vrf}

Choosing each slot's proposer should be proportional to stake, checkable, and unpredictable, so that nobody can find the next proposer early and knock it offline. Letting the smallest hash of a public seed and each public key win is fair and checkable, but anyone can compute every hash in advance and knows whom to attack.

A **verifiable random function** (VRF), introduced by Silvio Micali, Michael Rabin and Salil Vadhan in 1999, keeps its output secret until the owner reveals it. It is the public-key counterpart of a [pseudorandom function](/pseudorandomness#prf): only the secret-key holder can evaluate it, and anyone with the public key can check the result.

> [!DEFINITION] Verifiable random function
> - $\mathsf{KeyGen}() \to (sk, pk)$.
> - $\mathsf{Eval}(sk, x) \to (y, \pi)$, an $\ell$-bit output $y$ and a proof $\pi$.
> - $\mathsf{Verify}(pk, x, y, \pi)$ accepts or rejects.
>
> **Uniqueness:** for each $pk$ and $x$, only one $y$ has a proof that verifies. **Pseudorandomness:** without $sk$, $y$ looks uniformly random, even to someone who knows $pk$ and has seen outputs and proofs on other inputs of their choice. **Provability:** an honest proof always verifies.

Uniqueness prevents grinding. ECDSA and Schnorr signatures use a fresh random nonce, so a validator using them as a VRF could sign many times and keep whichever signature hashes best.

**ECVRF.** RFC 9381 (2023), an Informational document of the IRTF's Crypto Forum Research Group, specifies the elliptic-curve VRF in use today. With secret scalar $x$, base point $B$ and public key $Y = xB$, the prover

1. hashes the public key and input to a curve point $H$;
2. computes $\Gamma = xH$;
3. proves that $\log_B Y = \log_H \Gamma$ with a [Chaum-Pedersen proof](/sigma-protocols-and-bulletproofs#chaum-pedersen) made non-interactive by Fiat-Shamir: a nonce $k$, a 16-byte challenge $c$ hashed from $Y, H, \Gamma, kB, kH$, and $s = k + cx \bmod q$;
4. outputs $\pi = (\Gamma, c, s)$ and $y = \mathrm{Hash}(8\Gamma)$, where 8 is the cofactor of edwards25519.

The verifier recomputes $H$, forms $U = sB - cY$ and $V = sH - c\Gamma$, which equal $kB$ and $kH$ for an honest proof, and accepts if they hash to the challenge $c$. The input fixes $H$ and the key fixes $\Gamma$, so $y$ is unique; without $x$, $\Gamma$ is a Diffie-Hellman value and looks random.

Here is the proving part of a toy implementation of the suite ECVRF-EDWARDS25519-SHA512-TAI, written from the RFC. As in Ed25519, the nonce comes from the secret key and $H$, so proving is deterministic.

```python id="ecvrf-prove"
def encode_to_curve(pk, alpha):              # try-and-increment
    for ctr in range(256):
        H = decode(sha512(SUITE, b"\x01", pk, alpha, bytes([ctr]), b"\x00")[:32])
        if H is not None:
            return mul(8, H)                 # clear the cofactor 8


def challenge(*points):                      # 16-byte Fiat-Shamir challenge
    c = sha512(SUITE, b"\x02", *[encode(p) for p in points], b"\x00")
    return int.from_bytes(c[:16], "little")


def prove(sk, alpha):
    x = secret_scalar(sk)
    pk = encode(mul(x, BASE))
    H = encode_to_curve(pk, alpha)
    gamma = mul(x, H)                        # the VRF value, before hashing
    k = int.from_bytes(sha512(sha512(sk)[32:], encode(H)), "little") % Q
    c = challenge(mul(x, BASE), H, gamma, mul(k, BASE), mul(k, H))
    s = (k + c * x) % Q
    return encode(gamma) + c.to_bytes(16, "little") + s.to_bytes(32, "little")
```

<details><summary>Full program: ECVRF, the RFC 9381 test vectors and a leader election</summary>

```python title="ecvrf.py"
# ECVRF-EDWARDS25519-SHA512-TAI from RFC 9381, checked against the RFC's
# own test vectors, then used to pick leaders. For learning only; real
# systems use a vetted library.
import hashlib
from ed25519 import BASE, Q, add, decode, encode, mul, neg

SUITE = b"\x03"


def sha512(*parts):
    return hashlib.sha512(b"".join(parts)).digest()


def secret_scalar(sk):                       # RFC 8032 key derivation
    h = bytearray(sha512(sk)[:32])
    h[0] &= 248
    h[31] = (h[31] & 127) | 64
    return int.from_bytes(h, "little")


def encode_to_curve(pk, alpha):              # try-and-increment
    for ctr in range(256):
        H = decode(sha512(SUITE, b"\x01", pk, alpha, bytes([ctr]), b"\x00")[:32])
        if H is not None:
            return mul(8, H)                 # clear the cofactor 8


def challenge(*points):                      # 16-byte Fiat-Shamir challenge
    c = sha512(SUITE, b"\x02", *[encode(p) for p in points], b"\x00")
    return int.from_bytes(c[:16], "little")


def prove(sk, alpha):
    x = secret_scalar(sk)
    pk = encode(mul(x, BASE))
    H = encode_to_curve(pk, alpha)
    gamma = mul(x, H)                        # the VRF value, before hashing
    k = int.from_bytes(sha512(sha512(sk)[32:], encode(H)), "little") % Q
    c = challenge(mul(x, BASE), H, gamma, mul(k, BASE), mul(k, H))
    s = (k + c * x) % Q
    return encode(gamma) + c.to_bytes(16, "little") + s.to_bytes(32, "little")


def proof_to_hash(pi):
    return sha512(SUITE, b"\x03", encode(mul(8, decode(pi[:32]))), b"\x00")


def verify(pk, alpha, pi):
    Y, gamma = decode(pk), decode(pi[:32])
    c, s = int.from_bytes(pi[32:48], "little"), int.from_bytes(pi[48:], "little")
    if Y is None or gamma is None or s >= Q:
        return None
    H = encode_to_curve(pk, alpha)
    U = add(mul(s, BASE), neg(mul(c, Y)))    # s*B - c*Y equals k*B for an honest proof
    V = add(mul(s, H), neg(mul(c, gamma)))   # s*H - c*Gamma equals k*H
    return proof_to_hash(pi) if challenge(Y, H, gamma, U, V) == c else None


# RFC 9381 Appendix B.3, Examples 16, 17 and 18: (SK, alpha, start of pi, start of beta)
VECTORS = [
    ("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60", "", "8657106690b55262", "90cf1df3b703cce5"),
    ("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb", "72", "f3141cd382dc4290", "eb4440665d3891d6"),
    ("c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7", "af82", "9bc0f79119cc5604", "645427e5d00c62a2"),
]
FULL_PI16 = ("8657106690b5526245a92b003bb079ccd1a92130477671f6fc01ad16f26f723f26f8a57ccaed74ee1b190bed1f479d97"
             "27d2d0f9b005a6e456a35d4fb0daab1268a1b0db10836d9826a528ca76567805")
FULL_BETA16 = ("90cf1df3b703cce59e2a35b925d411164068269d7b2d29f3301c03dd757876ff66b71dda49d2de59d03450451af0267"
               "98e8f81cd2e333de5cdf4f3e140fdd8ae")
for n, (sk, alpha, pi_start, beta_start) in enumerate(VECTORS, 16):
    sk, alpha = bytes.fromhex(sk), bytes.fromhex(alpha)
    pk = encode(mul(secret_scalar(sk), BASE))
    pi = prove(sk, alpha)
    beta = verify(pk, alpha, pi)
    ok = pi.hex().startswith(pi_start) and beta is not None and beta.hex().startswith(beta_start)
    if n == 16:
        ok = ok and pi.hex() == FULL_PI16 and beta.hex() == FULL_BETA16
    print(f"RFC 9381 example {n}: proof {len(pi)} bytes, output {len(beta)} bytes, matches: {ok}")

pi = prove(bytes.fromhex(VECTORS[0][0]), b"")
pk = encode(mul(secret_scalar(bytes.fromhex(VECTORS[0][0])), BASE))
print("proof checked against another input:", verify(pk, b"x", pi) is not None)
forged = bytes([pi[0] ^ 1]) + pi[1:]
print("proof with one bit of Gamma flipped:", verify(pk, b"", forged) is not None)

# Leader election: stake 40, 30, 20 and 10 out of 100; validator V leads round r
# when its VRF output, read as a fraction of 2^512, is below its share of stake.
STAKES = {"ana": 40, "ben": 30, "cai": 20, "dev": 10}
TOTAL, ROUNDS = sum(STAKES.values()), 100
keys = {v: hashlib.sha256(v.encode()).digest() for v in STAKES}
counts = {0: 0, 1: 0, 2: 0}
wins = dict.fromkeys(STAKES, 0)
for r in range(ROUNDS):
    seed = hashlib.sha256(b"seed of round %d" % r).digest()
    leaders = [v for v in STAKES
               if int.from_bytes(proof_to_hash(prove(keys[v], seed)), "big") * TOTAL < STAKES[v] << 512]
    counts[min(len(leaders), 2)] += 1
    for v in leaders:
        wins[v] += 1
print(f"{ROUNDS} rounds: no leader {counts[0]}, one leader {counts[1]}, two or more {counts[2]}")
print("rounds led:", ", ".join(f"{v} {wins[v]}" for v in STAKES))
```

```python title="ed25519.py"
# The edwards25519 curve of RFC 8032 in pure Python, for learning only.
# Real systems use a vetted, constant-time library.
P = 2**255 - 19
Q = 2**252 + 27742317777372353535851937790883648493   # order of the base point
D = -121665 * pow(121666, -1, P) % P
SQRT_M1 = pow(2, (P - 1) // 4, P)
ZERO = (0, 1, 1, 0)                                    # extended coordinates X, Y, Z, T


def add(A, B):
    x1, y1, z1, t1 = A
    x2, y2, z2, t2 = B
    a, b = (y1 - x1) * (y2 - x2) % P, (y1 + x1) * (y2 + x2) % P
    c, d = 2 * t1 * t2 * D % P, 2 * z1 * z2 % P
    e, f, g, h = b - a, d - c, d + c, b + a
    return (e * f % P, g * h % P, f * g % P, e * h % P)


def mul(k, A):
    R = ZERO
    while k:
        if k & 1:
            R = add(R, A)
        A, k = add(A, A), k >> 1
    return R


def neg(A):
    x, y, z, t = A
    return (-x % P, y, z, -t % P)


def encode(A):                                         # RFC 8032 section 5.1.2
    x, y, z, _ = A
    zi = pow(z, -1, P)
    x, y = x * zi % P, y * zi % P
    return (y | (x & 1) << 255).to_bytes(32, "little")


def decode(s):                                         # RFC 8032 section 5.1.3; None if invalid
    y = int.from_bytes(s, "little")
    sign, y = y >> 255, y & ((1 << 255) - 1)
    if y >= P:
        return None
    u, v = (y * y - 1) % P, (D * y * y + 1) % P
    x = u * pow(v, 3, P) * pow(u * pow(v, 7, P), (P - 5) // 8, P) % P
    if v * x * x % P == -u % P:
        x = x * SQRT_M1 % P
    elif v * x * x % P != u:
        return None
    if x == 0 and sign:
        return None
    if x & 1 != sign:
        x = P - x
    return (x, y, 1, x * y % P)


BASE = decode((4 * pow(5, -1, P) % P).to_bytes(32, "little"))
```

</details>

**Electing leaders.** Each validator evaluates the VRF on the round's seed, such as a hash of an earlier block, and leads if its output, read as a fraction between 0 and 1, falls below a threshold set by its stake. With stakes of 40, 30, 20 and 10 units the thresholds are 0.4, 0.3, 0.2 and 0.1, so one leader is expected per round. A leader broadcasts its block with $y$ and $\pi$, and everyone verifies the proof and the threshold. Nobody learns the leader before it announces itself (unpredictability), each validator finds out alone (self-selection), and the claim can be checked (verifiability). An adversary that corrupts nodes as the protocol runs therefore cannot target the next leader in advance. Algorand (Gilad and others, 2017) pioneered this self-selection in production, and Cardano's Ouroboros Praos (David and others, 2018) is similar.

![Bars from 0 to 1 for ana (40% of the stake), ben (30%), cai (20%) and dev (10%), each shaded up to its share, with a dot at its VRF output. Only ben's dot is in the shaded part.](figures/vrf-threshold.svg)

*Figure 3. One round of self-selection with a VRF.*

Self-selection does not promise exactly one leader. In the example a round has no leader with probability

$$
0.6 \times 0.7 \times 0.8 \times 0.9 = 0.3024,
$$

exactly one with probability 0.4404 and several with probability 0.2572. The program reproduces the RFC's three test vectors for this suite, rejects two bad proofs, and runs 100 rounds:

```text id="ecvrf-out"
RFC 9381 example 16: proof 80 bytes, output 64 bytes, matches: True
RFC 9381 example 17: proof 80 bytes, output 64 bytes, matches: True
RFC 9381 example 18: proof 80 bytes, output 64 bytes, matches: True
proof checked against another input: False
proof with one bit of Gamma flipped: False
100 rounds: no leader 32, one leader 35, two or more 33
rounds led: ana 38, ben 32, cai 20, dev 17
```

The proof has $32 + 16 + 32 = 80$ bytes: $\Gamma$, the challenge and the response. The counts scatter around the expected 30, 44 and 26, and the rounds led around 40, 30, 20 and 10. Protocols let a slot pass empty, or keep only the candidate with the lowest output.

**Ethereum's RANDAO.** Ethereum uses no VRF. Each proposer reveals its BLS signature on the epoch number, unique and verifiable, and the chain XORs its hash into the RANDAO mix, which seeds the later shuffling of proposers and committees. The last proposer before the seed is taken can publish its block or withhold it, choosing between two outcomes: a bias of one bit. A planned verifiable delay function to remove it was shelved after cryptanalysis of the candidate MinRoot.

> [!DEEPER] Going deeper
> RFC 9381 defines four ECVRF suites: ECVRF-P256-SHA256-TAI, ECVRF-P256-SHA256-SSWU, ECVRF-EDWARDS25519-SHA512-TAI and ECVRF-EDWARDS25519-SHA512-ELL2. TAI (try and increment) hashes with a counter until the result decodes to a point, about two attempts on average, so its running time depends on the input and it should be avoided when the input must stay secret. The other two use the constant-time maps of RFC 9380, simplified SWU for P-256 and Elligator 2 for edwards25519. Algorand and Cardano use an early draft of the edwards25519 ECVRF. The RFC has no secp256k1 suite, and Chainlink's VRF on that curve is its own construction. A VRF is only as unpredictable as its seed: if block producers can influence the seed, they can grind it.

<Quiz id="q5" />

## Aggregating a million votes {#bls}

Ethereum's beacon chain, the proof-of-stake consensus layer, had about 1.1 million active validators at its 2025 peak and, after Pectra let operators consolidate them, about 0.7 million in December 2026, with about 44 million ETH staked. Each attests once per epoch, so a round million validators would put into each slot

$$
10^6 / 32 = 31{,}250
$$

attestations. As 64-byte ECDSA signatures, at 5 slots per minute, that is

$$
31{,}250 \times 64 \times 5 = 10^7\ \text{bytes per minute},
$$

10 MB of signatures alone every minute, all to be gossiped, stored and checked.

With [BLS signatures](/pairings-and-bls-signatures#aggregation) on BLS12-381, signatures by many keys on the same message add up to one 96-byte signature, checked with one two-pairing equation against the sum of the signers' public keys. An aggregate attestation is that signature plus a bitfield of the committee members who signed, so the verifier knows whose keys to add; the signature is the same size for 10 signers or 500.

Aggregation runs in two stages. Validators are split into committees that vote on identical data. Aggregators in each committee's network subnet combine the attestations they hear, and the block proposer includes the aggregates and, since Electra (EIP-7549), merges them across committees. For the million-validator slot, 64 committee aggregates need $64 \times 96 = 6{,}144$ bytes of signature and 31,250 bits, about 3.9 KB, of bitfield, against 2 MB of individual signatures. As the [pairings chapter](/pairings-and-bls-signatures#rogue-key) explains, aggregation is cheap only for identical messages, and each key needs a proof of possession at deposit to stop rogue-key attacks.

<Quiz id="q6" />

## Rollups and fraud proofs {#rollups}

Every full node re-executes every transaction, so capacity is set by what a modest machine can keep up with. An Ethereum block has had a gas limit of 60 million since November 2025, enough for at most

$$
60 \times 10^6 / 21{,}000 \approx 2857
$$

plain transfers, and in practice it carries about 150 to 400. A higher limit would push out the small nodes that keep the chain decentralised.

A **rollup** executes transactions off chain and posts to the main chain, layer 1, the transaction data and a commitment to the resulting state, usually a Merkle root. An **optimistic rollup** posts the new root and assumes it is right. Anyone may challenge it with a **fraud proof** during a **challenge period**, typically 7 days, after which the root is final. Withdrawals to layer 1 therefore take about a week, unless a liquidity provider pays out early for a fee.

Re-executing a whole batch on layer 1 would defeat the purpose, so challenger and sequencer play a **bisection game** over the execution trace. Both commit to the state after every step; they agree on the start and disagree on the end. The sequencer posts its commitment at the midpoint, and the half that still contains a disagreement is kept. After about $\log_2 n$ rounds for $n$ steps one step remains, which the layer-1 contract executes itself, and the party proved wrong loses its bond.

```python title="bisect_fraud.py"
# An optimistic rollup's dispute game on a toy machine (for learning only).
import hashlib

TXS = [(7 * i) % 100 for i in range(1000)]   # 1000 transactions, one machine step each


def step(state, tx):                         # the rollup's state transition
    return (state * 31 + tx) % 1_000_003


def trace(cheat_at=None):                    # commitments to the state after every step
    states = [1]
    for i, tx in enumerate(TXS, 1):
        states.append(step(states[-1], tx) + (5 if i == cheat_at else 0))
    return states, [hashlib.sha256(str(s).encode()).hexdigest() for s in states]


honest, honest_h = trace()
claimed, claimed_h = trace(cheat_at=613)     # the sequencer slips in a bad step
lo, hi, rounds = 0, len(TXS), 0              # agree on step lo, disagree on step hi
while hi - lo > 1:
    mid = (lo + hi) // 2                     # the sequencer posts its commitment at mid
    lo, hi = (mid, hi) if claimed_h[mid] == honest_h[mid] else (lo, mid)
    rounds += 1
redo = step(claimed[lo], TXS[hi - 1])        # L1 re-executes one step from the agreed state
print(f"{len(TXS)} steps, {rounds} rounds of bisection, disputed step {hi}")
print("sequencer's commitment survives one-step check:",
      hashlib.sha256(str(redo).encode()).hexdigest() == claimed_h[hi])
```

```text id="bisect-out"
1000 steps, 10 rounds of bisection, disputed step 613
sequencer's commitment survives one-step check: False
```

Ten rounds suffice because $2^{10} = 1024 \ge 1000$; a million steps would need 20, since $2^{20} = 1{,}048{,}576$. Arbitrum and Optimism, the most widely used optimistic rollups, both use 7-day windows. Arbitrum reduces a dispute to one step of WAVM, a machine based on WebAssembly, and Optimism to one MIPS instruction run by its Cannon fault-proof system, permissionless on OP Mainnet since June 2024. Security rests on at least one honest party watching and able to challenge within the window.

## Validity proofs and data availability {#data-availability}

A **ZK rollup** posts with each batch a validity proof, a [SNARK or STARK](/snarks-plonk-and-starks#applications) that the new root results from applying the batch to the old one. The layer-1 contract checks it in milliseconds, for roughly 200,000 to 300,000 gas with Groth16 and millions with a STARK checked directly, and the root is final at once, with no challenge period. The work moves to the prover: proving thousands of EVM transactions takes minutes on specialised hardware, spread over many machines.

![Users send transactions to the sequencer, which passes its execution trace to the prover. The sequencer posts batch data in blobs, and the prover a validity proof, to the layer-1 contract, which checks the proof and stores the new root.](figures/rollup-pipeline.svg)

*Figure 4. A ZK rollup. An optimistic rollup has no prover and relies on fraud proofs.*

A correct proof does not make the data available. If the sequencer posts a valid proof but withholds the transactions, nobody else can rebuild the state, produce the Merkle proofs needed to withdraw, or take over as sequencer, and funds are frozen. **Data availability**, a requirement separate from correctness, means that honest parties can download the transaction data even if the sequencer and provers collude.

Posting data costs gas: 16 per nonzero byte of calldata and 4 per zero byte, and since Pectra a mostly-data transaction pays a floor of 40 and 10. EIP-4844 (proto-danksharding), activated in the Dencun upgrade on 13 March 2024, added **blobs**, 128 KiB attachments committed to with [KZG commitments](/snarks-plonk-and-starks#kzg) that the consensus layer keeps for 4096 epochs and then prunes:

$$
4096 \times 32 \times 12\ \text{s} \approx 18.2\ \text{days}.
$$

Data need only stay available long enough for anyone to fetch it. Blobs cut rollups' data costs by one to two orders of magnitude, and capacity has grown: Pectra set the target and maximum at 6 and 9 blobs per block, and after Fusaka (3 December 2025) introduced PeerDAS, in which nodes sample blobs instead of downloading them whole, they rose to 10 and 15, then 14 and 21.

Dedicated data-availability layers such as Celestia and EigenDA sell cheaper space, with light clients checking availability by sampling, under their own trust assumptions. A **validium** uses validity proofs but keeps its data off chain with a committee or such a layer; it is cheaper but strictly not a rollup, since users depend on the data holders. A **volition** lets each user pick rollup or validium mode per transaction.

> [!DEEPER] Going deeper
> The ZK-rollup line-up changes quickly. As of December 2026: ZKsync Era runs a custom virtual machine compatible with Solidity and is moving to its Airbender prover and an EVM interpreter; Polygon zkEVM, which aimed at EVM equivalence, is being shut down, as announced in 2025; Starknet runs programs written in Cairo; and Scroll, equivalent to the EVM at the bytecode level, moved to the OpenVM RISC-V prover in its Euclid upgrade of 2025.

<Quiz id="q7" />

## Account abstraction {#account-abstraction}

An externally owned Ethereum account is controlled by one secp256k1 ECDSA key: lose the key and the funds are gone, and there is no built-in way to require two keys, set a daily limit, batch actions or have someone else pay the gas. A contract account can run any logic but cannot start a transaction. **Account abstraction** removes the split, so that an account's own code decides what counts as a valid authorisation. ERC-4337 does this without a hard fork, as a parallel transaction system built from contracts:

- A **UserOperation** is a pseudo-transaction (call data, validation data, gas fields, signature) sent to a separate mempool.
- A **bundler** simulates UserOperations and submits a batch to the EntryPoint as an ordinary transaction, earning their fees.
- The **EntryPoint**, one shared contract, calls each wallet's `validateUserOp` and executes the operations it approves.
- An optional **paymaster** contract pays the gas, to sponsor users or let them pay in a token.

Because validation is code, a wallet can accept a passkey (WebAuthn), a key in a secure enclave, guardians for social recovery, a short-lived session key, or a [post-quantum signature](/hash-based-signatures), and can batch actions atomically. It is also new attack surface: wallet contracts can have bugs, and a paymaster can be griefed by operations that pass simulation and then fail, which is why ERC-4337 restricts the opcodes allowed during validation.

The EntryPoint was deployed on mainnet on 1 March 2023. ZKsync builds account abstraction into its protocol, and EIP-7702, part of Pectra (7 May 2025), lets an externally owned account delegate to contract code, so existing addresses gain these features.

## Privacy on chain {#privacy}

A public ledger shows every transfer to everyone. Addresses are pseudonyms, and chain analysis, which clusters addresses spent together and links them to exchanges, has repeatedly identified their owners (Meiklejohn and others, 2013).

**Hidden amounts.** Confidential transactions, proposed by Gregory Maxwell in 2015, replace each amount by a [Pedersen commitment](/commitments-and-zero-knowledge-proofs#homomorphism) $C = vG + rH$, with amount $v$, blinding factor $r$, and generators $G$ and $H$ whose discrete-log relation nobody knows. When inputs and outputs balance, the amounts cancel:

$$
\begin{aligned}
\textstyle\sum_{\text{in}} C_i - \sum_{\text{out}} C_j
&= 0 \cdot G \\
&\quad + \Big(\textstyle\sum r_i - \sum r_j\Big) H .
\end{aligned}
$$

The difference is a public key on base $H$, and the spender proves balance by signing with its secret $\sum r_i - \sum r_j$, possible only if no value is left over. Each output also carries a range proof that $v$ lies in $[0, 2^{64})$, because a negative amount wraps around the group order and mints coins; Bulletproofs (Bünz and others, 2018) made such proofs logarithmic in size. Monero combines the commitments with ring signatures, as RingCT since January 2017, with Bulletproofs since October 2018 and Bulletproofs+ since August 2022.

**No addresses.** Mimblewimble, published anonymously in 2016 under the name Tom Elvis Jedusor, builds a chain from confidential transactions without addresses. Since a block only has to balance, an output created and later spent can be deleted together with the input that spends it (**cut-through**). The chain reduces to the unspent commitments plus one **kernel** per historical transaction, its excess commitment and signature, and the kernels grow forever. Grin and Beam both launched in January 2019. The transaction graph can still leak while transactions propagate.

**Breaking the link.** A mixer such as Tornado Cash takes deposits of a fixed denomination, each adding a commitment to a secret note to a Merkle tree. To withdraw to a fresh address, the user proves in zero knowledge that it can open one of the commitments in the tree while keeping secret which one, and publishes a **nullifier** derived from the note; the contract records it, so no note is withdrawn twice. The fixed denomination matters, since an unusual amount would link deposit and withdrawal.

**Shielded pools.** Zcash, based on Zerocash (Ben-Sasson and others, 2014), has transparent addresses like Bitcoin's and shielded pools in which a SNARK proves that the spent note exists and belongs to the spender and that no value is created, while sender, receiver and amount stay hidden. Sapling (October 2018) used Groth16, cut proving from minutes to seconds and made 192-byte proofs. Orchard (NU5, 31 May 2022) moved to Halo 2 on the Pallas and Vesta curves, with no trusted setup. Privacy also depends on how many use the pool: about 28 to 29% of all ZEC was shielded in November 2026. **Aztec** brings privacy to general contracts: private functions run on the user's machine and are proved with a SNARK, next to public state executed on chain, and its alpha network went live on Ethereum mainnet in 2026.

> [!DEEPER] Going deeper
> **Zcash in 2026.** A soundness bug in the Orchard circuit, present since 2022, was found and patched in the NU6.2 upgrade in June 2026. Orchard was then closed to new deposits in favour of a new pool, Ironwood, with NU6.3 on 28 July 2026 (ZIP 258, still a draft).
>
> **Tornado Cash and the law.** The US Treasury's Office of Foreign Assets Control sanctioned Tornado Cash on 8 August 2022, listing its smart-contract addresses. On 26 November 2024 the Fifth Circuit held in Van Loon v. Department of the Treasury that immutable smart contracts are not property that can be sanctioned, and the Treasury removed the listing on 21 March 2025. A Dutch court convicted the developer Alexey Pertsev of money laundering on 14 May 2024 and sentenced him to 64 months; his appeal was still pending in late 2026. In the United States, a jury convicted the developer Roman Storm in August 2025 of conspiracy to operate an unlicensed money-transmitting business and could not agree on the other charges, and a retrial was scheduled for April 2027.

## Maximal extractable value {#mev}

Whoever orders a block's transactions can profit from the order. **Maximal extractable value** (MEV) is the value extractable by including, excluding or reordering transactions, beyond the block reward and fees. Daian and others introduced the term as miner extractable value in Flash Boys 2.0 (2020), and the acronym survived the move to proof of stake.

A **frontrun** places the attacker's trade just before a victim's, paying a higher fee to get there. A **sandwich** brackets the victim: the attacker buys first, the victim buys at the raised price, and the attacker sells straight after. The victim's only protection is its **slippage tolerance**, the worst price deviation it accepts; a trade that would execute worse reverts.

Take a constant-product pool, whose reserves of $x$ USD and $y$ of a token XYZ keep $xy$ constant, with a 0.3% fee on every trade's input. It holds 2,857,143 of each, a price of 1 USD per XYZ, so that a 5,000 USD purchase moves the price by about 0.35%. Alice buys 10,000 USD of XYZ with a 1% tolerance, and a bot sandwiches her with 5,000 USD.

```python title="sandwich.py"
# A sandwich on a constant-product pool with a 0.3% fee (a model for learning only).
FEE = 0.003


def swap(pay_reserve, get_reserve, paid):    # returns the new reserves and the amount received
    got = get_reserve * paid * (1 - FEE) / (pay_reserve + paid * (1 - FEE))
    return pay_reserve + paid, get_reserve - got, got


def sandwich(reserve, front, alice=10_000):
    usd = xyz = reserve                      # the pool starts at 1 USD per XYZ
    _, _, fair = swap(usd, xyz, alice)       # what Alice would receive on her own
    usd, xyz, bot = swap(usd, xyz, front)    # 1. the bot buys first
    p1 = usd / xyz
    usd, xyz, got = swap(usd, xyz, alice)    # 2. Alice buys at the worse price
    p2 = usd / xyz
    xyz, usd, back = swap(xyz, usd, bot)     # 3. the bot sells into the higher price
    return 100 * (p1 - 1), 100 * (p2 / p1 - 1), fair - got, back - front, got / fair


for r in (2_857_143, 5_714_286):
    up1, up2, loss, profit, _ = sandwich(r, 5_000)
    print(f"reserves {r:,}: bot +{up1:.4f}%, Alice +{up2:.4f}%, "
          f"Alice loses {loss:.2f} USD, bot nets {profit:.2f} USD")
cap = max(f for f in range(0, 200_001, 500) if sandwich(2_857_143, f)[4] >= 0.99)
print(f"with 1% slippage, front-runs up to {cap:,} USD (searched in steps of 500) stay within tolerance; "
      f"bot nets {sandwich(2_857_143, cap)[3]:.2f} USD")
```

```text id="sandwich-out"
reserves 2,857,143: bot +0.3498%, Alice +0.6989%, Alice loses 34.57 USD, bot nets 4.81 USD
reserves 5,714,286: bot +0.1748%, Alice +0.3495%, Alice loses 17.35 USD, bot nets -12.57 USD
with 1% slippage, front-runs up to 14,000 USD (searched in steps of 500) stay within tolerance; bot nets 13.26 USD
```

The bot's purchase raises the price by 0.3498% and Alice's by a further 0.6989%. Alice receives 34.57 USD worth of XYZ less than she would alone, within her tolerance, so her trade goes through. The bot pays about 30 USD in fees on its two trades and keeps 4.81 USD. In a pool twice as deep prices move half as far and the same sandwich loses 12.57 USD, so sandwiches target large trades in thin pools. The last line shows the bound: searching front-runs in steps of 500 USD, the largest that keeps Alice within 1% is 14,000 USD, worth 13.26 USD to the bot, and a looser tolerance invites a bigger sandwich.

Ethereum's public mempool is a "dark forest", as Dan Robinson and Georgios Konstantopoulos put it in 2020: bots watch every pending transaction and copy anything profitable. Even rescues of funds from vulnerable contracts were frontrun in 2020 and 2021, with losses in the millions of dollars.

## Proposer-builder separation and encrypted mempools {#pbs}

Extracting MEV takes specialised software, which favours large staking operators. **Proposer-builder separation** (PBS) splits the roles. **Builders** assemble complete blocks and bid to have them proposed. The **proposer** signs the header of the highest bid without seeing the contents, so it cannot take the builder's MEV. The winning builder pays the proposer its bid and keeps the rest.

Today PBS runs outside the protocol through Flashbots' MEV-Boost, a sidecar that asks **relays**, which collect blocks from builders, for blinded headers and bids. The validator signs the blinded header with the highest bid and returns it to the relay, which publishes the full block and returns the payload to the proposer. Both sides trust the relay: the builder to keep the block secret, the proposer to release it and the promised payment. About 90% of Ethereum blocks were built this way in 2025 and 2026.

![Builders send blocks and bids to a relay, which offers the proposer a header and bid. The proposer returns a signed header and the relay publishes the full block. A dashed path shows the winning builder paying the proposer.](figures/pbs-flow.svg)

*Figure 5. Proposer-builder separation through a relay.*

PBS moves MEV to the builders and concentrates block building: in October 2026 one builder, Titan, built about half of all blocks. It also brings censorship risk, which compliance relays make explicit by refusing transactions involving addresses on the US Treasury's sanctions list. Enshrined PBS (EIP-7732), which moves the auction into the protocol, is part of the Glamsterdam upgrade; it has run on the Sepolia test network since October 2026 and was not yet on mainnet in December 2026.

**Encrypted mempools** go after the cause: if transactions stay encrypted until their order is fixed, nobody can frontrun them. With **threshold encryption**, users encrypt to a key shared by a committee, which releases the decryption key only once the order is final, so no single member can decrypt early; Shutter Network runs this on Gnosis Chain. With **time-lock encryption** (Rivest, Shamir and Wagner, 1996) or a verifiable delay function, anyone can decrypt after a fixed amount of sequential work, tuned to outlast a block interval but not the finality window. Penumbra runs swaps in sealed batches, but its planned threshold encryption of swap inputs has not shipped. Both approaches move trust, into a committee or into an assumption about the speed of sequential work, and metadata such as size, sender and fee can still leak.

<Quiz id="q8" />

## A last exercise: the price of a coordinated attack {#exercise}

Validators holding 4% of all stake are slashed in one incident. Ignoring penalties for duties missed while waiting to exit, what fraction of its effective balance does each lose? What if they hold one-third of all stake, the minimum needed to finalise two conflicting checkpoints?

> [!SOLUTION] Show solution
>
> 1. The initial penalty is $1/4096 \approx 0.0244\%$ of the effective balance.
> 2. The correlation penalty is three times the slashed fraction of all stake:
>
>    $$
>    3 \times 4\% = 12\%.
>    $$
>
> 3. Together each validator loses about $12\% + 0.0244\% \approx 12.02\%$ of its balance.
> 4. With one-third slashed, the correlation penalty is $3 \times \tfrac{1}{3} = 1$, the whole balance, which is also the cap. An attack on finality therefore costs the attackers all of their stake, a third of everything staked on the chain.

The next chapter, on [cryptographic agility](/cryptographic-agility-and-case-studies), asks how systems like these can replace an algorithm once it starts to break.
