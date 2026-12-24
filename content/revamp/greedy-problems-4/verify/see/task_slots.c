#include <stdio.h>

/* t is a string of task letters 'A'..'Z'. The same letter must have at least
   cool other slots between two runs. Every slot runs one task or stays idle.
   Returns the fewest slots needed for all tasks. */
int task_slots(const char t[], int len, int cool)
{
    int count[26] = {0}, i, most = 0, ties = 0, slots;
    for (i = 0; i < len; i++)
        count[t[i] - 'A']++;
    for (i = 0; i < 26; i++) {
        if (count[i] > most) {
            most = count[i];
            ties = 1;
        } else if (count[i] == most && most > 0)
            ties++;
    }
    slots = (most - 1) * (cool + 1) + ties;
    return slots > len ? slots : len;
}

int main(void)
{
    int r1, r2;
    r1 = task_slots("AAAABBC", 7, 2);
    r2 = task_slots("ABCDEF", 6, 1);
    printf("slots: %d\n", r1);
    printf("slots: %d\n", r2);
    return 0;
}
