#include <stdio.h>
#include <string.h>

int main(void) {
    char first[] = "Asha";
    char full[20];
    int len = 0;

    while (first[len] != '\0')    /* count up to the terminator */
        len++;
    printf("counted %d, strlen %u, sizeof %u\n",
           len, (unsigned)strlen(first), (unsigned)sizeof first);

    strcpy(full, first);          /* full = "Asha" */
    strcat(full, " Rao");         /* full = "Asha Rao" */
    printf("full = \"%s\", strlen %u\n", full, (unsigned)strlen(full));

    printf("same text: %d\n", strcmp(full, "Asha Rao") == 0);
    printf("apple before banana: %d\n", strcmp("apple", "banana") < 0);
    return 0;
}
