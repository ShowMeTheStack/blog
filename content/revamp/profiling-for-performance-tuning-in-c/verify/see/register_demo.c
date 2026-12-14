#include <stdio.h>

int main(void) {
    register int sum = 0;
    register int i;
    for (i = 1; i <= 10; i++)
        sum += i;
    printf("sum = %d\n", sum);
    printf("sizeof sum = %u\n", (unsigned)sizeof sum);
    /* int *p = &sum;   error: address of a register variable */
    return 0;
}
