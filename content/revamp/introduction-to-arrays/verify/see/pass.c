#include <stdio.h>

int sum(const int a[], int n)
{
    int s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += a[i];
    return s;
}

void scale(int a[], int n, int k)
{
    int i;
    for (i = 0; i < n; i++)
        a[i] *= k;
}

void count_inside(int a[])
{
    printf("inside:  %lu\n", (unsigned long)(sizeof a / sizeof a[0]));
}

int main(void)
{
    int v[5] = {1, 2, 3, 4, 5};
    printf("in main: %lu\n", (unsigned long)(sizeof v / sizeof v[0]));
    count_inside(v);
    scale(v, 5, 10);
    printf("v[0] = %d, sum = %d\n", v[0], sum(v, 5));
    return 0;
}
