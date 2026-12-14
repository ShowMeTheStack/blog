#include <stdio.h>

enum state { LOCKED, UNLOCKED, NSTATES };
enum event { COIN, PUSH, NEVENTS };

static void unlock(void) { printf("  unlock the arm\n"); }
static void relock(void) { printf("  lock the arm\n"); }
static void thank(void)  { printf("  thank you\n"); }
static void sound(void)  { printf("  sound the alarm\n"); }

struct transition {
    enum state next;
    void (*action)(void);
};

static const struct transition table[NSTATES][NEVENTS] = {
    { {UNLOCKED, unlock}, {LOCKED, sound} },
    { {UNLOCKED, thank},  {LOCKED, relock} }
};

int main(void) {
    const char *name[NSTATES];
    const char *p;
    enum state s = LOCKED;
    name[LOCKED] = "LOCKED";
    name[UNLOCKED] = "UNLOCKED";

    for (p = "pcpccp"; *p != '\0'; p++) {
        enum event e = (*p == 'c') ? COIN : PUSH;
        printf("%s, %s\n", name[s], e == COIN ? "coin" : "push");
        table[s][e].action();
        s = table[s][e].next;
    }
    printf("final state: %s\n", name[s]);
    return 0;
}
