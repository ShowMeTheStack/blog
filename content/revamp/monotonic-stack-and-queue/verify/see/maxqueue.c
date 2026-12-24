#include <stdio.h>

#define MAXN 16

typedef struct {
    int q[MAXN], qh, qt;    /* the queue itself, oldest first: q[qh..qt-1] */
    int d[MAXN], dh, dt;    /* candidates for the maximum, decreasing: d[dh..dt-1] */
} MaxQueue;

void mq_push(MaxQueue *m, int x)
{
    m->q[m->qt++] = x;
    while (m->dh < m->dt && m->d[m->dt - 1] < x)  /* strict: equal values stay */
        m->dt--;
    m->d[m->dt++] = x;
}

int mq_pop(MaxQueue *m)
{
    int x = m->q[m->qh++];
    if (m->d[m->dh] == x)          /* the oldest value was the front candidate */
        m->dh++;
    return x;
}

int mq_max(const MaxQueue *m) { return m->d[m->dh]; }

int main(void)
{
    MaxQueue m;
    int in[5] = {2, 5, 1, 5, 3};
    int i, x;
    m.qh = m.qt = m.dh = m.dt = 0;
    for (i = 0; i < 5; i++)
        mq_push(&m, in[i]);
    printf("push 2 5 1 5 3: max %d\n", mq_max(&m));
    for (i = 0; i < 4; i++) {
        x = mq_pop(&m);
        printf("pop %d: max %d\n", x, mq_max(&m));
    }
    return 0;
}
