#include <stdio.h>

#ifndef LEVEL
#define LEVEL 1
#endif

int main(void) {
#ifdef ENABLE_FEATURE
    puts("feature: enabled");
#else
    puts("feature: disabled");
#endif

#if LEVEL >= 2
    puts("level: verbose");
#elif LEVEL == 1
    puts("level: normal");
#else
    puts("level: quiet");
#endif
    return 0;
}
