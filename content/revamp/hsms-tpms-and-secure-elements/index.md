---
title: "HSMs, TPMs, Smart Cards and Secure Enclaves"
slug: "hsms-tpms-and-secure-elements"
date: "2026-12-24"
updated: "2026-12-24"
description: "Where keys live when the software around them cannot be trusted: hardware security modules and their APIs, TPMs with measured boot, attestation and sealing, smart cards and secure elements, Apple's Secure Enclave, and open-source silicon roots of trust."
tags: [cryptography, hardware-security, hsm, fips-140-3, pkcs11, key-wrapping, tpm, measured-boot, remote-attestation, smart-cards, secure-element, fido2, secure-enclave, opentitan, caliptra]
series: "cryptography"
series_order: 78
teaches: [crypto-hardware-root-of-trust, crypto-trust-relocation, crypto-hsm, crypto-hsm-form-factors, crypto-fips-140-3-levels, crypto-fips-validation-and-patching, crypto-pkcs11, crypto-pkcs11-api-attacks, crypto-kmip, crypto-key-wrapping, crypto-key-ceremony, crypto-cloud-hsm, crypto-tpm-hierarchies, crypto-tpm-primary-and-ordinary-keys, crypto-tpm-measured-boot, crypto-tpm-quote-and-cuckoo, crypto-tpm-sealing, crypto-tpm-disk-encryption, crypto-tpm-failures, crypto-apdu, crypto-globalplatform-and-java-card, crypto-phone-secure-elements, crypto-security-keys, crypto-secure-enclave-processor, crypto-keychain-escrow, crypto-open-roots-of-trust, crypto-post-quantum-roots-of-trust]
mentions: [shamir-secret-sharing, aes-key-wrap, sha-256, hmac, ecdsa, ml-dsa, lms, xmss, srp, fido2, webauthn, passkeys, hws-pcr-extend, hws-tpm-quote, hws-root-of-trust, hws-secure-element, hws-opentitan-architecture, hws-trustzone-a-worlds]
prerequisites: [key-management-and-an-engineering-checklist, random-numbers-and-crypto-libraries, secret-sharing-and-the-mpc-problem, macs-and-hmac, schnorr-dsa-and-ecdsa, certificates-and-pki, pake-and-multi-factor-authentication]
merged_from: []
---

The [previous chapter](/key-management-and-an-engineering-checklist) assumed that the host running the cryptography was honest. This chapter drops that assumption. A kernel rootkit can read any process's memory, a malicious hypervisor can snapshot a virtual machine, and a firmware implant can copy keys before any defence loads. When the software around a key may be the adversary, the key must live in separate hardware that uses it on request and refuses to hand it out.

For hardware security modules (HSMs), Trusted Platform Modules (TPMs), smart cards and secure elements, Apple's Secure Enclave and open roots of trust, we ask what each protects, how software talks to it and how it has failed.

