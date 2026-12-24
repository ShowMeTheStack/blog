/* lemonade.c: a lemonade costs 5. Each customer pays with a 5, 10 or 20 bill, in order.
   Can everyone get the right change? The stall starts with no money. */
#include <stdio.h>

int can_serve(const int bill[], int n)
{
    int five = 0, ten = 0, i;
    for (i = 0; i < n; i++) {
        if (bill[i] == 5) {
            five++;
        } else if (bill[i] == 10) {
            if (five == 0)
                return 0;
            five--;
            ten++;
        } else {
            if (ten > 0 && five > 0) {  /* 10 + 5 */
                ten--;
                five--;
            } else if (five >= 3) {
                five -= 3;
            } else {
                return 0;
            }
        }
    }
    return 1;
}

int main(void)
{
    int a[] = {5, 5, 5, 5, 10, 20, 10, 5};
    int b[] = {5, 5, 10, 10, 20};
    printf("a: %s\n", can_serve(a, 8) ? "everyone served" : "someone is stuck");
    printf("b: %s\n", can_serve(b, 5) ? "everyone served" : "someone is stuck");
    return 0;
}
