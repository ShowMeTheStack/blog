#include <stdio.h>
#include "alloc.h"

int main(void) {
    char *a;
    double *b;
    int *c;
    void *big;
    pool_init();
    dump_heap();
    a = my_malloc(10);
    b = my_malloc(5 * sizeof *b);
    c = my_malloc(100);
    dump_heap();
    my_free(a);
    my_free(c);
    dump_heap();
    my_free(b);
    dump_heap();
    big = my_malloc(1000);
    printf("my_malloc(1000) %s\n", big ? "succeeded" : "failed");
    printf("heap %s\n", check_heap() ? "ok" : "corrupt");
    return 0;
}
