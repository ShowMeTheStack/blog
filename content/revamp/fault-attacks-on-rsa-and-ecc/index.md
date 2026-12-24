---
title: "Fault Attacks on Public-Key Cryptography: the Bellcore Attack, Safe-Error and Invalid Curves"
slug: "fault-attacks-on-rsa-and-ecc"
date: "2026-12-24"
updated: "2026-12-24"
description: "One wrong value in one half of an RSA-CRT signature lets anyone factor the modulus with a gcd. This chapter works the Bellcore attack, safe-error attacks on dummy operations and invalid-curve faults on toy keys, and the checks that stop each of them."
tags: [hardware-security, fault-injection, rsa, rsa-crt, bellcore-attack, safe-error, invalid-curve, elliptic-curves, countermeasures]
series: "hardware-security"
series_order: 125
teaches: [hws-bellcore-rsa-crt, hws-safe-error-attack, hws-invalid-curve-fault, hws-pk-fault-countermeasures]
mentions: [hws-rsa-crt, hws-montgomery-ladder]
prerequisites: [differential-fault-analysis-on-aes]
merged_from: []
---

[Differential fault analysis on AES](/differential-fault-analysis-on-aes#principle) needs a correct and a faulty ciphertext of the same input, and a careful model of how one wrong byte spreads through the last rounds. Public-key operations are far more fragile. In 1996 Boneh, DeMillo and Lipton, then at Bellcore, showed that an RSA signature computed with the Chinese remainder theorem gives away the factorisation of the modulus after a single fault, and that the fault can hit almost anywhere in half of the computation and take almost any value. Their paper appeared at EUROCRYPT 1997, and the attack still carries the lab's name.

This chapter works the Bellcore attack on the toy RSA key of [the public-key chapter](/public-key-operations-in-hardware#rsa-toy), maps which fault locations reveal a factor, and then turns to the checks that stop it and to the attacks that get around those checks: safe-error attacks, which learn key bits from whether a fault changed the output at all, and invalid-curve faults, which move an elliptic-curve computation onto a weaker curve. All experiments are Python models of toy keys with simulated faults; the keys are far too small to be secure and only make every step visible.

**Prerequisites:** [CRT signing and Garner's recombination](/public-key-operations-in-hardware#crt), [the Montgomery ladder](/public-key-operations-in-hardware#ladder), [elliptic-curve point addition](/public-key-operations-in-hardware#ecc), and [fault models](/fault-models#parameters) written as (location, timing, multiplicity, effect).

## One faulty signature factors the modulus {#bellcore}

A smartcard, a secure element or a hardware security module signs with RSA many times a day, and an attacker who holds the device can ask for signatures and glitch it while it works ([clock and voltage glitches](/why-faults-happen-timing-violations#clock-glitch)). Almost every implementation signs with the Chinese remainder theorem because it is about four times faster. That speed-up is what the attack uses.

Recall the toy key: $p = 61$, $q = 53$, $N = 3233$, $e = 17$ and $d = 2753$, with the CRT exponents $d_p = 53$ and $d_q = 49$ and the stored inverse $q^{-1} \bmod p = 38$. To sign a padded message hash $m = 100$, the device computes two half-size exponentiations and recombines them with Garner's formula:

$$
\begin{aligned}
s_p &= 100^{53} \bmod 61 = 49,\\
s_q &= 100^{49} \bmod 53 = 13,\\
h &= 38\,(s_p - s_q) \bmod 61,\\
s &= s_q + h\,q = 1391.
\end{aligned}
$$

Anyone can check the signature with the public key: $1391^{17} \bmod 3233 = 100$.

Now suppose a glitch corrupts the half modulo $p$ and flips one bit of $s_p$, which becomes 51. The half modulo $q$ is untouched. Garner's formula builds the number below $N$ that is $s_p$ modulo $p$ and $s_q$ modulo $q$, so the faulty signature $s' = 2186$ satisfies

$$
\begin{aligned}
2186 \bmod 53 &= 13 = s_q \quad \text{(correct)},\\
2186 \bmod 61 &= 51 \ne 49 \quad \text{(wrong)}.
\end{aligned}
$$

![Two branches start from the message m = 100. The left branch, modulo p = 61, computes s_p = 49, and a lightning mark changes it to 51. The right branch, modulo q = 53, computes s_q = 13 and is unharmed. Both branches meet in Garner's recombination, which outputs s' = 2186. Two checks below the output say that 2186 mod 53 = 13, which is correct, and 2186 mod 61 = 51, which is wrong.](figures/crt-fault.svg)

*Figure 1. A fault in the half modulo p. The faulty signature is still right modulo q and wrong modulo p.*

A number that is right modulo $q$ and wrong modulo $p$ differs from the right number by a multiple of $q$ that is not a multiple of $p$. Boneh, DeMillo and Lipton used a correct and a faulty signature of the same message: $s - s'$ is divisible by $q$ alone, so

$$
\begin{aligned}
\gcd(s - s',\ N) &= \gcd(-795,\ 3233)\\
&= 53 = q.
\end{aligned}
$$

Arjen Lenstra observed in a 1996 memo that one faulty signature suffices when the attacker knows $m$, which he does whenever the padding is deterministic. Raising $s'$ to $e$ gives $m$ modulo $q$ and something else modulo $p$:

$$
\begin{aligned}
s'^{e} \bmod N &= 2186^{17} \bmod 3233\\
&= 3174,\\
3174 - 100 &= 3074 = 58 \cdot 53,\\
\gcd(3074,\ 3233) &= 53.
\end{aligned}
$$

The gcd costs a few divisions with Euclid's algorithm, shown in Figure 2. Dividing gives $p = 3233 / 53 = 61$, and from $p$ and $q$ the attacker computes $d = 17^{-1} \bmod 3120 = 2753$, the whole private key. For a 2048-bit key the arithmetic is the same and takes a fraction of a second on any computer.

![Three rows of Euclid's algorithm on 3233 and 3074. Row one: 3233 = 1 times 3074 + 159. Row two: 3074 = 19 times 159 + 53. Row three: 159 = 3 times 53 + 0, so the gcd is 53. Two lines below explain why: 3074 = 58 times 53 and 3233 = 61 times 53 share exactly the factor q.](figures/gcd-step.svg)

*Figure 2. Euclid's algorithm turns the faulty signature into the factor q = 53 in three divisions.*

The program signs the message, injects the fault, runs both gcd forms and then applies the simplest defence, a check with the public exponent before the signature leaves the device.

```python title="bellcore.py"
# Toy RSA-CRT signing with one simulated fault in the half modulo p.
from math import gcd

p, q, e = 61, 53, 17                     # the toy key (far too small to be secure)
N, d = p * q, pow(e, -1, (p - 1) * (q - 1))
dp, dq, q_inv = d % (p - 1), d % (q - 1), pow(q, -1, p)

def sign(m, fault=0):                    # fault: the bits flipped in s_p
    sp = pow(m, dp, p) ^ fault           # half modulo p, hit by the fault
    sq = pow(m, dq, q)                   # half modulo q, correct
    h = q_inv * (sp - sq) % p            # Garner's recombination
    return sq + h * q

def release(m, fault=0):                 # verify with e before output
    s = sign(m, fault)
    return s if pow(s, e, N) == m else "refused"

m = 100                                  # the padded message hash
s, s_bad = sign(m), sign(m, fault=0b10)
print(f"s_p = {pow(m, dp, p)} (faulty {pow(m, dp, p) ^ 0b10}), s_q = {pow(m, dq, q)}")
print(f"correct s = {s}, s^e mod N = {pow(s, e, N)}")
print(f"faulty s' = {s_bad}, s'^e mod N = {pow(s_bad, e, N)}")
print(f"BDL:     gcd(s - s', N) = {gcd(s - s_bad, N)}")
print(f"Lenstra: gcd(s'^e - m, N) = {gcd(pow(s_bad, e, N) - m, N)}")
print(f"with the check: correct -> {release(m)}, faulty -> {release(m, 0b10)}")
```

```text id="bellcore-out"
s_p = 49 (faulty 51), s_q = 13
correct s = 1391, s^e mod N = 100
faulty s' = 2186, s'^e mod N = 3174
BDL:     gcd(s - s', N) = 53
Lenstra: gcd(s'^e - m, N) = 53
with the check: correct -> 1391, faulty -> refused
```

> [!DEFINITION] The Bellcore attack (Lenstra's form)
> Let $s'$ be an RSA-CRT signature on a known message $m$ in which one CRT half was computed wrongly and the other correctly. Then $\gcd(s'^{e} - m \bmod N,\ N)$ is the prime whose half was correct. The fault model is (any value used only by one half, any time during that half, any number of bits in one event, any wrong value).

<Quiz id="q1" />

## Which faults reveal a factor {#fault-locations}

The definition says "any value used only by one half". The attacker does not need to know where the fault landed, when, or what it did to the bits, which is why the attack works with imprecise tools such as a voltage glitch. The program in the box below moves the same one-bit fault through every stage of the signature and prints what the gcd gives.

| Fault in | $s'$ is right modulo | $\gcd(s'^e - m,\ N)$ |
|---|---|---|
| $m$, before the split into halves | neither prime | 1 |
| $m$, as read by the $p$ half only | $q$ | 53 |
| $s_p$ | $q$ | 53 |
| $s_q$ | $p$ | 61 |
| $h$, inside the recombination | $q$ | 53 |
| $s$, after the recombination | neither prime | 1 |

Two rows deserve a second look. A fault in $s_q$ gives the other prime, 61: Garner's formula computes $h$ from the faulty $s_q$, and $s_q + h q$ is still $s_p$ modulo $p$. A fault in $h$ is less obvious. The recombination looks like a final step that mixes both halves, but $s_q + h q$ is $s_q$ modulo $q$ whatever value $h$ has, so a fault anywhere in computing $h$, including in the stored $q^{-1} \bmod p$, still factors $N$. This row returns when we look at [Shamir's countermeasure](#shamir).

A fault that hits both halves equally, such as a wrong $m$ before the split, makes $s'$ a correct signature of the wrong message, which is useless. A fault in the finished $s$ is wrong modulo both primes, and the gcd is 1. An [ineffective](/why-faults-happen-timing-violations#vocabulary) fault, one that leaves every value unchanged, gives $s' = s$ and a gcd of $N$. The attacker discards these cases and tries again.

The same program runs a small campaign: it flips each of the 6 bits of the running value after each of the 10 steps of the $p$ half's square-and-multiply. All 60 faulty signatures factor $N$: in this campaign every corrupted intermediate value carried through to a wrong $s_p$. (A fault that happened to turn $r$ into $-r$ just before a squaring would be lost, since both have the same square.)

<details><summary>Full program: fault locations and the campaign</summary>

```python title="where.py"
# Where a fault lands in RSA-CRT signing, and what gcd(s'^e - m, N) then gives.
from math import gcd

p, q, e = 61, 53, 17                     # the toy key of the previous program
N, d = p * q, pow(e, -1, (p - 1) * (q - 1))
dp, dq, q_inv = d % (p - 1), d % (q - 1), pow(q, -1, p)
m, F = 100, 0b10                         # the message and the flipped bit

def sign(m, at=None, mp=m, mq=m):
    sp = pow(mp, dp, p) ^ (F if at == "s_p" else 0)
    sq = pow(mq, dq, q) ^ (F if at == "s_q" else 0)
    h = q_inv * (sp - sq) % p ^ (F if at == "h" else 0)
    return (sq + h * q) ^ (F if at == "s" else 0)

cases = {"m before the split": sign(m, mp=m ^ F, mq=m ^ F),
         "m in the p half only": sign(m, mp=m ^ F),
         "s_p": sign(m, "s_p"), "s_q": sign(m, "s_q"),
         "h (recombination)": sign(m, "h"), "s after recombination": sign(m, "s")}
for where, s_bad in cases.items():
    print(f"fault in {where:22s} gcd = {gcd(pow(s_bad, e, N) - m, N)}")

# A campaign: flip each bit of the running value r after each step of the
# p half's square-and-multiply (r starts at 1), with and without the check.
def half_with_fault(step, bit):
    r, k = 1, 0
    for b in bin(dp)[2:]:
        for op in ("S", "M") if b == "1" else ("S",):
            r = r * r % p if op == "S" else r * m % p
            if k == step:
                r ^= 1 << bit
            k += 1
    return r % p

steps = bin(dp)[2:].count("0") + 2 * bin(dp).count("1")
sq = pow(m, dq, q)
faults = factor = passes = 0
for step in range(steps):
    for bit in range(p.bit_length()):        # 6 bits hold any value below 61
        sp = half_with_fault(step, bit)
        s_bad = sq + q_inv * (sp - sq) % p * q
        faults += 1
        factor += gcd(pow(s_bad, e, N) - m, N) == q
        passes += s_bad != pow(m, d, N) and pow(s_bad, e, N) == m
print(f"campaign: {faults} single-bit faults ({steps} steps x {p.bit_length()} bits)")
print(f"  faulty signatures that factor N: {factor}")
print(f"  faulty signatures that pass the check with e: {passes}")
```

```text id="where-out"
fault in m before the split     gcd = 1
fault in m in the p half only   gcd = 53
fault in s_p                    gcd = 53
fault in s_q                    gcd = 61
fault in h (recombination)      gcd = 53
fault in s after recombination  gcd = 1
campaign: 60 single-bit faults (10 steps x 6 bits)
  faulty signatures that factor N: 60
  faulty signatures that pass the check with e: 0
```

</details>

**Padding.** Lenstra's form needs the exact padded value $m$. Deterministic padding, such as the PKCS #1 v1.5 signature encoding, gives the attacker $m$ from the message alone. The probabilistic PSS encoding mixes in a random salt that the attacker does not see, and two signatures of the same message then differ in both halves, so neither form works directly. Coron, Joux, Kizhvatov, Naccache and Paillier (CHES 2009) showed that the attack still works when part of the padded message is unknown, against the ISO/IEC 9796-2 encoding, so padding is a weak defence on its own.

The attack still applies to current hardware. In 2020 the Plundervolt paper (Murdock et al., IEEE S&P) lowered the core voltage of an Intel processor from software, caused faults in RSA-CRT signatures computed inside an SGX enclave, and factored the modulus with Lenstra's gcd; [faults from software](/undervolting-and-dvfs-fault-attacks) tells that story.

> [!DEEPER] Going deeper
> **RSA without CRT is also vulnerable, but less badly.** Boneh, DeMillo and Lipton also attacked exponentiation without CRT, with many faults in intermediate values. A cleaner version is due to Bao, Deng, Han, Jeng, Narasimhalu and Ngair (Security Protocols workshop, 1997). Suppose a transient fault flips bit $i$ of the private exponent while the device reads it, so the device computes $s' = m^{d \oplus 2^i}$. If bit $i$ of $d$ was 0, then $s' = s \cdot m^{2^i}$; if it was 1, then $s' = s \cdot m^{-2^i}$. The attacker, who knows $m$ and the correct $s$, computes $s'/s \bmod N$ and compares it with $m^{2^i}$ and $m^{-2^i}$ for each possible $i$, which reveals one bit of $d$ per faulty signature. Reading a whole key this way needs on the order of the key length in faults, against one fault with CRT.

<Quiz id="q2" />

## Checking before release {#verify}

The defence Boneh, DeMillo and Lipton proposed follows from the attack: a device should check its result before it outputs it. With the public exponent the check is one more exponentiation, $s^e \bmod N = m$, and the device refuses to release a signature that fails. The program above shows it: the correct signature goes out, the faulty one is refused, and the campaign found no faulty signature that passes.

**What it costs.** With $e = 65537 = 2^{16} + 1$ the check is 16 squarings and one multiplication, 17 full-size multiplications. A 2048-bit CRT signature runs two exponentiations with 1024-bit exponents, each about 1024 squarings and 512 multiplications (half the exponent bits are 1), so about 1536 half-size multiplications per half, and a half-size multiplication costs about a quarter of a full one, so the signature costs about

$$
2 \cdot \tfrac{1536}{4} = 768
$$

full-size multiplications. The check adds about 2.2%.

**Where it falls short.**

1. **It needs $e$.** The CRT form of an RSA private key in the PKCS #1 standard is the five numbers $p, q, d_p, d_q, q^{-1} \bmod p$, which do not include $e$, and some devices store only those. A device that does not store $e$ cannot run this check at all, and with a large public exponent the check costs a full exponentiation.
2. **The check is code, and code can be faulted.** A second fault that skips the comparison, or flips the branch after it, releases the faulty signature. This is a fault of multiplicity two in the sense of [fault models](/fault-models#multiplicity): harder to achieve than one, and still within the models that careful evaluations consider. Implementations therefore [duplicate the check](/fault-countermeasures-in-software#duplication), use [hardened comparison results](/fault-countermeasures-in-software#hardened-booleans) and [count the checks that ran](/fault-countermeasures-in-software#flow-counters), which [the countermeasures chapter](/fault-countermeasures-in-software) treats in detail.
3. **A fault after the check is harmless.** If the signature is corrupted on its way out, after it was checked, it is wrong modulo both primes and the gcd is 1, as the last row of the table shows. The check only has to cover the computation, and the order of operations matters: check the value that is actually sent.
4. **The decision itself is an output.** Whether the device answers or refuses tells the attacker whether his fault changed the result. [Safe-error attacks](#safe-error) read key bits from exactly that.

An alternative to refusing is **infective computation**: the device spreads any detected error over the whole output, for example by mixing in a random value, so the released number is useless rather than missing, as in the [infection experiment on AES](/differential-fault-analysis-on-aes#countermeasures). It avoids a branch that a second fault could skip, and it is one of [the software countermeasures](/fault-countermeasures-in-software#infection) of this part.

<Quiz id="q3" />

## Shamir's check and the recombination gap {#shamir}

In 1997 Adi Shamir proposed a check that needs neither $e$ nor a second exponentiation of full size (EUROCRYPT 1997 rump session, US patent 5,991,415 in 1999). Pick a small random prime $t$ (the patent calls it $j$, later descriptions $r$) and compute each half modulo $p\,t$ and $q\,t$ instead of $p$ and $q$, with the full exponent $d$ reduced accordingly:

$$
\begin{aligned}
s_{pt} &= m^{\,d \bmod (p-1)(t-1)} \bmod p\,t,\\
s_{qt} &= m^{\,d \bmod (q-1)(t-1)} \bmod q\,t.
\end{aligned}
$$

Both exponents are congruent to $d$ modulo $t - 1$, so both values reduce to $m^{d} \bmod t$. A fault in one half changes its residue modulo $t$, and the device refuses when $s_{pt} \not\equiv s_{qt} \pmod{t}$. Otherwise it reduces to $s_p = s_{pt} \bmod p$ and $s_q = s_{qt} \bmod q$ and recombines as before. With $t = 13$, the toy key gives the exponents $2753 \bmod 720 = 593$ and $2753 \bmod 624 = 257$, and both halves reduce to 3 modulo 13 when $m = 100$.

The check has two gaps. It needs the full exponent $d$, which a CRT key usually does not store. And it says nothing about the recombination, which runs after the check: the table of the previous section shows that a fault in $h$ still factors $N$.

In 2002 Aumüller, Bier, Fischer, Hofreiter and Seifert (CHES) made both points concrete. They glitched the supply of a smartcard chip whose RSA coprocessor ran with its hardware fault detection switched off, obtained faulty CRT signatures that factored the modulus, and showed how Shamir's method lets recombination faults through. Their countermeasure works from the CRT key alone:

1. Compute $s_{pt} = m^{d_p} \bmod p\,t$ and $s_{qt} = m^{d_q} \bmod q\,t$, then recombine $s_p = s_{pt} \bmod p$ and $s_q = s_{qt} \bmod q$ into $s$.
2. Check the recombination: $s \equiv s_{pt} \pmod p$ and $s \equiv s_{qt} \pmod q$.
3. Check the halves against each other modulo $t$. Both sides of $s_{pt}^{\,d_q \bmod (t-1)} \equiv s_{qt}^{\,d_p \bmod (t-1)} \pmod t$ equal $m^{d_p d_q} \bmod t$, so a fault in either half breaks the equality.
4. Release $s$ only if both checks pass.

The original also checks that $p\,t$ and $q\,t$ are still multiples of $p$ and $q$, so that a fault in a modulus cannot slip through, and it protects the randomised values it uses against power analysis.

The extra work is two small exponentiations modulo $t$ and a few reductions. A random fault in a half escapes step 3 only if it leaves the value unchanged modulo $t$, which happens with probability about $1/t$, so $t$ must be large enough that $1/t$ is negligible; Shamir's patent recommends 32 bits, and the cost estimate below uses 64. Figure 3 places the checks.

![A flow from top to bottom. The message m enters two boxes, the half modulo p t and the half modulo q t. Each box says which exponent each method uses: for Shamir, d reduced modulo (p - 1)(t - 1) or (q - 1)(t - 1); for Aumuller et al., d_p or d_q. The halves lead to a dashed box, marked as Shamir's method only, that compares the halves modulo t. Then Garner's recombination outputs s, with a note that a fault there passes Shamir's check. Below it two blue boxes hold Aumuller et al.'s checks: s matches each half modulo p and modulo q, and the halves agree modulo t with swapped exponents. A pass arrow leads to release s; fail arrows lead to a box labelled refuse. Two lightning marks show fault locations: the q t half and the recombination. A note says the blue boxes are Aumuller et al.'s checks, which replace Shamir's comparison.](figures/check-flow.svg)

*Figure 3. Where the checks sit. Shamir compares the halves before the recombination; Aumüller et al. replace that comparison with two checks after it, so the recombination is covered too.*

The program injects the same one-bit fault into a half and into $h$, and runs both countermeasures on the toy key with $t = 13$.

```python title="shamir.py"
# Shamir's check and Aumuller et al.'s checks against two fault locations.
p, q, e = 61, 53, 17                     # the toy key
N, d = p * q, pow(e, -1, (p - 1) * (q - 1))
dp, dq, q_inv = d % (p - 1), d % (q - 1), pow(q, -1, p)
t = 13                                   # the small extra prime (r in most descriptions)
flip = lambda x, hit: x ^ 0b10 if hit else x

def shamir(m, at):
    s_pt = flip(pow(m, d % ((p - 1) * (t - 1)), p * t), at == "s_p")
    s_qt = pow(m, d % ((q - 1) * (t - 1)), q * t)
    if s_pt % t != s_qt % t:
        return "refused"
    sp, sq = s_pt % p, s_qt % q
    return sq + flip(q_inv * (sp - sq) % p, at == "h") * q

def aumuller(m, at):
    s_pt, s_qt = flip(pow(m, dp, p * t), at == "s_p"), pow(m, dq, q * t)
    sp, sq = s_pt % p, s_qt % q
    s = sq + flip(q_inv * (sp - sq) % p, at == "h") * q
    ok = s % p == s_pt % p and s % q == s_qt % q          # the recombination
    ok = ok and pow(s_pt % t, dq % (t - 1), t) == pow(s_qt % t, dp % (t - 1), t)
    return s if ok else "refused"

for f in (shamir, aumuller):
    out = {at: f(100, at) for at in ("none", "s_p", "h")}
    print(f"{f.__name__:8s} no fault: {out['none']}, fault in s_p: {out['s_p']},"
          f" fault in h: {out['h']}")
```

```text id="shamir-out"
shamir   no fault: 1391, fault in s_p: refused, fault in h: 1285
aumuller no fault: 1391, fault in s_p: refused, fault in h: refused
```

Shamir's method releases 1285 after the fault in $h$, and $\gcd(1285^{17} - 100 \bmod 3233,\ 3233) = 53$. Aumüller's recombination check refuses it.

**The cost.** For a 2048-bit key with a 64-bit $t$, Shamir's halves work with 1088-bit numbers and exponents instead of 1024-bit ones. With a cost that grows as the cube of the length, each half costs $(1088/1024)^3 \approx 1.20$ times as much, about 20% more.

**The limits.** Both methods are single sets of checks, so a second fault that skips the final comparison defeats them, as it defeats the check with $e$. Rauzy and Guilley (FDTC 2014) studied such countermeasures formally and showed that resisting $n$ faults needs the checks to be repeated so that $n$ faults cannot skip them all. Later designs also blind the exponent and the message, which helps against power analysis at the same time.

<Quiz id="q4" />

## Safe-error attacks {#safe-error}

Some implementations of exponentiation multiply at every step, whether the key bit is 1 or not, so that a power trace shows the same pattern for every bit. This **square-and-multiply-always** method is a simple defence against [simple power analysis](/simple-power-analysis#regular): for a 0 bit the device performs the multiplication anyway and throws the product away. The dummy multiplication opens the door to a fault attack.

In 2001 Yen, Kim, Lim and Moon (ICISC) showed how. The attacker asks for the same signature many times and, in run $i$, injects one fault into the multiplication of step $i$. If the bit is 1, the product is used, the result is wrong and the device either outputs a wrong signature or refuses. If the bit is 0, the product is discarded, and the output is correct. The attacker never looks at a faulty value; he only notes whether the output was correct. One run per bit reads the whole exponent. Figure 4 shows the idea on the first steps of the toy exponent.

![A row of steps for the exponent bits 0, 1, 0, 1, the first bits after the leading 1 of the toy exponent. Each step has an S box and an M box. For the 1 bits the M box feeds the next step; for the 0 bits the M box is drawn dashed and its arrow ends in a bin labelled discarded. A lightning mark on the M of a 1 step leads to a note: output wrong, so the bit is 1. A lightning mark on the dashed M of a 0 step leads to a note: output correct, so the bit is 0.](figures/safe-error.svg)

*Figure 4. A safe error. A fault in a dummy multiplication leaves the output correct, which tells the attacker that the bit is 0.*

Yen and Joye had introduced the idea in 2000 (IEEE Transactions on Computers) under the title "Checking Before Output May Not Be Enough Against Fault-Based Cryptanalysis". Their version, now called an **M safe-error**, corrupts a word of memory or a register whose content is overwritten before it is used when a key bit has one value and is used when it has the other. The 2001 variant, which faults a computation, is the **C safe-error**. Both read the key from one bit of information per run: did the fault matter? This is the data dependence of [effective and ineffective set and reset faults](/fault-models#bit-effects), turned against a key. A check before output does not hide this, because a refusal and a correct answer are different observations. The fault model is (the multiplier result of one chosen step, a known time in the computation, one event, any wrong value), so the attacker needs a trigger precise enough to hit a chosen step, which a power trace of the regular pattern provides.

The program reads the toy exponent this way, then tries the same faults on the [Montgomery ladder](/public-key-operations-in-hardware#ladder), which has no dummy operations.

```python title="safe_error.py"
# Safe errors: fault one operation per run, observe only whether the output is right.
N, d, m = 3233, 2753, 100                # the toy RSA key and message
bits = bin(d)[3:]                        # the bits after the leading 1
good = pow(m, d, N)

def always_multiply(f):                  # square-and-multiply-always from r = m
    r = m
    for i, bit in enumerate(bits):
        r = r * r % N
        t = r * m % N ^ (f == i)         # fault f flips bit 0 of step i's product
        r = t if bit == "1" else r       # a 0 bit throws the product away
    return r

def ladder(f):                           # Montgomery ladder: R1 = R0 * m throughout
    R0, R1 = m, m * m % N                # fault 2i hits the multiplication of step i,
    for i, bit in enumerate(bits):       # fault 2i + 1 its squaring
        if bit == "1":
            R0, R1 = R0 * R1 % N ^ (f == 2 * i), R1 * R1 % N ^ (f == 2 * i + 1)
        else:
            R0, R1 = R0 * R0 % N ^ (f == 2 * i + 1), R0 * R1 % N ^ (f == 2 * i)
    return R0, R1

read = "".join("0" if always_multiply(i) == good else "1" for i in range(len(bits)))
print(f"always-multiply: {len(bits)} runs read 1{read} = {int('1' + read, 2)}")
runs = [ladder(f) for f in range(2 * len(bits))]
right = [f for f, (R0, R1) in enumerate(runs) if R0 == good]
print(f"ladder: {len(runs)} runs, output still right for fault {right}")
print("check R1 == R0 * m refuses", sum(R1 != R0 * m % N for R0, R1 in runs), "runs")
```

```text id="safe-error-out"
always-multiply: 11 runs read 101011000001 = 2753
ladder: 22 runs, output still right for fault [21]
check R1 == R0 * m refuses 22 runs
```

Eleven faulted runs read the 12-bit exponent, whose leading bit is known to be 1. On the ladder, 21 of the 22 faults spread to the output, because both registers feed the next step. The exception is fault 21, the squaring in the last step: its result goes into $R_1$, which is discarded at the end, so a correct output reveals that the last bit is 1. The ladder's invariant closes that gap. At the end $R_1$ must equal $R_0 \cdot m$, and a device that checks it before release refuses all 22 faulty runs.

**Defences against safe errors.**

1. **No dummy operations.** Use a regular algorithm in which every result is used, such as the ladder, and check its invariant at the end.
2. **A different exponent in every run.** Exponent blinding signs with $d + k\,\varphi(N)$ for a fresh random $k$, which gives the same signature with different bits. A safe-error attack collects one bit per run of the same exponent, so the bits it reads from different runs no longer belong to one number. Blinding a 2048-bit exponent with a 64-bit $k$ lengthens it by 64 bits, about 3%.
3. **Infection instead of refusal.** If every detected fault produces a random-looking output, a fault in a dummy operation is still undetectable, so infection alone does not stop a C safe-error; it has to be combined with the first two.

<Quiz id="q5" />

<Quiz id="q6" />

## Invalid points on elliptic curves {#invalid-curve}

Elliptic-curve implementations have their own way to fail. Recall the [point-addition formulas](/public-key-operations-in-hardware#ecc) for $y^2 = x^3 + ax + b$: the slopes and the new coordinates use $a$ and the coordinates of the points, and never $b$. Give the code a point $(x, y)$ that is not on the curve, and it computes, without noticing, on the curve $y^2 = x^3 + ax + b'$ with $b' = y^2 - x^3 - ax$, the curve that does pass through the point. That curve can have a group order with small factors, where discrete logarithms are easy.

Biehl, Meyer and Müller (CRYPTO 2000) turned this into three fault attacks. In the first, the device accepts an input point the attacker chose off the curve. In the second, a fault corrupts the input point, for example a bit of a coordinate as it is loaded, and the attacker, who does not know which bit flipped, tries each candidate. In the third, the fault hits an intermediate point during the scalar multiplication, and the attacker works backwards from the output. Antipa, Brown, Menezes, Struik and Vanstone (PKC 2003) showed that the first case needs no fault at all against key agreement that skips checking the other party's public key. Ciet and Joye (Designs, Codes and Cryptography, 2005) extended the fault attacks to faults in the curve parameters themselves.

**A worked example.** Take the toy curve $y^2 = x^3 + x + 4$ over $\mathbb{F}_{97}$ from [the public-key chapter](/public-key-operations-in-hardware#ecc), whose 89 points form a group of prime order, with base point $G = (0, 2)$. A device holds the private key $d = 29$ and returns $dP$ for a point $P$, as a key-agreement device does.

1. A fault flips bit 2 of $y$ while $G$ is loaded, giving $P' = (0, 6)$. This point satisfies $6^2 = 0 + 0 + b'$ with $b' = 36$, so it lies on $y^2 = x^3 + x + 36$, where its order is 15. The device outputs $dP' = (0, 91)$.
2. The attacker computes $b'$ from the output as well (the output lies on the same curve), identifies the fault, and tries $jP'$ for $j = 0, 1, \ldots, 14$. The match is $j = 14$, so $d \equiv 14 \pmod{15}$.
3. A second fault flips bit 5 of $x$, giving $P' = (32, 2)$ on the curve with $b' = 87$, where its order is 16. The output gives $d \equiv 13 \pmod{16}$.
4. Since 15 and 16 are coprime, the Chinese remainder theorem gives one value of $d$ modulo 240, which is larger than the group order 89. It is $d = 29$.

The attacker made at most $15 + 16 = 31$ trials instead of searching the 89 possible keys, and the work depends on the small factors of the faulty curves' orders; the size of the real group does not enter. On a real 256-bit curve the same steps run with the Pohlig-Hellman algorithm over the small prime factors of each faulty curve's order.

![Left: a large ring of dots labelled the curve E, b = 4, 89 points, with G on it. Right: a small ring of 15 dots labelled the curve with b' = 36, with the faulty point P' = (0, 6) and the output 14 P' = (0, 91) marked on it. A lightning arrow from G to P' is labelled flip bit 2 of y. Below the right ring: 15 trials give d = 14 mod 15.](figures/invalid-curve.svg)

*Figure 5. A one-bit fault moves the computation from the 89-point curve to a curve where the faulty point has order 15.*

```python title="invalid_curve.py"
# A fault in the base point moves the scalar multiplication onto another curve.
from toycurve import G, O, a, add, mul, on_curve, p

d = 29                                   # the device's private key
def device(P, validate=False):           # returns d*P, as an ECDH device would
    if validate and not on_curve(P):
        return "refused"
    return mul(d, P)

def order(P):                            # smallest r with r*P = O
    R, r = P, 1
    while R is not O:
        R, r = add(R, P), r + 1
    return r

residues = []
for P in ((G[0], G[1] ^ 0b100), (G[0] ^ 0b100000, G[1])):  # two single-bit faults
    Q = device(P)
    b = (P[1] ** 2 - P[0] ** 3 - a * P[0]) % p          # the curve P really lies on
    r = order(P)
    j = next(j for j in range(r) if mul(j, P) == Q)     # at most r trials
    residues.append((j, r))
    print(f"faulty P = {P} on b' = {b}, order {r}: d*P = {Q}, so d = {j} mod {r}")
d_found = next(x for x in range(1, 240) if all(x % r == j for j, r in residues))
print("CRT gives d =", d_found, "| with validation:", device((0, 6), validate=True))
```

```text id="invalid-curve-out"
faulty P = (0, 6) on b' = 36, order 15: d*P = (0, 91), so d = 14 mod 15
faulty P = (32, 2) on b' = 87, order 16: d*P = (59, 51), so d = 13 mod 16
CRT gives d = 29 | with validation: refused
```

<details><summary>Full program: the toy-curve module</summary>

```python title="toycurve.py"
# The toy curve y^2 = x^3 + x + 4 over F_97. It has 89 points (a prime), so every
# point except O generates the whole group. Far too small to be secure.
p, a, b = 97, 1, 4
n = 89                                  # number of points, a prime
G = (0, 2)                              # base point
O = None                                # the point at infinity

def on_curve(P):
    return P is O or (P[1] ** 2 - P[0] ** 3 - a * P[0] - b) % p == 0

def add(P, Q):                          # chord-and-tangent addition
    if P is O:
        return Q
    if Q is O:
        return P
    if P[0] == Q[0] and (P[1] + Q[1]) % p == 0:
        return O                        # P + (-P) = O
    if P == Q:                          # doubling: slope of the tangent
        lam = (3 * P[0] ** 2 + a) * pow(2 * P[1], -1, p) % p
    else:                               # addition: slope of the chord
        lam = (Q[1] - P[1]) * pow(Q[0] - P[0], -1, p) % p
    x = (lam * lam - P[0] - Q[0]) % p
    return (x, (lam * (P[0] - x) - P[1]) % p)

def mul(k, P):                          # k*P with the Montgomery ladder
    R0, R1 = O, P
    for bit in bin(k)[2:]:
        if bit == "1":
            R0, R1 = add(R0, R1), add(R1, R1)
        else:
            R0, R1 = add(R0, R0), add(R0, R1)
    return R0
```

</details>

<Quiz id="q7" />

## Point validation and other curve defences {#ecc-defences}

The defence is to check that points are on the right curve, and the question is when.

1. **Validate the input.** Before a scalar multiplication, check $y^2 \equiv x^3 + ax + b \pmod p$ and that the coordinates are below $p$. On curves whose group has a cofactor, also check that the point lies in the prime-order subgroup. NIST's key-agreement recommendation, SP 800-56A, requires this validation of the other party's public key, which stops the fault-free attack of Antipa et al. The check costs a handful of field multiplications, negligible next to a scalar multiplication.
2. **Validate the output.** A fault can strike after the input check, in the register that holds the point during the computation. The output then lies on the faulty curve, and checking it catches the fault: the toy output $(0, 91)$ gives $91^2 \bmod 97 = 36$, while $0^3 + 0 + 4 = 4$, so the device refuses to release it.
3. **Protect the parameters.** The curve constants $p$, $a$, $b$ and the base point live in memory and can be faulted too. Devices keep a checksum of them and recheck it before use, which answers the parameter faults of Ciet and Joye.
4. **Use formulas or curves that resist the move.** Many implementations compute with the $x$-coordinate alone on a Montgomery ladder. An invalid $x$ then lands on the curve itself or on its quadratic twist, and curves such as Curve25519 were chosen so that both have large prime-order subgroups.

The same lesson applies to signatures. [Deterministic ECDSA](/public-key-operations-in-hardware#ecdsa) uses the same nonce whenever it signs the same message, so a correct and a faulty signature of one message, with the fault in the right place, reproduce the reused-nonce attack of that chapter. Poddebniak, Somorovsky, Schinzel, Lochter and Rösler (IEEE EuroS&P 2018) and Ambrose, Bos, Fay, Joye, Lochter and Murray (CT-RSA 2018) showed this on deterministic ECDSA and EdDSA. Checking the signature before release, or mixing fresh randomness into the nonce, closes this gap.

> [!DEEPER] Going deeper
> **Twists and $x$-only ladders.** For $y^2 = x^3 + ax + b$ over $\mathbb{F}_p$, every $x$ either gives points on the curve or on its quadratic twist $d y^2 = x^3 + ax + b$ for a non-square $d$, and the two group orders add up to $2p + 2$. An $x$-only ladder never looks at $y$, so it cannot tell which of the two curves it is working on, and an invalid input or a fault in $x$ moves the computation to the twist. Bernstein designed Curve25519 (PKC 2006) so that the curve and its twist both have a large prime-order subgroup, which bounds what a twist attack learns. A twist-secure curve still needs the output check against faults during the computation, which can land anywhere.
>
> **Sign-change faults.** Blömer, Otto and Seifert (FDTC 2006) showed that a fault which changes only the sign of an intermediate point, replacing $(x, y)$ by $(x, -y)$, keeps the point on the curve and therefore passes point validation, yet still leaks key bits from the faulty outputs. Their defence carries Shamir's idea over to curves: compute in a larger group that contains the real one, and compare the result against a small extra group before release.

<Quiz id="q8" />

## How the defences are evaluated {#evaluation}

A fault countermeasure is evaluated in the same three ways as the rest of this part. First, by simulation: the campaign above, 60 single-bit faults in the $p$ half, produced 60 signatures that factor the modulus without the check and none that pass the check with $e$. Real evaluations run the same experiment on the RTL or on an instruction-level model of the implementation, with every location, time and effect of the chosen fault model ([evaluating fault resistance before silicon](/fault-simulation-emulation-and-formal-analysis)). Second, by physical campaigns on the device, where the result is a rate of exploitable outputs with a confidence interval, as [fault campaign statistics](/fault-campaign-statistics) explains. Third, by formal arguments, which prove that no fault of a stated multiplicity yields an exploitable output, as Rauzy and Guilley did for the CRT-RSA checks.

Each method states its fault model, and the model decides the result. A countermeasure that passes every single-fault campaign has said nothing about two faults, and a test that faults only the exponentiation has not tested the recombination. A public-key fault evaluation therefore lists, for each output the device can produce, including a refusal, what an attacker learns from it.

## A last exercise {#exercise}

A device signs the message $m = 42$ with the toy key, using CRT. Its output is the faulty signature $s' = 2272$. Find the factorisation of $N = 3233$, and say which half was hit.

> [!SOLUTION] Show solution
>
> 1. Raise the faulty signature to the public exponent: $2272^{17} \bmod 3233 = 652$.
>
> 2. Subtract the message: $652 - 42 = 610$.
>
> 3. Run Euclid's algorithm on $3233$ and $610$:
>
>    $$
>    \begin{aligned}
>    3233 &= 5 \cdot 610 + 183,\\
>    610 &= 3 \cdot 183 + 61,\\
>    183 &= 3 \cdot 61 + 0.
>    \end{aligned}
>    $$
>
>    So $\gcd(610, 3233) = 61 = p$ and $q = 3233 / 61 = 53$.
>
> 4. The gcd is the prime whose half was correct. Here it is $p$, so $s'$ is right modulo 61 and the fault hit the half modulo $q = 53$. The correct signature is 3065, and indeed $2272 \equiv 3065 \pmod{61}$, both being 15.

The next chapter leaves the glitching bench. [Rowhammer](/rowhammer-mechanism#disturbance) produces bit flips in DRAM from software alone, by reading memory rows over and over, and the faults it causes in neighbouring rows can corrupt keys and page tables much as the glitches of this chapter corrupt a CRT half.

## Sources {#sources}

- Boneh, DeMillo and Lipton, "On the Importance of Checking Cryptographic Protocols for Faults", EUROCRYPT 1997; journal version "On the Importance of Eliminating Errors in Cryptographic Computations", *Journal of Cryptology*, 2001.
- Joye, Lenstra and Quisquater, "Chinese Remaindering Based Cryptosystems in the Presence of Faults", *Journal of Cryptology*, 1999 (includes Lenstra's single-signature observation).
- Bao, Deng, Han, Jeng, Narasimhalu and Ngair, "Breaking Public Key Cryptosystems on Tamper Resistant Devices in the Presence of Transient Faults", Security Protocols workshop 1997.
- Shamir, "Method and Apparatus for Protecting Public Key Schemes from Timing and Fault Attacks", US patent 5,991,415, 1999.
- Aumüller, Bier, Fischer, Hofreiter and Seifert, "Fault Attacks on RSA with CRT: Concrete Results and Practical Countermeasures", CHES 2002.
- Rauzy and Guilley, "Countermeasures Against High-Order Fault-Injection Attacks on CRT-RSA", FDTC 2014.
- Yen and Joye, "Checking Before Output May Not Be Enough Against Fault-Based Cryptanalysis", *IEEE Transactions on Computers*, 2000.
- Yen, Kim, Lim and Moon, "A Countermeasure against One Physical Cryptanalysis May Benefit Another Attack", ICISC 2001.
- Biehl, Meyer and Müller, "Differential Fault Attacks on Elliptic Curve Cryptosystems", CRYPTO 2000.
- Antipa, Brown, Menezes, Struik and Vanstone, "Validation of Elliptic Curve Public Keys", PKC 2003.
- Ciet and Joye, "Elliptic Curve Cryptosystems in the Presence of Permanent and Transient Faults", *Designs, Codes and Cryptography*, 2005.
- Poddebniak, Somorovsky, Schinzel, Lochter and Rösler, "Attacking Deterministic Signature Schemes using Fault Attacks", IEEE EuroS&P 2018.
- Ambrose, Bos, Fay, Joye, Lochter and Murray, "Differential Attacks on Deterministic Signatures", CT-RSA 2018.
- Coron, Joux, Kizhvatov, Naccache and Paillier, "Fault Attacks on RSA Signatures with Partially Unknown Messages", CHES 2009.
- Murdock, Oswald, Garcia, Van Bulck, Gruss and Piessens, "Plundervolt: Software-based Fault Injection Attacks against Intel SGX", IEEE S&P 2020.
- Blömer, Otto and Seifert, "Sign Change Fault Attacks on Elliptic Curve Cryptosystems", FDTC 2006.
- Bernstein, "Curve25519: New Diffie-Hellman Speed Records", PKC 2006.
- Moriarty, Kaliski, Jonsson and Rusch, RFC 8017, "PKCS #1: RSA Cryptography Specifications", 2016.
- NIST SP 800-56A Revision 3, "Recommendation for Pair-Wise Key-Establishment Schemes Using Discrete Logarithm Cryptography", 2018.
