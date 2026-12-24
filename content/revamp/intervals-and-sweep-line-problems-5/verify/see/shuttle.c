#include <stdio.h>

#define LAST 1000   /* the stops are 0 to LAST */

/* Booking k: people[k] passengers get on at stop from[k] and get off at stop
   to[k] (0 <= from < to <= LAST), so they are gone before the next ones get
   on at that stop. Returns 1 if a shuttle with cap seats is never over full. */
int shuttle_fits(int cap, const int people[],
                 const int from[], const int to[],
                 int n)
{
    int d[LAST + 1] = {0}, k, t, load = 0;
    for (k = 0; k < n; k++) {
        d[from[k]] += people[k];
        d[to[k]] -= people[k];
    }
    for (t = 0; t <= LAST; t++) {
        load += d[t];
        if (load > cap)
            return 0;
    }
    return 1;
}

int main(void)
{
    int people[] = {2, 3, 2};
    int from[] = {1, 3, 5};
    int to[] = {5, 7, 9};
    printf("capacity 5: %d\n", shuttle_fits(5, people, from, to, 3));
    printf("capacity 4: %d\n", shuttle_fits(4, people, from, to, 3));
    return 0;
}
