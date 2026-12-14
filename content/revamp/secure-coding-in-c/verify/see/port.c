#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Parses text as a port number from 1 to 65535. Returns 0 on success. */
int parse_port(const char *text, int *port) {
    char *end;
    long v;
    errno = 0;
    v = strtol(text, &end, 10);
    if (end == text) return -1;                  /* no digits at all */
    if (*end != '\0') return -1;                 /* junk after the number */
    if (errno == ERANGE || v < 1 || v > 65535) return -1;
    *port = (int)v;
    return 0;
}

int main(void) {
    const char *tests[7];
    int i;
    tests[0] = "8080";
    tests[1] = "";
    tests[2] = "80x";
    tests[3] = "-1";
    tests[4] = "65536";
    tests[5] = "99999999999999999999";
    tests[6] = " 443";
    for (i = 0; i < 7; i++) {
        int port;
        if (parse_port(tests[i], &port) == 0)
            printf("\"%s\" -> %d\n", tests[i], port);
        else
            printf("\"%s\" -> rejected\n", tests[i]);
    }
    return 0;
}
