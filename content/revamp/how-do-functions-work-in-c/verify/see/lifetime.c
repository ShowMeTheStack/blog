#include <stdio.h>

int next_ticket(void) {
    int count = 0;
    count = count + 1;
    return count;
}

int main(void) {
    int i;
    for (i = 0; i < 3; i++)
        printf("ticket %d\n", next_ticket());
    return 0;
}
