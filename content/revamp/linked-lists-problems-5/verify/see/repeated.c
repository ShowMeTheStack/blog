#include <stdio.h>

/* a holds n + 1 numbers from 1 to n, and exactly one
   value appears more than once. Returns that value
   without changing the array and without extra
   memory: a[i] is read as a link from position i to
   position a[i]. */
int repeated(const int a[])
{
    int slow = 0, fast = 0;

    do {
        slow = a[slow];
        fast = a[a[fast]];
    } while (slow != fast);
    slow = 0;
    while (slow != fast) {
        slow = a[slow];
        fast = a[fast];
    }
    return slow;
}

int main(void)
{
    int a[] = {4, 5, 1, 1, 6, 3, 2};
    int b[] = {1, 3, 4, 2, 2, 2};

    printf("repeated value: %d\n", repeated(a));
    printf("repeated value: %d\n", repeated(b));
    return 0;
}
