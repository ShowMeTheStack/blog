#include <stdio.h>

void show(int a, int b) {
    int q = a / b;
    int r = a % b;
    printf("%3d %3d | %3d %3d | %d\n",
           a, b, q, r, q * b + r == a);
}

int main(void) {
    printf("  a   b |   q   r | q*b+r == a\n");
    show(7, 3);
    show(-7, 3);
    show(7, -3);
    show(-7, -3);
    show(-6, 3);
    show(2, 5);
    return 0;
}
