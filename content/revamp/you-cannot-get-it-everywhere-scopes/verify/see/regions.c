#include <stdio.h>
#include <stdlib.h>

int global_var = 5;
int global_uninit;
static int static_var = 10;

void example(int param) {
    static int static_local = 3;
    int local_var = 4;
    int *dynamic = malloc(sizeof *dynamic);
    if (dynamic == NULL)
        return;
    *dynamic = param + local_var + static_local;
    printf("*dynamic = %d\n", *dynamic);
    free(dynamic);
}

int main(void) {
    const char *str = "Hello, World!";
    printf("%s %d %d %d\n", str, global_var, global_uninit, static_var);
    example(2);
    return 0;
}
