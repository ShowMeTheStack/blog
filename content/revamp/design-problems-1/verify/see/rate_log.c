#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NB 101            /* buckets */
#define GAP 10            /* seconds */
#define MAXLEN 31

/* One entry per distinct message: the
   time from which it may print again.
   Entries of one bucket form a chain. */
typedef struct Entry {
    char msg[MAXLEN + 1];
    int until;
    struct Entry *next;
} Entry;

typedef struct {
    Entry *bucket[NB];
} Logger;

void logger_init(Logger *g)
{
    int b;
    for (b = 0; b < NB; b++)
        g->bucket[b] = NULL;
}

static unsigned hash_str(const char *s)
{
    unsigned h = 0;
    while (*s != '\0')
        h = h * 31u + (unsigned char)*s++;
    return h % NB;
}

/* 1 if msg may be printed at time t,
   0 if it printed less than GAP ago */
int logger_allow(Logger *g, int t,
                 const char *msg)
{
    unsigned b = hash_str(msg);
    Entry *e = g->bucket[b];
    while (e != NULL && strcmp(e->msg, msg) != 0)
        e = e->next;
    if (e == NULL) {            /* new message */
        e = (Entry *)malloc(sizeof(Entry));
        if (e == NULL) exit(1);
        strcpy(e->msg, msg);
        e->next = g->bucket[b];
        g->bucket[b] = e;
    } else if (t < e->until) {
        return 0;               /* too soon */
    }
    e->until = t + GAP;
    return 1;
}

void logger_free(Logger *g)
{
    int b;
    Entry *e, *nx;
    for (b = 0; b < NB; b++)
        for (e = g->bucket[b]; e != NULL; e = nx) {
            nx = e->next;
            free(e);
        }
}

int main(void)
{
    Logger g;
    static const int t[9] =
        {0, 3, 5, 9, 10, 12, 15, 18, 20};
    static const char *m[9] =
        {"alarm", "alarm", "backup", "alarm", "alarm",
         "backup", "backup", "alarm", "alarm"};
    int i;
    logger_init(&g);
    for (i = 0; i < 9; i++)
        printf("t=%2d %-6s -> %s\n", t[i], m[i],
               logger_allow(&g, t[i], m[i]) ? "print" : "skip");
    logger_free(&g);
    return 0;
}
