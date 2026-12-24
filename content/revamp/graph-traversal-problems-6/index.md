---
title: "Graph Traversal, Round 2, 6: Critical Links in a Network"
slug: "graph-traversal-problems-6"
date: "2026-12-24"
updated: "2026-12-24"
description: "Find every link whose failure splits a network in two. One depth-first search that records a discovery time and a low value for each server finds all of them in linear time, where the direct method repeats a full search for every link."
tags: [data-structures, algorithms, interview-problems, graph-traversal, c]
series: "Data Structures and Algorithms"
series_order: 302
teaches: [lc1192-critical-connections-in-a-network]
mentions: [bfs, bfs-unweighted-shortest-paths, dfs-recursive, dfs-iterative]
prerequisites: [graph-traversal, euler-paths-and-bridges, graph-traversal-problems-5]
merged_from: []
---

[Depth-first search](/graph-traversal#dfs) numbers every vertex in the order it first reaches it, and it sorts the remaining edges into tree edges and [back edges](/graph-traversal#edge-classes). The chapter on [Euler paths and bridges](/euler-paths-and-bridges#low-link) used those two ideas to define a low value for each vertex and a test that recognises a bridge. The previous chapter, [the eulerian itinerary](/graph-traversal-problems-5), spent a walk on every ticket exactly once. This chapter applies the bridge test as an interview problem, with a larger example, the brute force it replaces and the points an interviewer listens for.

The chapter has one problem: finding the links of a network whose failure cuts the network in two.

## Links whose failure splits the network {#lc1192}

Practise it on LeetCode: 1192. Critical Connections in a Network.

A network has $n$ servers numbered 0 to $n - 1$ and a list of two-way links, each joining two servers. Every server can reach every other one, directly or through other servers. A link is **critical** if, with that one link down, some pair of servers can no longer reach each other. The task is to return every critical link. In graph words, the servers are vertices, the links are undirected edges and a critical link is a bridge. The constraints are up to 100000 servers and up to 100000 links.

Our example has 7 servers and 8 links: 0-1, 0-2, 1-2, 2-3, 3-4, 4-5, 5-6 and 6-4. Servers 0, 1 and 2 form a triangle on the left, servers 4, 5 and 6 form a triangle on the right, and the two links 2-3 and 3-4 join the triangles through server 3. If the link 0-1 goes down, server 0 still reaches server 1 through server 2. If 2-3 goes down, nothing on the left can reach anything on the right. The critical links are therefore 2-3 and 3-4, and the six triangle links are safe because each triangle offers a second way round.

The function we write is `critical_links`. It takes the number of servers, the number of links and the array of links, and it fills an output array `out` with the critical links in input order and returns how many there are.

### Brute force {#lc1192-brute}

The definition can be tested directly. For each link, pretend it is down, start a depth-first walk at one end of the link and never cross that link. If the walk reaches the other end, some other route exists and the link is safe. If it does not, the link is critical. On the example, the walk that avoids 2-3 and starts at server 2 colours only servers 0, 1 and 2, so server 3 is missed and 2-3 is reported. The walk that avoids 0-1 and starts at server 0 reaches server 1 through server 2, so 0-1 is safe.

Each walk visits up to $V$ servers and looks at up to $2E$ link ends, which is $\Theta(V + E)$, and there is one walk per link. The total is $\Theta(E(V + E))$. For 100000 servers and 100000 links that is $100000 \times 200000 = 2 \times 10^{10}$ steps, far too many. The program below is exact and short, which makes it a good oracle for checking the fast version.

<details><summary>Brute force program</summary>

```c title="critical_links_brute.c"
/* critical_links_brute.c: brute force. For every link, pretend it is down and
   walk the network from one of its ends without using it; if the other end is
   not reached, the link is critical. One full DFS per link: Theta(E (V + E)). */
#include <stdio.h>

#define MAXV 64
#define MAXE 128

int b_n, b_m;
int b_eu[MAXE], b_ev[MAXE];
int b_adj[MAXV][MAXE], b_deg[MAXV];
int b_seen[MAXV];

void b_add_link(int u, int v)
{
    b_eu[b_m] = u;
    b_ev[b_m] = v;
    b_adj[u][b_deg[u]++] = b_m;
    b_adj[v][b_deg[v]++] = b_m;
    b_m++;
}

/* walk from u, never crossing link down */
void b_walk(int u, int down)
{
    int k, e, v;
    b_seen[u] = 1;
    for (k = 0; k < b_deg[u]; k++) {
        e = b_adj[u][k];
        if (e == down)
            continue;
        v = b_eu[e] + b_ev[e] - u;
        if (!b_seen[v])
            b_walk(v, down);
    }
}

int critical_links_brute(int nv, int k, int links[][2],
                         int out[][2])
{
    int i, e, cnt = 0;
    b_n = nv;
    b_m = 0;
    for (i = 0; i < b_n; i++)
        b_deg[i] = 0;
    for (i = 0; i < k; i++)
        b_add_link(links[i][0], links[i][1]);
    for (e = 0; e < b_m; e++) {
        for (i = 0; i < b_n; i++)
            b_seen[i] = 0;
        b_walk(b_eu[e], e);
        if (!b_seen[b_ev[e]]) {
            out[cnt][0] = b_eu[e];
            out[cnt][1] = b_ev[e];
            cnt++;
        }
    }
    return cnt;
}

static void show_brute(const char *name, int nv, int k, int links[][2])
{
    int out[MAXE][2];
    int i, cnt = critical_links_brute(nv, k, links, out);
    printf("%s, %d servers, %d links: %d critical", name, nv, k, cnt);
    for (i = 0; i < cnt; i++)
        printf(" %d-%d", out[i][0], out[i][1]);
    printf("\n");
}

int main(void)
{
    int g[8][2] = {{0, 1}, {0, 2}, {1, 2}, {2, 3},
                   {3, 4}, {4, 5}, {5, 6}, {6, 4}};
    int ring[4][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    int chain[3][2] = {{0, 1}, {1, 2}, {2, 3}};
    show_brute("two triangles joined by a path", 7, 8, g);
    show_brute("a ring", 4, 4, ring);
    show_brute("a chain", 4, 3, chain);
    return 0;
}
```

```text output-of="critical_links_brute.c"
two triangles joined by a path, 7 servers, 8 links: 2 critical 2-3 3-4
a ring, 4 servers, 4 links: 0 critical
a chain, 4 servers, 3 links: 3 critical 0-1 1-2 2-3
```

</details>

### The key observation {#lc1192-idea}

One depth-first search is enough. Run it from server 0 and give every server its discovery time $\text{disc}$, counting from 1. In an undirected graph every link falls into one of two classes: a tree edge, by which the search first reaches a new server, or a back edge, which leads from a server to an ancestor already on the current path. A link that is not a tree edge cannot be critical, because the tree already connects its two ends without it. Only tree edges need to be tested.

Take a tree edge from $u$ down to its child $v$. If this link goes down, the servers in the subtree of $v$ are still joined to each other through the tree, and the only way back to the rest of the network is a back edge that leaves the subtree and lands on $u$ or above it. Define $\text{low}[x]$ as the smallest discovery time that the subtree of $x$ can reach by going down tree edges and then following at most one back edge. The link $u$-$v$ is critical exactly when

$$
\text{low}[v] > \text{disc}[u],
$$

since then nothing in the subtree of $v$ climbs back even as far as $u$. If $\text{low}[v] \le \text{disc}[u]$, some back edge lands on $u$ or higher, and the link has a second route. The [bridge test](/euler-paths-and-bridges#bridges) in the earlier chapter derives the same condition.

There is one detail an interviewer likes to hear. When the search sits at $u$ and looks at its links, one of them is the link it just came down. That link must be ignored, otherwise the child would see its parent as a back edge and every low value would collapse. The code remembers which link it came by, an id, and not which server it came from. If two links join the same pair of servers, the second one then counts as a legitimate back edge, and neither link is reported.

<Quiz id="q1" />

### The solution in C {#lc1192-code}

The program stores the network as arrays of links. Link number `e` joins `eu[e]` and `ev[e]`, and `adj[u]` holds the numbers of the links at server `u`, with `deg[u]` of them. From server `u`, the other end of link `e` is `eu[e] + ev[e] - u`, which needs no test of which end is which. The function `add_link` records one link in all these arrays.

```c id="lc1192-core"
void add_link(int u, int v)
{
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}
```

The search itself is `dfs`. Its second parameter `pe` is the link the search came by, and it is -1 at the start. A value of 0 in `disc` means that a server has not been reached yet, which is why the timer counts from 1.

```c id="lc1192-core-2"
/* pe: the link we arrived by, -1 at the start */
void dfs(int u, int pe)
{
    int k, e, v;
    disc[u] = low[u] = ++timer;
    for (k = 0; k < deg[u]; k++) {
        e = adj[u][k];
        if (e == pe)
            continue;  /* not back the same link */
        v = eu[e] + ev[e] - u;
        if (disc[v] == 0) {        /* tree edge */
            dfs(v, e);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1; /* nothing climbs */
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];      /* back edge */
        }
    }
}
```

Reading `dfs` from the top: the first line of the body gives `u` the next discovery time and starts `low[u]` at the same value. The loop visits every link at `u`. A link equal to `pe` is skipped. For any other link, `v` is the other end. If `disc[v]` is 0, the link is a tree edge, so the search goes down, and on return `low[u]` takes the smaller of its own value and `low[v]`. Right there the bridge test runs: `low[v] > disc[u]` marks the link as critical. If `v` was already reached, the link is a back edge, and `low[u]` takes the smaller of its own value and `disc[v]`. A back edge uses `disc[v]` and never `low[v]`, because the definition allows only one back edge after the tree edges.

The function `critical_links` clears the arrays, adds the links, calls `dfs(i, -1)` from every server that is still unreached, and copies the marked links into `out` in input order. It is in the full program below, together with the declarations and `main`. The brute force and the fast version print the same three lines on the example and on two more networks, a ring of 4 servers and a chain of 4 servers.

<details><summary>Full program</summary>

```c title="critical_links.c"
/* critical_links.c: every link of a network whose failure splits the network
   (a bridge), by Tarjan's low-link DFS. Servers 0..n-1, two-way links. */
#include <stdio.h>

#define MAXV 64
#define MAXE 128

/* link e joins eu[e] and ev[e]; adj[u] lists the ids
   of the links at u; disc[u] = discovery time;
   low[u] = smallest disc reachable from u's subtree
   using at most one back edge; bridge[e] = 1 if
   link e is critical */
int n, m;
int eu[MAXE], ev[MAXE];
int adj[MAXV][MAXE], deg[MAXV];
int disc[MAXV], low[MAXV], timer;
int bridge[MAXE];

void add_link(int u, int v)
{
    eu[m] = u;
    ev[m] = v;
    adj[u][deg[u]++] = m;
    adj[v][deg[v]++] = m;
    m++;
}

/* pe: the link we arrived by, -1 at the start */
void dfs(int u, int pe)
{
    int k, e, v;
    disc[u] = low[u] = ++timer;
    for (k = 0; k < deg[u]; k++) {
        e = adj[u][k];
        if (e == pe)
            continue;  /* not back the same link */
        v = eu[e] + ev[e] - u;
        if (disc[v] == 0) {        /* tree edge */
            dfs(v, e);
            if (low[v] < low[u])
                low[u] = low[v];
            if (low[v] > disc[u])
                bridge[e] = 1; /* nothing climbs */
        } else if (disc[v] < low[u]) {
            low[u] = disc[v];      /* back edge */
        }
    }
}

/* out[][2] gets the critical links in input order;
   returns how many there are */
int critical_links(int nv, int k, int links[][2],
                   int out[][2])
{
    int i, cnt = 0;
    n = nv;
    m = 0;
    timer = 0;
    for (i = 0; i < n; i++) {
        deg[i] = 0;
        disc[i] = 0;
    }
    for (i = 0; i < k; i++) {
        bridge[i] = 0;
        add_link(links[i][0], links[i][1]);
    }
    for (i = 0; i < n; i++)
        if (disc[i] == 0)
            dfs(i, -1);
    for (i = 0; i < m; i++)
        if (bridge[i]) {
            out[cnt][0] = eu[i];
            out[cnt][1] = ev[i];
            cnt++;
        }
    return cnt;
}

static void show(const char *name, int nv, int k, int links[][2])
{
    int out[MAXE][2];
    int i, cnt = critical_links(nv, k, links, out);
    printf("%s, %d servers, %d links: %d critical", name, nv, k, cnt);
    for (i = 0; i < cnt; i++)
        printf(" %d-%d", out[i][0], out[i][1]);
    printf("\n");
}

int main(void)
{
    int g[8][2] = {{0, 1}, {0, 2}, {1, 2}, {2, 3},
                   {3, 4}, {4, 5}, {5, 6}, {6, 4}};
    int ring[4][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    int chain[3][2] = {{0, 1}, {1, 2}, {2, 3}};
    show("two triangles joined by a path", 7, 8, g);
    show("a ring", 4, 4, ring);
    show("a chain", 4, 3, chain);
    return 0;
}
```

</details>

```text id="lc1192-out" output-of="critical_links.c"
two triangles joined by a path, 7 servers, 8 links: 2 critical 2-3 3-4
a ring, 4 servers, 4 links: 0 critical
a chain, 4 servers, 3 links: 3 critical 0-1 1-2 2-3
```

<SeeLink src="verify/see/critical_links.c" output="lc1192-out" label="Step through this in See" />

### Trace on our example {#lc1192-trace}

The links are numbered in input order, e0 for 0-1 up to e7 for 6-4. The search starts at server 0 and always takes the first unvisited neighbour in the adjacency order, so it runs down the whole path 0, 1, 2, 3, 4, 5, 6 before it returns anywhere. The trace box below prints every step.

1. Server 0 gets disc 1 and low 1. Its first link e0 leads to the new server 1, a tree edge, so the search goes down. Server 1 gets 2. Its link e0 is the one it came by and is skipped, and e2 leads to the new server 2.
2. Server 2 gets disc 3. Its first link is e1 to server 0, which was reached earlier, so e1 is a back edge and $\text{low}[2]$ drops from 3 to 1. The link e2 is the one it came by, and e3 leads to the new server 3.
3. Servers 3, 4, 5 and 6 get discovery times 4, 5, 6 and 7. At server 6 the link e7 goes to server 4, already reached with disc 5. This back edge gives $\text{low}[6] = 5$. The other links at server 6 are the one it came by, so server 6 is finished.
4. Back at server 5, $\text{low}[5] = \min(6, 5) = 5$. The test compares $\text{low}[6] = 5$ with $\text{disc}[5] = 6$, and 5 is not larger, so 5-6 is safe. Back at server 4, $\text{low}[5] = 5$ is compared with $\text{disc}[4] = 5$, which gives no bridge for 4-5. Server 4 then meets its last link e7, now from the other side, and server 6 has disc 7, so $\text{low}[4]$ stays 5.
5. Back at server 3 the test compares $\text{low}[4] = 5$ with $\text{disc}[3] = 4$. Since 5 is larger than 4, nothing below server 4 climbs back to server 3 or higher, and 3-4 is critical. Server 3 keeps low 4.
6. Back at server 2 the test compares $\text{low}[3] = 4$ with $\text{disc}[2] = 3$. Since 4 is larger than 3, the link 2-3 is critical. Server 2 keeps low 1, taken from its back edge.
7. Back at server 1, $\text{low}[2] = 1$ is not larger than $\text{disc}[1] = 2$, so 1-2 is safe, and $\text{low}[1]$ becomes 1. Back at server 0, $\text{low}[1] = 1$ is not larger than $\text{disc}[0] = 1$, so 0-1 is safe. The last link of server 0, e1, is a back edge seen from the top and changes nothing.

The final values are in the table.

| server | disc | low |
|---|---|---|
| 0 | 1 | 1 |
| 1 | 2 | 1 |
| 2 | 3 | 1 |
| 3 | 4 | 4 |
| 4 | 5 | 5 |
| 5 | 6 | 5 |
| 6 | 7 | 5 |

The left triangle has low 1 everywhere because of the back edge 2-0. The right triangle has low 5, the discovery time of server 4, because of the back edge 6-4. Server 3 has low 4, its own time, because no back edge leaves its subtree. The two critical links are exactly the tree edges whose lower end has a low value larger than the upper end's discovery time.

<Quiz id="q2" />

<details><summary>Trace of the run</summary>

```text id="lc1192-trace" output-of="critical_links_trace.c"
7 servers, links: e0=0-1 e1=0-2 e2=1-2 e3=2-3 e4=3-4 e5=4-5 e6=5-6 e7=6-4
adjacency (link ids): 0:[e0 e1] 1:[e0 e2] 2:[e1 e2 e3] 3:[e3 e4] 4:[e4 e5 e7] 5:[e5 e6] 6:[e6 e7]
visit 0: disc[0] = low[0] = 1
at 0: link e0 0-1, 1 not seen: tree edge, go down
  visit 1: disc[1] = low[1] = 2 (came by link e0)
  at 1: link e0 is the one we came by, skip
  at 1: link e2 1-2, 2 not seen: tree edge, go down
    visit 2: disc[2] = low[2] = 3 (came by link e2)
    at 2: link e1 0-2, 0 seen (disc 1): back edge, low[2] = min(3, 1) = 1
    at 2: link e2 is the one we came by, skip
    at 2: link e3 2-3, 3 not seen: tree edge, go down
      visit 3: disc[3] = low[3] = 4 (came by link e3)
      at 3: link e3 is the one we came by, skip
      at 3: link e4 3-4, 4 not seen: tree edge, go down
        visit 4: disc[4] = low[4] = 5 (came by link e4)
        at 4: link e4 is the one we came by, skip
        at 4: link e5 4-5, 5 not seen: tree edge, go down
          visit 5: disc[5] = low[5] = 6 (came by link e5)
          at 5: link e5 is the one we came by, skip
          at 5: link e6 5-6, 6 not seen: tree edge, go down
            visit 6: disc[6] = low[6] = 7 (came by link e6)
            at 6: link e6 is the one we came by, skip
            at 6: link e7 6-4, 4 seen (disc 5): back edge, low[6] = min(7, 5) = 5
            done 6: low[6] = 5
          back at 5 from 6: low[5] = min(6, low[6] = 5) = 5; low[6] = 5 <= disc[5] = 6: not critical
    disc: 1 2 3 4 5 6 7   low: 1 2 1 4 5 5 5
          done 5: low[5] = 5
        back at 4 from 5: low[4] = min(5, low[5] = 5) = 5; low[5] = 5 <= disc[4] = 5: not critical
    disc: 1 2 3 4 5 6 7   low: 1 2 1 4 5 5 5
        at 4: link e7 6-4, 6 seen (disc 7): back edge, low[4] = min(5, 7) = 5
        done 4: low[4] = 5
      back at 3 from 4: low[3] = min(4, low[4] = 5) = 4; low[4] = 5 > disc[3] = 4: CRITICAL
    disc: 1 2 3 4 5 6 7   low: 1 2 1 4 5 5 5
      done 3: low[3] = 4
    back at 2 from 3: low[2] = min(1, low[3] = 4) = 1; low[3] = 4 > disc[2] = 3: CRITICAL
    disc: 1 2 3 4 5 6 7   low: 1 2 1 4 5 5 5
    done 2: low[2] = 1
  back at 1 from 2: low[1] = min(2, low[2] = 1) = 1; low[2] = 1 <= disc[1] = 2: not critical
    disc: 1 2 3 4 5 6 7   low: 1 1 1 4 5 5 5
  done 1: low[1] = 1
back at 0 from 1: low[0] = min(1, low[1] = 1) = 1; low[1] = 1 <= disc[0] = 1: not critical
    disc: 1 2 3 4 5 6 7   low: 1 1 1 4 5 5 5
at 0: link e1 0-2, 2 seen (disc 3): back edge, low[0] = min(1, 3) = 1
done 0: low[0] = 1
final    disc: 1 2 3 4 5 6 7   low: 1 1 1 4 5 5 5
critical links: 2-3 3-4
```

</details>

### Cost and edge cases {#lc1192-cost}

The search gives each server a discovery time once. Every link appears in the adjacency lists of its two ends, so the loops over all servers together look at $2E$ link ends, and each look costs a constant number of operations: one comparison with `pe`, one subtraction for the other end and one comparison of two values. The total time is $\Theta(V + E)$. The arrays `disc`, `low` and `bridge` and the adjacency lists take $\Theta(V + E)$ space, and the recursion goes as deep as the longest path of the tree, up to $V$ calls. For 100000 servers and 100000 links this is about $3 \times 10^5$ steps, against $2 \times 10^{10}$ for the brute force.

The example program keeps `adj` as a table with room for 128 links at every server, which is fine for a network of 7 servers and not for 100000. A full-size solution stores the adjacency lists in arrays indexed by link number (a head array and a next array) so that the memory stays proportional to $V + E$. The search logic stays the same.

The edge cases below were run against the brute force as well.

- One server and no links: nothing is critical.
- Two servers joined by one link: that link is critical, since it is the whole network.
- A ring, such as the 4 servers in our output: no link is critical, because every pair on a cycle has two routes. The program prints 0 critical.
- A chain or a star: these networks are trees, and every link of a tree is critical. The chain of 4 servers prints 3 critical links, one fewer than the number of servers.
- Two links between the same pair of servers: neither is critical, because the search skips the link it came by and not the server it came from.
- A triangle with a tail: only the tail link is critical.
- A network that is split into separate parts: the problem promises a connected network, and the wrapper still starts a search from every server not yet reached, so each part is handled.

<Quiz id="q3" />

> [!NOTE] Interview corner
> **What to say aloud.** "A critical link is a bridge: with it gone, its two ends fall into different components. The direct method removes each link and walks the network, which is $E$ walks of $V + E$ steps each, too slow for 100000 links. One depth-first search is enough. I record a discovery time for each server and a low value, the smallest discovery time its subtree can reach with one back edge. After returning from a child $v$ of $u$, the link $u$-$v$ is critical when $\text{low}[v] > \text{disc}[u]$. The cost is $\Theta(V + E)$ time and space. I skip the link I came by, using its id, so repeated links are handled."
>
> **Follow-ups.** Articulation points use the same search with $\text{low}[v] \ge \text{disc}[u]$ and a special rule for the root, which is an articulation point when it has two or more children. Cutting every bridge and counting components gives the 2-edge-connected components. With 100000 servers the recursion can be deep, so say that you would use an explicit stack or a larger stack limit. The directed version, where a link has a direction, is a harder problem. The answer may be returned in any order unless the statement fixes one; ours is the input order.
>
> **Classic mistakes.** Skipping the parent server instead of the parent link makes a double link look critical. Writing $\ge$ instead of $>$ in the bridge test reports links that lie on a cycle: on our example it would flag 0-1 and 4-5. Updating $\text{low}[u]$ from $\text{low}[v]$ across a back edge, instead of from $\text{disc}[v]$, lets a low value travel further than one back edge. Forgetting to reset `disc` between test cases leaves stale times. Starting the timer at 0 makes the first server look unvisited.

## One search, two numbers per server {#wrap}

The direct method answers the question by its definition, one walk per link. The fast method notices that a single depth-first search already contains the answer: a tree edge from $u$ to $v$ is critical exactly when $\text{low}[v] > \text{disc}[u]$. The code skips the link it came by, identified by its number, treats every other visited neighbour as a back edge, and takes the minimum of discovery times along the way. On our example of 7 servers and 8 links it finds the links 2-3 and 3-4, and it runs in time proportional to the number of servers plus the number of links.

<Quiz id="q4" />
