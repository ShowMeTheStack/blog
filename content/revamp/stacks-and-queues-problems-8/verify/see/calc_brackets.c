#include <stdio.h>

#define MAXN 100

/* s is a valid formula of at most MAXN characters: non-negative whole
   numbers, + and -, round brackets and spaces. A minus right at the
   start or right after ( is a sign. Returns the value.
   res is the value so far of the bracket we are inside, sign is the
   sign of the next number. At ( both are saved on a stack and start
   fresh; at ) the bracket's value is multiplied by the saved sign
   (osign, the sign outside the bracket) and added to the saved res. */
int calc_brackets(const char *s)
{
    int st[MAXN];
    int top = 0, i;
    int res = 0, sign = 1, num = 0;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            num = num * 10 + (c - '0');
        } else if (c == '+' || c == '-') {
            res += sign * num;
            num = 0;
            sign = (c == '+') ? 1 : -1;
        } else if (c == '(') {
            st[top++] = res;
            st[top++] = sign;
            res = 0;
            sign = 1;
        } else if (c == ')') {
            int osign;   /* sign outside */
            res += sign * num;
            num = 0;
            osign = st[--top];
            res = st[--top] + osign * res;
            sign = 1;
        }
    }
    return res + sign * num;
}

int main(void)
{
    const char *s = "12 - (4 + (6 - 10) - 3)";
    printf("\"%s\" = %d\n", s, calc_brackets(s));
    return 0;
}
