---
title: "Topological Sort 2: Recipes Buildable from Supplies"
slug: "topological-sort-problems-2"
date: "2026-12-24"
updated: "2026-12-24"
description: "Decide which recipes can be cooked from a pantry when some ingredients are themselves recipes. Kahn's algorithm solves it once its queue starts from the supplies instead of from every vertex with in-degree zero."
tags: [data-structures, algorithms, interview-problems, topological-sort, c]
series: "Data Structures and Algorithms"
series_order: 127
teaches: [lc2115-find-all-possible-recipes-from-given-supplies]
mentions: [dag, topological-sort-dfs, kahn-algorithm, cycle-detection-directed]
prerequisites: [topological-sort-and-scc, topological-sort-problems-1]
merged_from: []
---

[Topological sort](/topological-sort-and-scc) orders the vertices of a directed graph so that every arrow points forward. Kahn's algorithm builds such an order by keeping a queue of vertices with no arrows waiting to come in. It takes a vertex from the queue, places it, and lowers the in-degree of every vertex it points to by one, and a vertex whose in-degree reaches zero joins the queue. If fewer vertices were placed than the graph has, the rest lie on a cycle and no order exists. The [previous chapter](/topological-sort-problems-1) used this to decide whether all courses can be finished and to print a valid course order.

This chapter has one problem, in which the starting queue is different. The queue holds only the items that are known to be available, and the vertices placed from it are the answer.

## Recipes we can cook {#lc2115}

Practise it on LeetCode: 2115. Find All Possible Recipes from Given Supplies.

A kitchen has a list of recipes. Every recipe needs some ingredients, and an ingredient is either a raw supply or another recipe. We are given the supplies that we have, in any quantity we like. A recipe can be cooked only when every one of its ingredients is at hand, which means that each is a supply or a recipe that has been cooked already. The task is to list the recipes that can be cooked.

Our example has the supplies flour, milk, egg and sugar, and five recipes.

| Recipe | Needs |
|---|---|
| bread | flour, milk |
| toast | bread, egg |
| cake | flour, sugar, cream |
| pudding | cake, milk |
| chai | milk, sugar |

Bread needs only supplies, so it can be cooked. Toast then becomes possible, because bread is cooked and egg is a supply. Chai needs milk and sugar, so it can also be cooked. Cake needs cream, which nobody has and which no recipe makes. Cake is therefore stuck, and so is pudding, which needs cake. The answer is bread, toast and chai: 3 of the 5 recipes. In the C code the recipes are an array of names, and the needs are a list of pairs (recipe, ingredient), one pair for each ingredient of each recipe. The function fills an output array with the cookable recipes and returns how many there are.

### Brute force {#lc2115-brute}

The definition can be written down directly. Make passes over the recipes. In each pass, look at every recipe that is not yet cooked and check all of its ingredients: each one must be a supply or a recipe cooked in an earlier step. If so, mark the recipe as cooked. Stop after a pass that cooks nothing.

A chain in which every recipe needs the one before it cooks only one recipe per pass, so the number of passes can be as large as the number of recipes $n$. A pass reads every pair, and for each ingredient it compares names against the supplies and against the recipes, which is up to $s + n$ comparisons for $s$ supplies. With $m$ pairs the total is $O(n \cdot m \cdot (n + s))$. For 100 recipes, 1000 pairs and 100 supplies that is 2 times $10^7$ string comparisons. Most of this work repeats itself, because a recipe whose ingredients have not changed since the last pass is checked again. On our example the brute force finds the same three recipes, listed in the order bread, toast, chai, because it goes through the recipes in their given order.

<details><summary>Brute force program</summary>

