#include <stdio.h>

#define STATES 10000     /* 4 wheels of 10 digits */

static const int pw[4] = {1000, 100, 10, 1};
static int dist[STATES], queue[STATES];

/* a 4 digit code such as "0201" as the number 201 */
static int code(const char *s)
{
    return (s[0] - '0') * 1000 + (s[1] - '0') * 100
         + (s[2] - '0') * 10 + (s[3] - '0');
}

/* wheel k (0 = leftmost) turned one notch, dir +1
   or -1: 9 wraps to 0 and 0 wraps to 9 */
static int turn(int s, int k, int dir)
{
    int digit = (s / pw[k]) % 10;
    int nd = (digit + dir + 10) % 10;
    return s + (nd - digit) * pw[k];
}

/* Fewest single notch turns from 0000 to target
   without ever showing one of the n dead codes;
   -1 if impossible. dist: -1 not reached, -2 dead,
   else the turns needed. */
int lock_turns(const int dead[], int n, int target)
{
    int head = 0, tail = 0, i, k, s, t;
    for (s = 0; s < STATES; s++)
        dist[s] = -1;
    for (i = 0; i < n; i++)
        dist[dead[i]] = -2;
    if (dist[0] == -2)
        return -1;
    dist[0] = 0;
    if (target == 0)
        return 0;
    queue[tail++] = 0;
    while (head < tail) {
        s = queue[head++];
        for (k = 0; k < 4; k++)
            for (i = -1; i <= 1; i += 2) {
                t = turn(s, k, i);
                if (dist[t] == -1) {
                    dist[t] = dist[s] + 1;
                    if (t == target)
                        return dist[t];
                    queue[tail++] = t;
                }
            }
    }
    return -1;
}

int main(void)
{
    int dead[8], i, target;
    static const char *d1[3] = {"0100", "0001", "1200"};
    static const char *d2[8] = {"1000", "9000", "0100", "0900",
                                "0010", "0090", "0001", "0009"};
    for (i = 0; i < 3; i++)
        dead[i] = code(d1[i]);
    target = code("0202");
    printf("target 0202, dead 0100 0001 1200: %d turns\n",
           lock_turns(dead, 3, target));
    for (i = 0; i < 8; i++)
        dead[i] = code(d2[i]);
    printf("target 0202, start boxed in: %d turns\n",
           lock_turns(dead, 8, target));
    return 0;
}
