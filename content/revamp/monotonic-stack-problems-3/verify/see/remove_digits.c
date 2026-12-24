#include <stdio.h>
#include <string.h>

/* s holds n decimal digits. Delete exactly k of them
   (0 <= k <= n) so that the digits left, in their order,
   form the smallest possible number. Writes that number
   into out without leading zeros ("0" if nothing is left).
   out is used as the stack: out[0..top-1] are the digits
   kept so far, never decreasing from the bottom to the top
   while deletions remain. */
void remove_digits(const char *s, int k, char out[])
{
    int top = 0, i, lead = 0;
    for (i = 0; s[i] != '\0'; i++) {
        /* a smaller digit comes: drop bigger ones */
        while (k > 0 && top > 0
               && out[top - 1] > s[i]) {
            top--;
            k--;
        }
        out[top++] = s[i];
    }
    top -= k;  /* deletions left: cut from the end */
    if (top <= 0) {
        strcpy(out, "0");
        return;
    }
    while (lead < top - 1 && out[lead] == '0')
        lead++;  /* skip leading zeros, keep 1 */
    memmove(out, out + lead, (size_t)(top - lead));
    out[top - lead] = '\0';
}

int main(void)
{
    char out[16];
    remove_digits("5374182", 3, out);
    printf("%s\n", out);
    return 0;
}
