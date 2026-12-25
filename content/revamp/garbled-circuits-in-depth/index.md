---
title: "Garbled Circuits in Depth: Point-and-Permute, Free XOR, Half-Gates and BMR"
slug: "garbled-circuits-in-depth"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a garbled circuit is defined, made small and made safe: point-and-permute, free XOR, row reduction and half-gates, the lower bound they meet, cut-and-choose and authenticated garbling against a cheating garbler, and BMR, which garbles for many parties in a constant number of rounds."
tags: [cryptography, mpc, garbled-circuits, point-and-permute, free-xor, half-gates, cut-and-choose, bmr]
series: "cryptography"
series_order: 65
teaches: [crypto-yao-garbled-table, crypto-garbling-scheme-definition, crypto-point-and-permute, crypto-free-xor, crypto-correlation-robust-hash, crypto-garbled-row-reduction, crypto-half-gates, crypto-garbling-lower-bound, crypto-three-halves-garbling, crypto-cut-and-choose, crypto-selective-failure-attack, crypto-authenticated-garbling, crypto-bmr-protocol, crypto-constant-round-mpc]
mentions: [crypto-oblivious-transfer, crypto-ot-extension, crypto-gmw-bgw-preview, crypto-random-oracle-model, crypto-prf, crypto-spdz, crypto-information-theoretic-mac, crypto-fixed-key-aes-hashing]
prerequisites: [secret-sharing-and-the-mpc-problem, oblivious-transfer, pseudorandomness, applications-of-hash-functions]
merged_from: []
---

