#include <stdio.h>

/* seats[i] is 1 when taken and 0 when free; at least one of each.
   A new person picks the free seat whose nearest person is farthest.
   Returns that distance and puts the seat into *pos. */
int far_seat(const int seats[], int n, int *pos)
{
    int i, prev = -1, best = 0, d;
    *pos = -1;
    for (i = 0; i < n; i++) {
        if (seats[i] != 1)
            continue;
        if (prev < 0)
            d = i;                     /* free run at the left end: sit at 0 */
        else
            d = (i - prev) / 2;        /* gap between two people: sit in the middle */
        if (d > best) {
            best = d;
            *pos = prev < 0 ? 0 : prev + d;
        }
        prev = i;
    }
    d = n - 1 - prev;                  /* free run at the right end: sit at n - 1 */
    if (d > best) {
        best = d;
        *pos = n - 1;
    }
    return best;
}

int main(void)
{
    int s[10] = {0, 0, 1, 0, 0, 0, 0, 0, 1, 0};
    int pos, d;
    d = far_seat(s, 10, &pos);
    printf("farthest seat: %d, distance %d\n", pos, d);
    return 0;
}
