#include <stdio.h>

#define MAXB 64   /* a calendar holds at most MAXB bookings */

typedef struct {
    int start[MAXB];   /* sorted by start */
    int end[MAXB];     /* booking k: [start, end) */
    int n;             /* bookings stored */
} Calendar;

/* Tries to book [start, end), start < end. A booking may begin exactly when
   another ends. Returns 1 and stores it if it clashes with nothing, else 0. */
int book(Calendar *c, int start, int end)
{
    int lo = 0, hi = c->n, mid, k;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (c->start[mid] < start)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && c->end[lo - 1] > start)
        return 0;
    if (lo < c->n && c->start[lo] < end)
        return 0;
    for (k = c->n; k > lo; k--) {
        c->start[k] = c->start[k - 1];
        c->end[k] = c->end[k - 1];
    }
    c->start[lo] = start;
    c->end[lo] = end;
    c->n++;
    return 1;
}

int main(void)
{
    Calendar cal;
    int s[] = {10, 15, 20, 5, 8, 2, 30};
    int e[] = {20, 25, 30, 10, 12, 6, 35};
    int k;
    cal.n = 0;
    for (k = 0; k < 7; k++)
        printf("book [%d,%d): %s\n", s[k], e[k], book(&cal, s[k], e[k]) ? "yes" : "no");
    printf("calendar:");
    for (k = 0; k < cal.n; k++)
        printf(" [%d,%d)", cal.start[k], cal.end[k]);
    printf("\n");
    return 0;
}
