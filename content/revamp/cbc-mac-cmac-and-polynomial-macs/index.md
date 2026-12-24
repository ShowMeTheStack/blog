---
title: "CBC-MAC, CMAC and Polynomial MACs"
slug: "cbc-mac-cmac-and-polynomial-macs"
date: "2026-12-24"
updated: "2026-12-24"
description: "MACs built from a block cipher (CBC-MAC, its forgery for messages of different lengths, EMAC, XCBC, CMAC and PMAC) and MACs built from universal hashing (Wegman-Carter, Poly1305, GHASH), with the birthday limit and the damage a repeated nonce does."
tags: [cryptography, mac, cbc-mac, cmac, pmac, universal-hashing, wegman-carter, poly1305, ghash, siphash]
series: "cryptography"
series_order: 29
teaches: [cbc-mac, cbc-mac-variable-length-forgery, emac, xcbc, cmac, cmac-subkeys, pmac, block-cipher-mac-birthday-bound, universal-hash-family, axu-hash, polynomial-hash, wegman-carter-mac, poly1305-one-time-security, polynomial-mac-nonce-reuse, vmac, siphash]
mentions: [hmac, cbc-mode, aes, gf-2-128, ghash, poly1305, aes-siv, birthday-bound, prf, euf-cma, tls-1-3]
prerequisites: [macs-and-hmac, ecb-cbc-and-classical-modes, finite-fields, aes-gcm-and-chacha20-poly1305]
merged_from: []
---

The [previous chapter](/macs-and-hmac) built a MAC from a hash function. This chapter builds MACs from the two other tools that a cryptographic library already holds: a block cipher, and arithmetic in a finite field. The block-cipher family starts with CBC-MAC, which is secure only when every message has the same length, and ends with CMAC, the standard repair, and PMAC, which can use many processors at once. The second family pairs a fast keyed polynomial, called a universal hash, with one call to a pseudorandom function. Poly1305 and GHASH, the tag functions inside the two AEADs of [an earlier chapter](/aes-gcm-and-chacha20-poly1305), belong to it.

The Python programs are small models written for learning and checked against published test vectors; real systems should use a vetted cryptographic library.

## CBC-MAC: one block cipher, chained {#cbc-mac}

