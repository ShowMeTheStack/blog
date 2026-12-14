#ifndef TEMP_H
#define TEMP_H

enum scale { CELSIUS, FAHRENHEIT, KELVIN };

extern int conversions;

double convert(double t, enum scale from, enum scale to);

#endif
