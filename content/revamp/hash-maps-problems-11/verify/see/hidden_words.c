#include <stdio.h>
#include <string.h>

#define MAXW 5000

/* A text s and n words. Counts the words that are
   hidden in s as a subsequence (letters in order,
   gaps allowed). Buckets: head[c] is the list of
   words whose next wanted letter is c, as a linked
   list through nxt[]; pos[w] is how many letters of
   word w are matched so far. One pass over s. */
int count_hidden(const char *s,
                 const char *words[], int n)
{
    int head[26], nxt[MAXW], pos[MAXW];
    int c, w, i, found = 0;
    for (c = 0; c < 26; c++)
        head[c] = -1;
    for (w = 0; w < n; w++) {   /* each word waits */
        c = words[w][0] - 'a';  /* letter 1 */
        pos[w] = 0;
        nxt[w] = head[c];
        head[c] = w;
    }
    for (i = 0; s[i] != '\0'; i++) {
        int list;
        c = s[i] - 'a';
        list = head[c];         /* take the bucket */
        head[c] = -1;
        while (list != -1) {
            w = list;
            list = nxt[w];
            pos[w]++;
            if (words[w][pos[w]] == '\0') {
                found++;    /* whole word seen */
            } else {
                c = words[w][pos[w]] - 'a';
                nxt[w] = head[c];   /* wait again */
                head[c] = w;
            }
        }
    }
    return found;
}

int main(void)
{
    const char *w[] = {"ab", "abd", "bb", "dba", "cad"};
    printf("%d words hidden\n", count_hidden("acbdab", w, 5));
    return 0;
}
