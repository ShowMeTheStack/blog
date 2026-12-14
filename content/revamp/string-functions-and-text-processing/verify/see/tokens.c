#include <stdio.h>
#include <string.h>

int main(void) {
    char line[] = "red,green,,blue";
    char words[] = "  This is\ta  sentence.\n";
    char *t;
    char *w;
    int n = 0;

    for (t = strtok(line, ","); t != NULL; t = strtok(NULL, ","))
        printf("token %d at index %d: \"%s\"\n", ++n, (int)(t - line), t);
    printf("line[3] is now %d, line[10] is still '%c'\n",
           line[3], line[10]);

    for (w = strtok(words, " \t\n"); w != NULL;
         w = strtok(NULL, " \t\n"))
        printf("[%s]", w);
    printf("\n");
    return 0;
}
