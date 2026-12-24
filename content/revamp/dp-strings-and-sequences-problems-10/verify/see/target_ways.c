#include <stdio.h>
#include <string.h>

#define MAXT 1000          /* letters in the target */
#define M 1000000007

/* a + b modulo M, both already below M (from the number
   theory episode: 2 * M still fits in an int) */
static int addmod(int a, int b)
{
    int s = a + b;
    return s >= M ? s - M : s;
}

/* a * b modulo M with no value above 2 * M: double a,
   halve b */
static int mulmod(int a, int b)
{
    int r = 0;
    while (b > 0) {
        if (b % 2 == 1)
            r = addmod(r, a);
        a = addmod(a, a);
        b = b / 2;
    }
    return r;
}

/* k words of the same length, and a target. The target is
   built letter by letter: letter i comes from a column to
   the RIGHT of the column that gave letter i - 1, out of
   any word that has this letter in that column. How many
   ways, modulo M? ways[i] = ways to build the first i
   letters of the target from the columns seen so far. */
int target_ways(const char *words[], int k,
                const char *target)
{
    int m = (int)strlen(words[0]);
    int n = (int)strlen(target);
    int ways[MAXT + 1], cnt[26];
    int i, j, w, c;
    for (i = 0; i <= n; i++)
        ways[i] = 0;
    ways[0] = 1;                 /* the empty target */
    for (j = 0; j < m; j++) {    /* column by column */
        for (c = 0; c < 26; c++)
            cnt[c] = 0;
        for (w = 0; w < k; w++)
            cnt[words[w][j] - 'a']++;
        for (i = n; i >= 1; i--) {   /* back to front */
            c = cnt[target[i - 1] - 'a'];
            c = mulmod(ways[i - 1], c);
            ways[i] = addmod(ways[i], c);
        }
    }
    return ways[n];
}

int main(void)
{
    const char *words[] = {"cab", "abc", "acb"};
    printf("target ab from cab abc acb: %d ways\n",
           target_ways(words, 3, "ab"));
    return 0;
}
