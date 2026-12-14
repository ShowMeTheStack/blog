#include <limits.h>
#include <stdio.h>

int add_one(int x) { return x + 1; }
int plus_one_is_bigger(int x) { return x + 1 > x; }

int main(void) {
    unsigned int u = UINT_MAX, zero = 0;
    short s = SHRT_MAX;

    printf("UINT_MAX + 1 = %u\n", u + 1);
    printf("zero - 1     = %u\n", zero - 1);
    s += 1;   /* 32768 computed in int, then converted to short */
    printf("s            = %d\n", s);
    printf("add_one(INT_MAX)            = %d\n", add_one(INT_MAX));
    printf("plus_one_is_bigger(INT_MAX) = %d\n",
           plus_one_is_bigger(INT_MAX));
    return 0;
}
