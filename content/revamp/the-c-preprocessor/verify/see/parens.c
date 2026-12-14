#include <stdio.h>

#define SQUARE_BAD(x) x * x
#define SQUARE(x) ((x) * (x))
#define DOUBLE_BAD(x) (x) + (x)
#define DOUBLE(x) ((x) + (x))

int main(void) {
    printf("SQUARE_BAD(1 + 2)  = %d\n", SQUARE_BAD(1 + 2));
    printf("SQUARE(1 + 2)      = %d\n", SQUARE(1 + 2));
    printf("10 * DOUBLE_BAD(3) = %d\n", 10 * DOUBLE_BAD(3));
    printf("10 * DOUBLE(3)     = %d\n", 10 * DOUBLE(3));
    return 0;
}
