#include <stdio.h>

int main(void) {
    int i, a = 2, b = 3;
    double d, src = 7.9;

    d = i = src;
    printf("d = i = 7.9  : i = %d, d = %g\n", i, d);

    i = d = src;
    printf("i = d = 7.9  : i = %d, d = %g\n", i, d);

    a += b *= 4;
    printf("a += b *= 4  : a = %d, b = %d\n", a, b);
    return 0;
}