```c title="recipes_brute.c"
/* recipes_brute.c: pass after pass, cook every recipe whose ingredients are all at hand
   (a supply, or a recipe cooked already), until a whole pass changes nothing.
   Cost: up to nr passes, each pass nr recipes x m pairs x (ns + nr) name comparisons. */
#include <stdio.h>
#include <string.h>

#define MAXR 100

static int can[MAXR];                       /* can[r] = 1 once recipe r is cooked */

static int available(const char *x, int nr, const char *recipe[], int ns, const char *supply[])
{
    int i;
    for (i = 0; i < ns; i++)
        if (strcmp(supply[i], x) == 0)
            return 1;
    for (i = 0; i < nr; i++)
        if (can[i] && strcmp(recipe[i], x) == 0)
            return 1;
    return 0;
}

int cookable_brute(int nr, const char *recipe[], int m, const char *need[][2],
                   int ns, const char *supply[], int out[])
{
    int r, k, ok, changed, cnt = 0;
    for (r = 0; r < nr; r++)
        can[r] = 0;
    do {
        changed = 0;
        for (r = 0; r < nr; r++) {
            if (can[r])
                continue;
            ok = 1;
            for (k = 0; k < m && ok; k++)
                if (strcmp(need[k][0], recipe[r]) == 0 &&
                    !available(need[k][1], nr, recipe, ns, supply))
                    ok = 0;
            if (ok) {
                can[r] = 1;
                out[cnt++] = r;
                changed = 1;
            }
        }
    } while (changed);
    return cnt;
}

int main(void)
{
    const char *recipe[] = {"bread", "toast", "cake", "pudding", "chai"};
    const char *need[][2] = {{"bread", "flour"}, {"bread", "milk"}, {"toast", "bread"},
                             {"toast", "egg"}, {"cake", "flour"}, {"cake", "sugar"},
                             {"cake", "cream"}, {"pudding", "cake"}, {"pudding", "milk"},
                             {"chai", "milk"}, {"chai", "sugar"}};
    const char *supply[] = {"flour", "milk", "egg", "sugar"};
    int out[MAXR], k, cnt;
    cnt = cookable_brute(5, recipe, 11, need, 4, supply, out);
    printf("can cook:");
    for (k = 0; k < cnt; k++)
        printf(" %s", recipe[out[k]]);
    printf("\n%d of 5 recipes\n", cnt);
    return 0;
}
```

```text output-of="recipes_brute.c"
can cook: bread toast chai
3 of 5 recipes
```

</details>

### The key observation {#lc2115-idea}

Draw an arrow from every ingredient to each recipe that needs it. A recipe has as many incoming arrows as it has ingredients, and that count is the number of things it is still waiting for. Cooking becomes possible exactly when the count reaches zero.

The reasoning to say aloud is this. Put the supplies, and only the supplies, in a queue. Take an item from the queue. Every recipe that needs this item now waits for one thing fewer. A recipe whose count reaches zero can be cooked, so it goes into the answer. It also goes into the queue, because from now on it is an available ingredient for the recipes that need it. This is Kahn's algorithm with the queue seeded from the pantry.

The seeding matters. In the ordinary algorithm every vertex with in-degree zero starts in the queue. Here cream also has no incoming arrows, since nothing produces it, but it is not available. Seeding the queue with cream would cook cake and pudding, which is wrong. A recipe that never reaches zero is impossible for one of two reasons. Either it waits for an ingredient that nobody has, or it sits on a cycle such as a dough that needs a starter while the starter needs the dough. In both cases the count never drops to zero, and this is why no separate cycle check is needed.

<Quiz id="q1" />

### The solution in C {#lc2115-code}

The function gives every name an integer id. The recipes receive the first ids in the order they are given, and every other name receives the next free id when it is first seen. A small helper, `id_of`, finds the id of a name by comparing strings and adds the name when it is new. It appears in the full program below. The arrows are stored as linked lists inside arrays: `head[u]` is the first entry in the list of recipes that need item `u`, `to[e]` is the recipe of entry `e` and `nxt[e]` is the next entry of the same list. The first part of the function clears the tables and builds these lists.

