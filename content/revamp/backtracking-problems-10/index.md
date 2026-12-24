---
title: "Backtracking, Round 2, 10: Fewest Removals to Valid Brackets"
slug: "backtracking-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find every string that results from removing the fewest brackets from a text so that its round brackets match, using a remove-or-keep backtracking search that is guided by two counts from a single scan."
tags: [data-structures, algorithms, interview-problems, backtracking, c]
series: "Data Structures and Algorithms"
series_order: 326
teaches: [lc301-remove-invalid-parentheses]
mentions: [state-space-tree, backtracking, pruning, subsets-permutations-generation]
prerequisites: [backtracking, backtracking-problems-9]
merged_from: []
---

The [backtracking chapter](/backtracking#choose-explore-unchoose) builds an answer one choice at a time: choose, explore everything that can follow, and unchoose. The [state-space tree](/backtracking#state-space-tree) of such a search is a tree of choices, and [pruning](/backtracking#combinations) cuts a branch as soon as it cannot lead to an answer. When every position has two choices, take it or leave it, the tree is the one from [every selection from a list](/backtracking-problems-1#lc78). The previous chapter filled a [sudoku grid](/backtracking-problems-9#lc37) and cut the tree with sets of digits. This chapter has one problem. The choice at each character is to remove it or to keep it, and the cuts come from two counts that one scan of the text produces.

## Fewest removals to valid brackets {#lc301}

Practise it on LeetCode: 301. Remove Invalid Parentheses.

A text consists of round brackets and lowercase letters. We may remove brackets, and letters always stay. After the removals the brackets must match. Reading from the left there are never more closing brackets than opening brackets so far, and at the end every opening bracket has been closed. We must remove as few brackets as possible and return every different string that we can obtain with that smallest number of removals. The order of the list does not matter. A text without brackets is already fine, and for the empty text the answer is a list that holds the empty string.

Our example is `(a)())`, which has six characters at the positions 0 to 5. It has one closing bracket too many, so exactly one removal is needed. We can remove the closing bracket at position 2 and obtain `(a())`. We can also remove one of the two closing brackets at the positions 4 and 5, and both choices give the same string `(a)()`, which is listed once. Removing an opening bracket cannot help, because then a closing bracket would have nothing to close. So the answer has 2 strings.

### Brute force {#lc301-brute}

Every subset of the characters is a candidate set of removals. For a text of `n` characters there are 2^n subsets. The brute force goes through all of them as bit masks, skips a mask that would remove a letter, builds the remaining string, and tests with one scan whether the brackets match. It remembers only the longest valid strings, because the longest ones come from the fewest removals, and at the end it sorts them and drops duplicates.

Each of the 2^n masks costs O(n) to build and to test, so the time is O(n 2^n). Our example has 64 masks. A text of 20 characters has 1,048,576 masks, and the mask loop does not look at the text until it has built a candidate, so it cannot stop early.

<details><summary>Brute force program</summary>

```c title="fewest_removals_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXS 32        /* longest string + 1 */
#define MAXR 2000      /* most results returned */
#define MAXB 70000     /* most valid strings collected before duplicates go */

/* 1 when the brackets of t match: never more ) than ( so far, and none open at the end */
static int brackets_ok(const char *t)
{
    int open = 0, i;
    for (i = 0; t[i]; i++) {
        if (t[i] == '(')
            open++;
        else if (t[i] == ')') {
            if (open == 0)
                return 0;
            open--;
        }
    }
    return open == 0;
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

static char keep[MAXB][MAXS];

/* Tries every subset of the brackets as the ones to remove (2^n masks over all positions; a mask
   that removes a letter is skipped), keeps the valid results of the greatest length, then sorts
   them and drops the duplicates. The results come out in dictionary order. */
int fewest_removals_brute(const char *s,
                          char out[][MAXS])
{
    int n = (int)strlen(s), cnt = 0, best = -1;
    int i, k, len;
    long m;
    char t[MAXS];
    for (m = 0; m < (1L << n); m++) {
        len = 0;
        for (i = 0; i < n; i++) {
            if (m >> i & 1) {
                if (s[i] != '(' && s[i] != ')')
                    break;
            } else
                t[len++] = s[i];
        }
        if (i < n)
            continue;
        t[len] = '\0';
        if (!brackets_ok(t))
            continue;
        if (len > best) {
            best = len;
            cnt = 0;
        }
        if (len == best && cnt < MAXB)
            strcpy(keep[cnt++], t);
    }
    qsort(keep, (size_t)cnt, sizeof keep[0],
          cmp_str);
    for (k = 0, i = 0; i < cnt; i++)
        if (i == 0
            || strcmp(keep[i], keep[i - 1]) != 0) {
            if (k < MAXR)
                strcpy(out[k], keep[i]);
            k++;
        }
    return k;
}

int main(void)
{
    static char out[MAXR][MAXS];
    const char *s = "(a)())";
    int cnt = fewest_removals_brute(s, out), k;
    printf("input: %s\n", s);
    for (k = 0; k < cnt; k++)
        printf("%s\n", out[k]);
    printf("%d results\n", cnt);
    return 0;
}
```

```text output-of="fewest_removals_brute.c"
input: (a)())
(a())
(a)()
2 results
```

</details>

### The key observation {#lc301-idea}

The first observation is that one scan tells us exactly how many brackets must go. Walk through the text from the left and keep `l`, the number of opening brackets that are still open. An opening bracket increases `l`. A closing bracket decreases `l` when `l` is above 0, because it has a partner. When `l` is 0 the closing bracket has nothing to close, and we count it in `r`. At the end `l` opening brackets never found a partner and `r` closing brackets never found one. Every one of these `l + r` brackets has to be removed, because each of them breaks the matching in every string that contains it. Removing them is also enough, so the fewest number of removals is `l + r`, and we need exactly `l` removals of opening brackets and `r` removals of closing brackets.

On our example the scan gives `l = 0` and `r = 1`, which matches what we saw: one closing bracket too many.

A common mistake is to subtract the number of opening brackets from the number of closing brackets. The text `)(` has one of each, and still both brackets must go, because the closing bracket comes first. The scan gives `l = 1` and `r = 1`.

The second observation turns the two counts into a search. We go through the characters from left to right, and at each character we decide to remove it or to keep it, as in a subset search. The counts act as budgets, with three rules.

1. An opening bracket can be removed only while `l` is above 0, and a closing bracket only while `r` is above 0. Each removal lowers the budget of its kind.
2. A kept opening bracket raises `open`, the number of kept opening brackets that are not yet closed. A kept closing bracket is allowed only when `open` is above 0, and then it lowers `open`. If `open` is 0, the kept prefix would have a closing bracket with nothing to close, so the branch is cut at once.
3. At the end of the text the result is accepted when `l`, `r` and `open` are all 0.

The run of equal brackets needs a closer look. A run of equal brackets, such as the two closing brackets at the positions 4 and 5 of our example, would produce the same string twice, once for each bracket we remove. We prevent this by allowing the removal of a bracket only when the character before it is different, or when the character before it was removed as well. From a run of equal brackets the search therefore removes only the first few of them, a prefix of the run, and each different string is built exactly once. The flag `gone` records whether the previous character was removed.

There is no undo line in this search. The state `l`, `r`, `open`, `gone` and `len` is passed by value to the recursive call, and `buf[len]` is simply overwritten by whichever character comes next at that place. The number `len` says how much of `buf` is valid.

<Quiz id="q1" />

### The solution in C {#lc301-code}

The solution has three functions. The function `fewest_removals` is the entry point: it calls a scan and then starts the search at position 0 with the budgets from the scan.

```c id="lc301-core"
/* Every different string made from s by removing the
   fewest brackets so that the brackets match. Returns
   how many there are; they are stored in out. */
int fewest_removals(const char *s, char out[][MAXS])
{
    char buf[MAXS];
    int l, r, cnt = 0;
    surplus(s, &l, &r);
    go(s, 0, l, r, 0, 0, buf, 0, out, &cnt);
    return cnt;
}
```

The scan `surplus` is the first observation in code. It computes `l` and `r` in one pass.

```c id="lc301-surplus"
/* One scan. l is how many ( are still open at the end,
   r is how many ) arrive when nothing is open. Exactly
   these must go: no fewer, and never more. */
static void surplus(const char *s, int *l, int *r)
{
    int i;
    *l = *r = 0;
    for (i = 0; s[i]; i++) {
        if (s[i] == '(')
            (*l)++;
        else if (s[i] == ')') {
            if (*l > 0)
                (*l)--;
            else
                (*r)++;
        }
    }
}
```

The search `go` decides character `i`. In the first part it handles the end of the text and the two ways of removing a bracket. The parameters `l` and `r` are the remaining budgets, `open` counts the kept opening brackets that are not yet closed, `gone` tells whether `s[i - 1]` was removed, and `buf[0..len)` holds the characters kept so far.

```c id="lc301-go-1"
/* Decides character i of s: remove it, or keep it.
   l and r: brackets of each kind still to remove.
   open: kept ( that are not closed yet.
   gone: 1 when s[i - 1] was removed.
   buf[0..len) holds the characters kept so far. */
static void go(const char *s, int i, int l, int r,
               int open, int gone, char *buf,
               int len, char out[][MAXS], int *cnt)
{
    char c = s[i];
    if (c == '\0') {
        if (l == 0 && r == 0 && open == 0
            && *cnt < MAXR) {
            buf[len] = '\0';
            strcpy(out[*cnt], buf);
            (*cnt)++;
        }
        return;
    }
```

At the end of the text, the result is copied out when all three counters are 0. The copy is needed because `buf` changes later. The two removal branches follow the same pattern. The test `s[i - 1] != c || gone` is the run rule, and the recursive call passes the budget lowered by one, `gone` set to 1 and `len` unchanged, because nothing was added to `buf`.

The second part keeps the character. A letter is always kept. An opening bracket is kept with `open + 1`. A closing bracket is kept only when `open` is above 0, which is the cut of the second rule.

```c id="lc301-go-2"
    if (c == '(' && l > 0
        && (i == 0 || s[i - 1] != c || gone))
        go(s, i + 1, l - 1, r, open, 1,
           buf, len, out, cnt);
    if (c == ')' && r > 0
        && (i == 0 || s[i - 1] != c || gone))
        go(s, i + 1, l, r - 1, open, 1,
           buf, len, out, cnt);
    buf[len] = c;
    if (c == '(')
        go(s, i + 1, l, r, open + 1, 0,
           buf, len + 1, out, cnt);
    else if (c == ')') {
        if (open > 0)
            go(s, i + 1, l, r, open - 1, 0,
               buf, len + 1, out, cnt);
    } else
        go(s, i + 1, l, r, open, 0,
           buf, len + 1, out, cnt);
}
```

The remaining operations, the main function and the constants, are in the Full program box below.

<details><summary>Full program</summary>

```c title="fewest_removals.c"
#include <stdio.h>
#include <string.h>

#define MAXS 32        /* longest string + 1 */
#define MAXR 2000      /* most results kept */

/* One scan. l is how many ( are still open at the end,
   r is how many ) arrive when nothing is open. Exactly
   these must go: no fewer, and never more. */
static void surplus(const char *s, int *l, int *r)
{
    int i;
    *l = *r = 0;
    for (i = 0; s[i]; i++) {
        if (s[i] == '(')
            (*l)++;
        else if (s[i] == ')') {
            if (*l > 0)
                (*l)--;
            else
                (*r)++;
        }
    }
}

/* Decides character i of s: remove it, or keep it.
   l and r: brackets of each kind still to remove.
   open: kept ( that are not closed yet.
   gone: 1 when s[i - 1] was removed.
   buf[0..len) holds the characters kept so far. */
static void go(const char *s, int i, int l, int r,
               int open, int gone, char *buf,
               int len, char out[][MAXS], int *cnt)
{
    char c = s[i];
    if (c == '\0') {
        if (l == 0 && r == 0 && open == 0
            && *cnt < MAXR) {
            buf[len] = '\0';
            strcpy(out[*cnt], buf);
            (*cnt)++;
        }
        return;
    }
    if (c == '(' && l > 0
        && (i == 0 || s[i - 1] != c || gone))
        go(s, i + 1, l - 1, r, open, 1,
           buf, len, out, cnt);
    if (c == ')' && r > 0
        && (i == 0 || s[i - 1] != c || gone))
        go(s, i + 1, l, r - 1, open, 1,
           buf, len, out, cnt);
    buf[len] = c;
    if (c == '(')
        go(s, i + 1, l, r, open + 1, 0,
           buf, len + 1, out, cnt);
    else if (c == ')') {
        if (open > 0)
            go(s, i + 1, l, r, open - 1, 0,
               buf, len + 1, out, cnt);
    } else
        go(s, i + 1, l, r, open, 0,
           buf, len + 1, out, cnt);
}

/* Every different string made from s by removing the
   fewest brackets so that the brackets match. Returns
   how many there are; they are stored in out. */
int fewest_removals(const char *s, char out[][MAXS])
{
    char buf[MAXS];
    int l, r, cnt = 0;
    surplus(s, &l, &r);
    go(s, 0, l, r, 0, 0, buf, 0, out, &cnt);
    return cnt;
}

int main(void)
{
    static char out[MAXR][MAXS];
    const char *s = "(a)())";
    int cnt = fewest_removals(s, out), k;
    printf("input: %s\n", s);
    for (k = 0; k < cnt; k++)
        printf("%s\n", out[k]);
    printf("%d results\n", cnt);
    return 0;
}
```

</details>

```text id="lc301-out" output-of="fewest_removals.c"
input: (a)())
(a())
(a)()
2 results
```

<SeeLink src="verify/see/fewest_removals.c" output="lc301-out" label="Step through this in See" />

### Trace on our example {#lc301-trace}

The trace prints one line per call with the values `i`, `l`, `r`, `open`, `gone` and the kept characters `buf`, and indents by depth. The indentation equals `i`, because every call moves one character to the right.

The scan gives `l = 0` and `r = 1`. In call 1 the opening bracket at position 0 cannot be removed, because `l` is 0, so it is kept and `open` becomes 1. Call 2 keeps the letter `a`.

Call 3 is at position 2, the first closing bracket, with `buf` equal to `(a`. It has two branches. In the first branch the bracket is removed, which lowers `r` to 0 and sets `gone` to 1. With both budgets at 0 nothing more may be removed, so calls 4 to 7 keep the remaining characters `())`. The kept brackets match, and call 7 reaches the end of the text with `open` equal to 0 and records result 1, `(a())`.

Back in call 3 the second branch keeps the bracket, and `open` drops to 0. Call 8 keeps the opening bracket at position 3. Call 9 is at position 4 with `r` still equal to 1. It first removes the bracket, which gives call 10 at position 5. Call 10 cannot remove the next bracket, because the budget is used up, so it keeps it, and call 11 records result 2, `(a)()`.

Back in call 9 the second branch keeps the bracket at position 4, and `open` is 0 again. Call 12 is at position 5. It cannot remove the bracket, because the bracket before it was kept, so the run rule applies: the string would be the same as result 2. It cannot keep the bracket either, because `open` is 0. Call 12 is a dead end, and the search is finished.

The search made 12 calls and found 2 results. The brute force looked at 64 masks for the same text.

<details><summary>Trace of the run</summary>

```text id="lc301-trace" output-of="fewest_removals_trace.c"
input "(a)())": surplus l=0 (unclosed '(') r=1 (unopened ')')
call 1: i=0 l=0 r=1 open=0 gone=0 buf="" c='('
  call 1: remove '('? no, none of that kind left to remove
  call 1: keep '(' (open + 1)
  call 2: i=1 l=0 r=1 open=1 gone=0 buf="(" c='a'
    call 2: keep 'a'
    call 3: i=2 l=0 r=1 open=1 gone=0 buf="(a" c=')'
      call 3: remove ')'
      call 4: i=3 l=0 r=0 open=1 gone=1 buf="(a" c='('
        call 4: remove '('? no, none of that kind left to remove
        call 4: keep '(' (open + 1)
        call 5: i=4 l=0 r=0 open=2 gone=0 buf="(a(" c=')'
          call 5: remove ')'? no, none of that kind left to remove
          call 5: keep ')' (open - 1)
          call 6: i=5 l=0 r=0 open=1 gone=0 buf="(a()" c=')'
            call 6: remove ')'? no, none of that kind left to remove
            call 6: keep ')' (open - 1)
            call 7: i=6 l=0 r=0 open=0 gone=0 buf="(a())" -> end of s, balanced, result 1: "(a())"
      call 3: keep ')' (open - 1)
      call 8: i=3 l=0 r=1 open=0 gone=0 buf="(a)" c='('
        call 8: remove '('? no, none of that kind left to remove
        call 8: keep '(' (open + 1)
        call 9: i=4 l=0 r=1 open=1 gone=0 buf="(a)(" c=')'
          call 9: remove ')'
          call 10: i=5 l=0 r=0 open=1 gone=1 buf="(a)(" c=')'
            call 10: remove ')'? no, none of that kind left to remove
            call 10: keep ')' (open - 1)
            call 11: i=6 l=0 r=0 open=0 gone=0 buf="(a)()" -> end of s, balanced, result 2: "(a)()"
          call 9: keep ')' (open - 1)
          call 12: i=5 l=0 r=1 open=0 gone=0 buf="(a)()" c=')'
            call 12: remove ')'? no, the same bracket before it was kept (run rule)
            call 12: keep ')'? no, nothing is open: cut
2 results, 12 calls
```

</details>

<Quiz id="q2" />

### Cost and edge cases {#lc301-cost}

Each call has at most two children, remove or keep, and the depth is `n`, so there are at most 2^(n+1) - 1 calls. The work in a call is constant, except for copying a result, which costs O(n). The worst case is therefore O(n 2^n) time, the same bound as for the brute force. The budgets and the cuts make the trees much smaller in practice. A path may remove at most `l + r` characters, so it chooses at most that many positions out of `n`. A closing bracket with nothing open is dropped at once, and a run removes only a prefix. The recursion has depth `n + 1`, and the buffer holds `n` characters, so the extra space is O(n) apart from the list of results.

Some real call counts show the effect. A text of twenty opening brackets has 1,048,576 masks, and the search makes 231 calls, because it simply removes more and more of them in a line. A balanced text of twelve characters such as `()()()()()()` makes 13 calls: it walks straight down once, and every call keeps its character.

Edge cases that apply:

- The empty text and a text such as `a` need no removal, and the answer is the text itself. For the empty text the list holds the empty string, and it must not be dropped.
- A text of only opening brackets or only closing brackets loses all of them, and the one result is the empty string.
- The text `)(` loses both brackets, as the scan predicts.
- A balanced text comes back unchanged with 0 removals.
- A text such as `(()` has two equal opening brackets and one of them must go. Removing the first or the second gives the same string `()`, and the run rule lists it once.
- Letters stay in place, so `a)b(c` gives `abc`.
- Several results are possible, as in `()())(`, which gives `(())` and `()()`.

> [!NOTE] Interview corner
> **What to say aloud.** A bracket string is valid when no prefix has more closing brackets than opening brackets and the total is balanced. One scan counts `l`, the opening brackets that stay open, and `r`, the closing brackets with nothing to close. These are exactly the brackets that must be removed. Then I backtrack character by character: remove it or keep it, removing only while the budget of that kind is above 0 and keeping a closing bracket only when something is open. At the end I accept when both budgets and `open` are 0. To avoid duplicates I remove only a prefix of a run of equal brackets. The worst case is exponential in the length, and the extra space is linear.
>
> **Usual follow-ups.**
> - Do it level by level. Remove one character from every string of the current level, put the new strings in a hash set, and stop at the first level that holds a valid string. It is simple, but it needs much memory, and the counts make it unnecessary.
> - Return only the number of removals. That is `l + r` from one scan in linear time.
> - Return one answer. Stop at the first result and pass a flag up the chain.
> - Allow several kinds of brackets. The counting scan no longer works with two counters, because the check needs a stack that remembers the kinds, and the budget has to be found another way.
> - Remove duplicates with a set at the end. It works, but it builds every duplicate first, while the run rule never builds one.
>
> **Classic mistakes.**
> - Using the difference of the two counts as the number of removals, which fails for `)(`.
> - Removing letters.
> - Keeping a closing bracket when nothing is open, or testing validity only at the end, which builds all 2^n strings.
> - Listing a string twice because the second bracket of a run was removed separately.
> - Accepting when `l` is 0 but forgetting to check `r` and `open`.
> - Not copying `buf` at the end of the text, so that later calls overwrite a stored result.
> - Dropping the empty string from the answer.

<Quiz id="q3" />

## Two counts and a run rule {#closing}

Each character is removed or kept, as in a subset search. One scan gives the budgets, the budgets limit the removals, a closing bracket with nothing open is cut, and a run of equal brackets loses only a prefix. The tree stays small, although the worst case is still exponential.

As a last exercise, change the program to return only one answer, and then to return only the number of removals, and compare the work of the three versions on a text of twenty characters.

<Quiz id="q4" />

<Quiz id="q5" />
