#include <stdio.h>

int main(void) {
    int scores[5] = {72, 85, 90, 64, 89};
    int n = sizeof scores / sizeof scores[0];
    int sum = 0, best = scores[0];
    int i, k;

    for (i = 0; i < n; i++) {
        sum += scores[i];
        if (scores[i] > best)
            best = scores[i];
    }
    printf("n = %d, sum = %d, best = %d\n", n, sum, best);
    printf("average = %.1f\n", (double)sum / n);

    k = n;
    while (k > 0) {          /* walk backwards */
        k--;
        printf("%d ", scores[k]);
    }
    printf("\n");
    do {                     /* the body runs once */
        printf("do-while body, k = %d\n", k);
    } while (k > 0);
    return 0;
}