```c id="lc2115-core"
/* recipe[0..nr-1] are the recipe names. need[k] is
   {recipe, ingredient}. supply[0..ns-1] is what we
   have. out[] gets the cookable recipes, in the order
   they become possible; the count is returned. */
int cookable(int nr, const char *recipe[],
             int m, const char *need[][2],
             int ns, const char *supply[],
             int out[])
{
    int i, r, u, e, cnt = 0;
    int front = 0, rear = 0;
    names = 0;
    for (i = 0; i < nr; i++)
        id_of(recipe[i]); /* id i */
    for (i = 0; i < MAXN; i++) {
        head[i] = -1;
        ready[i] = 0;
    }
    for (r = 0; r < nr; r++)
        indeg[r] = 0;
```

The next part reads the pairs. Each pair makes one arrow from the ingredient `u` to the recipe `r`. The new entry is written at the position `i`, its `nxt` is the old head of the list of `u`, and `head[u]` is moved to the new entry. Because every entry goes to the front, the recipes that need an item are visited in the reverse of the order of the pairs. The count `indeg[r]` goes up by one for every ingredient of `r`. After the pairs, the supplies are marked as available and queued.

```c id="lc2115-core2"
    for (i = 0; i < m; i++) { /* u -> r */
        r = id_of(need[i][0]);
        u = id_of(need[i][1]);
        to[i] = r;
        nxt[i] = head[u];
        head[u] = i;
        indeg[r]++;
    }
    /* the supplies are at hand */
    for (i = 0; i < ns; i++) {
        u = id_of(supply[i]);
        if (!ready[u]) {
            ready[u] = 1;
            queue[rear++] = u;
        }
    }
```

The supplies loop skips a supply that is listed twice, because of the test `!ready[u]`. Without it the supply would be queued twice and would lower the counts of its recipes twice. The last part is the queue loop.

```c id="lc2115-core3"
    while (front < rear) {
        u = queue[front++];
        for (e = head[u]; e != -1; e = nxt[e]) {
            r = to[e];
            if (--indeg[r] == 0 && !ready[r]) {
                ready[r] = 1; /* can cook */
                out[cnt++] = r;
                queue[rear++] = r;
            }
        }
    }
    return cnt;
}
```

Taking `u` from the queue lowers the count of every recipe `r` that needs `u`. When a count reaches zero, the recipe is marked, stored in `out` and queued. The test `!ready[r]` covers a recipe that is also named as a supply: it is already available and is not reported as cooked. Every item enters the queue at most once, because it is marked when it is queued. The function returns how many recipes were cooked, and `out` holds them in the order in which they became possible.

<details><summary>Full program</summary>

