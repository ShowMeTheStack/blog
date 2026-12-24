#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

typedef struct {
    int start, end;
} Interval;

/* a busy room and the time it frees */
typedef struct {
    int end, room;
} Busy;

static int by_start(const void *p, const void *q)
{
    const Interval *a = (const Interval *)p;
    const Interval *b = (const Interval *)q;
    return (a->start > b->start)
         - (a->start < b->start);
}

/* a min-heap of busy rooms, smallest end on top */
static Busy heap[MAXN];
static int heap_size = 0;

static void heap_push(Busy b)
{
    int i = heap_size++, p;
    while (i > 0) {             /* sift up */
        p = (i - 1) / 2;
        if (heap[p].end <= b.end)
            break;
        heap[i] = heap[p];
        i = p;
    }
    heap[i] = b;
}

static void heap_pop(void)
{
    Busy b = heap[--heap_size];
    int i = 0, c;
    for (;;) {                  /* sift down */
        c = 2 * i + 1;
        if (c >= heap_size)
            break;
        if (c + 1 < heap_size
            && heap[c + 1].end < heap[c].end)
            c++;
        if (heap[c].end >= b.end)
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = b;
}

/* Meetings are half-open [start, end). Gives each
   meeting a room, reusing the room that frees
   first; room[i] belongs to a[i] after the sort.
   Returns how many rooms were opened. */
int assign_rooms(Interval a[], int n, int room[])
{
    int i, rooms = 0;
    Busy b;
    qsort(a, n, sizeof a[0], by_start);
    heap_size = 0;
    for (i = 0; i < n; i++) {
        if (heap_size > 0
            && heap[0].end <= a[i].start) {
            b.room = heap[0].room;  /* reuse it */
            heap_pop();
        } else {
            b.room = ++rooms;   /* all busy: open */
        }
        b.end = a[i].end;
        room[i] = b.room;
        heap_push(b);
    }
    return rooms;
}

int main(void)
{
    Interval a[] = {{1, 5}, {2, 6}, {4, 8}, {6, 9}, {8, 10}};
    int room[MAXN], i, k;
    k = assign_rooms(a, 5, room);
    for (i = 0; i < 5; i++)
        printf("[%d,%d) room %d\n", a[i].start, a[i].end, room[i]);
    printf("rooms needed: %d\n", k);
    return 0;
}
