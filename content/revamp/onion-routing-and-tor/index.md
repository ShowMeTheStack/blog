---
title: "Onion Routing, Tor and Onion Services"
slug: "onion-routing-and-tor"
date: "2026-12-24"
updated: "2026-12-24"
description: "How onion routing hides who talks to whom with layers of symmetric encryption, how Tor builds three-hop circuits by telescoping Diffie-Hellman, what its cells, guards, bridges and exits do, and how v3 onion services hide servers behind self-authenticating addresses and rendezvous points."
tags: [cryptography, anonymity, onion-routing, tor, telescoping, forward-secrecy, entry-guards, tagging-attack, onion-services, ed25519]
series: "cryptography"
series_order: 55
teaches: [crypto-onion-routing, crypto-onion-layering, crypto-telescoping-circuits, crypto-reply-blocks, crypto-tor-directory-consensus, crypto-tor-guard-middle-exit, crypto-tor-cells-and-streams, crypto-tor-relay-digest, crypto-tagging-attack, crypto-counter-galois-onion, crypto-entry-guards, crypto-bridges-and-pluggable-transports, crypto-hostile-exits, crypto-onion-services, crypto-onion-address-v3, crypto-rendezvous-protocol, crypto-hsdir-hash-ring]
mentions: [crypto-mix-networks, crypto-x25519, crypto-cdh-assumption, crypto-forward-secrecy, crypto-ctr-malleability, crypto-ed25519, crypto-sha3, crypto-traffic-correlation, crypto-mixminion]
prerequisites: [metadata-privacy-and-mix-networks, diffie-hellman-and-ecdh, man-in-the-middle-kems-and-forward-secrecy, counter-mode-and-malleability, eddsa-and-ed25519, sha-2-sha-3-and-modern-hashes]
merged_from: []
---

A mix network, as the [previous chapter](/metadata-privacy-and-mix-networks) showed, hides who writes to whom by collecting, shuffling and delaying messages. A delay of minutes is acceptable for email and useless for a web page. Onion routing keeps the relays that each remove one layer of encryption and drops the batching and the waiting. This chapter builds it from layered symmetric encryption and a way to agree on the layer keys, then follows it into Tor and into onion services, which hide the server as well as the client.

## From mixes to onion routing {#origins}

David Goldschlag, Michael Reed and Paul Syverson of the US Naval Research Laboratory described onion routing in 1996, in "Hiding Routing Information". They wanted a low-latency relative of Chaum's mixes: traffic crosses several relays so that no single relay can connect its source to its destination, yet arrives fast enough for a web page.

The Navy origin raises a problem the designers saw early. If only government agents used the network, any connection leaving it would mark its user as an agent. Anonymity needs a large crowd of ordinary users, an argument Roger Dingledine and Nick Mathewson made in their 2006 paper "Anonymity Loves Company". The tie to government money remains: in its report on the 2023-2024 fiscal year the Tor Project stated that about 35% of its revenue, USD 2.56 million, came from US government sources, down from 53.5% in 2021-2022.

A mix delays and reorders messages so that an observer cannot match what goes in with what comes out. An onion router forwards each packet at once. It hides the route from each relay, but an observer who watches both ends of a connection can still match the timing. Onion routing accepts this weaker protection in exchange for low latency.

## Layers of encryption {#layers}

