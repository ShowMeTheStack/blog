/* repeated.c: is s a shorter block written 2 or more times (patnapatna, abcabcabc)? Returns the block length, or 0. */
#include <stdio.h>
#include <string.h>

#define MAXN 100

/* the first position of p in t, or -1 (problem 1) */
int find_word(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p), s, j;
    for (s = 0; s + m <= n; s++) {
        j = 0;
        while (j < m && t[s + j] == p[j])
            j++;
        if (j == m)
            return s;
    }
    return -1;
}

int repeated_block(const char *s)
{
    char t[2 * MAXN + 1];
    int n = (int)strlen(s), pos;
    if (n < 2)
        return 0;
    strcpy(t, s);
    strcat(t, s);                       /* s + s */
    t[2 * n - 1] = '\0';                /* drop its last letter */
    pos = find_word(t + 1, s);          /* and skip its first letter */
    if (pos < 0)
        return 0;
    return pos + 1;                     /* s sits at shift pos + 1 of s + s: the block length */
}

int main(void)
{
    const char *words[] = { "patnapatna", "patnapatn", "aaaa", "abcabcabc", "abaababaab" };
    int i;
    for (i = 0; i < 5; i++)
        printf("%s -> block %d\n", words[i], repeated_block(words[i]));
    return 0;
}
