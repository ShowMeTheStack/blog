#include <stdio.h>

#define MAXN 8
int n;
int col[MAXN];               /* col[r]: the column of the queen in row r */
int col_used[MAXN];          /* a queen is in column c */
int sum_used[2 * MAXN - 1];  /* a queen is on the diagonal where r + c is fixed */
int dif_used[2 * MAXN - 1];  /* a queen is on the diagonal where r - c is fixed */
long solutions, calls;

void place(int r) {          /* put a queen in row r */
    int c;
    calls++;
    if (r == n) {            /* every row holds a queen */
        solutions++;
        if (n == 4)
            printf("[%d, %d, %d, %d]\n", col[0], col[1], col[2], col[3]);
        return;
    }
    for (c = 0; c < n; c++) {
        if (col_used[c] || sum_used[r + c] || dif_used[r - c + n - 1])
            continue;        /* attacked: prune this branch */
        col[r] = c;          /* choose */
        col_used[c] = sum_used[r + c] = dif_used[r - c + n - 1] = 1;
        place(r + 1);        /* explore */
        col_used[c] = sum_used[r + c] = dif_used[r - c + n - 1] = 0;
    }
}

int main(void) {
    for (n = 1; n <= MAXN; n++) {
        solutions = calls = 0;
        place(0);
        printf("n = %d: %ld solution%s, %ld calls\n", n, solutions, solutions == 1 ? "" : "s", calls);
    }
    return 0;
}
