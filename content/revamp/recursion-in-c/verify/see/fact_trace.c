#include <stdio.h>

unsigned long fact(int n, int depth) {
    unsigned long r;
    printf("%*sfact(%d) called\n", 2 * depth, "", n);
    if (n == 0) {
        printf("%*sfact(0) returns 1\n", 2 * depth, "");
        return 1;
    }
    r = n * fact(n - 1, depth + 1);
    printf("%*sfact(%d) returns %lu\n", 2 * depth, "", n, r);
    return r;
}

int main(void) {
    unsigned long r = fact(3, 0);
    printf("result %lu\n", r);
    return 0;
}
