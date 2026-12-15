#include <stdio.h>

#define N 4
#define CAP 7

const char name[N] = {'A', 'B', 'C', 'D'};
const int wt[N] = {1, 3, 4, 5};
const int val[N] = {1, 4, 5, 7};

/* K[i][c]: best value using the first i items with capacity c */
int K[N + 1][CAP + 1];

int knapsack(void) {
    int i, c, w;
    for (i = 1; i <= N; i++) {
        for (c = 0; c <= CAP; c++) {
            K[i][c] = K[i - 1][c];               /* skip item i-1 */
            w = wt[i - 1];
            if (w <= c && K[i - 1][c - w] + val[i - 1] > K[i][c])
                K[i][c] = K[i - 1][c - w] + val[i - 1];   /* take it */
        }
    }
    return K[N][CAP];
}

void print_items(void) {
    int i, c = CAP;
    for (i = N; i >= 1; i--) {
        if (K[i][c] != K[i - 1][c]) {   /* the value changed: taken */
            printf(" %c", name[i - 1]);
            c -= wt[i - 1];
        }
    }
    printf("\n");
}

int main(void) {
    printf("0/1, capacity 7: best %d, items", knapsack());
    print_items();
    return 0;
}
