/* The say-what-you-see sequence: term 1 is "1", and every
   next term reads the runs of the previous one aloud,
   "how many" then "which digit": 1, 11, 21, 1211, 111221,
   312211, ... count_say(n, out) writes the n-th term. */
#include <stdio.h>
#include <string.h>

#define MAXLEN 8192

/* out = the run description of s */
void describe(const char *s, char *out)
{
    int i = 0, count, m = 0;

    while (s[i] != '\0') {
        count = 1;
        while (s[i + count] == s[i])
            count++;
        m += sprintf(out + m, "%d", count);
        out[m++] = s[i];
        i += count;
    }
    out[m] = '\0';
}

/* the n-th term: start from "1", describe n - 1 times */
void count_say(int n, char *out)
{
    static char a[MAXLEN], b[MAXLEN];
    int k;

    strcpy(a, "1");
    for (k = 1; k < n; k++) {
        describe(a, b);
        strcpy(a, b);
    }
    strcpy(out, a);
}

int main(void)
{
    static char out[MAXLEN];
    int n;

    for (n = 1; n <= 6; n++) {
        count_say(n, out);
        printf("term %d: %s\n", n, out);
    }
    count_say(10, out);
    printf("term 10: %s\n", out);
    return 0;
}
