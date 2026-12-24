/* find_word.c: the first position where the word p occurs in the text t, or -1 when it never does. */
#include <stdio.h>
#include <string.h>

int find_word(const char *t, const char *p)
{
    int n = (int)strlen(t);
    int m = (int)strlen(p), s, j;
    for (s = 0; s + m <= n; s++) {      /* every shift where p still fits */
        j = 0;
        while (j < m && t[s + j] == p[j])
            j++;                        /* stop at the first mismatch */
        if (j == m)
            return s;                   /* the first match wins */
    }
    return -1;
}

int main(void)
{
    printf("cad in abracadabra: %d\n", find_word("abracadabra", "cad"));
    printf("cab in abracadabra: %d\n", find_word("abracadabra", "cab"));
    printf("abra in abracadabra: %d\n", find_word("abracadabra", "abra"));
    return 0;
}
