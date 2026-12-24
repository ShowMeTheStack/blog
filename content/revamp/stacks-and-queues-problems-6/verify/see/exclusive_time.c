#include <stdio.h>

#define MAXF 100

/* One log line is "id:start:t" or "id:end:t". A start happens at the
   beginning of time unit t, an end at the end of time unit t. */
static void parse(const char *log, int *id, int *is_start, int *t)
{
    const char *p = log;

    *id = 0;
    while (*p != ':')
        *id = *id * 10 + (*p++ - '0');
    p++;
    *is_start = (*p == 's');
    while (*p != ':')
        p++;
    p++;
    *t = 0;
    while (*p != '\0')
        *t = *t * 10 + (*p++ - '0');
}

/* n functions (ids 0..n-1) run on 1 processor; the m log lines are in
   time order and calls nest like a stack. Puts into time[id] the
   number of time units function id ran by itself (time spent inside
   the functions it called is not counted). */
void exclusive_time(int n, const char *logs[], int m, int time[])
{
    int st[MAXF];
    int top = 0, prev = 0, i, id, is_start, t;

    for (i = 0; i < n; i++)
        time[i] = 0;
    for (i = 0; i < m; i++) {
        parse(logs[i], &id, &is_start, &t);
        if (is_start) {
            if (top > 0)
                time[st[top - 1]] += t - prev;
            st[top++] = id;
            prev = t;
        } else {
            time[st[--top]] += t - prev + 1;
            prev = t + 1;
        }
    }
}

int main(void)
{
    const char *logs[] = {"0:start:0", "1:start:3", "2:start:4",
                          "2:end:6", "1:end:7", "0:end:9"};
    int time[3], i;

    exclusive_time(3, logs, 6, time);
    for (i = 0; i < 3; i++)
        printf("function %d: %d\n", i, time[i]);
    return 0;
}
