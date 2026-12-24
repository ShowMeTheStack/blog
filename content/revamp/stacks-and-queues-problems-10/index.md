---
title: "Stacks and Queues, Round 2, 10: Counting Atoms in a Formula"
slug: "stacks-and-queues-problems-10"
date: "2026-12-24"
updated: "2026-12-24"
description: "Count the atoms of every element in a chemical formula with nested brackets and multipliers, using a stack whose entries are small count tables."
tags: [data-structures, algorithms, interview-problems, stacks-and-queues, c]
series: "Data Structures and Algorithms"
series_order: 232
teaches: [lc726-number-of-atoms]
mentions: [deque-adt, circular-array-deque, input-restricted-deque, output-restricted-deque]
prerequisites: [dsa-queues, stacks-and-queues-problems-9]
merged_from: []
---

A [stack](/introduction-to-stacks) gives back the newest item first, so it is the natural tool whenever brackets nest: the bracket opened last is the first one to close. The [matching brackets](/introduction-to-stacks#balanced-brackets) section used a stack of characters to decide whether a string is balanced. The [previous chapter](/stacks-and-queues-problems-9#lc772) evaluated an expression with brackets by letting every opening bracket save the state so far and every closing bracket merge the inner result into the saved state.

This chapter has one problem, and it is a hard one because of its parsing details. A chemical formula contains brackets inside brackets, with a multiplier after each bracket, and the task is to report the total number of atoms of every element. The saved state on the stack is a whole table that maps element names to counts.

## Counting atoms in a chemical formula {#lc726}

Practise it on LeetCode: 726. Number of Atoms.

The input is a chemical formula written as text. An element name is one capital letter followed by zero, one or two small letters, such as `H`, `O`, `Al` or `Fe`. A name may be followed by a count, which is a whole number; a name with no count stands for one atom. Round brackets group a part of the formula, and the number after the closing bracket multiplies everything inside. No number after the bracket means a multiplier of 1. Brackets may nest.

The answer is one string. It lists every element once, in alphabetical order, and writes the total after the name only when the total is more than 1. The formula has at most 100 characters, brackets nest at most 20 levels deep, one bracket level holds at most 40 different names, and every count fits in an `int`.

Our example is `K(Al(OH)2)3`. Read it aloud: one potassium atom, then a bracket that holds one aluminium atom and a smaller bracket with one `O` and one `H`. The smaller bracket is multiplied by 2 and the outer bracket by 3. Inside the inner bracket there is 1 oxygen and 1 hydrogen. Times 2 gives 2 oxygen and 2 hydrogen. Together with the aluminium the outer bracket holds 1 Al, 2 O and 2 H, and times 3 that is 3 Al, 6 O and 6 H. Adding the potassium and sorting by name gives `Al3H6KO6`, where the count of `K` is left out because it is 1.

### Brute force {#lc726-brute}

The direct method removes the brackets by rewriting the text. The last `(` in the string opens a bracket that has no bracket inside it. Find its `)`, read the multiplier $m$, and replace the piece `(...)m` by its content written $m$ times. Repeat until no `(` is left. For our example the text becomes `K(AlOHOH)3` and then `KAlOHOHAlOHOHAlOHOH`. The flat formula is a list of name and count pairs. Sort the pairs by name and add up each run of equal names.

The cost is the trouble. Every rewrite copies the whole string, and the string grows. The formula `((((H)9)9)9)9` has 13 characters, yet it expands to $9^4 = 6561$ copies of `H`. With depth $d$ and multipliers up to 9 a formula of $L$ characters can expand to about $L \cdot 9^d$ characters, which is exponential in the depth. Sorting $A$ atoms then costs a further $O(A \log A)$. The method is fine for `H2O` and hopeless for a formula built to hurt. The program below gives up when the expansion no longer fits its buffer.

<details><summary>Brute force program</summary>

```c title="count_atoms_brute.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXB 20000   /* the expanded formula may grow this long */
#define MAXA 4000    /* atoms in the expanded formula */

struct atom {
    char name[4];
    int cnt;
};

static int cmp_atom(const void *x, const void *y)
{
    return strcmp(((const struct atom *)x)->name,
                  ((const struct atom *)y)->name);
}

/* Brute force: rewrite the formula until no bracket is left. The LAST
   '(' opens a bracket with no bracket inside: copy its content as many
   times as the multiplier says, in place of "(...)m". Then the flat
   formula is a list of name-count pairs: sort it by name and add up
   the runs. Returns 0 when the expansion does not fit in MAXB. */
int count_atoms_brute(const char *s, char *out)
{
    static char buf[MAXB], tmp[MAXB];
    static struct atom at[MAXA];
    int i, j, k, m, len, open, close, inner, na = 0;
    if (strlen(s) >= MAXB)
        return 0;
    strcpy(buf, s);
    for (;;) {
        char *p = strrchr(buf, '(');
        if (p == NULL)
            break;
        open = (int)(p - buf);
        close = open + 1;
        while (buf[close] != ')')
            close++;
        j = close + 1;
        m = 0;
        if (buf[j] < '0' || buf[j] > '9')
            m = 1;
        while (buf[j] >= '0' && buf[j] <= '9')
            m = m * 10 + (buf[j++] - '0');
        inner = close - open - 1;
        if (open + inner * m + (int)strlen(buf + j) >= MAXB)
            return 0;
        memcpy(tmp, buf, (size_t)open);
        len = open;
        for (k = 0; k < m; k++) {
            memcpy(tmp + len, buf + open + 1, (size_t)inner);
            len += inner;
        }
        strcpy(tmp + len, buf + j);
        strcpy(buf, tmp);
    }
    for (i = 0; buf[i] != '\0';) {
        int v = 0;
        k = 0;
        at[na].name[k++] = buf[i++];
        while (buf[i] >= 'a' && buf[i] <= 'z')
            at[na].name[k++] = buf[i++];
        at[na].name[k] = '\0';
        if (buf[i] < '0' || buf[i] > '9')
            v = 1;
        while (buf[i] >= '0' && buf[i] <= '9')
            v = v * 10 + (buf[i++] - '0');
        at[na].cnt = v;
        if (++na == MAXA)
            return 0;
    }
    qsort(at, (size_t)na, sizeof at[0], cmp_atom);
    out[0] = '\0';
    len = 0;
    for (i = 0; i < na; i = j) {
        int total = 0;
        for (j = i; j < na && strcmp(at[j].name, at[i].name) == 0; j++)
            total += at[j].cnt;
        len += sprintf(out + len, "%s", at[i].name);
        if (total > 1)
            len += sprintf(out + len, "%d", total);
    }
    return 1;
}

int main(void)
{
    const char *s = "K(Al(OH)2)3";
    char out[256];
    count_atoms_brute(s, out);
    printf("%s -> %s\n", s, out);
    return 0;
}
```

```text output-of="count_atoms_brute.c"
K(Al(OH)2)3 -> Al3H6KO6
```

</details>

### The key observation {#lc726-idea}

Brackets nest, so the bracket opened last closes first, which is the signature of a stack. The new point is what waits on the stack. It is not a character. It is a small table that maps an element name to a count, one table per open bracket.

The rules fit in four sentences. A name followed by its count is added to the table on top. An opening bracket pushes a new empty table. A closing bracket with multiplier $m$ takes the top table, multiplies every count in it by $m$ and merges it into the table below, and then the top table is gone. At the end only the bottom table is left, and it describes the whole formula; sorting it by name gives the answer. No text is ever copied. Only the counts travel down the stack.

Three parsing rules must be said in the same breath, because this is where candidates lose points. A name is a capital letter plus the small letters that follow it. A count is all the digits that follow, so `C12` is carbon with count 12; if no digit follows, the count is 1. The multiplier after a closing bracket follows the same rule.

<Quiz id="q1" />

### The solution in C {#lc726-code}

The program keeps an array `st` of tables, and `top` is the index of the table on top, so `top` also equals the number of open brackets. Level 0 is the outermost table and exists from the start, which is why `st[0].n = 0` comes before the loop. The variable `i` walks through the text and only moves forward. The helper `add` puts a count into a table and merges it with an entry of the same name if one exists. The helper `number` reads the digits at position `i` and returns 1 when there is no digit. Both helpers, and `write_out` that sorts the final table by name, are in the Full program box.

The loop looks at one token per round. The first block shows the setup and the two bracket branches.

```c id="lc726-core"
/* s is a formula: names (a capital, then small letters), counts,
   and round brackets with a multiplier after them. Writes the
   total count of every name, names in alphabetical order. */
void count_atoms(const char *s, char *out)
{
    struct table st[MAXD];
    int top = 0, i = 0, j;
    st[0].n = 0;
    while (s[i] != '\0') {
        if (s[i] == '(') {
            top++;
            st[top].n = 0;
            i++;
        } else if (s[i] == ')') {
            int m;
            i++;
            m = number(s, &i);
            for (j = 0; j < st[top].n; j++)
                add(&st[top - 1], st[top].name[j],
                    st[top].cnt[j] * m);
            top--;
```

In the `(` branch, `top++` and `st[top].n = 0` push an empty table. In the `)` branch, `number` is called after `i` has stepped past the bracket, so it reads the multiplier. The `for` loop then adds every entry of the top table, with its count multiplied by `m`, to the table just below it, and `top--` removes the top table. Only the top table is multiplied, which is what keeps each bracket's multiplier from touching the text outside it.

The last branch reads a name and its count and ends the function with the sorted output.

```c id="lc726-core2"
        } else {
            char name[4];
            int k = 0;
            name[k++] = s[i++];
            while (s[i] >= 'a' && s[i] <= 'z')
                name[k++] = s[i++];
            name[k] = '\0';
            add(&st[top], name, number(s, &i));
        }
    }
    write_out(&st[0], out);
}
```

<details><summary>Full program</summary>

```c title="count_atoms.c"
#include <stdio.h>
#include <string.h>

#define MAXE 40     /* distinct names in one bracket level */
#define MAXD 20     /* bracket depth, the outer level included */

/* one bracket level: a small table name -> count */
struct table {
    char name[MAXE][4];
    int cnt[MAXE];
    int n;
};

/* adds k atoms of name to the table (merges a known name) */
static void add(struct table *t, const char *name, int k)
{
    int i;
    for (i = 0; i < t->n; i++)
        if (strcmp(t->name[i], name) == 0) {
            t->cnt[i] += k;
            return;
        }
    strcpy(t->name[t->n], name);
    t->cnt[t->n] = k;
    t->n++;
}

/* the number written at s[*i]; 1 when no digit is there */
static int number(const char *s, int *i)
{
    int v = 0;
    if (s[*i] < '0' || s[*i] > '9')
        return 1;
    while (s[*i] >= '0' && s[*i] <= '9')
        v = v * 10 + (s[(*i)++] - '0');
    return v;
}

/* sorts the table by name and writes "name count name ...",
   the count left out when it is 1 */
static void write_out(struct table *t, char *out)
{
    int i, j, k, len = 0;
    char tn[4];
    for (i = 1; i < t->n; i++) {     /* insertion sort by name */
        strcpy(tn, t->name[i]);
        k = t->cnt[i];
        for (j = i; j > 0 && strcmp(t->name[j - 1], tn) > 0; j--) {
            strcpy(t->name[j], t->name[j - 1]);
            t->cnt[j] = t->cnt[j - 1];
        }
        strcpy(t->name[j], tn);
        t->cnt[j] = k;
    }
    out[0] = '\0';
    for (i = 0; i < t->n; i++) {
        len += sprintf(out + len, "%s", t->name[i]);
        if (t->cnt[i] > 1)
            len += sprintf(out + len, "%d", t->cnt[i]);
    }
}

/* s is a formula: names (a capital, then small letters), counts,
   and round brackets with a multiplier after them. Writes the
   total count of every name, names in alphabetical order. */
void count_atoms(const char *s, char *out)
{
    struct table st[MAXD];
    int top = 0, i = 0, j;
    st[0].n = 0;
    while (s[i] != '\0') {
        if (s[i] == '(') {
            top++;
            st[top].n = 0;
            i++;
        } else if (s[i] == ')') {
            int m;
            i++;
            m = number(s, &i);
            for (j = 0; j < st[top].n; j++)
                add(&st[top - 1], st[top].name[j],
                    st[top].cnt[j] * m);
            top--;
        } else {
            char name[4];
            int k = 0;
            name[k++] = s[i++];
            while (s[i] >= 'a' && s[i] <= 'z')
                name[k++] = s[i++];
            name[k] = '\0';
            add(&st[top], name, number(s, &i));
        }
    }
    write_out(&st[0], out);
}

int main(void)
{
    const char *s = "K(Al(OH)2)3";
    char out[256];
    count_atoms(s, out);
    printf("%s -> %s\n", s, out);
    return 0;
}
```

</details>

```text id="lc726-out" output-of="count_atoms.c"
K(Al(OH)2)3 -> Al3H6KO6
```

<SeeLink src="verify/see/count_atoms.c" output="lc726-out" label="Step through this in See" />

### Trace on our example {#lc726-trace}

The trace prints one line per token. The formula has 11 characters, and `s[k]` is the position of the first character of the token. Level $d$ means the table `st[d]`.

1. At the start `top` is 0 and level 0 is empty.
2. `K` at position 0 is a name. No digit follows, so its count is 1, and level 0 becomes `K1`.
3. The `(` at position 1 pushes an empty level, and `top` becomes 1.
4. `Al` at position 2 is a capital with one small letter. Its count is 1, and level 1 becomes `Al1`.
5. The `(` at position 4 pushes level 2, and `top` becomes 2.
6. `O` at position 5 and `H` at position 6 are added to level 2, which becomes `O1 H1`.
7. The `)` at position 7 is followed by the digit 2. Level 2 is multiplied by 2 and merged into level 1, which becomes `Al1 O2 H2`. Level 2 is gone and `top` is 1.
8. The `)` at position 9 is followed by the digit 3 at position 10. Level 1 is multiplied by 3 and merged into level 0, which becomes `K1 Al3 O6 H6`. Now `top` is 0.
9. The text has ended. Level 0 is sorted by name, giving `Al3H6KO6`.

<details><summary>Trace of the run</summary>

```text id="lc726-trace" output-of="count_atoms_trace.c"
formula "K(Al(OH)2)3", 11 characters
start: top = 0 | level 0: (empty)
s[0] = name K count 1: add to level 0 | level 0: K1
s[1] = '(': push an empty level, top = 1 | level 0: K1 | level 1: (empty)
s[2] = name Al count 1: add to level 1 | level 0: K1 | level 1: Al1
s[4] = '(': push an empty level, top = 2 | level 0: K1 | level 1: Al1 | level 2: (empty)
s[5] = name O count 1: add to level 2 | level 0: K1 | level 1: Al1 | level 2: O1
s[6] = name H count 1: add to level 2 | level 0: K1 | level 1: Al1 | level 2: O1 H1
s[7] = ')' times 2: level 2 x 2 goes into level 1, top = 1 | level 0: K1 | level 1: Al1 O2 H2
s[9] = ')' times 3: level 1 x 3 goes into level 0, top = 0 | level 0: K1 Al3 O6 H6
end: level 0 sorted by name -> Al3H6KO6
```

</details>

<Quiz id="q2" />

<Quiz id="q3" />

### Cost and edge cases {#lc726-cost}

Every character is read exactly once, because `i` only moves forward. A name costs one lookup in the top table, which has at most 40 entries, and each comparison looks at no more than 3 letters. A closing bracket merges the top table into the one below with at most 40 lookups, again a constant amount of work. So the loop takes $O(L)$ time for a formula of $L$ characters, with the table size as a small constant. The final insertion sort handles at most 40 names, so at most $40^2 = 1600$ steps, which is also a constant. The space is at most 20 tables of 40 entries alive at once, which is a constant too. The brute force copies text at every bracket and can grow exponentially in the depth.

A hash map or a sorted array per level would make a lookup $O(1)$ or $O(\log E)$ for $E$ names in a level, so the method stays linear even when a bracket holds many different names.

The edge cases below are real runs of the program, checked against the brute force.

| Formula | Result | What it tests |
|---|---|---|
| `H2O` | `H2O` | no brackets |
| `C12H22O11` | `C12H22O11` | counts with two digits |
| `KOH` | `HKO` | missing counts, sorted output |
| `(OH)` | `HO` | missing multiplier |
| `((H)2)3` | `H6` | nested multipliers, 2 times 3 |
| `H(H)2` | `H3` | the same name inside and outside a bracket |
| `CoC2O` | `C2CoO` | a name that is a prefix of another |
| `(((((H)1)1)1)1)1` | `H` | depth 5 with explicit multipliers of 1 |

The empty formula gives the empty answer. A multiplier of 1 changes nothing. Because `strcmp` puts a prefix first, the order is `C`, `Ca`, `Co`, `Cu`, which is the alphabetical order the problem asks for.

> [!NOTE] Interview corner
> **Say aloud.** "Brackets nest, so I keep a stack with one count table per open bracket. A name adds to the top table. A closing bracket multiplies the top table by its number and merges it into the table below. The bottom table at the end is the answer, sorted by name. Each character is read once and every table is small, so the time is linear in the length of the formula, and no text is copied."
>
> **Parsing rules to state before coding.** A name is a capital plus the small letters after it. A count is all the digits after it, and a missing count means 1. The multiplier after a bracket follows the same rule.
>
> **Usual follow-ups.**
> - Can it be recursive? Yes. A function `parse_level` reads until a `)` and calls itself at every `(`. The call stack replaces our stack, and the depth is the bracket depth.
> - What if square and curly brackets also appear? Treat every opener alike. If the kinds must match, push the kind together with the table, as the matching brackets problem did.
> - What if the formula is invalid, for example a `)` when `top` is 0? Decide the behaviour first and return an error code.
> - What if a count overflows an `int`? State the limit, or use a wider type or a modulus.
>
> **Classic mistakes.** Reading one digit of a count, so that `C12` becomes `C1` and a stray 2. Forgetting that a missing count or multiplier means 1. Multiplying every table on the stack at a `)` instead of only the top one. Printing `H1O` instead of `HO`, or forgetting to sort. Rewriting the text at every bracket. Leaving `st[0].n` uninitialised, or forgetting `top--` after a merge.

<Quiz id="q4" />

<Quiz id="q5" />

## What the stack of tables gives us {#wrap-up}

A formula with nested brackets and multipliers is solved with a stack whose entries are count tables. A name adds to the top table, an opening bracket pushes an empty table, and a closing bracket multiplies the top table by its multiplier and merges it into the table below. One pass reads every character once, so the time is $O(L)$, while the text-rewriting brute force can grow exponentially with the depth. The parsing rules for names, multi-digit counts and missing numbers decide whether the answer is right.
