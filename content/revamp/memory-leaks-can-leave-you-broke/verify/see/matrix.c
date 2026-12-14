#include <stdio.h>
#include <stdlib.h>

/* Test hook: how many allocations may still succeed; -1 means no limit. */
static int budget = -1;

static void *try_malloc(size_t size) {
    if (budget == 0) return NULL;
    if (budget > 0) budget--;
    return malloc(size);
}

int **matrix_new(size_t rows, size_t cols) {
    size_t i;
    int **m = try_malloc(rows * sizeof *m);
    if (m == NULL) return NULL;
    for (i = 0; i < rows; i++) {
        m[i] = try_malloc(cols * sizeof **m);
        if (m[i] == NULL) {            /* undo rows i-1 .. 0, then m */
            while (i > 0) free(m[--i]);
            free(m);
            return NULL;
        }
    }
    return m;
}

void matrix_free(int **m, size_t rows) {
    size_t i;
    if (m == NULL) return;
    for (i = 0; i < rows; i++) free(m[i]);
    free(m);
}

int main(void) {
    int b;
    for (b = 0; b <= 4; b++) {
        int **m;
        budget = b;
        m = matrix_new(3, 4);
        printf("budget %d: %s\n", b, m != NULL ? "built" : "failed");
        matrix_free(m, 3);
    }
    return 0;
}
