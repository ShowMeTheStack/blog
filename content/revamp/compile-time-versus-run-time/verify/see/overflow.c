#include <limits.h>
#include <stdio.h>

int bigger(int x) {
    int y = x + 1;      /* overflows when x is INT_MAX */
    return y > x;
}

int main(int argc, char *argv[]) {
    int x;
    (void)argv;
    x = INT_MAX - 1 + argc;   /* INT_MAX with no arguments */
    printf("%d\n", bigger(x));
    return 0;
}
