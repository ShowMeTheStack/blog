#include <stdio.h>

/* 1 if t is s with its letters rearranged
   (both strings hold only the letters a to z),
   else 0. */
int is_anagram(const char *s, const char *t)
{
    /* a hash map with 26 keys: cnt[c - 'a'] */
    int cnt[26] = {0};
    int i;
    for (i = 0; s[i] != '\0' && t[i] != '\0'; i++) {
        /* s adds a letter */
        cnt[s[i] - 'a']++;
        /* t takes it back */
        cnt[t[i] - 'a']--;
    }
    if (s[i] != '\0' || t[i] != '\0')
        /* different lengths */
        return 0;
    for (i = 0; i < 26; i++)
        if (cnt[i] != 0)
            return 0;
    return 1;
}

int main(void)
{
    printf("rescue secure: %d\n", is_anagram("rescue", "secure"));
    printf("tablet bottle: %d\n", is_anagram("tablet", "bottle"));
    return 0;
}
