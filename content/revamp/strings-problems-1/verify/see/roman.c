#include <stdio.h>

/* the value of one Roman letter; 0 for the end */
static int value(char ch)
{
    switch (ch) {
    case 'I': return 1;
    case 'V': return 5;
    case 'X': return 10;
    case 'L': return 50;
    case 'C': return 100;
    case 'D': return 500;
    case 'M': return 1000;
    default:  return 0;
    }
}

/* a letter smaller than its right neighbour is subtracted */
int roman_to_int(const char *s)
{
    int i, total = 0;

    for (i = 0; s[i] != '\0'; i++) {
        if (value(s[i]) < value(s[i + 1]))
            total -= value(s[i]);
        else
            total += value(s[i]);
    }
    return total;
}

int main(void)
{
    printf("CMXLVII = %d\n", roman_to_int("CMXLVII"));
    printf("MMXXIV = %d\n", roman_to_int("MMXXIV"));
    return 0;
}
