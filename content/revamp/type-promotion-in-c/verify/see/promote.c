#include <stdio.h>

int main(void) {
    unsigned char a = 200, b = 100;
    unsigned char sum8 = a + b;   /* int 300, stored as 44 */
    short s1 = 2000, s2 = 3000;
    char c = 'A';

    printf("a + b = %d\n", a + b);
    printf("sum8  = %d\n", sum8);
    printf("sizeof a = %lu, sizeof(a + b) = %lu\n",
           (unsigned long)sizeof a, (unsigned long)sizeof(a + b));
    printf("sizeof c = %lu, sizeof(+c) = %lu\n",
           (unsigned long)sizeof c, (unsigned long)sizeof(+c));
    printf("c + 1 = %d\n", c + 1);
    printf("s1 * s2 = %d\n", s1 * s2);
    return 0;
}
