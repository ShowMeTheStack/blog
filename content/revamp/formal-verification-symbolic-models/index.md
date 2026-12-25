---
title: "Formal Verification of Protocols: Symbolic Models"
slug: "formal-verification-symbolic-models"
date: "2026-12-24"
updated: "2026-12-24"
description: "Why protocol designs need machine-checked analysis, from Lowe's attack on Needham-Schroeder to Heartbleed; the symbolic (Dolev-Yao) and computational models and the bridge between them; and how ProVerif and Tamarin search for attacks."
tags: [cryptography, formal-verification, needham-schroeder, dolev-yao, proverif, tamarin, computational-soundness]
series: "cryptography"
series_order: 79
teaches: [crypto-needham-schroeder-public-key, crypto-lowe-attack, crypto-needham-schroeder-lowe, crypto-attack-trace, crypto-multi-protocol-adversary, crypto-design-code-deployment, crypto-ban-logic, crypto-dolev-yao-deduction, crypto-symbolic-model, crypto-symbolic-vs-computational, crypto-computational-soundness, crypto-abadi-rogaway, crypto-verifier-comparison, crypto-proverif, crypto-applied-pi-calculus, crypto-horn-clause-saturation, crypto-proverif-verdicts, crypto-observational-equivalence, crypto-diff-equivalence, crypto-tamarin, crypto-multiset-rewriting, crypto-tamarin-lemmas, crypto-maude-npa, crypto-scyther, crypto-verifpal, crypto-squirrel, crypto-two-tool-verification]
mentions: [crypto-dolev-yao-network-attacker, crypto-protocol-formal-analysis, crypto-etm-cca-theorem, crypto-mac-then-encrypt-failures, crypto-poodle, crypto-beast, crypto-drown, crypto-logjam, crypto-cross-protocol-attack, crypto-heartbleed, crypto-game-hopping, crypto-ppt-adversary, crypto-advantage, crypto-noise-security-analysis]
prerequisites: [tls-1-3-handshake, combining-encryption-and-authentication, tls-in-practice-and-historical-attacks, security-games, reduction-proofs, the-noise-protocol-framework, hsms-tpms-and-secure-elements]
merged_from: []
---

In a 1977 memo to Peter van Emde Boas, Donald Knuth warned that the code in it might still contain bugs, because he had proved it correct but had never run it. Cryptographic protocols live with the opposite problem. They are run constantly, yet a protocol of three messages can hide a flaw for decades, because the program is tiny and its environment is enormous. The attacker owns the network, opens many sessions in parallel, replays a message from one run inside another, steals a long-term key halfway through and pretends to be either side. Each added run or message multiplies the possible traces, and a person reasoning on paper looks at only a handful of them.

Formal verification replaces that hand enumeration with a proof, preferably one a machine checks. This chapter shows why the field needed it, through three kinds of bug; describes the two models of security that tools are built on; and then shows how the symbolic verifiers ProVerif and Tamarin work. [The next chapter](/computational-proofs-and-verified-implementations) covers computational proofs and verified code.

