#include <stdio.h>

int main(void) {
    int a, b;
    for (a = 1; a <= 9; a++)
        for (b = a; b <= 9; b++)
            if (a + b == 10 && a * b == 21)
                goto found;
    printf("no pair\n");
    return 0;
found:
    printf("a = %d, b = %d\n", a, b);
    return 0;
}
