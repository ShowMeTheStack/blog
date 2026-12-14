static int count = 0;    /* internal linkage: private to ticker.c */

static void bump(int by) {
    count += by;
}

void tick(void) {
    bump(1);
}

int tick_count(void) {
    return count;
}
