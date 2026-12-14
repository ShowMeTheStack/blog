#include <stdio.h>

int main(void)
{
    int a[5] = {10, 20, 30, 40, 50};
    int *p = a;

    printf("sizeof a = %u, sizeof p = %u\n",
           (unsigned)sizeof a, (unsigned)sizeof p);
    printf("a == &a[0]: %d, a == &a: %d\n",
           (void *)a == (void *)&a[0],
           (void *)a == (void *)&a);
    printf("a + 1  is %d bytes after a\n",
           (int)((char *)(a + 1) - (char *)a));
    printf("&a + 1 is %d bytes after a\n",
           (int)((char *)(&a + 1) - (char *)a));
    printf("a[2] = %d, *(a + 2) = %d, ",
           a[2], *(a + 2));
    printf("2[a] = %d, p[2] = %d\n",
           2[a], p[2]);
    return 0;
}
