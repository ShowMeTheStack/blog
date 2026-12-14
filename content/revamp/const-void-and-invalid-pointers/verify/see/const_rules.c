#include <stdio.h>

int main(void)
{
    int x = 5, y = 1;
    int *const cp = &x;
    int *w;
    /* p points at x, which is not const */
    const int *p = &x;
    x = 6;
    printf("after x = 6:   *p = %d\n", *p);

    /* p itself can move */
    p = &y;
    printf("after p = &y:  *p = %d\n", *p);

    /* cp stays on x; write x through it */
    *cp = 7;
    printf("after *cp = 7:  x = %d\n", x);

    /* cast away const: y is not const */
    w = (int *)p;
    *w = 8;
    printf("after *w = 8:   y = %d\n", y);
    return 0;
}
