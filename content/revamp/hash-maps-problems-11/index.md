---
title: "Hash Maps, Round 2, 11: Counting Subsequence Matches by Buckets"
slug: "hash-maps-problems-11"
date: "2026-12-24"
updated: "2026-12-24"
description: "Counts how many words from a list are hidden inside a long text as subsequences, by reading the text once and keeping 26 buckets of words that wait for their next letter."
tags: [data-structures, algorithms, interview-problems, hash-maps, c]
series: "Data Structures and Algorithms"
series_order: 245
teaches: [lc792-number-of-matching-subsequences]
mentions: [open-addressing, linear-probing, primary-clustering, quadratic-probing]
prerequisites: [open-addressing, hash-maps-problems-10]
merged_from: []
---

A hash map sends each key to a slot, so that looking a key up costs a constant number of steps on average. The chapters on [hashing](/hashing#direct-addressing) and [open addressing](/open-addressing#one-array) show two ways to build one. The smallest case of the idea appears when the keys are the 26 small letters. The letter itself, 0 for `a` up to 25 for `z`, is then the slot, with no hash function and no collisions, and each slot can hold a list, as in [separate chaining](/hashing#chaining). The [previous chapter](/hash-maps-problems-10) used maps to rebuild an array and to count palindromes. This last chapter on hash maps has one medium problem, and its buckets hold words that are waiting for a letter.

## Counting the words hidden inside a text {#lc792}

Practise it on LeetCode: 792. Number of Matching Subsequences.

A text `s` of small letters and a list of `n` words are given. A word is hidden in `s` when some letters of `s` can be deleted, the rest kept in order, so that the word remains. Such a word is a subsequence of `s`: its letters occur in the text in the same order, with gaps allowed. The task is to count how many words of the list are hidden in `s`. A word that appears twice in the list counts twice. At the limits of the problem the text has up to 50000 letters and the list has up to 5000 words of up to 50 letters.

Our example is the text `acbdab`, whose letters sit at positions 0 to 5, and the five words `ab`, `abd`, `bb`, `dba` and `cad`. The word `ab` is hidden (the `a` at position 0, the `b` at position 2), and so are `abd` (positions 0, 2 and 3) and `bb` (positions 2 and 5). The word `dba` is not hidden: the `d` at position 3 and the `b` at position 5 are available, but no `a` follows position 5. The word `cad` is not hidden either, because after the `a` at position 4 there is no `d`. The answer is 3. Before reading on, check by hand that `bb` is hidden and find where the two letters `b` of the text are.

### Brute force {#lc792-brute}

The direct method tests each word on its own. Two positions walk along together, `i` over the text and `j` over the word. The position `i` moves at every step, and `j` moves only when `s[i]` equals `word[j]`. The word is hidden when `j` reaches the end of the word before the text runs out.

One test reads the whole text in the worst case, which is `length of s` steps, so `n` words cost `n` times that. At the limits of the problem this is 5000 times 50000, which is 250 million letter comparisons. The method is correct, and every word makes its own pass over a text that never changes.

<details><summary>Brute force program</summary>

```c title="hidden_words_brute.c"
#include <stdio.h>

/* Brute force: test every word on its own with a
   scan of the whole text (two pointers). Each test
   is O(length of s), so O(n * length of s) in all. */
static int is_hidden(const char *s, const char *word)
{
    int i = 0, j = 0;
    while (s[i] != '\0' && word[j] != '\0') {
        if (s[i] == word[j])
            j++;
        i++;
    }
    return word[j] == '\0';
}

int count_hidden_brute(const char *s, const char *words[], int n)
{
    int w, found = 0;
    for (w = 0; w < n; w++)
        found += is_hidden(s, words[w]);
    return found;
}

int main(void)
{
    const char *w[] = {"ab", "abd", "bb", "dba", "cad"};
    printf("%d words hidden\n", count_hidden_brute("acbdab", w, 5));
    return 0;
}
```

```text output-of="hidden_words_brute.c"
3 words hidden
```

</details>

<Quiz id="q1" />

### The key observation {#lc792-idea}

The text is fixed, so one reading of it should be enough for all the words together. Every word that is not yet finished is waiting for exactly one letter, the next letter it needs. A word with no letters matched waits for its first letter. After it matches one letter it waits for its second, and so on.

The plan is to keep 26 buckets, one for each letter, and to put each word into the bucket of the letter it waits for. The text is then read from left to right. At a text letter `c` the program takes everything out of bucket `c`. Each of those words has just matched one more letter. If that was its last letter, the word is hidden and the counter goes up. Otherwise the word moves into the bucket of its new next letter.

A word moves once for each of its letters, and a word that is never completed simply stays in a bucket until the text ends. The total work is therefore the length of the text plus the total length of all the words, which is about 300000 steps at the limits of the problem. The buckets are the chaining idea of hashing, applied to 26 keys: each bucket is a linked list, here stored in arrays so that no memory has to be allocated.

<Quiz id="q2" />

### The solution in C {#lc792-code}

Three arrays describe the whole state. The array `head` has 26 entries, and `head[c]` is the first word in the bucket of letter `c`, or -1 when the bucket is empty. The array `nxt` links the words of one bucket into a list, so `nxt[w]` is the word after `w` in its bucket. The array `pos` counts the letters of word `w` that are already matched. The size `MAXW` is the largest allowed number of words, 5000. The first block sets up the buckets.

```c id="lc792-core"
/* A text s and n words. Counts the words that are
   hidden in s as a subsequence (letters in order,
   gaps allowed). Buckets: head[c] is the list of
   words whose next wanted letter is c, as a linked
   list through nxt[]; pos[w] is how many letters of
   word w are matched so far. One pass over s. */
int count_hidden(const char *s,
                 const char *words[], int n)
{
    int head[26], nxt[MAXW], pos[MAXW];
    int c, w, i, found = 0;
    for (c = 0; c < 26; c++)
        head[c] = -1;
    for (w = 0; w < n; w++) {   /* each word waits */
        c = words[w][0] - 'a';  /* letter 1 */
        pos[w] = 0;
        nxt[w] = head[c];
        head[c] = w;
    }
```

The second block reads the text. At each text letter it takes the whole bucket out of `head` before it handles any word, so a word that needs the same letter again is put into the fresh bucket and waits for the next occurrence.

```c id="lc792-core-2"
    for (i = 0; s[i] != '\0'; i++) {
        int list;
        c = s[i] - 'a';
        list = head[c];         /* take the bucket */
        head[c] = -1;
        while (list != -1) {
            w = list;
            list = nxt[w];
            pos[w]++;
            if (words[w][pos[w]] == '\0') {
                found++;    /* whole word seen */
            } else {
                c = words[w][pos[w]] - 'a';
                nxt[w] = head[c];   /* wait again */
                head[c] = w;
            }
        }
    }
    return found;
}
```

<details><summary>Full program</summary>

```c title="hidden_words.c"
#include <stdio.h>
#include <string.h>

#define MAXW 5000

/* A text s and n words. Counts the words that are
   hidden in s as a subsequence (letters in order,
   gaps allowed). Buckets: head[c] is the list of
   words whose next wanted letter is c, as a linked
   list through nxt[]; pos[w] is how many letters of
   word w are matched so far. One pass over s. */
int count_hidden(const char *s,
                 const char *words[], int n)
{
    int head[26], nxt[MAXW], pos[MAXW];
    int c, w, i, found = 0;
    for (c = 0; c < 26; c++)
        head[c] = -1;
    for (w = 0; w < n; w++) {   /* each word waits */
        c = words[w][0] - 'a';  /* letter 1 */
        pos[w] = 0;
        nxt[w] = head[c];
        head[c] = w;
    }
    for (i = 0; s[i] != '\0'; i++) {
        int list;
        c = s[i] - 'a';
        list = head[c];         /* take the bucket */
        head[c] = -1;
        while (list != -1) {
            w = list;
            list = nxt[w];
            pos[w]++;
            if (words[w][pos[w]] == '\0') {
                found++;    /* whole word seen */
            } else {
                c = words[w][pos[w]] - 'a';
                nxt[w] = head[c];   /* wait again */
                head[c] = w;
            }
        }
    }
    return found;
}

int main(void)
{
    const char *w[] = {"ab", "abd", "bb", "dba", "cad"};
    printf("%d words hidden\n", count_hidden("acbdab", w, 5));
    return 0;
}
```

</details>

```text id="lc792-out" output-of="hidden_words.c"
3 words hidden
```

<SeeLink src="verify/see/hidden_words.c" output="lc792-out" label="Step through this in See" />

### Trace on our example {#lc792-trace}

The trace shows the buckets after each text letter. Words are numbered by their place in the list: `w0` is `ab`, `w1` is `abd`, `w2` is `bb`, `w3` is `dba` and `w4` is `cad`. In the notation `w1(a|bd)` the letters before the bar are matched and the letters after it are still wanted.

At the setup every word waits in the bucket of its first letter. Pushing at the front of a list reverses the order, so bucket `a` reads `w1` then `w0`. The order inside a bucket changes the order of the work and leaves the result the same.

1. Text letter `a` at position 0. Bucket `a` holds `w1` and `w0`. Both match one letter and move to bucket `b`. The counter stays at 0.
2. Text letter `c` at position 1. Only `w4`, `cad`, waits for `c`. It matches one letter and moves to bucket `a`.
3. Text letter `b` at position 2. Bucket `b` holds three words. `w0`, `ab`, matches its second letter, so the counter becomes 1. `w1`, `abd`, matches two letters and moves to bucket `d`. `w2`, `bb`, matches one letter and goes back into bucket `b`, now to wait for the next `b`.
4. Text letter `d` at position 3. `w1` completes `abd` and the counter becomes 2. `w3`, `dba`, matches its `d` and waits for `b`.
5. Text letter `a` at position 4. Only `w4` waits for `a`. It has matched `ca` and waits for `d`.
6. Text letter `b` at position 5. `w3` matches `db` and waits for `a`. `w2` completes `bb` and the counter becomes 3.

The text is finished. Words `w3` and `w4` are still waiting, for an `a` and a `d` that never come, so the answer is 3, in agreement with the brute force. Over the whole run, the words moved 11 times, which is the number of letters that were matched: 2 for `ab`, 3 for `abd`, 2 for `bb`, 2 for `dba` and 2 for `cad`.

<details><summary>Trace of the run</summary>

```text id="lc792-trace" output-of="hidden_words_trace.c"
setup: every word waits in the bucket of its first letter
  buckets: a: w1(|abd) w0(|ab); b: w2(|bb); c: w4(|cad); d: w3(|dba);  found = 0
s[0] = 'a': take bucket a
    w1 "abd": matched 1 of 3, now waits for 'b'
    w0 "ab": matched 1 of 2, now waits for 'b'
  buckets: b: w0(a|b) w1(a|bd) w2(|bb); c: w4(|cad); d: w3(|dba);  found = 0
s[1] = 'c': take bucket c
    w4 "cad": matched 1 of 3, now waits for 'a'
  buckets: a: w4(c|ad); b: w0(a|b) w1(a|bd) w2(|bb); d: w3(|dba);  found = 0
s[2] = 'b': take bucket b
    w0 "ab": matched 2 of 2, whole word seen, found = 1
    w1 "abd": matched 2 of 3, now waits for 'd'
    w2 "bb": matched 1 of 2, now waits for 'b'
  buckets: a: w4(c|ad); b: w2(b|b); d: w1(ab|d) w3(|dba);  found = 1
s[3] = 'd': take bucket d
    w1 "abd": matched 3 of 3, whole word seen, found = 2
    w3 "dba": matched 1 of 3, now waits for 'b'
  buckets: a: w4(c|ad); b: w3(d|ba) w2(b|b);  found = 2
s[4] = 'a': take bucket a
    w4 "cad": matched 2 of 3, now waits for 'd'
  buckets: b: w3(d|ba) w2(b|b); d: w4(ca|d);  found = 2
s[5] = 'b': take bucket b
    w3 "dba": matched 2 of 3, now waits for 'a'
    w2 "bb": matched 2 of 2, whole word seen, found = 3
  buckets: a: w3(db|a); d: w4(ca|d);  found = 3
answer 3
3 words hidden
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc792-cost}

The setup puts each of the `n` words into a bucket, which takes $O(n)$ steps. The loop over the text runs once for each text letter and empties one bucket at each step, which is $O(\text{length of } s)$ for the loop itself. Inside it, a word is handled once for each letter it matches, and each handling takes constant time, so the words together cost at most the sum of their lengths. The time is $O(\text{length of } s + \text{total letters of all words})$. At the limits that is 50000 plus up to 250000, against 250 million for the brute force. The space is $O(n)$, from `nxt` and `pos`, plus 26 entries for `head`. The words themselves are not copied.

Edge cases:

- An empty text gives 0. The loop never runs and every word stays in its first bucket.
- An empty list of words gives 0, since nothing is ever put into a bucket.
- A word longer than the text can never be completed. For the text `ab` and the words `abc`, `ab`, `ab`, the answer is 2, because the repeated word `ab` counts twice.
- A word with a repeated letter, such as `aa` in the text `aaaa`, enters bucket `a` twice. The bucket is emptied before its words are handled, so `aa` waits for the next `a`, and one text letter never advances a word twice.
- A letter that does not occur in the text, such as `z`, leaves its words waiting for ever, and they are not counted.
- A word equal to the whole text is hidden. Capital letters or arbitrary bytes only need more buckets, for example 256.

> [!NOTE] Interview corner
> **What to say aloud.** I read the text once. Each unfinished word waits for one letter, so I keep 26 buckets and put every word into the bucket of its next letter. At a text letter I take that bucket, advance each word by one letter and file it again, or count it if it is complete. The work is the length of the text plus the total length of the words, instead of the length of the text times the number of words.
>
> **Follow-ups.** The second fast method stores, for each letter, the sorted list of its positions in the text. For a word, it walks the letters and uses [binary search](/binary-search) to find the first position after the previous one, which costs $O(\text{total letters} \cdot \log(\text{length of } s))$. It suits a fixed text with words that arrive one at a time. If the text arrives as a stream, the buckets still work letter by letter and the positions method does not. If many words are duplicates, count each different word once and multiply by how often it occurs, using a map from word to count. For capital letters or other bytes, use 256 buckets.
>
> **Classic mistakes.** Not clearing the bucket before its words are handled lets a word that needs the same letter twice advance twice on one text letter, so `bb` would be found in the text `b`. Pushing words onto the bucket that is being walked can loop for ever. Running the two-position test for every word is the slow method again. Counting a word when its first letter matches, instead of its last, gives too many. Forgetting that duplicates in the list count separately gives too few.

<Quiz id="q4" />

## Words waiting for letters {#waiting}

The chapter used the hash map idea in its smallest form: the letter is the key, a list is the value, and moving an item from one list to another is the whole algorithm. Reading the text once and letting every word wait for its next letter reduced 250 million comparisons to a few hundred thousand steps. The same shape works whenever many patterns must be matched against one stream of input, with the next thing each pattern needs as the key. To practise, write the positions-and-binary-search version and compare its counts with this one on random texts, and then change the program so that a word listed twice is stored once with a frequency.
