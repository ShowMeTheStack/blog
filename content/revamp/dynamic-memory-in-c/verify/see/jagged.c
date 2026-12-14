#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int rows = 5;
    int i, j;
    int **t = malloc(rows * sizeof *t);
    if (t == NULL)
        return 1;
    for (i = 0; i < rows; i++) {
        t[i] = malloc((i + 1) * sizeof *t[i]);
        if (t[i] == NULL) {
            while (i > 0)
                free(t[--i]);
            free(t);
            return 1;
        }
        t[i][0] = t[i][i] = 1;
        for (j = 1; j < i; j++)
            t[i][j] = t[i - 1][j - 1] + t[i - 1][j];
    }
    for (i = 0; i < rows; i++) {
        for (j = 0; j <= i; j++)
            printf("%d ", t[i][j]);
        printf("\n");
    }
    for (i = 0; i < rows; i++)
        free(t[i]);
    free(t);
    return 0;
}
