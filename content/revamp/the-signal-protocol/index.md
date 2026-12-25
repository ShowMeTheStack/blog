---
title: "The Signal Protocol: X3DH, Prekeys and End-to-End Encryption in Practice"
slug: "the-signal-protocol"
date: "2026-12-24"
updated: "2026-12-24"
description: "How Signal starts an encrypted conversation with someone whose phone is off: the X3DH key agreement value by value, prekeys and what a dishonest server can do, the hand-over to the Double Ratchet, and what deployed messengers add for many devices, group chats and safety numbers."
tags: [cryptography, signal-protocol, x3dh, prekeys, double-ratchet, end-to-end-encryption, sender-keys, safety-numbers, key-transparency, multi-device]
series: "cryptography"
series_order: 52
teaches: [crypto-signal-protocol, crypto-x3dh-prekey-bundle, crypto-x3dh-dh-roles, crypto-x3dh-three-dh-fallback, crypto-one-time-prekey-handout, crypto-prekey-substitution, crypto-x3dh-ratchet-handoff, crypto-signal-primitives, crypto-xeddsa, crypto-signal-formal-analysis, crypto-e2ee-deployments, crypto-multi-device-fanout, crypto-sender-keys, crypto-group-rekeying, crypto-safety-numbers]
mentions: [crypto-x3dh, crypto-double-ratchet, crypto-forward-secrecy, crypto-post-compromise-security, crypto-x25519-key-exchange, crypto-ed25519, crypto-hkdf, cbc-mode, crypto-tofu, crypto-key-transparency, crypto-hybrid-key-exchange]
prerequisites: [secure-messaging-and-the-double-ratchet, diffie-hellman-and-ecdh, eddsa-and-ed25519, macs-and-hmac, certificate-transparency-and-lets-encrypt]
merged_from: []
---

Alice wants to send Bob his first message, and Bob's phone is switched off. A TLS-style handshake is impossible, because Bob cannot answer, yet Alice wants her very first message to be encrypted under a key that only Bob can compute, and she wants that key to stay safe even if Bob's phone is stolen later. The Signal Protocol does this in two parts. **X3DH**, the Extended Triple Diffie-Hellman key agreement, gives Alice and Bob a shared secret while Bob is offline. The **Double Ratchet** from [the previous chapter](/secure-messaging-and-the-double-ratchet) then keeps replacing the keys as the conversation goes on.

This chapter takes X3DH apart one Diffie-Hellman value at a time, follows its secret into the ratchet, and builds a small working model in Python. It then turns to what real messengers have to add: several devices per person, group chats, and the safety numbers that let two people catch a dishonest server.

