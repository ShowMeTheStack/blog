#include <stdio.h>
#include <string.h>

#define MAXN 64

/* 1 if the len letters at p are a word */
static int is_word(const char *p, int len,
                   const char *dict[], int d)
{
    int k;

    for (k = 0; k < d; k++)
        if ((int)strlen(dict[k]) == len
            && strncmp(p, dict[k], (size_t)len) == 0)
            return 1;
    return 0;
}

/* 1 if s can be cut into dictionary words */
int word_cut(const char *s, const char *dict[],
             int d)
{
    int n = (int)strlen(s), ok[MAXN + 1], i, j;

    /* the empty start can always be cut */
    ok[0] = 1;
    for (i = 1; i <= n; i++) {
        ok[i] = 0;
        /* the last word is s[j..i-1] */
        for (j = 0; j < i; j++)
            if (ok[j]
                && is_word(s + j, i - j, dict, d)) {
                ok[i] = 1;
                break;
            }
    }
    return ok[n];
}

int main(void)
{
    const char *dict[] = {"rocks", "rock", "solid", "old"};
    const char *dict2[] = {"a", "aa", "aaa"};

    printf("rocksolid: %d\n", word_cut("rocksolid", dict, 4));
    printf("rocksold: %d\n", word_cut("rocksold", dict, 4));
    printf("rockss: %d\n", word_cut("rockss", dict, 4));
    printf("aaaaaaab: %d\n", word_cut("aaaaaaab", dict2, 3));
    return 0;
}
