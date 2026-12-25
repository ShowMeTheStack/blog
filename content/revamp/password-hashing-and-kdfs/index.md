---
title: "Password Hashing and Key Derivation Functions"
slug: "password-hashing-and-kdfs"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why a password is a weak key and how a server stores one anyway: online and offline guessing, salts and peppers, iteration and memory-hardness, bcrypt, scrypt and Argon2, and the key derivation functions PBKDF2 and HKDF, with a rule for which input needs which."
tags: [cryptography, passwords, password-hashing, salt, pepper, bcrypt, scrypt, argon2, pbkdf2, hkdf, kdf]
series: "cryptography"
series_order: 44
teaches: [crypto-password-entropy, crypto-min-entropy, crypto-online-offline-guessing, crypto-credential-stuffing, crypto-password-managers, crypto-password-policy, crypto-diceware, crypto-password-salt, crypto-rainbow-table, crypto-password-pepper, crypto-key-stretching, crypto-memory-hardness, crypto-bcrypt, crypto-scrypt, crypto-argon2, crypto-argon2-parameters, crypto-password-hash-upgrade, crypto-pbkdf2, crypto-wpa2-passphrase, crypto-password-based-encryption, crypto-kdf-selection]
mentions: [crypto-password-hashing, crypto-hkdf, crypto-hmac, crypto-sha-256, crypto-salsa20, crypto-blake2, crypto-aead, crypto-chacha20-poly1305, crypto-cache-timing, crypto-pake, crypto-fido2]
prerequisites: [applications-of-hash-functions, macs-and-hmac, sha-2-sha-3-and-modern-hashes, probability-for-cryptographers, aes-gcm-and-chacha20-poly1305]
merged_from: []
---

