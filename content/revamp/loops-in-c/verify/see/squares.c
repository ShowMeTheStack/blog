#include <stdio.h>

int main(void) {
    int sum = 0;
    int n;
    for (n = 1; n <= 5; n++) {
        sum += n * n;
        printf("n = %d, n * n = %2d, sum = %2d\n", n, n * n, sum);
    }
    printf("1 + 4 + 9 + 16 + 25 = %d\n", sum);
    return 0;
}
