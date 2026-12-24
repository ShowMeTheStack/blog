#include <stdio.h>

#define MAXN 64

/* Numbers arrive one at a time. P[i] is the product
   of the first i numbers after the most recent 0.
   P[0] = 1, the empty product. */
struct last_k {
    int P[MAXN + 1];
    int n;          /* count since the last 0 */
};

void lk_init(struct last_k *s)
{
    s->P[0] = 1;
    s->n = 0;
}

void lk_add(struct last_k *s, int v)
{
    if (v == 0) {
        s->n = 0;       /* a 0 wipes every product */
        return;
    }
    s->P[s->n + 1] = s->P[s->n] * v;
    s->n++;
}

/* Product of the last k numbers added. */
int lk_get(const struct last_k *s, int k)
{
    if (k > s->n)       /* a 0 is among the last k */
        return 0;
    return s->P[s->n] / s->P[s->n - k];
}

int main(void)
{
    struct last_k s;
    int adds[6] = {2, 5, 0, 3, 4, 6};
    int i;

    lk_init(&s);
    for (i = 0; i < 6; i++)
        lk_add(&s, adds[i]);
    printf("last 2: %d\n", lk_get(&s, 2));
    printf("last 3: %d\n", lk_get(&s, 3));
    printf("last 4: %d\n", lk_get(&s, 4));
    lk_add(&s, 2);
    printf("last 4: %d\n", lk_get(&s, 4));
    printf("last 5: %d\n", lk_get(&s, 5));
    return 0;
}
