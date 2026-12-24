#include <stdio.h>
#include <stdlib.h>

struct range {
    int lo;
    int hi;
};

static int by_hi(const void *x, const void *y)
{
    const struct range *p = (const struct range *)x;
    const struct range *q = (const struct range *)y;
    return (p->hi > q->hi) - (p->hi < q->hi);
}

/* r holds n balloons: balloon k covers the x values
   r[k].lo to r[k].hi, both ends included. An arrow
   at x bursts every balloon with lo <= x <= hi.
   Sorts r by hi, writes the arrow positions to
   arrows[] and returns how many arrows. */
int min_arrows(struct range r[], int n,
               int arrows[])
{
    int cnt = 0, i;
    if (n == 0)
        return 0;
    qsort(r, (size_t)n, sizeof r[0], by_hi);
    arrows[0] = r[0].hi;
    cnt = 1;
    for (i = 1; i < n; i++) {
        if (r[i].lo > arrows[cnt - 1]) {
            arrows[cnt] = r[i].hi;
            cnt++;
        }
    }
    return cnt;
}

int main(void)
{
    struct range r[] = {{3, 9}, {12, 16}, {0, 6},
                        {15, 19}, {6, 10}, {11, 13}};
    int arrows[6], cnt, i;
    cnt = min_arrows(r, 6, arrows);
    printf("%d arrows at x =", cnt);
    for (i = 0; i < cnt; i++)
        printf(" %d", arrows[i]);
    printf("\n");
    return 0;
}
