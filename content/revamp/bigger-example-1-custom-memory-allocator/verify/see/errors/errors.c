#include <stdio.h>
#include <string.h>
#include "alloc.h"

int main(void) {
    int *a;
    int *b;
    int local = 0;
    pool_init();
    a = my_malloc(sizeof *a);
    b = my_malloc(sizeof *b);

    my_free(a);
    my_free(a);          /* double free */
    my_free(&local);     /* not from the pool */
    my_free(b + 1);      /* inside a block */
    printf("heap %s\n", check_heap() ? "ok" : "corrupt");

    memset(b, 0, 40);    /* 40 bytes into a 16-byte payload */
    printf("heap %s\n", check_heap() ? "ok" : "corrupt");
    return 0;
}
