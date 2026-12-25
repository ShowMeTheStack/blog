---
title: "Dining Cryptographers, Deanonymisation and Modern Mixnets"
slug: "dining-cryptographers-and-deanonymisation"
date: "2026-12-24"
updated: "2026-12-24"
description: "How DC-nets give sender anonymity that no amount of computing power can break, how remailers grew into Mixminion, how correlation, confirmation, fingerprinting and Sybil relays deanonymise users of low-latency networks, and how Loopix, Nym and cMix buy back strength with cover traffic and delay."
tags: [cryptography, anonymity, dining-cryptographers, dc-nets, remailers, mixminion, traffic-correlation, website-fingerprinting, sybil-attacks, loopix, nym, cmix]
series: "cryptography"
series_order: 56
teaches: [crypto-dining-cryptographers, crypto-dc-nets, crypto-dc-net-anonymity-theorem, crypto-dc-net-collisions-and-jamming, crypto-verifiable-dc-nets, crypto-remailers, crypto-mixminion-and-surbs, crypto-end-to-end-correlation, crypto-traffic-confirmation, crypto-website-fingerprinting, crypto-onion-service-location-attacks, crypto-sybil-attacks, crypto-loopix, crypto-poisson-mixing, crypto-sphinx-packets, crypto-nym-mixnet, crypto-cmix, crypto-anonymity-open-problems]
mentions: [crypto-mix-networks, crypto-cover-traffic, crypto-n-minus-1-attack, crypto-anonymity-set, crypto-tor, crypto-onion-services, crypto-one-time-pad, crypto-keystream-reuse, crypto-prg, crypto-hmac, crypto-x25519, crypto-forward-secrecy, ml-kem, crypto-zero-knowledge, elgamal-encryption]
prerequisites: [onion-routing-and-tor, metadata-privacy-and-mix-networks, perfect-secrecy-and-stream-ciphers, pseudorandomness, diffie-hellman-and-ecdh, elgamal-and-hybrid-encryption]
merged_from: []
---

The last two chapters built two kinds of anonymity network. A [mix](/metadata-privacy-and-mix-networks) batches and reorders messages, which is strong and slow. [Tor](/onion-routing-and-tor) forwards cells at once, which is fast and leaves timing exposed. Both rest on computational assumptions.

This chapter starts with David Chaum's dining cryptographers network, whose anonymity holds against unlimited computing power. It then follows the email remailers that led to Mixminion, the attacks that deanonymise users of low-latency networks, the modern mixnets Loopix, Nym and cMix, and the problems still open.

