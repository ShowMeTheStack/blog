/* jump.c: Jump Game (can the last index be reached?) and Jump Game II (fewest jumps). */
#include <stdio.h>

/* a[i] is the longest jump allowed from index i. Returns 1 if index n - 1 can be reached. */
int can_reach_end(const int a[], int n)
{
    int reach = 0;                      /* every index up to reach can be reached */
    int i;
    for (i = 0; i < n && i <= reach; i++)
        if (i + a[i] > reach)
            reach = i + a[i];
    return reach >= n - 1;
}

/* Fewest jumps from index 0 to index n - 1; the caller checks reachability first. */
int fewest_jumps(const int a[], int n)
{
    int jumps = 0;
    int end = 0;                        /* the last index reachable with `jumps` jumps */
    int farthest = 0;                   /* the last index reachable with one more jump */
    int i;
    for (i = 0; i < n - 1; i++) {
        if (i + a[i] > farthest)
            farthest = i + a[i];
        if (i == end) {                 /* leaving this range costs one more jump */
            jumps++;
            end = farthest;
        }
    }
    return jumps;
}

int main(void)
{
    int a[5] = {2, 3, 1, 1, 4};
    int b[5] = {3, 2, 1, 0, 4};
    printf("a: %s, %d jumps\n", can_reach_end(a, 5) ? "reachable" : "stuck", fewest_jumps(a, 5));
    printf("b: %s\n", can_reach_end(b, 5) ? "reachable" : "stuck");
    return 0;
}
