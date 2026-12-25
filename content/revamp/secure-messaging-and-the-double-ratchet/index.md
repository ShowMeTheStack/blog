---
title: "Secure Messaging and the Double Ratchet"
slug: "secure-messaging-and-the-double-ratchet"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why messaging needs more than TLS: store-and-forward delivery, a strong attacker, forward secrecy, post-compromise security and deniability, and the Double Ratchet that provides them, built from a KDF chain and a Diffie-Hellman ratchet and run as a toy on a short conversation."
tags: [cryptography, secure-messaging, double-ratchet, forward-secrecy, post-compromise-security, deniability, kdf-chain, signal, otr]
series: "cryptography"
series_order: 51
teaches: [crypto-store-and-forward-messaging, crypto-messaging-threat-model, crypto-otr, crypto-post-compromise-security, crypto-deniability, crypto-deniability-levels, crypto-kdf-chain, crypto-symmetric-ratchet, crypto-dh-ratchet, crypto-root-chain, crypto-double-ratchet, crypto-double-ratchet-security, crypto-skipped-message-keys, crypto-ratchet-header, crypto-header-encryption, crypto-message-key-expansion, crypto-key-erasure-on-devices]
mentions: [crypto-forward-secrecy, crypto-hmac, crypto-hkdf, crypto-x25519, crypto-cbc-mode, crypto-encrypt-then-mac, crypto-tls13-key-update, crypto-x3dh, crypto-digital-signatures, crypto-mac-vs-signature, crypto-random-oracle-model, crypto-cdh]
prerequisites: [man-in-the-middle-kems-and-forward-secrecy, diffie-hellman-and-ecdh, macs-and-hmac, ecb-cbc-and-classical-modes, combining-encryption-and-authentication, tls-1-3-records-suites-and-resumption]
merged_from: []
---

Suppose someone steals your phone tonight and copies everything in its memory, the keys of your messaging app included. Two questions follow. Can the thief read last month's conversations, which an eavesdropper on the network kept as ciphertext? And can the thief read what you write next week? A well-designed messenger answers no to the first question at once, and no to the second after a short delay. This chapter explains what those answers mean and how the Double Ratchet, the algorithm inside Signal and WhatsApp, delivers them.

The first half sets out the problem: how messaging differs from a TLS connection, what the attacker can do, and the properties a messenger aims for. The second half builds the Double Ratchet from its two parts, runs a toy version on a short conversation, and deals with messages that arrive out of order.

