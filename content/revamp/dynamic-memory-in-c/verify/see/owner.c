#include <stdio.h>
#include <stdlib.h>

/* On success stores a new array in *out and
   returns 0. The caller must free the array. */
int make_range(int n, int **out) {
    int *p;
    int i;

    p = malloc(n * sizeof *p);
    if (p == NULL)
        return -1;
    for (i = 0; i < n; i++)
        p[i] = i * 10;
    *out = p;
    return 0;
}

int main(void) {
    int *r = NULL;
    if (make_range(5, &r) != 0)
        return 1;
    printf("%d %d %d\n", r[0], r[1], r[4]);
    free(r);
    return 0;
}
