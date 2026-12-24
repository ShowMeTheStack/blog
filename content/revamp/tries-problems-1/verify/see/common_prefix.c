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
void trie_add(struct node *root, const char *w)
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

/* the longest beginning shared by every added word:
   walk down while a node has exactly 1 child and no
   word ends there. Returns the length */
int common_prefix(const struct node *root,
                  char out[])
{
    const struct node *cur = root;
    int len = 0, c, kids, only;

    for (;;) {
        if (cur->end)   /* a word ends here */
            break;
        kids = 0;
        only = 0;
        for (c = 0; c < ALPHA; c++)
            if (cur->next[c] != NULL) {
                kids++;
                only = c;
            }
        if (kids != 1)  /* the words part */
            break;
        out[len++] = (char)('a' + only);
        cur = cur->next[only];
    }
    out[len] = '\0';
    return len;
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

static void show(const char *words[], int n)
{
    struct node *root = node_new();
    char out[64];
    int i, len;

    for (i = 0; i < n; i++) {
        trie_add(root, words[i]);
        printf("%s ", words[i]);
    }
    len = common_prefix(root, out);
    printf("-> \"%s\" (%d letters)\n", out, len);
    trie_free(root);
}

int main(void)
{
    static const char *s1[] = {"intern", "internet", "interval",
                               "internal"};
    static const char *s2[] = {"cart", "carton", "car"};
    static const char *s3[] = {"dog", "cat"};

    show(s1, 4);
    show(s2, 3);
    show(s3, 2);
    return 0;
}
