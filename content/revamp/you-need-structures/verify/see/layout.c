#include <stdio.h>
#include <stddef.h>

struct loose { char a; int b; char c; };
struct tight { int b; char a; char c; };

int main(void) {
    struct loose arr[2];
    printf("loose: size %lu, a@%lu b@%lu c@%lu\n",
           (unsigned long)sizeof(struct loose),
           (unsigned long)offsetof(struct loose, a),
           (unsigned long)offsetof(struct loose, b),
           (unsigned long)offsetof(struct loose, c));
    printf("tight: size %lu, b@%lu a@%lu c@%lu\n",
           (unsigned long)sizeof(struct tight),
           (unsigned long)offsetof(struct tight, b),
           (unsigned long)offsetof(struct tight, a),
           (unsigned long)offsetof(struct tight, c));
    printf("arr[1] starts %ld bytes after arr[0]\n",
           (long)((char *)&arr[1] - (char *)&arr[0]));
    return 0;
}
