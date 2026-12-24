#include <stdio.h>

#define MAXK 100

/* The average of the last k readings of a stream. The
   last k readings sit in a circular buffer of k cells:
   the newest overwrites the oldest, and sum follows. */
typedef struct {
    int buf[MAXK];
    int k;
    int count;      /* filled cells, at most k */
    int next;       /* the cell the next reading uses */
    int sum;        /* the sum of the filled cells */
} MovAvg;

void ma_init(MovAvg *m, int k)
{
    m->k = k;
    m->count = 0;
    m->next = 0;
    m->sum = 0;
}

double ma_next(MovAvg *m, int x)
{
    if (m->count == m->k)
        m->sum -= m->buf[m->next];
    else
        m->count++;
    m->buf[m->next] = x;
    m->next = (m->next + 1) % m->k;
    m->sum += x;
    return (double)m->sum / m->count;
}

int main(void)
{
    int r[] = {3, 9, 4, 10, 2, 7};
    MovAvg m;
    int i;

    ma_init(&m, 3);
    for (i = 0; i < 6; i++)
        printf("reading %d: average of the last 3 is %.2f\n", r[i], ma_next(&m, r[i]));
    return 0;
}