A smart card or a sensor that already carries AES would rather not carry a hash function as well, just to authenticate its messages. The oldest answer is to run the block cipher in a chain, much as [CBC encryption](/ecb-cbc-and-classical-modes#cbc) does, and keep only the last block. Bellare, Kilian and Rogaway gave the first proof of its security at CRYPTO 1994, in a paper whose journal version appeared in 2000.

> [!DEFINITION] CBC-MAC
> Fix a block cipher $E_k$ that works on $n$-bit blocks, and write the message as $m = m_1 \| m_2 \| \cdots \| m_\ell$, a whole number of blocks. Start from $t_0 = 0^n$ and compute
> $$
> t_i = E_k(m_i \oplus t_{i-1}) \quad\text{for } i = 1, \dots, \ell .
> $$
> The tag is the last value, $t_\ell$.

![Three message blocks m1, m2, m3 in a row. Each passes through an XOR circle into a box E sub k. The first XOR also takes the all-zero block from the left; each later XOR takes the previous box's output, labelled t1 and t2, by a wire that runs down, across and up. The last output t3 goes down into a green box labelled tag = t3. A note under the drawing says t1 and t2 stay inside and only t3 is released.](figures/cbc-mac.svg)

*Figure 1. CBC-MAC on three blocks. The chaining values stay inside; the last one is the tag.*

With AES, $n = 128$, so a 64-byte message is four blocks, costs four cipher calls and gets a 16-byte tag.

The chain is the one CBC encryption uses, with two changes, and both matter for security.

1. **The starting value is fixed at zero.** CBC encryption needs a fresh random IV, but a MAC is deterministic. If a sender chose a random IV and sent it with the tag, an attacker could XOR any difference $\Delta$ into both the IV and the first block, since $E_k((m_1 \oplus \Delta) \oplus (\mathrm{IV} \oplus \Delta)) = E_k(m_1 \oplus \mathrm{IV})$. The tag would stay valid for a message the sender never wrote.
2. **Only the last output is released.** CBC encryption publishes every $t_i$ as ciphertext. A MAC that did the same would hand out forgeries: the value $t_1$ released while tagging $m_1 \| m_2$ is exactly the tag of the one-block message $m_1$.

<Quiz id="q1" />

## Secure when every message has the same length {#fixed-length}

The positive result needs one restriction: the length $\ell$, in blocks, is fixed in advance and the same for every message. Under that restriction CBC-MAC is as good as its cipher.

> [!THEOREM] CBC-MAC for a fixed length
> If $E$ is a secure pseudorandom permutation, CBC-MAC restricted to messages of exactly $\ell$ blocks is EUF-CMA secure: a forger that makes $q$ tagging queries succeeds with advantage at most
> $$
> \mathrm{Adv}^{\mathrm{PRP}}_E(B) + \frac{q^2 \ell^2}{2^n} ,
> $$
> where $B$ is an adversary against the cipher that runs in about the same time.

The first term is the price of the cipher not being truly random. The second is a birthday term: the $q$ messages push $q\ell$ inputs through the cipher, and things go wrong only if two of those inputs collide. Take AES, messages of 4 KiB (256 blocks, so $\ell = 2^8$) and $q = 2^{32}$ messages under one key:

$$
\frac{q^2 \ell^2}{2^{128}} = \frac{2^{64} \cdot 2^{16}}{2^{128}} = 2^{-48} .
$$

> [!PROOF]
> 1. Replace $E_k$ by a truly random permutation. Any change in the forger's success is an attack on the cipher, which costs at most $\mathrm{Adv}^{\mathrm{PRP}}_E(B)$.
> 2. With a random permutation, CBC-MAC on $\ell$-block inputs behaves as a random function unless two of the $q\ell$ cipher inputs met during the queries are equal. By the [birthday bound](/probability-for-cryptographers#birthday), that happens with probability at most about $\frac{(q\ell)^2}{2^n}$. Fixing the length matters here: no queried message can be a prefix of another, so a shared chaining value can only come from such a collision.
> 3. A random function is a secure MAC, because the tag of a message never queried is uniform and a forger can only guess it. This is the PRF-to-MAC step of the [previous chapter](/macs-and-hmac).

## A forgery when lengths vary {#forgery}

Remove the restriction and CBC-MAC breaks in two queries. The attacker asks for the tags of two one-block messages:

$$
\begin{aligned}
t_1 &= E_k(a) ,\\
t_2 &= E_k(b) .
\end{aligned}
$$

Then it builds the two-block message $m^* = a \,\|\, (b \oplus t_1)$, which it never asked about, and claims the tag $t_2$. The receiver checks by running the chain:

$$
\begin{aligned}
\text{block 1:}\quad & E_k(a \oplus 0^n) = t_1 ,\\
\text{block 2:}\quad & E_k\bigl((b \oplus t_1) \oplus t_1\bigr) = E_k(b) = t_2 .
\end{aligned}
$$

The pair $(m^*, t_2)$ is accepted. The tag of $a$ is also the chaining value after block $a$ in any longer message, so a published tag lets the attacker continue the chain without the key. The program below performs this attack on AES with two sensor readings.

```python title="cbc_forgery.py"
# Raw CBC-MAC with AES-128, and the forgery that splices two tags together.
from aes import aes128, xor


def cbc_mac(key, msg):                   # msg is a whole number of 16-byte blocks
    t = bytes(16)                        # the fixed all-zero starting value
    for i in range(0, len(msg), 16):
        t = aes128(key, xor(t, msg[i:i + 16]))
    return t                             # only the last output is released


key = bytes.fromhex("000102030405060708090a0b0c0d0e0f")
a = b"temperature=21.5"                  # two one-block messages that the
b = b"humidity = 48.0%"                  # sender tags in the normal way
t1, t2 = cbc_mac(key, a), cbc_mac(key, b)
forged = a + xor(b, t1)                  # two blocks, never tagged by the sender
print("t1 =", t1.hex())
print("t2 =", t2.hex())
print("blocks in forged message:", len(forged) // 16)
print("its tag:", cbc_mac(key, forged).hex())
print("forgery accepted:", cbc_mac(key, forged) == t2)
```

```text id="cbc-out"
t1 = 33a75a1f8d054bdd114c49c810462b7c
t2 = 1ca61e71d0ddaec9f60ea48402c489c3
blocks in forged message: 2
its tag: 1ca61e71d0ddaec9f60ea48402c489c3
forgery accepted: True
```

The second block of the forged message looks like random bytes. That rarely saves a protocol: many messages carry binary fields, and the attacker can also choose $b$ so that $b \oplus t_1$ lands where it likes, since it learns $t_1$ before choosing $b$.

The programs in this chapter share a short AES, built from the steps of the [AES chapter](/aes-rijndael) and checked against the example in the standard.

<details><summary>Full program: the AES used by these programs</summary>

```python title="aes.py"
# AES-128 encryption of one block (FIPS 197), plus XOR of two blocks.
# Written for learning; real systems use a vetted library.
def xtime(a):                            # multiply by x in GF(2^8)
    return ((a << 1) ^ 0x11B) if a & 0x80 else a << 1


def gmul(a, b):                          # multiply in GF(2^8)
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def sbox_entry(x):                       # inverse, then the affine map
    inv = next((y for y in range(1, 256) if gmul(x, y) == 1), 0)
    s = inv
    for i in range(1, 5):
        s ^= ((inv << i) | (inv >> (8 - i))) & 0xFF
    return s ^ 0x63


SBOX = [sbox_entry(x) for x in range(256)]


def round_keys(key):
    w = [list(key[i:i + 4]) for i in range(0, 16, 4)]
    rcon = 1
    for i in range(4, 44):
        t = list(w[i - 1])
        if i % 4 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = xtime(rcon)
        w.append([a ^ b for a, b in zip(w[i - 4], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(11)]


def mix(c):                              # MixColumns on one column
    return [gmul(c[i], 2) ^ gmul(c[(i + 1) % 4], 3) ^ c[(i + 2) % 4] ^ c[(i + 3) % 4]
            for i in range(4)]


def aes128(key, block):
    rk = round_keys(key)
    s = [a ^ b for a, b in zip(block, rk[0])]
    for rnd in range(1, 11):
        s = [SBOX[b] for b in s]                             # SubBytes
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]   # ShiftRows
        if rnd < 10:
            s = sum((mix(s[c:c + 4]) for c in range(0, 16, 4)), [])
        s = [a ^ b for a, b in zip(s, rk[rnd])]              # AddRoundKey
    return bytes(s)


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


if __name__ == "__main__":
    key = bytes(range(16))
    pt = bytes.fromhex("00112233445566778899aabbccddeeff")
    ct = aes128(key, pt).hex()
    print("AES-128:", ct)
    print("FIPS 197 example matches:", ct == "69c4e0d86a7b0430d8cdb78070b4c55a")
```

```text id="aes-out"
AES-128: 69c4e0d86a7b0430d8cdb78070b4c55a
FIPS 197 example matches: True
```

</details>

<Quiz id="q2" />

## Repairs: a length block, EMAC and XCBC {#repairs}

The attack used a published tag as the chaining value of a longer message. Every repair breaks that link.

**Prepend the length.** If the first block encodes the message length, messages of different lengths start differently and none is a prefix of another. This is provably secure, but the sender must know the length before it starts, which fails for streamed data. Appending the length at the end instead does not work: forgeries of a similar splicing kind remain.

**EMAC** encrypts the CBC-MAC output once more under a second, independent key:

$$
t = E_{k_2}\bigl(\text{CBC-MAC}_{k_1}(m)\bigr) .
$$

A published tag is now the image of a chaining value under $E_{k_2}$, which the attacker cannot invert, so it no longer helps to continue the chain. EMAC is provably secure for messages of any length. It costs one extra cipher call per message and a second key.

**XCBC**, by Black and Rogaway (CRYPTO 2000, journal version 2005), removes the extra call. It uses three keys: $k_1$ drives the chain, and before the last cipher call the final block is XORed with $k_2$ if it was complete or with $k_3$ if it had to be padded. The masked last block plays the role of EMAC's second encryption at no extra cost.

## CMAC: one key, two derived subkeys {#cmac}

Three independent keys are awkward to manage. Iwata and Kurosawa (OMAC, FSE 2003) showed that the two masking keys can be derived from the cipher key, and NIST standardised that design as CMAC in SP 800-38B in 2005; RFC 4493 specifies AES-CMAC with test vectors.

**Subkeys.** Encrypt the zero block, $L = E_k(0^n)$, and multiply by $x$ twice in the field $GF(2^{128})$ built from the polynomial $x^{128} + x^7 + x^2 + x + 1$ (the [finite-fields chapter](/finite-fields#binary-fields) builds such fields):

$$
k_1 = L \cdot x , \qquad k_2 = L \cdot x^2 .
$$

Multiplying by $x$ is called **doubling**: shift the 128-bit string left by one bit, and if a 1 fell off the top, XOR the constant 0x87 into the low byte. The constant comes from reducing: $x^{128}$ equals $x^7 + x^2 + x + 1$ in this field, and the bits 7, 2, 1 and 0 make the byte `1000 0111`, which is 0x87 in hexadecimal. AES's own `xtime` does the same in $GF(2^8)$, where the constant is 0x1B because $x^8 = x^4 + x^3 + x + 1$ there. The subkeys are computed once per key, at the cost of one cipher call and a few shifts.

With the key of the RFC 4493 examples, $L$ is `7df76b0c1ab899b33e42f047b91b546f`. Its top bit is 0 (the first hex digit is 7), so $k_1$ is the plain shift, `fbeed618357133667c85e08f7236a8de`. The top bit of $k_1$ is 1, so its shift loses a bit and needs the constant: the low byte `de` shifts to `bc`, and `bc` XOR `87` is `3b`, giving $k_2$ = `f7ddac306ae266ccf90bc11ee46d513b`.

**The last block.** CMAC runs CBC-MAC with one change before the final cipher call:

- if the last block is complete, XOR it with $k_1$;
- if it is short (or the message is empty), append a 1 bit and then 0 bits up to $n$ bits, and XOR it with $k_2$.

![Top row: a box L = E sub k of 0, an arrow to k1 = L times x, an arrow to k2 = L times x squared, and the note "double: shift left; if a 1 fell off, XOR 0x87". Below, a two-block message. Block m1 goes straight into a box E sub k. The last block goes into an XOR that also takes "k1 or k2" from the right, then into a second XOR that takes the output of the first E sub k from the left, then into a second E sub k whose output is the tag. Two notes at the bottom say: full last block, XOR k1; short last block, append 1 then 0s, then XOR k2.](figures/cmac.svg)

*Figure 2. CMAC: subkeys from $L = E_k(0)$, and the subkey XORed into the last block.*

The core of the program follows; it reproduces all four AES-CMAC examples of RFC 4493, for messages of 0, 16, 40 and 64 bytes.

```python id="cmac-core"
def dbl(x):                              # multiply by x in GF(2^128)
    v = int.from_bytes(x, "big") << 1
    if v >> 128:                         # a 1 fell off the top: reduce
        v ^= (1 << 128) | 0x87
    return v.to_bytes(16, "big")


def cmac(key, msg):
    k1 = dbl(aes128(key, bytes(16)))     # L = E_k(0), k1 = 2L, k2 = 4L
    k2 = dbl(k1)
    n = max(1, -(-len(msg) // 16))       # blocks, counting an empty message as one
    last = msg[16 * (n - 1):]
    if len(last) == 16:
        last = xor(last, k1)             # complete last block
    else:
        last = xor(last + b"\x80" + bytes(15 - len(last)), k2)
    t = bytes(16)
    for i in range(n - 1):
        t = aes128(key, xor(t, msg[16 * i:16 * i + 16]))
    return aes128(key, xor(t, last)), k1, k2
```

```text id="cmac-out"
 0 bytes: bb1d6929e95937287fa37d129b756746  RFC 4493: True
16 bytes: 070a16b46b4d4144f79bdd9dd04a287c  RFC 4493: True
40 bytes: dfa66747de9ae63030ca32611497c827  RFC 4493: True
64 bytes: 51f0bebf7e3b9d92fc49741779363cfe  RFC 4493: True
L  = 7df76b0c1ab899b33e42f047b91b546f
k1 = fbeed618357133667c85e08f7236a8de
k2 = f7ddac306ae266ccf90bc11ee46d513b
```

<details><summary>Full program</summary>

```python title="cmac.py"
# AES-CMAC (NIST SP 800-38B), checked against the four examples of RFC 4493.
from aes import aes128, xor


def dbl(x):                              # multiply by x in GF(2^128)
    v = int.from_bytes(x, "big") << 1
    if v >> 128:                         # a 1 fell off the top: reduce
        v ^= (1 << 128) | 0x87
    return v.to_bytes(16, "big")


def cmac(key, msg):
    k1 = dbl(aes128(key, bytes(16)))     # L = E_k(0), k1 = 2L, k2 = 4L
    k2 = dbl(k1)
    n = max(1, -(-len(msg) // 16))       # blocks, counting an empty message as one
    last = msg[16 * (n - 1):]
    if len(last) == 16:
        last = xor(last, k1)             # complete last block
    else:
        last = xor(last + b"\x80" + bytes(15 - len(last)), k2)
    t = bytes(16)
    for i in range(n - 1):
        t = aes128(key, xor(t, msg[16 * i:16 * i + 16]))
    return aes128(key, xor(t, last)), k1, k2


key = bytes.fromhex("2b7e151628aed2a6abf7158809cf4f3c")
msg = bytes.fromhex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
                    "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710")
rfc = {0: "bb1d6929e95937287fa37d129b756746", 16: "070a16b46b4d4144f79bdd9dd04a287c",
       40: "dfa66747de9ae63030ca32611497c827", 64: "51f0bebf7e3b9d92fc49741779363cfe"}
for n, want in rfc.items():
    tag, k1, k2 = cmac(key, msg[:n])
    print(f"{n:2d} bytes: {tag.hex()}  RFC 4493: {tag.hex() == want}")
print("L  =", aes128(key, bytes(16)).hex())
print("k1 =", k1.hex())
print("k2 =", k2.hex())
```

</details>

**Why the subkeys work.** In the forgery, the tag of $a$ was also the chaining value after $a$ in a longer message. Under CMAC the tag of the one-block message $a$ is $E_k(a \oplus k_1)$, while the chaining value after $a$ in a longer message is $E_k(a)$. The two are unrelated to anyone who does not know $k_1$, so a published tag no longer continues any chain. Two different subkeys are needed because of padding. The short block `ab` pads to `ab 80 00 ... 00`, which is also a perfectly good complete block. With a single subkey those two different messages would get the same tag; with $k_1$ for one and $k_2$ for the other they do not.

> [!THEOREM] Security of CMAC
> If $E$ is a secure pseudorandom permutation, CMAC is EUF-CMA secure on messages of every length, and a forger's advantage is at most
> $$
> \mathrm{Adv}^{\mathrm{PRP}}_E + \frac{q^2 \ell^2}{2^n} ,
> $$
> where $\ell$ is now the maximum message length in blocks.

<Quiz id="q3" />

## Where CMAC is used, and when to pick HMAC {#cmac-in-practice}

AES-CMAC authenticates EMV payment-card messages and is approved for US federal use through SP 800-38B. Wi-Fi uses it to protect management frames (IEEE 802.11w, part of WPA2 and WPA3), Bluetooth Low Energy builds its pairing functions on it, and [AES-SIV](/nonce-misuse-resistance#aes-siv) uses it as the PRF that makes nonce reuse survivable.

The choice between CMAC and [HMAC](/macs-and-hmac) is mostly about what is already there and how much traffic one key will see.

- A device that has AES, perhaps in hardware, and no hash function gets CMAC for almost nothing. A system that already uses SHA-2 gets HMAC-SHA256 just as cheaply.
- Every block-cipher MAC meets a birthday limit at about $2^{n/2}$ messages, which for AES is $2^{64}$. HMAC-SHA256's internal state is 256 bits, so its limit is about $2^{128}$. For very high volumes under one key, HMAC has the larger margin.

## PMAC: a MAC that runs in parallel {#pmac}

CBC-MAC and CMAC are sequential: block $i$ cannot start until block $i - 1$ has left the cipher. Black and Rogaway's PMAC (EUROCRYPT 2002) removes the chain.

PMAC starts from $L = E_k(0^n)$ and gives each block position $i$ its own **offset** $\Delta_i$, a multiple of $L$ in $GF(2^n)$. The offsets follow a Gray-code order, so each one is the previous one XOR a single precomputed value $L \cdot x^{j}$, where $j$ is the number of trailing zero bits of $i$; an offset costs one XOR. Then:

1. every block but the last is enciphered with its offset, $c_i = E_k(m_i \oplus \Delta_i)$, for $i < \ell$;
2. the results are XORed together, $\sigma = c_1 \oplus c_2 \oplus \cdots \oplus c_{\ell-1}$;
3. the last block is not enciphered on its own. A complete last block is XORed into $\sigma$ together with $L \cdot x^{-1}$; a short one is padded (a 1 bit, then 0 bits) and XORed into $\sigma$;
4. one final call, $E_k$ of that value, gives the tag.

![Four blocks m1 to m4 in a row. Blocks m1, m2 and m3 each go through an XOR circle that takes an offset Delta1, Delta2, Delta3 from the left, then into a box E sub k. The three boxes sit inside one dashed rectangle. Their outputs run diagonally into one XOR circle labelled sigma. A wire carries sigma right to a second XOR circle, which also takes m4 from above and L times x to the minus one from the right. That XOR feeds a final E sub k, whose output is the tag. A note on the left says the dashed box holds calls that can run at the same time.](figures/pmac.svg)

*Figure 3. PMAC on four blocks with a complete last block. The calls in the dashed box are independent of each other.*

**Parallelism.** The block calls depend only on the key, the block and its position. With $p$ processors, an $\ell$-block message needs $\lceil \ell/p \rceil + 2$ cipher calls one after another (one for $L$, $\lceil \ell/p \rceil$ rounds of parallel calls, one final call), where CBC-MAC needs $\ell$. For $\ell = 64$ and $p = 8$ that is $8 + 2 = 10$ steps instead of 64.

**Incremental updates.** XOR does not care about order, so changing block $j$ to $m_j'$ changes $\sigma$ by two terms:

$$
\begin{aligned}
\sigma' = \sigma &\oplus E_k(m_j \oplus \Delta_j)\\
&\oplus E_k(m_j' \oplus \Delta_j) .
\end{aligned}
$$

The new tag is one final call on $\sigma'$ and the last block: three cipher calls whatever the message length, provided $\sigma$ is kept (secret) next to the data. CBC-MAC must redo every block from $j$ to the end. An authenticated file system that rewrites one block of a large file sees the difference. The program in the box below checks the update against a full recomputation for a 64-block message: tagging takes 65 calls, updating block 11 takes 3, and CBC-MAC would need 54.

<details><summary>Full program: a simplified PMAC and an in-place update</summary>

```python title="pmac.py"
# A simplified PMAC (after Black and Rogaway) for messages of whole blocks:
# offsets from L = E_k(0), one parallel layer of cipher calls, one final call.
# Then block j is changed in place, and the tag is updated with three calls.
from aes import aes128, xor

calls = 0


def E(key, x):                               # AES-128, counting the calls
    global calls
    calls += 1
    return aes128(key, x)


def dbl(x):                                  # times x in GF(2^128)
    v = int.from_bytes(x, "big") << 1
    return (v ^ ((1 << 128) | 0x87) if v >> 128 else v).to_bytes(16, "big")


def half(x):                                 # times x^(-1) in GF(2^128)
    v = int.from_bytes(x, "big")
    return ((v ^ ((1 << 128) | 0x87)) >> 1 if v & 1 else v >> 1).to_bytes(16, "big")


def offsets(L, n):                           # Delta_i = Delta_(i-1) xor L * x^ntz(i)
    powers, d, out = [L], bytes(16), []
    for _ in range(n.bit_length()):
        powers.append(dbl(powers[-1]))
    for i in range(1, n + 1):
        d = xor(d, powers[(i & -i).bit_length() - 1])
        out.append(d)
    return out


def sigma_of(key, blocks, deltas):           # the parallel layer: every block but the last
    s = bytes(16)
    for m, d in zip(blocks[:-1], deltas):
        s = xor(s, E(key, xor(m, d)))
    return s


def finish(key, s, last, L):                 # full last block: no cipher call on it
    return E(key, xor(xor(s, last), half(L)))


key = bytes.fromhex("000102030405060708090a0b0c0d0e0f")
blocks = [i.to_bytes(16, "big") for i in range(64)]
L = E(key, bytes(16))
deltas = offsets(L, len(blocks) - 1)
s = sigma_of(key, blocks, deltas)
tag = finish(key, s, blocks[-1], L)
print("cipher calls for 64 blocks:", calls)

j, new = 10, b"a changed block!"             # block number j + 1, counting from 1
calls = 0
s = xor(s, xor(E(key, xor(blocks[j], deltas[j])), E(key, xor(new, deltas[j]))))
blocks[j] = new
tag_updated = finish(key, s, blocks[-1], L)
print("cipher calls for the update:", calls)
calls = 0
tag_full = finish(key, sigma_of(key, blocks, deltas), blocks[-1], L)
print("updated tag equals full recomputation:", tag_updated == tag_full,
      "(" + str(calls) + " calls)")
print("CBC-MAC would redo blocks", j + 1, "to", len(blocks), "=", len(blocks) - j, "calls")
```

```text id="pmac-out"
cipher calls for 64 blocks: 65
cipher calls for the update: 3
updated tag equals full recomputation: True (64 calls)
CBC-MAC would redo blocks 11 to 64 = 54 calls
```

</details>

**Security.** PMAC is a secure PRF for messages of any length, with advantage at most $\epsilon_{\mathrm{PRP}} + q^2\ell/2^n$. The bound grows with $\ell$ where CMAC's grows with $\ell^2$, so long messages hurt PMAC less. Because the final encryption makes the tag a deterministic function of the message, PMAC is also strongly unforgeable: there is only one valid tag per message.

<Quiz id="q4" />

## Four block-cipher MACs and the birthday barrier {#birthday-barrier}

| MAC | Keys | Message lengths | Cipher calls in a row for $\ell$ blocks | Cost of changing one block |
|---|---|---|---|---|
| CBC-MAC | 1 | one fixed length | $\ell$ | redo the chain from that block |
| EMAC | 2 | any | $\ell + 1$ | redo the chain from that block |
| CMAC | 1 | any | $\ell$, after $L$ once per key | redo the chain from that block |
| PMAC | 1 | any | $\lceil \ell/p \rceil + 2$ on $p$ processors | three calls |

All four share a ceiling. An $n$-bit internal state can take only $2^n$ values, so after about $2^{n/2}$ messages two of them collide inside the chain. For CMAC the attack is concrete. The attacker asks for the tags of many different two-block messages $a = a_1 \| a_2$. The chaining value after $a$ is $E_k(E_k(a_1) \oplus a_2)$. Different pairs $(a_1, a_2)$ can give the same value, so such values collide after about $2^{n/2}$ queries. (With one-block messages no collision is possible, because $E_k$ is a permutation.) Write $u = E_k(a_1) \oplus a_2$. The tag of $a$ is $E_k(u \oplus k_1)$, and $E_k$ is a permutation, so two equal tags mean equal values of $u$, and hence equal chaining values $E_k(u)$ after $a$ and $a'$. From then on $a \| y$ and $a' \| y$ have the same tag for every $y$, and one query on $a \| y$ forges $a' \| y$.

For AES that point is $2^{64}$ messages, about $1.8 \times 10^{19}$. It sounds remote, but a content-delivery network or a busy server under one long-lived key can approach it. There are three ways out:

- a wider block: a cipher with 256-bit blocks would move the limit to $2^{128}$, but no such cipher is widely standardised;
- constructions that go beyond the birthday bound, such as MACs that take a nonce, Wegman-Carter MACs whose output is encrypted again, and hashes that keep two blocks of state; they exist, but they are still mostly research and rarely deployed;
- rotating keys well before the bound, which is what practice does. TLS 1.3 limits how much data one key protects and replaces keys with its key-update message.

## Universal hash families {#universal-hashing}

The second family of MACs starts from a weaker object than a PRF. A **universal hash family** promises only that two fixed, different messages rarely collide under a random key. That is cheap to achieve with plain arithmetic, and a one-time mask turns it into a MAC.

> [!DEFINITION] Universal hashing
> A family $\{h_r : \mathcal M \to \mathcal T\}$, indexed by a key $r$, is
> - **$\epsilon$-almost universal** ($\epsilon$-AU) when every pair of different messages $m \ne m'$ has $\Pr_r[h_r(m) = h_r(m')] \le \epsilon$; it is **universal** when $\epsilon = 1/|\mathcal T|$;
> - **pairwise independent** when every pair $m \ne m'$ and every two tags $t, t'$ give $\Pr_r[h_r(m) = t \wedge h_r(m') = t'] = 1/|\mathcal T|^2$;
> - **$\epsilon$-almost XOR-universal** ($\epsilon$-AXU) when every pair $m \ne m'$ and every value $\delta$ give $\Pr_r[h_r(m) \oplus h_r(m') = \delta] \le \epsilon$.

AXU works with any group operation in place of XOR. Over integers modulo $p$ the condition reads $\Pr_r[h_r(m) - h_r(m') = \delta] \le \epsilon$.

These guarantees are information-theoretic. They hold against an adversary with unlimited computing power, as long as the key $r$ is secret and chosen at random. That makes them very different from the collision resistance of SHA-256, which is a computational assumption about a public function. A universal hash is useless as a public hash, since anyone who knows $r$ can find collisions easily. Its key is part of the MAC key.

A pairwise independent family is already a **one-time MAC**. After a single message and its tag have been revealed, the tag of every other message is still uniform, so even an attacker with unlimited computing power guesses it with probability $1/|\mathcal T|$. For MACs the AXU property is the one that matters, and pairwise independence implies $1/|\mathcal T|$-AXU. A small $\epsilon$ suffices, and the practical families have an $\epsilon$ somewhat larger than $1/|\mathcal T|$ that is still negligible.

**The polynomial family.** Treat the message as coefficients $m_0, \dots, m_d$ in $\mathbb{Z}_p$ and evaluate at the key:

$$
h_r(m) = \sum_{i=0}^{d} m_i r^i \bmod p .
$$

> [!THEOREM] Polynomial hashing is $d/p$-almost universal
> For distinct messages $m \ne m'$ of $d + 1$ coefficients, $h_r(m) - h_r(m')$ is a nonzero polynomial in $r$ of degree at most $d$. Over the field $\mathbb{Z}_p$ such a polynomial has at most $d$ roots, so at most $d$ of the $p$ keys make the messages collide, and $\Pr_r[h_r(m) = h_r(m')] \le d/p$.

A small example uses $p = 11$ and two coefficients with no constant term, $h_r(m) = m_1 r + m_2 r^2 \bmod 11$. Compare $m = (2, 7)$ with $m' = (5, 3)$:

$$
\begin{aligned}
h_r(m) - h_r(m') &= -3r + 4r^2\\
&= r\,(4r - 3) \pmod{11} .
\end{aligned}
$$

It vanishes at $r = 0$ and where $4r \equiv 3$, which is $r = 9$ because $4 \cdot 9 = 36 \equiv 3$. So 2 of the 11 keys collide, exactly the bound $d/p$ with $d = 2$.

The constant term needs care. If the family is $m_1 + m_2 r$, two messages that differ only in $m_1$ have a difference $m_1 - m_1'$ that does not depend on $r$ at all. They never collide, but their hashes differ by a known $\delta$ under every key, so the family is not AXU. The program checks both families on every pair of the 121 messages.

```python title="universal.py"
# Two toy hash families over Z_11, checked by brute force over every key r.
from itertools import product

P = 11
MSGS = list(product(range(P), repeat=2))     # all 121 two-block messages


def poly(m, r):                              # m1*r + m2*r^2: no constant term
    return (m[0] * r + m[1] * r * r) % P


def affine(m, r):                            # m1 + m2*r: m1 is a constant term
    return (m[0] + m[1] * r) % P


def worst(h, deltas):                        # max over m != m' and delta of #keys
    table = {m: [h(m, r) for r in range(P)] for m in MSGS}
    return max(sum((x - y) % P == d for x, y in zip(table[m], table[w]))
               for m in MSGS for w in MSGS if m != w for d in deltas)


print("keys where (2,7) and (5,3) collide:",
      [r for r in range(P) if poly((2, 7), r) == poly((5, 3), r)])
for name, h in (("poly  ", poly), ("affine", affine)):
    print(name, "collisions:", worst(h, [0]), "of", P,
          "  any difference:", worst(h, range(P)), "of", P)
```

```text id="universal-out"
keys where (2,7) and (5,3) collide: [0, 9]
poly   collisions: 2 of 11   any difference: 2 of 11
affine collisions: 1 of 11   any difference: 11 of 11
```

The family without a constant term is $2/11$-AU and $2/11$-almost universal for differences too. The affine family is a perfect universal family, $1/11$ for collisions, yet useless for a MAC, because some differences occur under all 11 keys. Poly1305 and GHASH both start their polynomials at the first power of the key for this reason.

<Quiz id="q5" />

## The Wegman-Carter MAC {#wegman-carter}

Wegman and Carter (1981) combined the two ingredients. A universal hash under a key $r$ compresses the message to a short digest, and a pseudorandom function $F$ under a second key $k$ turns a **nonce** $N$ into a mask:

$$
\mathrm{Mac}_{(r,k)}(N, m) = h_r(m) \oplus F_k(N) .
$$

The sender transmits $N$ with the tag, and must never use the same nonce twice under one key.

![Two paths meet at an XOR circle. On top, the message m goes into a box h sub r, labelled hash key r, and the output, labelled digest, runs right and down into the XOR. Below, the nonce N goes into a box F sub k, labelled PRF key k, and the output, labelled mask, runs right and up into the XOR. The XOR feeds a green box labelled tag. A note at the bottom says a nonce must never repeat under one key.](figures/wegman-carter.svg)

*Figure 4. A Wegman-Carter MAC: a keyed hash of the message, masked by a PRF of the nonce.*

> [!THEOREM] Security of Wegman-Carter MACs
> If $\mathcal H$ is $\epsilon$-AXU, $F$ is an $(\epsilon_F, q)$-secure PRF, and nonces never repeat, the MAC is EUF-CMA secure, and a forger's advantage is at most $\epsilon_F + q\epsilon$.

> [!PROOF]
> 1. Replace each mask $F_k(N_i)$ by an independent uniform $R_i$. The forger's success changes by at most $\epsilon_F$.
> 2. Every tag $T_i = h_r(m_i) \oplus R_i$ is now a one-time pad encryption of the digest, so the forger learns nothing about $r$.
> 3. Suppose the forgery $(N^*, m^*, T^*)$ uses a fresh nonce. Its mask is uniform and unseen, so $T^*$ is right with probability $1/|\mathcal T| \le \epsilon$.
> 4. Suppose it reuses a queried nonce, $N^* = N_j$, with $m^* \ne m_j$. The masks cancel when the two tags are XORed, so the forgery is valid exactly when $h_r(m^*) \oplus h_r(m_j) = T^* \oplus T_j$. With $r$ uniform and hidden, AXU bounds this by $\epsilon$. Summing over the at most $q$ choices of $j$ gives $q\epsilon$.

**Why it is fast.** The work splits into a cheap hash over the whole message and one PRF call per message. Shoup (CRYPTO 1996) made the PRF a single block-cipher call, $F_k(N) = E_k(N)$, and both Poly1305-AES and GCM follow that pattern. A rough budget for 1 KiB, which is 64 blocks of 16 bytes, hashed in $GF(2^{128})$ with a carry-less multiply instruction: if a field multiplication takes 1 to 2 ns, the hash takes 64 to 128 ns, and one AES call at 3 to 5 ns brings the total to about 70 to 130 ns. On the same processor that is roughly five to ten times faster than HMAC-SHA256.

## Poly1305 through the Wegman-Carter lens {#poly1305}

Of all the MACs built on the Wegman-Carter plan, Bernstein's [Poly1305](/aes-gcm-and-chacha20-poly1305#poly1305) (FSE 2005) has the widest use. The earlier chapter gives the algorithm; here it is read through the theory above. With $p = 2^{130} - 5$, a hash key $r$, a one-time mask $s$ and padded 16-byte blocks $\overline m_1, \dots, \overline m_q$,

$$
\begin{aligned}
T = \Bigl(\bigl(\textstyle\sum_{i=1}^{q} \overline m_i\, r^{\,q-i+1}\bigr) &\bmod p\\
{} + s\Bigr) &\bmod 2^{128} ,
\end{aligned}
$$

is the tag $T = \mathrm{Poly1305}_{r,s}(m)$, evaluated with Horner's rule: add a block, multiply by $r$, reduce. The lowest power is $r^1$, so the family has no constant term. The mask is added modulo $2^{128}$ instead of XORed, which is the AXU idea with a different group.

**One-time security.** If $r$ were uniform in $\mathbb{Z}_p$, the roots argument would give $\epsilon \le \lceil L/16 \rceil / (2^{130} - 5)$ for messages of $L$ bytes. Clamping leaves $r$ only $2^{106}$ possible values, and Bernstein's bound for a single forgery attempt is

$$
\frac{8 \lceil L/16 \rceil}{2^{106}} .
$$

The factor 8 pays for the clamped key set and for the mismatch between reducing modulo $p$ and adding $s$ modulo $2^{128}$. For a 1 KiB message, $\lceil 1024/16 \rceil = 64$, and the bound is $8 \cdot 64 / 2^{106} = 2^{-97}$. The security is information-theoretic, but it covers one message per $(r, s)$.

**Where the keys come from.** The prime $2^{130} - 5$ was picked for speed in software without special hardware: since $2^{130} \equiv 5$, a product is reduced by multiplying its high part by 5 and adding it to the low part. Clamping, which clears 22 bits of $r$ and keeps $r < 2^{124}$, keeps the partial products small. The masks come from a PRF of the nonce. Poly1305-AES keeps $r$ for the life of the key and sets $s = \mathrm{AES}_k(N)$, Shoup's pattern exactly. In ChaCha20-Poly1305 (RFC 8439, used in TLS since RFC 7905) both $r$ and $s$ are taken from the ChaCha20 keystream for the nonce, so every message gets a fresh one-time key.

## A repeated nonce gives away the hash key {#nonce-reuse}

The proof leaned on the masks being one-time pads. Reuse a nonce and the pad cancels. For Poly1305 with the same $(r, s)$ on two messages,

$$
\begin{aligned}
T &= P_r(m) + s ,\\
T' &= P_r(m') + s \pmod{2^{128}} ,
\end{aligned}
$$

so $T - T' = P_r(m) - P_r(m')$, a known polynomial in the unknown $r$. Its roots are the candidates for $r$; once $r$ is known, $s = T - P_r(m)$, and the attacker can tag any message under that key. With one-block messages the polynomial is linear. The only complication is that the reduction modulo $2^{128}$ hides a small multiple of $2^{128}$, so the program tries each possibility and keeps the candidates that fit the clamp.

```python title="poly_reuse.py"
# Poly1305 with one one-time key used twice: recover (r, s), then forge.
P, M128 = (1 << 130) - 5, 1 << 128
CLAMP = int("0ffffffc0ffffffc0ffffffc0fffffff", 16)


def num(block):                              # a block plus its 0x01 byte, as a number
    return int.from_bytes(block + b"\x01", "little")


def tag(r, s, msg):                          # Horner's rule over 16-byte blocks
    acc = 0
    for i in range(0, len(msg), 16):
        acc = (acc + num(msg[i:i + 16])) * r % P
    return (acc + s) % M128


key = bytes.fromhex("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b")
r, s = int.from_bytes(key[:16], "little") & CLAMP, int.from_bytes(key[16:], "little")
t0 = tag(r, s, b"Cryptographic Forum Research Group").to_bytes(16, "little")
print("RFC 8439 example tag matches:", t0.hex() == "a8061dc1305136c6c22b8baf0c0127a9")
m1, m2, m3 = b"pay alice 10 EUR", b"pay carol 99 EUR", b"pay mallory 9999"
t1, t2 = tag(r, s, m1), tag(r, s, m2)        # the mistake: same (r, s) twice
inv = pow(num(m1) - num(m2), -1, P)
cands = [x for j in range(-5, 6) if (x := (t1 - t2 + j * M128) * inv % P) & ~CLAMP == 0]
r_rec = cands[0]
s_rec = (t1 - num(m1) * r_rec % P) % M128
print("candidates for r that fit the clamp:", len(cands))
print("recovered r and s are right:", (r_rec, s_rec) == (r, s))
print("forged tag on m3 is valid:", tag(r_rec, s_rec, m3) == tag(r, s, m3))
```

```text id="reuse-out"
RFC 8439 example tag matches: True
candidates for r that fit the clamp: 1
recovered r and s are right: True
forged tag on m3 is valid: True
```

GHASH fails the same way. GCM masks the hash with $E_k(N \| 0^{31} 1)$, and two tags under one nonce XOR to a polynomial in $H$ over $GF(2^{128})$, whose roots an attacker finds by factoring. A couple of reuses usually pin $H$ down uniquely. Ferguson pointed out the weakness in comments to NIST in 2005, and Joux extended it in 2006; it has been seen in deployed systems whose counter-derived nonces wrapped around. The damage is larger than for ChaCha20-Poly1305, because $H$ serves every message under the key, while there a reused nonce exposes only that nonce's $(r, s)$. The [GCM chapter](/aes-gcm-and-chacha20-poly1305#gcm-nonce-reuse) carries out the GHASH version.

<Quiz id="q6" />

## GHASH beside Poly1305 {#ghash}

GHASH uses the hash key $H = E_k(0^{128})$ and evaluates

$$
\begin{aligned}
&\mathrm{GHASH}_H(X_1, \dots, X_m)\\
&\quad = X_1 H^m \oplus X_2 H^{m-1}\\
&\qquad \oplus \cdots \oplus X_m H
\end{aligned}
$$

over $GF(2^{128})$ with the same polynomial $x^{128} + x^7 + x^2 + x + 1$ that CMAC doubles in; the $X_i$ are the blocks of associated data and ciphertext. The difference of two inputs is a nonzero polynomial in $H$ of degree at most $m$, so GHASH is $m/2^{128}$-AXU. Addition in the field is XOR and multiplication is a carry-less product followed by reduction. A carry-less multiply instruction (PCLMULQDQ on x86) computes a 64-by-64-bit carry-less product in one instruction, and it speeds GHASH up by an order of magnitude or more over plain software, to the point where the hash can run faster than the AES-CTR encryption beside it.

| | GHASH | Poly1305 |
|---|---|---|
| Arithmetic | $GF(2^{128})$ | integers modulo $2^{130} - 5$ |
| Fast with | a carry-less multiply instruction | ordinary integer multipliers |
| What one key reuses | $H$ for every message; the mask varies | Poly1305-AES: $r$, with a fresh $s$; ChaCha20-Poly1305: nothing |
| A repeated nonce reveals | $H$ | $r$, and then $s$ |
| Effect of the repeat | forgeries on every message | forgeries under that nonce's key |

## VMAC and SipHash {#vmac-siphash}

**VMAC**, by Krovetz and Dai (2007), is another Wegman-Carter design. Its polynomial runs over $\mathbb{Z}_p$ with the Mersenne prime $p = 2^{127} - 1$, its mask comes from the nonce, and it is among the fastest MACs in software on processors with fast 64-bit multipliers.

**SipHash**, by Aumasson and Bernstein (INDOCRYPT 2012), is a different kind of tool. It is a keyed pseudorandom function with a 64-bit (or 128-bit) output, built from additions, rotations and XORs, and its security claim is the ordinary PRF one, made for short inputs (at most a few hundred bytes). There is no universal hash and no nonce inside it. Its job is to protect hash tables. If an attacker can predict a table's hash function, it can send thousands of keys that land in one bucket and slow the server to a crawl, which is called hash flooding. With a secret random SipHash key per process, the attacker cannot predict the buckets. Python, Rust and Ruby use it in their hash tables. A 64-bit output is far too short for a general-purpose MAC, so SipHash belongs inside data structures and not on messages.

> [!REALRUN] On a real machine
> Python hashes `str` and `bytes` with SipHash and draws a fresh key at every interpreter start. This program asks for the algorithm and then hashes the same bytes in two new processes:
>
> ```python title="sip.py"
> # Python's hash for str and bytes is a keyed PRF with a fresh random key per process.
> import subprocess
> import sys
>
> print(sys.hash_info.algorithm, sys.hash_info.hash_bits, "bits")
> code = "print(hash(b'hello'))"
> runs = [subprocess.run([sys.executable, "-E", "-c", code], capture_output=True,
>                        text=True).stdout for _ in range(2)]
> print("same bytes hash the same within a process:", hash(b"hello") == hash(b"hello"))
> print("two fresh processes disagree:", runs[0] != runs[1])
> ```
>
> ```text id="sip-out"
> siphash13 64 bits
> same bytes hash the same within a process: True
> two fresh processes disagree: True
> ```
>
> The variant is SipHash-1-3, with fewer rounds than the original SipHash-2-4, a speed trade the Python developers accepted for hash tables.

<Quiz id="q7" />

## A last exercise: how long one AES-CMAC key lasts {#last-exercise}

A service tags messages of up to 1 KiB with AES-CMAC and wants the birthday term $q^2\ell^2/2^{128}$ to stay below $2^{-32}$. How many messages may one key tag? At a million messages per second, how long does that take? How does PMAC compare?

> [!SOLUTION] Show solution
> 1. A 1 KiB message has $\ell = 1024/16 = 64 = 2^6$ blocks, so $\ell^2 = 2^{12}$.
> 2. The condition is
> $$
> \frac{q^2 \cdot 2^{12}}{2^{128}} \le 2^{-32}
> \iff q^2 \le 2^{84} ,
> $$
> so $q \le 2^{42}$, about $4.4 \times 10^{12}$ messages.
> 3. At $10^6$ messages per second this takes $4.4 \times 10^{6}$ seconds, about 51 days, so the key should be replaced well within that time.
> 4. PMAC's term $q^2\ell/2^{128}$ gives $q^2 \le 2^{90}$, so $q \le 2^{45}$, eight times as many messages per key.

## Sources {#sources}

- M. Bellare, J. Kilian and P. Rogaway, "The Security of Cipher Block Chaining", CRYPTO 1994; journal version "The Security of the Cipher Block Chaining Message Authentication Code", Journal of Computer and System Sciences, 2000.
- J. Black and P. Rogaway, "CBC MACs for Arbitrary-Length Messages: The Three-Key Constructions", CRYPTO 2000; Journal of Cryptology, 2005.
- T. Iwata and K. Kurosawa, "OMAC: One-Key CBC MAC", FSE 2003.
- M. Dworkin, NIST SP 800-38B, "Recommendation for Block Cipher Modes of Operation: The CMAC Mode for Authentication", May 2005.
- J. H. Song, R. Poovendran, J. Lee and T. Iwata, RFC 4493, "The AES-CMAC Algorithm", June 2006.
- J. Black and P. Rogaway, "A Block-Cipher Mode of Operation for Parallelizable Message Authentication", EUROCRYPT 2002.
- M. N. Wegman and J. L. Carter, "New Hash Functions and Their Use in Authentication and Set Equality", Journal of Computer and System Sciences, 1981.
- V. Shoup, "On Fast and Provably Secure Message Authentication Based on Universal Hashing", CRYPTO 1996.
- D. J. Bernstein, "The Poly1305-AES Message-Authentication Code", FSE 2005.
- Y. Nir and A. Langley, RFC 8439, "ChaCha20 and Poly1305 for IETF Protocols", June 2018.
- N. Ferguson, "Authentication Weaknesses in GCM", comments to NIST, 2005; A. Joux, "Authentication Failures in NIST Version of GCM", 2006.
- T. Krovetz and W. Dai, "VMAC: Message Authentication Code using Universal Hashing", IETF Internet-Draft, 2007.
- J.-P. Aumasson and D. J. Bernstein, "SipHash: a Fast Short-Input PRF", INDOCRYPT 2012.
