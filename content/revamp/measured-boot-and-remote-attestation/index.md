---
title: "Measured Boot and Remote Attestation: TPM PCRs, DICE and the RATS Architecture"
slug: "measured-boot-and-remote-attestation"
date: "2026-12-23"
updated: "2026-12-23"
description: "Secure boot refuses to run code it cannot verify; measured boot runs it and records what ran. This chapter follows the record from the PCR extend rule through the event log, the TPM quote with its nonce, the DICE derivation that turns a measurement into a key, and the roles that RFC 9334 gives to the parties who exchange and judge the evidence."
tags: [hardware-security, measured-boot, attestation, tpm, pcr, event-log, quote, dice, rats, freshness]
series: "Hardware Security"
series_order: 53
teaches: [hws-pcr-extend, hws-tpm-quote, hws-dice-cdi, hws-rats-roles, hws-attestation-freshness]
mentions: [hws-chain-of-trust, hws-verified-boot]
prerequisites: [secure-boot-and-chains-of-trust]
merged_from: []
---

A [verified boot](/secure-boot-and-chains-of-trust#root-and-chain) checks a signature on each stage and refuses to start a stage that fails. That protects the device and tells nobody else anything: a server the device connects to learns only that something is talking to it. Measured boot answers the second question. Each stage records a hash of the next stage in a register that can only be extended, the record is signed by a key that lives in hardware, and a remote party compares the record with the values it expects. The device may still boot anything; it can no longer hide what it booted.

This chapter follows that record from the register to the remote party: the extend rule of a Platform Configuration Register with a three-stage chain computed in Python, the event log that lets a verifier reproduce the register, the quote that signs it together with a nonce, then DICE, which does the same job for microcontrollers without a TPM by deriving a key from the measurement itself, and finally the vocabulary of the IETF's RATS architecture and what a boot-time measurement cannot see.

**Prerequisites:** the [secure boot chapter](/secure-boot-and-chains-of-trust#root-and-chain) for roots and chains of trust and for [what a verified boot checks](/secure-boot-and-chains-of-trust#one-stage); [hash functions and MACs](/hashes-macs-and-lightweight-aead#sha256) for the properties of SHA-256 and [HMAC](/hashes-macs-and-lightweight-aead#hmac) that everything below rests on.

## Measuring instead of refusing {#measured-boot}

Both kinds of boot rest on the same [chain of trust](/secure-boot-and-chains-of-trust#root-and-chain): a stage that is already running inspects the next stage before handing control to it. They differ in what the inspection produces. A verified boot computes a hash of the next image, checks a signature over that hash against a key it trusts, and either jumps or stops. A measured boot computes the same hash and stores it, then jumps regardless. The hash is called a **measurement**, the stored measurements are the **boot record**, and the stage doing the measuring is trusted to measure honestly, which is why the first stage, the one nobody measures, must be immutable ROM or protected flash. The Trusted Computing Group (TCG), which specifies the TPM, calls it the core root of trust for measurement.

Refusing and recording solve different problems, and production systems do both. Refusing keeps unsigned code off the device but gives the owner of a fleet no way to learn which signed version each device runs, whether a debug build slipped in, or whether an old image with a known hole was [rolled back](/secure-boot-and-chains-of-trust#anti-rollback) onto a machine. Recording leaves the decision to whoever reads the record: a server can withhold a key from a laptop whose record shows an unknown bootloader, and a disk-encryption key can be sealed so the TPM releases it only to the record it was sealed under. A device that only measures and never checks will boot malware. What the malware cannot do is pretend to be anything else, because the stage that measured it ran first.

## PCRs and the extend rule {#pcr-extend}

A TPM holds its boot record in Platform Configuration Registers. A PC Client TPM has 24 of them per hash algorithm, each the size of one digest: 32 bytes in the SHA-256 bank. There is no instruction that writes a PCR. Software can only **extend** one, which replaces the register by the hash of its old value concatenated with the new measurement:

$$
\mathrm{PCR}_{\text{new}} = H(\mathrm{PCR}_{\text{old}} \,\|\, m).
$$

With SHA-256 both inputs are 32 bytes, so every extend hashes exactly 64 bytes and the register stays 32 bytes long however many times it is extended. Three properties follow from the rule and from the [collision resistance](/hashes-macs-and-lightweight-aead#merkle-damgard) of $H$. The register is append-only, since there is no $m$ that returns it to an earlier value. Order matters, since $H(H(0 \| a) \| b)$ and $H(H(0 \| b) \| a)$ differ. And a single changed bit anywhere in the sequence changes the final value completely. A PCR is therefore a fixed-size commitment to an ordered sequence of measurements, and a 24-register TPM can commit to any number of boot stages.

The register starts from a known value at power-on. In the SHA-256 bank, PCRs 0 to 15 reset to 32 zero bytes; PCR 16 is a debug register that software may reset; PCRs 17 to 22, reserved for the dynamic root of trust described at the [end of the chapter](#runtime), reset to 32 bytes of ones; and PCR 23 may be reset by applications. Firmware follows a convention for what goes where: PCR 0 receives the firmware code itself, measured by the ROM that starts it; PCR 1 the firmware's configuration; PCRs 2 and 3 option ROMs and their configuration; PCR 4 the boot manager, the first stage loaded from disk; PCR 5 its configuration and the partition table; PCR 7 the secure-boot policy and the keys that were used to verify the boot. A verifier can therefore ask about the firmware alone (PCR 0) or about everything up to the operating system loader.

The program below measures three stages in the order they would run and prints the SHA-256 bank's register after each extend, then repeats the chain with the first two stages swapped and with one character of the kernel's name changed. The strings stand in for the image bytes; a real firmware hashes the whole image.

```python title="pcr_chain.py"
import hashlib

def h(*parts):
    m = hashlib.sha256()
    for p in parts:
        m.update(p if isinstance(p, bytes) else p.encode())
    return m.digest()

def extend(pcr, measurement):
    return h(pcr, measurement)            # new = H(old || measurement)

stages = ["ROM: bootloader v1.4", "bootloader: kernel 6.8", "kernel: initrd 2024-05"]
pcr = bytes(32)                           # the SHA-256 bank starts at 32 zero bytes
print("reset  ", pcr.hex()[:16])
for s in stages:
    pcr = extend(pcr, h(s))
    print("extend ", pcr.hex()[:16], " <-", s)

swapped = bytes(32)
for s in [stages[1], stages[0], stages[2]]:
    swapped = extend(swapped, h(s))
print("swapped", swapped.hex()[:16])

changed = bytes(32)
for s in [stages[0], "bootloader: kernel 6.9", stages[2]]:
    changed = extend(changed, h(s))
print("changed", changed.hex()[:16])
```

```text id="chain-output"
reset   0000000000000000
extend  60a6daa2da98d07a  <- ROM: bootloader v1.4
extend  37d54968890d6fbf  <- bootloader: kernel 6.8
extend  8f44515d042fe0aa  <- kernel: initrd 2024-05
swapped a1827eb2576f2a84
changed 978009f21afda528
```

The three values after the three extends are the three states a verifier will later have to reproduce. The swapped run ends at `a1827eb2` although it measured exactly the same three images, and the run with kernel release 6.9 in place of 6.8 ends at `978009f2`, with nothing in the two values to show that they are one character apart. Figure 1 draws the chain.

![A chain of three extend steps. Each step is a box labelled H that takes two 32-byte inputs, the previous PCR value on the left and the measurement of the next stage below, and produces the next PCR value on the right. The chain starts at 32 zero bytes, passes through 60a6daa2 after the bootloader is measured and 37d54968 after the kernel, and ends at 8f44515d after the initrd. A second row shows the same measurements with the first two swapped, ending at a1827eb2.](figures/pcr-extend-chain.svg)

*Figure 1. The PCR extend chain for three stages. Every arrow carries 32 bytes; every H consumes 64. Swapping two measurements changes every value after them.*

A PCR value says nothing readable about the stages. Whoever wants to know which bootloader produced `60a6daa2` needs either a table of expected final values for every combination of versions, which grows with the product of the version counts, or a log of the individual measurements. The next section takes the second route.

<Quiz id="q1" />

## The event log and its replay {#event-log}

Firmware keeps, in ordinary memory, an **event log** with one entry per extend: the PCR index, a description of what was measured (a component name, a file path, a configuration variable) and the digest that went into the register. The log protects nothing by itself; anyone with the memory can rewrite it. Its value is that the verifier can **replay** it: start every selected PCR from its reset value, apply the extend rule to the digests in log order, and compare the result with the PCR values the TPM reports. If the two agree, the log is a faithful account of what was extended, down to the order, and the descriptions can then be checked against a list of known-good digests, the **reference values**, one component at a time.

The replay is what makes a boot record useful at scale. A fleet of laptops with 3 firmware versions, 4 bootloaders and 20 kernels has $3 \times 4 \times 20 = 240$ honest combinations of PCR 0 and PCR 4, and a verifier working from final values alone would need all 240 in a table; with the log it needs $3 + 4 + 20 = 27$ digests and can say which component is unknown when one is.

```python title="log_replay.py"
from tpmtoy import Platform, replay, short

dev = Platform()
dev.measure(0, "firmware 3.2", b"firmware image bytes, release 3.2")
dev.measure(4, "bootloader 1.4", b"bootloader image bytes, release 1.4")
dev.measure(4, "kernel 6.8", b"kernel image bytes, release 6.8")
for index, name, digest in dev.log:
    print("log  PCR%-2d %-15s %s" % (index, name, short(digest)))

print("TPM  PCR0", short(dev.tpm.pcr[0]), " PCR4", short(dev.tpm.pcr[4]))
got = replay(dev.log, [0, 4])
print("log  PCR0", short(got[0]), " PCR4", short(got[4]))
print("replay matches the TPM:", got == {0: dev.tpm.pcr[0], 4: dev.tpm.pcr[4]})

forged = list(dev.log)
forged[2] = (4, "kernel 6.8", dev.log[1][2])     # claim the kernel entry, but with another digest
got = replay(forged, [0, 4])
print("edited log PCR4", short(got[4]), "matches:", got[4] == dev.tpm.pcr[4])

reordered = [dev.log[0], dev.log[2], dev.log[1]]
got = replay(reordered, [0, 4])
print("reordered log PCR4", short(got[4]), "matches:", got[4] == dev.tpm.pcr[4])
```

```text id="replay-output"
log  PCR0  firmware 3.2    455c58e4
log  PCR4  bootloader 1.4  12e958e7
log  PCR4  kernel 6.8      e5ed0c66
TPM  PCR0 e785136a  PCR4 158efafd
log  PCR0 e785136a  PCR4 158efafd
replay matches the TPM: True
edited log PCR4 5a5e6a61 matches: False
reordered log PCR4 cbaa5da6 matches: False
```

The helper module `tpmtoy` holds the toy platform used from here on: a bank of 24 registers with the reset values above, a `measure` call that extends a PCR and appends to the log, the replay, and the quote and DICE functions of the next sections. It is shown in full at the end of the quote section. The firmware entry went to PCR 0 and the two boot stages to PCR 4, so replaying the log reproduces both registers. An attacker who swaps the digest of the kernel entry, hoping to pass off an unknown kernel as 6.8, produces a log whose replay gives `5a5e6a61` while the TPM reports `158efafd`; reordering two entries fails the same way. The log can be edited freely, and every edit is caught by the register it is supposed to explain.

![Left, the device: a firmware, a bootloader and a kernel are measured in turn; each measurement goes into the event log as a line with a PCR index, a name and a digest, and into the TPM, whose PCR4 ends at 158efafd. Right, the verifier: it takes the log alone, starts PCR4 at zero, extends it with 12e958e7 and then e5ed0c66, obtains 158efafd, and compares that with the signed value from the TPM. Below the match, each log digest is looked up in a table of reference values.](figures/event-log-replay.svg)

*Figure 2. Replaying the event log. The log is untrusted memory; the comparison with the signed PCR value is what makes it trustworthy, and the reference values then give the entries meaning.*

Two details of real logs matter for a verifier. A TPM 2.0 with several active banks extends the same event into every bank, with a digest per algorithm, and the log entry carries all of them, so a verifier must replay with the bank the quote names and must insist that the SHA-1 bank is either disabled or ignored. And a measurement is only as specific as the thing measured: a firmware that measures a bootloader's binary but reads its configuration from an unmeasured file has a hole exactly the size of that file, which is why the conventions above give configuration its own PCRs.

<Quiz id="q2" />

## The quote: signed PCRs with a nonce {#quote}

The verifier so far has the log and nothing to compare it with, because PCR values read over an ordinary interface could be invented by the operating system that forwards them. A **quote** is the TPM's signed statement of selected PCR values, produced by the `TPM2_Quote` command. The verifier picks a random **nonce**, the device asks its TPM to quote a set of PCRs with that nonce as qualifying data, and the TPM signs a structure that contains both. The structure is the same for every kind of attestation a TPM produces:

| Field | Content | What it is for |
|---|---|---|
| magic | the byte 0xFF followed by the ASCII letters T, C, G | marks data the TPM itself generated |
| type | quote (other types certify keys, time or commands) | which attestation this is |
| qualifiedSigner | the name of the signing key | which key signed, and its hierarchy |
| extraData | the nonce the verifier supplied | freshness |
| clockInfo | the TPM's clock, resetCount, restartCount and whether the clock is safe | detects reboots between quotes |
| firmwareVersion | the TPM's own firmware version | the TPM is part of the trusted base |
| attested | the PCR selection and pcrDigest, one hash over the selected PCR values in index order | the boot record |

The quote carries one joint hash of the selected PCR values rather than the values themselves. The verifier reproduces that hash from the values it obtained by replaying the log, so one comparison covers the whole selection.

**The attestation key.** The signature comes from an **attestation key** (AK), an asymmetric key the TPM generated and will never export. The verifier needs a reason to believe that this public key belongs to a real TPM. Every TPM ships with an [**endorsement key**](/keys-in-hardware#secure-element) (EK) for which the manufacturer issues an [X.509 certificate](/cryptography-for-operating-systems#certificates); the EK in its standard form is a decryption key and does not sign, so its unique public key appears in no quote and cannot be used to link quotes to one machine. A certifying party checks that X.509 certificate, encrypts a secret to the EK bound to the AK's name, and the TPM releases the secret only if that AK really lives inside it; the party then certifies the AK with an X.509 certificate of its own. The AK is a **restricted** signing key, which means the TPM signs with it only over a digest it computed itself and vouched for with a ticket, and it issues no ticket for externally supplied data that begins with the magic bytes: the hash is still returned, but the restricted key will not sign it. A quote signature therefore proves that the TPM produced the attestation structure, and no software could have presented a forged structure for signing.

The program below quotes PCRs 0 and 4 of the toy platform and runs the verifier's checks in order. The signature is a labelled stand-in: HMAC-SHA256 under a key the verifier also knows, where a real AK signs with RSA or ECDSA and the verifier holds only the public half. The checks themselves are the real ones.

```python title="quote_demo.py"
from tpmtoy import Platform, h, quote, short, verify_quote

ak = b"attestation key shared with the verifier (stand-in)"
images = {"firmware 3.2": b"firmware image, release 3.2",
          "bootloader 1.4": b"bootloader image, release 1.4",
          "kernel 6.8": b"kernel image, release 6.8",
          "kernel 6.9": b"kernel image, release 6.9"}
reference = {n: h(images[n]) for n in images if n != "kernel 6.9"}

def boot(dev, kernel):
    dev.log = []
    for index, name in [(0, "firmware 3.2"), (4, "bootloader 1.4"), (4, kernel)]:
        dev.measure(index, name, images[name])

dev = Platform(); boot(dev, "kernel 6.8")
nonce, nonce2 = (h("verifier's random challenge no. %d" % i) for i in (1, 2))
attest, sig = quote(dev.tpm, ak, nonce, [0, 4])
print("pcrDigest", short(attest["pcrDigest"]), " resetCount", attest["resetCount"])
print("fresh quote      :", verify_quote(ak, attest, sig, nonce, dev.log, reference))
print("same quote later :", verify_quote(ak, attest, sig, nonce2, dev.log, reference))

dev.tpm.reboot(); boot(dev, "kernel 6.9")
attest3, sig3 = quote(dev.tpm, ak, nonce2, [0, 4])
r = verify_quote(ak, attest3, sig3, nonce2, dev.log, reference)
print("after reboot     :", r, "; resetCount", attest3["resetCount"])
edited = dict(attest3, pcrDigest=attest["pcrDigest"])
print("edited pcrDigest :", verify_quote(ak, edited, sig3, nonce2, dev.log, reference))
dev.log[2] = (4, "kernel 6.8", reference["kernel 6.8"])
print("edited log       :", verify_quote(ak, attest3, sig3, nonce2, dev.log, reference))
```

```text id="quote-output"
pcrDigest 8331c8db  resetCount 0
fresh quote      : accepted
same quote later : nonce mismatch: stale or replayed quote
after reboot     : unknown component in the log: kernel 6.9 ; resetCount 1
edited pcrDigest : signature does not verify
edited log       : event log does not reproduce the quoted PCR digest
```

Each line is one attack the protocol is built against. The first quote passes all five checks: the signature verifies, the magic is present, the nonce is the one the verifier sent, the replayed log reproduces the quoted digest, and every digest in the log is a known component. Presenting the same quote in a later session fails on the nonce, because the verifier chose a new one. After a reboot into an unknown kernel the quote is genuine and fresh, and the verifier rejects it at the last step because the kernel's digest is in no reference table; the resetCount of 1 also tells the verifier that the TPM was reset since the first quote. Pasting the known-good digest into the attestation structure breaks the signature, and editing the log to claim kernel release 6.8 breaks the replay.

![A challenge-response between a verifier on the right and a device on the left that contains an operating system, firmware and a TPM. The verifier sends a nonce. The device passes it to TPM2_Quote, which fills a TPMS_ATTEST structure with magic, type, qualifiedSigner, extraData holding the nonce, clockInfo, firmwareVersion and the attested PCR selection and pcrDigest, and signs it with the attestation key. The device returns the structure, the signature and its event log. The verifier runs five checks in order: signature, magic, nonce, replay equals pcrDigest, and reference values.](figures/quote-flow.svg)

*Figure 3. A TPM quote. The nonce travels into the signed structure; the event log travels beside it unsigned, and the replay ties the two together.*

<details><summary>Full program</summary>

```python title="tpmtoy.py"
"""A toy TPM and a toy DICE engine for the measured-boot chapter.

Everything is pure Python on hashlib and hmac. The PCR bank, the extend rule, the event log and its replay and the
quote's attestation structure follow the TPM 2.0 Library layout in miniature. Signatures are a labelled stand-in:
HMAC-SHA256 under a key the verifier also knows, where a real TPM uses an asymmetric attestation key.
"""
import hashlib
import hmac

HASH = hashlib.sha256
DIGEST_BYTES = HASH().digest_size          # 32 for SHA-256
N_PCRS = 24
MAGIC = b"\xffTCG"                          # TPM_GENERATED: the first bytes of every structure a TPM attests


def h(*parts):
    """SHA-256 of the concatenation of the parts (bytes or str)"""
    m = HASH()
    for p in parts:
        m.update(p if isinstance(p, bytes) else p.encode())
    return m.digest()


def short(digest, n=8):
    return digest.hex()[:n]


def extend(pcr, measurement):
    """the one rule of a PCR: new = H(old || measurement)"""
    return h(pcr, measurement)


def reset_value(index):
    """start value of the SHA-256 bank on a PC client: zeros, except all ones for the D-RTM PCRs 17 to 22"""
    return bytes([0xFF] * DIGEST_BYTES) if 17 <= index <= 22 else bytes(DIGEST_BYTES)


class PCRBank:
    def __init__(self):
        self.pcr = [reset_value(i) for i in range(N_PCRS)]
        self.reset_count = 0

    def extend(self, index, measurement):
        self.pcr[index] = extend(self.pcr[index], measurement)

    def reboot(self):
        self.pcr = [reset_value(i) for i in range(N_PCRS)]
        self.reset_count += 1


class Platform:
    """firmware measures each component into a PCR and appends (component, digest) to an event log"""

    def __init__(self):
        self.tpm = PCRBank()
        self.log = []

    def measure(self, index, name, image):
        d = h(image)
        self.tpm.extend(index, d)
        self.log.append((index, name, d))


def replay(log, indexes):
    """what the verifier does: rebuild the PCRs from the log alone"""
    pcr = {i: reset_value(i) for i in indexes}
    for index, _name, digest in log:
        if index in pcr:
            pcr[index] = extend(pcr[index], digest)
    return pcr


def pcr_digest(pcrs, indexes):
    """TPMS_QUOTE_INFO.pcrDigest: hash of the selected PCR values in ascending index order"""
    return h(*[pcrs[i] for i in sorted(indexes)])


def quote(tpm, ak, nonce, indexes):
    """TPM2_Quote in miniature: a TPMS_ATTEST-like structure and a signature over it"""
    attest = {"magic": MAGIC, "type": "QUOTE", "extraData": nonce, "resetCount": tpm.reset_count,
              "pcrSelect": tuple(sorted(indexes)), "pcrDigest": pcr_digest(tpm.pcr, indexes)}
    return attest, sign(ak, attest)


def encode(attest):
    return b"|".join([attest["magic"], attest["type"].encode(), attest["extraData"],
                      str(attest["resetCount"]).encode(), repr(attest["pcrSelect"]).encode(), attest["pcrDigest"]])


def sign(ak, attest):
    """stand-in for the attestation key's signature (HMAC-SHA256 instead of RSA or ECDSA)"""
    return hmac.new(ak, encode(attest), HASH).digest()


def verify_quote(ak, attest, signature, nonce, log, reference):
    """the verifier's checks, in the order a verifier runs them; returns the first failure or 'accepted'"""
    if not hmac.compare_digest(sign(ak, attest), signature):
        return "signature does not verify"
    if attest["magic"] != MAGIC:
        return "not a TPM-generated structure"
    if attest["extraData"] != nonce:
        return "nonce mismatch: stale or replayed quote"
    pcrs = replay(log, attest["pcrSelect"])
    if pcr_digest(pcrs, attest["pcrSelect"]) != attest["pcrDigest"]:
        return "event log does not reproduce the quoted PCR digest"
    for index, name, digest in log:
        if reference.get(name) != digest:
            return "unknown component in the log: %s" % name
    return "accepted"


# ------------------------------------------------------------------------------------------------ DICE
def kdf(secret, data):
    """the one-way function of a DICE layer: HMAC-SHA256 with the secret as key"""
    return hmac.new(secret, data, HASH).digest()


def dice_boot(uds, layer0, firmware):
    """the DICE engine and layer 0 of a device: CDI_0, DeviceID, CDI_1, Alias"""
    cdi0 = kdf(uds, h(layer0))                       # the engine: CDI_0 = KDF(UDS, H(first mutable code))
    device_id = kdf(cdi0, b"DeviceID")                # layer 0 derives its key pair from CDI_0 (stand-in)
    fwid = h(firmware)                                # layer 0 measures the firmware it is about to start
    cdi1 = kdf(cdi0, fwid)                            # CDI_1 = KDF(CDI_0, TCI_1)
    alias = kdf(cdi1, b"Alias")                       # the firmware's key pair, derived from CDI_1
    return {"cdi0": cdi0, "device_id": device_id, "fwid": fwid, "cdi1": cdi1, "alias": alias}
```

</details>

### Freshness: nonces, clocks and epochs {#freshness}

The nonce solves a problem that every attestation protocol has: evidence is a statement about a moment, and a signature does not age. Without the nonce an attacker who once obtained a quote from a clean machine could replay it forever, from any machine. RFC 9334 names three ways to establish that evidence is recent. A **nonce** chosen by the appraising party and returned inside the signed evidence shows that the signing happened after the nonce was chosen; it costs one round trip and works without any clock. Signed **timestamps** work when the attester has a trustworthy clock synchronised with the verifier's; a TPM's own clock counts the time the TPM has been powered and has no relation to calendar time unless something else supplies one. **Epoch identifiers** are random values broadcast by a distributor at intervals and included in evidence, so that a single value can serve many verifiers without a round trip each; they give coarser freshness than a nonce but allow evidence to be produced before anyone asks for it.

The nonce in a quote also has a second use. The device can hash its own data into the qualifying data, for example a public key it just generated together with the verifier's nonce, so that the quote binds a fresh boot record to a key that only this boot of this device holds. The [SGX chapter](/sgx-attestation-and-sealing#local) used the same trick with REPORTDATA, and the DICE section below builds the whole identity of a device out of it.

<Quiz id="q3" />

<Quiz id="q4" />

## DICE: a key derived from the measurement {#dice}

A TPM is a separate chip, or a separate firmware environment, with its own storage, clock and command interface. A microcontroller with a few hundred kilobytes of flash cannot afford one and often does not need one, because the question a server asks of a sensor is simpler: which device is this, and which firmware is it running? The TCG's Device Identifier Composition Engine answers both with a hash, an HMAC and a secret in fuses, and makes the firmware's identity part of its key.

The hardware holds a **unique device secret** (UDS), a random value [burnt into each chip](/keys-in-hardware#otp) at manufacture and readable only by the first code that runs. That code, the DICE engine itself in ROM, does three things before anything else executes: it hashes the first mutable code (the first stage that can be updated), it derives the **compound device identifier** from the UDS and that hash, written $L_0$ here,

$$
\mathrm{CDI}_0 = \mathrm{KDF}(\mathrm{UDS},\; L_0),
$$

and it latches the UDS so that no later code can read it until the next power cycle. The one-way function is typically [HMAC](/hashes-macs-and-lightweight-aead#hmac) with the UDS as the key. Then it jumps to the first mutable code and hands it the CDI. Everything the device will ever prove about itself descends from this one value, and the value depends on both the chip and the code: the same firmware on another chip gets another CDI, and other firmware on the same chip gets another CDI too.

The **layering architecture** repeats the step. Layer $n$, holding $\mathrm{CDI}_n$, measures the code of layer $n+1$, called its TCB component identifier $\mathrm{TCI}_{n+1}$, and derives

$$
\mathrm{CDI}_{n+1} = \mathrm{KDF}(\mathrm{CDI}_n,\; \mathrm{TCI}_{n+1}),
$$

hands it over, and erases its own CDI. A layer can also derive an asymmetric key pair deterministically from its CDI and certify the next layer's key in an X.509 certificate that records the next layer's measurement. In the common two-layer arrangement, layer 0 derives the **DeviceID** key pair from $\mathrm{CDI}_0$, measures the application firmware to get its $\mathrm{FWID}$, derives $\mathrm{CDI}_1$ and from it the firmware's **Alias** key pair, signs an X.509 certificate for the Alias key with the DeviceID private key, with the FWID inside it, and then erases $\mathrm{CDI}_0$ and the DeviceID private key before starting the firmware. The manufacturer certifies the DeviceID public key once, at provisioning. The firmware then holds an Alias key, an Alias cert naming its own hash, and a chain up to the manufacturer. The [key manager](/keys-in-hardware#key-manager) of the next chapter is this chain built in hardware: each advance replaces the internal key with a derivation from the next stage's measurement, so the earlier key is gone for the rest of the power cycle.

```python title="dice_demo.py"
from tpmtoy import dice_boot, short

uds = b"32 bytes burnt into this one chip's fuses......"
layer0 = b"layer 0: the first mutable code, release 1.0"
fw_a = b"application firmware, release 2.3"
fw_b = b"application firmware, release 2.4"

def show(label, k):
    print(label, "DeviceID", short(k["device_id"]), " FWID", short(k["fwid"]),
          " Alias", short(k["alias"]))

a = dice_boot(uds, layer0, fw_a)
show("firmware 2.3 ", a)

b = dice_boot(uds, layer0, fw_b)
show("firmware 2.4 ", b)
print("same DeviceID:", a["device_id"] == b["device_id"],
      " same Alias:", a["alias"] == b["alias"])

c = dice_boot(uds, b"layer 0: the first mutable code, release 1.1", fw_a)
show("layer 0 1.1  ", c)

other = dice_boot(b"another chip's fuses, same firmware everywhere",
                  layer0, fw_a)
show("other chip   ", other)
```

```text id="dice-output"
firmware 2.3  DeviceID 9a5292fe  FWID da93aa17  Alias 7d3448b2
firmware 2.4  DeviceID 9a5292fe  FWID 5d60e210  Alias 348a5ef8
same DeviceID: True  same Alias: False
layer 0 1.1   DeviceID 1bc4e53b  FWID da93aa17  Alias 9e61233b
other chip    DeviceID 231cae98  FWID da93aa17  Alias c42ee22b
```

The keys here are HMAC outputs standing in for key pairs, but the relationships are the ones the architecture guarantees. Updating the application firmware from 2.3 to 2.4 leaves the DeviceID alone and changes the Alias key, so the device keeps its identity and the server sees a new FWID in the new Alias cert. Updating layer 0 changes $\mathrm{CDI}_0$ and with it the DeviceID, which is why layer 0 is kept as small as possible and changed as rarely as a ROM: a change there means re-enrolling the device with the manufacturer. Another chip running identical code gets different keys at every layer, because its UDS differs.

![Four layers stacked from bottom to top. At the bottom, fuses holding the UDS feed the DICE engine in ROM, which hashes layer 0 and computes CDI0 as KDF(UDS, H(layer 0)), then latches the UDS. Layer 0 derives the DeviceID key pair from CDI0, hashes the firmware to FWID, computes CDI1 as KDF(CDI0, FWID), derives the Alias key pair from CDI1, signs an Alias cert carrying FWID with DeviceID, and erases CDI0. The firmware at the top holds the Alias key and its cert. On the right, a chain of X.509 certificates runs from the manufacturer CA through the DeviceID cert to the Alias cert.](figures/dice-layering.svg)

*Figure 4. DICE layering on a two-layer device. Each layer's secret is a function of everything below it, and each layer forgets its own secret before starting the next.*

Attestation with DICE needs no quote command. The firmware signs the verifier's nonce with its Alias key and sends the signature with its chain of X.509 certificates. The verifier checks the chain up to the manufacturer, reads the FWID out of the Alias cert and compares it with its reference value for the firmware. A firmware that was modified has a different FWID, a different Alias key and a cert that honestly names the modified hash, signed by a layer 0 that ran before the modified code did; it cannot obtain a cert naming the original hash, because the DeviceID private key that could sign one was erased before it started. This is the TPM's measured boot folded into the key derivation: there is no register to read, and the measurement is implicit in which key the firmware can use.

The DICE approach has costs that a TPM does not. The identity is tied to the first mutable code, so the manufacturer's enrolment must be repeated when that code changes; the UDS must be protected against readout and against fault injection during the window in which it is readable; and a device with many updatable stages must either certify each layer in turn or accept that one cert covers several. It fits a microcontroller because the engine is a few hundred lines in ROM plus a hash and an HMAC, with no non-volatile state beyond the fuses. Microsoft's RIoT design, published in 2016, is the origin of the DeviceID and Alias arrangement, and the TCG specified the engine in 2018 and the general layering in 2020.

<Quiz id="q5" />

## The RATS architecture: who does what {#rats}

The TPM and DICE sections used the words verifier, evidence and reference values informally. RFC 9334, published in January 2023 by the IETF's Remote ATtestation procedureS working group, fixes a vocabulary that applies to every attestation scheme in this series, from a TPM quote to an SGX quote to a DICE cert chain.

The **Attester** is the device, or the part of it, whose state is in question; it produces **Evidence**, a set of signed **Claims** about itself. The **Verifier** appraises the Evidence against an **Appraisal Policy for Evidence** and produces an **Attestation Result**. The **Relying Party** is whoever acts on that result: the server that grants or refuses access, the key service that releases a disk key. Two more roles supply what the Verifier needs. The **Endorser**, typically the manufacturer, issues **Endorsements** that vouch for the Attester's capabilities, which is what the X.509 certificates for the EK and for the DeviceID are. The **Reference Value Provider**, typically the software vendor, publishes the **Reference Values** that Claims are compared with, which is what a list of known-good firmware digests is. Each policy has an owner, the Verifier Owner and the Relying Party Owner, who may be the same organisation or not. Research papers often say prover for the Attester. Figure 5 draws the roles and what passes between them.

![A wide Verifier box in the middle. Above it, an Endorser sends Endorsements, a Reference Value Provider sends Reference Values and a Verifier Owner sends an Appraisal Policy, each by a downward arrow into the Verifier. Below it, the Attester on the left sends Evidence up into the Verifier, the Verifier sends an Attestation Result down to the Relying Party on the right, and a Relying Party Owner at the bottom sends the Relying Party its own Appraisal Policy.](figures/rats-roles.svg)

*Figure 5. The roles of RFC 9334 and the messages between them.*

Inside the Attester the RFC distinguishes the **Attesting Environment**, which collects Claims and signs them, from the **Target Environment** it collects them about. A TPM is an Attesting Environment for the host's boot stages; a DICE layer is an Attesting Environment for the layer above it. A boot chain is a **layered attestation**: each layer measures the next before starting it, so the Claims of the whole chain are nested, and the Verifier appraises them from the bottom up. That is the RFC's name for what the extend chain and the CDI chain do.

The RFC also fixes two ways of routing the messages, drawn in Figure 6. In the **passport model** the Attester sends its Evidence to the Verifier first, receives an Attestation Result, and later presents that result to the Relying Party, as a traveller presents a passport issued earlier by someone the border trusts. In the **background-check model** the Attester sends Evidence to the Relying Party, which forwards it to a Verifier and receives the result, as an employer sends an applicant's details to an agency. The passport model lets one result serve many Relying Parties and keeps the Verifier out of each interaction; the background-check model keeps the Relying Party in control of which Verifier is consulted and of the freshness of the result, since it can supply the nonce itself. The freshness mechanisms of the previous section apply to both, with one wrinkle: in the passport model the result ages too, so it carries its own validity period or nonce.

![Two panels. Left, the passport model: the Attester sends Evidence to the Verifier and gets back an Attestation Result; the Attester then presents the Result to the Relying Party. Right, the background-check model: the Attester sends Evidence to the Relying Party, which forwards it to the Verifier; the Verifier returns the Attestation Result to the Relying Party. In both panels an Endorser and a Reference Value Provider feed the Verifier.](figures/rats-models.svg)

*Figure 6. The two message flows of RFC 9334. The roles are the same; only the path of the Evidence and the Result differs.*

Mapping a TPM quote onto the vocabulary makes the roles concrete. The laptop is the Attester and its TPM the Attesting Environment; the quote, the event log and the AK's cert are the Evidence; the EK's X.509 certificate is an Endorsement; the firmware vendor's digests are Reference Values; the service that replays the log and checks the nonce is the Verifier; and the result, often a signed token, goes to the Relying Party. A [confidential-VM scheme](/confidential-vms-amd-sev#snp-attestation) uses the same roles with a processor's firmware as the Attesting Environment, and the [SGX chapter](/sgx-attestation-and-sealing#dcap)'s quoting enclave and collateral are an Attesting Environment and Endorsements under other names.

<Quiz id="q6" />

## From a boot-time snapshot to run-time evidence {#runtime}

Everything a quote proves is about moments in the past: the moment each stage was measured. The verifier learns that a known firmware started a known bootloader that started a known kernel. It does not learn what the kernel has done since. A memory-corruption exploit that takes over the kernel an hour after boot extends no PCR, and the quote the machine produces afterwards is genuine, fresh and clean. The same holds for DICE: the Alias key certifies the firmware image that was hashed before it started, and a hijacked control flow inside that image signs with the same key.

The gap is structural rather than a defect of a particular design. A measurement is a hash of code at rest; what the verifier wants to know is what the code did when it ran. Three responses exist. Operating systems extend run-time events into PCRs as they happen, for example the Linux integrity measurement architecture that hashes every executable before it runs and extends PCR 10, so the record keeps growing after boot; this still measures code at rest, only more of it. Trusted execution environments shrink the measured code to a small enclave or virtual machine so that less can go wrong after the measurement, as [the SGX chapter](/intel-sgx-enclaves-and-measurement#measurement) showed. And **control-flow attestation** records the path the code actually took, as a hash chain over its branches, and signs that; it is the run-time analogue of the extend chain and is [taught in its own chapter](/control-flow-attestation), with its cost in log size and verifier effort. Its local counterpart is [control-flow integrity](/control-flow-integrity-principles), which checks each transfer on the device and stops the program on a violation, and hands a remote party nothing. The table sets the four side by side.

| Mechanism | When | Where the decision falls | What it cannot see |
|---|---|---|---|
| Verified boot | boot | on the device: refuses an unsigned stage | anything after the jump; a faulted check |
| Measured boot | boot or load | remote: reported hashes are appraised | run-time hijacking after the measurement |
| Control-flow integrity | run time | on the device: stops a disallowed transfer | leaves a remote party no evidence |
| Control-flow attestation | run time | remote: a signed record of the path taken | data-only attacks in most schemes; physical attacks |

> [!DEEPER] Going deeper
>
> **Dynamic roots of trust.** The chain in this chapter is a static root of trust for measurement: it starts at power-on and the PCRs can only grow until the next reset. Intel TXT and AMD's SKINIT add a dynamic root. A special instruction stops the other cores, resets PCRs 17 to 22 from their all-ones value to zero, measures a small piece of launch code with the processor itself as the measuring agent, and extends the result into PCR 17 before running it. A verifier that sees PCR 17 at a value derived from zero rather than from all ones knows that the dynamic launch happened, and the all-ones reset value is what makes the two cases distinguishable: software cannot extend a register from all ones into a value that the from-zero chain would produce without finding a collision. The dynamic chain lets a hypervisor be measured without trusting the firmware and bootloader that ran before it, at the cost of a launch sequence that is itself a well-studied attack surface.
>
> **Sealing to PCRs.** A quote is a statement to a remote party; sealing uses the same PCRs locally. A TPM can create a key or encrypt a secret under a policy that names PCR values, and will release or use it only while the registers hold those values. Full-disk encryption on laptops stores its volume key this way, so a boot through an unknown bootloader leaves the disk locked; Windows BitLocker's default policy on UEFI machines names PCR 7, the secure-boot policy register, and PCR 11, which the operating system's own loader extends, rather than PCR 4, which changes with every bootloader update and would lock the owner out.

A closing interview question: a vendor tells you their device is secure because it has measured boot. Which of these does the measurement give you, and which not? That the firmware was signed by the vendor; that the firmware running now is the one that was measured; that the firmware has no vulnerabilities; that a server can tell this device from a clone with the same firmware. The quiz below asks the first three; the fourth it does give, since the attestation key was proven to live in one TPM and a DICE DeviceID descends from one chip's UDS. The chapters that follow take up two pieces this one leaned on without opening, the [hardware that keeps the UDS and the EK](/keys-in-hardware#otp) and the [debug ports](/debug-ports-as-attack-surface#reach) through which a measurement can be read out or faked.

<Quiz id="q7" />

## Sources {#sources}

- Trusted Computing Group, *Trusted Platform Module Library Specification*, Family 2.0, Part 1 (Architecture: PCRs, extend, restricted keys), Part 2 (Structures: the attestation structure), Part 3 (Commands: the quote and extend commands).
- Trusted Computing Group, *PC Client Platform TPM Profile Specification for TPM 2.0* (PCR count, attributes and reset values) and *PC Client Platform Firmware Profile Specification* (PCR usage and the event log).
- Trusted Computing Group, *Hardware Requirements for a Device Identifier Composition Engine* (2018), *Implicit Identity Based Device Attestation* (2018) and *DICE Layering Architecture* (2020).
- England, Marochko, Mattoon, Spiger, Thom and Tolle, "RIoT: A Foundation for Trust in the Internet of Things", Microsoft Research technical report, 2016.
- Birkholz, Thaler, Richardson, Smith and Pan, "Remote ATtestation procedureS (RATS) Architecture", RFC 9334, January 2023.
- Arthur, Challener and Goldman, *A Practical Guide to TPM 2.0*, Apress, 2015 (the chapters on PCRs and on attestation).
