/* rotation.c: is b a rotation of a? A rotation moves some front part of a to its back: kolkata -> katakol. */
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

int is_rotation(const char *a, const char *b)
{
    char aa[2 * MAXN + 1];
    if (strlen(a) != strlen(b))
        return 0;                       /* different lengths: never */
    strcpy(aa, a);
    strcat(aa, a);                      /* a + a holds every rotation of a */
    return find_word(aa, b) >= 0;
}

int main(void)
{
    printf("kolkata, katakol: %d\n", is_rotation("kolkata", "katakol"));
    printf("kolkata, katalok: %d\n", is_rotation("kolkata", "katalok"));
    printf("kolkata, kolkata: %d\n", is_rotation("kolkata", "kolkata"));
    return 0;
}
