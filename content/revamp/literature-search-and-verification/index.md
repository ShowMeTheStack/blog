---
title: "Literature Search and Verification: Queries, Systematic Reviews and Checking Every Record"
slug: "literature-search-and-verification"
date: "2026-12-24"
updated: "2026-12-24"
description: "How to search the hardware security literature so that someone else could repeat the search, how to count a systematic review in the PRISMA 2020 flow, and how to check every bibliographic record and every cited claim against a primary source."
tags: [hardware-security, research-skills, literature-review, systematic-review, prisma, search-strings, doi, crossref]
series: "hardware-security"
series_order: 154
teaches: [hws-search-strings, hws-systematic-review-flow, hws-record-verification]
mentions: [hws-three-pass-reading]
prerequisites: [reading-hardware-security-papers]
merged_from: []
---

A literature review is a measurement. It has instruments (the databases and their query interfaces), a procedure (screening in fixed stages) and an error check (comparing each record and each claim with a primary document). If the procedure is written down while it happens, with dates, strings and counts, another person can repeat it and get the same set of papers. If it is not, a sentence such as "no prior work studies cache timing on RISC-V" rests on nothing more than the author's memory.

This chapter covers the three parts in order. It starts with the words and the kinds of review, then the query interfaces and how to build a search string, then the PRISMA 2020 flow with counts from a worked screening table, and ends with checking bibliographic records and cited claims. All the examples use one toy review question: which cache timing attacks and defences have been evaluated on RISC-V cores?

