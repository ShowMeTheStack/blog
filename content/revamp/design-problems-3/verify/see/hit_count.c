#include <stdio.h>

#define WINDOW 300        /* seconds: 5 minutes */

/* A ring of WINDOW slots. Second t uses slot
   t mod WINDOW; the slot remembers which
   second it holds and how many hits it got.
   Times never go backwards. */
typedef struct {
    int time[WINDOW];
    int count[WINDOW];
} Hits;

void hits_init(Hits *h)
{
    int i;
    for (i = 0; i < WINDOW; i++) {
        h->time[i] = 0;
        h->count[i] = 0;
    }
}

/* one hit at second t */
void hits_hit(Hits *h, int t)
{
    int i = t % WINDOW;
    if (h->time[i] != t) {  /* an old second */
        h->time[i] = t;
        h->count[i] = 0;
    }
    h->count[i]++;
}

/* hits in the last WINDOW seconds:
   times t - WINDOW + 1 .. t */
int hits_count(const Hits *h, int t)
{
    int i, total = 0;
    for (i = 0; i < WINDOW; i++)
        if (t - h->time[i] < WINDOW)
            total += h->count[i];
    return total;
}

int main(void)
{
    static Hits h;
    hits_init(&h);
    hits_hit(&h, 1);
    hits_hit(&h, 1);
    hits_hit(&h, 2);
    printf("count(4) -> %d\n", hits_count(&h, 4));
    hits_hit(&h, 300);
    printf("count(300) -> %d\n", hits_count(&h, 300));
    printf("count(301) -> %d\n", hits_count(&h, 301));
    hits_hit(&h, 301);
    printf("count(302) -> %d\n", hits_count(&h, 302));
    printf("count(600) -> %d\n", hits_count(&h, 600));
    printf("count(601) -> %d\n", hits_count(&h, 601));
    return 0;
}
