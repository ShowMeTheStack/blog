#include <stdio.h>

void try_reset(int n) {
    n = 0;
    printf("inside:  n = %d\n", n);
}

void try_swap(int a, int b) {
    int temp = a;
    a = b;
    b = temp;
    printf("inside:  a = %d, b = %d\n", a, b);
}

int main(void) {
    int x = 5, y = 9;
    try_reset(x);
    printf("after:   x = %d\n", x);
    try_swap(x, y);
    printf("after:   x = %d, y = %d\n", x, y);
    return 0;
}
