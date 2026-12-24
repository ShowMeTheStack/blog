#include <stdio.h>
#include <stdlib.h>

#define ALPHA 26    /* letters 'a' to 'z' */

struct node {
    struct node *next[ALPHA];  /* 'a' + c */
    int end;                   /* 1: a word ends */
};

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

/* add word w (lowercase, 1 or more letters) */
void wild_add(struct node *root, const char *w)
{
    struct node *cur = root;
    int i, c;

    for (i = 0; w[i] != '\0'; i++) {
        c = w[i] - 'a';
        if (cur->next[c] == NULL)
            cur->next[c] = node_new();
        cur = cur->next[c];
    }
    cur->end = 1;
}

/* 1 if a word below t fits pat; '.' is any letter */
int wild_search(const struct node *t,
                const char *pat)
{
    int c;

    if (t == NULL)
        return 0;
    if (*pat == '\0')
        return t->end;
    if (*pat != '.')
        return wild_search(t->next[*pat - 'a'],
                           pat + 1);
    for (c = 0; c < ALPHA; c++)
        if (wild_search(t->next[c], pat + 1))
            return 1;
    return 0;
}

void wild_free(struct node *t)
{
    int c;

    if (t == NULL)
        return;
    for (c = 0; c < ALPHA; c++)
        wild_free(t->next[c]);
    free(t);
}

int main(void)
{
    struct node *root = node_new();
    int r;

    wild_add(root, "tap");
    wild_add(root, "top");
    wild_add(root, "tip");
    wild_add(root, "sun");
    r = wild_search(root, ".ip");
    printf("search .ip %d\n", r);
    wild_free(root);
    return 0;
}
