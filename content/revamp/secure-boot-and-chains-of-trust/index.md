---
title: "Secure Boot: Roots of Trust, Chains of Trust, Signature Checks and Anti-Rollback"
slug: "secure-boot-and-chains-of-trust"
date: "2026-12-23"
updated: "2026-12-23"
description: "Every isolation mechanism in this series assumes that the right code was running when it was set up. This chapter explains how a chip makes sure of that: an immutable boot ROM with a fused key digest verifies the next stage, which verifies the next, with key revocation and a monotonic version counter in fuses, worked on the ESP32-C6 and OpenTitan and simulated in a small Python model."
tags: [hardware-security, secure-boot, root-of-trust, chain-of-trust, verified-boot, anti-rollback, efuse, esp32-c6, opentitan, uefi]
series: "Hardware Security"
series_order: 52
teaches: [hws-root-of-trust, hws-chain-of-trust, hws-verified-boot, hws-anti-rollback, hws-boot-rom-immutability, hws-secure-boot-pitfalls]
mentions: [riscv-boot-chain, digital-signatures, hws-key-lifecycle]
prerequisites: [confidential-vms-tdx-cca-cove, riscv-boot-sbi-and-device-trees]
merged_from: []
---

A [PMP table](/pmp-as-a-security-boundary#monitor), a [TrustZone partition](/trustzone-for-application-processors#bus), an [enclave](/intel-sgx-enclaves-and-measurement#enclave-model) or a [confidential virtual machine](/confidential-vms-tdx-cca-cove#pattern) protects memory from the code that runs after it was configured. None of them says anything about the code that did the configuring. If an attacker can replace the firmware that programs the PMP, the PMP will be programmed the attacker's way, and every later check inherits the lie. Secure boot closes this gap: each piece of code that runs during start-up is checked by the piece before it, and the first piece is one the attacker cannot change.

This chapter builds the mechanism from the bottom up: a root of trust in read-only memory, a signature check on each stage, fuses that record which keys are still trusted and the lowest version that may still boot. The ESP32-C6 and OpenTitan provide two real chains, a small Python model runs the checks and the failure cases, and the last sections look at how verified boot goes wrong and how a platform recovers.

**Prerequisites:** [the RISC-V boot chain](/riscv-boot-sbi-and-device-trees#real-boards) for what the loaders on a real board do, [digital signatures](/cryptography-for-operating-systems#authentication) for what a signature check proves, and [the life of a key](/crypto-essentials-for-hardware-security#lifecycle) for the vocabulary of generation, rotation and revocation.

## Root of trust and chain of trust {#root-and-chain}

Every security argument has to start somewhere. A **root of trust** is a component that the rest of the system trusts without being able to check it, because nothing runs before it that could do the checking. NIST's platform firmware resiliency guidelines, SP 800-193 from 2018, put the definition this way: a root of trust must behave as expected because its misbehaviour cannot be detected, and it must either be immutable or protected so that it stays in a state of integrity.

A **chain of trust** extends that trust one link at a time. The first element is the root. Before it passes control to the second, it checks that the second is what the manufacturer or owner intended, and only then jumps to it. The second does the same for the third. If every link holds, the code running at the end of the chain is exactly the code the owner of the signing keys approved, and the argument depends on nothing except the root and the signature scheme.

On a microcontroller the root is a **boot ROM**: code placed in mask ROM when the die is made, which no software and no debugger can change afterwards, together with a few hundred bits of **one-time-programmable fuses** (eFuses or OTP cells) that hold the digest of the public key the ROM should trust. The ROM is unsigned, and signing it would add nothing: a signature on the ROM could be checked only by code that runs before the ROM, and there is none. The ROM's immutability is the whole argument. If the ROM could be rewritten, the attacker would rewrite the check.

![Three boxes in a row joined by arrows labelled verifies then jumps: the boot ROM with its fuses, drawn with a thick border and labelled root of trust and immutable; the second-stage bootloader in flash; the application in flash. Under the ROM, a fuse block holds the digest of a public key and a version counter. A dashed line from the fuses to the bootloader shows that it uses the same digest when it checks the application.](figures/root-and-chain.svg)

*Figure 1. A three-stage chain of trust. The ROM and its fuses are the root; each stage verifies the next against the fused key digest before jumping to it.*

Two words name what a stage can do with the next image. **Verified boot** (what vendors usually call secure boot) checks the signature and refuses to run an image that fails. **Measured boot** hashes the image, records the hash in a place the image cannot later alter ([a TPM register](/measured-boot-and-remote-attestation#pcr-extend) or [a hardware key derivation](/keys-in-hardware#key-manager)), and runs it anyway; a remote party later asks for the record and decides what to trust. A measured boot alone blocks nothing; a verified boot alone tells nobody outside the device what it ran. Most platforms do both; [the next chapter](/measured-boot-and-remote-attestation#measured-boot) covers measuring and attestation, and this chapter is about verifying.

The signature scheme behind a verified boot is an ordinary public-key signature: RSA with PSS padding or ECDSA on the P-256 curve on the ESP32-C6, ECDSA P-256 plus a post-quantum lattice scheme on OpenTitan. The private key stays with the vendor; the device holds only a public key, so even a device taken apart yields no secret that lets anyone sign. Two consequences follow. The key digest in the fuses need not be secret, and must stay readable so the ROM can compare against it. And the attacker's only two routes are to find a key that passes the check or to stop the check from happening, which is why the second half of this chapter is about the check itself.

<Quiz id="q1" />

<Quiz id="q2" />

## One stage, step by step {#one-stage}

A stage receives the next image in flash: a header, the code, and a **signature block** appended to the end. The header carries a magic byte, a version number and a length. The signature block carries the digest of the image, the public key that signed it, and the signature. The stage then runs a fixed sequence of checks.

1. **Parse the header.** The magic byte must match, and the length must be at most the buffer the stage will copy into and must equal the image actually present. A length field that is trusted before it is checked is the classic firmware bug; a 2-byte length can claim 65535 bytes for a 4 KiB buffer.
2. **Recompute the image digest** and compare it with the digest in the signature block. A single changed byte anywhere in the code changes the digest. The digest is 32 bytes for SHA-256, so the signature arithmetic works on a fixed-size value however large the image.
3. **Identify the key.** Hash the public key in the signature block and look for that digest in the fuse slots. A key whose digest is not fused, or whose slot carries a revocation bit, is rejected before any signature arithmetic runs.
4. **Verify the signature** over the header and the image digest with that public key. Signing the digest rather than the raw image is standard practice and is why step 2 exists.
5. **Check the version** against the monotonic counter in the fuses, so that an old, correctly signed image with a known bug cannot be put back. This is anti-rollback and gets its own section.
6. **Jump.** Only now does the stage transfer control, and only to the copy it verified.

![A flowchart with six decision boxes in a column: magic and length, image digest, key digest in fuses and not revoked, signature verifies, version at least the fuse counter, then a box labelled jump to the verified copy. Each decision has a right-pointing arrow to a shared halt box on the right.](figures/verify-then-jump.svg)

*Figure 2. The checks a stage makes on the next image. Any failure halts the boot; only the verified copy is ever executed.*

The Python model below is the whole of that sequence. One substitution keeps it short: the "signature" is an HMAC with SHA-256 under a 32-byte key that stands in for the public key, so in the toy the verifier and the signer share a secret, which a real chip never does. Everything else is the real shape, including the order of the checks.

```python id="verify-stage"
def verify_stage(fuses, img):
    header, block = img['header'], img['block']
    if header[0] != MAGIC:
        return False, 'bad magic byte'
    version, length = header[1], int.from_bytes(header[2:4], 'big')
    if length > BUFFER:
        return False, f'length {length} exceeds the {BUFFER}-byte buffer'
    if length != len(img['code']):
        return False, 'length field does not match the image'
    if H(img['code']) != block['digest']:
        return False, 'image digest mismatch'
    key_digest = H(block['key'])
    if key_digest not in fuses.digests:
        return False, 'key digest not in fuses'
    slot = fuses.digests.index(key_digest)
    if fuses.revoked[slot]:
        return False, f'key slot {slot} revoked'
    expected = sign(block['key'], header, block['digest'])
    if not hmac.compare_digest(expected, block['sig']):
        return False, 'signature does not verify'
    floor = fuses.counter[img['name']].value
    if version < floor:
        return False, f'rollback: v{version} below the fuse counter {floor}'
    return True, f'ok: v{version}, key slot {slot}'
```

The chip in the model has three key slots, of which slot 2 holds a key the vendor has since revoked, and two version counters, one for the bootloader (at 2) and one for the application (at 5). The bootloader is version 2 and the application version 7, both signed with key 0. Four runs show the happy path and three refusals: a one-byte change to the application, an image signed with the revoked key, and a header that claims 60000 bytes.

```text id="vboot-out-1"
1. a good chain
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        ok: v7, key slot 0
  jumped to app
2. one byte of the app changed in flash
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        image digest mismatch
  boot halted
3. an app signed with the revoked key
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        key slot 2 revoked
  boot halted
4. a header that claims a 60000-byte image
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        length 60000 exceeds the 4096-byte buffer
  boot halted
```

<details><summary>Full program</summary>

```python title="vboot.py"
"""A toy three-stage verified boot: ROM -> bootloader -> app.

The signature is a stand-in: HMAC-SHA256 under a 32-byte key plays the part of a public-key signature,
so the "public key" here is a shared secret and the toy must not be used as a real verifier. Everything
else follows the shape of a real chain: a header with a version and a length, a digest of the image, a
signature block carrying the key, key digests and revocation bits in one-time-programmable fuses, a
monotonic version counter per stage, and a check on a copy in SRAM. Deterministic: no randomness.
"""
import hashlib
import hmac

MAGIC = 0xE7
BUFFER = 4096                      # bytes of SRAM a stage may copy an image into


def H(data):
    return hashlib.sha256(data).digest()


def short(digest):
    return digest.hex()[:8]


# ---------------------------------------------------------------- the signer (vendor side)
def make_key(name):
    return H(b'key:' + name.encode())          # stands in for a public key


def sign(key, header, digest):
    return hmac.new(key, header + digest, 'sha256').digest()


def build_image(name, version, code, key):
    header = bytes([MAGIC, version]) + len(code).to_bytes(2, 'big')
    digest = H(code)
    return {'name': name, 'header': header, 'code': code,
            'block': {'digest': digest, 'key': key, 'sig': sign(key, header, digest)}}


# ---------------------------------------------------------------- the chip's fuses
class Counter:
    """A monotonic counter in fuses: the version is the number of bits burned to 1."""
    def __init__(self, bits=16):
        self.bits = [0] * bits

    @property
    def value(self):
        return sum(self.bits)

    def burn(self, version):
        if version > len(self.bits):
            raise ValueError('counter exhausted')
        for i in range(version):
            self.bits[i] = 1                   # a fuse goes 0 -> 1 and never back

    def __str__(self):
        return ''.join(str(b) for b in reversed(self.bits)) + f' ({self.value})'


class Fuses:
    def __init__(self, keys):
        self.digests = [H(k) for k in keys]    # SHA-256 of each trusted key, one slot each
        self.revoked = [False] * len(keys)
        self.counter = {'bootloader': Counter(), 'app': Counter()}


# ---------------------------------------------------------------- one stage checks the next
def verify_stage(fuses, img):
    header, block = img['header'], img['block']
    if header[0] != MAGIC:
        return False, 'bad magic byte'
    version, length = header[1], int.from_bytes(header[2:4], 'big')
    if length > BUFFER:
        return False, f'length {length} exceeds the {BUFFER}-byte buffer'
    if length != len(img['code']):
        return False, 'length field does not match the image'
    if H(img['code']) != block['digest']:
        return False, 'image digest mismatch'
    key_digest = H(block['key'])
    if key_digest not in fuses.digests:
        return False, 'key digest not in fuses'
    slot = fuses.digests.index(key_digest)
    if fuses.revoked[slot]:
        return False, f'key slot {slot} revoked'
    expected = sign(block['key'], header, block['digest'])
    if not hmac.compare_digest(expected, block['sig']):
        return False, 'signature does not verify'
    floor = fuses.counter[img['name']].value
    if version < floor:
        return False, f'rollback: v{version} below the fuse counter {floor}'
    return True, f'ok: v{version}, key slot {slot}'


def boot(fuses, chain):
    parent = 'ROM'
    for img in chain:
        ok, why = verify_stage(fuses, img)
        print(f'  {parent:>10} checks {img["name"]:<10} {why}')
        if not ok:
            print('  boot halted')
            return False
        parent = img['name']
    print(f'  jumped to {parent}')
    return True


def confirm(fuses, img):
    """After a new image has run and reported healthy, raise the floor to its version."""
    name, version = img['name'], img['header'][1]
    fuses.counter[name].burn(version)
    print(f'  {name} counter now {fuses.counter[name]}')


# ---------------------------------------------------------------- time of check, time of use
class Flash:
    def __init__(self, img):
        self.img = img


def run_from_flash(fuses, flash, attacker_swaps):
    ok, why = verify_stage(fuses, flash.img)        # the check reads flash
    if attacker_swaps:
        flash.img = dict(flash.img, code=b'attacker code')
    if ok:                                          # and so does the jump
        print(f'  check said "{why}"; executing: {flash.img["code"].decode()}')


def run_from_sram(fuses, flash, attacker_swaps):
    copy = {k: (dict(v) if isinstance(v, dict) else v) for k, v in flash.img.items()}
    ok, why = verify_stage(fuses, copy)             # check the copy
    if attacker_swaps:
        flash.img = dict(flash.img, code=b'attacker code')
    if ok:                                          # and run the copy
        print(f'  check said "{why}"; executing: {copy["code"].decode()}')


def main():
    k0, k1, k2 = (make_key(n) for n in ('vendor-0', 'vendor-1', 'vendor-2'))
    fuses = Fuses([k0, k1, k2])
    fuses.revoked[2] = True                         # key 2 was retired: its revocation bit is burned
    fuses.counter['bootloader'].burn(2)
    fuses.counter['app'].burn(5)
    print('fuses: key digests', [short(d) for d in fuses.digests], 'revoked', fuses.revoked)
    print('fuses: bootloader counter', fuses.counter['bootloader'])
    print('fuses: app counter       ', fuses.counter['app'])

    bl = build_image('bootloader', 2, b'bootloader code', k0)
    app = build_image('app', 7, b'app code v7', k0)
    print('image digest of the app:', short(app['block']['digest']))

    print('1. a good chain')
    boot(fuses, [bl, app])

    print('2. one byte of the app changed in flash')
    tampered = dict(app, code=b'app code v8')
    boot(fuses, [bl, tampered])

    print('3. an app signed with the revoked key')
    boot(fuses, [bl, build_image('app', 7, b'app code v7', k2)])

    print('4. a header that claims a 60000-byte image')
    hostile = dict(app, header=bytes([MAGIC, 7]) + (60000).to_bytes(2, 'big'))
    boot(fuses, [bl, hostile])

    print('5. the old app v4 after the counter reached 5')
    boot(fuses, [bl, build_image('app', 4, b'app code v4', k0)])

    print('6. an update to v9, confirmed, then v7 again')
    v9 = build_image('app', 9, b'app code v9', k1)
    if boot(fuses, [bl, v9]):
        confirm(fuses, v9)
    boot(fuses, [bl, app])

    print('7. verify in flash, run from flash, attacker swaps in between')
    run_from_flash(fuses, Flash(v9), attacker_swaps=False)
    run_from_flash(fuses, Flash(v9), attacker_swaps=True)
    print('8. copy to SRAM, verify the copy, run the copy')
    run_from_sram(fuses, Flash(v9), attacker_swaps=True)


if __name__ == '__main__':
    main()
```

</details>

## Key digests, slots and revocation {#fuses}

[The fuses](/keys-in-hardware#otp) hold a digest of each trusted public key rather than the key itself, for reasons of size. An RSA-3072 public key is 384 bytes of modulus plus an exponent; a P-256 public key is 64 bytes; a SHA-256 digest of either is 32 bytes. The full key travels inside the signature block, where flash is cheap, and the ROM only needs to confirm that the key it was handed hashes to a fused value.

Several slots exist because keys have a life. The ESP32-C6 provides three slots for secure boot key digests and a **revocation bit** for each. A slot whose bit is burned is dead for ever: no image signed with that key will boot again. Two policies use the bits. Under the **conservative** policy, a vendor who wants to retire key 0 first ships a bootloader and application signed with key 1 (the image may carry up to three signature blocks, so one image can be signed with both during the transition), waits until the device has booted the new chain, and then burns the revocation bit of key 0 from the running application. Under the **aggressive** policy, selected by its own fuse, the ROM itself burns the bit of any key whose signature fails to verify. That stops an attacker who has a key's digest fused but cannot produce a valid signature from trying repeatedly. A corrupted block or a wrong image digest does not revoke anything, since those checks come first; what revokes a key is an intact block whose signature fails under it, so a device with aggressive revocation and a single key can be bricked by one mis-signed update.

![A fuse map drawn as a column of fields: a secure-boot-enable bit; three 32-byte key digest slots, slot 0 and slot 1 holding digests, slot 2 marked revoked; three revocation bits with the third burned; an aggressive-revocation bit; and a 16-bit version counter with its lowest five bits burned, labelled version 5.](figures/fuse-layout.svg)

*Figure 3. The fuses a verified boot relies on: an enable bit, key digest slots with their revocation bits, and a monotonic version counter encoded as the number of burned bits.*

Unused slots are a hole unless they are closed. A device shipped with key 0 fused and slots 1 and 2 blank lets anyone who can program fuses (through a debug port, or a download mode that was left enabled) add their own key digest and boot their own code. The ESP-IDF guidance is that every unused digest slot is revoked before the device leaves the factory, and the application checks this at start-up and burns the missing revocation bits unless the build explicitly allows blank slots. The same guidance explains a less obvious fuse: once secure boot is enabled, the chip disables further read-protection of fuse blocks, because an attacker who could read-protect the block holding the key digest would make the ROM unable to compare against it, which is an immediate denial of service and, in the vendor's words, could open a fault-injection route around the signature check.

OpenTitan keeps the same ideas with more structure. Its ROM holds no keys; the Silicon Creator's code-signing keys live in a dedicated OTP partition with four ECDSA P-256 slots and, in the current design, four ML-DSA-87 slots (the first Earl Grey silicon carried SPHINCS+ keys in those slots), and a separate OTP partition records each slot as blank, provisioned or revoked. Each key also carries a type, test, dev or prod, and the ROM accepts a key only if its type matches the device's [life-cycle state](/debug-ports-as-attack-surface#life-cycle): a test key boots a device in a test life-cycle state and is refused on a production device, a prod key boots anywhere. Development keys that work on shipped parts are a recurring field failure; tying the key type to the life-cycle state removes the possibility by construction.

<Quiz id="q3" />

## Anti-rollback: a counter that only goes up {#anti-rollback}

A signature says who approved an image. It does not say when, and it cannot be withdrawn. Suppose application version 4 shipped with an exploitable bug and version 5 fixed it. Both carry valid signatures under the same key. An attacker who can write flash (through the update path, or with a programmer on the flash chip) writes version 4 back, the signature checks, and the bug is available again. This is a **downgrade** or **rollback** attack, and signatures alone cannot stop it. NIST SP 800-193 requires that an authenticated update mechanism be able to prevent unauthorised updates to an earlier authentic version with a known weakness.

The defence is a **monotonic counter** in fuses: a floor that the device raises and can never lower. Each image carries a security version in its header. A stage refuses an image whose version is below the floor. When a new image has booted and proven itself, the device raises the floor to that version by burning fuses.

A fuse can only go from clear to burned, so a binary counter cannot be updated in place: raising 7, binary 0111, to 8, binary 1000, would require clearing three bits. The usual encoding is **unary**: the version is the number of bits burned. Version 5 is five ones, version 9 is nine ones, and raising the floor only ever sets more bits. The price is one fuse bit per version step. The ESP32-C6 reserves a 16-bit field for the application's security version, so a device can be moved to a higher security version at most 16 times, and a build that enables [the TEE's](/microcontroller-tees#esp-tee) own anti-rollback takes the top 3 bits of that field for the TEE, leaving 13 for the application. Vendors therefore bump the security version only for releases that fix a security bug, and keep the ordinary release number elsewhere.

```python id="counter"
class Counter:
    """A monotonic counter in fuses: the version is the number of bits burned to 1."""
    def __init__(self, bits=16):
        self.bits = [0] * bits

    @property
    def value(self):
        return sum(self.bits)

    def burn(self, version):
        if version > len(self.bits):
            raise ValueError('counter exhausted')
        for i in range(version):
            self.bits[i] = 1                   # a fuse goes 0 -> 1 and never back
```

In the model the application floor starts at 5. An image of version 4, correctly signed with key 0, is refused. An image of version 9, signed with key 1, boots; the device confirms it and burns the floor to 9; then version 7, which booted happily a moment ago, is refused as well:

```text id="vboot-out-2"
5. the old app v4 after the counter reached 5
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        rollback: v4 below the fuse counter 5
  boot halted
6. an update to v9, confirmed, then v7 again
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        ok: v9, key slot 1
  jumped to app
  app counter now 0000000111111111 (9)
         ROM checks bootloader ok: v2, key slot 0
  bootloader checks app        rollback: v7 below the fuse counter 9
  boot halted
```

When to burn is a design decision. If the bootloader burns the floor the moment a higher-version image verifies, a new release that crashes on first boot leaves the device with a floor it cannot satisfy except with the broken image. ESP-IDF therefore ties the burn to confirmation: the new application runs, performs its self-test, and calls a function that marks itself valid and raises the fused version; until then the bootloader can still fall back to the previous image. OpenTitan separates two floors, a minimum security version for the ROM_EXT, enforced by the ROM, and a minimum security version for the owner's BL0, enforced by the ROM_EXT, and a boot service lets the owner's firmware raise the BL0 floor deliberately. The model follows that pattern with one counter per stage.

**Problem.** A chip has a 16-bit unary version field. The floor is at 11. A security release raises it to 12, then another to 13. How many security releases can the vendor still ship for this device before the field is exhausted, and what happens if the device receives a correctly signed image of version 10?

> [!SOLUTION] Show solution
>
> 1. The field holds at most 16 burned bits, so the largest floor is 16.
> 2. After the two releases the floor is 13, which leaves
>
>    $$
>    16 - 13 = 3
>    $$
>
>    further steps: versions 14, 15 and 16.
> 3. Version 10 is below the floor of 13. The signature verifies, the key is trusted, and the stage still refuses it with a rollback error. The signature proves who approved the image; only the counter can tell the stage whether that image is still current.

<Quiz id="q4" />

## The ESP32-C6 chain, with its sizes {#esp32-c6}

Espressif's Secure Boot v2 on the ESP32-C6 is a documented example of everything above. The chain has three links: the ROM bootloader (first stage), the second-stage bootloader in flash, and the application. On reset the ROM reads the secure-boot-enable fuse. If it is set, the ROM verifies the second-stage bootloader's signature block (magic byte 0xe7, a valid CRC32 over the block), then the bootloader image itself (image digest, key digest in a fuse slot, signature), and only then runs it. The bootloader repeats the procedure for the application. If an application fails and another application partition exists, the bootloader tries that one, until an image verifies or none is left.

The signature block is 1216 bytes and sits in its own 4 KiB flash sector, so up to three blocks fit in the sector, one per signing key. For RSA the block holds the 32-byte image digest, the 384-byte modulus, the 4-byte exponent, a 384-byte and a 4-byte precomputed value for the arithmetic, the 384-byte PSS signature and a CRC32. The key digest in the fuse is the SHA-256 of the 776 bytes from offset 36 to offset 812, which is the whole public-key material including the precomputed values, so an attacker cannot swap in different helper constants under the same key.

Before signing, the application is padded to the next flash MMU page boundary, 64 KiB by default, and the signature covers the padding. The flash MMU maps flash into the address space in whole pages, so without padding the last page would expose unverified bytes after the image's end. For the documentation's example of a 580 KB application, the padding is

$$
640 - 580 = 60 \text{ KB},
$$

the signed image is 640 KB, and the signature block's sector begins at that offset.

The two signature schemes trade size for time. The documentation gives about 10.2 ms for the ROM to verify an RSA-3072 signature on the bootloader and about 83.9 ms for ECDSA P-256, both with the CPU at 40 MHz as it runs during the ROM stage. In cycles that is

$$
\begin{aligned}
10.2 \text{ ms} \times 40 \text{ MHz} &\approx 4.1 \times 10^{5},\\
83.9 \text{ ms} \times 40 \text{ MHz} &\approx 3.4 \times 10^{6},
\end{aligned}
$$

a ratio of about 8.2 in favour of RSA, whose verification is a single exponentiation with a small public exponent while ECDSA verification needs two scalar multiplications on the curve ([the public-key chapter](/public-key-operations-in-hardware#ecdsa) works out why). ECDSA wins on key size: 64 bytes of public key against 384, at a comparable security strength.

Secure boot verifies what is in flash at the moment of the check. The ESP-IDF documentation says plainly that without flash encryption a time-of-check to time-of-use attack is possible, since flash contents can be swapped after the image was verified and is running, and recommends enabling both features together. The application executes in place from flash through the MMU rather than from a verified copy in SRAM; the pitfalls section returns to this.

<Quiz id="q5" />

## OpenTitan: ROM, ROM_EXT and BL0 {#opentitan}

OpenTitan's secure boot has the same three-link shape with a sharper division of ownership. The **ROM** is mask ROM and cannot change after manufacture. It verifies and jumps to the **ROM_EXT**, a ROM extension stored in flash that can be updated as long as the new version is signed by the **Silicon Creator**, the party that made the chip. The ROM_EXT verifies the **BL0** bootloader, and BL0 in turn verifies the kernel; both are signed by the **Silicon Owner**, the party that deploys the device. The owner can change during the device's life; the creator cannot. The guarantee the project states is that no unauthorised code runs before the boot reaches the owner's code.

![Four stages in a row: ROM in mask ROM, ROM_EXT in flash slot A and slot B, BL0 in flash, kernel. Above the ROM, an OTP block labelled creator keys and key states. Arrows between stages are labelled with who signed the next stage: creator for ROM_EXT, owner for BL0 and kernel. A side rail below shows the key manager advancing: creator root key, then a step at the ROM_EXT measurement, then a step at the BL0 measurement.](figures/opentitan-stages.svg)

*Figure 4. OpenTitan's boot stages. The ROM trusts creator keys recorded in OTP; the ROM_EXT trusts owner keys; the key manager advances at each stage so that later code cannot derive earlier keys.*

Each ROM_EXT must carry a valid ECDSA P-256 signature, and, except in the test life-cycle states, an ML-DSA-87 signature as well unless that check is disabled in OTP; the lattice scheme is there so that a device made now still has an unforgeable signature once large quantum computers exist. The ROM keeps two ROM_EXT slots and picks the one with the higher security version, then the higher version number, and falls back to the other slot if the first fails to verify, which gives both anti-rollback and resilience against a bad update.

Two further mechanisms run alongside the signature checks. The ROM programs the [**enhanced PMP**](/smepmp-machine-mode-lockdown#opentitan) so that, while the ROM runs, only ROM is executable and flash and peripherals are readable and writable but never executable; the ROM_EXT then locks the creator's regions against writes and makes only the BL0 region executable. Code that an attacker manages to place in flash or SRAM during the ROM stage therefore cannot run even if a check is skipped. And before the ROM jumps, it advances the [**key manager**](/keys-in-hardware#key-manager), a hardware key-derivation block whose root secret is never visible to software: each stage mixes the measurement of the next stage into the derivation, so a kernel that was not the signed one gets different keys and cannot decrypt the data of the real one. That is measured boot in hardware, and the [DICE](/measured-boot-and-remote-attestation#dice) chapter and [the OpenTitan case study](/case-study-opentitan#key-manager) follow it further.

## Where verified boot goes wrong {#pitfalls}

The mathematics of a signature is the strongest part of a verified boot. The published failures are almost all in the code around it.

**Time of check, time of use.** A stage verifies an image and then executes it. If the two actions read different bytes, the check proves nothing. The simplest version is an image that executes in place from external flash: the verifier hashes flash, and the core later fetches instructions from the same flash, which an attacker with a probe on the flash lines, or a second flash chip and a multiplexer, can switch after the hash completes. The same bug appears whenever a loader verifies a buffer and then re-reads the header from the source. The remedy is to copy the image into memory the attacker cannot reach, verify the copy, and jump into the copy. Where the image must run from flash, flash encryption with a key the attacker lacks closes the window, which is why the ESP32 documentation pairs the two features.

```python id="toctou"
def run_from_flash(fuses, flash, attacker_swaps):
    ok, why = verify_stage(fuses, flash.img)        # the check reads flash
    if attacker_swaps:
        flash.img = dict(flash.img, code=b'attacker code')
    if ok:                                          # and so does the jump
        print(f'  check said "{why}"; executing: {flash.img["code"].decode()}')


def run_from_sram(fuses, flash, attacker_swaps):
    copy = {k: (dict(v) if isinstance(v, dict) else v) for k, v in flash.img.items()}
    ok, why = verify_stage(fuses, copy)             # check the copy
    if attacker_swaps:
        flash.img = dict(flash.img, code=b'attacker code')
    if ok:                                          # and run the copy
        print(f'  check said "{why}"; executing: {copy["code"].decode()}')
```

```text id="vboot-out-3"
7. verify in flash, run from flash, attacker swaps in between
  check said "ok: v9, key slot 1"; executing: app code v9
  check said "ok: v9, key slot 1"; executing: attacker code
8. copy to SRAM, verify the copy, run the copy
  check said "ok: v9, key slot 1"; executing: app code v9
```

![A timeline with two rows. Top row, execute in place: a verify interval reading flash, then a gap labelled the window, then an execute interval reading flash; an attacker arrow strikes the flash during the gap and the execute box is coloured red. Bottom row, copy first: a copy interval from flash to SRAM, a verify interval reading SRAM, an execute interval reading SRAM; the attacker arrow strikes flash but the SRAM boxes stay green.](figures/toctou-window.svg)

*Figure 5. The time-of-check to time-of-use window. Verifying and executing the same copy in memory the attacker cannot write removes it.*

**Parsing before verifying.** The header must be parsed to find the signature, so some code runs on attacker-controlled bytes before any signature is checked. Length fields, offsets and counts in that header are the attack surface: a length copied into a fixed buffer, an offset that points outside the image, a segment count that overflows a table. Every field read before verification needs a bound check against the buffer and against the image, as step 1 of the sequence does, and the parser should be small enough to review line by line. Several commercial boot ROMs have been broken through this path.

**Glitchable checks.** A verified boot ends in a branch: if the signature verified, jump. A **fault injection** attack, a brief dip in the supply voltage or a clock pulse too short to let a flip-flop settle, can make the core skip an instruction or load a wrong value, and a single skipped branch turns a refusal into a jump. The 2024 report by Courk on the ESP32-C3 and ESP32-C6 boot ROMs is a careful example. The ROM repeats its check of the verification result several times to defeat a single skipped compare, so the author looked elsewhere and found a compressed instruction that loads the length 8 for a header copy; one glitch changed the register to 0x208, which is 512 bytes more than intended, and the oversized copy overflowed a stack buffer with attacker-prepared bytes from flash. Redundant comparisons, random delays, hardware glitch detectors and code written so that no single bit flip changes the decision are the defences, and [the fault-injection chapter on secure boot](/faults-against-secure-boot) measures how well each works.

**Debug left open.** A JTAG or SWD port that still works on a shipped device lets an attacker halt the core after the ROM has verified an image and before it jumps, change the program counter, read the fuses, or program fuse slots that were left blank. Secure boot without a locked or authenticated debug port protects only against attackers who do not open the case. [The debug chapter](/debug-ports-as-attack-surface#debug-auth) covers what locking means on RISC-V and Arm.

**Downgrade and key hygiene.** Without a counter, every signed image ever shipped stays bootable. Without revoking unused slots, anyone with fuse access adds a key. Development keys that still verify on production parts, a single key with no plan for rotation, and a private key kept on a build server rather than in a hardware module are management failures that bypass the ROM's check without touching the ROM.

**What the chain cannot see.** A verified boot proves which image was loaded. It says nothing about what that image does with attacker-supplied input after it starts, so an exploitable bug in a verified application is as exploitable as ever; the chain gives the owner a trustworthy place to deliver the fix, and a counter to make the fix stick.

<Quiz id="q6" />

## Detection and recovery {#resilience}

Refusing to boot a bad image protects the device and at the same time takes it out of service. NIST SP 800-193 asks for three capabilities together: **protection**, so that firmware and critical data can be changed only through an authenticated update; **detection**, so that corruption of firmware or data is noticed before the corrupted code runs or is used; and **recovery**, so that the device can return to a state of integrity after detection, from a protected copy or from an external source under administrative control. The guidelines name a root of trust for each capability, the RTU for update, the RTD for detection and the RTRec for recovery, and allow them to be the same component, which on a microcontroller they usually are: the boot ROM.

A verified boot is the RTD of the first link, since it detects an image that does not verify. Recovery adds the second half. The common designs are two image slots, so that a failed verification or a crashing new image falls back to the previous one, which is what both the ESP32-C6 bootloader and the OpenTitan ROM do; a protected golden image in a region the normal update path cannot write; and a recovery mode in the ROM that accepts a signed image over a serial or USB link, again checked against the fused key digest, so that recovery itself cannot be used to install arbitrary code. A watchdog that resets the chip when the new image fails to confirm within a time limit converts a hang into a detected failure. The recovery copy needs the same protection as the primary one, since an attacker who can corrupt both has a permanent denial of service; the guidelines require that it be writable only through the same authenticated path.

<Quiz id="q7" />

## The same idea on a PC: UEFI Secure Boot {#uefi}

Application processors run the same chain with different names. On a PC the UEFI platform firmware is the root, protected by the flash controller and, on recent machines, by a separate hardware root of trust that verifies it before the main cores start. The UEFI specification defines four authenticated variables: the **platform key** (PK), owned by the machine's manufacturer, which authorises changes to the **key exchange keys** (KEK), which authorise changes to the **signature database** (db) and the **forbidden signature database** (dbx). The firmware runs a boot loader or driver only if its signature, or its hash, is in db and not in dbx. The dbx plays the part of the revocation bits, with room for thousands of entries rather than three, and a signed update to dbx is how a compromised loader is retired across a fleet. Linux distributions boot through a small loader signed by a key in db, which then verifies the distribution's own kernels, adding one link to the chain. Anti-rollback uses dbx entries and revocation counters in the loader rather than fuses. The structure is identical to the microcontroller's: an immutable anchor, a stored set of trusted keys, a stored set of forbidden ones, and a check before every jump.

<Quiz id="q8" />

## A last exercise: design the fuse budget {#exercise}

A vendor plans a product with a ten-year life, a secure-boot ROM like the one in this chapter, and 512 fuse bits available for secure boot. It wants three key slots with revocation bits, an aggressive-revocation bit, an enable bit, and a unary security-version counter in the remaining bits. How many security releases can the counter support, and which of the chapter's pitfalls does this budget leave open?

> [!SOLUTION] Show solution
>
> 1. Three slots of 32 bytes take
>
>    $$
>    3 \times 256 = 768 \text{ bits},
>    $$
>
>    which already exceeds the 512 available. The vendor has to drop to a single key slot (256 bits) or store one digest of a table of keys and verify the table in the ROM, as OpenTitan does with its key partitions.
> 2. With one slot: 256 bits for the digest, 1 revocation bit, 1 aggressive bit and 1 enable bit leave
>
>    $$
>    512 - 256 - 3 = 253
>    $$
>
>    bits for the counter, so 253 security releases, far more than a ten-year product needs.
> 3. The design leaves no way to rotate the key: revoking the single slot bricks the device, and aggressive revocation with one key turns a single mis-signed update into a brick. A second slot with its revocation bit costs 257 bits, 4 more than the 253 the counter has, so the real finding is that 512 bits is too small a budget for a product that will ever need to rotate a key.

The next chapter turns from refusing bad images to recording which images ran: [measured boot, TPM registers, DICE and remote attestation](/measured-boot-and-remote-attestation#measured-boot).

## Sources {#sources}

- NIST Special Publication 800-193, Platform Firmware Resiliency Guidelines, May 2018.
- Espressif, ESP-IDF Programming Guide for the ESP32-C6: Secure Boot v2, and Over The Air Updates (anti-rollback).
- lowRISC, OpenTitan documentation: Secure Boot.
- Unified EFI Forum, UEFI Specification version 2.10, Secure Boot and Driver Signing.
- Courk, "Fault Injection Attacks against the ESP32-C3 and ESP32-C6", blog post, January 2024.
