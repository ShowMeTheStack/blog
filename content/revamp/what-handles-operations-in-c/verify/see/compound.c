#include <stdio.h>

int main(void) {
    int x = 7;
    int i = 7;
    unsigned char u = 250;
    int a, b, c;

    x *= 2 + 3;            /* x = x * (2 + 3)       */
    printf("x = %d\n", x);

    i *= 1.5;              /* 10.5 computed, 10 stored */
    printf("i = %d\n", i);

    u += 10;               /* 260 does not fit: 4    */
    printf("u = %d\n", u);

    a = b = 4;             /* b = 4, then a = 4     */
    c = (a = 9) + 1;       /* the value of a = 9 is 9 */
    printf("a = %d, b = %d, c = %d\n", a, b, c);
    return 0;
}
