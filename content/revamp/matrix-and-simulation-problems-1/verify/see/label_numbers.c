#include <stdio.h>
#include <string.h>

/* Labels the numbers 1 to n: "FizzBuzz" for a
   multiple of 15, "Fizz" for a multiple of 3,
   "Buzz" for a multiple of 5, else the number
   itself. out[i - 1] gets the label of i. */
void label_numbers(int n, char out[][12])
{
    int i;
    for (i = 1; i <= n; i++) {
        if (i % 15 == 0)
            strcpy(out[i - 1], "FizzBuzz");
        else if (i % 3 == 0)
            strcpy(out[i - 1], "Fizz");
        else if (i % 5 == 0)
            strcpy(out[i - 1], "Buzz");
        else
            sprintf(out[i - 1], "%d", i);
    }
}

int main(void)
{
    char out[20][12];
    int i, n = 20;
    label_numbers(n, out);
    for (i = 0; i < n; i++)
        printf("%s%s", out[i], i < n - 1 ? " " : "\n");
    return 0;
}
