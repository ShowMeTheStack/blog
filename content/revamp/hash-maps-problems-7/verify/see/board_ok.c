#include <stdio.h>

/* b is a 9 by 9 board of digits '1'..'9'; '.' marks an
   empty cell. 1 if no digit repeats in any row, any
   column or any 3 by 3 box. row[r], col[c] and box[k]
   are sets of digits kept as bits: bit d means digit d
   is already there. */
int board_ok(const char *b[9])
{
    int row[9] = {0}, col[9] = {0}, box[9] = {0};
    int r, c, k, bit, all;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++) {
            if (b[r][c] == '.')
                continue;
            bit = 1 << (b[r][c] - '0');
            k = (r / 3) * 3 + c / 3;
            all = row[r] | col[c] | box[k];
            if (all & bit)
                return 0;
            row[r] |= bit;
            col[c] |= bit;
            box[k] |= bit;
        }
    return 1;
}

int main(void)
{
    const char *b1[9] = {
        "5.3..7...", "6..1.5...", ".9.......",
        "8.....6..", "....3...1", ".........",
        "......2..", "...4....5", "........."};
    const char *b2[9] = {
        "5.3..7...", "6..1.5...", ".5.......",
        "8.....6..", "....3...1", ".........",
        "......2..", "...4....5", "........."};
    printf("board 1 ok: %d\n", board_ok(b1));
    printf("board 2 ok: %d\n", board_ok(b2));
    return 0;
}
