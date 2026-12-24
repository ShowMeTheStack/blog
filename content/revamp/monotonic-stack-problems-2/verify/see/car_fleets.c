#include <stdio.h>
#include <stdlib.h>

#define MAXN 100

struct car {
    int pos;    /* start position, all different */
    int speed;
};

/* nearest to the finish line first */
static int by_pos_desc(const void *x, const void *y)
{
    const struct car *u = x, *v = y;
    return (u->pos < v->pos) - (u->pos > v->pos);
}

/* n cars drive towards the finish line at target; car k
   starts at c[k].pos < target with speed c[k].speed. A
   car that catches up with a slower car cannot pass, so
   both go on together as one group at the slower speed.
   Returns how many groups reach the finish line.
   (positions, target and speeds at most 10000, so that
   distance * speed fits in an int) */
int car_fleets(struct car c[], int n, int target)
{
    int dist[MAXN], spd[MAXN];  /* the stack */
    int top = 0, k, d, v;
    qsort(c, (size_t)n, sizeof c[0], by_pos_desc);
    for (k = 0; k < n; k++) {
        d = target - c[k].pos;
        v = c[k].speed;
        /* time d / v <= time of the group ahead? */
        if (top > 0 &&
            d * spd[top - 1] <= dist[top - 1] * v)
            continue;  /* joins that group */
        dist[top] = d;  /* a new group starts */
        spd[top] = v;
        top++;
    }
    return top;
}

int main(void)
{
    struct car c[] = {{10, 2}, {8, 4}, {0, 1},
                      {5, 1}, {3, 3}};
    printf("groups at the finish: %d\n",
           car_fleets(c, 5, 12));
    return 0;
}
