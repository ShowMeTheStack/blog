#include <stdio.h>
#include <string.h>

int main(void)
{
    FILE *in;
    char buf[16];
    int lineno = 1, at_start = 1;

    /* make poem.txt first: the second line is 43 characters, the last has no newline */
    in = fopen("poem.txt", "w");
    if (in == NULL) return 1;
    fputs("Roses are red,\n", in);
    fputs("this line is much longer than sixteen bytes\n", in);
    fputs("end", in);
    fclose(in);

    in = fopen("poem.txt", "r");
    if (in == NULL) { perror("poem.txt"); return 1; }
    while (fgets(buf, sizeof buf, in) != NULL) {
        if (at_start)
            printf("%3d: ", lineno);
        fputs(buf, stdout);
        at_start = strchr(buf, '\n') != NULL;
        if (at_start)
            lineno++;
    }
    if (ferror(in))
        perror("poem.txt");
    else if (!at_start)          /* last line had no '\n' */
        putchar('\n');
    fclose(in);
    return 0;
}
