#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALPHA 26    /* letters 'a' to 'z' */
#define MAXW 32     /* word length limit */
#define MAXP 4096   /* room for the pairs */

struct item {           /* a word index in a list */
    int w;
    struct item *next;
};

struct node {
    struct node *next[ALPHA];
    int word;           /* reverse ends here or -1 */
    struct item *pals;  /* passes here, rest is a
                           palindrome */
};

/* 1 if s[lo..hi-1] reads the same both ways */
static int is_pal(const char *s, int lo, int hi)
{
    hi--;
    while (lo < hi)
        if (s[lo++] != s[hi--])
            return 0;
    return 1;
}

static struct node *node_new(void)
{
    struct node *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->next[c] = NULL;
    t->word = -1;
    t->pals = NULL;
    return t;
}

static void add_item(struct node *t, int w)
{
    struct item *it = malloc(sizeof *it);

    if (it == NULL)
        exit(1);
    it->w = w;
    it->next = t->pals;
    t->pals = it;
}

static void trie_free(struct node *t)
{
    struct item *it, *nx;
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        trie_free(t->next[c]);
    for (it = t->pals; it != NULL; it = nx) {
        nx = it->next;
        free(it);
    }
    free(t);
}

/* insert r, the reverse of word j (m letters);
   at every node on the way, if the rest of r is a
   palindrome, j joins that node's list */
static void insert_rev(struct node *root,
                       const char *r, int m, int j)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; i < m; i++) {
        if (is_pal(r, i, m))
            add_item(cur, j);
        c = r[i] - 'a';
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    add_item(cur, j);       /* the empty rest */
    cur->word = j;
}

static void add_pair(int out[][2], int *k,
                     int i, int j)
{
    if (*k < MAXP) {
        out[*k][0] = i;
        out[*k][1] = j;
    }
    (*k)++;
}

/* every ordered pair (i, j), i != j, with
   words[i] + words[j] a palindrome; how many */
int palin_pairs(const char *words[], int n,
                int out[][2])
{
    struct node *root = node_new();
    const struct node *t;
    const struct item *it;
    char r[MAXW];
    int i, p, m, k = 0;

    for (i = 0; i < n; i++) {
        m = (int)strlen(words[i]);
        for (p = 0; p < m; p++)
            r[p] = words[i][m - 1 - p];
        insert_rev(root, r, m, i);
    }
    for (i = 0; i < n; i++) {
        const char *w = words[i];
        m = (int)strlen(w);
        t = root;
        for (p = 0; p < m && t != NULL; p++) {
            if (t->word >= 0 && t->word != i
                && is_pal(w, p, m))
                add_pair(out, &k, i, t->word);
            t = t->next[w[p] - 'a'];
        }
        it = t != NULL ? t->pals : NULL;
        for (; it != NULL; it = it->next)
            if (it->w != i)
                add_pair(out, &k, i, it->w);
    }
    trie_free(root);
    return k;
}

int main(void)
{
    const char *words[] = { "bat", "tab", "ab",
                            "a", "ba" };
    static int out[MAXP][2];
    int k, t;

    k = palin_pairs(words, 5, out);
    for (t = 0; t < k; t++)
        printf("(%d, %d) %s + %s = %s%s\n",
               out[t][0], out[t][1],
               words[out[t][0]], words[out[t][1]],
               words[out[t][0]], words[out[t][1]]);
    printf("%d pairs\n", k);
    return 0;
}
