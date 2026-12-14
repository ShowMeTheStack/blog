#include <stdio.h>

int main(void)
{
    int *p = NULL;
    if (p == NULL)
        puts("p is null; testing it is fine");
    fflush(stdout);
    printf("*p = %d\n", *p);
    return 0;
}
