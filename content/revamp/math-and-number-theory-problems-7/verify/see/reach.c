#include <stdio.h>

/* Can the pair (sx, sy) grow into (tx, ty) using
   the moves (x, y) -> (x + y, y) and
   (x, y) -> (x, x + y)?  All numbers are >= 1.
   Walk back from the target: the bigger number
   was made by adding the smaller one again and
   again, so one % undoes all those additions. */
int reachable(int sx, int sy, int tx, int ty)
{
    while (tx > sx && ty > sy && tx != ty) {
        if (tx > ty)
            tx = tx % ty;
        else
            ty = ty % tx;
    }
    if (tx == sx)
        return ty >= sy && (ty - sy) % tx == 0;
    if (ty == sy)
        return tx >= sx && (tx - sx) % ty == 0;
    return 0;
}

int main(void)
{
    printf("(2, 3) -> (76, 27): %d\n",
           reachable(2, 3, 76, 27));
    printf("(2, 3) -> (76, 28): %d\n",
           reachable(2, 3, 76, 28));
    printf("(1, 1) -> (1000000000, 1): %d\n",
           reachable(1, 1, 1000000000, 1));
    return 0;
}
