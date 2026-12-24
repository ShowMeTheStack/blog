#include <stdio.h>
#include <stdlib.h>

#define ALPHA 27    /* 'a' to 'z', and '/' as slot 26 */
#define SLASH 26

struct node {
    struct node *next[ALPHA];
    int end;                   /* 1: a folder path ends */
};

/* the child slot of a path character */
static int slot(char ch)
{
    return ch == '/' ? SLASH : ch - 'a';
}

struct node *node_new(void)
{
    struct node *t = malloc(sizeof *t);
    int c;

    if (t == NULL)
        exit(1);
    for (c = 0; c < ALPHA; c++)
        t->next[c] = NULL;
    t->end = 0;
    return t;
}

/* add a folder path such as /a/b */
void path_add(struct node *root, const char *p)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; p[i] != '\0'; i++) {
        c = slot(p[i]);
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    cur->end = 1;
}

/* 1 if an added folder ends just before a '/' of p */
int nested(const struct node *root, const char *p)
{
    const struct node *cur = root;
    int i;

    for (i = 0; p[i] != '\0' && cur != NULL; i++) {
        if (p[i] == '/' && cur->end)
            return 1;
        cur = cur->next[slot(p[i])];
    }
    return 0;
}

void trie_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        trie_free(t->next[c]);
    free(t);
}

/* keep[i] = 1 if folder i stays; returns how many stay */
int keep_folders(const char *const f[], int n, int keep[])
{
    struct node *root = node_new();
    int i, kept = 0;

    for (i = 0; i < n; i++)
        path_add(root, f[i]);
    for (i = 0; i < n; i++) {
        keep[i] = !nested(root, f[i]);
        kept += keep[i];
    }
    trie_free(root);
    return kept;
}

int main(void)
{
    const char *const f[] = { "/a", "/a/b", "/ab", "/c/d",
                              "/c/d/e", "/c/f" };
    int keep[6], i, kept;

    kept = keep_folders(f, 6, keep);
    printf("%d folders stay:", kept);
    for (i = 0; i < 6; i++)
        if (keep[i])
            printf(" %s", f[i]);
    printf("\n");
    return 0;
}
