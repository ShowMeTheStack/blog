/* flowers.c: a flowerbed with 0 = empty and 1 = flower. No two flowers may be next to each other.
   Can n more flowers be planted? The bed is not changed. */
#include <stdio.h>

int can_place(const int bed[], int len, int n)
{
    int i, planted = 0, left_full = 0, right_full;
    for (i = 0; i < len && planted < n; i++) {
        right_full = i + 1 < len && bed[i + 1] == 1;
        if (!bed[i] && !left_full && !right_full) {
            planted++;  /* both neighbours empty */
            left_full = 1;
        } else {
            left_full = bed[i];
        }
    }
    return planted >= n;
}

int main(void)
{
    int bed[] = {0, 0, 1, 0, 0, 0, 0, 1, 0, 0};
    printf("3 more: %s\n", can_place(bed, 10, 3) ? "yes" : "no");
    printf("4 more: %s\n", can_place(bed, 10, 4) ? "yes" : "no");
    return 0;
}
