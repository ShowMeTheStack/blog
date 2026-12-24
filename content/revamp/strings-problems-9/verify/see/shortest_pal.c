#include <stdio.h>
#include <string.h>

#define MAXN 50000
static char w[2 * MAXN + 2]; /* s#rev(s) */
static int pi[2 * MAXN + 2];

/* pi[i] = length of the longest border of
   p[0..i]: prefix that is also suffix */
void prefix_function(const char *p, int m,
                     int pi[])
{
    int k = 0, i;

    pi[0] = 0;
    for (i = 1; i < m; i++) {
        while (k > 0 && p[i] != p[k])
            k = pi[k - 1]; /* next border */
        if (p[i] == p[k])
            k++;
        pi[i] = k;
    }
}

/* longest prefix of s (n letters) that
   reads the same backwards: its length */
int pal_prefix(const char *s, int n)
{
    int i;

    strcpy(w, s);
    w[n] = '#';           /* never in s */
    for (i = 0; i < n; i++)
        w[n + 1 + i] = s[n - 1 - i];
    w[2 * n + 1] = '\0';
    prefix_function(w, 2 * n + 1, pi);
    return pi[2 * n];
}

/* out = reverse of s[L..n-1], then s */
void shortest_palindrome(const char *s,
                         char *out)
{
    int n = (int)strlen(s), L, i, a = 0;

    L = pal_prefix(s, n);
    for (i = n - 1; i >= L; i--)
        out[a++] = s[i];
    strcpy(out + a, s);
}

int main(void)
{
    static const char *s[] = { "abacab", "race", "noon", "x", "" };
    char out[128];
    int i;

    for (i = 0; i < 5; i++) {
        shortest_palindrome(s[i], out);
        printf("%s -> %s (added %d)\n", s[i], out,
               (int)(strlen(out) - strlen(s[i])));
    }
    return 0;
}
