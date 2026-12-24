/* alien.c: the letter order hidden in a sorted word list, with Kahn's algorithm. */
#include <stdio.h>

/* adj[a][b] = 1: a comes before b */
static int adj[26][26];
static int indeg[26];   /* rules into it */
static int seen[26];    /* 1 if it occurs */

/* w[0..n-1] is sorted in an unknown alphabet (small
   letters only). Writes that alphabet, only the letters
   that occur, into out[] and returns 1; returns 0 and an
   empty out[] when no alphabet fits the list. */
int alien_order(const char *w[], int n,
                char out[])
{
    int queue[26];
    int i, j, a, b, k = 0, letters = 0;
    int front = 0, rear = 0;
    for (a = 0; a < 26; a++) {
        seen[a] = 0;
        indeg[a] = 0;
        for (b = 0; b < 26; b++)
            adj[a][b] = 0;
    }
    for (i = 0; i < n; i++)
        for (j = 0; w[i][j]; j++)
            seen[w[i][j] - 'a'] = 1;
    /* each pair of neighbours: at most 1 rule */
    for (i = 0; i + 1 < n; i++) {
        for (j = 0; w[i][j] &&
                    w[i][j] == w[i + 1][j]; j++)
            ;
        if (w[i][j] == '\0')
            continue;      /* w[i] is a prefix */
        if (w[i + 1][j] == '\0') {
            out[0] = '\0'; /* longer word first */
            return 0;
        }
        a = w[i][j] - 'a';
        b = w[i + 1][j] - 'a';
        if (!adj[a][b]) {  /* a new rule */
            adj[a][b] = 1;
            indeg[b]++;
        }
    }
    for (a = 0; a < 26; a++) {
        letters += seen[a];
        if (seen[a] && indeg[a] == 0)
            queue[rear++] = a;
    }
    while (front < rear) {
        a = queue[front++];
        out[k++] = (char)('a' + a);
        for (b = 0; b < 26; b++)
            if (adj[a][b] && --indeg[b] == 0)
                queue[rear++] = b;
    }
    out[k] = '\0';
    if (k < letters) {
        out[0] = '\0';     /* a loop of rules */
        return 0;
    }
    return 1;
}

int main(void)
{
    const char *w1[] = {"bat", "bag", "gap", "gas", "sat"};
    const char *w2[] = {"abc", "ab"};
    const char *w3[] = {"ab", "ba", "ab"};
    char order[27];
    printf("bat bag gap gas sat: %s\n",
           alien_order(w1, 5, order) ? order : "impossible");
    printf("abc ab: %s\n",
           alien_order(w2, 2, order) ? order : "impossible");
    printf("ab ba ab: %s\n",
           alien_order(w3, 3, order) ? order : "impossible");
    return 0;
}
