/* truck.c: load a truck that holds "size" boxes with the most units. box[i] = {how many boxes of
   this type, units in each box}. */
#include <stdio.h>
#include <stdlib.h>

static int by_units_desc(const void *p, const void *q)
{
    const int *a = (const int *)p, *b = (const int *)q;
    return (a[1] < b[1]) - (a[1] > b[1]);
}

/* Sorts box[]. Returns the most units the
   truck can carry. */
int max_units(int box[][2], int nb, int size)
{
    int total = 0, i, take;
    qsort(box, nb, sizeof box[0], by_units_desc);
    for (i = 0; i < nb && size > 0; i++) {
        take = box[i][0] < size ? box[i][0] : size;
        total += take * box[i][1];
        size -= take;
    }
    return total;
}

int main(void)
{
    int box[][2] = {{3, 5}, {1, 9}, {4, 2}, {2, 6}};
    printf("most units: %d\n", max_units(box, 4, 7));
    return 0;
}
