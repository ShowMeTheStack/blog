---
title: "Arm Cortex-M for Comparison II: TrustZone-M, the SAU and Secure Gateways"
slug: "trustzone-m"
date: "2026-12-23"
updated: "2026-12-23"
description: "TrustZone for Armv8-M splits a microcontroller into a Secure and a Non-secure world by the address of every access. This chapter covers the two security states, the SAU and IDAU, Secure gateways and veneers, register clearing, banked registers and interrupts, a PIN service with a pointer bug and its fix, and TF-M and PSA."
tags: [hardware-security, arm, cortex-m, trustzone-m, armv8-m, sau, idau, secure-gateway, cmse, tf-m, psa]
series: "Hardware Security"
series_order: 8
teaches: [hws-trustzone-m-states, hws-sau-idau, hws-nsc-and-sg, hws-secure-function-calls, hws-banked-registers-tzm, hws-tfm-and-psa]
mentions: [hws-armv8m-mpu, hws-cortex-m-exception-model]
prerequisites: [cortex-m-exceptions-and-mpu]
merged_from: []
---

A microcontroller in a smart lock, a sensor or a payment terminal often holds something that its application code should never see: a key, a stored PIN, the code that checks a firmware update. On older Cortex-M parts the only protection was the [MPU](/cortex-m-exceptions-and-mpu), which privileged code can reprogram, so one bug in the operating system exposed everything. The Armv8-M architecture adds an optional Security Extension, sold as **TrustZone for Armv8-M** or TrustZone-M. It splits the chip into a Secure world and a Non-secure world, decides which world owns every address, and lets the hardware check each crossing between the two.

This chapter covers the two security states, address attribution by the SAU and the IDAU, Secure gateways, register clearing, banked registers and interrupts. A Python model and a toy system on an emulated Cortex-M33 check the rules case by case, and a PIN service shows the most common mistake behind the gateway and its fix.

**Prerequisites:** [Cortex-M exceptions and the MPU](/cortex-m-exceptions-and-mpu) for Thread and Handler mode, the two stack pointers, exception stacking and the Armv8-M MPU.

## Two security states beside two privilege levels {#states}