Suppose a client wants to reach a web server through three relays $R_1$, $R_2$ and $R_3$, and already shares a symmetric key $k_i$ with each relay $R_i$ (the [next section](#key-setup) shows how). It builds the packet from the inside out, starting with the destination and the message $m$ under $k_3$:

$$
\begin{aligned}
\mathrm{onion}(m) = E_{k_1}\bigl(&R_2 \,\|\, E_{k_2}(\\
&R_3 \,\|\, E_{k_3}(\mathrm{dest} \,\|\, m))\bigr).
\end{aligned}
$$

$R_1$ decrypts with $k_1$ and finds the name $R_2$ followed by bytes it cannot read, which it forwards to $R_2$. $R_2$ removes its layer and finds $R_3$, and $R_3$ removes the last layer and sends the message to the destination. Each relay learns where the packet goes next and nothing about the layers inside.

![Four rows. The first shows what the client sends: a box locked with k1 containing the name R2 and a box locked with k2, which contains R3 and a box locked with k3, which contains WEB and the request GET /index.html. In the second row R1 has removed k1 and only the k2 box remains; in the third R2 has removed k2 and only the k3 box remains; in the fourth R3 has removed k3 and the destination and the request are in the clear.](figures/onion-layers.svg)

*Figure 1. An onion loses one layer at each relay. Each relay sees one name in the clear and an opaque box.*

Replies travel back in the opposite order: $R_3$ encrypts the response under $k_3$, $R_2$ adds a layer under $k_2$, $R_1$ one under $k_1$, and the client removes all three.

The program builds this onion with a toy cipher that XORs the data with a SHA-256 keystream. Like every program in this chapter it is for learning only; real systems use a vetted library. The helper module appears in full in the [next section](#key-setup).

```python title="onion.py"
# A three-hop onion: wrap once per relay, peel once per relay (toy cipher from toy.py).
from toy import layer

k1, k2, k3 = b"key-R1", b"key-R2", b"key-R3"    # one symmetric key per relay
m = b"GET /index.html"
onion = layer(k1, b"R2" + layer(k2, b"R3" + layer(k3, b"WEB" + m)))
print("client sends", len(onion), "bytes:", onion.hex()[:16], "...")

blob = onion
for relay, key, n in (("R1", k1, 2), ("R2", k2, 2), ("R3", k3, 3)):
    inner = layer(key, blob)                     # the relay removes its own layer
    print(f"{relay} peels: next hop {inner[:n].decode()},", len(inner) - n, "bytes left")
    blob = inner[n:]
print("R3 hands the destination:", blob.decode())

reply = b"200 OK"
for key in (k3, k2, k1):                         # R3, then R2, then R1 add a layer
    reply = layer(key, reply)
print("reply reaching the client:", reply.hex())
for key in (k1, k2, k3):                         # the client removes all three
    reply = layer(key, reply)
print("client reads:", reply.decode())
```

```text id="onion-out"
client sends 22 bytes: dba77d4a7de10244 ...
R1 peels: next hop R2, 20 bytes left
R2 peels: next hop R3, 18 bytes left
R3 peels: next hop WEB, 15 bytes left
R3 hands the destination: GET /index.html
reply reaching the client: 976f89907282
client reads: 200 OK
```

The onion holds the 15-byte request, 3 bytes naming the destination and 2 bytes for each relay name, $15 + 3 + 2 + 2 = 22$ bytes, and each relay removes exactly its own header.

**Why this is fast.** A mix decrypts a public-key layer for every message. An onion router uses public-key cryptography only to set up a circuit and then protects every packet with symmetric layers at block-cipher speed. One circuit carries many requests, so the handshake's cost is shared among them, which makes onion routing fast enough for browsing and streaming.

<Quiz id="q1" />

## Agreeing on the layer keys {#key-setup}

Setting up one key per relay is the delicate step: it must not tell a later relay who the client is, or reveal the path to any single relay.

The first onion-routing design sent all the session keys inside one public-key onion: $R_3$'s key under $R_3$'s public key, that ciphertext and $R_2$'s key under $R_2$'s public key, and so on outwards. The session keys are then protected only by the relays' long-term private keys. An adversary who records a circuit today and later steals or compels a relay's private key can decrypt that relay's layer of every recorded circuit. The design has no [forward secrecy](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy).

Tor replaced it with **telescoping**: the client extends the circuit one hop at a time, and each hop's key comes from a fresh, ephemeral Diffie-Hellman exchange run inside the part of the circuit already built.

1. The client runs an authenticated Diffie-Hellman handshake directly with $R_1$ and obtains $k_1$.
2. It sends "extend to $R_2$" to $R_1$, encrypted under $k_1$. The message carries the client's half of a new Diffie-Hellman exchange. $R_1$ forwards that half to $R_2$, passes $R_2$'s answer back under $k_1$, and the client and $R_2$ now share $k_2$.
3. It sends "extend to $R_3$" under $k_2$ and then $k_1$. $R_1$ removes its layer and passes the request on; $R_2$ removes its layer and forwards the client's half to $R_3$. The client and $R_3$ obtain $k_3$ the same way.

In current Tor the handshake is ntor, built on X25519, or its successor ntor-v3, and the messages that carry it are called CREATE2 and EXTEND2. The older TAP handshake, which used RSA, is obsolete.

![Client, R1, R2, R3 and Web in a row. A short path from the client to R1 is labelled k1. A longer path runs from the client below R1 up to R2 and is labelled k2, inside k1. The longest path runs below R1 and R2 up to R3 and is labelled k3, inside k1 and k2. A dashed arrow joins R3 to Web. The caption line says each handshake travels inside the layers built so far.](figures/telescoping.svg)

*Figure 2. Telescoping. The circuit grows one relay at a time, and each new key is negotiated through the layers already in place.*

**What $R_1$ sees.** $R_1$ opens the extend message and forwards its contents, so it sees both public values of the second handshake, $g^x$ from the client and $g^y$ from $R_2$. Computing $k_2$ means computing $g^{xy}$ from them, the [computational Diffie-Hellman problem](/diffie-hellman-and-ecdh#assumptions), which is assumed hard. The secrets $x$ and $y$ are erased when the circuit closes, so a later theft of any long-term key cannot recover $k_2$: this is the forward secrecy the first design lacked.

The program runs the three handshakes with X25519. It leaves out the relay authentication that ntor adds, which the box after the output describes.

```python title="telescope.py"
# Telescoping: one ephemeral X25519 handshake per hop, sent through the hops already built.
import hashlib
from toy import BASE, layer, x25519

def secret(label):                             # fixed "random" scalars, so every run agrees
    return hashlib.sha256(label.encode()).digest()

keys, crossings = [], 0
for hop, relay in enumerate(["R1", "R2", "R3"], start=1):
    x, y = secret("client for " + relay), secret(relay + " ephemeral")
    X, Y = x25519(x, BASE), x25519(y, BASE)    # the two public values
    request = X
    for k in reversed(keys):                   # wrap the request for the hops already built
        request = layer(k, request)
    for k in keys:                             # each earlier relay peels one layer
        request = layer(k, request)
    crossings += 2 * hop                       # out and back over `hop` links
    k_client = hashlib.sha256(x25519(x, Y)).digest()[:16]
    k_relay = hashlib.sha256(x25519(y, request)).digest()[:16]
    keys.append(k_client)
    print(f"hop {hop}: {relay} reached over {hop} link(s),",
          "keys agree" if k_client == k_relay else "keys differ")
    if hop > 1:
        print(f"  R{hop - 1} relayed X = {X.hex()[:8]}... and Y = {Y.hex()[:8]}... in clear")
print("one-way link crossings to build the circuit:", crossings)
```

```text id="telescope-out"
hop 1: R1 reached over 1 link(s), keys agree
hop 2: R2 reached over 2 link(s), keys agree
  R1 relayed X = 0619eb23... and Y = e6e5d080... in clear
hop 3: R3 reached over 3 link(s), keys agree
  R2 relayed X = a6559fdb... and Y = 3fd46e32... in clear
one-way link crossings to build the circuit: 12
```

<details><summary>Full program: the toy layer cipher and X25519, checked against RFC 7748</summary>

```python title="toy.py"
# Toy building blocks for this chapter, for learning only: real systems use a vetted library.
# layer(): XOR with a SHA-256 counter keystream, standing in for AES-128 in counter mode.
# x25519(): the Diffie-Hellman function of RFC 7748, checked below against its test vector.
import hashlib

P = 2**255 - 19
BASE = (9).to_bytes(32, "little")


def layer(key, data):
    stream = b"".join(hashlib.sha256(key + i.to_bytes(4, "big")).digest()
                      for i in range(len(data) // 32 + 1))
    return bytes(a ^ b for a, b in zip(data, stream))


def x25519(k, u):
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    k = int.from_bytes(k, "little")
    x1 = int.from_bytes(u, "little") % (1 << 255)
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):            # the Montgomery ladder
        bit = (k >> t) & 1
        if swap ^ bit:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = bit
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a % P, b * b % P, d * a % P, c * b % P
        e = aa - bb
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + 121665 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def rfc7748_ok():                             # RFC 7748, Section 6.1
    a = bytes.fromhex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a")
    b = bytes.fromhex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb")
    shared = "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742"
    return (x25519(a, BASE).hex().startswith("8520f009")
            and x25519(a, x25519(b, BASE)).hex() == shared
            and x25519(b, x25519(a, BASE)).hex() == shared)


if __name__ == "__main__":
    print("X25519 against RFC 7748:", "matches" if rfc7748_ok() else "DIFFERS")
    print("layer twice gives back the input:", layer(b"k", b"hello") != b"hello"
          and layer(b"k", layer(b"k", b"hello")) == b"hello")
```

```text id="toy-out"
X25519 against RFC 7748: matches
layer twice gives back the input: True
```

</details>

Building the circuit costs three round trips of growing length, over one, two and three links, so $2 \times (1 + 2 + 3) = 12$ one-way link crossings, paid once per circuit.

The client knows all three relays. $R_1$ knows the client and $R_2$, $R_2$ knows $R_1$ and $R_3$, and $R_3$ knows $R_2$ and the destination, which sees only $R_3$. To link client and destination by position, an adversary must control or watch both $R_1$ and $R_3$; if either is honest, position reveals nothing.

> [!DEEPER] Going deeper: what ntor adds to plain Diffie-Hellman
>
> In the toy, a relay that answered in place of $R_2$ could not be told apart from $R_2$. The ntor handshake closes that gap. Each relay publishes a medium-term onion key $B = g^b$ in the directory, and the client knows it before it extends. The client sends an ephemeral $X = g^x$ and the relay answers with an ephemeral $Y = g^y$. Both sides compute two shared values, $g^{xy}$ from the two ephemeral keys and $g^{xb}$ from the client's ephemeral key and the relay's onion key, and feed both, together with the relay's identity, $B$, $X$ and $Y$, into HMAC-SHA-256. One output becomes the seed for the circuit keys, and another is an authenticator that the relay sends back with $Y$. Only a party that knows $b$ can compute $g^{xb}$ and hence the authenticator, so the client knows it is talking to the relay it chose, while the client itself stays unauthenticated. Forward secrecy comes from $g^{xy}$: once $x$ and $y$ are erased, even a later theft of $b$ leaves the circuit keys out of reach. ntor-v3 keeps this structure and also lets the client send encrypted parameters to the relay inside the handshake.

<Quiz id="q2" />

## Replies: circuits and reply blocks {#replies}

In onion routing, replies flow back over the circuit that carried the request, so the client must stay connected while it waits. Some systems use **reply blocks** instead, an idea that goes back to the untraceable return addresses of Chaum's 1981 paper. A reply block is a ready-made onion for the route back to its creator, who hands it to a correspondent; the correspondent attaches a reply and sends it, and each relay removes one layer of routing information. It works even if the creator is offline, which suits email.

Tor's circuits are interactive and carry both directions, so Tor dropped reply blocks; to reach a party that hides its location it uses [rendezvous points](#rendezvous). Reply blocks survive in mix networks as the single-use reply blocks (SURBs) of Mixminion, which the [next chapter](/dining-cryptographers-and-deanonymisation) describes.

## Tor and its directory {#directory}

Tor, presented by Roger Dingledine, Nick Mathewson and Paul Syverson at the 13th USENIX Security Symposium in 2004 under the title "Tor: The Second-Generation Onion Router", is the largest anonymity network ever deployed. In December 2026 the Tor Project's metrics count about 10,000 running relays and about 2,500 bridges, and estimate that about 2.5 to 2.7 million users connect directly each day, with roughly 0.23 million more connecting through bridges. The protocols are defined in the Tor specifications, which the project keeps up to date.

To choose a path, a client needs each relay's address, ports, keys, bandwidth and exit policy. It gets them from the **directory authorities**, nine servers whose keys are built into the Tor software. The authorities measure the relays, vote on which are running and which flags (Guard, Exit, HSDir and others) each earns, and compute a **consensus**, a document each authority signs. A new consensus appears every hour. A client downloads it, or a compressed diff against the one it holds, and accepts it only if more than half of the authorities signed, so with a strict honest majority every client sees the same relay list.

This makes the authorities the network's most centralised point. An adversary controlling a majority could sign a consensus listing only its own relays, and every circuit would run through them. The authorities are run by different people in different countries, and designs needing less trust in a few servers remain a research topic.

## Guard, middle and exit {#three-hops}

A standard Tor circuit has exactly three relays, named after their positions.

- The **guard** is the first hop, kept for months (the section on [entry guards](#guards) explains why). It sees the client's IP address and encrypted cells.
- The **middle** relay is chosen afresh for each circuit. It sees only the guard and the exit and keeps them from knowing each other.
- The **exit** opens the TCP connection to the destination, which sees the exit's address. Each relay publishes an **exit policy** saying which addresses and ports it will connect to, and the directory carries these policies. The default policy rejects port 25, the mail-transfer port; web ports are commonly accepted.

![A column of five boxes joined by arrows: client, guard (double border), middle, exit and web site. The arrows carry 3 layers, 2 layers, 1 layer and, on the last dashed arrow, only the site's own TLS if any. Beside each box: client knows all three relays and the destination; guard knows the client's address but not the destination; middle knows only the guard and the exit; exit knows the middle and the destination but not the client; web site sees only the exit's address as the source.](figures/tor-circuit.svg)

*Figure 3. A three-hop circuit. The double border marks the guard, which the client keeps for months.*

Three hops is the smallest number that separates the roles: the first relay hides the client, the last hides the destination from anyone near the client, and the middle keeps the two apart. More hops add latency without curing the main weakness: an adversary who observes traffic entering at the guard and leaving at the exit can match its timing and volume. This end-to-end correlation attack, a subject of the [next chapter](/dining-cryptographers-and-deanonymisation), does not depend on the number of hops.

A circuit's latency is the sum of four links (client to guard, guard to middle, middle to exit, exit to destination), and a typical round trip takes a few hundred milliseconds.

## Cells and streams {#cells}

Traffic on a circuit travels in fixed-size **cells**, so the length of a packet tells an observer nothing. With link protocol version 4 or later, each cell has 514 bytes, made of a circuit ID of 4 bytes, one command byte and a body of 509 bytes, so $4 + 1 + 509 = 514$. Older link protocols used 2-byte circuit IDs and 512-byte cells, $2 + 1 + 509 = 512$; the body has always been 509 bytes. Commands include CREATE2 and CREATED2 for handshakes, DESTROY for tearing a circuit down, and RELAY for everything that travels end to end.

In the original relay format, which the specification calls tor1, the body of a RELAY cell starts with a header of its own.

| Field | Bytes | Purpose |
|---|---|---|
| relay command | 1 | BEGIN, DATA, END, EXTEND2 and so on |
| recognized | 2 | zero in every cell a client or exit creates |
| stream ID | 2 | which stream the cell belongs to |
| digest | 4 | a check value for the hop the cell is meant for |
| length | 2 | how many of the data bytes are used |
| data | up to 498 | followed by zero bytes to fill the body |

The header takes $1 + 2 + 2 + 4 + 2 = 11$ bytes, so a cell carries at most $509 - 11 = 498$ bytes of application data.

![Three bars of boxes. The top bar is the 514-byte cell: circuit ID 4, command 1, body 509. The middle bar is the tor1 relay body: cmd 1, recognized 2, stream 2, digest 4, length 2, data and zeros up to 498. The bottom bar is the Counter Galois Onion relay body: tag 16, cmd 1, length 2, stream 2, data and zeros up to 488. The fields are not drawn to scale.](figures/cell-layout.svg)

*Figure 4. A cell, the tor1 relay body inside it, and the relay body of Counter Galois Onion, introduced [below](#tagging).*

**Streams.** One circuit carries many **streams**. Each TCP connection the browser opens, say one per resource on a page, gets its own stream ID, carried in every cell of that connection, so one circuit's setup cost is shared.

**Encryption and the digest.** Each onion layer is AES with a 128-bit key in counter mode, with separate keys for the two directions. After removing its layer, a relay checks whether recognized is zero, a quick test that fails for almost every cell meant for a later hop, and if so checks the digest: the first 4 bytes of a running hash over every cell sent to that hop so far, seeded with a secret from the handshake (SHA-1 on ordinary circuits, SHA3-256 on the hops of onion-service circuits). If both pass, the cell is for this relay; otherwise it is passed on. Only the addressed hop verifies the digest, so the guard and the middle relay check no integrity on cells passing through.

**One request, end to end.** The browser fetches example.com's front page. A BEGIN cell has already asked the exit to open a stream to example.com on port 80. The client puts the GET request in a DATA cell for that stream, encrypts the body three times, $E_{k_1}(E_{k_2}(E_{k_3}(\mathrm{GET}\ldots)))$, and sends the 514-byte cell to the guard over their TLS link. Having stripped its own layer, the guard swaps in the circuit ID it uses towards the middle relay, and forwards the cell. The middle relay removes the second layer. The exit removes the last, finds recognized zero and a matching digest, and writes the request to its TCP connection. The response returns with each relay adding its layer.

<Quiz id="q3" />

## Tagging attacks and Counter Galois Onion {#tagging}

Counter mode is malleable. Flipping a bit of the ciphertext flips the same bit of the plaintext, as the chapter on [counter mode](/counter-mode-and-malleability#ctr-malleability) showed, and three counter-mode layers are just as malleable as one, because XOR with three keystreams is still XOR. A relay that XORs a pattern into a cell therefore changes the plaintext that the exit recovers by exactly that pattern.

This gives a **tagging attack**. A hostile guard XORs a mark into a cell. If the exit is honest, the recomputed digest does not match, the cell is not recognized, and the circuit is torn down, so the attack costs the adversary that circuit. If the exit is also hostile, it XORs the same mark back out, the digest matches, and the two relays have confirmed that they sit on the same circuit. The guard knows the client, the exit knows the destination, and the mark joins them. The program builds a tor1-style cell for the GET request above and plays all three cases.

```python title="tagging.py"
# A tor1-style relay cell under three XOR layers, and a tagging attack on it (toy).
import hashlib, struct
from toy import layer
k1, k2, k3 = b"key-R1", b"key-R2", b"key-R3"
SEED = b"forward digest seed"                  # client and exit derive it in the handshake
HDR = ">BHHIH"                                 # command, recognized, stream, digest, length

def digest(body):                              # the digest field counts as zero while hashing
    return hashlib.sha1(SEED + body[:5] + bytes(4) + body[9:]).digest()[:4]

data = b"GET / HTTP/1.1\r\nHost: example.com\r\n\r\n"
body = (struct.pack(HDR, 2, 0, 1, 0, len(data)) + data).ljust(509, b"\0")
body = body[:5] + digest(body) + body[9:]
cell = struct.pack(">IB", 7, 3) + layer(k1, layer(k2, layer(k3, body)))
print(len(cell), "byte cell, relay header", struct.calcsize(HDR), "bytes, room for",
      509 - struct.calcsize(HDR), "data bytes")

def exit_accepts(cell, mark=bytes(509), unmark=bytes(509)):
    b = bytes(x ^ y for x, y in zip(layer(k1, cell[5:]), mark))    # the guard
    b = bytes(x ^ y for x, y in zip(layer(k3, layer(k2, b)), unmark))  # middle, exit
    return b[1:3] == b"\0\0" and digest(b) == b[5:9]
tag = bytes(20) + b"\x5a" * 4 + bytes(485)     # the guard's mark, inside the data
print("untouched cell, exit accepts:", exit_accepts(cell))
print("tagged cell, honest exit accepts:", exit_accepts(cell, tag))
print("tagged cell, colluding exit removes the mark, accepts:", exit_accepts(cell, tag, tag))
```

```text id="tagging-out"
514 byte cell, relay header 11 bytes, room for 498 data bytes
untouched cell, exit accepts: True
tagged cell, honest exit accepts: False
tagged cell, colluding exit removes the mark, accepts: True
```

The 4-byte digest lets a random change pass with probability $2^{-32}$, about 1 in 4.3 billion, so it detects tampering, but it cannot stop an exit that knows the mark and removes it. With tor1, Tor could mitigate tagging (an honest exit destroys the circuit) and could not prevent it.

The cure is a non-malleable layer cipher. **Counter Galois Onion** (CGO), designed by Jean Paul Degabriele, Alessandro Melloni, Jean-Pierre Münch and Martijn Stam (EUROCRYPT 2026) and specified for Tor in proposal 359, is a non-malleable, wide-block onion encryption. Changing any bit of a cell makes everything the later hops decrypt from it unpredictable, so a colluding exit has no pattern to remove. Each cell carries a 16-byte authenticator, tags are chained from cell to cell so a tampered circuit cannot recover, and keys are updated after every cell. The stable Tor release of 12 February 2026 lets clients and relays negotiate CGO; tor1 remains in use with peers that do not support it.

CGO changes the layout of the relay body (Figure 4): the 509 bytes are a 16-byte tag followed by 493 bytes holding a 1-byte command, a 2-byte length, an optional 2-byte stream ID and the data. A DATA cell, which needs the stream ID, holds up to $509 - 16 - 1 - 2 - 2 = 488$ bytes, compared with 498 under tor1.

<Quiz id="q4" />

## Entry guards {#guards}

Suppose an adversary runs a fraction $f$ of the relays a client might choose as its first hop and the same fraction of the exits. If the client picked a fresh first relay for every circuit, each circuit would have hostile relays at both ends with probability $f^2$, and the chance that at least one of $n$ circuits is exposed,

$$
1 - (1 - f^2)^n,
$$

tends to 1 as $n$ grows. With $f = 0.1$ one circuit is exposed with probability 0.01, but after 100 circuits the chance of some exposure is 0.634, and after 1000 it is 0.99996. A daily user would sooner or later be caught.

A long-lived **guard** changes the bet. The client draws its guard once. With probability $1 - f = 0.9$ it is honest, and no circuit can be linked by position while the client keeps it. With probability $f = 0.1$ it is hostile, and a circuit is exposed whenever its exit is hostile too, which over many circuits is nearly certain. The overall risk is

$$
f \bigl(1 - (1 - f)^n\bigr),
$$

which never exceeds $f$, while the risk with fresh choices climbs towards 1. A fixed guard concentrates the risk into one draw instead of spreading it over thousands of circuits, and most clients win that draw. The program in the box computes both curves and checks them against a seeded simulation of 4000 clients.

<details><summary>Full program: fresh entry relays against a fixed guard</summary>

```python title="guards.py"
# Fresh entry relays versus one long-lived guard: the chance that at least one circuit has an
# adversary relay at both ends. Formula, and a seeded simulation of 4000 clients.
import random

f = 0.1                                          # adversary's share of entry and of exit choices
rng = random.Random(2026)                        # seeded, so every run prints the same numbers
CLIENTS = 4000

def bad():
    return rng.random() < f

print("circuits   fresh: formula  simulated   fixed guard: formula  simulated")
for n in (1, 10, 100, 1000):
    fresh = 1 - (1 - f * f) ** n                 # every circuit draws a new entry and exit
    fixed = f * (1 - (1 - f) ** n)               # one entry draw; then n exit draws
    sim_fresh = sum(any(bad() and bad() for _ in range(n)) for _ in range(CLIENTS))
    sim_fixed = sum(bad() and any(bad() for _ in range(n)) for _ in range(CLIENTS))
    print(f"{n:8d}   {fresh:14.4f}  {sim_fresh / CLIENTS:9.4f}   {fixed:20.4f}  {sim_fixed / CLIENTS:9.4f}")
```

```text id="guards-out"
circuits   fresh: formula  simulated   fixed guard: formula  simulated
       1           0.0100     0.0092                 0.0100     0.0107
      10           0.0956     0.0965                 0.0651     0.0650
     100           0.6340     0.6415                 0.1000     0.0983
    1000           1.0000     0.9998                 0.1000     0.1067
```

</details>

Guards answered two attacks of the 2000s. In the predecessor attack of Wright, Adler, Levine and Shields (2004), an adversary whose relays sit on many of one user's circuits notices that one address keeps appearing just before its relays: the user's. In 2006 Lasse Øverlier and Paul Syverson located hidden servers by making a server build circuits until one used the adversary's relay as first hop. Elahi, Bauer, AlSabah, Dingledine and Goldberg analysed the trade-off in 2012.

The current guard specification keeps up to 3 primary guards and uses only one for circuits, the others being fallbacks. A guard sampled into the list stays there for a randomised lifetime based on 120 days, and a guard the client has actually used is kept for at least 60 days.

<Quiz id="q5" />

## Bridges and pluggable transports {#bridges}

The consensus is public, so a censor can download it and block every relay address it lists, as China and Iran do. **Bridges** are relays left out of the public list and handed out a few at a time on request: by email, as QR codes, through Telegram, or from inside Tor Browser through its built-in service, Moat. A censor that learns a bridge's address can block it, so distribution is a matter of rationing addresses.

Deep packet inspection can also recognise Tor's own TLS link traffic by its handshake and packet patterns, even on a fresh address. **Pluggable transports** change how the traffic between client and bridge looks. obfs4 makes it look like random bytes. Snowflake carries it over WebRTC through short-lived volunteer proxies. WebTunnel makes it look like an ordinary HTTPS connection to a web server. meek tunnels it through HTTPS to a large cloud front end, a technique called domain fronting.

Bridges answer address blocking and pluggable transports answer traffic fingerprinting, in a continuing contest with censors that is more engineering than cryptography.

<Quiz id="q6" />

## What the exit can see {#exits}

The exit removes the last layer, so it holds whatever the client sends. If that is plain HTTP, a mail login without TLS or any other unencrypted protocol, the exit's operator can read and change it. In 2007 the Swedish researcher Dan Egerstad ran five exit relays, collected the login details of embassy and government email accounts whose traffic passed through them without encryption, and published 100 of those accounts.

Tor hides who is talking and leaves the content as it was. Content needs end-to-end encryption, such as HTTPS or Signal, and an exit deserves the trust you would give an unknown open Wi-Fi hotspot. Misbehaving exits harm everyone: they damage Tor's reputation, and removing them from the consensus shrinks the pool of exits. Because the destination logs the exit's address as the source, complaints about traffic sent through Tor reach the exit's operator.

## Hiding the server: onion services {#onion-services}

An **onion service**, formerly called a hidden service, hides the server instead of the client: it is reachable only through Tor, and only its operator knows its IP address. Current services are version 3 and use [Ed25519](/eddsa-and-ed25519) keys. They replaced version 2, whose addresses were an 80-bit truncation of the SHA-1 hash of an RSA-1024 key, and Tor removed version 2 in 2021.

## The address is the key {#address}

A v3 address is 56 base32 characters followed by `.onion`. The characters encode 35 bytes, or 280 bits, and since each base32 character carries 5 bits, $280 / 5 = 56$. The 35 bytes are

$$
\mathrm{PUBKEY} \,\|\, \mathrm{CHECKSUM} \,\|\, \mathrm{VERSION},
$$

where PUBKEY is the service's 32-byte Ed25519 public key, VERSION is the byte 0x03, and CHECKSUM is the first 2 bytes of

$$
\begin{aligned}
\mathrm{SHA3\text{-}256}\bigl(&\texttt{".onion checksum"} \,\|\, \\
&\mathrm{PUBKEY} \,\|\, \mathrm{VERSION}\bigr),
\end{aligned}
$$

so $32 + 2 + 1 = 35$. The program takes apart the Tor Project's own onion address, which begins `2gzyxa5i`, using the [SHA3-256](/sha-2-sha-3-and-modern-hashes#sponge) in Python's hashlib.

```python title="onion_address.py"
# Take a v3 onion address apart and check it, with hashlib's SHA3-256.
import base64, hashlib

def checksum(pubkey, version=b"\x03"):
    return hashlib.sha3_256(b".onion checksum" + pubkey + version).digest()[:2]

def split(label):
    raw = base64.b32decode(label.upper())
    return raw, raw[:32], raw[32:34], raw[34:]

addr = "2gzyxa5ihm7nsggfxnu52rck2vv4rvmdlkiu3zzui5du4xyclen53wid.onion"
label = addr.removesuffix(".onion")
raw, key, check, version = split(label)
print(len(label), "characters ->", len(raw), "bytes =", 8 * len(raw), "bits")
print("public key:", key.hex())
print("checksum:", check.hex(), "| version:", version.hex())
print("checksum recomputed:", checksum(key).hex(), "| matches:", checksum(key) == check)
rebuilt = base64.b32encode(key + checksum(key) + b"\x03").decode().lower() + ".onion"
print("address rebuilt from the key alone:", rebuilt == addr)

typo = label[:20] + "q" + label[21:]           # one mistyped character
_, k, c, v = split(typo)
print(f"character 21 changed from {label[20]!r} to 'q', checksum still valid:",
      checksum(k, v) == c)
```

```text id="address-out"
56 characters -> 35 bytes = 280 bits
public key: d1b38b83a83b3ed918c5bb69dd444ad56bc8d5835a914de73447474e5f02591b
checksum: ddd9 | version: 03
checksum recomputed: ddd9 | matches: True
address rebuilt from the key alone: True
character 21 changed from '2' to 'q', checksum still valid: False
```

Nothing stands between the name and the key, so no DNS server, certificate authority or registry is involved: whoever holds the private key owns the name, and a network attacker cannot send a user to a different server without forging Ed25519 signatures under that key. A name of this kind is called **self-authenticating**.

The price is paid in usability. The 2-byte checksum lets a random typo slip through with probability only $2^{-16}$, or 1 in 65,536, as the program's last line shows for one case. A look-alike address, however, is simply the valid address of somebody else's key, and nothing warns the user who follows it. Onion addresses also cannot be looked up or renamed through DNS, so users must get them from a source they trust.

<Quiz id="q7" />

## Introduction and rendezvous {#rendezvous}

Four parties take part: the service, the client, an **introduction point** chosen by the service and a **rendezvous point** chosen by the client. Both points are ordinary relays reached through Tor circuits, so neither side learns the other's address. A connection takes five steps.

1. The service builds circuits to a few relays and asks each to serve as an introduction point. It signs a **descriptor** that lists them and uploads it to several HSDirs, relays that carry the HSDir flag.
2. The client works out where the descriptor is stored from the onion address and the current time period, fetches it through Tor, and checks its signature with a key derived from the address.
3. The client picks a relay as rendezvous point, builds a circuit to it and leaves a one-time **rendezvous cookie** of 20 random bytes in an ESTABLISH_RENDEZVOUS message.
4. The client builds a circuit to one of the introduction points and sends INTRODUCE1. Its encrypted part, readable only by the service, holds the rendezvous point's details, the cookie and the client's ephemeral X25519 key for the hs-ntor handshake. The introduction point passes the message to the service as INTRODUCE2.
5. The service builds a circuit to the rendezvous point and presents the cookie in RENDEZVOUS1. The rendezvous point joins the two circuits, and the handshake completes end to end across the joined path.

The finished path has six relays, three chosen by each side.

![The service on the left and the client on the right, with an HSDir at the top, the introduction point in the middle and the rendezvous point at the bottom. Arrows labelled 1 run from the service to the HSDir and to the introduction point; 2 from the client to the HSDir; 3 from the client to the rendezvous point; 4 from the client to the introduction point, with a dashed arrow onwards to the service; 5 from the service to the rendezvous point. A legend lists the five steps and says the rendezvous point joins the two circuits.](figures/rendezvous.svg)

*Figure 5. Connecting to an onion service. Every arrow is a Tor circuit of its own.*

Meeting at the introduction point would make it carry all of a popular service's traffic, an obvious target whose load would reveal the service's popularity. With a separate rendezvous point, introduction points pass only short "meet me there" messages, and the data spreads over many relays that clients choose.

## Where descriptors are stored {#hsdir}

The HSDirs form a **hash ring**. Each relay with the HSDir flag gets a position on the ring, the service's descriptor gets positions too, and the descriptor is stored on the relays that come just after each of its positions. By default the descriptor has 2 positions, called replicas, and at each one the next 4 HSDirs store it, so $2 \times 4 = 8$ relays hold a copy. A client looking for it picks at random among the first 3 HSDirs after a replica's position.

Both kinds of position change with each time period, which by default lasts 1440 minutes, one day:

$$
\begin{aligned}
\text{relay} &= H(\texttt{node-idx} \,\|\, \mathrm{ID} \,\|\, \\
&\qquad \mathrm{SRV} \,\|\, t \,\|\, \ell),\\
\text{service} &= H(\texttt{store-at-idx} \,\|\, \mathrm{BK} \,\|\, \\
&\qquad r \,\|\, \ell \,\|\, t).
\end{aligned}
$$

Here $H$ is SHA3-256, ID is the relay's Ed25519 identity key, $t$ is the period number, $\ell$ the period length and $r$ the replica number. SRV is the shared random value that the directory authorities generate together each day. BK is the service's **blinded key** for the period, a key derived from the service's public key and the period number. Anyone who knows the onion address can compute it, but without the address it cannot be linked to the service.

Because the SRV is fresh each day and unpredictable in advance, an adversary cannot place relays just after a target's position ahead of time to control or watch its descriptor, and positions it holds today are useless tomorrow. Because the service index uses the blinded key, an HSDir cannot tell which service a descriptor belongs to. v3 descriptors are also encrypted under keys that come from the onion address, and an HSDir that lacks the address cannot read the introduction points.

The program builds a toy ring of 30 relays with these formulas, using made-up identities, shared random values and blinded keys, and lists the HSDirs for two consecutive periods.

<details><summary>Full program: a toy HSDir hash ring over two days</summary>

```python title="hsdir.py"
# A toy HSDir hash ring with the index formulas of rend-spec-v3: which relays store a descriptor?
import hashlib

def H(*parts):
    return hashlib.sha3_256(b"".join(parts)).digest()

def u64(n):
    return n.to_bytes(8, "big")

LENGTH, REPLICAS, SPREAD = 1440, 2, 4            # period in minutes; the default parameters
relays = {f"relay{i:02d}": H(b"toy relay id", bytes([i])) for i in range(30)}

def storing(period):
    srv = H(b"toy shared random value", u64(period))      # changes every period
    blinded = H(b"toy blinded key", u64(period))          # so does the service's blinded key
    ring = sorted((H(b"node-idx", ident, srv, u64(period), u64(LENGTH)), name)
                  for name, ident in relays.items())
    chosen = []
    for replica in range(1, REPLICAS + 1):
        spot = H(b"store-at-idx", blinded, u64(replica), u64(LENGTH), u64(period))
        names = [name for pos, name in ring if pos > spot] + [name for pos, name in ring if pos <= spot]
        chosen += [name for name in names if name not in chosen][:SPREAD]
    return chosen

today, tomorrow = storing(20000), storing(20001)
print("today   :", len(today), "relays:", " ".join(sorted(today)))
print("tomorrow:", len(tomorrow), "relays:", " ".join(sorted(tomorrow)))
print("relays on both lists:", len(set(today) & set(tomorrow)))
```

```text id="hsdir-out"
today   : 8 relays: relay00 relay06 relay08 relay09 relay18 relay22 relay28 relay29
tomorrow: 8 relays: relay01 relay04 relay07 relay09 relay16 relay23 relay24 relay29
relays on both lists: 2
```

</details>

Of the 8 relays holding the descriptor on the first day, only 2 still hold it on the second, by chance, so an adversary placed around the first day's positions must start again.

<Quiz id="q8" />

## A last exercise: the cost of non-malleability {#exercise}

A client uploads a 4,900-byte file through a circuit. How many DATA cells does it need under tor1 and under CGO, how many bytes cross the link to the guard in each case, and what fraction of those bytes is the file?

> [!SOLUTION] Show solution
>
> 1. Under tor1 a DATA cell carries up to 498 bytes. Nine cells carry $9 \times 498 = 4482$ bytes, too few, so the file needs 10 cells.
> 2. Under CGO a DATA cell carries up to 488 bytes. Ten cells carry $10 \times 488 = 4880$ bytes, 20 bytes short, so the file needs 11 cells.
> 3. Every cell is 514 bytes on the link, so the guard link carries
>
>    $$
>    \begin{aligned}
>    10 \times 514 &= 5140 \text{ bytes (tor1)},\\
>    11 \times 514 &= 5654 \text{ bytes (CGO)}.
>    \end{aligned}
>    $$
>
> 4. The file is $4900 / 5140 \approx 95.3\%$ of the tor1 bytes and $4900 / 5654 \approx 86.7\%$ of the CGO bytes. For this file the 10 bytes of data room that CGO gives up in every cell cost a whole extra cell; for long transfers CGO needs about $10 / 488 \approx 2\%$ more cells than tor1.

Everything in this chapter protects the route through the network. Nothing in it stops an adversary who watches traffic enter and leave the network and lines up the timing. The [next chapter](/dining-cryptographers-and-deanonymisation) studies those deanonymisation attacks, and the dining-cryptographers protocol, which hides a sender even from a global observer.

## Sources {#sources}

- Goldschlag, Reed and Syverson, "Hiding Routing Information", Information Hiding Workshop, 1996.
- Dingledine, Mathewson and Syverson, "Tor: The Second-Generation Onion Router", 13th USENIX Security Symposium, 2004.
- Dingledine and Mathewson, "Anonymity Loves Company: Usability and the Network Effect", WEIS 2006.
- Chaum, "Untraceable Electronic Mail, Return Addresses, and Digital Pseudonyms", *Communications of the ACM*, 1981.
- Danezis, Dingledine and Mathewson, "Mixminion: Design of a Type III Anonymous Remailer Protocol", IEEE Symposium on Security and Privacy, 2003.
- The Tor Project, Tor Protocol Specification (tor-spec, dir-spec, guard-spec, path-spec), spec.torproject.org.
- The Tor Project, Tor Rendezvous Specification, Version 3 (rend-spec-v3).
- Mathewson, Tor Proposal 359, "Counter Galois Onion".
- Degabriele, Melloni, Münch and Stam, "Counter Galois Onion (CGO): Fast Non-Malleable Onion Encryption for Tor", EUROCRYPT 2026 (IACR ePrint 2025/583).
- The Tor Project, "Introducing Counter Galois Onion", Tor Blog, 2025, and the stable release notes of 12 February 2026.
- Elahi, Bauer, AlSabah, Dingledine and Goldberg, "Changing of the Guards: A Framework for Understanding and Improving Entry Guard Selection in Tor", ACM WPES 2012.
- Wright, Adler, Levine and Shields, "The Predecessor Attack: An Analysis of a Threat to Anonymous Communications Systems", *ACM TISSEC*, 2004.
- Øverlier and Syverson, "Locating Hidden Servers", IEEE Symposium on Security and Privacy, 2006.
- Langley, Hamburg and Turner, RFC 7748, "Elliptic Curves for Security", 2016.
- Tor Metrics, relays, bridges and estimated daily users, December 2026.
- The Tor Project, "Transparency, Openness, and Our 2023-2024 Financials", Tor Blog.
- eWeek, "Tor Used to Snatch Embassy Passwords", 2007.
