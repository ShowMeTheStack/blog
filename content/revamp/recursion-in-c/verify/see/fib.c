#include <stdio.h>

long fib(int n) {
    if (n <= 1)
        return n;
    return fib(n - 1) + fib(n - 2);
}

long calls(int n) {            /* calls made by fib(n) */
    if (n <= 1)
        return 1;
    return 1 + calls(n - 1) + calls(n - 2);
}

int main(void) {
    int n;
    for (n = 5; n <= 15; n += 5)
        printf("fib(%d) = %ld, calls = %ld\n", n, fib(n), calls(n));
    return 0;
}
