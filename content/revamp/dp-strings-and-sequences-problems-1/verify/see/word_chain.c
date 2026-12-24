#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXW 64
#define MAXL 16

/* Sorting rule: shorter words first, and words of
   one length in dictionary order. */
static int by_len(const void *p, const void *q)
{
    const char *a = *(const char *const *)p;
    const char *b = *(const char *const *)q;
    int la = (int)strlen(a), lb = (int)strlen(b);
    if (la != lb)
        return la - lb;
    return strcmp(a, b);
}

/* Binary search for s in the sorted array w:
   its position, or -1 when s is not a word. */
static int find(const char *w[], int n,
                const char *s)
{
    int lo = 0, hi = n - 1, mid, c;
    while (lo <= hi) {
        mid = (lo + hi) / 2;
        c = by_len(&w[mid], &s);
        if (c == 0)
            return mid;
        if (c < 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

/* Longest chain in which every word is the previous
   word with one letter inserted somewhere.
   best[i] = longest chain that ends at word i. */
int word_chain(const char *words[], int n)
{
    const char *w[MAXW];
    int best[MAXW], i, p, j, len, answer = 0;
    char cand[MAXL + 1];
    for (i = 0; i < n; i++)
        w[i] = words[i];
    qsort(w, (size_t)n, sizeof w[0], by_len);
    for (i = 0; i < n; i++) {
        best[i] = 1;
        len = (int)strlen(w[i]);
        for (p = 0; p < len; p++) {
            memcpy(cand, w[i], (size_t)p);
            strcpy(cand + p, w[i] + p + 1);
            j = find(w, n, cand);
            if (j >= 0 && best[j] + 1 > best[i])
                best[i] = best[j] + 1;
        }
        if (best[i] > answer)
            answer = best[i];
    }
    return answer;
}

int main(void)
{
    const char *words[] = {"cart", "at", "dog", "chart", "a",
                           "cat", "art", "chat", "carts"};
    printf("%d\n", word_chain(words, 9));
    return 0;
}
