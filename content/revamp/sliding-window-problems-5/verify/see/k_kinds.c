#include <stdio.h>

/* Length of the longest substring of s that holds
   at most k different characters. */
int k_kinds(const char *s, int k)
{
    int count[256] = {0};  /* per char */
    int lo = 0, hi, kinds = 0, best = 0;
    for (hi = 0; s[hi] != '\0'; hi++) {
        int c = (unsigned char)s[hi];
        if (count[c] == 0)
            kinds++;  /* new kind */
        count[c]++;
        while (kinds > k) {  /* shrink */
            int d = (unsigned char)s[lo];
            count[d]--;
            if (count[d] == 0)
                kinds--;  /* kind gone */
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}

int main(void)
{
    printf("longest with 2 kinds: %d\n", k_kinds("abaccbbcbd", 2));
    return 0;
}
