#include <stdio.h>

typedef struct { int x, y; } Point;

void move_copy(Point p) {
    p.x = 100;
    p.y = 200;
}

void move_point(Point *p) {
    (*p).x = 100;
    p->y = 200;
}

Point midpoint(Point a, Point b) {
    Point m;
    m.x = (a.x + b.x) / 2;
    m.y = (a.y + b.y) / 2;
    return m;
}

int main(void) {
    Point pt = {10, 20};
    Point zero = {0, 0};
    Point m;
    move_copy(pt);
    printf("after move_copy:  %d,%d\n", pt.x, pt.y);
    move_point(&pt);
    printf("after move_point: %d,%d\n", pt.x, pt.y);
    m = midpoint(pt, zero);
    printf("midpoint: %d,%d\n", m.x, m.y);
    return 0;
}
