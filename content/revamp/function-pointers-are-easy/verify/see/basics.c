#include <stdio.h>

int add(int a, int b) { return a + b; }
int subtract(int a, int b) { return a - b; }

int main(void) {
    int (*op)(int, int) = add;

    printf("op(7, 5)    = %d\n", op(7, 5));
    printf("(*op)(7, 5) = %d\n", (*op)(7, 5));

    op = &subtract;
    printf("op(7, 5)    = %d\n", op(7, 5));
    printf("op == subtract: %d\n", op == subtract);
    printf("op == add:      %d\n", op == add);
    printf("sizeof op = %lu\n", (unsigned long)sizeof op);
    return 0;
}
