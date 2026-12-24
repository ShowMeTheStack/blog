#include <stdio.h>
#include <string.h>

#define MAXD 100

/* s is a valid code: letters, and k[text] meaning the text repeated k times.
   k is 1 or more, may have several digits, and groups may nest.
   Writes the expanded text to out (big enough), returns its length. */
int decode(const char *s, char out[])
{
    int start[MAXD], rep[MAXD];
    int top = 0, len = 0, k = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= '0' && c <= '9') {
            k = k * 10 + (c - '0');
        } else if (c == '[') {
            start[top] = len;
            rep[top] = k;
            top++;
            k = 0;
        } else if (c == ']') {
            int from = start[--top];
            int seg = len - from;
            int r, j;
            for (r = 1; r < rep[top]; r++)
                for (j = 0; j < seg; j++)
                    out[len++] = out[from + j];
        } else {
            out[len++] = c;
        }
    }
    out[len] = '\0';
    return len;
}

int main(void)
{
    char out[200];
    decode("2[a2[bc]]d", out);
    printf("%s\n", out);
    return 0;
}