```c title="recipes.c"
/* recipes.c: which recipes can be cooked from the supplies, with Kahn's algorithm. */
#include <stdio.h>
#include <string.h>

#define MAXR 100            /* recipes */
#define MAXN 400            /* distinct names */
#define MAXE 1000           /* (recipe, ingredient) pairs */

/* name[id] is a name; recipe r has the id r */
static const char *name[MAXN];
static int names;
/* the arrows out of u: list head[u], nxt[] */
static int head[MAXN], nxt[MAXE], to[MAXE];
static int indeg[MAXR];     /* ingredients still missing */
static int ready[MAXN];     /* 1 once an item is at hand */
static int queue[MAXN];

/* the id of a name, adding it when it is new */
static int id_of(const char *s)
{
    int i;
    for (i = 0; i < names; i++)
        if (strcmp(name[i], s) == 0)
            return i;
    name[names] = s;
    return names++;
}

/* recipe[0..nr-1] are the recipe names. need[k] is
   {recipe, ingredient}. supply[0..ns-1] is what we
   have. out[] gets the cookable recipes, in the order
   they become possible; the count is returned. */
int cookable(int nr, const char *recipe[],
             int m, const char *need[][2],
             int ns, const char *supply[],
             int out[])
{
    int i, r, u, e, cnt = 0;
    int front = 0, rear = 0;
    names = 0;
    for (i = 0; i < nr; i++)
        id_of(recipe[i]); /* id i */
    for (i = 0; i < MAXN; i++) {
        head[i] = -1;
        ready[i] = 0;
    }
    for (r = 0; r < nr; r++)
        indeg[r] = 0;
    for (i = 0; i < m; i++) { /* u -> r */
        r = id_of(need[i][0]);
        u = id_of(need[i][1]);
        to[i] = r;
        nxt[i] = head[u];
        head[u] = i;
        indeg[r]++;
    }
    /* the supplies are at hand */
    for (i = 0; i < ns; i++) {
        u = id_of(supply[i]);
        if (!ready[u]) {
            ready[u] = 1;
            queue[rear++] = u;
        }
    }
    while (front < rear) {
        u = queue[front++];
        for (e = head[u]; e != -1; e = nxt[e]) {
            r = to[e];
            if (--indeg[r] == 0 && !ready[r]) {
                ready[r] = 1; /* can cook */
                out[cnt++] = r;
                queue[rear++] = r;
            }
        }
    }
    return cnt;
}

int main(void)
{
    const char *recipe[] = {"bread", "toast", "cake",
                            "pudding", "chai"};
    const char *need[][2] = {{"bread", "flour"},
        {"bread", "milk"}, {"toast", "bread"},
        {"toast", "egg"}, {"cake", "flour"},
        {"cake", "sugar"}, {"cake", "cream"},
        {"pudding", "cake"}, {"pudding", "milk"},
        {"chai", "milk"}, {"chai", "sugar"}};
    const char *supply[] = {"flour", "milk", "egg", "sugar"};
    int out[MAXR], k, cnt;
    cnt = cookable(5, recipe, 11, need, 4, supply, out);
    printf("can cook:");
    for (k = 0; k < cnt; k++)
        printf(" %s", recipe[out[k]]);
    printf("\n%d of 5 recipes\n", cnt);
    return 0;
}
```

</details>

```text id="lc2115-out" output-of="recipes.c"
can cook: bread chai toast
3 of 5 recipes
```

<SeeLink src="verify/see/recipes.c" output="lc2115-out" label="Step through this in See" />

<Quiz id="q2" />

### Trace on our example {#lc2115-trace}

The trace starts by giving the ids. The recipes get the first five ids, and the other names follow in the order the pairs mention them: flour, milk, egg, sugar and cream. Next it prints how many things each recipe waits for: bread and toast wait for two, cake for three, and pudding and chai for two. The queue starts with the four supplies in the order they are given.

1. Pop flour. Cake now waits for two things and bread for one. The list of flour is read from the newest pair to the oldest, which is why cake comes before bread. Nothing is ready yet.
2. Pop milk. Chai and pudding each wait for one thing, and bread waits for none, so bread can be cooked. It goes into the answer and to the end of the queue.
3. Pop egg. Toast waits for one thing, the bread.
4. Pop sugar. Chai waits for none, so it is cooked and queued. Cake waits for one thing, the cream.
5. Pop bread. Toast waits for none, so it is cooked and queued.
6. Pop chai, and then toast. Nothing waits for either, so the queue empties.

At the end the recipes still waiting are cake, which lacks cream, and pudding, which lacks cake. The answer is bread, chai, toast, in the order in which they became possible. The brute force listed the same three recipes in the order bread, toast, chai. Any order is acceptable, because the task asks which recipes can be cooked.

<details><summary>Trace of the run</summary>

