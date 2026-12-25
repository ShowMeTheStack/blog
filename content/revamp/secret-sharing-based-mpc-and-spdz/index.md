---
title: "Secret-Sharing MPC, SPDZ and Practical Frameworks"
slug: "secret-sharing-based-mpc-and-spdz"
date: "2026-12-24"
updated: "2026-12-24"
description: "How parties compute on secret shares one logic gate at a time: GMW with XOR shares and oblivious transfer, BGW with Shamir shares and degree reduction, SPDZ with information-theoretic MACs and Beaver triples from a preprocessing phase, and the frameworks people use to run MPC today."
tags: [cryptography, mpc, gmw, bgw, spdz, beaver-triples, preprocessing, mp-spdz, mpyc]
series: "cryptography"
series_order: 66
teaches: [crypto-shares-on-every-wire, crypto-gmw-protocol, crypto-gmw-and-gate, crypto-gmw-cost, crypto-bgw-protocol, crypto-bgw-degree-reduction, crypto-bgw-thresholds, crypto-preprocessing-model, crypto-spdz-authenticated-shares, crypto-spdz-mac-check, crypto-beaver-triples, crypto-triple-reuse, crypto-spdz-offline-protocols, crypto-mpc-frameworks, crypto-mixed-protocol-aby]
mentions: [crypto-oblivious-transfer, crypto-ot-extension, crypto-random-ot, crypto-correlated-ot, crypto-shamir-secret-sharing, crypto-lagrange-reconstruction, crypto-additive-secret-sharing, crypto-pedersen-vss, crypto-commitment-definitions, crypto-wegman-carter-mac, crypto-garbled-circuits, crypto-semi-honest-and-malicious, crypto-bgv]
prerequisites: [secret-sharing-and-the-mpc-problem, oblivious-transfer, garbled-circuits-in-depth, commitments-and-zero-knowledge-proofs]
merged_from: []
---

A garbled circuit turns a whole computation into one encrypted object that a single party evaluates. The other road to secure computation keeps the circuit in the open and hides the data instead. Every wire carries a value that is split into shares, every party holds one share of every wire, and the parties walk through the circuit one logic gate at a time, exchanging messages only for the logic gates that are not linear. This chapter follows that road from the two classic protocols, GMW for Boolean circuits and BGW for arithmetic ones, to SPDZ, which made security against a cheating majority practical, and ends with the software frameworks in which MPC is run today.

