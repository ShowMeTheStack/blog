#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *p = malloc(10 * sizeof *p);        /* block A: 40 bytes */
    int i;
    int **rows;
    if (p == NULL) return 1;
    p = malloc(20 * sizeof *p);             /* A is now unreachable */
    if (p == NULL) return 1;

    for (i = 1; i <= 3; i++) {
        char *msg = malloc(16);             /* a new block every pass */
        if (msg == NULL) return 1;
        sprintf(msg, "pass %d", i);
        puts(msg);
    }                                       /* msg ends, its block stays */

    rows = malloc(2 * sizeof *rows);        /* pointers */
    if (rows == NULL) return 1;
    rows[0] = malloc(4 * sizeof **rows);    /* 16 bytes */
    rows[1] = malloc(4 * sizeof **rows);    /* 16 bytes */
    rows = NULL;                            /* loses all three blocks */

    free(p);
    return 0;
}
