#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Every string is written as its length,
   a '#', then its characters. The decoder
   reads the number, skips the '#', and
   JUMPS over that many characters: the
   content is never searched, so any
   character, even '#' or a digit, may
   appear inside a string. */

static int digits(int v)
{
    int d = 1;
    while (v >= 10) {
        v /= 10;
        d++;
    }
    return d;
}

/* one text for the n strings (malloc'd) */
char *pack_encode(char *const strs[], int n)
{
    int i, len, total = 1;
    char *text, *p;
    for (i = 0; i < n; i++) {
        len = (int)strlen(strs[i]);
        total += digits(len) + 1 + len;
    }
    text = (char *)malloc((size_t)total);
    if (text == NULL)
        exit(1);
    p = text;
    for (i = 0; i < n; i++) {
        len = (int)strlen(strs[i]);
        p += sprintf(p, "%d#", len);
        memcpy(p, strs[i], (size_t)len);
        p += len;
    }
    *p = '\0';
    return text;
}

/* the strings back; returns how many and
   fills *out with a malloc'd array */
int pack_decode(const char *text, char ***out)
{
    const char *p = text;
    char **strs = NULL;
    int n = 0, cap = 0, len;
    while (*p != '\0') {
        len = 0;
        while (*p != '#') {
            len = len * 10 + (*p - '0');
            p++;
        }
        p++;                 /* skip the # */
        if (n == cap) {
            cap = cap ? 2 * cap : 4;
            strs = (char **)realloc(strs,
                (size_t)cap * sizeof(char *));
            if (strs == NULL)
                exit(1);
        }
        strs[n] = (char *)malloc((size_t)len + 1);
        if (strs[n] == NULL)
            exit(1);
        memcpy(strs[n], p, (size_t)len);
        strs[n][len] = '\0';
        n++;
        p += len;            /* the jump */
    }
    *out = strs;
    return n;
}

void pack_free(char **strs, int n)
{
    int i;
    for (i = 0; i < n; i++)
        free(strs[i]);
    free(strs);
}

int main(void)
{
    char *in[] = { "dsa", "", "in#c", "42", "hindi" };
    char *text, **back;
    int n, i;
    text = pack_encode(in, 5);
    printf("encode -> \"%s\" (%lu chars)\n", text,
           (unsigned long)strlen(text));
    n = pack_decode(text, &back);
    printf("decode -> %d strings:", n);
    for (i = 0; i < n; i++)
        printf(" \"%s\"", back[i]);
    printf("\n");
    pack_free(back, n);
    free(text);
    return 0;
}
