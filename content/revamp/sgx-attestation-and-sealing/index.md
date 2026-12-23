---
title: "Intel SGX II: Sealing, Local Attestation and Remote Attestation (EPID and DCAP)"
slug: "sgx-attestation-and-sealing"
date: "2026-12-23"
updated: "2026-12-23"
description: "An enclave loses its memory when it exits and nobody outside can see what runs inside it. This chapter follows the keys that EGETKEY derives from a processor's fused root keys through sealing, local attestation with EREPORT, remote attestation with the quoting enclave under EPID and DCAP, and the TCB recovery that follows a microcode fix."
tags: [hardware-security, intel-sgx, enclave, sealing, attestation, egetkey, ereport, quoting-enclave, epid, dcap, tcb-recovery]
series: "Hardware Security"
series_order: 47
teaches: [hws-sgx-sealing-keys, hws-sgx-local-attestation, hws-sgx-remote-attestation, hws-sgx-tcb-recovery]
mentions: [hws-mrenclave-measurement, certificates-pki]
prerequisites: [intel-sgx-enclaves-and-measurement]
merged_from: []
---

The [previous chapter](/intel-sgx-enclaves-and-measurement) built an enclave: pages in the EPC that the EPCM guards, and a measurement, MRENCLAVE, that the processor computes while the enclave is loaded. Two problems remain once the enclave runs. Its memory disappears when it exits, so any key it generated is gone unless it can store the key somewhere the operating system cannot read. And a remote user who sends it a password has, so far, no reason to believe that the right code is running inside a real enclave at all, since the operating system that forwards the connection is exactly the party the enclave distrusts.

Sealing solves the first problem and attestation the second, and both rest on a single instruction, EGETKEY, that derives keys from roots fused into the processor. This chapter follows those keys: how an enclave seals data to itself or to its signer, how two enclaves on one processor prove their identities to each other with EREPORT, how a quoting enclave turns that local proof into a signature a remote party can check under the old EPID scheme and the current DCAP scheme, and what happens to all of these keys when a microcode update changes the hardware's security version. A toy model in Python plays through each step.

**Prerequisites:** [Intel SGX I](/intel-sgx-enclaves-and-measurement) for the enclave model, the EPC and how MRENCLAVE and MRSIGNER are computed; [public-key certificates and the chains that sign them](/cryptography-for-operating-systems) for the chain-of-trust vocabulary used in the DCAP section.

## Two identities and the versions beside them {#identities}

Every key in this chapter is bound to some subset of a small set of fields that the processor knows about a loaded enclave. All but the last live in the enclave's SECS and were fixed by the time EINIT succeeded, so no enclave can change its own; CPUSVN belongs to the processor and enters a derivation as the version the key is requested for.

