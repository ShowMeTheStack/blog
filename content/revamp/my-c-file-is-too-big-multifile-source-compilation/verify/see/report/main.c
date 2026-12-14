#include <stdio.h>
#include "report.h"
#include "temp.h"

int main(void) {
    print_row(-40.0, CELSIUS);
    print_row(37.0, CELSIUS);
    print_row(212.0, FAHRENHEIT);
    printf("conversions: %d\n", conversions);
    return 0;
}
