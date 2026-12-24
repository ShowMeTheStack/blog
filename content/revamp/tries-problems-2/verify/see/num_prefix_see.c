#include <stdio.h>
#include <stdlib.h>

#define DIGITS 10   /* children: the digits 0 to 9 */

struct dnode {
    struct dnode *next[DIGITS];  /* '0' + d */
};

struct dnode *dnode_new(void)
{
    struct dnode *t = malloc(sizeof *t);
    int d;

    if (t == NULL)
        exit(1);
    for (d = 0; d < DIGITS; d++)
        t->next[d] = NULL;
    return t;
}

/* store the decimal digits of x as a path */
void digits_add(struct dnode *root, int x)
{
    char s[12];
    struct dnode *cur = root;
    int i, d;

    sprintf(s, "%d", x);
    for (i = 0; s[i] != '\0'; i++) {
        d = s[i] - '0';
        if (cur->next[d] == NULL)
            cur->next[d] = dnode_new();
        cur = cur->next[d];
    }
}

/* how many leading digits of y the trie holds */
int digits_shared(const struct dnode *root, int y)
{
    char s[12];
    const struct dnode *cur = root;
    int i;

    sprintf(s, "%d", y);
    for (i = 0; s[i] != '\0'; i++) {
        cur = cur->next[s[i] - '0'];
        if (cur == NULL)
            break;
    }
    return i;
}

void dnode_free(struct dnode *t)
{
    int d;

    if (t == NULL)
        return;
    for (d = 0; d < DIGITS; d++)
        dnode_free(t->next[d]);
    free(t);
}

/* longest prefix shared by some a[i] and some b[j] */
int longest_shared(const int a[], int n,
                   const int b[], int m)
{
    struct dnode *root = dnode_new();
    int i, len, best = 0;

    for (i = 0; i < n; i++)
        digits_add(root, a[i]);
    for (i = 0; i < m; i++) {
        len = digits_shared(root, b[i]);
        if (len > best)
            best = len;
    }
    dnode_free(root);
    return best;
}

int main(void)
{
    int a[] = { 245, 2460, 83 };
    int b[] = { 2461, 8, 24 };
    int best;

    best = longest_shared(a, 3, b, 3);
    printf("longest shared prefix: %d digits\n", best);
    return 0;
}
