#include <stdio.h>
#include <stdlib.h>

/* One index remembers only the snapshots in
   which it was written: pairs (snap id, value)
   with the ids increasing. */
typedef struct {
    int *id, *val;
    int n, cap;
} Hist;

typedef struct {
    Hist *h;      /* one history per index */
    int len;      /* array length */
    int snaps;    /* snapshots taken so far */
} SnapArr;

void snap_init(SnapArr *s, int len)
{
    int i;
    s->h = (Hist *)malloc(
        (size_t)len * sizeof(Hist));
    if (s->h == NULL) exit(1);
    for (i = 0; i < len; i++) {
        s->h[i].id = NULL;
        s->h[i].val = NULL;
        s->h[i].n = 0;
        s->h[i].cap = 0;
    }
    s->len = len;
    s->snaps = 0;
}

/* set index i to v in the current snapshot */
void snap_set(SnapArr *s, int i, int v)
{
    Hist *h = &s->h[i];
    if (h->n > 0 &&
        h->id[h->n - 1] == s->snaps) {
        h->val[h->n - 1] = v;     /* overwrite */
        return;
    }
    if (h->n == h->cap) {         /* grow */
        h->cap = h->cap ? 2 * h->cap : 2;
        h->id = (int *)realloc(h->id,
            (size_t)h->cap * sizeof(int));
        h->val = (int *)realloc(h->val,
            (size_t)h->cap * sizeof(int));
        if (h->id == NULL || h->val == NULL)
            exit(1);
    }
    h->id[h->n] = s->snaps;
    h->val[h->n] = v;
    h->n++;
}

/* take a snapshot; returns its id 0, 1, 2 ... */
int snap_take(SnapArr *s)
{
    s->snaps++;
    return s->snaps - 1;
}

/* the value of index i in snapshot sid: the
   last pair with id <= sid, or 0 if none */
int snap_get(const SnapArr *s, int i,
             int sid)
{
    const Hist *h = &s->h[i];
    int lo = 0, hi = h->n - 1, mid, ans = -1;
    while (lo <= hi) {
        mid = lo + (hi - lo) / 2;
        if (h->id[mid] <= sid) {
            ans = mid;
            lo = mid + 1;
        } else
            hi = mid - 1;
    }
    return ans < 0 ? 0 : h->val[ans];
}

void snap_free(SnapArr *s)
{
    int i;
    for (i = 0; i < s->len; i++) {
        free(s->h[i].id);
        free(s->h[i].val);
    }
    free(s->h);
}

int main(void)
{
    SnapArr s;
    snap_init(&s, 3);
    snap_set(&s, 0, 5);
    printf("snap -> %d\n", snap_take(&s));
    snap_set(&s, 0, 6);
    printf("snap -> %d\n", snap_take(&s));
    snap_set(&s, 1, 7);
    printf("get(0, 0) -> %d\n", snap_get(&s, 0, 0));
    printf("get(0, 1) -> %d\n", snap_get(&s, 0, 1));
    printf("get(1, 0) -> %d\n", snap_get(&s, 1, 0));
    snap_set(&s, 0, 8);
    snap_set(&s, 0, 9);
    printf("snap -> %d\n", snap_take(&s));
    printf("get(0, 2) -> %d\n", snap_get(&s, 0, 2));
    printf("get(1, 2) -> %d\n", snap_get(&s, 1, 2));
    printf("get(2, 1) -> %d\n", snap_get(&s, 2, 1));
    printf("get(0, 1) -> %d\n", snap_get(&s, 0, 1));
    snap_free(&s);
    return 0;
}
