#include <stdio.h>

/* Index of the first letter of s (only a to z)
   that occurs exactly once in s, or -1. */
int first_unique(const char *s)
{
    /* a hash map with 26 keys */
    int cnt[26] = {0};
    int i;
    for (i = 0; s[i] != '\0'; i++)
        /* pass 1: count */
        cnt[s[i] - 'a']++;
    for (i = 0; s[i] != '\0'; i++)
        /* pass 2: first with count 1 */
        if (cnt[s[i] - 'a'] == 1)
            return i;
    return -1;
}

int main(void)
{
    printf("teeter: %d\n", first_unique("teeter"));
    printf("abab: %d\n", first_unique("abab"));
    return 0;
}
