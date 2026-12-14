#include <stdio.h>

int average(int total, int count) {
    return total / count;
}

int main(void) {
    int n;
    int k;
    int total;
    for (n = 3; n >= 0; n--) {
        total = 0;
        for (k = 1; k <= n; k++)
            total += k;
        printf("average of 1..%d is %d\n", n, average(total, n));
    }
    return 0;
}
