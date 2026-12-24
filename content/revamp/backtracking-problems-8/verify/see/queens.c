#include <stdio.h>

#define MAXQ 12

/* Puts a queen in every free column of row, one after the
   other. col[r] is the column of the queen in row r. colu[c]
   says column c is taken, dia[d] (d = r + c) and ant[a]
   (a = r - c + n - 1) say that the two diagonals through
   the square (r, c) are taken. */
static void put(int n, int row, int col[],
                int colu[], int dia[], int ant[],
                int out[][MAXQ], int *cnt)
{
    int c, d, a, j;
    if (row == n) {
        for (j = 0; j < n; j++)
            out[*cnt][j] = col[j];
        (*cnt)++;
        return;
    }
    for (c = 0; c < n; c++) {
        d = row + c;
        a = row - c + n - 1;
        if (colu[c] || dia[d] || ant[a])
            continue;
        colu[c] = dia[d] = ant[a] = 1;
        col[row] = c;
        put(n, row + 1, col, colu, dia, ant,
            out, cnt);
        colu[c] = dia[d] = ant[a] = 0;
    }
}

/* Stores every way to put n queens on an n by n board so
   that no two attack each other: out[k][r] is the column of
   the queen in row r. Solutions come in dictionary order.
   Returns how many solutions there are. */
int queens(int n, int out[][MAXQ])
{
    int col[MAXQ], colu[MAXQ] = {0};
    int dia[2 * MAXQ] = {0};
    int ant[2 * MAXQ] = {0}, cnt = 0;
    put(n, 0, col, colu, dia, ant, out, &cnt);
    return cnt;
}

int main(void)
{
    int out[4][MAXQ];
    int cnt = queens(4, out), k, r, c;
    for (k = 0; k < cnt; k++) {
        printf("solution %d, columns:", k + 1);
        for (r = 0; r < 4; r++)
            printf(" %d", out[k][r]);
        printf("\n");
        for (r = 0; r < 4; r++) {
            for (c = 0; c < 4; c++)
                printf("%c", out[k][r] == c ? 'Q' : '.');
            printf("\n");
        }
    }
    printf("%d solutions\n", cnt);
    return 0;
}
