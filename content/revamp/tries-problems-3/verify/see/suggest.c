#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ALPHA 26    /* letters 'a' to 'z' */
#define MAXL 32     /* longest product name, with the zero */
#define TOP 3       /* suggestions per keystroke */

struct node {
    struct node *next[ALPHA];  /* 'a' + c */
    int end;                   /* 1: a name ends */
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

/* add a product name (lowercase, 1 or more letters) */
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

/* words below t in a to z order into out, at most TOP */
static void collect(const struct node *t, char *buf,
                    int depth, char out[][MAXL], int *k)
{
    int c;

    if (t->end) {
        buf[depth] = '\0';
        strcpy(out[*k], buf);
        (*k)++;
    }
    for (c = 0; c < ALPHA && *k < TOP; c++)
        if (t->next[c] != NULL) {
            buf[depth] = (char)('a' + c);
            collect(t->next[c], buf, depth + 1, out, k);
        }
}

/* at most TOP names with this prefix, a to z, in out */
int suggest(const struct node *root, const char *prefix,
            char out[][MAXL])
{
    const struct node *cur = root;
    char buf[MAXL];
    int i, k = 0;

    for (i = 0; prefix[i] != '\0'; i++) {
        buf[i] = prefix[i];
        cur = cur->next[prefix[i] - 'a'];
        if (cur == NULL)
            return 0;
    }
    collect(cur, buf, i, out, &k);
    return k;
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

int main(void)
{
    const char *products[] = { "mouse", "mousepad", "monitor",
                               "mobile", "mug" };
    const char *typed = "moux";
    struct node *root = node_new();
    char prefix[MAXL], out[TOP][MAXL];
    int i, j, k;

    for (i = 0; i < 5; i++)
        trie_add(root, products[i]);
    for (i = 0; typed[i] != '\0'; i++) {
        prefix[i] = typed[i];
        prefix[i + 1] = '\0';
        k = suggest(root, prefix, out);
        printf("%-5s", prefix);
        for (j = 0; j < k; j++)
            printf(" %s", out[j]);
        printf("%s\n", k == 0 ? " (nothing)" : "");
    }
    trie_free(root);
    return 0;
}