**Prerequisites:** [Shamir secret sharing](/secret-sharing-and-the-mpc-problem#shamir), [HMAC](/macs-and-hmac#hmac), [ECDSA nonces](/schnorr-dsa-and-ecdsa#partial-leakage), [X.509 certificates](/certificates-and-pki#x509) and [FIDO2](/pake-and-multi-factor-authentication#fido2).

## Where hardware enters the threat model {#boundary}

Scott Culp's 2000 essay "Ten Immutable Laws of Security" put the physical side in one line: once an attacker has physical access to your computer, it is no longer your computer. It costs more than software, takes longer to build, and a flaw in shipped silicon cannot be patched, so it is worth paying for only when a threat model calls for it.

> [!DEFINITION] Root of trust
> A **root of trust** is the component whose correct behaviour a system assumes without proof. **Hardware-rooted trust** means that the system's guarantees rest on a small physical component that keeps its integrity even when all software on the main processor is compromised.

Every system has one, and a smaller root is easier to audit and verify and offers less to attack (Figure 1; a chip's hardware design is written as RTL, register-transfer-level code, and counts as lines too).

![Four horizontal bars on a logarithmic scale of lines of code. The operating-system kernel is the longest, about a million lines or more; the hypervisor is about a hundred thousand; an enclave runtime about ten thousand; a dedicated security chip a few thousand lines of firmware plus verified hardware design. A note at the bottom says that smaller roots are easier to audit and to verify.](figures/trust-ladder.svg)

*Figure 1. Candidate roots of trust, by order of magnitude.*

In each situation the adversary controls software that an ordinary design would trust.

| Situation | Adversary | Asset |
|---|---|---|
| A bank signs payments | an insider with root on the signing host | the signing key |
| A laptop is stolen | a thief who reads the raw SSD | the disk key |
| A tenant rents cloud machines | the provider's hypervisor and staff | the workload |
| A phone matches fingerprints | a kernel exploit | the biometric template |
| A car takes firmware updates | someone who takes a control unit apart | the firmware's integrity |

Every row has the same answer: a hardware part that holds the key, performs the operations that need it, and releases it only in cases chosen in advance.

Hardware moves trust rather than removing it. A bank that puts its signing key in an HSM stops trusting its administrators with the key, and starts trusting the HSM's vendor, the laboratory that evaluated it and the supply chain that delivered it. The move is often wise, but the threat model should name the new trusted parties.

<Quiz id="q1" />

## Hardware security modules {#hsm}

An **HSM** is a tamper-resistant appliance or card that generates, stores and uses keys and never exports one in plaintext. Certificate authorities, payment networks, code-signing services and cryptocurrency custodians keep their keys in HSMs, which come in three shapes.

- **Network appliances** (Thales Luna Network HSM, Entrust nShield Connect, Utimaco SecurityServer) sit in a rack and serve dozens or hundreds of hosts over authenticated TCP, with partitions keeping applications' keys apart.
- **PCIe cards** serve the one server they sit in. They avoid the network and its attack surface, but every host with a card needs physical protection.
- **USB devices** such as the YubiHSM 2 and the Nitrokey HSM are cheap and slow, suited to development, a small certificate authority or one signing key. The same idea as a chip sits in payment terminals, hardware wallets and car control units.

## FIPS 140-3 levels and the patching dilemma {#fips}

Buyers compare HSMs by their **FIPS 140-3** validation, the US standard for cryptographic modules. NIST published it in March 2019, effective 22 September 2019, replacing FIPS 140-2; it builds on ISO/IEC 19790, with tests in ISO/IEC 24759. New FIPS 140-2 submissions closed in September 2021, and the remaining FIPS 140-2 validations moved to the historical list by 21 September 2026. Each of the four levels adds to the one below.

| Level | Physical security | Authentication | Also |
|---|---|---|---|
| 1 | production-grade parts | none required | approved algorithms |
| 2 | tamper evidence (seals, coatings) | role-based | |
| 3 | tamper resistance; detection zeroises secrets | identity-based | trusted channel for plaintext secrets; environmental failure protection or testing |
| 4 | complete detect-and-respond envelope | multi-factor, identity-based | environmental protection required; fault-induction mitigation |

Most commercial network HSMs are validated at Level 3. Level 4 is rare, seen in central banks and military key custody.

> [!DEEPER] Going deeper
> Two Level 3 rules changed from FIPS 140-2, whose wording still circulates. FIPS 140-2 asked for physically separate ports for plaintext and encrypted keys; FIPS 140-3 asks for a trusted channel whose interfaces are separated physically or logically. FIPS 140-2 required protection against voltage and temperature excursions only at Level 4; FIPS 140-3 brings protection or testing down to Level 3.

A validation covers one hardware version, one firmware version and one configuration. Patched firmware is outside the validated version until it is evaluated again, which can take months, so an operator whose contracts demand a validated device has a reason to delay security fixes. "FIPS validated" applies only to the exact firmware listed.

<Quiz id="q2" />

## PKCS#11: keys behind handles {#pkcs11}

Most HSMs speak **PKCS#11** (Cryptoki), a C interface created by RSA Laboratories and maintained by OASIS. Its version 3.2 became an OASIS Standard on 3 June 2026, adding ML-KEM, ML-DSA, SLH-DSA, LMS/HSS and XMSS. An application refers to keys through handles and never sees their bits.

> [!DEFINITION] The PKCS#11 object model
> - A **slot** is where a token appears: a reader, or a logical HSM partition.
> - A **token** is the device in the slot, or one partition of an HSM.
> - An **object** is a key, an X.509 certificate or a data item on the token, addressed by an integer **handle** valid only within one session.
> - A **mechanism** names an algorithm, such as `CKM_AES_GCM` or `CKM_ECDSA_SHA256`.
> - A **session** links an application to a token; after a login with the user PIN it can reach private objects.

Objects carry **attributes**: `CKA_SIGN`, `CKA_DECRYPT` and `CKA_WRAP` permit operations, `CKA_SENSITIVE` forbids reading the value, and `CKA_EXTRACTABLE` lets the key leave under a wrapping key. A signature takes six calls (Figure 2). With a hash-and-sign mechanism such as `CKM_ECDSA_SHA256` the token hashes the message itself; plain `CKM_ECDSA` expects a digest.

![A sequence diagram between an application and a token. The application sends C_OpenSession, C_Login with the user PIN and C_FindObjects with the label payments, and the token answers with handle 1. The application sends C_SignInit with handle 1 and the mechanism CKM_ECDSA_SHA256, then C_Sign with the data, and the token returns the signature; last comes C_CloseSession. A box below lists what stays inside the token: object 1, payments, with sign, sensitive and extractable, and object 2, backup, with wrap. Key bytes never cross to the application.](figures/pkcs11-flow.svg)

*Figure 2. A PKCS#11 signing flow. The application holds the integer 1 and receives a signature; the key stays in the token.*

## When legal calls leak keys {#api-attacks}

A perfect box with a careless API still leaks keys. In 2001 Bond and Anderson drove the financial API of the IBM 4758 coprocessor with sequences of individually permitted calls that extracted PINs and keys, and in 2003 Clulow found the same kind of weakness in PKCS#11.

The simplest case is an **attribute clash**. A key $W$ has both `CKA_WRAP` and `CKA_DECRYPT`, and a sensitive key $K$ is extractable for backup. The attacker asks the token to wrap $K$ under $W$ and receives a blob $c$, then asks it to decrypt $c$ with $W$ as ordinary data, and gets $K$ in the clear. The toy token below models handles and attributes, with HMAC standing in for a signature and [AES key wrap](#lifecycle) for wrapping.

```python title="clash.py"
# Two legal calls that leak a sensitive key, then the policy that stops them.
import hmac
from toytoken import Token

tok = Token()
k = tok.generate("payments", size=32, sign=True, sensitive=True, extractable=True)
w = tok.generate("backup", wrap=True, decrypt=True)        # the attribute clash
h = tok.find("payments")[0]
print("handle for 'payments':", h)
try:
    tok.get_value(h)
except PermissionError as e:
    print("read the key:", e)

blob = tok.wrap_key(w, h)                                  # legal: back up the key
stolen = tok.decrypt(w, blob)                              # legal: decrypt some data
msg = b"pay 100 to Bob"
print("forged with the stolen key:", hmac.new(stolen, msg, "sha256").digest() == tok.sign(h, msg))

strict = Token(strict=True)
try:
    strict.generate("backup", wrap=True, decrypt=True)
except PermissionError as e:
    print("strict token:", e)
```

```text output-of="clash"
handle for 'payments': 1
read the key: key 1 is sensitive: its value never leaves
forged with the stolen key: True
strict token: policy: wrap and decrypt on one key
```

The direct read fails, yet the attacker obtains the key. Current HSM firmware refuses such combinations, as the strict token does; an HSM's API policy deserves as much review as its physical defences.

<details><summary>Full program: the toy token</summary>

```python title="toytoken.py"
# A toy token in the style of PKCS#11, for learning only: real applications talk to
# a real HSM through its vetted PKCS#11 library. Objects live inside the token and
# the application only ever receives integer handles.
import hashlib
import hmac
from kw import wrap, unwrap


class Token:
    def __init__(self, strict=False):
        self._obj, self._count, self.strict = {}, 0, strict

    def generate(self, label, size=16, **attrs):        # a key created inside the token
        if self.strict and attrs.get("wrap") and attrs.get("decrypt"):
            raise PermissionError("policy: wrap and decrypt on one key")
        self._count += 1                                 # deterministic stand-in for the token's RNG
        value = hashlib.sha256(b"token rng %d" % self._count).digest()[:size]
        self._obj[self._count] = dict(label=label, value=value, **attrs)
        return self._count

    def find(self, label):
        return [h for h, o in self._obj.items() if o["label"] == label]

    def _use(self, h, attr):
        if not self._obj[h].get(attr):
            raise PermissionError("key %d lacks the %s attribute" % (h, attr))
        return self._obj[h]

    def get_value(self, h):
        if self._obj[h].get("sensitive"):
            raise PermissionError("key %d is sensitive: its value never leaves" % h)
        return self._obj[h]["value"]

    def sign(self, h, data):                             # HMAC-SHA256 stands in for a signature
        return hmac.new(self._use(h, "sign")["value"], data, "sha256").digest()

    def wrap_key(self, wh, h):
        if not self._obj[h].get("extractable"):
            raise PermissionError("key %d is not extractable" % h)
        return wrap(self._use(wh, "wrap")["value"], self._obj[h]["value"])

    def decrypt(self, h, data):                          # mechanism: AES key wrap, run as decryption
        return unwrap(self._use(h, "decrypt")["value"], data)
```

</details>

> [!DEEPER] Going deeper
> Attribute clashes are found by searching over sequences of API calls, which is what a symbolic protocol verifier does. Delaune, Kremer and Steel modelled PKCS#11 tokens this way in 2008, found attacks automatically and proved some restricted configurations safe. The [next chapter](/formal-verification-symbolic-models) introduces such tools.

<Quiz id="q3" />

## KMIP, key wrapping and key ceremonies {#lifecycle}

PKCS#11 uses keys. Managing their life, from creation and registration through distribution, archiving and rotation to destruction, is the job of OASIS's **KMIP**, the Key Management Interoperability Protocol. KMIP 2.1 has been an OASIS Standard since 14 December 2020; version 3.0 is still a committee draft. Enterprise key managers speak both, PKCS#11 on the hot path and KMIP for central rotation and distribution.

Keys leave an HSM for backup, replication and disaster-recovery sites, but only wrapped: $c = \mathrm{Wrap}_{K_w}(K)$. The wrapping key $K_w$ stays inside the HSMs, so $c$ may cross untrusted channels and only an HSM holding $K_w$ can unwrap it. The scheme must be authenticated so that a changed blob is rejected. The classic choice is **AES Key Wrap** (RFC 3394, 2002; RFC 5649 adds padding, and NIST SP 800-38F calls the modes KW and KWP); AES-GCM also works.

AES Key Wrap cuts the key into 64-bit blocks and makes six passes, each step encrypting a running integrity value with one block. The blob is 8 bytes longer than the key, and unwrapping must end with the integrity value back at its constant, the byte 0xA6 repeated eight times. A 128-bit key has two blocks, so wrapping takes $6 \times 2 = 12$ AES calls and gives a 24-byte blob. The program in the box reproduces the RFC's first test vector and refuses a flipped bit or a different wrapping key.

<details><summary>Full program: AES Key Wrap and a backup</summary>

```python title="kw.py"
# AES Key Wrap (RFC 3394), written from the RFC for learning; real systems use a vetted library.
from aes128 import encrypt_block, decrypt_block

IV = bytes([0xA6] * 8)                     # the RFC's integrity check value


def wrap(kek, key):
    n = len(key) // 8                      # the key in 64-bit blocks R[1..n]
    a, r = IV, [key[8 * i:8 * i + 8] for i in range(n)]
    for j in range(6):                     # six passes over the blocks
        for i in range(n):
            b = encrypt_block(kek, a + r[i])
            t = (n * j + i + 1).to_bytes(8, "big")
            a, r[i] = bytes(x ^ y for x, y in zip(b[:8], t)), b[8:]
    return a + b"".join(r)                 # 8 bytes longer than the key


def unwrap(kek, blob):
    n = len(blob) // 8 - 1
    a, r = blob[:8], [blob[8 * i + 8:8 * i + 16] for i in range(n)]
    for j in reversed(range(6)):
        for i in reversed(range(n)):
            t = (n * j + i + 1).to_bytes(8, "big")
            b = decrypt_block(kek, bytes(x ^ y for x, y in zip(a, t)) + r[i])
            a, r[i] = b[:8], b[8:]
    if a != IV:
        raise ValueError("integrity check failed: wrong key or altered blob")
    return b"".join(r)
```

```python title="kw_demo.py"
# Wrapping a key for backup, checked against the first test vector of RFC 3394.
from kw import wrap, unwrap

kek = bytes.fromhex("000102030405060708090A0B0C0D0E0F")      # wrapping key, stays in the HSM
key = bytes.fromhex("00112233445566778899AABBCCDDEEFF")      # key to back up
blob = wrap(kek, key)
print("wrapped:", blob.hex(), f"({len(blob)} bytes)")
print("matches RFC 3394:", blob.hex() == "1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5")
print("unwraps to the key:", unwrap(kek, blob) == key)

bad = bytearray(blob)
bad[20] ^= 1                                                 # one bit flipped in transit
try:
    unwrap(kek, bytes(bad))
except ValueError as e:
    print("altered blob:", e)
other = bytes(16)                                            # an HSM with a different wrapping key
try:
    unwrap(other, blob)
except ValueError as e:
    print("wrong HSM:", e)
```

```text output-of="kw_demo"
wrapped: 1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5 (24 bytes)
matches RFC 3394: True
unwraps to the key: True
altered blob: integrity check failed: wrong key or altered blob
wrong HSM: integrity check failed: wrong key or altered blob
```

The AES block cipher comes from a small helper written from FIPS 197 that checks itself against the standard's AES-128 example.

</details>

The most valuable keys (a root certificate authority's key, a payment network's master key) are made in a **key ceremony**. Several officers, each with their own credentials, meet in a secured room; the key is generated inside an HSM before independent witnesses; the ceremony is filmed and minuted; and the wrapping key for backups is split $t$-of-$n$ with [Shamir's scheme](/secret-sharing-and-the-mpc-problem#shamir), so no officer alone can rebuild it. IANA's DNSSEC root key ceremonies are the public example: held about four times a year in Culpeper, Virginia and El Segundo, California, open to observers and streamed live, and activating an HSM needs 3 of the 7 crypto-officer smart cards for that site. Any 3 of 7 makes $\binom{7}{3} = 35$ possible groups.

<details><summary>Full program: a 3-of-7 split of a wrapping key</summary>

```python title="ceremony.py"
# Splitting a wrapping key 3-of-7 with Shamir's scheme, as a key ceremony does.
# For learning only; a real ceremony runs the HSM's own vetted implementation.
import hashlib
from itertools import combinations

P = 2**521 - 1                               # a Mersenne prime, larger than any 256-bit key
T, N = 3, 7                                  # any 3 of the 7 officers' cards
secret = int.from_bytes(hashlib.sha256(b"stand-in wrapping key").digest(), "big")
coef = [secret] + [int.from_bytes(hashlib.sha512(b"coefficient %d" % i).digest(), "big")
                   for i in range(1, T)]     # fixed stand-ins for random coefficients
shares = [(x, sum(c * x**e for e, c in enumerate(coef)) % P) for x in range(1, N + 1)]


def rebuild(points):                         # Lagrange interpolation at x = 0
    total = 0
    for xi, yi in points:
        num = den = 1
        for xj, _ in points:
            if xj != xi:
                num, den = num * -xj % P, den * (xi - xj) % P
        total += yi * num * pow(den, -1, P)
    return total % P


groups = list(combinations(shares, T))
print("groups of 3:", len(groups), "| all rebuild the key:", all(rebuild(g) == secret for g in groups))
print("two officers alone rebuild it:", any(rebuild(g) == secret for g in combinations(shares, T - 1)))
```

```text output-of="ceremony"
groups of 3: 35 | all rebuild the key: True
two officers alone rebuild it: False
```

Two shares fit a straight line, and such a line says nothing about the secret, as the [secret-sharing chapter](/secret-sharing-and-the-mpc-problem#perfect-secrecy) proves.

</details>

<Quiz id="q4" />

## Cloud HSMs {#cloud-hsm}

AWS CloudHSM gives a customer dedicated HSMs in its own virtual network, used through PKCS#11, a Java provider or OpenSSL; its hsm2m.medium type, launched in August 2024 and validated at FIPS 140-3 Level 3, is the only type for new clusters. Azure Dedicated HSM offered single-tenant Thales Luna appliances; its successor Azure Cloud HSM became generally available on 15 July 2025, and Dedicated HSM retires on 31 July 2028. Google's Cloud HSM backs its key management service with FIPS 140 Level 3 hardware, named by Google as Marvell LiquidSecurity.

Trust in a cloud HSM rests on contracts, audits, vendor attestations and sometimes a cryptographic attestation of the firmware. It compounds: with your own HSM the new trusted party is its vendor, and with a cloud HSM it is the vendor plus the provider, who has physical access. Whether that matters depends on the threat model and on how much a hyperscaler would risk.

## Inside a TPM {#tpm}

A **Trusted Platform Module** is the HSM's cheap, ubiquitous cousin: a small chip, or firmware equivalent, on nearly every PC and server board. Microsoft requires a TPM 2.0 for its current desktop Windows, and phones have equivalents. The Trusted Computing Group (TCG) writes the specification; TPM 2.0 replaced TPM 1.2 and became ISO/IEC 11889 in 2015. The TCG library has reached Version 185 (March 2026), and Version 184 deprecated SHA-1 and TDES. TPM 2.0 is algorithm-agile: keys and PCR banks name their algorithms.

Three persistent **seeds** never leave the chip, each the root of a **hierarchy**.

- The **endorsement seed** yields the **endorsement key** (EK), the chip's long-lived identity, vouched for by the manufacturer's X.509 certificate.
- The **storage seed** yields the **storage root key** (SRK), root of the tree protecting user keys; `TPM2_Clear` replaces it.
- The **platform seed** is reserved for the BIOS or UEFI firmware; `TPM2_ChangePPS` replaces it.

The **NULL hierarchy** gets a fresh seed at every reset and holds only short-lived keys.

Only **primary keys** come from a seed: `TPM2_CreatePrimary` derives one from the seed and a template, so the same template always gives the same key and nothing is stored. Ordinary keys from `TPM2_Create` come from the TPM's random number generator and return to the caller encrypted under their parent key, to be kept on disk. That wrapping is why the tiny on-chip storage never fills.

A TPM also has platform configuration registers (PCRs), a little non-volatile memory, a random number generator, engines for AES, HMAC, RSA, ECDSA, ECDH, SHA-1 and SHA-256, and **authorisation sessions** that tie a command to a password, PCR values or a policy. It talks to the host over one slow bus: LPC, SPI or I2C.

## PCRs and measured boot {#pcr}

A **PCR** holds a hash and has one operation, **extend**:

$$
\mathrm{PCR}_i \leftarrow H(\mathrm{PCR}_i \,\|\, m),
$$

where $H$ is the bank's hash, such as SHA-256, and $m$ is the digest of what is measured. PCRs return to a known value, usually zeros, at platform reset, and software can only extend them. Reaching a given value by a different sequence of measurements would break the second-preimage resistance of $H$, so a PCR is an append-only summary of everything measured since reset. The PC Client profile requires at least 24 PCRs per bank.

In **measured boot** each stage measures the next and extends the result into a PCR before running it: firmware, its configuration, option ROMs, boot loader, kernel, initial ramdisk. The final values depend on every component and on their order:

```python title="pcr.py"
# PCR extend, the only way a TPM lets software change a PCR:  PCR = SHA-256(PCR || m).
# For learning only; a real TPM keeps the register inside the chip.
import hashlib


def H(data):
    return hashlib.sha256(data).digest()


def boot(stages):
    pcr = bytes(32)                          # value after reset: 32 zero bytes
    for name in stages:
        m = H(name.encode())                 # the measurement: a digest of the stage
        pcr = H(pcr + m)
        print(f"extend {name:<10} m = {m.hex()[:16]}...  PCR = {pcr.hex()[:16]}...")
    return pcr


a = boot(["firmware", "bootloader"])
b = boot(["bootloader", "firmware"])
print("same final PCR:", a == b)
```

```text output-of="pcr"
extend firmware   m = c3bf47ea1f4a4a60...  PCR = 3e287e57770de156...
extend bootloader m = 3b4a12881d11f33c...  PCR = dd54e062881a8ffb...
extend bootloader m = 3b4a12881d11f33c...  PCR = b21f9de58b814da1...
extend firmware   m = c3bf47ea1f4a4a60...  PCR = e5e9b1232f49dfec...
same final PCR: False
```

Measured boot only records. **Secure boot** blocks unsigned code, as the [chain-of-trust chapter](/secure-boot-and-chains-of-trust#root-and-chain) explains. The two are independent and often combined; a system that only measures still boots a tampered loader, but its PCRs show it to anyone who checks remotely.

> [!DEEPER] Going deeper
> The PC Client firmware profile assigns PCR 0 to firmware code, 1 to its configuration, 2 and 3 to option ROM code and configuration, 4 and 5 to the boot manager's code and configuration (with the partition table) and 7 to the Secure Boot policy. GRUB extends its commands and the kernel command line into PCR 8 and every file it loads into PCR 9. PCRs 0 to 16 and 23 reset to zeros, while PCRs 17 to 22 reset to all ones and are zeroed only by a dynamic launch (DRTM). The [measured-boot chapter](/measured-boot-and-remote-attestation#event-log) shows how an event log lets a verifier replay the extends.

## Remote attestation and its limits {#attestation}

In **remote attestation** a verifier sends a fresh **nonce**, and the TPM returns a **quote**: a signature by its **attestation key** (AK) over selected PCR values and the nonce. The verifier checks that the AK belongs to a genuine TPM, checks the signature, and compares the PCRs with expected values. VPNs admit laptops and clouds attest hypervisors this way. The AK lives in the endorsement hierarchy and is vouched for by a privacy certificate authority, or through **Direct Anonymous Attestation** (Brickell, Camenisch and Chen, 2004), which proves the key is in a genuine TPM without saying which.

A quote shows what was measured at load time. Code compromised after it started, and components nobody measured, leave the PCRs unchanged. And unless the AK is bound to the specific machine, a quote can be relayed: in the **cuckoo attack**, named by Parno in 2008, a compromised machine forwards the nonce to a healthy one and returns its quote (Figure 3).

```python title="quote.py"
# A TPM quote checked by a verifier; HMAC stands in for the attestation key's signature.
# For learning only: a real TPM signs with an asymmetric AK that never leaves the chip.
import hashlib
import hmac


def H(*parts):
    return hashlib.sha256(b"".join(parts)).digest()


def boot(stages):                            # the PCR after extending each stage in turn
    pcr = bytes(32)
    for s in stages:
        pcr = H(pcr, H(s))
    return pcr


def quote(ak, pcr, nonce):                   # the TPM signs the PCR value and the nonce
    return pcr, hmac.new(ak, pcr + nonce, "sha256").digest()


GOOD = boot([b"firmware", b"bootloader", b"kernel"])
laptop, spare = H(b"AK of the laptop"), H(b"AK of a clean spare")


def verify(ak, q, nonce):                    # the verifier's three checks
    pcr, sig = q
    return hmac.compare_digest(sig, quote(ak, pcr, nonce)[1]) and pcr == GOOD


tampered = boot([b"firmware", b"evil-loader", b"kernel"])
n1, n2 = H(b"Monday's nonce"), H(b"Tuesday's nonce")
print("tampered laptop, honest quote: ", verify(laptop, quote(laptop, tampered, n1), n1))
print("Monday's clean quote, replayed:", verify(laptop, quote(laptop, GOOD, n1), n2))
relay = quote(spare, GOOD, n2)               # the cuckoo: nonce forwarded to a clean machine
print("relay, any valid AK accepted:  ", verify(spare, relay, n2))
print("relay, AK bound to the laptop: ", verify(laptop, relay, n2))
```

```text output-of="quote"
tampered laptop, honest quote:  False
Monday's clean quote, replayed: False
relay, any valid AK accepted:   True
relay, AK bound to the laptop:  False
```

The replayed quote fails because the signature covers Monday's nonce. The relayed quote is genuine, so only a verifier that knows which AK belongs to the laptop rejects it.

![A sequence diagram with three participants: a verifier, a compromised laptop and a clean spare machine. The verifier sends nonce N to the laptop, the laptop forwards N to the spare, the spare returns a quote signed by its own attestation key, and the laptop passes the same quote to the verifier. A note says the quote passes if the verifier accepts any genuine AK and fails if it requires the laptop's own AK.](figures/cuckoo.svg)

*Figure 3. The cuckoo attack: a genuine quote from the wrong machine.*

<Quiz id="q5" />

## Sealed storage and disk encryption {#sealing}

**Sealing** encrypts data under a key descended from the SRK, with a PCR policy: the TPM unseals only if the current PCRs equal the policy's values. A sealed disk key is released on a normal boot and withheld when a measured stage has changed.

BitLocker seals its volume master key this way. With UEFI and Secure Boot its default PCRs are 7 (the Secure Boot state) and 11 (BitLocker's own access control); without PCR 7 support it uses 0, 2, 4 and 11. A replaced boot loader changes the PCRs, the TPM refuses to unseal, and the user must type the recovery key. The modes are TPM only (the default and most convenient), TPM with a PIN (recommended for higher assurance), TPM with a USB key, and TPM with both. Dictionary-attack lockout stops PIN guessing. On Linux, `systemd-cryptenroll` enrols a TPM, optionally with a PIN, as a key slot of a LUKS volume. TPM-only mode does nothing against an attacker who reads the bus or attacks an unmeasured stage.

## When the chip itself is the weak point {#tpm-attacks}

In 2019 Andzakovic showed that brief physical access and a probe on the LPC bus of a laptop with TPM-only BitLocker capture the volume master key; later work did the same over SPI. A PIN defeats this, since the TPM then releases nothing without it.

**Firmware TPMs** have no external bus: Intel's PTT runs in the Converged Security and Management Engine and AMD's fTPM in the AMD Secure Processor, separate cores in the processor package. In 2023 faulTPM (Jacob and colleagues) voltage-glitched the AMD Secure Processor and extracted the fTPM's secrets.

Two famous failures hit chips that had passed formal evaluations.

- **TPM-FAIL** (disclosed 2019, USENIX Security 2020; Moghimi, Sunar, Eisenbarth and Heninger) recovered ECDSA keys from Intel's firmware TPM (CVE-2019-11090) and from an STMicroelectronics TPM with Common Criteria EAL4+ and FIPS 140-2 validations (CVE-2019-16863). Signing time leaked the nonce's bit length, and a lattice attack turned these [partial leaks](/schnorr-dsa-and-ecdsa#partial-leakage) into the key.
- **ROCA** (2017, CVE-2017-15361; Nemec and colleagues): an Infineon RSA library generated primes with hidden structure, making moduli factorable. The keys sat in TPMs, smart cards and national ID cards; the paper confirmed about 760,000 vulnerable keys and estimated many more, on chips with Common Criteria EAL5+ and FIPS 140-2 validations.

Both evaluations missed the flaw. Side channels and faults in general are taught in the [side-channel](/side-channel-fundamentals) and [fault-attack](/fault-attacks-on-rsa-and-ecc) chapters.

<Quiz id="q6" />

## Smart cards and APDUs {#apdu}

A **smart card** is plastic carrying a microcontroller, a little non-volatile memory, and contact pads or an antenna. A **secure element** (SE) is the same function as a tiny chip in a phone, token or terminal; the [keys-in-hardware chapter](/keys-in-hardware#secure-element) covers how such chips are built.

ISO/IEC 7816 defines contact cards and their messages, **APDUs**. A command has four header bytes, CLA (class), INS (instruction), P1 and P2, then optionally a length byte Lc with data, and optionally Le, the number of bytes expected back. A response is data followed by a two-byte status word, 90 00 for success. Common instructions are SELECT (A4), which picks an application by identifier, GET CHALLENGE (84) and INTERNAL AUTHENTICATE (88).

```python title="apdu.py"
# Building and reading ISO/IEC 7816-4 APDUs, the messages between a reader and a card.
# For learning only; real readers use a vetted smart-card library.
def command(cla, ins, p1, p2, data=b"", le=None):
    apdu = bytes([cla, ins, p1, p2])         # the four header bytes
    if data:
        apdu += bytes([len(data)]) + data    # Lc, then the data field
    if le is not None:
        apdu += bytes([le])                  # Le: bytes expected back (0 means up to 256)
    return apdu


def response(raw):                           # data, then the two status bytes SW1 SW2
    return raw[:-2], raw[-2:].hex().upper()


aid = bytes.fromhex("F0 01 02 03 04 05")     # a made-up application identifier
select = command(0x00, 0xA4, 0x04, 0x00, aid, le=0)
print("SELECT:       ", select.hex(" ").upper(), f"({len(select)} bytes)")
challenge = command(0x00, 0x84, 0x00, 0x00, le=8)
print("GET CHALLENGE:", challenge.hex(" ").upper())
data, sw = response(bytes.fromhex("1C 4E 9A 07 33 D2 58 E1 90 00"))
print("card replied: ", len(data), "data bytes, status", sw)
print("no such app:  ", response(bytes.fromhex("6A 82"))[1])
```

A SELECT for a 6-byte identifier is $4 + 1 + 6 + 1 = 12$ bytes: header, Lc, identifier, Le. The program prints `00 A4 04 00 06 F0 01 02 03 04 05 00`, a 5-byte GET CHALLENGE, a reply of 8 random bytes with status 9000, and 6A82, the status for an unknown application.

**Contactless** cards follow ISO/IEC 14443, used by payment cards, transit passes and e-passports. Its lower layers run the radio link and **anti-collision**, which picks one card when several are in the field; above them the same APDUs flow.

## Many issuers on one secure element {#globalplatform}

One SE may carry a payment, a transit and an identity application from three companies. The **GlobalPlatform** card specification says how applications are installed, what privileges they get, how secure-channel keys are loaded and how issuers share a card. Each party's keys sit in a **security domain**: the issuer owns the **Issuer Security Domain** (ISD) and controls what is loaded, and each provider gets a **Supplementary Security Domain** (SSD) with its own keys, managing its application without seeing anyone else's. With delegated or authorised management privileges granted by the issuer, an SSD can load its own code.

![Top: a command APDU as a row of cells CLA, INS, P1, P2, Lc, Data and Le; the first four are the header and the last three are optional. Below it a response APDU, data followed by SW1 and SW2, where 90 00 means success. Bottom: one secure element holding three separate security domains, the issuer's, a transit provider's and a bank's, the last two each with an applet and its own keys, all running on a Java Card virtual machine.](figures/apdu-domains.svg)

*Figure 4. A command and response APDU, and three security domains sharing one secure element.*

Most such applets run on **Java Card**, a restricted Java with no floating point and a small library; early versions had no garbage collection, and object deletion became optional in Java Card 2.2. An applet is converted off the card into a **CAP file**, which the card's installer loads into the Java Card virtual machine; its cryptographic calls run on the chip's engines, and the runtime keeps applets apart.

## Secure elements in phones and security keys {#phones}

Phones hold one or more SEs. Some Android deployments keep payment credentials in an embedded SE, but Google Pay uses **host card emulation** (HCE): the main processor answers the terminal with tokens from the cloud, and no payment key lives in an SE. Since Android 9 (2018) devices may add **StrongBox**, a keystore in a separate secure chip instead of the main processor's trusted execution environment. Apple Pay uses an embedded SE: the OS talks to it over an internal bus, the SE drives the NFC controller, and the terminal sees an ordinary contactless EMV card.

**Security keys** (YubiKey, Google Titan, Nitrokey, SoloKeys) package a smart card or SE behind USB or NFC, though some open designs use a general-purpose microcontroller. One YubiKey 5 runs four applications on a single SE: PIV smart card, OpenPGP, OATH one-time codes and FIDO2.

For [FIDO2](/pake-and-multi-factor-authentication#fido2) three hardware details matter. Only **discoverable** (resident) credentials are stored on the authenticator. For a non-discoverable credential the authenticator wraps the private key under a master key that never leaves the chip and gives the result to the relying party (RP) as the **credential ID**, which comes back at each login. And phishing resistance is structural: the signed authenticator data begins with rpIdHash, the SHA-256 of the RP ID, and the browser puts the origin into the client data, whose hash is also signed. Each signature also needs user presence, usually a touch on the key, and the private key never leaves the device, so malware on the host cannot copy a credential and a password list stolen from one site is useless at another (credential stuffing).

```python title="passkey.py"
# Why a FIDO2 credential is useless on a look-alike site, with stand-ins for the
# signature (HMAC) and the key pair. For learning only; use a vetted library.
import hashlib
import hmac
from kw import wrap, unwrap

MASTER = hashlib.sha256(b"device master key, fused in the SE").digest()[:16]


def sha(s):
    return hashlib.sha256(s).digest()


def register(rp_id):                         # the credential ID is the wrapped private key
    private = sha(b"new private key for " + rp_id.encode())
    return wrap(MASTER, private + sha(rp_id.encode()))


def assert_login(rp_id, cred_id, client_data):
    blob = unwrap(MASTER, cred_id)
    private, rp_hash = blob[:32], sha(rp_id.encode())
    if blob[32:] != rp_hash:
        return None                          # the credential was made for another RP ID
    auth_data = rp_hash + bytes([0x01]) + (7).to_bytes(4, "big")   # rpIdHash, flags, counter
    return auth_data, hmac.new(private, auth_data + sha(client_data), "sha256").digest()


cred = register("bank.example")
print("credential ID kept by the bank:", len(cred), "bytes")
ok = assert_login("bank.example", cred, b'{"origin":"https://bank.example"}')
print("bank.example login: authenticator data of", len(ok[0]), "bytes, signed")
print("bank-example.com login:", assert_login("bank-example.com", cred, b"{}"))
```

The credential ID wraps a 32-byte key with the 32-byte RP ID hash: $32 + 32 + 8 = 72$ bytes. The authenticator data is rpIdHash, a flags byte ("user present") and a 4-byte counter, $32 + 1 + 4 = 37$ bytes. The browser derives the RP ID from the origin, so a page at `bank-example.com` can only ask for that RP ID, and the authenticator returns `None`. Real layouts differ and often add a MAC.

<Quiz id="q7" />

## Apple's Secure Enclave {#sep}

Apple's **Secure Enclave** is a security co-processor on the same system-on-chip as the application processor (AP), with its own core, boot ROM, memory and boot chain. It is in every iPhone since the 5s, iPads since the iPad Air, Macs with a T1 or T2 chip or Apple silicon, and Apple TV, Watch and HomePod. A [TrustZone secure world](/trustzone-for-application-processors#worlds) shares the main cores; the Secure Enclave is a separate processor. It runs **sepOS**, based on an Apple-customised L4 microkernel, and talks to the AP through a mailbox and shared memory. Its engine does AES, hashing and public-key operations, anchored by two keys.

- The **UID** is an AES key unique to the device, fused at manufacture and usable only by the Secure Enclave's AES engine. No software can read it, sepOS included, and Apple does not know it.
- The **GID** is shared by a class of processors and encrypts firmware images. Keys derived from the two protect files, the keychain and biometric templates.

On the AP, an immutable Boot ROM holding Apple's public key verifies the Low-Level Bootloader (LLB, on A9 and earlier chips) or iBoot directly, and iBoot verifies the kernel. The Secure Enclave boots in parallel from its own Boot ROM with its own key and a signed sepOS, which the AP cannot change.

Touch ID and Face ID matching runs inside the Secure Enclave, which gives the AP a yes or no and an authorisation token; the template stays encrypted under a key only the enclave holds. Touch ID's sensor data does pass through the AP over a serial bus, but encrypted and authenticated with AES-CCM under a session key derived from a key shared by sensor and enclave at the factory, so the AP forwards it without reading it.

Each keychain item's key is wrapped by keys the Secure Enclave manages and unwraps only after its own policy check (passcode, biometrics or both). Synced passkeys are protected this way, but they travel end-to-end encrypted between a person's devices, so they are not bound to one chip.

## Keychain escrow behind an HSM cluster {#escrow}

Apple offers optional **escrow** of iCloud Keychain recovery material, encrypted for a cluster of Apple HSMs. To recover, the user signs in with the Apple Account and password, answers an SMS to the registered number, and enters the **iCloud security code**, normally the device passcode. The HSMs check the code with [SRP](/pake-and-multi-factor-authentication#srp), so it never reaches Apple. A majority of the cluster must agree, and after 10 failed attempts the record is destroyed. The administrator cards that could change the HSMs' firmware were destroyed, so Apple itself can no longer change the cluster's policy. Ivan Krstić presented the design at Black Hat USA 2016.

Escrow trades "not even Apple" for recovery that works for millions. **Advanced Data Protection** (December 2022) leaves recovery to the user's recovery contact or recovery key, and losing every device and both of those loses the data. Apple withdrew it for new UK users in February 2025.

## Open-source roots of trust {#open-rot}

The chips so far are closed designs, trusted on the word of certification bodies. Much cryptographic software is open, and serious flaws in it, such as Heartbleed and the Debian OpenSSL bug, were traced to exact lines of source and fixed in public. Since 2019 that openness has reached hardware roots of trust.

A **silicon root of trust** is a hardware block that measures, verifies and attests the boot of the system around it, either as a **discrete** chip or as an **integrated** block inside a larger system-on-chip.

**OpenTitan**, announced in November 2019 and hosted by lowRISC with Google, Western Digital, Nuvoton and others, is the leading discrete design, under the Apache 2.0 licence. Its RTL includes an Ibex RISC-V core with fault countermeasures, masked AES, HMAC and SHA-2, a true random number generator with health tests, the OTBN accelerator for RSA and elliptic curves, a key manager deriving keys from fused secrets, a life-cycle controller (manufacture, provisioning, deployment, decommissioning) and tamper, voltage and temperature sensors. The production Earl Grey chip, made by Nuvoton, has shipped in Chromebooks since March 2026 and verifies its boot with SLH-DSA. The [OpenTitan case study](/case-study-opentitan) walks through it.

**Caliptra**, announced by AMD, Google, Microsoft and NVIDIA at the Open Compute Project summit in October 2022 and hosted by the CHIPS Alliance, is the integrated kind: a reusable block placed inside data-centre processors for measurement, identity and attestation.

Open designs can be audited for backdoors, refabricated by other foundries, verified once and reused, and inspected by buyers and regulators. But RTL is harder to audit than C, some bugs appear only after synthesis and place-and-route or at certain process corners, and a foundry's changes appear in no published file. Open RTL cannot prove that the die in your hand matches it. Openness shrinks what must be trusted unconditionally without removing it.

> [!DEEPER] Going deeper
> OpenTitan's ancestors are Google's closed Titan chips: Titan for its data centres (2017), Titan M in the Pixel 3 (2018) and Titan M2 in the Pixel 6 (2021).

## Roots of trust for the post-quantum era {#pq-rot}

A boot ROM's verifier is fixed when the chip design is sent to manufacture (tape-out), and the silicon may serve for a decade or two, so a root of trust designed now must check signatures that stay safe against future quantum computers. The NSA's CNSA 2.0 (September 2022) moves firmware signing to post-quantum algorithms in two steps: supported and preferred from 2025, the only choice from 2030.

Two stateful hash-based schemes, LMS and XMSS, are approved by NIST SP 800-208 (October 2020) and named by CNSA 2.0 for firmware. They suit a boot ROM because verifying needs only a hash function and few assumptions. The burden falls on the signer, who must never reuse a one-time key, and SP 800-208 requires signing and state management in a hardware module at FIPS 140 Level 3 or higher, without private-key export. The [hash-based signatures chapter](/hash-based-signatures#stateful) explains why reuse is fatal.

Lattice signatures are arriving too: Caliptra 2.0 (April 2025) verifies ML-DSA-87 with its Adams Bridge accelerator, and Caliptra 2.1 (October 2025) adds ML-KEM-1024. The cost is size. An ECDSA P-256 signature is two 32-byte integers, $32 + 32 = 64$ bytes raw, while ML-DSA-87's is 4627 bytes:

$$
\frac{4627}{64} \approx 72.3 .
$$

Flash layouts, boot-time budgets and update formats sized for 64-byte signatures must be planned again.

<Quiz id="q8" />

## A last exercise: an update key for a car {#exercise}

A car maker wants its engine control units to accept only firmware it has signed, for twenty model years, even from attackers who take a unit apart. Decide where the signing key lives, what the boot ROM verifies and how the key is backed up.

> [!SOLUTION] Show solution
> 1. The signing key lives in an HSM validated at FIPS 140-3 Level 3 in the maker's build system and is used through PKCS#11 by handle; no build server ever holds it. The HSM's policy forbids any key from having both wrap and decrypt.
> 2. The units serve for decades and the boot ROM cannot change, so the ROM verifies a post-quantum signature. LMS fits: verification needs nothing but a hash function (a few thousand hash calls at typical parameters), and SP 800-208 already demands that the signer keep its state in a hardware module, which the HSM provides.
> 3. The unit stores only the public key, or its hash, in fuses or ROM. Taking the unit apart reveals nothing secret, and a forged image fails verification.
> 4. The key is generated in a ceremony. Backups leave the HSM only wrapped, and the wrapping key is split $t$-of-$n$ among officers with Shamir's scheme, so no single insider can restore or steal it.
> 5. Every LMS signature uses up a one-time key, and restoring an old backup could reuse one. The state must be reserved ahead of each backup and never rolled back, and the ceremony record should say so.
