#include <stdio.h>
#include <limits.h>

/* the integer at the start of s: spaces, one sign,
   digits; stops at anything else; 0 if no digits;
   clamped to the int range */
int parse_int(const char *s)
{
    int i = 0, sign = 1, total = 0, d;

    while (s[i] == ' ')
        i++;
    if (s[i] == '+' || s[i] == '-') {
        if (s[i] == '-')
            sign = -1;
        i++;
    }
    while (s[i] >= '0' && s[i] <= '9') {
        d = s[i] - '0';
        if (total > (INT_MAX - d) / 10)
            return sign == 1 ? INT_MAX : INT_MIN;
        total = total * 10 + d;
        i++;
    }
    return sign * total;
}

int main(void)
{
    const char *lines[] = { "   -2048 bytes",
                            "+42abc", "words 123",
                            "99999999999",
                            "-21474836480" };
    int i;

    for (i = 0; i < 5; i++)
        printf("\"%s\" -> %d\n", lines[i],
               parse_int(lines[i]));
    return 0;
}
