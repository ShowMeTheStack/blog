#include <stdio.h>
#include <string.h>

#define MAXLEN 16

/* the string being decided, position by position */
char buf[MAXLEN];
/* where the finished strings are stored */
char (*out)[MAXLEN];
int count;

int is_letter(char c)
{
    return (c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z');
}

char lower_of(char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 'a';
    return c;
}

char upper_of(char c)
{
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 'A';
    return c;
}

void walk(int i)           /* 0..i-1 are decided */
{
    char orig;
    if (buf[i] == '\0') {      /* a result */
        strcpy(out[count++], buf);
        return;
    }
    if (!is_letter(buf[i])) {  /* one choice */
        walk(i + 1);
        return;
    }
    orig = buf[i];
    buf[i] = lower_of(orig);   /* choose lower */
    walk(i + 1);               /* explore */
    buf[i] = upper_of(orig);   /* choose upper */
    walk(i + 1);               /* explore */
    buf[i] = orig;             /* unchoose */
}

/* Stores every case variant of s in dest (lower case first at each
   letter, left to right) and returns how many there are. s has at
   most MAXLEN - 1 characters. */
int letter_cases(const char *s, char dest[][MAXLEN])
{
    strcpy(buf, s);
    out = dest;
    count = 0;
    walk(0);
    return count;
}

int main(void)
{
    static char res[16][MAXLEN];
    int k, i;
    k = letter_cases("m4k", res);
    for (i = 0; i < k; i++)
        printf("%s\n", res[i]);
    printf("%d strings\n", k);
    return 0;
}
