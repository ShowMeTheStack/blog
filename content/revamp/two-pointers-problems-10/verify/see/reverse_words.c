#include <stdio.h>

/* reverses s[i..j] in place */
static void rev(char s[], int i, int j)
{
    while (i < j) {
        char t = s[i];
        s[i] = s[j];
        s[j] = t;
        i++;
        j--;
    }
}

/* Words separated by spaces, any number of
   them, also at the ends. Puts the words in
   reverse order with single spaces, in place,
   and returns the new length. */
int reverse_words(char s[])
{
    int r, w = 0, i, j;
    /* 1. squeeze the spaces: w writes, r reads */
    for (r = 0; s[r] != '\0'; r++)
        if (s[r] != ' ')
            s[w++] = s[r];
        else if (w > 0 && s[w - 1] != ' ')
            s[w++] = ' ';
    if (w > 0 && s[w - 1] == ' ')
        w--;
    s[w] = '\0';
    /* 2. reverse the whole string */
    rev(s, 0, w - 1);
    /* 3. reverse each word back */
    for (i = 0; i < w; i = j + 1) {
        j = i;
        while (j < w && s[j] != ' ')
            j++;
        rev(s, i, j - 1);
    }
    return w;
}

int main(void)
{
    char s[] = " big  cat  runs ";
    int n = reverse_words(s);
    printf("[%s] length %d\n", s, n);
    return 0;
}
