---
title: "Computational Proofs and Verified Implementations"
slug: "computational-proofs-and-verified-implementations"
date: "2026-12-24"
updated: "2026-12-24"
description: "How CryptoVerif and EasyCrypt check game-based security proofs, how F*, Rocq and Lean carry proofs down to shipped code such as HACL*, Vale and fiat-crypto, what the analyses of TLS 1.3, Signal, WireGuard and MLS found, and how to read a verification result for what it leaves out."
tags: [cryptography, formal-verification, cryptoverif, easycrypt, prhl, fstar, rocq, lean, hacl-star, vale, fiat-crypto, constant-time, tls, signal, wireguard, mls]
series: "cryptography"
series_order: 80
teaches: [crypto-concrete-security-bound, crypto-cryptoverif, crypto-easycrypt, crypto-prhl, crypto-proof-assistants, crypto-fstar-and-low-star, crypto-rocq-and-lean, crypto-hacl-star, crypto-secret-independence, crypto-vale, crypto-project-everest, crypto-fiat-crypto, crypto-verification-case-studies, crypto-verification-limits, crypto-verification-tcb, crypto-reading-verification-papers]
mentions: [crypto-double-ratchet, crypto-post-compromise-security, crypto-treekem, crypto-wireguard-handshake, hws-constant-time-rules]
prerequisites: [formal-verification-symbolic-models, reduction-proofs, probability-for-cryptographers, tls-1-3-handshake, the-signal-protocol, wireguard, mls-and-open-problems-in-messaging]
merged_from: []
---

The [symbolic tools of the previous chapter](/formal-verification-symbolic-models) treat encryption as a perfect black box and answer yes or no: either an attack trace exists among the moves the model allows, or none does. They cannot say how likely an attacker is to win, and they say nothing about the C or assembly that finally runs. This chapter covers the next two steps: computational verifiers, which check game-based proofs with explicit probabilities, and proof assistants, which carry proofs down to code that ships in browsers and kernels. Four deployed protocols then show how proofs and standards have met, and the last sections cover what a proof leaves out and how to read a verification paper.

