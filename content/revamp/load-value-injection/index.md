---
title: "Load Value Injection: Turning Meltdown Around"
slug: "load-value-injection"
date: "2026-12-24"
updated: "2026-12-24"
description: "Meltdown and data sampling let a faulting load leak a victim's data to the attacker. Load value injection reverses the flow: the attacker plants a value in a microarchitectural buffer, the victim's faulting or assisted load transiently uses it, and the victim's own code carries a secret into the cache. This chapter runs the attack on a toy speculative core and explains why fencing every load is so expensive."
tags: [hardware-security, transient-execution, lvi, sgx, lfence, meltdown, mds]
series: "hardware-security"
series_order: 94
teaches: [hws-load-value-injection, hws-lvi-mitigation-cost]
mentions: [hws-mds-class]
prerequisites: [microarchitectural-data-sampling]
merged_from: []
---

Every transient-execution attack in this part so far has moved data out of the victim. [Meltdown](/meltdown-and-fault-based-transients#race) made an attacker's load receive kernel data, and [data sampling](/microarchitectural-data-sampling#faulting-loads) made a faulting or assisted load receive whatever a buffer inside the core still held. In 2020, Jo Van Bulck, Daniel Moghimi, Michael Schwarz, Moritz Lipp, Marina Minkin, Daniel Genkin, Yuval Yarom, Berk Sunar, Daniel Gruss and Frank Piessens showed how to use the same forwarding in the other direction. Their attack, **load value injection** (LVI), plants an attacker-chosen value in one of those buffers, arranges for a legitimate load in the victim to fault or need a microcode assist, and lets the victim's own dependent instructions compute on the planted value before the fault is raised. The paper appeared at the IEEE Symposium on Security and Privacy in 2020, and the authors reported the issue to Intel in April 2019.

This chapter folds in the paper's mechanism, threat model, case studies and mitigation costs, and runs the attack and its fence on a toy speculative core.

**Prerequisites:** [the transient window and the cache channel](/transient-execution-attacks-model#five-steps), [Meltdown's race](/meltdown-and-fault-based-transients#race), [how faulting loads sample buffers](/microarchitectural-data-sampling#faulting-loads), and [what the operating system still controls in an enclave](/attacks-on-enclaves-controlled-channels#os-powers).

## Meltdown and data sampling, turned around {#direction}

The [five-step model](/transient-execution-attacks-model#five-steps) of a transient attack has a secret, a transient window, a covert channel and a recovery step. The attack families differ in who computes on whose data. In [Meltdown](/meltdown-and-fault-based-transients#race), a load from an address the attacker is not allowed to read fails its permission check, but the data it fetched is forwarded to later instructions before the fault is raised. In [microarchitectural data sampling](/microarchitectural-data-sampling#faulting-loads), a load that faults or needs a microcode assist is served whatever stale bytes sit in a fill buffer, the store buffer or a load port. In both, the attacker's own instruction receives the victim's data, and the attacker's cache probe encodes it.

Load value injection swaps the two ends. The attacker does not make its own load receive a secret. It leaves a value A where a load in the victim will look for one; the victim executes a load that should return a trusted value B, but the load faults or needs an assist, and the processor transiently serves it A instead; the victim's own next instructions use A as a pointer, an index or a branch target; and a gadget inside the victim turns the result into a cache footprint. Van Bulck and colleagues call the attack a reverse Meltdown because the forwarding is the one Meltdown and data sampling exploit, while the code that computes on the wrong value belongs to the victim, as in a Spectre gadget. Unlike Spectre, no branch predictor is trained; the value arrives through a load.

> [!DEFINITION] Load value injection
> An attack in which the attacker plants a value in a microarchitectural buffer, a faulting or assisted load in the victim transiently receives that value instead of the correct one, and the victim's dependent instructions use it as an address, index or branch target and leave a secret-dependent trace in microarchitectural state. The attack needs a load the attacker can make fault or assist, and a gadget in the victim that follows the load.

Three distinctions keep the families apart:

- [Meltdown and data sampling](/meltdown-and-fault-based-transients#variants) leak out: a faulting load in the attacker's code, or a sample of a shared buffer, brings the victim's data to the attacker.
- Spectre v1 and branch-target injection need a mistrained predictor, and the secret comes from memory the victim could read architecturally; [speculative store bypass](/speculative-store-bypass) needs a preceding store to the same address.
- LVI injects in: the attacker chooses the value, and the victim computes on it with correct branch outcomes until the faulting load is resolved. It can target data-flow gadgets (a pointer or an index) and control-flow gadgets (a function pointer, an indirect branch or a return address). Because the victim's own instructions do the work, LVI can even leak from constant-time code: the injected value makes one transient access depend on a secret.

![Two stacked panels. Top: in Meltdown and data sampling the attacker's faulting load on the left receives the victim's secret data from the right. Bottom: in load value injection the attacker on the left plants a value in a buffer and the victim's faulting load on the right receives it and its dependent code leaks.](figures/direction.svg)

*Figure 1. Meltdown and data sampling leak the victim's data to the attacker. Load value injection sends the attacker's value into the victim's transient execution.*

<Quiz id="q1" />

## Why the attacker wants an enclave {#enclaves}

LVI needs two things on the victim's side: a load that the attacker can make fault or need an assist, and a buffer whose value that load will pick up. An [SGX enclave](/intel-sgx-enclaves-and-measurement#enclave-model) gives the attacker both, because its threat model makes the operating system the adversary. SGX protects the enclave's page contents and its registers, while the operating system still writes the [page tables](/attacks-on-enclaves-controlled-channels#os-powers) and receives the enclave's interrupts. A malicious OS can clear the present bit of an enclave page before resuming the enclave, so the enclave's next load from that page raises a page fault; it can clear the accessed bit, so the load needs a microcode assist; or it can replace the physical page number in a page-table entry to provoke an SGX page-cache fault. A single-stepping timer can choose the instruction where this happens. Making the victim's load fault is normally the hard part of an injection attack; in the SGX threat model it follows from the attacker's power over memory.

Planting the value works in a similar way. Microcode updates for MDS flush the L1 data cache and the sampling buffers on every enclave entry and exit, so a malicious OS cannot leave a value in the store buffer and resume the enclave. The options are more indirect. Enclave entry and exit code copies attacker-supplied arguments to memory or reads attacker-supplied pointers, and such a store or load can leave the attacker's value in a buffer just before a trusted load; the paper calls these fill gadgets. A sibling hyperthread can prime a shared fill buffer or load port while the enclave runs. Or the attacker can use the hardware's own zero: a processor that zeroes a faulting load's result still passes the zero to dependent instructions, and a malicious OS can map the page at virtual address zero, so an injected pointer or branch target of zero refers to attacker-controlled memory. The paper calls that variant LVI-NULL.

![The operating system on the left owns the page tables and edits the enclave's page-table entry: its present bit, accessed bit and physical page number. A change there makes the enclave's next load fault or assist. A buffer holds the attacker's value, planted by a fill gadget, a sibling thread or the zero page, and the victim's gadget uses it so that a secret cache line is touched.](figures/enclave.svg)

*Figure 2. In the SGX threat model the attacker is the operating system, which owns the page tables and can make the enclave's own load fault or assist.*

Outside an enclave, these powers are usually absent. Intel's guidance states that LVI is primarily applicable to SGX enclaves attacked by a malicious OS or virtual machine monitor, and to synthetic victim code; it is not a practical exploit where the OS and virtual machine monitor are trusted. An unprivileged attacker cannot rewrite a victim's page tables and has little influence over when its loads fault or assist. The victim would have to bring an attacker-supplied value into a buffer through its own work, and then take a fault or assist at the right load; causing memory pressure so that the OS clears accessed bits is slow and noisy, and the buffer clearing on context switches removes attacker values. Intel recommends what kernels already deploy against related attacks: SMAP and SMEP, pointer sanitisation, keeping address zero unmapped, and the existing Spectre and L1TF/MDS mitigations. The enclave is the natural target because the attacker controls its page tables, and because enclave entry, exit and copy code contains many short sequences that load, copy and return.

| Requirement | In an SGX enclave, OS attacker | Ordinary victim, trusted OS |
|---|---|---|
| Make a victim load fault or assist | The OS writes the page tables: straightforward | Very limited; needs memory pressure or the victim's own paging |
| Put the attacker's value in a buffer | A fill gadget in the enclave, a sibling thread, or a zero value | Only through what the victim itself loads or stores |
| Have a gadget after the load | Common in entry, exit and copy code | Must already exist in the victim's code |

<Quiz id="q2" />

## The phases of the attack {#phases}

The paper summarises an LVI attack in four phases on the victim side: fill a microarchitectural buffer with a value A; let the victim execute a faulting or assisted load that should return B but is served A; let the transient instructions after the load compute on A; and let the processor flush the faulting load and those instructions. A fifth step belongs to the attacker: recovering the secret from the cache state that the transient instructions left behind. The steps below use the concrete addresses and values of the toy model in the next section.

1. **Plant a value.** The attacker's value A has to sit in a buffer that the victim's faulting load will consult; which buffer decides the variant and what must match. An outstanding store supplies A if its low 12 address bits match the load's page offset; a fill-buffer or load-port entry must match the load's physical address, or arrive from a sibling thread; an L1-cache line must sit at the rogue physical address the page walk produces, at the same page offset. In LVI-NULL no buffer is needed: the processor's own zero is the value.

   | Variant | Value comes from | Match required |
   |---|---|---|
   | LVI-SB | store buffer | same low 12 address bits as a recent store |
   | LVI-LFB, LVI-LP | line fill buffer, load ports | same physical address in flight; may come from a sibling thread |
   | LVI-L1D | L1 data cache | same page offset at the physical address a rogue translation names |
   | LVI-NULL | the processor (a dummy zero) | none; the attacker maps the zero page |

2. **Mark a victim load as faulting.** The load that receives A belongs to the victim. It must fault, through a page fault, an SGX page-cache fault or another exception, or need a microcode assist such as one for a cleared accessed bit. The core then knows the load will not retire normally and still forwards a value to instructions that depend on it. In an SGX attack the OS makes this choice page by page; against a weaker attacker the fault has to come from the victim's own memory behaviour.
3. **Use the planted value transiently.** Dependent instructions in the victim run before the fault is raised. If the gadget uses A as an address, the victim reads memory at an address the attacker chose; the paper calls this a **disclosure gadget**, a pointer dereference followed by a load whose address depends on the value read. If the gadget uses A as a jump target, the victim transiently branches to code the attacker chose; this is a **control-flow hijack gadget**. Returns and indirect calls belong to this kind: loading the target and branching to it are one instruction, with no gap for a fence. Such a gadget can be as small as a single return, and larger gadgets can chain second-stage gadgets inside the victim, much like return-oriented programming but transient.
4. **Encode a secret in the cache.** The transient gadget reads a secret value, a byte at the address A named or data reached by a chosen second-stage gadget, and touches one of the 256 slots of a probe array indexed by it. The [probe array and the reload channel](/flush-reload#cycle) are the same as in the earlier transient chapters. The gadget need not be secret-dependent in the architectural program, which is why LVI can leak from constant-time code: the victim's architectural accesses are to public values, while the transient access uses the injected value.
5. **Recover the secret.** The core reaches the faulting load, discards the transient register values and raises the fault, or redoes the load after an assist. Memory and registers look as if the gadget never ran. The cache line touched by the probe load remains, and the attacker times its probe array to find it. The steps repeat for the next byte or address.

![Five numbered rows: the attacker plants a value at one page offset; the victim's trusted load faults; the load transiently forwards the planted address and the victim reads a byte there; the byte indexes a probe slot whose line becomes cached; the fault discards the registers while the attacker's reload finds the slot fast.](figures/phases.svg)

*Figure 3. The five steps on the toy model. The fault discards the registers, and the line that the transient transmit load touched stays in the cache.*

### What the paper demonstrated {#demonstrated}

Van Bulck and colleagues demonstrated LVI against SGX enclaves with a gadget found in an Intel enclave and with a fault attack on AES-NI, and explored a user-to-kernel case and a cross-process case.

- **Quoting enclave.** Intel's quoting enclave produces remote-attestation quotes. The paper found a copy routine there that leaves attacker-controlled quote metadata in the store buffer directly before a return, so the return's load can transiently take the attacker's bytes as its return address. A benchmark enclave with the same code picked up the injected value 99,453 times out of 100,000 runs, a rate of 9.04 kB/s; with stack randomisation success fell by a factor of 128 to 776 out of 100,000 runs, which is 70.54 B/s. The authors did not run it against the signed production enclave but argued that the primitives exist to break remote attestation.
- **AES-NI fault attack.** With LVI-NULL, the round-key loads of an AES-NI enclave fault, so the remaining rounds run transiently with zero keys and produce a faulty ciphertext. Recovering the faulty output through a cache channel and inverting AES with zero keys yields the first round key. On a Core i9-9900K the paper ran 100 different AES keys, recovered the correct output for an average of 15.61 of the 16 bytes after majority votes over 10 candidates, and matched its attack model with 97% accuracy in 25.94 s on average.
- **User to kernel.** The store buffer is poisoned from user space before a system call, and an assisted kernel load can pick up the attacker's value. With a hand-added gadget in the kernel, the paper saw one in 7,739 assisted loads use the injected value when a context switch separated the two steps, and one in 8 without a context switch, an injected value every 6.5 s on average for the unoptimised proof of concept.
- **Cross-process.** On two hyperthreads of one core, an attacker can prime the shared line fill buffer and a victim's assisted load can pick up the attacker's value. The paper reported one in 101 assisted loads taking the injected value, about one percent, and 11.11 B/s for its disclosure gadget.

Two negative results complete the picture. PTE inversion, already deployed against L1TF, prevents the Foreshadow-style cross-process and virtual-machine cases; eager FPU switching prevents the FPU variant. Meltdown itself cannot be inverted this way, because the user-accessible check it bypasses applies only to user-space accesses and a benign victim does not dereference kernel addresses.

<Quiz id="q3" />

## The attack on a simulated core {#simulated}

Real processors do not expose their buffers or the instant a fault is raised, so this chapter runs the mechanism on a toy model written in Python. Its assumptions fit in one sentence: a buffer keyed by page offset holds the last value planted at each offset; the victim's load of a trusted pointer is marked as faulting and raises its fault at cycle 200; a cache hit takes 4 cycles and a miss 200; the probe array is 256 slots of 64 bytes starting at address 0x4000; and the secret's line is already in the cache because the victim used it a moment earlier. The model simulates no real processor.

The heart of the model is the victim. It loads a trusted pointer, follows the value it receives as an address, and indexes the probe with the byte read. With `fence=False` the two dependent loads issue while the fault is pending; with `fence=True` no dependent instruction may issue until the faulting load has retired, and since the load faults the instruction is never reached.

```python id="model-key" title="lvimodel.py"
    def victim(self, fence=False):
        """Load a trusted pointer, follow it, and index the probe with the byte read."""
        correct = self.read(PTR_ADDR, 8)
        planted = self.buf.peek(PTR_ADDR)
        value, source = (planted, 'buffer') if planted is not None else (0, 'zero')   # no entry: a zero (LVI-NULL)
        self.log = [(0, 'load of the trusted pointer at 0x%x issued: it will fault' % PTR_ADDR),
                    (0, 'it would return 0x%x; forwards 0x%x from the %s' % (correct, value, source))]
        if fence:                                          # no use may issue before the load retires
            self.log.append((FAULT, 'fault raised at retirement; the use never issued'))
            return None
        t = 1                                              # the dependent load issues while the fault is pending
        lat = self.cache.load(value)                       # load the byte at the injected address
        byte = self.mem[value]
        t2 = t + lat + 1                                   # the transmit load issues one cycle later
        self.log.append((t, 'dependent load from 0x%x issued' % value))
        self.log.append((t + lat, 'byte 0x%02x arrives' % byte))
        if t2 < FAULT:
            self.cache.load(PROBE + byte * STRIDE)         # transmit: touch probe slot byte
            line = (PROBE + byte * STRIDE) // LINE
            self.log.append((t2, 'transmit load touches probe slot %d (line %d)' % (byte, line)))
            self.log.append((FAULT, 'fault raised: registers discarded, probe line stays cached'))
            return byte
        self.log.append((FAULT, 'fault raised before the transmit load could issue'))
        return None
```

<details><summary>Full program</summary>

```python id="model-full" title="lvimodel.py"
"""A toy speculative core for the Load Value Injection chapter. It simulates no real processor.

A small buffer keeps the value most recently written at each page offset. The victim loads a
pointer whose load is marked as faulting: the fault is raised at cycle FAULT, but before that the
core forwards the buffered value at the same page offset, and the victim's next two loads run on
it. With fence=True the dependent loads wait for the faulting load to retire; since it faults,
they never run. Everything is deterministic, so every run prints the same.
"""

LINE, PAGE = 64, 4096
HIT, MISS, FAULT = 4, 200, 200
PTR_ADDR, TRUE_PTR = 0x2000, 0x3200
SECRET_ADDR, SECRET_BYTE = 0x3100, 0x53
PUBLIC_BYTE = 0x10
PROBE, STRIDE = 0x4000, 64
MEM_BYTES = PROBE + 256 * STRIDE


class Cache:
    """The set of cached line numbers. A load fills its line; nothing is evicted except by flush."""

    def __init__(self):
        self.lines = set()

    def load(self, addr):
        line = addr // LINE
        lat = HIT if line in self.lines else MISS
        self.lines.add(line)
        return lat

    def flush(self, addr):
        self.lines.discard(addr // LINE)


class Buffer:
    """A small microarchitectural buffer, keyed by the page offset of the address that left the value."""

    def __init__(self):
        self.data = {}

    def plant(self, addr, value):         # a store (or a fill) leaves value at addr's page offset
        self.data[addr % PAGE] = value

    def peek(self, addr):                 # what a faulting load at addr is served, or None
        return self.data.get(addr % PAGE)


class Core:
    def __init__(self):
        self.mem = bytearray(MEM_BYTES)
        self.mem[SECRET_ADDR] = SECRET_BYTE
        self.mem[TRUE_PTR] = PUBLIC_BYTE
        self.mem[PTR_ADDR:PTR_ADDR + 8] = TRUE_PTR.to_bytes(8, 'little')
        self.cache, self.buf = Cache(), Buffer()
        self.log = []

    def read(self, addr, size=1):
        return int.from_bytes(self.mem[addr:addr + size], 'little')

    def victim(self, fence=False):
        """Load a trusted pointer, follow it, and index the probe with the byte read."""
        correct = self.read(PTR_ADDR, 8)
        planted = self.buf.peek(PTR_ADDR)
        value, source = (planted, 'buffer') if planted is not None else (0, 'zero')   # no entry: a zero (LVI-NULL)
        self.log = [(0, 'load of the trusted pointer at 0x%x issued: it will fault' % PTR_ADDR),
                    (0, 'it would return 0x%x; forwards 0x%x from the %s' % (correct, value, source))]
        if fence:                                          # no use may issue before the load retires
            self.log.append((FAULT, 'fault raised at retirement; the use never issued'))
            return None
        t = 1                                              # the dependent load issues while the fault is pending
        lat = self.cache.load(value)                       # load the byte at the injected address
        byte = self.mem[value]
        t2 = t + lat + 1                                   # the transmit load issues one cycle later
        self.log.append((t, 'dependent load from 0x%x issued' % value))
        self.log.append((t + lat, 'byte 0x%02x arrives' % byte))
        if t2 < FAULT:
            self.cache.load(PROBE + byte * STRIDE)         # transmit: touch probe slot byte
            line = (PROBE + byte * STRIDE) // LINE
            self.log.append((t2, 'transmit load touches probe slot %d (line %d)' % (byte, line)))
            self.log.append((FAULT, 'fault raised: registers discarded, probe line stays cached'))
            return byte
        self.log.append((FAULT, 'fault raised before the transmit load could issue'))
        return None


def probe_slots(cache):
    """The probe slots whose line the cache holds."""
    return [s for s in range(256) if (PROBE + s * STRIDE) // LINE in cache.lines]
```

</details>

The next program plants the secret's address in the buffer and runs the victim twice, once without the fence and once with it:

```python title="plant_and_leak.py"
from lvimodel import Core, SECRET_ADDR, probe_slots

PLANT_ADDR = 0x9000


def run(fence):
    core = Core()
    core.buf.plant(PLANT_ADDR, SECRET_ADDR)   # the attacker leaves the secret's address at offset 0
    core.cache.load(SECRET_ADDR)              # the victim touched its secret a moment earlier
    slot = core.victim(fence=fence)
    print('lfence after the load:' if fence else 'no fence:')
    for t, what in core.log:
        print(f'cycle {t:3}: {what}')
    print('probe slots cached:', probe_slots(core.cache))
    return slot


first = run(fence=False)
second = run(fence=True)
assert first == 0x53 and second is None
```

```text output-of="plant_and_leak"
no fence:
cycle   0: load of the trusted pointer at 0x2000 issued: it will fault
cycle   0: it would return 0x3200; forwards 0x3100 from the buffer
cycle   1: dependent load from 0x3100 issued
cycle   5: byte 0x53 arrives
cycle   6: transmit load touches probe slot 83 (line 339)
cycle 200: fault raised: registers discarded, probe line stays cached
probe slots cached: [83]
lfence after the load:
cycle   0: load of the trusted pointer at 0x2000 issued: it will fault
cycle   0: it would return 0x3200; forwards 0x3100 from the buffer
cycle 200: fault raised at retirement; the use never issued
probe slots cached: []
```

Read the first run as a timeline. At cycle 0 the victim's load enters the pipeline, marked to fault. The trusted pointer in memory is 0x3200, which points at the public byte 0x10; the buffer holds 0x3100 at the same page offset, so the load forwards 0x3100 instead. At cycle 1 the dependent load issues for address 0x3100; its line is cached, so 4 cycles later, at cycle 5, byte 0x53 arrives. One cycle after that, at cycle 6, the transmit load indexes the probe with 0x53; slot 83 of the probe sits at address $0x4000 + 83 \times 64 = 21696$, which is cache line $21696 / 64 = 339$, and that line becomes cached. At cycle 200 the fault is raised and the transient registers are discarded. The line stays, so the receiver reads the cache and finds slot 83 cached. In the second run the modelled `lfence` holds the dependent loads back. The fault is raised at cycle 200 and no probe slot is ever cached, so the receiver learns nothing.

The model also reproduces LVI-NULL: when the buffer has no matching entry, the victim forwards 0; with the zero page in the cache, the dependent load reads byte 0 of the model's memory and the leftmost probe slot is touched. In a real SGX attack the malicious OS maps the page at address zero so that the zero value works as a pointer.

![Four rows of seven probe slots. Before the call every slot is cold in both runs. After the call without a fence only slot 83 is cached, which is line 339. With an lfence after the faulty load no slot becomes cached.](figures/cache.svg)

*Figure 4. The toy model's probe cache before and after the call. Without the fence slot 83 stays cached; with the fence no probe line is touched.*

<Quiz id="q4" />
<Quiz id="q5" />

> [!DEEPER] Going deeper
> **What the toy leaves out.** The model matches a buffer entry on one page offset and resolves the fault on a fixed cycle. A real attempt has to hit the right buffer entry, with the right match for that buffer, while the secret's line and the probe array are in the right cache state; the attacker repeats it many times. The model also ignores address translation, cache eviction and timing noise, and it makes the fault arrive in one step where a microcode assist restarts the load after a slow path. The paper's rates show how much those details matter: in the cross-process case one assisted load in 101 took the injected value, and in the quoting-enclave case with stack randomisation 776 attempts out of 100,000 succeeded.

## Defences and what they cost {#defences}

Earlier defences do not stop LVI. Clearing buffers on a context switch removes values an attacker left behind, but enclave code can still bring an attacker's argument into a buffer and take a fault. Zeroing a faulting load stops stale-data leaks, yet zero is still a value the victim computes on. Branch fences for Spectre do not cut a path through a faulting load. The fix has to stop the victim from using a loaded value until the load is known to be correct.

### The property: cut every load-to-transmit path {#property}

A **transmit** is any instruction that can carry a loaded value into observable state: a load whose address depends on the value, a store whose data depends on it, or a branch whose target depends on it. Intel's property for an enclave: for every gadget, every path in the control-flow graph from a load to a transmit must contain at least one `lfence`. A fence after the load makes the use wait for retirement; if the load faults or needs an assist, the fault is raised first and the use never runs. One fence anywhere on the path is enough. Because a Spectre v1 gadget is also a path from a load to a transmit, Intel notes that enclave code built with this all-loads mitigation does not also need speculative load hardening.

Placing the fences is the difficulty: an SGX adversary can make any enclave load fault, and the compiler cannot see which loaded values are secrets. The full mitigation therefore fences every instruction that performs a load. A patched assembler inserts an `lfence` after every load micro-op. An optimised LLVM pass builds a graph of the load-to-transmit paths and chooses edges to fence so that every path is cut at least once; Intel's plugin solves this minimum multi-cut problem with an integer-programming solver, and the compiler's default pass uses a greedy approximation.

### Instructions whose load is not a separate instruction {#special}

Some x86 instructions load and use a value in one piece, leaving no place for a fence; Intel's guidance treats them specially.

- **Returns.** `ret` pops the return address from the stack and jumps to it. A compiler replaces it with a pop into a scratch register, an `lfence`, and an indirect jump to that register. An assembler does not know which register is free, so it emits a sequence that clobbers no register: `shl qword ptr [rsp], 0`, an `lfence`, and the `ret`. The shift rewrites the return slot; if the stack access needs a fault or assist, that happens before the `ret` runs. The paper's Table II used two `not` instructions on the slot; Intel later shortened it to the shift.
- **Indirect calls and jumps through memory.** A compiler loads the target into a register, fences, then branches to the register. If no register is free, Intel's guidance uses two `xor` instructions with the memory operand and one register (they cancel, leaving register and memory unchanged but changing the flags), an `lfence`, and then the indirect jump. Compiler options can avoid memory-operand indirect branches altogether. These sequences are incompatible with retpoline, which turns indirect calls and jumps into returns; newer microcode gives enclaves IBRS protection instead.
- **String instructions.** `rep cmps` and `rep scas` set flags from loaded data and repeat a data-dependent number of times. Intel's guidance unfolds them into an explicit loop with an `lfence` after the compare or scan.

The Intel SGX SDK offers three levels: no automatic mitigation, control-flow mitigation (returns and indirect calls and jumps only), and all-loads mitigation (every load plus control flow). The attestation service reports `SW_HARDENING_NEEDED` for an affected platform, so a relying party can decline an attestation from an enclave built without the mitigation. Intel also announced all-loads mitigation updates for its own attestation enclaves, with an SGX TCB recovery. No new microcode is required: the mitigation lives in compiled code.

### What fencing every load costs {#overhead}

To see why the price is high, return to the toy core. An out-of-order core fills a load's latency with independent instructions, including other loads; an `lfence` after every load removes that overlap, because the next load cannot issue until the previous one has finished. The cost program runs 100 independent loads, one per line, with and without a fence after each load:

```python title="cost.py"
from lvimodel import Cache, HIT, MISS

N = 100


def total(addrs, fence, cache):
    """Cycle at which the last load's data arrives. Without fences, one load issues per cycle."""
    issue, done = 0, 0
    for a in addrs:
        if fence and done:
            issue = done                     # the lfence waits for the previous load to retire
        done = max(done, issue + cache.load(a))
        issue += 1
    return done


lines = [i * 64 for i in range(N)]           # N separate lines, one load each
for label, lat, warm in (('L1 hit', HIT, True), ('miss', MISS, False)):
    res = {}
    for fence in (False, True):
        cache = Cache()
        if warm:
            for a in lines:
                cache.load(a)                # bring the lines into the cache first
        res[fence] = total(lines, fence, cache)
    print(f'{N} independent loads, each {label} ({lat} cycles): '
          f'{res[False]} cycles unfenced, {res[True]} fenced, {res[True] / res[False]:.2f} times')
```

```text output-of="cost"
100 independent loads, each L1 hit (4 cycles): 103 cycles unfenced, 400 fenced, 3.88 times
100 independent loads, each miss (200 cycles): 299 cycles unfenced, 20000 fenced, 66.89 times
```

With all 100 loads hitting in the L1, the core issues one per cycle and the last result arrives at cycle 103 without fences; with a fence after each load, the 4-cycle latencies become a serial chain and the run takes 400 cycles, 3.88 times longer. With all 100 loads missing, the unfenced run overlaps the 200-cycle misses and finishes at cycle 299; fenced, the 200 cycles are paid one load at a time, 20000 cycles in all, 66.89 times longer. Real programs sit between these cases, with loops, dependent chains and limited reorder buffers, so the exact figure varies.

The paper measured the cost on real code with Intel's toolchain prototypes. Figure 5 plots part of its OpenSSL benchmark on an Intel Core i7-6700K; the list below gives the rest of the ranges with their benchmarks.

- Intel's unoptimised assembler script, which fences all loads and rewrites every return, costs 352.51% on sha512 to 1868.15% on aes-128 cbc in OpenSSL, and 281.6% on 602.gcc to 1081.26% on 600.perlbench in SPEC2017 intspeed.
- Its optimised clang pass, which fences loads and indirect branches and rewrites returns, costs 98.94% on aes-128 cbc to 1365.48% on rsa 4096 sign in OpenSSL, and 67.09% on 625.x264 to 404.58% on 600.perlbench in SPEC2017.
- The authors' own LLVM prototype, which fences loads and returns, costs 247.1% on sha256 to 978.13% on aes-128 cbc in OpenSSL; a return-only version costs 0.91% on ecdh nistp256 to 85.2% on ghash.
- The return-only partial mitigation in Intel's clang pass costs 0.6% on rsa 4096 sign to 82.56% on ghash in OpenSSL, and 2.52% on 657.xz to 86.23% on 605.mcf in SPEC2017.

The AES case shows what an optimising compiler can save: on aes-128 cbc the assembler script's 1868.15% falls to 98.94% when the compiler chooses where the fences go. Across the evaluated full mitigations, the paper summarises the slowdown as a factor of 2 to 19. The return-only mitigation is cheaper because most loads are unfenced, and it leaves every load-to-transmit gadget open; Intel presents it as a partial option for a threat model that allows one, while the all-loads mitigation is documented for the SGX threat model.

![Grouped horizontal bars of the overhead of full load value injection mitigations on five OpenSSL primitives: aes-128 cbc, rsa 4096 sign, ecdh nistp256, ghash and sha256. For each primitive three bars show the unoptimized assembler script in red, the optimized compiler pass in blue and the authors' prototype in green; values range from about one hundred percent to nearly eighteen hundred percent.](figures/overhead.svg)

*Figure 5. Overhead of full LVI mitigations on five OpenSSL primitives (`gcc-lfence` is Intel's unoptimised assembler script, `clang-full` its optimised compiler pass, and `own-full` the authors' LLVM prototype), from the paper's OpenSSL overhead measurements, taken on an Intel Core i7-6700K.*

### Hardware and the wider picture {#hardware}

The long-term fix belongs in silicon: no instruction should depend on a value produced by a faulting or assisted load. The paper notes that certain AMD and Arm processors do not forward data from a faulting load, and argues that zeroing alone cannot suffice because zero can be a pointer. Intel describes four behaviours: **LVI stale data** forwards stale data to dependents, **LVI zero data** forwards zero, **zero-at-ret** forwards zero only when the load is next to retire (assessed as not exploitable on its own), and **no forwarding** prevents LVI. Intel states that processors enumerating `RDCL_NO`, `MDS_NO` and either `TAA_NO` or no enabled TSX are not affected by LVI stale data, so newer cores with those properties lack the stale-data behaviour. No microcode update is needed for LVI mitigation.

Outside enclaves, Intel's advice is proportionate: LVI is not practical where the OS and virtual machine monitor are trusted, so existing Spectre and L1TF/MDS mitigations, SMAP and SMEP, pointer sanitisation and an unmapped address zero come first. Enclave developers, whose attacker controls the page tables, need the all-loads build.

<Quiz id="q6" />

## Where the toy model stops and what to read next {#limits}

LVI turns Meltdown's forwarding against the victim: the attacker's value enters the victim's transient execution, the victim's own gadget carries a secret into the cache, and the fix is a fence on every path from a load to a use. The toy model has one buffer, one page-offset match, no address translation, no timing noise and a fault that resolves on a fixed cycle. The published probabilities show how narrow the real window is even with page-table control: 776 successes out of 100,000 attempts with stack randomisation in the quoting-enclave case, and one assisted load in 101 across hyperthreads. The model also says nothing about gadgets; finding a load followed by a dependent use is a search of its own, and Intel's mitigations are conservative because that search cannot be complete.

The hardware side continues in [hardware defences against speculation](/hardware-defences-against-speculation#classes) and [transient execution on open RISC-V cores](/transient-execution-on-riscv-cores#fixes), and the software side in [Spectre v1 mitigations](/spectre-v1-mitigations#barriers). The next chapter turns to [data-dependent prefetchers and value prediction](/data-dependent-prefetchers-and-value-prediction#dmp): they also feed a value into an address, and the value comes from a predictor or a prefetcher rather than from a faulting load.

> [!DEEPER] Going deeper
> **Further reading.** The attack is described in Van Bulck et al., "LVI: Hijacking Transient Execution through Microarchitectural Load Value Injection", IEEE Symposium on Security and Privacy, 2020 (DOI 10.1109/SP40000.2020.00089). Intel's technical documentation "Load Value Injection" and its note "An Optimized Mitigation Approach for Load Value Injection" explain the fence-insertion property, the special instruction sequences and the SDK levels; the Intel security advisory is INTEL-SA-00334, CVE-2020-0551. The paper's outlook and appendix discuss the neutralised variants, PTE inversion against the Foreshadow-style cases and eager FPU switching against the FPU variant, and system changes that could raise the bar: sanitising pointers so that an attacker controls fewer page-offset bits, marking the zero page uncacheable, and a rule in hardware that dependents of a faulting or assisted load wait for the load.

<Quiz id="q7" />

## A last exercise {#exercise}

**Problem.** An interviewer says: "The newest Intel cores still forward a zero to a faulting load, yet Intel lists them as not affected by LVI stale data. Why is zeroing the forwarded value not enough, and what hardware behaviour actually prevents load value injection?"

> [!SOLUTION] Show solution
>
> 1. **Zero is a value the victim computes on.** An LVI-NULL gadget uses the forwarded zero as the injected pointer or return target. When the attacker can map the page at virtual address zero, as a malicious SGX OS can, the victim's dependent load reads memory that the attacker controls at address zero, and the victim's gadget can still carry a secret into the cache. The AES-NI case study in the paper turns zeroed round keys into a transient reduced-round decryption, and the faulty output leaks the first round key.
> 2. **The hardware behaviour classes.** Intel's guidance separates LVI stale data, which forwards stale data to dependents; LVI zero data, which forwards zero; zero-at-ret, which forwards zero only when the load is next to retire and which Intel assesses as not exploitable on its own; and no forwarding, which prevents LVI. Zero-at-ret is the behaviour of cores that forward zero but keep the window too short for a dependent chain.
> 3. **The software consequence.** An `lfence` after the load makes the dependent instructions wait for the fault to be raised, so the value never reaches a use whichever value the core would have forwarded. That is why the all-loads mitigation covers both stale-data and zero-data injection, while a silicon fix that only zeroes the value covers neither completely.

## Sources {#sources}

- Van Bulck, Moghimi, Schwarz, Lipp, Minkin, Genkin, Yarom, Sunar, Gruss and Piessens, "LVI: Hijacking Transient Execution through Microarchitectural Load Value Injection", IEEE Symposium on Security and Privacy, 2020.
- Intel, "Load Value Injection", Software Security Guidance technical documentation (Intel-SA-00334, CVE-2020-0551).
- Intel, "An Optimized Mitigation Approach for Load Value Injection", Software Security Guidance best practices.
- Intel, "Intel Processors Load Value Injection Advisory" (INTEL-SA-00334).
