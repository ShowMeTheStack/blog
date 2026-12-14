#include <stdio.h>

enum kind { CIRCLE, RECT };

struct shape {
    enum kind kind;
    union {
        double radius;
        struct { double w, h; } rect;
    } u;
};

double area(const struct shape *s) {
    switch (s->kind) {
    case CIRCLE: return 3.14159 * s->u.radius * s->u.radius;
    case RECT:   return s->u.rect.w * s->u.rect.h;
    }
    return 0.0;
}

int main(void) {
    struct shape a;
    struct shape b;
    a.kind = CIRCLE;
    a.u.radius = 1.0;
    b.kind = RECT;
    b.u.rect.w = 2.0;
    b.u.rect.h = 3.0;
    printf("areas: %.2f %.2f\n", area(&a), area(&b));
    printf("sizeof(struct shape) = %lu\n", (unsigned long)sizeof(struct shape));
    return 0;
}
