#include <stdio.h>

int main(void)
{
    int a[5] = {1, 2, 3, 4, 5};
    int sum = 0;
    int i;

    for (i = 0; i <= 5; i++)   /* bug: should be i < 5 */
        sum += a[i];

    printf("sum = %d\n", sum);
    return 0;
}
