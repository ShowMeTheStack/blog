#include <stdio.h>

int main(void) {
    int x, count = 0, sum = 0;

    printf("Enter scores, 0 to finish:\n");
    while (scanf("%d", &x) == 1 && x != 0) {
        sum += x;
        count++;
    }
    if (count > 0)
        printf("%d scores, sum %d, average %.2f\n",
               count, sum, (double)sum / count);
    else
        printf("no scores\n");
    return 0;
}
