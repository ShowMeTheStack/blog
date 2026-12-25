---
title: "WireGuard: the Noise IK Handshake as a Kernel VPN"
slug: "wireguard"
date: "2026-12-24"
updated: "2026-12-24"
description: "How WireGuard turns the Noise IKpsk2 handshake into a VPN: cryptokey routing, the handshake and transport messages byte by byte, MAC1, MAC2 and stateless cookies against floods, the rekey timers, a comparison with IPsec and OpenVPN, and where WireGuard and Noise run today."
tags: [cryptography, wireguard, noise, vpn, cryptokey-routing, dos-cookies, blake2s, x25519, ipsec, openvpn]
series: "cryptography"
series_order: 50
teaches: [crypto-wireguard-design, crypto-cryptokey-routing, crypto-wireguard-handshake, crypto-wireguard-messages, crypto-wireguard-cookies, crypto-wireguard-timers, crypto-vpn-comparison, crypto-mesh-vpn, crypto-noise-deployments]
mentions: [crypto-noise-ik, crypto-noise-psk-modifier, crypto-x25519, crypto-chacha20-poly1305, crypto-xchacha20-poly1305, crypto-blake2s, crypto-hkdf, crypto-forward-secrecy, crypto-ipsec, crypto-ikev2, crypto-tls13-key-update, crypto-quic-retry]
prerequisites: [the-noise-protocol-framework, diffie-hellman-and-ecdh, aes-gcm-and-chacha20-poly1305, macs-and-hmac, sha-2-sha-3-and-modern-hashes]
merged_from: []
---

A virtual private network (VPN) lets machines on an untrusted network talk as if they shared one private network. WireGuard does this with remarkably little machinery. Its handshake is the Noise IK pattern from [the previous chapter](/the-noise-protocol-framework), extended with a pre-shared key and fixed so that nothing is chosen at run time. Around that handshake it adds a stateless cookie exchange that protects a busy server from floods of handshake attempts, and it runs as a network interface inside the operating system kernel. Jason A. Donenfeld presented the design at NDSS 2017.

The chapter follows a packet from the table that decides which peer it belongs to, through the handshake and the transport format, to the defences against denial of service and the timers that replace keys. It then compares WireGuard with IPsec and OpenVPN and looks at where WireGuard and the Noise framework are deployed.

