#include <stdio.h>
#include <string.h>

#define MAXW 64   /* words in the list */
#define MAXL 8    /* letters in a word, plus the final 0 */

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

/* w[0..n-1]: distinct words of one length. A move changes
   one letter and must land on a word of the list. Returns
   the number of words in the shortest chain from w[s] to
   w[t], both ends counted, or 0 if there is no chain. */
int ladder_len(char w[][MAXL], int n, int s, int t)
{
    int dist[MAXW], q[MAXW];
    int head = 0, tail = 0, i, u;
    for (i = 0; i < n; i++)
        dist[i] = -1;
    dist[s] = 1;
    q[tail++] = s;
    while (head < tail) {
        u = q[head++];
        if (u == t)
            return dist[u];
        for (i = 0; i < n; i++)
            if (dist[i] < 0
                && one_apart(w[u], w[i])) {
                dist[i] = dist[u] + 1;
                q[tail++] = i;
            }
    }
    return 0;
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
    int n = 8, t = find(w, n, "warm");
    printf("cold to warm: %d words\n", ladder_len(w, n, 0, t));
    strcpy(w[1], "cork");          /* cord is gone from the list */
    printf("without cord: %d words\n", ladder_len(w, n, 0, t));
    return 0;
}
