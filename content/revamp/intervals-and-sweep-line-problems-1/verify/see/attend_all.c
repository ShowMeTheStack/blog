#include <stdio.h>
#include <stdlib.h>

struct meeting {
    int start;
    int end;
};

static int by_start(const void *x, const void *y)
{
    const struct meeting *p = (const struct meeting *)x;
    const struct meeting *q = (const struct meeting *)y;
    return (p->start > q->start) - (p->start < q->start);
}

/* m holds n meetings, each [start, end) with start < end: a meeting that
   ends at 11 and one that starts at 11 do not clash. Sorts m by start.
   Returns 1 if one person can attend every meeting, else 0. */
int attend_all(struct meeting m[], int n)
{
    int i;
    qsort(m, (size_t)n, sizeof m[0], by_start);
    for (i = 1; i < n; i++) {
        if (m[i].start < m[i - 1].end)
            return 0;
    }
    return 1;
}

int main(void)
{
    struct meeting a[] = {{13, 15}, {9, 11}, {15, 17}, {11, 12}};
    struct meeting b[] = {{9, 11}, {13, 15}, {10, 12}, {15, 17}};
    printf("first day: %s\n", attend_all(a, 4) ? "yes" : "no");
    printf("second day: %s\n", attend_all(b, 4) ? "yes" : "no");
    return 0;
}
