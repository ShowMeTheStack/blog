#include <stdio.h>

int main(void)
{
    int arr[] = {10, 20, 35, 41, 50};
    size_t n = sizeof arr / sizeof arr[0];
    /* one past the end */
    int *end = arr + n;
    int sum = 0;
    int *p;
    int *prev;
    int *cur;

    for (p = arr; p < end; p++)
        sum += *p;
    printf("sum = %d, average = %.2f\n",
           sum, (double)sum / n);

    prev = arr;
    for (cur = arr + 1; cur < end; cur++) {
        printf("arr[%d] - arr[%d] = %d\n",
               (int)(cur - arr), (int)(prev - arr),
               *cur - *prev);
        prev++;
    }
    return 0;
}
