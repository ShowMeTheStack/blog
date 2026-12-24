#include <stdio.h>
#include <stdlib.h>

/* remainder -> first prefix index, kept in
   an open addressing table with linear
   probing (keys are 0..k-1, -1 = empty) */
typedef struct {
    int *key, *pos;
    int m;
} Table;

static void tab_init(Table *t, int m)
{
    int i;
    t->m = m;
    t->key = (int *)malloc((size_t)m
                           * sizeof(int));
    t->pos = (int *)malloc((size_t)m
                           * sizeof(int));
    if (t->key == NULL || t->pos == NULL)
        exit(1);
    for (i = 0; i < m; i++)
        t->key[i] = -1;
}

/* the slot of r, or the empty slot where
   r would go */
static int tab_slot(const Table *t, int r)
{
    int i = r % t->m;
    while (t->key[i] != -1
           && t->key[i] != r)
        i = (i + 1) % t->m;
    return i;
}

static void tab_free(Table *t)
{
    free(t->key);
    free(t->pos);
}

/* 1 if some stretch a[*lo..*hi] of 2 or
   more numbers has a sum that is a multiple
   of k (0 counts), else 0 */
int has_multiple(const int a[], int n,
                 int k, int *lo, int *hi)
{
    Table t;
    int j, r = 0, found = 0;
    tab_init(&t, 2 * n + 3);
    t.key[tab_slot(&t, 0)] = 0;
    t.pos[tab_slot(&t, 0)] = -1;
    /* empty prefix: remainder 0 at -1 */
    for (j = 0; j < n && !found; j++) {
        int s;
        r = ((r + a[j]) % k + k) % k;
        s = tab_slot(&t, r);
        if (t.key[s] == -1) {
            t.key[s] = r;   /* first time */
            t.pos[s] = j;
        } else if (j - t.pos[s] >= 2) {
            *lo = t.pos[s] + 1;
            *hi = j;
            found = 1;
        }
    }
    tab_free(&t);
    return found;
}

int main(void)
{
    int a[] = {4, 6, 2, 1, 5};
    int lo = 0, hi = 0;
    if (has_multiple(a, 5, 6, &lo, &hi))
        printf("yes: a[%d..%d]\n", lo, hi);
    else
        printf("no\n");
    return 0;
}
