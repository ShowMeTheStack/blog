#include <stdio.h>
#include "temp.h"

int main(void) {
    double f = convert(100.0, CELSIUS, FAHRENHEIT);
    double k = convert(100.0, CELSIUS, KELVIN);
    double c = convert(98.6, FAHRENHEIT, CELSIUS);

    printf("100 C = %.2f F\n", f);
    printf("100 C = %.2f K\n", k);
    printf("98.6 F = %.2f C\n", c);
    printf("conversions: %d\n", conversions);
    return 0;
}
