#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXW 1000

static int cmp_int(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

/* n words of small letters. Any two letters, in
   any words, may be swapped as often as we like.
   Returns the largest number of words that can
   be palindromes at the same time. */
int max_palindromes(const char *words[], int n)
{
    int cnt[26] = {0}, len[MAXW];
    int pairs = 0, made = 0, i, c;
    for (i = 0; i < n; i++) {
        const char *w = words[i];
        len[i] = (int)strlen(w);
        for (c = 0; w[c] != '\0'; c++)
            cnt[w[c] - 'a']++;
    }
    for (c = 0; c < 26; c++)
        pairs += cnt[c] / 2;    /* the shared pool */
    qsort(len, (size_t)n, sizeof len[0], cmp_int);
    for (i = 0; i < n; i++) {   /* shortest first */
        if (pairs < len[i] / 2)
            break;
        pairs -= len[i] / 2;
        made++;
    }
    return made;
}

int main(void)
{
    const char *w[] = {"abcd", "ae", "cf", "x", "bgb"};
    printf("%d palindromes\n", max_palindromes(w, 5));
    return 0;
}