**Prerequisites:** [Reading hardware security papers](/reading-hardware-security-papers) for the [three-pass reading method](/reading-hardware-security-papers#first-pass) and the [claim card](/reading-hardware-security-papers#claim-card), which is what you fill in for each paper that this chapter's search finds.

## Records, reports and three kinds of review {#kinds}

The words matter because the counts depend on them. A review that mixes up "records" and "papers" will report numbers that do not add up.

The PRISMA 2020 statement, a reporting guideline published by Page and 25 co-authors in the BMJ in 2021, defines the terms most reviews now use.

- A **report** is a document that supplies information about a study: a journal article, a conference paper, a preprint, a thesis or a technical report.
- A **record** is the title or abstract (or both) of a report as a database or website indexes it, usually with authors, year, venue and an identifier. One report can have records in several databases. Records that refer to the same report are **duplicates**.
- A **study** is the investigation itself. One study can have several reports, for example an arXiv preprint and the later conference paper.

A **search string** is the exact query text sent to one database. Each record it returns is a **hit**, and the **hit count** is the total the database reports. **Screening** is the decision, first from the title and abstract and then from the full text, whether a report meets **inclusion criteria** that were written down before the search started.

Three forms of review matter in security research.

- A **systematic review** uses explicit, systematic methods to collect and synthesise the studies that address a clearly formulated question (the PRISMA definition). Its methods are reported so that a reader can repeat them.
- A **survey** summarises earlier work on a field. No formal protocol is required, and readers cannot tell what was left out.
- A **systematization of knowledge** (SoK) is a form specific to security venues. The call for papers of IEEE S&P 2025 asks that an SoK evaluate, systematize and contextualize existing knowledge, and names three kinds that suit: a new viewpoint on an established area, compelling evidence that supports or challenges a long-held belief, or a comprehensive new taxonomy. It adds that surveys without such insights are not appropriate. The USENIX Security 2025 call says an SoK goes beyond summarising, identifies gaps and limitations, and may include new experiments that replicate and compare earlier solutions.

A good SoK usually rests on a systematic search, because a taxonomy or a challenged belief is only as good as the set of papers behind it.

**How a systematic review is run.** Kitchenham and Charters wrote widely used guidelines for systematic reviews in computing (EBSE technical report, Keele and Durham, 2007). They divide a review into three phases (Figure 1). Planning identifies the need for the review, states the research questions and writes a **protocol**: the sources, the search strings, the inclusion and exclusion criteria and the data to extract, all fixed before any screening. Conducting runs the protocol: identify research, select primary studies, assess their quality, extract data and synthesise it. Reporting writes it up. They suggest framing the question with the PICOC criteria (population, intervention, comparison, outcome, context). For the toy question, the population is RISC-V cores, the intervention is a cache timing attack or defence, the outcome is a measured result, and the context is hardware or RTL simulation.

![Three boxes stacked from top to bottom and joined by arrows. Planning: need for the review, research questions framed with PICOC, a protocol fixing sources, strings and criteria, the data to extract, and a check of the protocol before use. Conducting: identify research by searching, select primary studies by screening, assess study quality, extract data, synthesise. Reporting: the method, strings and dates, the flow diagram with counts, and the results and limits.](figures/review-stages.svg)

*Figure 1. The three phases of a systematic review in Kitchenham and Charters's guidelines.*

**What PRISMA is for.** PRISMA 2020 is a checklist of 27 items in seven sections, with a flow diagram. It says what a report of a systematic review should contain: the sources and the date each was last searched, the full search strings with filters and limits, the selection process (how many people screened each record and whether they worked independently), the counts from identification to inclusion, and the studies that look eligible but were excluded, with reasons. The statement says plainly that it is not intended to guide how a review is conducted. PRISMA was written for health research, so many items concern effect sizes and risk of bias. A hardware security review usually adopts the search, selection and flow items and leaves out the statistical ones.

<Quiz id="q1" />

## Where to search: the query interfaces {#interfaces}

No single database covers hardware security. The field publishes in IEEE venues (the IEEE Symposium on Security and Privacy, HOST, IEEE journals), ACM venues (CCS, ASPLOS, ISCA, ACM Computing Surveys), USENIX Security, the IACR's CHES conference and its journal TCHES, and on preprint servers. Each source indexes a different part of this.

- **Publisher libraries** (IEEE Xplore, the ACM Digital Library) hold full text and abstracts of their own venues and support Boolean search with field restrictions.
- **arXiv** holds preprints. Security work is mostly in the categories cs.CR and cs.AR. A preprint may differ from the published paper, as the record section below shows.
- **IACR ePrint** holds cryptography preprints, including many side-channel and fault papers.
- **DBLP** is a curated computer-science bibliography. It lists authors and venues cleanly but holds no abstracts, so it is good for checking records and for scanning a venue's proceedings, and weak for topic searches.
- **Crossref** is the registry behind most DOIs. A DOI (digital object identifier) is a permanent name for a document, such as `10.1109/SP.2019.00002`, and the link https://doi.org/ followed by the DOI leads to the publisher's page for it. Crossref's record is the metadata the publisher deposited, which makes it the first place to check a reference.
- **OpenAlex** is an open index of scholarly works whose search covers titles, abstracts, full text where available, and keywords.
- **Google Scholar** finds almost everything, including theses and slides. Gusenbauer and Haddaway (Research Synthesis Methods, 2020) tested 28 academic search systems against the requirements of systematic reviews and found 14 suitable as a principal source. Google Scholar was not among them: it limits a query to 256 characters, shows at most 1,000 results, and gave different results for the same query in their repeatability tests. It remains useful for citation chasing ([snowballing](/reading-hardware-security-papers#surveys)) and for finding a paper whose title you already know.

**Interfaces you can script.** Crossref, OpenAlex and arXiv answer web requests with structured data (JSON or an Atom feed), so a search can be saved as text, rerun and counted. The table lists what each one's documentation says about the features a review needs.

| Service | Query and filter | Count and paging |
|---|---|---|
| Crossref | `query.bibliographic=`, ranked by relevance score; `filter=from-pub-date:...` | `rows=0` returns only the summary with the total; at most 1,000 rows per request, offset up to 10,000, then `cursor` |
| OpenAlex | `search=` with AND, OR, NOT in capitals and quoted phrases; stemming and stop-word removal | `meta.count` is the total; 25 per page by default, at most 100 |
| arXiv | `search_query=` with field prefixes `ti:`, `abs:`, `au:`, `cat:`; AND, OR, ANDNOT; phrases in `%22` | `max_results` 10 by default; at most 30,000 in slices of at most 2,000; a 3-second pause between calls |

Each service has rules that change what a count means.

- Crossref's free-text query ranks records by a relevance score, and its documentation describes no Boolean operators, so a three-word topic query matches a very large number of records. Only the top of its ranked list is worth screening, and its hit count says nothing about the size of the relevant set. Crossref also asks scripts to identify themselves with a `mailto` address, as a parameter or in the User-Agent header, and sends such requests to a separate "polite" pool.
- OpenAlex warns against putting a person's name into `search`, because a surname then matches papers that merely mention or cite the person. Look up the author record and filter works by the author's ID.
- arXiv's manual asks you to fetch specific papers with `id_list` rather than an `id:` search, so that versions are handled correctly.

A hit count is a property of the string, the database and the day. Databases add records daily, so the same string gives a slightly different count next month. Record the date, the exact string and the filters with every count, which is also what PRISMA asks for.

<Quiz id="q2" />

## Building a search string {#search-strings}

A search string turns the review question into something a database can execute. A string that is too narrow misses papers and makes every later "nobody has studied" sentence wrong. One that is too broad buries the relevant papers among thousands of others.

**Concept blocks.** Split the question into concepts, list the synonyms of each, join synonyms with OR inside a block, and join the blocks with AND (Figure 2). Kitchenham and Charters describe exactly this: break the question into its facets, list synonyms, abbreviations and alternative spellings, and combine them with Boolean ANDs and ORs. A recent survey of the area, found as in [surveys and snowballing](/reading-hardware-security-papers#surveys), is a good source of these synonyms. For the toy question there are three blocks: the structure (cache), the threat (side channel, timing, leakage) and the platform (RISC-V and the names of common open cores). Four details decide what a block matches.

- **Phrases** in quotes match the words in order. `"side channel"` will not match a title that only says "channel".
- **Truncation** with `*` matches word endings: `cache*` matches cache, caches and cached. Without it, a title about "partitioned caches" fails a block that asks for `cache`.
- **Field restrictions** decide where the words must appear. Title-only search is precise but misses papers whose title names only the technique, such as "Prime+Probe".
- **NOT** removes records, including relevant ones that happen to contain the excluded word. Use it rarely, and record it.

![The toy question split into three concept blocks stacked vertically with the word AND between them: the structure block (cache star), the threat block (quoted side channel OR timing OR leak star) and the platform block (quoted RISC-V OR BOOM OR Rocket OR RV32 OR RV64). Below them, the assembled string: cache star AND (side channel OR timing OR leak star) AND (RISC-V OR BOOM OR Rocket OR RV32 OR RV64).](figures/query-blocks.svg)

*Figure 2. Building a string from concept blocks: OR inside a block, AND between blocks.*

**Recall and precision.** Two numbers describe how well a string works. Recall is the fraction of the relevant records that the string finds, and precision is the fraction of its hits that are relevant:

$$
\begin{aligned}
\text{recall} &= \frac{\text{relevant hits}}{\text{relevant records}},\\
\text{precision} &= \frac{\text{relevant hits}}{\text{hits}}.
\end{aligned}
$$

In a real search nobody knows all the relevant records, so recall cannot be computed directly. Kitchenham and Charters suggest checking trial strings against a list of primary studies already known to be relevant (from experts, earlier reviews or your own reading). The fraction of that known set a string finds is an estimate of its recall.

The program below makes this concrete on a toy corpus of 20 made-up titles, 8 of which a reader judged relevant. It matches a string the way a simple title search does: lower case, words split at anything that is not a letter or digit (so "RISC-V" becomes the phrase "risc v" and "side-channel" becomes "side channel"), phrases in order, and `*` as truncation.

```python title="search_eval.py"
import re                                      # recall and precision of four search strings
from corpus import CORPUS                      # 20 (title, relevant) pairs, 8 of them relevant

def words(s):                                  # lower case, split at anything but letters and digits
    return re.findall(r"[a-z0-9]+", s.lower())

def has(term, ws):                             # "a b" is a phrase; "leak*" matches leak, leaks, leakage
    t = words(term)
    if term.endswith("*"): return any(w.startswith(t[0]) for w in ws)
    return any(ws[i:i + len(t)] == t for i in range(len(ws)))

def match(query, title):                       # OR inside a block, AND between blocks
    return all(any(has(t, words(title)) for t in block) for block in query)

THREAT, CORE = ["side channel", "timing", "leak*"], ["RISC-V", "BOOM", "Rocket"]
STRINGS = {"S1 two phrases": [["cache timing"], ["RISC-V"]],
           "S2 three blocks": [["cache*"], THREAT, CORE],
           "S3 no core block": [["cache*"], THREAT],
           "S4 S2 + RV32, RV64": [["cache*"], THREAT, CORE + ["RV32", "RV64"]]}
relevant = sum(rel for _, rel in CORPUS)
print(f"{len(CORPUS)} records, {relevant} relevant\nstring              hits  found  recall  precision")
for name, q in STRINGS.items():
    hits = [rel for title, rel in CORPUS if match(q, title)]
    print(f"{name:19} {len(hits):4} {sum(hits):6} {sum(hits) / relevant:7.2f} {sum(hits) / len(hits):10.2f}")
print("missed by S4:", *[t for t, rel in CORPUS if rel and not match(STRINGS["S4 S2 + RV32, RV64"], t)])
```

<details><summary>Full program: the toy corpus</summary>

```python title="corpus.py"
# A toy corpus of 20 made-up titles for one review question: "Which cache timing attacks and
# defences have been evaluated on RISC-V cores?" True marks the 8 a reader judged relevant.
CORPUS = [
    ("Cache timing attacks on a RISC-V BOOM core", True),
    ("Partitioned caches against timing leakage in RISC-V processors", True),
    ("Evaluating cache side-channel defences on the Rocket core", True),
    ("Prime+Probe on an open RISC-V SoC: a cache timing study", True),
    ("Randomised cache mapping for RISC-V: cache timing results", True),
    ("Timing leaks of a shared cache on RV64 cores", True),
    ("Flush+Reload on open-source processors: an empirical study", True),
    ("Cache timing channels in RISC-V microcontrollers", True),
    ("Cache timing attacks on x86 cloud servers", False),
    ("Power side channel analysis of a RISC-V AES coprocessor", False),
    ("A RISC-V cache coherence protocol for many-core chips", False),
    ("Leakage-aware cache design for low-power embedded systems", False),
    ("Reducing cache leakage power in a RISC-V Rocket SoC", False),
    ("Timing closure of the BOOM cache pipeline", False),
    ("Spectre-style transient attacks on Arm cores", False),
    ("Cache side-channel attacks on Arm TrustZone", False),
    ("Fault injection on RISC-V PMP", False),
    ("A survey of cache timing attacks", False),
    ("Formal verification of a RISC-V core", False),
    ("Rowhammer on DDR4 memory", False),
]
```

</details>

```text id="search-out"
20 records, 8 relevant
string              hits  found  recall  precision
S1 two phrases         4      4    0.50       1.00
S2 three blocks        8      6    0.75       0.75
S3 no core block      13      7    0.88       0.54
S4 S2 + RV32, RV64     9      7    0.88       0.78
missed by S4: Flush+Reload on open-source processors: an empirical study
```

Each line teaches something about building strings.

- **S1**, two exact phrases, is perfectly precise and finds only half of the relevant papers. Its recall is $4/8 = 0.50$. Phrase searches like this are good for finding a paper you already know and bad for screening a field.
- **S2**, the three blocks, finds 6 of the 8. Its two false hits show why precision falls as blocks widen: "cache leakage power" uses *leakage* in the circuit sense (leakage current), and "timing closure" is a physical-design term. Both words are correct synonyms for the threat, and screening removes such hits.
- **S3** drops the platform block. It gains five hits, one relevant and four irrelevant, so precision falls to $7/13 \approx 0.54$.
- **S4** adds RV32 and RV64 to the platform block. The paper about "RV64 cores" was missed by S2 only because its title did not spell out RISC-V. Recall rises to $7/8 \approx 0.88$ and precision is $7/9 \approx 0.78$, better than S3 on both counts.

No string finds the Flush+Reload paper, because its title names the attack technique and "open-source processors" instead of a cache or a RISC-V core. Another synonym would also pull in many irrelevant titles. Papers like this are found by searching abstracts as well as titles, and by citation chasing: reading the reference lists of the included papers, the backward [snowballing](/reading-hardware-security-papers#surveys) of the previous chapter. The next section shows where those papers enter the count.

![Grouped bar chart of the four strings. For each string a light bar shows the hit count and a dark bar inside it shows the relevant hits: S1 4 of 4, S2 6 of 8, S3 7 of 13, S4 7 of 9. A dashed line at 8 marks the number of relevant records. Recall and precision are printed under each pair: S1 0.50 and 1.00, S2 0.75 and 0.75, S3 0.88 and 0.54, S4 0.88 and 0.78.](figures/recall-precision.svg)

*Figure 3. Hits and relevant hits of the four strings on the toy corpus. The dashed line marks the 8 relevant records.*

**Problem.** A trial string returns 1,200 hits in a real database. Screening a random sample of 100 of them finds 6 relevant ones. Screening one title takes about 30 seconds. Estimate the precision, the screening time for all hits, and the number of relevant papers you can expect to find.

> [!SOLUTION] Show solution
>
> 1. The sample estimates the precision:
>
>    $$
>    \text{precision} \approx \frac{6}{100} = 0.06.
>    $$
>
> 2. Screening every hit takes
>
>    $$
>    1200 \times 30\ \text{s} = 36000\ \text{s} = 10\ \text{hours}.
>    $$
>
> 3. The expected number of relevant hits is
>
>    $$
>    1200 \times 0.06 = 72.
>    $$
>
> 4. Ten hours of title screening is a normal day and a half of work for a review, so the string is usable. If the count had been 12,000 at the same precision, the string would need another block or a field restriction before screening.

<Quiz id="q3" />

## The PRISMA 2020 flow, counted {#prisma-flow}

The flow diagram is the part of a review that readers check first, because its numbers must add up. It follows the records from the search to the included studies in three stages (Figure 4).

1. **Identification.** Records identified from each database (and from registers, which hardware security rarely has), then records removed before screening: duplicates, records marked ineligible by automation tools, and records removed for other reasons.
2. **Screening.** Records screened by title and abstract, and records excluded. Then the reports sought for retrieval, the reports that could not be retrieved, the reports assessed for eligibility in full text, and the reports excluded, each with a reason.
3. **Included.** The number of studies included and the number of reports of those studies.

A second column, "identification via other methods", counts reports found on websites, from organisations and by citation searching. It goes through the same retrieval and eligibility boxes and joins the first column at the end.

The record, report and study distinction decides what counts as a duplicate. Two databases holding the same conference paper give duplicate records, and one is removed before screening. An arXiv preprint and the later conference paper are two different reports of one study. Both are screened, and the final box counts them once as a study and twice as reports.

**A worked screening table.** The toy review searched IEEE Xplore, the ACM Digital Library, arXiv and DBLP. Each record carries the DOI as its database exports it, so the same DOI appears in different forms: DBLP writes it as a link, and one database writes it in capitals. Two screeners, A and B, read every title and abstract independently and then agreed on a decision. The full table, with made-up DOIs, is in the details below. The program counts every box of the flow from it.

```python title="prisma_flow.py"
from collections import Counter                # the PRISMA 2020 flow, counted from the toy table
from screening import RECORDS, REPORTS, OTHER

def key(doi):                                  # a DOI compares without case and without the resolver
    return doi.lower().removeprefix("https://doi.org/")

unique = sorted({key(doi) for _, doi in RECORDS})
screened = [REPORTS[k] for k in unique]
sought = [r for r in screened if r[2] == "include"]
assessed = [r for r in sought if r[3] != "not retrieved"]
excluded = Counter(r[3] for r in assessed if r[3] != "included")
other_excl = Counter(o for o, _ in OTHER.values() if o != "included")
reports = [r[4] for r in assessed if r[3] == "included"] + [s for o, s in OTHER.values() if o == "included"]

print("records identified   ", len(RECORDS), dict(Counter(src for src, _ in RECORDS)))
print("duplicates removed   ", len(RECORDS) - len(unique))
print("records screened     ", len(screened))
print("records excluded     ", len(screened) - len(sought))
print("reports sought       ", len(sought), "  not retrieved", len(sought) - len(assessed))
print("reports assessed     ", len(assessed), "  excluded", sum(excluded.values()), dict(excluded))
print("citation searching   ", len(OTHER), "  excluded", sum(other_excl.values()), dict(other_excl))
print("included             ", len(reports), "reports of", len(set(reports)), "studies")
```

<details><summary>Full program: the screening table</summary>

```python title="screening.py"
# Toy screening table for the cache-timing review. Every DOI uses the 10.5555 test prefix and is made up.
# RECORDS: what each database exported, one row per record, DOI written as that database writes it.
RECORDS = (
    [("IEEE Xplore", f"10.5555/toy.{n:02}") for n in (1, 2, 3, 4, 6, 7, 8, 11, 12, 13, 22)]
    + [("ACM DL", f"10.5555/toy.{n:02}") for n in (9, 10, 14, 15, 16, 17)]
    + [("ACM DL", "10.5555/TOY.01")]
    + [("arXiv", f"10.5555/toy.{n:02}") for n in (5, 18, 19, 20)]
    + [("DBLP", f"https://doi.org/10.5555/toy.{n:02}") for n in (2, 3, 4, 5, 6, 9, 11, 21)]
)

# One row per unique report: screener A, screener B (1 = include at title/abstract), the agreed
# title/abstract decision, then the full-text outcome and the study the report belongs to.
INC, EXC = "include", "exclude"
REPORTS = {
    "10.5555/toy.01": (1, 1, INC, "included", "S1"),
    "10.5555/toy.02": (1, 1, INC, "included", "S2"),
    "10.5555/toy.03": (1, 1, INC, "included", "S3"),
    "10.5555/toy.04": (1, 1, INC, "included", "S4"),         # conference paper of study S4
    "10.5555/toy.05": (1, 1, INC, "included", "S4"),         # arXiv preprint of the same study
    "10.5555/toy.06": (1, 1, INC, "no RISC-V core", None),
    "10.5555/toy.07": (1, 1, INC, "no RISC-V core", None),
    "10.5555/toy.08": (1, 1, INC, "no evaluation", None),
    "10.5555/toy.09": (1, 0, INC, "not a cache channel", None),
    "10.5555/toy.10": (0, 1, INC, "not retrieved", None),
    "10.5555/toy.11": (1, 0, EXC, None, None),
    "10.5555/toy.12": (0, 1, EXC, None, None),
}
REPORTS.update({f"10.5555/toy.{n:02}": (0, 0, EXC, None, None) for n in range(13, 23)})

# Citation searching (the "other methods" column): reports found in the reference lists of included ones.
OTHER = {
    "10.5555/toy.31": ("included", "S5"),
    "10.5555/toy.32": ("included", "S6"),
    "10.5555/toy.33": ("no RISC-V core", None),
}
```

</details>

```text id="prisma-out"
records identified    30 {'IEEE Xplore': 11, 'ACM DL': 7, 'arXiv': 4, 'DBLP': 8}
duplicates removed    8
records screened      22
records excluded      12
reports sought        10   not retrieved 1
reports assessed      9   excluded 4 {'no RISC-V core': 2, 'no evaluation': 1, 'not a cache channel': 1}
citation searching    3   excluded 1 {'no RISC-V core': 1}
included              7 reports of 6 studies
```

Every box follows from the one before it, and a reader should be able to redo the subtractions:

$$
\begin{aligned}
30 - 8 &= 22 \text{ records screened},\\
22 - 12 &= 10 \text{ reports sought},\\
10 - 1 &= 9 \text{ reports assessed},\\
9 - 4 &= 5 \text{ reports included}.
\end{aligned}
$$

Citation searching adds $3 - 1 = 2$ reports, one of them the Flush+Reload paper that no search string found. That makes $5 + 2 = 7$ reports. The arXiv preprint and the conference paper of study S4 are two of them, so the review includes 6 studies. The duplicates came almost entirely from DBLP: 7 of its 8 records were papers that IEEE Xplore, the ACM Digital Library or arXiv had already returned. DBLP still earns its place in the search as a check that the publisher searches missed nothing in the venues it lists.

![The PRISMA 2020 flow diagram with the toy counts. Identification via databases: 30 records (IEEE Xplore 11, ACM DL 7, arXiv 4, DBLP 8), with 8 duplicates removed in a box to the right. Screening: 22 records screened, 12 excluded; 10 reports sought, 1 not retrieved; 9 reports assessed, 4 excluded with reasons (no RISC-V core 2, no evaluation 1, not a cache channel 1). Identification via other methods: citation searching, 3 reports sought, 0 not retrieved, 3 assessed, 1 excluded (no RISC-V core). Both paths lead to the included box: 6 studies, 7 reports.](figures/prisma-flow.svg)

*Figure 4. The PRISMA 2020 flow of the toy review. Excluded boxes sit to the right of the box they leave.*

<Quiz id="q4" />

**Two screeners and their agreement.** PRISMA asks how many people screened each record and whether they worked independently, because one tired screener can exclude a relevant paper on a misread title. Kitchenham and Charters recommend measuring the agreement of two screeners with Cohen's kappa (Cohen, 1960), documenting its first value, and discussing every disagreement until it is resolved. Raw agreement overstates how well two screeners agree, because two people who both exclude most records agree often by chance. Kappa subtracts the chance agreement:

$$
\kappa = \frac{p_o - p_e}{1 - p_e},
$$

where $p_o$ is the observed fraction of records on which they agree and $p_e$ is the agreement expected if each screener decided at random with their own include rate. The program computes it for the 22 screened records.

```python title="kappa.py"
from collections import Counter                # agreement of two screeners at title/abstract level
from screening import REPORTS

a = [r[0] for r in REPORTS.values()]           # 1 = include, 0 = exclude
b = [r[1] for r in REPORTS.values()]
n = len(a)
print("both include", Counter(zip(a, b))[1, 1], " both exclude", Counter(zip(a, b))[0, 0],
      " A only", Counter(zip(a, b))[1, 0], " B only", Counter(zip(a, b))[0, 1])

p_o = sum(x == y for x, y in zip(a, b)) / n    # observed agreement
pa, pb = sum(a) / n, sum(b) / n                # each screener's include rate
p_e = pa * pb + (1 - pa) * (1 - pb)            # agreement expected by chance
kappa = (p_o - p_e) / (1 - p_e)
print(f"n = {n}  p_o = {p_o:.3f}  p_e = {p_e:.3f}  kappa = {kappa:.3f}")
```

```text id="kappa-out"
both include 8  both exclude 10  A only 2  B only 2
n = 22  p_o = 0.818  p_e = 0.504  kappa = 0.633
```

The screeners agree on $18$ of $22$ records, so $p_o = 18/22 \approx 0.818$. Each includes 10 of the 22, so chance alone gives

$$
p_e = \left(\tfrac{10}{22}\right)^2 + \left(\tfrac{12}{22}\right)^2 = \tfrac{244}{484} \approx 0.504,
$$

and $\kappa = (0.818 - 0.504)/(1 - 0.504) \approx 0.633$. The four disagreements were then discussed: two records went on to full text and two were excluded, which is how the 10 reports sought were reached.

> [!DEEPER] Going deeper
>
> Landis and Koch (Biometrics, 1977) proposed reading kappa between 0.61 and 0.80 as "substantial" agreement and above 0.80 as "almost perfect". These bands were their judgement, and many reviews quote them as if they were a test. Kappa also depends on prevalence: when almost every record is excluded, $p_e$ approaches 1, and a few disagreements on the rare includes give a low kappa even though the screeners agree on nearly everything. Report the two-by-two table of decisions beside kappa so that a reader can see which case applies. For the search itself, the PRISMA-S extension (Rethlefsen and co-authors, Systematic Reviews, 2021) lists what to report about each database, string and filter in more detail than PRISMA 2020.

**Access.** Some reports sit behind paywalls or pages that challenge automated clients. Do not bypass them. Use an open route (the arXiv version, the authors' own page, an institutional repository, or a library request) and record what you actually read: "full text" or "abstract only". A report that cannot be obtained goes into the "not retrieved" box, and a claim taken from an abstract stays at the level of what the abstract says.

<Quiz id="q5" />
<Quiz id="q6" />

## Verifying a bibliographic record {#record-verification}

A reference is a claim that a particular document exists with a particular title, authors, venue and year. Reference managers, copied BibTeX and memory all introduce errors, and a wrong year or venue sends readers to the wrong version of a paper. The check is mechanical.

1. Resolve the DOI and fetch the publisher's record (Crossref's `/works/<doi>` route returns it as JSON).
2. Compare the title (with its subtitle), the authors in order, the venue, the year, the volume, the issue and the pages with your entry.
3. Compare the first page of the PDF you read with the record.
4. Where the record is incomplete or disagrees with the PDF, consult a second independent record: DBLP, PubMed, the publisher's page or the author's repository. For papers without a DOI, such as older USENIX papers, the venue's own page and DBLP are the records.

DOIs are case-insensitive. The DOI Handbook makes two DOI names equal when they differ only in the case of basic Latin letters, so `10.1109/SP.2019.00002` and the lower-case form Crossref returns are the same DOI.

The program below compares a draft bibliography of four entries with their Crossref records, saved as JSON and trimmed to the fields compared. For the year it uses the print date when the record has one, because that is the year that goes with the volume and issue.

```python title="check_record.py"
from saved_records import SAVED                # Crossref records, saved as JSON and trimmed
from my_bib import BIB                         # the draft bibliography under test

def date(rec, field):                          # "2023-09-14", as far as the record knows the date
    parts = rec[field]["date-parts"][0] if field in rec else []
    return "-".join(f"{x:02}" for x in parts) or None

for name, e in BIB.items():
    r = SAVED[e["doi"].lower()]                # DOIs are case-insensitive
    title = ": ".join(r["title"] + r["subtitle"])
    year = int((date(r, "published-print") or date(r, "issued"))[:4])   # the year of the issue
    found = []
    if e["title"].casefold() != title.casefold():
        found.append(f"title is {title!r}")
    if e["authors"] != r["family"]:
        missing = ", ".join(a for a in r["family"] if a not in e["authors"])
        found.append(f"authors: {len(e['authors'])} listed, record has {len(r['family'])}, missing {missing}")
    if e["year"] != year:
        found.append(f"year {e['year']}, record {year} (issued {date(r, 'issued')}, "
                     f"print {date(r, 'published-print')})")
    if e["pages"] != r.get("page"):
        found.append(f"pages {e['pages'] or 'missing'}, record {r.get('page')}")
    for f in found or ["matches the record"]:
        print(f"{name:8} {f}")
```

<details><summary>Full program: the saved records and the draft bibliography</summary>

```python title="saved_records.py"
# Four Crossref records (api.crossref.org/works/<doi>), saved on 24 Dec 2026 and trimmed to the fields
# the check compares. "family" lists the authors' family names in the record's order.
SAVED = {
    "10.1109/sp.2019.00002": {
        "title": ["Spectre Attacks: Exploiting Speculative Execution"], "subtitle": [],
        "container-title": ["2019 IEEE Symposium on Security and Privacy (SP)"],
        "issued": {"date-parts": [[2019, 5]]}, "published-print": {"date-parts": [[2019, 5]]},
        "page": "1-19",
        "family": ["Kocher", "Horn", "Fogh", "Genkin", "Gruss", "Haas", "Hamburg", "Lipp",
                   "Mangard", "Prescher", "Schwarz", "Yarom"]},
    "10.1145/3604906": {
        "title": ["A Survey on Thwarting Memory Corruption in RISC-V"], "subtitle": [],
        "container-title": ["ACM Computing Surveys"],
        "issued": {"date-parts": [[2023, 9, 14]]}, "published-online": {"date-parts": [[2023, 9, 14]]},
        "published-print": {"date-parts": [[2024, 2, 29]]}, "volume": "56", "issue": "2", "page": "1-29",
        "family": ["Brohet", "Regazzoni"]},
    "10.1145/2976749.2978406": {
        "title": ["Drammer"], "subtitle": ["Deterministic Rowhammer Attacks on Mobile Platforms"],
        "container-title": ["Proceedings of the 2016 ACM SIGSAC Conference on Computer and "
                            "Communications Security"],
        "issued": {"date-parts": [[2016, 10, 24]]}, "published-online": {"date-parts": [[2016, 10, 24]]},
        "published-print": {"date-parts": [[2016, 10, 24]]}, "page": "1675-1689",
        "family": ["van der Veen", "Fratantonio", "Lindorfer", "Gruss", "Maurice", "Vigna", "Bos",
                   "Razavi", "Giuffrida"]},
    "10.2307/2529310": {
        "title": ["The Measurement of Observer Agreement for Categorical Data"], "subtitle": [],
        "container-title": ["Biometrics"],
        "issued": {"date-parts": [[1977, 3]]}, "published-print": {"date-parts": [[1977, 3]]},
        "volume": "33", "issue": "1", "page": "159",
        "family": ["Landis", "Koch"]},
}
```

```python title="my_bib.py"
# A draft bibliography as a student might first write it: from memory, from the arXiv page and from
# the year printed by a reference manager.
BIB = {
    "spectre": {"doi": "10.1109/SP.2019.00002", "year": 2018, "pages": None,
                "title": "Spectre Attacks: Exploiting Speculative Execution",
                "authors": ["Kocher", "Genkin", "Gruss", "Haas", "Hamburg", "Lipp", "Mangard",
                            "Prescher", "Schwarz", "Yarom"]},
    "brohet": {"doi": "10.1145/3604906", "year": 2023, "pages": "1-29",
               "title": "A Survey on Thwarting Memory Corruption in RISC-V",
               "authors": ["Brohet", "Regazzoni"]},
    "drammer": {"doi": "10.1145/2976749.2978406", "year": 2016, "pages": "1675-1689",
                "title": "Drammer: Deterministic Rowhammer Attacks on Mobile Platforms",
                "authors": ["van der Veen", "Fratantonio", "Lindorfer", "Gruss", "Maurice", "Vigna",
                            "Bos", "Razavi", "Giuffrida"]},
    "landis": {"doi": "10.2307/2529310", "year": 1977, "pages": "159-174",
               "title": "The Measurement of Observer Agreement for Categorical Data",
               "authors": ["Landis", "Koch"]},
}
```

</details>

```text id="record-out"
spectre  authors: 10 listed, record has 12, missing Horn, Fogh
spectre  year 2018, record 2019 (issued 2019-05, print 2019-05)
spectre  pages missing, record 1-19
brohet   year 2023, record 2024 (issued 2023-09-14, print 2024-02-29)
drammer  matches the record
landis   pages 159-174, record 159
```

The four entries show the four commonest kinds of disagreement.

**A preprint is a different report.** The Spectre paper first appeared on arXiv on 3 January 2018 with 10 authors. The paper in the proceedings of the IEEE Symposium on Security and Privacy, held in May 2019, has 12: Jann Horn and Anders Fogh were added, as second and third authors. The draft took its author list and its year from the arXiv page and then cited the conference DOI. Cite the version you read. If that is the conference paper, use its authors, year and pages; if it is the preprint, cite the arXiv identifier and say it is a preprint.

**Online first and print.** Crossref's `issued` field is the earliest known publication date. For the RISC-V memory-corruption survey by Brohet and Regazzoni in ACM Computing Surveys, that is the online date, 14 September 2023, while the issue (volume 56, issue 2) is dated 29 February 2024. A reference manager that takes `issued` prints 2023 beside a 2024 volume. The rule is to cite the year that goes with the volume and issue, and to mention the online date only if a timeline depends on it. For the same reason, a year that appears inside a DOI string says nothing reliable about the publication year.

**Title and subtitle.** Crossref stores the Drammer paper's title as "Drammer" and the rest as a subtitle. A comparison that ignored the subtitle would report a false mismatch. The program joins the two, as the printed title does, and the entry matches.

**An incomplete record.** The Crossref record of Landis and Koch's paper gives only the first page, 159. PubMed's record of the same paper gives pages 159–174. The second independent record settles it, and the draft entry was right.

Two more checks belong here. A paper can be corrected or retracted after you first read it. Crossref acquired the Retraction Watch database in September 2023 and made it openly available, so a retraction check can be part of the same script. And the bibliography should be checked again just before submission, because preprints acquire published versions while you write.

![A two-part checklist. Top, checking a record: resolve the DOI and fetch the record; compare title with subtitle, authors in order, venue, year with volume and issue, pages; compare the PDF's first page; resolve gaps with a second record such as DBLP or PubMed; check for retractions and corrections. Bottom, checking a claim: find the sentence in the cited text and note its location; check scope, meaning the target, version and conditions of every number; mark abstract-only reads; scope absence claims with sources, strings and dates.](figures/verify-checklist.svg)

*Figure 5. What to check for each record and for each cited claim.*

<Quiz id="q7" />

## Verifying claims and scoping absence {#claims}

A correct reference can still be attached to a wrong sentence. Each cited fact must be checked against the cited text, and the location (section, table or page) noted in your records, so that a co-author can find it in a minute. Two kinds of error are common in security writing.

**A claim stretched beyond its scope.** Suppose a draft says: "In 2014, Yarom and Falkner used Flush+Reload to recover AES keys from OpenSSL." The paper (USENIX Security 2014) attacks the RSA implementation of GnuPG, in the release current at the time, across processes and across virtual machines, and reports recovering on average 96.7% of the bits of the secret key by observing a single signing or decryption round. The corrected sentence names RSA in GnuPG, and when it quotes the 96.7% it keeps the conditions: an average, one signing or decryption round, that GnuPG release. A number copied without its conditions states something the paper did not report.

**An absence claim that has expired.** A draft written today that says "Rowhammer attacks have only been demonstrated on x86 machines" was true once. The Drammer paper (van der Veen and co-authors, ACM CCS 2016) begins by noting that prior work targeted only x86 and that researchers had wondered whether Rowhammer attacks on other architectures such as Arm were even possible. It then demonstrated a deterministic Rowhammer attack on Android phones with Arm processors. A sentence of the form "nobody has shown" is true only as of the date of the search behind it.

An absence claim therefore needs an explicit scope. Write "in the literature we surveyed" instead of "to our knowledge", and state the coverage in one sentence, for example: "Coverage: IEEE Xplore, the ACM Digital Library, arXiv and DBLP, searched on 20 December 2026 with the strings listed in the appendix; Google Scholar was used only for citation chasing." A reader can then judge for themselves whether a paper outside that coverage might exist.

A related trap is the keyword test. Counting how often a term appears in the text of a set of papers is a quick way to find where to look, and a count of zero is only a lead. Papers describe the same idea in different words, as the Flush+Reload title in the toy corpus did. Before a zero becomes a sentence about a gap, read the candidate papers and look for any work that fills the gap from another direction.

> [!DEEPER] Going deeper
>
> Two habits catch most claim errors. First, quote before you paraphrase: copy the source sentence into your notes with its location, then write your own sentence beside it and compare the two for scope words (average, best case, one device, simulated). Second, check the direction of a citation chain. If paper B says "A showed X" and you cite A for X, open A; secondary descriptions often widen or narrow the original claim. A claim that you could only check in an abstract should be cited as what the abstract says, with no detail about the method.

<Quiz id="q8" />

## What to record {#what-to-record}

Everything above only helps if it is written down as you go, in tables with fixed columns. Four tables and one sentence cover a review.

| Record | Columns |
|---|---|
| Search log | date, source, interface, exact string, filters, hit count, number screened |
| Screening table | record identifier, source, normalised DOI, screener A, screener B, agreed decision, full-text outcome and reason, study |
| Extraction table | record pointer, content level (full text or abstract only), target, threat model, method, result, defence |
| Claim ledger | sentence in the draft, cited source, location in the source, verdict, corrected wording |
| Coverage statement | sources, dates and the services left out |

The search log answers the PRISMA questions about sources and strings. The screening table produces the flow diagram and kappa, as the programs above did. The extraction table holds what you learned from each paper in comparable form, much as a [claim card](/reading-hardware-security-papers#claim-card) does for one paper, so that an empty cell (no paper evaluates a defence on a particular core, say) is visible. An empty cell is a candidate gap, and it becomes a sentence only after the checks in the previous section. The claim ledger is the bibliography check applied to sentences.

**A last exercise.** A review reports this flow: 140 records identified, 38 duplicates removed, 102 records screened, 71 excluded, 31 reports sought, 3 not retrieved, 29 reports assessed, 17 excluded with reasons, 12 studies included. Find the error, and say what the authors must report to resolve it.

> [!SOLUTION] Show solution
>
> 1. Check each subtraction in turn:
>
>    $$
>    \begin{aligned}
>    140 - 38 &= 102 \text{ (agrees)},\\
>    102 - 71 &= 31 \text{ (agrees)},\\
>    31 - 3 &= 28 \ne 29.
>    \end{aligned}
>    $$
>
> 2. The flow breaks at retrieval: 31 reports sought and 3 not retrieved leave 28 to assess, but the review reports 29.
> 3. The last step, $29 - 17 = 12$, is consistent with 29 assessed, so the simplest explanation is that 2 reports were not retrieved, and the 3 is a typo. If 28 is the true number assessed, then one later count is also wrong: either 16 reports were excluded, or 11 were included.
> 4. The authors must recount from their screening table and also say whether the 12 are studies or reports. If any included study has two reports, the final box needs both numbers.

The next chapter, [writing and presenting security research](/writing-and-presenting-security-research), turns the search log, the extraction table and the coverage statement into the related-work section and the method section of a paper, and uses the coverage statement to [scope its absence claims](/writing-and-presenting-security-research#overclaiming).
