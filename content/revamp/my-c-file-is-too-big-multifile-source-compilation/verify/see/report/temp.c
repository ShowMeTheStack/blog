#include "temp.h"

int conversions = 0;

static double to_celsius(double t, enum scale s) {
    switch (s) {
    case FAHRENHEIT: return (t - 32.0) * 5.0 / 9.0;
    case KELVIN:     return t - 273.15;
    default:         return t;
    }
}

static double from_celsius(double c, enum scale s) {
    switch (s) {
    case FAHRENHEIT: return c * 9.0 / 5.0 + 32.0;
    case KELVIN:     return c + 273.15;
    default:         return c;
    }
}

double convert(double t, enum scale from, enum scale to) {
    conversions++;
    return from_celsius(to_celsius(t, from), to);
}
