#include <stdio.h>

int main(void)
{
    int squares[4];
    int i;

    for (i = 0; i <= 4; i++)
        squares[i] = i * i;
    printf("last square = %d\n", squares[3]);
    return 0;
}
