#include <stdio.h>
#include <string.h>

int main(void)
{
    int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
    int flat[6];
    int i, j, k;

    for (i = 0; i < 2; i++) {
        for (j = 0; j < 3; j++)
            printf("%d ", m[i][j]);
        printf("\n");
    }
    printf("sizeof m = %lu, sizeof m[0] = %lu\n",
           (unsigned long)sizeof m, (unsigned long)sizeof m[0]);
    printf("rows = %lu, columns = %lu\n",
           (unsigned long)(sizeof m / sizeof m[0]),
           (unsigned long)(sizeof m[0] / sizeof m[0][0]));

    memcpy(flat, m, sizeof m);
    printf("in memory:");
    for (k = 0; k < 6; k++)
        printf(" %d", flat[k]);
    printf("\n");
    return 0;
}