```text id="lc2115-trace" output-of="recipes_trace.c"
ids: 0=bread 1=toast 2=cake 3=pudding 4=chai 5=flour 6=milk 7=egg 8=sugar 9=cream
waiting for: bread 2 toast 2 cake 3 pudding 2 chai 2
start:   queue: flour milk egg sugar
pop flour: cake 3 -> 2, bread 2 -> 1
   queue: milk egg sugar
pop milk: chai 2 -> 1, pudding 2 -> 1, bread 1 -> 0 READY, push
   queue: egg sugar bread
pop egg: toast 2 -> 1
   queue: sugar bread
pop sugar: chai 1 -> 0 READY, push, cake 2 -> 1
   queue: bread chai
pop bread: toast 1 -> 0 READY, push
   queue: chai toast
pop chai: nothing waits for it
   queue: toast
pop toast: nothing waits for it
   queue:
still waiting: cake 1 pudding 1
can cook: bread chai toast
3 of 5 recipes
```

</details>

<Quiz id="q3" />

### Cost and edge cases {#lc2115-cost}

Building the name table with `id_of` compares a name with the names seen so far, which is acceptable for the small limits in the program, and a hash table would make each lookup constant on average. After the ids are known, the work is linear. Every pair is stored once and raises one count. Every item enters the queue at most once, and when it is taken out its list is read once, so each pair is read once more at that point. The time is $O(n + s + m)$ after the lookups, for $n$ recipes, $s$ supplies and $m$ pairs. With 100 recipes and 1000 pairs this is a few thousand steps, against the 2 times $10^7$ comparisons of the brute force. The space is proportional to the number of names plus the number of pairs, for the tables and the queue.

The cases worth testing are these.

- No supplies at all: the queue starts empty and nothing is cooked.
- A supply listed twice: it must be queued once, otherwise a recipe's count drops twice for one ingredient and the recipe is cooked without its other ingredient.
- A cycle, such as a dough that needs a starter that needs the dough: neither count reaches zero, and neither is cooked.
- A recipe that needs itself: its count never drops, and it is not cooked.
- An ingredient that nobody has and no recipe makes: the recipes that depend on it, directly or through other recipes, are all left out, as cake and pudding are here.
- A chain of recipes, each needing the previous one: all are cooked, one after another, and the queue carries the chain forward.
- No recipes at all: the answer is empty.

> [!NOTE] Interview corner
> **Say aloud.** "An ingredient points to the recipes that need it, and each recipe has a counter of the ingredients it still waits for. I start Kahn's algorithm with the supplies in the queue. When a recipe's counter hits zero, I add it to the answer and to the queue, because it is now an ingredient for others. It runs in time linear in the number of recipes, supplies and pairs. Recipes on a cycle or behind a missing ingredient never reach zero, so they are left out without extra handling."
>
> **Follow-ups.** The first follow-up is how to tell the interviewer why the queue does not start from all zero in-degree vertices, which the key observation above answers. A depth-first search with memoisation, in which a recipe is cookable when all of its ingredients are, also works, but it needs a state for "being visited" to avoid looping on a cycle. If names were the problem, a hash map from name to id replaces the string comparison. If the question asked for the order in which to cook, the output array is already such an order.
>
> **Classic mistakes.** Starting the queue from every vertex with in-degree zero, which treats a missing ingredient as available. Queueing a duplicate supply twice, which lowers counts twice. Pointing the arrows from the recipe to its ingredient and then counting the wrong in-degree. Reporting a supply as a cooked recipe. Forgetting that an ingredient can be a recipe and must be given the same id as that recipe.

<Quiz id="q4" />

## Seeding the queue from what is known {#closing}

Kahn's algorithm does not need to start from every vertex with in-degree zero. It needs a starting queue of items that are known to be done, and a counter of what each other vertex is waiting for. In the course problems of the previous chapter the starting items were the courses without prerequisites. Here they are the supplies, and the vertices that reach zero are the answer. A vertex that never reaches zero is either blocked by something missing or sits on a cycle.

As an exercise, change the example so that cream is a supply and run the trace again. Work out which recipes become cookable and in which order they are placed, and then check the result with the program.
