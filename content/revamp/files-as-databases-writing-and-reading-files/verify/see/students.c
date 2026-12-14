#include <stdio.h>

struct student { char name[30]; int roll; float marks; };

int main(void)
{
    struct student out[3] = {
        {"Asha", 101, 88.5f}, {"Ben", 102, 72.0f},
        {"Chen", 103, 91.25f}
    };
    struct student s;
    FILE *f;
    size_t n;

    f = fopen("students.bin", "wb");
    if (f == NULL) { perror("students.bin"); return 1; }
    n = fwrite(out, sizeof out[0], 3, f);
    if (fclose(f) != 0 || n != 3) { perror("write"); return 1; }

    f = fopen("students.bin", "rb");
    if (f == NULL) { perror("students.bin"); return 1; }
    while (fread(&s, sizeof s, 1, f) == 1)
        printf("%-5s %d %5.2f\n", s.name, s.roll, s.marks);
    if (ferror(f)) perror("read");
    printf("%lu bytes per record, end at %ld\n",
           (unsigned long)sizeof s, ftell(f));
    fclose(f);
    return 0;
}
