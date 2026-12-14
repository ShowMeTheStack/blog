#include <stdio.h>

int main(void) {
    const char *p = "hello";
    char a[] = "hello";
    char b[16] = "hello";

    printf("sizeof p = %lu\n", (unsigned long)sizeof p);
    printf("sizeof a = %lu\n", (unsigned long)sizeof a);
    printf("sizeof b = %lu\n", (unsigned long)sizeof b);

    a[0] = 'j';      /* a is the program's own copy */
    p = "world";     /* p now points at another literal */
    printf("%s %s %s\n", p, a, b);
    printf("b[5] = %d, b[15] = %d\n", b[5], b[15]);
    return 0;
}
