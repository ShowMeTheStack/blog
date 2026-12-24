---
title: "Secret Writing Through History and the Security Mindset"
slug: "secret-writing-and-the-security-mindset"
date: "2026-12-24"
updated: "2026-12-24"
description: "How ciphers from the Spartan scytale to Enigma were built and broken, what Shannon proved about perfect secrecy, how public-key cryptography arrived, and how a modern security claim is stated, sized and supplied with good randomness."
tags: [cryptography, classical-ciphers, caesar-cipher, vigenere, enigma, one-time-pad, perfect-secrecy, security-parameter, key-sizes, randomness]
series: "cryptography"
series_order: 2
teaches: [crypto-transposition-cipher, crypto-shift-cipher, crypto-key-space, crypto-monoalphabetic-substitution, crypto-frequency-analysis, crypto-vigenere-cipher, crypto-kasiski-examination, crypto-index-of-coincidence, crypto-enigma, crypto-perfect-secrecy, crypto-one-time-pad, crypto-computational-security, crypto-public-key-history, crypto-security-statement, crypto-security-reduction, crypto-security-spectrum, crypto-security-parameter, crypto-key-size-equivalence, crypto-randomness-failures, crypto-os-random-generator, crypto-nonce, crypto-responsible-use]
mentions: [confusion-and-diffusion, kerckhoffs-principle, diffie-hellman-key-exchange, rsa, ecdsa-nonce-reuse, grover-search, ml-kem, ecb-mode, coordinated-disclosure]
prerequisites: [what-cryptography-does]
merged_from: []
---

Nearly every cipher in this chapter was trusted by people who needed a secret kept and broken by people who needed it read. Following that contest from a Spartan rod to the Enigma machine shows, one failure at a time, what a cipher needs: a key space too large to search, no statistical pattern that survives encryption, no short key used over and over, and no structural rule that an attacker can turn into a shortcut. Claude Shannon then turned those lessons into mathematics, and public-key cryptography removed the need to meet in advance to share a key.

The second half of the chapter is about the present. It explains what a precise security claim has to say, how key sizes are matched to a security level, and why bad randomness has broken so many real systems. [What cryptography does](/what-cryptography-does) set out the goals of confidentiality, integrity and authenticity; this chapter shows how people learned to reach them.

Every program in the chapter is a short toy written for learning; real systems use a vetted cryptographic library.

## The scytale: moving letters around {#scytale}

The Greek writer Plutarch describes how Spartan commanders sent orders. The sender wound a narrow strip of parchment in a tight spiral around a wooden rod, the scytale, and wrote the message lengthwise, down the rod. Unwound, the strip showed the letters in a jumbled order. The receiver wound it around a rod of the same thickness, and the message lined up again. Historians disagree about how secret this really was: Thomas Kelly argued in 1998 that the ancient sources fit a plain message staff better than a cipher. As a model, the scytale is the cleanest example of transposition.

> [!DEFINITION] Transposition cipher
> A transposition cipher keeps every letter of the message and changes only the order of the letters. The key is the rule for the new order.

Take a rod that holds 2 letters per turn, and the message SEND HELP without the space. The sender writes SEND along the rod and HELP on the row below it. Each turn of the strip then carries one letter from each row, so the flat strip reads SHEENLDP.

![A rod with a strip wound around it in four turns. SEND is written along the upper row and HELP along the lower row, so each turn carries one letter of each word. Below, the unwound strip reads SHEENLDP, two letters per turn.](figures/scytale.svg)

*Figure 1. Winding and unwinding a scytale. The key is the thickness of the rod, which sets how many letters fit around it.*

The rod is a grid in disguise: the writer fills rows and the strip reads columns. The short program below models it and plays the eavesdropper too, trying rods of different sizes. Only the rod holding 2 letters per turn gives back SENDHELP; the one holding 4 gives SNHLEDEP.

<details><summary>Full program: the scytale as a grid, and its output</summary>

```python title="scytale.py"
# A scytale as a grid. The writer fills rows along the rod; each turn of the
# strip carries one column, so the unwound strip reads the grid column by column.
# A toy for learning; real systems use a vetted cryptographic library.


def wind(message, per_row):           # rows of per_row letters, read by column
    rows = [message[i:i + per_row] for i in range(0, len(message), per_row)]
    return "".join(row[j] for j in range(per_row) for row in rows)


strip = wind("SENDHELP", 4)           # 2 letters fit around the rod: 2 rows of 4
print("strip:", strip)
for around in (2, 4):                 # an eavesdropper tries rod sizes
    print(f"rod holding {around} letters per turn: {wind(strip, around)}")
```

```text output-of="scytale"
strip: SHEENLDP
rod holding 2 letters per turn: SENDHELP
rod holding 4 letters per turn: SNHLEDEP
```

</details>

Rewinding the strip is the same operation with rows and columns exchanged. The weakness is plain: a strip of 8 letters can only have been wound in a few ways, so the key space is tiny. A transposition also leaves every letter itself unchanged, so the ciphertext has exactly the letter counts of English, which tells an analyst at once what kind of cipher they face. Rearranging positions survives in modern ciphers, but only as one ingredient among several.

## Caesar's shift and the size of a key space {#caesar}

The Roman historian Suetonius reports that Julius Caesar wrote to his friends with each letter replaced by the one three places further along the alphabet, so A became D. To compute with letters, number them A = 0, B = 1, and so on up to Z = 25.

