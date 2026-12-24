#include <stdio.h>
#include <string.h>

/* Shortest window of s that holds every letter of t,
   repeats included. Returns its length (0 if none)
   and puts its start index in *start. */
int shortest_cover(const char s[], const char t[],
                   int *start)
{
    int need[256], have[256];
    int i, c, lo = 0, hi, missing = 0, best = 0;
    int n = (int)strlen(s);
    memset(need, 0, sizeof need);
    memset(have, 0, sizeof have);
    for (i = 0; t[i] != '\0'; i++)
        if (need[(unsigned char)t[i]]++ == 0)
            missing++;        /* distinct letters */
    *start = 0;
    if (missing == 0)
        return 0;                 /* empty pattern */
    for (hi = 0; hi < n; hi++) {
        c = (unsigned char)s[hi];
        if (++have[c] == need[c])
            missing--;        /* c is covered now */
        while (missing == 0) {    /* valid: shrink */
            if (best == 0 || hi - lo + 1 < best) {
                best = hi - lo + 1;
                *start = lo;
            }
            c = (unsigned char)s[lo];
            if (have[c]-- == need[c])
                missing++;    /* c short again */
            lo++;
        }
    }
    return best;
}

int main(void)
{
    const char *s = "acbbaca", *t = "aba";
    int start, len = shortest_cover(s, t, &start);
    if (len == 0)
        printf("no window of %s covers %s\n", s, t);
    else
        printf("shortest window: %.*s\nstart %d, length %d\n",
               len, s + start, start, len);
    return 0;
}
