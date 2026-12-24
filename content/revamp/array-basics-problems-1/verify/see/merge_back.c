#include <stdio.h>

/* a holds m sorted values followed by room for n more,
   b holds n sorted values; merge b into a, filling from the back */
void merge_back(int a[], int m,
                const int b[], int n)
{
    int i = m - 1, j = n - 1, k = m + n - 1;
    while (j >= 0) {
        if (i >= 0 && a[i] > b[j])
            a[k--] = a[i--];
        else
            a[k--] = b[j--];
    }
}

int main(void)
{
    int a[6] = {2, 5, 9, 0, 0, 0};
    int b[3] = {1, 6, 7};
    int i;
    merge_back(a, 3, b, 3);
    for (i = 0; i < 6; i++)
        printf("%d ", a[i]);
    printf("\n");
    return 0;
}
