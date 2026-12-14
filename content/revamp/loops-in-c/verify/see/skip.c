#include <stdio.h>

int main(void) {
    int i, j, cur;
    for (i = 0; i < 10; i++) {
        if (i == 5)
            break;
        if (i % 2 == 0)
            continue;
        printf("%d ", i);
    }
    printf("\n");

    j = 0;
    while (j < 10) {
        cur = j++;   /* update first, so continue cannot skip it */
        if (cur == 5)
            break;
        if (cur % 2 == 0)
            continue;
        printf("%d ", cur);
    }
    printf("\n");
    return 0;
}
