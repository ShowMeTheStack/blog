#include <stdio.h>

static int count = 0;    /* a different object from ticker.c's count */

static void bump(int by) {
    count += by;
}

void log_event(int code) {
    bump(1);
    printf("[%d] event %d\n", count, code);
}
