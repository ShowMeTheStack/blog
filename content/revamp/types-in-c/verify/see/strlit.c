#include <stdio.h>
#include <string.h>

int main(void) {
    const char *msg = "Hello, " "world";
    char copy[] = "Hi";

    copy[0] = 'h';
    printf("%s | %s\n", msg, copy);
    printf("sizeof \"Hi\" = %lu, strlen = %lu\n",
           (unsigned long)sizeof "Hi", (unsigned long)strlen("Hi"));
    printf("sizeof copy = %lu, sizeof msg = %lu\n",
           (unsigned long)sizeof copy, (unsigned long)sizeof msg);
    printf("sizeof 'A' = %lu, 'A' = %d, '\\101' = %d\n",
           (unsigned long)sizeof 'A', 'A', '\101');
    printf("tab[\t] quote[\"] backslash[\\]\n");
    return 0;
}
