#include <stdio.h>
#include <stdlib.h>

/* A cell of the grid: row r, column c. */
typedef struct {
    int r, c;
} Cell;

/* The body is a queue of cells: the head
   joins at the back, the tail leaves from
   the front. occ[cell] = 1 when the cell is
   under the body, so a collision test is
   one array read. */
typedef struct {
    int w, h;            /* grid size */
    int *body;           /* ring of r*w + c */
    int front, len, cap; /* tail .. head */
    int *occ;            /* 1 = under body */
    const Cell *food;    /* eaten in order */
    int nf, next;        /* count, next one */
    int dead;
} Snake;

void snake_init(Snake *s, int w, int h,
                const Cell *food, int nf)
{
    s->w = w;
    s->h = h;
    s->cap = w * h;
    s->body = (int *)malloc(
        (size_t)s->cap * sizeof(int));
    s->occ = (int *)calloc(
        (size_t)s->cap, sizeof(int));
    if (s->body == NULL || s->occ == NULL)
        exit(1);
    s->body[0] = 0;      /* head at (0, 0) */
    s->occ[0] = 1;
    s->front = 0;
    s->len = 1;
    s->food = food;
    s->nf = nf;
    s->next = 0;
    s->dead = 0;
}

/* dir is 'U', 'D', 'L' or 'R'. Returns the
   score (food eaten so far), or -1 when the
   snake hits a wall or its own body. */
int snake_move(Snake *s, char dir)
{
    int back = (s->front + s->len - 1)
               % s->cap;
    int r = s->body[back] / s->w;
    int c = s->body[back] % s->w;
    int cell;
    if (s->dead)
        return -1;
    if (dir == 'U') r--;
    else if (dir == 'D') r++;
    else if (dir == 'L') c--;
    else c++;
    if (r < 0 || r >= s->h
        || c < 0 || c >= s->w) {
        s->dead = 1;
        return -1;
    }
    cell = r * s->w + c;
    if (s->next < s->nf
        && s->food[s->next].r == r
        && s->food[s->next].c == c) {
        s->next++;       /* eat: tail stays */
    } else {             /* tail moves away */
        s->occ[s->body[s->front]] = 0;
        s->front = (s->front + 1) % s->cap;
        s->len--;
    }
    if (s->occ[cell]) {  /* body still there */
        s->dead = 1;
        return -1;
    }
    back = (s->front + s->len) % s->cap;
    s->body[back] = cell;
    s->occ[cell] = 1;
    s->len++;
    return s->next;
}

void snake_free(Snake *s)
{
    free(s->body);
    free(s->occ);
}

int main(void)
{
    static const Cell food[] = {
        {0, 1}, {0, 2}, {1, 2}, {1, 0}
    };
    const char *moves = "RRDLULDR";
    Snake s;
    int i;
    snake_init(&s, 3, 2, food, 4);
    for (i = 0; moves[i] != '\0'; i++)
        printf("move %c -> %d\n", moves[i],
               snake_move(&s, moves[i]));
    snake_free(&s);
    return 0;
}
