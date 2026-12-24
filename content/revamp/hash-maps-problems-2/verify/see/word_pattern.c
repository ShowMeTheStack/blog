#include <stdio.h>
#include <string.h>

#define M 128  /* table size, n < M */
/* first word with this text, and its letter */
static int own[M], let[M];

/* a string hash: h = h * 33 + c for each letter */
static int slot(const char *x)
{
    unsigned h = 5381;
    while (*x)
        h = h * 33 + (unsigned char)*x++;
    return (int)(h % M);
}

/* the slot of word x, or the empty slot for it */
static int find(const char *w[],
                const char *x)
{
    int h = slot(x);
    while (own[h] != -1 &&
           strcmp(w[own[h]], x) != 0)
        h = (h + 1) % M;
    return h;
}

/* pat[i] is the letter for word i. 1 if one letter
   always means one word and one word one letter. */
int word_pattern(const char pat[],
                 const char *w[], int n)
{
    int used[26] = {0}, h, i;
    if ((int)strlen(pat) != n)
        return 0;
    for (h = 0; h < M; h++)
        own[h] = -1;
    for (i = 0; i < n; i++) {
        int c = pat[i] - 'a';
        h = find(w, w[i]);
        if (own[h] == -1) {    /* a new word */
            if (used[c])
                return 0;
            used[c] = 1;
            own[h] = i;
            let[h] = c;
        } else if (let[h] != c)
            return 0;
    }
    return 1;
}

int main(void)
{
    const char *a[] = {"red", "blue", "blue", "red"};
    const char *b[] = {"red", "blue", "blue", "green"};
    const char *c[] = {"go", "go"};
    printf("xyyx red blue blue red: %d\n", word_pattern("xyyx", a, 4));
    printf("xyyx red blue blue green: %d\n", word_pattern("xyyx", b, 4));
    printf("ab go go: %d\n", word_pattern("ab", c, 2));
    return 0;
}