The [garbled AND gate](/secret-sharing-and-the-mpc-problem#garbled) met earlier in the series works, but it is wasteful. The evaluator decrypts rows until one looks right, every gate costs four ciphertexts, and nothing stops a garbler who encrypts the wrong circuit. This chapter follows the ideas that turned that sketch into a practical protocol: a precise definition of what garbling must hide, point-and-permute, free XOR, row reduction and half-gates, the lower bound that half-gates meet and the construction that slips under it, two defences against a cheating garbler, and BMR, which garbles one circuit for many parties in a constant number of rounds.

**Prerequisites:** the [first garbled AND gate and the millionaires example](/secret-sharing-and-the-mpc-problem#garbled), [oblivious transfer](/oblivious-transfer), which delivers the evaluator's input labels, [pseudorandom functions](/pseudorandomness#prf) and the [random oracle model](/applications-of-hash-functions#random-oracle).

## Yao's four-row table {#yao-table}

In Yao's protocol the garbler, Alice, gives every wire $w$ two random labels $k_w^0, k_w^1 \in \{0,1\}^\kappa$, one for each bit, where $\kappa$ is the security parameter (128 in practice). For a logic gate $g$ with input wires $a$, $b$ and output wire $c$ she builds the table

$$
T_g = \bigl\{\, E_{k_a^u,\,k_b^v}\bigl(k_c^{\,g(u,v)}\bigr) : (u,v) \in \{0,1\}^2 \,\bigr\},
$$

four ciphertexts in a random order. The evaluator, Bob, holds one label for each input wire, so exactly one row was encrypted under his pair of keys. He does not know which row that is. The encryption $E$ must therefore let him recognise a decryption under the wrong keys, which ordinary encryption does not promise: a scheme secure against chosen-plaintext attacks may turn a wrong key into a random-looking string without any sign of failure. The usual remedy is redundancy. Alice encrypts the label together with a fixed pattern, and Bob accepts a row only when the pattern appears.

The program below makes the pattern deliberately short. Each label is 14 random bytes followed by two zero bytes, so it is 16 bytes long but carries only 112 random bits. A row is the output label XORed with the first 16 bytes of SHA-256 of the two input labels. Bob tries the rows in their shuffled order and keeps the first whose decryption ends in two zero bytes. The program garbles and evaluates a fresh AND gate 80,000 times. Like every program in this chapter it is a toy for learning; real systems use a vetted MPC library.

```python title="yao_gate.py"
# Yao's garbled AND gate with a 16-bit marker, garbled and evaluated 80,000 times.
# For learning only; real systems use a vetted MPC library.
import hashlib, random

rng = random.Random(5)                 # seeded so the run repeats, and so predictable
MARK = bytes(2)                        # a correct row ends in two zero bytes

def enc(ka, kb, m):                    # XOR m with a pad from SHA-256 (its own inverse)
    pad = hashlib.sha256(ka + kb).digest()[:16]
    return bytes(x ^ y for x, y in zip(pad, m))

TRIALS, wrong, tried = 80_000, 0, 0
for _ in range(TRIALS):
    a, b, c = [[rng.randbytes(14) + MARK for v in (0, 1)] for w in "abc"]
    rows = [enc(a[u], b[v], c[u & v]) for u in (0, 1) for v in (0, 1)]
    rng.shuffle(rows)
    u, v = rng.randrange(2), rng.randrange(2)
    for row in rows:                   # trial decryption: keep the first valid-looking row
        tried += 1
        out = enc(a[u], b[v], row)
        if out.endswith(MARK):
            break
    wrong += out != c[u & v]
print(f"{TRIALS} evaluations, {tried / TRIALS:.2f} rows tried on average")
print(f"wrong labels accepted: {wrong} (about {TRIALS * 1.5 / 2**16:.1f} expected)")
```

```text output-of="yao_gate"
80000 evaluations, 2.50 rows tried on average
wrong labels accepted: 2 (about 1.8 expected)
```

The correct row is equally likely to sit in any of the four places, so Bob decrypts $(1+2+3+4)/4 = 2.5$ rows on average, of which 1.5 are wrong. A wrong row decrypts to a random-looking string whose last two bytes are zero with probability $2^{-16}$, so about $80{,}000 \times 1.5 \times 2^{-16} \approx 1.8$ false accepts are expected, and this run had 2. Each false accept gives Bob a string that is neither $k_c^0$ nor $k_c^1$, and the rest of the circuit then evaluates to nonsense. A marker of $\kappa$ zero bits makes the failure negligible, at the price of a ciphertext twice as long as a label.

The toy has two more flaws that real schemes avoid. It shuffles with Python's `random` module, a Mersenne Twister whose future outputs can be predicted from its past outputs. A Bob who predicts the shuffle knows which input pair his row belongs to, and so learns Alice's input bits. A cryptographic generator such as `secrets` fixes this, and point-and-permute, below, removes the shuffle altogether. The hash also omits the gate's number, so two AND gates that read the same pair of wires would use the same pads; real schemes always mix a gate identifier into the hash.

<Quiz id="q1" />

## Garbling schemes: Garble, Encode, Eval, Decode {#garbling-schemes}

Yao's protocol mixes two ingredients: a way to encrypt a circuit, and a protocol that hands Bob the labels for his input. In 2012 Bellare, Hoang and Rogaway separated the first ingredient into an object of its own, the **garbling scheme**, so that every optimisation in this chapter can be proved secure once and then used in any protocol.

> [!DEFINITION] Garbling scheme
> A garbling scheme consists of four algorithms.
> - $\mathsf{Garble}(1^\kappa, C) \to (\tilde C, e, d)$ produces a garbled circuit $\tilde C$, encoding information $e$ (both labels of every input wire) and decoding information $d$ (what the output labels mean).
> - $\mathsf{Encode}(e, x) \to \tilde x$ picks the label of each input bit.
> - $\mathsf{Eval}(\tilde C, \tilde x) \to \tilde y$ evaluates the garbled circuit one logic gate at a time.
> - $\mathsf{Decode}(d, \tilde y) \to y$ turns the output labels into bits.
>
> The scheme is **correct** if $\mathsf{Decode}(d, \mathsf{Eval}(\tilde C, \mathsf{Encode}(e, x))) = C(x)$ for every circuit $C$ and input $x$.

Security is a simulation statement. There must be a simulator $\mathsf{Sim}(1^\kappa, \phi(C), C(x))$ that outputs a triple $(\tilde C, \tilde x, d)$ which no efficient algorithm can tell apart from the triple produced by Garble and Encode. Here $\phi(C)$ is the side information the garbled circuit is allowed to leak, normally the **topology**: the numbers of inputs, outputs and gates, and which wires feed which gate. The simulator never sees $x$. Whatever Bob can compute from the garbled circuit, his labels and $d$, he could therefore have computed from the output and the topology alone, so he learns nothing more about the inputs than $C(x)$ reveals.

In the two-party protocol the four algorithms appear in order. Alice runs Garble and sends $\tilde C$, the labels for her own input bits and $d$. Bob obtains the label for each of his input bits by oblivious transfer, runs Eval and then Decode. A security proof for the protocol combines the garbling simulator with the simulators for the oblivious transfers.

<Quiz id="q2" />

## Point-and-permute: one row instead of four {#point-and-permute}

Beaver, Micali and Rogaway introduced point-and-permute in 1990, and it replaces trial decryption with a pointer. For every wire $w$ Alice picks a secret random **permute bit** $\pi_w$. The label for the value $v$ carries a public **select bit**

$$
\sigma_w = v \oplus \pi_w ,
$$

stored, for instance, in the label's last bit. Alice sorts each logic gate's four rows by the select bits of the labels that open them, so Bob, holding labels with select bits $\sigma_a$ and $\sigma_b$, decrypts row number $2\sigma_a + \sigma_b$ and no other. The row also gives him the output label together with its select bit, which points into the next gate's table.

The select bit does not betray the value. Because $\pi_w$ is uniform and secret, $\sigma_w$ is the value one-time-padded with $\pi_w$, and Bob sees a single uniform bit on each wire. The row order is now fixed by the secret permute bits, so there is nothing to shuffle and no need for a validity pattern: a ciphertext can be exactly as long as a label, and Bob makes one decryption per logic gate instead of 2.5 on average.

**An example.** Let $\pi_a = 1$, $\pi_b = 0$ and $\pi_c = 1$. On wire $a$ the value 0 has select bit 1 and the value 1 has select bit 0; on wire $b$ the select bit equals the value. The row in position $(\sigma_a, \sigma_b)$ therefore belongs to the inputs $(a, b) = (\sigma_a \oplus 1, \sigma_b)$, as Figure 1 shows. Suppose Bob's labels stand for $(a, b) = (1, 0)$. Their select bits are $(0, 0)$, so he opens row $2 \cdot 0 + 0 = 0$. That row was made for the inputs $(1, 0)$, whose AND is 0, so he obtains $k_c^0$, and its select bit is $0 \oplus 1 = 1$. Bob learns that his output label has select bit 1 and nothing about whether it stands for 0 or 1.

![A table of the four garbled rows of the example AND gate, sorted by select bits. Each row shows its position, its pair of select bits, the input pair it was made for, which only Alice knows, and the output label it encrypts together with that label's select bit. The first row is highlighted because Bob's labels point to it.](figures/point-and-permute.svg)

*Figure 1. Point-and-permute on an AND gate. Bob reads only the select bits, which point to row 0; the input pair column is known to Alice alone.*

<Quiz id="q3" />

## Free XOR {#free-xor}

Kolesnikov and Schneider showed in 2008 that XOR gates need no garbling at all if all wires share one secret difference between their labels. Alice picks a global offset $\Delta \in \{0,1\}^\kappa$ and sets $k_w^1 = k_w^0 \oplus \Delta$ on every wire. For an XOR gate $c = a \oplus b$ she defines $k_c^0 = k_a^0 \oplus k_b^0$. Then for all input bits

$$
\begin{aligned}
k_a^u \oplus k_b^v &= k_a^0 \oplus k_b^0 \oplus (u \oplus v)\,\Delta \\
&= k_c^{\,u \oplus v},
\end{aligned}
$$

so Bob gets the output label by XORing his two input labels. The gate has no table and costs no communication. A NOT gate is free as well: it is an XOR with the constant 1, and Alice implements it by swapping the meaning of the wire's two labels.

Two details connect free XOR with point-and-permute. A wire's two labels must carry different select bits, so Alice forces the last bit of $\Delta$ to be 1, and then $\sigma(k_w^1) = \sigma(k_w^0) \oplus 1$ on every wire. AND gates still need four rows, and their output labels must respect the offset too: $k_c^0$ is fresh and $k_c^1 = k_c^0 \oplus \Delta$. Each row is the output label XORed with a hash $H(k_a^u, k_b^v, \mathit{gid})$ of the two input labels and the gate's number $\mathit{gid}$. The program below garbles an XOR gate $x = a \oplus b$ and an AND gate $c = a \wedge b$ with the permute bits of the example above.

```python id="free-xor-core"
D = zero_label(1)                      # global offset Delta: random, last bit 1
K = {"a": zero_label(1), "b": zero_label(0), "c": zero_label(1)}
K["x"] = xor(K["a"], K["b"])           # XOR gate x = a ^ b: no table at all
label = lambda w, v: xor(K[w], D) if v else K[w]
gid = (7).to_bytes(4, "big")           # gate number, mixed into every hash
table = [None] * 4                     # AND gate c = a & b: rows sorted by select bits
for u in (0, 1):
    for v in (0, 1):
        ka, kb = label("a", u), label("b", v)
        table[2 * sel(ka) + sel(kb)] = xor(H(ka, kb, gid), label("c", u & v))
for u in (0, 1):                       # the evaluator: one hash per AND gate
    for v in (0, 1):
        ka, kb = label("a", u), label("b", v)
        row = 2 * sel(ka) + sel(kb)
        kc, kx = xor(H(ka, kb, gid), table[row]), xor(ka, kb)
        assert kc == label("c", u & v) and kx == label("x", u ^ v)
        print(f"a={u} b={v}: opens row {row}, gets k_c^{u & v} (select bit {sel(kc)}), k_x^{u ^ v}")
```

```text id="free-xor-out"
a=0 b=0: opens row 2, gets k_c^0 (select bit 1), k_x^0
a=0 b=1: opens row 3, gets k_c^0 (select bit 1), k_x^1
a=1 b=0: opens row 0, gets k_c^0 (select bit 1), k_x^1
a=1 b=1: opens row 1, gets k_c^1 (select bit 0), k_x^0
```

<details><summary>Full program</summary>

```python title="free_xor.py"
# Point-and-permute with free XOR: an XOR gate and an AND gate on wires a and b.
# For learning only; real systems use a vetted MPC library.
import hashlib, secrets

def H(*parts):                         # hash labels and a gate number to 16 bytes
    return hashlib.sha256(b"".join(parts)).digest()[:16]
def xor(x, y):
    return bytes(i ^ j for i, j in zip(x, y))
def sel(k):                            # the select bit is the last bit of a label
    return k[-1] & 1
def zero_label(pi):                    # a random 0-label whose select bit is pi
    k = bytearray(secrets.token_bytes(16)); k[-1] = k[-1] & 0xFE | pi
    return bytes(k)

D = zero_label(1)                      # global offset Delta: random, last bit 1
K = {"a": zero_label(1), "b": zero_label(0), "c": zero_label(1)}
K["x"] = xor(K["a"], K["b"])           # XOR gate x = a ^ b: no table at all
label = lambda w, v: xor(K[w], D) if v else K[w]
gid = (7).to_bytes(4, "big")           # gate number, mixed into every hash
table = [None] * 4                     # AND gate c = a & b: rows sorted by select bits
for u in (0, 1):
    for v in (0, 1):
        ka, kb = label("a", u), label("b", v)
        table[2 * sel(ka) + sel(kb)] = xor(H(ka, kb, gid), label("c", u & v))
for u in (0, 1):                       # the evaluator: one hash per AND gate
    for v in (0, 1):
        ka, kb = label("a", u), label("b", v)
        row = 2 * sel(ka) + sel(kb)
        kc, kx = xor(H(ka, kb, gid), table[row]), xor(ka, kb)
        assert kc == label("c", u & v) and kx == label("x", u ^ v)
        print(f"a={u} b={v}: opens row {row}, gets k_c^{u & v} (select bit {sel(kc)}), k_x^{u ^ v}")
```

</details>

The labels are drawn from `secrets`, yet the output is the same on every run, because the permute bits are fixed and the program prints only what they determine. The third line is the example of Figure 1: the inputs $(1, 0)$ open row 0 and give $k_c^0$ with select bit 1. The XOR wire has no row, and its labels follow the same rule with $\pi_x = \pi_a \oplus \pi_b$.

**What the hash must satisfy.** Every wire's two labels now differ by the same $\Delta$, so the rows Bob cannot open are hashes of inputs that differ from his own by $\Delta$. A hash is **correlation robust** if, for a secret random $\Delta$, the values $H(x_1 \oplus \Delta), \dots, H(x_q \oplus \Delta)$ look independent and uniform even when the $x_i$ are chosen by the adversary. Kolesnikov and Schneider proved free XOR secure with $H$ modelled as a random oracle. Choi, Katz, Kumaresan and Zhou showed in 2012 that correlation robustness alone falls short, because $\Delta$ also appears outside the hash, inside the output labels, and they identified the property that suffices, **circular correlation robustness**. The CPA security of a generic cipher, which together with a way to detect wrong keys suffices for Yao's original tables, gives neither property. SHA-256 is believed, heuristically, to be correlation robust; production libraries instead build $H$ from AES under a fixed public key, which hardware AES instructions evaluate in a few cycles, and analyse it as a random permutation.

Free XOR has one unforgiving consequence. The two labels of any wire XOR to $\Delta$, so a party who ever sees both labels of a single wire learns $\Delta$ and with it both labels of every wire. Leaking the gate types does no harm: with free XOR the topology shows which gates are XOR gates, but in two-party computation the circuit is public anyway.

> [!DEEPER] Going deeper: circular correlation robustness
> Choi, Katz, Kumaresan and Zhou consider an oracle that, on a query $(x, j, b)$, returns $H(x \oplus \Delta, j) \oplus b\Delta$ for a secret $\Delta$. The hash is circular correlation robust if no efficient adversary can tell this oracle from a random function, provided it never asks the same $(x, j)$ with both values of $b$. The extra term $b\Delta$ is the point: a free-XOR table hands out hash values XORed with labels, and labels contain $\Delta$. They also show that free XOR with a hash that is only correlation robust can be insecure, so the stronger property is a real requirement.

<Quiz id="q4" />

## Row reduction: three rows per AND {#row-reduction}

Naor, Pinkas and Sumner observed in 1999 that Alice need not choose every output label freely. She can choose the label in the first row so that the first row's ciphertext is all zeros, and then leave that row out. If Bob's select bits point to row 0 he takes the hash itself as his output label. This is **garbled row reduction**, called GRR3 after the three rows that remain.

With point-and-permute and free XOR, let $(u_0, v_0)$ be the inputs whose labels have select bits $(0, 0)$. Alice sets

$$
k_c^{\,g(u_0,v_0)} = H\bigl(k_a^{u_0}, k_b^{v_0}, g\bigr),
$$

derives the other output label with the offset $\Delta$ and encrypts rows 1, 2 and 3 as before. The output wire's permute bit is no longer her choice, since the hash fixes it, but it is still uniform, which is all point-and-permute needs. Row reduction keeps XOR gates free, so an AND gate costs three ciphertexts and an XOR gate none.

<details><summary>Full program: row reduction</summary>

```python title="grr3.py"
# Row reduction (GRR3) on top of free XOR and point-and-permute: 3 rows per AND gate.
# For learning only; real systems use a vetted MPC library.
import hashlib, secrets

def H(*parts):                         # hash labels and a gate number to 16 bytes
    return hashlib.sha256(b"".join(parts)).digest()[:16]
def xor(x, y):
    return bytes(i ^ j for i, j in zip(x, y))
def sel(k):                            # the select bit is the last bit of a label
    return k[-1] & 1
def zero_label(pi):                    # a random 0-label whose select bit is pi
    k = bytearray(secrets.token_bytes(16)); k[-1] = k[-1] & 0xFE | pi
    return bytes(k)

D = zero_label(1)                      # global offset Delta: random, last bit 1
K = {"a": zero_label(1), "b": zero_label(0)}
label = lambda w, v: xor(K[w], D) if v else K[w]
gid = (7).to_bytes(4, "big")
pairs = {2 * sel(label("a", u)) + sel(label("b", v)): (u, v) for u in (0, 1) for v in (0, 1)}
u0, v0 = pairs[0]                      # the input pair whose row would come first
first = H(label("a", u0), label("b", v0), gid)
K["c"] = first if (u0 & v0) == 0 else xor(first, D)   # its output label IS the hash
table = {}
for row, (u, v) in pairs.items():
    ct = xor(H(label("a", u), label("b", v), gid), label("c", u & v))
    if row == 0:
        assert ct == bytes(16)         # row 0 is all zeros, so it is never sent
    else:
        table[row] = ct
for row, (u, v) in sorted(pairs.items()):            # the evaluator
    ka, kb = label("a", u), label("b", v)
    kc = H(ka, kb, gid) if row == 0 else xor(H(ka, kb, gid), table[row])
    assert kc == label("c", u & v)
    print(f"row {row}: a={u} b={v} gives k_c^{u & v}")
print(f"ciphertexts sent for the AND gate: {len(table)}")
```

```text output-of="grr3"
row 0: a=1 b=0 gives k_c^0
row 1: a=1 b=1 gives k_c^1
row 2: a=0 b=0 gives k_c^0
row 3: a=0 b=1 gives k_c^0
ciphertexts sent for the AND gate: 3
```

</details>

## Half-gates: two ciphertexts per AND gate {#half-gates}

Zahur, Rosulek and Evans halved the AND gate in 2015. Their idea is to split one AND into two simpler ANDs, each of which has an input that one of the parties already knows. For any bit $p$,

$$
a \wedge b = (a \wedge p) \oplus \bigl(a \wedge (b \oplus p)\bigr).
$$

Take $p = \pi_b$, the permute bit of wire $b$, which Alice knows. Then $b \oplus p = \sigma_b$ is the select bit of Bob's label on wire $b$, which Bob knows. The first of the two AND gates is the **generator half gate**, with an input the garbler knows; the second is the **evaluator half gate**, with an input the evaluator knows; and the XOR that joins them is free.

**The generator half gate** computes $a \wedge p$ for a bit $p$ that Alice knows, so it is either the constant 0 or a copy of $a$. It is a logic gate with one input and two rows, and row reduction removes one of them. Alice sends

$$
T_G = H(k_a^0) \oplus H(k_a^1) \oplus p\,\Delta ,
$$

and Bob, holding the label of $a$ with select bit $\sigma_a$, outputs $H(k_a) \oplus \sigma_a T_G$. The two possible results differ by exactly $p\,\Delta$, which is the free-XOR encoding of $a \wedge p$.

**The evaluator half gate** computes $a \wedge s$ where $s = b \oplus p$ is Bob's select bit on wire $b$. When $s = 0$ this AND gate outputs the constant 0, and when $s = 1$ it outputs a copy of $a$. Alice sends

$$
T_E = H(k_b^0) \oplus H(k_b^1) \oplus k_a^0 .
$$

If $s = 0$, Bob outputs $H(k_b)$. If $s = 1$, he outputs $H(k_b) \oplus T_E \oplus k_a$, which cancels the hash he holds, replaces it with the other one, and adds the difference between his label of $a$ and $k_a^0$, that is, $a\Delta$. In both cases he uses only hashes of labels he has, so the label he lacks stays hidden.

The output label is the XOR of the two halves, $k_c^0 = W_G^0 \oplus W_E^0$, where $W_G^0$ and $W_E^0$ are the 0-labels of the two half gates. Alice sends two ciphertexts per AND gate and makes four hash calls; Bob makes two. In the code, each hash also takes a tweak derived from the gate number, so that no two gates share pads.

```python id="half-gates-core"
def garble_and(A0, B0, R, j):          # 0-labels of a and b, offset R, gate number j
    pa, pb = lsb(A0), lsb(B0)          # permute bits, known only to the garbler
    hA0, hA1 = H(A0, 2 * j, "garbler"), H(xor(A0, R), 2 * j, "garbler")
    hB0, hB1 = H(B0, 2 * j + 1, "garbler"), H(xor(B0, R), 2 * j + 1, "garbler")
    TG = xor(hA0, hA1, times(pb, R))   # generator half: computes a AND pb
    TE = xor(hB0, hB1, A0)             # evaluator half: computes a AND (b xor pb)
    C0 = xor(hA0, times(pa, TG), hB0, times(pb, xor(TE, A0)))
    return (TG, TE), C0

def eval_and(Wa, Wb, table, j):        # the evaluator's labels and the two ciphertexts
    TG, TE = table
    WG = xor(H(Wa, 2 * j, "evaluator"), times(lsb(Wa), TG))
    WE = xor(H(Wb, 2 * j + 1, "evaluator"), times(lsb(Wb), xor(TE, Wa)))
    return xor(WG, WE)
```

```text id="half-gates-out"
1000 AND gates, 4 inputs each: every output label correct
ciphertexts per AND gate: 2
hash calls per gate: garbler 4, evaluator 2
```

<details><summary>Full program</summary>

```python title="half_gates.py"
# Half-gates garbling of AND (Zahur, Rosulek and Evans, 2015) with free XOR.
# For learning only; real systems use a vetted MPC library and fixed-key AES.
import hashlib, secrets

CALLS = {"garbler": 0, "evaluator": 0}

def H(k, j, who):                      # hash a label with a tweak j, count the call
    CALLS[who] += 1
    return hashlib.sha256(k + j.to_bytes(8, "big")).digest()[:16]
def xor(*xs):
    out = bytes(16)
    for x in xs:
        out = bytes(i ^ j for i, j in zip(out, x))
    return out
def lsb(k):                            # select bit: last bit of a label
    return k[-1] & 1
def times(bit, k):                     # bit * label: the label or zeros
    return k if bit else bytes(16)

def garble_and(A0, B0, R, j):          # 0-labels of a and b, offset R, gate number j
    pa, pb = lsb(A0), lsb(B0)          # permute bits, known only to the garbler
    hA0, hA1 = H(A0, 2 * j, "garbler"), H(xor(A0, R), 2 * j, "garbler")
    hB0, hB1 = H(B0, 2 * j + 1, "garbler"), H(xor(B0, R), 2 * j + 1, "garbler")
    TG = xor(hA0, hA1, times(pb, R))   # generator half: computes a AND pb
    TE = xor(hB0, hB1, A0)             # evaluator half: computes a AND (b xor pb)
    C0 = xor(hA0, times(pa, TG), hB0, times(pb, xor(TE, A0)))
    return (TG, TE), C0

def eval_and(Wa, Wb, table, j):        # the evaluator's labels and the two ciphertexts
    TG, TE = table
    WG = xor(H(Wa, 2 * j, "evaluator"), times(lsb(Wa), TG))
    WE = xor(H(Wb, 2 * j + 1, "evaluator"), times(lsb(Wb), xor(TE, Wa)))
    return xor(WG, WE)

R = bytearray(secrets.token_bytes(16)); R[-1] |= 1; R = bytes(R)   # Delta, last bit 1
GATES = 1000
for j in range(GATES):                 # 1000 fresh gates, all four inputs each
    A0, B0 = secrets.token_bytes(16), secrets.token_bytes(16)
    table, C0 = garble_and(A0, B0, R, j)
    for a in (0, 1):
        for b in (0, 1):
            Wc = eval_and(xor(A0, times(a, R)), xor(B0, times(b, R)), table, j)
            assert Wc == xor(C0, times(a & b, R)), "wrong output label"
print(f"{GATES} AND gates, 4 inputs each: every output label correct")
print(f"ciphertexts per AND gate: {len(table)}")
print(f"hash calls per gate: garbler {CALLS['garbler'] // GATES}, "
      f"evaluator {CALLS['evaluator'] // (4 * GATES)}")
```

</details>

![On the left, a half-gates AND box. Input labels k a u and k b v enter from the left. Inside, a generator half gate computes a AND p and an evaluator half gate computes a AND (b xor p); their outputs meet at an XOR and leave as k c of u AND v. Above the box, two ciphertexts are sent: T G for the generator half and T E for the evaluator half. On the right, a free-XOR gate takes k a u and k b v and outputs their XOR, k c of u xor v, with the note zero ciphertexts.](figures/half-gates.svg)

*Figure 2. Half-gates: an AND gate becomes two half gates joined by a free XOR, and costs two ciphertexts. An XOR gate costs none.*

## How small can an AND gate be? {#lower-bound}

Each technique so far cut the size of an AND gate while keeping XOR free. AND and XOR columns count ciphertexts of $\kappa$ bits, with the AND gate's size in bits at $\kappa = 128$ in brackets; the three-halves AND gate is $1.5\kappa + 5$ bits.

| Technique | AND (bits) | XOR |
|---|---|---|
| Yao | 4 (512) | 4 |
| free XOR | 4 (512) | 0 |
| free XOR + GRR3 | 3 (384) | 0 |
| half AND gates | 2 (256) | 0 |
| three halves | 1.5 (197) | 0 |

Zahur, Rosulek and Evans also proved that half-gates is optimal for an AND gate within a natural model, which explains why progress stopped there for several years.

> [!THEOREM] Lower bound for linear garbling (Zahur, Rosulek and Evans)
> Call a garbling scheme **linear** if every ciphertext and every output label is a linear combination over $\mathrm{GF}(2^\kappa)$ of the input labels, $\Delta$ and outputs of random-oracle calls, and the evaluator chooses its linear combination from the select bits alone. Every linear scheme that garbles an AND gate sends at least $2\kappa$ bits for it.

Half-gates meets the bound, so a smaller gate must leave the model. Rosulek and Roy did so in 2021. Their scheme cuts each label into two halves and lets the garbler send a few extra encrypted control bits that tell the evaluator how to combine the halves, a step the linear model does not allow. An AND gate then costs $1.5\kappa + 5$ bits, which is 197 bits at $\kappa = 128$. For the AES-128 circuit with 6800 AND gates used as a benchmark in the [earlier cost estimate](/secret-sharing-and-the-mpc-problem#aes-cost), the garbled tables shrink from 217,600 bytes with half-gates to $6800 \times 197 / 8 = 167{,}450$ bytes, about 23% less.

<Quiz id="q5" />

## Malicious garblers and cut-and-choose {#cut-and-choose}

Everything above assumes a semi-honest Alice. A malicious Alice can garble a different function, for example one that outputs Bob's first input bit, and Bob, who sees only random-looking ciphertexts, cannot tell. A malicious Bob is less dangerous, because the garbling hides everything except the output, but he can learn the output and then refuse to send it to Alice. Plain Yao is therefore secure only against semi-honest adversaries.

**Cut-and-choose** was the first general defence against a cheating garbler. Alice garbles $s$ independent copies of the circuit and commits to them. Bob picks a random subset to **open**: Alice reveals all the randomness of those copies, and Bob checks that each one garbles $C$. Bob evaluates the remaining copies and takes the majority output. To win, Alice needs a majority of the evaluated copies to be bad and every opened copy to be good.

Take $s = 10$ copies, of which Bob opens 5 and evaluates 5. Alice needs at least 3 bad copies among the evaluated five, and her best plan is to make exactly 3 bad. Bob's random choice of the 5 to evaluate contains all 3 with probability

$$
\frac{\binom{5}{3}}{\binom{10}{3}} = \frac{10}{120} = \frac{1}{12}.
$$

The program below searches, for each $s$, for the number of opened copies that leaves Alice the smallest chance, and finds the smallest $s$ that pushes her chance below $2^{-40}$.

```python title="cut_and_choose.py"
# Cut-and-choose: the garbler makes s copies, b of them bad; the evaluator opens o at random,
# evaluates the other e = s - o and takes the majority output.
from fractions import Fraction
from math import comb, log2

def cheat(s, o):                       # best chance that a cheating garbler goes unnoticed
    e = s - o
    b = e // 2 + 1                     # fewest bad copies that win the majority vote
    return Fraction(comb(e, b), comb(s, b)) if b <= e else Fraction(1)

def best(s):                           # the evaluator picks the o that minimises cheat
    return min((cheat(s, o), o) for o in range(s))

print(f"s=10, open 5:  chance {cheat(10, 5)}")
for s in (40, 80):
    p, o = best(s)
    print(f"s={s}, open {o}: chance 2^{log2(p):.1f}")
s = 1
while best(s)[0] > Fraction(1, 2**40):
    s += 1
p, o = best(s)
print(f"smallest s for 2^-40: {s} copies, open {o}, chance 2^{log2(p):.2f}")
print(f"bits of security per copy at s={s}: {-log2(p) / s:.3f}")
```

```text output-of="cut_and_choose"
s=10, open 5:  chance 1/12
s=40, open 26: chance 2^-14.6
s=80, open 50: chance 2^-27.5
smallest s for 2^-40: 119 copies, open 73, chance 2^-40.00
bits of security per copy at s=119: 0.336
```

Each copy buys only about a third of a bit of security, so a cheating probability of $2^{-s}$ costs roughly $3s$ copies. The published protocols of this generation needed similar numbers. shelat and Shen (2011) proved a cheating probability of about $2^{-0.32 s}$, so $2^{-40}$ took $40 / 0.32 = 125$ circuits. Lindell (2013) reduced the count to $s$ circuits for $2^{-s}$ with a cheating-recovery step: if two evaluated copies give different outputs, Bob obtains a secret that lets him recover Alice's input and compute the correct output himself. Alice then wins only if every evaluated copy is bad and every opened copy is good, and when each copy is opened independently with probability one half, that happens with probability $2^{-s}$.

The copies are not the only issue. Alice must use the same input in every evaluated copy, which needs an input-consistency check. She can also attack the oblivious transfers. In a **selective-failure attack** she offers a correct label for one value of Bob's input bit and a corrupted label for the other, then watches whether Bob aborts, which tells her his bit. The standard counter encodes each of Bob's input bits as the XOR of several random bits, so that whether he aborts is nearly independent of his real input.

<Quiz id="q6" />

## Authenticated garbling {#authenticated-garbling}

Wang, Ranellucci and Katz (2017) replaced the many copies with a single garbled circuit whose wire values are authenticated. Their tool is the **information-theoretic MAC** (IT-MAC) on bits. When one party holds a bit $x$, the other holds a random key $K$ and a global secret $\Delta$, and the holder of $x$ also gets the tag

$$
M = K \oplus x\,\Delta .
$$

To claim the other bit, the holder would have to show $K \oplus (1 \oplus x)\Delta = M \oplus \Delta$, which means guessing $\Delta$, and that succeeds with probability $2^{-\kappa}$. With toy 8-bit values $\Delta = \mathtt{0xA5}$ and $K = \mathtt{0x3C}$, the holder of $x = 1$ has $M = \mathtt{0x3C} \oplus \mathtt{0xA5} = \mathtt{0x99}$. To pass off $x = 0$ he would need the tag $\mathtt{0x3C}$, which he has never seen.

IT-MACs are XOR-homomorphic in the same way as free-XOR labels:

$$
M_x \oplus M_y = (K_x \oplus K_y) \oplus (x \oplus y)\,\Delta ,
$$

so XOR gates stay free. In a preprocessing phase the parties generate authenticated random bits for every wire and authenticated AND triples for every gate, using oblivious transfer. Each wire's permute bit is then secret-shared between Alice and Bob with MACs on both shares, and the garbled rows carry Alice's share of each masked output bit together with its MAC, which is verifiable only with a key that Bob holds. Bob checks the MAC on every row he opens. If Alice has corrupted a row, the check fails, and because the wire values are hidden behind permute bits that neither party knows alone, whether a failure happens does not depend on Bob's input.

The result is malicious security at a constant-factor overhead over the semi-honest protocol, with one garbled circuit instead of over a hundred. The same authors extended it to many parties in the same year, and the EMP toolkit implements both versions, as `emp-ag2pc` for two parties and `emp-agmpc` for many. Its authors reported it as the fastest malicious two-party protocol of its time for Boolean circuits; later work keeps reducing the cost of the preprocessing, so the best choice today depends on the circuit and the network.

<Quiz id="q7" />

## Constant rounds for many parties: BMR {#bmr}

Yao's protocol needs only a fixed number of rounds, whatever the circuit: one round of oblivious transfers for Bob's input labels and one message that carries the garbled circuit. Secret-sharing protocols such as GMW, BGW and SPDZ instead need a round of interaction for every layer of AND gates, so their round count grows with the circuit's multiplicative depth. On a local network a round trip takes well under a millisecond, but between continents it can be 100 ms or more. A circuit of AND depth 20 then spends $20 \times 100$ ms $= 2$ s waiting for round trips, however few gates it has.

Beaver, Micali and Rogaway (1990) extended garbling to $n$ parties while keeping the number of rounds constant. No single party can be the garbler, since a garbler knows both labels of every wire. Instead each party $P_i$ chooses its own share $k_w^{v,(i)} \in \{0,1\}^\kappa$ of every label, and the label of value $v$ on wire $w$ is the concatenation

$$
k_w^v = k_w^{v,(1)} \,\|\, k_w^{v,(2)} \,\|\, \cdots \,\|\, k_w^{v,(n)} .
$$

Each party knows only its own slices. A garbled row encrypts the output label under every party's slices at once, with a PRF $F$ whose output is as long as a whole label, and the number $\mathit{gid}$ of the AND gate:

$$
\begin{aligned}
\tilde T_{u,v} = {} & \textstyle\bigoplus_{i} F_{k_a^{u,(i)}}(\mathit{gid}, u, v) \\
{} \oplus {} & \textstyle\bigoplus_{i} F_{k_b^{v,(i)}}(\mathit{gid}, u, v) \\
{} \oplus {} & k_c^{\,g(u,v)} .
\end{aligned}
$$

![Three parties P1, P2 and P3, each holding a 16-byte slice of the label for wire w and value v. The three slices are placed side by side to form one joint label of 48 bytes. Each slice is also the key of that party's PRF, and the PRF outputs, each 48 bytes long, are XORed together with the output label to form one garbled row.](figures/bmr-labels.svg)

*Figure 3. A BMR label for three parties: each party contributes a slice, and the joint label is the slices side by side.*

Nobody can compute such a row alone, because it involves every party's keys. The key observation is that the PRF need not be evaluated inside the secure computation. Each party evaluates $F$ under its own slices on its own machine and feeds the results into the MPC as private inputs. What remains, XORing those inputs and choosing which output label goes into each row, is a function of constant depth, so a protocol such as BGW or GMW computes every row of every gate in parallel in $O(1)$ rounds. The parties then hold the whole garbled circuit, each evaluates it locally as Bob does in Yao's protocol, and one more round reveals the output. Evaluating $F$ inside the MPC would also be correct, but a PRF circuit has many AND gates and a large depth, so it would add many rounds and a great deal of computation and communication for every row of every gate.

As in point-and-permute, the rows must not be indexed by the true values. Each wire gets a permute bit $\lambda_w = \lambda_w^{(1)} \oplus \cdots \oplus \lambda_w^{(n)}$, XOR-shared among the parties so that nobody knows it, the rows are indexed by the masked values that the evaluator sees, and the MPC places the right output label in each row using the shared bits. The toy program below garbles one AND gate for three parties this way.

<details><summary>Full program: a BMR AND gate for three parties</summary>

```python title="bmr.py"
# A toy BMR garbled AND gate for n = 3 parties. The table is computed in the clear here; in
# BMR the parties compute it inside a constant-round MPC. For learning only.
import hashlib, secrets

N, KAPPA = 3, 16                       # parties, bytes per label share
L = N * KAPPA                          # a joint label is N shares side by side

def F(key, gid, u, v):                 # a PRF from SHA-256, stretched to L + 1 bytes
    out = b"".join(hashlib.sha256(key + bytes([gid, u, v, i])).digest() for i in range(2))
    return out[:L + 1]
def xor(*xs):
    out = bytes(L + 1)
    for x in xs:
        out = bytes(i ^ j for i, j in zip(out, x))
    return out

# each party i picks a share of every label and a share of every wire's permute bit
share = {w: [[secrets.token_bytes(KAPPA) for i in range(N)] for v in (0, 1)] for w in "abc"}
lam = {w: [secrets.randbelow(2) for i in range(N)] for w in "abc"}
perm = {w: sum(lam[w]) % 2 for w in "abc"}        # nobody knows this XOR alone
joint = lambda w, s: b"".join(share[w][s])        # the label for masked value s

gid, table = 1, {}
for sa in (0, 1):                      # rows indexed by the masked values the evaluator sees
    for sb in (0, 1):
        sc = ((sa ^ perm["a"]) & (sb ^ perm["b"])) ^ perm["c"]
        pads = [F(k, gid, sa, sb) for k in share["a"][sa] + share["b"][sb]]
        table[sa, sb] = xor(*pads, joint("c", sc) + bytes([sc]))

for a in (0, 1):                       # evaluation: anyone holding the two joint labels
    for b in (0, 1):
        sa, sb = a ^ perm["a"], b ^ perm["b"]
        ka, kb = joint("a", sa), joint("b", sb)
        keys = [ka[i * KAPPA:(i + 1) * KAPPA] for i in range(N)]
        keys += [kb[i * KAPPA:(i + 1) * KAPPA] for i in range(N)]
        out = xor(*[F(k, gid, sa, sb) for k in keys], table[sa, sb])
        kc, sc = out[:L], out[L]
        assert kc == joint("c", sc) and sc ^ perm["c"] == a & b
print(f"{N} parties: every input gives the right joint label for c")
for n in (2, 3, 10, 50):
    row = n * KAPPA                    # one row is a joint label (plus one bit, ignored here)
    print(f"n={n:>2}: row {row:>4} bytes, table {4 * row:>5} bytes, "
          f"all parties receive {n * 4 * row:>7,} bytes per AND gate")
```

```text output-of="bmr"
3 parties: every input gives the right joint label for c
n= 2: row   32 bytes, table   128 bytes, all parties receive     256 bytes per AND gate
n= 3: row   48 bytes, table   192 bytes, all parties receive     576 bytes per AND gate
n=10: row  160 bytes, table   640 bytes, all parties receive   6,400 bytes per AND gate
n=50: row  800 bytes, table  3200 bytes, all parties receive 160,000 bytes per AND gate
```

</details>

**Cost.** BMR's round count is constant, independent of both the depth and the number of parties. Constant rounds do not mean little traffic, though. A row is a joint label, $n\kappa$ bits long, and every party needs the whole table, so one AND gate with four rows delivers about $4n^2\kappa$ bits in total. With $\kappa = 128$ that is 576 bytes per AND gate for three parties and 6400 bytes for ten, against 32 bytes for a half-gates AND gate between two parties.

Later protocols kept BMR's shape and changed how the tables are made. Lindell, Pinkas, Smart and Yanai (2015) computed them with SPDZ, which gives constant-round MPC secure against a malicious majority. Hazay, Scholl and Soria-Vazquez (2017) and Wang, Ranellucci and Katz (2017) built them from OT-based preprocessing and made BMR-style protocols competitive on wide-area networks. The trade-off against secret-sharing protocols remains: those send little per AND gate in many cheap rounds, while BMR sends a lot per AND gate in a few rounds. On a fast local network the many cheap rounds tend to win, and across a wide-area network the round trips dominate and constant-round garbling tends to win. Several frameworks implement both, and the [next chapter](/secret-sharing-based-mpc-and-spdz) takes up the secret-sharing side.

<Quiz id="q8" />

## A last exercise: choosing a protocol for three sites {#last-exercise}

Three hospitals in three countries want to evaluate a Boolean circuit with 10,000 AND gates, 30,000 XOR gates and AND depth 30 on their joint data. The round trip between any two sites is 100 ms, the security parameter is $\kappa = 128$, and every link carries 1 Gbit/s. Compare a secret-sharing protocol that needs one round trip per AND layer with a BMR protocol, assuming that the BMR protocol finishes in 4 round trips. Count only round-trip waiting time and the BMR garbled tables, and ignore the rest.

> [!SOLUTION] Show solution
> 1. The secret-sharing protocol waits $30 \times 100$ ms $= 3$ s for round trips.
> 2. The BMR protocol waits $4 \times 100$ ms $= 0.4$ s.
> 3. A BMR AND gate for $n = 3$ delivers $4n^2\kappa = 4 \times 9 \times 128 = 4608$ bits, which is 576 bytes, so the tables total $10{,}000 \times 576 = 5{,}760{,}000$ bytes. XOR gates add nothing.
> 4. Shared over three links of 1 Gbit/s, sending the tables takes about
>
>    $$
>    \frac{5{,}760{,}000 \times 8}{3 \times 10^9}\ \text{s} \approx 15\ \text{ms}.
>    $$
>
> 5. BMR needs about $0.4 + 0.015 \approx 0.42$ s against 3 s, so constant rounds win here. On a local network with round trips of a fraction of a millisecond the 3 s would shrink to a few milliseconds, and the secret-sharing protocol, which sends far less data, would come out ahead.

## Sources {#sources}

- Yao, "How to Generate and Exchange Secrets", FOCS 1986.
- Beaver, Micali and Rogaway, "The Round Complexity of Secure Protocols", STOC 1990.
- Naor, Pinkas and Sumner, "Privacy Preserving Auctions and Mechanism Design", ACM EC 1999.
- Kolesnikov and Schneider, "Improved Garbled Circuit: Free XOR Gates and Applications", ICALP 2008.
- shelat and Shen, "Two-Output Secure Computation with Malicious Adversaries", EUROCRYPT 2011.
- Bellare, Hoang and Rogaway, "Foundations of Garbled Circuits", ACM CCS 2012.
- Choi, Katz, Kumaresan and Zhou, "On the Security of the Free-XOR Technique", TCC 2012.
- Lindell, "Fast Cut-and-Choose Based Protocols for Malicious and Covert Adversaries", CRYPTO 2013.
- Bellare, Hoang, Keelveedhi and Rogaway, "Efficient Garbling from a Fixed-Key Blockcipher", IEEE S&P 2013.
- Zahur, Rosulek and Evans, "Two Halves Make a Whole: Reducing Data Transfer in Garbled Circuits Using Half Gates", EUROCRYPT 2015 (an AND gate in two ciphertexts).
- Lindell, Pinkas, Smart and Yanai, "Efficient Constant Round Multi-Party Computation Combining BMR and SPDZ", CRYPTO 2015.
- Wang, Ranellucci and Katz, "Authenticated Garbling and Efficient Maliciously Secure Two-Party Computation", ACM CCS 2017, and "Global-Scale Secure Multiparty Computation", ACM CCS 2017.
- Hazay, Scholl and Soria-Vazquez, "Low Cost Constant Round MPC Combining BMR and Oblivious Transfer", ASIACRYPT 2017.
- Guo, Katz, Wang and Yu, "Efficient and Secure Multiparty Computation from Fixed-Key Block Ciphers", IEEE S&P 2020.
- Rosulek and Roy, "Three Halves Make a Whole? Beating the Half-Gates Lower Bound for Garbled Circuits", CRYPTO 2021 (an AND gate in less than two ciphertexts).
