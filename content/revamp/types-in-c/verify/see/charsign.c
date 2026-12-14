#include <limits.h>
#include <stdio.h>

int main(void) {
    char word[] = "caf\xc3\xa9";   /* "café" in UTF-8 */
    int i;

    printf("CHAR_MIN = %d, CHAR_MAX = %d\n", CHAR_MIN, CHAR_MAX);
    for (i = 0; word[i] != '\0'; i++)
        printf("%d ", word[i]);
    printf("\n");
    return 0;
}
