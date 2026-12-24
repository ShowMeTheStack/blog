#include <stdio.h>
#include <stdlib.h>

#define U 501            /* user ids 1..500 */
#define FEED 10          /* posts per feed */

/* A post: its id, the clock tick when it
   was made, and the author's older post. */
typedef struct Post {
    int id, time;
    struct Post *next;
} Post;

/* A user: own posts newest first, and the
   list of users followed. */
typedef struct {
    Post *posts;
    int *fol;
    int nf, cap;
} User;

typedef struct {
    User u[U];
    int clock;           /* ticks per post */
} Feed;

void feed_init(Feed *f)
{
    int i;
    for (i = 0; i < U; i++) {
        f->u[i].posts = NULL;
        f->u[i].fol = NULL;
        f->u[i].nf = 0;
        f->u[i].cap = 0;
    }
    f->clock = 0;
}

/* a new post goes to the front: O(1) */
void feed_post(Feed *f, int user, int id)
{
    Post *p = (Post *)malloc(sizeof(Post));
    if (p == NULL)
        exit(1);
    p->id = id;
    p->time = ++f->clock;
    p->next = f->u[user].posts;
    f->u[user].posts = p;
}

static int fol_find(const User *u, int b)
{
    int i;
    for (i = 0; i < u->nf; i++)
        if (u->fol[i] == b)
            return i;
    return -1;
}

void feed_follow(Feed *f, int a, int b)
{
    User *u = &f->u[a];
    if (a == b || fol_find(u, b) >= 0)
        return;
    if (u->nf == u->cap) {
        u->cap = u->cap ? 2 * u->cap : 4;
        u->fol = (int *)realloc(u->fol,
            (size_t)u->cap * sizeof(int));
        if (u->fol == NULL)
            exit(1);
    }
    u->fol[u->nf++] = b;
}

void feed_unfollow(Feed *f, int a, int b)
{
    User *u = &f->u[a];
    int i = fol_find(u, b);
    if (i >= 0)
        u->fol[i] = u->fol[--u->nf];
}

/* max-heap of list heads, keyed by time */
static void sift_up(Post **hp, int i)
{
    Post *x = hp[i];
    int p;
    while (i > 0) {
        p = (i - 1) / 2;
        if (hp[p]->time >= x->time)
            break;
        hp[i] = hp[p];
        i = p;
    }
    hp[i] = x;
}

static void sift_down(Post **hp, int n, int i)
{
    Post *x = hp[i];
    int k;
    while ((k = 2 * i + 1) < n) {
        if (k + 1 < n
            && hp[k + 1]->time > hp[k]->time)
            k++;
        if (hp[k]->time <= x->time)
            break;
        hp[i] = hp[k];
        i = k;
    }
    hp[i] = x;
}

/* the FEED newest posts of user and of the
   users followed, newest first; returns how
   many were written into out[] */
int feed_get(const Feed *f, int user, int out[])
{
    Post *hp[U];
    const User *u = &f->u[user];
    int n = 0, k = 0, i, w;
    if (u->posts != NULL)
        hp[n++] = u->posts;
    for (i = 0; i < u->nf; i++) {
        w = u->fol[i];
        if (f->u[w].posts != NULL) {
            hp[n] = f->u[w].posts;
            sift_up(hp, n++);
        }
    }
    while (n > 0 && k < FEED) {
        out[k++] = hp[0]->id;
        if (hp[0]->next != NULL)
            hp[0] = hp[0]->next;
        else
            hp[0] = hp[--n];
        if (n > 0)
            sift_down(hp, n, 0);
    }
    return k;
}

void feed_free(Feed *f)
{
    Post *p, *nx;
    int i;
    for (i = 0; i < U; i++) {
        for (p = f->u[i].posts; p; p = nx) {
            nx = p->next;
            free(p);
        }
        free(f->u[i].fol);
    }
}

static void show(const Feed *f, int user)
{
    int out[FEED], k, i;
    k = feed_get(f, user, out);
    printf("feed(%d) ->", user);
    for (i = 0; i < k; i++)
        printf(" %d", out[i]);
    printf("\n");
}

int main(void)
{
    static Feed f;
    feed_init(&f);
    feed_post(&f, 1, 101);
    feed_post(&f, 2, 201);
    feed_follow(&f, 1, 2);
    show(&f, 1);
    feed_post(&f, 2, 202);
    feed_post(&f, 3, 301);
    feed_follow(&f, 1, 3);
    feed_post(&f, 1, 102);
    show(&f, 1);
    feed_unfollow(&f, 1, 2);
    show(&f, 1);
    show(&f, 2);
    feed_free(&f);
    return 0;
}