**Prerequisites:** [Shamir sharing](/secret-sharing-and-the-mpc-problem#shamir), [Lagrange interpolation](/secret-sharing-and-the-mpc-problem#lagrange) and [additive sharing](/secret-sharing-and-the-mpc-problem#access-structures); the [semi-honest and malicious adversaries](/secret-sharing-and-the-mpc-problem#adversaries) of MPC; [oblivious transfer](/oblivious-transfer#definition) and [OT extension](/oblivious-transfer#iknp); [commitments](/commitments-and-zero-knowledge-proofs#commitment-schemes); and the [garbling road](/garbled-circuits-in-depth) for contrast.

## Shares on every wire {#shares-on-wires}

Write the function as a circuit that every party knows: XOR and AND gates over bits, or addition and multiplication gates over a field. In secret-sharing-based MPC each wire value is held in shared form. No single party knows it, but all the shares together determine it. The protocol maintains one invariant: when a gate has been processed, its output wire is shared in the same way as its inputs. The parties can then move on to the next gate, and at the end they open only the output wires.

Linear gates keep the invariant without any communication, because sharing is linear: adding your share of $x$ to your share of $y$ gives a share of $x + y$. Nonlinear gates (AND, multiplication) need an interactive subprotocol. Gates in the same layer can run their subprotocols in parallel, so the number of rounds grows with the circuit's **multiplicative depth**, the longest chain of nonlinear gates, while the amount of data grows with the number of nonlinear gates. Garbling has the opposite profile, with a constant number of rounds and data for every AND gate sent in one piece.

| | GMW | BGW |
|---|---|---|
| Circuit | Boolean: XOR, AND | arithmetic over $\mathbb{F}_p$: $+$, $\times$ |
| Shares | XOR shares, all $n$ needed | Shamir shares of degree $t$ |
| Corruptions | up to $n - 1$ semi-honest | $t < n/2$ semi-honest, $t < n/3$ malicious |
| Rests on | oblivious transfer | nothing: information-theoretic |
| Nonlinear step | AND, through OT | $\times$, one round of resharing |

GMW is the protocol of the **dishonest-majority** Boolean setting, and BGW the protocol of the **honest-majority** arithmetic setting.

> [!NOTE]
> The [secret-sharing chapter](/secret-sharing-and-the-mpc-problem#shamir) wrote $(t, n)$ for a scheme in which $t$ shares rebuild the secret. In this chapter, as in most MPC papers, $t$ counts the corrupted parties a protocol tolerates. BGW's polynomials have degree $t$, so $t + 1$ shares rebuild a value and $t$ shares reveal nothing.

## GMW: computing on XOR shares {#gmw}

Goldreich, Micali and Wigderson described their protocol in 1987. Over bits, additive sharing is XOR sharing: party $P_i$ holds a bit $v_{w,i}$ for wire $w$, and the wire's value is

$$
v_w = v_{w,1} \oplus v_{w,2} \oplus \dots \oplus v_{w,n}.
$$

The protocol has four kinds of step.

1. **Input.** The owner of an input bit $v$ picks $n - 1$ uniformly random bits, sends one to each other party, and keeps as its own share the XOR of $v$ with all of them.
2. **XOR gate.** For $w = u \oplus v$, each party XORs its shares of $u$ and $v$. Since XOR is associative and commutative, the new shares XOR to $u \oplus v$. Nobody sends anything. A NOT gate is just as cheap: one agreed party flips its share.
3. **AND gate.** For $w = u \wedge v$, the product of two XOR sums expands into the XOR of all terms $u_{i} \wedge v_{j}$. Each party can compute its own terms $u_{i} \wedge v_{i}$, but a cross term mixes the shares of two parties. Every pair of parties therefore runs a two-party exchange that leaves them with XOR shares of their cross terms. This is the only interactive step of GMW.
4. **Output.** To open an output wire, every party sends its share to the parties entitled to the result, who XOR the shares together.

Because XOR gates are free, people who design circuits for GMW count only the AND gates.

## An AND gate from one oblivious transfer {#gmw-and}

Take two parties. Alice holds shares $a_{1}, b_{1}$ and Bob holds $a_{2}, b_{2}$ of two wires $a$ and $b$, and they need XOR shares of $a \wedge b$. Alice does not know Bob's shares, but there are only four possibilities for them. She picks a random bit $r$ and prepares one message for each possible pair $(x, y)$ of Bob's shares:

$$
m_{x,y} = \big((a_{1} \oplus x) \wedge (b_{1} \oplus y)\big) \oplus r .
$$

The two run a **1-out-of-4 oblivious transfer** in which Alice offers $m_{0,0}, m_{0,1}, m_{1,0}, m_{1,1}$ and Bob chooses the index $(a_{2}, b_{2})$. Bob receives $m_{a_{2}, b_{2}} = (a \wedge b) \oplus r$, and Alice keeps $r$. These two bits are XOR shares of $a \wedge b$.

**A worked AND gate.** Alice's input is $a = 1$; she keeps the share $a_{1} = 0$ and sends $a_{2} = 1$ to Bob. Bob's input is $b = 0$; he keeps $b_{2} = 1$ and sends $b_{1} = 1$ to Alice, since $1 \oplus 1 = 0$. Alice picks $r = 1$ and fills in her table, one row for each possible pair $(x, y)$ of Bob's shares:

| $(x, y)$ | $a_{1} \oplus x$ | $b_{1} \oplus y$ | AND | $m_{x,y}$ |
|---|---|---|---|---|
| $(0, 0)$ | 0 | 1 | 0 | 1 |
| $(0, 1)$ | 0 | 0 | 0 | 1 |
| $(1, 0)$ | 1 | 1 | 1 | 0 |
| $(1, 1)$ | 1 | 0 | 0 | 1 |

Bob's real shares are $(1, 1)$, so the transfer gives him $m_{1,1} = 1$. Alice holds $r = 1$, and $1 \oplus 1 = 0 = a \wedge b$.

![Alice's box holds her shares a1 = 0 and b1 = 1 and her random bit r = 1; Bob's box holds a2 = 1 and b2 = 1. Below Alice, a table lists the four possible pairs (x, y) of Bob's shares with the AND value and the message m: (0, 0) gives 1, (0, 1) gives 1, (1, 0) gives 0 and (1, 1) gives 1, and the row (1, 1) is highlighted. The table feeds a box labelled 1-out-of-4 OT, Bob's index (1, 1) enters it from above, and the bottom panel says Bob receives 1, Alice keeps 1, and 1 XOR 1 = 0, which is a AND b.](figures/gmw-and.svg)

*Figure 1. One GMW AND gate. Bob's shares pick one row of Alice's table, and the oblivious transfer hides which.*

**Why it is secure.** Alice learns nothing, because the oblivious transfer hides Bob's choice. Bob sees one message, $(a \wedge b) \oplus r$, in which $r$ is a uniform bit he never sees, so the message is itself a uniform bit whatever $a$ and $b$ are; the other three messages stay hidden inside the transfer. A simulator for Bob's view can output a random bit. The same reasoning covers $n$ parties: the shares of any $n - 1$ parties on any wire are uniformly random, and every OT can be simulated, so GMW is secure against up to $n - 1$ semi-honest corrupted parties, the largest number there can be.

**A 1-out-of-4 OT from two 1-out-of-2 OTs.** Alice picks two pairs of keys, $(k_0, k_1)$ and $(\ell_0, \ell_1)$, and encrypts each message with one key from each pair, $m_{x,y} \oplus F(k_x; x, y) \oplus F(\ell_y; x, y)$, where $F$ is a pseudorandom function that yields one pad bit. She sends all four ciphertexts. Bob fetches $k_{a_{2}}$ and $\ell_{b_{2}}$ with two 1-out-of-2 OTs. He can then remove both pads from the entry $(a_{2}, b_{2})$ only, because every other entry needs a key he did not receive. Naor and Pinkas generalised the trick to a 1-out-of-$N$ OT from $\log_2 N$ transfers of keys.

The program below runs the worked AND gate with HMAC-SHA-256 as the pad function, after checking it against an RFC 4231 test vector, and with the two 1-out-of-2 OTs replaced by their ideal behaviour (Bob simply receives the key he chose). Like every program in this chapter it is a small model for learning; real deployments use a vetted MPC library.

```python title="gmw_and.py"
# Two-party GMW AND gate: a 1-out-of-4 OT built from two 1-out-of-2 OTs.
# For learning only; real systems use a vetted MPC library.
import hashlib, hmac, itertools

assert hmac.new(b"\x0b" * 20, b"Hi There", hashlib.sha256).hexdigest().startswith("b0344c61")  # RFC 4231


def pad(key, x, y):                           # one pad bit from HMAC-SHA-256
    return hmac.new(key, bytes([x, y]), hashlib.sha256).digest()[0] & 1


def and_gate(a1, b1, r, a2, b2, keys):        # Alice holds a1, b1, r; Bob a2, b2
    k1, k2 = keys[:2], keys[2:]               # Alice's two key pairs
    m = {(x, y): ((a1 ^ x) & (b1 ^ y)) ^ r for x in (0, 1) for y in (0, 1)}
    box = {xy: m[xy] ^ pad(k1[xy[0]], *xy) ^ pad(k2[xy[1]], *xy) for xy in m}
    ka, kb = k1[a2], k2[b2]                   # two ideal 1-out-of-2 OTs
    return m, box[a2, b2] ^ pad(ka, a2, b2) ^ pad(kb, a2, b2)


KEYS = [hashlib.sha256(b"key %d" % i).digest() for i in range(4)]   # stand-ins
m, got = and_gate(0, 1, 1, 1, 1, KEYS)        # a = 0 xor 1 = 1, b = 1 xor 1 = 0
print("m00 m01 m10 m11 =", *m.values())
print("Bob receives", got, "and Alice keeps r = 1, so a AND b =", got ^ 1)
ok, view = 0, {}
for a1, b1, r, a2, b2 in itertools.product((0, 1), repeat=5):
    got = and_gate(a1, b1, r, a2, b2, KEYS)[1]
    ok += got ^ r == (a1 ^ a2) & (b1 ^ b2)
    view.setdefault((a1 ^ a2, b1 ^ b2, a2, b2), []).append(got)
print("correct in", ok, "of 32 cases")
print("Bob's bit is 0 or 1 equally often for every input:", all(v.count(0) == 1 for v in view.values()))
```

```text output-of="gmw_and"
m00 m01 m10 m11 = 1 1 0 1
Bob receives 1 and Alice keeps r = 1, so a AND b = 0
correct in 32 of 32 cases
Bob's bit is 0 or 1 equally often for every input: True
```

The loop tries all 32 combinations of the five bits $a_{1}, b_{1}, r, a_{2}, b_{2}$. Once the inputs $a, b$ and Bob's shares are fixed, Alice's share bits are fixed too, and only $r$ varies: Bob's bit is 0 for one value of $r$ and 1 for the other, which is the uniformity the security argument uses.

<Quiz id="q1" />

## What AND gates cost {#gmw-cost}

GMW sends data in proportion to the number of AND gates. Two-party GMW spends one 1-out-of-4 OT per AND gate, so a circuit with $10^9$ AND gates needs $10^9$ of them, or about $2 \times 10^9$ 1-out-of-2 OTs with the construction above. Each OT built from public-key operations costs several exponentiations, which at this scale would take far too long. [OT extension](/oblivious-transfer#iknp) solves the problem: about 128 base OTs carry all the public-key work, and every further OT costs a few symmetric operations. In practice the parties even compute [random OTs](/oblivious-transfer#rot-cot) before the inputs exist and adjust them later, which is the idea of precomputation that SPDZ takes much further below.

Latency is the second cost. The AND gates of one layer can share a round, but a layer cannot start before the previous layer's outputs exist. GMW therefore needs about as many rounds as the circuit has layers of AND gates. On a local network this hardly matters. Across continents, with round trips of tens of milliseconds, a deep circuit pays for every layer, which is the trade-off against garbling measured in [the cost of garbled AES](/secret-sharing-and-the-mpc-problem#aes-cost).

<Quiz id="q2" />

## BGW: Shamir shares and free additions {#bgw}

Ben-Or, Goldwasser and Wigderson (1988) work with arithmetic circuits over a prime field $\mathbb{F}_p$. Each value $s$ is held as a Shamir sharing of degree $t$: a random polynomial $f$ of degree at most $t$ with $f(0) = s$, of which party $P_i$ holds $f(i)$. Any $t + 1$ shares rebuild $s$ by [Lagrange interpolation](/secret-sharing-and-the-mpc-problem#lagrange), and any $t$ shares reveal nothing.

BGW's security is **information-theoretic**: it holds against an adversary with unlimited computing power and rests on no computational assumption, neither the hardness of discrete logarithms nor the existence of OT. Its price is an honest majority. Against semi-honest parties it tolerates $t < n/2$ corruptions, and against malicious parties $t < n/3$.

**Additions are free.** If $a$ sits on $f$ and $b$ on $g$, then party $P_i$'s sum $f(i) + g(i)$ is a point on $f + g$, which has degree at most $t$ and the value $a + b$ at zero. Multiplying every share by a public constant $c$ gives a sharing of $ca$ on $cf$, and adding $c$ to every share gives a sharing of $a + c$ on $f + c$. None of this needs a message.

Take $p = 13$, three parties and $t = 1$. The value $a = 3$ on $f(x) = 3 + 2x$ gives the shares $5, 7, 9$, and $b = 4$ on $g(x) = 4 + 5x$ gives $9$, $14 \equiv 1$ and $19 \equiv 6$. Adding the shares gives $14 \equiv 1$, $8$ and $15 \equiv 2$, which are the values at $1, 2, 3$ of $7 + 7x$, whose constant term is $7 = 3 + 4$.

## Multiplication and degree reduction {#degree-reduction}

Multiplication is where the polynomials push back. Party $P_i$ can multiply its shares, $h_i = f(i)\,g(i)$, and $h_i$ is the value at $i$ of the product $h = fg$, whose constant term is $h(0) = ab$. But $h$ has degree $2t$, so interpolating it takes $2t + 1$ points. They exist when $n \ge 2t + 1$, which is the honest majority again. After a second multiplication the degree would reach $3t$ or $4t$, beyond what $n$ points can pin down. Before the next multiplication the parties must turn their points on $h$ into an ordinary degree-$t$ sharing of $ab$.

The standard way to do this takes one round.

1. Each $P_i$ computes $h_i = f(i)\,g(i)$.
2. Each $P_i$ shares $h_i$ again with a fresh random polynomial $\tilde h_i$ of degree $t$, with $\tilde h_i(0) = h_i$, and sends $\tilde h_i(j)$ to each $P_j$.
3. Lagrange interpolation at zero gives public weights $\lambda_1, \dots, \lambda_n$ with $\sum_i \lambda_i h(i) = h(0)$ for every polynomial of degree at most $n - 1$, in particular for $h$, so $ab = \sum_i \lambda_i h_i$.
4. Each $P_j$ takes as its new share $s_j = \sum_i \lambda_i \tilde h_i(j)$.

The new shares are the values of $H(x) = \sum_i \lambda_i \tilde h_i(x)$, which has degree at most $t$ and satisfies $H(0) = \sum_i \lambda_i h_i = ab$. Its other coefficients are combinations of the fresh random coefficients, so $H$ is a random degree-$t$ polynomial through $ab$, exactly what a sharing of $ab$ should be. Each party sends $n - 1$ field elements, $n(n - 1)$ in all, so the cost is $O(n^2)$ field elements per multiplication. This reshare-and-combine form is the simplification of Gennaro, Rabin and Rabin (1998). The original BGW paper reduced the degree with a step that first randomised the product polynomial and then truncated its high coefficients.

Continue the example with $a = 3$ and $b = 4$. The local products are

$$
\begin{aligned}
h_1 &= 5 \cdot 9 = 45 \equiv 6,\\
h_2 &= 7 \cdot 1 = 7,\\
h_3 &= 9 \cdot 6 = 54 \equiv 2 .
\end{aligned}
$$

For the points $1, 2, 3$ the weights are $\lambda_i = \prod_{j \ne i} \frac{0 - j}{i - j}$:

$$
\begin{aligned}
\lambda_1 &= \tfrac{(-2)(-3)}{(-1)(-2)} = 3,\\
\lambda_2 &= \tfrac{(-1)(-3)}{(1)(-1)} = -3 \equiv 10,\\
\lambda_3 &= \tfrac{(-1)(-2)}{(2)(1)} = 1 .
\end{aligned}
$$

As a check, $3 \cdot 6 - 3 \cdot 7 + 1 \cdot 2 = -1 \equiv 12 = 3 \cdot 4$. Now the parties reshare with $\tilde h_1 = 6 + x$, $\tilde h_2 = 7 + 4x$ and $\tilde h_3 = 2 + 6x$. Party $P_1$ sends out $7, 8, 9$; $P_2$ sends $11$, $15 \equiv 2$ and $19 \equiv 6$; $P_3$ sends $8$, $14 \equiv 1$ and $20 \equiv 7$. Each party combines what it received:

$$
\begin{aligned}
s_1 &= 3 \cdot 7 - 3 \cdot 11 + 8 = -4 \equiv 9,\\
s_2 &= 3 \cdot 8 - 3 \cdot 2 + 1 = 19 \equiv 6,\\
s_3 &= 3 \cdot 9 - 3 \cdot 6 + 7 = 16 \equiv 3 .
\end{aligned}
$$

These are the values of $12 + 10x$, an ordinary degree-1 sharing of $ab = 12$, and any two parties can rebuild 12 from them.

![Four boxes stacked top to bottom and joined by arrows. Step 1, multiply locally: the products h = (6, 7, 2) lie on fg of degree 2t, which needs n at least 2t + 1. Step 2, reshare: each party shares its h_i with a fresh polynomial of degree t and sends one value to every party. Step 3, combine: each party adds up what it received with the public weights (3, -3, 1). Step 4: the result is the degree-t sharing (9, 6, 3) of ab = 12, on 12 + 10x.](figures/bgw-reduction.svg)

*Figure 2. Degree reduction in BGW, with the numbers of the example over $\mathbb{F}_{13}$.*

```python title="bgw_mul.py"
# BGW multiplication with degree reduction: 3 parties, t = 1, over GF(13).
# For learning only; real systems use a vetted MPC library.
P, IDS = 13, [1, 2, 3]


def ev(coeffs, x):                            # polynomial value mod P
    return sum(c * x ** k for k, c in enumerate(coeffs)) % P


def weights(ids):                             # Lagrange weights for x = 0
    out = []
    for i in ids:
        num = den = 1
        for j in [j for j in ids if j != i]:
            num, den = num * -j % P, den * (i - j) % P
        out.append(num * pow(den, -1, P) % P)
    return out


sa, sb = [ev([3, 2], i) for i in IDS], [ev([4, 5], i) for i in IDS]   # a = 3, b = 4
h = [x * y % P for x, y in zip(sa, sb)]       # local products, degree 2
lam = weights(IDS)
sub = [[ev([hi, s], j) for j in IDS] for hi, s in zip(h, [1, 4, 6])]   # reshare
new = [sum(l * sub[i][j] for i, l in enumerate(lam)) % P for j in range(3)]
print("shares of a:", sa, " shares of b:", sb)
print("local products h:", h, " weights:", lam)
print("new shares of ab:", new, " P1 and P2 rebuild ab =",
      sum(l * s for l, s in zip(weights([1, 2]), new[:2])) % P)
sc = [ev([2, 1], i) for i in IDS]             # c = 2, multiplied without reduction
print("abc from degree-3 products:", sum(l * hi * ci for l, hi, ci in zip(lam, h, sc)) % P,
      " true abc:", 3 * 4 * 2 % P)
```

```text output-of="bgw_mul"
shares of a: [5, 7, 9]  shares of b: [9, 1, 6]
local products h: [6, 7, 2]  weights: [3, 10, 1]
new shares of ab: [9, 6, 3]  P1 and P2 rebuild ab = 12
abc from degree-3 products: 6  true abc: 11
```

The last line shows what goes wrong without degree reduction. Multiplying the degree-2 products by a third sharing, of $c = 2$ on $2 + x$, gives points on a polynomial of degree 3. Three points cannot determine it, and interpolation returns 6 where $3 \cdot 4 \cdot 2 = 24 \equiv 11$.

<Quiz id="q3" />

## How many corruptions BGW survives {#bgw-security}

> [!THEOREM] BGW (Ben-Or, Goldwasser and Wigderson)
> For every arithmetic circuit over $\mathbb{F}_p$ and $n$ parties, BGW computes the circuit with perfect security against a semi-honest adversary corrupting $t < n/2$ parties. With verifiable secret sharing for the inputs and the reshares, it is perfectly secure against a malicious adversary corrupting $t < n/3$ parties.

A complete proof is long: Asharov and Lindell published one in 2017, running to more than ninety journal pages. The semi-honest bound comes straight from the degree argument. With $n \le 2t$ the parties hold at most $2t$ points of a degree-$2t$ polynomial and cannot interpolate it, so honest majority is essential.

> [!DEEPER] Going deeper
> Malicious parties can send wrong values, so the honest parties must interpolate through errors. A degree-$t$ polynomial evaluated at $n$ points is a Reed-Solomon codeword, and a decoder can correct $e$ wrong points when $n \ge t + 2e + 1$. With $e = t$ liars this needs $n \ge 3t + 1$, that is $t < n/3$. Verifiable secret sharing, met in the [secret-sharing chapter](/secret-sharing-and-the-mpc-problem#vss), stops a corrupt dealer from handing out points that do not lie on one polynomial of degree $t$, which a liar could otherwise exploit in every resharing.

Plain GMW and BGW as described here are secure only against semi-honest parties. For malicious security BGW adds verifiable sharing, and GMW either makes every party prove in zero knowledge that it follows the protocol or authenticates the shares with MACs. The MAC route leads to SPDZ.

<Quiz id="q4" />

## Malicious parties without an honest majority {#preprocessing}

The hardest setting for MPC is a **malicious dishonest majority**: any $n - 1$ of the $n$ parties may be corrupted and may deviate arbitrarily. No honest majority means no error correction of the BGW kind. Worse, Cleve showed in 1986 that without an honest majority even a fair coin toss cannot be guaranteed, so in general corrupted parties can stop once they have seen the output and deny it to the others. The realistic goal is **security with abort**: the honest parties either obtain the correct output or detect cheating and abort.

For a long time protocols for this setting were regarded as too slow to use. In 2012 Damgård, Pastro, Smart and Zakarias published SPDZ (usually pronounced "speedz"), which made it efficient in concrete terms. It had contemporaries with the same overall approach: BDOZ (Bendlin, Damgård, Orlandi and Zakarias, 2011) and, for Boolean circuits, TinyOT (Nielsen, Nordholt, Orlandi and Burra, 2012).

The approach is the **preprocessing model**. An **offline phase**, run before anyone knows the inputs, produces correlated randomness: authenticated random values and products of them. An **online phase** then consumes that randomness to evaluate the circuit on the real inputs. The expensive public-key work all moves offline. Online, a multiplication needs a few local additions and one opening.

## Authenticated shares and the MAC check {#authenticated-shares}

Additive shares alone cannot stop a corrupt party from announcing a wrong share when a value is opened. SPDZ attaches a **message authentication code** to every shared value, with a key that nobody knows.

> [!DEFINITION] Authenticated share
> The parties hold additive shares $\alpha_{1}, \dots, \alpha_{n}$ of a secret global key $\alpha = \sum_i \alpha_{i} \in \mathbb{F}_p$. A value $x$ is **authenticated-shared**, written $\langle x \rangle$, when each $P_i$ holds a pair $(x_{i}, \sigma_{x,i})$ with
> $$\sum_i x_{i} = x, \qquad \sum_i \sigma_{x,i} = \alpha x .$$
> The $\sigma$'s are shares of the MAC $\alpha x$.

**Linear operations.** Adding two authenticated values, or multiplying one by a public constant, acts on value shares and MAC shares alike, and the relation $\sum_i \sigma_{i} = \alpha \cdot (\text{value})$ survives. Adding a public constant $c$ needs care. A single agreed party adds $c$ to its own value share, so the value shares sum to $x + c$, but **every** party adds $\alpha_{i} c$ to its MAC share, since $\alpha (x + c) = \sum_i \big(\sigma_{x,i} + \alpha_{i} c\big)$. If all parties added $c$ to their value shares, the value would grow by $nc$.

**Opening and checking.** To open $\langle x \rangle$, each party broadcasts its value share, and everyone computes $x' = \sum_i x_{i}$. The MAC shares are not broadcast. To check $x'$, each $P_i$ computes $\tau_i = \sigma_{x,i} - \alpha_{i} x'$ and [commits](/commitments-and-zero-knowledge-proofs#commitment-schemes) to it; then all open their commitments and abort unless $\sum_i \tau_i = 0$. The sum equals $\alpha x - \alpha x' = \alpha (x - x')$, which is zero when $x' = x$. The commitments matter: without them, the last party to speak could choose its $\tau$ to cancel the others.

**Forging costs a guess of $\alpha$.** Suppose the corrupted parties make the opened value $x' = x + \Delta$ with $\Delta \ne 0$. To pass, they must shift their $\tau$'s by exactly $\alpha \Delta$. They know their own key shares, but at least one share of $\alpha$ belongs to an honest party and is uniform, so $\alpha$ is uniform from their point of view. Every guess $g$ of the shift equals $\alpha \Delta$ for exactly one key, so the cheat passes with probability $1/p$. The program below counts this over $\mathbb{F}_{31}$: for every $\Delta$ and every guess, exactly one of the 31 keys accepts. In the field of $p = 2^{127} - 1$, a [Mersenne prime](/finite-fields#special-primes) with fast reduction, the chance is about $2^{-127} \approx 5.88 \times 10^{-39}$.

<details><summary>Full program: counting the keys that accept a forged opening</summary>

```python title="mac_forgery.py"
# How often does a forged opening pass the SPDZ MAC check? Over GF(31), the cheater
# shifts the opened value by delta and its MAC share by a guess g; the check passes
# exactly when g = alpha * delta. Count the keys alpha that accept each (delta, g).
# For learning only; real systems use a vetted MPC library.
P, X = 31, 9
counts = set()
for delta in range(1, P):
    for g in range(P):
        passes = sum((alpha * X + g - alpha * (X + delta)) % P == 0 for alpha in range(P))
        counts.add(passes)
print("keys that accept, for every delta and guess:", counts, "of", P)


def lucas_lehmer(q):                          # 2^q - 1 is prime iff s ends at 0
    m, s = (1 << q) - 1, 4
    for _ in range(q - 2):
        s = (s * s - 2) % m
    return s == 0


print("2^127 - 1 is prime:", lucas_lehmer(127), " 1/p =", f"{1 / ((1 << 127) - 1):.2e}")
```

```text output-of="mac_forgery"
keys that accept, for every delta and guess: {1} of 31
2^127 - 1 is prime: True  1/p = 5.88e-39
```

</details>

**Why an information-theoretic MAC is enough.** The tag $\alpha x$ is one field multiplication, with no pseudorandom function and no hashing in the inner loop, which keeps the online phase fast. It is the same idea as the [Wegman-Carter MAC](/cbc-mac-cmac-and-polynomial-macs#wegman-carter): multiplication by a secret field element. The security is unconditional because the adversary never sees a complete MAC, only its own shares of MACs, and given everything it sees, $\alpha$ stays uniform. A single pair $(x, \alpha x)$ in the clear would give the key away as $\alpha = (\alpha x)/x$; the protocol never reveals one.

**When the key is used.** The original SPDZ of 2012 checked the outputs by opening $\alpha$ itself at the end, after which neither the key nor any unused preprocessed data could be used again. The follow-up known as SPDZ2 (Damgård, Keller, Larraia, Pastro, Scholl and Smart, 2013) introduced the check above, which never reveals $\alpha$, so the key and the stock of preprocessed values stay usable. The parties do not check each opening at once. They keep a list of every value opened during the computation and check them all together, through a random linear combination, before any output is released. An output must never be revealed before that check has passed.

> [!DEEPER] Going deeper
> The 2012 MAC had a public offset $\delta$: the parties held shares of $\alpha (x + \delta)$, with $\delta$ known to all, and adding a constant changed $\delta$. SPDZ2 dropped the offset in favour of the plain $\alpha x$ used here, together with the public-constant rule above.

<Quiz id="q5" />

## Beaver triples {#beaver}

Linear operations on $\langle \cdot \rangle$ are local, but a product $\langle x \rangle \langle y \rangle$ is not. SPDZ multiplies with a trick of Donald Beaver's from 1991, which spends one preprocessed **multiplication triple** $(\langle a \rangle, \langle b \rangle, \langle c \rangle)$, where $a$ and $b$ are uniformly random and $c = ab$.

1. Compute $\langle x \rangle - \langle a \rangle$ and $\langle y \rangle - \langle b \rangle$ locally and open $d = x - a$ and $e = y - b$.
2. Compute, locally, $\langle z \rangle = \langle c \rangle + d \langle b \rangle + e \langle a \rangle + de$.

The last term $de$ is a public constant, added by the rule of the previous section: one party adds it to its value share, and every party adds $\alpha_{i} de$ to its MAC share. The result is right because $x = a + d$ and $y = b + e$:

$$
\begin{aligned}
xy &= (a + d)(b + e)\\
   &= ab + db + ea + de\\
   &= c + db + ea + de .
\end{aligned}
$$

The openings reveal nothing about $x$ and $y$: $a$ is uniform and used only once, so $d = x - a$ is a one-time pad of $x$, and likewise $e$ for $y$. Each multiplication costs one round in which each party broadcasts two field elements, and it consumes one triple.

**A worked product modulo 31.** Leave out the MACs for a moment and take two parties. The triple is $(a, b, c) = (4, 7, 28)$, and indeed $4 \cdot 7 = 28$. Alice holds $a_{1} = 1$, $b_{1} = 5$, $c_{1} = 10$ and Bob $a_{2} = 3$, $b_{2} = 2$, $c_{2} = 18$. The inputs are $x = 9$, shared as $6$ and $3$, and $y = 5$, shared as $4$ and $1$. The openings are $d = 9 - 4 = 5$ and $e = 5 - 7 = -2 \equiv 29$, and $de = 145$. Alice adds the constant:

$$
\begin{aligned}
z_{1} &= 10 + 5 \cdot 5 + 29 \cdot 1 + 145\\
        &= 209 \equiv 23,\\
z_{2} &= 18 + 5 \cdot 2 + 29 \cdot 3\\
        &= 115 \equiv 22 .
\end{aligned}
$$

Then $23 + 22 = 45 \equiv 14$, and $xy = 45 \equiv 14$ as well.

**A triple is used once.** If the same triple served two products with inputs $x$ and $x'$, the openings $d = x - a$ and $d' = x' - a$ would reveal $d' - d = x' - x$ to everyone. The program shows it with $x' = 23$.

```python title="beaver31.py"
# Beaver multiplication on two-party additive shares modulo 31 (values only, no MACs),
# then what reusing a triple gives away. For learning only; use a vetted library.
P = 31
A, B, C = (1, 3), (5, 2), (10, 18)            # Alice's and Bob's shares of 4, 7, 28


def opened(s):                                # both parties broadcast their shares
    return sum(s) % P


def mul(x, y):
    d = opened([xi - ai for xi, ai in zip(x, A)])
    e = opened([yi - bi for yi, bi in zip(y, B)])
    z = [(ci + d * bi + e * ai) % P for ci, ai, bi in zip(C, A, B)]
    z[0] = (z[0] + d * e) % P                 # only Alice adds de
    return d, e, z


d, e, z = mul((6, 3), (4, 1))                 # x = 9, y = 5
print("triple:", opened(A), opened(B), opened(C), " opened d =", d, " e =", e)
print("z shares:", z, " z =", opened(z), " x*y mod 31 =", 9 * 5 % P)
d2 = mul((20, 3), (4, 1))[0]                  # x' = 23 with the SAME triple
print("reused triple: d' - d =", (d2 - d) % P, " x' - x =", 23 - 9)
```

```text output-of="beaver31"
triple: 4 7 28  opened d = 5  e = 29
z shares: [23, 22]  z = 14  x*y mod 31 = 14
reused triple: d' - d = 14  x' - x = 14
```

<Quiz id="q6" />

## The online phase in code {#spdz-online}

Putting the pieces together gives a working model of the SPDZ online phase for three parties over the field of $p = 2^{127} - 1$. A stand-in dealer plays the offline phase, handing out authenticated shares of the key's multiples, of the triples and of random input masks. An input uses one of those masks: the offline phase gives the owner of $x$ the value $r$ of a random $\langle r \rangle$, the owner broadcasts $x - r$, and everyone adds that public constant to $\langle r \rangle$. The heart of the model is the opening, the Beaver multiplication and the check:

```python id="spdz-core"
def add_pub(c, X):                            # party 0 adds c; all add alpha_i * c
    return [Sh((s.v + (c if i == 0 else 0)) % P, (s.m + alpha[i] * c) % P)
            for i, s in enumerate(X)]


def input_(x):                                # owner knew r, broadcasts x - r
    r = rng.randrange(P)
    return add_pub((x - r) % P, deal(r))


opened = []                                   # every opened value, for the MAC check


def open_(X, lie=0):                          # broadcast value shares; a liar adds lie
    x = (sum(s.v for s in X) + lie) % P
    opened.append((x, X))
    return x


def mul(X, Y, lie=0):                         # Beaver: one fresh triple per product
    a, b = rng.randrange(P), rng.randrange(P)
    ta, tb, tc = deal(a), deal(b), deal(a * b % P)
    d = open_(add(X, scale(-1, ta)), lie)
    e = open_(add(Y, scale(-1, tb)))
    Z = add(tc, add(scale(d, tb), scale(e, ta)))
    return add_pub(d * e % P, Z)


def mac_check():                              # each party's sigma_i - alpha_i * x
    ok = all(sum(s.m - alpha[i] * x for i, s in enumerate(X)) % P == 0
             for x, X in opened)              # (commitments to these sums omitted)
    opened.clear()
    return ok
```

```text output-of="spdz_online"
z = 45  MAC shares add to alpha*z: True
MAC check passes: True
a lie of 1 in d gives z = 50  MAC check passes: False
```

The honest run multiplies $x = 9$ by $y = 5$ and opens $z = 45$ with a valid MAC. In the second run one party adds 1 to its share while $d$ is opened. Since $z = c + db + ea + de$, a $d$ that is too large by 1 adds $b + e = y$ to the result, which becomes $45 + 5 = 50$, and the MAC check fails. The model prints the wrong 50 to show the damage; a real implementation runs the check before it releases any output and aborts.

<details><summary>Full program: the SPDZ online phase</summary>

```python title="spdz_online.py"
# The SPDZ online phase for three parties over GF(2^127 - 1), with a stand-in dealer for the
# offline phase. For learning only; real systems use a vetted MPC library and secrets, not random.
import random
from dataclasses import dataclass

P, N = 2 ** 127 - 1, 3
rng = random.Random(2026)                     # fixed seed: every run prints the same


@dataclass
class Sh:                                     # one party's share: value part, MAC part
    v: int
    m: int


alpha = [rng.randrange(P) for _ in range(N)]  # MAC key shares; alpha is their sum
ALPHA = sum(alpha) % P


def split(x):                                 # n random numbers that add up to x
    s = [rng.randrange(P) for _ in range(N - 1)]
    return s + [(x - sum(s)) % P]


def deal(x):                                  # offline: <x> from a stand-in dealer
    return [Sh(v, m) for v, m in zip(split(x), split(ALPHA * x % P))]


def add(X, Y):
    return [Sh((s.v + t.v) % P, (s.m + t.m) % P) for s, t in zip(X, Y)]


def scale(c, X):
    return [Sh(c * s.v % P, c * s.m % P) for s in X]


def add_pub(c, X):                            # party 0 adds c; all add alpha_i * c
    return [Sh((s.v + (c if i == 0 else 0)) % P, (s.m + alpha[i] * c) % P)
            for i, s in enumerate(X)]


def input_(x):                                # owner knew r, broadcasts x - r
    r = rng.randrange(P)
    return add_pub((x - r) % P, deal(r))


opened = []                                   # every opened value, for the MAC check


def open_(X, lie=0):                          # broadcast value shares; a liar adds lie
    x = (sum(s.v for s in X) + lie) % P
    opened.append((x, X))
    return x


def mul(X, Y, lie=0):                         # Beaver: one fresh triple per product
    a, b = rng.randrange(P), rng.randrange(P)
    ta, tb, tc = deal(a), deal(b), deal(a * b % P)
    d = open_(add(X, scale(-1, ta)), lie)
    e = open_(add(Y, scale(-1, tb)))
    Z = add(tc, add(scale(d, tb), scale(e, ta)))
    return add_pub(d * e % P, Z)


def mac_check():                              # each party's sigma_i - alpha_i * x
    ok = all(sum(s.m - alpha[i] * x for i, s in enumerate(X)) % P == 0
             for x, X in opened)              # (commitments to these sums omitted)
    opened.clear()
    return ok


X, Y = input_(9), input_(5)
Z = mul(X, Y)
z = open_(Z)
print("z =", z, " MAC shares add to alpha*z:", sum(s.m for s in Z) % P == ALPHA * z % P)
print("MAC check passes:", mac_check())
z = open_(mul(X, Y, lie=1))                   # a party adds 1 to its share of d
print("a lie of 1 in d gives z =", z, " MAC check passes:", mac_check())
```

</details>

## Where the triples come from {#offline}

The online phase is simple because the offline phase does the hard work, and generating triples dominates the total cost of SPDZ-style protocols. The offline phase must produce authenticated shares of random $a$ and $b$ and of their product without any party learning them, and it must do so against malicious parties. Three generations of protocols do this differently.

- **MASCOT** (Keller, Orsini and Scholl, 2016) builds triples from OT extension. Multiplying two additively shared values reduces to products of one party's share with another party's share, and each such product can be computed with [correlated OTs](/oblivious-transfer#rot-cot), one per bit of a field element. Computation is light, but communication is heavy.
- **Overdrive** (Keller, Pastro and Rotaru, 2018) builds triples from somewhat homomorphic encryption, the BGV scheme met later in the series. Parties encrypt their shares and multiply under encryption. Little data crosses the network, but each party does far more computation.
- **Le Mans** (Rachuri and Scholl, 2022) uses **pseudorandom correlation generators**, which let parties expand short correlated seeds into large amounts of correlated randomness with little communication. Its preprocessing is not tied to the set of parties that will do the online work, so that set can change after the offline phase, which the authors call **fluid** MPC.

![Two panels joined by an arrow. The upper panel, the offline phase before any inputs exist, lists three triple generators: MASCOT from OT extension, Overdrive from BGV encryption and Le Mans from short PCG seeds. They fill a stock of triples, drawn as three cards that each hold a, b and ab. In the lower panel, the online phase, inputs arrive and a row of logic gates is evaluated: an addition costs no messages, and each of two multiplications draws one triple from the stock. The opened values pass through a MAC check, and the output is released only if the check passes.](figures/spdz-phases.svg)

*Figure 3. The preprocessing model. The offline phase stocks triples; the online phase uses up one per multiplication.*

The choice follows the deployment's bottleneck. Where bandwidth is scarce, Overdrive's light communication wins; where computation is the limit and the network is fast, MASCOT wins. Whichever generator runs offline, the online phase and its malicious-security guarantee stay the same.

> [!DEEPER] Going deeper
> A malicious party can try to make the offline phase output a bad triple with $c \ne ab$, and a bad triple would silently corrupt a product online. SPDZ-family protocols therefore check triples by **sacrifice**: two triples are combined using a public random challenge, the parties open a linear combination that must be zero if both are correct, and one of the two triples is thrown away. A cheat survives only with probability of order $1/p$.

<Quiz id="q7" />

## MPC frameworks {#frameworks}

Nobody writes the protocols of this chapter by hand for a real computation. A framework compiles a program into a circuit, handles the network connections between parties, represents real numbers in fixed point, and lets the user choose a protocol. Five are widely used in research and prototypes.

- **MP-SPDZ** (Marcel Keller, 2020) implements some 30 protocol variants behind one front end: the SPDZ family with MASCOT and Overdrive, Shamir-based honest-majority protocols in the style of BGW, replicated three-party sharing, Yao's garbled circuits and BMR. Programs are written in a Python-like language and compiled to bytecode for a virtual machine. It is the natural tool for comparing protocols on the same program.
- **EMP-toolkit** (Wang, Malozemoff and Katz, 2016) is a C++ library for two-party computation with OT extension, the garbling of Zahur, Rosulek and Evans that sends two ciphertexts per AND gate, and authenticated garbling. Circuits are written with overloaded C++ operators. It is a common baseline in academic papers.
- **MPyC** (Berry Schoenmakers, TU Eindhoven) is written in pure Python and uses Shamir sharing with an honest majority, in the style of BGW. It is modest in speed and the easiest framework for experiments. Comparisons are computed by arithmetic protocols that use secret random bits.
- **ABY** (Demmler, Schneider and Zohner, 2015) is named after its three sharings, **A**rithmetic, **B**oolean and **Y**ao, and converts between them, so that each part of a computation runs in the representation that suits it best. ABY3 (Mohassel and Rindal, 2018) is a three-party honest-majority successor that underlies much work on privacy-preserving machine learning, and ABY2.0 (Patra, Schneider, Suresh and Yalame, 2021) is a two-party version with cheaper conversions.
- **CrypTen** (Knott and colleagues, 2021) runs PyTorch models with $n$-party additive arithmetic and binary sharing. It is semi-honest and takes its triples from a trusted third party, which places it close to SPDZ-style sharing without SPDZ's MACs.

| Framework | Written in | Parties | Protocols | Suited to |
|---|---|---|---|---|
| MP-SPDZ | Python-like | $n$ | SPDZ, Shamir, Yao, BMR, more | comparing protocols |
| EMP-toolkit | C++ | 2 | Yao, authenticated garbling | two-party Boolean speed |
| MPyC | Python | $n$ | Shamir, honest majority | teaching, prototypes |
| ABY3 | C++ | 3 | mixed arithmetic, Boolean, Yao | machine learning |
| CrypTen | PyTorch | $n$ | additive sharing, dealer triples | ML inference |

**The millionaires in MPyC.** A three-party millionaires program in MPyC is a short script that each party runs, started with the option `-M3` for three parties. Each party reads its own wealth and passes it to `mpc.input` as a 32-bit secure integer of type `mpc.SecInt(32)`, and the call returns one shared value per party. A double loop over the pairs $i < j$ then prints the opened bit `mpc.output(w[i] > w[j])`. The script contains no garbling, no OT and no polynomials: the framework shares the inputs, runs the comparison protocol on Shamir shares, and opens only the bits the program asks for.

That last point deserves a second look. With three parties the pairwise comparisons reveal three bits, which together give the full ranking of the three fortunes, more than the question "who is richest?" requires. A program that should reveal only the richest party computes the maximum inside the protocol and opens only its index. MPC protects what the program does not output, so the output itself must be chosen with care. Two other limits matter in practice. MPyC's honest majority means that three parties tolerate one semi-honest corruption and no more. And research frameworks are prototypes: they are not hardened against [side channels](/side-channel-fundamentals), timing leaks of the kind [constant-time programming](/constant-time-programming) removes, or weak networking and key management.

Choosing by goal comes down to a few rules. For a quick proof of concept in Python, use MPyC. To compare protocols on one program, use MP-SPDZ. For raw two-party Boolean throughput, use EMP-toolkit. For three-party machine learning, use ABY3 or its descendants such as Falcon (Wagh and colleagues, 2021) or CrypTen.

<Quiz id="q8" />

## A last exercise: one lie, one MAC check {#last-exercise}

Two parties work modulo $p = 31$ with key shares $\alpha_{1} = 3$ and $\alpha_{2} = 8$. They hold $\langle 9 \rangle$ with value shares $6$ and $3$ and MAC shares $\sigma_{1} = 2$ and $\sigma_{2} = 4$. When the value is opened, Bob broadcasts 4 instead of his true share 3. Does the MAC check catch him, and what MAC share would Bob have needed to pass?

> [!SOLUTION] Show solution
> 1. The key is $\alpha = 3 + 8 = 11$, and the MAC shares are consistent: $2 + 4 = 6$ and $11 \cdot 9 = 99 \equiv 6$.
> 2. The opened value is $x' = 6 + 4 = 10$.
> 3. Alice computes $\tau_1 = 2 - 3 \cdot 10 = -28 \equiv 3$, and Bob $\tau_2 = 4 - 8 \cdot 10 = -76 \equiv 17$.
> 4. The sum is $3 + 17 = 20 \ne 0$, so the parties abort. As predicted, the sum is $\alpha (x - x') = 11 \cdot (-1) = -11 \equiv 20$.
> 5. To pass, Bob needs $\tau_2 \equiv -3 \equiv 28$, that is a MAC share $\sigma' = 28 + 80 = 108 \equiv 15$. That is his true share plus $\alpha \Delta = 11 \cdot 1 = 11$, since $4 + 11 = 15$. Bob does not know $\alpha$, so his best strategy is a guess, which is right with probability $1/31$.
>
> $$
> \begin{aligned}
> \tau_1 + \tau_2 &= \alpha (x - x')\\
> &= 11 \cdot (9 - 10) \equiv 20 .
> \end{aligned}
> $$

The [next chapter](/mpc-applications-and-security-definitions) turns to what these protocols are used for and to the precise definitions behind the word "secure".
