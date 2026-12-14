#include <stdio.h>
#include <stdlib.h>

int g_init = 5;
int g_zero;
const int g_const = 7;

int main(void) {
    static int s_init = 3;
    static int s_zero;
    int local = 4;
    int *heap = malloc(sizeof *heap);
    if (heap == NULL)
        return 1;

    printf("main      %p\n", (void *)main);
    printf("g_const   %p\n", (void *)&g_const);
    printf("literal   %p\n", (void *)"hello");
    printf("g_init    %p\n", (void *)&g_init);
    printf("s_init    %p\n", (void *)&s_init);
    printf("g_zero    %p\n", (void *)&g_zero);
    printf("s_zero    %p\n", (void *)&s_zero);
    printf("heap      %p\n", (void *)heap);
    printf("local     %p\n", (void *)&local);
    free(heap);
    return 0;
}
