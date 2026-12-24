#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26
#define MAXC 8     /* grid columns at most */

struct trie {
    struct trie *child[ALPHA];
    int wid;   /* word ending here, or -1 */
};

static struct trie *new_node(void)
{
    struct trie *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->child[c] = NULL;
    t->wid = -1;
    return t;
}

/* add word number id to the trie */
static void insert(struct trie *root, const char *w,
                   int id)
{
    struct trie *cur = root;
    int i, c;

    for (i = 0; w[i] != '\0'; i++) {
        c = w[i] - 'a';
        if (cur->child[c] == NULL)
            cur->child[c] = new_node();
        cur = cur->child[c];
    }
    cur->wid = id;
}

static void free_trie(struct trie *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        free_trie(t->child[c]);
    free(t);
}

/* t = the trie node of the letters on the path so
   far. Step onto cell (r, c): follow its letter in
   the trie; stop as soon as no word continues. */
static void walk(char g[][MAXC], int R, int C,
                 int r, int c, struct trie *t,
                 int found[])
{
    struct trie *nx;
    char ch;

    if (r < 0 || r >= R || c < 0 || c >= C)
        return;
    ch = g[r][c];
    if (ch == '#')          /* already on the path */
        return;
    nx = t->child[ch - 'a'];
    if (nx == NULL)             /* no word goes on */
        return;
    if (nx->wid >= 0) {
        found[nx->wid] = 1;
        nx->wid = -1;       /* report it once */
    }
    g[r][c] = '#';              /* on the path now */
    walk(g, R, C, r - 1, c, nx, found);
    walk(g, R, C, r + 1, c, nx, found);
    walk(g, R, C, r, c - 1, nx, found);
    walk(g, R, C, r, c + 1, nx, found);
    g[r][c] = ch;               /* step back */
}

/* found[i] = 1 if words[i] can be traced in the grid
   along side neighbours, each cell once per word.
   Returns how many words were found. */
int find_words(char g[][MAXC], int R, int C,
               const char *words[], int nw,
               int found[])
{
    struct trie *root = new_node();
    int i, r, c, k = 0;

    for (i = 0; i < nw; i++) {
        insert(root, words[i], i);
        found[i] = 0;
    }
    for (r = 0; r < R; r++)
        for (c = 0; c < C; c++)
            walk(g, R, C, r, c, root, found);
    free_trie(root);
    for (i = 0; i < nw; i++)
        k += found[i];
    return k;
}

int main(void)
{
    char g[3][MAXC] = {"cat", "ore", "dgs"};
    const char *words[] = {"cat", "car", "core", "cod", "dog",
                           "rat", "ace", "cats", "rest"};
    int found[9], i, k;

    k = find_words(g, 3, 3, words, 9, found);
    printf("%d words found:", k);
    for (i = 0; i < 9; i++)
        if (found[i])
            printf(" %s", words[i]);
    printf("\n");
    return 0;
}
