#include <stdio.h>

void for_each(const int *a, size_t n,
              void (*fn)(int, void *), void *ctx) {
    size_t i;
    for (i = 0; i < n; i++)
        fn(a[i], ctx);
}

void print_one(int x, void *ctx) { (void)ctx; printf("%d ", x); }

struct above { int limit; int count; };

void count_above(int x, void *ctx) {
    struct above *s = ctx;
    if (x > s->limit)
        s->count++;
}

int main(void) {
    int a[5];
    struct above s;
    a[0] = 4; a[1] = 9; a[2] = 1; a[3] = 7; a[4] = 3;
    s.limit = 3;
    s.count = 0;
    for_each(a, 5, print_one, NULL);
    for_each(a, 5, count_above, &s);
    printf("\n%d values above %d\n", s.count, s.limit);
    return 0;
}
