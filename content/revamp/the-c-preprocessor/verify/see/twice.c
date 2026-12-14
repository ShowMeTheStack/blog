#include <stdio.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))

static int calls = 0;

static int next_value(void) {
    calls++;
    return 10 * calls;
}

static int max_int(int a, int b) {
    return a > b ? a : b;
}

int main(void) {
    int m = MAX(next_value(), 5);
    printf("MAX:     m = %d, calls = %d\n", m, calls);
    calls = 0;
    m = max_int(next_value(), 5);
    printf("max_int: m = %d, calls = %d\n", m, calls);
    return 0;
}
