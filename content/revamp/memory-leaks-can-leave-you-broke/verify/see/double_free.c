#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *a = malloc(4 * sizeof *a);
    int *b;
    if (a == NULL) return 1;
    b = a;                    /* a second pointer to the same block */
    a[0] = 7;
    printf("b[0] = %d\n", b[0]);
    free(a);
    a = NULL;                 /* resets a; b still holds the old address */
    free(b);                  /* the same block again: double free */
    puts("after the second free");
    return 0;
}
