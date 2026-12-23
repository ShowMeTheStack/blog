---
title: "Writing and Presenting Hardware Security Research"
slug: "writing-and-presenting-security-research"
date: "2026-12-24"
updated: "2026-12-24"
description: "How a hardware security paper is built and judged: the venues and their rules, the section skeleton and its page budget, claims matched to evidence and scope, the ethics, disclosure and open-science sections, artefact evaluation, and the conference talk."
tags: [hardware-security, research-skills, academic-writing, artifact-evaluation, research-talks, peer-review]
series: "hardware-security"
series_order: 155
teaches: [hws-paper-skeleton, hws-claims-evidence-scope, hws-artifact-evaluation, hws-security-talk]
mentions: [hws-claim-card, hws-coordinated-disclosure]
prerequisites: [literature-search-and-verification]
merged_from: []
---

A hardware security paper is a set of claims about a system. An attack works under a stated threat model, a defence stops a class of attacks at a stated cost, a channel leaks at a stated rate. Reviewers, and later every reader, accept a claim when the paper shows the evidence for it and says under which conditions it holds. This chapter follows a paper from the choice of venue to the talk at the conference: what the venues ask for, how the sections share the pages, how each claim is matched to its evidence and scope, what goes into the ethics, disclosure and open-science sections, how artefacts are evaluated, and how a talk differs from the paper.

