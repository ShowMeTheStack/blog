#include <stdio.h>

#define MAXC 8

/* Can the rest of the word w be read starting at cell (r, c)?
   A cell on the current path is overwritten with '#', so it
   can never match a letter and is not used twice. */
static int walk(char g[][MAXC], int rows, int cols,
                int r, int c, const char *w)
{
    char saved;
    int found;
    if (r < 0 || r >= rows || c < 0 || c >= cols)
        return 0;
    if (g[r][c] != *w)
        return 0;
    if (w[1] == '\0')
        return 1;
    saved = g[r][c];
    g[r][c] = '#';
    found = walk(g, rows, cols, r + 1, c, w + 1)
         || walk(g, rows, cols, r - 1, c, w + 1)
         || walk(g, rows, cols, r, c + 1, w + 1)
         || walk(g, rows, cols, r, c - 1, w + 1);
    g[r][c] = saved;
    return found;
}

/* 1 if the word (at least one letter, capital letters) can
   be read along a path of cells that touch side by side,
   using no cell twice; else 0. The grid is restored. */
int word_search(char g[][MAXC], int rows, int cols,
                const char *w)
{
    int r, c;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++)
            if (walk(g, rows, cols, r, c, w))
                return 1;
    return 0;
}

int main(void)
{
    char g[3][MAXC] = {"TTEN", "EAAN", "NARR"};
    printf("TEAR: %s\n", word_search(g, 3, 4, "TEAR") ? "found" : "not found");
    printf("TEARS: %s\n", word_search(g, 3, 4, "TEARS") ? "found" : "not found");
    printf("NANA: %s\n", word_search(g, 3, 4, "NANA") ? "found" : "not found");
    return 0;
}