When a website is breached, the intruders usually leave with a copy of the user table, and what they can do with it depends on what the site stored in place of each password. The chapter on [applications of hash functions](/applications-of-hash-functions#passwords) gave a first answer, a slow salted hash. This chapter works it out in full: how weak human passwords are, what a stolen table allows, how salts, peppers, iteration and memory-hardness raise the cost of each guess, how bcrypt, scrypt and Argon2 work, and when to use the key derivation functions PBKDF2 and HKDF. Every program in it is a small model written for learning; real systems use a vetted library.

## Passwords are weak keys {#weak-keys}

A cryptographic key is 128 or 256 bits chosen uniformly at random, so an attacker who wants to guess it faces $2^{128}$ equally likely candidates. A password is chosen by a person who must remember and type it, from a small, lumpy set of words, names, dates and keyboard patterns. Everything in this chapter responds to that gap.

> [!DEFINITION] Entropy of a uniform choice
> If each of $n$ symbols is drawn uniformly and independently from an alphabet of $b$ symbols, there are $b^n$ equally likely strings and the entropy is
> $$H = \log_2 b^n = n \log_2 b \text{ bits.}$$

Eight lowercase letters give $26^8 \approx 2.09 \times 10^{11}$ strings, or 37.6 bits. For a password picked by a person the formula is only an upper bound, and usually a loose one.

Passwords persist because they require no special device, run on any computer or phone, are familiar to every user and are free to deploy. Bonneau, Herley, van Oorschot and Stajano compared dozens of proposed replacements on such criteria in 2012 and found none that beat passwords on all of them. Biometrics need a sensor and cannot be revoked once copied, hardware tokens cost money and can be lost, and FIDO2 public-key login needs a credential store on the user's device. The [next chapter](/pake-and-multi-factor-authentication) covers those alternatives. This one asks how a server should check passwords safely.

## Online and offline guessing {#online-offline}

In an **online attack** every guess passes through the real server, which can throttle it with rate limits, lockouts and CAPTCHAs. A server that allows 10 failed logins per account per day permits 3650 guesses a year, so a password chosen at random from $2^{20} = 1{,}048{,}576$ values would last about 287 years.

An **offline attack** follows a breach. The attacker holds each user's stored verifier $h$ and checks whether $H(\text{guess}) = h$ on their own hardware, limited only by computing power. One current GPU computes on the order of $10^{10}$ SHA-256 hashes per second, and MD5 about ten times faster, so against plain SHA-256 the same password falls in

$$\frac{2^{20}}{10^{10}\ \text{per second}} \approx 0.105 \text{ ms}.$$

![Top: an attacker sends guesses to a login server, which answers yes or no and throttles with rate limits and lockouts, for example 10 failed logins a day. A dashed arrow labelled database breach runs from the server down to a stolen table holding a salt and hash h per user. Bottom: the attacker's GPUs test whether H of the guess equals h, with nothing to throttle them, at about 10 to the 10 SHA-256 hashes per second per GPU.](figures/online-offline.svg)

*Figure 1. A breach moves the attacker from the throttled online path to the unthrottled offline one.*

A breach turns an online problem into an offline one, and **password hashing** exists to make offline guessing expensive.

**Credential stuffing** needs no cracking at all: attackers replay (username, password) pairs leaked from site A at sites B and C. Das, Bonneau, Caesar, Borisov and Wang (NDSS 2014) estimated from leaked data that 43 to 51 percent of users reuse the same password across sites, and survey figures run higher, so roughly half or more. Collection #1, disclosed by Troy Hunt in January 2019, held 772,904,991 unique email addresses and 21,222,975 unique passwords from more than 2,000 breaches. Stuffing beats even a perfectly hashed database at site B, because the password came from site A, which may have stored plaintext.

The fix is a **password manager**: a vault of long random passwords, one per site, encrypted under a key $K = \mathrm{KDF}(\text{master password}, \text{salt})$ from a slow KDF. The vault is then exactly as strong as the master password, which concentrates the risk in one place. 1Password also mixes a random Secret Key, generated on the user's device, into the derivation, so stolen vault data alone does not let an attacker start guessing.

<Quiz id="q1" />

## What people choose, and what the rules ask {#human-choices}

Real passwords follow patterns: dictionary words and names, look-alike substitutions ("p4ssw0rd"), keyboard walks such as "qwerty", dates and personal data. The RockYou breach of December 2009 exposed about 32 million passwords stored in plaintext. Imperva's analysis found that about 20 percent of users had picked from the 5000 most popular passwords and roughly half used names, slang, dictionary words or trivial strings.

How guessable such a population is depends on its most likely value.

> [!DEFINITION] Min-entropy
> For a password $X$ drawn from a distribution, $H_\infty(X) = -\log_2 \max_x \Pr[X = x]$.

If 1 user in 100 picks "123456", the min-entropy is at most $\log_2 100 \approx 6.64$ bits, however varied the other choices are: one guess breaks 1 account in 100. Shannon entropy averages over the whole distribution and so overstates the security of the accounts an attacker tries first, and counting character classes is worse. The zxcvbn estimator from Dropbox (Wheeler, USENIX Security 2016) instead matches dictionary words, keyboard patterns, dates, repeats and l33t substitutions, and scores a password by how few guesses those patterns need.

**The rules.** NIST SP 800-63B (June 2017) dropped composition rules, the demands for an uppercase letter, a digit and a symbol, in favour of length and of screening against breached and common passwords. The current revision, SP 800-63B-4 (August 2025), requires at least 15 characters when the password is the only factor and 8 when it is part of multi-factor authentication. Verifiers must not impose composition rules, should accept at least 64 characters, and must reject passwords on a blocklist of common, expected or compromised values.

**Passphrases.** Diceware picks each word by rolling five dice, which selects one of $6^5 = 7776$ words on a list, so each word adds $\log_2 7776 \approx 12.92$ bits and $k$ words give $12.92k$ bits. The program computes these upper bounds beside some short passwords.

```python title="entropy.py"
# Upper bounds on password entropy: n symbols drawn uniformly from b.
# For learning only; real strength meters model human choices.
from math import log2

rows = [("8 lowercase letters", 26, 8),
        ("8 letters and digits", 62, 8),
        ("8 printable ASCII", 95, 8),
        ("12 lowercase letters", 26, 12),
        ("12 letters and digits", 62, 12),
        ("4 Diceware words", 7776, 4),
        ("5 Diceware words", 7776, 5),
        ("6 Diceware words", 7776, 6)]
print(f"{'choice':22s} {'b^n':>9s} {'bits':>6s}")
for name, b, n in rows:
    print(f"{name:22s} {b ** n:9.3g} {n * log2(b):6.1f}")
print(f"one Diceware word: {log2(7776):.3f} bits")
print(f"7776 = 6^5: {7776 == 6 ** 5}")
```

```text output-of="entropy"
choice                       b^n   bits
8 lowercase letters     2.09e+11   37.6
8 letters and digits    2.18e+14   47.6
8 printable ASCII       6.63e+15   52.6
12 lowercase letters    9.54e+16   56.4
12 letters and digits   3.23e+21   71.5
4 Diceware words        3.66e+15   51.7
5 Diceware words        2.84e+19   64.6
6 Diceware words        2.21e+23   77.5
one Diceware word: 12.925 bits
7776 = 6^5: True
```

The middle column is the size of the whole space. Eight random printable characters (52.6 bits) slightly beat 4 Diceware words (51.7 bits), but both figures assume a random generator. A person asked for 8 characters writes something like "Summer24", which is far from uniform, while words chosen by dice are uniform. So a few Diceware words beat a typical human password, and five or six words, at 64.6 or 77.5 bits, make a sound master password.

<Quiz id="q2" />

## How long a stolen hash survives {#cracking-time}

Take a password with 30 bits of entropy and one GPU computing $10^{10}$ SHA-256 hashes per second. Searching all $2^{30}$ candidates against three ways of storing it gives the table below.

| Stored as | Cost per guess | Time for $2^{30}$ guesses |
|---|---|---|
| SHA-256 | 1 hash | 0.107 s |
| PBKDF2, 600,000 iterations | 600,000 hashes | 17.9 h |
| Argon2id, 64 MiB, 3 passes | assumed $10^{3}$ guesses/s | 12.4 days |

The PBKDF2 row counts one SHA-256 per iteration. A real PBKDF2-HMAC-SHA-256 iteration costs two compression calls, so the true figure is about 35.8 h. The Argon2id rate is an assumption for illustration rather than a measurement. On average a password is found after half the space, which halves every entry.

The largest jump comes from memory. Iteration multiplies the work of every guess but leaves a GPU free to run thousands of guesses side by side. A memory-hard function also makes each guess occupy a large block of memory, which removes most of that parallelism.

## Salt and pepper {#salt-pepper}

A stored **verifier** must let the server check a password without letting anyone recover it efficiently. Plain $\mathrm{SHA\text{-}256}(\text{pw})$ fails twice. SHA-256 resists preimages for random 256-bit inputs, but passwords come from a tiny space and SHA-256 is built for speed. And identical passwords give identical hashes, so one hashed dictionary cracks every user of every leaked database. A **rainbow table** is a compact form of such a precomputed lookup that trades time for memory.

A **salt** is a random per-user value stored in the clear beside the hash, $(\text{salt}, H(\text{salt} \,\|\, \text{pw}))$. The same password now hashes differently for different users, and a precomputed table covers only one salt value, of which 128-bit salts allow $2^{128}$. With $N$ users and a dictionary of $D$ words, an unsalted database falls to $D$ hash evaluations in total, while unique salts force $N \cdot D$.

A salt need not be secret, only unique, and it does not slow an attack on one chosen user, as Morris and Thompson noted in 1979. It should come from a cryptographic random generator. RFC 9106 recommends 16 bytes (128 bits), RFC 8018 requires at least 64 bits and SP 800-63B-4 at least 32. A username or email address makes a poor salt: it repeats across sites, and an attacker can precompute tables for names such as "admin".

A **pepper** is a second secret kept outside the database, in a hardware security module (HSM) or a secrets vault, and mixed in as a keyed hash such as $\mathrm{HMAC}(\text{pepper}, \text{salt} \,\|\, \text{pw})$, which SP 800-63B-4 recommends. A breach of the database alone then gives the attacker nothing to test guesses against. A lost pepper, for example after an HSM failure, makes every hash unverifiable, changing it requires rehashing at each user's next login or a forced reset, and an attacker who runs code on the server can often reach it. A pepper is defence in depth on top of a proper password hash.

<details><summary>Full program: what salts and a pepper change</summary>

```python title="salt.py"
# What a per-user salt and a pepper change for an attacker holding the
# password table. For learning only; real systems use a vetted library.
import hashlib
import hmac

def h(salt, pw):                     # one guess costs one call
    return hashlib.sha256(salt + pw).digest()

pws = {"ana": b"sunshine", "ben": b"sunshine", "cara": b"dragon"}
salts = {u: bytes([i + 1]) * 16 for i, u in enumerate(pws)}  # fixed here so
plain = {u: h(b"", p) for u, p in pws.items()}               # the output repeats;
salted = {u: h(salts[u], p) for u, p in pws.items()}         # use os.urandom(16)
print("same password, unsalted hashes equal:", plain["ana"] == plain["ben"])
print("same password, salted hashes equal:  ", salted["ana"] == salted["ben"])

words = [b"pw%04d" % i for i in range(998)] + [b"dragon", b"sunshine"]
table = {h(b"", w): w for w in words}                         # built once
print("no salt:     ", len(words), "calls crack",
      sorted(u for u in plain if plain[u] in table))
calls = [(u, w) for u in salted for w in words]               # one run per user
print("unique salts:", len(calls), "calls crack",
      sorted(u for u, w in calls if h(salts[u], w) == salted[u]))

pepper = b"held in a separate key store"
stored = hmac.new(pepper, salts["ana"] + b"sunshine", "sha256").digest()
print("right password, but no pepper, matches:", h(salts["ana"], b"sunshine") == stored)
```

```text output-of="salt"
same password, unsalted hashes equal: True
same password, salted hashes equal:   False
no salt:      1000 calls crack ['ana', 'ben', 'cara']
unique salts: 3000 calls crack ['ana', 'ben', 'cara']
right password, but no pepper, matches: False
```

</details>

In the program, two of three users share a password. Without salts one pass over a 1000-word dictionary cracks all three; with salts the same dictionary costs 3000 calls, and without the pepper even a correct guess cannot be confirmed.

<Quiz id="q3" />

## Stretching and memory-hardness {#stretching}

Salts stop the attacker from sharing work across users. **Key stretching** makes each guess expensive by applying the hash $n$ times:

$$h = H^{(n)}(\text{salt} \,\|\, \text{pw}).$$

At 1 µs per hash and $n = 100{,}000$, a check takes 100 ms, which a user barely notices, and the attacker pays 100,000 times more per guess.

The crypt() function of Seventh Edition Unix, described by Morris and Thompson in 1979, ran DES 25 times with a 12-bit salt that also altered DES's expansion table, so off-the-shelf DES chips could not attack it. Poul-Henning Kamp's MD5-crypt for FreeBSD (1994) ran 1000 MD5 iterations, and PBKDF2, in the [section below](#pbkdf2), standardised the idea.

Iteration taxes only computation. A GPU or a custom chip (ASIC) runs thousands of guesses side by side, each needing a few hundred bytes of state, and so recovers much of the cost. Percival's answer in 2009 was to demand memory as well.

> [!DEFINITION] Memory-hard function
> A function $f$ with a tunable size $n$ is memory-hard if every algorithm that computes it uses $\Omega(n)$ memory, or else pays in time: using $1/k$ of the memory multiplies the running time by at least $k$.

Hash cores are small in silicon while memory is large and costly, so if each evaluation needs a gigabyte, a special-purpose chip gains little over the defender's ordinary computer. **Bandwidth hardness** ties the cost to memory bandwidth, which custom hardware improves only slowly.

| Function | Year | Memory | GPU/ASIC resistance | Specification |
|---|---|---|---|---|
| PBKDF2 | 2000 | constant | low | RFC 2898, RFC 8018, NIST SP 800-132 |
| bcrypt | 1999 | about 4 KB, fixed | moderate | Provos and Mazières paper, no RFC |
| scrypt | 2009 | tunable, memory-hard | high | RFC 7914 (2016) |
| Argon2id | 2015 | tunable, memory-hard | high | RFC 9106 (2021) |

New systems should use Argon2id. For existing ones bcrypt, or PBKDF2 with a high iteration count, remains acceptable, which is the order the OWASP Password Storage Cheat Sheet gives.

## bcrypt {#bcrypt}

Niels Provos and David Mazières presented bcrypt at USENIX in 1999, building on the unusually expensive key schedule of the Blowfish cipher. Blowfish, a Feistel cipher with 16 rounds, keeps a state made of an array P of 18 32-bit words and four S-boxes of 256 32-bit words, $18 \cdot 4 + 4 \cdot 1024 = 4168$ bytes in all. The state starts as the hexadecimal digits of $\pi$, and the key schedule makes subkeys by encrypting with the state it is building. bcrypt ("expensive key schedule Blowfish") works in four steps:

1. Read the cost $c$, an integer from 4 to 31.
2. Run the key schedule once with both the password and the 16-byte salt.
3. Repeat $2^c$ times: run the key schedule with the password, then with the salt.
4. Encrypt the 24-byte constant `OrpheanBeholderScryDoubt` 64 times in ECB mode with the final state; the result is the hash.

Each step up in cost doubles the work. The common cost 12 means $2^{12} = 4096$ repetitions, and OWASP's minimum is 10. The core of the program transcribes the four steps.

```python id="bcrypt-core"
def bcrypt(password, cost, salt22):
    key = (password + b"\x00")[:72]                      # 72-byte limit
    salt = b64dec(salt22, 16)
    P, S = init_state()
    expand(P, S, key, salt)
    for _ in range(2 ** cost):                           # the slow part
        expand(P, S, key)
        expand(P, S, salt)
    ctext = [int.from_bytes(b"OrpheanBeholderScryDoubt"[i:i + 4], "big")
             for i in range(0, 24, 4)]
    for _ in range(64):
        for i in (0, 2, 4):
            ctext[i], ctext[i + 1] = encrypt(P, S, ctext[i], ctext[i + 1])
    raw = b"".join(w.to_bytes(4, "big") for w in ctext)
    return f"$2b${cost:02d}${salt22}{b64enc(raw[:23])}"
```

```text output-of="bcrypt"
Blowfish constants from pi: 243f6a88 d1310ba6
vector,  3-byte password: True
vector,  0-byte password: True
vector, 98-byte password: True
passwords differing after byte 72 collide: True
length 60 | version 2b | cost 12 = 4096 rounds
salt WApznUPhDubN0oeveSXHp. 22 chars = 16 bytes
hash sFupMpEXfFEjMBKSLQKyRCPBHjFH2m2 31 chars = 23 bytes
re-encoding round-trips: True
```

The full program computes the Blowfish constants from $\pi$ and reproduces three published test vectors at cost 5. They carry the older version tag `2a`, which gives the same result as `2b` for ordinary passwords. It then parses a stored string of 60 characters. Between the dollar signs are the version `2b` and the cost 12; the rest is a 22-character salt encoding 16 bytes (128 bits) and a 31-character hash encoding 23 of the 24 ciphertext bytes (184 bits). Because the string names its own parameters, a server can verify old hashes and see which need upgrading.

<details><summary>Full program: bcrypt from Blowfish</summary>

```python title="bcrypt_toy.py"
# bcrypt from scratch: Blowfish's key schedule repeated 2**cost times,
# checked against published test vectors. For learning only; real
# systems use a vetted password-hashing library.
B64 = "./ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
M = 0xFFFFFFFF


def pi_words(n):                     # first n 32-bit words of pi's fraction
    bits = 32 * n + 64
    one = 1 << bits

    def atan_inv(x):                 # arctan(1/x) in fixed point
        total, term, k, sign = 0, one // x, 1, 1
        while term:
            total += sign * (term // k)
            term //= x * x
            k += 2
            sign = -sign
        return total
    pi = 16 * atan_inv(5) - 4 * atan_inv(239)
    frac = (pi - 3 * one) >> 64
    return [(frac >> (32 * (n - 1 - i))) & M for i in range(n)]


W = pi_words(18 + 4 * 256)


def init_state():
    return W[:18], [W[18 + 256 * i: 18 + 256 * (i + 1)] for i in range(4)]  # copies


def encrypt(P, S, L, R):             # one 64-bit Blowfish block, 16 rounds
    for i in range(16):
        L ^= P[i]
        R ^= ((((S[0][L >> 24] + S[1][(L >> 16) & 255]) & M)
               ^ S[2][(L >> 8) & 255]) + S[3][L & 255]) & M
        L, R = R, L
    return R ^ P[17], L ^ P[16]


def words(data):                     # endless big-endian words, cycling data
    i = 0
    while True:
        yield int.from_bytes(bytes(data[(i + j) % len(data)] for j in range(4)), "big")
        i = (i + 4) % len(data)


def expand(P, S, key, salt=None):    # updates P and S in place
    kw = words(key)
    for i in range(18):
        P[i] ^= next(kw)
    sw = words(salt) if salt else None
    L = R = 0
    for box, n in [(P, 18)] + [(s, 256) for s in S]:
        for i in range(0, n, 2):
            if sw:
                L ^= next(sw)
                R ^= next(sw)
            L, R = encrypt(P, S, L, R)
            box[i], box[i + 1] = L, R


def b64enc(data):                    # bcrypt's own base64, no padding
    bits = int.from_bytes(data, "big") << (-8 * len(data)) % 6
    n = (8 * len(data) + 5) // 6
    return "".join(B64[(bits >> (6 * (n - 1 - i))) & 63] for i in range(n))


def b64dec(text, nbytes):
    v = 0
    for c in text:
        v = (v << 6) | B64.index(c)
    return (v >> (6 * len(text) - 8 * nbytes)).to_bytes(nbytes, "big")


def bcrypt(password, cost, salt22):
    key = (password + b"\x00")[:72]                      # 72-byte limit
    salt = b64dec(salt22, 16)
    P, S = init_state()
    expand(P, S, key, salt)
    for _ in range(2 ** cost):                           # the slow part
        expand(P, S, key)
        expand(P, S, salt)
    ctext = [int.from_bytes(b"OrpheanBeholderScryDoubt"[i:i + 4], "big")
             for i in range(0, 24, 4)]
    for _ in range(64):
        for i in (0, 2, 4):
            ctext[i], ctext[i + 1] = encrypt(P, S, ctext[i], ctext[i + 1])
    raw = b"".join(w.to_bytes(4, "big") for w in ctext)
    return f"$2b${cost:02d}${salt22}{b64enc(raw[:23])}"


if __name__ == "__main__":
    print("Blowfish constants from pi:", format(W[0], "08x"), format(W[18], "08x"))
    vectors = [  # Openwall crypt_blowfish test vectors, cost 5
        (b"U*U", "$2a$05$CCCCCCCCCCCCCCCCCCCCC.E5YPO9kmyuRGyh0XouQYb4YMJKvyOeW"),
        (b"", "$2a$05$CCCCCCCCCCCCCCCCCCCCC.7uG0VCzI2bS7j6ymqJi9CdcdxiRTWNy"),
        (b"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
         b"0123456789chars after 72 are ignored",
         "$2a$05$abcdefghijklmnopqrstuu5s2v8.iXieOjg/.AySBTTZIIVFJeBui")]
    for pw, ref in vectors:
        print(f"vector, {len(pw):2d}-byte password:", bcrypt(pw, 5, ref[7:29])[7:] == ref[7:])
    a, b = b"A" * 72 + b"1", b"A" * 72 + b"2"
    print("passwords differing after byte 72 collide:",
          bcrypt(a, 4, "CCCCCCCCCCCCCCCCCCCCC.") == bcrypt(b, 4, "CCCCCCCCCCCCCCCCCCCCC."))
    s = "$2b$12$WApznUPhDubN0oeveSXHp.sFupMpEXfFEjMBKSLQKyRCPBHjFH2m2"
    _, version, cost, rest = s.split("$")
    print("length", len(s), "| version", version, "| cost", cost,
          "=", 2 ** int(cost), "rounds")
    print("salt", rest[:22], len(rest[:22]), "chars =", len(b64dec(rest[:22], 16)), "bytes")
    print("hash", rest[22:], len(rest[22:]), "chars =", 6 * 31 // 8, "bytes")
    print("re-encoding round-trips:", b64enc(b64dec(rest[:22], 16)) == rest[:22])
```

</details>

The 4 KB state fits in a processor's first-level cache, which makes it cheap for the defender's CPU and, by a common argument, awkward for GPUs, whose threads have little fast memory each. Three limits matter.

- **72 bytes.** Longer passwords are truncated without warning. The third test vector says so in its own text, and the program shows two passwords that differ only in byte 73 giving the same hash.
- **Fixed memory.** 4 KB is small today, so dedicated hardware runs many instances at once.
- **No parallelism.** The work is one sequential chain, so a defender's extra cores cannot strengthen a single hash.

A common workaround for the length limit hashes the password with SHA-256 and gives the Base64 encoding of the digest to bcrypt. Base64 matters because a raw digest may contain a zero byte, which C implementations treat as the end of the string. OWASP warns that a plain fast pre-hash enables **password shucking**: if the same users' unsalted SHA-256 hashes leak from another site, they can be tested directly against the bcrypt layer. If one must pre-hash, OWASP suggests HMAC with a pepper, then Base64.

<Quiz id="q4" />

## scrypt {#scrypt}

Colin Percival's scrypt (2009, published as RFC 7914 in 2016) was the first password hash and KDF designed to be memory-hard. Its core is ROMix. Let $H$ be a mixing function on blocks of $128r$ bytes (scrypt's BlockMix, built on the Salsa20/8 core), $N$ the number of blocks and $B$ the input block.

> [!DEFINITION] ROMix
> $$
> \begin{aligned}
> &X \leftarrow B\\
> &\text{for } i = 0, \dots, N-1:\\
> &\quad V_i \leftarrow X,\ X \leftarrow H(X)\\
> &\text{for } i = 0, \dots, N-1:\\
> &\quad j \leftarrow \mathrm{Integerify}(X) \bmod N\\
> &\quad X \leftarrow H(X \oplus V_j)\\
> &\text{output } X
> \end{aligned}
> $$
> Integerify reads the first 8 bytes of the last 64-byte part of $X$ as a little-endian integer.

The first loop fills $N$ blocks in sequence. The second reads them at positions that depend on the current value, and therefore on the password, so nobody can know in advance which blocks will be needed.

![Phase 1 is a row of ten blocks V0 to V9, each computed as H of the one before, filled from left to right. Phase 2, below, shows a running block X with dashed arrows to the scattered blocks V7, V2, V9 and V4, chosen by j equal to Integerify of X mod N. A note says all N blocks must stay in memory, or a missing one must be recomputed.](figures/romix.svg)

*Figure 2. ROMix: a sequential fill, then reads at positions the data chooses.*

Full scrypt wraps ROMix between two one-iteration calls of PBKDF2-HMAC-SHA-256. The first expands the password and salt into $p$ blocks of $128r$ bytes, each block goes through ROMix, and the second mixes the results with the password into the output key. The parameters are $N$ (the cost, a power of 2), $r$ (block size) and $p$ (parallelism), and the memory is about $128 \cdot r \cdot N$ bytes. With $r = 8$, $N = 2^{20}$ needs 1 GiB and $N = 2^{14}$ needs 16 MiB. Percival suggested the second for logins under 100 ms and the first for file encryption under 5 s, and OWASP's current minimum is $N = 2^{17}$ (128 MiB), $r = 8$, $p = 1$.

The program checks its scrypt against the RFC's test vector and Python's `hashlib.scrypt`. Its ROMix can also cheat: with $k > 1$ it keeps only every $k$-th block and recomputes a missing $V_j$ from the nearest stored block below it.

```python id="romix-core"
def romix(b, n, k=1):                # keep every k-th V_i; count H calls
    calls, stored, x = 0, {}, b
    for i in range(n):               # phase 1: sequential fill
        if i % k == 0:
            stored[i] = x
        x, calls = block_mix(x), calls + 1
    for _ in range(n):               # phase 2: data-dependent reads
        j = int.from_bytes(x[-64:-56], "little") % n
        v = stored[j - j % k]
        for _ in range(j % k):       # recompute a block we threw away
            v, calls = block_mix(v), calls + 1
        x, calls = block_mix(xor(x, v)), calls + 1
    return x, len(stored), calls
```

```text output-of="scrypt"
RFC 7914 vector (N=16, r=1, p=1): True
N=1024, r=1: memory 128 KiB
 k  blocks kept  H calls  extra  same key as hashlib
 1         1024     2048      0  True
 2          512     2572    524  True
 4          256     3584   1536  True
 8          128     5540   3492  True
16           64     9732   7684  True
```

Every variant derives the same key, so saving memory is always possible, at the price shown in the extra column. A missing block costs on average $(k-1)/2$ recomputations, so the extra work grows in proportion to $k$ and roughly doubles each time the memory is halved. At $k = 16$ the attacker keeps 64 blocks and does more than four times the honest work.

<details><summary>Full program: scrypt from RFC 7914</summary>

```python title="scrypt_toy.py"
# scrypt from scratch (RFC 7914), with a ROMix that may keep only every
# k-th block and recompute the rest. For learning only; real systems use
# a vetted password-hashing library.
import hashlib
import struct

M = 0xFFFFFFFF


def salsa20_8(b):                    # the Salsa20/8 core on 64 bytes
    x = list(struct.unpack("<16I", b))
    z = x[:]

    def q(a, b, c, d):
        z[b] ^= ((z[a] + z[d]) & M) << 7 & M | ((z[a] + z[d]) & M) >> 25
        z[c] ^= ((z[b] + z[a]) & M) << 9 & M | ((z[b] + z[a]) & M) >> 23
        z[d] ^= ((z[c] + z[b]) & M) << 13 & M | ((z[c] + z[b]) & M) >> 19
        z[a] ^= ((z[d] + z[c]) & M) << 18 & M | ((z[d] + z[c]) & M) >> 14
    for _ in range(4):               # 4 double rounds = 8 rounds
        q(0, 4, 8, 12), q(5, 9, 13, 1), q(10, 14, 2, 6), q(15, 3, 7, 11)
        q(0, 1, 2, 3), q(5, 6, 7, 4), q(10, 11, 8, 9), q(15, 12, 13, 14)
    return struct.pack("<16I", *[(a + c) & M for a, c in zip(x, z)])


def xor(a, b):
    return bytes(u ^ v for u, v in zip(a, b))


def block_mix(b):                    # H in the text: 128*r bytes in and out
    r = len(b) // 128
    x, ys = b[-64:], []
    for i in range(2 * r):
        x = salsa20_8(xor(x, b[64 * i: 64 * i + 64]))
        ys.append(x)
    return b"".join(ys[0::2] + ys[1::2])


def romix(b, n, k=1):                # keep every k-th V_i; count H calls
    calls, stored, x = 0, {}, b
    for i in range(n):               # phase 1: sequential fill
        if i % k == 0:
            stored[i] = x
        x, calls = block_mix(x), calls + 1
    for _ in range(n):               # phase 2: data-dependent reads
        j = int.from_bytes(x[-64:-56], "little") % n
        v = stored[j - j % k]
        for _ in range(j % k):       # recompute a block we threw away
            v, calls = block_mix(v), calls + 1
        x, calls = block_mix(xor(x, v)), calls + 1
    return x, len(stored), calls


def scrypt(pw, salt, n, r, p, dklen, k=1):
    b = hashlib.pbkdf2_hmac("sha256", pw, salt, 1, p * 128 * r)
    parts = [romix(b[128 * r * i: 128 * r * (i + 1)], n, k) for i in range(p)]
    out = b"".join(x for x, _, _ in parts)
    return hashlib.pbkdf2_hmac("sha256", pw, out, 1, dklen), parts[0][1:]


if __name__ == "__main__":
    rfc = ("77d6576238657b203b19ca42c18a0497f16b4844e3074ae8dfdffa3fede21442"
           "fcd0069ded0948f8326a753a0fc81f17e8d3e0fb2e0d3628cf35e20c38d18906")
    print("RFC 7914 vector (N=16, r=1, p=1):", scrypt(b"", b"", 16, 1, 1, 64)[0].hex() == rfc)
    pw, salt, n = b"correct horse", b"salt0123", 1024
    ref = hashlib.scrypt(pw, salt=salt, n=n, r=1, p=1, dklen=32)
    print("N=1024, r=1: memory", 128 * n // 1024, "KiB")
    print(" k  blocks kept  H calls  extra  same key as hashlib")
    for k in (1, 2, 4, 8, 16):
        key, (kept, calls) = scrypt(pw, salt, n, 1, 1, 32, k)
        print(f"{k:2d}  {kept:11d}  {calls:7d}  {calls - 2 * n:5d}  {key == ref}")
```

</details>

> [!THEOREM] The scrypt tradeoff
> An algorithm that computes ROMix while storing only $S < N$ blocks needs time $\Omega(N^2/S)$, so its time-memory product is $\Omega(N^2)$.

> [!DEEPER] Going deeper: where the bound comes from
> A heuristic sketch: with $S$ evenly spaced blocks stored, the nearest one below a random position is on average about $N/(2S)$ steps away, so reading a missing block costs that many evaluations of $H$. The second loop makes $N$ reads the algorithm cannot predict, for a total of about $N \cdot N/(2S)$, which is $\Omega(N^2/S)$. The rigorous result is due to Alwen, Chen, Pietrzak, Reyzin and Tessaro (EUROCRYPT 2017): in the parallel random-oracle model, the cumulative memory complexity of scrypt, the sum of the memory in use over all steps, is $\Omega(N^2 w)$ for blocks of $w$ bits, the most that any function making $N$ sequential steps can have.

A constant product is scrypt's first limit: an attacker with half the memory does about twice the work, so chip area multiplied by time stays the same, and the tradeoff is linear. The second limit is the password-dependent read in phase 2, which a co-resident virtual machine on a shared host can observe through cache timing, a channel the chapter on [side channels](/side-channel-fundamentals) explains.

Litecoin and Dogecoin adopted scrypt as their proof of work to blunt the advantage ASICs had in Bitcoin's SHA-256 mining. They chose $N = 1024$, $r = 1$, $p = 1$, the program's parameters, which need only 128 KiB and fit in on-chip memory, and scrypt ASIC miners have dominated those networks for years. Memory-hardness protects only when the memory is large.

<Quiz id="q5" />

## Argon2 {#argon2}

The Password Hashing Competition called for designs in 2013 and received 24 entries by 31 March 2014. On 20 July 2015 it chose Argon2, by Alex Biryukov, Daniel Dinu and Dmitry Khovratovich of the University of Luxembourg, with special recognition for Catena, Lyra2, yescrypt and Makwa. RFC 9106 (September 2021) specifies it.

The inputs are the password $P$, the salt $S$, a memory size $m$ in KiB, a number of passes $t$ and a number of lanes $p$. Memory is an array of 1 KiB blocks in $p$ lanes of 4 slices each, with $m$ from $8p$ to $2^{32} - 1$ KiB. Each block comes from the previous block in its lane and a reference block chosen by an index function $\phi$:

$$B[i] = G\bigl(B[i-1],\, B[\phi(i)]\bigr).$$

From the second pass on, the result is XORed into the block it overwrites, $B[i] \leftarrow G(B[i-1], B[\phi(i)]) \oplus B[i]$. The compression function $G$ is built from the round function of BLAKE2b with added 64-bit multiplications, so a chip cannot evaluate it much faster than a CPU. Lanes are filled in parallel and may reference each other's earlier slices, so a defender can use several cores while each lane stays memory-hard. That is an advantage over scrypt, whose $p$ merely repeats independent ROMix runs.

![Four lanes of memory blocks, lane 0 to lane 3, each cut into four slices by dashed lines. The first two slices are shaded and headed data-independent references, the last two headed data-dependent references. In lane 1 a block being computed in slice 2 uses the block before it in its lane and a reference block in lane 3, slice 1, joined by a dashed arrow; in lane 0 a block in slice 1 references a block in slice 0 of the same lane. A legend gives the rule B of i equals G of the previous block and the reference block.](figures/argon2-lanes.svg)

*Figure 3. Argon2 memory with 4 lanes. Argon2id switches from data-independent to data-dependent references halfway through the first pass.*

The three variants differ only in how $\phi$ picks the reference block.

- **Argon2d** takes the index from the contents of the previous block, which depend on the password. It has the best tradeoff resistance and, like scrypt, leaks through memory-access side channels.
- **Argon2i** takes it from a generator fed with the pass, lane and slice numbers, the total numbers of blocks and passes, the variant and a counter. Neither the password nor the salt affects the access pattern, but the tradeoff resistance is weaker.
- **Argon2id** uses Argon2i addressing for the first half of the first pass (slices 0 and 1 of pass 0) and Argon2d addressing for the rest. RFC 9106 makes it the primary variant, which implementations must support.

On a shared cloud host, where another tenant may watch the cache, the choice is Argon2id. A single-user laptop encrypting its own disk has no co-resident observer, so Argon2d's stronger tradeoff resistance is defensible there, though Argon2id is the safe default everywhere.

> [!DEEPER] Going deeper: how much memory an attacker can save
> For scrypt the cumulative memory complexity is $\Omega(m^2)$, the best possible, but the tradeoff is linear, as the scrypt section showed. Argon2d punishes memory savings far more steeply. The designers' ranking-attack tables for one pass give a time penalty of about 1.5 at half the memory, 4 at a third, 20 at a quarter, 344 at a fifth and about 4700 at a sixth, and they conclude that an ASIC attacker cannot lower the time-area product once the memory is cut by a factor of about 4 or more (3 to 4 for one pass). For Argon2i the best lower bound, by Blocki and Zhou (TCC 2017) in the parallel pebbling model, is $\tilde\Omega(m^{1.75})$, against an attack costing $O(m^{1.768})$. An honest evaluation costs about $m^2$, so the attacker's possible saving is a factor of up to $m^2 / m^{7/4} = m^{1/4}$, which at $m = 2^{20}$ blocks is 32. That gap is the reason Argon2id finishes with data-dependent addressing.

<Quiz id="q6" />

## Choosing parameters and upgrading old hashes {#parameters}

RFC 9106 recommends two settings, both with a 128-bit salt and a 256-bit output: Argon2id with $t = 1$, $p = 4$, $m = 2^{21}$ KiB (2 GiB), or, where memory is tight, Argon2id with $t = 3$, $p = 4$, $m = 2^{16}$ KiB (64 MiB). libsodium's presets are INTERACTIVE (2 passes, 64 MiB), MODERATE (3 passes, 256 MiB) and SENSITIVE (4 passes, 1 GiB), all with one lane. OWASP's minimums for constrained servers are 19 MiB with $t = 2$ and $p = 1$, or equivalent trades: 46 MiB with $t = 1$, 12 MiB with $t = 3$, 9 MiB with $t = 4$ or 7 MiB with $t = 5$.

The rule, which is also RFC 9106's procedure, is to spend the memory you can afford, then raise $t$ to fill the time budget. On a login server memory is bounded by concurrency: concurrent logins times memory per hash. A server with 16 GiB that handles 50 logins at once can give each at most $16{,}384 / 50 = 327.68$ MiB. Choosing $m = 256$ MiB leaves headroom; with $t = 3$ and $p = 4$, the next step is to measure the time per check on the real machine and adjust $t$. A disk-encryption tool asks for the passphrase once at boot and can afford far more memory, while a tool that opens many protected files may need less.

There are three ways to move stored hashes to stronger parameters.

- **Rehash at login.** At login the server briefly has the password, so it checks the old hash, computes a new one and replaces it. Self-describing strings show which hashes are stale; the Python binding argon2-cffi offers `check_needs_rehash` and libsodium offers `crypto_pwhash_str_needs_rehash`. Users who never log in keep the old hash.
- **Wrap the old hash.** Replace every $h_{\text{old}} = H_{\text{old}}(\text{pw})$ at once with $H_{\text{new}}(h_{\text{old}})$ and compute $H_{\text{new}}(H_{\text{old}}(\text{pw}))$ at login. A thief of the wrapped table pays the new cost per guess, but old values leaked from a backup can still be attacked at the old speed.
- **Force a reset.** The strongest option and the worst for users, kept for hashes known to have leaked.

## PBKDF2 {#pbkdf2}

A key derivation function (KDF) turns keying material into keys, and the right one depends on the entropy of the input: a password needs a deliberately slow function and a random secret does not. PBKDF2, the oldest widely deployed password KDF, comes from PKCS #5 version 2.0 (RFC 2898, Kaliski, September 2000), revised as version 2.1 in RFC 8018 (Moriarty, Kaliski and Rusch, January 2017).

> [!DEFINITION] PBKDF2
> $\mathrm{PBKDF2}(P, S, c, dkLen)$ uses a pseudorandom function, usually HMAC with SHA-256 or SHA-1, keyed with the password $P$. For each block index $i = 1, 2, \dots$
> $$
> \begin{aligned}
> U_1 &= \mathrm{PRF}(P,\ S \,\|\, \mathrm{INT}(i)),\\
> U_j &= \mathrm{PRF}(P,\ U_{j-1}) \quad (j = 2, \dots, c),\\
> T_i &= U_1 \oplus U_2 \oplus \cdots \oplus U_c,
> \end{aligned}
> $$
> where $\mathrm{INT}(i)$ is $i$ as a 4-byte big-endian number. The output is $T_1 \,\|\, T_2 \,\|\, \cdots$ cut to $dkLen$ bytes.

![The salt S followed by INT(i) enters the first of a row of HMAC boxes, all keyed with the password P. The first box outputs U1, which feeds the second box giving U2, then a third giving U3, and after a gap the last box gives Uc. Each output also drops into one wide XOR box below, whose result is the block T(i) of the derived key.](figures/pbkdf2-chain.svg)

*Figure 4. One block of PBKDF2: a chain of HMAC calls whose outputs are all XORed together.*

XORing every $U_j$ makes the output depend on each iterate, so no shortcut can skip the early part of the chain; RFC 8018 presents it as an extra precaution. PBKDF2 uses constant memory for any $c$, which is why GPUs and ASICs run it well, yet it remains standard in WPA2 Wi-Fi, LUKS1 disk encryption and the PKCS standards. OWASP asks for at least 600,000 iterations with HMAC-SHA-256, 220,000 with HMAC-SHA-512, and 1,400,000 with HMAC-SHA-1 for legacy systems only. RFC 8018 still cites a floor of 1,000 iterations from NIST SP 800-132, long obsolete.

Two quirks come from [HMAC](/macs-and-hmac#hmac). The password is the HMAC key, so its two padded key blocks can be hashed once per guess and reused for all $c$ iterations, which makes each iteration cost 2 compression calls instead of 4, for the attacker and the defender alike. And a key longer than the 64-byte block is hashed first, so a long password and its SHA-256 digest give the same output. Neither breaks PBKDF2, but both matter when counting costs. The program uses the first and demonstrates the second.

```python title="pbkdf2.py"
# PBKDF2 built from HMAC (RFC 8018), checked against RFC 6070, the
# IEEE 802.11i example and hashlib. For learning only.
import hashlib
import hmac

def pbkdf2(name, password, salt, c, dklen):
    keyed = hmac.new(password, digestmod=name)   # pads hashed once per guess
    hlen, out = keyed.digest_size, b""
    for i in range(1, -(-dklen // hlen) + 1):    # block index INT(i)
        u = keyed.copy(); u.update(salt + i.to_bytes(4, "big")); u = u.digest()
        t = int.from_bytes(u, "big")
        for _ in range(c - 1):                   # U_2 ... U_c
            v = keyed.copy(); v.update(u); u = v.digest()
            t ^= int.from_bytes(u, "big")        # T_i = U_1 xor ... xor U_c
        out += t.to_bytes(hlen, "big")
    return out[:dklen]

for c, ref in [(1, "0c60c80f961f0e71f3a9b524af6012062fe037a6"),
               (4096, "4b007901b765489abead49d926f721d065a429c1")]:
    print(f"RFC 6070, c={c}:", pbkdf2("sha1", b"password", b"salt", c, 20).hex() == ref)
pmk = pbkdf2("sha1", b"password", b"IEEE", 4096, 32)   # WPA2: the SSID is the salt
print("WPA2 PMK:", pmk.hex()[:16], pmk == hashlib.pbkdf2_hmac("sha1", b"password", b"IEEE", 4096, 32))
pw = b"a long passphrase " * 6                         # 108 bytes, over one block
same = pbkdf2("sha256", pw, b"s", 3, 32) == pbkdf2("sha256", hashlib.sha256(pw).digest(), b"s", 3, 32)
print(len(pw), "byte password and its SHA-256 give the same key:", same)
```

```text output-of="pbkdf2"
RFC 6070, c=1: True
RFC 6070, c=4096: True
WPA2 PMK: f42c6fc52df0ebef True
108 byte password and its SHA-256 give the same key: True
```

**WPA2.** WPA2-Personal, fixed in IEEE 802.11i in 2004, derives its pairwise master key as $\mathrm{PMK} = \mathrm{PBKDF2\text{-}HMAC\text{-}SHA1}(\text{passphrase}, \text{SSID}, 4096, 256 \text{ bits})$ from a passphrase of 8 to 63 ASCII characters. The program reproduces the standard's example for the passphrase "password" on the network "IEEE". A SHA-1 output is 160 bits, so the 256-bit key needs $\lceil 256/160 \rceil = 2$ blocks. A captured handshake can be attacked offline, 4096 iterations is tiny by current norms, and because the SSID is the salt, networks with a common default name share one precomputation. WPA3-Personal replaces this path with SAE, short for Simultaneous Authentication of Equals, which is a password-authenticated key exchange built on Dragonfly (RFC 7664, Harkins, November 2015), the kind of protocol the [next chapter](/pake-and-multi-factor-authentication) develops.

<Quiz id="q7" />

## HKDF and password-based encryption {#hkdf-pbe}

[HKDF](/macs-and-hmac#hkdf), from RFC 5869 (Krawczyk and Eronen, May 2010), is meant for inputs that already have plenty of entropy, such as a Diffie-Hellman shared secret. Its extract step, $\mathrm{PRK} = \mathrm{HMAC}(\text{salt}, \text{IKM})$, concentrates the entropy of the input keying material into one pseudorandom key, with HashLen zero bytes as the default salt. Its expand step,

$$T(i) = \mathrm{HMAC}\bigl(\mathrm{PRK},\ T(i-1) \,\|\, \text{info} \,\|\, i\bigr),$$

with $T(0)$ empty and $i$ a single byte counting from 1, yields as many bytes as needed, each bound to its `info` label, up to $255 \times 32 = 8160$ bytes with SHA-256. The TLS 1.3 key schedule and Signal's Double Ratchet derive their keys this way.

HKDF must never be applied directly to a password. With no iteration count and no memory cost it runs at full hardware speed, an unsalted fast hash in disguise. RFC 5869 notes that extraction concentrates entropy but cannot create it, and points to PKCS #5 when a slow function is needed. The right chain is a slow password KDF first, then HKDF to split its output into subkeys.

**Password-based encryption** follows a fixed recipe:

$$
\begin{aligned}
&S \leftarrow \text{random salt},\\
&K = \mathrm{Argon2id}(\text{pw}, S, \text{params}),\\
&C = \mathrm{AEAD\text{-}Enc}(K, \text{nonce}, \text{plaintext}),
\end{aligned}
$$

storing $(S, \text{params}, \text{nonce}, C)$, with an authenticated cipher such as [AES-GCM or ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305). Its security is capped by the password: a 20-bit password gives at most 20 bits of security even under Argon2id, because a KDF raises the cost of each guess and adds no entropy. Deployed systems vary the recipe.

- **LUKS2** encrypts the disk with a random volume key, by default with AES-XTS (`aes-xts-plain64`, a 512-bit key, which is AES-256). The passphrase goes through Argon2id, the current cryptsetup default, and the result only decrypts a keyslot holding the volume key. There can be up to 32 keyslots, so changing a passphrase rewrites one keyslot and re-encrypts nothing. LUKS1 used PBKDF2.
- **age** derives a wrapping key from the passphrase with scrypt ($N = 2^{\text{work factor}}$, $r = 8$, $p = 1$), uses it to encrypt a 128-bit file key with ChaCha20-Poly1305, and encrypts the file in 64 KiB chunks.
- **OpenPGP**, in RFC 9580 (July 2024), added and recommends an Argon2 mode for passphrases, keeping the older iterated and salted mode, which is not memory-hard, as a fallback.
- **PKCS #12** files, the usual format for exporting a private key with its X.509 chain, typically use PBES2 from RFC 8018: PBKDF2 followed by a block cipher such as AES in CBC mode.
- **FileVault** on macOS, according to Apple, protects its key with the user's password entangled with a hardware key. An independent analysis of FileVault 2 on OS X Lion by Choudary, Grobert and Metz (2012) found PBKDF2-HMAC-SHA-256.

The choice of KDF follows from the entropy of the input.

| Input | KDF | Why |
|---|---|---|
| a user's password (login or vault) | Argon2id | low entropy: slow and memory-hard |
| a password in a legacy system | PBKDF2, many iterations | slow, widely supported |
| a Diffie-Hellman shared secret | HKDF | high entropy: fast is safe |
| a random master key, for subkeys | HKDF | high entropy, needs labels |
| output of a hardware token | HKDF | high entropy |

<Quiz id="q8" />

## A last exercise {#last-exercise}

A team stores each password as $\mathrm{HKDF\text{-}SHA256}$ of the password with a unique 16-byte salt, on the grounds that HKDF is a key derivation function. Their users' passwords have about 30 bits of entropy. An attacker with the table computes $10^{10}$ SHA-256 compressions per second, and one HKDF call with a 32-byte output costs about 8 compressions. How long does it take to search one user's whole password space, and what should the team have done?

> [!SOLUTION] Show solution
> 1. One guess costs about 8 compressions, so the attacker tests
>    $$\frac{10^{10}}{8} = 1.25 \times 10^{9}$$
>    guesses per second.
> 2. Searching all $2^{30}$ passwords for one user takes
>    $$\frac{2^{30}}{1.25 \times 10^{9}} \approx 0.86 \text{ s}.$$
>    The unique salts force a separate search per user, so a million users take about ten days of one GPU, and most accounts fall sooner because human passwords are far from uniform.
> 3. HKDF is the right tool for high-entropy secrets and the wrong one for passwords. The team should store Argon2id with a unique 16-byte salt, as much memory as their login concurrency allows, and a self-describing format, then rehash each user at the next login. At the assumed $10^{3}$ Argon2id guesses per second, one user's space takes about 12.4 days instead of under a second.
