---
title: "Metadata Privacy and Mix Networks: Anonymity Sets, Threat Models, Chaum Mixes and Universal Re-encryption"
slug: "metadata-privacy-and-mix-networks"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why encrypted traffic still shows who talks to whom, how to measure anonymity with anonymity sets and entropy, which adversaries matter, and how Chaum's mixes, cascades, batching rules, cover traffic and universal re-encryption hide the link between sender and receiver."
tags: [cryptography, anonymity, metadata, traffic-analysis, mix-networks, chaum, anonymity-set, cover-traffic, universal-re-encryption, elgamal]
series: "cryptography"
series_order: 54
teaches: [crypto-metadata-problem, crypto-anonymity-vs-confidentiality, crypto-anonymity-set, crypto-anonymity-entropy-metrics, crypto-sender-receiver-relationship-anonymity, crypto-anonymity-adversary-models, crypto-relay-trust-models, crypto-traffic-analysis-resistance, crypto-mix-networks, crypto-mix-replay-protection, crypto-single-mix-anonymity, crypto-mix-cascades-and-free-routes, crypto-mix-batching-strategies, crypto-n-minus-1-attack, crypto-cover-traffic, crypto-universal-reencryption]
mentions: [crypto-messaging-metadata, crypto-sealed-sender, crypto-double-ratchet, crypto-ind-cpa, crypto-hybrid-argument, elgamal-encryption, elgamal-malleability, ciphertext-rerandomisation, crypto-x25519, crypto-onion-routing, crypto-tor, crypto-loopix]
prerequisites: [mls-and-open-problems-in-messaging, elgamal-and-hybrid-encryption, indistinguishability-and-unforgeability, probability-for-cryptographers, diffie-hellman-and-ecdh]
merged_from: []
---

A source inside a ministry sends a document to a journalist over Signal. The Double Ratchet keeps the content safe, and nobody on the network can read a single byte of it. The source can still be found. An investigator who sees the traffic of both phones notices that one phone uploaded a blob of a certain size and, moments later, the other phone downloaded a blob of the same size. Encryption hid what was said. It did nothing to hide who said it to whom.

This chapter defines what it means to be anonymous, measures anonymity in bits, sorts adversaries by what they can see and do, and then builds the oldest cryptographic answer, David Chaum's mix, from one server up to chains of servers, batching rules, cover traffic and a ciphertext that anyone can refresh without a key.

