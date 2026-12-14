#include <stdio.h>

void tick(void);
int tick_count(void);
void log_event(int code);

int main(void) {
    tick();
    tick();
    tick();
    log_event(7);
    log_event(9);
    printf("ticks = %d\n", tick_count());
    return 0;
}
