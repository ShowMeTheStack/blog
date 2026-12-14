#include <stdio.h>

int main(void) {
    int scores[4] = {6, 8, 10, 12};
    int sum = 0;
    int i;
    for (i = 0; i <= 4; i++)
        sum += scores[i];
    printf("sum = %d\n", sum);
    return 0;
}
