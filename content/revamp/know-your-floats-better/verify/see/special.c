#include <stdio.h>
#include <float.h>

int main(void) {
    double zero = 0.0;
    double inf = 1.0 / zero;
    double nan_v = zero / zero;
    float big = FLT_MAX;

    printf("1/0 = %g, -1/0 = %g\n",
           inf, -1.0 / zero);
    printf("FLT_MAX * 2 = %g\n", big * 2.0f);
    printf("0/0 = %g, inf - inf = %g\n",
           nan_v, inf - inf);
    printf("nan == nan: %d, nan != nan: %d\n",
           nan_v == nan_v, nan_v != nan_v);
    printf("nan < 1: %d, nan >= 1: %d\n",
           nan_v < 1, nan_v >= 1);
    printf("-0.0 == 0.0: %d, 1/-0.0 = %g\n",
           -zero == zero, 1.0 / -zero);
    return 0;
}