> [!DEFINITION] Shift cipher
> The key is a number $k \in \{0, 1, \dots, 25\}$. A letter $x$ encrypts to $c = (x + k) \bmod 26$, and a ciphertext letter $y$ decrypts to $(y - k) \bmod 26$.

Here $a \bmod 26$ is the remainder after dividing by 26, which makes the alphabet wrap around like a clock. The [next chapter](/modular-arithmetic) treats this arithmetic properly. With $k = 3$, the word HELLO becomes

$$
\begin{aligned}
\mathrm{H}{=}7 &\to 10{=}\mathrm{K}, & \mathrm{E}{=}4 &\to 7{=}\mathrm{H},\\
\mathrm{L}{=}11 &\to 14{=}\mathrm{O}, & \mathrm{O}{=}14 &\to 17{=}\mathrm{R},
\end{aligned}
$$

so the ciphertext is KHOOR. The wrap-around shows at the end of the alphabet: X = 23 gives $26 \bmod 26 = 0$, which is A. Decryption subtracts 3 from each letter.

The attack needs no insight at all. There are only 26 keys, and $k = 0$ does nothing, so an attacker decrypts with every key and keeps the one that reads as English. A program does the reading by comparing each candidate's letter counts with the usual English frequencies (shown in the next section), using the chi-squared distance: the squared gap between observed and expected count, divided by the expected count, summed over the letters. Smaller means more English.

```python title="caesar.py"
# Caesar's shift cipher and the attack that tries every key.
# A toy for learning; real systems use a vetted cryptographic library.
A = ord("A")
ENGLISH = [8.2, 1.5, 2.8, 4.3, 12.7, 2.2, 2.0, 6.1, 7.0, 0.15, 0.77, 4.0, 2.4,
           6.7, 7.5, 1.9, 0.095, 6.0, 6.3, 9.1, 2.8, 0.98, 2.4, 0.15, 2.0, 0.074]


def shift(text, k):                   # c = (x + k) mod 26, letter by letter
    return "".join(chr((ord(c) - A + k) % 26 + A) if c.isalpha() else c
                   for c in text)


def score(text):                      # chi-squared distance from English
    letters = [c for c in text if c.isalpha()]
    n = len(letters)
    return sum((letters.count(chr(A + i)) - n * p / 100) ** 2 / (n * p / 100)
               for i, p in enumerate(ENGLISH))


print("HELLO ->", shift("HELLO", 3), "->", shift("KHOOR", -3))
secret = shift("MEET ME BY THE OLD OAK TREE AT NOON", 11)   # key hidden
print("intercepted:", secret)
for s, k in sorted((score(shift(secret, -k)), k) for k in range(26))[:3]:
    print(f"key {k:2d}  score {s:6.1f}  {shift(secret, -k)}")
```

```text output-of="caesar"
HELLO -> KHOOR -> HELLO
intercepted: XPPE XP MJ ESP ZWO ZLV ECPP LE YZZY
key 11  score   20.3  MEET ME BY THE OLD OAK TREE AT NOON
key  4  score   94.0  TLLA TL IF AOL VSK VHR AYLL HA UVVU
key 23  score  100.2  ASSH AS PM HVS CZR COY HFSS OH BCCB
```

The correct key scores 20.3, far below the runners-up, and the whole search takes a fraction of a second. The lesson reaches far beyond Caesar: **the number of keys caps the security of a cipher**. An attacker who can try every key needs no cleverness, which is why modern ciphers have $2^{128}$ or more keys.

<Quiz id="q1" />

## Substitution and frequency analysis {#substitution}

A simple fix for Caesar's tiny key space is to let the key be any rearrangement of the alphabet: A might go to Q, B to W, C to E, and so on, with no pattern.

> [!DEFINITION] Simple substitution
> A simple (monoalphabetic) substitution cipher replaces each letter by its image under a fixed permutation of the 26 letters. The permutation is the key.

The first letter can go to any of 26 places, the second to any of the remaining 25, and so on, so there are $26! \approx 4.0 \times 10^{26}$ keys, about $2^{88}$. Trying a billion keys every second would take about $1.3 \times 10^{10}$ years, roughly the age of the universe. Brute force is hopeless.

Yet the cipher has been breakable since the ninth century, when the Arab scholar al-Kindi described **frequency analysis**. The weakness is that each plaintext letter always turns into the same ciphertext letter. Letters in a language occur with stable frequencies (Figure 2), and a substitution only renames them, so the shape of the frequency chart survives encryption intact.

![Horizontal bar chart of English letter frequencies in percent: E 12.7, T 9.1, A 8.2, O 7.5, I 7.0, N 6.7, S 6.3, H 6.1, R 6.0, D 4.3, L 4.0, C 2.8, U 2.8, M 2.4.](figures/frequency.svg)

*Figure 2. The fourteen most common letters of English text. E stands well clear of the rest.*

The program below encrypts a paragraph with the keyboard-order key QWERTY... and counts the six most common letters before and after. In the plaintext they are E (50 times), T (31), A (23), N (18), R (18) and H (17); in the ciphertext the counts are exactly the same, carried by T, Z, Q, F, K and I.

<details><summary>Full program: substitution and letter counts, and its output</summary>

