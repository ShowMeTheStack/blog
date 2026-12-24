#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cnt[256];            /* how often each character occurs */

/* More frequent characters first; equal counts by character code. */
static int cmp_count(const void *x, const void *y)
{
    int a = *(const unsigned char *)x;
    int b = *(const unsigned char *)y;
    if (cnt[a] != cnt[b])
        return cnt[b] - cnt[a];
    return a - b;
}

/* Rewrites s with its characters grouped, the most frequent
   group first. */
void sort_by_count(char s[])
{
    unsigned char kinds[256];
    int i, c, k = 0, w = 0;
    memset(cnt, 0, sizeof cnt);
    for (i = 0; s[i]; i++)
        cnt[(unsigned char)s[i]]++;
    for (c = 0; c < 256; c++)
        if (cnt[c] > 0)
            kinds[k++] = (unsigned char)c;
    qsort(kinds, k, 1, cmp_count);
    for (i = 0; i < k; i++)
        for (c = 0; c < cnt[kinds[i]]; c++)
            s[w++] = (char)kinds[i];
}

int main(void)
{
    char s[] = "mississippi";
    sort_by_count(s);
    printf("%s\n", s);
    return 0;
}
