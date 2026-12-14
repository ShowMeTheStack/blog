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
    long k = 1;                          /* the second record */
    long size;

    /* create students.bin as students.c does */
    f = fopen("students.bin", "wb");
    if (f == NULL) { perror("students.bin"); return 1; }
    fwrite(out, sizeof out[0], 3, f);
    fclose(f);

    f = fopen("students.bin", "r+b");
    if (f == NULL) { perror("students.bin"); return 1; }
    if (fseek(f, k * (long)sizeof s, SEEK_SET) != 0 ||
        fread(&s, sizeof s, 1, f) != 1) { fclose(f); return 1; }
    s.marks += 5;
    fseek(f, -(long)sizeof s, SEEK_CUR); /* back to its start */
    fwrite(&s, sizeof s, 1, f);
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    printf("%ld bytes, %ld records\n", size, size / (long)sizeof s);
    rewind(f);
    while (fread(&s, sizeof s, 1, f) == 1)
        printf("%-5s %d %5.2f\n", s.name, s.roll, s.marks);
    return fclose(f) != 0;
}
