#include <stdio.h>
#include <string.h>

struct label {
    char name[8];
    char *note;
};

int main(void) {
    char text[] = "draft";
    struct label a;
    struct label b;

    strcpy(a.name, "alpha");
    a.note = text;
    b = a;

    strcpy(b.name, "beta");
    b.note[0] = 'D';
    printf("a: %s, %s\n", a.name, a.note);
    printf("b: %s, %s\n", b.name, b.note);
    printf("a.note == b.note: %d\n", a.note == b.note);
    return 0;
}
