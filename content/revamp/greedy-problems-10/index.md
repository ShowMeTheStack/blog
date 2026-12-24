---
title: "Greedy, Round 2, 10: Guessing a Hidden Word by Elimination"
slug: "greedy-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find a hidden word in a list by asking how many letters of a guess stand in the right place, and choose every question so that its worst reply leaves the fewest candidates."
tags: [data-structures, algorithms, interview-problems, greedy, c]
series: "Data Structures and Algorithms"
series_order: 315
teaches: [lc843-guess-the-word]
mentions: [greedy-choice-property, greedy-correctness, exchange-argument, activity-selection]
prerequisites: [greedy-algorithms, greedy-problems-9]
merged_from: []
---

A greedy algorithm makes one locally best choice at a time and keeps it, as described in [what makes an algorithm greedy](/greedy-algorithms#greedy-idea). The rule behind the choice is trusted after an [exchange argument](/greedy-algorithms#exchange-argument) or after careful testing. The [previous chapter](/greedy-problems-9) chose swaps. In most greedy problems the choice is an item: an interval, a jump, a swap. Here the choice is a question.

This is the last chapter of the greedy series, and it solves one problem. A word is hidden in a list, a judge answers questions about it, and each answer lets us cross out words that cannot be the hidden one. The greedy rule picks the question whose worst possible answer still removes the most words.

## Guess the hidden word by elimination {#lc843}

Practise it on LeetCode: 843. Guess the Word.

A list holds `n` different words, with `n` at most 100, and every word has 6 lowercase letters. One word of the list is hidden. A judge knows it and we do not. We may ask the judge about any word `g` of the list. The judge replies with the number of letters of `g` that stand in the same place as in the hidden word. A reply of 6 means that `g` is the hidden word. A word that is not in the list gets the reply -1, and the question still counts. The allowance is 10 questions, and the task is to find the hidden word.

Our list has 8 words: garden, golden, harden, gander, garlic, burden, warden and gazebo. The hidden word is warden. Counting places from 1, here are four replies the judge would give.

- Asking harden gives 5. The letters h and w differ, and the other 5 letters stand in the same places.
- Asking golden gives 3. Only d, e and n agree, in places 4, 5 and 6.
- Asking garlic gives 2. The letters a and r agree, in places 2 and 3.
- Asking gazebo gives 1. Only the a in place 2 agrees.

The reply counts places. It does not count letters that merely occur in both words. Before reading on, think about two questions: after one reply, which words can still be hidden, and which word should be asked first?

### Brute force {#lc843-brute}

The simplest player asks the words in list order until the judge replies 6. The hidden word is in the list, so this always succeeds. On our list the replies are garden 5, golden 3, harden 5, gander 3, garlic 2, burden 4, and then warden 6. That is 7 questions for a list of 8 words. In general it can take `n` questions, which is 100 for the largest list and 10 times the allowance.

The cost to count is the number of questions. Each question takes only 6 letter comparisons inside the judge, so running time is not the problem. The brute force uses none of the information in the replies except the final 6.

<details><summary>Brute force program</summary>

```c title="guess_word_brute.c"
#include <stdio.h>
#include <string.h>

#define W 6
#define MAXW 100

/* The same judge as in guess_word.c. */
static const char *hidden;
static int asked;
static char (*list)[W + 1];
static int list_n;

static int same(const char *a, const char *b)
{
    int i, m = 0;
    for (i = 0; i < W; i++)
        m += a[i] == b[i];
    return m;
}

int ask(const char *g)
{
    int i;
    asked++;
    for (i = 0; i < list_n; i++)
        if (strcmp(list[i], g) == 0)
            return same(g, hidden);
    return -1;
}

/* Brute force: ask the words one by one, in list order,
   until the judge says all 6 letters are in place. Always
   finds the word, but may need n questions. */
int find_word_brute(char words[][W + 1], int n,
                    char out[])
{
    int i;
    for (i = 0; i < n; i++)
        if (ask(words[i]) == W) {
            strcpy(out, words[i]);
            return asked;
        }
    out[0] = '\0';
    return asked;
}

int main(void)
{
    static char words[8][W + 1] = {
        "garden", "golden", "harden", "gander",
        "garlic", "burden", "warden", "gazebo"};
    char found[W + 1];
    int q;
    list = words;
    list_n = 8;
    hidden = words[6];
    asked = 0;
    q = find_word_brute(words, 8, found);
    printf("found %s in %d questions\n", found, q);
    return 0;
}
```

```text output-of="guess_word_brute.c"
found warden in 7 questions
```

</details>

<Quiz id="q1" />

### The key observation {#lc843-idea}

A reply says something about every word of the list and not only about the word asked. Suppose we ask `g` and the judge replies `m`. The hidden word has exactly `m` letters in the same places as `g`. A word `w` of the list can be the hidden word only if `same(w, g)` equals `m`, where `same` counts the places where two words agree. Every other word can be crossed out.

On our list, asking harden gives 5. The words agree with harden in these numbers of places: garden 5, golden 3, harden 6, gander 3, garlic 2, burden 4, warden 5 and gazebo 1. Only garden and warden have 5, so one question reduces 8 candidates to 2. The asked word harden agrees with itself in 6 places, which is not 5, so it is crossed out too. This is correct, because if harden were the hidden word the reply would have been 6 and we would have stopped.

The second question is which word to ask. The judge may reply anything, so we plan for the worst reply. For a candidate `g`, count how many of the live candidates give each reply 0, 1, 2, up to 5. The largest of these counts is the number of candidates that could be left after asking `g`, if the judge is unlucky for us. The greedy rule is to ask the candidate whose largest count is smallest. This is a minimax rule, as in Huffman's algorithm, which always merges the two lightest nodes so that no heavy node is created early. On a tie the first word in the list is asked.

For garden on our list the counts for replies 0 to 5 are 0, 0, 1, 1, 3, 2. One word agrees in 2 places, one in 3 places, three in 4 places and two in 5 places. The largest count is 3, so in the worst case 3 candidates remain. Harden has a worst case of 2 and is better.

In an interview this is the sentence to say: every reply is a filter, so I keep the words that would have produced the same reply, and I ask the word whose worst reply leaves the fewest words.

<Quiz id="q2" />

### The solution in C {#lc843-code}

The judge is part of the program. The function `same(a, b)` counts the places where two words agree. The function `ask(g)` adds 1 to the counter `asked` and returns `same(g, hidden)`, or -1 when `g` is not in the list. The player never reads `hidden`, and the player's only information is the replies. The solution is longer than a screen, so it is shown in two pieces. The Full program box has the judge and `main`.

The first piece sets up and scores the candidates. The array `alive` holds the indexes of the words that can still be hidden, and `c` is how many there are. At the start every word is alive. In each round the loop over `i` takes one candidate and clears the table `cnt`. The loop over `j` adds 1 to `cnt[r]` for every live word that agrees with candidate `i` in `r` places.

```c id="lc843-core"
/* words: n distinct words of 6 small letters, one of
   them is hidden. Finds it with as few questions as it
   can: ask the word that, in the worst reply, leaves the
   fewest candidates; keep only the candidates that agree
   with the reply. Copies the word into out and returns
   the number of questions asked. */
int find_word(char words[][W + 1], int n, char out[])
{
    int alive[MAXW], cnt[W + 1];
    int c = n, i, j, k, m, worst, best;
    for (i = 0; i < n; i++)
        alive[i] = i;
    for (;;) {
        best = alive[0];
        worst = c + 1;
        for (i = 0; i < c; i++) {
            for (k = 0; k <= W; k++)
                cnt[k] = 0;
            for (j = 0; j < c; j++)
                cnt[same(words[alive[i]],
                         words[alive[j]])]++;
```

The second piece finishes the scoring and then asks and filters. The table entry `cnt[W]`, the candidate compared with itself, is left out of the largest-count loop, since it is always 1. The test `m < worst` uses a strict comparison, so on a tie the earlier candidate stays. After `ask` returns, a reply of `W` ends the search. Otherwise the loop copies forward only the candidates whose agreement with the asked word equals the reply. The asked word agrees with itself in 6 places, and 6 differs from every reply below 6, so it is removed.

```c id="lc843-core2"
            m = 0;
            for (k = 0; k < W; k++)
                if (cnt[k] > m)
                    m = cnt[k];
            if (m < worst) {
                worst = m;
                best = alive[i];
            }
        }
        m = ask(words[best]);
        if (m == W) {
            strcpy(out, words[best]);
            return asked;
        }
        k = 0;
        for (i = 0; i < c; i++)
            if (same(words[alive[i]],
                     words[best]) == m)
                alive[k++] = alive[i];
        c = k;
    }
}
```

<details><summary>Full program</summary>

```c title="guess_word.c"
#include <stdio.h>
#include <string.h>

#define W 6
#define MAXW 100

/* The judge: it knows the hidden word and answers one
   question, "how many letters of g stand in the right
   place?" (-1 if g is not in the list). It also counts
   the questions. The player never reads hidden. */
static const char *hidden;
static int asked;
static char (*list)[W + 1];
static int list_n;

static int same(const char *a, const char *b)
{
    int i, m = 0;
    for (i = 0; i < W; i++)
        m += a[i] == b[i];
    return m;
}

int ask(const char *g)
{
    int i;
    asked++;
    for (i = 0; i < list_n; i++)
        if (strcmp(list[i], g) == 0)
            return same(g, hidden);
    return -1;
}

/* words: n distinct words of 6 small letters, one of
   them is hidden. Finds it with as few questions as it
   can: ask the word that, in the worst reply, leaves the
   fewest candidates; keep only the candidates that agree
   with the reply. Copies the word into out and returns
   the number of questions asked. */
int find_word(char words[][W + 1], int n, char out[])
{
    int alive[MAXW], cnt[W + 1];
    int c = n, i, j, k, m, worst, best;
    for (i = 0; i < n; i++)
        alive[i] = i;
    for (;;) {
        best = alive[0];
        worst = c + 1;
        for (i = 0; i < c; i++) {
            for (k = 0; k <= W; k++)
                cnt[k] = 0;
            for (j = 0; j < c; j++)
                cnt[same(words[alive[i]],
                         words[alive[j]])]++;
            m = 0;
            for (k = 0; k < W; k++)
                if (cnt[k] > m)
                    m = cnt[k];
            if (m < worst) {
                worst = m;
                best = alive[i];
            }
        }
        m = ask(words[best]);
        if (m == W) {
            strcpy(out, words[best]);
            return asked;
        }
        k = 0;
        for (i = 0; i < c; i++)
            if (same(words[alive[i]],
                     words[best]) == m)
                alive[k++] = alive[i];
        c = k;
    }
}

int main(void)
{
    static char words[8][W + 1] = {
        "garden", "golden", "harden", "gander",
        "garlic", "burden", "warden", "gazebo"};
    char found[W + 1];
    int q;
    list = words;
    list_n = 8;
    hidden = words[6];
    asked = 0;
    q = find_word(words, 8, found);
    printf("found %s in %d questions\n", found, q);
    return 0;
}
```

</details>

```text id="lc843-out" output-of="guess_word.c"
found warden in 3 questions
```

### Trace on our example {#lc843-trace}

The program prints `found warden in 3 questions`, and the brute force needs 7 on the same list. The trace box prints the scores of every round. Each line lists a candidate followed by its counts for replies 0 to 5, then its worst count.

Round 1 has 8 candidates. Garden is scored first, with a worst count of 3, so it is the best so far. Golden has 4, which is worse. Harden has 2, which beats 3, so harden becomes the best. Gander has 3, garlic 4, burden 3, and warden has 2. Warden ties with harden but does not beat it, so harden remains. Gazebo has 3. The program asks harden and the judge replies 5.

The program removes every candidate whose agreement with harden is not 5: golden (3), harden (6), gander (3), garlic (2), burden (4) and gazebo (1). Garden and warden remain.

Round 2 has 2 candidates. Each agrees with the other in 5 places, so for both the count in the 5 column is 1 and the worst count is 1. Garden comes first and is asked. The reply is 5, so garden itself agrees in 6 places and is removed.

Round 3 has the single candidate warden. Its worst count is 0, because there is no other word. It is asked and the reply is 6. The total is 3 questions. The three replies were 5, 5 and 6, and no question was spent on a word that was already ruled out.

<details><summary>Trace of the run</summary>

```text id="lc843-trace" output-of="guess_word_trace.c"
hidden word: warden (the player does not see this line)
round 1
  candidates (8): garden golden harden gander garlic burden warden gazebo
  scores (candidate: how many agree with it in 0..5 places, worst bucket)
    garden: 0 0 1 1 3 2  worst 3  <- best so far
    golden: 0 2 0 4 1 0  worst 4
    harden: 0 1 1 2 1 2  worst 2  <- best so far
    gander: 0 0 3 3 1 0  worst 3
    garlic: 0 2 4 1 0 0  worst 4
    burden: 1 1 1 1 3 0  worst 3
    warden: 0 1 1 2 1 2  worst 2
    gazebo: 1 3 3 0 0 0  worst 3
  ask harden: reply 5
  drop golden (3 in place with harden, not 5)
  drop harden (6 in place with harden, not 5)
  drop gander (3 in place with harden, not 5)
  drop garlic (2 in place with harden, not 5)
  drop burden (4 in place with harden, not 5)
  drop gazebo (1 in place with harden, not 5)
round 2
  candidates (2): garden warden
  scores (candidate: how many agree with it in 0..5 places, worst bucket)
    garden: 0 0 0 0 0 1  worst 1  <- best so far
    warden: 0 0 0 0 0 1  worst 1
  ask garden: reply 5
  drop garden (6 in place with garden, not 5)
round 3
  candidates (1): warden
  scores (candidate: how many agree with it in 0..5 places, worst bucket)
    warden: 0 0 0 0 0 0  worst 0  <- best so far
  ask warden: reply 6
  found warden in 3 questions
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc843-cost}

Scoring one candidate compares it with all `c` live words, and each comparison looks at 6 letters, so it costs $6c$ letter comparisons. Scoring all `c` candidates costs $6c^2$. The filter then costs $6c$. On our list round 1 has $c = 8$ and costs $6 \cdot 8^2 = 384$ comparisons for scoring. Round 2 costs $6 \cdot 2^2 = 24$ and round 3 costs $6 \cdot 1^2 = 6$, a total of 414.

Each round removes at least the asked word, so there are at most `n` rounds. The sum of the scoring costs over rounds is at most $\sum_{c=1}^{n} 6c^2$, which is $\Theta(n^3)$ and about 2 million for $n = 100$. When the list is friendly and the 10 questions suffice, there are at most 10 rounds, each at most $6 \cdot 100^2 = 60000$, so under 600000 comparisons in total. This is small for a computer. The space is `alive` with `n` integers and `cnt` with 7, which is $\Theta(n)$.

Edge cases follow.

- One word: it is the only candidate, and the first question finds it.
- Two words that differ in one letter, such as abcdef and abcdeg: the first word is asked. If it is not hidden, the reply is 5 and only abcdeg remains. The worst case is 2 questions.
- Words with no letter in common places: for the 10 words aaaaaa, bbbbbb up to jjjjjj, every wrong word gets the reply 0 and removes only itself. With hidden jjjjjj the program needs 10 questions. With the 26 words aaaaaa to zzzzzz it needs 26. No strategy can do better here, because every reply except 6 gives the same information, so an unlucky judge can keep the hidden word until last. The allowance of 10 assumes a list that is not like this.
- All 64 words over the letters a and b: with hidden bababa the program needs 4 questions and the brute force needs 22. With hidden bbbbbb the program needs 2 and the brute force needs 64.
- Words that repeat, or words that are not in the list, are outside the statement. A word outside the list wastes a question with the reply -1.

> [!NOTE] Interview corner
> **What to say aloud.** The judge is a black box, so I count questions and never read the hidden word. Asking in order can take `n` questions. Every reply is a filter: I keep only the words that would have given that same reply, and the asked word drops out. Among the survivors I ask the one whose largest reply group is smallest, so the list shrinks even when the judge is unkind.
>
> **Follow-ups.** Why not ask a random candidate? It works on average for friendly lists, and the minimax choice protects the worst reply. Is 10 always enough? No, the 26 words with no common place need 26 questions. Can the scoring be cheaper? Count, for each place, how often every letter occurs among the candidates, and ask the word made of typical letters, which costs about $6c$ per round. What if the average matters more than the worst case? Use the sum of the squared group sizes divided by `c`, which is the expected size of the surviving group. Why score only candidates? A word that is not a candidate can never be the answer, and with only 10 questions each one should have a chance to end the game.
>
> **Classic mistakes.** Keeping words with a reply of `m` or more instead of exactly `m` keeps the asked word alive, and the program then asks it again for ever. Counting the bucket for 6 as a worst case ranks every word by itself. Comparing letters anywhere in the word instead of in the same place, forgetting to count the questions, and asking a word outside the list are the other usual slips.

<Quiz id="q4" />

## What the hidden word teaches {#summary}

The greedy step in this problem is the choice of a question. The rule is to ask the candidate whose worst reply leaves the fewest candidates, and the filter keeps exactly the words that agree with the reply. On our list that took 3 questions where the brute force took 7. The cost of a round is quadratic in the number of live candidates, which is cheap, and the resource that matters is the number of questions.

The rule has no proof of finishing in 10 questions for every list. Lists with no common place defeat every strategy, and the allowance describes friendly lists. This is the usual situation for a greedy rule that is tested rather than proved, as described in [the exchange argument](/greedy-algorithms#exchange-argument).

As practice, replace the worst count by the expected size of the surviving group and compare the question counts on random lists. Print the candidates after every reply. Build a list of 11 words on which every strategy needs 11 questions.

<Quiz id="q5" />
