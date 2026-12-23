---
title: "Control-Flow Attestation: Proving How Code Ran"
slug: "control-flow-attestation"
date: "2026-12-23"
updated: "2026-12-23"
description: "Measured boot proves which code was loaded; control-flow attestation proves which path that code took while it ran. This chapter builds the protocol, the hash chain over jumps and its verifier, counts the path explosion that loops cause, and compares where the recorder can live and how attestation differs from control-flow integrity."
tags: [hardware-security, attestation, control-flow-attestation, c-flat, lo-fat, hash-chain, path-explosion, cfi, root-of-trust]
series: "Hardware Security"
series_order: 69
teaches: [hws-cfa-protocol, hws-cfa-hash-chain, hws-path-explosion, hws-cfa-vs-cfi]
mentions: [hws-rats-roles, hws-pcr-extend]
prerequisites: [dynamic-information-flow-tracking, measured-boot-and-remote-attestation]
merged_from: []
---

A [measured boot](/measured-boot-and-remote-attestation#runtime) tells a remote party which code a device loaded. It says nothing about what that code did afterwards. An attacker who corrupts a return address an hour after boot makes the device run instructions that were measured and approved, only in an order nobody intended, and every hash the device reports stays correct. Control-flow attestation (CFA) addresses that gap. While a program runs, a protected recorder on the device notes the jumps, calls and returns it takes, binds that record to a fresh challenge with a key, and sends it to a remote verifier, which decides whether the path was one the program was allowed to take. The [previous chapter](/dynamic-information-flow-tracking#three-steps) stopped a hijack on the device by refusing a tagged jump target; attestation instead gives a party outside the device evidence of the path.

This chapter builds the idea on a toy program of five basic blocks. It defines the protocol, computes the hash chain that the first CFA scheme introduced, shows what a single digest can and cannot tell the verifier, counts how fast the number of legal paths grows with loops, and then compares the places a recorder can live, from a TrustZone secure world to a hardware unit beside a RISC-V pipeline. The last sections set attestation beside control-flow integrity, which checks the same transfers on the device itself.

**Prerequisites:** [measured boot and remote attestation](/measured-boot-and-remote-attestation) for the [extend rule](/measured-boot-and-remote-attestation#pcr-extend), nonces and the [roles of RFC 9334](/measured-boot-and-remote-attestation#rats); [HMAC](/hashes-macs-and-lightweight-aead#hmac); the [control-flow graph](/control-flow-integrity-principles#cfg) and [shadow stacks](/control-flow-integrity-principles#shadow-stacks) of control-flow integrity; [code-reuse attacks](/code-reuse-attacks-and-their-defences) for what a hijacked control flow looks like.

## What a load-time measurement cannot see {#static-gap}

Classic remote attestation measures state: the hash of a firmware image, or the boot registers of a TPM. The verifier compares those hashes with reference values and concludes that the device started the right code. Any attack that changes code shows up in such a measurement, and any attack that leaves the code alone does not. Return-oriented programming is the standard example. It overwrites a return address on the stack with the address of a short instruction sequence already present in the binary, a gadget, and chains gadgets so that existing, measured, approved instructions do the attacker's work. The hash of the binary is the same before, during and after the attack.

What changes is the order in which the code runs. The orders a program can follow are described by its **control-flow graph** (CFG), met in the [CFI chapter](/control-flow-integrity-principles#cfg) at the level of functions and drawn here at the level of basic blocks. Each vertex is a **basic block**, a straight run of instructions with one entry at the top and one exit at the bottom, where the exit is a branch, jump, call or return. Each edge $(v_i, v_j)$ is a transfer the program can make, from the exit of block $v_i$ to the first instruction of block $v_j$. A transfer to an address $t$ is legal exactly when an edge leads from the current block to the block that starts at $t$. Forward edges go somewhere new (calls, jumps, conditional branches); backward edges go back to a place recorded earlier, which on most machines means a function return. One execution is a **walk** through the graph, $w = (v_0, v_1, \dots, v_n)$, and that walk is what control-flow attestation reports.

![A control-flow graph with five blocks. Block A at the top left and block D at the bottom left each have a call arrow into block B in the middle. From B, a return arrow goes to block C at the top right and another to block E at the bottom right. A red dashed path marks the hijacked walk that enters B from D and leaves to C.](figures/toy-cfg.svg)

*Figure 1. The toy program. B is a function called from A, which resumes at C, and from D, which resumes at E. The dashed path D→B→C uses only edges that exist.*

Figure 1 draws the toy program used throughout this chapter. Block B is a small function called from two places: A calls it and resumes at C, and D calls it and resumes at E. The program has two legal walks, A→B→C and D→B→E. An attacker who corrupts B's return address during the second walk can make it return to C, giving the walk D→B→C. Every edge of that walk exists in the graph; only the combination is wrong.

The first survey of the field, by Sha, Shepherd, Rafi and Markantonakis (Computers & Security, 2025), sorts the run-time attacks a verifier would hope to see into four classes.

- **Code injection.** New instructions are written into memory and executed. The walk leaves the graph entirely.
- **Code reuse.** Existing gadgets are chained through returns (return-oriented programming), indirect jumps (jump-oriented) or indirect calls (call-oriented). The walk uses edges the graph does not contain, or legal edges in an illegal combination, as D→B→C does.
- **Direct data manipulation.** The attacker changes a variable that decides a branch or a loop bound. The result is a legal walk, though not the one the honest input would have produced.
- **Data-oriented attacks.** [Data-oriented programming](/data-oriented-attacks-and-information-leaks) chains data gadgets while every transfer stays on a legal edge.

The rule that memory is writable or executable but never both, W^X, stops simple code injection and does nothing against the other three. Code reuse leaves marks in the walk that a careful recorder can catch. The last two classes follow the graph, so a control-flow record reveals them only when the verifier knows which walk the input should have produced, and most schemes promise less against them.

<Quiz id="q1" />

## The protocol: challenge, run, report, verify {#protocol}

Control-flow attestation uses the roles of any remote attestation. In the vocabulary of [RFC 9334](/measured-boot-and-remote-attestation#rats) the device is the Attester and the remote party the Verifier; papers on CFA say **prover** and **verifier**, and this chapter follows them. The part of the prover that does the recording is its **root of trust**, also called the trust anchor. It must keep a key secret and keep its record intact while the program it watches is compromised, which is why it usually needs some hardware support.

A scheme has an offline phase and an online phase, drawn in Figure 2. Offline, before the device is deployed, the verifier analyses the program. It builds the CFG, decides which transfers to record (all of them, only the indirect ones, or only returns), often instruments the binary by inserting a short call to the recorder next to each monitored transfer, and computes reference measurements for the walks it will accept. A key is provisioned into the recorder, and the verifier keeps a copy, or the public half of a key pair.

![Two columns. On the left a Verifier box holding the CFG, the reference measurements and the key. On the right a Prover box containing an untrusted program and, inside a dashed green border labelled root of trust, a recorder with the key. Arrows between them, from top to bottom: challenge c from verifier to prover; inside the prover, events from the program to the recorder; report from the prover to the verifier, labelled MAC over c, the binary and the log; and on the left a verdict, accept or reject. A shaded band at the top marks the offline phase: build the CFG, instrument, provision the key.](figures/cfa-protocol.svg)

*Figure 2. The control-flow attestation protocol. Only the recorder and its key are trusted on the prover.*

Online, the protocol has four steps.

1. The verifier sends a challenge: a fresh random nonce $c$, usually together with the input or the operation it wants the prover to run.
2. The prover runs the operation. Each monitored transfer reaches the recorder as an event $C_i$, typically the source and destination of the jump, which the recorder folds into its measurement. Measurement stops at a termination condition: the program reaches its final block, or the record reaches a set length.
3. The recorder computes an authenticated report over the challenge, the executed binary and the measurement, and the prover sends it. Ammar, Caulfield and De Oliveira Nunes, in their systematization-of-knowledge paper, or SoK (IEEE Symposium on Security and Privacy, 2025), call the record $CF_{Log}$ and the authenticated token $CF_{Report}$:
$$CF_{Report} = \mathrm{MAC}_K(c \,\|\, \text{binary} \,\|\, CF_{Log}).$$
4. The verifier checks the MAC and the nonce and decides whether the measured walk is one it accepts. On failure it may discard the device's results, block it or order it to be reflashed.

Each item under the MAC has a job. The nonce makes the report fresh, as in a TPM quote: a replayed report carries an old nonce. The log is the evidence about the walk. The binary ties the walk to the code that produced it, which has a consequence worth stating precisely. Because the root of trust attests the code as well as the path, CFA does not need W^X, provided the code is attested in a **temporally consistent** way, meaning it cannot change between being measured and being run. A system that enforces W^X gets this property from the memory protection; a microcontroller with a single privilege level must get it from the recorder.

<Quiz id="q2" />

## A hash chain over control-flow events {#hash-chain}

Sending every event would make the report as long as the run. The first CFA scheme, C-FLAT, by Abera, Asokan, Davi, Ekberg, Nyman, Paverd, Sadeghi and Tsudik (ACM CCS 2016), sends one digest instead. The recorder keeps a running hash and folds each event into it:

$$
\begin{aligned}
H_0 &= h(d, C_0),\\
H_i &= h(H_{i-1}, C_i) \quad \text{for } i \ge 1,
\end{aligned}
$$

where $d$ is a fixed starting value (zero in C-FLAT) and $h$ is a cryptographic hash. C-FLAT used BLAKE2; later schemes use SHA-2 or SHA-3. This is the [PCR extend rule](/measured-boot-and-remote-attestation#pcr-extend) applied to jumps instead of boot stages, and it has the same properties. The state has a fixed size however long the run is, each event can be discarded as soon as it is absorbed, the order of events matters, and changing any single event changes the final value. Figure 3 draws the chain for the walk A→B→C.

![A horizontal chain. On the left a box holds the starting value d, all zero bytes. It feeds a hash box h together with the event A→B from above, producing the first chain value. That value feeds a second hash box together with the event B→C, producing the final value. Below the chain, a note says the report carries the final value and the verifier looks it up in its database of legal walks.](figures/hash-chain.svg)

*Figure 3. The hash chain for the walk A→B→C. Each edge taken is one event; the last value is what the report carries.*

The program below runs the whole protocol on the toy program. It uses SHA-256 for $h$, zero bytes for $d$, the text `A->B` as the event for the edge from A to B, and HMAC-SHA-256 as the MAC. The verifier's database holds the final hash of each legal walk, and it accepts a report when recomputing the MAC over its own nonce, the hash of the binary and one of those final values reproduces the report.

```python title="cfa_report.py"
import hashlib, hmac

def chain(path):                          # H_0 = h(d, C_0), H_i = h(H_{i-1}, C_i)
    H = bytes(32)                         # d: 32 zero bytes
    for src, dst in zip(path, path[1:]):  # one event per edge taken
        H = hashlib.sha256(H + f"{src}->{dst}".encode()).digest()
    return H

KEY = b"key provisioned into the recorder"         # the verifier keeps a copy
CODE = hashlib.sha256(b"the attested binary").digest()

def report(challenge, path):              # computed inside the recorder
    return hmac.new(KEY, challenge + CODE + chain(path), "sha256").digest()

legal = {chain(p): p for p in ["ABC", "DBE"]}       # the verifier's database

def verify(challenge, rep):
    for H, p in legal.items():
        good = hmac.new(KEY, challenge + CODE + H, "sha256").digest()
        if hmac.compare_digest(rep, good):
            return "accept (" + p + ")"
    return "reject"

old = report(b"challenge 1", "ABC")       # a report recorded on an earlier run
for name, c, rep in [("honest", b"challenge 2", report(b"challenge 2", "ABC")),
                     ("hijacked", b"challenge 2", report(b"challenge 2", "DBC")),
                     ("replayed", b"challenge 2", old)]:
    print(f"{name:9} {verify(c, rep)}")
for p in ["ABC", "DBE", "DBC"]:
    print(p, chain(p).hex()[:8])
```

```text output-of="cfa_report"
honest    accept (ABC)
hijacked  reject
replayed  reject
ABC 5515b935
DBE cd672a77
DBC 1ad932a8
```

The honest run is accepted, and the verifier learns which legal walk it was. The hijacked run D→B→C ends in a hash that is in neither database entry, so it is rejected. The replayed report is rejected although its walk was legal, because its MAC covers the earlier challenge. The last three lines show the final values: D→B→E and D→B→C share their first edge and still end in unrelated digests.

A reject tells the verifier that the walk was not one of the legal ones. It does not tell it which transfer went wrong, because the hash erases the position of the difference: a deviation in the first edge and one in the last edge look alike. That is the price of a constant-size report, and it matters when the operator wants to find and fix the bug as well as distrust the device.

<Quiz id="q3" />

## What a digest cannot tell: edge lists and shadow stacks {#edges}

A cheaper alternative to storing whole walks is to send the edges themselves and let the verifier check each one against a **whitelist** of allowed (source, destination) pairs taken from the CFG. The check looks at one edge at a time, and the toy program shows what that misses. Both edges of D→B→C, D→B and B→C, are in the graph. The return from B to C is legal in general and illegal only because this call came from D.

The fix is the one that [control-flow integrity](/control-flow-integrity-principles) uses on a device: a [shadow stack](/control-flow-integrity-principles#shadow-stacks), built into RISC-V as [Zicfiss](/riscv-zicfiss-shadow-stacks), a separate stack of return points that is pushed at each call and compared at each return. A verifier can run one over the reported events. The next program runs both checks over four walks.

```python title="edges.py"
# A calls B and resumes at C; D calls B and resumes at E.
EDGES = {("A", "B"), ("B", "C"), ("D", "B"), ("B", "E")}   # legal edges
RESUME = {"A": "C", "D": "E"}             # call site -> its return point

def edge_whitelist(path):                 # each edge checked on its own
    return all(e in EDGES for e in zip(path, path[1:]))

def shadow_stack(path):                   # returns also checked against calls
    stack = []
    for src, dst in zip(path, path[1:]):
        if (src, dst) not in EDGES:
            return False
        if src in RESUME:                 # a call: remember where to resume
            stack.append(RESUME[src])
        elif not stack or stack.pop() != dst:   # B returns: must match
            return False
    return True

for p in ["ABC", "DBE", "DBC", "AC"]:
    w = "accept" if edge_whitelist(p) else "reject"
    s = "accept" if shadow_stack(p) else "reject"
    print(f"{p:4} whitelist {w}   shadow stack {s}")
```

```text output-of="edges"
ABC  whitelist accept   shadow stack accept
DBE  whitelist accept   shadow stack accept
DBC  whitelist accept   shadow stack reject
AC   whitelist reject   shadow stack reject
```

Only the shadow stack rejects D→B→C. At the call from D it pushes E, and at B's return the destination C does not match. The walk A→C skips the call and fails both checks, because A→C is not an edge at all. A verifier that receives the edges, rather than a digest, can run any analysis it likes, can say where a walk went wrong, and needs no database of whole walks. It pays with a report that grows with the length of the run, which on a small device means memory to buffer it and bandwidth to send it.

## Loops and path explosion {#path-explosion}

The hash-chain verifier needs one stored digest per legal walk, and loops make walks numerous. Take a program with five loops one after another, each of which may run from 1 to 10 times depending on its input, and no other branches. Each loop independently contributes one of 10 iteration counts, so the number of legal walks, each with its own final hash, is

$$10 \times 10 \times 10 \times 10 \times 10 = 10^5 = 100{,}000.$$

In general, $L$ loops in sequence that each run $1$ to $N$ times give $N^L$ walks, which is exponential in the number of loops. This is the **path explosion** problem.

**Segmented hashing**, used by the Atrium scheme, restarts the chain at each loop entry, hashes the loop as its own segment and resumes the main chain at the exit. The report now carries 6 digests, one per loop and one for the walk with the loops cut out. The verifier stores, for each loop, one digest per iteration count, and one digest for the loop-free walk:

$$5 \times 10 + 1 = 51.$$

That is $LN + 1$ instead of $N^L$, linear in the number of loops. Figure 4 draws both counts.

![Five loop boxes in a row, each marked as running 1 to 10 times. Below them a red panel for whole-path hashing: the product of the five counts, 100,000 digests to store. Below that a green panel for segmented hashing: 51 digests to store, with 6 digests in each report.](figures/path-explosion.svg)

*Figure 4. Five loops in sequence. Hashing whole walks multiplies the choices; hashing each loop separately adds them.*

Branches inside a loop make the explosion worse. A loop whose body is an if-else has 2 paths through the body, so a run of $n$ iterations has $2^n$ walks, and a loop that runs 1 to 10 times has

$$\sum_{n=1}^{10} 2^n = 2^{11} - 2 = 2046$$

walks on its own. C-FLAT treats loops in a third way. It hashes each pass through the body from a fresh start and reports, for each distinct body path, its hash and the number of times that path occurred, a set of pairs $\langle H_j, \#H_j \rangle$. A run of $n$ iterations with $a$ passes through the then-branch gives the record $\{\langle H_{\text{then}}, a \rangle, \langle H_{\text{else}}, n - a \rangle\}$, so $n$ iterations give only $n + 1$ distinct records, and the ten possible iteration counts give

$$\sum_{n=1}^{10} (n + 1) = 65$$

records. The verifier stores the 2 body hashes and a rule for the counts. The program below computes all four numbers by hashing every walk.

```python title="paths.py"
import hashlib
from itertools import product

def h(H, event):
    return hashlib.sha256(H + event.encode()).digest()

def loop(H, k, bodies):                   # loop k runs the given body paths, then exits
    for b in bodies:
        H = h(H, f"loop{k}:{b}")
    return h(H, f"loop{k}:exit")

LOOPS, MAX = 5, 10                        # five loops in a row, each runs 1 to 10 times
runs = range(1, MAX + 1)
whole = {bytes(32)}                       # whole-path hashing: extend every prefix
for k in range(LOOPS):
    whole = {loop(H, k, "x" * n) for H in whole for n in runs}
segments = {(k, loop(bytes(32), k, "x" * n)) for k in range(LOOPS) for n in runs}
print("whole-path hashes:", len(whole))
print("segment hashes:", len(segments), "+ 1 loop-free path =", len(segments) + 1)

# one loop whose body takes 'then' (t) or 'else' (e), run 1 to 10 times
paths = [p for n in runs for p in product("te", repeat=n)]
chains = {loop(bytes(32), 0, p) for p in paths}
records = {frozenset((h(bytes(32), b), p.count(b)) for b in set(p)) for p in paths}
print("branchy loop, whole-path hashes:", len(chains))
print("branchy loop, distinct <body hash, count> records:", len(records))
```

```text output-of="paths"
whole-path hashes: 100000
segment hashes: 50 + 1 loop-free path = 51
branchy loop, whole-path hashes: 2046
branchy loop, distinct <body hash, count> records: 65
```

Every final hash in the first line is distinct, so the verifier really would need all of them. Compression has a cost, though. The 2046 walks of the branchy loop map onto 65 records, so many walks share a record: the record keeps how often each body path ran and drops the order in which the passes happened. An attack that only reorders the passes through a loop leaves the record unchanged. Path explosion is why every practical hash-based scheme compresses loops in some way, and why that compression always loses some information the verifier might have wanted.

<Quiz id="q4" />

## Other ways to measure a path {#measurement}

The hash chain, the segmented hash and the edge list are three points in a wider design space. The surveys group the measurement methods as in the table, which also names one scheme that uses each.

| Method | Prover sends | Verifier keeps | Main weakness | Scheme |
|---|---|---|---|---|
| Hash chain | one digest | one digest per legal walk | path explosion; no location | C-FLAT |
| Segmented hash | one digest per segment | digests per segment | reduces explosion only | Atrium |
| Multiset hash | an order-free digest | digests | different orders collide | DIAT |
| Edge whitelist | the (source, destination) pairs | the legal edges | long reports; no call context | ReCFA |
| Abstract execution | branch decisions, indirect targets | the CFG | verifier replays the program | LiteHAX |
| Hybrid | branch bits, indirect targets, a return hash | the CFG | return fault found, not located | OAT |
| Path log | ordered addresses or path IDs | the CFG | storage and bandwidth | ISC-FLAT |

**Abstract execution** turns the verifier into an interpreter. The prover sends one bit per conditional branch (taken or not) and the target of each indirect jump or call; the verifier starts at the entry block of its own copy of the program and follows the recorded choices, checking that each one is possible. Nothing grows with the number of legal walks, because the verifier never enumerates them. OAT uses a hybrid: branch bits and indirect targets as above, and for returns a running hash $H_{\text{new}} = H(H_{\text{prev}} \oplus \text{ret})$ over the return addresses, which the verifier reproduces during its replay.

**Interrupts** complicate every method. A handler that runs in the middle of a walk adds its own edges, so the same honest run can produce different records depending on when a timer fired. Disabling interrupts while measuring is the obvious fix and breaks real-time behaviour; ISC-FLAT instead records the handler's path separately from the interrupted walk.

> [!DEEPER] Going deeper
>
> **Multiset hashes.** A multiset hash maps a collection of elements with multiplicities to a digest that can be updated one element at a time, and whose value does not depend on the order in which elements were added. A recorder can then absorb events as they happen, as with a chain, and the verifier can compare collections. The order-independence is also the weakness: a loop that takes its then-branch and then its else-branch, X→T→X→E→X, and one that takes them the other way round, X→E→X→T→X, use the same four transfers (X→T, T→X, X→E, E→X) in a different order and give the same digest. DIAT and CHASE use multiset hashes over small, separately attested modules, where the order inside a module matters less than which transfers occurred.
>
> **Which transfers to monitor.** Schemes differ in what they record: all transfers, or only conditional branches, direct jumps, direct calls, indirect jumps, indirect calls or returns, or a mix that depends on the code region. Recording only indirect transfers and returns shrinks the log considerably, because direct transfers have a single possible target that the verifier can fill in; it also loses conditional branches, which is exactly where direct data manipulation shows up.

## Where the recorder lives {#recorder}

Everything so far assumed that the recorder sees every event and that the program cannot touch its state or its key. Where the recorder lives decides how well those assumptions hold and what they cost. Figure 5 shows the four placements the survey distinguishes.

![Four panels. Trusted execution environment: a program in the normal world branches to a trampoline, which crosses the secure monitor to a measurement engine in the secure world. Normal world: the program and a recorder side by side, the recorder behind an MPU or PMP fence. In the processor: a pipeline feeds a branch filter, which feeds a loop monitor and a hash engine. Separate module: a bus monitor writes a log into protected memory, and a trusted routine computes a MAC over the binary and the log.](figures/recorder-placement.svg)

*Figure 5. Four places for the recorder. Moving down the figure, the recorder needs less instrumentation and more special hardware.*

**In a trusted execution environment.** C-FLAT ran on a Raspberry Pi 2 with [TrustZone](/trustzone-for-application-processors). The target program ran without an operating system in the normal world. C-FLAT rewrote its binary so that every branch, call and return became a branch to a trampoline, a small stub for each kind of instruction, which passed the event through the [secure monitor](/trustzone-for-application-processors#monitor) to a measurement engine in the secure world that held the hash state and the key. The authors attested the controller of an open-source syringe pump. For the operation that sets the dose, the longest authenticator (the main hash plus the loop records) was 1527 bytes, and the overhead grew linearly with the number of events. Of that overhead, 79.8% was the measurement algorithm in the secure world, 11.9% the world switches and 8.3% the trampolines. The paper notes two further costs: instrumentation changes the timing of delay loops calibrated in cycles, and the code in the normal world that forwards events must itself be covered by static attestation.

**In the normal world, behind memory protection.** Some schemes keep the recorder next to the program and protect its memory with the memory protection unit of a microcontroller (LAPE) or with Intel's memory protection keys (ReCFA). On RISC-V the natural equivalent is a [PMP](/pmp-as-a-security-boundary) entry, set and locked by machine mode, that leaves the recorder's code, state and key out of reach of the program. No world switch is needed, and the recorder is exactly as strong as the protection configuration and the privileged code that sets it up.

**In the processor.** LO-FAT, by Dessouky, Zeitouni, Nyman, Paverd, Davi, Koeberl, Asokan and Sadeghi (Design Automation Conference, 2017), moves the recorder into hardware beside the pipeline of PULPino, an open RISC-V microcontroller, and needs no instrumentation. A branch filter watches the program counter and the instruction every cycle and passes on each branch, jump and return as a (source, destination) pair. Pairs from outside loops go straight to a SHA-3 hash engine. A loop monitor detects loops without help from the compiler, treating as a loop entry the target of a backward branch, here meaning a branch or jump to a lower address (back up the code) that does not save a return address. This is a different sense of "backward" from the backward edges of function returns in the CFG. Inside a loop it encodes each path through the body as a string of taken and not-taken bits, uses that path ID to index a counter memory, and hashes a path only the first time it occurs; later passes only increment its counter. At the loop exit a metadata generator emits the path encodings, their counts and the indirect-branch targets. This is C-FLAT's record of body hashes and counts, built in logic.

The paper reports that the unit runs in parallel with the core without stalling it and adds about 20% to PULPino's logic. It also has hard limits: at most 3 nested loops and at most 16 branches on one path through a loop body. Its threat model gives the attacker full control of data memory but no way to modify code or LO-FAT's own memory, and excludes physical attacks. Hardware recorders of this kind are built on open soft cores in FPGAs, because a commercial processor's pipeline cannot be changed. Commercial chips do have branch-trace units for debuggers, such as Intel Processor Trace and Arm CoreSight, and a recorder can consume their stream instead; the [RISC-V trace specifications](/hardware-cfi-monitors#trace-encoder) define the same kind of unit, which a vendor may or may not implement. The [hardware CFI monitors](/hardware-cfi-monitors#trace-verifier) chapter uses the same kind of branch filter to enforce a policy instead of attesting.

**In a separate module.** ACFA places a small hardware monitor on a microcontroller that writes every transfer, in order, into a region of memory the program cannot write, and raises an interrupt when it is time to report; a trusted routine then computes a MAC over the binary and the log. Tiny-CFA reaches the same goal with compiler instrumentation on top of APEX, a hardware module that proves a given piece of code ran to completion.

## When evidence is produced {#when}

The protocol of the earlier section is on demand: the verifier asks, the prover runs, and the report covers that run. Anything that happens outside the window between challenge and report goes unseen. This is a time-of-check to time-of-use gap: a device can be compromised after one report and restored before the next. Three variations address it.

- **Continuous reporting**, as in LiteHAX and ACFA, has the recorder send evidence in one direction without waiting for a challenge, triggered by a timer, by a full log buffer or by the end of the attested operation.
- **Runtime auditing** is the name the SoK gives to the goal of ACFA: control-flow attestation plus a guarantee that the evidence reaches the verifier even when a compromised prover would rather stay silent. ACFA builds the guarantee on an active root of trust, hardware that can force a trusted routine to run, so the log is delivered and the verifier can analyse it afterwards to find the root cause.
- **Local verification** checks the measurement on the device and reports only violations, trading the verifier's power for bandwidth. **Collective** schemes attest a whole network of devices in one protocol run.

<Quiz id="q5" />

## Attestation and integrity side by side {#cfa-vs-cfi}

[Control-flow integrity](/control-flow-integrity-principles) and control-flow attestation watch the same transfers. The first takeaway of the SoK states the difference in goal. CFI detects violations locally, at the moment an exploit dispatches, and stops the program. CFA produces evidence that a remote party can check, whatever policy runs on the device. Most CFA schemes enforce nothing: they record, and the decision is made later and elsewhere.

| | Control-flow integrity | Control-flow attestation |
|---|---|---|
| Goal | stop a disallowed transfer on the device | give a remote party evidence of the path |
| Action | an inline check per transfer | recording; the decision is remote and later |
| Needs | OS, MMU or MPU support or an ISA extension; usually W^X to protect its checks | a root of trust holding a key; a network link to the verifier |
| Output | an exception or a halt | a log or digest with an authenticated report |
| Bending | invisible to a static CFG policy | visible in principle in a lossless log |

Three consequences follow. First, CFA prevents nothing. By the time the verifier rejects a report the hijacked code has already run, so CFA suits systems where the remote party can act afterwards by refusing the data, isolating the device or reflashing it. Second, CFA is more than CFI with its checks moved to a bigger machine, a point the SoK makes explicitly. A verifier with a lossless log sees the whole path, so it can in principle notice **control-flow bending** (see the [limits of CFI](/control-flow-integrity-principles#limits)), attacks in which every transfer is allowed even by the most [precise](/control-flow-integrity-principles#policies) static CFG, and logic bugs that take a legal but unintended path. The SoK adds that whether verifiers actually detect bending from such evidence remains to be evaluated. Third, the two can run together, and the SoK recommends studying how: CFI for cheap local protection against simple return-oriented attacks, CFA for evidence of what CFI cannot judge, provided the combined overhead is acceptable. CFA+ is a first step in that direction. It uses Arm's landing-pad instructions ([Branch Target Identification](/cet-bti-and-pointer-authentication#arm-bti)) to enforce some forward edges on the device and records path information in reserved registers for the report.

<Quiz id="q6" />

## Where control-flow attestation stops {#limits}

Control-flow attestation answers one question well: did this code take a path the verifier accepts? Both surveys end with the questions it leaves open.

- **Data.** Direct data manipulation and data-oriented programming follow legal edges. A scheme sees them only if the verifier knows which path the input should have produced, or if the scheme also attests data, as OAT does for critical variables. [Data-flow integrity](/data-flow-integrity#dfi-vs-cfi) is the local counterpart.
- **Physical attacks.** Nearly every scheme places fault injection and side channels outside its threat model. A single glitch that skips the recorder's update, or a leak of the report key, defeats any of them.
- **The verifier.** Most papers keep the verifier simple, a hash lookup, a replay of the CFG or a shadow stack. Deciding whether a lossless log of a large program is benign is a program-analysis problem of its own.
- **Scale.** The schemes target small, single-threaded embedded programs. There is no common benchmark, and few implementations are public.

A last exercise uses the whole chapter. A thermostat's firmware has a main loop that runs 1 to 8 times per report, and the loop body contains one if-else. How many digests does a verifier need if it stores one final hash per whole walk? How many distinct records can a C-FLAT-style verifier receive? An attacker corrupts the loop's data so that one pass takes the else-branch instead of the then-branch and a later pass takes the then-branch instead of the else-branch. Which verifier can notice, if each knows the walk that its own input should produce?

> [!SOLUTION] Show solution
>
> 1. A run of $n$ iterations has $2^n$ walks, so the whole-walk verifier stores
> $$\sum_{n=1}^{8} 2^n = 2^{9} - 2 = 510$$
> digests.
> 2. A run of $n$ iterations gives $n + 1$ records (from $a = 0$ to $a = n$ passes through the then-branch), so there are
> $$\sum_{n=1}^{8} (n + 1) = 36 + 8 = 44$$
> distinct records.
> 3. The corrupted walk is legal, so neither verifier rejects it as impossible. The hash chain gives the digest of the corrupted walk, which differs from the digest of the expected walk, so a verifier that knows the expected walk notices. The C-FLAT-style record counts the same number of passes through each branch as the expected run, so it is identical and the change is invisible.

The [interview questions for this part](/memory-safety-and-cfi-interview-questions) come back to this comparison from the other side: what a device can stop on its own, and what it can only report.

<Quiz id="q7" />

## Sources {#sources}

- Abera, Asokan, Davi, Ekberg, Nyman, Paverd, Sadeghi and Tsudik, "C-FLAT: Control-Flow Attestation for Embedded Systems Software", ACM Conference on Computer and Communications Security (CCS), 2016.
- Dessouky, Zeitouni, Nyman, Paverd, Davi, Koeberl, Asokan and Sadeghi, "LO-FAT: Low-Overhead Control Flow ATtestation in Hardware", Design Automation Conference (DAC), 2017.
- Sha, Shepherd, Rafi and Markantonakis, "Control-Flow Attestation: Concepts, Solutions, and Open Challenges", Computers & Security, 2025.
- Ammar, Caulfield and De Oliveira Nunes, "SoK: Integrity, Attestation, and Auditing of Program Execution", IEEE Symposium on Security and Privacy, 2025.