**Prerequisites:** [Literature search and verification](/literature-search-and-verification). The [claim card](/reading-hardware-security-papers#claim-card) you fill when reading a paper (category, claim, attacker, evidence, baseline and unit, not shown) is used here the other way round: you fill it for your own paper before you write.

## Where hardware security papers are published {#venues}

Hardware security research appears in three groups of venues. The general security conferences, the IEEE Symposium on Security and Privacy (S&P), the USENIX Security Symposium, ACM CCS and NDSS, take attacks and defences at every layer, and many transient-execution, Rowhammer and enclave papers appear there. The cryptographic engineering community publishes in TCHES, the IACR Transactions on Cryptographic Hardware and Embedded Systems, a journal whose papers are presented at the CHES conference; its topics are side-channel and fault attacks on implementations, masking, PUFs, random number generators and secure hardware design. Defences built into processors go to the architecture conferences (ISCA, MICRO, HPCA, ASPLOS), and tools for designing and verifying secure hardware go to the design-automation venues (DAC, DATE, ICCAD), and the IEEE HOST symposium (Hardware-Oriented Security and Trust) takes hardware security work of every kind. Workshops take shorter and earlier work.

All of these use peer review. A program committee of researchers in the field reads each submission and decides whether to accept it. The USENIX Security call for papers names its criteria: originality, relevance, correctness and clarity. A paper that is right but unclear fails the last of these, and reviewers who cannot find the evidence for a claim tend to assume it is missing.

> [!DEFINITION] The vocabulary of review
> - **Anonymous submission** (double-blind review): the paper names no authors or affiliations, cites the authors' own earlier work in the third person, and links only to artefact repositories that do not reveal who they are.
> - **Early reject**: a decision after the first round of reviews, for papers that clearly will not be accepted.
> - **Rebuttal**: the authors' short reply to the reviewers' questions before the final decision.
> - **Shepherd**: a reviewer who checks that the changes promised for an accepted paper are made.
> - **Camera-ready**: the final version of an accepted paper.
> - **SoK** ([systematization of knowledge](/literature-search-and-verification#kinds)): a paper that organises and evaluates the existing work on a topic and adds a new taxonomy, a new viewpoint or evidence for or against a long-held belief. Its title starts with "SoK:", and a plain survey without such insight may be rejected without full review.

Each venue publishes a call for papers every year with its own rules, and the rules change from year to year. The first table compares the 2026 calls of three venues where much hardware security work appears.

| Venue | Length | Outcomes |
|---|---|---|
| USENIX Security | 13 pages of body; at most 20 in all when final | accept, accept on shepherd approval, reject |
| IEEE S&P | 13 pages of text; 18 with references and appendices | accept, reject |
| TCHES | 20 pages with appendices; bibliography not counted | accept, minor revision, major revision, reject |

The same calls set the rules for the ethics statement, disclosure and artefacts.

| Venue | Ethics and disclosure | Artefacts |
|---|---|---|
| USENIX Security | appendix "Ethical Considerations", up to 1 page; disclose a flaw as soon as it is found | available at submission |
| IEEE S&P | section "Ethics considerations", "None" if empty; disclose by the rebuttal deadline | strongly encouraged |
| TCHES | neither is in the call | optional evaluation after acceptance |

The outcomes differ in ways that matter for planning. USENIX Security 2026 dropped major revisions: an accepted paper may need changes, checked by a shepherd within about two weeks, and anything larger means rejection. IEEE S&P 2026 has no conditional acceptance at all, so a paper is judged as submitted; every accepted paper is published with a public meta-review of under 500 words that lists the committee's reasons and remaining concerns, and a rejected paper must wait one year before it can be sent to S&P again. TCHES is a journal with four submission deadlines a year. Its "minor revision" is a conditional acceptance checked by a shepherd, and its "major revision" invites a revised paper at one of the next two deadlines, ideally read by the same reviewers. TCHES also allows long papers of up to 40 pages, with the editors' approval in advance.

![Three horizontal lanes on a common axis of days after the submission deadline, from 0 to 150. USENIX Security cycle 1: early reject at day 42, rebuttal from day 72 to 79, notification at day 100, shepherd approval at day 114, final paper at day 142. IEEE S&P cycle 1: early reject at day 46, rebuttal from day 74 to 85, notification at day 96, camera-ready at day 134. TCHES issue 1: rebuttal from day 44 to 47, notification at day 62, camera-ready at day 91.](figures/review-cycles.svg)

*Figure 1. One review cycle at each venue, in days after the submission deadline (first cycles of the 2026 volumes).*

Figure 1 shows the shape of one cycle. USENIX Security and S&P give an early decision after about six weeks and a final one after 100 and 96 days; TCHES decides after 62 days. The rebuttal windows are short, from 4 to 12 days, so the answers to likely questions (another platform, a stronger attacker, a missing baseline) are best prepared before it opens.

<Quiz id="q1" />

## The skeleton of a security paper {#skeleton}

Reviewers read many papers in a few weeks, and they look for each part of the argument in the place where security papers usually put it. A paper that follows the usual skeleton lets them find the threat model, the evidence and the limits quickly; a paper that hides its threat model in the evaluation makes them hunt for it.

Simon Peyton Jones's talk "How to Write a Great Research Paper" gives seven suggestions that carry over directly to security papers. Write early, because writing shows what you do not yet understand. Identify the one key idea the paper conveys. Tell it as a story: here is a problem, it matters, it is unsolved, here is the idea, it works, and here is how it compares with other approaches. State the contributions explicitly and make them refutable, so that the introduction makes the claims and the body provides the evidence. Put related work near the end, where the reader can compare it with an idea they already understand. Put readers first, with examples before generalities. Finally, have the draft read by people who have not seen the work, and listen to where they get lost.

A security paper usually has these parts, each with one job.

1. **Title and abstract.** The problem, the key idea, the main result with its numbers and its scope, in about five sentences.
2. **Introduction.** Why the problem matters for security, what earlier work leaves open, the key idea, a bulleted list of contributions each pointing to the section with its evidence, the headline results, and a roadmap sentence that says what each later section does.
3. **Background.** Only what a reader needs to follow the rest: the processor feature, the cipher, the cache organisation.
4. **Threat model.** What the attacker wants, what the attacker can do (privilege, physical access, timing control, number of attempts), what is trusted, and what is out of scope. The [threat-model chapter](/threat-models-and-the-tcb#parts) names the parts.
5. **The attack or the design.** The mechanism, step by step, on a small example first.
6. **Implementation and setup.** Platforms, versions, equipment, parameters, everything another group needs to repeat the experiments.
7. **Evaluation.** The evidence for each contribution, in the order of the contribution list.
8. **Countermeasures or security analysis.** An attack paper says what stops the attack and what that costs; a defence paper says which attacks it stops, which it does not, and how it fares against an attacker who knows the defence.
9. **Discussion and limitations.** What the results do not show, and where they might not carry over: the Not shown field of your own claim card.
10. **Related work and conclusion.**

After the body come the sections the venue requires, such as the ethics and open-science appendices, then the references and any optional appendices. Reviewers at USENIX Security are not required to read the optional appendices, and reviewers at S&P are not required to read any appendix, so nothing the argument depends on may live only there.

### A page budget {#page-budget}

With a hard page limit, every section competes for space, and the usual failure is a long background and a rushed evaluation. A page budget fixed before writing prevents this. Figure 2 shows one budget for a 13-page body.

![A bar chart with one bar per section of a 13-page body: introduction 1.5 pages, background 1.25, threat model 0.5, attack 2.5, implementation 1, evaluation 3, countermeasures 1.25, discussion 0.75, related work 1, conclusion 0.25. The attack and evaluation bars are darker. Two dashed bars below, outside the body, show the ethics and open-science appendices at up to 1 page each.](figures/page-budget.svg)

*Figure 2. A page budget for a 13-page attack paper. The two darker segments carry the contribution.*

The evaluation gets the most space, 3 of the 13 pages or 23%, because it carries the evidence for every contribution; together with the attack itself it takes 5.5 pages, 42% of the body. The budget turns "add more" into a trade: half a page added to one section is half a page taken from another. The calls for papers are strict about the alternative. USENIX Security asks authors to meet the page limit by changing the content alone and rejects papers that squeeze space with layout tricks, and S&P rejects without review papers that change the margins, the font or the line spacing.

Your draft's body has grown to 14.5 pages. Bring it to 13 pages without weakening the evidence.

> [!SOLUTION] Show solution
> 1. The excess is $14.5 - 13 = 1.5$ pages.
> 2. Shorten the background by 0.5 page: keep what the attack uses, and cite a textbook for the rest.
> 3. Group the related work by approach and drop the sentence-per-paper listing: 0.25 page.
> 4. Move build instructions and the full parameter table to the artefact's documentation, keeping one sentence and the parameters that change the results: 0.5 page.
> 5. Merge two evaluation figures that share an axis into one: 0.25 page.
> 6. The cuts add up to $0.5 + 0.25 + 0.5 + 0.25 = 1.5$ pages, so the body is back at 13 pages, and the threat model, the evaluation and the limitations are untouched.

<Quiz id="q2" />

## Claims, evidence and scope {#claims}

> [!DEFINITION] Claim, evidence, scope
> A **claim** is a sentence a reader could check. Its **evidence** is the place where the check can be made: a table, a figure, a proof, a dataset, or a cited source. Its **scope** is the set of conditions under which the claim was observed: the platform and its version, the threat or fault model, the parameter ranges, the number of trials, and the date for anything that changes over time.

Each kind of claim needs its own kind of evidence, and Figure 3 maps them. The platform behind the evidence limits it further, as [what each kind of evidence can carry](/reading-hardware-security-papers#evidence) showed.

- An **existence** claim ("the attack recovers the key on this board") needs one demonstrated run and the setup to repeat it.
- A **rate** claim ("the glitch bypasses the check in 3% of attempts") needs counts with their denominator and an interval; [fault campaign statistics](/fault-campaign-statistics#wilson) shows how to compute one.
- A **comparison** ("the countermeasure removes 90% of the faults") needs the same experiment on the baseline and on the protected design, with the same denominator, and the cost of the change.
- A **cost** claim ("2% slowdown") needs a stated baseline, benchmark suite and averaging method; [measuring performance overhead](/measuring-performance-overhead#crimes) lists the usual flaws.
- A **generality** claim ("every core with this feature is affected") needs results on several implementations, or an argument from the specification about what it leaves to implementers.
- A **security** claim for a defence ("it stops this class of attacks") needs the threat model, an argument such as a proof or a formal check, and an evaluation against known attacks and against an attacker who knows the defence.
- An **absence** claim ("no earlier work evaluates this") needs a described search, its coverage and its date.

![A diagram with seven claim boxes on the left: existence, rate, comparison, cost, generality, security of a defence, absence. Each has an arrow to an evidence box on the right: a demonstrated run and its setup; counts, denominator and interval; the same experiment on baseline and protected designs; baseline, benchmark suite and averaging method; several implementations or a specification argument; threat model, proof or formal check, and an adaptive attacker; a described search with coverage and date. A band along the bottom lists what every claim states as its scope: platform and version, threat or fault model, parameter ranges, number of trials, date.](figures/claim-evidence.svg)

*Figure 3. Each kind of claim and the evidence it needs. The scope applies to all of them.*

### Four ways claims go wrong {#overclaiming}

Overclaims in drafts often follow one of four patterns, and each has a standard repair.

1. **A count that mixes kinds.** "We survey 30 fault attacks on RISC-V processors" is wrong if 6 of the 30 papers propose countermeasures and attack nothing. Split the count: "24 attack studies and 6 countermeasure designs".
2. **A superlative without a counting rule.** "Clock glitching is the most studied technique" needs the set that was counted and the counts: "Among the 24 attack studies, 11 use clock glitches, 8 voltage glitches and 5 electromagnetic pulses."
3. **A present tense that outruns the evidence.** "Microcontrollers now protect memory from DMA engines with an I/O protection unit" is false if the specification is still a draft and no shipping part implements it. Write what is true at the date: the protection "is specified in a draft standard" or "is proposed".
4. **An absence claim without coverage.** "No earlier work evaluates fault attacks on this check" cannot be proved; it can only be bounded by the search. Write "In the literature we surveyed, no earlier work ..." and state the databases, the query and the date in the method section, as [literature search](/literature-search-and-verification#claims) describes.

Zero is a count too. If a countermeasure survives 1,000 glitch attempts with no bypass, the evidence shows that the bypass rate is small, and it cannot show that the rate is zero. With no successes in $n$ independent trials, the one-sided 95% upper bound on the rate is $1 - 0.05^{1/n}$, about $3/n$ (the "rule of three" of [fault campaign statistics](/fault-campaign-statistics#wilson)): for 1,000 trials, about 0.3%. The honest sentence is "no bypass in 1,000 attempts, so the rate is below 0.3% at 95% confidence, for this fault model and parameter range". The [snapshot engine's zero](/reading-hardware-security-papers#worked-card) was bounded with the Wilson upper limit $1.96^2/(n + 1.96^2)$ instead, the upper end of a two-sided 95% interval, which comes out slightly higher, about 0.38% for 1,000 trials; say which bound a sentence quotes.

The practical tool is a claims audit. Before submission, list every claim in the abstract, the introduction and the conclusion in a table with four columns: the claim, where its evidence is, its scope, and a verdict of OK, FIX or UNSUPPORTED. A claim marked FIX is reworded until it says only what the evidence shows; an UNSUPPORTED claim is dropped or gets new evidence. Run the audit again on the camera-ready version, because claims drift as a paper is revised.

<Quiz id="q3" />

### Reporting one result {#reporting-a-result}

In 2024, Quénéhervé, Pensec, Tanguy, Dafali and Lapôtre injected clock glitches into the PMP configuration of the CVA6 RISC-V core on an FPGA (Euromicro Conference on Digital System Design); the [threat-modelling chapter](/hardware-threat-modelling-in-practice#scopes) describes their setup and threat model. Their Table III compares a campaign on the baseline core with one on a version whose decode stage filters single bit flips with Hamming codes. The last column counts injections that changed the PMP registers.

| Core | Crash | Silent | Changed |
|---|---|---|---|
| Baseline | 50,146 | 1,914,294 | 5,561 |
| Filtered | 122,047 | 1,846,171 | 1,783 |

Each campaign had 1,970,001 injections, and each row adds up: $50{,}146 + 1{,}914{,}294 + 5{,}561 = 1{,}970{,}001$ and $122{,}047 + 1{,}846{,}171 + 1{,}783 = 1{,}970{,}001$. Suppose a draft summarises the table as "A Hamming filter reduces PMP faults by 68%." The number is right:

$$\frac{5{,}561 - 1{,}783}{5{,}561} = 0.679 \approx 68\%.$$

The sentence still claims more than the table shows, in four ways.

- **The denominator is missing.** The faults fell from 0.28% to 0.09% of all injections. "68% fewer" sounds large whether the base rate is 1 in 10 or 1 in 1,000.
- **The costs are missing.** Crashes rose from 50,146 to 122,047, 2.43 times as many, and the paper's Table II reports 5.6% more LUTs, from 47,955 to 50,627, and 1.9% more flip-flops on the FPGA.
- **The scope is missing.** One core, on one FPGA, under clock glitches, during PMP configuration, with a filter that corrects single bit flips only.
- **The framing is wrong.** The authors used the filters to characterise which fault effects occur, and they say explicitly that the filters are not proposed as a countermeasure. A sentence that presents them as a defence claims something the authors did not test, such as resistance to an attacker who adapts the glitch to the filter.

A sentence that matches the evidence reads:

> On a CVA6 core on an FPGA, under clock glitches during PMP configuration, filtering single bit flips in the decode stage reduced the injections that changed the PMP registers from 5,561 to 1,783 of 1,970,001 (0.28% to 0.09%), while crashes rose from 50,146 to 122,047.

It is longer, and every part of it can be checked against a table.

<Quiz id="q4" />

<Quiz id="q5" />

## Ethics, disclosure and open science in the paper {#ethics-sections}

Security venues now require the paper itself to account for how the research was done and what happens to the flaws it found. The practices behind these sections, [coordinated disclosure](/responsible-disclosure-and-ethics#cvd-process), [embargoes](/responsible-disclosure-and-ethics#embargo), [CVE identifiers](/responsible-disclosure-and-ethics#cve) and the [Menlo principles](/responsible-disclosure-and-ethics#menlo), are taught in [responsible disclosure and ethics](/responsible-disclosure-and-ethics); this section is about writing them down.

**The ethics section.** USENIX Security asks for a stakeholder-based analysis in its "Ethical Considerations" appendix. The authors list everyone the research or its publication could affect (users, vendors, other researchers, the research team itself and society at large), the possible harms to each, the mitigations taken, the ethical principles weighed, and why they decided to do the research and to publish it. S&P asks for a section titled "Ethics considerations" in every paper; if there are none, its body is the word "None". A paper whose experiments all ran in simulation still has stakeholders, because publishing an attack teaches it, so even a short section says what could be misused and why publishing helps defenders more.

**The disclosure paragraph.** If the work found a vulnerability in a real product, the paper says whom the authors told, when, what each party answered, and whether a fix exists. USENIX Security expects disclosure as soon as the flaw is found and may reject papers that did not disclose before submission without convincing reasons. S&P requires disclosure by the rebuttal deadline, lets reviewers treat missing disclosure as a reason to reject, and asks authors to leave full CVE identifiers out of the submitted version because they would reveal who the authors are.

Reports of disagreement belong in the paragraph too. In their 2024 S&P paper on bus-interconnect side channels in microcontrollers ("BUSted", whose claim card closed [reading hardware security papers](/reading-hardware-security-papers#last-exercise)), Rodrigues, Oliveira and Pinto told the Trusted Firmware security team and STMicroelectronics' product security team, and both acknowledged the attack. The Trusted Firmware team held that the flaw lay in the platform's microarchitecture and the authors' custom victim partition, and the authors wrote that they agreed. ST held that it lay in Arm's TrustZone-M, and the authors wrote that they did not necessarily agree. They also reported that Arm acknowledged the attack and published a statement, that discussions with three other chip makers were ongoing, and that one had not replied. The reader learns exactly where each party stands.

**The open-science section.** USENIX Security requires an "Open Science" appendix that lists every artefact needed to evaluate the paper's contributions and says how reviewers can reach each one; an artefact that cannot be shared, because of a licence, because a defence is not yet deployed, or because it could harm study subjects, is listed with the reason.

<Quiz id="q6" />

## Artefacts and their evaluation {#artifacts}

An **artefact** is anything a paper's results depend on that is not in the paper: source code, RTL, simulation models, scripts, raw traces, campaign logs, binaries, proofs. Artefact evaluation is a separate review, by an artefact evaluation committee, that checks whether these files exist, work and support the paper's claims. Passing it earns badges printed on the paper, and Figure 4 shows the three levels most venues use.

![Three stacked levels, each with what the committee checks. Artifacts Available, the base: the files are in a permanent public archive, without a check that they work. Artifacts Functional, the middle: documented, complete, and the experiments can be run. Results Reproduced, the top: the committee runs the experiments itself and obtains results that support the paper's main claims within a tolerance. Side notes: USENIX Security 2026 verifies availability for every accepted paper and offers the other two; CHES 2026 offers the first two.](figures/badges.svg)

*Figure 4. The three artefact badges and what the committee checks at each level.*

The two venues show how far the practice has gone. At USENIX Security 2026, artefacts must be available when the paper is submitted, and after conditional acceptance a committee verifies that every promised artefact is permanently available; a paper that does not share its artefacts without a satisfactory reason is rejected. Permanent means an archive such as Zenodo, FigShare, Dryad or Software Heritage, and the call rules out personal web pages and development repositories such as GitHub. The Functional and Reproduced badges are optional, and at least two committee members review each artefact. At CHES 2026, evaluation is optional and offers Available and Functional. For Functional, the committee checks documentation (can a reader exercise the artefact?), completeness (are all key components there?), exercisability (are the scripts and data for the experiments included, and do they run?) and reusability.

Hardware papers make reproduction hard, because the evidence often comes from a particular board, an oscilloscope, a glitcher or a licensed tool that the committee does not have. The CHES guidance accepts this: for artefacts that depend on commercial tools or special hardware, the goal is to confirm that the artefact works and could plausibly reproduce the results for someone who has the equipment, and the documentation must describe the physical setup precisely. An artefact for a hardware paper is therefore best built in layers.

- **Raw data** (traces, campaign logs, timing samples), so that every number in the paper's tables can be recomputed without the bench.
- **Analysis scripts** that turn the raw data into each table and figure, with fixed random seeds.
- **A model or simulation** of the target, such as an RTL design or a Python model, on which the main effect can be shown with no special hardware.
- **The acquisition code and a description of the bench**, for groups that have the equipment.
- **A README that maps each claim to a command**, its expected output and its running time, with a small configuration for a quick check.

Suppose the README lists three experiments: recomputing Table 2 from the released traces takes 15 minutes, the simulation behind Figure 5 takes 40 minutes, and the full key-rank evaluation takes 180 minutes. A reviewer needs $15 + 40 + 180 = 235$ minutes, almost four hours, to check everything, so a small configuration that shows the same trend in a few minutes saves the first contact from frustration.

Artefacts are dual-use: the code that demonstrates an attack also teaches it. The usual answer is timing, releasing exploit code only after the fixes are out, and restricted-access archives let the committee see an artefact that is not yet public. The USENIX call explicitly allows exploits under embargo as artefacts.

<Quiz id="q7" />

## The talk {#talk}

An accepted paper is presented at the conference, and the talk has a different job from the paper. In "How to give a good research talk" (SIGPLAN Notices, 1993), Peyton Jones, Hughes and Launchbury describe a talk as a taster for the paper: it should make the audience want to read the paper, and it cannot replace it. Their advice comes down to a few rules.

- **Decide two things first**: who the main audience is, and the one thing you want them to remember. Then tell them that one thing explicitly.
- **Start with an example** that shows the problem. Skip the outline slide and the slide of prior work; an audience lost in the first minutes may not come back.
- **Give an example for every definition**, and treat some parts in depth and the rest not at all, rather than everything shallowly.
- **Be open about the problems** you know of. A bright audience will find them anyway.
- **Keep slides sparse**: six or seven items on a slide are plenty, and the slides should emphasise what you say without repeating it.
- **Recap a third of the way in**, with a slide that says what has been covered and what comes next, so that listeners who got lost can rejoin.
- **Do not overrun.** For most speakers the average is 2 to 3 minutes per slide. Plan places where slides can be skipped, and keep a few backup slides for questions.

The slide arithmetic follows from the timing. A 20-minute slot at 2 to 3 minutes per slide holds $20/3 \approx 7$ to $20/2 = 10$ slides, and the backup slides are extra. Slots vary widely by venue: S&P 2026 gave each accepted paper a short talk of about 5 to 7 minutes followed by a poster session, which leaves room for two or three content slides: the example, the key idea and the main result.

![A vertical time line for a 20-minute talk divided into six blocks: minutes 0 to 3, the example that shows the problem; 3 to 7, the threat model and the key idea, ending with a recap about a third of the way in; 7 to 12, the attack on the example; 12 to 16, the results with their scope; 16 to 18, the defence and its cost; 18 to 20, the one thing to remember.](figures/talk-plan.svg)

*Figure 5. A plan for a 20-minute talk on an attack paper.*

Security talks add a few rules of their own. The threat model belongs early and in a picture, because most questions afterwards are about it: could the attacker really synchronise, does it work without physical access, what about the existing countermeasure. An attack is easiest to follow animated on one small example, such as one cache set or one key byte, rather than as the full algorithm. A live demonstration on real hardware can fail on the day, so a recorded video of the run is safer. The talk should give the defence and its cost the same care as the attack. Details that are still [under embargo](/responsible-disclosure-and-ethics#embargo) stay out of the slides, and while a paper is under review, its authors avoid publicity timed to reach the reviewers. Finally, backup slides that answer the obvious threat-model questions show that the authors have thought about them.

<Quiz id="q8" />

## A last exercise: an abstract for a simulated result {#last-exercise}

You built a Python model of a cache with 64 sets and 4 ways, added Gaussian timing noise, with no prefetcher and LRU replacement in each set, ran a Prime+Probe attack against a toy table-lookup cipher, and recovered the key byte in 47 of 50 runs with different random seeds, each with 500 encryptions. With the cache partitioned between attacker and victim, recovery succeeded in 0 of 50 runs, and the model's miss count on the victim's workload rose by 3%. Write the core sentences of the abstract, with every claim matched to its evidence and scope.

> [!SOLUTION] Show solution
> 1. **The setting comes first.** The results come from a model, and the abstract says so: "In a simulated 64-set, 4-way cache with Gaussian timing noise".
> 2. **The attack result with its denominator and interval.** Recovery in 47 of 50 runs is a rate of $47/50 = 94\%$. A rate also needs an interval, here the Wilson interval from [fault campaign statistics](/fault-campaign-statistics#wilson); its 95% interval for 47 of 50 runs is 84% to 98%. So: "Prime+Probe recovered the key byte of a table-lookup cipher in 47 of 50 seeded runs (94%; Wilson 95% interval 84% to 98%) with 500 encryptions each."
> 3. **The defence result as a bound.** Zero successes in 50 runs bound the rate by the rule of three: $1 - 0.05^{1/50} \approx 5.8\%$, close to $3/50 = 6\%$. So: "With the cache partitioned, no run recovered the key (0 of 50; below 6% at 95% confidence)."
> 4. **The cost.** "The partition raised the victim's simulated misses by 3%."
> 5. **The scope and the limit.** "The model has no prefetcher and uses LRU replacement only, and the results have not been measured on hardware."
> 6. **Audit the result.** Every number points to a run that the artefact can repeat, and no sentence says that partitioning stops cache attacks in general: it stopped this attack in this model, and the limitation sentence says what the model leaves out.

## Sources {#sources}

- USENIX Security Symposium 2026, *Call for Papers* and *Call for Artifacts*, including the ethics guidelines.
- IEEE Symposium on Security and Privacy 2026, *Call for Papers*.
- CHES 2026 and IACR Transactions on Cryptographic Hardware and Embedded Systems volume 2026, *Call for Papers*, paper submission instructions and *Artifact Evaluation*.
- Simon Peyton Jones, "How to Write a Great Research Paper: Seven Simple Suggestions", talk slides, Microsoft Research.
- Simon L. Peyton Jones, John Hughes and John Launchbury, "How to give a good research talk", SIGPLAN Notices 28(11), 1993.
- Kévin Quénéhervé, William Pensec, Philippe Tanguy, Rachid Dafali and Vianney Lapôtre, "Exploring Fault Injection Attacks on CVA6 PMP Configuration Flow", Euromicro Conference on Digital System Design (DSD), 2024.
- Cristiano Rodrigues, Daniel Oliveira and Sandro Pinto, "BUSted!!! Microarchitectural Side-Channel Attacks on the MCU Bus Interconnect", IEEE Symposium on Security and Privacy, 2024.
