#include <stdio.h>
#include <string.h>

#define MAXP 5001   /* at most 5000 visits */
#define LEN 21      /* a page name, 20 chars */

/* All pages ever visited sit in one array.
   cur is the page on screen, last is the
   newest page that forward can reach. A
   visit writes at cur + 1 and makes it the
   last: the old forward pages are simply
   out of reach, no deleting needed. */
typedef struct {
    char page[MAXP][LEN];
    int cur, last;
} History;

void hist_init(History *h, const char *home)
{
    strcpy(h->page[0], home);
    h->cur = 0;
    h->last = 0;
}

void hist_visit(History *h, const char *url)
{
    h->cur++;
    strcpy(h->page[h->cur], url);
    h->last = h->cur;
}

/* go back up to steps pages, stop at the
   first page; returns the page now shown */
const char *hist_back(History *h,
                      int steps)
{
    if (steps > h->cur)
        h->cur = 0;
    else
        h->cur -= steps;
    return h->page[h->cur];
}

/* go forward up to steps pages, stop at
   the last page; returns the page shown */
const char *hist_forward(History *h,
                         int steps)
{
    if (h->cur + steps > h->last)
        h->cur = h->last;
    else
        h->cur += steps;
    return h->page[h->cur];
}

int main(void)
{
    static History h;
    hist_init(&h, "home");
    hist_visit(&h, "news");
    hist_visit(&h, "mail");
    hist_visit(&h, "shop");
    printf("back 1 -> %s\n", hist_back(&h, 1));
    printf("back 1 -> %s\n", hist_back(&h, 1));
    printf("forward 1 -> %s\n", hist_forward(&h, 1));
    hist_visit(&h, "blog");
    printf("forward 2 -> %s\n", hist_forward(&h, 2));
    printf("back 2 -> %s\n", hist_back(&h, 2));
    printf("back 7 -> %s\n", hist_back(&h, 7));
    return 0;
}
