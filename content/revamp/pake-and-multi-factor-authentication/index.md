---
title: "Password-Authenticated Key Exchange and Multi-Factor Authentication"
slug: "pake-and-multi-factor-authentication"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a password can produce a strong session key without handing an eavesdropper anything to test: SRP, oblivious PRFs, OPAQUE and CPace. Then the factors added on top of a password: HOTP and TOTP codes, FIDO2 keys and passkeys, and the timing leak in an ordinary equality check."
tags: [cryptography, pake, srp, oprf, opaque, cpace, webauthn, passkeys, totp, multi-factor-authentication, timing-attacks]
series: "cryptography"
series_order: 45
teaches: [crypto-pake-security-properties, crypto-srp, crypto-oprf, crypto-opaque, crypto-cpace, crypto-pake-standardisation, crypto-fido2-webauthn, crypto-passkeys, crypto-authentication-factors, crypto-hotp, crypto-totp, crypto-totp-limits, crypto-comparison-timing-leak, crypto-constant-time-compare]
mentions: [crypto-pake, crypto-balanced-and-augmented-pake, diffie-hellman, safe-primes, hmac, hkdf, scrypt, argon2id, spake2, oauth, tls-srp, 3dh]
prerequisites: [password-hashing-and-kdfs, man-in-the-middle-kems-and-forward-secrecy, diffie-hellman-and-ecdh, macs-and-hmac]
merged_from: []
---

The [previous chapter](/password-hashing-and-kdfs) made every guess against a stolen password database expensive. Hashing protects the stored records, but at each login the password itself still travels to the server inside TLS, and the server holds it in memory for a moment. This chapter asks for more. Its first half studies protocols in which a password produces a strong shared key while an eavesdropper, or even a fake server, learns nothing it could test at leisure: password-authenticated key exchange, with SRP, OPAQUE and CPace as the main designs. The second half turns to the factors people add on top of a password, the six-digit codes of HOTP and TOTP and the FIDO2 keys and passkeys that replace them, and ends with a small bug that undoes several of these designs: an equality check that returns early.

The programs model SRP, an oblivious PRF, OPAQUE and TOTP in a few lines of Python and check them against the test vectors printed in the RFCs. They are for learning; real systems use a vetted library.

## What a PAKE must achieve {#goal}

Two parties share a password $\pi$. It may be weak: a six-digit PIN typed into a car's screen, or a word from a short list. They want a session key $K$ that is as strong as a random 128-bit key. The [man-in-the-middle chapter](/man-in-the-middle-kems-and-forward-secrecy#mitm) showed that plain Diffie-Hellman cannot do this by itself, because an attacker in the middle runs one exchange with each side. Ordinary authenticated key exchange closes that hole with public-key certificates or long-term signature keys. A **password-authenticated key exchange** (PAKE) closes it with the password alone.

> [!DEFINITION] Password-authenticated key exchange
> Two parties who share a password $\pi$ run a protocol and both output a key $K$ such that
>
> - an eavesdropper who records the whole run learns nothing about $\pi$ or $K$;
> - an active attacker who takes part in a run can test at most one password guess in that run;
> - to anyone who does not know $\pi$, the key $K$ looks like a random string.

The second property is the unusual one. It does not say that an attacker learns nothing. An attacker who guesses the password correctly and runs the protocol will succeed, and one who guesses wrongly will see the run fail, so each run reveals whether one guess was right. The property says that this is the only thing a run reveals.

## Why the password cannot go into Diffie-Hellman directly {#naive}

The obvious way to mix a password into Diffie-Hellman is to use it as an exponent: the client sends $g^{\pi}$, or $g^{H(\pi)}$, and both sides build a key from it. Every such design fails against an eavesdropper. The value on the wire is a fixed function of the password, so Eve can compute $g^{\text{guess}}$ for each candidate on her own computer and compare. This is an **offline dictionary attack**, and nobody can count or slow her guesses.

The programs in this chapter share one group, the 1024-bit group that RFC 5054 publishes for SRP, because that RFC's test vectors use it. Its modulus is a safe prime $N = 2q + 1$ with $q$ also prime, and its generator is $g = 2$. The same RFC lists groups of 2048 bits and more, which new systems should prefer.

<details><summary>Full program: the shared group</summary>

```python title="srp_group.py"
# The 1024-bit group of RFC 5054, Appendix A: a safe prime N = 2q + 1
# with generator g = 2. Its test vectors use this group; 1024 bits is
# too small for new systems, which use 2048 bits or more.
N = int(
    "EEAF0AB9ADB38DD69C33F80AFA8FC5E86072618775FF3C0B"
    "9EA2314C9C256576D674DF7496EA81D3383B4813D692C6E0"
    "E0D5D8E250B98BE48E495C1D6089DAD15DC7D7B46154D6B6"
    "CE8EF4AD69B15D4982559B297BCF1885C529F566660E57EC"
    "68EDBC3C05726CC02FD4CBF4976EAA9AFD5138FE8376435B"
    "9FC61D2FC0EB06E3", 16)
g = 2
q = (N - 1) // 2          # prime: the squares mod N form a group of order q
```

</details>

A six-digit PIN is below $2^{20} = 1\,048\,576$, so Eve has about a million candidates. Because $g = 2$, she can step from $g^{i}$ to $g^{i+1}$ with one multiplication and walk the whole list.

