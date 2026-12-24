#include <stdio.h>

/* h is the hour 1..12, m the minute 0..59. Returns
   the smaller angle between the two hands, in half
   degrees (so 345 means 172.5 degrees). */
int clock_angle(int h, int m)
{
    int hour_hand = (h % 12) * 60 + m;  /* 720 per turn */
    int minute_hand = m * 12;
    int diff = hour_hand - minute_hand;
    if (diff < 0)
        diff = -diff;
    if (diff > 360)
        diff = 720 - diff;
    return diff;
}

int main(void)
{
    int t = clock_angle(2, 45);
    printf("2:45 -> %d%s degrees\n", t / 2,
           t % 2 ? ".5" : "");
    t = clock_angle(12, 0);
    printf("12:00 -> %d%s degrees\n", t / 2,
           t % 2 ? ".5" : "");
    return 0;
}
