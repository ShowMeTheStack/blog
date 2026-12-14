#include <stdio.h>

void swap_copies(int a, int b) { int t = a; a = b; b = t; }
void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }

int main(void) {
    int x = 10, y = 20;
    int *p = &x;                 /* p holds the address of x */

    printf("x = %d, *p = %d\n", x, *p);
    printf("p = %p\n", (void *)p);
    *p = 15;                     /* stores into x */
    printf("x is now %d\n", x);

    swap_copies(x, y);
    printf("after swap_copies: x = %d, y = %d\n", x, y);
    swap(&x, &y);
    printf("after swap:        x = %d, y = %d\n", x, y);
    return 0;
}
