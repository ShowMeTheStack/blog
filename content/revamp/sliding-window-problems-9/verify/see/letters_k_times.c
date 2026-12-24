#include <stdio.h>
#include <string.h>

/* One pass that allows exactly t different letters in the
   window: grow on the right, shrink while more than t
   letters are inside, and record the window when all t
   letters have count >= k. Returns the longest such. */
static int pass_t(const char *s, int n,
                  int k, int t)
{
    int cnt[26] = {0};
    int i = 0, j, c, kinds = 0, full = 0;
    int best = 0;
    for (j = 0; j < n; j++) {
        c = s[j] - 'a';   /* enters */
        cnt[c]++;
        if (cnt[c] == 1)
            kinds++;
        if (cnt[c] == k)
            full++;
        while (kinds > t) {
            c = s[i] - 'a'; /* leaves */
            if (cnt[c] == k)
                full--;
            cnt[c]--;
            if (cnt[c] == 0)
                kinds--;
            i++;
        }
        if (kinds == t && full == t
            && j - i + 1 > best)
            best = j - i + 1;
    }
    return best;
}

/* s holds lowercase letters, k >= 1. Length of the
   longest stretch of s in which every letter that
   appears does so at least k times; 0 if none. */
int letters_k_times(const char *s, int k)
{
    int n = (int)strlen(s), seen[26] = {0};
    int i, t, total = 0, best = 0, b;
    for (i = 0; i < n; i++)
        seen[s[i] - 'a'] = 1;
    for (i = 0; i < 26; i++)
        total += seen[i]; /* letters in s */
    for (t = 1; t <= total; t++) {
        b = pass_t(s, n, k, t);
        if (b > best)
            best = b;
    }
    return best;
}

int main(void)
{
    printf("longest: %d\n", letters_k_times("cadcbabacc", 2));
    return 0;
}
