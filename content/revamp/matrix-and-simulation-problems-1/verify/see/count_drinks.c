#include <stdio.h>

/* You start with `full` full bottles. You drink
   them, and every k empty bottles can be
   exchanged for 1 new full bottle (k >= 2).
   Returns how many bottles you drink in all. */
int count_drinks(int full, int k)
{
    int drunk = full, empty = full, fresh;
    while (empty >= k) {
        fresh = empty / k;
        drunk += fresh;
        empty = empty % k + fresh;
    }
    return drunk;
}

/* follow-up: every exchange loses k - 1 bottles
   of "emptiness", so the answer has a formula */
int count_drinks_formula(int full, int k)
{
    return full + (full - 1) / (k - 1);
}

int main(void)
{
    printf("%d\n", count_drinks(17, 3));
    printf("%d\n", count_drinks_formula(17, 3));
    return 0;
}