| Field | Size | Meaning |
|---|---|---|
| MRENCLAVE | 32 bytes | the [measurement](/intel-sgx-enclaves-and-measurement#measurement): a SHA-256 over the pages and their placement |
| MRSIGNER | 32 bytes | SHA-256 of the public key that signed the enclave's SIGSTRUCT |
| ISVPRODID | 2 bytes | a product number the signer chooses |
| ISVSVN | 2 bytes | the enclave's security version, chosen by the signer |
| ATTRIBUTES | 16 bytes | flags such as DEBUG and PROVISIONKEY, with the enabled XSAVE features |
| CPUSVN | 16 bytes | the security version of the hardware and microcode, one component per TCB element |

Anati, Gueron, Johnson and Scarlata, who described these mechanisms for Intel in 2013 (HASP), call MRENCLAVE the **enclave identity** and MRSIGNER the **sealing identity**. The first names one exact build; the second names everything a signer has published. ISVPRODID separates products that share a signer, and ISVSVN orders the releases of one product by security, so that a build that fixes a vulnerability carries a higher ISVSVN than the build it replaces, while releases that only add features may share one. CPUSVN plays the same role for the hardware: its sixteen components are raised by microcode and firmware updates that close SGX-relevant holes, and the section on [TCB recovery](#tcb) is about what that does to every key.

## EGETKEY: every key from two fused roots {#egetkey}

Each SGX processor holds two fused root keys that no software can read: a **root seal key**, generated at manufacture and not kept by Intel, and a **root provisioning key**, which Intel generates, fuses in and keeps a copy of. EGETKEY, and EREPORT on a target's behalf, are the only ways to use them. The enclave fills a KEYREQUEST structure that names the key it wants, the identities the key should depend on and the versions it should be derived for, and the instruction returns a 128-bit key that is a function of a root key, those request fields, and the calling enclave's own identity fields. The enclave never sees a root key, and no two requests with different inputs give the same key.

Five key names exist. The **seal key** is for the enclave's own data. The **report key** is the MAC key of local attestation, described in the next section. The **provisioning key** and **provisioning seal key** are available only to enclaves whose ATTRIBUTES carry the PROVISIONKEY flag, which the launch policy grants to Intel's own provisioning enclaves; the provisioning key is derived from the root provisioning key, without the owner epoch (below), so that Intel, which keeps that root, can compute it for a processor and recognise the processor when it first asks for attestation credentials. The **EINIT token key** belongs to the [launch enclave](/intel-sgx-enclaves-and-measurement#lifecycle). Seal, report and EINIT token keys come from the root seal key, which nobody but the processor holds, and the provisioning seal key mixes in both roots, so what a provisioning enclave seals is closed to Intel too.

![A tree. At the top two boxes: root seal key, fused at manufacture and never readable, Intel keeps no copy; and root provisioning key, fused at manufacture, Intel keeps a copy. Both feed a box labelled EGETKEY listing the inputs it mixes in: key name, owner epoch, attributes, CPUSVN (requested, not newer than current), and for seal keys ISVPRODID, ISVSVN (requested, not newer than the enclave's), MRENCLAVE if the policy says so, MRSIGNER if the policy says so, and a 32-byte KEYID. Four leaves below: seal key bound to MRENCLAVE (one build only), seal key bound to MRSIGNER plus ISVPRODID (every release of the product), report key (bound to the target's MRENCLAVE and a KEYID; for EREPORT and its verifier), and provisioning keys (from the root provisioning key; PROVISIONKEY attribute required; derived without the owner epoch so Intel can compute them).](figures/key-tree.svg)

*Figure 1. Every key is derived by EGETKEY from one of two fused roots: seal, report and EINIT token keys from the root seal key, provisioning keys from the root provisioning key that Intel also holds. The request chooses which identity fields enter the derivation and for which security versions the key is derived.*

For a seal key, the derivation mixes in the key name, the owner epoch, the enclave's ATTRIBUTES (masked by the request, but DEBUG is always included, so a debug build can never derive a production key), ISVPRODID, a requested ISVSVN, a requested CPUSVN, the 32-byte KEYID the enclave supplies, and then, according to the **key policy** bits of the request, MRENCLAVE, MRSIGNER or both. The policy is the heart of sealing:

- **Sealing to MRENCLAVE** gives a key that only this exact build, on this processor, can derive again. A patched build has a different MRENCLAVE and a different key, so data sealed this way is lost across updates unless the old build runs once more and re-seals it.
- **Sealing to MRSIGNER** gives a key that every enclave with the same MRSIGNER and ISVPRODID can derive on this processor. A patched release reads what its predecessor stored. Later additions let the signer also bind the key to a configuration id or a family id, and to drop ISVPRODID so that several products of one signer share data.

Two version rules make the MRSIGNER policy safe to use. The requested ISVSVN may be the enclave's own or any lower value, never a higher one, and the requested CPUSVN must not be newer than the processor's current CPUSVN in any component. So a new release can reproduce every key its predecessors used and migrate their data, while an old, vulnerable release that the operating system loads on purpose cannot derive the keys of the release that fixed it. The **owner epoch** is a value the platform owner sets through the firmware; changing it changes every seal, report and launch-token key at once, while the provisioning key and provisioning seal key, which omit it, stay the same; this is how an owner renders all sealed data on a machine unreadable before passing it on and readable again by restoring the value.

The toy model derives keys with HMAC-SHA256 in place of the hardware's derivation function and has a single root, since it never derives a provisioning key; the structure of the inputs is what matters here. The helper functions it calls (`kdf`, `svn_le`) are in the toy model's module, listed in full at the end of the [remote attestation](#remote) section.

```python id="egetkey-core"
    def egetkey(self, enc, keyname, policy=('MRENCLAVE',), isvsvn=None, cpusvn=None, keyid='0' * 64):
        """derive a key for the calling enclave `enc`; policy names the identities the key is bound to"""
        isvsvn = enc.isvsvn if isvsvn is None else isvsvn
        cpusvn = self.cpusvn if cpusvn is None else list(cpusvn)
        if keyname not in KEY_NAMES:
            raise ValueError('unknown key name')
        if isvsvn > enc.isvsvn:
            raise PermissionError('ISVSVN newer than the enclave')
        if not svn_le(cpusvn, self.cpusvn):
            raise PermissionError('CPUSVN newer than the platform')
        if keyname == 'REPORT':
            return kdf(self.root, keyname, enc.attributes, self.owner_epoch, enc.mrenclave, keyid, self.cpusvn)
        fields = [keyname, enc.isvprodid, isvsvn, self.owner_epoch, enc.attributes]
        fields.append(enc.mrenclave if 'MRENCLAVE' in policy else '-')
        fields.append(enc.mrsigner if 'MRSIGNER' in policy else '-')
        fields += [keyid, cpusvn]
        return kdf(self.root, *fields)
```

A wallet enclave from a signer called Acme ships as release 1.0 with ISVSVN 1 and later as release 2.0 with ISVSVN 2, and Acme also ships an unrelated product. The demo asks for seal keys under both policies.

```python title="seal_demo.py"
"""Sealing keys from EGETKEY: the two policies, two versions of one enclave, and the SVN rule."""
from sgxmodel import Platform, Enclave

cpu = Platform(root=b'fused-root-seal-key-of-this-cpu', cpusvn=[2] + [1] * 15)
wallet_v1 = Enclave(code='wallet 1.0', signer='Acme', isvprodid=7, isvsvn=1)
wallet_v2 = Enclave(code='wallet 2.0', signer='Acme', isvprodid=7, isvsvn=2)   # patched build, same signer
other = Enclave(code='notes 1.0', signer='Acme', isvprodid=8, isvsvn=1)        # another Acme product

k1 = cpu.egetkey(wallet_v1, 'SEAL', policy=('MRENCLAVE',))
k2 = cpu.egetkey(wallet_v2, 'SEAL', policy=('MRENCLAVE',))
print('MRENCLAVE policy, v1 and v2 agree:', k1 == k2)
s1 = cpu.egetkey(wallet_v1, 'SEAL', policy=('MRSIGNER',))
s2 = cpu.egetkey(wallet_v2, 'SEAL', policy=('MRSIGNER',), isvsvn=1)           # v2 asks for the v1 key
print('MRSIGNER policy, v2 asking for ISVSVN 1:', s1 == s2)
print('MRSIGNER policy, other Acme product:', cpu.egetkey(other, 'SEAL', policy=('MRSIGNER',)) == s1)
try:
    cpu.egetkey(wallet_v1, 'SEAL', policy=('MRSIGNER',), isvsvn=2)              # v1 asks for the v2 key
except PermissionError as e:
    print('v1 asking for ISVSVN 2:', e)
other_cpu = Platform(root=b'a-different-fused-root-key', cpusvn=[2] + [1] * 15)
print('same enclave on another processor:', other_cpu.egetkey(wallet_v1, 'SEAL') == k1)
```

```text id="seal-output"
MRENCLAVE policy, v1 and v2 agree: False
MRSIGNER policy, v2 asking for ISVSVN 1: True
MRSIGNER policy, other Acme product: False
v1 asking for ISVSVN 2: ISVSVN newer than the enclave
same enclave on another processor: False
```

Release 2.0 recovers the key that release 1.0 sealed with because it may ask for ISVSVN 1; release 1.0 cannot obtain the ISVSVN 2 key. The other Acme product has a different ISVPRODID and gets a different key although the signer is the same, and the same enclave on another processor gets a different key because the root differs.

**What sealing provides.** With the seal key in hand, the enclave encrypts and authenticates its data with an authenticated cipher such as [AES-GCM](/cipher-modes-for-memory-and-storage#gcm) and hands the blob to the operating system to store; the SDK's sealing functions do this and seal to MRSIGNER unless told otherwise. The key never leaves the enclave, so the operating system can neither read the blob nor alter it undetected. Two things sealing does not provide. It gives no **freshness**: the operating system can present a blob that is older than the latest one, so a wallet that stores a spending counter in sealed form can be rolled back; defending against that needs a [monotonic counter in trusted hardware](/trusted-execution-environments-concepts#requirements) or a remote service, since the platform services Intel once offered for this are discontinued. And it gives no protection to the key while it is in use: an attack that reads enclave memory, as the [TCB recovery section](#tcb) shows, reads the seal key too.

<Quiz id="q1" />

## Local attestation: EREPORT and the report key {#local}

Enclave A wants to convince enclave B, running under the same processor, that it is the build with a particular MRENCLAVE, so that B will share a key with it or trust its results. The operating system carries the messages between them and may replace any of them. A signature would do, but enclave A has no key that B could trust. What they share is the processor, and the processor can derive a key for B that A cannot derive and still use that key on A's behalf, once, under its own control. That is EREPORT.

A **REPORT** is a 432-byte structure in three parts: a 384-byte body holding A's CPUSVN, ATTRIBUTES, MRENCLAVE, MRSIGNER, ISVPRODID, ISVSVN and a 64-byte REPORTDATA field that A fills freely; a 32-byte KEYID; and a 16-byte MAC over the body. EREPORT takes a **TARGETINFO** structure naming the intended verifier by its MRENCLAVE, ATTRIBUTES and MISCSELECT, and computes the MAC with AES-128-CMAC under a report key derived from the root key, the target's identity fields, the processor's current CPUSVN and the KEYID. Because EREPORT runs in microcode and reads A's identity from A's SECS, A cannot put a false MRENCLAVE into the body. Because the report key is derived from B's MRENCLAVE, only an enclave that measures to B can later ask EGETKEY for it.

![Two enclaves on one processor with the operating system between them. Step 1: B sends A its TARGETINFO (MRENCLAVE_B, attributes) and a nonce, through the OS. Step 2: A runs EREPORT with that TARGETINFO and REPORTDATA = hash of A's public key and the nonce; the processor fills the 384-byte body from A's SECS, picks a KEYID, derives the report key for MRENCLAVE_B and computes a 16-byte CMAC. Step 3: the REPORT travels to B through the OS. Step 4: B runs EGETKEY asking for its report key with the report's KEYID. Step 5: B recomputes the CMAC over the body and compares; a match means a genuine enclave with the body's MRENCLAVE ran EREPORT on this processor. Step 6: B reciprocates with a report targeted at A.](figures/local-attestation.svg)

*Figure 2. Local attestation. The report key depends on the verifier's identity, so only B can recompute the MAC, and only EREPORT could have produced it.*

The exchange, with the operating system carrying every message:

1. B sends A its TARGETINFO and a fresh nonce.
2. A puts a hash of its public key and the nonce in REPORTDATA and executes EREPORT with B's TARGETINFO.
3. The REPORT travels to B.
4. B calls EGETKEY for its report key, passing the report's KEYID, and recomputes the CMAC over the body.
5. If the tags match, B reads MRENCLAVE, MRSIGNER, ISVSVN and ATTRIBUTES from the body and decides whether this is an enclave it trusts. The hash in REPORTDATA binds A's public key to the attested identity, so a key exchange can follow without the operating system inserting its own key.
6. B reciprocates with a report targeted at A, and both sides derive a shared session key.

The toy model's EREPORT builds the body from the enclave's fields, picks a KEYID, derives the report key for the target's identity and computes the tag; the target's check derives its own report key for that KEYID and compares. Both are in the helper module listed in full at the end of the [remote attestation](#remote) section.

```python title="local_demo.py"
"""Local attestation: enclave A proves to enclave B, on the same processor, what it is."""
from sgxmodel import Platform, Enclave, h

cpu = Platform(root=b'fused-root-seal-key-of-this-cpu', cpusvn=[2] + [1] * 15)
a = Enclave(code='wallet 2.0', signer='Acme', isvprodid=7, isvsvn=2)
b = Enclave(code='key store 1.3', signer='Acme', isvprodid=9, isvsvn=4)
c = Enclave(code='spy 0.1', signer='Mallory', isvprodid=1, isvsvn=1)

nonce = 'challenge-4711'                              # B's freshness challenge
report = cpu.ereport(a, b.targetinfo(), reportdata=h('A public key', nonce))
print('B verifies A:', cpu.verify_report(b, report))
print('C verifies the same report:', cpu.verify_report(c, report))
print('MRENCLAVE in the report is A:', report.body['mrenclave'] == a.mrenclave)
print('report data matches the nonce:', report.body['reportdata'] == h('A public key', nonce))

forged = cpu.ereport(c, b.targetinfo(), reportdata='anything')
forged.body['mrenclave'] = a.mrenclave                 # C claims to be A
print('B verifies the forged report:', cpu.verify_report(b, forged))

report_back = cpu.ereport(b, a.targetinfo(), reportdata=h('B public key', nonce))
print('A verifies B:', cpu.verify_report(a, report_back))
```

```text id="local-output"
B verifies A: True
C verifies the same report: False
MRENCLAVE in the report is A: True
report data matches the nonce: True
B verifies the forged report: False
A verifies B: True
```

The spy enclave C has a report that EREPORT made about C; editing the MRENCLAVE field in the body breaks the MAC, and C cannot recompute it because EGETKEY gives C only C's own report key. The same logic defeats the operating system, which has no report key at all.

Local attestation is symmetric cryptography and that fixes its scope. The MAC convinces B and nobody else; B could have produced it herself, so forwarding the report to a third party proves nothing. Both enclaves must sit under the same root key, so the proof never leaves the processor. Turning it into something a remote party can check is the job of a special enclave.

<Quiz id="q2" />

## Remote attestation: from a MAC to a signature {#remote}

A remote verifier can check a signature if it trusts the public key, and a public key can be trusted if someone the verifier trusts vouches for it. SGX places the signing key inside an Intel-signed **quoting enclave** (QE) on the platform. The application enclave attests locally to the QE, exactly as in the previous section; the QE checks the MAC, copies the 384-byte body into a **quote**, signs it with its attestation key, and returns the quote to the application, which forwards it to the remote party. Now the chain of trust rests on how the attestation key itself is vouched for, and SGX has had two answers.

### EPID and the Intel Attestation Service {#epid}

The original scheme used Intel's **Enhanced Privacy ID** (EPID), a group signature scheme by Brickell and Li. All processors of one group share a group public key, and each processor holds its own private key; a verifier with the group key can check that some member signed, without learning which. Intel's **provisioning enclave** obtained the private key during a join protocol with Intel's provisioning service, proving it ran on a genuine processor with the provisioning key that Intel can derive, then sealed the EPID key to its own MRSIGNER so that the QE, which shares Intel's MRSIGNER, could unseal it later. In **unlinkable** mode two quotes from one processor cannot be matched; in **linkable** mode a basename chosen by the verifier makes quotes from the same processor to that verifier recognisable, which is how a service limited one account per machine.

Group signatures put the revocation problem on a central service. A verifier therefore sent each quote to the **Intel Attestation Service** (IAS), which checked the signature against the group key and three revocation lists and answered with a signed report whose status field said OK, or GROUP_OUT_OF_DATE, SW_HARDENING_NEEDED, CONFIGURATION_NEEDED, or one of the revoked states. Every attestation thus went through Intel. Intel announced the end of the service in November 2023 and shut it down on 2 April 2025; the SDK removed EPID support in the same period. EPID remains worth knowing because its properties shaped the attacks in the [TCB recovery section](#tcb).

### DCAP: ECDSA quotes and the PCK chain {#dcap}

The current scheme, **Data Center Attestation Primitives** (DCAP), replaces the group signature with ordinary ECDSA on the P-256 curve and replaces the online service with a chain of X.509 certificates that the verifier can check offline. Its pieces:

- The **Provisioning Certification Enclave** (PCE), signed by Intel, derives the **Provisioning Certification Key** (PCK) with EGETKEY from the provisioning key, so the PCK depends on the processor and on the CPUSVN and the PCE's own SVN under which it was derived.
- Intel's **Provisioning Certification Service** (PCS) issues an X.509 certificate for each PCK, signed by an intermediate certificate authority that the Intel SGX Root CA signs. The PCK cert carries SGX extensions: the platform's PPID, its TCB (the sixteen CPUSVN components and the PCE SVN), and an FMSPC code that identifies the processor family and platform type.
- The QE generates an ECDSA **attestation key**, writes SHA-256 of the public key into the REPORTDATA of a report targeted at the PCE, and the PCE signs that report with the PCK. The signed QE report is the certification of the attestation key; the attestation key never needs Intel's involvement again and is sealed by the QE between uses.

![A chain drawn top to bottom. Intel SGX Root CA (self-signed, pinned by every verifier) signs the Intel SGX PCK Platform CA. That CA signs the PCK cert for one processor at one TCB, with extensions PPID, CPUSVN sixteen components, PCESVN and FMSPC. The PCK, held by the PCE, signs the QE REPORT whose REPORTDATA is the SHA-256 of the attestation public key. The attestation key, held by the quoting enclave, signs the quote: header plus the 384-byte report body of the application enclave. On the right, the collateral the verifier fetches from Intel's PCS once: TCB Info for the FMSPC, QE Identity, and CRLs.](figures/dcap-chain.svg)

*Figure 3. The DCAP chain of trust. Each arrow is a signature the verifier checks; the collateral on the right says which TCB levels and which quoting enclaves are acceptable today.*

The quote has a fixed layout. A 48-byte header holds the version (3 for this format), the attestation key type (ECDSA-256 with P-256), the QE SVN and PCE SVN, a 16-byte QE vendor id and 20 bytes of user data. The 384-byte report body of the application enclave follows, then a length field and the signature data: the 64-byte ECDSA signature over header and body, the 64-byte attestation public key, the 384-byte QE report body, its 64-byte signature by the PCK, optional QE authentication data, and certification data, which in the common form (type 5) is the PEM-encoded PCK cert chain itself. A quote therefore carries everything needed to check it except the trust anchor and the current collateral.

![The quote laid out as a horizontal byte strip. Header 48 bytes: version 3, key type 2, QE SVN, PCE SVN, QE vendor id 16, user data 20. Application report body 384 bytes: CPUSVN, ATTRIBUTES, MRENCLAVE, MRSIGNER, ISVPRODID, ISVSVN, REPORTDATA 64. Signature data length 4. Then: ECDSA signature 64 over header and body; attestation public key 64; QE report body 384 with REPORTDATA = SHA-256 of the attestation public key; QE report signature 64 by the PCK; QE authentication data, variable; certification data type 5, the PEM PCK cert chain, variable. Brackets show which signature covers which bytes.](figures/quote-layout.svg)

*Figure 4. The ECDSA quote. The outer signature covers the header and the application's report body; the QE report inside it is what the PCK signed.*

The verifier, called the [**relying party**](/measured-boot-and-remote-attestation#rats), holds the Intel root public key and fetches collateral from the PCS once: the **TCB Info** for the platform's FMSPC, which lists TCB levels with a status each; the **QE Identity**, which names the MRSIGNER, ISVPRODID and minimum ISVSVN of an acceptable quoting enclave; and revocation lists. With those it checks, in order: the chain from the root to the PCK cert; the PCK's TCB against TCB Info, which yields a status; the PCK's signature on the QE report and the QE report's identity fields against QE Identity; that the QE report's REPORTDATA is the hash of the attestation public key in the quote; the attestation key's signature over header and body; and finally the body itself: the expected MRENCLAVE or MRSIGNER and a minimum ISVSVN, DEBUG clear, and REPORTDATA equal to the hash of the nonce or the channel key that the verifier expects. Intel's quote verification library performs the first five steps; the last is the relying party's policy. Nobody has to contact Intel while a quote is being checked, and a cloud provider or an attestation service such as Intel Trust Authority can run the same steps on the relying party's behalf.

The toy model signs with textbook RSA on two Mersenne primes, a stand-in for ECDSA P-256 that keeps the public-key structure. Its quoting enclave verifies the local report and signs the header and body with the attestation key; the relying party is one function that performs the checks in the order above.

```python id="verify-quote"
def verify_quote(q, trusted_root, tcb_info, qe_identity, expected):
    """the relying party: certificate chain, TCB status, QE identity, attestation key, quote, enclave"""
    pck, ca, root = q['certs']
    if root.public != trusted_root:
        return 'FAIL: root is not the pinned Intel root'
    if not (verify_sig(root.public, ca.tbs(), ca.sig) and verify_sig(ca.public, pck.tbs(), pck.sig)):
        return 'FAIL: certificate chain'
    status = tcb_status(pck.attrs, tcb_info)
    qb = q['qe_report'].body
    if not verify_sig(pck.public, q['qe_report'].body_text(), q['qe_report_sig']):
        return 'FAIL: QE report not signed by the PCK'
    if (qb['mrsigner'], qb['isvprodid']) != (qe_identity['mrsigner'], qe_identity['isvprodid']) \
            or qb['isvsvn'] < qe_identity['min_isvsvn']:
        return 'FAIL: not an acceptable quoting enclave'
    if qb['reportdata'] != h('attestation key', q['att_public']):
        return 'FAIL: attestation key not certified by the QE report'
    if not verify_sig(q['att_public'], signed_part(q['header'], q['body_text']), q['signature']):
        return 'FAIL: quote signature'
    b = q['body']
    if (b['mrenclave'], b['mrsigner']) != (expected['mrenclave'], expected['mrsigner']) \
            or b['isvsvn'] < expected['min_isvsvn'] or 'DEBUG' in b['attributes']:
        return 'FAIL: wrong enclave'
    if b['reportdata'] != expected['reportdata']:
        return 'FAIL: report data (nonce or channel key) does not match'
    return f'OK, TCB {status}'
```

The driver quotes the wallet enclave for a relying party that sent the challenge 9001, then tries three things that must fail: the same quote presented against a new challenge, a quote for a debug build of the same code, and a quote signed with a key that no PCE ever vouched for.

```text id="remote-output"
genuine quote: OK, TCB UpToDate
old quote, new challenge: FAIL: report data (nonce or channel key) does not match
debug-mode enclave: FAIL: wrong enclave
forged quote, uncertified key: FAIL: attestation key not certified by the QE report
```

<details><summary>Full program: remote_demo</summary>

```python title="remote_demo.py"
"""Remote attestation in the DCAP style: a quote, its certificate chain, and a relying party checking both."""
from sgxmodel import Platform, Enclave, SigningKey, Certificate, verify_sig, tcb_status, h

# ---- Intel's side, done once: a root, an intermediate CA and the per-processor PCK certificate ----------
root_key, pck_ca_key = SigningKey(1279, 2203), SigningKey(521, 607)
root_cert = Certificate('Intel SGX Root CA', root_key.public, {}, 'Intel SGX Root CA', root_key)
pck_ca_cert = Certificate('Intel SGX PCK Platform CA', pck_ca_key.public, {}, 'Intel SGX Root CA', root_key)
cpu = Platform(root=b'fused-root-seal-key-of-this-cpu', cpusvn=[2] + [1] * 15)
pck_key = SigningKey(107, 127)                          # the PCE derives it from the root key and the TCB
pck_cert = Certificate('PCK of this processor', pck_key.public,
                       {'cpusvn': tuple(cpu.cpusvn), 'pcesvn': 11, 'fmspc': '00906ED50000'},
                       'Intel SGX PCK Platform CA', pck_ca_key)
tcb_info = [{'cpusvn': [2] + [1] * 15, 'pcesvn': 11, 'status': 'UpToDate'},
            {'cpusvn': [1] * 16, 'pcesvn': 10, 'status': 'OutOfDate'}]
qe_identity = {'mrsigner': h('signer', 'Intel'), 'isvprodid': 1, 'min_isvsvn': 8}

# ---- the platform: the quoting enclave makes an attestation key and the PCE certifies it ------------------
qe = Enclave(code='quoting enclave 1.22', signer='Intel', isvprodid=1, isvsvn=8)
pce = Enclave(code='PCE 1.22', signer='Intel', isvprodid=2, isvsvn=11, attributes='INIT,PROVISIONKEY')
att_key = SigningKey(61, 89)                            # generated inside the QE, never leaves it unsealed
qe_report = cpu.ereport(qe, pce.targetinfo(), reportdata=h('attestation key', att_key.public))
assert cpu.verify_report(pce, qe_report)                # local attestation QE -> PCE
qe_report_sig = pck_key.sign(qe_report.body_text())     # the PCE signs the QE report with the PCK key


def signed_part(header, body_text):
    return f'{sorted(header.items())}|{body_text}'


def make_quote(app_report):
    """the quoting enclave: verify the local report, then sign its body with the attestation key"""
    assert cpu.verify_report(qe, app_report)
    header = {'version': 3, 'att_key_type': 'toy RSA (ECDSA P-256 in hardware)',
              'qe_svn': qe.isvsvn, 'pce_svn': 11}
    return {'header': header, 'body': app_report.body, 'body_text': app_report.body_text(),
            'signature': att_key.sign(signed_part(header, app_report.body_text())),
            'att_public': att_key.public, 'qe_report': qe_report, 'qe_report_sig': qe_report_sig,
            'certs': [pck_cert, pck_ca_cert, root_cert]}


def verify_quote(q, trusted_root, tcb_info, qe_identity, expected):
    """the relying party: certificate chain, TCB status, QE identity, attestation key, quote, enclave"""
    pck, ca, root = q['certs']
    if root.public != trusted_root:
        return 'FAIL: root is not the pinned Intel root'
    if not (verify_sig(root.public, ca.tbs(), ca.sig) and verify_sig(ca.public, pck.tbs(), pck.sig)):
        return 'FAIL: certificate chain'
    status = tcb_status(pck.attrs, tcb_info)
    qb = q['qe_report'].body
    if not verify_sig(pck.public, q['qe_report'].body_text(), q['qe_report_sig']):
        return 'FAIL: QE report not signed by the PCK'
    if (qb['mrsigner'], qb['isvprodid']) != (qe_identity['mrsigner'], qe_identity['isvprodid']) \
            or qb['isvsvn'] < qe_identity['min_isvsvn']:
        return 'FAIL: not an acceptable quoting enclave'
    if qb['reportdata'] != h('attestation key', q['att_public']):
        return 'FAIL: attestation key not certified by the QE report'
    if not verify_sig(q['att_public'], signed_part(q['header'], q['body_text']), q['signature']):
        return 'FAIL: quote signature'
    b = q['body']
    if (b['mrenclave'], b['mrsigner']) != (expected['mrenclave'], expected['mrsigner']) \
            or b['isvsvn'] < expected['min_isvsvn'] or 'DEBUG' in b['attributes']:
        return 'FAIL: wrong enclave'
    if b['reportdata'] != expected['reportdata']:
        return 'FAIL: report data (nonce or channel key) does not match'
    return f'OK, TCB {status}'


if __name__ == '__main__':
    app = Enclave(code='wallet 2.0', signer='Acme', isvprodid=7, isvsvn=2)
    nonce = 'challenge-9001'
    want = {'mrenclave': app.mrenclave, 'mrsigner': app.mrsigner, 'min_isvsvn': 2,
            'reportdata': h('channel key', nonce)}
    quote = make_quote(cpu.ereport(app, qe.targetinfo(), reportdata=h('channel key', nonce)))
    print('genuine quote:', verify_quote(quote, root_key.public, tcb_info, qe_identity, want))
    want_new = dict(want, reportdata=h('channel key', 'challenge-9002'))
    print('old quote, new challenge:', verify_quote(quote, root_key.public, tcb_info, qe_identity, want_new))
    debug = Enclave(code='wallet 2.0', signer='Acme', isvprodid=7, isvsvn=2, attributes='INIT,DEBUG')
    dq = make_quote(cpu.ereport(debug, qe.targetinfo(), reportdata=h('channel key', nonce)))
    print('debug-mode enclave:', verify_quote(dq, root_key.public, tcb_info, qe_identity, want))
    fake_key = SigningKey(31, 19)                       # an attacker's own key, never certified by a PCE
    forged = dict(quote, att_public=fake_key.public,
                  signature=fake_key.sign(signed_part(quote['header'], quote['body_text'])))
    print('forged quote, uncertified key:', verify_quote(forged, root_key.public, tcb_info, qe_identity, want))
```

</details>

<details><summary>The helper module sgxmodel, imported by every demo</summary>

```python title="sgxmodel.py"
"""A toy model of the SGX key, report and quote mechanisms.

The structure follows the architecture: one root key per processor, EGETKEY deriving every other key from it,
EREPORT producing a MAC that only the target enclave can recompute, a quoting enclave turning that MAC into a
signature, and a certificate chain binding the signing key to a processor at a stated security version.
The primitives are stand-ins: HMAC-SHA256 plays the role of the hardware's key-derivation function and of
AES-128-CMAC, and textbook RSA on two Mersenne primes plays the role of ECDSA P-256. Everything is deterministic.
"""
import hashlib
import hmac

KEY_NAMES = ('EINITTOKEN', 'PROVISION', 'PROVISION_SEAL', 'REPORT', 'SEAL')
SVN_COMPONENTS = 16                 # CPUSVN is 16 bytes, one security version per TCB component


def h(*parts):
    """SHA-256 over the parts, each rendered as text; the toy's hash for identities and report data"""
    return hashlib.sha256('|'.join(str(p) for p in parts).encode()).hexdigest()


def kdf(root, *fields):
    """128-bit key derived from the root key and the fields, in order (the hardware's derivation function)"""
    msg = '|'.join(str(f) for f in fields).encode()
    return hmac.new(root, msg, hashlib.sha256).hexdigest()[:32]


def mac(key, message):
    """16-byte tag, the toy's AES-128-CMAC"""
    return hmac.new(bytes.fromhex(key), message.encode(), hashlib.sha256).hexdigest()[:32]


def svn_le(a, b):
    """CPUSVN order: a is not newer than b when no component of a exceeds the same component of b"""
    return all(x <= y for x, y in zip(a, b))


class Enclave:
    """what the hardware knows about a loaded enclave: its two identities, product id, SVN and attributes"""

    def __init__(self, code, signer, isvprodid, isvsvn, attributes='INIT'):
        self.mrenclave = h('code', code)
        self.mrsigner = h('signer', signer)
        self.isvprodid, self.isvsvn, self.attributes = isvprodid, isvsvn, attributes
        self.name = code

    def targetinfo(self):
        return (self.mrenclave, self.attributes)


class Report:
    """the REPORT structure: a body of 384 bytes, a 32-byte KEYID and a 16-byte MAC over the body"""

    def __init__(self, body, keyid, tag):
        self.body, self.keyid, self.mac = body, keyid, tag

    def body_text(self):
        return '|'.join(f'{k}={v}' for k, v in sorted(self.body.items()))


class Platform:
    """one processor: a fused root key, the current CPUSVN and the owner epoch"""

    def __init__(self, root, cpusvn, owner_epoch=0):
        self.root, self.cpusvn, self.owner_epoch = root, list(cpusvn), owner_epoch
        self.keyid_counter = 0

    # ---- EGETKEY ----------------------------------------------------------------------------------------
    def egetkey(self, enc, keyname, policy=('MRENCLAVE',), isvsvn=None, cpusvn=None, keyid='0' * 64):
        """derive a key for the calling enclave `enc`; policy names the identities the key is bound to"""
        isvsvn = enc.isvsvn if isvsvn is None else isvsvn
        cpusvn = self.cpusvn if cpusvn is None else list(cpusvn)
        if keyname not in KEY_NAMES:
            raise ValueError('unknown key name')
        if isvsvn > enc.isvsvn:
            raise PermissionError('ISVSVN newer than the enclave')
        if not svn_le(cpusvn, self.cpusvn):
            raise PermissionError('CPUSVN newer than the platform')
        if keyname == 'REPORT':
            return kdf(self.root, keyname, enc.attributes, self.owner_epoch, enc.mrenclave, keyid, self.cpusvn)
        fields = [keyname, enc.isvprodid, isvsvn, self.owner_epoch, enc.attributes]
        fields.append(enc.mrenclave if 'MRENCLAVE' in policy else '-')
        fields.append(enc.mrsigner if 'MRSIGNER' in policy else '-')
        fields += [keyid, cpusvn]
        return kdf(self.root, *fields)

    # ---- EREPORT ----------------------------------------------------------------------------------------
    def ereport(self, enc, target, reportdata):
        """a report about `enc`, verifiable only by the enclave whose TARGETINFO is `target`"""
        body = {'cpusvn': self.cpusvn, 'attributes': enc.attributes, 'mrenclave': enc.mrenclave,
                'mrsigner': enc.mrsigner, 'isvprodid': enc.isvprodid, 'isvsvn': enc.isvsvn,
                'reportdata': reportdata}
        self.keyid_counter += 1
        keyid = h('keyid', self.keyid_counter)
        tmrenclave, tattributes = target
        report_key = kdf(self.root, 'REPORT', tattributes, self.owner_epoch, tmrenclave, keyid, self.cpusvn)
        rep = Report(body, keyid, '')
        rep.mac = mac(report_key, rep.body_text())
        return rep

    def verify_report(self, enc, rep):
        """what a target enclave does: fetch its own report key for the report's KEYID and recompute the MAC"""
        key = self.egetkey(enc, 'REPORT', keyid=rep.keyid)
        return hmac.compare_digest(mac(key, rep.body_text()), rep.mac)


# ---- a toy signature scheme (textbook RSA on Mersenne primes; the real quotes use ECDSA P-256) -------------
MERSENNE = {19: 2 ** 19 - 1, 31: 2 ** 31 - 1, 61: 2 ** 61 - 1, 89: 2 ** 89 - 1, 107: 2 ** 107 - 1, 127: 2 ** 127 - 1,
            521: 2 ** 521 - 1, 607: 2 ** 607 - 1, 1279: 2 ** 1279 - 1, 2203: 2 ** 2203 - 1}


class SigningKey:
    def __init__(self, p_bits, q_bits, e=65537):
        p, q = MERSENNE[p_bits], MERSENNE[q_bits]
        self.n, self.e = p * q, e
        self.d = pow(e, -1, (p - 1) * (q - 1))

    @property
    def public(self):
        return (self.n, self.e)

    def sign(self, message):
        return pow(int(h(message), 16) % self.n, self.d, self.n)


def verify_sig(public, message, sig):
    n, e = public
    return pow(sig, e, n) == int(h(message), 16) % n


class Certificate:
    """subject public key plus attributes (the TCB of a PCK certificate), signed by an issuer"""

    def __init__(self, subject, public, attrs, issuer_name, issuer_key):
        self.subject, self.public, self.attrs, self.issuer = subject, public, attrs, issuer_name
        self.sig = issuer_key.sign(self.tbs())

    def tbs(self):
        return f'{self.subject}|{self.public}|{sorted(self.attrs.items())}|{self.issuer}'


def tcb_status(pck_attrs, tcb_info):
    """walk the sorted TCB levels; the first level the certificate's SVNs reach gives the status"""
    for level in tcb_info:
        if svn_le(level['cpusvn'], pck_attrs['cpusvn']) and level['pcesvn'] <= pck_attrs['pcesvn']:
            return level['status']
    return 'Unsupported'
```

</details>

<Quiz id="q3" />

<Quiz id="q4" />

## TCB recovery: when the hardware gets a security update {#tcb}

Every key so far was derived for a CPUSVN, and every PCK cert names one. That is deliberate. When a microarchitectural attack is found that lets software read enclave memory, Intel's fix usually arrives as a microcode update that the firmware applies at boot, and the update raises a component of CPUSVN. A **TCB recovery** is the sequence of events that turns this new number into a new state of trust:

1. Intel ships the microcode and publishes an advisory. Platforms that install the firmware update boot with a higher CPUSVN.
2. Intel publishes new TCB Info for the affected FMSPCs: the levels with the new CPUSVN component are UpToDate, and the previous levels become OutOfDate. When the only fix is a software one, as for LVI, no CPUSVN component changes; instead the current level's status becomes SWHardeningNeeded, which tells verifiers that enclaves must be rebuilt with the compiler mitigation. A counter in the collateral, the TCB evaluation data number, increases so verifiers can tell newer collateral from older.
3. On an updated platform the PCE derives a new PCK for the new CPUSVN, the platform fetches the matching PCK cert, and the QE generates a fresh attestation key and has the PCE certify it under the new PCK.
4. Relying parties that use current collateral now see quotes from updated platforms as UpToDate and quotes from the rest as OutOfDate, and decide by policy whether OutOfDate is acceptable for the service in question.

![A horizontal timeline. Left: platform at CPUSVN with first component 2; PCK cert for that TCB; attestation key signed by the PCK; TCB Info says UpToDate. Middle: Intel publishes an advisory and new TCB Info; the level with component 2 becomes OutOfDate and a level with component 3 becomes UpToDate; a key vouched for at the old TCB now verifies as OutOfDate. Right: after the firmware update, the platform boots with component 3; the PCE derives a new PCK, a new PCK cert is fetched, the QE makes a new attestation key; quotes verify as UpToDate. Below: sealed data. EGETKEY with the old CPUSVN still derives the old seal key on the updated platform, so sealed data stays readable; a new seal uses the new CPUSVN, which an unpatched platform cannot derive.](figures/tcb-recovery.svg)

*Figure 5. A TCB recovery. The hardware's security version is part of every derived key and every PCK cert, so the update is visible to verifiers and sealed data survives it.*

Sealed data survives because of the CPUSVN rule in EGETKEY: an updated processor may still derive keys for any older CPUSVN, so the enclave unseals with the CPUSVN stored in the blob's header and may re-seal under the new one, while an unpatched processor cannot derive the new keys. The toy model walks through the same recovery for the wallet and for the TCB levels of a PCK cert.

```text id="tcb-output"
before the advisory: UpToDate
after Intel publishes the new TCB level: OutOfDate
after the update, new PCK certificate: UpToDate
a key certified at the old TCB: OutOfDate
unseal with the old CPUSVN: True
new seal key equals the old one: False
an unpatched machine asking for the new key: CPUSVN newer than the platform
```

<details><summary>Full program: tcb_demo</summary>

```python title="tcb_demo.py"
"""TCB recovery: a microcode update raises CPUSVN; old quotes turn OutOfDate and sealed data stays readable."""
from sgxmodel import Platform, Enclave, Certificate, SigningKey, tcb_status

old_svn, new_svn = [2] + [1] * 15, [3] + [1] * 15
cpu = Platform(root=b'fused-root-seal-key-of-this-cpu', cpusvn=old_svn)
wallet = Enclave(code='wallet 2.0', signer='Acme', isvprodid=7, isvsvn=2)
sealed_with = cpu.egetkey(wallet, 'SEAL', policy=('MRSIGNER',))     # the key in use before the update
ca, pck_public = SigningKey(521, 607), SigningKey(107, 127).public
pck_before = Certificate('PCK', pck_public, {'cpusvn': old_svn, 'pcesvn': 11}, 'CA', ca)
tcb_info = [{'cpusvn': old_svn, 'pcesvn': 11, 'status': 'UpToDate'}]
print('before the advisory:', tcb_status(pck_before.attrs, tcb_info))

tcb_info = [{'cpusvn': new_svn, 'pcesvn': 11, 'status': 'UpToDate'}, dict(tcb_info[0], status='OutOfDate')]
print('after Intel publishes the new TCB level:', tcb_status(pck_before.attrs, tcb_info))

cpu.cpusvn = new_svn                                    # the microcode update is applied and the machine rebooted
pck_after = Certificate('PCK', pck_public, {'cpusvn': new_svn, 'pcesvn': 11}, 'CA', ca)
print('after the update, new PCK certificate:', tcb_status(pck_after.attrs, tcb_info))
print('a key certified at the old TCB:', tcb_status(pck_before.attrs, tcb_info))
print('unseal with the old CPUSVN:', cpu.egetkey(wallet, 'SEAL', ('MRSIGNER',), cpusvn=old_svn) == sealed_with)
print('new seal key equals the old one:', cpu.egetkey(wallet, 'SEAL', policy=('MRSIGNER',)) == sealed_with)
try:
    Platform(cpu.root, old_svn).egetkey(wallet, 'SEAL', policy=('MRSIGNER',), cpusvn=new_svn)
except PermissionError as e:
    print('an unpatched machine asking for the new key:', e)
```

</details>

The status walk is the one Intel specifies for TCB Info: go down the sorted levels and take the first whose sixteen CPUSVN components and PCE SVN are all less than or equal to those in the PCK cert. The seven statuses a level can carry are UpToDate, SWHardeningNeeded, ConfigurationNeeded, ConfigurationAndSWHardeningNeeded, OutOfDate, OutOfDateConfigurationNeeded and Revoked; the configuration variants mean that a firmware setting (hyperthreading, for instance) leaves the platform exposed even at the latest patch level, and each level may list the advisories behind its status.

**Why the attestation key is the prize.** Two attacks on Intel's own signed enclaves showed what a TCB recovery is for. In 2019 Chen, Chen, Xiao, Zhang, Lin and Lai (EuroS&P) showed with SgxPectre that branch-target poisoning from outside an enclave steers its speculative execution onto gadgets in the SDK's own runtime, and that this reads the seal key and the attestation key out of Intel's quoting enclave. In 2020 van Schaik, Kwong, Genkin and Yarom went further with SGAxe. Starting from CacheOut, their L1D eviction-sampling attack that recovers data an enclave has recently touched, they stopped Intel's production quoting enclave on a fully updated Coffee Lake Refresh desktop just after it had expanded its EPID sealing key into AES round keys, ran it five times, and recovered on average 148.6 of the 176 round-key bytes, about 84 percent; the structure of the AES key schedule then yields the full key within seconds. With the seal key they decrypted the sealed EPID key blob and obtained the platform's private EPID keys in both linkable and unlinkable modes, built a quoting enclave of their own that signed any report with them, and had the Intel Attestation Service accept quotes for an enclave whose MRENCLAVE field spelled out a sentence. Their machine had passed attestation as TRUSTED before the attack, with every published mitigation applied.

EPID made this worse than a DCAP leak would have been. A group signature in unlinkable mode cannot be traced to one member, so one leaked private key signs on behalf of the whole group. EPID can revoke a key that becomes public, and can revoke further signatures by a key once one of its signatures is known to be bad, without identifying the member; but a stolen key that the attacker keeps secret produces quotes that look like any other member's, so Intel has nothing to put on either revocation list short of revoking the entire group. Intel's response was a TCB recovery: microcode on 9 June 2020, enabled in the IAS development environment on 16 June and in production on 14 July 2020, after which quotes from platforms without the firmware update returned GROUP_OUT_OF_DATE. The leaked keys were not invalidated by this; their quotes still verified, as a key vouched for under an outdated TCB does in the toy run above, and a relying party that had chosen to accept GROUP_OUT_OF_DATE learned nothing. The recovery works only to the extent that relying parties insist on UpToDate and platform owners install the update, and it cannot tell whether a key leaked before the update was applied.

<Quiz id="q5" />

## What attestation proves and what it does not {#limits}

An interviewer who asks what a verified quote tells you is looking for precision on both sides.

A quote with status UpToDate proves that a processor Intel has provisioned and recognises as genuine, running a hardware and microcode TCB that Intel considered free of known holes when the collateral was issued, ran EREPORT on behalf of an enclave with the stated MRENCLAVE, MRSIGNER, ISVPRODID, ISVSVN and ATTRIBUTES, and that this enclave chose the 64 bytes of REPORTDATA. If REPORTDATA hashes a fresh nonce and a public key, the verifier also knows the quote is recent and which key to use for a channel into the enclave.

It does not prove that the code is correct, or free of memory-safety bugs, or resistant to side channels: MRENCLAVE identifies a build, and judging the build is the verifier's job, usually by reproducing it from source. It does not prove that sealed data the enclave reads is fresh. It does not prove that the enclave will run at all, since the operating system controls scheduling and memory. It does not prove the absence of vulnerabilities nobody has disclosed; SGAxe's machine attested as TRUSTED. And it reveals something: a DCAP quote carries the platform's PCK cert, which identifies the processor to anyone who sees the quote, a privacy cost that EPID's unlinkable mode was designed to avoid.

The [next chapter](/attacks-on-enclaves-controlled-channels) turns to what the operating system can do while an attested enclave runs: by controlling the page tables it can [watch which pages the enclave touches](/attacks-on-enclaves-controlled-channels#controlled-channel) and recover secrets from that sequence, without breaking a single key. It ends with a [map of the attacks on enclaves](/attacks-on-enclaves-controlled-channels#landscape) that places SgxPectre and CacheOut among the other classes.

<Quiz id="q6" />

<Quiz id="q7" />

## Sources {#sources}

- Anati, Gueron, Johnson and Scarlata, "Innovative Technology for CPU Based Attestation and Sealing", HASP 2013.
- Costan and Devadas, "Intel SGX Explained", IACR ePrint 2016/086.
- Intel 64 and IA-32 Architectures Software Developer's Manual, Volume 3D, the chapters on SGX instructions and data structures (EGETKEY, EREPORT, REPORT, KEYREQUEST, TARGETINFO).
- Intel SGX Data Center Attestation Primitives: ECDSA Quote Library API, and the Intel SGX Provisioning Certification Service API documentation (TCB Info, QE Identity, PCK retrieval).
- Intel, "IAS End of Life Announcement" (November 2023) and the attestation technical note for INTEL-SA-00320 and INTEL-SA-00329 (June 2020).
- Brickell and Li, "Enhanced Privacy ID: A Direct Anonymous Attestation Scheme with Enhanced Revocation Capabilities", IEEE TDSC 2012.
- Chen, Chen, Xiao, Zhang, Lin and Lai, "SgxPectre: Stealing Intel Secrets from SGX Enclaves via Speculative Execution", IEEE EuroS&P 2019.
- van Schaik, Kwong, Genkin and Yarom, "SGAxe: How SGX Fails in Practice", 2020.
