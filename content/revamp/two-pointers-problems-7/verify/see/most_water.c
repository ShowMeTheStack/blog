#include <stdio.h>

/* h[i] is the height of a line at x = i. Returns the most
   water two lines (and the floor) can hold. */
int most_water(const int h[], int n)
{
    int i = 0, j = n - 1, best = 0;
    while (i < j) {
        int low = h[i] < h[j] ? h[i] : h[j];
        int area = (j - i) * low;
        if (area > best)
            best = area;
        if (h[i] < h[j])
            i++;
        else
            j--;
    }
    return best;
}

int main(void)
{
    int h[] = {3, 9, 2, 7, 4, 8, 5, 1, 6};
    printf("most water = %d\n", most_water(h, 9));
    return 0;
}
