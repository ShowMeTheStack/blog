---
title: "MPC Applications and Security Definitions"
slug: "mpc-applications-and-security-definitions"
date: "2026-12-24"
updated: "2026-12-24"
description: "Where secure computation runs today, from private set intersection, private machine learning and threshold wallets to auctions and pay-equity statistics, and what its security definitions promise: the stand-alone and universally composable definitions, setup assumptions, adaptive corruption and covert adversaries."
tags: [cryptography, mpc, private-set-intersection, oprf, cuckoo-hashing, threshold-ecdsa, universal-composability, covert-security]
series: "cryptography"
series_order: 67
teaches: [crypto-private-set-intersection, crypto-psi-leakage, crypto-dh-psi, crypto-oprf, crypto-oprf-psi, crypto-bloom-filter, crypto-cuckoo-hashing-psi, crypto-psi-variants, crypto-secure-inference-and-training, crypto-threshold-wallets, crypto-bar-ilan-beaver-inversion, crypto-multisig-versus-threshold, crypto-mpc-benchmarking-deployments, crypto-standalone-security-definition, crypto-sequential-composition, crypto-hybrid-model, crypto-security-with-abort, crypto-universal-composability, crypto-uc-setup-assumptions, crypto-adaptive-corruption, crypto-non-committing-encryption, crypto-covert-security, crypto-mpc-protocol-choice]
mentions: [crypto-ddh, crypto-random-oracle-methodology, crypto-ot-extension, crypto-threshold-ecdsa-obstacles, crypto-mta-conversion, crypto-gg18-threshold-ecdsa, crypto-beaver-triples, crypto-proactive-secret-sharing, crypto-musig2, crypto-frost-rfc9591, crypto-differential-privacy, crypto-ideal-real-simulation, crypto-semi-honest-and-malicious, crypto-rewinding]
prerequisites: [secret-sharing-and-the-mpc-problem, oblivious-transfer, garbled-circuits-in-depth, secret-sharing-based-mpc-and-spdz, threshold-and-multi-signatures, diffie-hellman-and-ecdh]
merged_from: []
---

