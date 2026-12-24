#include <stdio.h>
#define MAXR 8
#define MAXC 8

/* A box of m rows and n columns: '#' is a stone, '*' a fixed block,
   '.' empty. The box is turned a quarter turn clockwise and the
   stones fall. The result has n rows and m columns, in out. */
void tip_box(char box[][MAXC], int m, int n,
             char out[][MAXC])
{
    int i, j, r, w;
    for (i = 0; i < m; i++) {
        w = n - 1;                  /* writer */
        for (r = n - 1; r >= 0; r--) { /* reader */
            if (box[i][r] == '*')
                w = r - 1;          /* a block */
            else if (box[i][r] == '#') {
                box[i][r] = '.';
                box[i][w] = '#';    /* lands at w */
                w--;
            }
        }
    }
    /* the turn: row i becomes column m - 1 - i */
    for (i = 0; i < m; i++)
        for (j = 0; j < n; j++)
            out[j][m - 1 - i] = box[i][j];
}

int main(void)
{
    char box[MAXR][MAXC] = {"#.#*.", ".#..#", "#.*.#"};
    char out[MAXR][MAXC];
    int j, k;
    tip_box(box, 3, 5, out);
    for (j = 0; j < 5; j++) {
        for (k = 0; k < 3; k++)
            putchar(out[j][k]);
        putchar('\n');
    }
    return 0;
}
