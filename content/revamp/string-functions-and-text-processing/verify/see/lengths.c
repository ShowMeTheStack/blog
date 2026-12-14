#include <stdio.h>
#include <string.h>

size_t my_strlen(const char *s) {
    const char *p = s;
    while (*p != '\0')
        p++;
    return (size_t)(p - s);
}

int main(void) {
    char word[20] = "hello";
    const char *lit = "hello";

    printf("strlen(word)    = %lu\n", (unsigned long)strlen(word));
    printf("my_strlen(word) = %lu\n", (unsigned long)my_strlen(word));
    printf("sizeof word     = %lu\n", (unsigned long)sizeof word);
    printf("sizeof lit      = %lu\n", (unsigned long)sizeof lit);
    printf("sizeof \"hello\"  = %lu\n", (unsigned long)sizeof "hello");
    printf("strlen(\"\")      = %lu\n", (unsigned long)strlen(""));
    return 0;
}
