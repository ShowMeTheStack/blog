/* Packs words into lines of exactly width w: as many
   words per line as fit with 1 space between them, then
   the w - letters spaces are spread over the gaps, the
   left gaps getting one more when they do not divide
   evenly. The last line, and a line with a single word,
   is left aligned: single spaces, blanks at the end.
   Returns the number of lines written. */
#include <stdio.h>
#include <string.h>

#define MAXW 80

static char *put(char *p, const char *s)
{
    while (*s != '\0')
        *p++ = *s++;
    return p;
}

static char *pad(char *p, int count)
{
    while (count-- > 0)
        *p++ = ' ';
    return p;
}

int justify(const char *words[], int n, int w,
            char lines[][MAXW + 1])
{
    int i = 0, j, k, len, letters, gaps, each, extra;
    int count = 0;
    char *p;

    while (i < n) {
        letters = (int)strlen(words[i]);
        j = i + 1;
        while (j < n) {
            len = (int)strlen(words[j]);
            if (letters + (j - i) + len > w)
                break;
            letters += len;
            j++;
        }
        gaps = j - i - 1;
        p = lines[count];
        if (j == n || gaps == 0) {
            for (k = i; k < j; k++) {
                p = put(p, words[k]);
                if (k < j - 1)
                    p = pad(p, 1);
            }
            p = pad(p, w - (int)(p - lines[count]));
        } else {
            each = (w - letters) / gaps;
            extra = (w - letters) % gaps;
            for (k = i; k < j; k++) {
                p = put(p, words[k]);
                if (k < j - 1)
                    p = pad(p, each + (k - i < extra));
            }
        }
        *p = '\0';
        count++;
        i = j;
    }
    return count;
}

int main(void)
{
    static const char *words[] = { "Data", "structures", "in", "C",
                                   "are", "fun", "to", "learn" };
    static char lines[16][MAXW + 1];
    int count, k;

    count = justify(words, 8, 14, lines);
    for (k = 0; k < count; k++)
        printf("|%s|\n", lines[k]);
    printf("%d lines of width 14\n", count);
    return 0;
}