**Prerequisites:** [Noise handshake patterns and the psk modifiers](/the-noise-protocol-framework), [X25519](/diffie-hellman-and-ecdh#x25519), [ChaCha20-Poly1305](/aes-gcm-and-chacha20-poly1305#construction) and [XChaCha20](/aes-gcm-and-chacha20-poly1305#xchacha20), [HKDF](/macs-and-hmac#hkdf) and [BLAKE2](/sha-2-sha-3-and-modern-hashes#blake2).

## A VPN with one fixed cipher suite {#fixed-suite}

WireGuard is a layer-3 VPN. It carries whole IP packets inside UDP datagrams, and the operating system sees it as one more network interface, such as `wg0`, with an address and routes like any other interface. It was merged into the mainline Linux kernel for release 5.6, published on 29 March 2020. Windows has a kernel driver, WireGuardNT, announced in 2021. On macOS the WireGuard app runs a user-space implementation written in Go (wireguard-go), and many home and office routers ship WireGuard as well.

Most security protocols begin by negotiating which algorithms to use. WireGuard has exactly one choice for every job:

| Job | Primitive |
|---|---|
| Key agreement | X25519 |
| Encrypting packets | ChaCha20-Poly1305 |
| Encrypting cookies | XChaCha20-Poly1305 |
| Hashing and keyed MACs | BLAKE2s |
| Key derivation | HKDF built on HMAC-BLAKE2s |
| Handshake pattern | Noise IKpsk2 |

Nothing in this table is negotiated. Two peers never exchange lists of supported algorithms, so an attacker has no list to tamper with, no rarely used option can hide an old bug, and there is no negotiation code to get wrong. The cost is that changing a primitive, for example to add a post-quantum key exchange, would mean defining a new protocol version and moving every peer to it. Every handshake hashes the identifier string `WireGuard v1 zx2c4 Jason@zx2c4.com`, and that string still says version 1.

## Cryptokey routing {#cryptokey-routing}

A VPN must answer two questions for every packet: which peer should this outgoing packet be encrypted for, and is this incoming packet allowed to come from the peer that sent it? IPsec answers them with two separate databases, a security policy database (SPD) that says which traffic must be protected and a security association database (SAD) that holds the keys, and keeping the two consistent is a well-known source of configuration mistakes. WireGuard answers both questions with one table.

A peer's identity is its X25519 public key, a 32-byte string. The configuration lists, for each peer, its public key and a set of address ranges in CIDR notation, called the peer's **allowed IPs**. The table is used in both directions:

- **Sending.** WireGuard looks up the destination address of the outgoing IP packet. The peer whose allowed IPs contain it is the peer to encrypt for, with that peer's current session key.
- **Receiving.** A packet that decrypts correctly under a peer's session key came from that peer, since only the two ends hold the key. WireGuard then looks up the source address of the decrypted inner packet, and if that address does not belong to the same peer, it drops the packet.

> [!DEFINITION] Cryptokey routing
> The peer table is a map $\Pi$ from X25519 public keys to sets of address prefixes. For an address $a$, $\mathrm{lpm}(a)$ is the peer that owns the longest prefix containing $a$ among all prefixes in $\bigcup_P \Pi(P)$; it is undefined when no prefix contains $a$.
>
> - **Outbound:** a packet with destination $d$ is encrypted for the peer $\mathrm{lpm}(d)$. If no prefix contains $d$, the packet is not sent into the tunnel.
> - **Inbound:** a packet that authenticates under the session key of peer $P$ and carries inner source address $a$ is accepted if and only if some prefix contains $a$ and $\mathrm{lpm}(a) = P$.

The inbound rule has a strong consequence. An authenticated packet can never carry a source address that its peer is not allowed to use, so a firewall rule that admits the address of the laptop really admits whoever holds the laptop's private key. Routing and authentication have become the same lookup, and the whole security policy of an interface is its list of keys with their allowed IPs.

The program below builds the table for a small hub with three peers. The laptop and the phone each own one address (`/32` prefixes), and an office gateway owns the whole VPN subnet (a `/24` range that contains both of those addresses) plus its own LAN. Real configuration files hold base64 public keys where the program has short names.

```python title="cryptokey.py"
# Cryptokey routing on a toy peer table (for learning; real systems use a vetted library).
from ipaddress import ip_address, ip_network

CONF = """[Peer]
PublicKey = laptop
AllowedIPs = 10.0.0.2/32
[Peer]
PublicKey = phone
AllowedIPs = 10.0.0.3/32
[Peer]
PublicKey = office
AllowedIPs = 10.0.0.0/24, 192.168.50.0/24"""
table, key = [], None
for line in CONF.splitlines():
    if line.startswith("PublicKey"):
        key = line.split("= ")[1]
    elif line.startswith("AllowedIPs"):
        table += [(ip_network(n), key) for n in line.split("= ")[1].split(", ")]

def lpm(addr):                     # the peer owning the longest matching prefix
    hits = [(net.prefixlen, k) for net, k in table if ip_address(addr) in net]
    return max(hits)[1] if hits else None

for peer, src in [("laptop", "10.0.0.2"), ("office", "192.168.50.7"),
                  ("laptop", "10.0.0.3"), ("office", "10.0.0.2"), ("phone", "203.0.113.5")]:
    print(f"in  from {peer:6} src {src:13} ->", "accept" if lpm(src) == peer else "drop")
for dst in ["10.0.0.3", "10.0.0.9", "192.168.50.20", "198.51.100.1"]:
    print(f"out to {dst:13} ->", lpm(dst) or "no peer, not sent into the tunnel")
```

```text id="cryptokey-out"
in  from laptop src 10.0.0.2      -> accept
in  from office src 192.168.50.7  -> accept
in  from laptop src 10.0.0.3      -> drop
in  from office src 10.0.0.2      -> drop
in  from phone  src 203.0.113.5   -> drop
out to 10.0.0.3      -> phone
out to 10.0.0.9      -> office
out to 192.168.50.20 -> office
out to 198.51.100.1  -> no peer, not sent into the tunnel
```

The third line is the laptop trying to send with the phone's address, and it is refused. The fourth line is subtler. The office's `/24` range contains the laptop's address, yet the office's packet from that address is dropped, because the laptop owns a longer prefix for it. When allowed IPs overlap, the longest prefix wins in both directions, and a peer can be refused an address inside its own shorter range. The Linux implementation keeps all prefixes of all peers in one longest-prefix-match trie, which gives exactly this behaviour.

![A table at the top lists three peers of a hub, each with its public key and allowed IPs: the laptop and the phone own one address each, and the office owns the whole VPN subnet and its LAN. Below, two flows. Inbound: a packet that decrypts under the laptop's key carries the phone's address as inner source; the longest match is the phone, which differs from the laptop, so the packet is dropped. Outbound: a packet to another address of the subnet matches only the office's range, so it is encrypted for the office.](figures/cryptokey.svg)

*Figure 1. One table answers both questions: which key to encrypt for, and whether a decrypted packet's source address belongs to its sender.*

Each peer entry may also hold an **endpoint**, the IP address and UDP port to which packets for that peer are sent. Whenever an authenticated packet arrives from a different address, WireGuard updates the endpoint to that address. A phone that moves from Wi-Fi to mobile data therefore keeps its tunnel without a new handshake. This behaviour is called a floating endpoint, or roaming.

<Quiz id="q1" />

## From Noise IK to the WireGuard handshake {#handshake}

In the Noise IK pattern the initiator already knows the responder's static public key, and it sends its own static key, encrypted, in the first message. With the psk2 modifier, the pattern reads

$$
\begin{aligned}
&\leftarrow\ s\\
&\ \ \ldots\\
&\rightarrow\ e,\ es,\ s,\ ss\\
&\leftarrow\ e,\ ee,\ se,\ psk
\end{aligned}
$$

The psk2 modifier puts the token psk at the end of the second message, and, as with every psk modifier, each e token then also mixes the ephemeral public key into the chaining key. WireGuard takes this pattern and adds these customisations:

1. **A fixed protocol name.** The name is `Noise_IKpsk2_25519_ChaChaPoly_BLAKE2s`, 37 bytes long. That is longer than the 32-byte hash output, so by Noise's rule the name is hashed to give the starting chaining key and hash.
2. **A prologue.** The identifier string, 34 bytes, is mixed into the handshake hash, so a transcript can never be confused with one of a different protocol that uses the same Noise pattern.
3. **Indices.** Each side picks a random 4-byte sender index. The response carries both indices, and every transport packet carries the receiver's index, so the receiver finds the right session with one lookup.
4. **MAC1 and MAC2.** Two 16-byte fields at the end of every handshake message, outside Noise, which the section on [floods](#cookies) explains.
5. **A timestamp payload.** The first message encrypts the current time in TAI64N format.
6. **An optional pre-shared key.** A per-peer 32-byte secret, all zeros when the administrator sets none.
7. **Transport keys from Noise's Split.** One HKDF on the final chaining key $ck$ gives the two directional keys, $(T_{A\to B},\ T_{B\to A}) = \mathrm{HKDF}_2(ck,\ \text{empty})$.

The initiator's side of the first message is short enough to read in full. Each Noise token becomes one or two lines, with BLAKE2s as `HASH`, HKDF as `KDF` and ChaCha20-Poly1305 as `aead`:

```python id="wg-initiation"
def initiation(s_i, S_r, e_i, index, stamp, cookie=None):
    ck, h = start(S_r)
    E_i = pub(e_i)
    msg = b"\x01\x00\x00\x00" + index.to_bytes(4, "little") + E_i
    h = HASH(h + E_i)
    ck, = KDF(ck, E_i, 1)                           # token e
    ck, k = KDF(ck, dh(e_i, S_r), 2)                # token es
    enc_s = aead(k, 0, pub(s_i), h)                 # token s
    h = HASH(h + enc_s)
    ck, k = KDF(ck, dh(s_i, S_r), 2)                # token ss
    enc_t = aead(k, 0, stamp, h)                    # payload: TAI64N time
    h = HASH(h + enc_t)
    msg += enc_s + enc_t
    msg += mac1(S_r, msg)
    msg += MAC(cookie, msg) if cookie else bytes(16)   # MAC2
    return msg, (ck, h)
```

Here `start` hashes the protocol name, then the prologue and the responder's static key, as the pre-message `← s` requires. The token e sends the ephemeral public key in the clear. The token es runs Diffie-Hellman between the initiator's fresh ephemeral private key and the responder's long-term public key, and the result keys the encryption of the initiator's own public key. After ss, the static-static value, a further key encrypts the timestamp. The responder runs the same steps with its own private key and so learns who is calling before it sends anything back.

> [!DEFINITION] TAI64N timestamp
> Twelve bytes: an 8-byte big-endian TAI64 label (the count of seconds, offset by $2^{62}$) followed by a 4-byte big-endian count of nanoseconds.

The timestamp stops replays of whole handshakes. The responder remembers, for each peer, the greatest timestamp it has accepted and drops any initiation whose timestamp is not larger. Without this check, an attacker could resend a recorded initiation and make the responder start a fresh session, throwing away the keys in use. The rule also explains a common misconfiguration. If two machines share one static key, each one's initiations look old whenever the other's clock is ahead, and the responder keeps moving the endpoint between them.

The pre-shared key is mixed in by psk, the last token of the response. It changes the keys but not a single field or length of the messages. Its purpose is a hedge. If X25519 were ever broken, for example by a large quantum computer running [Shor's algorithm](/what-shor-breaks#curves), recorded handshakes would still be protected as long as the pre-shared key stayed secret. If nobody sets a pre-shared key, it stays all zeros and adds no secrecy.

> [!DEEPER] Going deeper
> The first message is authenticated only by the static-static value ss. An attacker who has stolen either static private key can therefore forge an initiation that carries a timestamp far in the future, after which the responder refuses the genuine initiator's handshakes until real time catches up. The WireGuard paper argues that this is not key-compromise impersonation in the usual sense, because an attacker who holds only the responder's static key cannot compute the se value, which needs the initiator's static private key, so it cannot finish the handshake as the initiator. An attacker who holds the initiator's own static key can already impersonate it fully. The forged timestamp is a denial-of-service lever that a stolen key provides.

<Quiz id="q2" />

## The messages byte by byte {#messages}

Every WireGuard message begins with a 1-byte type and three reserved zero bytes. The two handshake messages are laid out as follows, with each encrypted field followed by its 16-byte Poly1305 tag:

| Field | Initiation (type 1) | Response (type 2) |
|---|---|---|
| Type and reserved | 1 + 3 | 1 + 3 |
| Sender index | 4 | 4 |
| Receiver index | | 4 |
| Ephemeral public key | 32 | 32 |
| Encrypted static key | 32 + 16 = 48 | |
| Encrypted timestamp | 12 + 16 = 28 | |
| Encrypted empty payload | | 0 + 16 = 16 |
| MAC1 | 16 | 16 |
| MAC2 | 16 | 16 |

The totals are

$$
\begin{aligned}
1 + 3 + 4 + 32 + 48 + 28 + 16 + 16 &= 148,\\
1 + 3 + 4 + 4 + 32 + 16 + 16 + 16 &= 92.
\end{aligned}
$$

The response carries tokens e, ee, se and psk and an encrypted empty payload, whose tag proves to the initiator that the responder derived the same keys. Stripping WireGuard's framing recovers plain Noise IK. Removing the type, reserved bytes, index and the two MACs takes 40 bytes off the initiation and leaves 108; replacing the 28-byte encrypted timestamp by the 16-byte tag of an empty payload gives 96 bytes, the size of the first Noise IK message. The response loses 44 bytes and keeps 48, which is an ephemeral key plus one tag.

![Three horizontal byte bars drawn to the same scale. The initiation bar of 148 bytes is split into header 8, ephemeral 32, encrypted static 48, encrypted timestamp 28, MAC1 16 and MAC2 16. The response bar of 92 bytes is split into header 12, ephemeral 32, encrypted empty 16, MAC1 16 and MAC2 16. The cookie reply bar of 64 bytes is split into header 8, nonce 24 and encrypted cookie 32.](figures/layouts.svg)

*Figure 2. The three handshake messages to scale. The header counts the type, the reserved bytes and the indices.*

After the handshake, data travels in transport messages of type 4: the 4-byte header, the 4-byte receiver index, an 8-byte counter and the ChaCha20-Poly1305 ciphertext of the inner IP packet, padded with zeros to a multiple of 16 bytes. Each direction has its own counter, which starts at 0 and goes up by one per packet. The AEAD nonce is 96 bits: four zero bytes followed by the counter as a 64-bit little-endian number. Because the counter travels in every packet, the receiver can decrypt packets that UDP delivers out of order, and it rejects a counter it has already seen.

The program below runs a whole handshake between toy peers Alice and Bob, using the helper modules in the box after it, and then sends two packets. The keys come from fixed labels so that every run prints the same lines.

```python title="handshake.py"
# A full WireGuard handshake and two data packets between toy peers Alice
# and Bob (for learning; real systems use a vetted library).
from wg import selftest, seed, pub, tai64n
from wgshake import (CK0, initiation, consume_initiation, response,
                     consume_response, split, transport, open_transport)

print(selftest())
print("chaining key starts", CK0.hex()[:8])        # published: 60e26dae...
s_a, e_a, s_b, e_b = (seed(n) for n in ("a-static", "a-eph", "b-static", "b-eph"))
psk = bytes(32)                                    # no pre-shared key: zeros
m1, st_a = initiation(s_a, pub(s_b), e_a, 1, tai64n(1798070400, 0))
S_a, stamp, idx_a, E_a, st_b = consume_initiation(s_b, m1)
print("initiation", len(m1), "bytes, Bob learns Alice:", S_a == pub(s_a))
m2, ck_b = response(e_b, S_a, E_a, 2, idx_a, psk, st_b)
ck_a = consume_response(s_a, e_a, psk, m2, st_a)
print("response", len(m2), "bytes")
a_send, a_recv = split(ck_a)
b_recv, b_send = split(ck_b)
print("transport keys agree:", (a_send, a_recv) == (b_recv, b_send))
for n, text in enumerate([b"ping from Alice", b"another ping"]):
    pkt = transport(a_send, n, m2[4:8], text)
    counter, plain = open_transport(b_recv, pkt)
    print("packet", len(pkt), "bytes, nonce", (bytes(4) + pkt[8:16]).hex(), plain)
replay = consume_initiation(s_b, m1)[1]
print("replayed initiation accepted:", replay > stamp)
```

```text id="handshake-out"
RFC 7748, RFC 8439, HChaCha20 and BLAKE2s vectors pass
chaining key starts 60e26dae
initiation 148 bytes, Bob learns Alice: True
response 92 bytes
transport keys agree: True
packet 48 bytes, nonce 000000000000000000000000 b'ping from Alice\x00'
packet 48 bytes, nonce 000000000100000000000000 b'another ping\x00\x00\x00\x00'
replayed initiation accepted: False
```

The first line confirms the toy primitives against published test vectors, and the second matches the starting chaining key that independent WireGuard implementations hard-code, so the protocol name is right to the byte. The messages have the sizes of the table. A 15-byte ping is padded to 16 bytes, so each transport packet is 16 bytes of header, 16 of ciphertext and a 16-byte tag. In the second nonce the counter value 1 sits in byte 4, the first byte after the zeros, because the counter is little-endian. The last line is the timestamp rule at work: the recorded initiation decrypts correctly, but its timestamp is not newer than the one Bob already holds, so he ignores it.

<details><summary>Full program: the toy primitives and the handshake module</summary>

```python title="wg.py"
# Toy WireGuard primitives, written for learning from RFC 7748 (X25519),
# RFC 8439 (ChaCha20-Poly1305), the XChaCha20 draft and the WireGuard
# protocol page. Real systems use a vetted library.
import hashlib
import hmac
import struct

M32, P = 0xFFFFFFFF, 2**255 - 19


def x25519(k, u):                          # Montgomery ladder, RFC 7748
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    k, u = int.from_bytes(k, "little"), int.from_bytes(u, "little") % 2**255
    x2, z2, x3, z3 = 1, 0, u, 1
    for t in reversed(range(255)):
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
        a, b, c, d = x2 + z2, x2 - z2, x3 + z3, x3 - z3
        aa, bb, da, cb = a * a, b * b, d * a, c * b
        x3, z3 = (da + cb) ** 2 % P, u * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, (aa - bb) * (aa + 121665 * (aa - bb)) % P
        if (k >> t) & 1:
            x2, z2, x3, z3 = x3, z3, x2, z2
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def pub(k):
    return x25519(k, (9).to_bytes(32, "little"))


def _rounds(s):                            # 20 ChaCha rounds on 16 words
    def qr(a, b, c, d):
        for x, y, z, r in ((a, b, d, 16), (c, d, b, 12), (a, b, d, 8), (c, d, b, 7)):
            s[x] = (s[x] + s[y]) & M32
            s[z] ^= s[x]
            s[z] = ((s[z] << r) | (s[z] >> (32 - r))) & M32
    for _ in range(10):
        qr(0, 4, 8, 12), qr(1, 5, 9, 13), qr(2, 6, 10, 14), qr(3, 7, 11, 15)
        qr(0, 5, 10, 15), qr(1, 6, 11, 12), qr(2, 7, 8, 13), qr(3, 4, 9, 14)
    return s


def _state(key, tail):
    return list(struct.unpack("<4L", b"expand 32-byte k") + struct.unpack("<8L", key)) + tail


def chacha_block(key, counter, nonce):
    s = _state(key, [counter] + list(struct.unpack("<3L", nonce)))
    return struct.pack("<16L", *((x + y) & M32 for x, y in zip(_rounds(s[:]), s)))


def hchacha(key, nonce16):                 # the XChaCha20 subkey
    w = _rounds(_state(key, list(struct.unpack("<4L", nonce16))))
    return struct.pack("<8L", *(w[0:4] + w[12:16]))


def _stream(key, nonce, data):
    ks = b"".join(chacha_block(key, 1 + i, nonce) for i in range((len(data) + 63) // 64))
    return bytes(a ^ b for a, b in zip(data, ks))


def _poly(key, msg):
    r = int.from_bytes(key[:16], "little") & int("0ffffffc0ffffffc0ffffffc0fffffff", 16)
    acc = 0
    for i in range(0, len(msg), 16):
        acc = (acc + int.from_bytes(msg[i:i + 16] + b"\x01", "little")) * r % (2**130 - 5)
    return ((acc + int.from_bytes(key[16:32], "little")) % 2**128).to_bytes(16, "little")


def _tag(key, nonce, ct, ad):
    pad = lambda x: bytes(-len(x) % 16)
    data = ad + pad(ad) + ct + pad(ct) + struct.pack("<QQ", len(ad), len(ct))
    return _poly(chacha_block(key, 0, nonce)[:32], data)


def seal(key, nonce, pt, ad):              # ChaCha20-Poly1305, RFC 8439
    ct = _stream(key, nonce, pt)
    return ct + _tag(key, nonce, ct, ad)


def unseal(key, nonce, box, ad):
    ct, tag = box[:-16], box[-16:]
    if not hmac.compare_digest(tag, _tag(key, nonce, ct, ad)):
        raise ValueError("authentication failed")
    return _stream(key, nonce, ct)


def nonce(counter):                        # 4 zero bytes, 64-bit little-endian counter
    return bytes(4) + counter.to_bytes(8, "little")


def aead(key, counter, pt, ad):
    return seal(key, nonce(counter), pt, ad)


def aead_open(key, counter, box, ad):
    return unseal(key, nonce(counter), box, ad)


def xaead(key, n24, pt, ad):               # XChaCha20-Poly1305
    return seal(hchacha(key, n24[:16]), bytes(4) + n24[16:], pt, ad)


def xaead_open(key, n24, box, ad):
    return unseal(hchacha(key, n24[:16]), bytes(4) + n24[16:], box, ad)


def HASH(x):                               # BLAKE2s-256
    return hashlib.blake2s(x).digest()


def MAC(key, x):                           # keyed BLAKE2s, 16-byte output
    return hashlib.blake2s(x, digest_size=16, key=key).digest()


def KDF(ck, data, n):                      # HKDF with HMAC-BLAKE2s, n outputs
    t0, out, t = hmac.new(ck, data, hashlib.blake2s).digest(), [], b""
    for i in range(1, n + 1):
        t = hmac.new(t0, t + bytes([i]), hashlib.blake2s).digest()
        out.append(t)
    return out


def tai64n(seconds, nanos):                # 8-byte TAI64 label, 4-byte nanoseconds
    return struct.pack(">QL", 2**62 + seconds, nanos)


def seed(label):                           # deterministic toy keys, so runs repeat
    return HASH(label.encode())


def selftest():
    h = bytes.fromhex
    assert x25519(h("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"),
                  h("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c")) == \
        h("c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552")       # RFC 7748, 5.2
    pt = (b"Ladies and Gentlemen of the class of '99: If I could offer you only one tip "
          b"for the future, sunscreen would be it.")
    box = seal(bytes(range(0x80, 0xA0)), h("070000004041424344454647"), pt, h("50515253c0c1c2c3c4c5c6c7"))
    assert box[-16:] == h("1ae10b594f09e26a7e902ecbd0600691")                     # RFC 8439, 2.8.2
    assert hchacha(bytes(range(32)), h("000000090000004a0000000031415927")) == \
        h("82413b4227b27bfed30e42508a877d73a0f9e4d58a74a853c12ec41326d3ecdc")      # XChaCha draft, 2.2.1
    assert HASH(b"abc").hex().startswith("508c5e8c327c14e2")                        # RFC 7693, appendix B
    return "RFC 7748, RFC 8439, HChaCha20 and BLAKE2s vectors pass"
```

```python title="wgshake.py"
# The WireGuard handshake (Noise_IKpsk2_25519_ChaChaPoly_BLAKE2s), the cookie
# reply and transport packets, written for learning from the WireGuard
# protocol page. Real systems use a vetted library.
import hmac
from wg import HASH, MAC, KDF, aead, aead_open, xaead, x25519 as dh, pub

CONSTRUCTION = b"Noise_IKpsk2_25519_ChaChaPoly_BLAKE2s"
IDENTIFIER = b"WireGuard v1 zx2c4 Jason@zx2c4.com"
CK0 = HASH(CONSTRUCTION)


def start(S_r):                     # both sides start from the same ck and h
    return CK0, HASH(HASH(CK0 + IDENTIFIER) + S_r)


def mac1(S, body):                  # keyed with the recipient's public key
    return MAC(HASH(b"mac1----" + S), body)


def initiation(s_i, S_r, e_i, index, stamp, cookie=None):
    ck, h = start(S_r)
    E_i = pub(e_i)
    msg = b"\x01\x00\x00\x00" + index.to_bytes(4, "little") + E_i
    h = HASH(h + E_i)
    ck, = KDF(ck, E_i, 1)                           # token e
    ck, k = KDF(ck, dh(e_i, S_r), 2)                # token es
    enc_s = aead(k, 0, pub(s_i), h)                 # token s
    h = HASH(h + enc_s)
    ck, k = KDF(ck, dh(s_i, S_r), 2)                # token ss
    enc_t = aead(k, 0, stamp, h)                    # payload: TAI64N time
    h = HASH(h + enc_t)
    msg += enc_s + enc_t
    msg += mac1(S_r, msg)
    msg += MAC(cookie, msg) if cookie else bytes(16)   # MAC2
    return msg, (ck, h)


def consume_initiation(s_r, msg):
    S_r = pub(s_r)
    if not hmac.compare_digest(msg[116:132], mac1(S_r, msg[:116])):
        raise ValueError("bad MAC1: drop silently")
    ck, h = start(S_r)
    E_i = msg[8:40]
    h = HASH(h + E_i)
    ck, = KDF(ck, E_i, 1)
    ck, k = KDF(ck, dh(s_r, E_i), 2)
    S_i = aead_open(k, 0, msg[40:88], h)
    h = HASH(h + msg[40:88])
    ck, k = KDF(ck, dh(s_r, S_i), 2)
    stamp = aead_open(k, 0, msg[88:116], h)
    h = HASH(h + msg[88:116])
    return S_i, stamp, msg[4:8], E_i, (ck, h)


def _response_keys(ck, h, E_r, ee, se, psk):
    h = HASH(h + E_r)
    ck, = KDF(ck, E_r, 1)                           # token e
    ck, = KDF(ck, ee, 1)                            # token ee
    ck, = KDF(ck, se, 1)                            # token se
    ck, t, k = KDF(ck, psk, 3)                      # token psk
    return ck, HASH(h + t), k


def response(e_r, S_i, E_i, index, receiver, psk, state):
    E_r = pub(e_r)
    ck, h, k = _response_keys(*state, E_r, dh(e_r, E_i), dh(e_r, S_i), psk)
    msg = b"\x02\x00\x00\x00" + index.to_bytes(4, "little") + receiver + E_r
    msg += aead(k, 0, b"", h)                       # empty payload: key confirmation
    msg += mac1(S_i, msg) + bytes(16)
    return msg, ck


def consume_response(s_i, e_i, psk, msg, state):
    if not hmac.compare_digest(msg[60:76], mac1(pub(s_i), msg[:60])):
        raise ValueError("bad MAC1: drop silently")
    E_r = msg[12:44]
    ck, h, k = _response_keys(*state, E_r, dh(e_i, E_r), dh(s_i, E_r), psk)
    aead_open(k, 0, msg[44:60], h)                  # raises if the keys differ
    return ck


def split(ck):                      # initiator: (send, receive); responder: (receive, send)
    return KDF(ck, b"", 2)


def transport(key, counter, receiver, packet):
    padded = packet + bytes(-len(packet) % 16)
    head = b"\x04\x00\x00\x00" + receiver + counter.to_bytes(8, "little")
    return head + aead(key, counter, padded, b"")


def open_transport(key, msg):
    counter = int.from_bytes(msg[8:16], "little")
    return counter, aead_open(key, counter, msg[16:], b"")


def cookie_reply(S_r, receiver, n24, cookie, mac1_seen):
    key = HASH(b"cookie--" + S_r)
    return b"\x03\x00\x00\x00" + receiver + n24 + xaead(key, n24, cookie, mac1_seen)
```

</details>

<Quiz id="q3" />

## Surviving a flood of handshake messages {#cookies}

A responder cannot tell who sent an initiation without doing elliptic-curve work. It needs the es value before it can decrypt the initiator's static key, and the ss value before it can check the timestamp: two X25519 scalar multiplications per packet, of which the static-static one can be computed once per peer and cached, as the WireGuard paper and the Linux code do. An attacker who sends initiations from forged source addresses could keep a server's processors busy with this work and never complete a handshake. WireGuard defends in two layers, both carried in the two MAC fields.

**MAC1, the cheap filter.** Every handshake message ends with

$$
\begin{aligned}
k_1 &= \mathrm{BLAKE2s}(\texttt{"mac1----"} \,\|\, S_R),\\
\mathrm{MAC1} &= \mathrm{BLAKE2s}_{k_1}(\text{msg up to MAC1}),
\end{aligned}
$$

a 16-byte keyed BLAKE2s whose key comes from the recipient's static public key $S_R$: $S_B$ for an initiation sent to Bob, $S_A$ for the response sent back to Alice. The recipient checks MAC1 before any Diffie-Hellman operation, at the cost of one hash. A sender who does not know the recipient's public key cannot produce a valid MAC1, and WireGuard answers such packets with nothing at all, so a scan of the port sees no service there. The price is a small leak: an observer with a list of candidate public keys can test which of them a captured message's MAC1 was computed for, which slightly weakens Noise IK's protection of the responder's identity.

**MAC2 and the cookie, under load.** MAC1 stops strangers, but an attacker who knows the server's public key passes it. When the server is under load, it therefore asks for a second proof. Linux counts a responder as under load when its queue of pending handshake messages holds at least $4096/8 = 512$ entries, and it keeps the flag for 1 second afterwards. Under load, a message with a valid MAC1 but an invalid MAC2 is not processed. The responder instead sends a cookie reply and forgets the message. The rule applies to initiations and responses alike.

The cookie is a MAC of the sender's address under a secret that the responder replaces with a fresh random value $R$ every 2 minutes:

$$
\begin{aligned}
\tau &= \mathrm{MAC}(R,\ \text{IP} \,\|\, \text{port}),\\
\mathrm{MAC2} &= \mathrm{BLAKE2s}_{\tau}(\text{msg up to MAC2}),
\end{aligned}
$$

where IP and port are the source address and UDP source port of the packet being answered. A message sent without a cookie carries 16 zero bytes as MAC2. The cookie reply has type 3, three reserved bytes, the 4-byte receiver index, a 24-byte random nonce and the cookie encrypted with XChaCha20-Poly1305 ($16 + 16 = 32$ bytes), in total

$$1 + 3 + 4 + 24 + 32 = 64 \text{ bytes}.$$

That is smaller than either handshake message, so an attacker cannot use a WireGuard server to amplify traffic toward a victim. The encryption key is $\mathrm{BLAKE2s}(\texttt{"cookie--"} \,\|\, S_{\text{responder}})$, and the associated data is the MAC1 of the message that triggered the reply, which binds each reply to one specific message. The WireGuard paper argues that the responder's public key is secret enough for this purpose, since a blind flooder usually lacks it. Public keys are not secrets in general, so the encryption is a defence against casual attackers and not a confidentiality guarantee.

A valid MAC2 proves that the sender recently received a packet at the address and port it claims, since only a machine at that address could have read the cookie. An attacker who forges source addresses never sees the replies and cannot produce MAC2. The responder still stores nothing per sender: to check MAC2 it recomputes $\tau$ from its current secret and the packet's source address. When an initiator receives a cookie reply, it does not resend at once. It stores the cookie and sends its next initiation, with MAC2 filled in, when its 5-second retry timer fires.

![A ladder diagram between Alice on the left and Bob on the right. Alice sends an initiation with her ephemeral key, her sealed static key and time, MAC1 and an all-zero MAC2. Bob is under load and finds MAC2 invalid, so he answers with a dashed cookie reply carrying a nonce and the sealed cookie. Alice keeps the cookie, waits 5 s and sends a new initiation with a valid MAC2. Bob checks MAC2, runs the handshake and sends the response with his ephemeral key, a sealed empty payload, MAC1 and MAC2. Both derive transport keys with Split, and transport data flows in both directions.](figures/ladder.svg)

*Figure 3. The handshake with the optional cookie round (dashed), which happens only when the responder is under load.*

The program below plays the exchange. Carol's key stands in for a sender who does not know Bob's public key.

```python title="cookie.py"
# MAC1, MAC2 and the stateless cookie (for learning; real systems use a vetted library).
from ipaddress import ip_address
from wg import HASH, MAC, seed, pub, tai64n, xaead_open
from wgshake import initiation, mac1, cookie_reply

s_a, S_b = seed("a-static"), pub(seed("b-static"))
m1, _ = initiation(s_a, S_b, seed("a-eph"), 1, tai64n(1798070400, 0))
print("MAC1 under Bob's key:  ", mac1(S_b, m1[:116]) == m1[116:132])
print("MAC1 under Carol's key:", mac1(pub(seed("c-static")), m1[:116]) == m1[116:132])

def cookie(secret, ip, port):       # tau, recomputed on demand: no state per sender
    return MAC(secret, ip_address(ip).packed + port.to_bytes(2, "big"))

def mac2_ok(secret, src, msg):
    return MAC(cookie(secret, *src), msg[:132]) == msg[132:148]

R, alice = seed("Bob's secret, minutes 0-2"), ("192.0.2.10", 51820)
print("under load, MAC2 valid:", mac2_ok(R, alice, m1))
reply = cookie_reply(S_b, m1[4:8], seed("nonce")[:24], cookie(R, *alice), m1[116:132])
print("cookie reply:", len(reply), "bytes, answering", len(m1))
tau = xaead_open(HASH(b"cookie--" + S_b), reply[8:32], reply[32:], m1[116:132])
m1b, _ = initiation(s_a, S_b, seed("a-eph-2"), 1, tai64n(1798070405, 0), cookie=tau)
print("retry, MAC2 valid:", mac2_ok(R, alice, m1b))
print("retry from a spoofed address:", mac2_ok(R, ("198.51.100.66", 51820), m1b))
print("retry after the secret changes:", mac2_ok(seed("Bob's secret, minutes 2-4"), alice, m1b))
```

```text id="cookie-out"
MAC1 under Bob's key:   True
MAC1 under Carol's key: False
under load, MAC2 valid: False
cookie reply: 64 bytes, answering 148
retry, MAC2 valid: True
retry from a spoofed address: False
retry after the secret changes: False
```

The idea of demanding cheap evidence before doing expensive cryptography is older than WireGuard. IKEv2 has cookies, DTLS has the HelloVerifyRequest message, and QUIC has Retry tokens, all of which make a client prove it can receive at its address before the server commits work or memory. WireGuard's version improves on the first two: the cookie is encrypted and bound to one message, and the responder stays silent toward anything without a valid MAC1.

<Quiz id="q4" />

<Quiz id="q5" />

## Rekeying and key lifetimes {#timers}

A session key should not live forever. If an attacker steals one from a machine's memory, the damage should stop soon, and no key may ever be used with the same nonce twice. WireGuard enforces both with a handful of fixed constants:

| Constant | Value | Meaning |
|---|---|---|
| REKEY_AFTER_TIME | 120 s | a sender with data starts a new handshake |
| REJECT_AFTER_TIME | 180 s | the key is no longer used to send or receive |
| REKEY_AFTER_MESSAGES | $2^{60}$ | a sender starts a new handshake |
| REJECT_AFTER_MESSAGES | $2^{64} - 2^{13} - 1$ | the key is no longer used |
| REKEY_TIMEOUT | 5 s | wait before retrying a handshake |
| REKEY_ATTEMPT_TIME | 90 s | give up retrying after this long |
| KEEPALIVE_TIMEOUT | 10 s | after receiving data and sending nothing back, send an empty keepalive |

The message limits are enormous. $2^{60}$ is 1152921504606846976, and $2^{64} - 2^{13} - 1$ is 18446744073709543423, just short of the point where the 64-bit counter would wrap and repeat a nonce. At a million packets per second, reaching $2^{60}$ takes

$$\frac{2^{60}}{10^{6}\ \text{s}^{-1}} \approx 1.15 \times 10^{12}\ \text{s} \approx 36500\ \text{years},$$

so in practice the two-minute timer always fires first.

![A time axis from 0 to 180 seconds after a handshake. A green band from 0 to 120 seconds reads keys in normal use. A dashed marker at 120 seconds is labelled REKEY_AFTER_TIME, new handshake, retries, and short marks every 5 seconds after it show the handshake retries. A yellow band from 120 to 180 seconds reads grace period. A red dashed marker at 180 seconds is labelled REJECT_AFTER_TIME, old keys refused.](figures/timers.svg)

*Figure 4. The life of one session key. Handshake retries every 5 seconds fit easily inside the 60-second grace period.*

The two-minute rekey gives a useful recovery property. Each new handshake uses fresh ephemeral keys, so a stolen session key decrypts at most a few minutes of traffic, and once the next handshake completes the attacker is shut out again. This protects only against leaked session keys. An attacker who steals a peer's static private key can run new handshakes as that peer and keeps impersonating it, which is why [forward secrecy](/man-in-the-middle-kems-and-forward-secrecy#forward-secrecy) and recovery from compromise are separate properties. TLS 1.3 offers a KeyUpdate message (RFC 8446, now obsoleted by RFC 9846), but sending it is optional, so a long-lived [TLS connection](/tls-1-3-records-suites-and-resumption) may keep the same traffic keys for hours.

> [!DEEPER] Going deeper
> The Linux kernel defines REJECT_AFTER_MESSAGES as the largest 64-bit value minus the size of its replay window minus one. The window is $8192 - 64 = 8128$ counters wide, so the kernel's limit is $2^{64} - 8130 = 18446744073709543486$, slightly larger than the paper's value. Both keep the counter far from wrapping. The window itself lets the receiver accept packets that arrive out of order while rejecting any counter it has already accepted.

<Quiz id="q6" />

## WireGuard next to IPsec and OpenVPN {#comparison}

WireGuard's two predecessors come from different traditions. IPsec is the IETF's design: its core is RFC 4301 (the architecture), RFC 4302 (the AH header) and RFC 4303 (the ESP header), all from December 2005, with keys negotiated by IKEv2 (RFC 7296). OpenVPN, started by James Yonan in 2001, is an open-source tunnel that runs TLS in user space and moves packets through a TUN or TAP device.

| | IPsec with IKEv2 | OpenVPN | WireGuard |
|---|---|---|---|
| Layer | 3, in the kernel | 2 or 3, user space | 3, in the kernel |
| Handshake | IKEv2 | TLS over UDP or TCP | Noise IKpsk2 |
| Key material | security associations from IKE | the TLS session | static and ephemeral X25519 keys |
| Algorithm agility | extensive | extensive | none |
| Specification | many RFCs | no formal specification | one paper of about 20 pages |
| Code size (rough) | about 400000 lines | about 100000 lines | about 4000 lines |
| Denial of service | IKEv2 cookies | optional tls-auth HMAC | MAC1 and cookies |
| Roaming | MOBIKE (RFC 4555), support varies | supported | floating endpoint |
| Audit surface | very large | large | small |

IPsec's roaming deserves a word, because it is often described as needing a new key exchange whenever an address changes. The MOBIKE extension of 2006 lets IKEv2 move existing security associations to a new address without rekeying; whether a given client and server support it varies.

The largest difference is code size. The WireGuard paper puts its implementation, without the cryptographic primitives, at under 4,000 lines. For the others only rough estimates exist, and they depend on what is counted: figures quoted are around 400,000 lines for an IPsec stack (the kernel's transform code plus an IKE daemon such as strongSwan) and around 100,000 for OpenVPN. On those estimates WireGuard is $400000 / 4000 = 100$ times smaller than IPsec and $100000 / 4000 = 25$ times smaller than OpenVPN. A few thousand lines is something one careful reviewer can read in full; hundreds of thousands is beyond any single reviewer.

Small code is not the same as proven-secure code, and short programs can still contain bugs. What size changes is the argument: a full review becomes possible, and so does a machine-checked analysis. WireGuard's handshake has a mechanised computational proof by Lipp, Blanchet and Bhargavan, and Noise patterns such as IK have been analysed automatically by the Noise Explorer and Spectral Analysis of Noise projects.

WireGuard also leaves things out on purpose: cipher-suite negotiation, authentication with legacy X.509 certificates, user identity through RADIUS, NAT traversal beyond the floating endpoint, and quality-of-service options. It suits site-to-site links, road warriors (a laptop reaching the office) and meshes of machines. An organisation whose access policy depends on X.509 certificates or RADIUS accounts, or that must interoperate with equipment that speaks only IKE, generally still needs IPsec.

<Quiz id="q7" />

## WireGuard and Noise in deployment {#deployment}

WireGuard spent several years as a module outside the kernel tree before it was merged. Its small, readable code helped: in August 2018 Linus Torvalds wrote on the kernel mailing list that, compared with OpenVPN and IPsec, it was "a work of art".

Bringing up an interface takes a few commands. `ip link add dev wg0 type wireguard` creates the interface, `ip address add` with the machine's VPN address and `dev wg0` gives it an address, `wg setconf wg0 wg0.conf` loads the keys and peers, and `ip link set up dev wg0` brings it up. The configuration file has an `[Interface]` section with the machine's private key and one `[Peer]` section per peer with its `PublicKey` and `AllowedIPs`, exactly the table of the cryptokey routing program. The `wg` tool refuses keys such as `Address` that belong to the `wg-quick` helper script. There is no policy database, no IKE daemon and no store of X.509 certificates: the kernel module is the whole implementation.

A **mesh VPN** connects every node directly to every other node, so traffic between two laptops does not detour through a central gateway. With many nodes, distributing keys by hand becomes the problem, and mesh products solve it with a **coordination server**, a directory that tells each node its peers' public keys and allowed IPs, together with hints for getting through NAT, and never holds a private key. Tailscale works this way: its clients run wireguard-go in user space with their own NAT traversal and relays, and the packets on the wire are standard WireGuard, so the coordination server never sees traffic in plaintext. It is, however, the trust anchor for key distribution: a compromised coordination server could hand out a wrong public key and place itself in the middle. NetBird and Innernet follow the same pattern, and Headscale is an open-source replacement for Tailscale's coordination server. A cheap, single round-trip handshake with nothing to negotiate plausibly helps here, since a node may set up tunnels to dozens of peers when it starts.

Nebula, created at Slack by Nate Brown and Ryan Huber, looks similar from the outside but is not WireGuard. It uses its own certificate authority, the Noise IX handshake, and AES-256-GCM as its default cipher. Noise appears in many other places too, and not always with Curve25519 and ChaCha20-Poly1305:

| System | Noise pattern | Primitives |
|---|---|---|
| WireGuard | IKpsk2 | Curve25519, ChaCha20-Poly1305, BLAKE2s |
| Nebula | IX | Curve25519 by default, AES-256-GCM by default |
| Lightning Network (BOLT 8) | XK, prologue "lightning" | secp256k1, ChaCha20-Poly1305, SHA-256 |
| WhatsApp, client to server | Noise Pipes | Curve25519, AES-GCM, SHA-256 |
| I2P (NTCP2) | XK with I2P extensions | Curve25519, ChaCha20-Poly1305, SHA-256 |

**Noise Pipes** is a compound protocol from the Noise specification. A client that already knows the server's static key uses IK; a first contact uses XX; and if an IK attempt fails because the client's copy of the key is stale, both sides switch to XXfallback. I2P's extensions obfuscate the ephemeral key with AES, add padding and hide message lengths with SipHash, so that the traffic is harder to recognise.

A useful rule of thumb follows from this list. When the parties already know each other's public keys, as VPN peers, a messaging app and its own servers, or nodes of a payment network do, a Noise protocol is small and fast, and WireGuard is the natural choice for IP tunnels. When strangers must authenticate each other through a public-key infrastructure, as a browser and an arbitrary website must, TLS with X.509 certificates remains the tool.

<Quiz id="q8" />

## A last exercise: a handshake flood {#exercise}

An attacker sends 10,000 handshake initiations per second to a WireGuard server, each from a forged source address. Work out what the server spends in three cases: (a) the attacker does not know the server's public key; (b) the attacker knows it and the server is under load; (c) the attacker knows it and the server had no cookie mechanism.

> [!SOLUTION] Show solution
> 1. **No public key.** Each packet fails MAC1. The server computes one BLAKE2s per packet, 10,000 hashes per second, performs no Diffie-Hellman operation and sends nothing back.
> 2. **Under load.** Each packet passes MAC1 but carries a zero MAC2, so the server sends a cookie reply to the forged address. It receives $10000 \times 148 = 1480000$ bytes per second and sends $10000 \times 64 = 640000$, about $0.43$ times as much, and it still does no X25519 work. The forged addresses receive the replies, and the attacker, who never sees them, cannot produce a valid MAC2.
> 3. **No cookies.** Each packet passes MAC1 and needs the es and ss values: $2 \times 10000 = 20000$ X25519 operations per second, or 10,000 if the static-static value is cached per peer, all for handshakes that never complete.
>
> The cookie turns an attack on the server's processors into an exchange of small packets. Case 2 also shows why the cookie reply is smaller than the message that triggers it: a server that answered with more bytes than it received would help an attacker flood the forged addresses.

The [next chapter](/secure-messaging-and-the-double-ratchet) moves from tunnels between machines to messages between people, where the parties may be offline and keys must keep changing with every message.
