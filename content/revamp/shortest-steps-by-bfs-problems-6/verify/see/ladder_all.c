#include <stdio.h>
#include <string.h>

#define MAXW 64    /* words in the list */
#define MAXL 8     /* letters in a word, plus the final 0 */
#define MAXCH 200  /* chains we can store */

/* 1 if the two words differ in exactly one letter. */
static int one_apart(const char *a, const char *b)
{
    int diff = 0;
    while (*a) {
        if (*a != *b)
            diff++;
        a++;
        b++;
    }
    return diff == 1;
}

static int far[MAXW];     /* moves from w[i] to the target */
static int path[MAXW];    /* the chain being built */
static int count;         /* chains found */

/* BFS from the TARGET w[t]: far[i] = fewest moves from
   w[i] to w[t], -1 if w[i] cannot reach it. */
static void bfs_from_target(char w[][MAXL], int n,
                            int t)
{
    int q[MAXW], head = 0, tail = 0, i, u;
    for (i = 0; i < n; i++)
        far[i] = -1;
    far[t] = 0;
    q[tail++] = t;
    while (head < tail) {
        u = q[head++];
        for (i = 0; i < n; i++)
            if (far[i] < 0
                && one_apart(w[u], w[i])) {
                far[i] = far[u] + 1;
                q[tail++] = i;
            }
    }
}

/* DFS from w[u], stepping only to a word that is exactly
   1 move nearer to the target: every walk ends at the
   target and is a shortest chain. */
static void collect(char w[][MAXL], int n, int u,
                    int depth, int out[][MAXW])
{
    int i;
    path[depth] = u;
    if (far[u] == 0) {
        if (count < MAXCH)
            memcpy(out[count], path,
                   (depth + 1) * sizeof(int));
        count++;
        return;
    }
    for (i = 0; i < n; i++)
        if (far[i] == far[u] - 1
            && one_apart(w[u], w[i]))
            collect(w, n, i, depth + 1, out);
}

/* Every shortest chain from w[s] to w[t]: chain k is
   out[k][0..*len-1], as positions in w. Returns how many
   chains there are (0 when w[t] cannot be reached). */
int ladder_all(char w[][MAXL], int n, int s, int t,
               int out[][MAXW], int *len)
{
    bfs_from_target(w, n, t);
    count = 0;
    *len = 0;
    if (far[s] < 0)
        return 0;
    *len = far[s] + 1;
    collect(w, n, s, 0, out);
    return count;
}

/* position of word x in w[0..n-1], or -1 */
static int find(char w[][MAXL], int n, const char *x)
{
    int i;
    for (i = 0; i < n; i++)
        if (strcmp(w[i], x) == 0)
            return i;
    return -1;
}

int main(void)
{
    char w[MAXW][MAXL] = {"cold", "cord", "card", "word",
                          "ward", "worm", "wart", "warm"};
    static int out[MAXCH][MAXW];
    int n = 8, t = find(w, n, "warm"), len, k, i, j;
    k = ladder_all(w, n, 0, t, out, &len);
    for (i = 0; i < k; i++) {
        for (j = 0; j < len; j++)
            printf(j ? " %s" : "%s", w[out[i][j]]);
        printf("\n");
    }
    printf("%d chains of %d words\n", k, len);
    return 0;
}
