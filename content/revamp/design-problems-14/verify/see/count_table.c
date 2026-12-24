/* A counter table that always knows its least and most counted key.
   inc(key): count + 1 (a new key starts at 1); dec(key): count - 1, a key
   at 0 leaves the table; maxkey() / minkey(): any key with the largest /
   smallest count, "" when the table is empty. Every operation O(1) on
   average: a hash map from key to its node, and a doubly linked list of
   count groups kept in increasing order of count. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXK 16          /* longest key, with the '\0' */
#define M 11             /* hash buckets */

typedef struct Group Group;
typedef struct Key Key;

struct Key {
    char name[MAXK];
    Group *g;            /* the group it sits in */
    Key *prev, *next;    /* its place in the group */
    Key *hnext;          /* next key in the hash chain */
};

struct Group {           /* all keys with one count */
    int count;
    Key *first;          /* its keys, newest first */
    Group *prev, *next;  /* neighbours by count */
};

typedef struct {
    Group head, tail;    /* sentinels, counts go up */
    Key *chain[M];
} CTable;

static unsigned hash(const char *s)
{
    unsigned h = 0;
    while (*s != '\0')
        h = h * 31u + (unsigned char)*s++;
    return h % M;
}

void ct_init(CTable *t)
{
    int i;
    t->head.count = 0;
    t->head.first = NULL;
    t->head.prev = NULL;
    t->head.next = &t->tail;
    t->tail.count = 0;
    t->tail.first = NULL;
    t->tail.prev = &t->head;
    t->tail.next = NULL;
    for (i = 0; i < M; i++)
        t->chain[i] = NULL;
}

static Key *find(const CTable *t, const char *s)
{
    Key *k = t->chain[hash(s)];
    while (k != NULL && strcmp(k->name, s) != 0)
        k = k->hnext;
    return k;
}

/* a new empty group with this count, right after p */
static Group *group_after(Group *p, int count)
{
    Group *g = (Group *)malloc(sizeof(Group));
    if (g == NULL) exit(1);
    g->count = count;
    g->first = NULL;
    g->prev = p;
    g->next = p->next;
    p->next->prev = g;
    p->next = g;
    return g;
}

/* k joins group g at the front */
static void attach(Key *k, Group *g)
{
    k->g = g;
    k->prev = NULL;
    k->next = g->first;
    if (g->first != NULL)
        g->first->prev = k;
    g->first = k;
}

/* k leaves its group; an empty group is freed */
static void detach(Key *k)
{
    Group *g = k->g;
    if (k->prev != NULL)
        k->prev->next = k->next;
    else
        g->first = k->next;
    if (k->next != NULL)
        k->next->prev = k->prev;
    if (g->first == NULL) {
        g->prev->next = g->next;
        g->next->prev = g->prev;
        free(g);
    }
}

void ct_inc(CTable *t, const char *s)
{
    Key *k = find(t, s);
    Group *g, *nx;
    if (k == NULL) {             /* a new key */
        unsigned h = hash(s);
        k = (Key *)malloc(sizeof(Key));
        if (k == NULL) exit(1);
        strcpy(k->name, s);
        k->hnext = t->chain[h];
        t->chain[h] = k;
        g = &t->head;            /* count 0 */
        k->g = NULL;
    } else
        g = k->g;
    nx = g->next;
    if (nx == &t->tail || nx->count != g->count + 1)
        nx = group_after(g, g->count + 1);
    if (k->g != NULL)
        detach(k);
    attach(k, nx);
}

/* s must be in the table */
void ct_dec(CTable *t, const char *s)
{
    Key *k = find(t, s), **pp;
    Group *g = k->g, *pv;
    if (g->count > 1) {
        pv = g->prev;
        if (pv == &t->head || pv->count != g->count - 1)
            pv = group_after(pv, g->count - 1);
        detach(k);
        attach(k, pv);
        return;
    }
    detach(k);                   /* count 1 -> 0: gone */
    pp = &t->chain[hash(s)];
    while (*pp != k)
        pp = &(*pp)->hnext;
    *pp = k->hnext;
    free(k);
}

const char *ct_maxkey(const CTable *t)
{
    const Group *g = t->tail.prev;
    return g == &t->head ? "" : g->first->name;
}

const char *ct_minkey(const CTable *t)
{
    const Group *g = t->head.next;
    return g == &t->tail ? "" : g->first->name;
}

void ct_free(CTable *t)
{
    Group *g = t->head.next, *gn;
    while (g != &t->tail) {
        Key *k = g->first, *kn;
        while (k != NULL) {
            kn = k->next;
            free(k);
            k = kn;
        }
        gn = g->next;
        free(g);
        g = gn;
    }
    ct_init(t);
}

int main(void)
{
    CTable t;
    ct_init(&t);
    ct_inc(&t, "cat");
    ct_inc(&t, "dog");
    ct_inc(&t, "cat");
    ct_inc(&t, "owl");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_inc(&t, "cat");
    ct_inc(&t, "dog");
    ct_dec(&t, "cat");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_dec(&t, "owl");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_dec(&t, "dog");
    ct_dec(&t, "dog");
    printf("max %s, min %s\n", ct_maxkey(&t), ct_minkey(&t));
    ct_dec(&t, "cat");
    ct_dec(&t, "cat");
    printf("max \"%s\", min \"%s\"\n", ct_maxkey(&t), ct_minkey(&t));
    ct_free(&t);
    return 0;
}
