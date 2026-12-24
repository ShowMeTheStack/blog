#include <stdio.h>

/* a holds n >= 1 values, repeats allowed. The third largest
   distinct value; the largest if there are fewer than 3. */
int third_max(const int a[], int n)
{
    int top[3] = {0, 0, 0}, have = 0, i, j, t;
    for (i = 0; i < n; i++) {
        j = 0;
        while (j < have && top[j] > a[i])
            j++;
        if (j == 3)
            continue;
        if (j < have && top[j] == a[i])
            continue;
        if (have < 3)
            have++;
        for (t = have - 1; t > j; t--)
            top[t] = top[t - 1];
        top[j] = a[i];
    }
    return have == 3 ? top[2] : top[0];
}

int main(void)
{
    int a[6] = {5, 9, 5, 2, 9, 7};
    int b[3] = {4, 4, 6};
    printf("5 9 5 2 9 7: %d\n", third_max(a, 6));
    printf("4 4 6: %d\n", third_max(b, 3));
    return 0;
}
