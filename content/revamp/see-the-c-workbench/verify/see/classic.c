#include <stdio.h>

int main(void)
{
    /* C89: declarations first, block comments, no long long */
    double big = 1.0;
    int i;
    char line[32];

    printf("start\n");
    for (i = 1; i <= 40; i++)
        big = big * 2.0;
    sprintf(line, "2^40 = %.0f", big);
    printf("%s\n", line);
    return 0;
}
