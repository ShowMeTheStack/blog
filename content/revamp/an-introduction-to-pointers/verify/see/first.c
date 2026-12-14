#include <stdio.h>

int main(void) {
    int x = 42;
    int *p = &x;

    printf("x  = %d\n", x);
    printf("&x = %p\n", (void *)&x);
    printf("p  = %p\n", (void *)p);
    printf("&p = %p\n", (void *)&p);
    printf("*p = %d\n", *p);
    printf("sizeof x = %lu\n", (unsigned long)sizeof x);
    printf("sizeof p = %lu\n", (unsigned long)sizeof p);

    *p = 43;
    printf("after *p = 43: x = %d\n", x);
    return 0;
}