The earlier MPC chapters built the machinery: secret sharing, oblivious transfer, garbled circuits and SPDZ. This chapter first visits where that machinery runs: private set intersection, machine learning on private data, threshold wallets, and auctions and salary statistics. The second half makes the security definition of [the first MPC chapter](/secret-sharing-and-the-mpc-problem#mpc) precise: what a simulator receives, why a proof for one run can fail when runs interleave, how universal composability repairs that, and which adversary model suits which deployment.

**Prerequisites:** [the ideal and real worlds](/secret-sharing-and-the-mpc-problem#mpc) and [the adversary models](/secret-sharing-and-the-mpc-problem#adversaries), [OT extension](/oblivious-transfer#iknp), [the DDH problem](/elgamal-and-hybrid-encryption#assumptions), [the random oracle model](/applications-of-hash-functions#random-oracle) and [why ECDSA resists splitting](/threshold-and-multi-signatures#ecdsa).

## Private set intersection {#psi}

A messaging app wants to tell a new user which of her contacts already use the service, without uploading her address book. An advertiser and a shop want to know how many viewers of an advertisement later bought the product, without swapping customer lists. Two banks want to screen their customers against each other's sanctions lists without exchanging records. All three are the same problem.

> [!DEFINITION] Private set intersection (PSI)
> Alice holds a set $X$ and Bob holds a set $Y$. A PSI protocol gives Alice (or both parties) the intersection $X \cap Y$ and reveals nothing else about the other party's set, apart from the sizes $|X|$ and $|Y|$, which most protocols disclose.

Even a perfect protocol leaks in two ways that belong to the functionality itself. The sizes are visible unless each party pads its set with dummy items up to an agreed maximum. And the output is information: if Alice runs PSI with a set of one phone number, the answer tells her whether Bob has it, and repeated runs with tiny sets probe his set item by item. Deployments therefore limit how often a party may query and how small its set may be.

## Diffie-Hellman PSI {#dh-psi}

The oldest practical PSI protocol borrows one fact from [Diffie-Hellman key exchange](/diffie-hellman-and-ecdh#protocol): exponentiation commutes. Huberman, Franklin and Hogg described it in 1999, building on an idea Catherine Meadows published in 1986. Fix a group $\mathbb{G}$ of prime order $q$ in which DDH is hard, and a hash $H : \{0,1\}^* \to \mathbb{G}$ that the proof treats as a random oracle.

1. Alice picks a secret exponent $a$ and sends $H(x)^a$ for every $x \in X$, in an order she remembers.
2. Bob picks a secret exponent $b$, returns $H(x)^{ab}$ for each received value in the same order, and sends $H(y)^b$ for every $y \in Y$ in a random order.
3. Alice raises each $H(y)^b$ to $a$. Since $H(y)^{ba} = H(y)^{ab}$, an item $x$ lies in both sets exactly when its doubly blinded value appears among Bob's, and its position tells her which $x$ it is.

**A small example by hand.** Take the subgroup of order 11 modulo 23, the squares modulo 23, and pretend the hash gives $H(\text{alice}) = 9$, $H(\text{bob}) = 13$ and $H(\text{erin}) = 6$. Alice holds $\{\text{alice}, \text{bob}\}$ with $a = 3$, and Bob holds $\{\text{alice}, \text{erin}\}$ with $b = 7$. Alice sends $9^3 \bmod 23 = 16$ and $13^3 \bmod 23 = 12$. Bob returns $16^7 \bmod 23 = 18$ and $12^7 \bmod 23 = 16$ in Alice's order, together with his own values $9^7 \bmod 23 = 4$ and $6^7 \bmod 23 = 3$. Alice computes $4^3 \bmod 23 = 18$ and $3^3 \bmod 23 = 4$. The 18 at her first position matches, so alice is in both sets; the 16 at her second position does not.

![A message diagram with Alice on the left and Bob on the right. Alice holds alice and bob with a = 3; Bob holds alice and erin with b = 7. The first arrow, to Bob, carries H(x)^a: 16, 12 in Alice's order. The second arrow, back to Alice, carries H(x)^ab: 18, 16, still in Alice's order. The third arrow, to Alice, carries H(y)^b: 4, 3, shuffled. A box at the bottom says that Alice raises Bob's values to a, getting 18 and 4, that 18 appears at her first position, and so alice is in both sets.](figures/dh-psi.svg)

*Figure 1. Diffie-Hellman PSI on the toy group of order 11. Bob blinds twice what Alice blinded once, and Alice finishes the blinding of Bob's own set.*

Alice learns $X \cap Y$ and $|Y|$, and Bob learns $|X|$. Against semi-honest parties the protocol is secure under DDH with $H$ as a random oracle: the values $H(x)^a$ that Bob sees look like random group elements, and so do Bob's values for items Alice lacks. Each party performs $|X| + |Y|$ exponentiations, $2(|X| + |Y|)$ in total, in two messages with no preprocessing, which suits small sets. For millions of items the exponentiations dominate, and the protocols of the next section take over.

Order matters in two opposite ways. Bob must shuffle his own blinded set, or Alice would learn which of his entries matched. He must keep Alice's order when he returns $H(x)^{ab}$, because that order is what lets her map a match back to an item.

The program runs the protocol in the 1024-bit group of RFC 2409, whose prime is a safe prime $p = 2q + 1$. Squaring a SHA-256 value moves it into the subgroup of squares, of prime order $q$; in the full group the Legendre symbol is easy to compute, which would break DDH. The program first rebuilds the prime from the RFC's formula, which involves the binary digits of $\pi$. It is for learning only; real systems use a vetted library and at least the 2048-bit group of RFC 3526, since 1024-bit groups fall below the 112-bit security floor of NIST SP 800-57.

```python id="dh-psi-core"
def H(item):                               # hash into the squares mod P
    h = int.from_bytes(hashlib.sha256(item.encode()).digest(), "big")
    return pow(h, 2, P)

rng = random.Random(1999)
X = ["alice", "bob", "carol", "dave"]      # Alice's set, kept in order
Y = ["carol", "erin", "alice"]             # Bob's set
a, b = rng.randrange(1, Q), rng.randrange(1, Q)

to_bob = [pow(H(x), a, P) for x in X]      # Alice -> Bob: H(x)^a
assert all(pow(v, Q, P) == 1 for v in to_bob)   # all in the order-Q subgroup
double = [pow(v, b, P) for v in to_bob]    # H(x)^(ab), in Alice's order
bob_set = [pow(H(y), b, P) for y in Y]     # H(y)^b
rng.shuffle(bob_set)                       # Bob hides the order of his items
mine = {pow(v, a, P) for v in bob_set}     # Alice: (H(y)^b)^a
print("Alice finds:", [x for x, d in zip(X, double) if d in mine])
print("Bob saw", len(to_bob), "blinded values; Alice saw", len(bob_set))

rng.shuffle(double)                        # PSI-cardinality: shuffle these too
print("cardinality only:", sum(d in mine for d in double))
```

```text id="dh-psi-out"
Alice finds: ['alice', 'carol']
Bob saw 4 blinded values; Alice saw 3
cardinality only: 2
```

<details><summary>Full program: Diffie-Hellman PSI with the RFC 2409 group rebuilt from its definition</summary>

```python title="dh_psi.py"
# Diffie-Hellman private set intersection (Huberman, Franklin and Hogg).
# For learning only; real systems use a vetted library and at least the
# 2048-bit group of RFC 3526.
import hashlib, random

def arctan_inv(x, one):                    # arctan(1/x) in fixed point
    s, t, n, sign = 0, one // x, 1, 1
    while t:
        s, t, n, sign = s + sign * (t // n), t // (x * x), n + 2, -sign
    return s

def probable_prime(n, rng, rounds=24):     # Miller-Rabin
    d, r = n - 1, 0
    while d % 2 == 0:
        d, r = d // 2, r + 1
    for _ in range(rounds):
        y = pow(rng.randrange(2, n - 1), d, n)
        if y in (1, n - 1):
            continue
        for _ in range(r - 1):
            y = pow(y, 2, n)
            if y == n - 1:
                break
        else:
            return False
    return True

# The 1024-bit MODP group of RFC 2409 (Section 6.2), as printed there, and
# rebuilt from its definition 2^1024 - 2^960 - 1 + 2^64 (2^894 pi + 129093).
P = int("FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74"
        "020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F1437"
        "4FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
        "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE65381FFFFFFFFFFFFFFFF", 16)
ONE = 1 << 1000
PI = 4 * (4 * arctan_inv(5, ONE) - arctan_inv(239, ONE))       # Machin
assert P == 2**1024 - 2**960 - 1 + 2**64 * ((PI >> 106) + 129093)
Q = (P - 1) // 2
assert probable_prime(P, random.Random(1))
assert probable_prime(Q, random.Random(2))
assert hashlib.sha256(b"abc").hexdigest()[:8] == "ba7816bf"  # FIPS 180-4

def H(item):                               # hash into the squares mod P
    h = int.from_bytes(hashlib.sha256(item.encode()).digest(), "big")
    return pow(h, 2, P)

rng = random.Random(1999)
X = ["alice", "bob", "carol", "dave"]      # Alice's set, kept in order
Y = ["carol", "erin", "alice"]             # Bob's set
a, b = rng.randrange(1, Q), rng.randrange(1, Q)

to_bob = [pow(H(x), a, P) for x in X]      # Alice -> Bob: H(x)^a
assert all(pow(v, Q, P) == 1 for v in to_bob)   # all in the order-Q subgroup
double = [pow(v, b, P) for v in to_bob]    # H(x)^(ab), in Alice's order
bob_set = [pow(H(y), b, P) for y in Y]     # H(y)^b
rng.shuffle(bob_set)                       # Bob hides the order of his items
mine = {pow(v, a, P) for v in bob_set}     # Alice: (H(y)^b)^a
print("Alice finds:", [x for x, d in zip(X, double) if d in mine])
print("Bob saw", len(to_bob), "blinded values; Alice saw", len(bob_set))

rng.shuffle(double)                        # PSI-cardinality: shuffle these too
print("cardinality only:", sum(d in mine for d in double))
```

</details>

<Quiz id="q1" />

## PSI from oblivious PRFs {#oprf-psi}

Diffie-Hellman PSI is one instance of a recipe built on a [pseudorandom function](/pseudorandomness#prf) evaluated obliviously.

> [!DEFINITION] Oblivious pseudorandom function (OPRF)
> The sender holds a key $k$ of a pseudorandom function $F$, and the receiver holds an input $x$. At the end the receiver learns $F_k(x)$ and nothing else about $k$, and the sender learns nothing about $x$.

Freedman, Ishai, Pinkas and Reingold introduced the notion in 2005. PSI follows at once: Bob publishes $F_k(y)$ for every $y \in Y$, Alice obtains $F_k(x)$ for each of her items through the OPRF and keeps the items whose values appear in Bob's list, and Bob's other values are pseudorandom to her. Diffie-Hellman PSI is this recipe with $F_b(y) = H(y)^b$, Alice's blinding with $a$ being the oblivious evaluation.

The fast protocols replace exponentiations with [OT extension](/oblivious-transfer#iknp). Pinkas, Schneider and Zohner built PSI from it in 2014 and refined it in 2015. Kolesnikov, Kumaresan, Rosulek and Trieu (KKRT, 2016) gave a batched OPRF: one OT-extension run yields an OPRF instance for every bin of a hash table, at close to symmetric-key cost per item. Chase and Miao (2020) designed a lightweight OPRF for PSI over the Internet, where bandwidth is the limit, with communication proportional to $|X| + |Y|$.

These protocols spread the items over bins so that each comparison is cheap. Some early OT-based protocols used a **Bloom filter**, a bit array with several hash functions: inserting an item sets the bits at its hashed positions, and a query reports "present" when all of its bits are set, so false positives are possible and false negatives are not. Today's protocols use the cuckoo hashing of the next section.

Two Google deployments show the variety. Password Checkup (Thomas and colleagues, 2019) tells a browser whether a username and password appear in a breach: the browser sends a short hash prefix, shared by many credentials, with a blinded hash, and commutative re-blinding performs Diffie-Hellman PSI within that bucket. Private Set Membership, open-sourced in October 2021 for Chrome OS enrolment, checks a device identifier against a server's set by oblivious hashing combined with private information retrieval built on ring-LWE encryption.

## Cuckoo hashing for PSI {#cuckoo}

Comparing every $x$ with every $y$ costs $|X| \cdot |Y|$ work. If both parties hash their items into the same bins and compare only within a bin, the work falls to about $|X| + |Y|$. The OPRF protocols also want at most one receiver item per bin, so that one OPRF instance per bin suffices.

The receiver gets this from **cuckoo hashing** with $m = 1.2\,|Y|$ bins and three hash functions $h_1, h_2, h_3$. Each item goes into one of its three candidate bins; if all three are taken, it evicts an occupant, which moves to one of its own other candidates, and so on. When the chain of evictions does not end, KKRT place the item in a small stash handled separately.

The sender cannot know which bin the receiver used for a value, because that depends on the receiver's whole set and on the order of evictions. It therefore uses **simple hashing** and places every $x$ in all three candidate bins, $3|X|$ entries in total, so a common item meets itself in the bin the receiver chose.

![Two rows of six bins numbered 0 to 5. In the receiver's row each bin holds at most one item: A, E, empty, C, B, D. Below, in the sender's row, the sender's item C appears in bins 1, 3 and 4, with three arrows from a box labelled sender's C. A dashed red line joins bin 3 of the two rows, marked same bin: compare.](figures/cuckoo.svg)

*Figure 2. The receiver stores C in one of its candidate bins; the sender stores its copy of C in all three, so the two meet in bin 3.*

For $|Y| = 10^6$ items, three hash functions need $1.2 \times 10^6 = 1{,}200{,}000$ bins. Two hash functions need about $2.4\,|Y| = 2{,}400{,}000$ bins, twice as many OPRF instances, although the sender then stores $2|X|$ entries instead of $3|X|$.

Insertion can fail, and whether a set fails depends on the set. The receiver must therefore draw new hash functions and retry before it sends anything, since a retry the sender can observe reveals something about $Y$. Cuckoo hashing serves efficiency only: the number of bins is a function of $|Y|$, so it hides neither size.

The program below inserts 1000 items into 1200 bins, tries two hash functions in that table and in one twice as large, and then matches bin by bin, with HMAC standing in for the OPRF. In a real protocol the receiver would obtain its HMAC values obliviously, which leaves the bookkeeping unchanged.

```text id="cuckoo-out"
receiver: 1000 items in 1200 bins, stash 0
2 hashes in 1200 bins: stash 82
2 hashes in 2400 bins: stash 0
sender: 3000 entries for 1000 items
comparisons: 2541 with bins, 1000000 without
intersection size: 100 True
```

With three hash functions every item finds a bin; with two, 82 items are left over until the table doubles. The 2541 comparisons are the sender's entries in occupied bins, against a million for all pairs.

<details><summary>Full program: cuckoo hashing and bin-by-bin matching</summary>

```python title="cuckoo_psi.py"
# Cuckoo hashing for PSI: the receiver puts each item in one of its three
# candidate bins, the sender puts each item in all three. For learning only.
import hashlib, hmac, random

def h(i, item, nbins):                     # hash function number i
    d = hashlib.sha256(f"{i}|{item}".encode()).digest()
    return int.from_bytes(d[:8], "big") % nbins

def cuckoo(items, nbins, k, rng, max_kicks=500):
    table, stash = [None] * nbins, []
    for item in items:
        for _ in range(max_kicks):
            spots = [h(i, item, nbins) for i in range(k)]
            free = [s for s in spots if table[s] is None]
            if free:
                table[free[0]] = item
                break
            s = rng.choice(spots)          # evict a random occupant
            table[s], item = item, table[s]
        else:
            stash.append(item)             # gave up on this item
    return table, stash

Y = [f"user{n}" for n in range(1000)]      # receiver
X = [f"user{n}" for n in range(900, 1900)] # sender; 100 in common
NB = int(1.2 * len(Y))
table, stash = cuckoo(Y, NB, 3, random.Random(2016))
print("receiver:", len(Y), "items in", NB, "bins, stash", len(stash))
for nb in (NB, 2 * NB):
    _, st = cuckoo(Y, nb, 2, random.Random(2016))
    print("2 hashes in", nb, "bins: stash", len(st))

key = b"sender's OPRF key"                 # the receiver never sees it
F = lambda i, v: hmac.new(key, f"{i}|{v}".encode(), "sha256").digest()
sender = [[] for _ in range(NB)]
for x in X:
    for i in range(3):                     # simple hashing: all three bins
        sender[h(i, x, NB)].append(F(i, x))
print("sender:", sum(map(len, sender)), "entries for", len(X), "items")
which = lambda y, j: next(i for i in range(3) if h(i, y, NB) == j)
work = sum(len(sender[j]) for j in range(NB) if table[j] is not None)
found = [y for j, y in enumerate(table)
         if y is not None and F(which(y, j), y) in sender[j]]
print("comparisons:", work, "with bins,", len(X) * len(Y), "without")
print("intersection size:", len(found), set(found) == set(X) & set(Y))
```

</details>

<Quiz id="q2" />

## Cardinality, labelled and circuit PSI {#psi-variants}

- **PSI-cardinality** reveals only $|X \cap Y|$. Advertising conversion needs no more. In Diffie-Hellman PSI, Bob also shuffles the doubly blinded values, so Alice can count matches without knowing which items they are; the program's last line does this and prints 2.
- **Labelled PSI** attaches a payload to each of Bob's items, such as an account record, and Alice receives the payload of every match. One way is to split each OPRF output into a part used for matching and a key that decrypts the label.
- **Circuit PSI** reveals nothing at all about the intersection. The parties end up with secret shares of a match indicator for every bin and feed them into a further MPC, for example to add up the purchases of the matched customers. Pinkas, Schneider, Tkachenko and Yanai gave an efficient construction in 2019.

All three wrap the same OPRF or OT-based core, and they differ only in what they let out.

## Machine learning on private data {#ppml}

In **secure inference**, a client holds an input, such as a medical scan, and a server holds a trained model; the client learns the prediction and nothing else about the weights, and the server learns nothing about the input. In **secure training**, several data owners train one model on the union of their data without pooling it.

MPC treats the two kinds of layer differently. Linear layers (matrix products and convolutions) are additions and multiplications in a ring, which arithmetic secret sharing does well. ReLU and max-pooling need comparisons, which mixed protocols compute with garbled circuits or GMW on bits. Real numbers are encoded in fixed point, as integers in $\mathbb{Z}_{2^{32}}$ or $\mathbb{Z}_{2^{64}}$.

In the program the client splits its input into additive shares, each of two servers applies the layer to its share alone, and the results add up to the true output. Here both servers know the weights; when the weights are secret too, each product of two shared values consumes a Beaver triple from [preprocessing](/secret-sharing-based-mpc-and-spdz). A product of two numbers with 8 fraction bits has 16, so real protocols truncate after every layer, which needs care on shares.

```python title="ppml_linear.py"
# Secure inference, first layer: two servers hold additive shares of the
# client's input and apply a linear layer locally. For learning only.
import random

MOD, S = 2**32, 2**8                    # 32-bit words, 8 fraction bits
enc = lambda v: round(v * S) % MOD      # fixed point; negatives wrap around
dec = lambda u, s: (u - MOD if u >= MOD // 2 else u) / s

rng = random.Random(2017)
x = [0.5, -1.25, 2.0]                   # the client's private input
W = [[1.0, 0.5, -0.25],                 # model weights, known to both
     [-2.0, 0.75, 1.5]]                 # servers in this toy
s0 = [rng.randrange(MOD) for _ in x]    # server 0's share: random words
s1 = [(enc(v) - r) % MOD for v, r in zip(x, s0)]   # server 1's share

def layer(share):                       # each server, on its own share
    return [sum(enc(w) * s for w, s in zip(row, share)) % MOD for row in W]

y0, y1 = layer(s0), layer(s1)
y = [dec((u + v) % MOD, S * S) for u, v in zip(y0, y1)]
print("server 0 holds", y0)
print("opened:", y, "plain:", [sum(map(lambda w, v: w * v, r, x)) for r in W])
relu = lambda t: max(t, 0.0)
print("ReLU of the result:", [relu(t) for t in y])
print("ReLU share by share:", [relu(dec(u, S * S)) + relu(dec(v, S * S))
                               for u, v in zip(y0, y1)])
```

```text id="ppml-out"
server 0 holds [2425974912, 3771828608]
opened: [-0.625, 1.0625] plain: [-0.625, 1.0625]
ReLU of the result: [0.0, 1.0625]
ReLU share by share: [28517.935546875, 7983.525390625]
```

The first server's words look random, as they must. The last line shows why nonlinear layers are the expensive part: ReLU applied to each share gives nonsense, because the sign belongs to the sum, which no server holds.

SecureML (Mohassel and Zhang, 2017) trained regression models and small neural networks with two servers, on the 60,000 training images of MNIST and on synthetic sets of millions of samples. SecureNN (Wagh, Gupta and Chandran, 2019) used three parties, Delphi (Mishra and colleagues, 2020) targeted inference, and Facebook's CrypTen offers an interface modelled on PyTorch. Falcon, Cerebro and Piranha pushed training further, Piranha onto GPUs. Running times depend strongly on the network's size and the link's speed.

MPC hides the data during the computation and says nothing about what the output reveals. A trained model is an output, and it can memorise individual records. When the model will be released, training should add **differential privacy**: noise calibrated so that any single record has little effect on the result.

## Threshold wallets {#wallets}

A custody service for digital assets keeps an account's signing key as shares on several machines, such as the customer's phone, the provider's server and an offline backup, and signs by MPC, so the key never exists in one place. Fireblocks, Coinbase Custody, ZenGo and BitGo document designs of this kind built on threshold ECDSA and threshold Schnorr signatures.

Schnorr signatures are linear in the key and nonce and split easily. ECDSA's $s = k^{-1}(H(m) + r\,d) \bmod q$ contains the inverse of the shared nonce $k$ and its product with the shared key $d$, and neither splits under additive shares, as [the threshold signature chapter](/threshold-and-multi-signatures#ecdsa) showed. Lindell (two parties, 2017) and Gennaro and Goldfeder (GG18, any threshold, 2018) computed the products with Paillier encryption, building on Gennaro, Goldfeder and Narayanan (2016). Doerner, Kondi, Lee and shelat (DKLs) replaced Paillier with OT extension, for two parties in 2018 and for many in 2019. CGGMP (Canetti, Gennaro, Goldfeder, Makriyannis and Peled, 2020) kept Paillier and added universal composability, one online round after presigning, proactive refresh and identifiable aborts.

**The inversion trick.** Bar-Ilan and Beaver showed in 1989 how to obtain shares of $k^{-1}$ with one multiplication and no shared inversion. The parties hold shares of $k$ and of a random $\gamma$, multiply them to get shares of $k\gamma$, and open $\delta = k\gamma$. Since $\gamma$ is uniform and secret, $\delta$ says nothing about $k$. Everyone inverts $\delta$ in public, and each party multiplies its share of $\gamma$ by $\delta^{-1}$ locally:

$$
\sum_i \gamma_i\,\delta^{-1} = \frac{\gamma}{k\gamma} = k^{-1}.
$$

By hand modulo 11: split $k = 9$ as $3 + 6$ and $\gamma = 4$ as $1 + 3$. The opened value is $\delta = 9 \cdot 4 \bmod 11 = 3$, whose inverse is 4. The new shares are $1 \cdot 4 = 4$ and $3 \cdot 4 \bmod 11 = 1$, which add up to 5, and indeed $9 \cdot 5 = 45 = 4 \cdot 11 + 1$. Inverting the shares of $k$ directly gives $3^{-1} + 6^{-1} = 4 + 2 = 6$, which is wrong. GG18 opens $k\gamma$ in the same way to [compute the nonce point](/threshold-and-multi-signatures#mta). The program runs the trick modulo the order of the curve `secp256k1`, multiplying $k$ and $\gamma$ with a Beaver triple.

<details><summary>Full program: the inversion trick with a Beaver triple</summary>

```python title="inverse_trick.py"
# The Bar-Ilan-Beaver trick: additive shares of k^-1 from one multiplication
# and one public inversion, modulo the order of secp256k1. For learning only.
import random

n = 0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141
assert pow(2, n - 1, n) == 1                       # n is prime (a quick check)
rng = random.Random(1989)

def share(v):                                      # two additive shares of v
    r = rng.randrange(n)
    return [r, (v - r) % n]

k, gamma = rng.randrange(1, n), rng.randrange(1, n)  # nobody ever sees these
K, Gm = share(k), share(gamma)
a, b = rng.randrange(n), rng.randrange(n)          # a Beaver triple, dealt
A, B, C = share(a), share(b), share(a * b % n)     # in advance: c = ab
d = (K[0] - A[0] + K[1] - A[1]) % n                # opened: k - a
e = (Gm[0] - B[0] + Gm[1] - B[1]) % n              # opened: gamma - b
D = [(C[i] + d * B[i] + e * A[i]) % n for i in (0, 1)]
D[0] = (D[0] + d * e) % n                         # one party adds d * e
delta = sum(D) % n                                 # opened: k * gamma
inv = [g * pow(delta, -1, n) % n for g in Gm]      # local: gamma_i / delta
print("shares of k^-1 add up to k^-1:", sum(inv) % n == pow(k, -1, n))
naive = sum(pow(s, -1, n) for s in K) % n
print("inverting each share of k instead:", naive == pow(k, -1, n))
```

</details>

```text id="inverse-out"
shares of k^-1 add up to k^-1: True
inverting each share of k instead: False
```

**Threshold signatures or on-chain multisig.** A Bitcoin 2-of-3 pay-to-script-hash output (BIP 16) lists three public keys and needs two signatures. That works only on chains with such scripts, and spending reveals the policy and costs more space. A threshold ECDSA signature is one ordinary signature under one public key, valid on any ECDSA chain and indistinguishable from a single signer's. For Bitcoin the comparison changed when Taproot activated in November 2021 (BIPs 340 to 342): Schnorr key aggregation with MuSig2 (BIP 327) or [FROST](/threshold-and-multi-signatures#frost) now hides multi-party control there too. Chains whose accounts sign only with ECDSA still need threshold ECDSA.

**Refresh.** Custody systems refresh the shares regularly without rebuilding the key, using [proactive secret sharing](/secret-sharing-and-the-mpc-problem#proactive) (Herzberg, Jarecki, Krawczyk and Yung, 1995) on top of distributed key generation, so an attacker must compromise enough devices within one period. The nonce $k$ must be generated jointly, stay secret and be uniform, because even [a small bias](/schnorr-dsa-and-ecdsa#partial-leakage) leaks the key over many signatures.

<Quiz id="q3" />

## Auctions and pay-equity statistics {#benchmarking}

The Danish sugar beet auction of 2008, told in [the first MPC chapter](/secret-sharing-and-the-mpc-problem#practice), ran on three servers with an honest-majority protocol based on Shamir sharing. It came from the Aarhus group whose later work includes SPDZ, and led to VIFF, the Virtual Ideal Functionality Framework; Bogetoft and colleagues reported it in 2009.

The Boston Women's Workforce Council has measured the gender pay gap among Boston employers with MPC since 2015, starting with that year's data. Employers enter salary figures by job category, gender and race in a web application that splits them into additive shares in the browser; only aggregates are published. Lapets and colleagues described the system, built with Boston University's JIFF library, in 2018. More than 100 employers have taken part.

In an Estonian study by Bogdanov and colleagues (2015), the tax and customs board evaluated a fraud detection system for VAT built on the Sharemind MPC platform. In all these cases the parties have reputations at stake, which shapes the adversary model.

## The stand-alone definition {#standalone}

Informally, whatever an adversary achieves in the real protocol, a simulator could achieve in an ideal world with a trusted party. Here is the full statement for $n$ parties.

> [!DEFINITION] Secure computation, stand-alone
> A functionality is a map $f : (\{0,1\}^*)^n \to (\{0,1\}^*)^n$ that sends the input vector $\vec{x} = (x_1, \dots, x_n)$ to outputs $(f_1(\vec x), \dots, f_n(\vec x))$. An adversary corrupts a set $I \subseteq [n]$ of parties, where $[n] = \{1, \dots, n\}$.
> - $\mathrm{REAL}_{\Pi, \mathcal{A}, I}(\vec x)$ runs the protocol $\Pi$ and outputs the adversary's view (the corrupted parties' inputs, random choices and received messages) together with the outputs of the honest parties.
> - $\mathrm{IDEAL}_{f, \mathcal{S}, I}(\vec x)$ lets the honest parties send their inputs to a trusted party $\mathcal{F}_f$, which computes $f$ and returns the outputs; the simulator $\mathcal{S}$ speaks for the corrupted parties. The output is what $\mathcal{S}$ outputs, together with the honest parties' outputs.
>
> $\Pi$ securely computes $f$ if for every efficient adversary $\mathcal{A}$ there is an efficient simulator $\mathcal{S}$ such that $\{\mathrm{REAL}_{\Pi,\mathcal{A},I}(\vec x)\} \approx_c \{\mathrm{IDEAL}_{f,\mathcal{S},I}(\vec x)\}$ for every input vector.

Two details carry the weight. The honest parties' outputs are part of both worlds, so a protocol that leaks nothing but gives honest parties a wrong answer fails; for randomised functionalities the joint distribution of view and outputs matters too. And the simulator receives only $\{x_i, f_i(\vec x) : i \in I\}$, the corrupted parties' inputs and outputs, so anything the adversary computes from its real view could have been computed from those. Canetti's 2000 paper and Goldreich's textbook give the definition in this form.

**A simulator for Diffie-Hellman PSI.** A semi-honest Bob receives $|X|$ values $H(x)^a$, and his ideal output is just $|X|$, so his simulator outputs $|X|$ random non-identity group elements. The program compares the two in the toy group of order 11. With one item the real view is uniform, exactly the simulator's. With two items, real pairs share one exponent, which anyone can test in so small a group by computing discrete logarithms. In a large group that test is the DDH problem, so the simulator works there.

```python title="psi_view.py"
# What Bob sees in Diffie-Hellman PSI, and what a simulator that knows only
# |X| can produce, in the subgroup of order 11 modulo 23. For learning only.
p, q = 23, 11
group = sorted({x * x % p for x in range(1, p)})   # the squares mod 23
others = [u for u in group if u != 1]
h1, h2 = 9, 13                                     # toy H(alice), H(bob)

one_real = sorted(pow(h1, a, p) for a in range(1, q))
print("one item, real views:", one_real)
print("same as the simulator's choices:", one_real == others)

two_real = {(pow(h1, a, p), pow(h2, a, p)) for a in range(1, q)}
two_sim = {(u, v) for u in others for v in others}
print("two items:", len(two_real), "real pairs,", len(two_sim), "simulated")

def dlog(base, y):                                 # easy only in a tiny group
    return next(e for e in range(q) if pow(base, e, p) == y)

same_a = lambda u, v: dlog(h1, u) == dlog(h2, v)   # one exponent for both?
print("test passes on real pairs:", all(same_a(u, v) for u, v in two_real))
print("test passes on simulated pairs:", sum(same_a(u, v) for u, v in two_sim))
```

```text id="psi-view-out"
one item, real views: [2, 3, 4, 6, 8, 9, 12, 13, 16, 18]
same as the simulator's choices: True
two items: 10 real pairs, 100 simulated
test passes on real pairs: True
test passes on simulated pairs: 10
```

The test accepts every real pair and only 10 of the 100 simulated ones, a tenth. A distinguisher this good exists only because the group is tiny.

<Quiz id="q4" />

## Composition and the hybrid model {#composition}

Protocols are built from parts: a two-party computation calls oblivious transfer thousands of times, and threshold signing calls commitments and zero-knowledge proofs. A proof should treat each part as ideal.

In the **$\mathcal{F}_X$-hybrid model** a protocol may call an ideal functionality $\mathcal{F}_X$ as a trusted subroutine. The common ones are $\mathcal{F}_{OT}$ for oblivious transfer, $\mathcal{F}_{COM}$ for commitment, $\mathcal{F}_{ZK}$ for zero-knowledge proofs and $\mathcal{F}_{rand}$ for shared random coins.

> [!THEOREM] Sequential composition (Canetti, 2000)
> Suppose $\Pi$ securely computes $f$ in the $\mathcal{F}$-hybrid model and $\rho$ securely computes $\mathcal{F}$. Then the protocol obtained by replacing each call to $\mathcal{F}$ with a run of $\rho$ securely computes $f$, provided the runs happen one after another, with nothing else running at the same time.

The direction matters: the proof is done once with ideal calls, and the theorem lets the real subprotocol take their place. No such guarantee holds in general for parallel or concurrent runs. Many stand-alone simulators **rewind** the adversary, rerunning it from an earlier point with fresh challenges, as in [rewinding arguments](/reduction-proofs#rewinding). When sessions interleave, rewinding one can force the simulator to repeat messages already sent in another, and the simulation can fail or take exponential time. An Internet server runs many sessions at once, so this is the common case.

The ideal functionality must match the adversary. For semi-honest security of a deterministic function it simply computes $f$. For malicious security with a dishonest majority, Cleve's 1986 result rules out fairness, so the functionality hands the corrupted parties their outputs first and lets the adversary decide whether the honest parties get theirs or an abort symbol $\bot$. This is **security with abort**, and every hybrid functionality in a malicious proof carries the same option.

## Universal composability {#uc}

Canetti's **universal composability** (UC) framework, published in 2001, adds an **environment** $\mathcal{Z}$: a machine that chooses the inputs of all parties, reads all their outputs and talks freely with the adversary during the whole execution. The environment stands for everything else in the world, including other sessions of the same protocol.

> [!DEFINITION] UC security
> $\Pi$ UC-realises $\mathcal{F}$ if for every adversary $\mathcal{A}$ there is a simulator $\mathcal{S}$ such that for every environment $\mathcal{Z}$, the output bit of $\mathcal{Z}$ interacting with $\Pi$ and $\mathcal{A}$ is computationally indistinguishable from its output interacting with $\mathcal{F}$ and $\mathcal{S}$:
> $$\mathrm{EXEC}_{\Pi,\mathcal{A},\mathcal{Z}} \approx_c \mathrm{EXEC}_{\mathcal{F},\mathcal{S},\mathcal{Z}}.$$

![Two panels separated by an approximately-equal sign. In the real-world panel an environment Z sends inputs to P1 and P2 and reads their outputs, P1 and P2 run protocol Pi, and an adversary A corrupts P2 and is joined to Z by a dashed line. In the ideal-world panel the same environment Z talks to dummy parties P1 and P2, which forward to a trusted F, and a simulator S talks to F and is joined to Z by a dashed line. A line at the bottom says Z outputs its guess: real or ideal.](figures/uc-worlds.svg)

*Figure 3. The environment drives both worlds and talks with the adversary or simulator throughout; it must not be able to tell which world it is in.*

Because the environment talks with the adversary throughout, the simulator cannot rewind without being noticed; UC simulators work straight-line, in one pass. The reward is the **UC composition theorem**. Once $\Pi$ UC-realises $\mathcal{F}$, any protocol that uses $\mathcal{F}$ may have every call replaced by $\Pi$, even with any number of concurrent copies scheduled by the adversary. The price is higher cost and harder proofs.

**Setup is unavoidable.** Canetti and Fischlin proved in 2001 that no two-party protocol UC-realises bit commitment in the plain model, even with computational assumptions, and Canetti, Kushilevitz and Lindell extended the impossibility in 2003 to a wide class of functionalities. UC protocols therefore rely on a setup: an honestly generated common reference string, a random oracle, or tamper-proof hardware tokens. The setup is created once and reused, and because one string shared by many sessions links them, the reuse needs its own treatment: joint-state UC (Canetti and Rabin, 2003) or generalised UC (Canetti and colleagues, 2007).

> [!DEEPER] Going deeper: why commitment needs setup
> The simulator for a corrupt committer must read the committed bit from the commitment alone, straight-line, so that it can hand the bit to $\mathcal{F}_{COM}$. The simulator for a corrupt receiver must commit to nothing in particular and later open to whatever bit $\mathcal{F}_{COM}$ reveals. In the plain model the simulator has no advantage over a real party, so a receiver could also extract, which breaks hiding, or a committer could also equivocate, which breaks binding. A common reference string gives the simulator a trapdoor that real parties lack, such as the decryption key for a public key placed in the string, which lets it extract.

The hybrid model pays off here. Prove a two-party protocol secure in the $\mathcal{F}_{OT}$-hybrid model once, then plug in any OT that UC-realises $\mathcal{F}_{OT}$. A Diffie-Hellman OT can be exchanged for the lattice-based OT of Peikert, Vaikuntanathan and Waters (2008) to resist quantum attacks, with no new proof for the outer protocol.

<Quiz id="q5" />

## Static and adaptive corruption {#adaptive}

So far the corrupted set $I$ was fixed before the protocol starts: **static** corruption. An **adaptive** adversary may corrupt parties at any time, choosing whom to attack from what it has seen, and receives the corrupted party's whole state, including its past random choices. Adaptive security is strictly stronger (Canetti, Feige, Goldreich and Naor, 1996; Canetti, Damgård, Dziembowski, Ishai and Malkin separated the notions in 2004). It fits an attacker who watches traffic and then breaks into the most interesting server.

The difficulty lies with the simulator. It must produce honest parties' messages before it knows their inputs, and when a party is corrupted later, it must produce an input and random choices that explain those messages. A ciphertext under a public key commits to its plaintext, and the simulator is stuck. The one-time pad shows the escape: the simulator sends a random string $c$, and when the party's message $m$ becomes known, it claims the key was $c \oplus m$, since any $c$ explains any $m$. **Non-committing encryption** (Canetti, Feige, Goldreich and Naor) gives this property with public keys at a high cost per bit. The cheaper alternative assumes **erasures**: parties delete their ephemeral randomness after use, as Beaver and Haber proposed in 1992, leaving less state to explain. Erasure is an assumption about the implementation, and real memory does not always forget.

BGW is known to be adaptively secure: it is perfectly secure, Damgård and Nielsen gave a UC proof in 2014, and Asharov, Cohen and Shochat gave a proof with an efficient simulator in 2022. The usual proofs for SPDZ and for the two-ciphertext garbling of Zahur, Rosulek and Evans cover static corruption.

<Quiz id="q6" />

## Semi-honest, covert and malicious {#covert}

A **semi-honest** adversary follows the protocol and studies what it sees. A **malicious** adversary may follow any strategy; for computational protocols it is still an efficient algorithm, so "any deviation" describes its behaviour, while its computing power stays bounded. Between them, Aumann and Lindell (2007) defined **covert** adversaries: they may cheat, but any attempt is detected with probability at least $\epsilon$, the **deterrence factor**, and the honest parties then learn who cheated.

Cut-and-choose gives the simplest version of the idea. The garbler prepares $\ell$ garbled copies of the circuit; the evaluator picks one at random to evaluate and asks for the other $\ell - 1$ to be opened and checked. A cheat confined to one copy escapes only if that copy is the one evaluated, so

$$
\epsilon = 1 - \frac{1}{\ell}.
$$

Two copies give $\epsilon = 1/2$ and four give $3/4$. Covert protocols are often only a little more expensive than semi-honest ones.

Deterrence is an economic argument. If an undetected cheat gains $G$ and a detected one costs $P$, cheating pays only when $(1 - \epsilon)\,G > \epsilon\,P$. With $\epsilon = 1/2$, a gain of 10 against a penalty of 100 gives an expected $5 - 50 = -45$. The argument needs a penalty, so covert security suits named, accountable parties under contract, and anonymous Internet bidders have nothing to lose.

| Model | A corrupt party may | Guarantee | Cost | Typical use |
|---|---|---|---|---|
| Semi-honest | analyse what it sees | privacy of the transcript | lowest | regulated banks, hospitals under contract |
| Covert | cheat, risking detection | cheats caught with probability $\epsilon$ | a little above semi-honest | named, accountable companies |
| Malicious | do anything efficient | full simulation, usually with abort | highest, varying with circuit and network | asset custody, public auctions |

Semi-honest security fits parties whose legal and reputational incentives keep them honest, where the threat is a curious insider or a stolen transcript.

<Quiz id="q7" />

## Choosing a protocol {#matrix}

The protocols of the previous chapters fill different cells of a design matrix. Here $t$ counts corrupted parties among $n$.

| Protocol | Security | Adversary | Corruptions | Rounds |
|---|---|---|---|---|
| BGW | information-theoretic | semi-honest or malicious | $t < n/2$ semi-honest, $t < n/3$ malicious | grow with circuit depth |
| GMW with OT extension | computational | semi-honest | any $t \le n - 1$ | grow with circuit depth |
| SPDZ | computational | malicious | any $t \le n - 1$, with preprocessing | online rounds grow with depth |
| Yao with optimised garbling | computational | semi-honest | two parties | constant |
| Authenticated garbling | computational | malicious | two or $n$ parties | constant |
| BMR | computational | semi-honest or malicious | $n$ parties | constant |

Two questions settle most choices. The first is trust: how many servers can be assumed honest, and might they cheat actively? An honest majority permits information-theoretic protocols such as BGW, while a dishonest majority with active cheating calls for SPDZ or authenticated garbling. The second is latency. On a wide-area network round trips dominate and constant-round garbling ([Yao, BMR](/garbled-circuits-in-depth)) wins; on a fast local network, secret-sharing protocols, whose rounds grow with depth, profit from their cheap local arithmetic.

Whatever the choice, a claim of "malicious security" is incomplete until it states the corruption threshold, static or adaptive corruption, stand-alone or UC security, and whether the adversary may abort.

<Quiz id="q8" />

## A last exercise: screening customers against a watch list {#exercise}

Bank A wants to screen its 400,000 customers against the 50,000 names on Bank B's watch list. Only Bank A should learn the matches, and both banks are regulated institutions that sign a contract with each other. Choose the kind of PSI protocol and the adversary model, size the cuckoo table, count the sender's entries, and say what each bank still learns.

> [!SOLUTION] Show solution
> 1. Bank A, which learns the output, is the receiver; Bank B is the sender. With sets this large, an OPRF-based protocol built on OT extension, in the style of KKRT, beats Diffie-Hellman PSI, whose exponentiations would dominate.
> 2. The receiver's cuckoo table has $1.2 \times 400{,}000 = 480{,}000$ bins with three hash functions, one OPRF instance per bin.
> 3. The sender places each name in all three candidate bins: $3 \times 50{,}000 = 150{,}000$ entries.
> 4. Both banks are named, accountable and bound by contract, so covert security with a deterrence factor such as $\epsilon = 1/2$ is a reasonable choice; malicious security would cost more without changing their incentives.
> 5. Bank A learns the matches and that B's list has 50,000 names; Bank B learns that A screened 400,000 customers, unless both pad their sets. To stop Bank A from probing the list one name at a time, the contract should limit how often it may run the protocol and require a minimum set size.

The next chapter turns from computing among several parties to computing on encrypted data held by one: [homomorphic encryption](/homomorphic-encryption-and-bootstrapping).