```python title="naive_gpw.py"
# Folding a PIN into Diffie-Hellman the naive way: the client sends
# g^pin, and an eavesdropper finds the PIN on her own computer.
from srp_group import N, g

pin = 483916                    # a six-digit PIN, so it is below 2**20
sent = pow(g, pin, N)           # what travels on the wire

y = 1                           # Eve walks through g^0, g^1, g^2, ...
for guess in range(2 ** 20):    # one multiplication per candidate
    if y == sent:
        print("PIN", guess, "found after", guess + 1, "candidates")
        break
    y = y * g % N
```

The program reports the PIN 483916 after 483,917 candidates, in well under a second. Hashing the PIN first would change nothing important: Eve would hash each guess too, and a slow hash only multiplies her cost by a constant. The general lesson is that anything on the wire that depends only on the password is an offline test.

## One guess per run {#one-guess}

A PAKE moves the attacker from her own computer onto the network. To test a guess she has to run the protocol with the real server or the real device, and each run tests one guess. The defender can now count. A bank that locks an account after 10 wrong attempts gives an attacker against a random six-digit PIN a success probability of

$$
\frac{10}{10^{6}} = 10^{-5},
$$

where the offline attack above enumerates the whole space of $10^{6}$ PINs and wins with certainty. This is why the second property is the heart of the definition: it turns a weak secret into a usable one by making the attacker's guesses visible and countable. Nothing can do better, since an attacker can always type a guess into the real login page. A PAKE makes that online attack the best attack there is.

<Quiz id="q1" />

## Balanced and augmented PAKEs {#balanced}

