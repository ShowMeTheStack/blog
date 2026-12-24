#include <stdio.h>

#define MAXN 1000

/* a[i] is a rock on a line: its size is |a[i]|, a positive rock
   moves right, a negative one moves left, all at the same speed.
   When two rocks meet, the smaller one breaks; equal sizes break
   both. Two rocks moving the same way never meet. Writes the rocks
   that survive, in order, to out and returns how many. */
int rocks(const int a[], int n, int out[])
{
    int top = 0, i, alive;

    for (i = 0; i < n; i++) {
        alive = 1;
        while (alive && a[i] < 0 && top > 0
               && out[top - 1] > 0) {
            if (out[top - 1] < -a[i]) {
                top--;
            } else {
                if (out[top - 1] == -a[i])
                    top--;
                alive = 0;
            }
        }
        if (alive)
            out[top++] = a[i];
    }
    return top;
}

int main(void)
{
    int a[6] = {5, 10, -5, 8, -12, 3};
    int out[6], m, i;

    m = rocks(a, 6, out);
    for (i = 0; i < m; i++)
        printf("%d ", out[i]);
    printf("\n");
    return 0;
}
