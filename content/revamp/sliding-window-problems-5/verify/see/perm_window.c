#include <stdio.h>
#include <string.h>

/* 1 if the two letter counts agree for all 26 letters. */
static int same(const int *x, const int *y)
{
    int c;
    for (c = 0; c < 26; c++)
        if (x[c] != y[c])
            return 0;
    return 1;
}

/* p and s hold lowercase letters. Returns the start of the
   first window of s that is a rearrangement of p, or -1. */
int perm_window(const char *p, const char *s)
{
    int need[26] = {0}, have[26] = {0};
    int m = (int)strlen(p);
    int n = (int)strlen(s), i;
    if (m > n)
        return -1;
    for (i = 0; i < m; i++) {
        need[p[i] - 'a']++;
        have[s[i] - 'a']++;
    }
    if (same(need, have))
        return 0;
    for (i = m; i < n; i++) {  /* slide */
        have[s[i] - 'a']++;  /* enters */
        have[s[i - m] - 'a']--; /* leaves */
        if (same(need, have))
            return i - m + 1;
    }
    return -1;
}

int main(void)
{
    printf("window found at %d\n", perm_window("abc", "aabbbcbacb"));
    return 0;
}
