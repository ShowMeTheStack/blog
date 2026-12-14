#include <stdio.h>

int main(void) {
    char word[] = "hello";
    const char *p = word;
    unsigned long len = 0;
    char odd[] = "ab\0cd";

    while (*p != '\0') {
        printf("word[%lu] = '%c' = %d\n", len, *p, *p);
        p++;
        len++;
    }
    printf("word[%lu] = %d, the terminator\n", len, *p);
    printf("length %lu, sizeof word %lu\n", len, (unsigned long)sizeof word);

    printf("sizeof odd %lu, printed as \"%s\"\n", (unsigned long)sizeof odd, odd);
    return 0;
}