```python title="substitution.py"
# A simple substitution cipher keeps the shape of the letter counts.
# A toy for learning; real systems use a vetted cryptographic library.
from collections import Counter
from math import factorial

ABC = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
KEY = "QWERTYUIOPASDFGHJKLZXCVBNM"        # A goes to Q, B to W, and so on
TEXT = ("THE STATION MASTER SENT A TELEGRAM TO THE NEXT TOWN SAYING THAT "
        "THE EVENING TRAIN WOULD BE LATE BECAUSE A TREE HAD FALLEN ACROSS "
        "THE LINE NEAR THE RIVER AND THE ENGINEERS NEEDED THREE HOURS TO "
        "CLEAR IT SO THE PASSENGERS WAITED IN THE HOTEL AND THE BAKER SOLD "
        "EVERY LOAF HE HAD BEFORE THE STREET LAMPS WERE LIT")
cipher = TEXT.translate(str.maketrans(ABC, KEY))
print(cipher[:44])
print(f"keys: 26! = {factorial(26)} (about {factorial(26):.1e})")
for name, s in (("plain ", TEXT), ("cipher", cipher)):
    top = Counter(c for c in s if c.isalpha()).most_common(6)
    print(name, "  ".join(f"{c}:{n}" for c, n in top))
```

```text output-of="substitution"
ZIT LZQZOGF DQLZTK LTFZ Q ZTSTUKQD ZG ZIT FT
keys: 26! = 403291461126605635584000000 (about 4.0e+26)
plain  E:50  T:31  A:23  N:18  R:18  H:17
cipher T:50  Z:31  Q:23  F:18  K:18  I:17
```

</details>

Only the names changed. An analyst who sees T occurring 50 times guesses that T stands for E and Z for T. The three-letter group ZIT appears twice in the first line alone, which suggests THE and gives I = H. Each guess fixes more letters, and short common words fill in the rest; a computer that keeps adjusting a guessed key to make letter pairs look more like English finishes in a moment.

The lesson is the most important one in this half of the chapter: **a large key space is necessary for security, but far from sufficient**. A cipher is weak if anything about its structure lets an attacker work on the key one piece at a time. Later chapters make "no exploitable structure" precise, by asking that a cipher look like a randomly chosen permutation to anyone without the key.

<Quiz id="q2" />

## Vigenère's cipher and Kasiski's attack {#vigenere}

Frequency analysis works because one letter always maps to one letter. A **polyalphabetic** cipher defeats that by switching between several substitution alphabets as it goes. The best known is usually called the Vigenère cipher, although Giovan Battista Bellaso described it in 1553 and the name of Blaise de Vigenère became attached to it later by mistake.

> [!DEFINITION] Vigenère cipher
> The key is a word of length $\ell$ with letter values $k_0, \dots, k_{\ell-1}$. Plaintext letter $p_i$ encrypts to
>
> $$c_i = (p_i + k_{i \bmod \ell}) \bmod 26.$$

In words, the key is written repeatedly under the message, and each letter gets a Caesar shift by the key letter beneath it. With key KEY the shifts are K = 10, E = 4 and Y = 24, repeating. For ATTACK:

| | A | T | T | A | C | K |
|---|---|---|---|---|---|---|
| plaintext | 0 | 19 | 19 | 0 | 2 | 10 |
| key | 10 | 4 | 24 | 10 | 4 | 24 |
| sum | 10 | 23 | 43 | 10 | 6 | 34 |
| mod 26 | 10 | 23 | 17 | 10 | 6 | 8 |
| ciphertext | K | X | R | K | G | I |

The ciphertext is KXRKGI. The two T's became X and R, so the single-letter counts are smeared across several letters and the chart of Figure 2 flattens out. For nearly three centuries people called it *le chiffre indéchiffrable*, the indecipherable cipher.

The flaw is that the key repeats. In 1863 the Prussian officer Friedrich Kasiski published the attack (Charles Babbage had found it earlier but never published). If the same plaintext fragment, say THE, happens to sit at the same position relative to the key twice, it encrypts to the same ciphertext fragment both times. So the distance between two repeated ciphertext fragments is usually a multiple of the key length $\ell$. Collect those distances, find the largest number that divides all or nearly all of them (a divisor of $\ell$ divides them too, so the largest is the best guess), and you have $\ell$. Then every $\ell$-th letter was shifted by the same key letter, so the ciphertext splits into $\ell$ separate Caesar ciphers, and each one falls to the frequency score of the previous section.

```python title="vigenere.py"
# Vigenere encryption, then Kasiski's attack: repeats -> key length -> key.
# A toy for learning; real systems use a vetted cryptographic library.
ENGLISH = [8.2, 1.5, 2.8, 4.3, 12.7, 2.2, 2.0, 6.1, 7.0, 0.15, 0.77, 4.0, 2.4,
           6.7, 7.5, 1.9, 0.095, 6.0, 6.3, 9.1, 2.8, 0.98, 2.4, 0.15, 2.0, 0.074]


def vig(text, key, sign=1):           # c_i = (p_i + k_(i mod l)) mod 26
    ks = [ord(c) - 65 for c in key]
    return "".join(chr((ord(c) - 65 + sign * ks[i % len(ks)]) % 26 + 65)
                   for i, c in enumerate(text))


def best_shift(col):                  # the Caesar key whose output looks most English
    return min(range(26), key=lambda k: sum(
        (sum((ord(x) - 65 - k) % 26 == i for x in col) - len(col) * p / 100) ** 2
        / (len(col) * p / 100) for i, p in enumerate(ENGLISH)))


print("ATTACK + KEY ->", vig("ATTACK", "KEY"))
plain = ("THEFERRYLEAVESTHEHARBOURATDAWNANDTHEFERRYRETURNSATDUSKWHENTHEWIND"
         "ISSTRONGTHEFERRYSTAYSINTHEHARBOURANDTHEPASSENGERSWAITATTHEPIER")
c = vig(plain, "SEA")
gaps = [j - i for i in range(len(c) - 2) for j in range(i + 1, len(c) - 2)
        if c[i:i + 3] == c[j:j + 3]]
print("gaps between repeated triples:", sorted(gaps))
votes = {n: sum(g % n == 0 for g in gaps) for n in range(2, 9)}
print("gaps divisible by n:", votes)
n = max(votes, key=lambda m: (votes[m], m))
key = "".join(chr(65 + best_shift(c[i::n])) for i in range(n))
print("key length", n, "key", key, "->", vig(c, key, -1)[:30])
```

