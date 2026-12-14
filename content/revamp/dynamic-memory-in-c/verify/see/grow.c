#include <stdio.h>
#include <stdlib.h>

int main(void) {
    int *a, *tmp;
    int i;

    a = malloc(3 * sizeof *a);
    if (a == NULL)
        return 1;
    a[0] = 10; a[1] = 20; a[2] = 30;

    tmp = realloc(a, 6 * sizeof *a);
    if (tmp == NULL) {
        free(a); /* a is still valid here */
        return 1;
    }
    a = tmp;
    a[3] = 40; a[4] = 50; a[5] = 60;

    for (i = 0; i < 6; i++)
        printf("%d ", a[i]);
    printf("\n");
    free(a);
    return 0;
}
