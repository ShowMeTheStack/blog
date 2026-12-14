#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *name;
    int age;
} Person;

int main(void) {
    const char *src[] = {"Ada", "Brian", "Grace"};
    int n = 3, made = 0;
    int i;
    Person *people = malloc(n * sizeof *people);
    if (people == NULL)
        return 1;
    for (; made < n; made++) {
        size_t len = strlen(src[made]);
        people[made].name = malloc(len + 1);
        if (people[made].name == NULL)
            break;
        memcpy(people[made].name, src[made], len + 1);
        people[made].age = 20 + made;
    }
    for (i = 0; i < made; i++)
        printf("%s is %d\n", people[i].name,
               people[i].age);
    for (i = 0; i < made; i++)
        free(people[i].name);
    free(people);
    return made == n ? 0 : 1;
}