A Cortex-M core without the Security Extension already has two independent choices for the code that is running: [Thread mode or Handler mode, and privileged or unprivileged](/cortex-m-exceptions-and-mpu#modes) (Handler mode is always privileged). The Security Extension adds a third, independent choice: the **Secure state** or the **Non-secure state**. Each world therefore has its own privileged kernel and its own unprivileged tasks, as Figure 1 shows. A Non-secure privileged handler is still Non-secure: privilege gives it no access to Secure memory.

![A two-by-two grid. Columns: Secure state on the left, Non-secure state on the right. Rows: privileged on top, unprivileged below. Top left: Secure privileged, Handler or Thread mode, for example the Secure firmware's core and its fault handlers, stack pointers MSP_S and PSP_S. Bottom left: Secure unprivileged, Thread mode, for example an isolated Secure service. Top right: Non-secure privileged, for example the RTOS kernel and its interrupt handlers, stack pointers MSP_NS and PSP_NS. Bottom right: Non-secure unprivileged, the application tasks. A vertical bar between the columns is labelled "crossings checked by hardware: SG to enter, BXNS and BLXNS to leave, exceptions". The top left cell notes that reset starts there.](figures/states.svg)

*Figure 1. Security state and privilege are independent. Each security state has its own MSP and PSP, and reset starts in the Secure privileged corner.*

The security state is tied to memory. Every address is attributed Secure or Non-secure (the next section explains how), and the core is in the Secure state exactly when it executes code from Secure memory. Data accesses follow two rules:

- Secure code may read and write both Secure and Non-secure memory. An access to a Non-secure address goes out on the bus as a Non-secure transaction.
- Non-secure code may access only Non-secure memory. An access to a Secure address raises a **SecureFault**, an exception that always goes to the Secure world. On Armv8-M Baseline cores such as the Cortex-M23, which have no SecureFault exception, it raises a Secure HardFault instead.

After reset the core starts in the Secure state, privileged, in Thread mode. The Secure firmware configures the attribution and the bus filters, then starts the Non-secure image, which may be an ordinary RTOS that knows nothing about TrustZone.

Moving between the worlds needs no monitor program. On application processors with TrustZone-A, a world switch is an `SMC` instruction that traps to a Secure Monitor at exception level EL3, which saves one world and restores the other (see the [TrustZone-A chapter](/trustzone-for-application-processors)). On TrustZone-M a crossing is an ordinary function call, return or exception, checked by the hardware as it happens, which keeps it cheap enough for a microcontroller.

Every bus transaction also carries a security attribute (on AMBA AHB5 a [signal called HNONSEC](/soc-anatomy-for-security#amba)), which lets [components outside the core](/soc-anatomy-for-security#who-checks) enforce the split: a **memory protection controller** (MPC) in front of a RAM or flash, and a **peripheral protection controller** (PPC) in front of a group of peripherals, accept or block each transaction according to how the Secure firmware configured them.

<Quiz id="q1" />

## Attributing every address: the SAU and the IDAU {#attribution}

Each address gets one of three attributes:

- **Secure (S)**: only Secure code may access it.
- **Non-secure callable (NSC)**: Secure memory, with one exception. Non-secure code may branch into it, but only onto a Secure gateway instruction.
- **Non-secure (NS)**: both worlds may access it.

Two units answer the question "which attribute does this address have?" for every instruction fetch and data access.

The **Security Attribution Unit (SAU)** sits inside the core and is defined by Arm. Secure privileged code programs it through five registers. `SAU_CTRL` has an ENABLE bit (bit 0) and an ALLNS bit (bit 1). `SAU_TYPE` says how many regions exist, and `SAU_RNR` selects one of them. `SAU_RBAR` holds the region's base address and `SAU_RLAR` its limit address, the NSC bit (bit 1) and the region's enable bit (bit 0). Base and limit are stored from bit 5 upwards, so regions start and end on 32-byte boundaries, and the limit is inclusive: the hardware fills in ones in the low five bits. The Cortex-M23 and Cortex-M33 can be built with 0, 4 or 8 SAU regions. Three rules decide what the SAU answers:

- an address inside exactly one enabled region gets that region's attribute, NS or NSC;
- an address inside no region, or inside two overlapping regions, is Secure;
- with the SAU disabled, every address is Secure, unless ALLNS is set, in which case the SAU answers NS everywhere and leaves the decision to the IDAU.

The **Implementation Defined Attribution Unit (IDAU)** sits outside the core and is designed by the chip maker. It describes a fixed map of up to 256 regions and may mark some of them **exempt**, meaning not checked at all; parts of the private peripheral area that holds the core's own control registers are exempt. A common design uses address bit 28. The same physical RAM then appears twice, once at `0x00xxxxxx` and once at `0x10xxxxxx`. The IDAU answers NS for the alias with bit 28 clear and S for the alias with bit 28 set, and an MPC decides, block by block, which alias may actually reach the memory. Some IDAUs can also answer NSC: Arm's SSE-200 subsystem has a register that lets the Secure firmware make its whole Secure code alias "NSC-capable", and the STM32L5's IDAU marks fixed address ranges as NSC.

**Combining the two answers.** The final attribute is the more secure of the two answers, in the order S > NSC > NS. The table below is that rule written out.

| SAU | IDAU NS | IDAU NSC | IDAU S |
|---|---|---|---|
| NS | NS | NSC | S |
| NSC | NSC | NSC | S |
| S | S | S | S |

Two consequences follow. First, an SAU region cannot make IDAU-Secure memory Non-secure, which is why a mistaken NS region over the Secure alias is harmless. Second, an address is NSC only when at least one unit says NSC and neither says S. On a part whose IDAU never answers NSC for its Secure code alias, the gateways must therefore live in memory that the IDAU calls NS and the SAU calls NSC.

**A toy map.** The rest of the chapter uses one small system, shown in Figure 2: a 4 MiB RAM seen at `0x00000000` (NS alias) and `0x10000000` (Secure alias), and an IDAU that looks only at the top four address bits. Secure code starts at `0x10000000` and Secure data at `0x10100000`. The veneers occupy the 32 bytes at `0x10200000`, and the Non-secure image owns the last mebibyte, `0x00300000` to `0x003FFFFF`. For the IDAU's top-nibble values 0, 2 and 4 the answer is NS, for 3 and 5 it is S, and for 1, the Secure code alias, it is NSC because the firmware asked for that. The Secure firmware programs three SAU regions:

```c id="sau-setup"
static void sau_region(uint32_t n, uint32_t base, uint32_t size, uint32_t nsc)
{
    REG(SAU_RNR) = n;                                  /* select region n */
    REG(SAU_RBAR) = base;                              /* first byte, 32-byte aligned */
    REG(SAU_RLAR) = (base + size - 32) | nsc << 1 | 1; /* last 32-byte block, NSC, enable */
}

static void sau_setup(void)
{
    sau_region(0, 0x00300000u, 0x100000u, 0);  /* Non-secure image, data and stack */
    sau_region(1, 0x10200000u, 32, 1);         /* NSC: the veneers */
    sau_region(2, 0x30000000u, 32, 0);         /* a mistake: NS over Secure SRAM */
    REG(SAU_CTRL) = 1;                         /* ENABLE = 1, ALLNS = 0 */
}
```

Work through four addresses with the table. `0x00300080` is inside region 0 and the IDAU says NS, so it is NS. `0x10200000`, the first veneer, is inside region 1 (NSC) and the IDAU says NSC, so it is NSC. `0x10100000` is in no region, so the SAU says S and the result is S whatever the IDAU says. `0x30000000` is inside region 2, so the SAU says NS, but the IDAU says S and the more secure answer wins: it is S. The mistake in region 2 changes nothing.

![A memory map drawn as a vertical strip of address ranges with three columns beside it: the IDAU's answer, the SAU's answer and the final attribute. 0x00300000 to 0x003FFFFF, the Non-secure image: IDAU NS, SAU region 0 NS, final NS. 0x10000000, Secure code: IDAU NSC, SAU no region so S, final S. 0x10100000, Secure data: IDAU NSC, SAU S, final S. 0x10200000, 32 bytes of veneers: IDAU NSC, SAU region 1 NSC, final NSC. 0x30000000, Secure SRAM alias: IDAU S, SAU region 2 NS by mistake, final S. A note says the more secure answer wins: S above NSC above NS.](figures/memory-map.svg)

*Figure 2. The toy map. Only the 32 bytes of veneers end up NSC, and the mistaken NS region over Secure SRAM has no effect.*

Real firmware enables the SAU last, followed by `DSB` and `ISB` barriers so that the next instruction already sees the new map. Until then everything is Secure, which is safe.

<Quiz id="q2" />

## Calling Secure code: NSC regions, SG and veneers {#sg}

Non-secure code needs Secure services without being able to jump into the middle of Secure code, for example just past a PIN check. The architecture therefore allows exactly one way in.

> [!DEFINITION] Secure gateway rule
> A branch or call from the Non-secure state to an address that is not NS succeeds only if the address is NSC and the instruction at it is **SG** (Secure Gateway). SG switches the core to the Secure state and clears bit 0 of the link register LR. Any other target raises a SecureFault with the INVEP (invalid entry point) flag set in the Secure Fault Status Register, SFSR.

**SG must be the first instruction.** The hardware checks the instruction at the branch target, so the entry point is fixed. Executing SG anywhere else does nothing harmful: in the Secure state, or from NS memory, it behaves as a no-operation.

**SG is honoured only in NSC memory.** SG is the halfword `0xE97F` written twice. That bit pattern could appear by accident inside ordinary Secure code or data, for example as a constant or across the boundary of two instructions. If SG were honoured in all Secure memory, every accidental copy would be an entry point. NSC regions contain only what the toolchain puts there, so the set of entry points is exactly the set of veneers.

**Veneers.** A Secure function that Non-secure code may call is written as an ordinary C function marked `__attribute__((cmse_nonsecure_entry))` and compiled with `-mcmse` (the C language extension is called CMSE, Cortex-M Security Extensions). The compiler emits the function body under the symbol `__acle_se_<name>`, and the linker creates a tiny **veneer** for it in a section called `.gnu.sgstubs`: `SG` followed by a `B.W` to the body. The linker also writes an import library, an object file that defines each entry name as its veneer address, and the Non-secure image is linked against it. The Non-secure side never learns where the bodies are. On the toy map each veneer is 8 bytes, so the 32-byte NSC region holds four.

**Returning.** The body ends with `BXNS LR`. `BXNS` branches to the address in a register and switches to the Non-secure state when bit 0 of that address is 0. Since SG cleared bit 0 of LR, the return goes back to the Non-secure caller. When Secure code calls the same function, SG acts as a no-operation, LR bit 0 stays 1, and `BXNS` returns in the Secure state.

![A sequence across three lanes: Non-secure code on the left, the NSC veneer in the middle, the Secure function on the right. Step 1: Non-secure code executes BL pin_verify, which lands on the veneer, LR holds the return address with bit 0 set. Step 2: the veneer's first instruction SG switches to the Secure state and clears LR bit 0. Step 3: B.W jumps to the body. Step 4: the body runs, clears registers that may hold secrets, and executes BXNS LR; bit 0 of LR is 0, so the core returns to the Non-secure caller. A dashed arrow from Non-secure code straight to the body is crossed out and labelled "SecureFault, INVEP". Below, a second sequence for a callback: the Secure function executes BLXNS to a Non-secure function; the hardware pushes the real return address on the Secure stack and puts FNC_RETURN in LR; the Non-secure function returns with BX LR; the core sees FNC_RETURN, pops the real return address from the Secure stack and continues in the Secure state.](figures/secure-call.svg)

*Figure 3. Top: a Non-secure call through a veneer and its return. Bottom: a Secure call to a Non-secure callback and its return through FNC_RETURN.*

**Calling the other way.** Secure code sometimes calls Non-secure code, for example a callback that the Non-secure side registered. It uses `BLXNS`, through a function pointer declared with `__attribute__((cmse_nonsecure_call))`. `BLXNS` does not put the real return address into LR, because the Non-secure function could read it or change it. The hardware pushes the return address and part of the program status onto the Secure stack and loads LR with a special value called FNC_RETURN, whose top byte is `0xFE`. When the Non-secure function returns with an ordinary `BX LR`, the core recognises FNC_RETURN, pops the real return address from the Secure stack and switches back to the Secure state. Non-secure code can only return to the point that called it.

**A model of the rules.** The attribution and the entry rule fit into a few lines of Python. The model encodes the toy map, the combining table and the gateway rule:

```python id="model-core"
def sau(addr):
    hits = [attr for base, size, attr in SAU if base <= addr < base + size]
    return hits[0] if len(hits) == 1 else S  # no region, or overlapping regions: Secure


def attribute(addr):
    return max(sau(addr), idau(addr))       # the more secure answer wins


def ns_branch(addr, first_insn):            # Non-secure code branches or calls to addr
    a = attribute(addr)
    if a == NS:
        return 'stays Non-secure'
    if a == NSC and first_insn == 'SG':
        return 'enters Secure state'
    return 'SecureFault INVEP'


def ns_load(addr):                          # Non-secure code reads a word at addr
    return 'allowed' if attribute(addr) == NS else 'SecureFault AUVIOL'
```

<details><summary>Full program</summary>

```python title="tzm_model.py"
"""tzm_model.py: Armv8-M address attribution (SAU and IDAU) and the rules for Non-secure code reaching
Secure memory, on the chapter's toy memory map. Pure Python, no randomness."""
NS, NSC, S = 0, 1, 2                        # ordered: a larger value is more secure
NAME = ['NS', 'NSC', 'S']
S_CODE, S_DATA, VENEERS, NS_IMAGE = 0x10000000, 0x10100000, 0x10200000, 0x00300000

SAU = [(0x00300000, 0x100000, NS),          # region 0: Non-secure image, data and stack
       (VENEERS, 32, NSC),                  # region 1: the veneers
       (0x30000000, 32, NS)]                # region 2: a mistake over Secure SRAM


def idau(addr):                             # the board's fixed map: bit 28 picks the Secure alias
    top = addr >> 28
    if top % 2 == 0:
        return NS
    return NSC if top == 1 else S           # Secure code memory may hold NSC regions


def sau(addr):
    hits = [attr for base, size, attr in SAU if base <= addr < base + size]
    return hits[0] if len(hits) == 1 else S  # no region, or overlapping regions: Secure


def attribute(addr):
    return max(sau(addr), idau(addr))       # the more secure answer wins


def ns_branch(addr, first_insn):            # Non-secure code branches or calls to addr
    a = attribute(addr)
    if a == NS:
        return 'stays Non-secure'
    if a == NSC and first_insn == 'SG':
        return 'enters Secure state'
    return 'SecureFault INVEP'


def ns_load(addr):                          # Non-secure code reads a word at addr
    return 'allowed' if attribute(addr) == NS else 'SecureFault AUVIOL'


CASES = [  # (what Non-secure code does, address, first instruction there or None for a load)
    ('call the veneer', VENEERS + 0x10, 'SG'),
    ('jump to the body', S_CODE + 0x270, 'PUSH'),
    ('jump past the SG', VENEERS + 0x14, 'B.W'),
    ('SG outside NSC', S_CODE + 0x300, 'SG'),
    ('read Secure data', S_DATA, None),
    ('read the NSC region', VENEERS + 0x10, None),
    ('read under the mistake', 0x30000000, None),
    ('read Non-secure data', NS_IMAGE + 0x80, None),
]

if __name__ == '__main__':
    print('case  action                  attr  outcome')
    for n, (what, addr, insn) in enumerate(CASES, 1):
        out = ns_load(addr) if insn is None else ns_branch(addr, insn)
        print(f'{n:<5} {what:<23} {NAME[attribute(addr)]:<5} {out}')
```

</details>

Running it on eight things the Non-secure program might try gives:

```text output-of="tzm_model"
case  action                  attr  outcome
1     call the veneer         NSC   enters Secure state
2     jump to the body        S     SecureFault INVEP
3     jump past the SG        NSC   SecureFault INVEP
4     SG outside NSC          S     SecureFault INVEP
5     read Secure data        S     SecureFault AUVIOL
6     read the NSC region     NSC   SecureFault AUVIOL
7     read under the mistake  S     SecureFault AUVIOL
8     read Non-secure data    NS    allowed
```

Case 3 lands in NSC memory but on the `B.W` after the SG, so it faults: being NSC is necessary and not sufficient. Case 4 lands on a real SG outside NSC memory, the accidental entry point the NSC rule exists to stop. Case 6 shows that NSC memory is still Secure for data: Non-secure code may execute its SG and nothing else. AUVIOL (attribution unit violation) is the SFSR flag for a Non-secure data access to Secure memory, and the architecture records the faulting address in the Secure Fault Address Register, SFAR.

The same eight cases also ran on QEMU's model of Arm's MPS2 AN505 board, a Cortex-M33 with the Security Extension and a bit-28 IDAU. A Secure image configures the SAU and the RAM's MPC as above and starts a Non-secure image with `BLXNS`, which performs one case per reset. The Secure image prints the SFSR flags from its SecureFault handler, or the result when the Non-secure code returns. Cases 9 and 10 belong to the [PIN example](#pin).

```text id="qemu-cases"
case 1: back in Secure state, result 1, stored PIN 2468
case 2: SecureFault INVEP
case 3: SecureFault INVEP
case 4: SecureFault INVEP
case 5: SecureFault AUVIOL
case 6: SecureFault AUVIOL
case 7: SecureFault AUVIOL
case 8: back in Secure state, result 7, stored PIN 2468
```

The emulated core agrees with the model on all eight. In case 1 the Non-secure code called `pin_verify(2468)` through its veneer, got 1, and returned to the Secure image through FNC_RETURN; in case 8 it read its own word, 7.

<Quiz id="q3" />

## What is cleared on the way out {#clearing}

Both worlds share one register file. When a Secure function returns to a Non-secure caller, every register still holds what the Secure code left in it, perhaps part of a key. The compiler and the hardware each clear part of it.

**Leaving an entry function.** The [Arm procedure call standard](/cortex-m-exceptions-and-mpu#stacking) says that `r0` to `r3` and `r12` are caller-saved and `r4` to `r11` callee-saved. A function restores the callee-saved registers before it returns anyway, so they hold the caller's values again. The others may hold Secure data, so for an entry function the compiler emits extra code before `BXNS`: it overwrites every caller-saved register that does not carry the return value, clears the condition flags in the program status register, and also clears the floating-point registers when the Secure code may have used them. The return value travels in `r0`.

**Calling a Non-secure function.** Before `BLXNS`, the compiler saves the Secure callee-saved registers on the Secure stack and clears every register that does not carry an argument, because the Non-secure function could read `r4` to `r11` as easily as the others. Before the call it also clears bit 0 of the target address, which marks the target as Non-secure for `BLXNS` (the intrinsic `cmse_nsfptr_create` does this for a stored function pointer).

![Two register files side by side. Left, "leaving an entry function with BXNS": r0 holds the return value and is kept; r1, r2, r3 and r12 are overwritten with a non-secret value; r4 to r11 are restored from the stack to the caller's values; the flags in APSR are cleared; floating-point registers are cleared if the Secure code used them. Right, "calling Non-secure code with BLXNS": r0 to r3 hold arguments and are kept; r4 to r11 are saved on the Secure stack and then cleared; r12 is cleared; LR holds FNC_RETURN and the real return address is on the Secure stack. A footer says the compiler clears the registers and the hardware handles LR and the Secure stack.](figures/register-clearing.svg)

*Figure 4. What each world can see in the registers after a crossing. The compiler clears the general registers; the hardware hides the return address.*

> [!REALRUN] On a real machine
> The Arm GNU toolchain with `-mcpu=cortex-m33 -mcmse` produced these veneers and this entry function for the PIN example's `pin_tries_checked`. Each veneer is `sg` followed by `b.w`. Before `bxns lr`, the function restores `r4` and LR from the stack, copies LR (a Non-secure return address, so no secret) into `r1`, `r2`, `r3` and `ip` (`r12`), and clears the flags with `msr`. `r0` keeps the return value.
>
> ```text id="objdump"
> 10200000 <pin_tries>:
> 10200000:	e97f e97f 	sg
> 10200004:	f600 b952 	b.w	100002ac <__acle_se_pin_tries>
>
> 10200008 <pin_tries_checked>:
> 10200008:	e97f e97f 	sg
> 1020000c:	f600 b95c 	b.w	100002c8 <__acle_se_pin_tries_checked>
>
> 10200010 <pin_verify>:
> 10200010:	e97f e97f 	sg
> 10200014:	f600 b92c 	b.w	10000270 <__acle_se_pin_verify>
>
> 100002c8 <__acle_se_pin_tries_checked>:
> 100002de:	e8bd 4010 	ldmia.w	sp!, {r4, lr}
> 100002e2:	4671      	mov	r1, lr
> 100002e4:	4672      	mov	r2, lr
> 100002e6:	4673      	mov	r3, lr
> 100002e8:	46f4      	mov	ip, lr
> 100002ea:	f38e 8c00 	msr	CPSR_fs, lr
> 100002ee:	4774      	bxns	lr
> ```

## Banked registers, exceptions and interrupt priority {#banked}

Some registers must exist twice, so that each world can run its own kernel without seeing or disturbing the other's. These are **banked**: the core holds a Secure and a Non-secure copy, and code in each state sees its own.

- **Stack pointers.** There are four: `MSP_S`, `PSP_S`, `MSP_NS` and `PSP_NS`, together with banked stack limit registers (`MSPLIM`, `PSPLIM`) that fault on stack overflow.
- **Interrupt masks and control.** `PRIMASK`, `FAULTMASK` and `BASEPRI` are banked, so the Non-secure kernel can mask its own interrupts without masking Secure ones. `CONTROL` is partly banked: each state has its own privilege and stack-select bits.
- **System control.** Each state has its own vector table base `VTOR`, its own MPU (an MPU_S and an MPU_NS), its own SysTick timer where both are implemented, and its own copies of several fault and handler control registers. Secure code reaches the Non-secure copies through a Non-secure alias of the system control space; Non-secure code cannot see the Secure copies at all, and the SAU registers read as zero to it.

**Interrupts.** Each external interrupt is assigned to one world by the Interrupt Target Non-secure registers in the NVIC (`NVIC_ITNS`), which only Secure code may write. An interrupt assigned to the Non-secure world uses the Non-secure vector table, even when it arrives while Secure code is running. In that case the hardware protects the interrupted Secure code: besides the usual [eight-word frame](/cortex-m-exceptions-and-mpu#stacking) of `r0` to `r3`, `r12`, LR, the return address and the status register, it pushes `r4` to `r11` and an integrity signature onto the Secure stack, then clears the registers before the Non-secure handler starts. The `EXC_RETURN` value in LR records which stack holds the frame, and a Non-secure handler cannot forge an exception return into Secure code, because the hardware checks the signature when it unstacks.

**Priority boosting with PRIS.** [Priorities](/cortex-m-exceptions-and-mpu#nvic) are 8-bit values, and a lower value means a higher priority. A high-priority Non-secure interrupt could otherwise delay a Secure deadline. The `PRIS` bit, bit 14 of the Application Interrupt and Reset Control Register `AIRCR`, changes how Non-secure priorities count: with PRIS set, a Non-secure priority $p$ acts as

$$
p' = 128 + \left\lfloor p / 2 \right\rfloor ,
$$

which maps all Non-secure priorities into the lower half of the range, 128 to 255. Take a Non-secure UART interrupt with priority 64. With PRIS set it acts as $128 + 32 = 160$. A Secure timer interrupt at priority 144 preempts it, since $144 < 160$, but a Secure interrupt at priority 192 does not. PRIS therefore guarantees only that every Secure exception with a priority value below 128 beats every Non-secure one. With PRIS set, a set `PRIMASK_NS` also raises the execution priority only to 128 instead of 0, so the Non-secure kernel can no longer mask those top-half Secure interrupts. Bit 13 of `AIRCR`, `BFHFNMINS`, decides whether BusFault, HardFault and NMI go to the Non-secure world; it stays 0 on most systems, which keeps them Secure.

> [!DEEPER] Going deeper
> **Stack sealing.** A subtle attack on early TrustZone-M software forged a return into Secure code. If a Secure thread stack is empty and Non-secure code triggers a function return or exception return that makes the core unstack from it, the core may read whatever lies just above the stack as if it were a saved frame. Arm's recommendation is to *seal* each Secure stack: reserve 8 bytes at its top and write a special value there that is neither a valid return address nor a valid integrity signature, so that such an unstacking faults. CMSIS provides `__TZ_set_STACKSEAL_S` for this, and the linker script reserves the space.
>
> **The TT instruction.** `TT`, `TTT`, `TTA` and `TTAT` ask the hardware what it would decide for an address: the SAU and IDAU region numbers, whether the address is Secure, and the read and write permissions of the current or the other world's MPU, for privileged or unprivileged access. Secure code uses them to check pointers it receives; the next section uses them through a library call.

<Quiz id="q4" />

## A worked example: a PIN service and a confused deputy {#pin}

Hardware checks only the crossing; after SG, the Secure function runs with full Secure rights on the caller's arguments. Luo and colleagues studied this boundary on a Microchip SAM L11, a Cortex-M23 with TrustZone-M ("On Security of TrustZone-M-Based IoT Systems", IEEE Internet of Things Journal, 2022). Their threat model: the attacker controls all Non-secure software, has a copy of the Secure binary and can disassemble it, and can call every entry function with any arguments, but cannot rewrite Secure flash. The weak points they describe are the entry functions' bodies, which are ordinary developer code: data arguments that are never range-checked, and pointer arguments that are never checked to point into Non-secure memory. Classic memory-safety bugs in Secure code, such as stack and heap overflows and format-string bugs, are just as exploitable behind a gateway as anywhere else.

Here is the Secure service of the toy system. It stores a PIN and a try counter in Secure data and exports one entry function to check a guess:

```c id="pin-verify"
volatile uint32_t stored_pin = 2468;
volatile uint32_t tries_left = 3;

int __attribute__((cmse_nonsecure_entry))
pin_verify(uint32_t guess)
{
    if (tries_left == 0)
        return -1;  /* locked */
    if (guess == stored_pin) {
        tries_left = 3;
        return 1;   /* correct */
    }
    tries_left--;
    return 0;   /* wrong */
}
```

With three tries and four decimal digits, guessing succeeds with probability $3/10000$ before the service locks. Now the developer adds a convenience function that reports how many tries are left by writing the count through a pointer:

```c id="pin-tries"
int __attribute__((cmse_nonsecure_entry))
pin_tries(uint32_t *out)
{
    /* BUG: out is never checked */
    *out = tries_left;
    return 0;
}

int __attribute__((cmse_nonsecure_entry))
pin_tries_checked(uint32_t *out)
{
    if (cmse_check_address_range(out, sizeof *out,
            CMSE_NONSECURE | CMSE_MPU_READWRITE) == NULL)
        return -1;  /* not NS and writable */
    *out = tries_left;
    return 0;
}
```

`pin_tries` is a **confused deputy**: a privileged component tricked into using its rights on the caller's behalf. The Non-secure caller cannot write to `stored_pin` itself, since that would be case 5's SecureFault. It can, however, pass the address of `stored_pin` as `out`. The write `*out = tries_left` then happens in the Secure state, the hardware sees a Secure access to Secure memory and allows it, and the stored PIN becomes 3. The caller then guesses 3. Figure 5 traces this.

![Two panels. Left, the bug: Non-secure code calls pin_tries with out equal to the address of stored_pin, which it read from the Secure binary. The call enters through the veneer. In the Secure state the function writes tries_left, 3, through out. The write is a Secure access to Secure memory, so the hardware allows it, and stored_pin changes from 2468 to 3. Non-secure code then calls pin_verify with 3 and gets 1. Right, the fix: pin_tries_checked first calls cmse_check_address_range on out, which uses the TT instruction to ask whether the 4 bytes at out are Non-secure and writable by the Non-secure caller. The answer is no, the function returns -1 and stored_pin stays 2468.](figures/confused-deputy.svg)

*Figure 5. The confused deputy. The hardware checks who is executing, the Secure function, and has no way to know whose pointer it is writing through.*

Cases 9 and 10 of the emulated system run exactly this. In case 9 the Non-secure image calls `pin_tries(&stored_pin)` and then `pin_verify(3)`; in case 10 it calls `pin_tries_checked(&stored_pin)`:

```text id="qemu-pin"
case 9: back in Secure state, result 1, stored PIN 3
case 10: back in Secure state, result -1, stored PIN 2468
```

**The fix and its rules.** `cmse_check_address_range(p, size, flags)` returns `p` if every byte from `p` to `p + size - 1` satisfies the flags, and `NULL` otherwise. It is built on the TT instructions: it checks that the range does not cross a region boundary of the SAU, IDAU or MPU (so one answer covers all of it), that it is Non-secure (`CMSE_NONSECURE`), and that the Non-secure world's MPU allows the access (`CMSE_MPU_READWRITE` for a write). A complete Secure API applies a few more rules:

1. **Check every pointer, length and index** that comes from the Non-secure side, including pointers inside structures.
2. **Check with the caller's privilege.** If the Non-secure caller was unprivileged (its `CONTROL` register says so), add `CMSE_MPU_UNPRIV`, or an unprivileged task could make the Secure side write into the Non-secure kernel's memory.
3. **Copy, then check, then use.** Non-secure memory can change while the Secure function runs, through a Non-secure interrupt handler or a DMA transfer. Copy inputs into Secure memory once and validate the copy, so a checked value cannot be swapped before its second read (a time-of-check to time-of-use bug).
4. **Return as little as possible**, since the return value and anything written to Non-secure memory cross back.

TrustZone-M gives the tools (TT, CMSE, banked state); applying these rules is the Secure developer's job. Every entry point is listed in one import library, which at least makes the review complete.

<Quiz id="q5" />

## TF-M and PSA: the software in the Secure world {#tfm}

Writing Secure firmware from scratch for every chip would repeat the PIN example's mistakes many times. Arm and its partners therefore publish a reference implementation, **Trusted Firmware-M (TF-M)**, built on the **Platform Security Architecture (PSA)** specifications.

- **The firmware framework.** PSA's Firmware Framework for M-profile (FF-M) defines the Secure side as a **Secure Partition Manager (SPM)** plus several **Secure partitions**, each a service with its own code and data. TF-M provides partitions for cryptography (the PSA Crypto API), Internal Trusted Storage, Protected Storage, Initial Attestation (a signed token that describes the device's firmware) and firmware update.
- **One narrow door.** Non-secure code does not call partition functions directly. It calls the PSA client API, `psa_connect`, `psa_call` and `psa_close`, which cross into the Secure world through a handful of veneers. The SPM checks each request and routes it to the right partition. It checks every client buffer against the caller's access rights once, in this layer; each service still validates the values it receives.
- **Isolation levels.** FF-M defines three isolation levels. At level 1 the Secure world is protected from the Non-secure world, but all Secure partitions trust each other. At level 2 the SPM and the platform's root-of-trust services are additionally protected from the application partitions, using the Secure MPU and unprivileged execution. At level 3 each partition is also protected from every other partition. Each higher level costs more MPU reconfiguration on every partition switch.
- **Secure boot.** TF-M uses MCUboot as its bootloader, which verifies the signatures of the Secure and Non-secure images before running them and supports rollback protection.

Arm's PSA certification scheme is separate from the software. Level 1 is a questionnaire and a documentation review, level 2 adds a laboratory evaluation against software attacks, and level 3 adds physical attacks, including side channels and fault injection. Running TF-M earns no level by itself; each level evaluates a specific product.

A recurring criticism is the size of the Secure world's [trusted computing base](/threat-models-and-the-tcb): one Secure world holds all trusted services, so at isolation level 1 a bug in any partition exposes all of them. uTango (Oliveira, Gomes and Pinto, IEEE Access, 2022) instead keeps a small kernel in the Secure world and runs several mutually distrusting Non-secure worlds, reprogramming the SAU at each switch; the [microcontroller TEEs chapter](/microcontroller-tees) compares such designs.

## What TrustZone-M does not protect {#limits}

TrustZone-M decides, for each access by the core, whether the access is allowed. Several threats fall outside that question.

- **Side channels.** Both worlds share the core's pipeline, any caches, the bus and the interrupt logic. Rodrigues, Oliveira and Pinto showed in "BUSted!!!" (IEEE Symposium on Security and Privacy, 2024) that contention on a shared bus leaks timing even when the SAU and MPCs are configured correctly; see [bus contention channels](/bus-contention-and-dma-timing-channels). Rodrigues, Bognar, Pinto and Van Bulck's M-Step (USENIX Security, 2026) uses the Non-secure world's own timer interrupts to single-step Secure code one instruction at a time; see [single-stepping](/single-stepping-enclaves-and-mcus). Secure code that handles keys still has to be [constant-time](/constant-time-programming).
- **Fault injection.** The attribution is only as good as the boot code that configures it. Sass, Mitev and Sadeghi (USENIX Security, 2023) used several coordinated voltage glitches to skip the stores that enable the SAU and to defeat the duplicate-register checks that vendors added against single glitches, and then read Secure memory from Non-secure code on commercial Cortex-M33 parts. The [secure boot fault chapter](/faults-against-secure-boot) covers the attack and hardened boot code.
- **Other bus initiators.** The SAU checks only the core's accesses. A DMA controller [issues its own transactions](/soc-anatomy-for-security#dma) with its own security attribute, so a Non-secure DMA channel must be stopped at the target, by an MPC or PPC that blocks Non-secure transactions to Secure memory. If the chip lacks such filters for some memory, TrustZone-M does not protect it against DMA; see [DMA attacks](/dma-attacks-and-iommus).
- **Debug.** The debug port can read Secure memory unless the Secure debug authentication signals are disabled in production devices; see [debug ports as attack surface](/debug-ports-as-attack-surface).

**TrustZone-M and a PMP-based TEE.** Interviewers often ask how this compares with RISC-V, where a microcontroller TEE is built from [PMP](/riscv-pmp) and [a machine-mode monitor](/riscv-security-extensions-map#exercise). The table puts the two side by side.

| Question | TrustZone-M | PMP and an M-mode monitor |
|---|---|---|
| What separates the worlds | Address attribution (SAU, IDAU), checked on every access | PMP entries, rewritten by the monitor at each switch |
| How a call enters | `SG` at an NSC address, checked by hardware | `ecall` traps to the monitor, which dispatches in software |
| Number of worlds | Two (more only by reprogramming the SAU, as uTango does) | As many as the monitor and PMP entries allow |
| Register clearing | Compiler-generated, plus hardware for `BLXNS` and exceptions | Done by the monitor in software |
| Interrupts across worlds | Banked masks, `NVIC_ITNS`, PRIS, hardware stacking | Delegated or handled by the monitor |
| Other bus initiators | MPCs and PPCs that see the security attribute | [IOPMP](/riscv-security-extensions-map#isolation) or a similar filter, if present |
| Cost of a crossing | A function call plus clearing | A trap, a PMP rewrite and a return |

Both depend on correct Secure software and boot-time configuration, and neither stops side channels.

<Quiz id="q6" />

<Quiz id="q7" />

## Exercise: a second Non-secure region {#exercise}

The toy system gets a second Non-secure buffer of 64 KiB starting at `0x00280000`, an address the IDAU already calls NS. Write the values the Secure firmware stores in `SAU_RBAR` and `SAU_RLAR` for SAU region 3, and say what attribute `0x00290000` gets.

> [!SOLUTION] Show solution
>
> 1. `SAU_RBAR` holds the base, which is already a multiple of 32, so it is `0x00280000`.
> 2. The size is 64 KiB, 65536 bytes. The last 32-byte block starts 32 bytes before the end:
>
>    $$
>    \begin{aligned}
>    \text{end} &= \texttt{0x00280000} + 65536\\
>    &= \texttt{0x00290000},\\
>    \text{last} &= \texttt{0x00290000} - 32\\
>    &= \texttt{0x0028FFE0}.
>    \end{aligned}
>    $$
>
> 3. `SAU_RLAR` is the last block's address with NSC (bit 1) clear and ENABLE (bit 0) set: `0x0028FFE0 | 1 = 0x0028FFE1`. The hardware treats the limit as `0x0028FFFF`, the last byte of the block.
> 4. `0x00290000` is the first byte after the region. No SAU region covers it, so the SAU says S, and the final attribute is S although the IDAU says NS. Non-secure code that touches it gets a SecureFault with AUVIOL. The firmware has to describe every Non-secure range it wants to share; anything it forgets stays Secure.

[The next chapter](/timing-as-a-signal-and-cycle-counters) starts Part II with time as a signal: how variable-latency instructions and cycle counters let one program learn about another, which is where several of the limits above begin.

## Sources {#sources}

- Arm, *Armv8-M Architecture Reference Manual* (the Security Extension, the SAU and IDAU, SG, BXNS, BLXNS, the TT instructions, AIRCR and the banked registers).
- Arm, CMSIS-Core, "Using TrustZone for Armv8-M", and the TrustZone for Cortex-M technical overview.
- Arm, *Armv8-M Security Extensions: Requirements on Development Tools* (CMSE: entry functions, Non-secure calls, register clearing, `cmse_check_address_range`).
- Trusted Firmware-M documentation, the PSA Firmware Framework for M (FF-M) specification and the PSA certification scheme.
- L. Luo, Y. Zhang, C. White, B. Keating, B. Pearson, X. Shao, Z. Ling, H. Yu, C. Zou and X. Fu, "On Security of TrustZone-M-Based IoT Systems", IEEE Internet of Things Journal, 2022.
- X. M. Sass, R. Mitev and A.-R. Sadeghi, "Oops..! I Glitched It Again! How to Multi-Glitch the Glitching-Protections on ARM TrustZone-M", USENIX Security Symposium, 2023.
- C. Rodrigues, D. Oliveira and S. Pinto, "BUSted!!! Microarchitectural Side-Channel Attacks on the MCU Bus Interconnect", IEEE Symposium on Security and Privacy, 2024.
- C. Rodrigues, M. Bognar, S. Pinto and J. Van Bulck, "M-Step: A Single-Stepping Framework for Side-Channel Analysis on TrustZone-M", USENIX Security Symposium, 2026.
- D. Oliveira, T. Gomes and S. Pinto, "uTango: An Open-Source TEE for IoT Devices", IEEE Access, 2022.
