#include <stdio.h>
#include <string.h>

#define MAXP 8

/* the letters printed on the keys 2 to 9 of a phone */
static const char *KEYS[10] = {
    "", "", "abc", "def", "ghi", "jkl",
    "mno", "pqrs", "tuv", "wxyz"
};

/* Writes one letter of the key for digits[pos] into
   cur[pos], then fills the places after it. */
static void spell(const char *digits, int pos,
                  char cur[], char out[][MAXP],
                  int *cnt)
{
    const char *k;
    int i;
    if (digits[pos] == '\0') {
        cur[pos] = '\0';
        strcpy(out[*cnt], cur);
        (*cnt)++;
        return;
    }
    k = KEYS[digits[pos] - '0'];
    for (i = 0; k[i] != '\0'; i++) {
        cur[pos] = k[i];
        spell(digits, pos + 1, cur, out, cnt);
    }
}

/* Stores every string that the phone digits (each 2 to
   9, at most 4 of them) can spell, one letter per digit,
   in dictionary order. No digits give no strings.
   Returns how many strings there are. */
int phone_letters(const char *digits,
                  char out[][MAXP])
{
    char cur[MAXP];
    int cnt = 0;
    if (digits[0] == '\0')
        return 0;
    spell(digits, 0, cur, out, &cnt);
    return cnt;
}

int main(void)
{
    char out[256][MAXP];
    int cnt = phone_letters("27", out), r;
    for (r = 0; r < cnt; r++)
        printf(r % 4 == 3 ? "%s\n" : "%s ", out[r]);
    if (cnt % 4 != 0)
        printf("\n");
    printf("%d strings\n", cnt);
    return 0;
}