**Prerequisites:** [X25519](/diffie-hellman-and-ecdh#x25519) and [Diffie-Hellman with one side offline](/diffie-hellman-and-ecdh#offline), [Ed25519](/eddsa-and-ed25519#ed25519), [HKDF](/macs-and-hmac#hkdf), [forward secrecy and ratchets](/man-in-the-middle-kems-and-forward-secrecy#ratchet), and [trust on first use](/certificate-transparency-and-lets-encrypt#tofu).

## Keys Bob publishes in advance {#prekeys}

Diffie-Hellman needs a contribution from each side. If Bob cannot contribute at the moment Alice writes, he has to contribute beforehand. So when Bob installs the app, it creates several key pairs and uploads their public halves to the server. These public keys are called **prekeys**, because they exist before any conversation that uses them.

We write a key pair as a private key $x$ and its public key $g^x$, as in the [Diffie-Hellman chapter](/diffie-hellman-and-ecdh#protocol). On Curve25519 the "power" is a scalar multiplication of a point, and $\mathrm{DH}(x, g^y)$ is the X25519 function, but the algebra reads the same either way.

> [!DEFINITION] The keys of X3DH
> - **Identity key** $(IK, g^{IK})$: a long-term key pair made when the account is set up. It names the account in every conversation.
> - **Signed prekey** $(SPK_B, g^{SPK_B})$: a medium-term key pair. Bob signs its public key with his identity key, $\sigma = \mathrm{Sign}(IK_B, \mathrm{Encode}(g^{SPK_B}))$, and replaces it from time to time.
> - **One-time prekeys** $(OPK_B^{(j)}, g^{OPK_B^{(j)}})$: a batch of key pairs, each numbered, each to be used for at most one new conversation.
> - **Ephemeral key** $(EK_A, g^{EK_A})$: a key pair Alice makes for this one key agreement and then deletes.
>
> $\mathrm{Encode}$ turns a public key into bytes: one byte that names the curve, followed by the key itself.

Alice also has an identity key, $IK_A$, from her own installation. Bob's **prekey bundle** is what the server gives to anyone who wants to start talking to him: his identity public key $g^{IK_B}$, his signed prekey $g^{SPK_B}$ with its signature $\sigma$, and one of his one-time prekeys while any are left.

The three kinds live for very different lengths of time. The identity key lasts as long as the account. The specification asks Bob to replace his signed prekey at some regular interval, giving once a week or once a month as examples, and to keep the old private key only briefly for messages still in flight. A one-time prekey lives from upload until the first message that uses it. In the running example Bob uploads one-time prekeys numbered 7, 8 and 9.

## The X3DH computation {#x3dh}

Alice holds Bob's bundle, her identity key and nothing else. In five steps she turns them into a key.

1. She checks the signature $\sigma$ on Bob's signed prekey with his identity public key. If it fails, she stops.
2. She generates an ephemeral key pair $(EK_A, g^{EK_A})$.
3. She computes four Diffie-Hellman values, each pairing one of her private keys with one of Bob's public keys:

$$
\begin{aligned}
DH_1 &= \mathrm{DH}(IK_A,\ SPK_B)\\
DH_2 &= \mathrm{DH}(EK_A,\ IK_B)\\
DH_3 &= \mathrm{DH}(EK_A,\ SPK_B)\\
DH_4 &= \mathrm{DH}(EK_A,\ OPK_B)
\end{aligned}
$$

4. She derives the shared secret

$$
SK = \mathrm{KDF}(DH_1 \,\|\, DH_2 \,\|\, DH_3 \,\|\, DH_4).
$$

5. She deletes her ephemeral private key and the four values, and sends Bob an **initial message**: her identity public key $g^{IK_A}$, her ephemeral public key $g^{EK_A}$, the numbers of the prekeys she used, and a first ciphertext encrypted under a key from $SK$.

The KDF is HKDF with SHA-256. Its input is a prefix $F$ of 32 bytes of value 0xFF followed by the concatenated values. The salt is 32 zero bytes, the info string names the application, and the output is 32 bytes. The prefix keeps these inputs distinct from anything XEdDSA hashes, because the same Curve25519 keys are also used for signatures (more on XEdDSA [below](#primitives)).

The ciphertext is authenticated with **associated data**

$$
AD = \mathrm{Encode}(IK_A) \,\|\, \mathrm{Encode}(IK_B),
$$

so it is tied to the two identities. Applications may append more, such as account names.

**Bob's side.** When Bob's phone next connects, the server delivers the initial message. Bob reads the prekey numbers, loads the matching private keys, and computes the same four values from his side: $\mathrm{DH}(SPK_B, IK_A)$, $\mathrm{DH}(IK_B, EK_A)$, $\mathrm{DH}(SPK_B, EK_A)$ and $\mathrm{DH}(OPK_B, EK_A)$. Diffie-Hellman gives the same result whichever side holds the private key, so he obtains the same $SK$. He decrypts, and then deletes the private one-time prekey for good. If decryption fails, he discards $SK$ and the message.

![Three lanes, Alice on the left, the server in the middle and Bob on the right, time running down. Step 1: Bob uploads his bundle, which the server stores as IK, SPK, sigma and one-time prekeys 7, 8 and 9, then Bob goes offline. Step 2: Alice fetches the bundle. Step 3: the server returns it with prekey 7 and removes 7. Alice checks sigma, makes EK, computes DH1 to DH4 and derives SK. Step 4: she sends IK, EK, prekey id 7 and the ciphertext c, which the server stores. Bob comes online, and in step 5 the server delivers the message; Bob recomputes SK, deletes prekey 7 and decrypts c.](figures/x3dh-flow.svg)

*Figure 1. X3DH. Alice finishes the key agreement and sends her first message before Bob has done anything.*

The whole agreement travels in one message. Alice never waits for Bob, and Bob never needs to be online at the same time as Alice, which suits phones that spend hours without coverage or asleep in a pocket.

The program below runs X3DH with the chapter's toy modules, whose full source is at the end of the [hand-over section](#handoff). They are written for learning; a real application should use a vetted library such as libsignal.

```python title="x3dh_demo.py"
# X3DH between Alice and Bob with the chapter's toy modules. For learning
# only: real apps use a vetted library such as libsignal.
import toycrypto
from toysignal import KeyPair, publish, verify_bundle, Server, x3dh_alice, x3dh_bob

print("toy primitives match the test vectors:", toycrypto.selftest())
bob_ik, bob_spk = KeyPair("bob identity"), KeyPair("bob signed prekey")
bob_opks = {n: KeyPair(f"bob one-time {n}") for n in (7, 8, 9)}
server = Server()
server.upload("bob", publish(bob_ik, bob_spk, bob_opks))   # Bob goes offline

bundle = server.fetch("bob")                    # Alice asks for Bob's keys
print("prekey signature valid:", verify_bundle(bundle))
alice_ik, alice_ek = KeyPair("alice identity"), KeyPair("alice ephemeral")
sk_a, ad, first = x3dh_alice(alice_ik, alice_ek, bundle)
print("DH values:", first["n_dh"], "  one-time prekey used:", first["opk_id"])
print("one-time prekeys left on the server:", server.count("bob"))

sk_b = x3dh_bob(bob_ik, bob_spk, bob_opks, first)  # later, Bob comes online
print("SK at Alice:", sk_a.hex()[:16], "...")
print("SK at Bob:  ", sk_b.hex()[:16], "...")
print("same key:", sk_a == sk_b, "  AD length:", len(ad), "bytes")
print("Bob still holds one-time prekey 7:", 7 in bob_opks)
```

```text id="x3dh-out"
toy primitives match the test vectors: True
prekey signature valid: True
DH values: 4   one-time prekey used: 7
one-time prekeys left on the server: 2
SK at Alice: 18a03c174be7de5c ...
SK at Bob:   18a03c174be7de5c ...
same key: True   AD length: 66 bytes
Bob still holds one-time prekey 7: False
```

The first line confirms the toy X25519, XEdDSA, HKDF and AES against published test vectors. Both sides reach the same $SK$. The associated data is 66 bytes, two encoded keys of 33 bytes each. The server has handed out prekey 7 and kept 8 and 9, and Bob's private key for 7 is gone once he has used it.

<Quiz id="q1" />

## What each Diffie-Hellman value contributes {#dh-roles}

Each of the four values pairs keys with different lifetimes, and each one blocks a different attacker.

| Value | Alice's key | Bob's key | What it gives |
|---|---|---|---|
| $DH_1$ | identity (long-term) | signed prekey (medium) | authenticates Alice |
| $DH_2$ | ephemeral | identity (long-term) | authenticates Bob |
| $DH_3$ | ephemeral | signed prekey (medium) | forward secrecy |
| $DH_4$ | ephemeral | one-time prekey | forward secrecy if $SPK_B$ is stolen later |

**Authentication.** Someone who pretends to be Alice but lacks her private identity key cannot compute $DH_1$, so cannot compute $SK$, so cannot produce a first message that Bob decrypts. Someone who pretends to be Bob, having swapped in his own prekeys but lacking Bob's private identity key, cannot compute $DH_2$. Together they give **mutual authentication**, in the implicit form: nobody proves anything during the agreement, but only the two right parties can ever use the key.

**Forward secrecy.** $DH_3$ and $DH_4$ involve Alice's ephemeral key, which she deletes at once. After Bob also deletes his one-time prekey and, later, his old signed prekey, nobody can recompute these values, even with both identity keys. On its own, $DH_3$ would give forward secrecy without saying anything about who Alice is; it needs $DH_1$ and $DH_2$ beside it.

**Deniability.** Nothing Alice sends is signed. Bob could produce an equally valid-looking initial message by himself, choosing an ephemeral key and using his own private keys with Alice's public identity key. A transcript therefore cannot convince a judge that Alice wrote it, which keeps the offline deniability that the previous chapter asked for. The signature $\sigma$ does not undermine this, because it binds Bob's prekey to his identity and covers no message.

A frequent mistake when implementing X3DH is to swap the roles in $DH_1$ and $DH_2$. Alice's identity key meets Bob's signed prekey, and Bob's identity key meets Alice's ephemeral key; using $\mathrm{DH}(IK_A, IK_B)$ instead would give a value that is the same in every conversation between them.

<Quiz id="q2" />

## Running out of one-time prekeys {#exhaustion}

Bob uploads a batch of one-time prekeys, and a popular account can use them up while its phone is offline. The server then returns a bundle without one. Alice computes only $DH_1$, $DH_2$ and $DH_3$ and derives $SK = \mathrm{KDF}(DH_1 \,\|\, DH_2 \,\|\, DH_3)$, and her initial message names no one-time prekey. The conversation still starts; only its first message is less protected.

Suppose an attacker records Alice's initial message and, weeks later, steals Bob's phone before the signed prekey has been rotated. The thief now has the private halves of $IK_B$ and $SPK_B$, and the message carries $g^{IK_A}$ and $g^{EK_A}$ in the clear. That is enough to compute $DH_1$, $DH_2$ and $DH_3$. The program below plays the thief against both kinds of first message.

```python title="stolen_keys.py"
# A thief records Alice's first message, then later steals the private
# halves of Bob's identity key and signed prekey. Can they rebuild SK?
# (Toy for learning; real apps use a vetted library.)
from toysignal import KeyPair, publish, x3dh_alice, x3dh_bob, dh, kdf_x3dh

bob_ik, bob_spk = KeyPair("bob identity"), KeyPair("bob signed prekey")
alice_ik = KeyPair("alice identity")


def thief(m):                         # has IK_B and SPK_B, not the erased OPK
    dh1 = dh(bob_spk, m["ik"])        # DH1 = DH(IK_A, SPK_B), Bob's side
    dh2 = dh(bob_ik, m["ek"])         # DH2 = DH(EK_A, IK_B)
    dh3 = dh(bob_spk, m["ek"])        # DH3 = DH(EK_A, SPK_B)
    return kdf_x3dh(dh1 + dh2 + dh3)


for opks in ({7: KeyPair("bob one-time 7")}, {}):
    bundle = publish(bob_ik, bob_spk, opks)
    ek = KeyPair(f"alice ephemeral {len(opks)}")
    sk, ad, first = x3dh_alice(alice_ik, ek, bundle)
    assert x3dh_bob(bob_ik, bob_spk, opks, first) == sk   # Bob deletes OPK 7
    case = "with a one-time prekey:" if first["opk_id"] else "without one:          "
    print(case, first["n_dh"], "DH values, thief rebuilds SK:", thief(first) == sk)
```

```text id="stolen-out"
with a one-time prekey: 4 DH values, thief rebuilds SK: False
without one:           3 DH values, thief rebuilds SK: True
```

With a one-time prekey, the deleted $OPK_B$ is the one secret the thief lacks, and $SK$ stays out of reach. Without it, the first message falls. A missing one-time prekey also lets an attacker replay Alice's initial message to Bob, since nothing in it is used up. The damage is limited to the start of the conversation: as soon as Bob replies with a fresh ratchet key, the Double Ratchet brings in new Diffie-Hellman values and later messages regain full forward secrecy. Bob's app should also upload new one-time prekeys as soon as it reconnects.

The specification does not explain the name. Its three-value core is the triple Diffie-Hellman handshake that Signal's predecessor TextSecure described in 2013, and X3DH extends that handshake with the signed and one-time prekeys.

**One prekey, one sender.** No two people may ever receive the same one-time prekey, so the server deletes each one from its store before it answers the request that claimed it. If Carol and Alice both received prekey 7, Bob would face a bad choice: keep the private key after Alice's message so he can also read Carol's, which throws away the forward secrecy of $DH_4$, or delete it and fail to decrypt the second message. Two requests can arrive at the same moment, so the removal has to be atomic, for example a single database transaction. This is why Bob uploads a supply of prekeys and tops it up when it runs low.

<Quiz id="q3" />

## What a dishonest server can do {#server}

Signal's server never sees plaintext, but it distributes every key, so it is worth asking what it could do if it turned hostile.

**Swap the signed prekey.** If the server replaces $g^{SPK_B}$ with a key of its own, the signature $\sigma$ no longer matches and Alice aborts at step 1. The signature stops prekey forgery.

**Swap the identity key as well.** If the server replaces $g^{IK_B}$ too and signs its own prekey with its own identity key, every check passes. Alice runs X3DH with the server, the server runs a second X3DH with Bob, and it relays and reads everything, a classic man in the middle. No check inside X3DH can catch this, because Alice has no independent knowledge of Bob's real identity key. The specification says that the parties must compare their identity public keys over an authenticated channel; the protocol can make the substitution detectable, but it cannot prevent it without some outside source of trust. The [safety numbers](#safety-numbers) at the end of the chapter are that outside check.

**Withhold one-time prekeys.** A server can pretend Bob has run out and force the weaker three-value agreement. An attacker who is not the server can drain the supply by requesting bundles over and over, and the specification suggests that servers limit how quickly bundles can be fetched.

<details><summary>Full program: a dishonest server at work</summary>

```python title="malicious_server.py"
# Two ways a dishonest server can tamper with Bob's bundle (toy, for
# learning; real apps use a vetted library).
from toysignal import KeyPair, publish, x3dh_alice

alice_ik, alice_ek = KeyPair("alice identity"), KeyPair("alice ephemeral")
bob_ik, bob_spk = KeyPair("bob identity"), KeyPair("bob signed prekey")
evil_ik, evil_spk = KeyPair("server identity"), KeyPair("server prekey")

# 1. Swap only the signed prekey: the signature no longer matches.
forged = dict(publish(bob_ik, bob_spk, {}), spk=evil_spk.pub)
try:
    x3dh_alice(alice_ik, alice_ek, forged)
except ValueError as err:
    print("prekey swapped:", err)

# 2. Swap the identity key too, and sign with the server's own key.
fake = publish(evil_ik, evil_spk, {})
sk, ad, first = x3dh_alice(alice_ik, alice_ek, fake)
print("identity key swapped: Alice accepts, SK", sk.hex()[:8], "...")
print("Alice's copy of Bob's identity key is genuine:", fake["ik"] == bob_ik.pub)
```

```text id="server-out"
prekey swapped: bad prekey signature: abort
identity key swapped: Alice accepts, SK 061ad6b9 ...
Alice's copy of Bob's identity key is genuine: False
```

</details>

<Quiz id="q4" />

## From X3DH to the Double Ratchet {#handoff}

X3DH produces one secret; the Double Ratchet, recapped briefly here, turns it into a stream of message keys. A root key and a Diffie-Hellman ratchet key on each side feed a root KDF every time the direction of the conversation changes, and symmetric chains derive one message key per message. The hand-over has two phases.

**Phase 1, the first message.** $SK$ becomes the first root key $RK_0$, and $AD$ is used with every message. Bob's signed prekey doubles as his first ratchet public key. Alice generates her first ratchet key pair $(a_1, g^{a_1})$ and computes

$$
\begin{aligned}
(RK_1,\ CK_{s}) = \mathrm{KDF_{RK}}\big(&SK,\\
&\mathrm{DH}(a_1,\ SPK_B)\big),
\end{aligned}
$$

which gives her a sending chain. Its first message key $MK_{s,0}$ encrypts her greeting, and the message header carries $g^{a_1}$.

**Phase 2, the first reply.** When Bob answers, he generates a fresh ratchet pair $(b_1, g^{b_1})$ and performs a Diffie-Hellman ratchet step with $\mathrm{KDF_{RK}}(RK_1, \mathrm{DH}(b_1, g^{a_1}))$. From now on every change of direction mixes in a new Diffie-Hellman value, which is where the conversation's [post-compromise security](/man-in-the-middle-kems-and-forward-secrecy#ratchet) comes from.

![A vertical chain. At the top, SK from X3DH, which is RK0, flows into a KDF_RK box that also takes DH(a1, SPK_B) from the right. The box outputs RK1 below and, to the right, Alice's sending chain, which encrypts Hi Bob!. RK1 flows into a second KDF_RK box that takes DH(b1, a1), Bob's new ratchet key with Alice's, and outputs RK2 and Bob's sending chain, which encrypts Hey Alice!. A dashed line continues down.](figures/handoff.svg)

*Figure 2. The X3DH secret becomes the first root key, and Bob's signed prekey serves as his first ratchet key.*

The Double Ratchet specification recommends a concrete message cipher, and the toy follows it. HKDF stretches each message key into 80 bytes: a 32-byte AES key, a 32-byte HMAC key and a 16-byte initialisation vector. The plaintext is encrypted with AES-256 in [CBC mode](/ecb-cbc-and-classical-modes#cbc) with PKCS#7 padding, and HMAC-SHA-256 over the associated data followed by the ciphertext is appended. Encrypt-then-MAC means a receiver checks the tag before touching the padding, so the CBC [padding oracle](/ecb-cbc-and-classical-modes#padding-oracle) never arises.

**A complete first exchange.** Putting both parts together, with the running example's numbers:

1. Alice fetches $(g^{IK_B}, g^{SPK_B}, \sigma, g^{OPK_B^{(7)}})$ from the server.
2. She checks $\sigma$ with $g^{IK_B}$.
3. She makes $EK_A$ and computes $SK$ with X3DH.
4. She sets $RK_0 = SK$ and makes her first ratchet pair $(a_1, g^{a_1})$.
5. She encrypts "Hi Bob!" under $MK_{s,0}$ and sends $g^{IK_A}$, $g^{EK_A}$, the number 7, $g^{a_1}$ and the ciphertext.
6. Bob comes online, recomputes $SK$, decrypts, and deletes $OPK_B^{(7)}$.
7. Bob makes $(b_1, g^{b_1})$, performs a Diffie-Hellman ratchet step and replies "Hey Alice!".
8. From then on the ratchet turns with every change of direction.

The program for these eight steps is in the box below, together with the two toy modules. Its first line shows the size of Alice's ciphertext: the 7-byte greeting pads to one 16-byte AES block, and the 32-byte tag follows. Flipping a single bit of the ciphertext makes Bob's tag check fail, and after Bob's reply both sides hold the same new root key.

<details><summary>Full program: the first exchange and the toy modules</summary>

```python title="first_session.py"
# The complete first exchange: X3DH, the hand-over to the Double Ratchet,
# "Hi Bob!" and the reply. A toy for learning; real apps use libsignal.
from toysignal import (KeyPair, Server, publish, x3dh_alice, x3dh_bob, dh,
                       encode, kdf_rk, kdf_ck, encrypt, decrypt)

bob_ik, bob_spk = KeyPair("bob identity"), KeyPair("bob signed prekey")
bob_opks = {n: KeyPair(f"bob one-time {n}") for n in (7, 8, 9)}
server = Server()
server.upload("bob", publish(bob_ik, bob_spk, bob_opks))

# Steps 1-5: Alice, while Bob is offline
alice_ik, alice_ek = KeyPair("alice identity"), KeyPair("alice ephemeral")
sk, ad, first = x3dh_alice(alice_ik, alice_ek, server.fetch("bob"))
a1 = KeyPair("alice ratchet 1")                  # her first ratchet key pair
rk, cks = kdf_rk(sk, dh(a1, bob_spk.pub))        # SPK_B is Bob's ratchet key
cks, mk = kdf_ck(cks)
header = a1.pub + (0).to_bytes(4, "big")         # ratchet key, message number
c1 = encrypt(mk, b"Hi Bob!", ad + header)
print("Alice sends IK_A, EK_A, OPK id", first["opk_id"], "and g^a1 with", len(c1), "bytes")

# Step 6: Bob comes online
sk_b = x3dh_bob(bob_ik, bob_spk, bob_opks, first)
ad_b = encode(first["ik"]) + encode(bob_ik.pub)
rk_b, ckr = kdf_rk(sk_b, dh(bob_spk, a1.pub))
ckr, mk_b = kdf_ck(ckr)
print("Bob reads:", decrypt(mk_b, c1, ad_b + header).decode())
tampered = c1[:-1] + bytes([c1[-1] ^ 1])
try:
    decrypt(mk_b, tampered, ad_b + header)
except ValueError as err:
    print("one flipped bit:", err)

# Step 7: Bob replies with a fresh ratchet key pair: a DH ratchet step
b1 = KeyPair("bob ratchet 1")
rk_b2, cks_b = kdf_rk(rk_b, dh(b1, a1.pub))
cks_b, mk2 = kdf_ck(cks_b)
header2 = b1.pub + (0).to_bytes(4, "big")
c2 = encrypt(mk2, b"Hey Alice!", ad_b + header2)

# Step 8: Alice performs the same ratchet step and reads the reply
rk2, ckr_a = kdf_rk(rk, dh(a1, b1.pub))
ckr_a, mk2_a = kdf_ck(ckr_a)
print("Alice reads:", decrypt(mk2_a, c2, ad + header2).decode())
print("root keys agree after the step:", rk2 == rk_b2, "  changed:", rk2 != rk)
```

```text id="session-out"
Alice sends IK_A, EK_A, OPK id 7 and g^a1 with 48 bytes
Bob reads: Hi Bob!
one flipped bit: bad MAC
Alice reads: Hey Alice!
root keys agree after the step: True   changed: True
```

```python title="toysignal.py"
# A toy of X3DH and the first Double Ratchet steps, written for learning
# from the X3DH and Double Ratchet specifications. Real apps use a vetted
# library such as libsignal. Keys come from fixed labels so that every run
# prints the same values.
import hashlib
import hmac
import toycrypto as tc

INFO = b"ToyX3DH"                       # an application's own info string


class KeyPair:
    def __init__(self, label):
        self.priv = tc.clamp(hashlib.sha256(label.encode()).digest())
        self.pub = tc.x25519(self.priv, tc.BASE_U)


def dh(mine, their_pub):                # X25519 with my private key
    return tc.x25519(mine.priv, their_pub)


def encode(pub):                        # one curve-type byte, then the key
    return b"\x05" + pub


def kdf_x3dh(km):                       # HKDF over F || KM, zero salt
    return tc.hkdf(bytes(32), b"\xff" * 32 + km, INFO, 32)


def publish(ik, spk, opks):             # what Bob uploads to the server
    z = hashlib.sha512(b"fixed Z for a repeatable toy").digest()
    sig = tc.xeddsa_sign(ik.priv, encode(spk.pub), z)
    return {"ik": ik.pub, "spk": spk.pub, "sig": sig,
            "opks": {n: kp.pub for n, kp in opks.items()}}


def verify_bundle(b):
    return tc.xeddsa_verify(b["ik"], encode(b["spk"]), b["sig"])


class Server:                           # stores bundles, hands out each OPK once
    def __init__(self):
        self.bundles = {}

    def upload(self, user, bundle):
        self.bundles[user] = bundle

    def fetch(self, user):
        b = dict(self.bundles[user])
        opks = b.pop("opks")
        if opks:
            n = min(opks)
            b["opk_id"], b["opk"] = n, opks.pop(n)    # removed before reply
        return b

    def count(self, user):
        return len(self.bundles[user]["opks"])


def x3dh_alice(ik_a, ek_a, b):
    if not verify_bundle(b):
        raise ValueError("bad prekey signature: abort")
    opks = b.get("opks", {})
    if "opk" not in b and opks:         # a bundle straight from Bob
        b = dict(b, opk_id=min(opks), opk=opks[min(opks)])
    dhs = [dh(ik_a, b["spk"]), dh(ek_a, b["ik"]), dh(ek_a, b["spk"])]
    if "opk" in b:
        dhs.append(dh(ek_a, b["opk"]))
    ad = encode(ik_a.pub) + encode(b["ik"])
    first = {"ik": ik_a.pub, "ek": ek_a.pub, "opk_id": b.get("opk_id"),
             "n_dh": len(dhs)}
    return kdf_x3dh(b"".join(dhs)), ad, first


def x3dh_bob(ik_b, spk_b, opks, m):
    dhs = [dh(spk_b, m["ik"]), dh(ik_b, m["ek"]), dh(spk_b, m["ek"])]
    if m["opk_id"] is not None:
        dhs.append(dh(opks.pop(m["opk_id"]), m["ek"]))  # used once, deleted
    return kdf_x3dh(b"".join(dhs))


# ---- the Double Ratchet functions recommended by its specification
def kdf_rk(rk, dh_out):
    out = tc.hkdf(rk, dh_out, b"ToyRatchet", 64)
    return out[:32], out[32:]           # new root key, new chain key


def kdf_ck(ck):
    mk = hmac.new(ck, b"\x01", hashlib.sha256).digest()
    return hmac.new(ck, b"\x02", hashlib.sha256).digest(), mk


def encrypt(mk, plaintext, ad):         # AES-256-CBC, then HMAC-SHA-256
    keys = tc.hkdf(bytes(32), mk, b"ToyMessageKeys", 80)
    ct = tc.cbc_encrypt(keys[:32], keys[64:], plaintext)
    return ct + hmac.new(keys[32:64], ad + ct, hashlib.sha256).digest()


def decrypt(mk, data, ad):
    keys = tc.hkdf(bytes(32), mk, b"ToyMessageKeys", 80)
    ct, tag = data[:-32], data[-32:]
    if not hmac.compare_digest(tag, hmac.new(keys[32:64], ad + ct, hashlib.sha256).digest()):
        raise ValueError("bad MAC")
    return tc.cbc_decrypt(keys[:32], keys[64:], ct)
```

```python title="toycrypto.py"
# Toy primitives for the Signal chapter, written for learning from RFC 7748
# (X25519), RFC 8032 (Ed25519 arithmetic), the XEdDSA specification,
# RFC 5869 (HKDF), FIPS 197 (AES-256) and SP 800-38A (CBC). Real systems
# use a vetted library. selftest() checks every piece against published
# test vectors.
import hashlib
import hmac

P = 2**255 - 19                                   # the field of Curve25519
Q = 2**252 + 27742317777372353535851937790883648493   # the group order
D = -121665 * pow(121666, -1, P) % P              # Edwards curve constant


def clamp(k32):                                   # RFC 7748 decodeScalar25519
    k = bytearray(k32)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    return int.from_bytes(k, "little")


def x25519(k, u32):                               # Montgomery ladder, k clamped
    u = int.from_bytes(u32, "little") & ((1 << 255) - 1)
    x2, z2, x3, z3, swap = 1, 0, u, 1, 0
    for t in reversed(range(255)):
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b = (x2 + z2) % P, (x2 - z2) % P
        c, d = (x3 + z3) % P, (x3 - z3) % P
        da, cb = d * a % P, c * b % P
        x3, z3 = (da + cb) ** 2 % P, u * (da - cb) ** 2 % P
        aa, bb = a * a % P, b * b % P
        x2, z2 = aa * bb % P, (aa - bb) * (aa + 121665 * (aa - bb)) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


BASE_U = (9).to_bytes(32, "little")

# ---- Edwards arithmetic (extended coordinates) for XEdDSA signatures
def recover_x(y, sign):
    x2 = (y * y - 1) * pow(D * y * y + 1, P - 2, P) % P
    x = pow(x2, (P + 3) // 8, P)
    if (x * x - x2) % P:
        x = x * pow(2, (P - 1) // 4, P) % P
    if (x * x - x2) % P:
        return None
    return P - x if (x & 1) != sign else x


BY = 4 * pow(5, P - 2, P) % P
BPT = (recover_x(BY, 0), BY, 1, recover_x(BY, 0) * BY % P)


def add(p1, p2):
    x1, y1, z1, t1 = p1
    x2, y2, z2, t2 = p2
    a, b = (y1 - x1) * (y2 - x2) % P, (y1 + x1) * (y2 + x2) % P
    c, d = 2 * t1 * t2 * D % P, 2 * z1 * z2 % P
    e, f, g, h = b - a, d - c, d + c, b + a
    return (e * f % P, g * h % P, f * g % P, e * h % P)


def mul(k, pt):
    acc = (0, 1, 1, 0)
    while k:
        if k & 1:
            acc = add(acc, pt)
        pt, k = add(pt, pt), k >> 1
    return acc


def enc_point(pt):
    x, y, z, _ = pt
    zi = pow(z, P - 2, P)
    x, y = x * zi % P, y * zi % P
    return (y | ((x & 1) << 255)).to_bytes(32, "little")


def dec_point(b32):
    v = int.from_bytes(b32, "little")
    y, sign = v & ((1 << 255) - 1), v >> 255
    if y >= P:
        return None
    x = recover_x(y, sign)
    return None if x is None else (x, y, 1, x * y % P)


def h512(*parts):
    return int.from_bytes(hashlib.sha512(b"".join(parts)).digest(), "little")


def ed25519_public(seed):                         # RFC 8032, for the self-test
    s = clamp(hashlib.sha512(seed).digest()[:32])
    return enc_point(mul(s, BPT))


def ed25519_sign(seed, msg):
    hd = hashlib.sha512(seed).digest()
    s, a_enc = clamp(hd[:32]), ed25519_public(seed)
    r = h512(hd[32:], msg) % Q
    r_enc = enc_point(mul(r, BPT))
    return r_enc + ((r + h512(r_enc, a_enc, msg) * s) % Q).to_bytes(32, "little")


def ed25519_verify(a_enc, msg, sig):
    a, r = dec_point(a_enc), dec_point(sig[:32])
    s = int.from_bytes(sig[32:], "little")
    if a is None or r is None or s >= Q:
        return False
    h = h512(sig[:32], a_enc, msg) % Q
    neg_a = (P - a[0], a[1], a[2], P - a[3])
    return enc_point(add(mul(s, BPT), mul(h, neg_a))) == sig[:32]


def xeddsa_sign(k, msg, z64):                     # k: the X25519 private scalar
    e = mul(k, BPT)
    a_enc = bytearray(enc_point(e))
    a = (Q - k) % Q if a_enc[31] >> 7 else k % Q  # force the sign bit to 0
    a_enc[31] &= 127
    a_enc = bytes(a_enc)
    prefix = (2**256 - 2).to_bytes(32, "little")  # hash_1 domain separator
    r = h512(prefix, a.to_bytes(32, "little"), msg, z64) % Q
    r_enc = enc_point(mul(r, BPT))
    return r_enc + ((r + h512(r_enc, a_enc, msg) * a) % Q).to_bytes(32, "little")


def mont_to_edwards(u32):                         # y = (u - 1) / (u + 1), sign 0
    u = int.from_bytes(u32, "little")
    if u >= P:
        return None
    y = (u - 1) * pow(u + 1, P - 2, P) % P
    return y.to_bytes(32, "little")


def xeddsa_verify(u32, msg, sig):
    a_enc = mont_to_edwards(u32)
    if a_enc is None or int.from_bytes(sig[32:], "little") >> 253:
        return False
    return ed25519_verify(a_enc, msg, sig)


# ---- HKDF-SHA-256 (RFC 5869)
def hkdf(salt, ikm, info, length):
    prk = hmac.new(salt, ikm, hashlib.sha256).digest()
    out, t, i = b"", b"", 1
    while len(out) < length:
        t = hmac.new(prk, t + info + bytes([i]), hashlib.sha256).digest()
        out, i = out + t, i + 1
    return out[:length]


# ---- AES-256 (FIPS 197), S-box computed from the inverse in GF(2^8)
def gmul(a, b):
    r = 0
    while b:
        if b & 1:
            r ^= a
        a = ((a << 1) ^ 0x11B) if a & 0x80 else a << 1
        b >>= 1
    return r


def _sbox():
    box = []
    for x in range(256):
        inv = next((y for y in range(1, 256) if gmul(x, y) == 1), 0)
        s = inv
        for sh in range(1, 5):
            s ^= ((inv << sh) | (inv >> (8 - sh))) & 0xFF
        box.append(s ^ 0x63)
    return box


SBOX = _sbox()
INV = [SBOX.index(v) for v in range(256)]


def expand(key):                                  # 32-byte key, 15 round keys
    w = [list(key[i:i + 4]) for i in range(0, 32, 4)]
    rcon = 1
    for i in range(8, 60):
        t = list(w[i - 1])
        if i % 8 == 0:
            t = [SBOX[b] for b in t[1:] + t[:1]]
            t[0] ^= rcon
            rcon = gmul(rcon, 2)
        elif i % 8 == 4:
            t = [SBOX[b] for b in t]
        w.append([a ^ b for a, b in zip(w[i - 8], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(15)]


def _mix(s, m):
    out = []
    for c in range(4):
        col = s[4 * c:4 * c + 4]
        for r in range(4):
            v = 0
            for j in range(4):
                v ^= gmul(m[(j - r) % 4], col[j])
            out.append(v)
    return out


def aes_block(rk, blk, decrypt=False):
    s = [a ^ b for a, b in zip(blk, rk[14 if decrypt else 0])]
    order = range(13, -1, -1) if decrypt else range(1, 15)
    for r in order:
        if not decrypt:
            s = [SBOX[b] for b in s]
            s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]    # ShiftRows
            if r != 14:
                s = _mix(s, [2, 3, 1, 1])
            s = [a ^ b for a, b in zip(s, rk[r])]
        else:
            s = [s[(i - 4 * (i % 4)) % 16] for i in range(16)]    # InvShiftRows
            s = [INV[b] for b in s]
            s = [a ^ b for a, b in zip(s, rk[r])]
            if r != 0:
                s = _mix(s, [14, 11, 13, 9])
    return bytes(s)


def cbc_encrypt(key, iv, pt):                     # PKCS#7 padding
    rk, n = expand(key), 16 - len(pt) % 16
    pt, prev, out = pt + bytes([n]) * n, iv, b""
    for i in range(0, len(pt), 16):
        prev = aes_block(rk, bytes(a ^ b for a, b in zip(pt[i:i + 16], prev)))
        out += prev
    return out


def cbc_decrypt(key, iv, ct):
    rk, prev, out = expand(key), iv, b""
    for i in range(0, len(ct), 16):
        blk = ct[i:i + 16]
        out += bytes(a ^ b for a, b in zip(aes_block(rk, blk, True), prev))
        prev = blk
    n = out[-1]
    if not 1 <= n <= 16 or out[-n:] != bytes([n]) * n:
        raise ValueError("bad padding")
    return out[:-n]


def selftest():
    hx = bytes.fromhex
    k = clamp(hx("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"))
    assert x25519(k, hx("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c")) == \
        hx("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552")       # RFC 7748 5.2
    a = clamp(hx("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a"))
    b = clamp(hx("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb"))
    assert x25519(a, BASE_U) == hx("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a")
    assert x25519(a, x25519(b, BASE_U)) == \
        hx("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742")     # RFC 7748 6.1
    seed = hx("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    assert ed25519_public(seed) == hx("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a")
    sig = ed25519_sign(seed, b"")
    assert sig.hex().startswith("e5564300c360ac729086e2cc806e828a") and \
        sig.hex().endswith("5bbe24655141438e7a100b")                              # RFC 8032 7.1
    assert ed25519_verify(ed25519_public(seed), b"", sig)
    assert hkdf(hx("000102030405060708090a0b0c"), bytes([11]) * 22, hx("f0f1f2f3f4f5f6f7f8f9"), 42) == \
        hx("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")
    rk = expand(bytes(range(32)))
    blk = hx("00112233445566778899aabbccddeeff")
    assert aes_block(rk, blk) == hx("8ea2b7ca516745bfeafc49904b496089")          # FIPS 197 C.3
    assert aes_block(rk, aes_block(rk, blk), True) == blk
    key = hx("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4")
    ct = cbc_encrypt(key, bytes(range(16)), hx("6bc1bee22e409f96e93d7e117393172a"))
    assert ct[:16] == hx("f58c4c04d6e5f1ba779eabfb5f7bfbd6")                     # SP 800-38A F.2.5
    k = clamp(hashlib.sha256(b"selftest").digest())
    sig = xeddsa_sign(k, b"prekey", bytes(64))
    assert xeddsa_verify(x25519(k, BASE_U), b"prekey", sig)
    assert not xeddsa_verify(x25519(k, BASE_U), b"prekez", sig)
    return True
```

</details>

<Quiz id="q5" />

## The primitives Signal uses {#primitives}

The protocol was designed by Moxie Marlinspike and Trevor Perrin at Open Whisper Systems; the X3DH specification, with Perrin as editor, is dated 4 November 2016. It is now maintained by the Signal Technology Foundation, a non-profit launched on 21 February 2018 with 50 million US dollars from Brian Acton, a co-founder of WhatsApp. Its building blocks are few:

- **X25519** on Curve25519 for every Diffie-Hellman value.
- **XEdDSA** for the signature on the signed prekey.
- **AES-256 in CBC mode with HMAC-SHA-256** for message encryption, still the format in libsignal at the end of 2026.
- **HKDF with SHA-256** for every key derivation.

**XEdDSA** solves a small but real problem. The identity key is an X25519 key, used in $DH_1$ and $DH_2$, yet it must also sign. Instead of keeping a second key pair, XEdDSA, specified by Perrin in 2016, produces signatures that verify like [Ed25519](/eddsa-and-ed25519#ed25519) signatures from the X25519 key itself. The Montgomery $u$-coordinate maps to the Edwards $y$-coordinate by $y = (u - 1)/(u + 1)$. Since the $u$-coordinate does not record the sign of $x$, XEdDSA fixes that sign bit to 0, and the signer negates the private scalar when its point would have the other sign. Unlike Ed25519 it mixes 64 fresh random bytes into the nonce. The toy module checks its signatures with an ordinary Ed25519 verifier.

Signal's documents do not explain why Curve25519 was chosen. The curve's own design, published by Daniel Bernstein in 2006, makes a constant-time Montgomery ladder the natural implementation and accepts every 32-byte string as a public key, which removes several special cases that implementations of curves such as P-256 have got wrong. The [elliptic-curve chapter](/diffie-hellman-and-ecdh#curve-families) compares the two families.

The reference implementation, **libsignal**, is open source, with a core in Rust and bindings for Java, Swift and TypeScript, so the Android, iOS and desktop apps share one implementation of the protocol.

> [!DEEPER] Going deeper
> Signal no longer runs plain X3DH. In September 2023 it introduced **PQXDH**, which adds the encapsulated secret of a post-quantum key encapsulation (ML-KEM) to the Diffie-Hellman values, a [hybrid key exchange](/ml-kem-fo-transform-and-hybrids#hybrid): an attacker must break both X25519 and the lattice scheme to learn $SK$. In October 2025 Signal announced SPQR, a post-quantum ratchet that runs beside the elliptic-curve one, and revision 4 of the Double Ratchet specification, dated 4 November 2025, describes the combination. The structure of this chapter is unchanged: a bundle with signed and one-time keys, an agreement in one message, and a ratchet that starts from the result.

## How the protocol was analysed {#analysis}

Signal was in use by millions of people before anyone had proved what it achieves. Several papers have since filled that gap, each with a different method.

- **Cohn-Gordon, Cremers, Dowling, Garratt and Stebila** (IEEE EuroS&P 2017) gave the first formal security analysis. They modelled Signal as a **multi-stage key exchange**, in which every ratchet step produces a new stage key, and proved that message keys stay secret with forward secrecy and post-compromise security, under standard assumptions about the primitives.
- **Kobeissi, Bhargavan and Blanchet** (IEEE EuroS&P 2017) verified a Signal variant by machine, with ProVerif in the symbolic model and CryptoVerif in the computational model, and their analysis turned up weaknesses in the protocol variant they studied.
- **Alwen, Coretti and Dodis** (EUROCRYPT 2019) split the Double Ratchet into reusable parts. Their central abstraction, **continuous key agreement**, captures the public-key ratchet on its own, so that a different key agreement, for example a post-quantum one, can be slotted in with the proof intact.
- **Alwen, Coretti, Dodis and Tselekounis** (CRYPTO 2020) carried the idea to groups as continuous group key agreement, analysed the TreeKEM design behind MLS, found its forward secrecy lacking and proposed a fix.
- **Bhargavan, Jacomme, Kiefer and Schmidt** (USENIX Security 2024) gave the first machine-checked analysis of PQXDH. It confirmed the intended properties and also found a KEM re-encapsulation attack and a key-confusion problem in revision 1 of the specification, which was then revised. Neither was exploitable in the deployed app.

<Quiz id="q6" />

## Messengers that encrypt end to end {#deployments}

The **Signal app** is the reference deployment. Client and server code are open source, and the non-profit foundation that runs it is funded by donations, with an optional paid tier for larger backups since September 2025.

**WhatsApp** began building the Signal Protocol into its app with Open Whisper Systems in November 2014 and announced on 5 April 2016 that every one-to-one and group message was end-to-end encrypted, for about one billion users at the time. Its clients and server are proprietary, and the server still learns metadata: who writes to whom, when, and from where.

**iMessage** uses Apple's own design. Each message key, for AES in CTR mode, was wrapped separately for every recipient device with RSA-OAEP under a 1280-bit key, and the message was signed with ECDSA on P-256 over a SHA-1 hash; from iOS 13 an elliptic-curve (ECIES) wrap could replace RSA. There was no ratchet. In February 2024 Apple replaced this with **PQ3** (iOS 17.4), which adds post-quantum key establishment and periodic rekeying. All iMessage keys come from Apple's key directory.

Others include **Facebook Messenger**, encrypted end to end by default for personal chats and calls since 6 December 2023 with the Signal Protocol and a storage protocol called Labyrinth, and **Google Messages**, which has encrypted RCS chats with the Signal Protocol since November 2020. The GSMA's RCS Universal Profile 3.0 of 14 March 2025 standardises encryption between vendors with MLS (RFC 9420), the subject of the [next chapter](/mls-and-open-problems-in-messaging). **Matrix** uses Olm for pairwise and Megolm for group sessions, both inspired by the Double Ratchet. **Telegram** encrypts end to end only in its optional Secret Chats; ordinary chats are encrypted between client and server, so the server can read them.

| App | Protocol | End to end by default | Open source | Post-quantum agreement, Dec 2026 |
|---|---|---|---|---|
| Signal | Signal (PQXDH) | yes | client and server | PQXDH; SPQR rolling out |
| WhatsApp | Signal | yes | no | one-to-one chats, rollout began December 2026 |
| iMessage | Apple PQ3 | yes | no | yes |
| Messenger | Signal | personal chats | no | no |
| Matrix | Olm, Megolm | yes | yes | no |
| Telegram | MTProto | no, Secret Chats only | clients only | no |

## Many devices per person {#multi-device}

People read messages on a phone, a laptop and a tablet. In Signal's design each device has its own keys and its own sessions with every device of every contact; the Sesame specification of 2017 describes how they are kept in order. When Alice writes to Bob, who has a phone, a tablet and a laptop, she encrypts the message three times, once per device. Her own laptop must show the message too, so a fourth copy goes to it. Signal later moved to one shared identity key per account across linked devices, but sessions are still set up per device, and so is the fan-out.

This **fan-out** grows with the number of devices. A device added later must first set up sessions with every device it talks to, and it cannot decrypt past traffic from the conversations themselves, because forward secrecy means those keys are gone. Apps that offer history on a new device copy it over from an old device or restore it from an encrypted backup.

Fan-out also opens a quiet attack. iMessage encrypts once per device key that Apple's directory lists for the recipient, so a directory that listed one extra "ghost" device would receive a copy of everything. Nothing in the encryption would notice. Apple's **Contact Key Verification**, previewed in December 2022 and shipped in iOS 17.2 in December 2023, makes such an addition detectable, using the [key transparency](/certificate-transparency-and-lets-encrypt#kt-and-did) idea of an auditable log of key bindings.

## Group messages {#groups}

The simplest group chat reuses the pairwise sessions. To send to a group of $n$ members, Alice encrypts the message $n - 1$ times, once over each pairwise session. This is how Signal first did groups. Every copy gets the full protection of the Double Ratchet, but sending costs $O(n)$ encryptions, and a change of membership touches $O(n)$ sessions.

**Sender keys** cut the sending cost. Each member creates a sender key, made of a symmetric chain key and a signing key pair, and gives it once to every other member over the pairwise sessions. After that, each message is encrypted once with the next key from the chain, signed with the signing key, and the server copies the single ciphertext to everyone. WhatsApp has used sender keys since its Signal Protocol rollout, and Signal uses them as well.

![Two panels. Left, pairwise: five members A to E on a pentagon, every pair joined by a thin grey line, with A's four lines drawn dark; A encrypts every message 4 times. Right, sender key: A sends one ciphertext to the server, which copies it to B, C, D and E. Below: 100 messages cost 400 ciphertexts pairwise and 104 with a sender key, made of 4 key hand-outs and 100 messages. Pairwise sessions heal after a compromise; a sender key heals only when it is rotated.](figures/groups.svg)

*Figure 3. A group of five. Pairwise sessions cost four ciphertexts per message; a sender key costs one, after a single hand-out to each member.*

```python title="sender_keys.py"
# Pairwise fan-out against a sender key in a group of five (toy, for
# learning; real apps use a vetted library).
import hashlib
import hmac

members = ["Alice", "Bob", "Carol", "Dave", "Erin"]
n, messages = len(members), 100
print("pairwise ciphertexts:", messages * (n - 1))
print("sender-key ciphertexts:", (n - 1) + messages, "(key handed out once)")


def step(ck):                          # one hash-chain step: (next ck, mk)
    mk = hmac.new(ck, b"\x01", hashlib.sha256).digest()
    return hmac.new(ck, b"\x02", hashlib.sha256).digest(), mk


chain = hashlib.sha256(b"Alice's sender chain key").digest()
copied = chain                         # Erin's copy before she is removed
for _ in range(messages):
    chain, mk = step(chain)
    copied, guess = step(copied)
print("Erin, removed, still reads message 100:", guess == mk)
chain = hashlib.sha256(b"Alice's new sender chain key").digest()  # rotation
chain, mk = step(chain)
print("Erin reads the first message after rotation:", step(copied)[1] == mk)
```

```text id="sender-out"
pairwise ciphertexts: 400
sender-key ciphertexts: 104 (key handed out once)
Erin, removed, still reads message 100: True
Erin reads the first message after rotation: False
```

The price of sender keys is in the last two lines. The chain is a hash chain, so every message still has its own key, and deleting used keys gives forward secrecy. No Diffie-Hellman step ever happens inside the chain, however. Anyone who holds a copy of the chain key, whether a member who has left or a thief who copied a phone's memory, can compute every later message key until the sender replaces the key. Sender keys keep forward secrecy and lose post-compromise security between rotations.

**Changing membership.** When a member is removed, every remaining sender must create a new sender key and distribute it over the pairwise sessions, or the departed member keeps reading, as Erin does above. When a member joins, the senders either create new keys or hand over their current ones, depending on whether the newcomer may read messages sent before joining.

**Signatures and deniability.** Every member holds Alice's chain key, so without the signing key any member could forge a message that appears to come from Alice. The signature stops that, but it is transferable: a member can show it to an outsider as evidence of who wrote a message. Within the group, sender keys therefore give weaker deniability than pairwise sessions with their MACs. MLS, in the [next chapter](/mls-and-open-problems-in-messaging), uses a tree of keys so that a group can heal after a compromise at a cost that grows with the logarithm of its size.

<Quiz id="q7" />

## Safety numbers {#safety-numbers}

The dishonest server from earlier could swap Bob's identity key, and the app would notice only that Bob's key had changed, or nothing at all if the swap happened at the first contact. Signal, like SSH, uses [trust on first use](/certificate-transparency-and-lets-encrypt#tofu): it accepts the first identity key it sees for a contact and warns when it changes. A **safety number** lets two people turn that continuity into real authentication by comparing a short string derived from both of their identity keys.

> [!DEFINITION] Signal's safety number
> For each person, start from a 2-byte version (zero), the encoded identity key and an identifier of the account, and compute, with $H$ for SHA-512,
>
> $$
> \begin{aligned}
> h_1 &= H(ver \,\|\, IK \,\|\, id \,\|\, IK)\\
> h_i &= H(h_{i-1} \,\|\, IK),\\
> i &= 2, \dots, 5200.
> \end{aligned}
> $$
>
> Cut the first 30 bytes of $h_{5200}$ into six 5-byte big-endian integers, reduce each modulo $10^5$ and write it as 5 digits, giving a 30-digit **fingerprint**. The safety number is the two fingerprints in ascending order, joined: 60 digits, shown as 12 groups of 5.

Sorting matters. Each phone computes "mine" and "theirs", and without a fixed order Alice's phone would show her fingerprint first and Bob's phone his, and the two screens would differ. The QR code that the app offers for scanning carries 32 bytes of each final hash instead of the digits.

![Two columns. On each side the identity key and identifier, of Alice on the left and of Bob on the right, go through SHA-512 for 5200 rounds and become 30 digits. Arrows from both meet in a box: sort, then join. The result is 60 digits in 12 groups of 5, compared in person or by QR code.](figures/safety-number.svg)

*Figure 4. Two fingerprints, one safety number. Both phones compute the same 60 digits.*

```python title="safety_number.py"
# The safety-number construction for two identity keys (toy, for learning).
import hashlib
from toysignal import KeyPair, encode

ROUNDS = 5200


def fingerprint(ik_pub, ident):        # 30 digits for one person
    key = encode(ik_pub)
    h = hashlib.sha512(b"\x00\x00" + key + ident + key).digest()
    for _ in range(ROUNDS - 1):
        h = hashlib.sha512(h + key).digest()
    groups = [int.from_bytes(h[i:i + 5], "big") % 10**5 for i in range(0, 30, 5)]
    return "".join(f"{g:05d}" for g in groups)


def safety_number(fp1, fp2):           # sorted, so both screens agree
    s = "".join(sorted([fp1, fp2]))
    return " ".join(s[i:i + 5] for i in range(0, len(s), 5))


alice = fingerprint(KeyPair("alice identity").pub, b"alice")
bob = fingerprint(KeyPair("bob identity").pub, b"bob")
print("digits per person:", len(alice))
print("Alice's screen:", safety_number(alice, bob))
print("Bob's screen:  ", safety_number(bob, alice))
fake = fingerprint(KeyPair("server's key").pub, b"bob")
print("with a swapped key:", safety_number(alice, fake))
```

```text id="safety-out"
digits per person: 30
Alice's screen: 20800 30665 75450 69368 84052 67750 39787 78798 93269 98380 81711 36943
Bob's screen:   20800 30665 75450 69368 84052 67750 39787 78798 93269 98380 81711 36943
with a swapped key: 17869 95044 61913 70970 28578 30970 39787 78798 93269 98380 81711 36943
```

Both screens agree. When the server swaps Bob's key, Alice's half of the number stays the same and the half that stands for Bob changes (here the first 30 digits), so the two people see different numbers the moment they compare.

**How hard is a fake that matches?** A server that wants a substitute key whose fingerprint equals Bob's must search for one. Each 5-byte group is below $2^{40} = 1099511627776$ and is reduced to 5 digits, so the 30 digits take about $10^{30}$ values, and every candidate key costs 5200 hashes:

$$
\begin{aligned}
\log_2\!\left(10^{30}\right) + \log_2 5200 &\approx 99.66 + 12.34\\
&= 112.00 \text{ bits}.
\end{aligned}
$$

The iteration count was chosen to lift the work to about 112 bits, the level a 30-digit fingerprint alone could not reach.

**People rarely compare.** A safety number protects only the users who check it, and user studies of secure messengers have repeatedly found that many people skip the comparison or do it wrongly. **Key transparency** automates the check. The provider publishes every account's key changes in an append-only, publicly auditable log built from Merkle trees, much like the public logs that the web uses for TLS certificates, and apps verify that the key they were given is the one in the log and that their owners' own keys have not changed behind their backs. WhatsApp described its Auditable Key Directory on 13 April 2023, building on the research design CONIKS, and Apple's Contact Key Verification works the same way. It scales to people who would never compare 60 digits, at the cost of trusting that the log is audited and that everyone sees the same log.

<Quiz id="q8" />

## A last exercise {#exercise}

Six friends share a group chat, and each owns a phone and a laptop. Alice writes 50 messages from her phone; every other device in the group, including her own laptop, must receive each one.

1. How many ciphertexts does Alice's phone produce with pairwise sessions?
2. How many with a sender key, counting the one-time hand-out of the key?
3. Fred leaves the group. How many hand-outs does Alice's new sender key need?

> [!SOLUTION] Show solution
> 1. The receiving devices are the other five members' two devices each, plus Alice's laptop:
>
>    $$5 \times 2 + 1 = 11 \text{ devices}.$$
>
>    Pairwise, every message is encrypted once per device: $50 \times 11 = 550$ ciphertexts.
> 2. The sender key goes once to each of the 11 devices, and each message is then encrypted once: $11 + 50 = 61$ ciphertexts.
> 3. Fred's two devices drop out, so the new key goes to the four other remaining members' two devices each and to Alice's laptop: $4 \times 2 + 1 = 9$ hand-outs. Every other remaining member must also replace their own sender key, or Fred could go on reading their messages.
