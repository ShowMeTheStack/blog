#include <stdio.h>
#include <string.h>

void show(float f) {
    unsigned long bits;
    unsigned long s, e, frac;
    memcpy(&bits, &f, sizeof bits);
    s = bits >> 31;
    e = (bits >> 23) & 0xFF;
    frac = bits & 0x7FFFFF;
    printf("%-11.9g %08lX s=%lu e=%3lu f=%06lX\n",
           f, bits, s, e, frac);
}

int main(void) {
    show(-13.625f);
    show(123.456f);
    show(0.1f);
    show(1.0f);
    return 0;
}
