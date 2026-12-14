/* circle.c: area and circumference of a circle.
   Shows the usual layout of a C source file. */
#include <stdio.h>

#define PI 3.14159

double area(double radius);
double circumference(double radius);

int main(void) {
    double r = 10.0;
    printf("radius        %.2f\n", r);
    printf("area          %.2f\n", area(r));
    printf("circumference %.2f\n", circumference(r));
    return 0;
}

double area(double radius) {
    return PI * radius * radius;
}

double circumference(double radius) {
    return 2 * PI * radius;
}
