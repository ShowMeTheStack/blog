---
title: "Timing Countermeasures on Microcontrollers: Data-Independent Timing, Jitter, Dummy Instructions and Partitioning"
slug: "mcu-timing-countermeasures"
date: "2026-12-24"
updated: "2026-12-24"
description: "The defences a microcontroller offers against timing channels: Ibex's data-independent timing mode and what it costs, jitter from random delays and dummy instructions, and partitioning of memories and buses, each matched to the attacker it stops."
tags: [hardware-security, side-channels, timing, ibex, risc-v, microcontrollers, countermeasures, bus-contention]
series: "hardware-security"
series_order: 104
teaches: [hws-data-independent-timing-mode, hws-dummy-instruction-insertion, hws-mcu-partitioning-defences]
mentions: [hws-ibex-security-features, hws-constant-time-rules, hws-interrupt-padding, hws-nemesis-mechanism, hws-instruction-counting-leak, hws-busted-mechanism, hws-bus-channel-defences, hws-random-delays, hws-cache-partitioning]
prerequisites: [bus-contention-and-dma-timing-channels]
merged_from: []
---

The chapters of this part showed three ways to time a microcontroller from the outside of an isolated program. [Interrupt latency](/interrupt-latency-side-channels) reveals which instruction was running when an interrupt arrived, [single-stepping](/single-stepping-enclaves-and-mcus) turns every instruction into a measurement, and [bus contention](/bus-contention-and-dma-timing-channels) lets a DMA engine see when the victim touches a memory bank without interrupting it at all. [Interrupt defences](/defending-against-interrupt-attacks) handle the first two at the interrupt controller, chiefly by [padding](/defending-against-interrupt-attacks#entry-padding) every interrupt to a constant latency.

This chapter covers the remaining defences that a small core and its bus can provide. A core can offer a mode in which every instruction takes a time that does not depend on its data. It can add random delays, called jitter, so that the attacker's measurements stop lining up. And the memory system can be partitioned so that the attacker's bus master never shares a bank with the victim. Each defence answers one kind of observer, and the chapter ends with a matrix of which defence stops which attacker.

**Prerequisites:** [bus contention channels](/bus-contention-and-dma-timing-channels) for the DMA observer, and [constant-time programming](/constant-time-programming#rules) for the rules that every defence here assumes or replaces.

## Three observers of one branch {#observers}

A timing countermeasure is only meaningful against a stated observer, because different observers see different things. One small example shows all three. Rodrigues, Oliveira and Pinto, the authors of BUSted (IEEE Symposium on Security and Privacy 2024), compiled a balanced if-else statement for an Arm Cortex-M33. Both paths take 7 cycles, so the programmer believed it leaked nothing:

- The if path runs `cmp` (1 cycle), a not-taken `beq` (1), `movs` (1), a store `str` (1), a branch `b` (2) and a `nop` (1).
- The else path runs `cmp` (1), a taken `beq` (3), `movs` (1), `str` (1) and a `nop` (1).

![Two rows of cycle boxes numbered 0 to 6. The if path runs cmp, beq, movs, str, a two-cycle b and nop; the else path runs cmp, a three-cycle beq, movs, str and nop, so the store falls in cycle 3 on the if path and cycle 5 on the else path. An arrow marks an interrupt arriving at cycle 2. Below, three numbered notes: the end-to-end timer sees 7 cycles on both paths; the interrupt waits 1 cycle for movs or 2 cycles for beq, and single-stepping counts 6 or 5 instructions; the DMA on the same bank sees the store contend at cycle 3 on one path and cycle 5 on the other.](figures/observers.svg)

*Figure 1. Three observers of the same balanced branch, and what each one sees.*

The **end-to-end observer** times the whole call, for example a caller who measures how long a PIN check takes. It sees 7 cycles on both paths and learns nothing. The **interrupt observer** is privileged software that owns a timer, the attacker of Nemesis and single-stepping. An interrupt that arrives at cycle 2 waits for the 1-cycle `movs` on the if path and for the 3-cycle `beq` on the else path, so the latency differs, and [single-stepping](/defending-against-interrupt-attacks#counting) counts 6 instructions against 5. The **bus observer** is a second bus master, such as a DMA engine with a timer, that shares the memory bank. It sees the store at cycle 3 on the if path and at cycle 5 on the else path, because the store and the DMA transfer contend for the bank at that moment.

The defences in this chapter divide along the same lines:

| Defence | Makes equal or hides | Observer it answers |
|---|---|---|
| Constant-time code | the instruction sequence and addresses | all three, if done fully |
| Data-independent timing mode | each instruction's duration | end-to-end and latency |
| Jitter (random delays, dummy instructions) | the exact cycle of every event | mainly single-run observers, of any kind |
| Partitioning of banks and buses | the shared resource | the bus observer |

Constant-time code has its own chapter ([the rules](/constant-time-programming#rules)). The rest of this chapter is about what the hardware adds when the code is not perfect, or when the hardware itself makes instruction timing depend on data.

## Data-independent timing on Ibex {#dit}

Ibex, the RISC-V core used in OpenTitan ([its security features in overview](/open-riscv-cores-for-security-research#ibex-security)), has two pipeline stages by default; OpenTitan builds it with a third (writeback) stage, the branch-target ALU and a single-cycle multiplier. The numbers in this chapter are for the default two-stage core without the branch-target ALU, which is the configuration the documentation's cycle table describes. Ibex documents how many cycles each instruction stalls in its decode and execute stage, and several of those numbers depend on data ([the table and the reasons](/timing-as-a-signal-and-cycle-counters#variable-latency)). Constant-time code avoids the variable instructions in software. Ibex can also remove the variation in hardware with a **data-independent timing mode**, often shortened to DIT.

### Switching the mode on {#dit-switch}

The mode exists only in an Ibex built with the `SecureIbex` parameter. It is controlled by a custom machine-mode CSR at address `0x7C0`, which the CSR reference calls `cpuctrlsts` and the security page calls `cpuctrl`:

| Bit | Field | Meaning |
|---|---|---|
| 0 | `icache_enable` | 1 turns the instruction cache on |
| 1 | `data_ind_timing` | 1 turns data-independent timing on |
| 2 | `dummy_instr_en` | 1 turns dummy instruction insertion on |
| 5:3 | `dummy_instr_mask` | how often dummy instructions are inserted |

Three properties of this register shape how it is used. Its reset value is 0, so the mode is off until software turns it on. It is accessible in machine mode only, so a user-mode library cannot switch it on for itself and must rely on machine-mode firmware. And without `SecureIbex` the three security fields read as zero, so firmware can write the bit and read it back to learn whether the core supports the mode at all. Setting the bit is one instruction, `csrsi 0x7C0, 2`, which ORs the value 2 (bit 1) into the register.

### What the mode changes {#dit-effect}

The documentation lists three changes, and the RTL shows how each is made. The table gives the cycles an instruction spends in the decode and execute stage, which is its stall count plus one, for an Ibex whose memory answers in one cycle:

| Instruction | Mode off | Mode on |
|---|---|---|
| conditional branch, not taken | 1 | 3 |
| conditional branch, taken | 3 | 3 |
| `div` or `rem`, divisor zero | 2 | 37 |
| `div` or `rem`, divisor not zero | 37 | 37 |
| `mul` on the slow multiplier, operand $b = 3$ | 3 | 33 |
| `mul` on the default fast multiplier | 3 | 3 |

**Branches.** Without the mode, a taken branch spends one cycle evaluating its condition with the ALU, one computing the target, and then waits for the fetch from the new address, while a not-taken branch simply lets the next instruction through. With the mode on, every conditional branch takes the long path. This is the branch case of the decoder's state machine:

```systemverilog id="ibex-branch"
            branch_in_dec: begin
              // cond branch operation
              // All branches take two cycles in fixed time execution mode, regardless of branch
              // condition.
              // SEC_CM: CORE.DATA_REG_SW.SCA
              id_fsm_d         = (data_ind_timing_i || (!BranchTargetALU && branch_decision_i)) ?
                                     MULTI_CYCLE : FIRST_CYCLE;
              stall_branch     = (~BranchTargetALU & branch_decision_i) | data_ind_timing_i;
              branch_set_raw_d = (branch_decision_i | data_ind_timing_i);
```

Full case: [`ibex_id_stage.sv`, lines 926 to 934](https://github.com/lowRISC/ibex/blob/85b41d552f14f17c3ef7e45d49f92fa216289785/rtl/ibex_id_stage.sv#L926-L934).

`branch_decision_i` is the outcome from the ALU. With `data_ind_timing_i` set, the stall and the fetch redirect (`branch_set_raw_d`) happen whatever the outcome. A not-taken branch therefore also flushes the prefetch buffer and fetches again, from the address of the next instruction, which the decoder selects as the "target" when the registered outcome says not taken. The time is equal because both outcomes do the same work, with one exception in the fetch unit. Ibex fetches whole words, so a redirect to a 32-bit instruction that starts in the middle of a word needs two fetches and about one more cycle. A branch whose target and fall-through differ in this way still differs slightly in time, and a compiler can avoid it by aligning both. The mode also gives up the speed-up of the optional branch-target ALU for branches, so a core built with that ALU pays 3 cycles instead of 2 for taken branches too.

**Division by zero.** RISC-V defines the result of dividing by zero (a quotient with all bits set, and the dividend as the remainder), so the divider can return it at once. With the mode on, the divider runs its full long division anyway, and the defined result falls out of the arithmetic.

**The slow multiplier.** Ibex's area-saving multiplier adds one shifted copy of operand $a$ per bit of $b$ and normally stops when the remaining bits of $b$ are zero, so `mul` takes about $\lceil \log_2 b \rceil$ stall cycles. The documentation says the mode removes "early completion of multiplication by zero/one". The RTL removes more: with the mode on, `mul` never stops early and follows the same sequence of states as `mulh`, which the documentation lists at 32 stall cycles. The default fast multiplier and the single-cycle multiplier already take a fixed time, so the mode does not change them.

> [!DEEPER] Going deeper
> The division rows come from the divider's state machine: one cycle to check for a zero divisor, two to take the absolute values of the operands, 32 steps of long division, one to fix the sign of the result and one to hand it over, 37 cycles in all. A zero divisor goes straight from the check to the hand-over, 2 cycles. The documentation's pipeline table lists 37 stall cycles for a division, which would make 38 cycles; its own divider section and the RTL agree on 37.

### What the mode leaves alone {#dit-limits}

The documentation names three remaining sources of variation, and the design of the mode and of the fetch unit implies two more.

1. **Unaligned loads and stores.** A word access that crosses a word boundary becomes two bus transactions, so its time depends on the address. Critical code should use aligned accesses.
2. **The instruction cache.** A fetch that misses takes longer than one that hits. Software that needs fixed timing should turn the cache off (bit 0) or analyse its effect.
3. **Branch prediction.** Ibex has an experimental branch predictor, which must be off when branches need fixed timing.
4. **Which instructions run.** The mode makes each instruction's time independent of its operands; it does not make a load as fast as an add. A program whose number of loop iterations, or whose sequence of instructions, depends on a secret still leaks, and an interrupt still waits longer behind a load than behind an add, as [the lab's sawtooth](/lab-interrupt-latency-on-picorv32#sawtooth) showed on PicoRV32. Nor does it hide which address a load reads, which matters to a bus observer and to any cache.
5. **Where a redirect lands.** As described above, a redirect to a 32-bit instruction that straddles a word boundary costs about one more cycle. The two outcomes of a branch take equal time only when neither its target nor its next instruction is a 32-bit instruction that straddles a word boundary.

The documentation states the aim as execution time and power consumption that do not depend on data. The changes above concern cycles. The datapath still switches more or fewer wires depending on the operand values, which is what [power analysis](/why-power-leaks) measures, so the mode is not a power countermeasure.

<Quiz id="q1" />

## The PIN check with the mode off and on {#dit-pin}

The cost of the mode, and its limit, are clearest on a real routine. These are the two PIN checks of [the constant-time chapter](/constant-time-programming#compare): one returns at the first wrong digit, the other ORs the differences of all four digits and tests once.

```c id="pin-c"
int pin_early(const uint8_t *a, const uint8_t *b) {
    for (int i = 0; i < 4; i++)
        if (a[i] != b[i]) return 0;      /* leaves at the first wrong digit */
    return 1;
}

int pin_ct(const uint8_t *a, const uint8_t *b) {
    uint8_t d = 0;
    for (int i = 0; i < 4; i++)
        d |= a[i] ^ b[i];                /* no branch on the digits */
    return d == 0;
}
```

Compiled for RV32IMC at `-O2`, the loop of `pin_early` is two `add`s, two `lbu` byte loads, an `addi` and two `bne` branches: one leaves the loop on a mismatch, the other closes the loop. The loop of `pin_ct` has the same loads and adds, then `xor`, `or` and one `bne` that closes the loop. Its only branch depends on the loop counter.

> [!REALRUN] On a real machine
> GCC 14 for RV32IMC at `-O2` produces this code for the two functions (objdump output, local labels removed):
>
> ```text id="pin-asm"
> 00000000 <pin_early>:
>    0:	li	a5,0
>    2:	li	a2,4
>    4:	add	a3,a0,a5
>    8:	add	a4,a1,a5
>    c:	lbu	a3,0(a3)
>   10:	lbu	a4,0(a4)
>   14:	addi	a5,a5,1
>   16:	bne	a3,a4,22 <.L4>
>   1a:	bne	a5,a2,4 <.L3>
>   1e:	li	a0,1
>   20:	ret
>   22:	li	a0,0
>   24:	ret
> 00000026 <pin_ct>:
>   26:	li	a5,0
>   28:	li	a3,0
>   2a:	li	a6,4
>   2c:	add	a4,a0,a5
>   30:	add	a2,a1,a5
>   34:	lbu	a4,0(a4)
>   38:	lbu	a2,0(a2)
>   3c:	addi	a5,a5,1
>   3e:	xor	a4,a4,a2
>   40:	or	a3,a3,a4
>   42:	bne	a5,a6,2c <.L8>
>   46:	seqz	a0,a3
>   4a:	ret
> ```

The model below charges each instruction the cycles of the Ibex table: 1 for an ALU instruction, 2 for a load and for `ret`, and for a branch 3 or 1 as the mode and the outcome decide. It executes the compiled code with real register values, so the number of iterations comes out of the run, and every redirected fetch is charged one word; in this code the fall-throughs at `0x1a` and `0x46` straddle a word, which on a real core would add about a cycle to each such redirect. These are modelled cycle counts for a core whose memory always answers in one cycle. They are not measurements.

```python id="ibex-cost"
def cost(op, taken, dit):
    """cycles an instruction spends in ID/EX (stall cycles + 1)"""
    if op == 'bne':
        return 3 if (taken or dit) else 1   # DIT: every branch redirects
    if op in ('lbu', 'ret'):
        return 2                            # wait for memory / refetch
    return 1                                # li, add, addi, xor, or, seqz
```

<details><summary>Full program</summary>

```python id="ibex-full"
"""Cycle model of the two-stage Ibex running the -O2 PIN checks, with
data-independent timing (DIT) off and on. Memory answers in one cycle,
no branch-target ALU, fast multiplier; costs from the documented stalls."""
try:
    from svgplot import bars   # draws Figure 2 if the plotting helper is present
except ImportError:
    bars = None

CODE = {  # the -O2 code of each function, as the compiler printed it
    'pin_early': """li a5,0|li a2,4|L3: add a3,a0,a5|add a4,a1,a5|lbu a3,0(a3)
      |lbu a4,0(a4)|addi a5,a5,1|bne a3,a4,L4|bne a5,a2,L3|li a0,1|ret
      |L4: li a0,0|ret""",
    'pin_ct': """li a5,0|li a3,0|li a6,4|L8: add a4,a0,a5|add a2,a1,a5
      |lbu a4,0(a4)|lbu a2,0(a2)|addi a5,a5,1|xor a4,a4,a2|or a3,a3,a4
      |bne a5,a6,L8|seqz a0,a3|ret""",
}

def cost(op, taken, dit):
    """cycles an instruction spends in ID/EX (stall cycles + 1)"""
    if op == 'bne':
        return 3 if (taken or dit) else 1   # DIT: every branch redirects
    if op in ('lbu', 'ret'):
        return 2                            # wait for memory / refetch
    return 1                                # li, add, addi, xor, or, seqz

def run(func, guess, pin, dit):
    prog, labels = parse(CODE[func])
    r = {'a0': 0x100, 'a1': 0x200}
    mem = {0x100 + i: g for i, g in enumerate(guess)}
    mem.update({0x200 + i: p for i, p in enumerate(pin)})
    pc = cycles = 0
    while True:
        op, args = prog[pc]
        val = lambda x: r.get(x, 0)
        taken = False
        if op == 'li':     r[args[0]] = int(args[1])
        elif op == 'add':  r[args[0]] = val(args[1]) + val(args[2])
        elif op == 'addi': r[args[0]] = val(args[1]) + int(args[2])
        elif op == 'xor':  r[args[0]] = val(args[1]) ^ val(args[2])
        elif op == 'or':   r[args[0]] = val(args[1]) | val(args[2])
        elif op == 'seqz': r[args[0]] = int(val(args[1]) == 0)
        elif op == 'lbu':  r[args[0]] = mem[val(args[1][2:-1])]
        elif op == 'bne':  taken = val(args[0]) != val(args[1])
        cycles += cost(op, taken, dit)
        if op == 'ret':
            return r['a0'], cycles
        pc = labels[args[2]] if taken else pc + 1

def parse(text):
    prog, labels = [], {}
    for item in text.split('|'):
        item = item.strip()
        if ':' in item:
            lab, item = item.split(':')
            labels[lab] = len(prog)
            item = item.strip()
        op, _, rest = item.partition(' ')
        prog.append((op, rest.split(',') if rest else []))
    return prog, labels

PIN = [4, 7, 1, 9]
guesses = [PIN[:j] + [(PIN[j] + 1) % 10] + [0] * (3 - j) for j in range(4)] + [PIN]
print("right leading digits      0   1   2   3   4")
series = {}
for func in ('pin_early', 'pin_ct'):
    for dit in (False, True):
        res = [run(func, g, PIN, dit) for g in guesses]
        assert [a for a, _ in res] == [0, 0, 0, 0, 1]
        c = [cy for _, cy in res]
        series[(func, dit)] = c
        label = f"{func}, DIT {'on' if dit else 'off'}"
        print(f"{label:24s}" + "".join(f"{x:4d}" for x in c))
off, on = series[('pin_ct', False)][0], series[('pin_ct', True)][0]
print(f"DIT cost for pin_ct: {on - off} cycles on {off} "
      f"({100 * (on - off) / off:.1f}%)")
if bars:
    bars(series, "dit_pin.svg")
```

</details>

For the PIN 4719, the guesses have 0 to 4 right leading digits:

```text id="ibex-out"
right leading digits      0   1   2   3   4
pin_early, DIT off        15  26  37  48  47
pin_early, DIT on         15  28  41  54  57
pin_ct, DIT off           52  52  52  52  52
pin_ct, DIT on            54  54  54  54  54
DIT cost for pin_ct: 2 cycles on 52 (3.8%)
```

![Two bar charts of modelled cycles per call against the number of right leading digits. Top, pin_early: with the mode off the bars are 15, 26, 37, 48 and 47; with the mode on they are 15, 28, 41, 54 and 57. Bottom, pin_ct: 52 for every guess with the mode off and 54 with it on.](figures/dit-pin.svg)

*Figure 2. Modelled cycles of the two PIN checks on Ibex, with data-independent timing off and on.*

**The mode does not fix the early exit.** With the mode off, each extra right digit among the first three adds 11 cycles, one full iteration. With the mode on, the not-taken mismatch branch costs 3 instead of 1, so each iteration takes 13 cycles and each right digit adds 13. The leak is still there, and slightly larger. The fourth digit even changes direction: with the mode off, the right fourth digit finishes 1 cycle faster than a wrong one (47 against 48), because the loop-closing branch falls through; with the mode on it finishes 3 cycles slower (57 against 54). The mode makes each branch take the same time, but the number of iterations still follows the PIN.

**The mode's cost on constant-time code.** `pin_ct` takes 52 cycles for every guess with the mode off and 54 with it on. Its loop-closing branch is taken three times and falls through once, and only the fall-through gets slower. The general rule follows from the table: on a core without the branch-target ALU, switching the mode on adds

$$
\begin{aligned}
\Delta &= 2\,n_{\text{nt}} + 35\,n_{\text{div0}} + \Delta_{\text{mul}}
\end{aligned}
$$

cycles, where $n_{\text{nt}}$ is the number of not-taken conditional branches executed, $n_{\text{div0}}$ the number of divisions by zero, and $\Delta_{\text{mul}}$ the lost early exits of the slow multiplier (zero with the fast one). With the branch-target ALU, add $n_{\text{taken}}$, one cycle per taken branch. A loop pays 2 cycles once, at its exit. Code full of forward branches that are usually not taken, such as error checks, pays more. Code that is already constant time has few branches on data, so for it the mode is cheap.

**Problem.** A signature check runs in 5000 cycles with the mode off on an Ibex with the fast multiplier and no branch-target ALU. It executes 400 conditional branches, of which 150 are taken, and 3 divisions, none by zero. How many cycles does it take with the mode on, and what is the overhead?

> [!SOLUTION] Show solution
>
> 1. Only not-taken branches and divisions by zero get slower. Not-taken branches: $400 - 150 = 250$.
> 2. Each costs 2 more cycles, and there are no divisions by zero, so the extra cycles are
>
>    $$
>    \Delta = 2 \times 250 + 35 \times 0 = 500.
>    $$
>
> 3. The run takes $5000 + 500 = 5500$ cycles, an overhead of $500 / 5000 = 10\%$.

<Quiz id="q2" />

<Quiz id="q3" />

## Jitter: making time unpredictable {#jitter}

Equal timing is the strongest answer, but it is not always reachable. A legacy library may branch on secrets, the bus observer sees when accesses happen rather than how long the code takes, and a fault attacker needs to know when an instruction runs. The other answer is to make the timing unpredictable. Microcontrollers are attractive targets precisely because they are deterministic: the same code from the same state takes the same cycles every time, and BUSted's DMA gadgets rely on that to check a single precomputed cycle for contention.

**Random delays at domain switches.** BUSted's authors propose that the secure kernel insert a random delay when it switches into the victim. The spy then cannot know in advance which cycle to watch. A random delay at the start only shifts the whole execution, though: the gaps between the victim's events are unchanged, so an observer who records the whole contention pattern can line it up again afterwards. Jitter is stronger when it is spread through the execution, which stretches the gaps themselves. Both kinds need random numbers, and not every microcontroller has a random number generator. The [randomised interrupt delay](/defending-against-interrupt-attacks#random-delay) applied the same idea at the interrupt controller. [Hiding countermeasures](/hiding-countermeasures#random-delays) treats random delays as a defence against power analysis in general.

### Dummy instruction insertion on Ibex {#dummy}

Ibex spreads its jitter through the instruction stream. With bit 2 of `cpuctrlsts` set, the fetch stage inserts a **dummy instruction** at random intervals. The interval is set by the 3-bit mask field: the documentation gives the spacing as at most 4, 8, 16 or 32 real instructions for the masks 000, 001, 011 and 111. A linear-feedback shift register (LFSR) picks each interval.

![Two runs of the same eight real instructions, I1 to I8, drawn as boxes. In run 1 an add dummy of 1 cycle follows I2 and a div dummy of 37 cycles follows I5, and I8 starts at cycle 45. In run 2 a mul dummy of 3 cycles follows I1 and an and dummy of 1 cycle follows I6, and I8 starts at cycle 11. Real instructions take 1 cycle each; the div box is not drawn to scale.](figures/dummy-stream.svg)

*Figure 3. Dummy instructions inserted at random places. The target instruction I8 starts at a different cycle in each run.*

The RTL shows what a dummy instruction is. It is an ordinary register-register instruction whose destination is `x0`, so its result is thrown away. The LFSR chooses the operation from add, multiply, divide and AND, and chooses the two source registers among the program's own registers. The instruction then goes through decode and execute like any other. Four consequences follow:

- **The cost depends on the operation.** An add or AND takes 1 cycle and a multiply 3 on the fast multiplier, while a divide occupies the divider for its full long division, 37 cycles with the mode on. Divisions dominate the cost.
- **Software counters see it partly.** Dummy instructions are not counted in `minstret` (instructions retired) and do not count as a step for the debugger, but they take cycles, so they appear in `mcycle`. The step-counting observer of Figure 1 therefore counts the same real instructions with or without dummies.
- **The core needs a multiplier.** The feature inserts multiplications and divisions, so Ibex must be built with the M extension.
- **The pattern is only as random as the seed.** The LFSR's initial seed is a build parameter. Software can re-seed it through the `secureseed` CSR at `0x7C1` with values from a true random number generator; reads of `secureseed` return zero.

The Ibex documentation does not quantify the benefit. The next section estimates the cost and the benefit in a model.

<Quiz id="q4" />

### What dummies buy against faults and timing {#dummy-model}

A fault attacker who wants to skip one instruction, such as the branch that rejects a wrong PIN, fires a glitch a fixed number of cycles after a trigger it can see ([how glitches cause faults](/why-faults-happen-timing-violations#clock-glitch)). A timing attacker compares how long two guesses take. The model gives both attackers an Ibex with dummy instructions. Each real instruction takes 1 cycle; after each dummy the gap to the next is drawn uniformly from 0 to 3, 7, 15 or 31 real instructions, which is how the RTL masks a 5-bit random value; the operation is drawn uniformly from the four; and the mode is on, so every dummy division takes 37 cycles. The target is the 40th real instruction after the trigger.

```python id="jitter-core"
def extra(n_real, mask, rng):
    """cycles the dummies add before real instruction number n_real runs"""
    done, added = 0, 0
    gap = rng.randint(0, MAXGAP[mask])
    while done + gap <= n_real:          # a dummy goes in after `gap` real ones
        done += gap
        added += COST[rng.choice(list(COST))]
        gap = rng.randint(0, MAXGAP[mask])
    return added
```

<details><summary>Full program</summary>

```python id="jitter-full"
"""Dummy instructions on a toy Ibex: what they cost, how they spread the cycle
of one target instruction, and what averaging does to them. Simulated, seeded."""
import math
import random
try:
    from svgplot import hist   # draws Figure 4 if the plotting helper is present
except ImportError:
    hist = None

COST = {'add': 1, 'and': 1, 'mul': 3, 'div': 37}  # cycles, fast multiplier, DIT on
MAXGAP = {'000': 3, '001': 7, '011': 15, '111': 31}  # real instructions between dummies

def extra(n_real, mask, rng):
    """cycles the dummies add before real instruction number n_real runs"""
    done, added = 0, 0
    gap = rng.randint(0, MAXGAP[mask])
    while done + gap <= n_real:          # a dummy goes in after `gap` real ones
        done += gap
        added += COST[rng.choice(list(COST))]
        gap = rng.randint(0, MAXGAP[mask])
    return added

N_REAL, RUNS = 40, 100_000              # target: the 40th real instruction
print("seed 2026; target = real instruction 40; every real instruction 1 cycle")
print("mask  extra/real  best glitch cycle  hit chance  tries for 50%")
for mask in MAXGAP:
    rng = random.Random(2026)
    mean_cost = sum(COST.values()) / len(COST)
    per_real = mean_cost / (MAXGAP[mask] / 2)
    hits = {}
    for _ in range(RUNS):
        c = N_REAL + extra(N_REAL, mask, rng)
        hits[c] = hits.get(c, 0) + 1
    best = max(hits, key=hits.get)
    p = hits[best] / RUNS
    tries = math.ceil(math.log(0.5) / math.log(1 - p))
    print(f"{mask}  {per_real:10.2f}  {best:17d}  {100 * p:9.2f}%  {tries:13d}")
    if mask == '011' and hist:
        hist(hits, 'spread.svg', 'Cycle of the target instruction, mask 011',
             'Histogram of the cycle at which real instruction 40 runs over 100000 simulated runs '
             'with dummy instructions at most 15 real instructions apart; the most frequent cycle is '
             'marked.', 'cycle of instruction 40', mark=best)
seen = {N_REAL + extra(N_REAL, '000', random.Random(7)) for _ in range(1000)}
print(f"mask 000, same seed after every reset: {len(seen)} distinct cycle(s) in 1000 runs")

# timing attacker: which of two guesses keeps the PIN check running longer?
# pin_early with DIT on: j right digits -> 15 + 13 j cycles, 10 + 7 j real instructions
def measure(j, rng):
    return 15 + 13 * j + extra(10 + 7 * j, '000', rng)

rng = random.Random(2026)
print("mask 000, guesses with 2 and 3 right digits; trials 2000")
for n in (1, 10, 100):
    right = 0
    for _ in range(2000):
        a = sum(measure(2, rng) for _ in range(n))
        b = sum(measure(3, rng) for _ in range(n))
        right += b > a
    print(f"  {n:3d} measurements each: slower guess found {100 * right / 2000:.1f}%")
```

</details>

```text id="jitter-out"
seed 2026; target = real instruction 40; every real instruction 1 cycle
mask  extra/real  best glitch cycle  hit chance  tries for 50%
000        7.00                330       0.92%             76
001        3.00                128       2.29%             30
011        1.40                 82       5.57%             13
111        0.68                 41      12.25%              6
mask 000, same seed after every reset: 1 distinct cycle(s) in 1000 runs
mask 000, guesses with 2 and 3 right digits; trials 2000
    1 measurements each: slower guess found 71.0%
   10 measurements each: slower guess found 97.0%
  100 measurements each: slower guess found 100.0%
```

![A histogram of the cycle at which real instruction 40 runs, over 100000 simulated runs with mask 011. The runs fall in clusters about 37 cycles apart, one cluster for each number of dummy divisions before the target. The most frequent cycle, in the cluster with one division, is marked and holds about 5.6% of the runs.](figures/spread.svg)

*Figure 4. Where the target instruction lands with dummy instructions at most 15 real instructions apart (simulated).*

The clusters in Figure 4 sit about 37 cycles apart because each dummy division moves the target by a whole long division; the cheap dummies only blur each cluster.

**The cost is large.** A dummy costs $(1 + 1 + 3 + 37)/4 = 10.5$ cycles on average, and the mean gap with mask 000 is $3/2 = 1.5$ real instructions, so the dummies add $10.5 / 1.5 = 7$ cycles per real instruction. For code that otherwise runs at about one instruction per cycle, that is a slowdown of about eight times. Mask 111 adds 0.68 cycles per real instruction. The divisions are most of the cost.

**Against a glitch, dummies multiply the number of attempts.** Without dummies the target runs at cycle 40 every time. With them, the attacker's best choice is the most likely cycle, and that hits the target with a chance of 12.25% for mask 111 down to 0.92% for mask 000. With independent attempts, a 50% chance of at least one hit needs 6 tries in the first case and 76 in the second. This raises the cost of an attack that may already need thousands of attempts to find the right glitch parameters ([campaign statistics](/fault-campaign-statistics)). It does not make the attack impossible.

**The seed decides everything.** If the LFSR starts from the same seed after every reset, the dummy pattern is the same in every run: the model finds the target at 1 distinct cycle in 1000 runs. A fault attacker resets the device between attempts, so without re-seeding from a true random source at boot, the jitter is invisible to exactly the attacker it was meant to stop.

**Against a timing attacker, averaging wins.** The jitter is noise with a fixed mean, so a difference in the mean survives. Comparing guesses with 2 and 3 right digits, one measurement of each picks the slower guess 71.0% of the time; ten measurements give 97.0% and a hundred give 100.0%. Jitter therefore hurts single-run attackers most, such as BUSted watching one PIN entry, whose precomputed cycle no longer lines up, or an attacker who sees one key generation: in the model one measurement of each guess is right only 71.0% of the time, against certainty without dummies. An attacker who can repeat the victim is only slowed down. [Measuring leaks under noise](/testing-for-timing-leaks-welch-and-dudect#samples) gives the general rule for how the number of measurements grows with the noise.

> [!DEEPER] Going deeper
> The documentation's ranges and the RTL differ by one. In the RTL a 5-bit value from the LFSR is ANDed with the mask followed by two 1 bits, giving a threshold of 0 to 3, 7, 15 or 31. A counter of real instructions is cleared at each insertion, and the next dummy goes in when the counter equals the threshold, so a threshold of 0 inserts two dummies back to back. Dummy divisions also carry a small data dependence of their own: with the mode off, a dummy division whose randomly chosen divisor register holds zero takes 2 cycles instead of 37. Running dummies together with the mode removes that. Trace-alignment techniques for power analysis, such as elastic alignment, try to undo jitter by detecting the inserted operations in each trace; [hiding countermeasures](/hiding-countermeasures) discusses them.

<Quiz id="q5" />

## Partitioning memories and buses {#partitioning}

Data-independent timing and jitter work on the core. The bus observer needs no core at all: BUSted's DMA engine contends with the victim for an SRAM bank, and the bus arbiter's delay is the signal. In the paper's measurements a DMA transfer takes 4 cycles without contention and 6 with it, and the spy reads that difference with a timer. The defence that removes the shared state is **partitioning**: give the sensitive domain and the untrusted bus masters separate resources, so that no arbitration ever happens between them.

![Top: a shared bank. The CPU running the secure victim and the attacker's DMA both reach SRAM bank 0 through the bus matrix; the arbiter delays the DMA from 4 to 6 cycles whenever the victim stores. Bottom: partitioned banks. The victim's data lives in bank 1, which only the secure CPU accesses; the DMA reaches only bank 0 and always takes 4 cycles.](figures/partition.svg)

*Figure 5. Partitioning: with the victim's data in its own bank, the DMA's transfer time no longer depends on the victim.*

BUSted's authors call bank separation the most effective countermeasure, and their own boards show why it is not always available. The STM32L552 has 256 KiB of SRAM in two banks, 192 KiB and 64 KiB, and the secure firmware (TF-M) owns the 64 KiB bank, but by default it allocated the attacked application's data in the 192 KiB bank that the non-secure side shares. The SAM L11 has a single 16 KiB SRAM bank, so it cannot be partitioned at all. Partitioning also fails when code is copied from flash into SRAM to run faster, because instruction fetches then go to the shared bank too.

When the banks cannot be separated, the paper lists weaker options at the bus level:

- **Disable DMA during sensitive code.** This removes the spy's bus master, at the cost of every peripheral that relies on DMA while the code runs.
- **Give the DMA the highest priority.** On an arbiter with programmable priorities, the DMA then never waits, so it sees no contention. The attacker controls that DMA, though, and can now starve the CPU, which turns a side channel into a denial of service.
- **Time-division arbitration.** Each master gets fixed time slots whether or not the others use theirs, so a master's latency never depends on another's traffic; [the bus contention chapter](/bus-contention-and-dma-timing-channels) models it. The cost is bandwidth left unused in idle slots.
- **Random delays and balanced code**, the defences of the previous sections.

The same idea scales up. On application processors the shared resources are caches, DRAM banks and memory bandwidth, and the partitioning defences are cache way and set partitioning, page colouring and bandwidth allocation ([defending caches](/defending-caches#way-partitioning), [page colours](/defending-caches#colouring)). The trade-off is the same: resources reserved for one domain are unavailable to the others.

<Quiz id="q6" />

## Which defence for which attacker {#matrix}

Each defence holds only under an attacker model, and the papers state theirs. BUSted assumes the victim already disables interrupts against Nemesis, so its attacker uses DMA and timers; it assumes a correct secure kernel and no physical access. Ibex's documentation targets an external observer of timing and power. Dummy instructions assume an attacker who needs cycle-exact alignment. Figure 6 combines these models for six defences.

![A grid of six defences against five observers. Constant-time code stops the end-to-end, interrupt-latency, step-counting and bus observers but not fault timing. The DIT mode partly answers the end-to-end and latency observers and nothing else. Dummy instructions raise the cost for the end-to-end, latency, bus and fault-timing observers and leave the step count unchanged. A random delay at domain entry raises the cost for the end-to-end observer and for fault timing and only shifts the trace for the latency and bus observers. Bank partitioning stops only the bus observer. Disabling interrupts stops the latency and step-counting observers.](figures/matrix.svg)

*Figure 6. Which defence answers which observer. "Stops" assumes the defence is applied fully; "cost" means it raises the number of measurements or attempts; "shift" means it moves the whole trace without changing the gaps inside it.*

Three conclusions follow from the matrix.

1. **No single defence covers every column.** A secure routine on a microcontroller that shares a bank with an untrusted DMA engine needs constant-time code for the end-to-end and counting observers, [interrupt padding](/defending-against-interrupt-attacks#double-padding) or [disabling](/defending-against-interrupt-attacks#secure-handling) for the latency observer, and partitioning or balanced memory accesses for the bus observer.
2. **Equalising and randomising answer different attackers.** The mode and constant-time code remove the difference, so repetition does not help the attacker. Jitter only hides the difference in noise, which repetition removes, so it fits single-run threats and fault timing best.
3. **Each defence is evaluated differently.** A timing mode is checked by running the same code on many inputs and confirming the cycle counts are equal, as the model did for `pin_ct`, or with a fixed-versus-random test on measured times ([Welch's test and dudect](/testing-for-timing-leaks-welch-and-dudect)). Jitter is evaluated by the number of measurements or attempts an attacker needs, as in the model's tables. Partitioning is checked by confirming that the spy's latency stays at its uncontended value whatever the victim does.

These defences carry beyond Ibex. Arm's DIT bit and Intel's DOIT mode are data-independent timing for listed instructions on application processors, and RISC-V's Zkt extension promises it for a list of instructions on any core that claims it ([the three promises compared](/crypto-instructions-and-accelerators#dit-doit)). None of them covers branches the way Ibex's mode does, so on those processors secret branches remain the programmer's problem.

<Quiz id="q7" />

## A last exercise: harden a PIN entry on a small core {#exercise}

A smart lock runs its PIN check in the secure world of a microcontroller with one SRAM bank, a DMA engine the non-secure side can program, and an Ibex-like core with data-independent timing and dummy instructions. The check is the early-exit loop. Which changes stop which observer, and what remains?

> [!SOLUTION] Show solution
>
> 1. **End-to-end and counting observers.** Replace the early exit with the constant-time compare. The mode alone does not help, because the number of iterations follows the PIN.
> 2. **Latency observer.** Switch on the data-independent timing mode so that each instruction's duration is fixed, and disable or pad interrupts during the check.
> 3. **Bus observer.** With one bank, partitioning is impossible. The constant-time compare already makes every load happen at the same cycle for every PIN, which removes what the DMA could see. If the code cannot be made balanced, disable DMA during the check.
> 4. **Fault attacker.** Turn on dummy instructions with a mask such as 011, and re-seed the LFSR from the true random number generator at every boot; without re-seeding the jitter is the same after every reset.
> 5. **Cost.** The mode costs 2 cycles per not-taken branch, a few cycles for this check. The dummies cost far more, so many designs enable them only around the sensitive routine.

## Sources {#sources}

- lowRISC, Ibex documentation and RTL at commit 85b41d5: the Security Features, Control and Status Registers, Pipeline Details, Instruction Decode and Execute, and Instruction Fetch pages, the named configurations, and the RTL files `ibex_id_stage.sv`, `ibex_multdiv_slow.sv`, `ibex_multdiv_fast.sv`, `ibex_fetch_fifo.sv` and `ibex_dummy_instr.sv`.
- Rodrigues, Oliveira and Pinto, "BUSted!!! Microarchitectural Side-Channel Attacks on the MCU Bus Interconnect", IEEE Symposium on Security and Privacy 2024.
- Van Bulck, Piessens and Strackx, "Nemesis: Studying Microarchitectural Timing Leaks in Rudimentary CPU Interrupt Logic", ACM CCS 2018.
- Tan, Ma, Pinto, Guan, Zhang, Xu, Lin, Hu and Zhao, "SoK: Where's the 'up'?! A Comprehensive (bottom-up) Study on the Security of Arm Cortex-M Systems", USENIX WOOT 2024, a survey that compares Cortex-M defences by the protection they give, their run-time cost and the hardware they need.