**Prerequisites:** [what a messaging server still sees](/mls-and-open-problems-in-messaging#metadata) and [sealed sender](/mls-and-open-problems-in-messaging#sealed-sender), [IND-CPA security](/indistinguishability-and-unforgeability#ind-cpa), [ElGamal encryption](/elgamal-and-hybrid-encryption#scheme) and its [malleability](/elgamal-and-hybrid-encryption#malleability), [hybrid arguments](/probability-for-cryptographers#hybrids) and [Diffie-Hellman](/diffie-hellman-and-ecdh).

## What encryption leaves visible {#metadata}

The [messaging chapters](/mls-and-open-problems-in-messaging#metadata) called everything around the content **metadata**: the identities of the two endpoints, the time of each message, the size of each packet, the total volume and how often two parties talk. A network observer sees all of it without breaking any cryptography, because routers need addresses to deliver packets and every packet has a length and a time.

In numbers (Figure 1): At 14:32 the source's phone opens a TLS connection to the Signal server and uploads 4,812 bytes. Two seconds later the journalist's phone receives a push notification from a server under `googleapis.com`, the service that wakes Android phones. Half a second after that, the journalist's phone downloads 4,812 bytes. The observer has decrypted nothing and is already fairly sure the two phones are in conversation.

![A timeline with the source's phone above and the journalist's phone below. At 0 seconds after 14:32 the source connects to the Signal server and uploads 4,812 bytes. At 2 seconds a push notification from googleapis.com reaches the journalist, and at 2.5 seconds the journalist downloads 4,812 bytes.](figures/metadata-trace.svg)

*Figure 1. Four observable events. The matching size and the short delay link the two phones although every byte is encrypted.*

One coincidence could be chance. The power of this **traffic analysis** comes from repetition: if the pattern recurs every time the source sends something, the chance that two unrelated phones keep matching falls quickly. Timing and volume act as a fingerprint.

Signal's **sealed sender**, introduced in 2018, hides the sender's identity from the Signal service itself. It does not help here, because the observer in this story sits on the two access networks and never asks the server anything.

A real case shows how little an investigator may need. In December 2013 a Harvard student emailed bomb threats, a hoax meant to cancel a final exam, through a throwaway email service reached over Tor. Tor did its job: the emails could not be traced to him through the network. According to the FBI affidavit, Harvard's records showed that he had used Tor over the campus wireless network in the hours before the emails arrived, and he confessed when interviewed. The fact of using Tor, at that time and on that network, was the identifying signal: when few people on a network use Tor, being one of them is already most of an identification. Nothing was decrypted.

The goal of the systems in this chapter is therefore to hide which pairs of people communicate, and ideally to hide whether anyone is communicating at all. Encrypting the payload is necessary for that but far from sufficient against someone watching the network.

## Anonymity and confidentiality {#two-axes}

It helps to separate two questions an adversary can ask. In a **confidentiality** game the adversary knows who the parties are and tries to learn the message, which is the game of the [IND-CPA definition](/indistinguishability-and-unforgeability#ind-cpa). In an **anonymity** game the adversary may know every message in full and tries to learn which sender sent which one.

The two properties are independent (Figure 2). TLS to a website gives confidentiality without anonymity: the content is hidden and the endpoints are on every packet. A statement posted in plain text on a public board through Tor gives anonymity without confidentiality, because everyone can read it and nobody knows who wrote it. A TLS connection carried through Tor gives both, and email sent in plaintext over SMTP gives neither.

![A two by two grid with content visible or hidden across the top and identity visible or hidden down the side. Plaintext email over SMTP has neither property, TLS to a website has confidentiality, a public post through Tor has anonymity, and Tor carrying TLS has both.](figures/two-axes.svg)

*Figure 2. The two axes. Each of the four cells is a real way to send a message.*

Anonymity systems are almost always built on top of confidential, authenticated channels. Tor's relays, for example, talk to each other over TLS. For the rest of the chapter assume that every link already carries authenticated encryption, and concentrate on hiding the endpoints.

<Quiz id="q1" />

## Anonymity sets and how to measure them {#anonymity-sets}

The vocabulary of the field was fixed by Andreas Pfitzmann and Marit Hansen in a terminology paper that they revised for years. The notion everything else builds on is the anonymity set.

> [!DEFINITION] Anonymity set
> Write $\mathcal{P}$ for everyone who could take part, and let $E$ be an event the adversary $\mathcal{A}$ observes, for example "an unknown sender emitted 4 KB at 14:32:05". The **anonymity set** of $E$ is
> $$
> \begin{aligned}
> &\mathrm{AS}_{\mathcal{A}}(E) = \{P \in \mathcal{P} :\\
> &\quad \mathcal{A} \text{ finds it plausible}\\
> &\quad \text{that } P \text{ caused } E\}.
> \end{aligned}
> $$
> A person is anonymous when the adversary cannot identify them within this set.

The set depends on the event and on the adversary. Suppose 1,000 users send messages through a mix in one hour, so the naive anonymity set of any message has 1,000 members. The adversary then learns that 800 of the users connect from European address ranges while the sender's session used a US-English keyboard layout. About 200 candidates remain. Each further attribute (time zone, browser version, typing rhythm) cuts the set again, which is why anonymity tools try hard to make all their users look the same.

Size alone is too coarse a measure. Ten suspects sound like decent cover, but if the adversary's evidence puts one of them at probability 0.9, the other nine are mostly decoration. The standard fix is to measure the **entropy** of the adversary's posterior distribution $p_P = \Pr[P \text{ caused } E]$:

$$
H(\mathrm{AS}) = -\sum_{P \in \mathrm{AS}} p_P \log_2 p_P .
$$

For a fixed set size, $H$ is largest when the posterior is uniform, and then $H = \log_2 |\mathrm{AS}|$. Two ways of reading $H$ are in common use, both from papers at the 2002 workshop on privacy-enhancing technologies. Serjantov and Danezis read $2^H$ as an **effective set size**: the number of equally likely suspects that would leave the adversary equally uncertain. Díaz, Seys, Claessens and Preneel define the **degree of anonymity** $d = H / \log_2 N$, where $N$ is the number of users in the system, so that $d$ runs from 0 (identified) to 1 (perfect).

```python title="entropy.py"
# How anonymous is a suspect list? Entropy H of the adversary's posterior,
# the effective set size 2^H and the degree H / log2(N) for N users in all.
from math import log2

def entropy(ps):
    assert abs(sum(ps) - 1) < 1e-12
    return -sum(p * log2(p) for p in ps if p > 0)

cases = {                                   # name: (posterior, N)
    "1000 users, all alike": ([1 / 1000] * 1000, 1000),
    "200 left after side information": ([1 / 200] * 200, 1000),
    "10 suspects, all alike": ([1 / 10] * 10, 10),
    "10 suspects, one at 0.9": ([0.9] + [0.1 / 9] * 9, 10),
}
for name, (ps, n) in cases.items():
    h = entropy(ps)
    print(f"{name:32s} H={h:5.2f} bits  2^H={2 ** h:6.1f}  degree={h / log2(n):.2f}")
```

```text output-of="entropy"
1000 users, all alike            H= 9.97 bits  2^H=1000.0  degree=1.00
200 left after side information  H= 7.64 bits  2^H= 200.0  degree=0.77
10 suspects, all alike           H= 3.32 bits  2^H=  10.0  degree=1.00
10 suspects, one at 0.9          H= 0.79 bits  2^H=   1.7  degree=0.24
```

The side information cost the sender about 2.3 bits. The skewed list of ten is worth less than one bit, an effective set of fewer than two people, against 3.32 bits for ten equally likely suspects. Counting suspects without weighting them overstates anonymity.

Anonymity is therefore a property of a crowd. A user cannot be anonymous alone, and every extra user who looks the same makes everyone safer. Roger Dingledine and Nick Mathewson called this "anonymity loves company" in 2006: each user weighs the latency and bandwidth an anonymity system costs against the benefit of a larger crowd, and a system that is too slow or awkward loses users and with them the protection it offers to those who stay.

<Quiz id="q2" />

## Sender, receiver and relationship anonymity {#flavours}

Pfitzmann and Hansen distinguish three properties of a message.

- **Sender anonymity**: given a message, the adversary cannot tell which member of the set sent it.
- **Receiver anonymity**: given a message, the adversary cannot tell who will receive it.
- **Relationship anonymity**, also called sender-receiver unlinkability: even if the adversary knows everyone who sent and everyone who received in some period, it cannot pair a sender with the receiver of a given message.

Sender and receiver anonymity are independent of each other. Either one implies relationship anonymity, since a pair cannot be linked when one of its ends is hidden. Relationship anonymity is therefore the weakest of the three, and it is the one a system can offer while both ends stay visible. Two everyday systems show the independence of the first two. A radio broadcast gives strong receiver anonymity, since anyone in range can listen and nobody can tell who is listening, but weak sender anonymity, since direction finding can locate the transmitter. A package left at an anonymous drop point protects the sender, but whoever collects it can be watched at the pickup.

Deployed designs aim at different properties. Tor's onion services, the subject of [the next chapter](/onion-routing-and-tor), mainly hide the server, while each client keeps its own anonymity as an ordinary Tor user. Mix networks mainly aim at relationship anonymity: everyone may see that Alice sent something and that Bob received something, as long as nobody can link the two.

<Quiz id="q3" />

## Who the adversary is {#adversaries}

The strength of any anonymity claim depends more on the adversary it assumes than on any other detail. Three classes are standard.

| Adversary | What it sees | What it can do |
|---|---|---|
| Local | a few links near one endpoint: an ISP, a company firewall, café Wi-Fi | observe only |
| Global passive (GPA) | every link in the network at once | observe only; no injecting, dropping or changing packets |
| Active | some or all links | also insert, drop, delay and modify packets, and run or corrupt relays |

The global passive adversary models a national intelligence agency or a large telecom interception programme. Against it, no **low-latency** design is fully secure: if a packet enters the network and a matching packet leaves a fraction of a second later, correlating the entry and exit timings links them, however many layers of encryption lie in between. The Tor design paper of 2004 says plainly that Tor does not defend against a global passive adversary.

Relays get trust models of their own. An **honest-but-curious** relay follows the protocol and records whatever it learns. A **Byzantine** relay deviates arbitrarily: it drops, delays, replays or tags traffic. Most deployed systems assume some relays are Byzantine but need far less than an honest majority of them. A Tor circuit is safe against end-to-end correlation as long as its first relay (the guard) and its last relay (the exit) are not both controlled by the adversary. Where Tor does need an honest majority is the small set of directory authorities: a network consensus is valid only with signatures from more than half of them.

<Quiz id="q4" />

## Four defences against traffic analysis {#traffic-analysis}

A system resists traffic analysis when an observer cannot infer who talks to whom from what is visible outside the encryption: the identities of the senders, the times, the volumes, the bursts and the packet sizes. Four mechanisms work together for this.

1. **Padding** to a uniform packet size, so that sizes carry no information.
2. **Cover traffic**, dummy packets that look exactly like real ones, so that silence looks like activity and the start of a real conversation changes nothing visible.
3. **Mixing**, which delays and reorders messages so that timing no longer matches inputs to outputs.
4. **Dummy paths**, so that even a corrupted relay cannot tell real traffic from filler.

Against a global passive adversary all four are needed: each one closes a channel that the others leave open. Tor does the first one fully, since all its cells have the same length, 514 bytes, on all links. Fixed-size cells still leave timing and volume visible, and Tor adds only limited padding and no deliberate per-message delay, by design: it chose low latency so that people can browse the web. Loopix, a mix network published in 2017 and discussed later in the series, uses all four mechanisms and pays for them with latency measured in seconds.

> [!DEEPER] Going deeper
> Tor has two kinds of padding, and they are easy to confuse. **Connection-level padding** sends PADDING cells on the link between the client and its guard, negotiated with a PADDING_NEGOTIATE link cell. It targets the flow records that routers keep (NetFlow-style summaries of who connected when and for how long), so that a client's idle connection does not stand out. **Circuit-level padding** sends DROP relay messages along a circuit, driven by small state machines that the client negotiates with a chosen hop such as the middle relay. Its first use was to make the setup of onion-service circuits look like ordinary circuits. Neither kind is the cover traffic of mechanism 2: neither tries to hide whether the user is communicating at all.

<Quiz id="q5" />

## Chaum's mix {#chaum-mix}

The first cryptographic system for anonymous communication is David Chaum's mix, published in Communications of the ACM in 1981. The same paper introduced untraceable return addresses and digital pseudonyms.

A **mix** is a relay server that publishes a public key $pk_M$. To send message $m$ to Bob through it, Alice encrypts the recipient and the message together with fresh randomness $r$:

$$
c = \mathrm{Enc}_{pk_M}(r \,\|\, \text{Bob} \,\|\, m).
$$

The mix decrypts $c$, throws $r$ away and queues the pair (Bob, $m$). It does not forward anything yet. It waits until it holds a **batch** of messages from several senders, then sends them all out in an order that has nothing to do with the order of arrival. Chaum suggested sorting the outputs, which is the simplest such order. In practice $m$ is itself encrypted end to end for Bob, so the mix and the observer see only Bob's address and an opaque blob.

Each part of this has a reason.

- **The randomness $r$.** If two senders send the same text to the same recipient, a deterministic encryption would give identical ciphertexts, and the observer could match the identical outputs to them. Encryption with fresh randomness makes every ciphertext look new; in modern terms the scheme must be IND-CPA secure. Merely one-way encryption is not enough, because an observer who can guess candidate plaintexts can encrypt each guess and compare.
- **Replay protection.** Suppose the adversary copies Alice's ciphertext and submits it again in a later batch. If the mix processes it twice, the same message goes to the same recipient twice, and the recipient who receives a duplicate is Alice's correspondent. Chaum's mix therefore remembers every input it has processed and discards repeats.
- **Equal sizes.** If Alice's input is the only long one and one output is long, size alone links them, so every message is padded to the same length.

The program below runs one mix with four senders. Its encryption is a toy: X25519 key agreement (checked against the published test vector from RFC 7748), a SHA-256 keystream and an HMAC tag, with the code in the box after the output. It is for learning, and a real mix uses a vetted library.

```python title="mix.py"
# One Chaumian mix: decrypt, drop replays, wait for the batch, reorder.
# Seeded so the output repeats; a toy for learning, not a deployable mix.
import hashlib, random
from mixlib import keypair, seal, unseal
rng = random.Random(54)
mix_sk, mix_pk = keypair(rng)
pairs = [("Asha", "Uma", "draft attached"), ("Ben", "Ravi", "call me"),
         ("Chen", "Tomas", "see you soon"), ("Dana", "Sofia", "got it")]
pad = lambda s: s.encode().ljust(32, b".")           # every message is 32 bytes
batch = [seal(mix_pk, pad(f"{to}|{note}"), rng) for fr, to, note in pairs]
for (fr, _, _), c in zip(pairs, batch):
    print(f"in  from {fr:5s} {c[:4].hex()}... {len(c)} bytes")
batch.append(batch[1])                               # an attacker replays Ben's
seen, out = set(), []
for c in batch:
    d = hashlib.sha256(c).digest()
    if d in seen:
        print("replay dropped"); continue
    seen.add(d); out.append(unseal(mix_sk, c))
for m in sorted(out):                                # order depends only on content
    to, body = m.rstrip(b".").decode().split("|")
    print(f"out to   {to:5s} {len(m)} bytes: {body}")
again = seal(mix_pk, pad("Uma|draft attached"), rng)
print("same plaintext, same ciphertext?", again == batch[0])
```

```text output-of="mix"
in  from Asha  ff7bd9cc... 80 bytes
in  from Ben   a466c3dc... 80 bytes
in  from Chen  1e855edb... 80 bytes
in  from Dana  3e6c1325... 80 bytes
replay dropped
out to   Ravi  32 bytes: call me
out to   Sofia 32 bytes: got it
out to   Tomas 32 bytes: see you soon
out to   Uma   32 bytes: draft attached
same plaintext, same ciphertext? False
```

Every input is 80 bytes: a 32-byte ephemeral public key, the 32-byte padded message and a 16-byte tag. Every output is 32 bytes. The outputs leave sorted by recipient, so Ben's message goes first although Ben was second to arrive (Figure 3). Sealing Asha's plaintext a second time gives a different ciphertext, which is the randomness at work.

![Four senders, Asha, Ben, Chen and Dana, each send an 80-byte ciphertext into a mix that decrypts, drops replays, waits for the batch, sorts by content and sends. A replayed copy of Ben's ciphertext is dropped. Four 32-byte messages leave to Ravi, Sofia, Tomas and Uma.](figures/chaum-mix.svg)

*Figure 3. The batch of the program. Only the mix's private key connects the left side to the right side.*

<details><summary>Full program: the toy sealing module</summary>

```python title="mixlib.py"
# Toy public-key sealing for the mix programs: X25519 from RFC 7748, a SHA-256
# keystream and an HMAC-SHA256 tag. A model for learning; real systems use a
# vetted library.
import hashlib, hmac
P, BASE = 2**255 - 19, (9).to_bytes(32, "little")

def x25519(k, u):                      # the Montgomery ladder of RFC 7748
    k = bytearray(k); k[0] &= 248; k[31] = (k[31] & 127) | 64
    n, x1 = int.from_bytes(k, "little"), int.from_bytes(u, "little") % 2**255
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):
        b = (n >> t) & 1
        if swap ^ b: x2, x3, z2, z3 = x3, x2, z3, z2
        swap = b
        A, B, C, D = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        AA, BB, DA, CB = A * A, B * B, D * A, C * B
        x3, z3 = (DA + CB) ** 2 % P, x1 * (DA - CB) ** 2 % P
        x2, z2 = AA * BB % P, (AA - BB) * (AA + 121665 * (AA - BB)) % P
    if swap: x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")

# RFC 7748, Section 5.2, first test vector
assert x25519(bytes.fromhex("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"),
              bytes.fromhex("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c")).hex() \
       == "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552"

def keypair(rng):
    sk = rng.randbytes(32)
    return sk, x25519(sk, BASE)

def _keys(shared, epk, pk):
    k = hashlib.sha256(shared + epk + pk).digest()
    return hashlib.sha256(b"enc" + k).digest(), hashlib.sha256(b"mac" + k).digest()

def _stream(key, n):
    blocks = (hashlib.sha256(key + i.to_bytes(4, "big")).digest() for i in range(n // 32 + 1))
    return b"".join(blocks)[:n]

def seal(pk, msg, rng):                # 32-byte ephemeral key + ciphertext + 16-byte tag
    esk, epk = keypair(rng)
    ek, mk = _keys(x25519(esk, pk), epk, pk)
    ct = bytes(a ^ b for a, b in zip(msg, _stream(ek, len(msg))))
    return epk + ct + hmac.new(mk, epk + ct, "sha256").digest()[:16]

def unseal(sk, blob):
    epk, ct, tag = blob[:32], blob[32:-16], blob[-16:]
    ek, mk = _keys(x25519(sk, epk), epk, x25519(sk, BASE))
    if not hmac.compare_digest(tag, hmac.new(mk, epk + ct, "sha256").digest()[:16]):
        raise ValueError("bad tag")
    return bytes(a ^ b for a, b in zip(ct, _stream(ek, len(ct))))
```

</details>

<Quiz id="q6" />

## What one mix guarantees {#single-mix}

Three conditions make a single mix unlinkable: the encryption is randomised and IND-CPA secure, the mix never flushes a batch of fewer than two messages, and all outputs have the same size. Under them the mix gives a clean guarantee.

> [!THEOREM] Anonymity of one mix
> Let the mix be honest and its encryption IND-CPA secure, let a batch hold $n \ge 2$ messages of equal length, and let every assignment of the $n$ senders to the $n$ recipients be equally likely before the observation. Then no efficient adversary watching the network can distinguish "sender $S$'s message went to $R_i$" from "it went to $R_j$" with non-negligible advantage. Its posterior over the $n$ recipients is computationally close to uniform.

> [!PROOF]
> The adversary sees the $n$ input ciphertexts with their senders, the $n$ outputs with their recipients, and timing that is the same for the whole batch. The output order is fixed by the contents (or by a permutation the mix picks uniformly at random), so it says nothing about the order of arrival. The only possible link between an input and an output is the input ciphertext itself.
>
> Change the inputs one at a time into encryptions of a fixed dummy message of the same length, keeping the outputs as they were. An adversary that noticed any single change would break IND-CPA, so by a [hybrid argument](/probability-for-cryptographers#hybrids) over the $n$ steps its total advantage is at most $n$ times an IND-CPA advantage, which is negligible. In the last world the inputs carry no information about the outputs, so the adversary's posterior equals its prior, which is uniform over the $n$ recipients.

The proof shows where the assumptions hide. Equal lengths: without them, a length matches an input to an output before any cryptography is involved. An honest mix: the mix knows the whole input-output mapping, so a corrupt mix gives everything away. A uniform prior: if the adversary already knows that Alice writes to Bob every evening, Bob's chance of being her recipient exceeds $1/n$ before the batch is even observed, and the mix cannot remove knowledge the adversary brought with it.

The theorem is also only about a passive adversary. An active one can submit ciphertexts of its own, and if the encryption is malleable it can tag a victim's ciphertext, much like the [ElGamal bid that was doubled without the key](/elgamal-and-hybrid-encryption#malleability), and then look for the tagged output. A replay is the simplest tag of all. Practical mixes therefore authenticate every layer, as the toy above does with its HMAC, and reject anything that fails the check.

## Chains of mixes {#cascades}

A single mix is a single point of trust: it sees every plaintext and the full mapping from inputs to outputs. Chaum's answer was to chain mixes. For a path $M_1, M_2, \dots, M_k$, Alice wraps her message in one layer per mix, innermost layer last:

$$
\begin{aligned}
c = \mathrm{Enc}_{pk_{M_1}}\big(&M_2 \,\|\, \mathrm{Enc}_{pk_{M_2}}(M_3 \,\|\, \cdots \\
&\mathrm{Enc}_{pk_{M_k}}(\text{Bob} \,\|\, m)\cdots)\big).
\end{aligned}
$$

Mix $M_i$ removes one layer and learns only the next hop. The first mix knows that Alice sent something, the last knows Bob and $m$, and none of them knows both. The batch is unlinkable as long as at least one mix on the path is honest: that mix's reordering already breaks every link, and the others cannot restore it.

```python title="cascade.py"
# Nested encryption through a cascade of three mixes. Each mix removes one
# layer and learns only the next hop. Seeded; a toy for learning.
import random
from mixlib import keypair, seal, unseal
rng = random.Random(55)
mixes = {name: keypair(rng) for name in ("M1", "M2", "M3")}
route = ["M1", "M2", "M3"]
packet = b"Bob|" + b"meet at the library".ljust(32, b".")
for i in reversed(range(len(route))):                 # build from the inside out
    packet = seal(mixes[route[i]][1], packet, rng)
    if i > 0:
        packet = route[i].encode() + b"|" + packet
print("Alice sends", len(packet), "bytes to M1")
for name in route:
    inner = unseal(mixes[name][0], packet)
    hop, packet = inner.split(b"|", 1)
    print(f"{name} learns next hop {hop.decode():3s} and forwards {len(packet)} bytes")
print("Bob receives:", packet.rstrip(b".").decode())
```

```text output-of="cascade"
Alice sends 186 bytes to M1
M1 learns next hop M2  and forwards 135 bytes
M2 learns next hop M3  and forwards 84 bytes
M3 learns next hop Bob and forwards 32 bytes
Bob receives: meet at the library
```

The packet shrinks by 51 bytes at each of the first two mixes (48 bytes of key and tag plus the 3-byte hop label) and by 52 at the last, whose label "Bob|" is one byte longer. That leaks something: a mix that receives a small packet knows it is near the end of the path. Real mix formats avoid this by padding each layer back to the same length, so every mix sees packets of one size and cannot tell its position.

Two topologies are in use. In a **cascade** everyone uses the same fixed sequence of mixes, so all messages form one big batch and the analysis is simple. In a **free-route** network each sender picks a path of their own. That multiplies the possible paths and can enlarge the anonymity set, but it makes the analysis harder, because observers who control different parts of the network learn different things about each path.

> [!DEEPER] Going deeper
> The constant-size packet format used by most modern mix designs is Sphinx, by George Danezis and Ian Goldberg (2009). Each mix shares a Diffie-Hellman secret with the sender through a single group element in the header, blinds that element before passing it on so that the next mix sees an unrelated value, removes one layer of routing information and pads the header back to its fixed length. Its size grows with the maximum path length, never with a mix's position.

## When a mix sends its batch {#batching}

A mix has to decide when to flush. The rule sets both the anonymity and the latency, and the classic rules trade one against the other.

| Rule | Flushes when | Anonymity set per flush | Latency |
|---|---|---|---|
| Threshold | it holds exactly $n$ messages | exactly $n$ | unbounded when traffic is light |
| Timed | every $T$ seconds | whatever arrived, possibly 1 | at most $T$ |
| Threshold-or-timed | $n$ messages or $T$ seconds, whichever comes first | between 1 and $n$ | at most $T$ |
| Pool | it holds $n$; sends $n - \ell$ of them at random and keeps $\ell$ | reaches back into earlier rounds | random, unbounded tail |
| Stop-and-go | each message's own delay, chosen by the sender per mix | everything in the mix during that delay | chosen by the sender |

A timed mix may protect nobody in a quiet hour, since a flush of one message has an anonymity set of one, while a threshold mix may hold a message all night. Threshold-or-timed is the simplest practical compromise. The messages a **pool mix** keeps behind may have arrived in any earlier round, so the anonymity set of a message that leaves now stretches back across rounds. In a **stop-and-go** mix, proposed by Kesdogan, Egner and Büschkes in 1998, the sender picks a random delay for each mix on the path, and Loopix uses a simplified version of the idea.

## Flooding a mix: the (n-1) attack {#n-minus-1}

An active adversary can defeat a threshold mix outright. Take a mix with threshold $n = 100$. When Alice's message arrives, the adversary immediately sends 99 messages of its own, and it delays other honest senders long enough that nobody else gets in. The mix flushes 100 messages. The adversary knows the destinations of its own 99, so the one remaining output, $100 - 99 = 1$, is Alice's. This is the **(n-1) attack**, also called a flooding or blending attack.

A pool mix makes the attack harder but does not stop it. Let the mix keep $\ell = 50$ messages, so that a flush happens when it holds 150 and sends a random 100 of them. When Alice's message arrives, the pool still holds 50 older honest messages, and an output cannot be tied to a single round. The attacker now works in two phases:

1. **Drain the pool.** Block honest senders and send 100 messages of its own per flush. Each honest message in the pool stays behind with probability $50/150 = 1/3$ per flush. The attacker counts its own messages as they come out, so it knows exactly when the pool holds only its messages.
2. **Isolate Alice.** Let Alice's message in with 99 of its own, then keep sending 100 per flush. Alice's message leaves in any given flush with probability $100/150 = 2/3$, so on average after $1/(2/3) = 1.5$ flushes. The first unknown output is hers.

Serjantov, Dingledine and Syverson analysed this "trickle and flood" strategy against many mix types in 2002. The pool turns certain success in one flush into success that takes a random number of flushes and many more messages, which raises the cost of the attack and makes it slower and more visible, but the attacker still wins in the end. A simulation of the attack gives the numbers.

<details><summary>Full program: simulating the attack on a pool mix</summary>

```python title="nminus1.py"
# The (n-1) attack against a pool mix that holds 150 messages, sends a random
# 100 of them and keeps 50. The attacker blocks honest senders, floods the mix
# with his own messages until the pool is his, then lets Alice's message in
# with 99 of his and keeps flooding until one output is not his.
# Seeded Monte Carlo; a toy model of the mix, not of any deployed system.
import random
rng = random.Random(2002)
N_OUT, POOL, TRIALS = 100, 50, 10000

def flush(pool, arrivals):                    # pool and arrivals: lists of labels
    held = pool + arrivals
    rng.shuffle(held)
    return held[:POOL], held[POOL:]           # (kept, sent)

flush_rounds = wait_rounds = 0
for _ in range(TRIALS):
    pool = ["honest"] * POOL
    while "honest" in pool:                   # phase 1: drain the honest pool
        pool, _ = flush(pool, ["attacker"] * N_OUT); flush_rounds += 1
    arrivals, rounds = ["Alice"] + ["attacker"] * (N_OUT - 1), 0
    while True:                               # phase 2: wait for Alice to leave
        pool, sent = flush(pool, arrivals); rounds += 1
        if "Alice" in sent: break
        arrivals = ["attacker"] * N_OUT
    wait_rounds += rounds
f, w = flush_rounds / TRIALS, wait_rounds / TRIALS
print(f"threshold mix of {N_OUT}: Alice found after 1 flush and {N_OUT - 1} messages")
print(f"pool mix: {f:.2f} flushes to drain the pool, then {w:.2f} until Alice leaves")
print(f"pool mix: about {N_OUT * (f + w) - 1:.0f} attacker messages on average")
```

```text output-of="nminus1"
threshold mix of 100: Alice found after 1 flush and 99 messages
pool mix: 4.59 flushes to drain the pool, then 1.50 until Alice leaves
pool mix: about 609 attacker messages on average
```

</details>

Over 10,000 simulated attacks the pool costs the attacker about 4.6 flushes to drain and 1.5 more to isolate Alice, roughly 609 messages against 99 for the threshold mix, and the attack succeeds every time. The main defence is the subject of the next section: traffic that keeps the mix from ever holding only messages the attacker controls, and that lets clients notice a flood.

<Quiz id="q7" />

## Cover traffic and the price of mixing {#cover-traffic}

Cover traffic keeps a mix from ever being empty and hides the absence of real messages: if every client sends at a steady rate whether or not it has anything to say, an observer learns nothing from the moments when someone starts or stops talking. Loopix gives each client three kinds of traffic at random times: real messages, dummy messages addressed to nobody in particular, and **loop** messages that the client sends through the network back to itself. A loop that fails to come home tells the client that some mix is dropping or delaying traffic, which is exactly the signature of an (n-1) attack.

The protection has two unavoidable costs. Cover traffic costs bandwidth, since most bytes on the wire are filler, and mixing costs latency, since messages wait in batches. Das, Meiser, Mohammadi and Kate made the trade-off precise in 2018 as an **anonymity trilemma**: a system can have at most two of strong anonymity, low bandwidth overhead and low latency. Tor picks low latency and low overhead and gives up protection against the global passive adversary. Loopix picks strong anonymity and pays in bandwidth and seconds of delay.

## Universal re-encryption {#universal-reencryption}

A chain of decryption mixes needs the sender to know every mix's public key and to build the layers in advance. A **re-encryption mix** works differently. The batch is a list of ElGamal ciphertexts, and each mix [re-randomises](/elgamal-and-hybrid-encryption#malleability) every ciphertext and shuffles the list. The plaintexts never appear, but re-randomising $(g^r, m h^r)$ requires the public key $h$ it was encrypted under. A mix shuffling a public bulletin board where each item is for a different recipient would need to know which key belongs to which item, and that is the very link the board is supposed to hide.

Philippe Golle, Markus Jakobsson, Ari Juels and Paul Syverson removed the need for the key in 2004 with **universal re-encryption**.

> [!DEFINITION] Universal re-encryption
> A public-key scheme $(\mathrm{Gen}, \mathrm{Enc}, \mathrm{Dec})$ with an extra algorithm $\mathrm{ReRand}$ such that
> 1. $\mathrm{Dec}_{sk}(\mathrm{ReRand}(c)) = \mathrm{Dec}_{sk}(c)$: the plaintext does not change;
> 2. $\mathrm{ReRand}$ takes only the ciphertext and fresh coins, and no key;
> 3. $c$ and $\mathrm{ReRand}(c)$ are computationally unlinkable: given both, nobody without the key can tell that one came from the other.

The construction is ElGamal with a passenger. Under the key $y = g^x$, the ciphertext of $m$ is two ElGamal pairs, the second of which encrypts the number 1:

$$
\begin{aligned}
c = \big(&(g^{r_1},\; m\, y^{r_1}),\\
&(g^{r_2},\; y^{r_2})\big).
\end{aligned}
$$

The second pair is a fresh encryption of 1 under the same key, and raising it to any power $s$ gives another encryption of 1, since $1^s = 1$. That is all a re-randomiser needs. With fresh $s_1, s_2$ it multiplies the second pair, raised to $s_1$, into the first, and raises the second pair to $s_2$:

$$
\begin{aligned}
\mathrm{ReRand}(c) = \big(&(g^{r_1 + r_2 s_1},\; m\, y^{r_1 + r_2 s_1}),\\
&(g^{r_2 s_2},\; y^{r_2 s_2})\big).
\end{aligned}
$$

Both pairs have new randomness, the first still encrypts $m$ and the second still encrypts 1, and the key $y$ was never used. The recipient decrypts the first pair as usual with $x$. The second pair gives her a test as well: on her own items it decrypts to 1, while under someone else's key it decrypts to a random-looking element, so she can scan a whole board and pick out what is hers.

The program runs this in a toy group, with $p = 467 = 2 \cdot 233 + 1$ and $g = 4$, which has prime order 233. A group this small offers no security at all; it keeps the numbers readable.

```python title="ur.py"
# Universal re-encryption (Golle, Jakobsson, Juels and Syverson) in a toy group:
# p = 467 = 2*233 + 1, g = 4 of prime order 233. Far too small to be secure.
p, q, g = 467, 233, 4
assert pow(g, q, p) == 1 and all(q % d for d in range(2, 16))
x = 57; y = pow(g, x, p)                      # the recipient's key pair

def enc(m, r1, r2):                           # ElGamal of m, then of 1
    return ((pow(g, r1, p), m * pow(y, r1, p) % p), (pow(g, r2, p), pow(y, r2, p)))

def rerand(c, s1, s2):                        # uses no key at all
    (a0, b0), (a1, b1) = c
    return ((a0 * pow(a1, s1, p) % p, b0 * pow(b1, s1, p) % p),
            (pow(a1, s2, p), pow(b1, s2, p)))

def dec(pair, key):
    a, b = pair
    return b * pow(a, q - key, p) % p         # b / a^key, since a^q = 1

m = pow(g, 10, p)
c = enc(m, 11, 22)
c2 = rerand(c, 33, 44)
print("m =", m, "| c =", c, "| c' =", c2)
print("decrypt c:", dec(c[0], x), "| decrypt c':", dec(c2[0], x), "| second pair:", dec(c2[1], x))
print("someone else's key on c': second pair", dec(c2[1], 101))
```

```text output-of="ur"
m = 161 | c = ((177, 368), (40, 91)) | c' = ((212, 163), (130, 423))
decrypt c: 161 | decrypt c': 161 | second pair: 1
someone else's key on c': second pair 127
```

With $x = 57$, $m = g^{10} = 161$, $r_1 = 11$, $r_2 = 22$, $s_1 = 33$ and $s_2 = 44$, all four components change and both decryptions still give 161 (Figure 4). The second pair of $c'$ decrypts to 1 under the right key and to 127 under the key 101.

![The ciphertext c consists of the pairs (177, 368), which encrypts m = 161, and (40, 91), which encrypts 1. ReRand, with no key, multiplies pair 1 by pair 2 to the power s1 = 33 and raises pair 2 to the power s2 = 44. The result c prime consists of (212, 163), which still decrypts to 161, and (130, 423), which still decrypts to 1.](figures/universal-reencryption.svg)

*Figure 4. One re-randomisation in the toy group. A mix can do this to every item on a board without knowing whose item it is.*

This makes **anonymous bulletin boards** possible: users post ciphertexts under their recipients' keys, mixes shuffle and re-randomise the whole board without holding any key, and each recipient scans it for her items. One more property is needed: a ciphertext must not reveal which key it was made for, which the paper calls **key privacy**. ElGamal has it when every user's key lives in the same group, because then every ciphertext is just four group elements. A system in which each recipient picked their own group would tag every ciphertext with its owner.

<Quiz id="q8" />

## An exercise: a quiet night at a timed mix {#exercise}

A timed mix flushes every 10 minutes. At night, messages from other users arrive at random, independently of each other, at an average rate of 2 per 10-minute interval, so the number of other messages in any one interval follows a Poisson distribution with mean 2. Alice sends one message during the night.

1. What is the probability that Alice's message is flushed alone?
2. What is the expected size of the batch that carries her message?
3. The operator switches to threshold-or-timed with threshold 5 and the same 10 minutes. Does that help Alice at night?

> [!SOLUTION] Show solution
> 1. The number $K$ of other messages in Alice's interval is Poisson with mean $\lambda = 2$, so
>    $$
>    \Pr[K = 0] = e^{-\lambda} = e^{-2} \approx 0.135 .
>    $$
>    If she sends one message every night, then in about one night in seven her anonymity set is herself alone.
> 2. The batch holds her message and the others, so its expected size is $1 + \mathbb{E}[K] = 1 + 2 = 3$.
> 3. No. A threshold of 5 flushes early only when 5 messages arrive within 10 minutes, which rarely happens at night, and when the timer expires the mix still flushes whatever it holds, possibly Alice's message alone. Threshold-or-timed bounds the latency the same way as before; only cover traffic, or a rule that refuses to flush small batches, raises the anonymity set in a quiet hour.

The mixes in this chapter buy anonymity with latency. The next chapter, [onion routing and Tor](/onion-routing-and-tor), keeps the layered encryption of a mix cascade and gives up the batching, which makes it fast enough for the web and leaves it open to the timing correlation described above.
