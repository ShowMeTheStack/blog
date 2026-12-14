#include <stdio.h>

int main(void)
{
    double doubles[] = {1.1, 2.2, 3.3, 4.4, 5.5};
    double *ptr = doubles;
    int i;

    for (i = 0; i < 5; ++i) {
        printf("step %d: %.1f\n", i, *ptr);
        /* BUG: five steps of 2 run past the end */
        ptr += 2;
    }
    return 0;
}
