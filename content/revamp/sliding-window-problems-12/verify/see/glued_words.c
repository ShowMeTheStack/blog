#include <stdio.h>
#include <string.h>

#define MAXW 16                   /* at most 16 words */

/* Which word starts at p? The index of the first
   equal word in the list, or -1 if none. Repeated
   words share one id, so counts add up. */
static int word_id(const char *p,
        const char *const words[], int k, int w)
{
    int i;
    for (i = 0; i < k; i++)
        if (strncmp(p, words[i], (size_t)w) == 0)
            return i;
    return -1;
}

/* Every start i where s[i..i + k*w) is the k words
   (all of length w) glued in some order, each used
   as often as it is in the list. Starts go to out[]
   grouped by offset; returns how many. */
int glued_words(const char s[],
        const char *const words[], int k, int w,
        int out[])
{
    int need[MAXW], have[MAXW];
    int i, r, lo, hi, id, cnt, m = 0;
    int n = (int)strlen(s);
    if (k < 1 || k > MAXW || w < 1)
        return 0;
    for (i = 0; i < k; i++)
        need[i] = 0;
    for (i = 0; i < k; i++)
        need[word_id(words[i], words, k, w)]++;
    for (r = 0; r < w; r++) {    /* each offset */
        for (i = 0; i < k; i++)
            have[i] = 0;
        lo = r;
        cnt = 0;
        for (hi = r; hi + w <= n; hi += w) {
            id = word_id(s + hi, words, k, w);
            if (id < 0) {     /* not a word: restart */
                for (i = 0; i < k; i++)
                    have[i] = 0;
                cnt = 0;
                lo = hi + w;
                continue;
            }
            have[id]++;
            cnt++;
            /* too many of it: drop from the left */
            while (have[id] > need[id]) {
                have[word_id(s + lo, words, k, w)]--;
                cnt--;
                lo += w;
            }
            if (cnt == k) {   /* all k words: a hit */
                out[m++] = lo;
                have[word_id(s + lo, words, k, w)]--;
                cnt--;
                lo += w;
            }
        }
    }
    return m;
}

int main(void)
{
    const char *s = "abababcdxcdabab";
    const char *words[] = {"ab", "cd", "ab"};
    int out[32], i, m = glued_words(s, words, 3, 2, out);
    printf("starts:");
    for (i = 0; i < m; i++)
        printf(" %d", out[i]);
    printf("\n");
    return 0;
}
