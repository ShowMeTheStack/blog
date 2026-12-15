#include <stdio.h>

int a[3] = {1, 2, 3};
int n = 3;
int pick[3];
int len = 0;            /* the current path: the elements taken so far */
int calls = 0;          /* one call per node of the state-space tree */

void print_pick(void) {
    int j;
    printf("{");
    for (j = 0; j < len; j++)
        printf("%s%d", j ? ", " : "", pick[j]);
    printf("}\n");
}

void subsets(int i) {   /* decide a[i], a[i+1], ..., a[n-1] */
    calls++;
    if (i == n) {       /* every element decided: a leaf */
        print_pick();
        return;
    }
    pick[len++] = a[i]; /* choose: take a[i] */
    subsets(i + 1);     /* explore */
    len--;              /* unchoose */
    subsets(i + 1);     /* explore the branch without a[i] */
}

int main(void) {
    subsets(0);
    printf("%d calls\n", calls);
    return 0;
}
