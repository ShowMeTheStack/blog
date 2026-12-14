#include <stdio.h>

int main(void) {
    int x = 5;
    int y = x++;
    double d;
    printf("y = x++   : x = %d, y = %d\n", x, y);

    x = 5;
    y = ++x;
    printf("y = ++x   : x = %d, y = %d\n", x, y);

    x = 5;
    y = x-- * 2;
    printf("y = x-- * 2: x = %d, y = %d\n", x, y);

    x = 5;
    y = --x * 2;
    printf("y = --x * 2: x = %d, y = %d\n", x, y);

    d = 1.5;
    d++;
    printf("d = %g\n", d);
    return 0;
}
