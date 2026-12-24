#include <stdio.h>

#define MAXR 30

/* fills t[i][0..i] for i < rows (rows <= MAXR): each row starts and
   ends with 1, every other entry is the sum of the two above it */
void pascal_rows(int rows, int t[][MAXR])
{
    int i, j;
    for (i = 0; i < rows; i++) {
        t[i][0] = 1;
        for (j = 1; j < i; j++)
            t[i][j] = t[i - 1][j - 1] + t[i - 1][j];
        t[i][i] = 1;
    }
}

int main(void)
{
    static int t[MAXR][MAXR];
    int i, j;
    pascal_rows(6, t);
    for (i = 0; i < 6; i++) {
        for (j = 0; j <= i; j++)
            printf(j ? " %d" : "%d", t[i][j]);
        printf("\n");
    }
    return 0;
}
