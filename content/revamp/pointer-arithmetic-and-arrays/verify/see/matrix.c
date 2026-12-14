#include <stdio.h>

void print_matrix(int (*m)[4], int rows)
{
    int i, j;
    for (i = 0; i < rows; i++) {
        for (j = 0; j < 4; j++)
            printf("%4d", m[i][j]);
        printf("\n");
    }
}

int main(void)
{
    int m[3][4] = {{10, 20, 30, 40},
                   {50, 60, 70, 80},
                   {90, 100, 110, 120}};
    int (*rp)[4] = m;

    print_matrix(m, 3);
    printf("rp + 1 is %d bytes after rp\n",
           (int)((char *)(rp + 1) - (char *)rp));
    printf("*(*(rp + 2) + 3) = %d\n",
           *(*(rp + 2) + 3));
    return 0;
}
