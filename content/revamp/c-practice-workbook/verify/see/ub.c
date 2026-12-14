#include <stdio.h>
#include <limits.h>

#define SQUARE(x) x * x

int main(void) {
    int y = 5;
    int shift = 32;
    int big = INT_MAX;
    struct { signed int x : 3; } bf;

    printf("A %d %d\n", SQUARE(y + 1), 6 / SQUARE(2));

    printf("C %d\n", 1 << shift);

    printf("D %d\n", big + 1);

    bf.x = 7;
    printf("E %d\n", bf.x);
    return 0;
}
