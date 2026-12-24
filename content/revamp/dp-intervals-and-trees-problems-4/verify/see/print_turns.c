#include <stdio.h>
#include <string.h>

#define MAXS 100        /* letters in the string */

/* A printer prints, in one turn, a run of ONE letter on any
   stretch of the paper, over what is already there. Fewest turns
   to print the string s? dp[i][j] = fewest turns for s[i..j].
   The first letter s[i] is either printed alone (1 turn, then
   dp[i+1][j] for the rest), or it shares one stroke with a later
   equal letter s[k]: the part between them is printed on top
   afterwards (dp[i+1][k-1]) and s[k..j] costs dp[k][j], because
   the stroke of s[i] reaches s[k] for free. */
int print_turns(const char *s)
{
    static int dp[MAXS][MAXS];
    int n = (int)strlen(s);
    int len, i, j, k, best, mid;
    for (len = 1; len <= n; len++) {
        for (i = 0; i + len <= n; i++) {
            j = i + len - 1;
            if (len == 1) {
                dp[i][j] = 1;
                continue;
            }
            best = dp[i + 1][j] + 1;  /* s[i] alone */
            for (k = i + 1; k <= j; k++) {
                if (s[k] != s[i])
                    continue;
                mid = k == i + 1 ? 0 : dp[i + 1][k - 1];
                if (mid + dp[k][j] < best)
                    best = mid + dp[k][j];
            }
            dp[i][j] = best;
        }
    }
    return n == 0 ? 0 : dp[0][n - 1];
}

int main(void)
{
    printf("fewest turns for abcaab: %d\n", print_turns("abcaab"));
    return 0;
}