```text output-of="vigenere"
ATTACK + KEY -> KXRKGI
gaps between repeated triples: [15, 15, 24, 30, 30, 33, 33, 33, 33, 33, 33, 87, 87, 120]
gaps divisible by n: {2: 4, 3: 14, 4: 2, 5: 5, 6: 4, 7: 0, 8: 2}
key length 3 key SEA -> THEFERRYLEAVESTHEHARBOURATDAWN
```

All 14 gaps are multiples of 3, so the key has 3 letters, and the three column-by-column Caesar attacks return SEA. In longer texts some repeats are accidental and do not fit the pattern, which is why the program counts votes for each candidate length rather than taking the greatest common divisor of all the gaps.

> [!DEEPER] Going deeper: Friedman's index of coincidence
> In the 1920s William Friedman found a test that needs no repeats at all. The **index of coincidence** of a text with $N$ letters, $n_i$ of them equal to letter $i$, is the chance that two letters drawn from it at random are the same:
>
> $$\mathrm{IC} = \sum_{i} \frac{n_i (n_i - 1)}{N (N - 1)}.$$
>
> For English it is close to $\sum p_i^2 \approx 0.066$, using the frequencies $p_i$ above; for uniformly random letters it is $1/26 \approx 0.038$. A Vigenère ciphertext as a whole sits between the English and random values, nearer 0.038 the longer the key. Split it into $\ell$ columns for a guessed key length: when the guess is right, each column is a single Caesar cipher and its IC jumps back to about 0.066. The test works on short messages where Kasiski finds too few repeats.

