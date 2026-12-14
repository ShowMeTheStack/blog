#include <limits.h>
#include <stdio.h>

#define SIZE_MAX_32 ((size_t)-1)

int naive_fits(int a) {              /* wrong: relies on overflow */
    return a + 100 > a;
}

int safe_fits(int a) {
    return a <= INT_MAX - 100;
}

int main(void) {
    size_t n, bytes;
    printf("naive_fits(INT_MAX) = %d\n", naive_fits(INT_MAX));
    printf("safe_fits(INT_MAX)  = %d\n", safe_fits(INT_MAX));

    n = SIZE_MAX_32 / 4 + 2;         /* elements of 4 bytes each */
    bytes = n * 4;                   /* wraps around */
    printf("n = %lu\n", (unsigned long)n);
    printf("n * 4 = %lu\n", (unsigned long)bytes);
    printf("n > SIZE_MAX / 4 is %d\n", n > SIZE_MAX_32 / 4);
    return 0;
}
