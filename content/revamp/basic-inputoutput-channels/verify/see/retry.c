#include <stdio.h>

int main(void) {
    int n = 0;
    int r1, r2, r3;
    int ch;

    r1 = scanf("%d", &n);
    r2 = scanf("%d", &n);
    printf("r1 = %d, r2 = %d, n = %d\n", r1, r2, n);

    while ((ch = getchar()) != '\n' && ch != EOF)
        ;   /* throw away the rest of the line */

    r3 = scanf("%d", &n);
    printf("r3 = %d, n = %d\n", r3, n);
    return 0;
}
