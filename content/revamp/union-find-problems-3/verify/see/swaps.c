/* swaps.c: the smallest string when the letters at paired positions may be swapped as often
   as we like. Union-find over the positions, then the letters of each group sorted. */
#include <stdio.h>
#include <string.h>

#define MAXN 100000

static int parent[MAXN];                /* parent[x] == x marks the leader of a group */
static int size[MAXN];                  /* group size, valid at the leader */
static int head[MAXN], nxt[MAXN];       /* the positions of each group as a list, increasing */

static int find(int x)                  /* the leader of x's group, halving the path on the way */
{
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static int unite(int a, int b)          /* 1 if two groups were joined, 0 if already together */
{
    int ra = find(a), rb = find(b), t;
    if (ra == rb)
        return 0;
    if (size[ra] < size[rb]) {
        t = ra;
        ra = rb;
        rb = t;
    }
    parent[rb] = ra;
    size[ra] += size[rb];
    return 1;
}

/* s holds n lowercase letters; p[i] = {a, b} says the letters at positions a and b may be
   swapped, any number of times. Rewrites s into the smallest string that can be reached. */
void smallest_string(char s[], int n, int p[][2], int m)
{
    int i, r, c, cnt[26];
    for (i = 0; i < n; i++) {
        parent[i] = i;
        size[i] = 1;
        head[i] = -1;
    }
    for (i = 0; i < m; i++)
        unite(p[i][0], p[i][1]);
    for (i = n - 1; i >= 0; i--) {      /* onto the leader's list */
        r = find(i);
        nxt[i] = head[r];
        head[r] = i;
    }
    for (r = 0; r < n; r++) {
        if (head[r] == -1)
            continue;                   /* r is not a leader */
        memset(cnt, 0, sizeof cnt);
        for (i = head[r]; i != -1; i = nxt[i])
            cnt[s[i] - 'a']++;          /* count the group's letters */
        c = 0;
        for (i = head[r]; i != -1; i = nxt[i]) {
            while (cnt[c] == 0)
                c++;                    /* the smallest letter still unused */
            s[i] = (char)('a' + c);
            cnt[c]--;
        }
    }
}

int main(void)
{
    char s[] = "ecfbda";
    int p[][2] = {{0, 3}, {3, 5}, {1, 2}};
    printf("before: %s\n", s);
    smallest_string(s, 6, p, 3);
    printf("after:  %s\n", s);
    return 0;
}
