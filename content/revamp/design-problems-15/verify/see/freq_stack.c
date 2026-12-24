/* A stack whose pop removes the most frequent value; among equally frequent
   values the one nearest the top goes. push and pop in O(1) on average:
   a hash map value -> count, and one plain stack per count level, where
   level f holds every value at the moment it reached count f. */
#include <stdio.h>
#include <stdlib.h>

#define M 13                 /* hash buckets */

typedef struct Item {        /* map entry: value -> count */
    int val, cnt;
    struct Item *next;
} Item;

typedef struct Node {        /* one pushed copy, in its level */
    int val;
    struct Node *down;
} Node;

typedef struct {
    Item *chain[M];
    Node **top;              /* top[f]: level f, f = 1..cap */
    int maxf, cap;
} FStack;

void fs_init(FStack *s, int cap)
{
    int i;
    for (i = 0; i < M; i++)
        s->chain[i] = NULL;
    s->top = (Node **)calloc((size_t)cap + 1,
                             sizeof(Node *));
    if (s->top == NULL) exit(1);
    s->maxf = 0;
    s->cap = cap;
}

/* the map entry of v, made with count 0 if new */
static Item *entry(FStack *s, int v)
{
    unsigned h = (unsigned)v % M;
    Item *x = s->chain[h];
    while (x != NULL && x->val != v)
        x = x->next;
    if (x == NULL) {
        x = (Item *)malloc(sizeof(Item));
        if (x == NULL) exit(1);
        x->val = v;
        x->cnt = 0;
        x->next = s->chain[h];
        s->chain[h] = x;
    }
    return x;
}

void fs_push(FStack *s, int v)
{
    Item *x = entry(s, v);
    Node *nd = (Node *)malloc(sizeof(Node));
    if (nd == NULL || x->cnt == s->cap) exit(1);
    x->cnt++;                /* v is now at level cnt */
    nd->val = v;
    nd->down = s->top[x->cnt];
    s->top[x->cnt] = nd;
    if (x->cnt > s->maxf)
        s->maxf = x->cnt;
}

/* the stack must not be empty */
int fs_pop(FStack *s)
{
    Node *nd = s->top[s->maxf];
    int v = nd->val;
    s->top[s->maxf] = nd->down;
    free(nd);
    entry(s, v)->cnt--;
    if (s->top[s->maxf] == NULL)
        s->maxf--;           /* the top level emptied */
    return v;
}

void fs_free(FStack *s)
{
    int i;
    for (i = 0; i < M; i++) {
        Item *x = s->chain[i], *xn;
        while (x != NULL) {
            xn = x->next;
            free(x);
            x = xn;
        }
        s->chain[i] = NULL;
    }
    for (i = 1; i <= s->maxf; i++) {
        Node *nd = s->top[i], *dn;
        while (nd != NULL) {
            dn = nd->down;
            free(nd);
            nd = dn;
        }
    }
    free(s->top);
    s->top = NULL;
    s->maxf = 0;
}

int main(void)
{
    FStack s;
    int i;
    static const int in[] = {3, 8, 3, 6, 8, 3, 6};
    fs_init(&s, 16);
    for (i = 0; i < 7; i++)
        fs_push(&s, in[i]);
    for (i = 0; i < 5; i++)
        printf("pop -> %d\n", fs_pop(&s));
    fs_push(&s, 8);
    printf("push 8\n");
    printf("pop -> %d\n", fs_pop(&s));
    printf("pop -> %d\n", fs_pop(&s));
    fs_free(&s);
    return 0;
}
