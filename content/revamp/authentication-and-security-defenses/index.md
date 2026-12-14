---
title: "User Authentication and Implementing Security Defenses"
slug: "authentication-and-security-defenses"
date: "2026-12-13"
updated: "2026-12-13"
description: "How an operating system decides who is at the keyboard, with salted slow password hashes, one-time passwords, biometrics and multifactor login, and how layered defenses such as intrusion detection, firewalls, sandboxing, logging and code signing protect a running system."
tags: [operating-systems, security, authentication, passwords, salting, totp, mfa, intrusion-detection, firewalls, sandboxing, defense-in-depth]
series: "Operating Systems"
series_order: 53
teaches: [password-hashing-salting, mfa, defense-in-depth, firewalls, sandboxing, auditing]
mentions: [password-entropy, brute-force, dictionary-attack, rainbow-tables, slow-hash, etc-shadow, hotp, totp, biometrics-far-frr, security-policy, vulnerability-assessment, integrity-checking, intrusion-detection, base-rate-fallacy, antivirus, seccomp, cidr, dmz, aslr, nx-bit, code-signing, windows-access-token, dacl]
prerequisites: [the-security-problem-and-program-threats, viruses-worms-and-network-threats, cryptography-for-operating-systems]
merged_from: []
---

Every permission check in an operating system starts from one question: which user is running this program? File permission bits, access-control lists and every protection rule in the chapters that follow depend on the answer. This chapter first shows how a system establishes that answer, which is called **authentication**, and then how the defenses of a real system fit together around it, against the threats of [the security problem](/the-security-problem-and-program-threats) and [network threats](/viruses-worms-and-network-threats#network-threats).

**Prerequisites:** cryptographic hashes, HMAC and RSA signatures from [Cryptography for operating systems](/cryptography-for-operating-systems), and the setuid bit from [file protection](/directories-links-and-file-protection#special-bits).

## Three kinds of proof {#three-factors}

A user proves an identity with one of three kinds of evidence, called **factors**.

- **Something you know:** a password or a PIN.
- **Something you have:** a phone or a hardware token.
- **Something you are:** a fingerprint, a face or the pattern of veins in a palm.

Passwords are the most common factor and, handled carelessly, the weakest. In the basic scheme Alice types her name and password, and the system compares the password with the record it stored for alice. A password can also guard a single resource or access mode, such as one password to read a file and another to update it. The scheme works only while the secret stays with its owner: anyone else who learns it is, as far as the system can tell, Alice.

## How passwords leak {#password-leaks}

Passwords escape in six common ways.

- **Guessing:** a pet's name or a birthday, or, by **brute force**, every possible password in turn.
- **Shoulder surfing:** someone watches the keyboard.
- **[Sniffing](/viruses-worms-and-network-threats#sniffing-spoofing):** the password is read off the network.
- **Exposure:** it is written on a note stuck to the monitor.
- **Sharing:** the user gives it to a friend.
- **Reuse:** one site leaks, and every account with the same password opens.

A system-generated random password is strong but hard to remember, so users write it down. **Aging** forces a change every few months, though current NIST guidance (SP 800-63B) advises against it, since users then make predictable changes, and asks for a change only after a suspected leak. A **history** forbids reusing an old password. Against online guessing, the system **locks** an account after a few failures or adds a delay between attempts.

**Problem.** A phone uses a 4-digit PIN. A script sends one guess every 20 ms. How long does it take on average with no limit, and what is the attacker's chance of success if the phone locks after 5 wrong tries?

> [!SOLUTION] Show solution
>
> 1. Each of the 4 digits has 10 values, so there are $10^4 = 10000$ PINs, from 0000 to 9999.
> 2. The right PIN is equally likely to be anywhere in the list, so on average the attacker finds it halfway through, after 5000 guesses:
>
>    $$
>    5000 \times 20\ \text{ms} = 100\ \text{s}.
>    $$
>
> 3. With the lockout the attacker gets 5 guesses out of 10000:
>
>    $$
>    \frac{5}{10000} = 0.05\%.
>    $$
>
> 4. The lockout protects only the login screen. If the stored password file leaks, the attacker guesses **offline** on their own hardware at full speed, and nothing locks.

In Proses, after a few free tries each failure doubles the wait, and the fifth locks the account.

<ProsesReplay input="verify/proses/lockout.json" label="Replay the lockout in Proses" />

## Counting guesses: entropy {#entropy}

The work of a brute-force attack is measured in **bits of entropy**. If a password has $L$ symbols, each chosen at random from an alphabet of $N$ symbols, there are $N^L$ possible passwords, and

$$
H = L \log_2 N \ \text{bits}.
$$

Here $\log_2 N$ is the power of 2 that gives $N$; for example $\log_2 8 = 3$. Each random symbol adds $\log_2 N$ bits, each extra bit doubles the space, and brute force needs half the space on average.

| Alphabet | $N$ | bits per symbol |
|:--|--:|--:|
| digits | 10 | 3.32 |
| lowercase letters | 26 | 4.70 |
| letters and digits | 62 | 5.95 |
| printable ASCII | 95 | 6.57 |
| one word from a 7776-word list | 7776 | 12.92 |

The 7776-word list is the dice-word method: $7776 = 6^5$, so five throws of a die pick one word.

> [!DEEPER] Going deeper: why bits are an exponent
>
> Since $N = 2^{\log_2 N}$,
>
> $$
> N^L = \bigl(2^{\log_2 N}\bigr)^L = 2^{L \log_2 N}.
> $$
>
> So $H$ is the exponent of 2 that counts the passwords, and a difference in bits is a ratio of work. The formula measures the method of choosing, and holds only if every symbol really is random.

**Problem.** A password file leaks and the hash is fast: the attacker makes $10^{10}$ guesses per second. Password A is 8 random lowercase letters; password B is 12 random letters and digits. Find the entropy and the average time to crack each.

> [!SOLUTION] Show solution
>
> 1. A has $8 \times 4.70 = 37.6$ bits. The space is $26^8 \approx 2.09 \times 10^{11}$, so the average is
>
>    $$
>    \frac{1.04 \times 10^{11}}{10^{10}} = 10.4\ \text{s}.
>    $$
>
> 2. B has $12 \log_2 62 \approx 71.5$ bits. The space is $62^{12} \approx 3.23 \times 10^{21}$, half of it is $1.61 \times 10^{21}$, and
>
>    $$
>    \begin{aligned}
>    \frac{1.61 \times 10^{21}}{10^{10}} &= 1.61 \times 10^{11}\ \text{s}\\
>    &\approx 5100\ \text{years},
>    \end{aligned}
>    $$
>
>    using about $3.16 \times 10^{7}$ seconds per year.
> 3. Two traps: forgetting the half doubles the answer, and bits are an exponent. B has 34 more bits than A, so it is about $2^{34}$, roughly $1.5 \times 10^{10}$, times harder.

The formula assumes random choice. `Password1` has 9 symbols from the 62-symbol alphabet, $9 \times 5.95 = 53.6$ bits by the formula, but a **dictionary attack** tries common passwords, words, names and dates first, with patterns such as a capital first letter and a final digit, and finds it within a few million guesses, well under a second. A random passphrase of 4 dice words has $4 \times 12.92 = 51.7$ bits, and 5 words give 64.6 bits, about 45 years on average at $10^{10}$ guesses per second. Entropy is only as large as the randomness of the method used to choose.

<details><summary>A program that prints these numbers</summary>

```c title="entropy.c"
#include <math.h>
#include <stdio.h>

static const double RATE = 1e10;          /* guesses per second */

static void attack(const char *name, double n, int len, double rate)
{
    double bits = len * log2(n);
    double secs = pow(n, len) / 2 / rate;  /* half the space, on average */
    printf("%-18s %5.1f bits  %9.3g s = %9.3g years\n",
           name, bits, secs, secs / (365.25 * 86400));
}

int main(void)
{
    int alphabet[] = {10, 26, 62, 95, 7776};
    for (int i = 0; i < 5; i++)
        printf("N = %4d: %.2f bits per symbol\n", alphabet[i], log2(alphabet[i]));
    attack("A: 8 lowercase", 26, 8, RATE);
    attack("B: 12 alnum", 62, 12, RATE);
    attack("6 printable", 95, 6, RATE);
    attack("4 dice words", 7776, 4, RATE);
    attack("5 dice words", 7776, 5, RATE);
    attack("A, k = 100000", 26, 8, RATE / 1e5);
    return 0;
}
```

It prints (compile with `-lm`):

```text output-of="entropy"
N =   10: 3.32 bits per symbol
N =   26: 4.70 bits per symbol
N =   62: 5.95 bits per symbol
N =   95: 6.57 bits per symbol
N = 7776: 12.92 bits per symbol
A: 8 lowercase      37.6 bits       10.4 s =  3.31e-07 years
B: 12 alnum         71.5 bits   1.61e+11 s =  5.11e+03 years
6 printable         39.4 bits       36.8 s =  1.16e-06 years
4 dice words        51.7 bits   1.83e+05 s =   0.00579 years
5 dice words        64.6 bits   1.42e+09 s =        45 years
A, k = 100000       37.6 bits   1.04e+06 s =    0.0331 years
```

The last line uses the slow hash of the section on [slow hashes](#slow-hashes).

</details>

<Quiz id="q1" />

## Storing passwords: hashes and salts {#storing-passwords}

The system must store something to compare against, and each obvious choice fails.

- **Plain text.** Any leak, or any curious administrator, sees every password.
- **Encryption.** The login check needs the key on the same machine, so an attacker who steals the file steals the key too.
- **A hash.** The system stores only $H(\text{password})$ for a one-way function $H$, and at login compares $H(\text{typed})$ with it. Nobody can turn the hash back into the password, and that includes the system itself. This is the Unix scheme, and modern systems also keep the hashes in a file only root can read.

A bare hash still has a weakness. Here $H$ is SHA-256, shortened to 8 hex digits, and alice and carol both chose `mango42`:

| user | password | $H(\text{password})$ |
|:--|:--|:--|
| alice | mango42 | a5c9cccf |
| bob | tiger7 | 1e3bf343 |
| carol | mango42 | a5c9cccf |

Equal passwords give equal hashes, so the file reveals that alice and carol share a password, and cracking one cracks both. Worse, an attacker can hash a whole dictionary before any breach and keep a table from hash to password; after a leak each hash is one lookup. **Rainbow tables** are a compressed form of such a table.

### Salt {#salt}

The cure is a **salt**: when a password is set, the system picks a random value for that user and stores the salt together with $H(\text{salt} \parallel \text{password})$, where $\parallel$ means the two strings written one after the other. With salts 7f3a, 2b8d and c91e, alice's hash becomes ede7e731 and carol's becomes 08fd2f10, so equal passwords no longer show up as equal hashes. At login the system rehashes the typed password with alice's stored salt. The salt is no secret; it only has to differ between users, which makes a table built in advance useless.

In Proses, two of four made-up accounts share a password. This replay starts unsalted, so their equal hashes show; switch the salt on and they differ.

<ProsesReplay input="verify/proses/unsalted.json" label="Replay the unsalted password file in Proses" />

On most Linux systems the salted hashes live in `/etc/shadow`, one line per user with colon-separated fields (Figure 1, hash shortened).

![The line alice:\$6\$7f3a\$ede7e731:20089:0:99999:7::: at the top, with each field coloured. Below, one row per field: alice is the user name; \$6\$ names the algorithm, SHA-512 crypt; 7f3a is the salt, stored in the clear; ede7e731 is the hash of salt and password; 20089 is the day of the last change, counted from 1 January 1970; 0 is the minimum number of days between changes; 99999 is the maximum, so the password never expires; 7 is the number of warning days before expiry. A note says the file is readable only by root and the shadow group.](figures/shadow-line.svg)

*Figure 1. One line of /etc/shadow, field by field.*

The id `$6$` means SHA-512 crypt; newer Ubuntu and Debian systems write `$y$`, for **yescrypt**, a slow hash. Day 20089 is 1 January 2025. The world-readable `/etc/passwd` has only an `x` in its password field.

The C library function `crypt` takes a password and a setting such as `$6$7f3a$` and returns the setting followed by the hash. To check a login, pass the whole stored field as the setting, so that `crypt` reuses its algorithm and salt.

```c title="salt.c"
#include <crypt.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char *user[] = {"alice", "bob", "carol"};
    const char *pass[] = {"mango42", "tiger7", "mango42"};
    const char *setting[] = {"$6$7f3a$", "$6$2b8d$", "$6$c91e$"};
    char stored[3][128];

    for (int i = 0; i < 3; i++) {          /* setting the passwords */
        strcpy(stored[i], crypt(pass[i], setting[i]));
        printf("%-5s %.24s...\n", user[i], stored[i]);
    }
    const char *typed[] = {"mango42", "Mango42"};
    for (int t = 0; t < 2; t++) {          /* alice logs in */
        const char *h = crypt(typed[t], stored[0]);   /* reuses her salt */
        printf("alice types %s: %s\n", typed[t],
               strcmp(h, stored[0]) == 0 ? "accept" : "reject");
    }
    return 0;
}
```

Linked with `-lcrypt`, it prints the start of each real 86-character hash:

```text output-of="salt"
alice $6$7f3a$TcZSJJLECSS5ARzk...
bob   $6$2b8d$ax4VBgj.P3FCKiSn...
carol $6$c91e$0Cc8s8ogBCXVFXIQ...
alice types mango42: accept
alice types Mango42: reject
```

**Problem.** A leaked file has $10^6$ users. The attacker's dictionary has $10^8$ candidates and the hash runs at $10^{10}$ per second. How long does it take to try the whole dictionary against every user, without salts and with salts?

> [!SOLUTION] Show solution
>
> 1. Without salts, a candidate has the same hash for every user, so each candidate is hashed once and looked up among all the stored hashes at the same time:
>
>    $$
>    \frac{10^8}{10^{10}} = 0.01\ \text{s}.
>    $$
>
> 2. With salts, a hash computed with alice's salt is useless for bob. Every user needs their own $10^8$ hashes:
>
>    $$
>    \begin{aligned}
>    \frac{10^6 \times 10^8}{10^{10}} &= 10^4\ \text{s}\\
>    &\approx 2.8\ \text{hours}.
>    \end{aligned}
>    $$
>
> 3. Salting multiplied the work by the number of users and killed precomputed tables. A single targeted user still costs only $10^8$ hashes, 0.01 s; that needs a slow hash.

<Quiz id="q2" />

### Slow hashes {#slow-hashes}

SHA-256 is designed to be fast, which suits files and hurts passwords, because the attacker's guesses are fast too. A **slow hash** hashes salt and password, hashes the result again, and so on $k$ times, the **cost factor**. PBKDF2 (password-based key derivation function 2) repeats a hash $k$ times and bcrypt has a cost setting; scrypt, yescrypt and Argon2 also demand much memory per guess, which blunts a GPU running thousands of hashes in parallel. A login pays the cost once; the attacker pays it on every guess.

**Problem.** The same attacker, $10^{10}$ plain hashes per second, now faces a hash repeated $k = 100000$ times. Redo password A and the salted dictionary attack on $10^6$ users.

> [!SOLUTION] Show solution
>
> 1. One guess now costs $10^5$ hashes, so the rate is $10^{10} / 10^5 = 10^5$ guesses per second.
> 2. Password A: $1.04 \times 10^{11} / 10^5 = 1.04 \times 10^6$ s. A day has 86400 s, so this is about 12 days, against 10.4 s before.
> 3. Salted dictionary: $10^{14} / 10^5 = 10^9$ s, about 32 years, against 2.8 hours before.
> 4. A single targeted user: $10^8 / 10^5 = 1000$ s, about 17 minutes.
> 5. A slow hash buys time only. `123456` tops every dictionary and falls in the first few guesses however slow the hash.

> [!REALRUN] On a real machine
>
> This program times one `crypt` call at three SHA-512 crypt costs and at the yescrypt default (`crypt_gensalt` makes a random yescrypt setting). It ran on an Intel Core i9-13900K under Linux.
>
> ```c title="cost.c"
> #define _POSIX_C_SOURCE 200809L
> #include <crypt.h>
> #include <stdio.h>
> #include <time.h>
>
> static double now(void)
> {
>     struct timespec ts;
>     clock_gettime(CLOCK_MONOTONIC, &ts);
>     return ts.tv_sec + ts.tv_nsec / 1e9;
> }
>
> int main(void)
> {
>     const char *setting[] = {"$6$rounds=1000$7f3a$", "$6$rounds=10000$7f3a$",
>                              "$6$rounds=100000$7f3a$",
>                              crypt_gensalt("$y$", 0, NULL, 0)};
>     for (int i = 0; i < 4; i++) {
>         double t0 = now();
>         crypt("mango42", setting[i]);
>         printf("%-24.24s %8.2f ms\n", setting[i], (now() - t0) * 1e3);
>     }
>     return 0;
> }
> ```
>
> ```text output-of="cost"
> $6$rounds=1000$7f3a$         0.25 ms
> $6$rounds=10000$7f3a$        1.87 ms
> $6$rounds=100000$7f3a$      18.61 ms
> $y$j9T$9Uv4tZJrRhufwATNo     8.60 ms
> ```
>
> The time grows roughly in proportion to the rounds. Even 18.6 ms is unnoticeable at a login prompt, and it caps one core at about 54 guesses per second.

<Quiz id="q3" />

> [!PROSES] Practice in Proses
> - [Passwords, salted and hashed](proses:topic/prot-passwords) stores accounts and checks a login by recomputing.
> - [Why a salt?](proses:exercise/prt-x-salt) asks what a salt prevents.
> - [Why a slow hash?](proses:exercise/prt-x-slow) asks who pays for slowness.

## One-time passwords {#one-time-passwords}

A sniffed password works again tomorrow. A **one-time password** (OTP) is valid for one login only. The system and the user share a secret. At login the system sends a **challenge**, or seed, say 4817; the user applies a function $f$ to the secret and the seed and sends only the result, which the system recomputes and compares. The secret never crosses the network, and the next login uses a different seed. Paired passwords and **code books**, lists of passwords each used once, are older forms. Hardware tokens and phone apps compute $f$; a token guarded by a PIN gives two factors.

### HOTP and dynamic truncation {#hotp}

**HOTP**, the HMAC-based one-time password, replaces the seed with a counter. The token and the server share a secret key $K$ and a counter $C$, and

$$
\begin{aligned}
\text{code} = {}&\text{Truncate}\bigl(\text{HMAC}(K, C)\bigr)\\
&\bmod 10^6 .
\end{aligned}
$$

HOTP uses [HMAC](/cryptography-for-operating-systems#mac) with SHA-1, whose 20-byte (160-bit) tag is far too long to type, so **dynamic truncation** picks 31 bits out of it (Figure 2).

1. The low 4 bits of the last byte, byte 19, give an offset from 0 to 15. Here byte 19 is hex 36, so the offset is 6; four bytes from any offset fit inside the 20.
2. Take bytes 6 to 9: d0 f0 49 48. The offset comes from the HMAC itself, so the position changes from code to code.
3. Clear the top bit: d0 is 1101 0000, and AND with 0111 1111 gives 0101 0000, hex 50. The 31 bits left are never negative, even read as a signed integer.
4. Hex 50f04948 is 1,357,924,680, and $\bmod 10^6$ keeps the last 6 digits: the code is 924680.

![Twenty byte cells in two rows of ten, numbered 0 to 19: 1f 86 98 69 0e 02 d0 f0 49 48 in the first row and a5 31 7c 04 e2 9b 55 71 c8 36 in the second. Byte 19, 36, is highlighted, and a note below says that its low 4 bits give offset 6. Bytes 6 to 9, d0 f0 49 48, are highlighted. Five numbered steps below: offset 6; bytes 6 to 9; clear the top bit to get 50; read 50f04948 as 1,357,924,680; take it modulo 10 to the 6 to get the code 924680.](figures/hotp-truncation.svg)

*Figure 2. Dynamic truncation turns a 20-byte HMAC into a 6-digit code.*

In C the truncation is a few shifts and masks. The second array is the real HMAC-SHA-1 tag that the HOTP standard, RFC 4226, lists for its test key at counter 0.

```c title="hotp.c"
#include <stdint.h>
#include <stdio.h>

/* Dynamic truncation of a 20-byte HMAC-SHA-1 result to a 6-digit code. */
static uint32_t truncate31(const uint8_t h[20])
{
    int off = h[19] & 0x0f;               /* low 4 bits of the last byte */
    return (uint32_t)(h[off] & 0x7f) << 24 | (uint32_t)h[off + 1] << 16
         | (uint32_t)h[off + 2] << 8 | h[off + 3];
}

int main(void)
{
    const uint8_t example[20] = {0x1f, 0x86, 0x98, 0x69, 0x0e, 0x02, 0xd0,
        0xf0, 0x49, 0x48, 0xa5, 0x31, 0x7c, 0x04, 0xe2, 0x9b, 0x55, 0x71,
        0xc8, 0x36};
    const uint8_t rfc_count0[20] = {0xcc, 0x93, 0xcf, 0x18, 0x50, 0x8d, 0x94,
        0x93, 0x4c, 0x64, 0xb6, 0x5d, 0x8b, 0xa7, 0x66, 0x7f, 0xb7, 0xcd,
        0xe4, 0xb0};
    const uint8_t *mac[2] = {example, rfc_count0};
    for (int i = 0; i < 2; i++) {
        uint32_t bin = truncate31(mac[i]);
        printf("offset %2d  31-bit value %10u  code %06u\n",
               mac[i][19] & 0x0f, (unsigned)bin, (unsigned)(bin % 1000000));
    }
    return 0;
}
```

```text output-of="hotp"
offset  6  31-bit value 1357924680  code 924680
offset  0  31-bit value 1284755224  code 755224
```

The second line matches the standard's code for that key, and `%06u` keeps a leading zero such as in 012345. After each use both sides add 1 to $C$. Pressing the token's button without logging in moves its counter ahead of the server's, so the server also tries the next few counters and, on a match, moves its own counter forward.

### TOTP: the counter from the clock {#totp}

**TOTP**, the time-based one-time password used by phone authenticator apps, takes the counter from the clock. With Unix time $T$, the number of seconds since 1 January 1970,

$$
C = \left\lfloor \frac{T}{30} \right\rfloor ,
$$

where $\lfloor x \rfloor$ drops everything after the point.

**Problem.** With 30-second steps, a code is shown at $T = 1{,}800{,}000{,}045$. Which counter is it, and when does it expire? The server also accepts one step either side. If the user types the code at $T = 1{,}800{,}000{,}061$, is it accepted?

> [!SOLUTION] Show solution
>
> 1. $1{,}800{,}000{,}045 / 30 = 60{,}000{,}001.5$, so $C = 60{,}000{,}001$.
> 2. That step began at $60{,}000{,}001 \times 30 = 1{,}800{,}000{,}030$ and lasts through $1{,}800{,}000{,}059$, so 15 seconds are left.
> 3. The window holds counters 60,000,000 to 60,000,002, 90 seconds in all, because typing takes time and clocks drift.
> 4. $1{,}800{,}000{,}061 / 30 = 60{,}000{,}002.03$, so the counter at typing time is 60,000,002, one step later. The code's counter, 60,000,001, is within one step, so it is accepted.

**Problem.** An attacker knows alice's password. The server asks for a 6-digit TOTP, accepts 3 counters and locks the account after 5 wrong codes. What is the attacker's chance of guessing in? And what happens if a sniffer replays alice's code 20 seconds after she used it?

> [!SOLUTION] Show solution
>
> 1. Three of the $10^6$ codes are valid at any moment, so one guess succeeds with probability $3 / 10^6$.
> 2. Five guesses succeed with probability at most
>
>    $$
>    \frac{5 \times 3}{10^6} = 1.5 \times 10^{-5},
>    $$
>
>    about 1 in 67,000.
> 3. After 20 seconds the counter is still inside the window. A server that checks only the code accepts the replay.
> 4. The fix: the server remembers the last counter it accepted for alice and refuses that counter and every earlier one. A TOTP code is single-use only because of this server rule.

Proses applies this rule on a clock of its own: a code whose step was already used is refused. Its control also offers a device one step behind, which is accepted.

<ProsesReplay input="verify/proses/reused-code.json" label="Replay a reused code in Proses" />

<Quiz id="q4" />

## Biometrics: false accepts and false rejects {#biometrics}

At enrollment a reader turns a fingerprint or palm into numbers, the **template**; at login a new reading is compared with it to give a **match score**. Impostors usually score low and the genuine user high, though never the same twice. The system accepts above a **threshold**, and since the two score distributions overlap (Figure 3), it errs both ways.

- The **false accept rate** (FAR) is the fraction of impostor attempts that score above the threshold.
- The **false reject rate** (FRR) is the fraction of genuine attempts that score below it.

![Two overlapping bell curves over the match score. The impostor curve peaks on the left and the genuine curve on the right. A vertical threshold line stands where they overlap. The tail of the impostor curve right of the threshold is shaded red and labelled FAR; the tail of the genuine curve left of the threshold is shaded amber and labelled FRR. A note below says that moving the threshold right shrinks FAR and grows FRR.](figures/biometric-curves.svg)

*Figure 3. Match scores of impostors and of the genuine user. The threshold trades false accepts against false rejects.*

Moving the threshold right shrinks the false accepts and grows the false rejects. The point where the two rates are equal is the **equal error rate**, a single number for comparing readers.

**Problem.** In a trial, 50 of 2000 genuine attempts are rejected and 4 of 20000 impostor attempts are accepted. Find the FAR and the FRR. If 400 people enter 5 times a day, how many genuine rejections happen per day? A stricter threshold gives FAR 0.005% and FRR 6%; how many then?

> [!SOLUTION] Show solution
>
> 1. $\text{FRR} = 50 / 2000 = 2.5\%$, rejected genuine attempts over genuine attempts.
> 2. $\text{FAR} = 4 / 20000 = 0.02\%$, accepted impostor attempts over impostor attempts.
> 3. There are $400 \times 5 = 2000$ entries a day, and $2.5\%$ of them gives about 50 rejections.
> 4. With FRR 6%, $2000 \times 6\% = 120$ rejections a day. Security went up, and so did the annoyance.
> 5. Watch the denominators: FAR divides by impostor attempts and FRR by genuine ones. Computing 4/2000 or 50/20000 is the common mistake.

<Quiz id="q5" />

## Multifactor authentication {#mfa}

**Multifactor authentication** requires factors from different categories. Silberschatz's example combines a USB device plugged into the machine, a PIN and a fingerprint scan. A password plus a security question is not two-factor: both are things you know, and they leak the same way. A password plus a TOTP code is: the leaked password alone is useless, and guessing the code succeeds with probability at most $1.5 \times 10^{-5}$, as computed above.

Every factor fails in its own way. Phones are stolen; fingerprints can be copied and never changed; SMS codes are redirected when the attacker talks the phone company into moving the victim's number to the attacker's SIM card, a **SIM swap**. Multifactor login usually forces the attacker to break two different kinds of thing. One trick can still beat both: a fake login page that passes the password and the fresh TOTP code on to the real site within the time step. Hardware security keys (FIDO2/WebAuthn) resist this because they sign the real site's name.

> [!PROSES] Practice in Proses
> - [Limiting guesses, and a second factor](proses:topic/prot-login) plays failed logins, then a login with a one-time code.
> - [A login that slows down](proses:exercise/prt-x-rate) fills in how the wait grows.
> - [Guesses in an hour](proses:exercise/prt-x-budget) counts what a limit allows.
> - [A code used twice](proses:exercise/prt-x-mfa) asks why the second use fails.

## Security policy and vulnerability assessment {#policy}

Authentication is one defense among many, and a real system's defenses begin with a **security policy**, a written statement of what is to be secured and how: for example, outside users reach only the web server, and passwords never cross the network in plain text. Without a policy, "secure" has no fixed meaning; and since threats change, the policy is reviewed regularly.

A **vulnerability assessment** checks the system against the policy. A **risk assessment** weighs each asset's value, the probability of an attack and the damage, and a **penetration test** scans for known weaknesses. Scans find only known weaknesses: a **zero-day** vulnerability is one nobody has reported yet, with no signature anywhere.

On one host, the textbook's scan looks for:

1. short or easily guessed passwords;
2. unauthorized privileged programs, such as a new [setuid](/directories-links-and-file-protection#special-bits) program, possibly a door an attacker left;
3. unknown programs in system directories;
4. processes that run unexpectedly long;
5. wrong file protections, such as a world-writable password file;
6. dangerous entries in the program search path;
7. changes to system programs, found with checksums;
8. unexpected or hidden network **daemons**, background programs serving network requests, such as sshd.

**The search path.** The dangerous entries are those of the [trojan on the search path](/the-security-problem-and-program-threats#path-trojan): with `.` before the system directories in `PATH`, a planted `ls` runs with all the rights of whoever types `ls` in that directory, perhaps root. Keep `.` out of `PATH`, above all root's; the scan flags every entry that is `.` or writable by other users.

### Integrity checking with a hash baseline {#integrity-checking}

For item 7, record the hash of every system program while the system is known to be clean, keep the list read-only or on another machine, and later hash again and compare. With toy file contents and shortened SHA-256:

| file | baseline | days later |
|:--|:--|:--|
| /usr/bin/ls | d2fe8420 | d2fe8420 |
| /usr/bin/passwd | 2866cc75 | 2866cc75 |
| /usr/sbin/sshd | 6955aa6c | 4feb9236 |

Someone modified sshd. One changed byte changes the whole hash, so the tool cannot say what changed, only that sshd is no longer the installed file. Tripwire works this way, and the baseline itself must be protected.

## Intrusion detection and prevention {#intrusion-detection}

An **intrusion detection system** (IDS) watches and raises alarms. An **intrusion prevention system** (IPS) sits in the traffic's path and can drop packets or stop a process before damage is done. A network IPS inspects packets between the internet and the host; a host-based IDS watches system calls, files and logs inside the host. Two methods decide that something looks wrong.

- **Signature-based detection** matches known patterns, such as a known virus's byte string or a known worm's packet sequence. It is accurate on known attacks and blind to a new one until a signature arrives.
- **Anomaly detection** learns what normal looks like and flags departures, such as a daemon that has never called [exec](/processes-creating-processes#exec) suddenly doing so. It can catch zero-day attacks, but new normal activity also looks unusual, so false alarms are frequent, and an attack hidden in the training data becomes normal.

Real products combine both. Each decision has four outcomes.

| | alarm | no alarm |
|:--|:--|:--|
| attack | true positive | false negative (missed) |
| normal event | false positive (false alarm) | true negative |

The **detection rate** is caught attacks over all attacks; the **false positive rate** is false alarms over all normal events. A more sensitive detector misses fewer attacks and raises more false alarms; one that alarms on everything misses nothing and is useless.

### The base-rate trap {#base-rate}

**Problem.** A server sees 100,000 normal events and 10 attacks a day. The IDS detects 90% of attacks and raises a false alarm on 1% of normal events, so it looks 99% accurate. When an alarm sounds, what is the probability that it is a real attack? If checking one alarm takes 3 minutes, how long does a day's alarms take?

> [!SOLUTION] Show solution
>
> 1. Split the 100,010 events (Figure 4). Attacks are rare; this rarity is the **base rate**.
> 2. Attacks: 90% of 10 gives 9 true alarms, and 1 attack is missed.
> 3. Normal events: 1% of 100,000 gives 1000 false alarms, and the other 99,000 raise none.
> 4. Count only the alarms: $9 + 1000 = 1009$, of which 9 are real:
>
>    $$
>    P(\text{attack} \mid \text{alarm}) = \frac{9}{1009} \approx 0.9\%.
>    $$
>
> 5. Checking them takes $1009 \times 3 = 3027$ minutes, about 50 hours, in a 24-hour day.

![A tree. The root, 100,010 events per day, splits into 10 attacks and 100,000 normal events. The 10 attacks split into 9 detected, true alarms, and 1 missed. The 100,000 normal events split into 1,000 false alarms and 99,000 with no alarm. The alarm leaves, 9 and 1,000, are highlighted, and a line below reads: alarms 9 + 1,000 = 1,009, and P(attack given alarm) = 9/1,009, about 0.9 percent.](figures/base-rate.svg)

*Figure 4. Splitting a day's events. The 9 real alarms are buried among 1000 false ones.*

The trap is the **base-rate fallacy**: believing that a 99%-accurate detector makes an alarm 99% certain. Attacks are so rare that 1% of the normal events already gives 1000 alarms. With a false positive rate of 0.01% instead, there are 10 false alarms and $9 / 19 \approx 47\%$ of alarms are real: a hundredth of the false alarms, and alarms about 50 times more trustworthy. An operator who sees 1000 false alarms a day soon ignores them all, the real 9 included.

> [!DEEPER] Going deeper: Bayes' rule
>
> Write $b$ for the fraction of events that are attacks, $d$ for the detection rate and $f$ for the false positive rate. Then
>
> $$
> \begin{aligned}
> &P(\text{attack} \mid \text{alarm})\\
> &\quad = \frac{d\,b}{d\,b + f\,(1-b)} .
> \end{aligned}
> $$
>
> When $b$ is tiny, $f(1-b) \approx f$, so an alarm is likely to be real only if $f$ is no larger than about $d\,b$. Here $d\,b \approx 9 \times 10^{-5}$: with $f = 10^{-2}$ the probability is under 1%, and with $f = 10^{-4}$ it is about one half, the 0.01% case.

<Quiz id="q6" />

## Virus protection and sandboxing {#sandboxing}

Antivirus scanners are mostly signature-based: a database of byte patterns of known viruses, updated constantly, searched for in every file. A [polymorphic virus](/viruses-worms-and-network-threats#polymorphic) changes its bytes with every copy, so scanners also unpack compressed files and run suspicious code in an emulator, watching what it does without letting it touch the real system. The opposite approach is **allow listing**: only programs whose hashes were approved may run, and a new program stays blocked until someone approves it. The best defense is still safe computing: software only from trusted sources, no unknown attachments opened, and macros in documents off by default.

The emulator is one form of **sandboxing**: running possibly hostile code inside limits fixed before it starts, so that it can reach only what the limits allow. An operating system builds such limits from separate user ids, resource limits and, narrowest of all, a filter on system calls, the doorway through which a process reaches files, the network and other processes. Linux's simplest filter is **seccomp strict mode**: afterwards a process may use only `read`, `write`, `sigreturn` and the raw `exit` call, and any other system call kills it. That includes `exit_group`, which the C library's `exit` and `_exit` both use, so the child ends with a direct `syscall(SYS_exit, 0)`.

```c title="sandbox.c"
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/seccomp.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    if (fork() == 0) {                     /* the untrusted child */
        prctl(PR_SET_SECCOMP, SECCOMP_MODE_STRICT);
        write(STDOUT_FILENO, "child: in strict mode, write still works\n", 41);
        open("/etc/passwd", O_RDONLY);    /* not on the allowed list */
        write(STDOUT_FILENO, "child: opened the file\n", 23);
        syscall(SYS_exit, 0);              /* raw exit; _exit would be killed */
    }
    int status;
    wait(&status);
    if (WIFSIGNALED(status))
        printf("parent: child killed by signal %d (%s)\n",
               WTERMSIG(status), strsignal(WTERMSIG(status)));
    return 0;
}
```

```text output-of="sandbox"
child: in strict mode, write still works
parent: child killed by signal 9 (Killed)
```

The kernel kills the child with SIGKILL at the `open`, so its second line never appears. The child avoids `printf`, whose first call may make other system calls. Strict mode is too tight for real programs; filters with a chosen list of calls, capabilities and mandatory policies are in [Beyond the access matrix](/beyond-the-access-matrix#seccomp), and a full design for running untrusted student programs is in [Protection practice](/protection-practice#autograder).

In Proses a calculator may use only `read`, `write` and `exit`; any other request is refused with the error `EPERM`, where seccomp strict mode kills the process.

<ProsesReplay input="verify/proses/calculator.json" label="Replay the calculator's sandbox in Proses" />

> [!PROSES] Practice in Proses
> - [A sandbox policy](proses:topic/prot-sandbox) checks a viewer's, a downloader's and a calculator's requests.
> - [What two processes share](proses:topic/prot-isolation) lists what a pair can still reach.
> - [A path that climbs](proses:exercise/prt-x-dotdot) asks whether `..` escapes the box.

## Auditing, accounting and logging {#auditing}

Logs record who did what and when: logins, uses of privilege, changes to protections. **Accounting** records resource use, which can also expose misuse, and **auditing** reads these records, by hand or by rules.

Example: login fails for one account at seconds 0, 6, 11, 19, 27 and 33, and a rule alerts on 5 failures within 60 seconds. The fifth failure, at second 27, fires the alert. At second 41 a login succeeds: the guesser got in, and the log says which account to lock and which address to block.

An intruder who gets in deletes the logs first, so logs should go to another machine or to append-only storage, out of reach of root on the attacked host.

## Firewalls {#firewalls}

A **firewall** sits between trusted and untrusted networks and passes or drops each connection by its source, destination and port. Figure 5 shows the common layout with a **DMZ** (demilitarized zone) holding the public servers.

![Three zones around a firewall in the middle: the internet at the top, the DMZ with the web and mail servers at the bottom left, and the inside network with the company PCs at the bottom right. Green arrows: internet to DMZ allowed, inside to internet allowed. Red dashed lines with a cross: internet to inside denied, DMZ to inside denied.](figures/firewall-dmz.svg)

*Figure 5. A firewall with a DMZ. A broken web server leaves the attacker stuck in the DMZ.*

The internet may reach only the DMZ, and the inside PCs may connect out; neither the internet nor the DMZ may connect to the inside.

**Notation.** An IPv4 address is 32 bits, written as four decimal bytes from 0 to 255 separated by dots. A suffix such as /24 counts the fixed leading bits: the first 24 bits, three bytes, are fixed and the last 8 are free, so the range holds $2^8 = 256$ addresses, from the one ending in .0 to the one ending in .255. A /16 fixes two bytes and holds 65,536 addresses. "any" matches every address. A [**port**](/interprocess-communication#sockets) picks the program on the destination machine: 443 is HTTPS, 25 mail (SMTP), 22 remote login (SSH) and 5432 the PostgreSQL database.

**First match wins.** Rules are checked from the top, and the first rule that matches decides. Here are five rules and four packets. R1 and R2 name the web and mail servers of Figure 5, and R3 blocks a listed network:

```text
     source           destination   port  action
R1   any              10.1.0.5       443  allow
R2   any              10.1.0.6        25  allow
R3   198.51.100.0/24  any            any  deny
R4   10.2.0.0/16      any            443  allow
R5   any              any            any  deny

     source           destination   port
P1   198.51.100.7     10.1.0.5       443
P2   198.51.100.7     10.1.0.6        22
P3   203.0.113.4      10.2.0.20     5432
P4   10.2.0.8         93.184.216.34  443
```

R3's /24 fixes the first three bytes of the source, 198, 51 and 100.

**Problem.** Which rule decides each packet?

> [!SOLUTION] Show solution
>
> 1. P1: R1 matches all three fields, so R1 **allows** it and the search stops.
> 2. P2: R1 fails on the destination, R2 on the port (22 is not 25). R3 matches, since the source is on the blocklist: **deny**.
> 3. P3: R1 and R2 fail on the destination, R3 on the source, R4 on the source. R5 matches everything: **deny**.
> 4. P4: R1 to R3 fail. R4 matches, an inside source on port 443: **allow**.
> 5. The bug: P1 came from the blocklisted network and still reached the web server, because R1 matched first and nobody got to R3.

In code, a prefix length becomes a mask of leading one bits, and the loop returns the first rule whose three fields match:

```c id="firewall-core"
static int in(uint32_t addr, uint32_t net, int len)  /* addr in net/len? */
{
    uint32_t mask = len == 0 ? 0 : ~0u << (32 - len);
    return (addr & mask) == (net & mask);
}

static const struct rule *first_match(const struct rule *r, int n, struct pkt p)
{
    for (int i = 0; i < n; i++)
        if (in(p.src, r[i].src, r[i].slen) && in(p.dst, r[i].dst, r[i].dlen)
            && (r[i].port == 0 || r[i].port == p.port))
            return &r[i];                  /* the first match decides */
    return NULL;
}
```

Length 0 is a special case because shifting a 32-bit value by 32 is undefined behaviour in C.

<details><summary>Full program</summary>

```c title="firewall.c"
#include <stdint.h>
#include <stdio.h>

#define IP(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (c) << 8 | (d))

struct rule { const char *name; int allow; uint32_t src; int slen;
              uint32_t dst; int dlen; int port; };          /* port 0: any */
struct pkt { const char *name; uint32_t src, dst; int port; };

static int in(uint32_t addr, uint32_t net, int len)  /* addr in net/len? */
{
    uint32_t mask = len == 0 ? 0 : ~0u << (32 - len);
    return (addr & mask) == (net & mask);
}

static const struct rule *first_match(const struct rule *r, int n, struct pkt p)
{
    for (int i = 0; i < n; i++)
        if (in(p.src, r[i].src, r[i].slen) && in(p.dst, r[i].dst, r[i].dlen)
            && (r[i].port == 0 || r[i].port == p.port))
            return &r[i];                  /* the first match decides */
    return NULL;
}

static void run(const char *title, const struct rule *r, int n,
                const struct pkt *p, int np)
{
    printf("%s:", title);
    for (int i = 0; i < np; i++) {
        const struct rule *m = first_match(r, n, p[i]);
        printf("  %s %s by %s", p[i].name, m->allow ? "allow" : "deny", m->name);
    }
    printf("\n");
}

int main(void)
{
    const struct rule r1 = {"R1", 1, 0, 0, IP(10, 1, 0, 5), 32, 443},
        r2 = {"R2", 1, 0, 0, IP(10, 1, 0, 6), 32, 25},
        r3 = {"R3", 0, IP(198, 51, 100, 0), 24, 0, 0, 0},
        r4 = {"R4", 1, IP(10, 2, 0, 0), 16, 0, 0, 443},
        r5 = {"R5", 0, 0, 0, 0, 0, 0};
    const struct rule given[] = {r1, r2, r3, r4, r5};
    const struct rule fixed[] = {r3, r1, r2, r4, r5};
    const struct pkt pkts[] = {
        {"P1", IP(198, 51, 100, 7), IP(10, 1, 0, 5), 443},
        {"P2", IP(198, 51, 100, 7), IP(10, 1, 0, 6), 22},
        {"P3", IP(203, 0, 113, 4), IP(10, 2, 0, 20), 5432},
        {"P4", IP(10, 2, 0, 8), IP(93, 184, 216, 34), 443},
    };
    run("given order", given, 5, pkts, 4);
    run("R3 first   ", fixed, 5, pkts, 4);
    return 0;
}
```

With the rules in the given order and with R3 moved to the top, it prints:

```text output-of="firewall"
given order:  P1 allow by R1  P2 deny by R3  P3 deny by R5  P4 allow by R4
R3 first   :  P1 deny by R3  P2 deny by R3  P3 deny by R5  P4 allow by R4
```

</details>

The fix is to move R3 above R1: P1 is then denied and the other three results stay the same. Two habits follow: put specific deny rules above broad allow rules, and end with a **default deny** such as R5, so that anything not explicitly allowed is dropped. Linux packet filters such as iptables and nftables also stop at the first rule that accepts or drops.

Firewalls have limits: an attack hidden inside an allowed protocol passes through (**tunneling**), [spoofed](/viruses-worms-and-network-threats#sniffing-spoofing) source addresses fool address rules, and the firewall itself can be hit by denial of service. Variants work at other levels:

- a **personal firewall** filters the traffic of the one host it runs on;
- an **application proxy firewall** understands a protocol, such as an SMTP proxy that blocks illegal mail commands;
- an **XML firewall** inspects the content of XML messages, a text format programs exchange;
- a **system-call firewall** sits between applications and the kernel, like the seccomp filter in [sandboxing](#sandboxing).

<Quiz id="q7" />

## Defenses inside the OS: ASLR, NX and code signing {#code-signing}

Two defenses against the stack attacks of [the security problem](/the-security-problem-and-program-threats#defenses) are built in. [**ASLR**](/the-security-problem-and-program-threats#aslr) (address space layout randomization) loads stack, heap and libraries at random addresses on every run, so a return address written in advance points to the wrong place. [**NX**](/the-security-problem-and-program-threats#nx), or **DEP** (no execute, data execution prevention), marks data pages not executable, so bytes written onto the stack cannot run.

> [!DEEPER] Going deeper: no-execute pages in xv6
>
> How the teaching kernel xv6 sets the page bits behind NX when [kexec](xv6:kernel/exec.c#kexec) loads a program is shown under [non-executable pages](/the-security-problem-and-program-threats#nx); the bits are described at [the permission bits](xv6:concept/page-protection-bits). xv6 has no ASLR: a program gets the same layout on every run.

**Code signing** protects the programs themselves: the vendor signs the program's hash with its private key, and the system checks the signature before running the program. Apple requires signed code for iOS apps, and Windows checks driver signatures.

**Problem.** Use toy RSA as in [digital signatures with RSA](/cryptography-for-operating-systems#signatures): the vendor has $p = 47$, $q = 59$, so $n = 2773$ and $\varphi = 46 \times 58 = 2668$; $e = 17$ and $d = 157$, since $17 \times 157 = 2669 \equiv 1 \pmod{2668}$. The program's toy hash is 1000, and the signature is $1000^{157} \bmod 2773 = 680$. The system knows only $n$ and $e$. Decide three cases: (a) the genuine file; (b) a modified file whose hash is 1424; (c) the same modified file, re-signed by the attacker with their own key ($n = 2881$), which gives signature 1964.

> [!SOLUTION] Show solution
>
> 1. (a) The system computes $680^{17} \bmod 2773 = 1000$. The file's hash is 1000, so the program runs.
> 2. (b) The signature is unchanged, so it still gives 1000, but the file now hashes to 1424. Since $1000 \ne 1424$, the system refuses.
> 3. (c) The system checks with the vendor's public key $(17, 2773)$: $1964^{17} \bmod 2773 = 2251 \ne 1424$, so it refuses again.
> 4. Re-signing cannot help: only the vendor's private key $d$ makes a signature that passes under the vendor's public key.

<details><summary>A program that checks the three cases</summary>

```c title="sign.c"
#include <stdio.h>

static long modpow(long b, long e, long n)  /* square and multiply */
{
    long r = 1;
    for (b %= n; e > 0; e >>= 1) {
        if (e & 1)
            r = r * b % n;
        b = b * b % n;
    }
    return r;
}

int main(void)
{
    const long n = 2773, e = 17, d = 157;  /* vendor: p = 47, q = 59 */
    long sig = modpow(1000, d, n);         /* vendor signs hash 1000 */
    long forged = modpow(1424, 2609, 2881);  /* attacker's own key */
    long s[3] = {sig, sig, forged}, h[3] = {1000, 1424, 1424};
    const char *what[3] = {"genuine", "tampered", "re-signed"};
    for (int i = 0; i < 3; i++) {
        long v = modpow(s[i], e, n);       /* the OS has only n and e */
        printf("%-9s sig %4ld -> %4ld, hash %4ld: %s\n", what[i], s[i], v,
               h[i], v == h[i] ? "run" : "refuse");
    }
    return 0;
}
```

The attacker's key uses $p = 43$ and $q = 67$, so $d = 2609$. The program prints:

```text output-of="sign"
genuine   sig  680 -> 1000, hash 1000: run
tampered  sig  680 -> 1000, hash 1424: refuse
re-signed sig 1964 -> 2251, hash 1424: refuse
```

</details>

## Defense in depth {#defense-in-depth}

No single wall stops everything, so an attack must pass several in a row. Suppose the firewall lets 10% of attacks through, the IPS 10% of those, so 1% reach the defenses inside the OS (ASLR, NX, signed code), which also let 10% through. If the three layers fail independently,

$$
0.1 \times 0.1 \times 0.1 = 0.001,
$$

so 10 attacks in 10,000 get in. For those, [**least privilege**](/protection-and-the-access-matrix#principles) keeps the damage small and **logs** show what happened.

The product holds only for independent failures. Three copies of one filter fail together on the same attack, so the layers must be of different kinds.

<Quiz id="q8" />

## Windows: access tokens and security descriptors {#windows-security}

In Windows, every process a user runs carries an **access token**: the user's security ID (SID), the SIDs of the user's groups, and the user's privileges. Every object (file, process, event) has a **security descriptor**: the owner's SID, a group SID, a **DACL** (discretionary access control list) saying who may do what, and a **SACL** (system access control list) saying which accesses to audit. On every open, the **security reference monitor** (SRM) checks the token against the descriptor. With **impersonation**, a server thread borrows the client's token, so the check uses the client's rights.

A DACL is a list of **access control entries** (ACEs), checked in order. The file grades.xlsx has three:

1. deny Bob write;
2. allow Staff read and write;
3. allow Everyone read.

Bob and Carol are in Staff and Everyone; Dave is only in Everyone.

**Problem.** Decide four requests: Bob asks to write; Bob asks to read; Carol asks for read and write; Dave asks to write.

> [!SOLUTION] Show solution
>
> 1. Bob, write: ACE 1 names Bob and denies write. **Denied** at once.
> 2. Bob, read: ACE 1 denies only write and does not apply. ACE 2 grants Staff read, and Bob is in Staff. **Allowed**.
> 3. Carol, read and write: ACE 1 is not hers, and ACE 2 grants both. **Allowed**.
> 4. Dave, write: ACE 1 and ACE 2 are not for him, and ACE 3 grants only read. The list ends without anyone granting write, so **denied**.
> 5. The trap is to reason that Bob is in Staff and Staff may write: the deny came first and wins. Dave was refused without any deny entry, because a right no entry grants is not given.

The theory behind such lists, with protection domains, the access matrix, and access lists against capabilities, is the subject of the next chapter, [Protection domains and the access matrix](/protection-and-the-access-matrix#storing).

## Sources {#sources}

- The structure, the lists of password threats and host scans, the one-time password and multifactor examples, and the Windows security model follow A. Silberschatz, P. B. Galvin and G. Gagne, Operating System Concepts, 10th edition, sections 16.5 to 16.7.
- HOTP and its dynamic truncation are defined in D. M'Raihi et al., "HOTP: An HMAC-Based One-Time Password Algorithm", RFC 4226 (2005), which also gives the test key and counter-0 code used above; TOTP is RFC 6238 (2011).
- The shadow-file format and the `$6$` and `$y$` ids are documented in the Linux manual pages shadow(5) and crypt(5); seccomp strict mode in seccomp(2).
