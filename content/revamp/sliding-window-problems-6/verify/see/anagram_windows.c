#include <stdio.h>
#include <string.h>

/* p and s hold lowercase letters. Writes the start of every
   window of s that is a rearrangement of p into out[],
   in increasing order, and returns how many there are. */
int anagram_windows(const char *p,
                    const char *s,
                    int out[])
{
    int need[26] = {0}, have[26] = {0};
    int m = (int)strlen(p);
    int n = (int)strlen(s);
    int i, c, matched = 0, found = 0;
    if (m < 1 || m > n)
        return 0;
    for (i = 0; i < m; i++)
        need[p[i] - 'a']++;
    for (c = 0; c < 26; c++)
        matched += need[c] == 0;
    for (i = 0; i < n; i++) {
        c = s[i] - 'a';  /* s[i] enters */
        matched -= have[c] == need[c];
        have[c]++;
        matched += have[c] == need[c];
        if (i >= m) {
            c = s[i - m] - 'a'; /* leaves */
            matched -= have[c] == need[c];
            have[c]--;
            matched += have[c] == need[c];
        }
        if (matched == 26)
            out[found++] = i - m + 1;
    }
    return found;
}

int main(void)
{
    int out[20], k, i;
    k = anagram_windows("aba", "abaxbaab", out);
    printf("%d windows:", k);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
