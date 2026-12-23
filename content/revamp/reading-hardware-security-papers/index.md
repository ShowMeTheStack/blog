---
title: "Reading Hardware Security Papers: Three Passes and a Claim Card"
slug: "reading-hardware-security-papers"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to read a hardware security paper in three passes of increasing depth, and how to record what it shows on a claim card: the claim, the attacker, the evidence, the baseline and what is left unshown. Worked on published papers, with a reading budget and a method for surveying a new area."
tags: [hardware-security, research-skills, reading-papers, three-pass-method, claim-card, literature-survey]
series: "hardware-security"
series_order: 153
teaches: [hws-three-pass-reading, hws-claim-card]
mentions: [hws-benchmarking-crimes, hws-threat-model-parts]
prerequisites: [responsible-disclosure-and-ethics]
merged_from: []
---

A hardware security paper packs a threat model, a mechanism, an evaluation and a set of numbers into a few pages, and most of its numbers hold only for the platform they were measured on. Reading it from the first line to the last is slow, and often leaves you with a headline you cannot use: an overhead without its baseline, or a success rate without its attacker.

The way of reading is the three-pass method that S. Keshav published in 2007 as "How to Read a Paper" in ACM SIGCOMM Computer Communication Review. Keshav observed that researchers spend hundreds of hours a year reading papers, yet the skill is rarely taught. The record is a claim card: a few lines per paper stating what is claimed, against which attacker, on what evidence, compared with what, and what the evidence does not show. The chapter applies both to published hardware papers.

