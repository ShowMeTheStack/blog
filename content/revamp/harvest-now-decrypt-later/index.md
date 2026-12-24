---
title: "Harvest Now, Decrypt Later"
slug: "harvest-now-decrypt-later"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why encrypted traffic recorded today is at risk from a quantum computer that does not exist yet, how Mosca's inequality turns data shelf life, migration time and the arrival of that machine into a decision, and what the standards and deadlines of December 2026 ask organisations to do."
tags: [quantum-computing, post-quantum, harvest-now-decrypt-later, mosca-inequality, forward-secrecy, pqc-migration, cnsa-2, crypto-agility]
series: "quantum-computing"
series_order: 30
teaches: [qc-harvest-now-decrypt-later, qc-data-shelf-life, qc-mosca-inequality, qc-confidentiality-vs-authentication-timing, qc-quantum-vulnerable-primitives, qc-pqc-standards-timeline, qc-cryptographic-inventory, qc-crypto-agility]
mentions: [crqc, forward-secrecy, hybrid-key-exchange, ml-kem, ml-dsa, slh-dsa, cnsa-2, cbom, q1-model, qrom]
prerequisites: [what-shor-breaks, symmetric-cryptography-under-grover, what-quantum-computers-cannot-do]
merged_from: []
---

At the end of 2026 no quantum computer is able to factor a 2048-bit number with Shor's algorithm, and the largest machines are still far from it. Even so, governments have set dates for retiring RSA and elliptic-curve cryptography, and large companies have already changed how their servers agree on keys. This chapter explains the reasoning behind that urgency. The attack it describes needs no quantum computer today, only a recording, and the decision it forces depends on three numbers that every organisation can write down.