The lesson outlives the cipher. A polyalphabetic cipher is stronger than a simple substitution, but **reusing a key periodically gives the attacker structure to exploit**. The same mistake returns in modern dress: a stream cipher run twice with the same keystream, an encryption nonce used twice, a signature nonce used twice. The [randomness section](#randomness) shows the last of these.

<Quiz id="q3" />

## Enigma: a machine with a huge period {#enigma}

By the Second World War, the German armed forces enciphered with the Enigma, an electromechanical rotor machine. Pressing a key sent a current through a plugboard, which swapped pairs of letters, then through three rotors (four on later naval machines), each a disc with 26 contacts on each side wired in a scrambled order. A reflector at the end sent the current back through the rotors and the plugboard by a different route, and a lamp lit under the ciphertext letter (Figure 3).

![Six stacked boxes: keyboard and lamps, plugboard, rotor III, rotor II, rotor I, reflector. Pressing A sends current down the left side through plugboard and rotors III, II, I to the reflector, which turns it back up the right side through rotors I, II, III and the plugboard to light lamp B.](figures/enigma.svg)

*Figure 3. The path of one key press. The reflector turns the current around, so it crosses every rotor twice.*

Before each letter the right rotor stepped one place, and like the digits of an odometer it occasionally moved the middle rotor, which occasionally moved the left one. Every key press therefore used a different substitution alphabet. The machine is a polyalphabetic cipher whose sequence of alphabets repeats only after $26 \times 25 \times 26 = 16{,}900$ letters, far longer than any message. (The 25 comes from a quirk called double stepping, in which the middle rotor steps twice in a row.) Kasiski's attack has nothing to grab.

The daily key was the choice of 3 rotors in order from a box of 5, the ring setting on each rotor, the starting positions, and 10 plugboard cables. Counting these gives

$$
\begin{aligned}
&\underbrace{60}_{\text{rotor order}} \times \underbrace{26^{3}}_{\text{start}} \times \underbrace{26^{2}}_{\text{rings}}\\
&\quad \times \underbrace{150{,}738{,}274{,}937{,}250}_{\text{plugboard}}\\
&\qquad \approx 1.1 \times 10^{23}
\end{aligned}
$$

settings. Only two ring settings appear because the ring of the leftmost rotor changes nothing that its starting position does not already change. The often quoted $1.59 \times 10^{20}$ leaves the ring settings out altogether, so any such number depends on what is counted.

The reflector had a cost that the designers accepted. Because the current goes in and comes back by the same kind of path, pressing A gives B exactly when pressing B gives A, so the same settings decrypt what they encrypt. The other consequence is that **a letter can never be enciphered as itself**: the current cannot return along the wire it arrived on. The heart of a toy Enigma below (rotors I, II and III, reflector B, no plugboard) shows both.

```python id="enigma-core"
def enigma(text, rotors=("I", "II", "III"), start="AAA"):
    pos = [ABC.index(s) for s in start]           # left, middle, right
    out = []
    for ch in text:
        mid_at_notch = ABC[pos[1]] == NOTCH[rotors[1]]
        if mid_at_notch or ABC[pos[2]] == NOTCH[rotors[2]]:
            pos[1] = (pos[1] + 1) % 26            # middle steps (double step)
        if mid_at_notch:
            pos[0] = (pos[0] + 1) % 26
        pos[2] = (pos[2] + 1) % 26                # right rotor steps every key
        x = ABC.index(ch)
        for i in (2, 1, 0):                       # in through III, II, I
            x = (ABC.index(WIRING[rotors[i]][(x + pos[i]) % 26]) - pos[i]) % 26
        x = ABC.index(REFLECTOR_B[x])
        for i in (0, 1, 2):                       # back out through I, II, III
            x = (WIRING[rotors[i]].index(ABC[(x + pos[i]) % 26]) - pos[i]) % 26
        out.append(ABC[x])
    return "".join(out)
```

<details><summary>Full program</summary>

```python title="enigma.py"
# A three-rotor Enigma (rotors I, II, III, reflector B, rings at A, no plugboard).
# A toy for learning; real systems use a vetted cryptographic library.
ABC = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
WIRING = {"I": "EKMFLGDQVZNTOWYHXUSPAIBRCJ", "II": "AJDKSIRUXBLHWTMCQGZNPYFVOE",
          "III": "BDFHJLCPRTXVZNYEIWGAKMUSQO"}
NOTCH = {"I": "Q", "II": "E", "III": "V"}
REFLECTOR_B = "YRUHQSLDPXNGOKMIEBFZCWVJAT"


def enigma(text, rotors=("I", "II", "III"), start="AAA"):
    pos = [ABC.index(s) for s in start]           # left, middle, right
    out = []
    for ch in text:
        mid_at_notch = ABC[pos[1]] == NOTCH[rotors[1]]
        if mid_at_notch or ABC[pos[2]] == NOTCH[rotors[2]]:
            pos[1] = (pos[1] + 1) % 26            # middle steps (double step)
        if mid_at_notch:
            pos[0] = (pos[0] + 1) % 26
        pos[2] = (pos[2] + 1) % 26                # right rotor steps every key
        x = ABC.index(ch)
        for i in (2, 1, 0):                       # in through III, II, I
            x = (ABC.index(WIRING[rotors[i]][(x + pos[i]) % 26]) - pos[i]) % 26
        x = ABC.index(REFLECTOR_B[x])
        for i in (0, 1, 2):                       # back out through I, II, III
            x = (WIRING[rotors[i]].index(ABC[(x + pos[i]) % 26]) - pos[i]) % 26
        out.append(ABC[x])
    return "".join(out)


c = enigma("AAAAA")
print("AAAAA ->", c, "| check value: BDZGO", c == "BDZGO")
print("decrypt with the same settings:", enigma(c))
long = ABC * 400
print("letters that came out as themselves:",
      sum(p == q for p, q in zip(long, enigma(long))), "of", len(long))
```

</details>

```text output-of="enigma"
AAAAA -> BDZGO | check value: BDZGO True
decrypt with the same settings: AAAAA
letters that came out as themselves: 0 of 10400
```

Typing AAAAA gives BDZGO, the check value that Enigma simulators give for this setting, because the stepping rotor changes the alphabet at every press. Feeding BDZGO back in returns AAAAA, and in 10,400 letters not one came out as itself.

Enigma was broken anyway. In the 1930s the Polish mathematician Marian Rejewski and his colleagues reconstructed the rotor wiring with the theory of permutations and read traffic for years. Their work, handed to Britain and France shortly before the war, is often left out of the popular story. At Bletchley Park, Alan Turing and Gordon Welchman designed the Bombe, an electromechanical machine that searched rotor settings quickly. The Bombe needed a **crib**, a guessed fragment of plaintext, and the Germans supplied plenty: weather reports sent at fixed times in a fixed format, routine phrases, and operators who reused settings, sent the same message twice, or chose starting positions from neighbouring keys. The no-self-encryption rule told the codebreakers where a crib could sit: any alignment that put a letter over the same letter was impossible. Historians estimate that the intelligence shortened the war by about two years and saved millions of lives, an estimate that remains debated, and the full story includes infighting and luck.

Three lessons carry over to modern systems. Complexity is no proof of security. Known plaintext is realistic, because real messages have predictable parts. And human factors, from lazy key choices to repeated messages, open doors that the mathematics keeps shut.

<Quiz id="q4" />

## Shannon, perfect secrecy and the one-time pad {#shannon}

In 1949 Claude Shannon published "Communication Theory of Secrecy Systems" in the Bell System Technical Journal. It turned cryptography from a craft into mathematics by asking exactly what an attacker can learn from a ciphertext.

> [!DEFINITION] Perfect secrecy
> A cipher is **perfectly secret** if the ciphertext reveals nothing about the plaintext: for every message $m$ and every ciphertext $c$, the probability of $m$ given $c$ equals the probability of $m$ before $c$ was seen. This holds however much computing power the attacker has.

The cipher that achieves it is the **one-time pad**. In 1926 Gilbert Vernam described a teleprinter that combined each character of a message with a character from a key tape by XOR (bitwise exclusive or: $1 \oplus 1 = 0$, $1 \oplus 0 = 1$), and Joseph Mauborgne added the decisive rule that the key must be random and used only once. Encryption is $c = m \oplus k$ and decryption is $m = c \oplus k$, because XOR-ing with the same $k$ twice cancels.

Shannon proved two things. First, the one-time pad is perfectly secret when the key is truly random, as long as the message, and never reused: the ciphertext is then statistically independent of the plaintext. Second, **every perfectly secret cipher needs a key at least as long as the message**. A key that must be as long as all the traffic and delivered in advance is impractical for almost everyone, so practical ciphers settle for **computational security**, which holds only against attackers with limited (though very large) computing resources.

```python title="otp.py"
# The one-time pad: XOR with a random key as long as the message.
# A toy for learning; real systems use a vetted cryptographic library.
import secrets


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


p1, p2 = b"ATTACK AT DAWN", b"RETREAT AT TEN"
key = secrets.token_bytes(len(p1))           # fresh, random, message length
c1 = xor(p1, key)
print("decrypts correctly:", xor(c1, key) == p1)
# Perfect secrecy: for every plaintext of this length some key explains c1.
other_key = xor(c1, p2)
print("another key turns c1 into:", xor(c1, other_key).decode())
# Key reuse: two ciphertexts under one pad leak p1 XOR p2; the key cancels.
c2 = xor(p2, key)
print("c1 XOR c2 equals p1 XOR p2:", xor(c1, c2) == xor(p1, p2))
guess = xor(xor(c1, c2), b"ATTACK")          # a crib: guess six letters of p1
print("the crib ATTACK reveals:", guess.decode())
```

```text output-of="otp"
decrypts correctly: True
another key turns c1 into: RETREAT AT TEN
c1 XOR c2 equals p1 XOR p2: True
the crib ATTACK reveals: RETREA
```

The key is new every run, yet the output is the same every time. An attacker holding $c_1$ cannot tell ATTACK AT DAWN from RETREAT AT TEN, because a key exists for each and every key is equally likely. Use the pad twice and the key cancels out of $c_1 \oplus c_2$; a guessed word in one message then exposes the matching letters of the other, the same crib idea that worked against Enigma.

> [!PROOF]
> Let messages, keys and ciphertexts be $n$-bit strings, with the key uniform over all $2^n$ strings and independent of the message. For any $m$ and $c$ there is exactly one key with $m \oplus k = c$, namely $k = m \oplus c$. So $\Pr[C = c \mid M = m] = 2^{-n}$ for every $m$: the ciphertext has the same distribution whichever message was sent, and Bayes' rule gives $\Pr[M = m \mid C = c] = \Pr[M = m]$. For the key-length bound, suppose there are fewer keys than possible messages. Fix a ciphertext $c$; decrypting it under every key gives fewer candidates than there are messages, so some message $m$ with $\Pr[M = m] > 0$ can never produce $c$. Seeing $c$ then rules $m$ out, and perfect secrecy fails.

Shannon also named the two properties that a practical cipher should have. **Confusion** makes the relation between key and ciphertext complicated: each ciphertext bit should depend on several key bits in a tangled way. **Diffusion** spreads the influence of the plaintext: changing one plaintext bit should change many ciphertext bits. Caesar has neither. In AES, the substitution boxes supply confusion and the ShiftRows and MixColumns steps supply diffusion; later chapters build both, and [AES inside out](/aes-inside-out) shows what they cost in hardware.

<Quiz id="q5" />

## Public-key cryptography {#public-key}

Every cipher so far needs the sender and receiver to share a secret key first. Sharing it securely needs a secure channel, which is what the cipher was supposed to provide. Couriers solved this for governments, but they cannot serve millions of strangers on a network.

The way out came from several directions in the 1970s. In 1974 Ralph Merkle, then a student in a Berkeley computer security course (CS244), proposed a key exchange based on puzzles: one party publishes many puzzles that each take moderate work to solve, the other solves one at random, and an eavesdropper must solve about half of them to find which. It was published only in 1978. Whitfield Diffie and Martin Hellman's 1976 paper "New Directions in Cryptography" showed how two people can agree on a shared key over a channel that everyone can read, with security resting on the difficulty of the discrete logarithm problem. The same paper described public-key encryption and digital signatures as concepts, without a way to build them.

In 1977 Ron Rivest, Adi Shamir and Leonard Adleman found one. RSA, published in 1978, was the first practical scheme for both public-key encryption and signatures, and its security rests on the difficulty of factoring large numbers. The impact went far beyond technology. Cryptography moved from governments to everyone: it made online shopping, banking and private messaging possible, it gave digital signatures that the signer cannot later deny (non-repudiation), and it made possible the public-key infrastructure, the system of signed statements that bind website names to keys, behind every HTTPS connection.

The first discovery was secret. At Britain's signals intelligence agency GCHQ, James Ellis described "non-secret encryption" in 1970, Clifford Cocks found what is essentially RSA in 1973, and Malcolm Williamson found the Diffie-Hellman exchange in 1974. Their work stayed classified until 1997.

| When | Milestone |
|---|---|
| about 50 BC | Caesar's shift cipher |
| 1553 | Bellaso's polyalphabetic cipher (the "Vigenère") |
| 1883 | Kerckhoffs: the key, and only the key, must be secret |
| 1940s | Enigma broken at Bletchley Park, building on Polish work |
| 1949 | Shannon's theory of secrecy systems |
| 1976 | Diffie and Hellman's "New Directions in Cryptography" |
| 1977 | RSA |
| 2001 | AES published as a federal standard |
| 2024 | First post-quantum standards from NIST |

<Quiz id="q6" />

## What a security claim must say {#security-claims}

"Is AES secure?" sounds like a fair question, but it has no answer as asked. AES-128 used in ECB mode (each 16-byte block enciphered separately) turns identical blocks into identical ciphertext blocks, so an encrypted image still shows the outline of the picture. AES-256 in GCM mode is secure for confidentiality and integrity, but only if no nonce is ever repeated under one key and the amount of data encrypted under that key stays within the limits set for the mode. The same block cipher appears in both. What differs is how it is used and what it is expected to resist.

A meaningful claim therefore has three parts (Figure 4).

1. **The scheme**: exactly what is built, including the mode, the key length and how nonces are chosen.
2. **The security definition**: what the attacker is allowed to do (see ciphertexts, choose plaintexts, ask for decryptions) and what counts as winning (learning any bit of the plaintext, forging a valid tag).
3. **The assumptions**: the problems believed to be hard, such as factoring large numbers or telling AES apart from a random permutation.

![Three boxes: scheme, joined by an arrow labelled meets to definition; below them assumption, with an arrow labelled provided that. At the bottom, proof by reduction: any attacker A that breaks the scheme becomes an algorithm B that solves the problem.](figures/security-claim.svg)

*Figure 4. A security statement: the scheme meets the definition provided the assumption holds. The proof is a reduction.*

The statement is proved by a **reduction**. Suppose some attacker $A$ breaks the scheme in the sense of the definition. The proof builds an algorithm $B$ that runs $A$ as a subroutine, answering $A$'s questions by itself, and uses $A$'s success to solve the hard problem with comparable effort and success probability. If the problem really is hard, no such $B$ exists, so no such $A$ exists either. A reduction proves that any attack on the scheme costs at least as much as solving the problem, which moves all the doubt onto one well-studied assumption.

## How strong a guarantee can be {#spectrum}

Security claims differ in what they assume about the attacker. From strongest to weakest:

| Kind | Holds against | Examples |
|---|---|---|
| Information-theoretic | unlimited computation | one-time pad, secret sharing |
| Statistical | unlimited computation, except for a tiny advantage such as $2^{-128}$ | randomness extractors, privacy amplification |
| Computational | attackers whose running time grows at most polynomially in the security parameter | AES, RSA, ECDSA |
| Heuristic | attackers, in an idealised model | hash-based designs proved in the random oracle model |

**Information-theoretic** (or unconditional) security is what Shannon proved for the one-time pad. **Statistical** security allows the attacker an advantage, but a negligible one. Most of modern cryptography is **computational**: trying all $2^{128}$ keys would break AES-128, and the claim is only that nobody can do that much work. **Heuristic** arguments treat a real hash function as an ideal random function (the random oracle model), a step with no proof but no known counterexample for good hash functions in sensible protocols.

Quantum key distribution is sometimes advertised as information-theoretically secure key exchange. The mathematics is unconditional, but the guarantee also rests on physics: on the devices behaving exactly as the model says, which is an assumption of a different kind.

## The security parameter and key sizes {#key-sizes}

Computational security is measured with a **security parameter** $\lambda$, usually the key length in bits. Honest users do work that grows polynomially in $\lambda$ (generating an RSA-style key might take on the order of $\lambda^3$ steps), while the best attack should take about $2^\lambda$ steps. Doubling $\lambda$ costs honest users a constant factor and squares the attacker's work.

A scheme has **128-bit security** when the best known attack needs about $2^{128}$ operations, the usual target for new systems and the level of NIST's lowest post-quantum category. Each family needs a different key length to get there, because the best attacks differ.

| Security level (bits) | Symmetric key | Elliptic curve | RSA or finite-field DH |
|---|---|---|---|
| 128 | 128 | 256 | 3072 |
| 192 | 192 | 384 | 7680 |
| 256 | 256 | 512 | 15360 |

For a good block cipher the best attack is trying every key, so a 128-bit key gives 128-bit security. Elliptic-curve discrete logarithms fall only to generic methods that take about the square root of the group size, so a 256-bit curve gives 128 bits. Factoring and ordinary discrete logarithms have subexponential algorithms (the number field sieve), so RSA and Diffie-Hellman need moduli of 3072 bits for the same level. At 128-bit security an RSA key is $3072 / 256 = 12$ times as long as an elliptic-curve key and $3072 / 128 = 24$ times as long as a symmetric key. Equal security does not mean equal key size.

Quantum computers change the picture in two ways. Grover's search algorithm finds a key among $2^{128}$ in about $\sqrt{2^{128}} = 2^{64}$ steps, so AES-128 offers only 64-bit security against a large quantum computer, and AES-256 is the conservative choice. A large quantum computer would break RSA and elliptic-curve cryptography outright, which is why NIST standardised post-quantum algorithms in 2024. They cost space: the public key of the lattice-based ML-KEM-512 key encapsulation mechanism, at NIST's lowest category (comparable to AES-128), is 800 bytes, or $800 \times 8 = 6400$ bits, longer than an RSA-3072 key (Figure 5).

![Four bars on one scale in bits: AES-128 key 128, P-256 key 256, RSA-3072 key 3072, ML-KEM-512 public key 6400.](figures/keysizes.svg)

*Figure 5. Key sizes at the 128-bit security level.*

<Quiz id="q7" />

## Randomness: where real systems fail {#randomness}

Every guarantee above assumes that keys and nonces are unpredictable. A **nonce** is a fresh value used once per operation, such as a random number chosen for each encryption or signature. The mathematics of a scheme does not protect a system whose random numbers are guessable, and bad randomness has ruined more deployments than clever mathematics ever has. Two stories show how.

**Debian's OpenSSL, 2006 to 2008.** A Debian maintainer removed two lines from OpenSSL's random-number code to silence warnings from Valgrind, a memory-checking tool. Those lines were what mixed real entropy, meaning unpredictable input, into the generator. Afterwards the only varying input was the process ID, which on Linux was below 32,768, so the generator had about 15 bits of entropy: $2^{15} = 32{,}768$ possible keys. For two years, Debian and Ubuntu machines drew their SSL/TLS, SSH and OpenVPN keys from that short list, until the flaw was found in 2008 (CVE-2008-0166). An attacker could precompute every key and search them in seconds.

The program below makes a 256-bit key by hashing a 15-bit seed with SHA-256 and then recovers it by trying all 32,768 seeds; it finds seed 23456 on try 23,457. The key looks random, but it carries only 15 bits of uncertainty, and the attacker searches the seeds instead of the keys.

<details><summary>Full program: searching a 15-bit seed space, and its output</summary>

```python title="debian.py"
# A key made from only 15 bits of entropy falls to a search of every seed.
# A toy for learning; real systems use a vetted cryptographic library.
import hashlib
import secrets


def make_key(seed):                   # a 256-bit key that depends only on seed
    return hashlib.sha256(seed.to_bytes(2, "big")).digest()


victim = make_key(23_456)             # the seed was a process ID below 32768
for tries, seed in enumerate(range(2 ** 15), start=1):
    if make_key(seed) == victim:
        print(f"found seed {seed} after {tries} tries out of {2 ** 15}")
        break
good = secrets.token_bytes(32)        # what the code should have done
print("a key from secrets has", 8 * len(good), "random bits")
```

```text output-of="debian"
found seed 23456 after 23457 tries out of 32768
a key from secrets has 256 random bits
```

</details>

**Sony's PlayStation 3, 2010.** The ECDSA signature algorithm needs a fresh random nonce $k$ for every signature. Reusing $k$ on two different messages reveals the private key by simple algebra. Sony signed its software with the same $k$ every time, and in 2010 the fail0verflow group computed Sony's private signing key from two signatures.

> [!DEEPER] Going deeper: why one repeated nonce gives away an ECDSA key
> An ECDSA signature on a message with hash $h$ is a pair $(r, s)$, where $r$ depends only on the nonce $k$ and
>
> $$s = k^{-1}(h + r d) \bmod n,$$
>
> with $d$ the private key and $n$ a public prime. Two signatures with the same $k$ share the same $r$. Subtracting $s_1 = k^{-1}(h_1 + rd)$ and $s_2 = k^{-1}(h_2 + rd)$ cancels $d$:
>
> $$
> \begin{aligned}
> s_1 - s_2 &\equiv k^{-1}(h_1 - h_2) \pmod n,\\
> k &\equiv (h_1 - h_2)(s_1 - s_2)^{-1},\\
> d &\equiv (s_1 k - h_1)\, r^{-1}.
> \end{aligned}
> $$
>
> Everything on the right is public, so the attacker first finds $k$ and then $d$. Division modulo $n$ is built in a later chapter of this series; here it is enough that it exists whenever $n$ is prime.

A modern operating system gets its randomness in three stages. Noisy physical events (interrupt timing, disk timing jitter, an on-chip random number generator, thermal noise) are collected into an entropy pool in the kernel. The pool seeds and regularly reseeds a cryptographically secure pseudorandom generator built from ChaCha20 or AES in counter mode, which can produce unlimited output that nobody can predict without its internal state. That generator is what programs read through `/dev/urandom`, the `getrandom` system call, Python's `os.urandom` and the `secrets` module.

In Python, take keys, nonces and tokens from `secrets` (for example `secrets.token_bytes(32)`) or from `os.urandom`. Both read the operating system's generator. The `random` module is the wrong tool: its Mersenne Twister generator is designed for simulations, and anyone who sees 624 of its 32-bit outputs can reconstruct its whole state and predict everything that follows.

<Quiz id="q8" />

## Using this code responsibly {#responsible-use}

The programs in this series are written to be read. They are not audited for side channels, they do not run in constant time, and they do not handle every edge case, so they must never protect real data. Production code should use a vetted library such as the `cryptography` package for Python, libsodium or BoringSSL. Those are built by specialists, fuzzed continuously, partly formally verified and maintained when new attacks appear.

The attacks in this series are taught so that you can recognise and prevent them. Gaining unauthorised access to systems, intercepting other people's communications and bypassing copy protection are illegal in most countries. Ethical security research works only on systems you own or have written permission to test, respects the privacy of the people whose data you might see, and follows **coordinated disclosure**: you report a flaw privately to the people who can fix it and agree on a date before publishing, so that users are protected before attackers learn the details.

Most ciphers in the first half of this chapter computed with remainders modulo 26. The [next chapter](/modular-arithmetic) builds that arithmetic properly, for any modulus, because the same operations, carried out with numbers hundreds of digits long, are what RSA and Diffie-Hellman run on.