**Prerequisites:** [game hopping](/reduction-proofs#game-hopping) and [concrete security](/reduction-proofs#concrete), [the difference lemma](/probability-for-cryptographers#difference-lemma) and [the birthday bound](/probability-for-cryptographers#birthday), and [constant-time programming](/constant-time-programming) from the hardware-security series.

## Machine-checked sequences of games {#cryptoverif}

A deployment needs a number. If an attacker can run $2^{32}$ sessions against a protocol built on a 128-bit block cipher, how likely is a break? The symbolic model has no way to express that question, because in it a ciphertext either reveals the plaintext or it does not.

> [!DEFINITION] Concrete security bound
> An explicit upper bound on an adversary's advantage, written in terms of the resources it uses (the number of queries $q$, its running time $t$) and the advantages of attackers against the primitives the protocol is built from. A typical shape is $\mathrm{Adv} \le \epsilon_{\mathrm{prf}} + \epsilon_{\mathrm{aead}} + q^2/2^{n}$.

Paper proofs reach such a bound by [game hopping](/reduction-proofs#game-hopping). Game 0 is the real attack. Each later game changes one detail, each change costs a small probability, and the last game is one in which the adversary's chance is obvious, for instance because the session key it must distinguish is a fresh random string. The advantage is at most the sum of the costs. Long proofs are where people slip: a hop silently assumes two inputs differ, or a cost term is dropped when the sum is written down.

**CryptoVerif**, written by Bruno Blanchet (first presented at IEEE S&P 2006, journal version 2008), does the hopping by machine. Its input is the protocol, written in a process calculus close to ProVerif's, together with an explicit assumption for each primitive: the key derivation is a PRF, the encryption is IND-CPA or IND-CCA, the signature is EUF-CMA, the hash is a random oracle. The tool then applies **game transformations**. Each one is a syntactic rewrite of the current game that one of the assumptions justifies, and each one carries its probability cost. Two common ones are "every output of the PRF under this secret key becomes a fresh random value", which costs the PRF advantage, and "these two random values never collide", which costs a birthday term. CryptoVerif stops when the property is trivially true in the final game, and it prints the whole sequence with the summed bound. If it finds no sequence, it gives up, which means only that it found no proof.

![A vertical chain of four game boxes. At the top, an input box lists the protocol model and the assumptions PRF, IND-CCA and EUF-CMA. Game 0 is the real protocol. An arrow labelled epsilon 1, justified by PRF, leads to Game 1, where derived keys are random. An arrow labelled epsilon 2, justified by EUF-CMA, leads to Game 2, where forged signatures are rejected. An arrow labelled epsilon 3, justified by IND-CCA, leads to Game 3, where the key is independent of the transcript. A box at the bottom gives the bound: advantage at most epsilon 1 plus epsilon 2 plus epsilon 3.](figures/game-sequence.svg)

*Figure 1. The shape of a CryptoVerif result: a sequence of games, one cost per rewrite, and their sum.*

One hop can be checked exactly at toy size. A random permutation on $N = 16$ points is replaced by a random function, and the adversary makes $q = 4$ distinct queries. The only thing that can tell the two apart is a repeated output, which a permutation never produces, so the [birthday bound](/probability-for-cryptographers#birthday) limits the cost of the hop to $q(q-1)/2N = 12/32$. The program below enumerates every outcome of both games. Like every program in this chapter, it is a toy for learning; real systems use vetted libraries.

```python title="switching.py"
# One game hop, checked exactly. A random permutation on N = 16 points is
# replaced by a random function; q = 4 distinct queries go to it. The best
# distinguisher looks for a repeated output. A toy for learning.
from fractions import Fraction
from itertools import permutations, product
from math import log2

N, Q = 16, 4


def pr_repeat(outputs):                  # Pr[some output repeats], exactly
    outs = list(outputs)
    return Fraction(sum(len(set(o)) < Q for o in outs), len(outs))


g0 = pr_repeat(permutations(range(N), Q))          # Game 0: permutation
g1 = pr_repeat(product(range(N), repeat=Q))        # Game 1: function
bound = Fraction(Q * (Q - 1), 2 * N)
print("Game 0 Pr[repeat] =", g0)
print("Game 1 Pr[repeat] =", g1, "=", f"{float(g1):.4f}")
print("bound q(q-1)/2N   =", bound, "=", f"{float(bound):.4f}")
print("gap within bound:", abs(g1 - g0) <= bound)
q, n = 2**32, 128                        # the same hop at AES size
print(f"q = 2^32, N = 2^128: gap <= 2^{log2(q * (q - 1) / 2) - n:.1f}")
```

```text output-of="switching"
Game 0 Pr[repeat] = 0
Game 1 Pr[repeat] = 683/2048 = 0.3335
bound q(q-1)/2N   = 3/8 = 0.3750
gap within bound: True
q = 2^32, N = 2^128: gap <= 2^-65.0
```

The exact gap, 683/2048, sits just under the bound of 3/8, and at the size of a real block cipher the same hop costs less than $q^2/2N = 2^{-65}$. A CryptoVerif proof is dozens of such terms; the tool finds the hops and never forgets one in the sum.

CryptoVerif has been used for Kerberos (2008), SSH (2013), TLS 1.3 (2017), WireGuard (2019) and the HPKE standard (2021). It is often called automatic, and for small protocols it is. For large ones the user chooses the assumptions, suggests the next transformation and sometimes splits the protocol, so the work resembles guiding a proof assistant.

<Quiz id="q1" />

## EasyCrypt and relational proofs {#easycrypt}

**EasyCrypt**, developed by Gilles Barthe, Benjamin Grégoire and colleagues from about 2010 (presented at CRYPTO 2011), takes the opposite position. It is interactive. The user writes each game as a small probabilistic program and proves each hop, so an EasyCrypt proof reads much like the paper proof it replaces, and its higher-order logic can state almost anything a cryptographer writes on paper. The price is effort: realistic proofs run to thousands of lines.

The logic underneath is **probabilistic relational Hoare logic** (pRHL), introduced with EasyCrypt's predecessor CertiCrypt at POPL 2009.

> [!DEFINITION] pRHL judgement
> $\{P\}\ c_1 \sim c_2\ \{Q\}$ states that if programs $c_1$ and $c_2$ start from memories related by $P$, then the distributions of their final memories are related by $Q$. With $Q$ saying "the outputs are equal", the two programs produce identical output distributions, so a hop between them costs nothing.

The workhorse rule relates random choices. If $c_1$ samples $k$ and $c_2$ samples $k'$ from the same set, the prover may pair them through a bijection $k' = f(k)$, since a bijection maps a uniform value to a uniform value, and then reason about one pair of runs at a time. The program below plays this out for the one-time pad on 3-bit messages with $m_0 = 3$ and $m_1 = 5$, using the coupling $f(k) = k \oplus m_0 \oplus m_1$. It also tries a broken pad that never uses the key 0.

```python title="coupling.py"
# A pRHL step by coupling, on 3-bit one-time pads. Program c1 returns
# m0 ^ k and c2 returns m1 ^ k for a fresh key k. A bijection f on keys with
# m0 ^ k == m1 ^ f(k) proves {true} c1 ~ c2 {out1 = out2}. A toy for learning.
from collections import Counter
from fractions import Fraction

M0, M1 = 3, 5


def dist(m, keys):                       # exact output distribution
    c = Counter(m ^ k for k in keys)
    return {x: Fraction(n, len(keys)) for x, n in c.items()}


def distance(p, r):                      # statistical distance
    return sum(abs(p.get(x, 0) - r.get(x, 0)) for x in set(p) | set(r)) / 2


def f(k):                                # the coupling
    return k ^ M0 ^ M1


for keys in (range(8), range(1, 8)):     # a fair pad, then one that skips 0
    ks = list(keys)
    onto = sorted(map(f, ks)) == ks
    agree = all(M0 ^ k == M1 ^ f(k) for k in ks)
    d = distance(dist(M0, ks), dist(M1, ks))
    print(f"keys {ks[0]}..{ks[-1]}: onto {onto}, agree {agree}, distance {d}")
```

```text output-of="coupling"
keys 0..7: onto True, agree True, distance 0
keys 1..7: onto False, agree True, distance 1/7
```

With all eight keys, $f$ is a bijection and the outputs agree on every pair, which is exactly the pRHL proof that the two encryptions look the same. With keys 1 to 7 the outputs still agree, but $f$ sends key 6 to 0, outside the key set, so the coupling is invalid. No other coupling can work either: the first program never outputs 3 and the second never outputs 5, and the statistical distance is 1/7.

EasyCrypt is not a **foundational** prover, one that re-checks every step in a small trusted kernel. It hands many proof obligations to SMT (satisfiability modulo theories) solvers, programs that decide logical formulas automatically, and accepts their answers, so those solvers are part of what must be trusted. Its larger results include the security of the SHA-3 sponge together with a verified implementation of the FIPS 202 standard (2019), constant-time MEE-CBC (the record construction of TLS before version 1.3, 2016), the IND-CCA2 security of RSA-OAEP (2011), and, together with the Jasmin language for verified assembly, the IND-CCA security and correctness of ML-KEM (2024).

The rough rule for choosing: CryptoVerif when automation matters and the protocol fits its language, EasyCrypt when the argument needs full generality and someone is willing to write it out. Neither tool chooses the assumptions. A proof that models a hash as a random oracle covers a deployment only as far as that assumption holds there.

<Quiz id="q2" />

## Proof assistants: F*, Rocq and Lean {#proof-assistants}

Whole libraries and protocol stacks need general-purpose provers, and three dominate cryptographic work.

**F\*** comes from Microsoft Research and Inria (POPL 2016). It is a functional programming language with **dependent types**, types that mention values. A **refinement type** adds a predicate to a base type: $x{:}\mathrm{int}\{x \ge 0\}$ is the type of non-negative integers, and a field limb can be given the type "64-bit integer below $2^{51}$". From the code and these types F* generates **verification conditions**, logical formulas that must hold for the program to be correct, and sends them to the Z3 SMT solver. Whatever Z3 cannot settle the programmer proves with tactics.

F* reaches C through **Low\***, a subset of F* with a C-like memory model of stack and heap buffers, and **KaRaMeL** (formerly KreMLin, ICFP 2017), which compiles Low* to readable C. The route is always the same: write a short functional specification, for example "Poly1305 is this polynomial evaluated modulo $2^{130} - 5$"; write a Low* implementation with explicit buffers, limbs and secret annotations; prove that it computes the specification; and let KaRaMeL emit the C.

**Coq**, renamed the **Rocq Prover** with Rocq 9.0 on 12 March 2025 (it is the same system, and most papers still use the old name), has served formal mathematics and program verification since the 1990s. It is based on the Calculus of Inductive Constructions, and every proof is a term re-checked by a small kernel, which makes it foundational. Rocq underlies CompCert, a C compiler proved to preserve program meaning, and the Verified Software Toolchain, a separation logic for C. Its cryptographic projects include fiat-crypto, described [below](#fiat-crypto), and Petcher and Morrisett's Foundational Cryptography Framework (2015) for game-based proofs. For pure cryptography Rocq is less automatic than F* or EasyCrypt, but it is the natural home when a proof must connect cryptography to a compiler, an operating system or a hardware model.

**Isabelle/HOL** deserves a line of history: Lawrence Paulson's inductive method gave one of the first machine-checked analyses of the TLS handshake, presented in 1998 and published in a journal in 1999.

**Lean**, created mainly by Leonardo de Moura, carries mathlib, a large community library of algebra, number theory and analysis, so it suits the mathematics underneath cryptography. Verified cryptographic code in Lean arrived later. In 2026 Microsoft Research proved the Rust implementations of ML-KEM and SHA-3 in its SymCrypt library correct in Lean 4, by translating the Rust into Lean with the Aeneas tool chain: about 16.7 thousand lines of Rust and 237 thousand lines of Lean. The code ships in Windows Insider builds. It is smaller than HACL*, but it is production code.

| Prover | Trusted core | Typical use |
|---|---|---|
| F* | type checker and Z3 | low-level code at C speed |
| Rocq (Coq) | small kernel | field arithmetic, game proofs, compilers |
| Lean | small kernel | mathematics; Rust code via Aeneas |

Each has its niche, and large efforts may use more than one.

<Quiz id="q3" />

## Verified code: HACL*, Vale and Everest {#verified-code}

A verified protocol still runs on code someone wrote. A **verified implementation** comes with a machine-checked proof of three properties against a specification.

- **Functional correctness:** on every input, the output equals what the mathematical specification says.
- **Memory safety:** no read or write outside a buffer, and no use of freed memory.
- **Secret independence:** branches and memory addresses never depend on secret data. This is the constant-time leakage model: the attacker is assumed to observe the control flow and the addresses touched, which is what cache and timing attacks measure.

**HACL\*** (ACM CCS 2017, from Inria and Microsoft Research, later with Carnegie Mellon through Project Everest) is written in F* and Low*, proved to have all three properties, and extracted to C by KaRaMeL. Its C runs close to hand-written reference code. It covers ChaCha20, Poly1305, Curve25519, Ed25519, SHA-2, HKDF and several AEAD constructions, and later versions added SHA-3, BLAKE2 and P-256. Firefox's NSS library uses it, the Linux kernel's Curve25519, which [WireGuard](/wireguard) relies on, is derived from it, and Tezos and Microsoft's miTLS use it too.

HACL* enforces secret independence through types. Secret bytes have their own integer type, and the type checker rejects any branch on such a value, any comparison that returns a plain boolean and any use of it as an array index. The program below shows what that rule protects against. It treats a 2-byte MAC tag as the secret, compares it with the attacker's guess in two ways, and records what the leakage model lets an observer see: each index read and each early exit. It tries all 65536 tags.

```python title="ct_trace.py"
# Secret independence in the leakage model that constant-time proofs use: the
# observer sees each memory index read and each early exit. The secret is a
# 2-byte tag; every one of the 65536 tags is tried. A toy for learning.
import hmac

GUESS = bytes([0x5A, 0xC3])              # the attacker's public input


def early_exit(a, b, seen, power):     # power is not modelled here
    for i in range(len(a)):
        seen.append(i)                   # index read
        if a[i] != b[i]:
            seen.append("exit")          # control flow depends on the secret
            return False
    return True


def masked(a, b, seen, power):
    acc = 0
    for i in range(len(a)):
        seen.append(i)
        acc |= a[i] ^ b[i]
        power.append(bin(acc).count("1"))  # Hamming weight, as power shows it
    return acc == 0


tags = [bytes([x, y]) for x in range(256) for y in range(256)]
for f in (early_exit, masked):
    runs = [(f(GUESS, t, s := [], w := []), tuple(s), tuple(w)) for t in tags]
    ok = all(r[0] == hmac.compare_digest(GUESS, t) for r, t in zip(runs, tags))
    print(f"{f.__name__}: same as hmac {ok}, traces {len({r[1] for r in runs})}")
print("masked, Hamming weights: traces", len({r[2] for r in runs}))
```

```text output-of="ct_trace"
early_exit: same as hmac True, traces 3
masked: same as hmac True, traces 1
masked, Hamming weights: traces 45
```

Both functions return the same answers as Python's `hmac.compare_digest`. The early-exit version shows the observer one of 3 traces, so it reveals whether the first byte matched, and an attacker can recover a tag byte by byte. The masked version shows the same single trace for every tag, which is the property HACL*'s types guarantee. The last line belongs to [the limits section](#limits).

**Vale**, the Verified Assembly Language for Everest (USENIX Security 2017), covers the places where even good C is too slow. A Vale program is assembly annotated with preconditions, postconditions and Hoare-style assertions, checked with an SMT solver, and its output is ordinary assembly for x86, x64 or ARM that links into C. Vale code implements AES-GCM with the AES-NI instructions, SHA-256 with the SHA extensions and Curve25519 with the ADX and BMI2 instructions, and it matches or beats the opaque hand-written assembly it replaces. It is proved against the same F* specification as the C, so both halves agree on what the function means.

![A flow diagram. At the top, an F star specification. A left branch, labelled refine and prove, leads to Low star code, and an arrow labelled KaRaMeL leads from it to verified C. A right branch, labelled proved against the same specification, leads to Vale assembly. Both the verified C and the Vale assembly feed into one linked library at the bottom, EverCrypt, which picks the fastest verified code for the processor.](figures/verified-pipeline.svg)

*Figure 2. One specification, two verified paths to machine code, linked into one library.*

**Project Everest**, started around 2016 by Microsoft Research, Inria and Carnegie Mellon, aimed at a fully verified HTTPS stack. Its parts are HACL* and Vale for primitives, **EverCrypt** (2020), an agile provider that offers one API and chooses the best verified implementation for the processor, **miTLS** for TLS, **EverQUIC** (2021) for QUIC packet protection, and **EverParse** (2019), a generator of verified parsers. Each part is verified separately against shared specifications, so the results are stated per component, and there is no single theorem about the whole stack. A verified primitive says nothing about the parser or the protocol logic around it, which is why the parsers and miTLS are separate parts. Pieces did reach production. EverParse parsers run in the Hyper-V virtual switch behind Azure, about 100 message formats and more than 23,000 lines of verified C. miTLS went into early Windows QUIC, but the team's own retrospective records that the handshake shipped there was F*-derived code that had not been verified. When a product is called verified, ask which part.

## Generated field arithmetic: fiat-crypto {#fiat-crypto}

Bugs in cryptographic libraries cluster in big-number arithmetic far more than in the algorithms themselves: a carry chain that overflows, a reduction that leaves a value larger than the modulus, a comparison off by one. **fiat-crypto** (Erbsen, Philipoom, Gross, Sloan and Chlipala at MIT, IEEE S&P 2019) removes the hand-writing. Its input is the prime of a curve's field; its output is efficient C for field arithmetic, together with a Rocq proof that the code computes the field operations correctly. BoringSSL's Curve25519 and P-256 field code comes from it, so Chrome and Android run it, and since Go 1.24 the field arithmetic for Go's NIST curves is generated by fiat-crypto as well.

Curve code reduces modulo primes of the form $p = 2^k - c$ with small $c$, because $2^k \equiv c \pmod p$ lets it fold the high bits of a product back into the low bits with one multiplication by $c$. The program below does this for the toy prime $p = 2^{10} - 3 = 1021$ and plants one classic bug, `s > P` where `s >= P` belongs. The field is small enough to try every pair of inputs.

```python title="fold.py"
# Field arithmetic mod p = 2^10 - 3 in the style of curve code: fold the
# high bits back in (2^10 = 3 mod p), then subtract p once if needed. The
# field is tiny, so every input pair is checked against Python's %.
P, BITS, C = 2**10 - 3, 10, 3
MASK = (1 << BITS) - 1


def add(a, b, buggy=False):
    s = a + b
    if (s > P) if buggy else (s >= P):   # the bug: > where >= belongs
        s -= P
    return s


def mul(a, b):
    x = a * b
    x = (x & MASK) + C * (x >> BITS)     # first fold: x < 4072
    x = (x & MASK) + C * (x >> BITS)     # second fold: x <= 1032 < 2p
    return x - P if x >= P else x


def pairs():
    return ((a, b) for a in range(P) for b in range(P))


print("pairs checked:", P * P)
print("mul wrong:", sum(mul(a, b) != a * b % P for a, b in pairs()))
print("add wrong:", sum(add(a, b) != (a + b) % P for a, b in pairs()))
bad = sum(add(a, b, True) != (a + b) % P for a, b in pairs())
print("buggy add wrong:", bad)
print(f"1000 random tests all miss it: {(1 - bad / P**2) ** 1000:.3f}")
```

```text output-of="fold"
pairs checked: 1042441
mul wrong: 0
add wrong: 0
buggy add wrong: 1020
1000 random tests all miss it: 0.376
```

For a field this small, checking every pair is a proof: multiplication and correct addition are right on all 1,042,441 inputs. The buggy addition fails only when $a + b = p$ exactly, which happens for 1020 pairs, and it returns $p$ itself, a non-canonical encoding of zero that breaks any later comparison of encodings. A thousand random tests miss it with probability 0.376. For $p = 2^{255} - 19$ the same bug fires on about one random input pair in $2^{255}$, so no realistic test campaign will hit it, and exhaustive checking is out of reach. A proof covers every input at once, which is why fiat-crypto generates the code and the proof together.

<details><summary>Full program: the same arithmetic inside X25519, checked against RFC 7748</summary>

```python title="x25519_fold.py"
# The same fold-and-subtract arithmetic for p = 2^255 - 19 (2^255 = 19 mod p),
# used inside an X25519 ladder written from RFC 7748 and checked against the
# RFC's first test vector. A toy for learning; real systems use a vetted
# library.
import hashlib

P, BITS, C = 2**255 - 19, 255, 19
MASK = (1 << BITS) - 1


def mul(a, b):
    x = a * b
    x = (x & MASK) + C * (x >> BITS)     # first fold: x < 20 * 2^255
    x = (x & MASK) + C * (x >> BITS)     # second fold: x < 2^255 + 19 * 20 < 2p
    return x - P if x >= P else x


def add(a, b):
    s = a + b
    return s - P if s >= P else s


def sub(a, b):
    return add(a, P - b) if b else a


def inv(a):                              # a^(p-2) by square and multiply
    r, e = 1, P - 2
    while e:
        if e & 1:
            r = mul(r, a)
        a, e = mul(a, a), e >> 1
    return r


def x25519(k, u):                        # RFC 7748, section 5
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    k = int.from_bytes(k, "little")
    u = int.from_bytes(u, "little") & MASK
    x2, z2, x3, z3, swap = 1, 0, u, 1, 0
    for t in reversed(range(255)):
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b = add(x2, z2), sub(x2, z2)
        aa, bb = mul(a, a), mul(b, b)
        e = sub(aa, bb)
        c, d = add(x3, z3), sub(x3, z3)
        da, cb = mul(d, a), mul(c, b)
        x3 = mul(add(da, cb), add(da, cb))
        z3 = mul(u, mul(sub(da, cb), sub(da, cb)))
        x2 = mul(aa, bb)
        z2 = mul(e, add(aa, mul(121665, e)))
    if swap:
        x2, z2 = x3, z3
    return mul(x2, inv(z2)).to_bytes(32, "little")


def sample(i):                           # deterministic field elements
    return int.from_bytes(hashlib.sha256(b"fe%d" % i).digest(), "little") % P


pairs = [(sample(2 * i), sample(2 * i + 1)) for i in range(1000)]
wrong = sum(mul(a, b) != a * b % P for a, b in pairs)
print("mul wrong on 1000 sampled pairs:", wrong)
edge = [0, 1, 2, P - 2, P - 1, 2**128, 2**254]
wrong_edge = sum(mul(a, b) != a * b % P for a in edge for b in edge)
print("mul wrong on edge values:", wrong_edge)
k = bytes.fromhex("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4")
u = bytes.fromhex("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c")
out = bytes.fromhex("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552")
print("RFC 7748 vector 1 matches:", x25519(k, u) == out)
```

```text output-of="x25519_fold"
mul wrong on 1000 sampled pairs: 0
mul wrong on edge values: 0
RFC 7748 vector 1 matches: True
```

</details>

Jasmin plays a similar part for assembly. The libjade library is written in Jasmin, a language whose compiler is itself verified in Rocq, and its implementations come with proofs in EasyCrypt.

<Quiz id="q4" />

## TLS 1.3: proofs while the design was open {#tls13}

TLS 1.3 is the most studied protocol in this field, analysed by independent groups in different models while the drafts were still changing, and their results fed back into the IETF working group.

In 2016 Cremers, Horvat, Scott and van der Merwe modelled draft-10 in Tamarin. The core handshake met its goals, but a proposed extension that let a client authenticate later in a resumed session opened a client-impersonation attack: the client's signature did not commit firmly enough to the session it belonged to. The authors reported it, the working group confirmed it, and the binding was strengthened. Their 2017 follow-up modelled draft-21 in full, including 0-RTT data, resumption with a pre-shared key, post-handshake authentication and key updates, and proved authentication and secrecy of the session keys with forward secrecy. In the same year Bhargavan, Blanchet and Kobeissi proved draft-18 in both ProVerif (symbolic) and CryptoVerif (computational), and the same group built a TLS 1.3 implementation in F* within miTLS, with a proof of its record layer.

The design also became easier to prove. The [key schedule](/tls-1-3-handshake#key-schedule) became a clean tree of derivations, the handshake splits into key-exchange phases that can be analysed one at a time, and [the features TLS 1.3 removed](/tls-1-3-handshake#removed), static-RSA key transport, CBC modes and renegotiation, were among the hardest to reason about. The protocol was published as RFC 8446 in 2018; RFC 9846, published in July 2026, obsoletes it with clarifications and keeps the same protocol version.

## Signal and WireGuard: proofs after deployment {#post-hoc}

Signal reversed the order. Trevor Perrin and Moxie Marlinspike designed the [Double Ratchet](/secure-messaging-and-the-double-ratchet#double-ratchet) to give forward secrecy and [post-compromise security](/secure-messaging-and-the-double-ratchet#fs-pcs), and it was deployed in Signal, then WhatsApp, Facebook Messenger, Google Messages and others, before any proof existed. In 2017 Katriel Cohn-Gordon, Cas Cremers, Benjamin Dowling, Luke Garratt and Douglas Stebila gave a computational proof, modelling Signal as a multi-stage key exchange and assuming the security of Diffie-Hellman, HKDF and the AEAD. The proof was hard because its game must track compromised sessions, keys leaked at different times and messages delivered out of order. It confirmed the design without changing it, with minor caveats about which keys may be compromised when. The pattern continued: [PQXDH](/the-signal-protocol#analysis) received ProVerif and CryptoVerif proofs in 2024 that also found a key-confusion issue, fixed in a later revision, and Apple commissioned a game-based proof and an independent Tamarin analysis of iMessage PQ3 before its 2024 rollout.

WireGuard (Jason Donenfeld, NDSS 2017) is built on the [Noise pattern IKpsk2](/wireguard#handshake), and its paper argued informally. Three analyses followed.

1. Donenfeld and Kevin Milner modelled the handshake in Tamarin in 2017, including scenarios where long-term keys are compromised.
2. Dowling and Paterson (2018) gave a computational proof in their own key-exchange model. They could not prove the session keys indistinguishable for the unmodified handshake, because the first transport message doubles as key confirmation, and they proved security for a variant that adds an explicit key-confirmation message.
3. Lipp, Blanchet and Bhargavan (2019) proved the whole protocol in CryptoVerif, including transport data, identity hiding, the cookie mechanism against denial of service, and Curve25519's lack of public-key validation.

The CryptoVerif work found identity hiding weaker than hoped in some settings. A responder's static public key enters the MAC on the first handshake message, so an observer who holds a candidate key can test whether a handshake is meant for that responder. The tunnel's authentication is unaffected. The Tamarin model missed this because it abstracted the MAC fields away. The cause is the model's scope: a symbolic model that kept those fields could have expressed the property.

## MLS: verifiers inside the working group {#mls}

[MLS](/mls-and-open-problems-in-messaging), the IETF's group-messaging standard, was published as RFC 9420 in July 2023. Its TreeKEM key tree lets groups grow to thousands of members, with updates whose cost is logarithmic in the group size in the best case. Verification ran alongside standardisation, and the verifiers took part in the working group: computational analyses of the group key agreement (2020) and of the key derivation (2022) and F* analyses of TreeSync (2023), the sub-protocol that keeps members' views of the tree consistent, fed changes into the drafts before the RFC was frozen. A machine-checked symbolic proof of TreeKEM followed in 2025, built on the TreeSync work. MLS has become the usual example of verifiers working inside a standards group, with models and proofs advancing alongside the drafts.

![Four rows, one per protocol, each with three boxes in time order. TLS 1.3: Tamarin finds an issue in draft-10 in 2016; drafts 18 and 21 proved in 2017; RFC 8446 in 2018. Signal: deployed from 2013 to 2016; computational proof in 2017; protocol unchanged. WireGuard: NDSS paper in 2017; three analyses from 2017 to 2019; one proof needed a variant. MLS: drafts proved from 2020 to 2023; RFC 9420 in 2023; TreeKEM proof in 2025. Green boxes are proofs, blue boxes designs, standards or deployments.](figures/proof-timelines.svg)

*Figure 3. When the proofs came: during the design (TLS 1.3, MLS) or after deployment (Signal, WireGuard).*

<Quiz id="q5" />

## What a proof leaves out {#limits}

Every proof rests on a model, a threat model and assumptions, and it says nothing outside them.

**Model fidelity.** A TLS model without post-handshake authentication proves nothing about post-handshake authentication. An assumption such as "the AEAD is IND-CCA" can fail in two ways: the primitive is broken, which is rare, or the implementation deviates from it, which is common. Several attacks on protocols described as verified hit features the model left out, so the proof was right and the model incomplete. Good practice is to publish the model files, because reviewers need to audit the model as carefully as the proof.

**Side channels.** Most protocol proofs silently assume leak-free code. HACL* and Vale go further and prove secret independence, but only in the cache-and-timing model. Return to the last line of the comparison program: the masked compare leaves one timing trace, yet the [Hamming weight](/why-power-leaks#hw-hd), the number of 1 bits, of its accumulator after each byte takes 45 different patterns over the 65536 tags (the first weight is 0 to 8 and the second can only be equal or larger, $9 \cdot 10/2 = 45$ pairs). Picture HACL*'s Curve25519 on a smart card. Its constant-time proof holds, and a [differential power analysis](/differential-power-analysis) can still extract the key, because power is not an observation in the model; the attack lies outside the proof, as do electromagnetic emanation and injected faults.

**From proof to deployment.** Verified C still goes through an unverified compiler, unless it is compiled with CompCert or the hot paths are written in verified assembly (Vale, Jasmin). Compiler helper routines, runtime start-up code, unverified libraries linked alongside, an operating system that pages a key out to disk, and hardware errata are all outside the proof, and each has caused real breaks. **Version drift** adds the last gap: a protocol proved in one year is extended a few years later, the proof is seldom re-run, and some products ship forks that have drifted from the proved version.

**What tools can decide.** Secrecy for an unbounded number of sessions is undecidable in general (Durgin, Lincoln, Mitchell and Scedrov, 1999); with a bounded number of sessions it becomes decidable but NP-complete (Rusinowitch and Turuani, 2001). So ProVerif is **sound**, never reporting a false proof, but incomplete, and it may answer that a property cannot be proved; that answer is evidence neither way. Tamarin may need hand-written lemmas or may not terminate on protocols with loops or rich algebra. Large systems are verified piece by piece, which needs a framework in which the pieces compose.

**Trust in the prover.** The **trusted computing base** of a tool is the part whose correctness is assumed. For Rocq it is a small kernel. For F* it includes Z3, a large program with its own bugs; for EasyCrypt, its SMT solvers; for Tamarin, its own constraint solver plus Maude, the term-rewriting system it calls for unification. Real verification tools have had soundness bugs. Checking a protocol in two independent tools, say Tamarin and CryptoVerif, is cheap insurance: a wrong conclusion would need bugs in both that happen to cover the same protocol flaw. The argument weakens when the two tools share a component, such as the same SMT solver.

![Nested rectangles. From the inside out: the formal model, the proof, the verified code, then the compiler and linker, libraries, the operating system and the hardware. A dashed line encloses the verified code, the proof and the model, the part covered by the proof. Below, the observations of the constant-time model: timing and cache are covered; power, electromagnetic emanation and faults are not.](figures/proof-boundary.svg)

*Figure 4. What a verified implementation covers, and what lies outside the dashed line.*

<Quiz id="q6" />

<Quiz id="q7" />

## Reading a verification paper {#reading}

Most engineers read verification results without producing them. Six questions, asked in order, show what a paper proves.

1. **Which model?** Symbolic (Dolev-Yao), computational with assumptions per primitive, or a mix. Find it on the first page.
2. **Which threat model?** The adversary's exact powers give every theorem its meaning: network control only, long-term key compromise (needed to state forward secrecy), state compromise (needed for post-compromise security), parallel sessions.
3. **Which assumptions?** Symbolic papers assume perfect primitives. Computational papers list them: HKDF is a PRF, the KEM is IND-CCA, the signature is EUF-CMA, the hash is collision resistant. A deployment whose primitive violates one is not covered.
4. **What is not modelled?** This is the step readers skip and the one that matters most. Frequent gaps are downgrade, side channels, error-message oracles, parsing, fragmentation, version negotiation, key erasure, memory reclaimed by a garbage collector and forensic recovery. A gap the paper never mentions is a gap without protection, and a paper with no section on limitations is a warning sign.
5. **What do the bounds mean at deployed sizes?** A bound that is harmless at $\lambda = 256$ can be alarming at $\lambda = 80$.
6. **Would the model catch the known attacks?** If a published attack on a similar protocol could not even be expressed in the model, the model lacks something important.

For step 5, take a bound of the form $q^2/2^{\lambda}$ and an attacker who makes $q = 2^{32}$ queries:

| $\lambda$ | Bound | Decimal | Roughly |
|---|---|---|---|
| 256 | $2^{-192}$ | $1.59 \times 10^{-58}$ | beyond reach |
| 128 | $2^{-64}$ | $5.42 \times 10^{-20}$ | negligible |
| 80 | $2^{-16}$ | $1.53 \times 10^{-5}$ | 1 in 65536 |

<details><summary>Full program: the bound at three security levels</summary>

```python title="bounds.py"
# Translating a bound of the form q^2 / 2^lambda to deployed numbers, with
# q = 2^32 queries. Exact powers of two come from Fraction; the decimal
# value and the "1 in N" odds are printed beside them.
from fractions import Fraction
from math import log2

Q = 2**32
for lam in (256, 128, 80):
    adv = Fraction(Q * Q, 2**lam)
    print(f"lambda = {lam:3}: advantage <= 2^{log2(adv):.0f} = {float(adv):.3g}"
          f" (1 in {float(1 / adv):.3g})")
```

```text output-of="bounds"
lambda = 256: advantage <= 2^-192 = 1.59e-58 (1 in 6.28e+57)
lambda = 128: advantage <= 2^-64 = 5.42e-20 (1 in 1.84e+19)
lambda =  80: advantage <= 2^-16 = 1.53e-05 (1 in 6.55e+04)
```

</details>

Apply the list to the 2017 Tamarin analysis of TLS 1.3. The model is symbolic. Diffie-Hellman is a group in which exponents commute and have inverses, and nothing more. Sessions are unbounded, and the threat model includes compromise of long-term keys and replay of 0-RTT data. Not modelled: side channels, downgrade, X.509 certificate validation and the record-layer code. The paper therefore says nothing about a timing leak in a TLS library or a flaw in certificate checking.

<Quiz id="q8" />

## Where verification is heading {#next}

Over about thirty years, machine-checked verification has moved from a research curiosity to routine engineering. HACL* and fiat-crypto run inside mainstream browsers and operating systems, and verified ML-KEM already ships: Cryspen's libcrux, verified through F*, is used in NSS and in OpenSSH's hybrid key exchange, and the Lean-verified SymCrypt code is in Windows Insider builds. Newer designs, such as threshold signatures and advanced messaging protocols, increasingly receive their proofs while they are being standardised.

Verification does not replace cryptanalysis, peer review or auditing; humans and machines make different mistakes, and the strongest results combine both. What a machine check adds is that a class of bugs it can express is found, instead of lying dormant, as Lowe's attack on the Needham-Schroeder protocol did for 17 years. The open frontier lies in the layers around the cryptography: parsers, protocol state machines, microarchitecture that leaks through side channels, and the operating-system kernels that hold the keys.

A careful team today deploys verified primitives where they exist and brings verifiers in early. For a protocol that has been verified, the useful habit is to learn which proof, in which model, under which assumptions, and with which gaps. For one that has not, the useful step is to push for it through standards bodies, bug reports or one's own work, and early, before the design is frozen.

## A last exercise {#exercise}

A paper's abstract reads: "We prove in CryptoVerif that the handshake of protocol X provides key indistinguishability. The adversary's advantage is at most $3\,\epsilon_{\mathrm{aead}} + \epsilon_{\mathrm{sig}} + q^2/2^{97}$, where $q$ is the number of sessions. Side channels and the parsing of messages are out of scope." A vendor plans to deploy X with a signature scheme believed to give $\epsilon_{\mathrm{sig}} \le 2^{-100}$, an AEAD with $\epsilon_{\mathrm{aead}} \le 2^{-100}$, and up to $q = 2^{30}$ sessions. Answer three questions. What does the proof assume? How large is the bound? What should the vendor still check?

> [!SOLUTION] Show solution
> 1. **Model and assumptions.** CryptoVerif is computational, so the theorem holds only if the AEAD and the signature meet the security notions behind $\epsilon_{\mathrm{aead}}$ and $\epsilon_{\mathrm{sig}}$. The threat model (which keys may be compromised, how many parallel sessions) has to be read in the paper itself before the theorem means anything.
> 2. **The bound.** The birthday term dominates:
>
>    $$
>    \begin{aligned}
>    \frac{q^2}{2^{97}} &= \frac{2^{60}}{2^{97}} = 2^{-37},\\
>    3\,\epsilon_{\mathrm{aead}} + \epsilon_{\mathrm{sig}} &\le 4 \cdot 2^{-100} = 2^{-98}.
>    \end{aligned}
>    $$
>
>    The total is about $2^{-37}$, roughly 1 in 137 billion. That is small, but far weaker than the $2^{-98}$ the primitives alone would allow. The 97 is $96 + 1$, the birthday term for random 96-bit values such as nonces, and the vendor could ask whether longer values would remove it.
> 3. **What is left.** The proof says nothing about side channels or message parsing, so the vendor needs a constant-time implementation (ideally a verified one such as HACL*), a verified or carefully fuzzed parser, and a check that the deployed version of X is the one that was proved.