The chapter builds on two earlier ones: [what Shor's algorithm breaks](/what-shor-breaks) in public-key cryptography, and why [symmetric cryptography survives Grover's search](/symmetric-cryptography-under-grover) with larger parameters. It also uses the definition of a [cryptographically relevant quantum computer](/what-quantum-computers-cannot-do#crqc) (CRQC), a machine able to run Shor's algorithm at the key sizes in real use.

## Recording today, reading later {#hndl}

A secure connection, such as a TLS session between a browser and a bank, has two stages. First the two sides run a public-key key agreement, almost always elliptic-curve Diffie-Hellman ([ECDH](/diffie-hellman-and-ecdh#ecdh), usually X25519), and turn the shared secret into session keys. Then they encrypt everything with a fast symmetric cipher such as [AES-GCM](/aes-gcm-and-chacha20-poly1305). The two stages fare very differently against a quantum computer. The symmetric cipher with a 256-bit key is safe. The key agreement is not, because its security rests on the elliptic-curve discrete logarithm, which Shor's algorithm solves.

The handshake's public values travel in the clear, since anyone may see them. An adversary with a CRQC runs Shor's algorithm on one of them, recovers the matching secret exponent, computes the shared secret, derives the session keys and reads the whole conversation. Nothing about the symmetric cipher needs to be broken: the attacker simply obtains its key.

> [!DEFINITION] Harvest now, decrypt later
>
> **Harvest now, decrypt later** (HNDL, also called store now, decrypt later) is the strategy of recording encrypted traffic today and decrypting it once a CRQC exists.

The attacker's work today is only to record, and storage is cheap. Plenty of parties are in a position to record: someone tapping an internet exchange, the operator of a compromised router, a cloud provider compelled by law to hand over traffic, or a hostile state that runs part of the network. Recording is passive. It changes no packet, causes no error and leaves no trace at either end, so no one can find out whether their traffic was recorded.

The safe working assumption follows: any traffic protected by a key agreement that Shor's algorithm breaks, sent before an organisation completes its move to post-quantum cryptography, will eventually be readable by a capable adversary. Four moments mark the danger (Figure 1).

![A horizontal time axis with four marks. At t0 traffic is encrypted and recorded; at t1 the migration to post-quantum key agreement is complete; at t2 a CRQC becomes available; at t3 the recording is decrypted. The interval from t0 to t1 is shaded and labelled "vulnerable forever". A box below the axis labelled "recording in storage" runs from t0 to t3 and ends in an arrow at t3. A brace under the box says that data recorded at t0 is exposed at t3, however long the gap.](figures/hndl-timeline.svg)

*Figure 1. Traffic sent before the migration ends stays exposed, however far away the quantum computer is.*

Migrating at $t_1$ protects what is sent afterwards; it does nothing for recordings already made. The length of the gap between $t_1$ and $t_2$ does not matter either. What matters is whether the data recorded at $t_0$ is still valuable at $t_3$.

The program below plays the two parties and the eavesdropper on a toy Diffie-Hellman group modulo the prime 2039, small enough that a brute-force search for the discrete logarithm stands in for Shor's algorithm. It is a learning model; real systems use a vetted library. Each of the three sessions picks fresh secret exponents, derives its key with SHA-256 and HMAC, and erases the secrets afterwards. The eavesdropper keeps only what crossed the wire.

```python title="record_then_decrypt.py"
# Harvest now, decrypt later on a toy Diffie-Hellman (a learning model; real systems use a vetted library)
import hashlib, hmac, random

P, G = 2039, 7                     # a tiny prime and a generator of its whole group
TC1 = "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"
assert hmac.new(b"\x0b" * 20, b"Hi There", hashlib.sha256).hexdigest() == TC1  # RFC 4231


def seal(shared, data):            # session key from the shared secret, then a keystream
    key = hashlib.sha256(shared.to_bytes(2, "big")).digest()
    pad = hmac.new(key, b"keystream", hashlib.sha256).digest()
    return bytes(d ^ p for d, p in zip(data, pad))


rng = random.Random(2026)
tape = []                          # everything the eavesdropper keeps: public values and ciphertext
for msg in [b"patient 17: asthma", b"bid: 4200 per unit", b"meet at gate 9"]:
    a, b = rng.randrange(2, P - 1), rng.randrange(2, P - 1)    # fresh ephemeral secrets
    A, B = pow(G, a, P), pow(G, b, P)                           # sent in the clear
    tape.append((A, B, seal(pow(B, a, P), msg)))                # a and b are then erased

for A, B, ct in tape:              # years later: solve the discrete log (Shor's job at real sizes)
    a = next(e for e in range(P - 1) if pow(G, e, P) == A)
    print(f"A={A:4} B={B:4} a={a:4} -> {seal(pow(B, a, P), ct).decode()}")
```

```text output-of="record_then_decrypt"
A=1221 B=1626 a= 245 -> patient 17: asthma
A=1446 B=  64 a=1031 -> bid: 4200 per unit
A= 611 B=1460 a=1050 -> meet at gate 9
```

The line with `assert` checks the HMAC implementation against the first published test case of RFC 4231 before anything else runs. Each of the three conversations was broken separately, and each needed only its own public value $A$.

That result answers a common misconception. [Forward secrecy](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy) means that every connection runs its own fresh, ephemeral Diffie-Hellman exchange, so an attacker who later steals the server's long-term signing key learns no past session key. It defends against key theft. Against Shor's algorithm it gives no protection, because the attacker never needs the long-term key: the ephemeral public values were sent in the clear, and each ephemeral exchange can be broken on its own, as the toy shows. To keep forward secrecy against a quantum adversary, the ephemeral exchange must itself resist quantum attack. The [hybrid key exchanges](/man-in-the-middle-kems-and-forward-secrecy#hybrid) that browsers now use supply exactly that.

<Quiz id="q1" />

## How long data must stay secret {#shelf-life}

Harvesting only hurts if the data is still worth something when it is decrypted. A recording of a login code that expired years ago is useless to anyone.

> [!DEFINITION] Shelf life
>
> The **shelf life** of a piece of data is how long it must stay confidential.

Shelf life belongs to the data, so each organisation has to establish it for every class of data it handles. The ranges below are typical and indicative. Only the classification periods are fixed by rule, by the review periods of the United States executive order on classified information.

| Data | Why it stays sensitive | Shelf life |
|---|---|---|
| Session tokens, one-time passcodes | useless after they expire | minutes to hours |
| Stock orders, news embargoes | worth something only before the event | days |
| Contracts and price lists | rivals could exploit them while the terms run | 3 to 10 years |
| Health records | regulated, and disclosure harms the patient for good | the patient's whole life |
| Classified government data | fixed by the review periods for declassification | 25 to 75 years |
| Genomic data | a genome also identifies relatives, even those not yet born | several generations |
| Root signing keys, firmware | cars, satellites and medical devices stay in use a decade or more | the device's lifetime |

The spread is enormous. From a few minutes to a century or so is more than seven orders of magnitude (Figure 2), which is why a logarithmic axis is the only way to draw it.

![Seven horizontal bars on a logarithmic time axis marked minute, hour, day, year, 10 years and 100 years. Session tokens span minutes to hours; stock orders and embargoes span days; contracts span 3 to 10 years; firmware and root keys run from a decade upwards; classified data spans 25 to 75 years; health records span a lifetime; genomic data starts at decades and runs past the end of the axis with an arrow.](figures/shelf-life.svg)

*Figure 2. Shelf lives of common data classes on a logarithmic axis.*

Because shelf lives differ so much, the transition is a question of priorities: there is no single deadline that suits every system. A session token can wait for the general migration. Health records and genomic data cannot, and any of them sent today over a quantum-vulnerable key agreement is already exposed, since it will still matter long after a CRQC could plausibly arrive.

<Quiz id="q2" />

## Mosca's inequality {#mosca}

The decision rule used almost everywhere comes from Michele Mosca, a researcher at the University of Waterloo, who reduced the timing argument to one inequality. The [earlier chapter on limits](/what-quantum-computers-cannot-do#crqc) stated it; here it is proved and applied. Time is measured in years from now, and three quantities enter.

> [!DEFINITION] The three numbers
>
> - $x$, the **shelf life**: the years the data must stay secret.
> - $y$, the **migration time**: the years needed to replace all the quantum-vulnerable cryptography that protects it.
> - $z$, the **collapse time**: the years until a CRQC exists.

> [!THEOREM] Mosca's inequality
>
> Assume that from now until year $y > 0$, when the migration ends, the data is encrypted only with schemes that a CRQC breaks, and that the adversary keeps a copy of it. If
>
> $$
> x + y > z,
> $$
>
> then part of the data is decrypted before its secrecy period ends. The part lost is whatever was sent during the final $\min(y,\ x + y - z)$ years of the migration.

> [!PROOF]
>
> Take information sent at time $s$, where $0 \le s < y$. It must stay secret until $s + x$, and the adversary can decrypt it from time $z$ onwards. It is lost precisely if $s + x > z$, or equivalently $s > z - x$, so the lost send-times form the interval
>
> $$
> \max(0,\ z - x) < s < y .
> $$
>
> This interval is non-empty exactly when $y > z - x$, which is the inequality $x + y > z$ (the condition $y > 0$ is assumed). Its length is
>
> $$
> \begin{aligned}
> &y - \max(0,\ z - x)\\
> &\quad= \min(y,\ y - z + x)\\
> &\quad= \min(y,\ x + y - z).
> \end{aligned}
> $$

Two special cases are worth reading off. If $z < x$, the lower end of the window is $0$ and the entire pre-migration period is exposed, because data sent today outlives the machine's arrival. If $x \le z < x + y$, the data from the final $x + y - z$ years before the migration ends is read while it is still secret. Figure 3 draws the second case with $y = 5$, $x = 6$ and $z = 8$.

![A years axis from 0 to 12. A blue bar labelled "migration, y = 5" runs from 0 to 5, and an orange bar labelled "shelf life of the last data sent, x = 6" continues from 5 to 11. A dashed red vertical line at 8 is labelled "CRQC, z = 8". A brace from 8 to 11 reads "x + y − z = 3 years". Below, a row of send-times from 0 to 5 has the part from 2 to 5 shaded and labelled "send-times 2 to 5 are exposed".](figures/mosca-window.svg)

*Figure 3. With y = 5, x = 6 and z = 8, the data sent in the last 3 years before migration ends is read while still secret.*

In numbers, $x + y - z = 11 - 8 = 3$ years, and the lower row of the figure shows the same 3 years from the side of the sender: data sent between year 2 and year 5 is lost, and data sent before year 2 expires before the CRQC arrives. The program below computes the exposed time with the formula and checks it by cutting the migration period into a thousand slices and testing each slice with the rule from the proof.

```python title="mosca.py"
# Mosca's inequality: the exposed years by the formula, checked by sweeping the send-time s
from fractions import Fraction


def exposed(x, y, z):              # years of pre-migration traffic still secret when the CRQC arrives
    return max(0, min(y, x + y - z))


def sweep(x, y, z, steps=1000):    # cut [0, y] into slices; a slice sent at s is lost if s + x > z
    w = Fraction(y, steps)
    return sum(w for i in range(steps) if (i + Fraction(1, 2)) * w + x > z)


print("   x   y   z  x+y  exposed")
cases = [(6, 5, 8), (30, 10, 25), (30, 10, 30), (30, 10, 35), (30, 10, 40), (4, 1, 10)]
for x, y, z in cases:
    e = exposed(x, y, z)
    assert e == sweep(x, y, z)
    print(f"{x:4}{y:4}{z:4}{x + y:5}{e:9}")
```

```text output-of="mosca"
   x   y   z  x+y  exposed
   6   5   8   11        3
  30  10  25   40       10
  30  10  30   40       10
  30  10  35   40        5
  30  10  40   40        0
   4   1  10    5        0
```

The rows for $x = 30$ and $y = 10$ show how the exposure shrinks as the machine is assumed to arrive later; they return in the exercise at the end of this section.

Of the three numbers, only $z$ is unknown to everyone. An organisation knows $x$ for its data, or can find it out, and $y$ depends largely on its own decisions and on its suppliers. Treating $z$ as the only question to argue about is a common mistake. For many organisations $x + y$ already exceeds even optimistic estimates of $z$, and then the inequality says that the migration is late.

> [!EXAMPLE] A hospital
>
> A hospital sends patient records over TLS with an elliptic-curve key exchange. Records must stay secret for $x = 50$ years, and replacing every link, including those run by third-party suppliers, will take $y = 8$ years. Then $x + y = 58$, and the records are safe only if no CRQC exists within 58 years, that is, before 2084. No serious survey of expert opinion supports that, so the hospital must assume its traffic is exposed and that its migration is already late. The priority is immediate, starting with the most sensitive links.

> [!EXAMPLE] A retailer
>
> A retailer's card numbers are retired within $x = 4$ years. Its hosting provider and content-delivery network already offer post-quantum key exchange, so the migration takes $y = 1$ year. Then $x + y = 5$, and the data is exposed only if a CRQC appears before 2031, which is unlikely, though not impossible. The sensible step is to turn on the hybrid key exchange the provider offers, this year; it costs almost nothing.

> [!EXAMPLE] A satellite
>
> A satellite launched this year will serve for 15 years and accepts a firmware update only if it carries a valid signature under a key fixed in its hardware at the factory. What is at stake here is authentication. If a CRQC arrives within those 15 years, an attacker can forge an update signature and take control. No migration is possible after launch, so $y$ is effectively infinite, and the signature scheme must be post-quantum on launch day.

The satellite shows that signing long-lived devices can be more urgent than encrypting short-lived traffic, a point the [next section](#two-clocks) develops. It also shows a second common mistake: estimating $y$ for one's own systems and forgetting the suppliers, or forgetting that for a shipped device the migration time can be infinite.

**Concept check.** An archive holds records with $x = 30$ and has just started a migration that will take $y = 10$ years. Which arrival dates $z$ keep all its pre-migration data safe, which keep at least today's data safe, and which keep none of it safe?

> [!SOLUTION] Show solution
>
> 1. Data sent at time $s$ is safe exactly when $s + x \le z$.
> 2. The hardest case is data sent just before the migration ends, with $s$ close to $y = 10$. It needs $z \ge 10 + 30 = 40$, so all the pre-migration data is safe only if the CRQC is at least 40 years away.
> 3. The easiest case is data sent today, $s = 0$, which needs $z \ge 30$.
> 4. So if $z < 30$, nothing sent before the migration ends is safe; if $30 \le z < 40$, the older part is safe and the last $40 - z$ years' worth is exposed, as the rows with $z = 30$ and $z = 35$ of the program's output show. In summary: $z \ge 40$: all of it is safe; $30 \le z < 40$: today's data and everything sent before year $z - 30$ is safe; $z < 30$: nothing sent before the migration ends is safe.

<Quiz id="q3" />

<Quiz id="q4" />

## Two clocks: secrecy and authentication {#two-clocks}

The quantum threat has two shapes, and they need separate plans. For confidentiality it is an attack on the past: recordings made before the migration are decrypted later. For authentication it is an attack on the future: once a CRQC exists, someone forges new signatures.

Traffic behind a key agreement that Shor's algorithm breaks is exposed as soon as it leaves the sender. The fix is to put ML-KEM, which encapsulates keys in a way believed to resist quantum attack, in place of the old key agreement, usually combined with the classical exchange in a hybrid, and deployed early wherever data has a long shelf life. No warning will precede the attack, because the attack is the later decryption of a recording.

Signatures behave differently. A signature recorded today does not help anyone forge a new one today, so signatures remain trustworthy until year $z$. That might suggest that signatures can wait, but many signed things stay in use far longer than the wait. Four uses show the problem.

1. **Firmware and secure boot.** A device checks each firmware image against a public key held in read-only memory. If that key is RSA or elliptic-curve, anyone with a CRQC can take over the device until it is scrapped, and satellites, aircraft, cars, factory controllers and medical implants all stay in use for ten years or more.
2. **Certificate authority roots.** A [root certificate](/certificates-and-pki) is typically valid for 20 to 25 years, and Chrome removes a root 15 years after its key was generated. Roots are built into enormous numbers of devices, and rotating them takes about a decade.
3. **Software update channels.** Whoever breaks the signing key of an update channel can push a malicious update to every user.
4. **Long-term legal signatures.** A signed contract must remain verifiable and non-repudiable for decades. A signature that anyone can forge in 2040 proves nothing in a court in 2040.

In each case the choice of signature scheme is made before the artefact ships, so the lead time equals the artefact's lifetime. This is why the first mandatory government requirements for post-quantum cryptography concern firmware and software signatures rather than encryption.

The asymmetry is the key idea. The attack on encryption reaches into the past, so key exchange must be fixed now for any data with a long shelf life. The attack on signatures reaches into the future, so the signature scheme must be fixed before creating anything that people will still rely on after a CRQC appears. Both arguments say the migration should already be under way, for different reasons and with different priorities, and putting both risks on one priority list hides that difference.

<Quiz id="q5" />

## What breaks, what bends and what holds {#primitives}

[Shor's algorithm](/what-shor-breaks) breaks every scheme whose security rests on factoring or on the discrete logarithm, in any group. [Grover's search](/symmetric-cryptography-under-grover) only weakens symmetric cryptography, which survives with larger parameters. Here "broken" means that once a CRQC exists, Shor's algorithm recovers the key in polynomial time, whatever the key size.

| Status | Primitives | Reason |
|---|---|---|
| Broken | RSA of every size; Diffie-Hellman over finite fields; DSA and ElGamal; ECDH on P-256 or X25519; ECDSA and EdDSA | each rests on factoring or on a discrete logarithm, which Shor's algorithm computes |
| Weakened | AES-128 | Grover's search halves its key length in bits, so AES-256 is the better choice |
| Secure | AES-256 | Grover would need about $2^{128}$ sequential steps |
| Secure | SHA-256, SHA3-256, SHA-384, SHA-512 | Grover speeds up only the search for preimages, and no practical attack exists on the longer two |
| Secure | HMAC, KMAC, HKDF with 256-bit keys | Grover can only search for the key |
| Designed for quantum | ML-KEM (FIPS 203), HQC (chosen in 2025) | key encapsulation with no known quantum attack |
| Designed for quantum | ML-DSA (FIPS 204), FN-DSA (FIPS 206, still unpublished) | signatures with no known quantum attack |
| Designed for quantum | SLH-DSA (FIPS 205); the stateful LMS and XMSS (SP 800-208) | hash-based signatures; Grover touches only the hash |

The whole problem therefore sits in the public-key layer. A natural reaction is to make RSA keys bigger, since classically that works: RSA-4096 is far harder to factor than RSA-2048. Against Shor's algorithm it fails, because the running time is a low-degree polynomial in the number of key bits $n$. The arithmetic inside Shor's algorithm takes between about $n^2$ and $n^3$ steps depending on how it is built, so doubling the key multiplies the quantum running time by about 4 to 8. The best classical method, the number field sieve, has a cost that grows much faster. The program compares the two using the sieve's standard heuristic formula, with its unknown lower-order term set to zero, which is good enough to show the growth.

```python title="key_doubling.py"
# Doubling an RSA key: classical factoring cost versus the polynomial cost of Shor's algorithm
from math import log

C = (64 / 9) ** (1 / 3)            # the constant of the number field sieve


def nfs_bits(n):                   # log2 of the sieve's heuristic cost for an n-bit modulus
    ln_n = n * log(2)
    return C * ln_n ** (1 / 3) * log(ln_n) ** (2 / 3) / log(2)


print(" bits  sieve  sieve x per doubling  Shor x (n^2 .. n^3)")
prev = None
for n in (1024, 2048, 4096, 8192):
    c = nfs_bits(n)
    grow = f"2^{c - nfs_bits(prev):.1f}" if prev else "-"
    shor = f"{(n / prev) ** 2:.0f} .. {(n / prev) ** 3:.0f}" if prev else "-"
    print(f"{n:5}  {f'2^{c:.1f}':>7}  {grow:>20}  {shor:>19}")
    prev = n
```

```text output-of="key_doubling"
 bits  sieve  sieve x per doubling  Shor x (n^2 .. n^3)
 1024   2^86.8                     -                    -
 2048  2^116.9                2^30.1               4 .. 8
 4096  2^156.5                2^39.6               4 .. 8
 8192  2^208.5                2^52.0               4 .. 8
```

Going from 2048 to 4096 bits makes the sieve about $2^{39.6}$ times slower, while Shor's algorithm takes at most 8 times longer. No key size escapes Shor.

Elliptic curves show the same effect from another side. Classically, a 256-bit curve key is far stronger per bit than an RSA key, which is why curves replaced RSA in most protocols. A quantum attack on a 256-bit curve, however, needs fewer quantum gates than one on RSA-2048, because its arithmetic works on numbers eight times shorter. Recent estimates do not always give it fewer physical qubits, and because the numbers are shorter, the curve key is the cheaper one to attack.

<Quiz id="q6" />

## The standards timeline {#standards}

The dates in this section are stated as of December 2026. Deadlines get revised, so anyone planning a migration should check the primary documents.

**The NIST process.** NIST opened its call for post-quantum schemes in December 2016. When proposals closed in November 2017, 69 complete ones had arrived. The second round, from January 2019, kept 26 of them, and the third, from July 2020, kept 7 finalists with 8 alternates. The winners named in July 2022 were one key-encapsulation scheme, CRYSTALS-Kyber, and three signature schemes: CRYSTALS-Dilithium, Falcon and SPHINCS+. Four more key-encapsulation candidates, BIKE, Classic McEliece, HQC and SIKE, went on to a fourth round, and within that same month SIKE was broken completely.

**The standards.** Three standards appeared in August 2024. ML-KEM (FIPS 203) is the standardised Kyber, ML-DSA (FIPS 204) is Dilithium, and SLH-DSA (FIPS 205) is SPHINCS+. Falcon is to become FN-DSA in FIPS 206, of which not even a public draft exists yet. HQC, built on error-correcting codes, was chosen in March 2025 as a backup key-encapsulation mechanism, so that one standard does not rest on lattices; its standard has no draft yet either. NIST also runs a second competition for more signature schemes, whose entries arrived in 2023 and whose third round started in May 2026. Earlier still, in October 2020, NIST SP 800-208 approved two stateful hash-based signature schemes, LMS and XMSS, for jobs such as signing firmware.

**The transition.** NIST IR 8547, "Transition to Post-Quantum Cryptography Standards", appeared as a draft in November 2024 and in final form in October 2026. It covers RSA, ECDSA and EdDSA, and Diffie-Hellman over finite fields and over elliptic curves, and under NIST's standards and guidelines it gives them two dates.

> [!DEFINITION] Deprecated and disallowed
>
> - **Deprecated**: use is discouraged and must be justified by a risk assessment. IR 8547 deprecates the quantum-vulnerable algorithms after 2030.
> - **Disallowed**: use is not compliant. IR 8547 disallows them after 2035.

The two words mean different things, and confusing them is a frequent error. For the most sensitive federal systems in the United States the dates come sooner: key establishment must be post-quantum by the end of 2030, and signatures by the end of 2031.

![A vertical timeline of years from 2016 to 2035. Events: 2016, NIST calls for proposals; 2017, 69 complete submissions; 2019, round 2 with 26 candidates; 2020, round 3 with 7 finalists and 8 alternates; 2022, Kyber, Dilithium, Falcon and SPHINCS+ selected, SIKE broken; 2024, FIPS 203, 204 and 205 published; 2025, HQC selected; 2026, NIST IR 8547 final; 2030, quantum-vulnerable algorithms deprecated; 2035, disallowed. A brace from 2016 to 2024 reads "standardisation: 8 years", and a brace from 2024 to 2035 reads "migration: 11 years".](figures/standards-timeline.svg)

*Figure 4. From the call for proposals to the disallow date.*

Standardisation of the first three schemes took 8 years, from the 2016 call to 2024. The disallow date of 2035 lies 11 years after those first standards (Figure 4).

**CNSA 2.0.** In September 2022 the NSA published CNSA 2.0, the "Commercial National Security Algorithm Suite 2.0". It governs United States national security systems and, through their contracts, much of the defence supply chain. It takes the largest parameter sets, ML-KEM-1024 and ML-DSA-87; for symmetric work it uses AES-256 with SHA-384 or SHA-512; and for firmware it uses the hash-based LMS and XMSS. Its schedule has two dates per category, one by which the new algorithms should be supported and preferred, and one after which they must be used exclusively.

| Category | Support and prefer by | Use exclusively by |
|---|---|---|
| Software and firmware signing | 2025 | 2030 |
| Web browsers, servers, cloud services | 2025 | 2033 |
| Traditional networking (VPNs, routers) | 2026 | 2030 |
| Operating systems | 2027 | 2033 |
| Niche equipment (constrained devices, large PKIs) | 2030 | 2033 |
| Custom applications and legacy equipment | updated or replaced | by 2033 |

For software and firmware signing the NSA urges LMS or XMSS now. Its FAQ of October 2026, written with the final NIST names, adds three policy milestones. From January 2027 every new purchase for a national security system must support CNSA 2.0; by the end of 2030 equipment without that support must be gone; and by the end of 2031 the algorithms are compulsory.

**Other governments.** The European Commission's roadmap of June 2025 asks member states to start by the end of 2026, finish high-risk use cases by 2030 and medium-risk ones by 2035, and handle low-risk ones as far as feasible. In March 2025 the United Kingdom's NCSC asked organisations to finish discovery and planning by 2028, move their highest-priority systems by 2031 and complete everything by 2035. Australia's ASD plans to phase out traditional asymmetric cryptography by 2030. Germany's BSI and France's ANSSI recommend hybrid schemes for now, because the post-quantum schemes have not been studied for nearly as long as RSA and elliptic curves, and ANSSI regards a post-quantum scheme used alone as insufficient for the time being.

**Why 2035.** Three observations explain the date. The Global Risk Institute's 2025 survey of experts, published in March 2026, puts the chance of a CRQC within 15 years at 51% to 70%, depending on how the answers are read. Migrations have long tails: NIST told agencies in 2006 to stop using SHA-1 for signatures, yet in 2022 it was still announcing a final date, the end of 2030, for removing SHA-1 from the cryptographic modules it validates. And systems put into service in the middle of this decade will still be running two decades later. Put into Mosca's inequality, 2035 is roughly the latest date that can be defended, and it leaves no comfortable margin.

<Quiz id="q7" />

## Cryptographic inventory and crypto-agility {#agility}

Two organisational ideas carry every migration plan. The first is knowing what you have.

> [!DEFINITION] Cryptographic inventory
>
> A **cryptographic inventory** lists every use of cryptography in an organisation: the algorithm, key size, library, protocol, the data it protects and that data's shelf life, the hardware involved, and the person responsible.

Most organisations have no such list, and those that build one report it as the hardest and longest step. Cryptography hides inside libraries, in purchased firmware, and with suppliers of suppliers. A **cryptography bill of materials** (CBOM) is the same inventory in machine-readable form. It extends the software bill of materials (SBOM), the parts list of a product's software, and the CycloneDX format added CBOM support in version 1.6, released in 2024. Underestimating the inventory effort is the most common planning mistake.

The second idea is being able to change what you have.

> [!DEFINITION] Crypto-agility
>
> A system is **crypto-agile** when swapping one of its algorithms for another needs no redesign.

In concrete terms, agility needs four properties:

1. algorithms are named by identifiers that the two sides negotiate at connection time;
2. no fixed key or signature size is assumed anywhere (a post-quantum signature can be about 50 times the size of an ECDSA signature);
3. the protocol can carry more than one algorithm at once, as a hybrid exchange does;
4. there is a tested procedure for rotating keys and algorithms.

The program below is agility in miniature. Algorithms are names in a table, sizes come from the same table, and the server's preference is a configuration list. A parser written in the days when every key share was 32 bytes stands for the non-agile part of a system.

```python title="agility.py"
# Crypto-agility in miniature: algorithms are names in a table and sizes come from the table
SHARE = {"x25519": 32, "mlkem768": 1184}          # client key-share bytes
SHARE["X25519MLKEM768"] = SHARE["mlkem768"] + SHARE["x25519"]   # hybrid: both, concatenated
SIG = {"ecdsa-p256": 64, "mldsa65": 3309}         # signature bytes


def negotiate(offers, supported):  # the first algorithm the client offers that the server has
    return next((a for a in offers if a in supported), None)


def rigid_read(share):             # a parser written when every key share was 32 bytes
    if len(share) != 32:
        raise ValueError(f"expected 32 bytes, got {len(share)}")


server = ["X25519MLKEM768", "x25519"]             # a configuration line, not code
for offers in (["x25519"], ["X25519MLKEM768", "x25519"]):
    alg = negotiate(offers, server)
    share = bytes(SHARE[alg])
    try:
        rigid_read(share)
        rigid = "rigid parser accepts"
    except ValueError as err:
        rigid = f"rigid parser fails: {err}"
    print(f"{alg:15} {len(share):5} bytes  {rigid}")
print(f"ML-DSA-65 signature / ECDSA P-256 signature = {SIG['mldsa65'] / SIG['ecdsa-p256']:.1f}")
```

```text output-of="agility"
x25519             32 bytes  rigid parser accepts
X25519MLKEM768   1216 bytes  rigid parser fails: expected 32 bytes, got 1216
ML-DSA-65 signature / ECDSA P-256 signature = 51.7
```

An old client still gets X25519, and a new one gets the hybrid, with no code change on the server. The rigid parser breaks as soon as the hybrid arrives, because its share is 1216 bytes: the 1184-byte ML-KEM-768 encapsulation key followed by the 32-byte X25519 value. An agile system adopts ML-KEM by changing its configuration, while a non-agile one needs parts of its code rewritten, and hard-coded algorithms and fixed buffer sizes are exactly what block migrations in practice.

Agility matters so much now because the post-quantum schemes are young. Two candidates of the NIST competition, the isogeny scheme SIKE and the multivariate signature scheme Rainbow, were broken during the competition itself. Assuming that a new scheme will never fall is a mistake; an agile system can drop it with a configuration change.

> [!DEEPER] Going deeper
>
> Papers on post-quantum schemes state their attacker in a precise model. In the **Q1 model** the adversary has a quantum computer but only classical access to the victim, which is exactly the harvest-now setting: the attacker runs Shor's algorithm on a recording at home. Proofs that a key-encapsulation mechanism is IND-CCA secure in the **quantum random oracle model** (QROM) let the adversary evaluate the hash function in superposition on its own machine, which a real attacker could do, since the hash is public. Papers on **hybrid combiners** prove that a key derived from both a classical and a post-quantum key-encapsulation mechanism stays secure as long as either of the two does, which is the formal reason hybrids help agility. Finally, papers on **parameters** debate whether ML-KEM-768 and ML-DSA-65 leave enough margin for data that must stay secret until the middle of the century; CNSA 2.0 and Australia both choose the larger sets.

<Quiz id="q8" />

## A last exercise: triage for a small clinic {#exercise}

A clinic has built its first cryptographic inventory. It is December 2026, and the clinic must decide what to do first.

1. The patient portal uses TLS with X25519 key exchange and TLS certificates signed with ECDSA. Records must stay secret for 50 years, and the hosting provider offers hybrid key exchange, so moving takes 1 year.
2. A VPN to the partner laboratory uses finite-field Diffie-Hellman. Lab results also need 50 years, but the routers need a vendor upgrade, estimated at 4 years.
3. Appointment reminders carry login links that expire after one day.
4. Nightly backups are encrypted with AES-128.
5. Next year the clinic will buy infusion pumps that verify firmware against an ECDSA key in read-only memory and will stay in service for 12 years.

Classify each item, apply Mosca's inequality where it applies, and put the actions in order.

> [!SOLUTION] Show solution
>
> 1. **Classify.** X25519, ECDSA and finite-field Diffie-Hellman are broken by Shor's algorithm. AES-128 is only weakened by Grover's search. The reminder links are protected by the same TLS, but their shelf life is one day.
> 2. **The portal.** $x + y = 50 + 1 = 51$, far beyond any defensible estimate of $z$. Traffic already sent is exposed, and nothing can change that. Enabling the provider's hybrid key exchange this year costs almost nothing and protects everything sent from then on, so it comes first.
> 3. **The VPN.** $x + y = 50 + 4 = 54$, also exposed. The upgrade takes longest, so it must start now, with the vendor's timetable written into the plan.
> 4. **The pumps.** This is authentication on the future clock. Once installed, the pumps cannot change their key, so for them $y$ is infinite. The purchase contract must require firmware signatures with a post-quantum scheme, such as ML-DSA or the hash-based LMS or XMSS, before the pumps ship.
> 5. **The backups.** Move to AES-256 at the next key rotation; the symmetric layer survives with a parameter change.
> 6. **The reminders.** No action beyond the general migration of the portal.
>
> The order is portal, then VPN and the pump contract in parallel, then backups. Every urgent item is public-key cryptography, the confidentiality items are urgent because of recordings already being made, and the signature item is urgent because of a device that will outlive the decision.

## Where this leaves us {#summary}

1. Traffic recorded today under a key agreement that Shor's algorithm breaks can be decrypted later, so the confidentiality of long-shelf-life data is at risk now.
2. Long-lived signed artefacts (firmware, roots of trust, update channels, legal signatures) must use a post-quantum signature scheme before they ship.
3. Symmetric cryptography and hashes survive with larger parameters (AES-256, SHA-384 or SHA-512). The problem is the public-key layer, because Shor's algorithm breaks it at every key size.
4. The standards (FIPS 203, 204 and 205) and the deadlines (2030 and 2035) exist, so what remains is engineering: inventory, agility and the migration itself.

The next chapter, [lattices](/lattices), starts the mathematics behind ML-KEM and ML-DSA with the geometry of lattices; learning with errors, ML-KEM and ML-DSA follow, and by the end of that sequence the FIPS documents themselves become readable.
