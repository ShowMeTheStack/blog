#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LEN 8      /* a token id, up to 7 chars */
#define M 101      /* hash buckets */

/* A token sits in two structures: the list
   ordered by expiry time (prev, next) and a
   hash chain on its id (hnext). */
typedef struct Tok {
    char id[LEN];
    int exp;                 /* expiry time */
    struct Tok *prev, *next, *hnext;
} Tok;

typedef struct {
    int ttl, size;
    Tok *bucket[M];
    Tok head, tail;          /* sentinels */
} Auth;

void auth_init(Auth *a, int ttl)
{
    int s;
    a->ttl = ttl;
    a->size = 0;
    for (s = 0; s < M; s++)
        a->bucket[s] = NULL;
    a->head.next = &a->tail;
    a->tail.prev = &a->head;
}

static unsigned slot_of(const char *id)
{
    unsigned h = 0;
    while (*id)
        h = h * 31 + (unsigned char)*id++;
    return h % M;
}

static Tok *find(const Auth *a, const char *id)
{
    Tok *x = a->bucket[slot_of(id)];
    while (x != NULL && strcmp(x->id, id) != 0)
        x = x->hnext;
    return x;
}

static void unlink_tok(Tok *x)
{
    x->prev->next = x->next;
    x->next->prev = x->prev;
}

/* the newest expiry is the largest: append */
static void push_back(Auth *a, Tok *x)
{
    x->next = &a->tail;
    x->prev = a->tail.prev;
    a->tail.prev->next = x;
    a->tail.prev = x;
}

/* drop every token expired at time now:
   they are all at the front of the list */
static void purge(Auth *a, int now)
{
    Tok *x = a->head.next, **pp;
    while (x != &a->tail && x->exp <= now) {
        unlink_tok(x);
        pp = &a->bucket[slot_of(x->id)];
        while (*pp != x)
            pp = &(*pp)->hnext;
        *pp = x->hnext;
        free(x);
        a->size--;
        x = a->head.next;
    }
}

void auth_generate(Auth *a, const char *id,
                   int now)
{
    Tok *x;
    unsigned s;
    purge(a, now);
    x = find(a, id);
    if (x != NULL) {          /* id in use */
        unlink_tok(x);
        x->exp = now + a->ttl;
        push_back(a, x);
        return;
    }
    x = (Tok *)malloc(sizeof(Tok));
    if (x == NULL) exit(1);
    strcpy(x->id, id);
    x->exp = now + a->ttl;
    s = slot_of(id);
    x->hnext = a->bucket[s];
    a->bucket[s] = x;
    push_back(a, x);
    a->size++;
}

/* an unexpired token gets a fresh expiry */
void auth_renew(Auth *a, const char *id,
                int now)
{
    Tok *x;
    purge(a, now);
    x = find(a, id);
    if (x == NULL)
        return;
    unlink_tok(x);
    x->exp = now + a->ttl;
    push_back(a, x);
}

int auth_count(Auth *a, int now)
{
    purge(a, now);
    return a->size;
}

void auth_free(Auth *a)
{
    Tok *x = a->head.next, *nx;
    while (x != &a->tail) {
        nx = x->next;
        free(x);
        x = nx;
    }
}

int main(void)
{
    Auth a;
    auth_init(&a, 5);
    auth_generate(&a, "aaa", 1);
    auth_generate(&a, "bbb", 2);
    auth_renew(&a, "aaa", 3);
    printf("count at 6 -> %d\n", auth_count(&a, 6));
    auth_generate(&a, "ccc", 7);
    printf("count at 7 -> %d\n", auth_count(&a, 7));
    auth_renew(&a, "bbb", 8);
    auth_renew(&a, "ccc", 10);
    printf("count at 14 -> %d\n", auth_count(&a, 14));
    printf("count at 15 -> %d\n", auth_count(&a, 15));
    auth_free(&a);
    return 0;
}
