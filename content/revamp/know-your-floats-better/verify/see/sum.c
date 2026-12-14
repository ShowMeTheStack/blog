#include <stdio.h>

int main(void) {
    double sum = 0.0;
    int i;
    for (i = 0; i < 10; i++)
        sum += 0.1;

    if (sum == 1.0)
        printf("sum is exactly 1.0\n");
    else
        printf("sum is not 1.0\n");

    printf("%%f    : %f\n", sum);
    printf("%%.17g : %.17g\n", sum);
    printf("0.1 %%.20f: %.20f\n", 0.1);
    return 0;
}
