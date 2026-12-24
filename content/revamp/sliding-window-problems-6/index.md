---
title: "Sliding Window 6: All Anagram Windows and Best Cards from Both Ends"
slug: "sliding-window-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Two fixed-window problems. The first lists every window of a text that is a rearrangement of a pattern, using one counter of matching letters so each slide takes constant time. The second takes the best k cards from the two ends of a row by finding the cheapest window of the cards left behind."
tags: [data-structures, algorithms, interview-problems, sliding-window, c]
series: "Data Structures and Algorithms"
series_order: 39
teaches: [lc438-find-all-anagrams-in-a-string, lc1423-maximum-points-you-can-obtain-from-cards]
mentions: [two-pointers, opposite-end-pointers, read-write-pointers, two-sum-sorted]
prerequisites: [array-problem-patterns, sliding-window-problems-5]
merged_from: []
---

A fixed window of length $m$ slides along an array one step at a time. One element enters, one leaves, and whatever the window summarises is updated in constant time instead of being rebuilt. The [fixed-window section](/array-problem-patterns#fixed-window) keeps a running sum this way, and the [previous chapter](/sliding-window-problems-5) kept 26 letter counts and compared all 26 after every slide to decide whether a window was a rearrangement of a pattern.

This chapter pushes the idea in two directions. The first problem replaces the 26-step comparison by a single counter that is repaired only for the two letters that changed, so that every matching window of a long text can be reported cheaply. The second problem does not look like a window problem at all, because the cards are taken from the two ends of a row. The cards that stay behind form a window, and spotting that window is the whole solution.

## Every window that is a rearrangement of the pattern {#lc438}

Practise it on LeetCode: 438. Find All Anagrams in a String.

You are given a pattern $p$ of $m$ lowercase letters and a text $s$ of $n$ lowercase letters. A window of $s$ is a run of $m$ consecutive letters. A window is a rearrangement of $p$ when it uses the same letters with the same counts, in any order. List the start position of every such window in increasing order and report how many there are. If $m$ is larger than $n$ there are none, and we assume $m$ is at least 1.

Our example is the pattern aba, so $m$ is 3, and the text abaxbaab, so $n$ is 8. The text has 6 windows of length 3. The windows at positions 0, 4 and 5 are aba, baa and aab, and each has two a and one b. The windows bax, axb and xba at positions 1, 2 and 3 contain an x, so they fail. The answer is 3 windows, starting at 0, 4 and 5. The pattern repeats the letter a on purpose: comparing sets of letters would accept abb, so the counts matter.

### Brute force {#lc438-brute}

The direct method visits every start position $i$ from 0 to $n - m$, counts the letters of $p$ and of the window from scratch, and compares the 26 pairs of counts. Each start costs about $m + 26$ steps and there are $n - m + 1$ starts. For a text of 30000 letters and a pattern of 15000 letters that is 15001 starts times 15026 steps, about 225 million steps. The program below does this and finds the same three windows.

<details><summary>Brute force program</summary>

```c title="anagram_windows_brute.c"
#include <stdio.h>
#include <string.h>

/* Every start i: count the letters of p and of s[i..i+m-1]
   from scratch and compare all 26. */
int anagram_windows_brute(const char *p,
                          const char *s,
                          int out[])
{
    int m = (int)strlen(p);
    int n = (int)strlen(s);
    int i, j, c, found = 0;
    if (m < 1)
        return 0;
    for (i = 0; i + m <= n; i++) {
        int need[26] = {0}, have[26] = {0};
        int ok = 1;
        for (j = 0; j < m; j++) {
            need[p[j] - 'a']++;
            have[s[i + j] - 'a']++;
        }
        for (c = 0; c < 26; c++)
            if (need[c] != have[c])
                ok = 0;
        if (ok)
            out[found++] = i;
    }
    return found;
}

int main(void)
{
    int out[20], k, i;
    k = anagram_windows_brute("aba", "abaxbaab", out);
    printf("%d windows:", k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

```text output-of="anagram_windows_brute.c"
3 windows: 0 4 5
```

</details>

### The key observation {#lc438-idea}

The window is a rearrangement of $p$ exactly when all 26 pairs agree, where `need[c]` is how often letter c occurs in the pattern and `have[c]` is how often it occurs in the current window. Comparing all 26 pairs after every slide costs 26 steps per slide, which is acceptable but wasteful, because a slide changes only two entries of `have`. The entering letter changes one pair and the leaving letter changes another.

So we keep a counter `matched`, the number of letters whose pair currently agrees. The window is a hit when `matched` equals 26. Before changing `have[c]` for a letter c, we subtract 1 from `matched` if that pair agrees now. After the change we add 1 if it agrees. Only the pair of c is touched, so each update takes constant time.

At the start `have` is all zeros. A letter agrees when its need is also 0, so `matched` starts as the number of letters that do not occur in the pattern. For aba these are 24 letters, everything except a and b.

### The solution in C {#lc438-code}

The function first counts the pattern into `need` and sets `matched`. The line `matched += need[c] == 0;` relies on a C comparison being worth 1 when true and 0 when false, so it adds 1 for every letter the pattern does not use.

The main loop visits every position $i$ of the text. The letter `s[i]` enters the window, with the subtract, change, add pattern from the previous section. From $i = m$ onwards the window would be one letter too long, so the letter `s[i - m]` leaves, with the same three lines. After that the window is `s[i - m + 1 .. i]`, and when `matched` is 26 its start `i - m + 1` is written to `out`. For $i$ smaller than $m - 1$ the window is still filling and cannot be a hit, because it holds fewer letters than the pattern and the two count arrays have different totals. The array `out` must have room for $n - m + 1$ positions.

```c id="lc438-setup"
int anagram_windows(const char *p,
                    const char *s,
                    int out[])
{
    int need[26] = {0}, have[26] = {0};
    int m = (int)strlen(p);
    int n = (int)strlen(s);
    int i, c, matched = 0, found = 0;
    if (m < 1 || m > n)
        return 0;
    for (i = 0; i < m; i++)
        need[p[i] - 'a']++;
    for (c = 0; c < 26; c++)
        matched += need[c] == 0;
```

The second part is the main loop, which moves the window over the text and keeps `matched` up to date.

```c id="lc438-loop"
    for (i = 0; i < n; i++) {
        c = s[i] - 'a';  /* s[i] enters */
        matched -= have[c] == need[c];
        have[c]++;
        matched += have[c] == need[c];
        if (i >= m) {
            c = s[i - m] - 'a'; /* leaves */
            matched -= have[c] == need[c];
            have[c]--;
            matched += have[c] == need[c];
        }
        if (matched == 26)
            out[found++] = i - m + 1;
    }
    return found;
}
```

<details><summary>Full program</summary>

```c title="anagram_windows.c"
#include <stdio.h>
#include <string.h>

/* p and s hold lowercase letters. Writes the start of every
   window of s that is a rearrangement of p into out[],
   in increasing order, and returns how many there are. */
int anagram_windows(const char *p,
                    const char *s,
                    int out[])
{
    int need[26] = {0}, have[26] = {0};
    int m = (int)strlen(p);
    int n = (int)strlen(s);
    int i, c, matched = 0, found = 0;
    if (m < 1 || m > n)
        return 0;
    for (i = 0; i < m; i++)
        need[p[i] - 'a']++;
    for (c = 0; c < 26; c++)
        matched += need[c] == 0;
    for (i = 0; i < n; i++) {
        c = s[i] - 'a';  /* s[i] enters */
        matched -= have[c] == need[c];
        have[c]++;
        matched += have[c] == need[c];
        if (i >= m) {
            c = s[i - m] - 'a'; /* leaves */
            matched -= have[c] == need[c];
            have[c]--;
            matched += have[c] == need[c];
        }
        if (matched == 26)
            out[found++] = i - m + 1;
    }
    return found;
}

int main(void)
{
    int out[20], k, i;
    k = anagram_windows("aba", "abaxbaab", out);
    printf("%d windows:", k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
```

</details>

```text id="lc438-out" output-of="anagram_windows.c"
3 windows: 0 4 5
```

<SeeLink src="verify/see/anagram_windows.c" output="lc438-out" label="Step through this in See" />

### Trace on our example {#lc438-trace}

The trace shows, for each $i$, the entering and leaving letters, the counts of a, b and x in the window, and `matched`.

At the start `matched` is 24. Position 0 brings in a, giving `have[a]` equal to 1 while `need[a]` is 2, so nothing agrees yet and `matched` stays 24. Position 1 brings in b, and that pair now agrees (1 and 1), so `matched` becomes 25. Position 2 brings in the second a, whose pair now agrees (2 and 2), so `matched` becomes 26 and the window aba starting at 0 is reported.

Position 3 is the instructive step. The letter x enters and its pair stops agreeing (1 against 0), so `matched` drops to 25. The first letter a leaves, its pair stops agreeing (1 against 2), and `matched` drops to 24. At position 4 the letter b enters, its pair stops agreeing (2 against 1), and `matched` drops to 23. The old b leaves, its pair agrees again (1 and 1), and `matched` returns to 24. Position 5 works the same way with a: the entering a repairs the pair (2 and 2) and `matched` becomes 25, then the leaving a breaks it again and `matched` is 24. The windows axb and xba are not hits. At position 6 an a enters and the x leaves. The entering a repairs its pair (25) and the leaving x repairs the pair of x (1 against 0 becomes 0 against 0), so `matched` reaches 26 and the window baa starting at 4 is reported. At position 7 the b enters (25) and the old b leaves (26), so `matched` is 26 again and the window aab starting at 5 is reported. The result is 3 windows at 0, 4 and 5.

<details><summary>Trace of the run</summary>

```text id="lc438-trace" output-of="anagram_windows_trace.c"
p = aba (m = 3), s = abaxbaab (n = 8)
need: a=2 b=1 x=0, other 23 letters 0; matched at start = 24
 i enters leaves  have a b x  matched  window  hit
 0   a      -       1 0 0       24    a       no
 1   b      -       1 1 0       25    ab      no
 2   a      -       2 1 0       26    aba     yes
 3   x      a       1 1 1       24    bax     no
 4   b      b       1 1 1       24    axb     no
 5   a      a       1 1 1       24    xba     no
 6   a      x       2 1 0       26    baa     yes
 7   b      b       2 1 0       26    aab     yes
3 windows: 0 4 5
```

</details>

<Quiz id="q1" />

### Cost and edge cases {#lc438-cost}

The pattern is counted in $m$ steps and `matched` is set up in 26 steps. The main loop runs $n$ times and each pass does at most two letter updates of a few comparisons each. The total is about $n + m + 26$ steps, which is $\Theta(n + m)$. For the 30000-letter text and 15000-letter pattern this is 45026 steps, against about 225 million for the direct method and 780000 for the version that compares 26 counts per slide. The extra memory is the two arrays of 26 integers, a constant, plus the output.

Edge cases: a pattern longer than the text gives 0 windows, which the guard handles. A one-letter pattern in aaaa reports 4 windows at 0, 1, 2 and 3, so overlapping hits are all kept. A pattern whose letters never occur in the text, such as xyz in abcabc, gives 0. A repeated letter works because the counts matter: aab in abaaba matches 4 windows, since every window of length 3 there has two a and one b. An empty text gives 0, and an empty pattern is excluded by the guard.

> [!NOTE] Interview corner
> **What to say aloud.** "The window has the pattern's length. I keep letter counts for the pattern and for the window, and a counter of how many of the 26 letters have equal counts. Each slide changes two letters, so I fix the counter for those two and test whether it is 26. That is linear in the text and the pattern, and every hit is reported, overlapping ones too."
>
> **Usual follow-ups.** Why not compare all 26 counts at every slide? That also works and costs 26 steps per slide, but the counter generalises to large alphabets. What if the text is Unicode? Use a hash map for the counts, and let `matched` count the distinct letters of the pattern whose counts agree. Why can `matched` not reach 26 while the window is filling? The window has fewer letters than the pattern, so the totals of the two count arrays differ. How much memory does the output need? At most $n - m + 1$ positions, or print them as they are found.
>
> **Classic mistakes.** Updating `matched` by recomputing it from all letters is correct but loses the speed. Forgetting the leaving letter gives wrong answers as soon as the text is longer than the pattern. Letting the leaving letter start at $i > m$ instead of $i \ge m$ keeps a window one letter too long. Comparing sets of letters instead of counts accepts abb for aab. Reporting $i$ instead of $i - m + 1$ gives the end of the window instead of its start.

<Quiz id="q2" />

## The best total from k cards taken at the two ends {#lc1423}

Practise it on LeetCode: 1423. Maximum Points You Can Obtain from Cards.

A row of $n$ cards carries integer values $c[0], \dots, c[n-1]$. You take exactly $k$ cards, with $k$ between 0 and $n$. Each time you take the card at the left end or the card at the right end of what remains. Find the largest total you can collect. The values may be negative, and we assume the totals fit in an `int`.

Our row is 4, 9, 1, 2, 3, 8, 6, so $n$ is 7, and $k$ is 3. Taking 4 and 9 from the left and 6 from the right gives 19. Taking three cards from the right gives 6 + 8 + 3 = 17, and three from the left gives 4 + 9 + 1 = 14. The answer is 19.

### Brute force {#lc1423-brute}

Try every split: take $i$ cards from the left and $k - i$ from the right, for $i$ from 0 to $k$, and add each total up from scratch. There are $k + 1$ splits and each takes $k$ additions, so $k(k + 1)$ additions in all. With $n$ and $k$ both equal to 100000 this is 10000100000 additions. The program below returns 19 on our row.

<details><summary>Brute force program</summary>

```c title="end_cards_brute.c"
#include <stdio.h>

/* Every split: i cards from the left, k - i from the right,
   each total added up from scratch. */
int end_cards_brute(const int c[], int n,
                    int k)
{
    int i, j, best = 0, first = 1;
    for (i = 0; i <= k; i++) {
        int sum = 0;
        for (j = 0; j < i; j++)
            sum += c[j];
        for (j = 0; j < k - i; j++)
            sum += c[n - 1 - j];
        if (first || sum > best)
            best = sum;
        first = 0;
    }
    return best;
}

int main(void)
{
    int c[] = {4, 9, 1, 2, 3, 8, 6};
    printf("best total: %d\n", end_cards_brute(c, 7, 3));
    return 0;
}
```

```text output-of="end_cards_brute.c"
best total: 19
```

</details>

### The key observation {#lc1423-idea}

Whatever you take from the two ends, the cards you leave behind are consecutive, because you only ever remove cards from the ends and the middle stays together. They form a window of length $w = n - k$. The total you collect is the total of all cards minus the total of that window. Collecting as much as possible therefore means leaving behind the cheapest window of length $w$.

This is the fixed-window sum from the earlier chapters with a minimum instead of a maximum. Compute the first window, slide it along, and keep the smallest sum seen. The answer is the total of all cards minus that smallest sum.

<Quiz id="q3" />

### The solution in C {#lc1423-code}

The function computes `w`, the total of all cards, and the sum of the first window `c[0..w-1]`, which is also the first value of `low`. The loop then slides the window: card `c[i]` enters, card `c[i - w]` leaves, and `sum` is updated by adding the difference. Whenever `sum` is below `low`, the window is the cheapest so far. The function returns `total - low`.

```c title="end_cards.c"
#include <stdio.h>

/* Take exactly k cards from the two ends of c[0..n-1]
   (0 <= k <= n). Returns the largest total possible. */
int end_cards(const int c[], int n, int k)
{
    int w = n - k;  /* cards left behind */
    int total = 0, sum = 0, low, i;
    for (i = 0; i < n; i++)
        total += c[i];
    for (i = 0; i < w; i++)
        sum += c[i];  /* first window */
    low = sum;
    for (i = w; i < n; i++) {  /* slide */
        sum += c[i] - c[i - w];
        if (sum < low)
            low = sum;
    }
    return total - low;
}

int main(void)
{
    int c[] = {4, 9, 1, 2, 3, 8, 6};
    printf("best total: %d\n", end_cards(c, 7, 3));
    return 0;
}
```

```text id="lc1423-out" output-of="end_cards.c"
best total: 19
```

<SeeLink src="verify/see/end_cards.c" output="lc1423-out" label="Step through this in See" />

### Trace on our example {#lc1423-trace}

For the row 4, 9, 1, 2, 3, 8, 6 with $k$ equal to 3, the window length is 4 and the total of all seven cards is 33. The first window `c[0..3]` is 4, 9, 1, 2 with sum 16, so `low` is 16.

At $i = 4$ the card 3 enters and the card 4 leaves, so the sum becomes 16 + 3 - 4 = 15 for the window `c[1..4]`, and `low` becomes 15. At $i = 5$ the card 8 enters and the card 9 leaves, so the sum is 15 + 8 - 9 = 14 for `c[2..5]`, and `low` becomes 14. At $i = 6$ the card 6 enters and the card 1 leaves, so the sum is 14 + 6 - 1 = 19 for `c[3..6]`, which is not below 14. The cheapest window is `c[2..5]`, the cards 1, 2, 3, 8, and the answer is 33 - 14 = 19. The cards taken are 4, 9 and 6, which add up to 19 as well.

<details><summary>Trace of the run</summary>

```text id="lc1423-trace" output-of="end_cards_trace.c"
n = 7, k = 3, window w = n - k = 4, total = 33
first window c[0..3]: sum 16, low 16
 i enters leaves  sum  window    low
 4      3      4   15  c[1..4]   15
 5      8      9   14  c[2..5]   14
 6      6      1   19  c[3..6]   14
best total: 33 - 14 = 19
```

</details>

### Cost and edge cases {#lc1423-cost}

Computing the total takes $n$ additions, the first window takes $w$, and each of the $k$ slides takes one addition and one subtraction. The sum is $n + w + 2k$, at most $3n$ operations, so the time is $\Theta(n)$ and the extra space is constant. The direct method is $\Theta(k^2)$. For $n$ and $k$ both equal to 100000 the window method needs at most 300000 operations, against more than 10 billion.

Edge cases: with $k$ equal to $n$ the window is empty, `low` is 0 and the answer is the total, 33 for our row. With $k$ equal to 0 the window is the whole row and the answer is 0. With $k$ equal to 1 the answer is the larger end, which is 6 for our row. For one card and $k = 1$ the answer is that card. If all cards are equal, say four cards of 5 with $k = 2$, the answer is 10. A large card in the middle, as in 1, 100, 1, 1 with $k = 2$, is handled without special code: the total is 103, the cheapest window of length 2 is the last pair 1, 1 with sum 2, and the answer is 101, which means taking the first two cards.

> [!NOTE] Interview corner
> **What to say aloud.** "The cards I do not take form one block of $n - k$ consecutive cards. Maximising what I take means minimising that block. So I slide a window of that length, keep the smallest sum, and subtract it from the total of all cards. It is linear time and constant space."
>
> **Usual follow-ups.** Why is the leftover block consecutive? Cards only leave from the ends. Is there another way? Yes: prefix sums of the first $k$ cards and suffix sums of the last $k$ cards give each of the $k + 1$ splits in constant time, which is also linear. Do the values need to be positive? No, the argument about the leftover window never uses the sign. What about overflow? The total of all $n$ values must fit in `int`; for 100000 values of at most 10000 it is at most one billion, and larger inputs need `long long`.
>
> **Classic mistakes.** Sliding a window of length $k$ over the row instead of $n - k$ answers a different question. Forgetting that $k = n$ gives an empty window with sum 0 loses the case where everything is taken. Taking the largest window sum instead of the smallest returns the wrong total.

<Quiz id="q4" />

## Two ways a fixed window shows up {#carry-away}

Both problems slide a window of fixed length over an array. In the first, the window is the object being tested, and the work per slide shrinks from 26 steps to a constant by tracking only what changed: a counter of letters whose counts agree, updated for the entering letter and the leaving letter. Every hit is reported, so overlapping windows appear in the output. In the second, the window is the part you do not take, and the problem about the ends of the row turns into the minimum-sum window of length $n - k$. When a problem asks for a best choice from the two ends of a sequence, ask what remains in the middle.

Both run in linear time with constant extra space. The next chapters leave the array patterns behind and start on linked lists.

<Quiz id="q5" />