**Prerequisites:** [the ratchet in outline](/man-in-the-middle-kems-and-forward-secrecy#ratchet), [X25519](/diffie-hellman-and-ecdh#x25519), [HMAC and HKDF](/macs-and-hmac#hkdf), [CBC mode](/ecb-cbc-and-classical-modes#cbc) and [encrypt-then-MAC](/combining-encryption-and-authentication#etm-theorem).

## Messages that wait on a server {#store-and-forward}

A TLS connection is live. The client and the server are both online, they run a handshake, and records flow within seconds. Messaging works differently. When Alice sends a message, Bob's phone may be switched off, in flight mode or out of coverage, so the message goes to a server, which keeps it until Bob's phone asks for it, perhaps hours or days later. This is **store-and-forward** delivery (Figure 1). With end-to-end encryption the server stores only ciphertext and never holds the plaintext or the keys.

![Two rows of three boxes. Top row, now: Alice encrypts and sends to the server, which stores the message; Bob's box is dashed with the words phone off. Bottom row, later: Alice's box is dashed with the words may be gone; the server delivers the message to Bob, who decrypts it. A note says that the server never sees plaintext or keys.](figures/store-forward.svg)

*Figure 1. Store-and-forward delivery. Alice and Bob do not have to be online together.*

This setting creates three needs that a TLS connection does not have.

1. **A start without the peer.** Alice must be able to encrypt her first message while Bob is offline, so she cannot wait for a reply the way a TLS client waits for the server's hello. Bob has to publish keys in advance, and [the next chapter](/the-signal-protocol) shows how.
2. **Keys that keep changing.** A conversation can last for years and hold a great deal of private material. Its keys should change as it goes, ideally with every message, so that one stolen key opens very little.
3. **Recovery after a compromise.** Phones are lost, repaired, replaced and sometimes infected. A messenger should regain its security by itself after a device's keys have leaked.

The simplest design meets none of these needs. If every message to Bob were encrypted under Bob's one long-term public key, a thief who copied the matching private key would decrypt every stored ciphertext from the past and every message still to come. The table sets the two settings side by side.

| | TLS connection | Secure messaging |
|---|---|---|
| Timing | synchronous, both online | asynchronous, store-and-forward |
| Lifetime | minutes to hours | months to years |
| Key setup | interactive handshake | key bundles published in advance |
| Forward secrecy | per connection (ephemeral DH) | per message (ratcheting) |
| Healing after compromise | no | yes (the DH ratchet) |
| Intermediary | none; the ends talk directly | a server routes and stores |
| Deniability | not a goal | an explicit goal |

TLS 1.3 does have a [KeyUpdate](/tls-1-3-records-suites-and-resumption#key-update) message that replaces the traffic keys inside a connection. It derives the new keys from the old ones and mixes in no new Diffie-Hellman value, so an attacker who holds the current keys can follow every update.

<Quiz id="q1" />

## From OTR to Signal {#otr}

The first widely used protocol with these goals was Off-the-Record Messaging (OTR), published by Nikita Borisov, Ian Goldberg and Eric Brewer in 2004 for instant messaging over networks such as XMPP (Jabber). OTR gave encryption, authentication, forward secrecy and deniability. It refreshed its keys with roughly one new Diffie-Hellman exchange per round of messages, which assumes that both people sit in a live desktop chat. It could not deliver to an offline peer and had no notion of one user with several devices.

TextSecure, the app that later became Signal, began as a derivative of OTR adapted to SMS and push messages. In 2013 Moxie Marlinspike described its new design, which combines a Diffie-Hellman ratchet that runs throughout the conversation with a cheap hash-based ratchet for every single message, so that forward secrecy and recovery after compromise come together at little cost. Joined with an asynchronous key agreement (X3DH, in [the next chapter](/the-signal-protocol)), this design is what is usually called the Signal Protocol.

## What the attacker can do {#threat-model}

Messaging security assumes a strong attacker. The attacker controls the network and can observe, delay, reorder, drop and inject messages. The attacker may control the server as well, because its operator is malicious or because a court has ordered it to help. At some point the attacker may capture the complete state of one device, every key in memory included, by stealing or seizing the phone or by planting malware on it. The attacker may also learn a long-term identity key through a targeted attack or a legal order.

The goal of end-to-end encryption is that even a fully compromised server learns no message content. Messaging adds a second goal: the protocol should recover from a device compromise once the attacker's access ends. Figure 2 pairs each threat with the property that answers it.

![Four threat boxes on the left joined by lines to five property boxes on the right. Network attacker joins integrity and confidentiality. Compromised server joins confidentiality. Device compromise joins forward secrecy and post-compromise security. Transcript disclosure joins deniability.](figures/threat-map.svg)

*Figure 2. The threats a messenger faces and the properties that answer them.*

Integrity and confidentiality against the network come from authenticated encryption, as in any secure channel, and the server cannot read messages because it never holds the keys. The two properties that answer device compromise are specific to messaging and need careful definitions.

## Forward secrecy and post-compromise security {#fs-pcs}

Write $S_t$ for everything a device holds at time $t$: its keys, its counters and any message keys it has stored.

> [!DEFINITION] Forward secrecy
> A messaging protocol has forward secrecy if an attacker who learns the state $S_t$ cannot decrypt messages sent before time $t$, provided the keys of those messages were erased before $t$.

> [!DEFINITION] Post-compromise security
> A protocol has post-compromise security, also called self-healing or future secrecy, if after the attacker learns $S_t$ confidentiality and integrity return once enough honest messages, which the attacker does not interfere with, have been exchanged after $t$.

Forward secrecy protects the messages before the compromise, and post-compromise security protects the messages after it. They need different mechanisms. Forward secrecy needs one-way key updates and real deletion: if an old key still sits on the disk, the thief has it. Post-compromise security cannot come from deterministic updates at all, because an attacker who holds the state can run any deterministic update exactly as the owner does. It needs fresh randomness that the attacker does not see, which in practice means new Diffie-Hellman exchanges. Katriel Cohn-Gordon, Cas Cremers and Luke Garratt named the notion and studied it formally in 2016.

<Quiz id="q2" />

## Deniability {#deniability}

When Alice signs an email, she gives Bob a proof he can show anyone. Whoever holds her public key can check the signature, so the proof is **transferable**. For a private conversation this is often unwanted, and messengers aim for **deniability**: no third party can be convinced by cryptography of who wrote a message, because the receiver could have produced the whole transcript alone.

Authentication and deniability seem to pull against each other, but a MAC gives both. Alice and Bob share a key $k$. When Bob receives $(m, \mathrm{MAC}_k(m))$ and the tag verifies, he knows that Alice wrote $m$, since only the two of them hold $k$ and he did not write it. A judge shown the same pair learns nothing of the kind, because Bob could have computed the tag himself. Such authentication is **non-transferable**. In the short program below, Bob types a message of his own and tags it with the shared key, and his forged tag verifies exactly like Alice's real one.

<details><summary>Full program: a tag that Bob could have made</summary>

```python title="deniable.py"
# Deniability from a MAC: Bob can make a tag that looks exactly like Alice's.
# For learning only; real messengers use a vetted library.
import hashlib
import hmac

k = hashlib.sha256(b"key that only Alice and Bob hold").digest()


def tag(msg):
    return hmac.new(k, msg, "sha256").hexdigest()[:16]


real = b"Alice: the deal is off"          # sent by Alice
fake = b"Alice: the deal is on"           # typed by Bob, tagged with the same k
for msg, t in [(real, tag(real)), (fake, tag(fake))]:
    print(f"{msg.decode():24} tag {t}  verifies: {hmac.compare_digest(t, tag(msg))}")
```

```text id="deniable-out"
Alice: the deal is off   tag 5d84ac4f6725319b  verifies: True
Alice: the deal is on    tag e0bd22942d95de61  verifies: True
```

</details>

Nik Unger and his coauthors, in their 2015 survey of secure messaging, distinguish three levels.

- **Offline deniability**, the weakest: a judge given a transcript after the fact cannot tell a real one from one that the receiver forged.
- **Online deniability**: the same holds even against a participant who cooperates with the judge while the conversation happens, or against a man in the middle.
- **Participation deniability**: nobody can prove that a conversation took place at all.

Signal aims for offline deniability. Its messages carry HMAC tags. Signatures appear only on the prekeys that Bob publishes for the key agreement, where a transferable proof is acceptable, and never on message content. The X3DH specification states the limit plainly: a party who colludes with a third party during the protocol can give that party proof of the communication, and the specification treats this as intrinsic to the asynchronous setting. Online deniability is still an active research topic.

<Quiz id="q3" />

## The symmetric-key ratchet {#kdf-chain}

Trevor Perrin and Moxie Marlinspike designed the Double Ratchet in 2013, and it was first deployed as the Axolotl Ratchet. It took its present name in 2016, the year its specification was first published. The current text is revision 4, dated 4 November 2025 and edited by Perrin, Marlinspike and Schmidt, which also describes a Triple Ratchet with a post-quantum part. A ratchet is a mechanism that turns one way only, and the algorithm has two of them, each moving the key state forward in a way that cannot be undone.

The first ratchet is a **KDF chain**. A chain key $CK_i$ goes into a key derivation function, which returns two outputs, the key $MK_i$ for one message and the next chain key $CK_{i+1}$:

$$
(CK_{i+1},\ MK_i) = \mathrm{KDF}(CK_i).
$$

Right after this step the device erases $CK_i$, and it erases $MK_i$ as soon as the message is encrypted or decrypted. Signal computes the KDF with HMAC keyed by the chain key and a one-byte input that separates the two outputs:

$$
\begin{aligned}
MK_i &= \mathrm{HMAC}(CK_i,\ \mathtt{0x01}),\\
CK_{i+1} &= \mathrm{HMAC}(CK_i,\ \mathtt{0x02}).
\end{aligned}
$$

The specification allows SHA-256 or SHA-512 inside HMAC, and Signal's library uses SHA-256.

![Chain keys CK0, CK1, CK2 and CK3 in a row joined by arrows labelled with the input byte 0x02, and below CK0, CK1 and CK2 hang message keys MK0, MK1 and MK2 on arrows labelled with the input byte 0x01; all six of these are grey and dashed. CK3 is blue and labelled held now, and a dashed red box below it holds MK3 and later keys. Notes: grey dashed keys were erased after use; from CK3 a thief derives MK3, CK4 and later keys, but no step leads back to CK2, MK2 or anything older.](figures/kdf-chain.svg)

*Figure 3. A KDF chain after three messages. Only CK3 is still in memory.*

Suppose Alice sends three messages without a reply. Her chain runs $CK_0 \to CK_1 \to CK_2 \to CK_3$, the messages use $MK_0$, $MK_1$ and $MK_2$, and afterwards she holds only $CK_3$ (Figure 3). A thief who copies $CK_3$ can compute $MK_3$, $CK_4$ and every later key of this chain. To get $MK_2$ the thief would need $CK_2$, which means finding an HMAC key from an output, and HMAC is believed to make that infeasible. This one-way step is how the Double Ratchet provides forward secrecy. The program builds the chain from a chain key of 32 zero bytes and compares the first message key with a value computed independently.

```python title="kdf_chain.py"
# The symmetric-key ratchet: a KDF chain built from HMAC-SHA-256.
# A toy for learning; real messengers use a vetted library.
import hmac


def chain_step(ck):
    mk = hmac.new(ck, b"\x01", "sha256").digest()     # message key
    nxt = hmac.new(ck, b"\x02", "sha256").digest()    # next chain key
    return nxt, mk


ck = bytes(32)                                         # CK0 = 32 zero bytes
keys = []
for i in range(3):                                     # Alice sends 3 messages
    nxt, mk = chain_step(ck)
    print(f"CK{i} = {ck.hex()[:16]}...  ->  MK{i} = {mk.hex()[:16]}...")
    keys.append(mk)
    ck = nxt                                           # CK{i} is now erased
print(f"CK3 = {ck.hex()[:16]}...  (the only chain key left)")
assert keys[0].hex() == ("3d7afb663124ecbf2c953f863d4fc879"
                         "6eeb2d372b64aad58697ec5264649cdb")
assert len(set(keys)) == 3                             # every key differs
```

```text id="kdf-chain-out"
CK0 = 0000000000000000...  ->  MK0 = 3d7afb663124ecbf...
CK1 = 4ee7be0c7872360c...  ->  MK1 = e43cd1fae55cf944...
CK2 = 4d86454c5efcc9ba...  ->  MK2 = 7718295d45e4164b...
CK3 = 877299963d6463dd...  (the only chain key left)
```

The weakness is just as plain. The chain is deterministic, so a thief who holds $CK_3$ stays in step with Alice for as long as she keeps using this chain, and the symmetric ratchet alone never heals. Healing needs new secret randomness, and the second ratchet supplies it.

<Quiz id="q4" />

## The Diffie-Hellman ratchet {#dh-ratchet}

In the Diffie-Hellman ratchet each party keeps a current **ratchet key pair** and puts the public half in the header of every message it sends. Write $a_1$ for Alice's private ratchet key and $A_1 = g^{a_1}$ for its public key, similarly $b_1$ and $B_1$ for Bob, and $DH(a_1, B_1) = g^{a_1 b_1}$ for the shared value that either side can compute from its own private key and the other's public key. Each time the direction of the conversation flips, the party about to speak generates a fresh key pair, so a new Diffie-Hellman output enters the key state at every turn.

The outputs feed a third chain, the **root chain**, whose current key is the root key $RK$. One root step absorbs one Diffie-Hellman output and returns a new root key together with the first chain key of a new chain:

$$
\begin{aligned}
(RK',\ CK) = \mathrm{HKDF}(&\text{salt} = RK,\\
&\text{input} = DH).
\end{aligned}
$$

HKDF suits this job because its extract stage is built to turn a Diffie-Hellman output, which is not a uniformly random string, into a uniform key, while the old root key in the salt carries forward everything mixed in before. A chain started from the peer's new public key is a **receiving chain**, and a chain started from one's own fresh key pair is a **sending chain**.

Follow the steps in Figure 4. Alice has been sending with $a_1$, so her messages carry $A_1$. Bob replies with a fresh key $b_1$: he mixes $g^{a_1 b_1}$ into his root key to start his sending chain, and his reply carries $B_1$. Alice computes the same $g^{a_1 b_1}$ from $a_1$ and $B_1$, which gives her the matching receiving chain, and she reads the reply. Before her next message she generates $a_2$, mixes $g^{a_2 b_1}$ to start a new sending chain and deletes $a_1$. Bob mixes $g^{a_2 b_1}$ to read her message, then picks $b_2$ and mixes $g^{a_2 b_2}$. The root key thus absorbs $g^{a_1 b_1}$, $g^{a_2 b_1}$ and $g^{a_2 b_2}$ in that order.

![Two lifelines, Alice on the left and Bob on the right, with four horizontal arrows. Messages from Alice carry A1. Bob picks b1 and mixes DH(a1, b1); his reply carries B1. Alice mixes DH(a1, b1) and reads the reply, picks a2, mixes DH(a2, b1) and deletes a1; her next message carries A2. Bob mixes DH(a2, b1) and reads it, picks b2, mixes DH(a2, b2) and deletes b1; his reply carries B2. Notes: each mix is one HKDF step of the root chain; a thief holding a1 is locked out from DH(a2, b1) on.](figures/dh-timeline.svg)

*Figure 4. The Diffie-Hellman ratchet. Every turn brings a fresh private key.*

Now suppose a thief copied Alice's entire state while she still held $a_1$. The thief can read Bob's reply, because the thief knows $a_1$ and sees $B_1$ in the header. Alice's next message is out of reach. Its chain comes from $g^{a_2 b_1}$, and computing that needs $a_2$ or $b_1$, neither of which the thief has. The program plays this out with the toy Double Ratchet given in full in [the next section](#double-ratchet), and then repeats it with a broken variant in which Alice keeps $a_1$ instead of generating $a_2$.

```python title="heal.py"
# Post-compromise security in the toy ratchet: Eve copies Alice's state once.
# For learning only; real messengers use a vetted library.
import copy
from prims import x25519
from ratchet import kdf_ck, kdf_rk, pair

for fresh in (True, False):           # False: a broken variant that keeps a1
    alice, bob = pair(fresh=fresh)
    bob.decrypt(*alice.encrypt(b"Hello"))
    eve = copy.deepcopy(alice)         # Eve copies everything: a1, RK, chains
    a1 = eve.DHs[0]

    h, d = bob.encrypt(b"I'm good!")   # the header carries Bob's new key B1
    alice.decrypt(h, d)
    dh = x25519(a1, h[0])              # Eve can compute DH(a1, B1)
    eve.RK, ck = kdf_rk(eve.RK, dh)
    print("fresh a2" if fresh else "kept a1 ", "| Eve reads Bob's reply:",
          kdf_ck(ck)[1] == alice.last_mk)

    alice.encrypt(b"Great!")           # Alice's next message
    eve.RK, ck = kdf_rk(eve.RK, dh)    # Eve's best guess at the next step
    print("         | Eve reads Alice's next message:",
          kdf_ck(ck)[1] == alice.last_mk)
```

```text id="heal-out"
fresh a2 | Eve reads Bob's reply: True
         | Eve reads Alice's next message: False
kept a1  | Eve reads Bob's reply: True
         | Eve reads Alice's next message: True
```

With fresh keys the thief reads the one reply that was already on its way and is then locked out. With the reused key the thief keeps up. A Diffie-Hellman step whose key pair does not change adds nothing that the attacker cannot compute, so it is the freshness of the private key that heals the conversation. Healing also needs the other side to be clean: if the thief holds Bob's current private ratchet key as well, $g^{a_2 b_1}$ is within reach.

<Quiz id="q5" />

## The two ratchets together {#double-ratchet}

The full algorithm stacks the pieces. Each party holds a root key, a sending chain key, a receiving chain key, its own ratchet key pair, the peer's latest ratchet public key and a few counters. When a message arrives with a ratchet public key that the receiver has not seen, the receiver performs a **DH ratchet step**: one root step with the new public key, which starts a receiving chain, then a fresh key pair of its own and a second root step, which starts a sending chain. Every other message only advances a symmetric chain by one step. Figure 5 shows one root chain feeding all the chains of the conversation below.

![A vertical root chain RK0, RK1, RK2, RK3. Each step down takes a Diffie-Hellman output from the left, DH(a1, B0), then DH(b1, A1), then DH(a2, B1), and starts a chain to the right: Alice's first chain with MK0 and MK1, Bob's chain with MK0, and Alice's second chain with MK0. A note says that message numbers restart at 0 in every chain.](figures/root-chain.svg)

*Figure 5. The root chain feeds every sending and receiving chain.*

The conversation starts from a secret key $SK$ that Alice and Bob agreed when they first connected, which is the first root key $RK_0$, and from a ratchet public key $B_0$ that Bob published in advance. The next chapter shows where both come from. Alice picks $a_1$ and computes her first sending chain from $DH(a_1, B_0)$, so she can write before Bob has ever replied.

1. Alice sends "Hello" with header $(A_1, 0, 0)$: her ratchet public key, the length of her previous sending chain, and the number of this message in the current chain.
2. Alice sends "How are you?" with header $(A_1, 0, 1)$. Bob comes online, sees the new key $A_1$ and computes his receiving chain from $DH(b_0, A_1)$, which equals Alice's sending chain, so he can read both messages. In the same DH ratchet step he picks $b_1$ and starts his sending chain from $DH(b_1, A_1)$.
3. Bob sends "I'm good!" with header $(B_1, 0, 0)$. Alice sees the new key $B_1$, derives her receiving chain from $DH(a_1, B_1)$ and reads it. She then picks $a_2$, starts a sending chain from $DH(a_2, B_1)$ and deletes $a_1$.
4. Alice sends "Great!" with header $(A_2, 2, 0)$. The 2 says that her previous sending chain held two messages, so Bob knows how many keys to expect from the chain he is about to leave.

The program sends this conversation through the toy ratchet and prints each header and the first bytes of each message key.

```python title="walkthrough.py"
# Four messages through the toy Double Ratchet (the module ratchet.py).
# Keys come from fixed labels so the output repeats; real apps use a vetted library.
from ratchet import labelled, pair

alice, bob = pair(labelled("Alice"), labelled("Bob"))
names, count = {}, {"A": 1, "B": 0}


def name(key, who):                    # B0, A1, B1, A2, ... in order of use
    if key not in names:
        names[key] = who + str(count[who])
        count[who] += 1
    return names[key]


name(bob.DHs[1], "B"), name(alice.DHs[1], "A")
script = [(alice, bob, "Hello"), (alice, bob, "How are you?"),
          (bob, alice, "I'm good!"), (alice, bob, "Great!")]
for src, dst, text in script:
    header, data = src.encrypt(text.encode())
    plain = dst.decrypt(header, data).decode()
    dh, pn, n = header
    print(f"{src.name:5} {plain!r:15} header ({name(dh, src.name[0])}, pn={pn}, n={n})"
          f"  MK {src.last_mk.hex()[:8]}  {dst.name} agrees: {dst.last_mk == src.last_mk}")
print("Bob's next ratchet key:", name(bob.DHs[1], "B"))
```

```text id="walkthrough-out"
Alice 'Hello'         header (A1, pn=0, n=0)  MK ddc65ba2  Bob agrees: True
Alice 'How are you?'  header (A1, pn=0, n=1)  MK a89eb542  Bob agrees: True
Bob   "I'm good!"     header (B1, pn=0, n=0)  MK aebf84d4  Alice agrees: True
Alice 'Great!'        header (A2, pn=2, n=0)  MK ec6db4fe  Bob agrees: True
Bob's next ratchet key: B2
```

Every message has its own key, and both sides derive the same one. The root key has moved from $RK_0$ to $RK_3$, as in Figure 5, and Bob has already made $B_2$ for his next reply.

<details><summary>Full program: the toy Double Ratchet and its primitives</summary>

```python title="ratchet.py"
# A toy Double Ratchet after Section 3 of the Signal specification, for
# learning only (real apps use a vetted library). Keys are X25519, the root
# KDF is HKDF-SHA-256, chain steps are HMAC-SHA-256, and each message is
# AES-256-CBC with an HMAC-SHA-256 tag over the associated data and header.
import copy
import hashlib
import hmac
import os
from prims import x25519, public, hkdf, cbc_encrypt, cbc_decrypt

MAX_SKIP = 1000                          # most keys skipped in one chain


def kdf_rk(rk, dh_out):                  # root chain: salt RK, input DH
    out = hkdf(rk, dh_out, b"toy ratchet", 64)
    return out[:32], out[32:]            # new root key, new chain key


def kdf_ck(ck):                          # symmetric chain step
    return (hmac.new(ck, b"\x02", "sha256").digest(),    # next chain key
            hmac.new(ck, b"\x01", "sha256").digest())    # message key


def expand(mk):                          # 80 bytes: 32 + 32 + 16
    k = hkdf(bytes(32), mk, b"toy message keys", 80)
    return k[:32], k[32:64], k[64:]


def seal(mk, plaintext, ad):
    enc, auth, iv = expand(mk)
    ct = cbc_encrypt(enc, iv, plaintext)
    return ct + hmac.new(auth, ad + ct, "sha256").digest()


def unseal(mk, data, ad):
    enc, auth, iv = expand(mk)
    ct, tag = data[:-32], data[-32:]
    if not hmac.compare_digest(tag, hmac.new(auth, ad + ct, "sha256").digest()):
        raise ValueError("authentication failed")
    return cbc_decrypt(enc, iv, ct)


def encode(header):                      # header = (dh, pn, n)
    dh, pn, n = header
    return dh + pn.to_bytes(4, "big") + n.to_bytes(4, "big")


class Ratchet:
    def __init__(self, name, sk, ad, peer=None, own=None, rand=None, fresh=True):
        self.name, self.ad, self.fresh = name, ad, fresh
        self.rand = rand or (lambda: os.urandom(32))
        self.Ns = self.Nr = self.PN = 0
        self.CKr, self.skipped, self.last_mk = None, {}, None
        if peer:                         # Alice knows Bob's ratchet public key
            self.DHs, self.DHr = self.new_key(), peer
            self.RK, self.CKs = kdf_rk(sk, x25519(self.DHs[0], peer))
        else:                            # Bob starts with his own key pair
            self.DHs, self.DHr, self.RK, self.CKs = own, None, sk, None

    def new_key(self):
        priv = self.rand()
        return priv, public(priv)

    def encrypt(self, plaintext):
        self.CKs, mk = kdf_ck(self.CKs)
        header = (self.DHs[1], self.PN, self.Ns)
        self.Ns += 1
        self.last_mk = mk
        return header, seal(mk, plaintext, self.ad + encode(header))

    def decrypt(self, header, data):
        saved = copy.copy(self.__dict__)
        saved["skipped"] = dict(self.skipped)
        try:
            return self._decrypt(header, data)
        except ValueError:
            self.__dict__ = saved        # a failed message changes nothing
            raise

    def _decrypt(self, header, data):
        dh, pn, n = header
        if (dh, n) in self.skipped:
            self.last_mk = self.skipped.pop((dh, n))
            return unseal(self.last_mk, data, self.ad + encode(header))
        if dh != self.DHr:
            self.skip(pn)
            self.dh_ratchet(dh)
        self.skip(n)
        self.CKr, self.last_mk = kdf_ck(self.CKr)
        self.Nr += 1
        return unseal(self.last_mk, data, self.ad + encode(header))

    def skip(self, until):
        if self.Nr + MAX_SKIP < until:
            raise ValueError("too many skipped messages")
        while self.CKr is not None and self.Nr < until:
            self.CKr, mk = kdf_ck(self.CKr)
            self.skipped[(self.DHr, self.Nr)] = mk
            self.Nr += 1

    def dh_ratchet(self, dh):
        self.PN, self.Ns, self.Nr, self.DHr = self.Ns, 0, 0, dh
        self.RK, self.CKr = kdf_rk(self.RK, x25519(self.DHs[0], dh))
        if self.fresh:
            self.DHs = self.new_key()
        self.RK, self.CKs = kdf_rk(self.RK, x25519(self.DHs[0], dh))


def labelled(name):                      # repeatable keys for printed examples
    count = iter(range(1, 100))
    return lambda: hashlib.sha256(f"{name} key {next(count)}".encode()).digest()


def pair(rand_a=None, rand_b=None, fresh=True):
    sk = hashlib.sha256(b"secret agreed when the session began").digest()
    ad = b"Alice's identity key | Bob's identity key"
    b0 = (rand_b or (lambda: os.urandom(32)))()
    bob = Ratchet("Bob", sk, ad, own=(b0, public(b0)), rand=rand_b)
    alice = Ratchet("Alice", sk, ad, peer=public(b0), rand=rand_a, fresh=fresh)
    return alice, bob
```

```python title="prims.py"
# Toy primitives for the Double Ratchet chapter, written for learning from
# RFC 7748 (X25519), RFC 5869 (HKDF) and FIPS 197 (AES). Real systems use a
# vetted library. selftest() checks each one against the published vectors.
import hmac

P, A24 = 2**255 - 19, 121665


def x25519(k, u):                       # Montgomery ladder, RFC 7748 Section 5
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    k = int.from_bytes(k, "little")
    x1 = int.from_bytes(u, "little") & ((1 << 255) - 1)
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a, b * b, d * a, c * b
        e = aa - bb
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + A24 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def public(priv):
    return x25519(priv, (9).to_bytes(32, "little"))


def hkdf(salt, ikm, info, n):           # RFC 5869 with SHA-256
    prk = hmac.new(salt, ikm, "sha256").digest()
    out, t = b"", b""
    for i in range(1, -(-n // 32) + 1):
        t = hmac.new(prk, t + info + bytes([i]), "sha256").digest()
        out += t
    return out[:n]


def xtime(a):
    return ((a << 1) ^ 0x11B) if a & 0x80 else a << 1


def gmul(a, b):                         # multiplication in GF(2^8)
    r = 0
    while b:
        if b & 1:
            r ^= a
        a, b = xtime(a), b >> 1
    return r


def _sbox(x):
    inv = 1
    for _ in range(254):                # x^254 is the inverse of x (0 for 0)
        inv = gmul(inv, x)
    s = inv
    for i in range(1, 5):
        s ^= ((inv << i) | (inv >> (8 - i))) & 0xFF
    return s ^ 0x63


SBOX = [_sbox(x) for x in range(256)]
INV = [SBOX.index(y) for y in range(256)]


def expand(key):                        # AES-256 key schedule: 15 round keys
    w = [list(key[i:i + 4]) for i in range(0, 32, 4)]
    rcon = 1
    for i in range(8, 60):
        t = list(w[i - 1])
        if i % 8 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = xtime(rcon)
        elif i % 8 == 4:
            t = [SBOX[b] for b in t]
        w.append([a ^ b for a, b in zip(w[i - 8], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(15)]


def mix(s, m):                          # MixColumns with circulant row m
    return [gmul(s[4 * c], m[-r % 4]) ^ gmul(s[4 * c + 1], m[(1 - r) % 4])
            ^ gmul(s[4 * c + 2], m[(2 - r) % 4]) ^ gmul(s[4 * c + 3], m[(3 - r) % 4])
            for c in range(4) for r in range(4)]


def enc_block(rk, b):
    s = [x ^ k for x, k in zip(b, rk[0])]
    for r in range(1, 15):
        s = [SBOX[x] for x in s]
        s = [s[i % 4 + 4 * ((i // 4 + i % 4) % 4)] for i in range(16)]
        if r < 14:
            s = mix(s, (2, 3, 1, 1))
        s = [x ^ k for x, k in zip(s, rk[r])]
    return bytes(s)


def dec_block(rk, b):
    s = [x ^ k for x, k in zip(b, rk[14])]
    for r in range(13, -1, -1):
        s = [s[i % 4 + 4 * ((i // 4 - i % 4) % 4)] for i in range(16)]
        s = [INV[x] for x in s]
        s = [x ^ k for x, k in zip(s, rk[r])]
        if r > 0:
            s = mix(s, (14, 11, 13, 9))
    return bytes(s)


def cbc_encrypt(key, iv, pt):           # AES-256-CBC with PKCS#7 padding
    rk, n = expand(key), 16 - len(pt) % 16
    pt, out, prev = pt + bytes([n]) * n, b"", iv
    for i in range(0, len(pt), 16):
        prev = enc_block(rk, bytes(a ^ b for a, b in zip(pt[i:i + 16], prev)))
        out += prev
    return out


def cbc_decrypt(key, iv, ct):
    rk, out, prev = expand(key), b"", iv
    for i in range(0, len(ct), 16):
        out += bytes(a ^ b for a, b in zip(dec_block(rk, ct[i:i + 16]), prev))
        prev = ct[i:i + 16]
    n = out[-1]
    if not 1 <= n <= 16 or out[-n:] != bytes([n]) * n:
        raise ValueError("bad padding")
    return out[:-n]


def selftest():
    h = bytes.fromhex
    a = h("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    b = h("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    assert public(a) == h("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a")
    assert x25519(a, public(b)) == x25519(b, public(a)) == \
        h("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")   # RFC 7748, 6.1
    okm = hkdf(bytes(range(13)), b"\x0b" * 22, bytes(range(0xF0, 0xFA)), 42)
    assert okm == h("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db0"
                    "2d56ecc4c5bf34007208d5b887185865")                            # RFC 5869, A.1
    rk = expand(bytes(range(32)))
    pt = h("00112233445566778899aabbccddeeff")
    assert enc_block(rk, pt) == h("8ea2b7ca516745bfeafc49904b496089")             # FIPS 197, C.3
    assert dec_block(rk, enc_block(rk, pt)) == pt
    key = h("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4")
    ct = cbc_encrypt(key, bytes(range(16)), h("6bc1bee22e409f96e93d7e117393172a"))
    assert ct[:16] == h("f58c4c04d6e5f1ba779eabfb5f7bfbd6")                       # SP 800-38A, F.2.5
    return "RFC 7748, RFC 5869, FIPS 197 and SP 800-38A vectors pass"


selftest()
```

</details>

The toy follows the pseudocode of the specification closely. It uses X25519 for the ratchet keys, HKDF with SHA-256 for the root chain, the HMAC chain step from [the symmetric ratchet](#kdf-chain), and AES-256-CBC with an HMAC-SHA-256 tag for each message. Its primitives check themselves against published test vectors from RFC 7748, RFC 5869, FIPS 197 and NIST SP 800-38A when the module loads. Like every program in this chapter it is written for learning, and real applications use a vetted library such as libsignal.

## What the ratchet guarantees {#security}

The three effects seen so far can be collected in one informal statement.

> [!THEOREM] Security of the Double Ratchet (informal)
> Suppose the Diffie-Hellman problem is hard in the group used and the KDFs behave as random functions. Then:
>
> - (forward secrecy) the state of a party at time $t$ reveals no message key that was used and erased before $t$;
> - (post-compromise security) after one party is compromised at time $t$, security returns once both parties have completed a DH ratchet step with fresh keys that the attacker did not see;
> - every message is encrypted under its own key.

Precise versions of these statements have been proved. Katriel Cohn-Gordon, Cas Cremers, Benjamin Dowling, Luke Garratt and Douglas Stebila analysed the Signal protocol as a multi-stage key exchange in 2017, and Joël Alwen, Sandro Coretti and Yevgeniy Dodis gave security definitions and proofs for the Double Ratchet itself in 2019. Their assumptions differ in detail from the informal ones above.

> [!DEEPER] Going deeper
> **A proof sketch.** Forward secrecy: every chain key comes from the previous one as $CK_{i+1} = \mathrm{HMAC}(CK_i, \mathtt{0x02})$. If HMAC is modelled as a random oracle, an output tells the attacker nothing about the input beyond what guessing and querying can find, so the current chain key does not lead back to erased ones, and the root chain is one-way for the same reason. Post-compromise security: let the attacker hold everything Alice holds at time $t$. Alice's next ratchet step uses a fresh $a_{\text{new}}$ chosen after $t$, and Bob's current public key $B = g^b$. The new root key is $\mathrm{KDF}(RK, g^{a_{\text{new}} b})$. If the attacker knows neither $a_{\text{new}}$ nor $b$, computing $g^{a_{\text{new}} b}$ from the two public keys is the computational Diffie-Hellman problem, and in the random-oracle model the new root key looks random; every later key descends from it. Distinct keys: each message key comes from its own chain key, and different chains descend from different root steps. A careful proof in the random-oracle model must let the attacker test candidate Diffie-Hellman values through the oracle, so it rests on the gap Diffie-Hellman assumption, and Cohn-Gordon and coauthors use a PRF-ODH assumption about the KDF instead. The informal statement also leaves aside an active attacker who uses the stolen state to send forged messages before the honest party speaks again, and precise security definitions have to say what is guaranteed in that case.

## Messages that arrive out of order {#out-of-order}

Messages can arrive in a different order from the one in which they were sent, or not at all. Suppose Bob has read message 0 of Alice's chain, and message 2 arrives before message 1. If Bob simply stepped his receiving chain forward to the key of message 2 and erased everything he passed, the key of message 1 would be gone, and that message could never be read.

The Double Ratchet keeps a **skipped-key store** instead, a table that maps a pair (ratchet public key, message number) to a message key. In the example, Bob's receiving chain stands at $CK_1$. He steps to $CK_2$ and then to $CK_3$, which gives him $MK_1$ and $MK_2$. He decrypts message 2 with $MK_2$ and stores $MK_1$ under $(A_1, 1)$. When message 1 arrives, he finds its key in the store, decrypts and deletes the entry. The header field $pn$ does the same job across a change of chain: when a new ratchet key arrives, the receiver first stores the keys of the messages of the old chain, up to number $pn$, that it has not yet seen.

```python title="out_of_order.py"
# Out-of-order delivery in the toy ratchet: Bob gets message 2 before message 1.
# For learning only; real messengers use a vetted library.
from ratchet import pair

alice, bob = pair()
sent = [alice.encrypt(t.encode()) for t in ("zero", "one", "two")]
for i in (0, 2, 1):
    text = bob.decrypt(*sent[i]).decode()
    print(f"got n={i} {text!r:6}  skipped keys held for n = {sorted(n for _, n in bob.skipped)}")

for label, (h, d) in [("replay of n=1", sent[1]),
                      ("header claiming n=5000", ((sent[2][0][:2] + (5000,)), sent[2][1]))]:
    try:
        bob.decrypt(h, d)
    except ValueError as err:
        print(f"{label}: refused ({err}); store holds {len(bob.skipped)} keys")
```

```text id="out-of-order-out"
got n=0 'zero'  skipped keys held for n = []
got n=2 'two'   skipped keys held for n = [1]
got n=1 'one'   skipped keys held for n = []
replay of n=1: refused (authentication failed); store holds 0 keys
header claiming n=5000: refused (too many skipped messages); store holds 0 keys
```

The last two lines show two protections. A replayed message finds no key, because its key was deleted after use, and the receiver's state stays unchanged. A header that claims message number 5000 is refused before any key is derived. Without that check a single forged header could make the receiver compute and store billions of keys, a cheap denial-of-service attack. The specification therefore has a constant MAX_SKIP, the largest number of keys one chain may skip, and leaves its value to the application; the toy uses 1000. Signal's library refuses a forward jump of more than 25000 messages and keeps at most 2000 skipped keys per chain. Stored keys also weaken forward secrecy, since a thief who copies the store can read the late messages, so the specification recommends deleting skipped keys after a time limit or after a number of further messages.

<Quiz id="q6" />

## Headers and the message cipher {#headers}

Every message carries a header $(dh, pn, n)$: the sender's current ratchet public key, the number of messages in the sender's previous sending chain, and the number of this message in the current chain. By default the header travels in the clear but authenticated. The message is encrypted under the associated data $AD \,\|\, \text{header}$, where $AD$ is a value fixed when the conversation starts (in Signal it holds both parties' identity keys from the key agreement). Binding the header to the ciphertext stops an attacker from moving a ciphertext under a different header or changing its counters.

The message key is not used directly. HKDF expands $MK_i$, with a salt of zero bytes and an info string chosen by the application, into 80 bytes, which split into a 32-byte encryption key, a 32-byte authentication key and a 16-byte IV:

$$
(k_{\text{enc}},\ k_{\text{auth}},\ iv) = \mathrm{HKDF}(MK_i).
$$

The specification recommends AES-256 in CBC mode with PKCS#7 padding under $k_{\text{enc}}$, followed by HMAC-SHA-256 under $k_{\text{auth}}$ over the associated data and the ciphertext, which is encrypt-then-MAC. It also allows an authenticated encryption scheme based on SIV. Signal's library uses AES-256-CBC with HMAC-SHA-256 for one-to-one messages, truncates the tag to 8 bytes, and uses the info string `WhisperMessageKeys`. Each message key encrypts exactly one message, so the derived IV is never reused, and the encryption and authentication keys are independent outputs. Using $MK_i$ itself as the key of an AEAD with a counter nonce would lose this key separation and create a risk of repeating a nonce. The program in the box shows the 80-byte split and what happens when one counter in a header is changed.

<details><summary>Full program: an altered header is refused</summary>

```python title="tamper.py"
# The header is authenticated: change one counter and the message is refused.
# For learning only; real messengers use a vetted library.
from ratchet import expand, pair

alice, bob = pair()
header, data = alice.encrypt(b"meet at noon")
enc, auth, iv = expand(alice.last_mk)
print("HKDF output split:", len(enc), "+", len(auth), "+", len(iv), "=",
      len(enc + auth + iv), "bytes")
print("ciphertext", len(data) - 32, "bytes + tag 32 bytes")
dh, pn, n = header
try:
    bob.decrypt((dh, pn, n + 1), data)
except ValueError as err:
    print("header with n changed to", n + 1, "->", err)
print("original header ->", bob.decrypt(header, data).decode())
```

```text id="tamper-out"
HKDF output split: 32 + 32 + 16 = 80 bytes
ciphertext 16 bytes + tag 32 bytes
header with n changed to 1 -> authentication failed
original header -> meet at noon
```

</details>

A header in the clear still says something. Anyone on the path sees each party's ratchet public key and the counters, and so learns when the direction changed and how many messages each chain held, which helps traffic analysis. The specification therefore defines an optional **header encryption** variant. Headers are encrypted under a header key, and at each DH ratchet step the root KDF produces the next header key as an extra output, so a current header key does not open the headers of earlier chains.

<Quiz id="q7" />

## Deleting keys on a real device {#erasure}

Forward secrecy is only as good as the deletion behind it. Programs already struggle to [erase secrets from memory](/man-in-the-middle-kems-and-forward-secrecy#erasure), and a phone adds more places where an old key can survive. Flash storage uses wear levelling, so overwriting a file usually writes fresh blocks and leaves the old ones intact until the controller reuses them. The operating system may copy memory to swap space, write core dumps, or keep pages of memory-mapped files. A cloud backup may hold a copy of the message database, keys included, long after the phone has deleted them. The Double Ratchet specification lists secure deletion among its security considerations and leaves it to the application. A common mitigation is to keep the local database encrypted under a key that lives in the platform's protected key storage, such as the Android Keystore or the Secure Enclave on Apple devices. Destroying or replacing that one small key then makes every old copy of the database unreadable.

## A last exercise {#exercise}

Return to the four-message conversation. This time the thief copies Bob's entire state just after Bob has read "How are you?" and before he sends "I'm good!", and from then on records all traffic. Bob's phone is not compromised again. Which of the four messages can the thief read, and from which message on is the thief locked out?

> [!SOLUTION] Show solution
> 1. At the moment of theft Bob holds the root key, $b_1$, his new sending chain from $DH(b_1, A_1)$ and his receiving chain, already past both of Alice's messages. The keys of "Hello" and "How are you?" were erased, so forward secrecy protects messages 1 and 2.
> 2. "I'm good!" uses the first key of Bob's sending chain, which the thief holds, so the thief reads message 3.
> 3. "Great!" comes from the root step with $DH(a_2, B_1) = DH(b_1, A_2)$. The thief holds the root key and $b_1$ and sees $A_2$ in the header, so the thief reads message 4 as well.
> 4. Bob's next reply uses a fresh $b_2$ and the root step with $DH(b_2, A_2)$. The thief knows neither $b_2$ nor $a_2$, so from that reply on the conversation is secure again, one full round trip after the theft.
