#include <stdio.h>

int main(void)
{
    int scores[5];
    int i;

    for (i = 0; i < 5; i++)
        scores[i] = 10 * (i + 1);

    printf("scores:");
    for (i = 0; i < 5; i++)
        printf(" %d", scores[i]);
    printf("\n");

    printf("sizeof scores    = %lu\n", (unsigned long)sizeof scores);
    printf("sizeof scores[0] = %lu\n", (unsigned long)sizeof scores[0]);
    printf("element count    = %lu\n",
           (unsigned long)(sizeof scores / sizeof scores[0]));
    return 0;
}