**Prerequisites:** [Responsible disclosure and research ethics](/responsible-disclosure-and-ethics), and [the six parts of a threat model](/threat-models-and-the-tcb#parts), which the claim card reuses.

## The first pass: a bird's-eye view {#first-pass}

Keshav's key idea is to read a paper in up to three passes instead of starting at the beginning and ploughing through to the end. Each pass has its own goal and builds on the one before, and after each one you decide whether the next is worth its time. Figure 1 shows the three passes, the time each takes and what each leaves you with.

![Three boxes stacked vertically and joined by downward arrows. Pass 1, 5 to 10 minutes: title, abstract, introduction, headings, conclusions and references; you end with the five Cs and decide whether to stop. Pass 2, up to 1 hour: figures, graphs and whole tables, marking unread references; you end with a summary backed by evidence. Pass 3, 4 to 5 hours for a beginner and about 1 hour for an experienced reader: re-create the work virtually; you end with the hidden assumptions and weak points. Each arrow is labelled "go on only if the paper matters".](figures/three-passes.svg)

*Figure 1. Keshav's three passes. Each pass costs more than the one before and answers deeper questions; most papers stop after the first.*

The first pass is a quick scan of five to ten minutes. It has four steps.

1. Read the title, the abstract and the introduction carefully.
2. Read the section and subsection headings, and ignore everything else.
3. Read the conclusions.
4. Glance over the references and tick off the ones you have already read.

At the end you should be able to answer what Keshav calls the five Cs.

> [!DEFINITION] The five Cs
> **Category**: what type of paper this is, for example a measurement, an analysis of an existing system, or the description of a research prototype. **Context**: which other papers it relates to, and which theory it uses to analyse the problem. **Correctness**: whether its assumptions appear to be valid. **Contributions**: what its main contributions are. **Clarity**: whether it is well written.

In a hardware security paper, also find the threat model and the evaluation platform in the first pass, since they decide what kind of claim the paper can make. The platform is usually named in the first paragraph of the evaluation: a synthesis tool, a simulator, an emulator, an FPGA board or real chips. In this field the category is usually one of five types: a new attack, a new defence, a cost or measurement study, a survey, or a tool.

As an example, take a first pass over "Area Comparison of CHERIoT and PMP in Ibex" by Riedel, van der Maas, Thomson, Kurth and Vogel of lowRISC, posted on arXiv in 2025. The chapter returns to it later.

- **Category:** a cost study. It synthesises three versions of the Ibex core and reports their area. It states no attacker, so it makes no security claim of its own.
- **Context:** RISC-V physical memory protection (PMP) with its Smepmp extension, and Microsoft's CHERIoT capability extension, both built into Ibex, the small open-source core inside OpenTitan.
- **Correctness:** the abstract already shows two assumptions to check later. The area is measured in FreePDK45, an open 45 nm library, and the figure for a whole chip depends on an estimate of how much of that chip is memory.
- **Contributions:** an area breakdown of each core, and an estimate of what each extension costs a complete security chip.
- **Clarity:** short and clearly organised, and the abstract gives its numbers with units.

After the first pass you may stop. The paper may not interest you, you may lack the background to follow it, or its assumptions may look invalid. Keshav notes that a first pass is enough for papers outside your research area that may someday prove relevant. He also points out what this means for writers: most reviewers and readers make only one pass over a paper, so its headings must be coherent and its abstract must carry the whole message, a point the [chapter on writing research](/writing-and-presenting-security-research#skeleton) takes up.

<Quiz id="q1" />

## The second pass: the content without the details {#second-pass}

The second pass takes up to an hour. Read the paper with greater care but ignore details such as proofs, and jot down the key points or comments in the margins as you go. Keshav singles out two things to do.

- Look carefully at the figures, diagrams and other illustrations, and pay special attention to graphs. Are the axes properly labelled? Are results shown with error bars, so that the conclusions are statistically significant? Mistakes of this kind separate rushed work from careful work.
- Mark relevant references you have not read. They are the background you will need for further reading.

At the end of the second pass you should be able to summarise the main thrust of the paper, with its supporting evidence, to someone else. That depth suits a paper you are interested in that does not lie in your speciality.

Hardware papers add a few things to look for. A cost table has a baseline row, and you should find it before reading any percentage. An evaluation names a platform, a tool and a configuration, and the same quantity measured in synthesis, in simulation, on an FPGA or on a chip means different things. A campaign of injected faults or attack attempts has a number of trials, and a rate means little without it. Most important, read the whole table that a headline number comes from. The headline is the row the authors chose for the abstract; costs and exceptions often sit in the other rows.

Sometimes a paper is still unclear after the second pass: the subject or a technique may be new to you, the paper may be badly written, or it may simply be late at night. Keshav lists three choices: set the paper aside, return to it after reading background material, or persevere with the third pass.

## The third pass: re-create the work {#third-pass}

The third pass is for full understanding, and a reviewer needs it. Its key is to re-implement the paper virtually: make the same assumptions as the authors and re-create the work yourself. Comparing your re-creation with the paper shows both its innovations and its hidden failings and assumptions. Identify and challenge every assumption in every statement, think about how you would present each idea yourself, and jot down ideas for future work as they occur to you.

Keshav estimates four or five hours for a beginner and about an hour for an experienced reader. At the end you should be able to reconstruct the entire structure of the paper from memory and name its strong and weak points, in particular implicit assumptions, missing citations to relevant work, and potential problems with the experimental or analytical techniques.

In hardware security, re-creating the work takes concrete forms.

- Recompute every derived number from the raw numbers in the tables: differences, ratios, percentages and averages. The [worked card](#worked-card) below finds a ratio this way that disagrees with the text.
- Rebuild the threat model in its six parts and check that every experiment stays inside it.
- Sketch the mechanism as a block diagram or a few lines of pseudocode, and ask what happens on cases the authors did not test: a second fault, another core, an attacker with a DMA engine.
- Where the authors publish their code or RTL, run it. Many venues now encourage this through [artefact evaluation](/writing-and-presenting-security-research#artifacts).

<Quiz id="q2" />

## The claim card {#claim-card}

Security papers need a sharper record than Keshav's questions, because a security result is a statement about an attacker and its numbers depend on the platform that produced them. A claim card is that record: a few lines per paper, written after the second pass and corrected after the third. Its fields extend Keshav's method for this course; his paper has no such record.

> [!DEFINITION] Claim card
> **Category**: Keshav's first C, with the venue. **Claim**: one sentence with its number. **Attacker**: what the authors assume the adversary can and cannot do, in the terms of a [threat model](/threat-models-and-the-tcb#parts); a cost study may have none. **Evidence**: the platform and method behind the number (proof, synthesis, RTL simulation, emulation, FPGA, real chips) and its size (trials, boards, benchmarks). **Baseline and unit**: what the number is compared with, and in what unit. **Not shown**: what the evidence cannot support.

Beginners tend to leave the last field empty, though it is the one that protects you later. You fill it by comparing the evidence with the claim. When the claim says "fault-resilient" and the evidence is a simulation of random bit flips, the gap between the two goes in that field.

### What each kind of evidence can carry {#evidence}

Hardware security papers rely on a handful of evidence platforms, the [levels of evidence](/hardware-threat-modelling-in-practice#levels) seen from the reader's side, and each supports some claims and not others. Figure 2 lists them with what each supports and what it leaves open.

![Six rows, one per kind of evidence, each with a plus line and a minus line. Argument or proof: supports the property within its model; leaves open flaws outside the model. Synthesis: area and timing in one library; no security property. RTL simulation: the design's response to modelled faults or inputs; physical glitches and other cores. Emulator such as QEMU: functional behaviour and fault counts as lower bounds; cycle timing, power and real faults. FPGA prototype: cycle counts of a soft core; ASIC area and power. Real chips or boards: that the attack works on those parts; other parts and setups.](figures/evidence-ladder.svg)

*Figure 2. Six kinds of evidence and the claims each can carry. A plus marks what the evidence supports and a minus what it leaves open.*

Table 1 applies this to seven published papers. Each row is one headline result and the evidence behind it.

| Paper | Evidence | Headline and where it stops |
|---|---|---|
| Riedel et al., arXiv 2025 | Synthesis in FreePDK45 of the core and its instruction-cache logic, without memories | Ibex grows from 57.3 kGE to 81.4 kGE with PMP and to 90.3 kGE with CHERIoT. Area only; no attacker, so no security claim. |
| Manoni et al., ISCAS 2026 | Synthesis in 22 nm FDX; run time from QEMU with a cycle model calibrated against RTL simulation | The RISC-V control-flow integrity extensions cost 1.0% area and up to 15.6% performance on CVA6, an application-class core. Cost only. |
| Larmann et al., DATE 2026 | RTL fault campaign, 100,000 random trials per scenario; cycles on an FPGA | Attack success falls from 3.30% to 0.00%. Random faults under the authors' fault model. |
| Schreyer, arXiv 2026 | Fault functions added to a QEMU-based CHERI-RISC-V emulator | Four attacks succeed with one or two faults, stated as lower bounds under emulation. No physical fault. |
| Louka et al., uASC 2026 | One Milk-V Pioneer board | Memory aliasing breaks the PMP isolation of Keystone enclaves on a board with removable memory modules. |
| Rodrigues et al., S&P 2024 | Channel shown on 11 microcontrollers; full attack on two TrustZone-M boards | A secret PIN recovered with a 100% success rate on those two boards. |
| Saß et al., USENIX Security 2023 | Four commercial TrustZone-M microcontrollers | Four consecutive voltage glitches injected within an average of one day; on the two NXP parts they defeat every fault-injection protection. |

*Table 1. Seven headline results and the evidence behind each.*

Read the table as a set of boundaries. A synthesis report says nothing about whether a design resists anything, so Riedel's paper is a cost study, however strongly its conclusion speaks of security. Manoni's cycle counts come from an emulator with a calibrated timing model, which is still a model of the core. Larmann's 0.00% is a statement about random faults drawn from the authors' fault model and says nothing about a fault an attacker places with care. Schreyer's fault counts are lower bounds on effort: the emulator produces exactly the effect it is told to, at exactly the right instruction, while a real attack must produce the same effects with imprecise glitches, usually over many attempts, and may not manage it at all. The last three rows come from real hardware and are the strongest evidence that an attack works, but they hold for the boards and chips tested; whether another part is affected must be checked on that part. Two rows are also preprints that have not been peer reviewed, Riedel's paper and Schreyer's master's thesis, and the Category field records that.

<Quiz id="q3" />

## Auditing an abstract against the body {#abstract-audit}

An abstract is a summary written by the authors to make the case for their paper, and it compresses. Auditing it means finding each of its numbers in the body, recomputing it, and writing down its baseline and unit. This is second-pass work. Riedel's paper is a good place to practise, because its abstract states six numbers: the extensions increase the core by 24 thousand gate equivalents (kGE) for PMP and 33 kGE for CHERIoT, which is 42% and 57% of Ibex's area, and the overhead on the whole OpenTitan Earl Grey chip is 0.6% for PMP and 1% for CHERIoT. A gate equivalent is the area of one two-input NAND gate in the library used, as [the synthesis chapter](/synthesis-cost-and-fpga-flows#gate-equivalents) explains.

**Problem.** Trace each number in the abstract to the body and recompute it. Which numbers check, and what explains the ones that differ?

> [!SOLUTION] Show solution
> 1. The area breakdown table gives the baseline Ibex at 57.3 kGE, the PMP core at 81.4 kGE and the CHERIoT core at 90.3 kGE. The increases are $81.4 - 57.3 = 24.1$ kGE and $90.3 - 57.3 = 33.0$ kGE, which match 24 and 33.
> 2. Relative to the baseline, $24.1/57.3 = 42.1\%$, which the table also prints. For CHERIoT, $33.0/57.3 = 57.6\%$, while the table prints 57.5%, a later section says 58% and the abstract 57%. The [section on rounding](#rounding) shows that all three agree with the table.
> 3. The body says the CHERIoT core is 11% larger than the PMP core: $90.3/81.4 = 1.109$, which checks.
> 4. With the baseline core in place, Earl Grey has 2061 kGE of logic. The extensions add $24.1/2061 = 1.17\%$ and $33.0/2061 = 1.60\%$ to it, which the paper gives as 1.2% and 1.6%.
> 5. The memories (SRAM, ROM, flash and fuses) are excluded from the logic area, and the authors estimate that they take about as much area again. Halving gives $0.58\%$ and $0.80\%$ of the chip, which the body gives as 0.6% and 0.8%.
> 6. The abstract says 1% for CHERIoT where the core figure is 0.8%. The body explains the difference a few lines later: CHERIoT adds tag bits to memory, so the main and retention SRAMs widen from 32 to 33 bits, which costs about 0.2% more of the chip. The abstract's number is the total, $0.8 + 0.2 = 1.0\%$. PMP has no such term and stays at 0.6%.

Every number checks, and the audit has also produced the card's context. The unit is kGE in FreePDK45; the scope is the core with its instruction-cache logic and no memories; and the chip is Earl Grey, with memories assumed to equal the logic. Neither the 42% nor the 1% carries over to an FPGA, which counts lookup tables and flip-flops instead, or to a chip with a different mix of logic and memory. The abstract's last sentence, that "the area trade-off is justified", is the authors' judgement built on those areas, and the card records it as an opinion. The [synthesis chapter](/synthesis-cost-and-fpga-flows#system-overhead) works through the step from core to chip in more detail.

<Quiz id="q4" />

## A filled claim card: the PMP Snapshot Engine {#worked-card}

In 2026, Larmann, Aljuffri, Marotzke, Garza, Hamdioui and Taouil (TU Delft, KACST and NXP) presented the PMP Snapshot Engine at the Design, Automation and Test in Europe conference (DATE). The engine stores complete PMP configurations in a small SRAM, loads one into the PMP registers in a single cycle at a context switch, compares the live registers with the stored copy while user code runs, and protects the stored copies with two-dimensional parity. The [PMP reconfiguration chapter](/pmp-in-practice-reconfiguration-and-limits#snapshot-engine) explains the design; the task here is to read the paper. Passes one and two over the abstract, the threat model, the fault-injection section and the cost tables give the card in Figure 3.

![A claim card with six labelled fields. Category: a defence, a hardware unit on the CV32E40S core, DATE 2026. Claim: PMP reconfiguration drops from 283 to 12 cycles, attack success from 3.30% to 0.00%, for 11.7% more area. Attacker: faults that corrupt the PMP registers or the engine's memory, or skip one instruction; arbitrary user-mode code; no control of machine mode. Evidence: RTL simulation with 100,000 random trials per scenario; cycles on an FPGA soft core; area from 40 nm synthesis plus an SRAM estimate. Baseline and unit: the same core with 16 PMP regions and no engine; cycles, percent of trials, square millimetres. Not shown: real glitches, carefully placed multi-bit faults, other cores, larger systems.](figures/claim-card.svg)

*Figure 3. A claim card for the PMP Snapshot Engine, filled from the paper's abstract, threat model, fault campaign and cost tables.*

The card's numbers come from the tables, and the second pass reads each table in full. Five findings are worth recording.

1. **Reconfiguration.** The cycle table gives 283 cycles without the engine and 12 with it, so $283/12 = 23.6$. The text says the engine speeds reconfiguration up by a factor of 23.8. The card quotes the table and notes the difference.
2. **Context switch.** A whole switch takes 757 cycles without the engine and 486 with it, $757/486 = 1.56$, as the paper says.
3. **Task initialisation.** The same table shows a cost: creating a task takes 1,212 cycles without the engine and 1,808 with it, $1808 - 1212 = 596$ cycles more, or $596/1212 = 49\%$ slower. The body states this as a factor of 1.49 and argues that it is acceptable because it happens once per task. The abstract mentions only the gains. For a real-time system that creates its tasks at boot the argument holds; for one that creates tasks often, the card should carry the cost.
4. **Area.** The core with 16 PMP regions occupies 0.0612 mm², and adding an engine with eight slots and the simplest parity (distance 4) raises it to 0.0684 mm², which the paper gives as 11.7%; the strongest parity tested (distance 32) gives 0.0708 mm², or 15.8%. The synthesis tools could not model the engine's SRAM, so its area is an estimate from the foundry's published area of 0.242 µm² per SRAM cell, multiplied by 1.4 for the surrounding logic. The card says "partly estimated".
5. **The zero.** The 0.00% comes from 100,000 random trials. A count of zero bounds the rate without proving it is zero: the Wilson upper limit for zero successes in $n$ trials is $1.96^2/(n + 1.96^2)$, which for $n = 100{,}000$ is $0.0038\%$, as the [chapter on campaign statistics](/fault-campaign-statistics#wilson) shows. That bound applies only to faults drawn at random from the authors' model; the paper itself lists a coordinated multi-bit fault pattern as a limitation.

The last finding fills the Not shown field. The evidence is a simulation of random faults on one core running a minimal two-task operating system, so it cannot speak for real glitches, for faults that an attacker places on purpose, for other cores, or for larger systems.

<Quiz id="q5" />

## When a recomputed number disagrees {#rounding}

Recomputing a paper's numbers often gives a slightly different value, as in the audit above, where $33.0/57.3$ gave 57.6% against a printed 57.5%. Most such differences are rounding: a value printed with one decimal stands for anything within half a unit of its last digit, so the printed 57.3 kGE may be anything from 57.25 to 57.35. Before calling a difference an error, compute the range that the rounded inputs allow and ask whether the printed result falls inside it. A cycle count from one deterministic run is exact and leaves no room for rounding; an average of several runs printed as a whole number is not.

The program below does this for both papers. For each ratio it takes the two printed inputs and the number of decimals each was printed with, computes the smallest and largest ratio the true values could give, and checks whether the printed result, itself rounded, overlaps that range.

```python title="recheck.py"
# Recompute ratios that two papers print, from the numbers in their tables.
# A value printed with d decimals stands for anything within half a unit of
# its last digit; a cycle count from one deterministic run is exact
# (d = None).
def bounds(x, d):
    h = 0 if d is None else 0.5 * 10 ** -d
    return x - h, x + h

def check(what, a, da, b, db, printed, dp, percent):
    (alo, ahi), (blo, bhi) = bounds(a, da), bounds(b, db)
    lo, hi = alo / bhi, ahi / blo
    if percent:                         # "+42.1%" means a / b = 1.421
        lo, hi = 100 * (lo - 1), 100 * (hi - 1)
    plo, phi = bounds(printed, dp)
    ok = plo <= hi and phi >= lo
    print(f"{what:<17} {lo:7.3f} to {hi:7.3f}  printed {printed:<5} "
          f"{'consistent' if ok else 'INCONSISTENT'}")

check("Ibex+PMP %", 81.4, 1, 57.3, 1, 42.1, 1, True)
check("Ibex+CHERIoT %", 90.3, 1, 57.3, 1, 57.5, 1, True)
check("PSE 8 slots %", 0.0644, 4, 0.0612, 4, 5.4, 1, True)
check("PSE parity D=4 %", 0.0684, 4, 0.0612, 4, 11.7, 1, True)
check("reconfig x", 283, None, 12, None, 23.8, 1, False)
check("context switch x", 757, None, 486, None, 1.56, 2, False)
check("task init x", 1808, None, 1212, None, 1.49, 2, False)
```

```text id="recheck-out"
Ibex+PMP %         41.848 to  42.271  printed 42.1  consistent
Ibex+CHERIoT %     57.367 to  57.817  printed 57.5  consistent
PSE 8 slots %       5.061 to   5.397  printed 5.4   consistent
PSE parity D=4 %   11.592 to  11.938  printed 11.7  consistent
reconfig x         23.583 to  23.583  printed 23.8  INCONSISTENT
context switch x    1.558 to   1.558  printed 1.56  consistent
task init x         1.492 to   1.492  printed 1.49  consistent
```

The CHERIoT overhead lies somewhere between 57.367% and 57.817%, so 57%, 57.5% and 58% are all honest roundings of it; the card quotes the table's 57.5%, which carries the most digits. The snapshot engine's 5.4% for adding eight slots without parity looks wrong at first, because $0.0644/0.0612$ gives 5.2%, but the inputs allow up to 5.397%, so the paper's unrounded areas can give 5.4%. The reconfiguration factor is different. If the counts 283 and 12 are single deterministic runs, as the card should confirm, their ratio is exactly 23.583 and no rounding turns that into 23.8. The card therefore quotes the counts from the table, records the ratio as 23.6, and notes the mismatch. The mismatch may be a slip in the text or come from a measurement the table does not show; either way, a factor of 23.6 supports the paper's conclusion as well as 23.8 does.

## A reading budget {#budget}

Keshav's times turn a reading list into a plan. Suppose you are starting a project on PMP and fault injection and have collected 48 papers. After reading their titles and abstracts you sort them by how much they matter to your question: 12 must-read, 20 should-read and 16 of low importance. Keshav's guidance maps onto these groups. Every paper gets a first pass. Papers you are interested in, the must-read and should-read ones, get a second pass. A few must-read papers that your work builds on directly get a third; say four.

Each pass builds on the one before, so a paper that gets a third pass has already had the first two, and the plan adds the three costs:

$$
T = n_1 t_1 + n_2 t_2 + n_3 t_3, \qquad n_1 \ge n_2 \ge n_3 .
$$

- First pass, all 48 papers: $48 \times 5 = 240$ to $48 \times 10 = 480$ minutes, that is 4 to 8 hours.
- Second pass, $12 + 20 = 32$ papers at up to an hour each: at most 32 hours.
- Third pass, 4 papers: $4 \times 4 = 16$ to $4 \times 5 = 20$ hours as a beginner, or about 4 hours as an experienced reader.

The upper bound for a beginner is $8 + 32 + 20 = 60$ hours, or 7.5 working days of 8 hours. Reading all 48 papers at third-pass depth would need $48 \times 4 = 192$ to $48 \times 5 = 240$ hours for the third passes alone, 24 to 30 working days. Figure 4 compares the two.

![Horizontal bars on a common scale of hours. First pass on all 48 papers: 8 hours. Second pass on 32 papers: 32 hours. Third pass on 4 papers: 20 hours. The plan in total: 60 hours. Below it, a much longer bar: third pass on all 48 papers, 240 hours. All values are upper bounds for a beginner.](figures/reading-budget.svg)

*Figure 4. A reading plan for 48 papers against reading every paper in depth, upper bounds for a beginner.*

Keshav's times are his own estimates. A dense hardware paper may take longer, so replace them with your own times after the first few papers.

**Problem.** You can spend 40 hours on the 48 papers in the next two weeks. Using the upper bounds for a beginner, how should you change the plan?

> [!SOLUTION] Show solution
> 1. The first pass on all 48 papers is cheap and is what makes the triage reliable, so keep it: 8 hours, leaving $40 - 8 = 32$ hours.
> 2. The four third passes are the work your project depends on, so keep them: 20 hours, leaving $32 - 20 = 12$ hours.
> 3. Twelve hours buys a second pass on 12 papers, exactly the must-read group, whose four key papers get their second pass in this step before their third.
> 4. The 20 should-read papers stay at the first pass for now. Record that on their cards, so that nobody later quotes them as if they had been read in depth.

<Quiz id="q6" />

## Surveys and snowballing {#surveys}

The three passes also organise a literature survey, which may mean reading tens of papers in an unfamiliar field. Keshav suggests three steps.

1. Use an academic search engine and well-chosen keywords to find three to five recent papers in the area. Do one pass on each, then read their related-work sections. These give a thumbnail summary of recent work and, with luck, point to a recent survey. If such a survey exists, read it and you are largely done.
2. Otherwise, look for shared citations and repeated author names in the bibliographies. These are the key papers and researchers of the area. Obtain the key papers, and look at the researchers' websites to see where they have published recently, which also shows the top venues of the field.
3. Scan the recent proceedings of those venues for related work.

The papers from these steps form the first version of the survey. Make two passes through them, and if they all cite a key paper you did not find earlier, obtain it, read it, and repeat as needed.

Following references in this way has a name. In 2014 Claes Wohlin wrote guidelines for **snowballing** in systematic literature studies (EASE). Starting from a set of seed papers, **backward snowballing** follows each paper's reference list to older work, and **forward snowballing** follows the papers that cite it, found through a citation index such as Google Scholar, to newer work. Each round adds papers, and the process stops when a round finds nothing new that is relevant. Figure 5 shows one round.

![A citation graph in three columns. In the middle, three seed papers S1, S2 and S3. On the left, older papers A to F that the seeds cite: S1 cites A, B, C and D; S2 cites B, C and E; S3 cites B, C and F. Papers B and C are highlighted because all three seeds cite them. On the right, newer papers G and H, found by forward snowballing: G cites S1 and S2, and H cites S3. Arrows point from the citing paper to the cited one.](figures/snowballing.svg)

*Figure 5. One round of snowballing from three seed papers. Backward steps reach older work, forward steps reach newer work, and papers cited by every seed are candidates for key papers.*

In the figure, S1 cites A, B, C and D, S2 cites B, C and E, and S3 cites B, C and F. Counting how many seeds cite each paper gives 3 for B and C and 1 for each of the others, so B and C are Keshav's shared citations and go to the top of the reading list. Forward snowballing from the seeds finds G and H, which are newer than anything in the seed set. Forward steps matter most in a fast-moving area, since the newest work is in nobody's reference list yet.

Good surveys save the most time. For timing attacks on processors, Ge, Yarom, Cock and Heiser surveyed microarchitectural timing attacks and countermeasures in the Journal of Cryptographic Engineering in 2018, and Canella and colleagues classified transient-execution attacks and defences at USENIX Security in 2019. A survey also gives you the vocabulary of the area, which is what search queries are built from. The [next chapter](/literature-search-and-verification#search-strings) turns this informal method into a systematic search with recorded queries and counts.

<Quiz id="q7" />

## Five traps when quoting a paper {#traps}

The claim card prevents five mistakes, each seen in the worked examples.

1. **An abstract number without its baseline and unit.** The 1% for CHERIoT is a share of one chip, Earl Grey, with memories assumed equal to its logic; the 42% is a share of one core.
2. **Moving a result to another platform.** Louka's attack ran on one application-class board, Saß's glitches on four Arm microcontrollers, and Schreyer's faults in an emulator of a CHERI-RISC-V processor. None of these, taken alone, says anything about CHERIoT on Ibex.
3. **Treating simulated or emulated faults as evidence about real glitches.** Random faults in RTL simulation measure a design against its fault model; emulated faults give lower bounds on what an attack would need.
4. **Comparing overheads with different baselines or units.** Riedel's kGE in FreePDK45 relative to a small 32-bit core and Manoni's percentage of the pipeline area of a 64-bit core in 22 nm FDX cannot be put on one scale.
5. **Treating the authors' judgement as a result.** "The trade-off is justified" and "practical" are opinions built on the measured numbers.

Evaluation sections have their own failure modes. In 2019 van der Kouwe, Heiser, Andriesse, Bos and Giuffrida read 50 defence papers from the top security venues against a list of 22 benchmarking flaws (IEEE EuroS&P). The papers averaged five flaws each, and only one had none. The [chapter on measuring overhead](/measuring-performance-overhead#crimes) teaches the list; in the third pass, check a paper's evaluation against it.

<Quiz id="q8" />

## A last exercise: a card for BUSted {#last-exercise}

In 2024 Rodrigues, Oliveira and Pinto presented BUSted at the IEEE Symposium on Security and Privacy. On a microcontroller, the processor and a DMA engine share the bus to each memory bank, and when both reach the same bank in the same cycle one of them waits. The authors turn this arbitration into a timing side channel between isolated software. They assume the attacker fully controls one isolated domain, such as the normal world of an Arm TrustZone-M microcontroller, together with its peripherals, a timer and a DMA engine, and knows the victim's code, which contains branches that depend on a secret. They show the channel on 11 microcontrollers from five instruction-set architectures and five manufacturers, and run the full attack on two TrustZone-M development boards against a smart-lock application, recovering the user's PIN with a 100% success rate. Write the claim card.

> [!SOLUTION] Show solution
> 1. **Category:** a new attack, a microarchitectural side channel on microcontrollers; IEEE S&P 2024, peer reviewed.
> 2. **Claim:** contention for the bus between a processor and a DMA engine leaks a victim's secret-dependent control flow across hardware isolation; the PIN of a smart-lock application was recovered with a 100% success rate.
> 3. **Attacker:** full control of one isolated domain with its timer and DMA engine; knowledge of the victim's code; the victim branches on a secret and uses the same memory bank as the spy.
> 4. **Evidence:** real hardware. The channel is shown on 11 microcontrollers, and the end-to-end attack on two TrustZone-M boards with one application.
> 5. **Baseline and unit:** the success rate is the fraction of PIN entries recovered in the authors' runs on those boards; the 11 microcontrollers support only the existence of the channel.
> 6. **Not shown:** victims without secret-dependent control flow or memory accesses; systems that keep the untrusted domain's DMA off the victim's memory bank; end-to-end success on the other nine microcontrollers; other applications.

Now read the threat-model paragraph of a paper of your own choice, fill the six fields, and compare your Not shown field with the paper's own limitations section. Where your field is longer, you have found what the [chapter on writing research](/writing-and-presenting-security-research#claims) asks authors to state themselves.

## Sources {#sources}

- Keshav, "How to Read a Paper", ACM SIGCOMM Computer Communication Review 37(3), 2007.
- Wohlin, "Guidelines for Snowballing in Systematic Literature Studies and a Replication in Software Engineering", EASE 2014.
- Riedel, van der Maas, Thomson, Kurth and Vogel, "Area Comparison of CHERIoT and PMP in Ibex", arXiv preprint, 2025.
- Larmann, Aljuffri, Marotzke, Garza, Hamdioui and Taouil, "The PMP Snapshot Engine: Fast and Fault-Resilient PMP Reconfiguration for RISC-V", DATE 2026.
- Manoni, Parisi, Tedeschi, Rossi, Acquaviva and Bartolini, "CVA6-CFI: A First Glance at RISC-V Control-Flow Integrity Extensions", IEEE ISCAS 2026.
- Schreyer, "CHERI under Fault Injection: An Emulation-Based Security Evaluation of Capability Hardware Enhanced RISC Instructions", master's thesis, arXiv preprint, 2026.
- Louka, De Meulemeester, Keuchel, Verbauwhede and Van Bulck, "Physical Memory Please: Practical Memory-Aliasing Attacks on RISC-V PMP", Microarchitecture Security Conference 2026.
- Rodrigues, Oliveira and Pinto, "BUSted!!! Microarchitectural Side-Channel Attacks on the MCU Bus Interconnect", IEEE S&P 2024.
- Saß, Mitev and Sadeghi, "Oops..! I Glitched It Again! How to Multi-Glitch the Glitching-Protections on ARM TrustZone-M", USENIX Security 2023.
- Ge, Yarom, Cock and Heiser, "A Survey of Microarchitectural Timing Attacks and Countermeasures on Contemporary Hardware", Journal of Cryptographic Engineering, 2018.
- Canella et al., "A Systematic Evaluation of Transient Execution Attacks and Defenses", USENIX Security 2019.
- van der Kouwe, Heiser, Andriesse, Bos and Giuffrida, "SoK: Benchmarking Flaws in Systems Security", IEEE EuroS&P 2019.
