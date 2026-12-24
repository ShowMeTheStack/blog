#include <stdio.h>
#include <string.h>

#define MAXN 20                /* letters in the string */
#define MAXS (2 * MAXN)        /* letters and spaces of a sentence */

const char *str;               /* the string being cut */
int n;                         /* its length */
const char **words;            /* the dictionary */
int nwords;
int can[MAXN + 1];             /* can[i]: str[i..n-1] cuts into words */
char sent[MAXS];               /* the sentence built so far */
int slen;                      /* its length */
char (*out)[MAXS];             /* the finished sentences */
int count;

int is_word(int i, int j)      /* 1 if str[i..j-1] is a word */
{
    int k;
    for (k = 0; k < nwords; k++)
        if ((int)strlen(words[k]) == j - i
            && strncmp(str + i, words[k],
                       (size_t)(j - i)) == 0)
            return 1;
    return 0;
}

void fill_can(void)            /* yes or no table, from the right */
{
    int i, j;
    can[n] = 1;                /* nothing left to cut */
    for (i = n - 1; i >= 0; i--) {
        can[i] = 0;
        for (j = i + 1; j <= n; j++)
            if (can[j] && is_word(i, j)) {
                can[i] = 1;
                break;
            }
    }
}

void walk(int i)               /* str[0..i-1] is already in sent */
{
    int j, saved = slen;
    if (i == n) {              /* all cut: one sentence */
        sent[slen] = '\0';
        strcpy(out[count++], sent);
        return;
    }
    for (j = i + 1; j <= n; j++) {
        if (!can[j] || !is_word(i, j))
            continue;          /* no word, or a dead end after it */
        if (slen > 0)
            sent[slen++] = ' ';
        memcpy(sent + slen, str + i,
               (size_t)(j - i));    /* choose the word */
        slen += j - i;
        walk(j);               /* explore */
        slen = saved;          /* unchoose */
    }
}

/* Stores every way to cut s into dictionary words in dest, one
   sentence per row, and returns how many there are. s has at
   most MAXN letters; any word may be used again. */
int word_splits(const char *s, const char *dict[], int d,
                char dest[][MAXS])
{
    str = s;
    n = (int)strlen(s);
    words = dict;
    nwords = d;
    out = dest;
    count = 0;
    slen = 0;
    fill_can();
    walk(0);
    return count;
}

int main(void)
{
    static char res[64][MAXS];
    const char *dict[] = {"sun", "flow", "flower", "pot",
                          "sunflower", "flowerpot"};
    int k, i;
    k = word_splits("sunflowerpot", dict, 6, res);
    for (i = 0; i < k; i++)
        printf("%s\n", res[i]);
    printf("%d sentences\n", k);
    return 0;
}