The [man-in-the-middle chapter](/man-in-the-middle-kems-and-forward-secrecy#pake) introduced the two kinds of PAKE. In a **balanced** (symmetric) PAKE both parties hold the password itself. CPace and SPAKE2 are balanced, and they suit peer-to-peer settings such as pairing a phone with a Bluetooth headset or joining a Wi-Fi network, where both devices know the same code.

In an **augmented** (asymmetric) PAKE, or aPAKE, the server holds only a **verifier** derived from the password. SRP and OPAQUE are augmented, and they suit client-server login. The difference shows up when a server is breached. A balanced PAKE can run between a client and a server, but then the server stores data equivalent to the password, and a thief who copies it can log in as the user at once. A thief who copies an augmented server's verifiers must still mount an offline dictionary attack against each one before posing as a client.

<Quiz id="q2" />

## SRP, the Secure Remote Password protocol {#srp}

Tom Wu published SRP at NDSS in 1998. Its current form, SRP-6a, is specified for TLS in RFC 5054 (2007).

**Registration.** The client picks a random salt $s$ and computes

$$
\begin{aligned}
x &= H(s, H(I \,\|\, \texttt{":"} \,\|\, P)),\\
v &= g^{x} \bmod N,
\end{aligned}
$$

where $I$ is the username and $P$ the password. The server stores $(I, s, v)$. The verifier $v$ is a public key whose private key is derived from the password.

**Login.** Figure 1 shows the messages. The client picks a secret $a$ and sends $I$ and $A = g^{a}$. The server picks a secret $b$ and replies with the salt and

$$
B = kv + g^{b} \bmod N,
$$

where $k$ is a multiplier fixed by the group (in SRP-6a, a hash of $N$ and $g$). Both sides compute $u = H(A, B)$, then the shared value $S$ in their own way, and the key $K = H(S)$.

![Two vertical lanes, Client on the left and Server on the right. Above the server lane a box says it stores the salt s and v = g^x. Arrow right: I and A = g^a. Arrow left: s and B = kv + g^b. A band across both lanes: both compute u = H(A, B). Client box: S = (B − kg^x)^(a+ux). Server box: S = (A·v^u)^b. Both: K = H(S). Arrow right: M1 = H(A, B, K). Arrow left: M2 = H(A, M1, K).](figures/srp-flow.svg)

*Figure 1. One SRP login. Only the client can remove $kv$ from $B$, and only the server can raise $A v^{u}$ to the power $b$.*

The two computations agree. The client knows $x$, so it can subtract $kg^{x} = kv$ from $B$ and is left with $g^{b}$:

$$
\begin{aligned}
S_{\text{client}} &= (B - kg^{x})^{a + ux}\\
&= (g^{b})^{a+ux} = g^{ab + bux},\\
S_{\text{server}} &= (A v^{u})^{b}\\
&= (g^{a} g^{xu})^{b} = g^{ab + bux}.
\end{aligned}
$$

The term $kv$ is a blinding mask. Without it, $B$ would be an ordinary Diffie-Hellman value. With it, $B$ looks like a random group element to anyone who does not know $v$, and computing $S$ needs either $a$ and $x$ (the client's knowledge) or $b$ and $v$ (the server's). An eavesdropper who has $A$, $B$ and $s$ and guesses a password can compute a candidate $v$, but she still lacks $a$ and $b$, so she has nothing to compare against. Finally each side proves that it holds $K$. In Wu's simple form the client sends $M_1 = H(A, B, K)$ and the server answers $M_2 = H(A, M_1, K)$; standards differ in exactly which values these hashes include. A wrong password gives a different $S$, and the confirmation fails.

Two checks in RFC 5054 are easy to forget. The server must abort if $A \bmod N = 0$, and the client must abort if $B \bmod N = 0$. The [last exercise](#exercise) shows what goes wrong without them. The RFC also asks for secrets $a$ and $b$ of at least 256 bits.

The program below runs the registration and one login with the inputs of the RFC's Appendix B (user `alice`, password `password123`) and compares every intermediate value with the vectors printed there.

```python title="srp6a.py"
# SRP-6a with SHA-1 as in RFC 5054, checked against its test vectors.
# A model for learning; real systems use a vetted SRP library.
import hashlib
import srp_vectors as rfc
from srp_group import N, g

def H(*parts):                       # SHA-1 of the joined bytes, as a number
    return int.from_bytes(hashlib.sha1(b"".join(parts)).digest(), "big")

def pad(n):                          # big-endian, padded to the length of N
    return n.to_bytes(128, "big")

def x_of(salt, user, pw):            # x = H(s | H(I | ":" | P))
    return H(salt, hashlib.sha1(user + b":" + pw).digest())

v = pow(g, x_of(rfc.s, b"alice", b"password123"), N)   # stored at sign-up
k = H(pad(N), pad(g))
A = pow(g, rfc.a, N)                       # client -> server: "alice", A
B = (k * v + pow(g, rfc.b, N)) % N         # server -> client: s, B
u = H(pad(A), pad(B))
assert A % N != 0 and B % N != 0           # the RFC's abort checks

def client_S(pw):
    x = x_of(rfc.s, b"alice", pw)
    return pow(B - k * pow(g, x, N), rfc.a + u * x, N)

S_server = pow(A * pow(v, u, N), rfc.b, N)
print("v, k, A, B, u match RFC 5054:", (v, k, A, B, u) == (rfc.v, rfc.k, rfc.A, rfc.B, rfc.u))
print("client S == server S == RFC:", client_S(b"password123") == S_server == rfc.S)
print("wrong password gives same S:", client_S(b"password124") == S_server)
```

<details><summary>Full program: the RFC 5054 test vectors</summary>

```python title="srp_vectors.py"
# Inputs and results of RFC 5054, Appendix B (I = "alice").
def h(s):
    return int("".join(s.split()), 16)

s = bytes.fromhex("BEB25379 D1A8581E B5A72767 3A2441EE".replace(" ", ""))
a = h("""60975527 035CF2AD 1989806F 0407210B C81EDC04 E2762A56 AFD529DD
         DA2D4393""")
b = h("""E487CB59 D31AC550 471E81F0 0F6928E0 1DDA08E9 74A004F4 9E61F5D1
         05284D20""")
x = h("94B7555A ABE9127C C58CCF49 93DB6CF8 4D16C124")
k = h("7556AA04 5AEF2CDD 07ABAF0F 665C3E81 8913186F")
u = h("CE38B959 3487DA98 554ED47D 70A7AE5F 462EF019")
v = h("""7E273DE8 696FFC4F 4E337D05 B4B375BE B0DDE156 9E8FA00A 9886D812
         9BADA1F1 822223CA 1A605B53 0E379BA4 729FDC59 F105B478 7E5186F5
         C671085A 1447B52A 48CF1970 B4FB6F84 00BBF4CE BFBB1681 52E08AB5
         EA53D15C 1AFF87B2 B9DA6E04 E058AD51 CC72BFC9 033B564E 26480D78
         E955A5E2 9E7AB245 DB2BE315 E2099AFB""")
A = h("""61D5E490 F6F1B795 47B0704C 436F523D D0E560F0 C64115BB 72557EC4
         4352E890 3211C046 92272D8B 2D1A5358 A2CF1B6E 0BFCF99F 921530EC
         8E393561 79EAE45E 42BA92AE ACED8251 71E1E8B9 AF6D9C03 E1327F44
         BE087EF0 6530E69F 66615261 EEF54073 CA11CF58 58F0EDFD FE15EFEA
         B349EF5D 76988A36 72FAC47B 0769447B""")
B = h("""BD0C6151 2C692C0C B6D041FA 01BB152D 4916A1E7 7AF46AE1 05393011
         BAF38964 DC46A067 0DD125B9 5A981652 236F99D9 B681CBF8 7837EC99
         6C6DA044 53728610 D0C6DDB5 8B318885 D7D82C7F 8DEB75CE 7BD4FBAA
         37089E6F 9C6059F3 88838E7A 00030B33 1EB76840 910440B1 B27AAEAE
         EB4012B7 D7665238 A8E3FB00 4B117B58""")
S = h("""B0DC82BA BCF30674 AE450C02 87745E79 90A3381F 63B387AA F271A10D
         233861E3 59B48220 F7C4693C 9AE12B0A 6F67809F 0876E2D0 13800D6C
         41BB59B6 D5979B5C 00A172B4 A2A5903A 0BDCAF8A 709585EB 2AFAFA8F
         3499B200 210DCC1F 10EB3394 3CD67FC8 8A2F39A4 BE5BEC4E C0A3212D
         C346D7E4 74B29EDE 8A469FFE CA686E5A""")
```

</details>

```text id="srp-out"
v, k, A, B, u match RFC 5054: True
client S == server S == RFC: True
wrong password gives same S: False
```

SRP is deployed widely, often out of sight. Apple's escrow service for iCloud Keychain uses it so that a cluster of hardware security modules can check a user's iCloud security code, 1Password uses it for ordinary sign-in on top of TLS and for its recovery keys, and TLS-SRP is the RFC 5054 cipher-suite family itself. A 2024 security analysis by Dayanikli and Lehmann also lists Apple HomeKit and Telegram, and calls SRP-6a the most widely deployed augmented PAKE.

## What SRP leaves open {#srp-limits}

**A stolen verifier.** A thief who copies $(s, v)$ can test a guess with one exponentiation, $g^{H(s,\,\text{guess})} \stackrel{?}{=} v$, which is an offline dictionary attack. The verifier also lets the thief run the server's side of the protocol, so she can pose as the server to the user. She cannot log in as the user until she has found the password, which is what makes SRP augmented.

**Precomputation.** The verifier depends only on the password and the salt, and the server sends the salt to anyone who asks to log in as $I$, before any authentication. An attacker can therefore fetch Alice's salt today, compute $g^{H(s,\,w)}$ for every word $w$ in a large dictionary, and read off her password the moment a breach hands her $v$. The salt stops one table from serving all users, and it does nothing against a table aimed at one user.

**The group.** SRP lives in $\mathbb{Z}_N^{*}$ and needs both addition and multiplication modulo $N$, as in $kv + g^{b}$. A prime-order elliptic-curve group has only one operation, so SRP does not port to curves directly, and it keeps the large keys and slow arithmetic of finite-field groups. Both sides must also agree on $N$ and $g$: RFC 5054 requires a safe prime from a trusted source, and a client that accepts arbitrary parameters can be handed a weak group.

> [!DEEPER] Going deeper: the proof status of SRP
> For many years SRP had no proof in a standard PAKE model, and its versions (SRP-3, SRP-6, SRP-6a) patched edge cases one after another. In 2024 Dayanikli and Lehmann gave the first analysis of SRP-6a in the universal composability (UC) framework. They prove passive security from the hardness of computational Diffie-Hellman (CDH), with the hash functions modelled as random oracles, and active security under a new assumption they call additive simultaneous Diffie-Hellman together with gap CDH, in a variant of UC that grants the simulator a decisional Diffie-Hellman oracle. Later work has narrowed some of the gaps. Even with these results SRP remains weaker than OPAQUE on the two points above: the salt is public, and precomputation works.

<Quiz id="q3" />

## Oblivious pseudorandom functions {#oprf}

OPAQUE removes both weaknesses with one tool. An **oblivious pseudorandom function** (OPRF) is a two-party protocol for a keyed function $F_k$. The client holds an input $x$ and the server holds the key $k$. At the end the client learns $F_k(x)$ and nothing about $k$, and the server learns nothing about $x$ or about the output.

The standard construction, called 2HashDH, uses a group of prime order $q$ and two hash functions, $H$ into the group and $H'$ onto bit strings:

$$
F_k(x) = H'\bigl(x,\; H(x)^{k}\bigr).
$$

1. The client picks a random $r$ between 1 and $q - 1$ and sends $\alpha = H(x)^{r}$.
2. The server replies with $\beta = \alpha^{k}$.
3. The client raises $\beta$ to $1/r$, the inverse of $r$ modulo the group order $q$, and outputs $H'(x, \beta^{1/r})$.

Unblinding works because exponents add and multiply modulo $q$ in a group of order $q$:

$$
\beta^{1/r} = \bigl(H(x)^{rk}\bigr)^{1/r} = H(x)^{k}.
$$

The server sees only $\alpha$. For a random $r$, $H(x)^{r}$ is a uniformly random element of the group whatever $x$ is, so $\alpha$ carries no information about the password. RFC 9497 (December 2023) standardises this OPRF over prime-order groups, with a verifiable variant (VOPRF) in which the server proves it used the right key and a partially oblivious one (POPRF) that mixes a public input into the key. Its suites use elliptic curves such as ristretto255 with SHA-512 and P-256 with SHA-256. Its final step hashes the length-prefixed input, the unblinded element and a fixed label, which the toy below copies.

The toy works in the subgroup of order $q$ inside the RFC 5054 group, which consists of the squares modulo $N$. It hashes into that subgroup by squaring a hash, a shortcut that real elliptic-curve suites replace with a proper hash-to-curve map. Each of its three functions is one line of the protocol above, and the OPAQUE program below imports them.

<details><summary>Full program: the OPRF module</summary>

```python title="oprf.py"
# A toy 2HashDH oblivious PRF in the order-q subgroup of the RFC 5054
# group. For learning only: RFC 9497 uses elliptic-curve groups, a
# proper hash-to-group map and a vetted library.
import hashlib
from srp_group import N, q

def hash_to_group(x):             # square a hash: lands among the squares
    return pow(int.from_bytes(hashlib.sha512(x).digest(), "big"), 2, N)

def blind(x, r):                  # client: alpha = H(x)^r
    return pow(hash_to_group(x), r, N)

def evaluate(k, alpha):           # server: beta = alpha^k
    return pow(alpha, k, N)

def finalize(x, beta, r):         # client: beta^(1/r) = H(x)^k, then hash
    y = pow(beta, pow(r, -1, q), N)
    data = len(x).to_bytes(2, "big") + x + y.to_bytes(128, "big")
    return hashlib.sha256(data + b"Finalize").digest()
```

</details>

## OPAQUE {#opaque}

Stanislaw Jarecki, Hugo Krawczyk and Jiayu Xu presented OPAQUE at EUROCRYPT 2018. Its idea is to run the password through an OPRF whose key only the server holds, so the server never sees the password, at registration or at any login, and nothing usable about the password is public before a breach. The IRTF published it as RFC 9807 in July 2025, and the description here follows that RFC.

**Registration.** Figure 2 shows both phases.

1. The client blinds the password and the server evaluates it with an OPRF key $k$ for this client. The RFC derives each client's key from one server-wide seed and the client's credential identifier.
2. The client unblinds to get the OPRF output $y$, runs it through a slow key-stretching function (KSF), and combines the two into the **randomized password** $\text{rwd}$.
3. From $\text{rwd}$ the client derives a masking key. From $\text{rwd}$ and a fresh random nonce it derives a seed for its long-term key pair $(sk, pk)$ and an authentication key.
4. It builds the **envelope**, which is the nonce and a MAC tag over the nonce, the server's public key and the identities, and sends $pk$, the masking key and the envelope. The server stores these three as the client's record.

**Login.** The client blinds the password again with a fresh $r$ and sends $\alpha$ inside the first message of an authenticated key exchange. The server answers with $\beta$ and the record, encrypted under a pad derived from the masking key, so that a probe for a username that does not exist gets a reply that looks the same as a real one. The client recomputes $\text{rwd}$, checks the envelope's tag, re-derives $sk$, and both sides finish a 3DH key exchange, a triple Diffie-Hellman between their long-term and ephemeral keys, which gives the session key and authenticates each side.

![Two panels. Registration: the client sends alpha = H(pw)^r; the server, holding OPRF key k, returns beta = alpha^k; the client computes rwd and derives sk, pk and the envelope (nonce, tag), and sends pk, masking key and envelope; the server stores k, pk, masking key and envelope. Login: the client sends a fresh alpha with its first key-exchange message; the server returns beta and the masked record; the client recomputes rwd, checks the tag and re-derives sk; both finish 3DH and get the session key.](figures/opaque-flow.svg)

*Figure 2. OPAQUE registration and login. The password stays on the client; the server stores a per-client OPRF key and a record that is useless without that key.*

The toy below follows the RFC's key derivation and envelope with the scrypt configuration the RFC recommends ($N = 32768$, $r = 8$, $p = 1$, a salt of 16 zero bytes). It leaves out the masking and the 3DH exchange. It registers the password `tulip-42`, then logs in with the right password and with a wrong one, each time with a blinding value different from the one used at registration.

```python title="opaque_toy.py"
# Toy OPAQUE registration and login with the envelope of RFC 9807
# (no 3DH, no masking). For learning; use a vetted OPAQUE library.
import hashlib, hmac
from srp_group import N, g, q
from oprf import blind, evaluate, finalize

def mac(key, msg):
    return hmac.new(key, msg, "sha256").digest()

def client_keys(pw, k, r, nonce):        # the server only sees blind(pw, r)
    y = finalize(pw, evaluate(k, blind(pw, r)), r)
    y2 = hashlib.scrypt(y, salt=bytes(16), n=32768, r=8, p=1,
                        maxmem=2**26, dklen=32)        # the KSF
    rwd = mac(b"", y + y2)                             # randomized password
    sk = int.from_bytes(mac(rwd, nonce + b"PrivateKey\x01"), "big") % q
    auth_key = mac(rwd, nonce + b"AuthKey\x01")
    return auth_key, sk, pow(g, sk, N)

k = int.from_bytes(hashlib.sha256(b"OPRF key for alice").digest(), "big") % q
nonce = bytes(range(32))                 # random in real use; fixed here
key, _, pk = client_keys(b"tulip-42", k, 1234567, nonce)
record = (pk, nonce, mac(key, nonce + pk.to_bytes(128, "big")))
print("registration: server stores pk, nonce, tag; never the password")
for pw, r in [(b"tulip-42", 7654321), (b"tulip-43", 7654321)]:
    key, sk, pk2 = client_keys(pw, k, r, record[1])
    tag = mac(key, record[1] + record[0].to_bytes(128, "big"))
    print(pw.decode(), "tag valid:", hmac.compare_digest(tag, record[2]),
          "| same key pair:", pk2 == record[0])
```

```text id="opaque-out"
registration: server stores pk, nonce, tag; never the password
tulip-42 tag valid: True | same key pair: True
tulip-43 tag valid: False | same key pair: False
```

The right password reproduces the tag and the key pair although the server saw a different $\alpha$ each time, which is the unblinding identity at work. One wrong character changes the OPRF output, so the tag fails and the derived key pair is unrelated to the registered one.

> [!DEEPER] Going deeper: the envelope in the 2018 paper
> The EUROCRYPT paper describes a generic envelope: the client encrypts its private key (and the server's public key) under the randomized password with an authenticated cipher, and the server stores that ciphertext. RFC 9807 stores no private key at all. The client re-derives its key pair from $\text{rwd}$ and the nonce, so the envelope shrinks to a nonce and a tag. The RFC specifies 3DH as the key exchange and only sketches others, such as HMQV and SIGMA-I, in an appendix.

## A server breach under OPAQUE {#opaque-breach}

Suppose an attacker steals everything a server holds: the OPRF key $k$ and Alice's record. She can now test a guess: compute $F_k(\text{guess})$ herself, run the key-stretching function, derive the authentication key and check the envelope's tag. Offline guessing is still possible after a full breach, and nothing can prevent it, since the stolen data together with the right password must let someone log in.

What changes is the timing. SRP's verifier depends on the password and a public salt, so a table can be built before the breach. OPAQUE's record depends on the secret key $k$, which never left the server, so no work can be done in advance. Jarecki, Krawczyk and Xu call an aPAKE with this property **strong**, and OPAQUE was the first one, with a proof in the UC framework. After the breach each guess costs an OPRF evaluation plus a run of the key-stretching function, so the KSF decides how much protection is left. RFC 9807 leaves the KSF to the application, with Argon2id, scrypt and PBKDF2 as examples. Its recommended configurations use Argon2id with $m = 2^{21}$ KiB of memory, which is 2 GiB, $t = 1$ pass and $p = 4$ lanes, or scrypt as in the toy. An application that picks a fast KSF throws most of the post-breach protection away.

| | SRP-6a | OPAQUE |
|---|---|---|
| server stores | salt $s$, verifier $v$ | OPRF key, $pk$, envelope |
| public before a breach | the salt | nothing |
| precomputation | possible per user | impossible |
| groups | $\mathbb{Z}_N^{*}$ only | any prime-order group |
| analysis | UC, 2024, new assumption | UC proof with the design |
| standard | RFC 5054 (2007) | RFC 9807 (2025) |

<Quiz id="q4" />

## CPace, the CFRG selection and slow adoption {#cpace}

In March 2020 the Crypto Forum Research Group of the IRTF concluded a selection process for PAKEs and recommended two: **CPace** as the balanced PAKE and OPAQUE as the augmented one.

CPace is short enough to state in two lines. Both parties hash the password together with a session id and the parties' identities into a group element $G$, and then run Diffie-Hellman with $G$ as the generator:

$$
\begin{aligned}
G &= H_{\text{group}}(\pi, \text{sid}, \text{ids}),\\
K &= H(\text{sid}, G^{y_a y_b}, \text{transcript}).
\end{aligned}
$$

An eavesdropper sees $G^{y_a}$ and $G^{y_b}$ but not $G$, and every password candidate gives a different generator, so the transcript fits all of them equally well. An active attacker must commit to one generator, which means one password guess per run. CPace is simple and fast, which is what device pairing needs. As of December 2026 its specification, draft-irtf-cfrg-cpace-21 of April 2026, sits in the RFC Editor's queue without an RFC number. The other well-known balanced design, SPAKE2, became RFC 9382 in September 2023, and Wi-Fi's WPA3 uses its own balanced PAKE, SAE, which comes from the Dragonfly exchange of RFC 7664.

Despite this maturity, few websites log users in with a PAKE. Inertia plays a part: a login form that posts the password over TLS works with every browser and server today, while a PAKE needs new code on both ends at once. Two alternatives also took much of the ground a PAKE would have covered. OAuth 2.0 (RFC 6749, 2012) lets a site hand login to a few large identity providers, and WebAuthn removes the password altogether.

## FIDO2, WebAuthn and passkeys {#fido2}

**FIDO2** is the pair of the W3C's Web Authentication API (WebAuthn), which a web page calls, and the FIDO Alliance's Client to Authenticator Protocol (CTAP), which a browser uses to talk to a security key. The cryptography is a signature scheme.

- **Registration.** The authenticator, a USB key or the phone's secure hardware, makes a fresh key pair for this one service and gives the public key to the server. The private key stays in a TPM, a secure enclave or protected software.
- **Login.** The server sends a random challenge. The browser wraps it with the **origin** of the page, for example `https://bank.example`, and the authenticator signs the result together with a hash of the service's identifier. The server checks the signature with the stored public key and checks that the origin is its own.

This design changes what a breach and a phishing page can achieve. The server holds only public keys, so a stolen database contains nothing to crack. Each service gets its own key pair, so nothing is reused across sites. The credential is bound to the service's domain: on a look-alike domain the browser will not offer it at all, and a signature relayed from somewhere else carries the wrong origin and fails the server's check.

**Passkeys** are FIDO2 credentials for ordinary users, synced across a person's devices by the platform's keychain (iCloud Keychain or Google Password Manager) and opened locally with a fingerprint, a face or a PIN. This local check never reaches the server, whose side of the login stays a public-key signature check. Apple, Google and Microsoft announced expanded support on 5 May 2022 and rolled it out through 2022 and 2023. WebAuthn Level 2 became a W3C Recommendation in April 2021, and Level 3 replaced it as the current Recommendation on 25 August 2026, adding among other things flags that tell a server whether a credential can be backed up and whether it is, and an extension that derives secrets from a credential.

Passwords will coexist with passkeys for years. Commonly cited obstacles are old login systems that need re-engineering, users without suitable devices, and accounts that a family shares or that someone must reach in an emergency.

## Authentication factors and one-time codes {#factors}

Authentication factors come in three kinds: something the user **knows** (a password), something the user **has** (a phone or a hardware token), and something the user **is** (a fingerprint). A password is one factor, and **multi-factor authentication** asks for a second one of a different kind, so that a stolen password alone does not open the account.

The most common second factor is a six-digit code from an authenticator app. It comes from **HOTP**, the HMAC-based one-time password of RFC 4226:

$$
\begin{aligned}
M &= \text{HMAC-SHA-1}(K, C),\\
\mathrm{HOTP}(K, C) &= \mathrm{Truncate}(M) \bmod 10^{d},
\end{aligned}
$$

where $K$ is a secret shared by the app and the server, $C$ is an 8-byte big-endian counter and $d$ is the number of digits. **Dynamic truncation** picks 4 bytes out of the 20-byte HMAC: the low 4 bits of the last byte give an offset between 0 and 15, the 4 bytes starting there form a big-endian number, and clearing its top bit leaves a 31-bit integer.

RFC 4226's test key is the ASCII string `12345678901234567890`. For counter 0 the HMAC ends in the byte `b0`, so the offset is 0; the bytes there are `4c93cf18`, the 31-bit number is 1,284,755,224, and the six-digit code is 755224. For counter 1 the last byte is `ab`, the offset is 11, the bytes there are `41397eea`, and the code is 287082.

**TOTP**, from RFC 6238 (2011), replaces the counter with the time:

$$
\begin{aligned}
\mathrm{TOTP}(K) &= \mathrm{HOTP}(K, T),\\
T &= \left\lfloor \frac{t - T_0}{X} \right\rfloor,
\end{aligned}
$$

with $t$ the Unix time, $T_0 = 0$ and a step of $X = 30$ seconds by default. At $t = 59$ seconds, $T = 1$, so the app shows the counter-1 code 287082; with 8 digits, as in the RFC's table, it is 94287082. RFC 6238 also allows HMAC-SHA-256 and HMAC-SHA-512. RFC 4226 requires a key of at least 128 bits and recommends 160, the HMAC-SHA-1 output length. Apps usually receive the key as a Base32 string inside a QR code, a convention of authenticator apps that no RFC defines.

```python title="otp.py"
# HOTP (RFC 4226) and TOTP (RFC 6238) built on hmac, checked against
# the test vectors printed in both RFCs.
import hmac

def hotp(key, counter, digits=6, alg="sha1"):
    mac = hmac.new(key, counter.to_bytes(8, "big"), alg).digest()
    off = mac[-1] & 0x0F                  # low 4 bits of the last byte
    code = int.from_bytes(mac[off:off + 4], "big") & 0x7FFFFFFF
    return code % 10 ** digits

def totp(key, now, step=30, digits=6, alg="sha1"):
    return hotp(key, now // step, digits, alg)     # T0 = 0

key = b"12345678901234567890"
print("counter 1: HMAC", hmac.new(key, (1).to_bytes(8, "big"), "sha1").hexdigest())
print("HOTP, counters 0 to 9:", [hotp(key, c) for c in range(10)])
assert [hotp(key, c) for c in range(10)] == [755224, 287082, 359152,
        969429, 338314, 254676, 287922, 162583, 399871, 520489]
rfc6238 = {59: 94287082, 1111111109: 7081804, 1111111111: 14050471,
           1234567890: 89005924, 2000000000: 69279037, 20000000000: 65353130}
assert all(totp(key, t, digits=8) == c for t, c in rfc6238.items())
assert totp(key + key[:12], 59, digits=8, alg="sha256") == 46119246
assert totp(key * 3 + key[:4], 59, digits=8, alg="sha512") == 90693936
print("TOTP at t = 59 s, 8 digits:", totp(key, 59, digits=8))
print("TOTP at t = 59 s, 6 digits:", totp(key, 59))
print("all RFC 4226 and RFC 6238 vectors match")
```

```text id="otp-out"
counter 1: HMAC 75a48a19d4cbe100644e8ac1397eea747a2d33ab
HOTP, counters 0 to 9: [755224, 287082, 359152, 969429, 338314, 254676, 287922, 162583, 399871, 520489]
TOTP at t = 59 s, 8 digits: 94287082
TOTP at t = 59 s, 6 digits: 287082
all RFC 4226 and RFC 6238 vectors match
```

<Quiz id="q5" />

## Where one-time codes fall short {#totp-limits}

Clocks drift and people type slowly, so servers accept a few neighbouring codes. RFC 6238 recommends allowing at most one time step for network delay and permits a limited number of further steps for resynchronisation. A common choice accepts the current step and one on each side, three codes in all, so a random six-digit guess succeeds with probability $3/10^{6}$. Every extra step accepted widens the window for a guesser, which is one reason servers also limit attempts.

TOTP defeats **credential stuffing**, where an attacker tries passwords leaked from another site, because the password alone no longer suffices. It helps a little against phishing, since a code expires within about 30 seconds. Its weaknesses are structural.

- **Real-time relay.** A phishing page can forward the code to the real site while it is still valid. Figure 3 shows the relay.
- **Recoverable secrets.** The server must compute the same HMAC as the app, so it stores $K$ in a form it can use. A password hash is one-way, but a TOTP seed cannot be, and a breach of the seed database lets the attacker generate every user's codes.
- **No channel binding.** The code proves that someone knew it at some moment. It is not tied to the TLS connection or the session, so a session cookie stolen after login bypasses it completely.

![Two columns. Left column, TOTP: the victim's browser sends the password and code 287082 to the phishing site bank-login.example, which relays the same code to bank.example within 30 seconds; the bank accepts and the attacker is in. Right column, WebAuthn: the browser's signature names the origin bank-login.example; the phishing site relays it unchanged to bank.example, which sees the wrong origin and rejects it.](figures/relay.svg)

*Figure 3. A phishing relay. A code means the same thing wherever it is typed; a WebAuthn signature names the page it was made for.*

A FIDO2 security key used as a second factor closes the relay, because the signed data includes the origin that the browser itself observed. For accounts that need strong protection, an origin-bound credential is the recommended second factor, and a passkey removes the password as well.

<Quiz id="q6" />

## Timing leaks in comparisons {#timing}

All these schemes end in a comparison: a MAC tag against the expected tag, a TOTP code against the computed one, a session token against the stored one. The natural way to compare two byte strings stops at the first difference. Its running time then reveals how many leading bytes of the guess were right, and that small leak is enough to rebuild the secret.

Suppose an attacker controls the compared value, as with a session token or an API key. She fixes all bytes but the first and tries the 256 values of the first byte; the one that makes the comparison run a little longer is right. Then she moves to the second byte. A 32-byte token falls after at most

$$
32 \times 256 = 8192
$$

guesses, each repeated enough times to average out noise, where a blind search would need up to $2^{256}$. The cost grows linearly with the length of the secret instead of exponentially. The program below simulates the attack with a clock that counts the bytes the comparison examines.

```python title="byte_attack.py"
# A byte-by-byte attack on an early-exit comparison, simulated: the
# "time" a check takes is the number of bytes it looks at.
import hashlib, hmac

TOKEN = hashlib.sha256(b"session token of alice").digest()   # 32 bytes

def leaky_check(guess):                 # returns (accepted, time)
    for i in range(32):
        if guess[i] != TOKEN[i]:
            return False, i + 1         # stops at the first difference
    return True, 32

known, queries = b"", 0
for pos in range(32):
    for b in range(256):
        guess = known + bytes([b]) + bytes(31 - pos)
        ok, t = leaky_check(guess)
        queries += 1
        if ok or t > pos + 1:           # took longer: byte pos is right
            known += bytes([b])
            break
print("token recovered:", hmac.compare_digest(known, TOKEN))
print("queries used:", queries, "of at most", 32 * 256)
```

It recovers the whole token after 4,052 queries, about half the bound, because on average the right byte turns up halfway through the 256 candidates. Figure 4 shows the signal the attacker reads.

![A bar chart. The horizontal axis is the number of correct leading bytes in the guess, 0 to 6. The vertical axis is the number of bytes the early-exit comparison examines before it stops. The bars rise as a staircase: 1, 2, 3, 4, 5, 6, 7.](figures/timing-staircase.svg)

*Figure 4. An early-exit comparison examines one more byte for each correct leading byte, so its running time counts them.*

The fix is a **constant-time comparison**, whose running time does not depend on where or whether the inputs differ. In Python it is `hmac.compare_digest(a, b)`. It costs essentially nothing, so it belongs everywhere a secret is compared. Python's own `==` on bytes stops early too, but it compares with a single memory-compare call whose time barely changes with the position; a byte-by-byte Python loop shows the leak plainly. The [constant-time programming chapter](/constant-time-programming#compare) shows how such comparisons are written in C and what compilers can do to them.

> [!REALRUN] On a real machine
> This program times three comparisons of a 32-byte secret on one Linux machine, against a guess that is wrong in its first byte and one that is wrong only in its last byte, taking the fastest of nine batches of calls:
>
> ```python title="timing_real.py"
> # Real timings of three ways to compare a 32-byte secret with a guess
> # that is wrong in its first byte or only in its last byte.
> import hmac, time
>
> secret = bytes(range(32))
> early = bytes([255]) + secret[1:]        # differs in byte 0
> late = secret[:31] + bytes([255])        # differs in byte 31
>
> def loop_eq(a, b):                       # early exit, one byte at a time
>     for x, y in zip(a, b):
>         if x != y:
>             return False
>     return True
>
> def best(f, guess, n=20000):             # fastest of 9 batches, ns per call
>     runs = []
>     for _ in range(9):
>         t0 = time.perf_counter_ns()
>         for _ in range(n):
>             f(secret, guess)
>         runs.append((time.perf_counter_ns() - t0) / n)
>     return min(runs)
>
> for name, f in [("byte loop", loop_eq), ("bytes ==", bytes.__eq__),
>                 ("compare_digest", hmac.compare_digest)]:
>     e, l = best(f, early), best(f, late)
>     print(f"{name:14} wrong first byte {e:5.0f} ns, wrong last byte {l:5.0f} ns")
>     print(f"{name:14} time depends on where they differ: {l > 1.5 * e}")
> ```
>
> The timings themselves change from run to run, so only the verdict lines are shown:
>
> ```text id="timing-real-out"
> byte loop      time depends on where they differ: True
> bytes ==       time depends on where they differ: False
> compare_digest time depends on where they differ: False
> ```
>
> The byte loop takes several times longer when only the last byte is wrong. The other two do not change measurably at this length, although `==` still exits early inside its memory compare.

Password checks are a milder case. The value compared is the output of a salted KDF, and an attacker who does not know the salt cannot choose a guess whose hash has a given first byte, so she cannot walk the stored hash byte by byte. Using one constant-time routine for every secret comparison is still simpler than deciding case by case. A common misconception holds that a slow hash makes timing irrelevant. The attacker measures the comparison, and a slow step before it only adds the same delay to every guess.

Network noise makes remote timing attacks harder without stopping them. Crosby, Wallach and Riedi (2009) showed that with enough samples an attacker can distinguish timing differences of about 20 µs across the Internet and about 100 ns on a local network. The timeless timing attacks of Van Goethem and others (2020) send two requests that arrive together and read only which answer comes back first, which removes the jitter and resolves differences of about 100 ns remotely. The [timing attacks chapter](/timing-attacks-on-software#remote) covers these measurements in detail.

<Quiz id="q7" />

## A last exercise {#exercise}

An SRP server forgets the check $A \bmod N \ne 0$. An attacker who does not know Alice's password connects as `alice` and sends $A = 0$. What value $S$ does the server compute, and what can the attacker do with it? Would sending $A = N$ or $A = 2N$ work as well?

> [!SOLUTION] Show solution
> 1. The server computes $S = (A v^{u})^{b} \bmod N$. With $A = 0$ the base is $0 \cdot v^{u} = 0$, so $S = 0$ whatever $v$, $u$ and $b$ are.
> 2. The attacker knows $S = 0$ without knowing the password, so she computes $K = H(0)$ herself, sends a valid confirmation $M_1 = H(A, B, K)$ and is logged in as Alice.
> 3. Any multiple of $N$ reduces to 0 modulo $N$, so $A = N$ and $A = 2N$ give the same $S = 0$. That is why the RFC tests $A \bmod N$ instead of $A$ itself.
> 4. Zero is not an element of the group $\mathbb{Z}_N^{*}$ at all, so the check is a membership test. The client's matching test on $B \bmod N$ applies the same rule in the other direction: neither side accepts a value that lies outside the group.

The [next chapter](/tls-1-3-handshake) moves from passwords to the protocol that carries most logins today, the TLS 1.3 handshake.
