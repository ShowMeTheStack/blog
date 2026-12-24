#include <stdio.h>

/* s is made of 'G' (go 1 step forward), 'L' (turn left 90
   degrees) and 'R' (turn right 90 degrees). The robot starts
   at (0, 0) facing north and repeats s for ever.
   Returns 1 if it stays inside some circle, else 0. */
int robot_loop(const char *s)
{
    static const int dx[4] = {0, 1, 0, -1};   /* north, east, south, west */
    static const int dy[4] = {1, 0, -1, 0};
    int x = 0, y = 0, d = 0, i;
    for (i = 0; s[i] != '\0'; i++) {
        if (s[i] == 'G') {
            x += dx[d];
            y += dy[d];
        } else if (s[i] == 'R')
            d = (d + 1) % 4;
        else if (s[i] == 'L')
            d = (d + 3) % 4;
    }
    return (x == 0 && y == 0) || d != 0;
}

int main(void)
{
    const char *tests[3] = {"GRG", "GGLLGG", "GG"};
    int t;
    for (t = 0; t < 3; t++)
        printf("%s: %s\n", tests[t],
               robot_loop(tests[t]) ? "bounded" : "escapes");
    return 0;
}
