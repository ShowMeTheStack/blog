#include <stdio.h>

/* Versions like "1.02.3": revisions separated
   by dots, each compared as a number (leading
   zeros do not count); a missing revision
   counts as 0. Returns -1, 0 or 1 as a is
   below, equal to or above b. */
int compare_version(const char a[],
                    const char b[])
{
    int i = 0, j = 0;
    while (a[i] != '\0' || b[j] != '\0') {
        int x = 0, y = 0;
        while (a[i] != '\0' && a[i] != '.')
            x = x * 10 + (a[i++] - '0');
        while (b[j] != '\0' && b[j] != '.')
            y = y * 10 + (b[j++] - '0');
        if (x != y)
            return x < y ? -1 : 1;
        if (a[i] == '.')
            i++;
        if (b[j] == '.')
            j++;
    }
    return 0;
}

int main(void)
{
    printf("1.02.3.0 vs 1.2.3: %d\n",
           compare_version("1.02.3.0",
                           "1.2.3"));
    printf("1.2 vs 1.10: %d\n",
           compare_version("1.2", "1.10"));
    printf("3.1 vs 2.9.9: %d\n",
           compare_version("3.1", "2.9.9"));
    return 0;
}
