---
title: "Responsible Disclosure and Research Ethics in Hardware Security"
slug: "responsible-disclosure-and-ethics"
date: "2026-12-24"
updated: "2026-12-24"
description: "What a researcher does between finding a hardware flaw and publishing it: who must be told, how coordinated disclosure and embargoes work, how CVE identifiers are assigned, why hardware cases take longer, and the ethics principles that govern experiments and artefacts."
tags: [hardware-security, disclosure, coordinated-vulnerability-disclosure, embargo, cve, research-ethics, menlo-report]
series: "hardware-security"
series_order: 152
teaches: [hws-coordinated-disclosure, hws-embargo-and-cve, hws-research-ethics]
mentions: [hws-hardware-cve-examples]
prerequisites: [hardware-threat-modelling-in-practice]
merged_from: []
---

Every attack chapter in this course ends with a defence. In research, the defence only reaches users if the people who can build it learn about the flaw before attackers can use it. A researcher who finds a hardware flaw therefore holds information that can protect people or hurt them, depending on who learns it, in what order and when. This chapter covers the practices that settle those questions: coordinated vulnerability disclosure, embargoes and their deadlines, CVE identifiers, and the ethics principles that apply to the experiments themselves.

**Prerequisites:** [Hardware threat modelling in practice](/hardware-threat-modelling-in-practice), and [Reading a hardware CVE](/hardware-vulnerability-classes-and-cwe#reading-a-cve) for what a CVE record contains.

## Who takes part {#stakeholders}

The CERT Coordination Center (CERT/CC) at Carnegie Mellon University has coordinated vulnerability disclosures since it was founded in 1988, and its *CERT Guide to Coordinated Vulnerability Disclosure* is the standard reference for the vocabulary used here.

> [!DEFINITION] The roles
> A **vulnerability** is a flaw in a product that an attacker can use. The **finder** discovers it and the **reporter** tells others; usually one person plays both roles. The **vendor** makes the product and can fix it; a vendor's **product security incident response team (PSIRT)** receives reports and runs the response. A **coordinator**, such as CERT/CC or a national computer emergency response team, helps when there are many vendors or when the finder and vendor cannot agree. **Deployers** run the product and must install the fix. The **adversary** is anyone who would exploit the flaw and is bound by no agreement.

For software, the chain from vendor to user is often short: a library maintainer releases a fix and users update. For hardware, the chain is long. A flaw in a processor design can involve the company that licensed the design, every chip maker that built it into a system-on-chip, the board and device makers whose firmware must change, the operating-system and hypervisor vendors who add workarounds, the cloud providers who run the affected machines, and finally the users. Figure 1 shows this chain.

![A vertical chain of six boxes joined by downward arrows: the finder; the vendor's PSIRT, the patch originator, told first; chip makers that license the design; device makers with firmware and BIOS updates; operating-system and hypervisor vendors with software workarounds; and cloud providers and users, who install the fix last. A coordinator box at the side, such as CERT/CC or a national CERT, connects to the finder and to the vendor. A dashed box labelled adversary sits apart, bound by no agreement.](figures/stakeholders.svg)

*Figure 1. The parties in a hardware disclosure. Each arrow is a step at which the information must be passed on, and each box may hold many organisations.*

The CERT guide distinguishes parties by when they need to know. The **patch originator** (the one who writes the fix) is told first, because everyone downstream waits for its work. Downstream vendors and deployers are told later, once there is something they can do. Each additional party makes a leak more likely, as the [section on embargoes](#embargo) shows.

## Four ways to disclose {#disclosure-choices}

Disclosure means making information about a vulnerability known to someone. The CERT guide, adapting a 2003 paper by Shepherd, lists four options that differ in what is released and to whom.

| Choice | What is released | Why |
|---|---|---|
| No disclosure | Nothing; sometimes enforced by a non-disclosure agreement (NDA) | Protect trade secrets; hope attackers never find it |
| Private | A fix and a notice to the vendor's own customers only | The same motives; impractical for widely used or open products |
| Limited (partial) | Enough for users to act, without proof-of-concept code or technical detail | Slow down attackers while users act |
| Full | Everything, often with exploit code, sometimes without warning the vendor | Users see the impact and can press the vendor; others can reproduce it |

The CERT guide describes the two ends, telling everyone everything at once and telling no one ever, as extremes that are not socially optimal, and places coordinated disclosure between them.

> [!DEFINITION] Coordinated vulnerability disclosure (CVD)
> The process of gathering information from vulnerability finders, coordinating the sharing of that information between the relevant parties, and disclosing the existence of the vulnerability and its mitigations to the public.

Many papers call the same practice **responsible disclosure**. The newer name avoids implying that only one party carries the responsibility: the finder, the vendor and any coordinator all make decisions, and a finder who publishes after a vendor has ignored them for months has not necessarily acted irresponsibly. A **proof of concept (PoC)** is code or a list of steps that demonstrates the flaw, and it is the part most often withheld or delayed.

<Quiz id="q1" />

## The coordinated disclosure process {#cvd-process}

The CERT guide divides a case into six phases, shown in Figure 2.

1. **Discovery.** Someone finds the vulnerability, by testing, by analysis or by accident.
2. **Reporting.** The finder sends a report to the vendor, or to a coordinator if the vendor cannot be reached.
3. **Validation and triage.** The vendor reproduces the problem and decides how urgent it is relative to other reports.
4. **Remediation.** The vendor develops and tests a fix or a mitigation. A fix removes the vulnerability; a mitigation reduces its impact while it remains.
5. **Public awareness.** The vendor publishes an advisory and the finder publishes the research, ideally on the same agreed date.
6. **Deployment.** Deployers install the fix.

![Six boxes in two rows joined by arrows: discovery, reporting, validation and triage, then remediation, public awareness and deployment. Reporting and public awareness carry the tag ISO/IEC 29147, the vendor's outward side; validation and triage and remediation carry ISO/IEC 30111, the work inside the vendor. These four middle phases are shaded to show that the details are under embargo while they run.](figures/cvd-phases.svg)

*Figure 2. The six phases of coordinated disclosure. The shaded phases run while the details are under embargo, which ends with the public announcement.*

Two international standards describe the vendor's side. ISO/IEC 29147:2018 covers the outward-facing part: how a vendor receives reports and publishes advisories. ISO/IEC 30111:2019 covers the internal part: how the vendor verifies, prioritises and fixes what it received. A vendor's PSIRT works to both, and a reporter sees only the first.

A report the vendor can act on quickly saves weeks. The CERT guide asks for these items:

- the exact products and versions affected, for hardware the chip, its stepping and the firmware or microcode version;
- how the flaw was found and with which tools;
- a proof of concept or reproduction steps;
- the impact and a realistic attack scenario, written with the [threat model](/threat-models-and-the-tcb) stated;
- a suggested fix or mitigation, if the finder knows one;
- any time constraint, such as a conference date;
- the weakness type named with the [Common Weakness Enumeration (CWE)](/hardware-vulnerability-classes-and-cwe#cwe-view) or the attack pattern with CAPEC.

For the impact item, the one-sentence restatement from [the hidden-assumptions checklist](/hardware-threat-modelling-in-practice#checklist), naming the attacker, the trusted parts and the evidence, is a good model.

To find where to send a report, look for a published vulnerability disclosure policy or a `security.txt` file. RFC 9116 (2022) defines this file, placed at `/.well-known/security.txt` on a vendor's website; it names a contact, an optional link to the policy and an expiry date, which the RFC recommends setting less than a year ahead so that stale contacts are noticed. The RFC also warns that the file is only a contact point: its presence does not grant permission to test the organisation's systems, and its absence does not deny it.

<Quiz id="q2" />

<Quiz id="q3" />

## Embargoes, deadlines and leaks {#embargo}

> [!DEFINITION] Embargo
> An agreement among the parties in a case to keep the details private until an agreed date, usually the date the fix and the advisory are published.

An embargo protects users while the fix is built, and it also delays the moment when users can protect themselves by other means. The CERT guide says there is no single right length: complicated vulnerabilities take longer to fix, and cases with more parties, more products or longer supply chains take longer to resolve even when the flaw is simple. Two well-known policies give a starting point:

- **CERT/CC** publishes vulnerabilities reported to it 45 days after the initial report, whether or not a fix exists. It shortens this for active exploitation or especially serious threats and extends it when the fix needs hard changes, such as changes to standards or to core operating-system components.
- **Google Project Zero** publishes 90 days after notifying the vendor, and 7 days after notifying it when the bug is already being exploited in the wild. Project Zero publishes on day 90 even if the fix ships earlier, and it has announced that it will shorten the deadline to 60 days on 2 February 2027 and to 30 days on 3 January 2028. It also lists the vendor, product and report date of each report publicly soon after reporting, without details.

The CERT guide lists reasons to publish early: evidence of active exploitation; a vendor that does not respond, acts in bad faith or denies the problem; signs that adversaries already know; and the case where all known users have already been patched privately. It lists reasons to hold back: a vendor making progress in good faith, severe impact on safety-critical systems or critical infrastructure, and late discoveries such as a dependency that changes the impact.

The guide also states that **every disclosure agreement is contingent**. The adversary did not sign it, and anyone else who finds the same flaw may publish on their own terms. For the same reason it advises "don't tease": announcing that a product has a flaw, without details, draws skilled people to look for it, and knowing that a flaw exists is often enough to find it. Project Zero's public list of reports takes the opposite view on this point.

### Why short embargoes leak less {#leak-risk}

The CERT guide argues with a simple model. Suppose each party in a case leaks with probability $p$ during the embargo, independently of the others. With $n$ parties, the probability that nobody leaks is

$$
P(\text{no leak}) = (1-p)^n .
$$

With $p = 0.001$, one chance in a thousand per party, 10 parties keep the secret with probability $0.999^{10} \approx 0.99$, and 100 parties with $0.999^{100} \approx 0.90$. With 1000 parties the probability drops to $0.999^{1000} \approx 0.37$, so a leak is more likely than not (about 63%). Large cases are real: in the 2021 Log4j case, CERT/CC notified 1643 vendors. Figure 3 shows the curve at five sizes.

![Horizontal bars for five case sizes with a leak chance of 0.001 per party. 10 parties: 99% chance of no leak. 50 parties: 95%. 100 parties: 90%. 300 parties: 74%. 1000 parties: 37%.](figures/leak-probability.svg)

*Figure 3. The probability that no party leaks, $0.999^n$, for $n$ parties.*

The number of parties is often fixed by the case, since every affected vendor needs to know. The length of the embargo is the part the parties control. If each party leaks with a small probability per week, a longer embargo multiplies the number of chances.

**Problem.** A hardware case involves 20 parties. Model each party as leaking with probability 0.001 in any given week, independently. Compare the probability of a leak for an embargo of 13 weeks (about 90 days) and one of 30 weeks.

> [!SOLUTION] Show solution
> 1. Each party-week is one independent chance to leak, so a 13-week embargo gives $20 \times 13 = 260$ chances and a 30-week embargo gives $20 \times 30 = 600$.
> 2. The probability of no leak is $0.999^{260} \approx 0.771$ for 13 weeks and $0.999^{600} \approx 0.549$ for 30 weeks.
> 3. The probability of at least one leak is therefore about 23% for 13 weeks and about 45% for 30 weeks.
> 4. Stretching the embargo from 13 to 30 weeks roughly doubles the chance that the details escape before the agreed date.

The model is crude: parties are not equally careful, and a leak late in the embargo does less harm than one early on. Its direction holds in practice, which is why the CERT guide advises keeping embargoes as short as the fix allows.

<Quiz id="q4" />

## Why hardware embargoes run longer {#hardware-embargoes}

Hardware cases often run past the 90-day convention (shortening from 2027), and the reasons follow from how hardware is fixed ([the CVE chapter](/hardware-vulnerability-classes-and-cwe#reading-a-cve) lists the routes a fix can take).

- **The silicon cannot change.** Chips already sold keep the flaw. The fix is a microcode update, a firmware change, an operating-system or compiler workaround, or a configuration that switches a feature off, and designing a workaround that does not cost too much performance takes time.
- **The chain is long.** A microcode update reaches users inside firmware from the device maker, or through the operating system. Each link has its own release and testing schedule, and the [patch originator](#stakeholders) must finish before the others can start.
- **Many products and generations.** One microarchitectural flaw can affect a decade of processor models, each of which needs its own validated update.
- **Many operating systems.** A hardware flaw affects every operating system and hypervisor that runs on the chip. The Linux kernel set up a separate process for embargoed hardware issues because, in its words, they usually affect all operating systems. Its hardware security team opens an encrypted mailing list for each issue, brings in the needed developers, and asks that the embargo be kept to the minimum time needed to develop and test the mitigations.

CERT/CC's own policy reflects this: changes to standards or to core operating-system components are exactly the "hard" changes for which it extends its 45 days. The cost is the leak risk from the previous section, now with more parties and more weeks.

<Quiz id="q5" />

## Disclosure timelines in practice {#timelines}

### Spectre and Meltdown {#spectre-meltdown}

The best-known hardware disclosure shows all of these forces at once. Jann Horn of Google Project Zero reported the speculative-execution flaws now called [Spectre](/spectre-bounds-check-bypass) to Intel, AMD and Arm on 1 June 2017, and reported the third variant, [Meltdown](/meltdown-and-fault-based-transients), shortly afterwards. Project Zero's standard deadline was 90 days. The parties instead agreed on a coordinated date of 9 January 2018, 222 days after the report, so that processor, operating-system, browser and cloud vendors could prepare microcode updates, kernel page-table isolation and compiler changes.

The case shows three problems that recur in hardware disclosures.

- **Parties were added late.** At Black Hat 2018, Matt Linton of Google's incident response team said that Google's own responders learned of the flaws only in mid-July 2017, 45 days after the chip makers. Project Zero had reported only to the chip makers, and the chip makers' first message said they had not told anyone else, Google included. Projects that were not told at all, such as OpenBSD, learned with the public; OpenBSD's leader, Theo de Raadt, called the handling "incredibly bad".
- **The fix itself leaked the secret.** Linux developers worked on page-table isolation in public, with the explanatory comments removed. The unusual urgency of the work drew attention, and on 2 January 2018 The Register published an article about a "kernel memory leaking" Intel design flaw.
- **The secret was not only theirs.** Meltdown was found independently by teams at Cyberus Technology and Graz University of Technology, and Spectre by Paul Kocher and his collaborators, and they joined the coordinated disclosure. Each new finder was one more party who could have published first.

Google published on 3 January 2018, six days early, "because of existing public reports and growing speculation in the press and security research community about the issue, which raises the risk of exploitation." That was 216 days after the report, 126 days beyond Project Zero's usual deadline. Three CVE identifiers covered the three variants: CVE-2017-5753 (bounds check bypass), CVE-2017-5715 (branch target injection) and CVE-2017-5754 (rogue data cache load).

### Three smaller cases {#three-cases}

Smaller cases show the ordinary timescale. The dates below are those printed by the authors.

- **Fault injection on two RISC-V microcontrollers.** The researcher who publishes as Courk reported a [voltage-glitching](/why-faults-happen-timing-violations) attack on Espressif's ESP32-C3 and ESP32-C6 through Espressif's published incident-response process. The first email went out on 7 August 2023. Espressif began its analysis 21 days later, technical exchanges ran from day 39 to day 102 (a test board was shipped to Espressif), the bug bounty team granted 2,229 US dollars on day 105, a draft advisory followed on day 128, and the final advisory and the blog post both appeared on 8 January 2024, day 154.
- **Single-stepping TrustZone-M.** Rodrigues, Bognar, Pinto and Van Bulck (USENIX Security 2026), whose framework M-Step has [its own chapter](/single-stepping-enclaves-and-mcus), reported leaks in the Mbed TLS cryptography library and in Trusted Firmware-M to Arm, TF-M and Mbed TLS on 28 June 2025. A fixed Mbed TLS release came out on 15 October 2025, day 109, and a TF-M release that includes it on 27 November 2025, day 152. Arm assigned CVE-2025-54764. For platform-specific issues the TF-M team referred the authors to ST, whom they contacted on day 38; ST replied 86 days later that it would publish no dedicated advisory and pointed to earlier guidance to update Mbed TLS. At Arm's request, the details and artefacts stayed under embargo until the fixes were out.
- **Multi-glitching TrustZone-M protections.** Saß, Mitev and Sadeghi (USENIX Security 2023) disclosed their [multi-fault attack](/faults-against-secure-boot) to NXP, which acknowledged the findings. At the time of writing they were working with NXP on a patch. The paper gives no dates.

![A horizontal day axis from 0 to 240 days with four lanes. Spectre and Meltdown: report at day 0, public at day 216, planned date at day 222. ESP32-C3 and C6: first email at 0, analysis at 21, exchanges from 39 to 102, bounty at 105, draft advisory at 128, final advisory at 154. M-Step with Arm: report at 0, Mbed TLS fix at 109, TF-M fix at 152. M-Step with ST: contact at day 38, reply at day 124. A dashed vertical line marks the 90-day deadline.](figures/timelines.svg)

*Figure 4. Four disclosure timelines in days after the first report. The dashed line marks the common 90-day deadline.*

> [!EXAMPLE] Counting days
> From 28 June to 15 October: 2 days remain in June, then July (31), August (31), September (30) and 15 days of October, so $2 + 31 + 31 + 30 + 15 = 109$ days. From 15 October to 27 November is $16 + 27 = 43$ more days, so TF-M's release came $109 + 43 = 152$ days after the report.

Both dated cases took longer than 90 days from the first report to the first public fix or advisory: 109 days for M-Step and 154 days for the ESP32 chips. These are a handful of data points, but they explain why researchers report as early as they can: a flaw found a few months before a conference deadline may not be publishable in time.

<Quiz id="q6" />

## CVE identifiers and advisories {#cve}

A **CVE identifier** names one vulnerability so that advisories, patches and papers can refer to the same thing. The identifier has the form CVE-YYYY-NNNN, where the sequence number has four or more digits. The year is the year the identifier was assigned, or the year the vulnerability became public if that came first. This is why the Spectre identifiers carry 2017 although the flaws became public in 2018: they were assigned during the embargo.

Identifiers are assigned by **CVE Numbering Authorities (CNAs)**, organisations authorised by the CVE Program, whose central functions are operated by MITRE. Many large vendors are CNAs for their own products, so in a typical hardware case the vendor assigns the identifier, as Arm did for M-Step. When no CNA covers a product, or a CNA declines, the reporter can go to a **CNA of Last Resort**. A CVE record moves through three states:

1. **Reserved**: the identifier exists, but no details are public. This is the state during an embargo.
2. **Published**: the CNA has filled in the affected products and versions, the weakness, and at least one public reference.
3. **Rejected**: the identifier should not be used, for example because it duplicates another.

A CNA assigns one identifier per vulnerability that can be fixed independently. The three Spectre and Meltdown variants received three identifiers because each needed a different fix: speculation barriers in software for bounds check bypass, microcode and compiler changes for branch target injection, and page-table isolation for rogue data cache load.

The vendor's **advisory** is the public notice. It lists the affected products and versions, the fix or workaround, the CVE identifiers, often a severity score, and credit to the finder. A hardware advisory usually says which microcode or firmware version fixes the problem, and sometimes only that a feature should be turned off. Not every case ends in an advisory: ST chose to rely on its earlier guidance. The [CVE chapter](/hardware-vulnerability-classes-and-cwe#reading-a-cve) shows how to read a hardware CVE record, and why its [severity score](/hardware-vulnerability-classes-and-cwe#cvss) fits hardware poorly.

A **bug bounty** is a payment a vendor offers for valid reports. Bounty programmes are useful, but their terms can restrict when or whether the finder may publish, so a researcher who intends to publish should read the terms before accepting payment, and should not sign an NDA that forbids publication.

## When the vendor goes silent {#silent-vendor}

Some vendors have no process for receiving reports, never answer, or stop answering midway. The CERT guide gives a working rule. The CERT/CC considers a vendor **non-responsive** when the reporter has tried repeatedly to reach it, the vendor has been silent for at least two weeks, and either an agreed embargo date has passed or, with no date agreed, at least six weeks have passed since the vendor's last reply. At that point the reporter may ask a coordinator to step in, or publish, sending the vendor a courtesy copy a few days ahead so that it can prepare. Figure 5 turns the rule into a decision tree.

![A decision tree. Start: has the vendor answered at all? If no, find another contact or ask a coordinator. If yes: is it silent for at least two weeks despite repeated attempts? If no, keep working with the vendor. If yes: has an agreed embargo date passed, or, with no date set, have six weeks passed since its last reply? If no, keep trying and wait. If yes: the vendor is non-responsive; ask a coordinator, or publish with a courtesy copy to the vendor a few days ahead.](figures/silent-vendor.svg)

*Figure 5. When the CERT/CC treats a vendor as non-responsive, and what the reporter may then do.*

Hardware adds two hard cases. When the flaw is in an IP block licensed to many chip makers, the finder may not know who built it into a product, and only the licensor or a coordinator can reach them all. When the flaw is in an open-source processor core, the maintainers are the vendor, but the products that use the core are often unknown, so the maintainers' advisory has to reach downstream users through the project's own channels.

<Quiz id="q7" />

## Research ethics {#ethics}

Disclosure is about the end of a project. Ethics covers the whole of it: which experiments to run, on which systems, with whose data, and what to release.

### The Menlo Report {#menlo}

The **Menlo Report** (2012), written for the US Department of Homeland Security by a working group led by David Dittrich and Erin Kenneally, adapts the 1979 Belmont Report, the founding statement of ethics for research with human subjects, to information and communication technology. It keeps Belmont's three principles and adds a fourth.

- **Respect for persons.** Participation is voluntary and based on informed consent, and people who are affected though not targeted deserve respect too. In hardware research: collect no traces or data from people's devices without their consent.
- **Beneficence.** Do not harm; maximise probable benefits and minimise probable harms, and assess both systematically. In hardware research: run attacks on your own hardware, and hold exploit code until fixes exist.
- **Justice.** Distribute the benefits and burdens of research fairly, and select subjects fairly. In hardware research: notify every affected vendor, small ones included, and not only the largest.
- **Respect for law and public interest.** Do legal due diligence, be transparent about methods and results, and be accountable. In hardware research: test only with permission, and describe in the paper what was done and how harm was limited.

### Applying the principles {#applying-ethics}

**Run experiments on systems you own.** Most hardware attacks can be developed on a board, a chip or a simulator that the researcher owns, and this series goes further and uses only models and toy targets. The M-Step authors state that all their experiments ran on their own hardware in a controlled environment, so no third-party systems or users were affected. Shared infrastructure needs more care. When Ristenpart, Tromer, Shacham and Savage studied cross-VM leaks in a public cloud (ACM CCS 2009), they used virtual machines from one of their own accounts as stand-in victims. A [cache attack](/cache-attack-classes) or a [Rowhammer](/rowhammer-mechanism) test on a shared machine can disturb or crash other tenants, so it needs a design that keeps every victim under the researcher's control.

**People can be subjects without knowing it.** In 2020, researchers at the University of Minnesota submitted deliberately flawed patches to the Linux kernel to study whether reviewers would catch them, without the maintainers' consent. Their paper had been accepted at IEEE S&P 2021; after the kernel community objected and banned contributions from the university in April 2021, the authors withdrew it, stating that the study design had been inappropriate because it ran without the community's consent and approval. The maintainers were human subjects, and the study needed review and consent like any other.

**Ethics review helps, but does not decide.** Studies with human participants go to an institutional review board or ethics committee. The USENIX Security call for papers states that review-board approval is not a substitute for ethical analysis: the authors still have to weigh harms and benefits themselves.

**Artefacts are dual use.** The code that demonstrates an attack also teaches it. Conferences now expect artefacts to be shared, and the usual resolution is timing: M-Step released its framework only after the fixes, as Arm had asked.

**Venues require an ethics statement.** USENIX Security 2026 requires a separate appendix titled "Ethical Considerations" (up to one page) that analyses every stakeholder using the Menlo principles, together with an "Open Science" appendix about artefacts; it expects vulnerabilities to be disclosed as soon as they are found and may reject papers that did not disclose before submission without a convincing reason. IEEE S&P 2026 requires a section titled "Ethics considerations" in every paper, requires vulnerabilities to be disclosed no later than the rebuttal deadline, and asks authors to leave full CVE identifiers out of the submission to keep it anonymous.

**The law varies.** Laws on computer misuse and on circumventing technical protections differ between countries, and a vendor's `security.txt` file grants no permission to test. Before testing anything you do not own, ask your institution's legal or ethics office.

<Quiz id="q8" />

## A last exercise: a flaw in an open core {#last-exercise}

You find that an open-source RISC-V core published on GitHub lets user-mode code read a machine-mode register that holds key material. Several companies are known to use the core in chips, but you do not know which. Your paper is due at a conference in five months. Write a disclosure plan.

> [!SOLUTION] Show solution
> 1. **Confirm and document.** Reproduce the flaw in simulation of the published RTL, on your own copy, and write a report: the repository and commit, the failing access, a small test program as the proof of concept, the impact under a stated threat model, the CWE entry, a suggested fix in the RTL, and the conference deadline.
> 2. **Report privately to the maintainers.** Use the project's security policy or `security.txt` contact if it has one, and not a public issue, which would disclose the flaw immediately.
> 3. **Agree on a date.** Propose an embargo that ends before the conference, about 90 days if the fix is a small RTL change, and agree on how downstream users will be told.
> 4. **Reach the unknown users.** Ask the maintainers to notify the companies they know of. If they cannot, ask a coordinator such as CERT/CC, which has contacts with many more vendors than either of you.
> 5. **Request a CVE identifier** from the CNA that covers the project, or from a CNA of Last Resort, so that downstream advisories can refer to it.
> 6. **Handle silence by the rule.** If the maintainers stop replying, apply the two-week and six-week rule of Figure 5 before publishing, and send a courtesy copy first.
> 7. **Write the ethics section.** State that all experiments ran in simulation on your own copy, describe the disclosure and its dates, and release the test program only after the fix is published.

The [next chapter](/reading-hardware-security-papers) turns from producing research to reading it: how to get the claims, evidence and limits out of a hardware security paper in three passes.

## Sources {#sources}

- CERT Coordination Center, *The CERT Guide to Coordinated Vulnerability Disclosure* and the CERT/CC Vulnerability Disclosure Policy.
- ISO/IEC 29147:2018, *Vulnerability disclosure*, and ISO/IEC 30111:2019, *Vulnerability handling processes*.
- Foudil and Shafranovich, RFC 9116, "A File Format to Aid in Security Vulnerability Disclosure", 2022.
- Google Project Zero, Vulnerability Disclosure Policy.
- Horn, "Reading privileged memory with a side-channel", Google Project Zero, 2018; Linton and Parseghian, "Today's CPU vulnerability: what you need to know", Google Security Blog, 2018.
- Linux kernel documentation, "Embargoed hardware issues".
- The CVE Program, frequently asked questions on CVE identifiers, CNAs and record states.
- Dittrich and Kenneally, "The Menlo Report: Ethical Principles Guiding Information and Communication Technology Research", US Department of Homeland Security, 2012.
- Courk, "Fault Injection Attacks against the ESP32-C3 and ESP32-C6", 2024.
- Rodrigues, Bognar, Pinto and Van Bulck, "M-Step: A Single-Stepping Framework for Side-Channel Analysis on TrustZone-M", USENIX Security 2026.
- Saß, Mitev and Sadeghi, "Oops..! I Glitched It Again! How to Multi-Glitch the Glitching-Protections on ARM TrustZone-M", USENIX Security 2023.
- Ristenpart, Tromer, Shacham and Savage, "Hey, You, Get Off of My Cloud: Exploring Information Leakage in Third-Party Compute Clouds", ACM CCS 2009.
- USENIX Security 2026 and IEEE S&P 2026 calls for papers.