**Prerequisites:** [anonymity sets](/metadata-privacy-and-mix-networks#anonymity-sets), [adversary classes](/metadata-privacy-and-mix-networks#adversaries), [the (n-1) attack](/metadata-privacy-and-mix-networks#n-minus-1) and [cover traffic](/metadata-privacy-and-mix-networks#cover-traffic); the [one-time pad](/perfect-secrecy-and-stream-ciphers#otp) and [keystream reuse](/perfect-secrecy-and-stream-ciphers#reuse); [pseudorandom generators](/pseudorandomness#prg); [Diffie-Hellman](/diffie-hellman-and-ecdh) and [ElGamal](/elgamal-and-hybrid-encryption#scheme).

## Three diners and a bill {#diners}

Chaum published the protocol in the Journal of Cryptology in 1988 with a story. Three cryptographers, Alice, Bob and Carol, finish dinner, and the waiter says the bill has been paid, either by one of them or by the NSA. They want to know which, without exposing a diner who paid.

Each pair flips a coin behind a menu, so that only those two see it. Of the three coins, $c_{AB}$, $c_{BC}$ and $c_{CA}$, each diner sees two. Each announces the XOR of her two coins, and the payer, if there is one, announces the opposite:

$$
\begin{aligned}
a_A &= c_{AB} \oplus c_{CA} \oplus p_A,\\
a_B &= c_{AB} \oplus c_{BC} \oplus p_B,\\
a_C &= c_{BC} \oplus c_{CA} \oplus p_C,
\end{aligned}
$$

where $p_X = 1$ if diner $X$ paid and $p_X = 0$ otherwise. Now XOR the three announcements. Every coin appears in two of them and $c \oplus c = 0$, so the coins cancel:

$$
a_A \oplus a_B \oplus a_C = p_A \oplus p_B \oplus p_C .
$$

The total is 1 when a diner paid and 0 when the NSA did, and it says nothing about which diner.

Take one dinner. The coins are $c_{AB} = 1$, $c_{BC} = 0$, $c_{CA} = 1$, and Bob paid. Alice announces $1 \oplus 1 = 0$. Bob announces $1 \oplus 0 \oplus 1 = 0$, because he flips. Carol announces $0 \oplus 1 = 1$. The XOR is 1, so a diner paid (Figure 1).

![A triangle with Alice, Bob and Carol at its corners. The edge Alice-Bob carries the coin 1, the edge Bob-Carol the coin 0 and the edge Carol-Alice the coin 1. Beside each diner is her announcement: Alice 0, Bob 0 (he paid, so he flipped his XOR), Carol 1. Below, the XOR of the announcements is 1, meaning one of the diners paid.](figures/diners.svg)

*Figure 1. One dinner. Each coin is seen by the two diners at the ends of its edge and enters two announcements, so it cancels from the total.*

Why does Alice learn nothing more? She has never seen $c_{BC}$, a fair coin. Whichever of Bob and Carol paid, $a_B \oplus a_C = c_{AB} \oplus c_{CA} \oplus 1$, and $c_{BC}$ splits that value between $a_B$ and $a_C$ at random. The program checks every coin pattern and every payer.

```python title="dc3.py"
# Chaum's three dining cryptographers, checked over every coin pattern.
# A toy for learning; a real deployment would use a vetted library.
from itertools import product
EDGES = ("AB", "BC", "CA")                  # one shared coin per pair

def announce(coins, payer):                 # each diner XORs the two coins she sees
    return {d: (sum(c for e, c in zip(EDGES, coins) if d in e) + (d == payer)) % 2
            for d in "ABC"}

a = announce((1, 0, 1), "B")                # coins AB = 1, BC = 0, CA = 1; Bob pays
print("announcements:", a, "XOR:", a["A"] ^ a["B"] ^ a["C"])
for payer in (None, "A", "B", "C"):
    totals = {sum(announce(c, payer).values()) % 2 for c in product((0, 1), repeat=3)}
    print(f"payer {payer}: XOR over the 8 coin patterns is always {totals}")

def alice_view(payer):                      # Alice sees coins AB and CA and every announcement
    return sorted((c[0], c[2], announce(c, payer)["B"], announce(c, payer)["C"])
                  for c in product((0, 1), repeat=3))

print("Alice's 8 possible views are the same whether Bob or Carol paid:",
      alice_view("B") == alice_view("C"))
```

```text output-of="dc3"
announcements: {'A': 0, 'B': 0, 'C': 1} XOR: 1
payer None: XOR over the 8 coin patterns is always {0}
payer A: XOR over the 8 coin patterns is always {1}
payer B: XOR over the 8 coin patterns is always {1}
payer C: XOR over the 8 coin patterns is always {1}
Alice's 8 possible views are the same whether Bob or Carol paid: True
```

Alice's view (her two coins and the other two announcements) takes the same eight values, once each, whether Bob or Carol paid, so no amount of computation tells the two cases apart.

<Quiz id="q1" />

## A DC-net for n members {#dc-net}

The dinner sends one bit. With strings in place of coins, the same idea broadcasts a message from an anonymous sender: a **DC-net** (dining cryptographers network).

> [!DEFINITION] DC-net round
> Members $U_1, \dots, U_n$ share, for every pair $i \ne j$, a secret $\ell$-bit string $k_{ij} = k_{ji}$, uniform and fresh for every round. Member $i$ computes
> $$
> s_i = \bigoplus_{j \ne i} k_{ij}
> $$
> and broadcasts $s_i$, or $s_i \oplus m$ if it wants to send the $\ell$-bit message $m$ in this round. Anyone can compute the XOR of all $n$ broadcasts.

Each $k_{ij}$ is in exactly two broadcasts, those of $U_i$ and $U_j$, so

$$
\bigoplus_{i=1}^{n} s_i = \bigoplus_{i} \bigoplus_{j \ne i} k_{ij} = 0 .
$$

If exactly one member sends, the XOR of the broadcasts is $m$. If nobody sends, it is the all-zero string. If several members send, it is the XOR of their messages, usually garbage: a **collision**, and every message in it is lost. The pads are [one-time pads](/perfect-secrecy-and-stream-ciphers#otp): $n$ members need $n(n-1)/2$ pairwise secrets, which any key exchange such as [X25519](/diffie-hellman-and-ecdh#x25519) can set up.

The program runs a round of a DC-net with five members and 16-byte messages.

```python title="dcnet.py"
# One DC-net round: five members, 16-byte messages, one-time pairwise pads.
# The pads come from a seeded generator so the run repeats; a toy for learning.
import random
from functools import reduce
rng = random.Random(1988)
N, L = 5, 16
xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))
def dc_round(messages):                     # messages: member number -> 16 bytes
    k = {}
    for i in range(N):
        for j in range(i + 1, N):
            k[i, j] = k[j, i] = rng.randbytes(L)          # fresh pads every round
    # member i broadcasts s_i (the XOR of its N - 1 pads), XORed with m if it sends
    bs = [reduce(xor, [k[i, j] for j in range(N) if j != i], messages.get(i, bytes(L)))
          for i in range(N)]
    return bs, reduce(xor, bs)

m3, m1 = b"meet at the dock", b"bring the camera"
bs, out = dc_round({3: m3})
print("member 0 sends", bs[0].hex())
print("member 3 sends", bs[3].hex())
print("one sender :", out)
print("no sender  :", dc_round({})[1].hex())
_, out = dc_round({1: m1, 3: m3})
print("two senders:", out.hex(), "= XOR of both:", out == xor(m1, m3))
```

```text output-of="dcnet"
member 0 sends 9a7eea8ee62b66d2cebac9a4c9c8419b
member 3 sends 4812cb1b4214b7c1aa5929ed1965d98c
one sender : b'meet at the dock'
no sender  : 00000000000000000000000000000000
two senders: 0f170c1a4741004811480641090a110a = XOR of both: True
```

Member 3's broadcast carries the message and looks as random as member 0's, which carries none. A worked problem with 4-bit strings shows the bookkeeping, and what happens when members pool their pads.

Four members A, B, C and D share the pads $k_{AB} = 1001$, $k_{AC} = 0011$, $k_{AD} = 0101$, $k_{BC} = 0110$, $k_{BD} = 1100$ and $k_{CD} = 0001$. In one round they broadcast A: 1011, B: 0011, C: 0100, D: 1000.

1. Which message was sent?
2. Dave did not send. What can he learn about the sender?
3. Bob, Carol and Dave pool their pads. What do they learn?

> [!SOLUTION] Show solution
> 1. XOR the broadcasts: $1011 \oplus 0011 = 1000$, then $1000 \oplus 0100 = 1100$, then $1100 \oplus 1000 = 0100$. The message is 0100.
> 2. Nothing about which of A, B and C sent it. Their broadcasts also contain pads Dave has never seen ($k_{AB}$, $k_{AC}$, $k_{BC}$), and the theorem in the [next section](#theorem) shows that A, B and C are equally consistent with his view.
> 3. Together they know every pad of Alice, because all of Alice's pads are shared with one of them. They compute
>    $$
>    s_A = k_{AB} \oplus k_{AC} \oplus k_{AD} = 1111
>    $$
>    and compare it with Alice's broadcast: $1011 \oplus 1111 = 0100$. Alice sent the message. With all other members colluding, an honest member has nobody to hide among.

<Quiz id="q2" />

## Why the sender stays hidden {#theorem}

> [!THEOREM] Anonymity of a DC-net (Chaum, 1988)
> Suppose the pairwise secrets are uniform and independent, fresh for each round, and every member follows the protocol. Then the view of any member who did not send (its own secrets and all broadcasts) is statistically independent of which other member sent: if every other member was equally likely to be the sender before the round, every one still is after it. This holds against an adversary with unlimited computing power. Against a coalition of members, every honest member in the sender's connected component of the **key graph** (members as vertices, an edge for every secret the coalition does not know) remains equally likely to be the sender.

> [!PROOF]
> Fix the broadcasts and the secrets known to the observer, and take any two candidate senders $U_k$ and $U_{k'}$ in the same component of the key graph. Pick a path of unknown secrets from $U_k$ to $U_{k'}$ and XOR the message $m$ into every secret on the path. Each member strictly inside the path has two of its secrets changed by $m$, which cancel in its $s_i$; $U_k$ and $U_{k'}$ each have one secret changed. So the new assignment of secrets produces the same broadcasts with $U_{k'}$ as the sender in place of $U_k$. This is a one-to-one map between the secret assignments that explain the broadcasts with $U_k$ as sender and those with $U_{k'}$, and since the unknown secrets are uniform, both candidates are equally likely.

The coalition clause matters most. In a complete key graph a coalition must hold all of a member's secrets to isolate it, which means everyone else colludes, as in part 3 of the problem. Sparse key graphs are cheaper but easier to cut: at the bottom of Figure 2, Carol shares keys only with the coalition D and E, so she is alone in her component and her broadcast shows whether she sent.

![Two key graphs with five members. Members D and E, drawn in red, are the coalition; every key they hold is drawn dashed because the coalition knows it. Top: a complete graph; the keys A-B, B-C and C-A remain unknown and connect the honest members A, B and C, so the sender is hidden among all three. Bottom: a sparse graph with keys A-B, A-D, B-E, C-D, C-E and D-E; the only unknown key is A-B, so A and B form one component and C is alone and exposed.](figures/key-graph.svg)

*Figure 2. What a coalition learns depends on the keys it does not know. The sender hides only within its component of unknown keys.*

<Quiz id="q3" />

## Pads, collisions and jammers {#limits}

Perfect anonymity costs what the one-time pad costs. In every round each member needs $n - 1$ fresh pads as long as the message, and broadcasts $\ell$ bits whether it speaks or not. Practical DC-nets agree a short seed per pair once and stretch it with a [pseudorandom generator](/pseudorandomness#prg) or stream cipher, one block per round. The anonymity is then only as strong as the generator, and the unconditional guarantee becomes a computational one.

Stretching needs care. If a member's $s_i$ repeats in two rounds, the XOR of its two broadcasts cancels the pads and leaves what it sent, the DC-net form of [keystream reuse](/perfect-secrecy-and-stream-ciphers#reuse). The program derives pads from 32-byte pairwise seeds with HMAC-SHA256 of the round number (checked against RFC 4231, test case 1), runs round 7 twice by mistake and lets one member jam round 8.

```python title="dcpads.py"
# DC-net pads stretched from 32-byte seeds with HMAC-SHA256, and two failures:
# a round number used twice exposes the sender; one jammer spoils a round unseen.
import hmac, random
from functools import reduce
assert hmac.new(b"\x0b" * 20, b"Hi There", "sha256").hexdigest() == (   # RFC 4231, case 1
    "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7")
rng = random.Random(56)
N, L, seed = 4, 16, {}
for i in range(N):
    for j in range(i + 1, N):
        seed[i, j] = seed[j, i] = rng.randbytes(32)    # agreed once, e.g. by key exchange
xor = lambda a, b: bytes(x ^ y for x, y in zip(a, b))
pad = lambda i, j, rnd: hmac.new(seed[i, j], rnd.to_bytes(8, "big"), "sha256").digest()[:L]
def broadcasts(rnd, msgs):                  # s_i XOR (message or zeros), for round rnd
    return [reduce(xor, [pad(i, j, rnd) for j in range(N) if j != i], msgs.get(i, bytes(L)))
            for i in range(N)]
r1 = broadcasts(7, {2: b"leak the report!"})
r2 = broadcasts(7, {})                       # the mistake: round 7 is run a second time
print("round 7 result:", reduce(xor, r1))
for i in range(N):
    d = xor(r1[i], r2[i])
    print(f"member {i}: first XOR second broadcast =", d if any(d) else "all zero bytes")
jam = broadcasts(8, {2: b"leak the report!"})
jam[1] = xor(jam[1], rng.randbytes(L))       # member 1 adds noise, and looks like everyone else
print("round 8 with a jammer:", reduce(xor, jam).hex())
```

```text output-of="dcpads"
round 7 result: b'leak the report!'
member 0: first XOR second broadcast = all zero bytes
member 1: first XOR second broadcast = all zero bytes
member 2: first XOR second broadcast = b'leak the report!'
member 3: first XOR second broadcast = all zero bytes
round 8 with a jammer: 6313d31ac863204a7d85cec64f41fb43
```

One XOR per member finds the sender of round 7. In round 8, member 1's noise turns the result into garbage, and its broadcast looks like all the others. These are the two classic limits, both noted by Chaum:

- **Collisions.** Two honest senders in one round destroy each other's messages. The usual fix is a **reservation** phase: a short DC-net round in which each would-be sender sets one random bit of a long vector and so claims a slot in the rounds that follow. Reservations can collide too, but that costs one short round instead of a long message.
- **Anonymous jamming.** A member who broadcasts random bits ruins every round, and since every broadcast looks uniformly random, the basic protocol cannot say who did it. Anonymity and accountability pull against each other; Michael Waidner and Birgit Pfitzmann studied this disruption problem in 1989.

> [!DEEPER] Going deeper
> Golle and Juels ("Dining Cryptographers Revisited", EUROCRYPT 2004) made DC-nets **verifiable**: members commit to their pads and prove with zero-knowledge proofs that each broadcast is well formed, so a jammer can be detected without revealing honest senders. Dissent (Wolinsky, Corrigan-Gibbs, Ford and Johnson, OSDI 2012) restructures the protocol around a small set of servers, of which only one needs to be honest (an "anytrust" assumption): each client shares secrets only with the servers, so its cost grows linearly, and the system was evaluated with up to 5,000 online participants. Scaling much further remains hard, and DC-nets have stayed a niche tool for small groups that need the strongest sender anonymity.

<Quiz id="q4" />

## Remailers, from Penet to Mixminion {#remailers}

In the 1990s the practical line of anonymous communication ran through email. The cypherpunks, a mailing list of cryptography activists, ran **remailers**: servers that strip the identifying headers from a message and forward it. A remailer is a single mix for store-and-forward email, and each generation fixed a weakness of the last.

| Type | Example | What it added | What still leaked |
|---|---|---|---|
| 0 | anon.penet.fi (Johan Helsingius, Finland, 1993-1996) | header stripping, reply pseudonyms | a mapping table of pseudonyms to real addresses on one server |
| I | Cypherpunk remailers | optional PGP encryption, chains of remailers | variable sizes and replayable messages allowed linking |
| II | Mixmaster (Lance Cottrell, 1995) | mandatory Chaum-style layering, fixed 20 KB packets | no reply mechanism of its own; slow |
| III | Mixminion (2003) | fixed 32 KB packets, two-leg paths, single-use reply blocks | slow, small user base |

Penet shows why a pseudonym server is weaker than a mix. It used no cryptography and kept a table from pseudonyms to real addresses so that it could forward replies. Legal pressure from the Church of Scientology in 1995 forced the operator to disclose an identity from that table, and he closed the service in 1996. Whoever can compel or compromise the one operator learns everything.

**Mixminion**, by George Danezis, Roger Dingledine and Nick Mathewson (IEEE Symposium on Security and Privacy, 2003), was the Type III design. Every packet has the same size, 32 KB, made of two 2 KB headers and a 28 KB payload:

$$
2 + 2 + 28 = 32 \text{ KB},
$$

and longer messages are cut into several packets. The path has two legs, each with its own header, and at a hop called the **crossover point** the mix swaps in the second header. This lets a recipient answer without knowing who wrote to her, with a **single-use reply block** (SURB): a sealed return path, built by the sender, to which the recipient attaches her reply. Replies and forward messages look the same to every mix. A SURB works only once, because a reusable one could be replayed: an adversary would push many messages through it and watch which mailbox receives the burst.

Mixminion stayed small and slow, but its ideas spread. Two of its authors went on to design Tor, which took over interactive use, and SURBs became standard in later mix designs such as the Sphinx packet format and Loopix. Mixes kept the high-latency, high-anonymity end of the trade-off.

<Quiz id="q5" />

## Watching both ends of a circuit {#correlation}

Most real deanonymisation breaks no cryptography. It uses what the cryptography never tried to hide: when packets flow, and how many.

The basic attack is **end-to-end correlation**. An adversary watches the link from Alice to her Tor guard and the link from an exit relay to a website. Alice sends a 4 KB request at time $t$; a few hundred milliseconds later the exit sends 4 KB to the website. One coincidence proves little, but a flow is a long sequence of bursts with distinctive sizes and gaps, and the chance that two unrelated flows keep matching falls fast as the observation grows (Figure 3). The Tor design paper of 2004 states that Tor does not defend against an adversary who watches both ends.

![Two timelines over three seconds. The top one, the client-to-guard link, shows bursts of 4, 16, 1 and 4 KB at 0, 1.2, 1.5 and 2.4 seconds. The bottom one, the exit-to-website link, shows bursts of the same sizes, each 0.3 seconds later. Dashed lines join each burst to its partner below.](figures/correlation.svg)

*Figure 3. Bursts at the entry reappear at the exit after the network's latency. Encryption changes every byte and leaves the pattern intact.*

A simulation makes the point. Fifty users send bursts of 1, 4, 16 or 64 KB at random times, and the exit link shows every burst 300 to 400 ms later. The adversary bins both sides into 100 ms intervals and matches each entry flow to the exit flow it resembles most:

```text output-of="correlate"
 2 s observed: 22 of 50 users matched to their exit flow
 5 s observed: 35 of 50 users matched to their exit flow
10 s observed: 47 of 50 users matched to their exit flow
30 s observed: 50 of 50 users matched to their exit flow
```

<details><summary>Full program: the correlation simulation</summary>

```python title="correlate.py"
# End-to-end correlation: an observer of both ends matches 50 entry flows to 50
# exit flows by timing and volume alone. A seeded toy network, not real Tor.
import random
rng = random.Random(2004)
USERS, BIN = 50, 0.1                              # 100 ms bins

def bursts(seconds):                              # (time, kilobytes) of one user's flow
    out, t = [], rng.uniform(0, 1)
    while t < seconds:
        out.append((t, rng.choice([1, 4, 16, 64]))); t += rng.expovariate(1.0)
    return out
def binned(flow, seconds, delay=False):           # the exit sees each burst 300-400 ms later
    v = [0.0] * (int(seconds / BIN) + 6)
    for t, kb in flow:
        v[int((t + (0.3 + rng.uniform(0, 0.1) if delay else 0)) / BIN)] += kb
    return v
def score(e, x):                                  # best cosine similarity over lags of 3-4 bins
    dot = lambda a, b: sum(p * q for p, q in zip(a, b))
    return max(dot(e, x[lag:]) / (dot(e, e) * dot(x, x)) ** 0.5 for lag in (3, 4))

for seconds in (2, 5, 10, 30):
    flows = [bursts(seconds) for _ in range(USERS)]
    entry, exits = [binned(f, seconds) for f in flows], [binned(f, seconds, True) for f in flows]
    hits = sum(max(range(USERS), key=lambda j: score(entry[i], exits[j])) == i for i in range(USERS))
    print(f"{seconds:2d} s observed: {hits} of {USERS} users matched to their exit flow")
```

</details>

After 2 seconds the adversary matches 22 of the 50 users, and after 30 seconds all 50. Real traffic is noisier and real attacks need more data, but the trend is the same.

The only known defence destroys the pattern: delays at each hop, padding to a uniform rate and filler packets everywhere, the [cover traffic](/metadata-privacy-and-mix-networks#cover-traffic) of a mixnet. A low-latency network cannot afford that and relies on a global view being rare. Two decades of experience are summed up in an informal claim.

> [!IMPORTANT] Low latency loses to an observer of both ends
> A system that delivers within a small multiple of the network latency, with no deliberate delay or padding, is open to correlation by anyone who watches both the sender's and the receiver's links, and the adversary's success probability approaches 1 as flows get longer. This is an empirical observation that has held for every low-latency design. The anonymity trilemma of Das, Meiser, Mohammadi and Kate (2018) gives it formal backing: strong anonymity, low bandwidth overhead and low latency cannot all be had at once.

Removing delay sharpens the timing signal, and removing padding sharpens the volume signal; better engineering does not remove the tension.

How realistic is the two-end observer? Johnson, Wacek, Jansen, Sherr and Syverson (ACM CCS 2013) simulated Tor users against realistic adversaries. One running relays with 100 MiB/s in total, a guard of 83.3 MiB/s and an exit of 16.7 MiB/s, could deanonymise about 80% of users of every type within six months, just by waiting until their circuits used both relays. A single autonomous system did better from some locations, close to 100% of users within three months, and a single internet exchange point about 95%. Longer paths do not help, since correlation needs only the two ends.

<Quiz id="q6" />

## Confirmation and fingerprinting {#confirmation}

Correlation is passive. **Traffic confirmation** is active: an adversary with a specific suspicion ("Alice posts to this forum") puts a recognisable pattern into one end and looks for it at the other, for example by holding back cells and releasing them in bursts of ten at chosen intervals. A few bursts suffice, even with a limited view, because it tests one hypothesis instead of searching all flows.

**Website fingerprinting** needs only the link from the client to its guard, or any link between adjacent relays. Every website loads in a characteristic shape, a sequence of cells up and down with typical sizes and gaps, and onion encryption hides the bytes but keeps the shape. The adversary loads candidate sites through Tor, records labelled traces and trains a classifier. Panchenko and colleagues (NDSS 2016) picked the right site among a small closed set of candidates with high accuracy, and their headline result is the counterweight: no fingerprinting method, theirs included, scales to the realistic open world, where the user may visit any of billions of pages. Closed-world accuracy overstates real-world accuracy.

The sharpest threat is an adversary that knows the user runs Tor and sees all of its entry traffic, such as a national censor. Tor adds random padding cells and shapes traffic to the guard, and Tor Browser gives every window one of a few standard sizes (letterboxing) and limits parallel fetches, so that pages look more alike. None of these is fully satisfying.

## Onion services and Sybil relays {#sybil}

[Onion services](/onion-routing-and-tor) hide the server. An attacker can make the server build many circuits, by connecting again and again, while running a relay and watching timing; whenever the server picks the attacker's relay as its first hop, the timing reveals the server's address. Øverlier and Syverson described this in 2006, and it is why onion services use guards too.

In 2014 the attack happened at scale. About 115 relays joined the network on 30 January 2014, together holding about 6.4% of the guard capacity. Acting as directories for onion-service descriptors, they injected a signal into cell headers (an abuse of the relay-early cell type) that their guard relays could detect: a combined Sybil and traffic-confirmation attack. The Tor Project removed them on 4 July and published an advisory on 30 July 2014. It probably helped identify several illegal markets that police took down later that year, a link widely drawn at the time. Version 3 onion services make the directory part harder with encrypted descriptors and rotating directory positions, but the timing class remains and has led to defences such as restricted sets of middle relays ("vanguards").

A **Sybil attack** is one party running many relay identities to appear in many circuits. Tor's directory authorities look for tell-tale signs: many relays from one address range or autonomous system, relays that appear together, and odd bandwidth claims. In 2020 a group of more than 350 exit relays (BTCMITM20 in the researcher nusenu's naming) reached more than 23% of the exit capacity on 22 May, with a peak exit probability of about 27%, and rewrote Bitcoin addresses in unencrypted web traffic. Another group (KAX17) ran guard and middle relays from 2017 to 2021 and, by nusenu's estimate, reached a guard probability of about 16%.

Capping relays per address range, weighting relays by reputation or making operators register with an authority all make Sybils costlier, and the last ends the network's permissionless character. Detection stays heuristic and depends on human judgement.

## Loopix: mixing on a Poisson clock {#loopix}

Modern mixnets accept seconds of latency to resist the global passive adversary. **Loopix**, by Piotrowska, Hayes, Elahi, Meiser and Danezis (USENIX Security 2017), is the design most of them follow.

Each client talks only to its **provider**, a long-term server that holds its inbox, controls access and keeps mail while it is offline. Between providers, messages cross layers of mixes (Figure 4). Each is a **Poisson mix**, a continuous-time form of the [stop-and-go mix](/metadata-privacy-and-mix-networks#batching): it holds every message for an independent delay drawn from an exponential distribution. The sender samples each hop's delay and puts it in the packet, but the parameter $\mu$ is public and fixed by the system. With mean delay $1/\mu$,

$$
\Pr[D > t] = e^{-\mu t}.
$$

The exponential is the only continuous distribution without memory: $\Pr[D > s + t \mid D > s] = \Pr[D > t]$. A message that has waited $s$ seconds is as likely to leave next as one that just arrived, so watching messages enter says nothing about which leaves next.

Packets use the **Sphinx** format of Danezis and Goldberg (2009): the same size at every hop, a single ephemeral Diffie-Hellman element in the header that each mix re-blinds so that consecutive hops cannot be linked, and support for SURBs.

Cover traffic is built into the client. It sends on a Poisson clock of rate $\lambda_P$: each tick carries the next real message or, if the queue is empty, a **drop** message to a random provider, which discards it. It also sends **loop** messages at rate $\lambda_L$, which cross the mixes and return to itself, and extra drops at rate $\lambda_D$, for a total rate of $\lambda_P + \lambda_L + \lambda_D$; mixes send their own loops at rate $\lambda_M$. Because clocks set the rate, the client's link shows the same Poisson stream whether the user is silent or busy. A simulation with $\lambda_P = 2$ per second (120 packets per minute expected) and delays of mean 1 second checks both claims:

```text output-of="loopix"
idle: 118 packets per minute, 0 of them real
busy: 119 packets per minute, 300 of them real
P(delay > 1 s) = 0.368
P(delay > 3 s | already waited 2 s) = 0.370
```

<details><summary>Full program: the client clock and the delays</summary>

```python title="loopix.py"
# A Loopix client's payload clock: Poisson ticks at 2 per second. Each tick sends
# the next queued real message, or a drop (cover) message when the queue is empty.
# Seeded toy simulation for learning; it models the timing, not the cryptography.
import random
rng = random.Random(2017)
LAM_P, MINUTES = 2.0, 10

def client(write_times):                     # when the user writes real messages
    queue, t, sent, real = sorted(write_times), 0.0, 0, 0
    while (t := t + rng.expovariate(LAM_P)) < 60 * MINUTES:
        if queue and queue[0] <= t:
            queue.pop(0); real += 1          # a real message leaves on this tick
        sent += 1                            # otherwise a drop message does
    return sent, real

for name, writes in [("idle", []), ("busy", [rng.uniform(0, 590) for _ in range(300)])]:
    sent, real = client(writes)
    print(f"{name}: {sent / MINUTES:.0f} packets per minute, {real} of them real")
d = [rng.expovariate(1.0) for _ in range(200_000)]   # per-hop delays, public mean 1 s
print(f"P(delay > 1 s) = {sum(x > 1 for x in d) / len(d):.3f}")
waited = [x for x in d if x > 2]
print(f"P(delay > 3 s | already waited 2 s) = {sum(x > 3 for x in waited) / len(waited):.3f}")
```

</details>

Both users send about 120 packets per minute, and nothing shows which one wrote 300 messages. Both delay probabilities are close to $e^{-1} \approx 0.368$. A client that sends a real message the moment it is written, outside the clock, gives its activity away.

![Three clients on the left connect to providers. From there packets cross three layers of two mixes each and reach providers on the right. An orange loop message leaves the top client, crosses all three layers and comes back over the top to its own provider and client. A red dashed drop message from the bottom client crosses the layers and ends at a provider on the right, marked with a cross because it is discarded.](figures/loopix.svg)

*Figure 4. The Loopix topology. Loops come home to their sender; drop messages are discarded by a provider. Both look like real messages on every link.*

Loops also detect active attacks. A loop that returns late or never tells its sender that some mix drops or delays traffic, and a mix whose own loops stop returning sees the [(n-1) attack](/metadata-privacy-and-mix-networks#n-minus-1), in which an adversary blocks its honest inputs and floods it. The paper reports seconds of latency, more than 300 messages per second per mix and under 1.5 ms of processing per message, paid for in cover-traffic bandwidth, with its own entropy and unobservability analysis against a global passive adversary.

<Quiz id="q7" />

## Nym and cMix {#nym-cmix}

**Nym**, described in a 2021 whitepaper by Diaz, Halpin and Kiayias, is a deployed mixnet derived from Loopix. It keeps Sphinx packets and Poisson mixing in a stratified topology and aims to carry any application, messaging among them. Its new part is economic: operators stake NYM tokens, which makes Sybil identities costly, and are rewarded according to measurements of how well they mix ("proof of mixing"), with reduced rewards for poor performance and, in extreme cases, loss of the stake. In March 2025 Nym launched NymVPN commercially, with a five-hop anonymous mode (entry gateway, three mix layers, exit gateway) and a faster two-hop mode based on WireGuard. Its success depends on attracting users and operators, and incentives have a limit: misbehaviour that leaves no provable trace, such as quietly logging timing, cannot be penalised.

**cMix**, by Chaum and six co-authors (ACNS 2017), attacks the cost of public-key operations. A fixed cascade of mixes does all of its public-key work in a **precomputation** phase, before any message exists: each mix picks random values for every slot of the coming batch and a secret permutation, and the mixes jointly compute, under a shared [ElGamal](/elgamal-and-hybrid-encryption#scheme) key, the inverse of the product of those values for every slot. In the **real-time** phase each mix only multiplies the messages by its values and permutes them, and the jointly decrypted precomputation cancels the product at the end. Users do no public-key operations when sending; they set up a key with each mix once, when they join. A toy with three mixes and three slots in the group of order 233 modulo 467 (without the users' keys) delivers all three messages in a new order, with 27 exponentiations in the precomputation and only 21 multiplications in real time: $3 \cdot 2 \cdot 3 = 18$ at the mixes and 3 to apply the precomputed values.

<details><summary>Full program: a toy cMix with its operation count</summary>

```python title="cmix.py"
# Toy cMix (Chaum et al., 2017): three mixes, a batch of three slots, in the group
# of prime order 233 modulo 467. Far too small to be secure; a model for learning.
import random
rng = random.Random(2017)
p, q, g, N = 467, 233, 4, 3
inv = lambda a: pow(a, p - 2, p)
rand = lambda: pow(g, rng.randrange(1, q), p)
xs = [rng.randrange(1, q) for _ in range(3)]          # each mix's share of the ElGamal key
Y = pow(g, sum(xs), p)                                # the joint public key
R, S = [[rand() for _ in range(N)] for _ in xs], [[rand() for _ in range(N)] for _ in xs]
PI = [rng.sample(range(N), N) for _ in xs]            # each mix's secret permutation
ct, exps = [(1, 1)] * N, 0                            # precomputation: before any message
for j in range(3):                                    # Enc(1/R), permute, times Enc(1/S)
    ct = [(a, b * inv(R[j][i]) % p) for i, (a, b) in enumerate(ct)]
    t = [rng.randrange(1, q) for _ in range(N)]       # fresh randomness for each slot
    ct = [(a * pow(g, t[i], p) % p, b * inv(S[j][i]) * pow(Y, t[i], p) % p)
          for i, (a, b) in enumerate([ct[PI[j][i]] for i in range(N)])]; exps += 2 * N
D = [b * inv(pow(a, xs[0], p) * pow(a, xs[1], p) * pow(a, xs[2], p)) % p for a, b in ct]
exps += 3 * N                                         # joint decryption: one share per mix
v = msgs = [pow(g, e, p) for e in (5, 6, 7)]          # real time: multiplications only
for j in range(3):
    v = [v[PI[j][i]] * R[j][PI[j][i]] * S[j][i] % p for i in range(N)]
out = [m * d % p for m, d in zip(v, D)]
print("messages in:", msgs, "| out:", out, "| same set:", sorted(out) == sorted(msgs))
print(f"precomputation: {exps} exponentiations | real time: {3 * 2 * N + N} multiplications only")
```

```text output-of="cmix"
messages in: [90, 360, 39] | out: [39, 360, 90] | same set: True
precomputation: 27 exponentiations | real time: 21 multiplications only
```

</details>

Two details are easy to get wrong. The precomputed values of a slot serve exactly one message, since reusing them would give two batches the same factors and link them. And cMix still waits for its batch to fill, like any threshold mix. Its designers target low-latency chat on lightweight devices, and it is deployed in the messenger of the xx network.

## Choosing between Tor and a mixnet {#choosing}

| System | Latency | Against a global passive adversary | Crowd |
|---|---|---|---|
| Tor | a few hundred ms per round trip | no claim | millions of users |
| Loopix, Nym | seconds per message | designed to resist it | much smaller, more security-focused |
| cMix | waits for a batch; meant for chat | unlinkable through the cascade | the users of one messenger |
| DC-nets (Dissent) | rounds of a small group | unconditional sender anonymity among honest members | a few thousand at most |

The choice follows the threat model. Against an internet provider, a website or a casual investigator, Tor's speed and huge crowd are hard to beat; against a nation-state that records whole links, only a mixnet with cover traffic claims protection. Size matters as much as design. As Dingledine and Mathewson argued in "Anonymity Loves Company" (2006), a system few people use gives each a small [anonymity set](/metadata-privacy-and-mix-networks#anonymity-sets) and marks its users as unusual, so a mixnet that is stronger on paper can be weaker in practice.

<Quiz id="q8" />

## Open problems {#open-problems}

**Behaviour over time.** Even if each visit is protected, the pattern of visits (which sites, in what order, at what time of day) can single a user out. Intersection and statistical disclosure attacks, studied by Danezis and Serjantov in 2004 among others, combine many rounds: if Alice is online whenever a certain message appears, the set of possible senders shrinks round by round. How much such long-term patterns leak in real use is poorly understood.

**All three at once.** No deployed system offers resistance to a global passive adversary, interactive latency and tens of millions of users together. Loopix and Nym have the first; Tor has the second and third. The trilemma says a design that gets all three must pay with bandwidth.

**Quantum computers and recorded traffic.** Tor builds circuit keys with Diffie-Hellman on Curve25519 (the ntor handshakes). An adversary that records handshakes today could break them with [Shor's algorithm](/what-shor-breaks#dh) once a large quantum computer exists, and learn later which circuits carried what: harvest now, deanonymise later, which undoes the [forward secrecy](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy) the handshake was meant to give. The obvious replacement, [ML-KEM-768](/ml-kem-fo-transform-and-hybrids#parameters), is much larger. Its encapsulation key has 1,184 bytes and its ciphertext 1,088 bytes, against 32 bytes for an X25519 value:

$$
\frac{1184}{32} = 37, \qquad \frac{1088}{32} = 34 .
$$

A relay data cell carries 498 bytes of payload, so one encapsulation key alone needs $\lceil 1184 / 498 \rceil = 3$ cells, where an X25519 value fits easily in one, and larger handshakes slow every circuit extension. Tor's TLS connections can already negotiate a hybrid post-quantum key exchange, but that protects only the link layer; the circuit handshakes are still classical, and post-quantum designs for them are still proposals.

**Sybil resistance without a referee.** Tor's defence rests on the judgement of the people who run its directory authorities. Decentralised alternatives, such as proof of personhood or stake as in Nym, bring trust assumptions of their own.

**Names people can use.** A version 3 onion address is 56 random characters with no meaning, which makes it self-authenticating and hard to remember: a mistyped or substituted address goes unnoticed. Petnames, alias systems and blockchain registries make names usable, and each adds a party to trust and a place to attack.

**Groups.** Group messaging adds new signals: joining and leaving, membership lists and the traffic pattern of a whole group. Strong metadata privacy for groups larger than a handful of people is unsolved.

The next chapter, [pairings and BLS signatures](/pairings-and-bls-signatures), turns from hiding who speaks to proving who signed, with a tool that lets many signatures collapse into one.
