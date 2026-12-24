#include <stdio.h>
#include <string.h>

/* the 13 values a numeral is built from, largest
   first: 7 letters and 6 subtractive pairs */
static const int val[13] = {
    1000, 900, 500, 400, 100, 90, 50,
    40, 10, 9, 5, 4, 1
};
static const char *sym[13] = {
    "M", "CM", "D", "CD", "C", "XC", "L",
    "XL", "X", "IX", "V", "IV", "I"
};

/* n (1 to 3999) as a Roman numeral, into out */
void int_to_roman(int n, char *out)
{
    int i, p = 0;

    for (i = 0; i < 13; i++)
        while (n >= val[i]) {
            strcpy(out + p, sym[i]);
            p += (int)strlen(sym[i]);
            n -= val[i];
        }
    out[p] = '\0';
}

int main(void)
{
    const int nums[] = { 1949, 3999, 58, 4, 3888 };
    char out[16];
    int i;

    for (i = 0; i < 5; i++) {
        int_to_roman(nums[i], out);
        printf("%d = %s\n", nums[i], out);
    }
    return 0;
}
