#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int *scores = malloc(3 * sizeof *scores);

    if (scores == NULL)
        return 1;
    scores[0] = 90;
    scores[1] = 75;
    scores[2] = 82;
    printf("sum = %d\n", scores[0] + scores[1] + scores[2]);
    free(scores);
    return 0;
}