**Prerequisites:** [the Dolev-Yao network attacker](/tls-1-3-handshake#attacker), [the three ways to combine encryption and a MAC](/combining-encryption-and-authentication#three-orders), [the historical attacks on TLS](/tls-in-practice-and-historical-attacks#attack-names), and [security games](/security-games#game) with [game hopping](/reduction-proofs#game-hopping).

## Needham-Schroeder and Lowe's attack {#needham-schroeder}

In 1978 Roger Needham and Michael Schroeder proposed a way for two parties with key pairs to authenticate each other. The parties, $A$ and $B$, each have a key pair, and each knows the other's public key. The goal is **mutual authentication**: when the run ends, each side should be sure which peer it talked to.

> [!DEFINITION] Notation
> $\{m\}_{K}$ is the public-key encryption of message $m$ under the public key $K$. $K_A$, $K_B$ and $K_E$ are the public keys of $A$, $B$ and $E$. $N_A$ and $N_B$ are fresh random numbers (nonces) chosen by $A$ and $B$. $E(A)$ means the attacker $E$ sending a message while pretending to be $A$.

The protocol has three messages:

$$
\begin{aligned}
1.&\quad A \to B : \{N_A, A\}_{K_B}\\
2.&\quad B \to A : \{N_A, N_B\}_{K_A}\\
3.&\quad A \to B : \{N_B\}_{K_B}
\end{aligned}
$$

The intended reasoning is short. Only $B$ can open message 1, so when $N_A$ comes back in message 2, $A$ concludes that she is talking to $B$. Only $A$ can open message 2, so when $N_B$ comes back in message 3, $B$ concludes that he is talking to $A$. The protocol was widely cited and regarded as correct for 17 years.

In 1995 Gavin Lowe modelled it for FDR, a model checker for the process algebra CSP, and the tool found an attack; a fuller machine-checked treatment, with the fix, followed in 1996. The attacker $E$ is a legitimate user with a key pair of his own, and $A$ willingly starts a run with him. $E$ reuses her messages in a second run with $B$:

$$
\begin{aligned}
1.&\quad A \to E : \{N_A, A\}_{K_E}\\
2.&\quad E(A) \to B : \{N_A, A\}_{K_B}\\
3.&\quad B \to E(A) : \{N_A, N_B\}_{K_A}\\
4.&\quad E \to A : \{N_A, N_B\}_{K_A}\\
5.&\quad A \to E : \{N_B\}_{K_E}\\
6.&\quad E(A) \to B : \{N_B\}_{K_B}
\end{aligned}
$$

![Three lifelines labelled A, E and B. Message 1 goes from A to E, message 2 from E to B with E posing as A, message 3 from B back towards A, caught by E, message 4 from E to A unchanged, message 5 from A to E, and message 6 from E to B, again as A. A's run with E is drawn in blue and E's run with B in orange.](figures/lowe-attack.svg)

*Figure 1. Lowe's attack: two interleaved runs, with $E$ in the middle of both.*

$E$ opens message 1 with his own private key and re-encrypts its contents for $B$. He cannot read $B$'s reply, message 3, but he does not need to: he forwards it to $A$, who sees her own $N_A$ inside and answers as the protocol tells her, encrypting $N_B$ for $E$, her chosen peer. Now $E$ learns $N_B$ and finishes the run with $B$. At the end $B$ believes he has authenticated $A$, $A$ believes she has talked only to $E$, and $E$ knows the nonce $N_B$ that $B$ thinks only $A$ has.

The flaw is in message 2. $B$ produces it for $A$, but nothing inside ties it to $B$, so $E$ can pass it on unchanged. Lowe's fix adds the responder's name, giving the **Needham-Schroeder-Lowe** protocol (NSL):

$$
2'.\quad B \to A : \{N_A, N_B, B\}_{K_A}
$$

In the attack, $A$ would now find $B$'s name in a reply to a run she started with $E$, and she would stop.

Needham and Schroeder were careful designers. What nobody tried was routing two runs through one dishonest party who is also a legitimate user. A model checker does not need that idea, because it explores every interleaving the model allows and returns an **attack trace**: a concrete run that violates the stated goal. Lowe's result is still the standard example of a tool finding what years of expert reading missed, and it persuaded much of the field that automated analysis is worth its cost.

<Quiz id="q1" />

## Generic composition and cross-protocol attacks {#composition}

The second kind of bug was found with pen-and-paper proofs. In 2000 Mihir Bellare and Chanathip Namprempre studied the [three orders](/combining-encryption-and-authentication#three-orders) in which a cipher and a MAC can be combined. Of these, Encrypt-then-MAC alone is secure for every IND-CPA cipher and every strongly unforgeable MAC; the other two orders fail for some specially built primitives, even though each part is secure alone. Hugo Krawczyk showed in 2001 that MAC-then-Encrypt, the order SSL used, is secure for particular modes such as CBC and counter-style stream encryption, but not in general.

SSL and TLS up to version 1.2 used MAC-then-Encrypt for their CBC suites, and the consequences arrived over the next decade: the padding-oracle attacks Lucky Thirteen in 2013 (through timing) and POODLE in 2014 (on SSL 3.0), next to the separate predictable-IV attack BEAST of 2011. TLS 1.3, specified in RFC 8446 and since July 2026 in RFC 9846, removed CBC and kept only AEAD suites. The weakness came to light when the security goal was written as a game and the construction as algorithms. Reading the SSL specification carefully had not revealed it.

> [!DEEPER] Going deeper
> The exact statement matters. With an IND-CPA cipher and a strongly unforgeable (SUF-CMA) MAC, Encrypt-then-MAC gives IND-CCA security and ciphertext integrity. With a MAC that is only weakly unforgeable, it still gives plaintext integrity, but an attacker might produce a new valid tag for an old message, which breaks ciphertext integrity. The [Encrypt-then-MAC theorem](/combining-encryption-and-authentication#etm-theorem) has the proof.

A third lesson concerns keys shared across protocols. TLS lets one server certificate and its private key serve many protocol versions and cipher suites. DROWN (2016) used servers that still offered SSLv2 with the same RSA key as their TLS endpoints, or shared the key with a server that did: SSLv2's flawed handling of RSA decryption acts as a Bleichenbacher-style padding oracle that decrypts recorded TLS sessions. Logjam (2015) downgraded connections to export-grade Diffie-Hellman with 512-bit groups and exploited the fact that most servers used a few common primes, so one precomputation per prime broke many connections. Both attacks need a **multi-protocol adversary** who talks to the same key through two protocols. A proof about one protocol in isolation never sees that adversary; [the TLS chapter](/tls-in-practice-and-historical-attacks#drown) has the details of both attacks.

## Heartbleed, goto fail and the three layers {#three-layers}

Two famous bugs of 2014 look like protocol failures and are not. [Heartbleed](/tls-in-practice-and-historical-attacks#heartbleed) (CVE-2014-0160) was a missing bounds check in OpenSSL's handler for the TLS heartbeat extension. The request carries a 16-bit length field, and the server echoed back as many bytes as the field claimed, up to $2^{16} - 1 = 65535$ bytes of its own memory per request, about 64 KiB, which could include private keys. The extension was fine; its C code was wrong.

Apple's goto fail (CVE-2014-1266) sat in the code that checked the server's signature on the ServerKeyExchange message. A duplicated line `goto fail;` always jumped to the exit with the error variable still zero, which meant success. The jump skipped the final hash and the signature verification call, so for the affected Diffie-Hellman suites the signature was never checked at all.

Neither bug is visible to a symbolic or computational protocol model, because both kinds of model assume that the code implements the protocol faithfully. What catches them is verification of the code itself: memory safety plus a proof that the parser and state machine refine a specification, as in Project Everest's EverParse parsers and its verified TLS implementation miTLS. A verified primitive library such as HACL* does not cover a heartbeat handler. Protocol verification and implementation verification therefore see different bug classes, and a third layer sits under both.

![Three stacked bands. Design asks whether the protocol meets its goal, uses symbolic and computational verifiers, and has Lowe's attack and MAC-then-encrypt as its bugs. Code asks whether the code does what the design says, uses verified parsers and libraries, and has Heartbleed and goto fail. Deployment asks whether the system runs the way it was analysed, uses configuration review and key separation, and has DROWN's shared RSA key.](figures/three-layers.svg)

*Figure 2. Three questions, three toolsets.*

Protocol verification checks that the design meets its goal. Implementation verification checks that the code matches the design. Engineering practice checks that the deployment matches the code. This chapter is about the first layer.

<Quiz id="q2" />

## Belief logic and the Dolev-Yao model {#dolev-yao}

Two traditions grew up for analysing protocols, with different vocabularies, proofs, tools and communities. The symbolic tradition includes an early logic-based approach, the **BAN logic** of Michael Burrows, Martín Abadi and Roger Needham (1989). It turns each protocol step into an idealised formula and derives beliefs such as "$A$ believes that $B$ recently said $N$". BAN found real flaws and established that protocol claims can be checked by manipulating symbols. But under natural idealisations it accepts the flawed Needham-Schroeder protocol, because it reasons about what honest parties believe rather than about every trace an attacker can produce. That blind spot pushed the field towards trace-based models.

The trace-based symbolic model that the field moved to goes back to Danny Dolev and Andrew Yao (1983). Messages are **terms** built from names, keys and function symbols, and a term such as $\{m\}_K$ is opaque: the attacker can open it if and only if he holds the matching private key. There is no probability, no security parameter and no running-time bound. What the attacker can do is fixed by a short list of deduction rules over the set $S$ of terms he knows. Pairing and projection:

$$
\frac{m_1 \quad m_2}{\langle m_1, m_2 \rangle}
\qquad
\frac{\langle m_1, m_2 \rangle}{m_1 \quad m_2}
$$

Encryption, and decryption with the private key $K^{-1}$:

$$
\frac{m \quad K}{\{m\}_K}
\qquad
\frac{\{m\}_K \quad K^{-1}}{m}
$$

Signing, checking with the public key, and hashing:

$$
\frac{m \quad sk}{\mathsf{sig}_{sk}(m)}
\qquad
\frac{\mathsf{sig}_{sk}(m) \quad pk}{m}
\qquad
\frac{m}{H(m)}
$$

Nothing else is allowed. There is no partial decryption, no related-key trick, no recovery of a key from ciphertexts and no hash collision, and $H(m)$ can be obtained only from $m$. Checking a signature yields the message, as ProVerif's `checksign` does; a scheme that does not recover the message is modelled as the signature paired with the message.

The model is pessimistic about the network and optimistic about cryptography. The attacker reads, changes, blocks, injects and replays every message, but every primitive is perfect. The payoff is that security becomes a question about rewriting terms, which a program can answer.

A small program shows how. The attacker's knowledge is a set of terms, and analysis closes it under the rules that take terms apart. A second function, `derivable`, then asks whether a goal term can be built from the result with the construction rules. These programs are toys written for learning; real analyses use the verifiers later in this chapter.

```python title="dy.py"
# dy.py: a toy Dolev-Yao attacker, written for learning (real analyses use ProVerif or Tamarin).
# Terms: atoms are strings such as "NA" or "skE"; compound terms are tuples:
#   ("pair", a, b)   ("enc", m, "pkX")   ("sig", m, "skX")   ("h", m)


def analyse(known):
    """Close a set of terms under the rules that take terms apart."""
    K = set(known)
    while True:
        new = set()
        for t in K:
            if not isinstance(t, tuple):
                continue
            if t[0] == "pair":                                # projection
                new |= {t[1], t[2]}
            elif t[0] == "enc" and "sk" + t[2][2:] in K:       # decryption needs skX
                new.add(t[1])
            elif t[0] == "sig" and "pk" + t[2][2:] in K:       # checking recovers m
                new.add(t[1])
        if new <= K:
            return K
        K |= new
```

The example protocol has one message, $A \to B : \mathsf{sig}_{sk_A}(\{N\}_{pk_B})$. The attacker $E$ sees it on the wire and knows every public key, every name and his own private key.

```text output-of="dy"
wire term: sig_skA({N}pkB)
learned by analysis: ['{N}pkB']
N derivable: False
N derivable if skB leaks: True
E can sign the ciphertext itself: True
```

Checking the signature with $pk_A$ gives $\{N\}_{pk_B}$, which stays opaque because $E$ lacks $sk_B$, so $N$ stays secret. The last line is a warning about authentication: $E$ can strip $A$'s signature and sign the same ciphertext himself, so $B$ cannot tell from this message alone who chose $N$.

<details><summary>Full program: the attacker's deductions</summary>

```python title="dy-full.py"
# dy.py: a toy Dolev-Yao attacker, written for learning (real analyses use ProVerif or Tamarin).
# Terms: atoms are strings such as "NA" or "skE"; compound terms are tuples:
#   ("pair", a, b)   ("enc", m, "pkX")   ("sig", m, "skX")   ("h", m)


def analyse(known):
    """Close a set of terms under the rules that take terms apart."""
    K = set(known)
    while True:
        new = set()
        for t in K:
            if not isinstance(t, tuple):
                continue
            if t[0] == "pair":                                # projection
                new |= {t[1], t[2]}
            elif t[0] == "enc" and "sk" + t[2][2:] in K:       # decryption needs skX
                new.add(t[1])
            elif t[0] == "sig" and "pk" + t[2][2:] in K:       # checking recovers m
                new.add(t[1])
        if new <= K:
            return K
        K |= new


def derivable(t, K):
    """Can the attacker build t from an analysed set K?"""
    if t in K:
        return True
    if isinstance(t, tuple):
        if t[0] == "pair":
            return derivable(t[1], K) and derivable(t[2], K)
        if t[0] in ("enc", "sig"):                             # needs the key itself
            return t[2] in K and derivable(t[1], K)
        if t[0] == "h":                                        # hash only from m
            return derivable(t[1], K)
    return False


def show(t):
    """Print a term in the chapter's notation."""
    if not isinstance(t, tuple):
        return t
    if t[0] == "pair":
        return show(t[1]) + ", " + show(t[2])
    if t[0] == "enc":
        return "{" + show(t[1]) + "}" + t[2]
    return t[0] + "_" + t[2] + "(" + show(t[1]) + ")" if t[0] == "sig" else "h(" + show(t[1]) + ")"


if __name__ == "__main__":
    wire = ("sig", ("enc", "N", "pkB"), "skA")                 # A -> B: sig_skA({N}pkB)
    start = {wire, "A", "B", "E", "pkA", "pkB", "pkE", "skE"}
    K = analyse(start)
    print("wire term:", show(wire))
    print("learned by analysis:", sorted(show(t) for t in K - start))
    print("N derivable:", derivable("N", K))
    print("N derivable if skB leaks:", derivable("N", analyse(start | {"skB"})))
    print("E can sign the ciphertext itself:", derivable(("sig", ("enc", "N", "pkB"), "skE"), K))
```

</details>

A computational proof of the same protocol would have to establish what the symbolic analysis simply assumes: that the encryption is IND-CCA secure, that the signature is EUF-CMA secure, that the two compose, and that no malleability of one interacts with the other.

<Quiz id="q3" />

## A toy model checker finds Lowe's attack {#toy-checker}

With the deduction rules in hand, a model checker is a search. A state holds the attacker's knowledge and how far each honest role has got. A step is either an honest party sending its next message, or the attacker delivering any message he can derive that the receiver will accept. The search below explores, breadth first, every interleaving of one run of $A$ (whose peer the attacker chooses, $B$ or $E$) and one run of $B$, and stops at a state where $B$ has finished believing he talked to $A$ although $A$ never ran with $B$.

```python id="ns-search-core"
def attack(state):
    K, a, b = state                           # B finished believing it ran with A,
    return b[0] == 2 and b[1] == "A" and a[1] != "B"   # but A never ran with B


def search(lowe, a3=False):
    first = (START, (0, None), (0, None))
    queue, seen = deque([(first, [])]), {first}
    while queue:
        state, trace = queue.popleft()
        if attack(state):
            return trace, state, len(seen)
        for msgs, nxt in steps(state, lowe, a3):
            if nxt not in seen:
                seen.add(nxt)
                queue.append((nxt, trace + msgs))
    return None, None, len(seen)
```

```text output-of="ns_search"
NS: attack found, 376 states visited
  1. A -> E: {NA, A}pkE
  2. E(A) -> B: {NA, A}pkB
  3. B -> A: {NA, NB}pkA
  4. E -> A: {NA, NB}pkA
  5. A -> E: {NB}pkE
  6. E(A) -> B: {NB}pkB
  E knows NB: True
NSL: no attack in 374 reachable states
```

The program rediscovers Lowe's six messages without being told about them. With $B$'s name in message 2 it visits every one of the 374 reachable states and finds no attack. That result holds only for one run of each role. ProVerif and Tamarin prove properties for an unbounded number of sessions, which no enumeration can do.

<details><summary>Full program: the search over interleavings</summary>

```python title="ns_search.py"
# ns_search.py: a toy model checker for Needham-Schroeder and Lowe's fix, for learning only.
# One session of the initiator A (peer chosen by the attacker: B or E), one session of the
# responder B, and a Dolev-Yao attacker E who owns the network. Breadth-first search over
# every interleaving and every message E can build from what it knows.
from collections import deque
from dy import analyse, derivable, show

NAMES = ("A", "B", "E")
START = frozenset({"A", "B", "E", "pkA", "pkB", "pkE", "skE"})


def enc(m, x):
    return ("enc", m, "pk" + x)


def pair(*ts):
    return ts[0] if len(ts) == 1 else ("pair", ts[0], pair(*ts[1:]))


def close(K, m):
    return frozenset(analyse(K | {m}))


def candidates(K, ok):
    """Messages E can deliver that pass the receiver's check `ok`."""
    atoms = sorted(t for t in K if isinstance(t, str))
    built = [enc(pair(x, y), r) for x in atoms for y in atoms for r in "AB"]
    built += [enc(pair(x, y, z), r) for x in atoms for y in atoms for z in NAMES for r in "AB"]
    built += [enc(x, r) for x in atoms for r in "AB"]
    pool = sorted(set(t for t in K if isinstance(t, tuple)) | set(built), key=repr)
    return [m for m in pool if ok(m) and derivable(m, K)]


def steps(state, lowe, a3):
    # lowe: B names itself in message 2; a3: A names itself in message 3
    K, a, b = state                           # a, b: (phase, peer)
    if a[0] == 0:                             # A starts a session with B or with E
        for p in "BE":
            m = enc(pair("NA", "A"), p)
            yield [f"A -> {p}: {show(m)}"], (close(K, m), (1, p), b)
    if b[0] == 0:                             # B answers any first message {x, Y}pkB
        for m in candidates(K, lambda m: m[2] == "pkB" and m[1][0] == "pair"
                            and m[1][2] in NAMES):
            x, y = m[1][1], m[1][2]
            r = enc(pair(x, "NB", "B") if lowe else pair(x, "NB"), y)
            who = "E" if y == "E" else f"E({y})"
            yield [f"{who} -> B: {show(m)}", f"B -> {y}: {show(r)}"], (close(K, r), a, (1, y))
    if a[0] == 1:                             # A checks message 2, answers with the nonce
        p = a[1]

        def ok(m):
            body = m[1] if m[2] == "pkA" else None
            if not (isinstance(body, tuple) and body[0] == "pair" and body[1] == "NA"):
                return False
            rest = body[2]
            if lowe:
                return isinstance(rest, tuple) and rest[0] == "pair" and rest[2] == p
            return not isinstance(rest, tuple)
        for m in candidates(K, ok):
            nb = m[1][2][1] if lowe else m[1][2]
            r = enc(pair(nb, "A") if a3 else nb, p)
            yield [f"E -> A: {show(m)}", f"A -> {p}: {show(r)}"], (close(K, r), (2, p), b)
    if b[0] == 1:                             # B accepts message 3 and finishes
        m3 = enc(pair("NB", b[1]) if a3 else "NB", "B")
        if derivable(m3, K):
            who = "E" if b[1] == "E" else f"E({b[1]})"
            yield [f"{who} -> B: {show(m3)}"], (K, a, (2, b[1]))


def attack(state):
    K, a, b = state                           # B finished believing it ran with A,
    return b[0] == 2 and b[1] == "A" and a[1] != "B"   # but A never ran with B


def search(lowe, a3=False):
    first = (START, (0, None), (0, None))
    queue, seen = deque([(first, [])]), {first}
    while queue:
        state, trace = queue.popleft()
        if attack(state):
            return trace, state, len(seen)
        for msgs, nxt in steps(state, lowe, a3):
            if nxt not in seen:
                seen.add(nxt)
                queue.append((nxt, trace + msgs))
    return None, None, len(seen)


def report(name, lowe, a3=False):
    trace, state, n = search(lowe, a3)
    if trace is None:
        print(f"{name}: no attack in {n} reachable states")
        return
    print(f"{name}: attack found, {n} states visited")
    for i, line in enumerate(trace, 1):
        print(f"  {i}. {line}")
    print("  E knows NB:", "NB" in state[0])


if __name__ == "__main__":
    report("NS", lowe=False)
    report("NSL", lowe=True)
```

</details>

## The computational model and sequences of games {#computational}

The second tradition is the one the [security-games chapter](/security-games#game) built. The adversary is any probabilistic polynomial-time algorithm. Messages are bit strings, keys are drawn uniformly from $\{0,1\}^\lambda$ for a security parameter $\lambda$, and the adversary wins if it can tell a real system from an ideal one with probability that is not negligible in $\lambda$. Ciphers can be broken with small probability, hashes collide and attacks may be probabilistic, so the model is closer to reality. The price is that proofs are long, written by hand and hard to automate.

Most such proofs are a **sequence of games**, a method that Victor Shoup (2004) and Mihir Bellare with Phillip Rogaway systematised. Game $G_0$ is the real attack. Each step to $G_{i+1}$ changes one component, for instance replacing a PRF's output by random bits, and costs at most a gap $\epsilon_i$, the most the attacker's winning probability can change. In the last game $G_n$ the attacker's view is independent of the secret, so it wins with probability exactly $\tfrac12$. Adding up the steps,

$$
\mathrm{Adv} = \left| \Pr[\text{win in } G_0] - \tfrac12 \right| \le \sum_{i} \epsilon_i .
$$

Take three hops with gaps $\epsilon_1 = 2^{-64}$ and $\epsilon_2 = \epsilon_3 = 2^{-100}$. The bound is about $5.42 \times 10^{-20}$, and the largest gap sets it almost alone: the two small gaps together add less than one part in $10^{10}$ of the total.

![Two columns joined by a bridge. The symbolic column says messages are terms, primitives are perfect black boxes, the attacker applies deduction rules, the result is an attack trace or a proof, and its tools are ProVerif and Tamarin. The computational column says messages are bit strings, primitives break with small probability, the attacker is any efficient randomised algorithm, the result is a bound on the advantage, and its tools are CryptoVerif and EasyCrypt. The bridge is labelled computational soundness.](figures/two-models.svg)

*Figure 3. The two models of protocol security and the bridge between them.*

<Quiz id="q4" />

## When symbolic proofs carry over {#soundness}

A symbolic proof does not in general imply computational security. Michael Backes and Birgit Pfitzmann, among others, gave protocols that are secure symbolically and insecure with real primitives, and the standard examples involve hash functions. In the symbolic model $H$ is a free function symbol, so $H(m_1) = H(m_2)$ only when $m_1 = m_2$. A real hash has collisions, length extension and related-input behaviour. A protocol that relies on "different messages have different hashes" passes the symbolic analysis and breaks as soon as one collision is found.

The program below makes the gap concrete with a deliberately short 16-bit tag, the first two bytes of SHA-256. It hashes order numbers until two share a tag, and compares the result with the birthday estimate $\sqrt{\pi/2 \cdot 2^{16}}$.

```python title="collide.py"
# collide.py: the symbolic model treats h as one-to-one; a real hash cut to 16 bits is not.
# For learning only: the collision search runs on a deliberately short tag.
import hashlib
import math

# FIPS 180-2 example: SHA-256("abc") starts ba7816bf
assert hashlib.sha256(b"abc").hexdigest().startswith("ba7816bf")

first = {}
for i in range(1, 100000):
    tag = hashlib.sha256(f"order-{i}".encode()).digest()[:2]    # 16-bit tag
    if tag in first:
        j = first[tag]
        break
    first[tag] = i

print(f"real: order-{j} and order-{i} share the tag {tag.hex()}")
print("messages hashed:", i)
print("birthday estimate:", round(math.sqrt(math.pi / 2 * 2**16)))
same = ("h", f"order-{j}") == ("h", f"order-{i}")             # two terms
print(f"symbolic: h(order-{j}) = h(order-{i}) is {same}")
```

```text output-of="collide"
real: order-57 and order-230 share the tag b38e
messages hashed: 230
birthday estimate: 321
symbolic: h(order-57) = h(order-230) is False
```

With the full 256-bit output a collision costs about $2^{128}$ hash evaluations, so a computational proof charges the protocol a tiny collision probability, while the symbolic proof charges nothing at any length.

**Computational soundness** theorems close the gap for particular cases: they state that symbolic security implies computational security under assumptions on the primitives. The first, by Martín Abadi and Phillip Rogaway (conference version 2000, journal 2002), covers expressions built from symmetric encryption and pairing only, against a passive eavesdropper: if two expressions are symbolically equivalent, their bit-string versions are computationally indistinguishable, provided the encryption is **type-0 secure** and no key encrypts itself directly or through a chain of other keys.

> [!DEEPER] Going deeper
> Type-0 security is a strong notion for symmetric encryption: a ciphertext hides the message, its length, which key was used and whether two ciphertexts share a key or a plaintext. The acyclicity condition rules out key cycles such as $\{k\}_k$ or the pair $\{k_1\}_{k_2}, \{k_2\}_{k_1}$, for which ordinary security definitions say nothing. The theorem excludes hashing, signatures, XOR, equality tests on ciphertexts and active attackers. Véronique Cortier and Bogdan Warinschi (2005) extended soundness to more primitives and weaker assumptions, but each new primitive (XOR, exponentiation, bilinear pairings, random-oracle hashes) needs its own soundness theorem, and some have no satisfactory one.

In practice the two models divide the work. Symbolic tools check the protocol logic (message order, freshness and the binding of identities) almost automatically. Computational proofs deal with the mathematics of the primitives, their algebra and their probabilities, at much greater effort. Major efforts such as the analyses of TLS 1.3 use both, in separate tools, as independent witnesses.

<Quiz id="q5" />

## The four main verifiers {#verifiers}

Two symbolic tools dominate practice, ProVerif and Tamarin, with older tools such as Maude-NPA and Scyther beside them. CryptoVerif and EasyCrypt work in the computational model and belong to the next chapter; they appear here for comparison.

| Tool | Model | Automation | State | Best at |
|---|---|---|---|---|
| ProVerif | symbolic | push-button | poor | equivalence properties |
| Tamarin | symbolic | push-button, optional lemmas | built in | stateful designs, Diffie-Hellman |
| CryptoVerif | computational | partial, may want hints | restricted | explicit probability bounds |
| EasyCrypt | computational | user-driven | unrestricted | any game-based argument |

## ProVerif: applied pi and Horn clauses {#proverif}

Bruno Blanchet released ProVerif in 2001. Its input is a protocol in the **applied pi calculus**, a process language in which cryptographic primitives are function symbols with equations or reduction rules, and the attacker is an arbitrary context running in parallel with the processes. `!P` means unboundedly many copies of process $P$.

ProVerif translates the processes into **Horn clauses**, rules of the form $F_1 \wedge \dots \wedge F_n \Rightarrow F$ that read "if the attacker has these facts, he also has that one". It then saturates the clause set, combining clauses until no new useful clause appears, and decides whether a fact such as `attacker(secret)` is derivable. This is mostly automatic, handles an unbounded number of sessions, and also proves equivalence properties.

A small model shows the shape. $A$ sends a secret inside an encryption for $B$, and the query asks whether the attacker can learn it.

```proverif title="nonce.pv"
type skey.
type pkey.
fun pk(skey): pkey.
fun aenc(bitstring, pkey): bitstring.
reduc forall m: bitstring, k: skey; adec(aenc(m, pk(k)), k) = m.

free c: channel.
free secret: bitstring [private].
query attacker(secret).

let A(pkB: pkey) =
  new n: bitstring;
  out(c, aenc((n, secret), pkB)).

let B(skB: skey) =
  in(c, x: bitstring);
  let (n2: bitstring, s: bitstring) = adec(x, skB) in 0.

process
  new skA: skey; new skB: skey;
  out(c, pk(skA)); out(c, pk(skB));
  ( !A(pk(skB)) | !B(skB) )
```

The attacker receives both public keys on the public channel `c` but never `skB`, and the reduction for `adec` fires only with `skB`. So `attacker(secret)` is not derivable and ProVerif reports the query true: the secret is safe in any number of parallel runs of $A$ and $B$.

![A vertical flow. A protocol in the applied pi calculus, plus a query, becomes Horn clauses describing what the attacker can derive, which go through saturation. Three arrows lead to three verdicts: true, meaning the secret is not derivable; false, meaning an attack trace is printed; and cannot be proved, meaning the abstraction was too coarse.](figures/proverif-pipeline.svg)

*Figure 4. ProVerif's route from a model to one of three verdicts.*

ProVerif gives one of three verdicts. **True** means the property holds. **False** comes with an attack trace. **Cannot be proved** means the Horn-clause abstraction was too coarse to decide, which is neither a proof nor an attack.

Goals such as anonymity, unlinkability or the secrecy of a vote are stated as **observational equivalence**: no attacker context can tell two processes apart. ProVerif actually proves a stronger relation, **diff-equivalence**: the two processes differ only in some terms, written with `diff`, and must reduce in lockstep. Every diff-equivalent pair is also observationally equivalent, so a property ProVerif proves does hold. The converse fails: ProVerif may report an attack on two processes that are genuinely equivalent, so an equivalence attack needs a manual check.

ProVerif's weakness is global state. The Horn-clause abstraction forgets the order in which state changes, so counters, revocation lists and databases are awkward to model and may cause failures or spurious attacks. StatVerif (2011) and GSVerif (2018) extend it for state.

<Quiz id="q6" />

## Tamarin: multiset rewriting {#tamarin}

Tamarin was developed at ETH Zurich by Simon Meier and Benedikt Schmidt with Cas Cremers and David Basin, and presented at CAV 2013, building on work on Diffie-Hellman protocols at CSF 2012. A model is a set of **multiset rewriting rules** $L \xrightarrow{a} R$: when the facts $L$ are present, the rule consumes them, produces the facts $R$ and appends the action $a$ to the trace. Facts persist until a rule consumes them, and facts marked with `!` are never consumed, so protocol state is first-class. Built-in facts handle freshness and the network: `Fr(~x)` supplies a fresh value $x$, `Out(t)` sends a term, which gives the attacker the fact `K(t)`, and `In(t)` receives one the attacker can produce. Properties are **trace properties**, formulas over the actions in a trace in a guarded fragment of first-order logic, where `@ #i` places an action at timepoint $i$.

```tamarin title="dh_sketch.spthy"
theory DH_Sketch
begin

builtins: diffie-hellman

rule Init_Send:
    [ Fr(~x) ]
  --[ Init(~x) ]->
    [ St_Init(~x), Out('g'^~x) ]

lemma secrecy:
  "All k #i. Secret(k) @ #i ==> not (Ex #j. K(k) @ #j)"

end
```

The rule takes a fresh exponent $x$, records the action `Init(~x)`, stores the local state `St_Init(~x)` for the initiator's next step and publishes $g^x$. The lemma says that whenever an action `Secret(k)` happens, the attacker never knows $k$. Tamarin proves it by a backward search: it asks which rules could have produced `K(k)` and splits into cases until each one is impossible or forms an attack. In this sketch no rule emits `Secret`, so the lemma would hold for an empty reason. A full model adds the responder's rule that computes the shared key and records `Secret(k)`, and also an exists-trace lemma showing that the honest run can complete.

Tamarin is not always automatic. Large protocols can need dozens of user-supplied **helping lemmas**, and finding them is a skill; an interactive interface lets the user choose the next case. The usual rule of thumb is ProVerif for small protocols, where it is faster and easier, and Tamarin for industrial stateful ones.

Its case studies include TLS 1.3 (2016 and 2017), the authentication protocol of 5G (2018), the Noise framework (2020, covering revision 34 of the specification) and EMV payment cards (2021). In the EMV work, Basin, Ralf Sasse and Jorge Toro-Pozo found a PIN bypass for contactless Visa cards. In offline transactions the terminal cannot check the card's cryptogram, and the card's statement about cardholder verification is not authenticated, so a man in the middle tells the terminal that the cardholder already verified on her own device, and no PIN is requested.

<Quiz id="q7" />

## Maude-NPA, Scyther, Verifpal, Squirrel and two-tool practice {#other-tools}

**Maude-NPA**, a joint project of the Naval Research Laboratory of the US Navy and the group behind the Maude system for rewriting logic, succeeds Catherine Meadows's NRL Protocol Analyzer. It uses narrowing modulo equational theories, which makes it strong for XOR, exponentiation and abelian groups, properties that ProVerif and Tamarin handle with special extensions. Its models are long.

**Scyther**, by Cas Cremers (2008), is fully automatic, handles unbounded sessions and is very fast, taking seconds where other tools take minutes or hours. Its input language is restricted, it cannot express equivalence properties or arbitrary state, and it is a good tool for a first exploration.

**Verifpal**, by Nadim Kobeissi and colleagues (2019), reads a description close to a protocol narration. It is popular for teaching and prototyping, its soundness caveats are documented, and its output is a first pass rather than a final proof.

**Squirrel** (2021) implements the computationally complete symbolic attacker of Gergei Bana and Hubert Comon-Lundh: proofs look symbolic but carry computational guarantees.

Experienced teams model a protocol in two tools. When the tools agree, that is a sanity check. When they disagree, the difference usually exposes a modelling assumption that one model makes and the other does not, which is worth finding before anyone relies on the proof.

## A last exercise: where should the name go? {#exercise}

Lowe's fix puts $B$'s name into message 2. Suppose a designer instead puts $A$'s name into message 3, sending $\{N_B, A\}_{K_B}$, and leaves message 2 as $\{N_A, N_B\}_{K_A}$. Does the attack from Figure 1 still work?

> [!SOLUTION] Show solution
> 1. In the attack, message 5 is produced by $A$ for her chosen peer $E$. With the change, it becomes $\{N_B, A\}_{K_E}$.
> 2. $E$ opens it with his private key and learns $N_B$, exactly as before.
> 3. $E$ builds $\{N_B, A\}_{K_B}$ and sends it to $B$ as message 6. $B$ expects $A$'s name and finds it, so he finishes believing he talked to $A$.
> 4. The attack still works. The search on this variant finds an attack after visiting 376 states: the same six messages, now with $A$'s name inside messages 5 and 6.
>
> The name has to be where the deception happens. The forwarded message is message 2, which $A$ accepts without knowing who produced it, so the responder's name must go there. Adding $A$'s name to message 3 tells $B$ nothing he did not already believe.
