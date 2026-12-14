#include <stdio.h>
#include "report.h"

void print_row(double t, enum scale from) {
    double c = convert(t, from, CELSIUS);
    double f = convert(t, from, FAHRENHEIT);
    double k = convert(t, from, KELVIN);

    printf("%8.2f C %8.2f F %8.2f K\n", c, f, k);
}
