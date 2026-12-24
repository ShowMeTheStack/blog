#include <stdio.h>
#include <stdlib.h>

/* A skip list: lane 0 is the whole sorted
   list; lane i is an express lane that
   holds a node only if a coin came up
   heads i times. A search starts on the
   top lane, drops a lane whenever the next
   value is too big, and walks about 2 nodes
   per lane: expected O(log n). */
#define MAXL 16          /* lanes 0..15 */

typedef struct Node {
    int val;
    int lvl;             /* in lanes 0..lvl-1 */
    struct Node *next[MAXL];
} Node;

typedef struct {
    Node *head;          /* sentinel node */
    int lvl;             /* lanes in use */
    unsigned long seed;  /* our coin */
} Skip;

void skip_init(Skip *s, unsigned long seed)
{
    int i;
    s->head = (Node *)malloc(sizeof(Node));
    if (s->head == NULL) exit(1);
    for (i = 0; i < MAXL; i++)
        s->head->next[i] = NULL;
    s->head->lvl = MAXL;
    s->lvl = 1;
    s->seed = seed;
}

/* 1 = heads, 0 = tails; the same sequence
   on every machine (31 bit arithmetic) */
static int coin(Skip *s)
{
    s->seed = (s->seed * 1103515245UL
               + 12345UL) & 0x7fffffffUL;
    return (int)((s->seed >> 16) & 1UL);
}

/* 1 lane, plus 1 more for every heads */
static int rand_level(Skip *s)
{
    int l = 1;
    while (l < MAXL && coin(s))
        l++;
    return l;
}

int skip_search(const Skip *s, int x)
{
    const Node *p = s->head;
    int i;
    for (i = s->lvl - 1; i >= 0; i--)
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
    p = p->next[0];
    return p != NULL && p->val == x;
}

void skip_add(Skip *s, int x)
{
    Node *upd[MAXL], *p = s->head, *q;
    int i, l;
    for (i = s->lvl - 1; i >= 0; i--) {
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
        upd[i] = p;    /* last node < x */
    }
    l = rand_level(s);
    while (s->lvl < l)    /* open new lanes */
        upd[s->lvl++] = s->head;
    q = (Node *)malloc(sizeof(Node));
    if (q == NULL) exit(1);
    q->val = x;
    q->lvl = l;
    for (i = 0; i < l; i++) {
        q->next[i] = upd[i]->next[i];
        upd[i]->next[i] = q;
    }
}

/* removes one copy of x; 1 if it was there */
int skip_erase(Skip *s, int x)
{
    Node *upd[MAXL], *p = s->head, *q;
    int i;
    for (i = s->lvl - 1; i >= 0; i--) {
        while (p->next[i] != NULL
               && p->next[i]->val < x)
            p = p->next[i];
        upd[i] = p;
    }
    q = p->next[0];
    if (q == NULL || q->val != x)
        return 0;
    for (i = 0; i < q->lvl; i++)
        upd[i]->next[i] = q->next[i];
    free(q);
    while (s->lvl > 1 &&
           s->head->next[s->lvl - 1] == NULL)
        s->lvl--;    /* drop empty lanes */
    return 1;
}

void skip_free(Skip *s)
{
    Node *p = s->head, *q;
    while (p != NULL) {
        q = p->next[0];
        free(p);
        p = q;
    }
    s->head = NULL;
}

int main(void)
{
    Skip s;
    skip_init(&s, 1614);
    skip_add(&s, 3);
    skip_add(&s, 6);
    skip_add(&s, 7);
    skip_add(&s, 9);
    skip_add(&s, 12);
    skip_add(&s, 19);
    skip_add(&s, 17);
    printf("search 19 -> %d\n", skip_search(&s, 19));
    printf("search 20 -> %d\n", skip_search(&s, 20));
    printf("erase 7 -> %d\n", skip_erase(&s, 7));
    printf("erase 7 -> %d\n", skip_erase(&s, 7));
    printf("search 7 -> %d\n", skip_search(&s, 7));
    skip_add(&s, 9);
    printf("erase 9 -> %d\n", skip_erase(&s, 9));
    printf("search 9 -> %d\n", skip_search(&s, 9));
    skip_free(&s);
    return 0;
}
