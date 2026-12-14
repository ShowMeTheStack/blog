#include <stdio.h>

int main(void) {
    int a = 5, b = 3, c = 2;
    int x, y, z;

    printf("a + b * c   = %d\n", a + b * c);
    printf("(a + b) * c = %d\n", (a + b) * c);
    printf("a / b * c   = %d\n", a / b * c);
    printf("a * c / b   = %d\n", a * c / b);
    printf("a - b - c   = %d\n", a - b - c);
    printf("a - (b - c) = %d\n", a - (b - c));

    x = y = z = 7;
    printf("x, y, z     = %d, %d, %d\n", x, y, z);
    return 0;
}
