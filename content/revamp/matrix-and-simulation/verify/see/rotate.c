#include <stdio.h>

/* n x n matrix, flat and row-major: a[i * n + j] is row i, column j */
void swap(int *x, int *y) { int t = *x; *x = *y; *y = t; }

void transpose(int *a, int n)              /* mirror in the main diagonal */
{
    int i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)        /* above the diagonal only */
            swap(&a[i * n + j], &a[j * n + i]);
}

void reverse_rows(int *a, int n)           /* mirror left to right */
{
    int i, l, r;
    for (i = 0; i < n; i++)
        for (l = 0, r = n - 1; l < r; l++, r--)
            swap(&a[i * n + l], &a[i * n + r]);
}

void rotate_cw(int *a, int n)              /* 90 degrees clockwise */
{
    transpose(a, n);
    reverse_rows(a, n);
}

void reverse_cols(int *a, int n)           /* mirror top to bottom */
{
    int j, t, b;
    for (j = 0; j < n; j++)
        for (t = 0, b = n - 1; t < b; t++, b--)
            swap(&a[t * n + j], &a[b * n + j]);
}

void rotate_ccw(int *a, int n)             /* 90 degrees anticlockwise */
{
    transpose(a, n);
    reverse_cols(a, n);
}

void show(const char *title, const int *a, int n)
{
    int i, j;
    printf("%s\n", title);
    for (i = 0; i < n; i++) {
        for (j = 0; j < n; j++)
            printf("%3d", a[i * n + j]);
        printf("\n");
    }
}

int main(void)
{
    int a[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    int b[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    transpose(a, 3);
    show("after transpose:", a, 3);
    reverse_rows(a, 3);
    show("then each row reversed (clockwise):", a, 3);
    rotate_ccw(b, 3);
    show("the start turned anticlockwise:", b, 3);
    return 0;
}
