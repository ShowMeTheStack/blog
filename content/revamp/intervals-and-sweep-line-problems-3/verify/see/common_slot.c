#include <stdio.h>
#include <stdlib.h>

struct slot {
    int start;
    int end;
};

static int by_start(const void *x, const void *y)
{
    const struct slot *p = (const struct slot *)x;
    const struct slot *q = (const struct slot *)y;
    return (p->start > q->start) - (p->start < q->start);
}

/* a (n slots) and b (m slots) are the free times of two people, in any order;
   the slots of one person never overlap. Both arrays get sorted by start.
   Looks for the earliest time s with both people free during [s, s + d]
   (d >= 1). Returns 1 and sets *from = s, or returns 0 if there is none. */
int common_slot(struct slot a[], int n,
                struct slot b[], int m,
                int d, int *from)
{
    int i = 0, j = 0, lo, hi;
    qsort(a, (size_t)n, sizeof a[0], by_start);
    qsort(b, (size_t)m, sizeof b[0], by_start);
    while (i < n && j < m) {
        lo = a[i].start;
        if (b[j].start > lo)
            lo = b[j].start;
        hi = a[i].end;
        if (b[j].end < hi)
            hi = b[j].end;
        if (hi - lo >= d) {
            *from = lo;
            return 1;
        }
        if (a[i].end < b[j].end)
            i++;
        else
            j++;
    }
    return 0;
}

int main(void)
{
    struct slot a[] = {{35, 65}, {5, 20}, {75, 99}};
    struct slot b[] = {{18, 25}, {60, 85}, {1, 6}};
    int s;
    if (common_slot(a, 3, b, 3, 8, &s))
        printf("8 minutes: [%d, %d]\n", s, s + 8);
    else
        printf("8 minutes: no common slot\n");
    if (common_slot(a, 3, b, 3, 12, &s))
        printf("12 minutes: [%d, %d]\n", s, s + 12);
    else
        printf("12 minutes: no common slot\n");
    return 0;
}
